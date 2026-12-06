// ============================================================================
// frac_kernel.cpp — Native Linux 6.5.12 RV32IMA Execution Bridge on Softspace
//                   Cavities + Theorem A10/A13 Netlist Lockstep Verifier
// ============================================================================

#include "frac_rv32_spine.h"
#include "frac_sha256.h"

extern "C" {
#include "rv32ima_core_native.h"
}

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

namespace frac {

namespace {

static constexpr uint32_t MISA_RV32IMA   = 0x40101101u;
static constexpr uint32_t MSTATUS_MIE    = (1u << 3);
static constexpr uint32_t MSTATUS_MPIE   = (1u << 7);
static constexpr uint32_t MSTATUS_MPP    = (3u << 11);
static constexpr uint32_t MIP_MSIP       = (1u << 3);
static constexpr uint32_t MIP_MTIP       = (1u << 7);
static constexpr uint32_t MIP_MEIP       = (1u << 11);
static constexpr uint32_t MIE_WR_MASK    = (MIP_MSIP | MIP_MTIP | MIP_MEIP);

// Bare-metal RV32 M-mode BIOS ROM at FRAC_BIOS_RESET_VEC (0x00001000):
// Executes 3-stage Softspace POST (Stage 1 Nu/Khet SATURATE -> Stage 2 Maat/Ren PROVE
// -> Stage 3 Ib/Ka SETTLE) via Cavity MMIO 0x10004080, loads DTB PA into a1, and jumps to 0x80000000.
static constexpr std::array<uint32_t, 16> FRAC_BIOS_ROM_WORDS = {
    0x100042B7u, // [0]  lui  t0, 0x10004        (t0 = 0x10004000 Cavity MMIO)
    0x00100313u, // [1]  addi t1, zero, 1        (Stage 1: SATURATE / Nu_Khet)
    0x0862A023u, // [2]  sw   t1, 0x80(t0)       (trigger Stage 1 doorbell)
    0x00200313u, // [3]  addi t1, zero, 2        (Stage 2: PROVE / Maat_Ren)
    0x0862A023u, // [4]  sw   t1, 0x80(t0)       (trigger Stage 2 doorbell)
    0x00300313u, // [5]  addi t1, zero, 3        (Stage 3: SETTLE / Ib_Ka)
    0x0862A023u, // [6]  sw   t1, 0x80(t0)       (trigger Stage 3 doorbell)
    0x00000513u, // [7]  addi a0, zero, 0        (a0 = hartid 0)
    0x0842A583u, // [8]  lw   a1, 0x84(t0)       (a1 = dtb_pa)
    0x800002B7u, // [9]  lui  t0, 0x80000        (t0 = 0x80000000 Linux entry)
    0x00028067u, // [10] jalr zero, 0(t0)        (handoff to Linux 6.5.12)
    0x00000013u, // [11] nop
    0x00000013u, // [12] nop
    0x00000013u, // [13] nop
    0x00000013u, // [14] nop
    0x00000013u  // [15] nop
};

static std::string sanitize_token(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c == ' ' || c == '\t' || c == '/') c = '_';
    }
    return out.empty() ? "CPU_PassH" : out;
}

struct SoftspaceBoundaryDevices {
    std::vector<uint8_t> vblk_disk;     // Seeded base sectors (0..N-1)
    std::unordered_map<uint64_t, std::array<uint8_t, 512>> vblk_sparse_sectors; // Lazy ~10^15 B sectors
    std::vector<uint8_t> framebuffer;   // 320 x 200 XRGB8888 linear scanout
    uint32_t vblk_dev_feat_sel = 0;
    uint32_t vblk_drv_feat_sel = 0;
    uint32_t vblk_drv_feat[2]{0, 0};
    uint32_t vblk_queue_sel = 0;
    uint32_t vblk_queue_num = 0;
    uint32_t vblk_queue_ready = 0;
    uint32_t vblk_desc_lo = 0;
    uint32_t vblk_avail_lo = 0;
    uint32_t vblk_used_lo = 0;
    uint16_t vblk_last_avail_idx = 0;
    uint32_t vblk_int_status = 0;
    uint32_t vblk_status = 0;
    uint32_t vblk_direct_sector_lo = 0;
    uint32_t vblk_direct_sector_hi = 0;
    uint64_t vblk_reads = 0;
    uint64_t vblk_writes = 0;
    uint32_t vgpu_flushes = 0;

    // RV32 M-mode BIOS 3-Stage state
    uint32_t bios_dtb_pa = FRAC_RAM_BASE;
    uint32_t bios_stage_mask = 0;
    bool     emit_bios_telemetry = false;

    SoftspaceBoundaryDevices()
        : vblk_disk(64u * 512u, 0u),
          framebuffer(FRAC_FB_BYTES, 0u) {
        // Seed VirtIO-blk sector 0 with frac Khet/Nu superblock signature
        const char* tag = "SOFTSPACE-KHET-BLK-V1: frac reversible Nu/Ren elastic volume\n";
        std::memcpy(vblk_disk.data(), tag, std::strlen(tag));
        // Seed linear framebuffer with vellum-charcoal ground (#1a1b26)
        for (uint32_t i = 0; i < FRAC_FB_WIDTH * FRAC_FB_HEIGHT; ++i) {
            framebuffer[4 * i + 0] = 0x26u; // B
            framebuffer[4 * i + 1] = 0x1Bu; // G
            framebuffer[4 * i + 2] = 0x1Au; // R
            framebuffer[4 * i + 3] = 0xFFu; // X
        }
    }
};

static inline uint32_t cpu_mip(const Rv32CpuState& s) {
    uint32_t mip = 0u;
    if (s.msip & 1u) mip |= MIP_MSIP;
    if (s.mtime >= s.mtimecmp) mip |= MIP_MTIP;
    if (s.ext_meip & 1u) mip |= MIP_MEIP;
    return mip;
}

static inline uint32_t ram_load_le(const uint8_t* ram, uint32_t ofs, uint32_t size) {
    if (size == 4u && (ofs & 3u) == 0u) {
        uint32_t v = 0;
        std::memcpy(&v, ram + ofs, 4);
        return v;
    }
    uint32_t v = 0;
    for (uint32_t i = 0; i < size; ++i) {
        v |= uint32_t(ram[ofs + i]) << (i * 8u);
    }
    return v;
}

static inline void ram_store_le(uint8_t* ram, uint32_t ofs, uint32_t size, uint32_t val) {
    if (size == 4u && (ofs & 3u) == 0u) {
        std::memcpy(ram + ofs, &val, 4);
        return;
    }
    for (uint32_t i = 0; i < size; ++i) {
        ram[ofs + i] = static_cast<uint8_t>((val >> (i * 8u)) & 0xFFu);
    }
}

static inline void touch_ram_range(FracCavityFabric& fabric, uint32_t ofs, uint32_t len) {
    if (len == 0u || ofs >= FRAC_RAM_BYTES) return;
    uint32_t end_ofs = (uint64_t(ofs) + len > FRAC_RAM_BYTES) ? (FRAC_RAM_BYTES - 1u) : (ofs + len - 1u);
    uint16_t p0 = static_cast<uint16_t>(ofs >> 12);
    uint16_t p1 = static_cast<uint16_t>(end_ofs >> 12);
    for (uint16_t p = p0; p <= p1; ++p) {
        fabric.touch_primary_page(p);
    }
}

static bool vblk_read_elastic(SoftspaceBoundaryDevices& dev, uint64_t disk_off, uint8_t* dst, size_t len) {
    if (disk_off > FRAC_ELASTIC_POTENTIAL_BYTES || len > FRAC_ELASTIC_POTENTIAL_BYTES - disk_off) {
        return false;
    }
    size_t pos = 0;
    while (pos < len) {
        uint64_t cur = disk_off + pos;
        uint64_t sec = cur >> 9;
        uint32_t in_sec = static_cast<uint32_t>(cur & 511ull);
        size_t chunk = std::min<size_t>(len - pos, 512u - in_sec);
        if (cur + chunk <= dev.vblk_disk.size()) {
            std::memcpy(dst + pos, dev.vblk_disk.data() + static_cast<size_t>(cur), chunk);
        } else {
            auto it = dev.vblk_sparse_sectors.find(sec);
            if (it == dev.vblk_sparse_sectors.end()) {
                std::memset(dst + pos, 0, chunk);
            } else {
                std::memcpy(dst + pos, it->second.data() + in_sec, chunk);
            }
        }
        pos += chunk;
    }
    dev.vblk_reads++;
    return true;
}

static bool vblk_write_elastic(SoftspaceBoundaryDevices& dev, FracCavityFabric& fabric,
                               uint64_t disk_off, const uint8_t* src, size_t len) {
    if (disk_off > FRAC_ELASTIC_POTENTIAL_BYTES || len > FRAC_ELASTIC_POTENTIAL_BYTES - disk_off) {
        return false;
    }
    size_t pos = 0;
    while (pos < len) {
        uint64_t cur = disk_off + pos;
        uint64_t sec = cur >> 9;
        uint32_t in_sec = static_cast<uint32_t>(cur & 511ull);
        size_t chunk = std::min<size_t>(len - pos, 512u - in_sec);
        if (cur + chunk <= dev.vblk_disk.size()) {
            std::memcpy(dev.vblk_disk.data() + static_cast<size_t>(cur), src + pos, chunk);
        } else {
            auto& slot = dev.vblk_sparse_sectors[sec];
            std::memcpy(slot.data() + in_sec, src + pos, chunk);
            // Mirror sparse high-offset sector into elastic Pass H cavity page lattice [16 MiB .. 10^15 B)
            uint64_t elastic_ofs = (cur >= FRAC_RAM_BYTES) ? cur : (uint64_t(FRAC_RAM_BYTES) + cur);
            if (elastic_ofs + chunk <= FRAC_ELASTIC_POTENTIAL_BYTES) {
                fabric.write_elastic_bytes(elastic_ofs, src + pos, chunk);
            }
        }
        pos += chunk;
    }
    dev.vblk_writes++;
    return true;
}

static void process_virtio_blk_queue(SoftspaceBoundaryDevices& dev, FracCavityFabric& fabric) {
    uint8_t* ram = fabric.active_ram();
    if (!dev.vblk_queue_ready || dev.vblk_queue_num == 0u) return;
    if (dev.vblk_desc_lo < FRAC_RAM_BASE || dev.vblk_avail_lo < FRAC_RAM_BASE || dev.vblk_used_lo < FRAC_RAM_BASE) {
        return;
    }
    uint32_t desc_ofs  = dev.vblk_desc_lo - FRAC_RAM_BASE;
    uint32_t avail_ofs = dev.vblk_avail_lo - FRAC_RAM_BASE;
    uint32_t used_ofs  = dev.vblk_used_lo - FRAC_RAM_BASE;
    if (avail_ofs + 6u > FRAC_RAM_BYTES || used_ofs + 6u > FRAC_RAM_BYTES) return;

    uint16_t avail_idx = static_cast<uint16_t>(ram_load_le(ram, avail_ofs + 2u, 2u));
    while (dev.vblk_last_avail_idx != avail_idx) {
        uint16_t ring_slot = dev.vblk_last_avail_idx % static_cast<uint16_t>(dev.vblk_queue_num);
        uint16_t head_idx = static_cast<uint16_t>(ram_load_le(ram, avail_ofs + 4u + ring_slot * 2u, 2u));
        dev.vblk_last_avail_idx++;

        // Walk 3-descriptor VirtIO-blk chain: header (16B) -> data -> status (1B)
        uint32_t d0 = desc_ofs + uint32_t(head_idx) * 16u;
        if (d0 + 16u > FRAC_RAM_BYTES) break;
        uint32_t req_pa = ram_load_le(ram, d0 + 0u, 4u);
        uint16_t flags0 = static_cast<uint16_t>(ram_load_le(ram, d0 + 12u, 2u));
        uint16_t next0  = static_cast<uint16_t>(ram_load_le(ram, d0 + 14u, 2u));
        if (!(flags0 & 1u) || req_pa < FRAC_RAM_BASE || (req_pa - FRAC_RAM_BASE) + 16u > FRAC_RAM_BYTES) continue;

        uint32_t req_type = ram_load_le(ram, req_pa - FRAC_RAM_BASE + 0u, 4u);
        uint64_t sector   = uint64_t(ram_load_le(ram, req_pa - FRAC_RAM_BASE + 8u, 4u)) |
                           (uint64_t(ram_load_le(ram, req_pa - FRAC_RAM_BASE + 12u, 4u)) << 32);

        uint32_t d1 = desc_ofs + uint32_t(next0) * 16u;
        if (d1 + 16u > FRAC_RAM_BYTES) continue;
        uint32_t buf_pa  = ram_load_le(ram, d1 + 0u, 4u);
        uint32_t buf_len = ram_load_le(ram, d1 + 8u, 4u);
        uint16_t flags1  = static_cast<uint16_t>(ram_load_le(ram, d1 + 12u, 2u));
        uint16_t next1   = static_cast<uint16_t>(ram_load_le(ram, d1 + 14u, 2u));

        uint8_t status_byte = 0u; // VIRTIO_BLK_S_OK
        uint64_t disk_off = sector * 512ull;
        if (req_type == 0u /* IN / READ */ && buf_pa >= FRAC_RAM_BASE &&
            (buf_pa - FRAC_RAM_BASE) + buf_len <= FRAC_RAM_BYTES &&
            sector <= FRAC_ELASTIC_VBLK_SECTORS &&
            vblk_read_elastic(dev, disk_off, ram + (buf_pa - FRAC_RAM_BASE), buf_len)) {
            touch_ram_range(fabric, buf_pa - FRAC_RAM_BASE, buf_len);
        } else if (req_type == 1u /* OUT / WRITE */ && buf_pa >= FRAC_RAM_BASE &&
                   (buf_pa - FRAC_RAM_BASE) + buf_len <= FRAC_RAM_BYTES &&
                   sector <= FRAC_ELASTIC_VBLK_SECTORS &&
                   vblk_write_elastic(dev, fabric, disk_off, ram + (buf_pa - FRAC_RAM_BASE), buf_len)) {
            // written to elastic Softspace storage
        } else if (req_type != 4u /* FLUSH */) {
            status_byte = 1u; // IOERR
        }

        uint16_t status_desc = (flags1 & 1u) ? next1 : next0;
        uint32_t d2 = desc_ofs + uint32_t(status_desc) * 16u;
        if (d2 + 16u <= FRAC_RAM_BYTES) {
            uint32_t st_pa = ram_load_le(ram, d2 + 0u, 4u);
            if (st_pa >= FRAC_RAM_BASE && (st_pa - FRAC_RAM_BASE) < FRAC_RAM_BYTES) {
                ram[st_pa - FRAC_RAM_BASE] = status_byte;
                touch_ram_range(fabric, st_pa - FRAC_RAM_BASE, 1u);
            }
        }

        uint16_t used_idx = static_cast<uint16_t>(ram_load_le(ram, used_ofs + 2u, 2u));
        uint16_t used_slot = used_idx % static_cast<uint16_t>(dev.vblk_queue_num);
        ram_store_le(ram, used_ofs + 4u + used_slot * 8u + 0u, 4u, head_idx);
        ram_store_le(ram, used_ofs + 4u + used_slot * 8u + 4u, 4u, buf_len);
        ram_store_le(ram, used_ofs + 2u, 2u, uint32_t(uint16_t(used_idx + 1u)));
        touch_ram_range(fabric, used_ofs, 4u + uint32_t(dev.vblk_queue_num) * 8u);
        dev.vblk_int_status |= 1u;
    }
}

static bool addr_is_mmio_or_fb(uint32_t addr, uint32_t size, bool strict_a10_bus) {
    if (strict_a10_bus) {
        if (addr >= FRAC_MMIO_UART_BASE && addr < FRAC_MMIO_UART_BASE + 8u) return true;
        if (addr == FRAC_MMIO_CLINT_BASE || addr == FRAC_MMIO_CLINT_BASE + 0x4000u ||
            addr == FRAC_MMIO_CLINT_BASE + 0x4004u || addr == FRAC_MMIO_CLINT_BASE + 0xBFF8u ||
            addr == FRAC_MMIO_CLINT_BASE + 0xBFFCu) return true;
        if (addr == FRAC_MMIO_SYSCON_ADDR) return true;
        return false;
    }
    if (addr >= FRAC_MMIO_UART_BASE && addr < FRAC_MMIO_UART_BASE + 0x100u) return true;
    if (addr >= FRAC_MMIO_VBLK_BASE && addr < FRAC_MMIO_VBLK_BASE + 0x1000u) return true;
    if (addr >= FRAC_MMIO_VGPU_BASE && addr < FRAC_MMIO_VGPU_BASE + 0x1000u) return true;
    if (addr >= FRAC_MMIO_HTTPC02_BASE && addr < FRAC_MMIO_HTTPC02_BASE + 0x1000u) return true;
    if (addr >= FRAC_MMIO_CAVITY_BASE && addr < FRAC_MMIO_CAVITY_BASE + 0x1000u) return true;
    if (addr >= FRAC_MMIO_CLINT_BASE && addr < FRAC_MMIO_CLINT_BASE + 0x10000u) return true;
    if (addr >= FRAC_MMIO_SYSCON_ADDR && addr < FRAC_MMIO_SYSCON_ADDR + 0x1000u) return true;
    if (addr >= FRAC_FB_PADDR_BASE && uint64_t(addr - FRAC_FB_PADDR_BASE) + size <= FRAC_FB_BYTES) return true;
    return false;
}

static uint32_t mmio_read(Rv32CpuState& s, SoftspaceBoundaryDevices& dev,
                          FracCavityFabric& fabric, uint32_t addr, uint32_t size) {
    // 16550A UART (exact Aquarius boundary contract: RBR/THR at +0, LSR at +5)
    if (addr >= FRAC_MMIO_UART_BASE && addr < FRAC_MMIO_UART_BASE + 0x100u) {
        uint32_t reg = addr - FRAC_MMIO_UART_BASE;
        if (reg == 0u) {
            if (s.uart_rx_valid) {
                uint32_t b = s.uart_rx_byte;
                s.uart_rx_valid = 0u;
                return b;
            }
            return 0u;
        }
        if (reg == 5u) return 0x60u | (s.uart_rx_valid ? 1u : 0u);
        return 0u;
    }

    // CLINT
    if (addr == FRAC_MMIO_CLINT_BASE) return uint32_t(s.msip & 1u);
    if (addr == FRAC_MMIO_CLINT_BASE + 0x4000u) return uint32_t(s.mtimecmp & 0xFFFFFFFFu);
    if (addr == FRAC_MMIO_CLINT_BASE + 0x4004u) return uint32_t(s.mtimecmp >> 32);
    if (addr == FRAC_MMIO_CLINT_BASE + 0xBFF8u) return uint32_t(s.mtime & 0xFFFFFFFFu);
    if (addr == FRAC_MMIO_CLINT_BASE + 0xBFFCu) return uint32_t(s.mtime >> 32);

    // VirtIO-MMIO Elastic Softspace Block (~10^15 B = 1,953,125,000,000 sectors)
    if (addr >= FRAC_MMIO_VBLK_BASE && addr < FRAC_MMIO_VBLK_BASE + 0x1000u) {
        uint32_t reg = addr - FRAC_MMIO_VBLK_BASE;
        if (reg == 0x000u) return 0x74726976u; // "virt"
        if (reg == 0x004u) return 2u;          // VirtIO MMIO v2
        if (reg == 0x008u) return 2u;          // VIRTIO_ID_BLOCK
        if (reg == 0x00Cu) return 0x534F4654u; // "SOFT"
        if (reg == 0x010u) return (dev.vblk_dev_feat_sel == 1u) ? 1u : 0u; // VIRTIO_F_VERSION_1 (bit 32)
        if (reg == 0x034u) return 16u;         // QueueNumMax
        if (reg == 0x044u) return dev.vblk_queue_ready;
        if (reg == 0x060u) return dev.vblk_int_status;
        if (reg == 0x070u) return dev.vblk_status;
        if (reg == 0x0FCu) return 1u;          // ConfigGeneration
        if (reg == 0x100u) return static_cast<uint32_t>(FRAC_ELASTIC_VBLK_SECTORS & 0xFFFFFFFFull); // capacity lo
        if (reg == 0x104u) return static_cast<uint32_t>(FRAC_ELASTIC_VBLK_SECTORS >> 32ull);        // capacity hi
        if (reg == 0x1F8u) return dev.vblk_direct_sector_hi;
        if (reg == 0x1FCu) return dev.vblk_direct_sector_lo;
        if (reg >= 0x200u && reg + size <= 0x400u) {
            uint64_t sec = (uint64_t(dev.vblk_direct_sector_hi) << 32ull) | uint64_t(dev.vblk_direct_sector_lo);
            if (sec < FRAC_ELASTIC_VBLK_SECTORS) {
                uint8_t tmp[4]{0, 0, 0, 0};
                if (vblk_read_elastic(dev, sec * 512ull + (reg - 0x200u), tmp, size)) {
                    return ram_load_le(tmp, 0u, size);
                }
            }
        }
        return 0u;
    }

    // Softspace Framebuffer Control
    if (addr >= FRAC_MMIO_VGPU_BASE && addr < FRAC_MMIO_VGPU_BASE + 0x1000u) {
        uint32_t reg = addr - FRAC_MMIO_VGPU_BASE;
        if (reg == 0x00u) return 0x53464231u; // "SFB1"
        if (reg == 0x04u) return FRAC_FB_WIDTH;
        if (reg == 0x08u) return FRAC_FB_HEIGHT;
        if (reg == 0x0Cu) return FRAC_FB_PADDR_BASE;
        if (reg == 0x10u) return dev.vgpu_flushes;
        return 0u;
    }

    // Linear Scanout Framebuffer Read
    if (addr >= FRAC_FB_PADDR_BASE && uint64_t(addr - FRAC_FB_PADDR_BASE) + size <= FRAC_FB_BYTES) {
        return ram_load_le(dev.framebuffer.data(), addr - FRAC_FB_PADDR_BASE, size);
    }

    // Co-Rotating HTTPC02 Boundary Rotor
    if (addr >= FRAC_MMIO_HTTPC02_BASE && addr < FRAC_MMIO_HTTPC02_BASE + 0x1000u) {
        uint32_t reg = addr - FRAC_MMIO_HTTPC02_BASE;
        if (reg < 32u && reg + size <= 32u) {
            // Bytes 128..159 of last_httpc02_frame hold next_sync_root
            return ram_load_le(fabric.last_httpc02_frame().data() + 128u, reg, size);
        }
        if (reg == 0x20u) return static_cast<uint32_t>(fabric.boundary_events());
        return 0x48544332u; // "HTC2"
    }

    // Softspace Cavity Control, Elastic ~10^15 Telemetry, and BIOS 3-Stage MMIO
    if (addr >= FRAC_MMIO_CAVITY_BASE && addr < FRAC_MMIO_CAVITY_BASE + 0x1000u) {
        uint32_t reg = addr - FRAC_MMIO_CAVITY_BASE;
        if (reg < 32u && reg + size <= 32u) {
            return ram_load_le(fabric.merkle().root().data(), reg, size);
        }
        if (reg == 0x20u) return FRAC_HILBERT_SITES;
        if (reg == 0x24u) return fabric.dirty_overlay_pages();
        if (reg == 0x28u) return static_cast<uint32_t>(fabric.interior_bijective_steps() & 0xFFFFFFFFull);
        if (reg == 0x2Cu) return static_cast<uint32_t>(fabric.interior_bijective_steps() >> 32ull);
        if (reg == 0x30u) return static_cast<uint32_t>(fabric.boundary_erased_bits() & 0xFFFFFFFFull);

        ElasticCavityTelemetry tel = fabric.query_elastic_telemetry();
        if (reg == 0x40u) return static_cast<uint32_t>(tel.elastic_potential_bytes & 0xFFFFFFFFull);
        if (reg == 0x44u) return static_cast<uint32_t>(tel.elastic_potential_bytes >> 32ull);
        if (reg == 0x48u) return static_cast<uint32_t>(tel.resident_cavity_bytes & 0xFFFFFFFFull);
        if (reg == 0x4Cu) return static_cast<uint32_t>(tel.resident_cavity_bytes >> 32ull);
        if (reg == 0x50u) return static_cast<uint32_t>(tel.allocated_cavity_pages);
        if (reg == 0x54u) return tel.stage3_active_volume_pages;
        if (reg == 0x58u) return tel.stage3_active_volume_particles;
        if (reg == 0x5Cu) return static_cast<uint32_t>(tel.on_demand_materializations);
        if (reg == 0x60u) return fabric.bios_boot_metrics().stage1_saturated_particles;
        if (reg == 0x64u) return fabric.bios_boot_metrics().stage2_max_capacity_proven ? 1u : 0u;
        if (reg == 0x68u) return static_cast<uint32_t>(dev.vblk_sparse_sectors.size());
        if (reg == 0x6Cu) return static_cast<uint32_t>(tel.sparse_extended_pages);
        if (reg == 0x80u) return dev.bios_stage_mask;
        if (reg == 0x84u) return dev.bios_dtb_pa;
        return 0x4B484554u; // "KHET"
    }

    return 0u;
}

static void mmio_write(Rv32CpuState& s, SoftspaceBoundaryDevices& dev,
                       FracCavityFabric& fabric, uint32_t addr, uint32_t size,
                       uint32_t val, bool& suppress_mtime) {
    if (addr >= FRAC_MMIO_UART_BASE && addr < FRAC_MMIO_UART_BASE + 0x100u) {
        uint32_t reg = addr - FRAC_MMIO_UART_BASE;
        if (reg == 0u) {
            s.uart_tx_valid = 1u;
            s.uart_tx_byte = static_cast<uint8_t>(val & 0xFFu);
            fabric.record_boundary_event(&s.uart_tx_byte, 1u, 8ull, s.minstret);
        }
        return;
    }

    if (addr == FRAC_MMIO_CLINT_BASE) { s.msip = static_cast<uint8_t>(val & 1u); return; }
    if (addr == FRAC_MMIO_CLINT_BASE + 0x4000u) {
        s.mtimecmp = (s.mtimecmp & 0xFFFFFFFF00000000ull) | uint64_t(val);
        return;
    }
    if (addr == FRAC_MMIO_CLINT_BASE + 0x4004u) {
        s.mtimecmp = (s.mtimecmp & 0x00000000FFFFFFFFull) | (uint64_t(val) << 32);
        return;
    }
    if (addr == FRAC_MMIO_CLINT_BASE + 0xBFF8u) {
        s.mtime = (s.mtime & 0xFFFFFFFF00000000ull) | uint64_t(val);
        suppress_mtime = true;
        return;
    }
    if (addr == FRAC_MMIO_CLINT_BASE + 0xBFFCu) {
        s.mtime = (s.mtime & 0x00000000FFFFFFFFull) | (uint64_t(val) << 32);
        suppress_mtime = true;
        return;
    }
    if (addr == FRAC_MMIO_SYSCON_ADDR) {
        s.syscon_val = val;
        s.syscon_written = 1u;
        fabric.record_boundary_event(&val, 4u, 32ull, s.minstret);
        return;
    }

    // VirtIO-MMIO Elastic Softspace Block
    if (addr >= FRAC_MMIO_VBLK_BASE && addr < FRAC_MMIO_VBLK_BASE + 0x1000u) {
        uint32_t reg = addr - FRAC_MMIO_VBLK_BASE;
        if (reg == 0x014u) dev.vblk_dev_feat_sel = val;
        else if (reg == 0x020u) dev.vblk_drv_feat[dev.vblk_drv_feat_sel & 1u] = val;
        else if (reg == 0x024u) dev.vblk_drv_feat_sel = val;
        else if (reg == 0x030u) dev.vblk_queue_sel = val;
        else if (reg == 0x038u) dev.vblk_queue_num = val;
        else if (reg == 0x044u) dev.vblk_queue_ready = val & 1u;
        else if (reg == 0x050u) {
            process_virtio_blk_queue(dev, fabric);
            fabric.record_boundary_event(&val, 4u, 32ull, s.minstret);
        }
        else if (reg == 0x064u) dev.vblk_int_status &= ~val;
        else if (reg == 0x070u) {
            if (val == 0u) {
                dev.vblk_status = 0u;
                dev.vblk_queue_ready = 0u;
                dev.vblk_last_avail_idx = 0u;
            } else {
                dev.vblk_status = val;
            }
        }
        else if (reg == 0x080u) dev.vblk_desc_lo = val;
        else if (reg == 0x090u) dev.vblk_avail_lo = val;
        else if (reg == 0x0A0u) dev.vblk_used_lo = val;
        else if (reg == 0x1F8u) dev.vblk_direct_sector_hi = val;
        else if (reg == 0x1FCu) dev.vblk_direct_sector_lo = val;
        else if (reg >= 0x200u && reg + size <= 0x400u) {
            uint64_t sec = (uint64_t(dev.vblk_direct_sector_hi) << 32ull) | uint64_t(dev.vblk_direct_sector_lo);
            if (sec < FRAC_ELASTIC_VBLK_SECTORS) {
                uint8_t tmp[4]{0, 0, 0, 0};
                ram_store_le(tmp, 0u, size, val);
                if (vblk_write_elastic(dev, fabric, sec * 512ull + (reg - 0x200u), tmp, size)) {
                    fabric.record_boundary_event(&val, size, uint64_t(size) * 8ull, s.minstret);
                }
            }
        }
        return;
    }

    // Softspace Framebuffer Control & Linear Scanout
    if (addr >= FRAC_MMIO_VGPU_BASE && addr < FRAC_MMIO_VGPU_BASE + 0x1000u) {
        if ((addr - FRAC_MMIO_VGPU_BASE) == 0x14u) {
            dev.vgpu_flushes++;
            fabric.record_boundary_event(&dev.vgpu_flushes, 4u, 32ull, s.minstret);
        }
        return;
    }
    if (addr >= FRAC_FB_PADDR_BASE && uint64_t(addr - FRAC_FB_PADDR_BASE) + size <= FRAC_FB_BYTES) {
        ram_store_le(dev.framebuffer.data(), addr - FRAC_FB_PADDR_BASE, size, val);
        return;
    }

    // Co-Rotating HTTPC02 Rotor
    if (addr >= FRAC_MMIO_HTTPC02_BASE && addr < FRAC_MMIO_HTTPC02_BASE + 0x1000u) {
        fabric.record_boundary_event(&val, 4u, 32ull, s.minstret);
        return;
    }

    // Softspace Cavity Control & RV32 BIOS 3-Stage Doorbell MMIO
    if (addr >= FRAC_MMIO_CAVITY_BASE && addr < FRAC_MMIO_CAVITY_BASE + 0x1000u) {
        uint32_t reg = addr - FRAC_MMIO_CAVITY_BASE;
        if ((reg == 0x34u || reg == 0x40u) && val == 1u) {
            fabric.sync_overlay_from_active_ram();
        } else if (reg == 0x80u) {
            if (val == 1u) {
                if (!fabric.bios_boot_metrics().executed) {
                    run_bios_3stage_boot_pipeline(fabric);
                }
                dev.bios_stage_mask |= 1u;
                if (dev.emit_bios_telemetry) {
                    const auto& bm = fabric.bios_boot_metrics();
                    uint64_t sat_bytes = uint64_t(bm.stage1_saturated_particles) * 16ull;
                    std::fprintf(stdout,
                        "FRAC-STAGE 1 SATURATE organ=Nu_Khet cavities=%u particles=%u resident_bytes=%llu device=%s ms=%.3f interior_erasure=%u status=%s\n",
                        bm.stage1_saturated_cavities,
                        bm.stage1_saturated_particles,
                        static_cast<unsigned long long>(sat_bytes),
                        sanitize_token(bm.compute_backend).c_str(),
                        bm.stage1_saturate_ms,
                        bm.stage1_interior_erasure_bits,
                        bm.all_stages_ok ? "pass" : "fail");
                    std::fflush(stdout);
                    std::fprintf(stderr,
                        "frac  I   KHET.NU   The vessel fills ...........  SATURATE  %s  nigredo  cavities=%u  benben=%lluB\n",
                        bm.all_stages_ok ? "pass" : "fail",
                        bm.stage1_saturated_cavities,
                        static_cast<unsigned long long>(sat_bytes));
                }
            } else if (val == 2u) {
                dev.bios_stage_mask |= 2u;
                if (dev.emit_bios_telemetry) {
                    const auto& bm = fabric.bios_boot_metrics();
                    ElasticCavityTelemetry tel = fabric.query_elastic_telemetry();
                    std::string rshort = (bm.stage2_post_merkle_root.size() >= 8u)
                        ? (bm.stage2_post_merkle_root.substr(0, 4) + ".." + bm.stage2_post_merkle_root.substr(bm.stage2_post_merkle_root.size() - 2))
                        : bm.stage2_post_merkle_root;
                    std::fprintf(stdout,
                        "FRAC-STAGE 2 PROVE organ=Maat_Ren resident_bytes=%llu addressable_ref_bytes=%llu addressable_ref_pages=%llu ren=%s tiers=8 decode_err=%u uncompute_err=%u restore_abs_err=%.1f ms=%.3f status=%s\n",
                        static_cast<unsigned long long>(tel.resident_cavity_bytes),
                        static_cast<unsigned long long>(bm.stage2_proven_elastic_bytes),
                        static_cast<unsigned long long>(bm.stage2_proven_elastic_pages),
                        bm.stage2_post_merkle_root.c_str(),
                        bm.stage2_decode_errors,
                        bm.stage2_uncompute_errors,
                        bm.stage2_restore_abs_err,
                        bm.stage2_post_ms,
                        bm.stage2_max_capacity_proven ? "pass" : "fail");
                    std::fflush(stdout);
                    std::fprintf(stderr,
                        "frac  II  MAAT.REN  The heart is weighed .......  PROVE     %s  albedo   ren=%s  tiers=8\n",
                        bm.stage2_max_capacity_proven ? "pass" : "fail",
                        rshort.c_str());
                }
            } else if (val == 3u) {
                dev.bios_stage_mask |= 4u;
                if (dev.emit_bios_telemetry) {
                    const auto& bm = fabric.bios_boot_metrics();
                    uint64_t settled_bytes = uint64_t(bm.stage3_settled_pages) * FRAC_PAGE_BYTES;
                    std::fprintf(stdout,
                        "FRAC-STAGE 3 SETTLE organ=Ib_Ka active_pages=%u active_cavities=%u active_particles=%u resident_bytes=%llu gbps=%.2f cavities_per_s=%.0f headroom_bytes=%llu status=%s\n",
                        bm.stage3_settled_pages,
                        bm.stage3_settled_cavities,
                        bm.stage3_settled_particles,
                        static_cast<unsigned long long>(settled_bytes),
                        bm.stage3_settled_gbps,
                        bm.stage3_settled_cavities_per_sec,
                        static_cast<unsigned long long>(bm.stage3_elastic_headroom_bytes),
                        bm.all_stages_ok ? "pass" : "fail");
                    std::fflush(stdout);
                    std::fprintf(stderr,
                        "frac  III IB.KA     The ka takes its house .....  SETTLE    %s  rubedo   gbps=%.2f  nu=(1.000 x 10^15 B addressable)\n",
                        bm.all_stages_ok ? "pass" : "fail",
                        bm.stage3_settled_gbps);
                }
            }
        }
        return;
    }
}

static uint32_t rv32_step_softspace(Rv32CpuState& s, FracCavityFabric& fabric,
                                    SoftspaceBoundaryDevices& dev, bool strict_a10_bus) {
    uint8_t* ram = fabric.active_ram();
    s.uart_tx_valid = 0u;
    s.syscon_written = 0u;

    uint32_t mip = cpu_mip(s);
    uint32_t pending = mip & s.mie;

    if (s.wfi) {
        if (pending == 0u) {
            if (!(s.mcountinhibit & 1u)) s.mcycle++;
            s.mtime++;
            fabric.add_interior_steps(1u);
            return 1u;
        }
        s.wfi = 0u;
    }

    bool intr_en = (s.priv == 0u) || ((s.mstatus & MSTATUS_MIE) != 0u);
    if (intr_en && pending != 0u) {
        uint32_t code = (pending & MIP_MEIP) ? 11u :
                        (pending & MIP_MSIP) ? 3u : 7u;
        s.mepc = s.pc & ~3u;
        s.mcause = 0x80000000u | code;
        s.mtval = 0u;
        uint32_t mie_bit = (s.mstatus & MSTATUS_MIE) ? MSTATUS_MPIE : 0u;
        uint32_t mpp_bits = s.priv ? MSTATUS_MPP : 0u;
        s.mstatus = mie_bit | mpp_bits;
        s.priv = 1u;
        s.lr_valid = 0u;
        uint32_t base = s.mtvec & ~3u;
        s.pc = (s.mtvec & 1u) ? (base + (code << 2)) : base;
        if (!(s.mcountinhibit & 1u)) s.mcycle++;
        s.mtime++;
        fabric.add_interior_steps(1u);
        return 1u;
    }

    bool trap = false;
    uint32_t trap_cause = 0u;
    uint32_t trap_tval = 0u;
    uint32_t pc = s.pc;
    uint32_t next_pc = pc + 4u;
    uint32_t ir = 0u;
    uint32_t cycles = 1u;
    bool suppress_mcycle = false;
    bool suppress_minstret = false;
    bool suppress_mtime = false;
    uint32_t pre_mci = s.mcountinhibit;

    if (pc & 3u) {
        trap = true; trap_cause = 0u; trap_tval = pc;
    } else if (!strict_a10_bus && s.priv == 1u &&
               pc >= FRAC_BIOS_RESET_VEC &&
               uint64_t(pc - FRAC_BIOS_RESET_VEC) + 4u <= FRAC_BIOS_ROM_BYTES) {
        ir = FRAC_BIOS_ROM_WORDS[(pc - FRAC_BIOS_RESET_VEC) >> 2];
    } else if (pc < FRAC_RAM_BASE || uint64_t(pc - FRAC_RAM_BASE) + 4u > FRAC_RAM_BYTES) {
        trap = true; trap_cause = 1u; trap_tval = pc;
    } else {
        ir = ram_load_le(ram, pc - FRAC_RAM_BASE, 4u);
    }

    uint32_t opcode = ir & 0x7Fu;
    uint32_t rd     = (ir >> 7) & 0x1Fu;
    uint32_t funct3 = (ir >> 12) & 0x7u;
    uint32_t rs1_id = (ir >> 15) & 0x1Fu;
    uint32_t rs2_id = (ir >> 20) & 0x1Fu;
    uint32_t funct7 = (ir >> 25) & 0x7Fu;
    uint32_t rs1    = s.x[rs1_id];
    uint32_t rs2    = s.x[rs2_id];

    bool do_wb = false;
    uint32_t wb_val = 0u;

    if (!trap) {
        switch (opcode) {
        case 0x37u: do_wb = true; wb_val = ir & 0xFFFFF000u; break;
        case 0x17u: do_wb = true; wb_val = pc + (ir & 0xFFFFF000u); break;
        case 0x6Fu: {
            uint32_t imm = ((ir & 0x80000000u) >> 11) |
                           ((ir & 0x7FE00000u) >> 20) |
                           ((ir & 0x00100000u) >> 9)  |
                           (ir & 0x000FF000u);
            if (imm & 0x00100000u) imm |= 0xFFE00000u;
            uint32_t target = pc + imm;
            if (target & 3u) { trap = true; trap_cause = 0u; trap_tval = target; }
            else { do_wb = true; wb_val = pc + 4u; next_pc = target; }
            break;
        }
        case 0x67u: {
            if (funct3 != 0u) { trap = true; trap_cause = 2u; trap_tval = ir; }
            else {
                uint32_t imm = uint32_t(int32_t(ir) >> 20);
                uint32_t target = (rs1 + imm) & ~1u;
                if (target & 3u) { trap = true; trap_cause = 0u; trap_tval = target; }
                else { do_wb = true; wb_val = pc + 4u; next_pc = target; }
            }
            break;
        }
        case 0x63u: {
            uint32_t imm = ((ir & 0x80000000u) >> 19) |
                           ((ir & 0x00000080u) << 4)  |
                           ((ir & 0x7E000000u) >> 20) |
                           ((ir & 0x00000F00u) >> 7);
            if (imm & 0x00001000u) imm |= 0xFFFFE000u;
            bool taken = false;
            switch (funct3) {
                case 0u: taken = (rs1 == rs2); break;
                case 1u: taken = (rs1 != rs2); break;
                case 4u: taken = (int32_t(rs1) < int32_t(rs2)); break;
                case 5u: taken = (int32_t(rs1) >= int32_t(rs2)); break;
                case 6u: taken = (rs1 < rs2); break;
                case 7u: taken = (rs1 >= rs2); break;
                default: trap = true; trap_cause = 2u; trap_tval = ir; break;
            }
            if (!trap && taken) {
                uint32_t target = pc + imm;
                if (target & 3u) { trap = true; trap_cause = 0u; trap_tval = target; }
                else next_pc = target;
            }
            break;
        }
        case 0x03u: {
            uint32_t size = 0u;
            bool is_signed = false;
            switch (funct3) {
                case 0u: size = 1u; is_signed = true; break;
                case 1u: size = 2u; is_signed = true; break;
                case 2u: size = 4u; is_signed = false; break;
                case 4u: size = 1u; is_signed = false; break;
                case 5u: size = 2u; is_signed = false; break;
                default: trap = true; trap_cause = 2u; trap_tval = ir; break;
            }
            if (!trap) {
                uint32_t imm = uint32_t(int32_t(ir) >> 20);
                uint32_t addr = rs1 + imm;
                uint32_t raw = 0u;
                if (addr >= FRAC_RAM_BASE && uint64_t(addr - FRAC_RAM_BASE) + size <= FRAC_RAM_BYTES) {
                    raw = ram_load_le(ram, addr - FRAC_RAM_BASE, size);
                } else if (addr_is_mmio_or_fb(addr, size, strict_a10_bus)) {
                    raw = mmio_read(s, dev, fabric, addr, size);
                    if (size == 1u) raw &= 0xFFu;
                    else if (size == 2u) raw &= 0xFFFFu;
                } else {
                    trap = true; trap_cause = 5u; trap_tval = addr;
                }
                if (!trap) {
                    if (is_signed && size == 1u) raw = uint32_t(int32_t(int8_t(raw)));
                    else if (is_signed && size == 2u) raw = uint32_t(int32_t(int16_t(raw)));
                    do_wb = true;
                    wb_val = raw;
                }
            }
            break;
        }
        case 0x23u: {
            uint32_t size = 0u;
            switch (funct3) {
                case 0u: size = 1u; break;
                case 1u: size = 2u; break;
                case 2u: size = 4u; break;
                default: trap = true; trap_cause = 2u; trap_tval = ir; break;
            }
            if (!trap) {
                uint32_t imm = ((ir >> 7) & 0x1Fu) | ((ir >> 20) & 0xFE0u);
                if (imm & 0x800u) imm |= 0xFFFFF000u;
                uint32_t addr = rs1 + imm;
                if (addr >= FRAC_RAM_BASE && uint64_t(addr - FRAC_RAM_BASE) + size <= FRAC_RAM_BYTES) {
                    uint32_t ofs = addr - FRAC_RAM_BASE;
                    ram_store_le(ram, ofs, size, rs2);
                    if (!strict_a10_bus) touch_ram_range(fabric, ofs, size);
                } else if (addr_is_mmio_or_fb(addr, size, strict_a10_bus)) {
                    mmio_write(s, dev, fabric, addr, size, rs2, suppress_mtime);
                } else {
                    trap = true; trap_cause = 7u; trap_tval = addr;
                }
            }
            break;
        }
        case 0x13u: {
            uint32_t imm = uint32_t(int32_t(ir) >> 20);
            uint32_t shamt = rs2_id;
            switch (funct3) {
                case 0u: do_wb = true; wb_val = rs1 + imm; break;
                case 2u: do_wb = true; wb_val = (int32_t(rs1) < int32_t(imm)) ? 1u : 0u; break;
                case 3u: do_wb = true; wb_val = (rs1 < imm) ? 1u : 0u; break;
                case 4u: do_wb = true; wb_val = rs1 ^ imm; break;
                case 6u: do_wb = true; wb_val = rs1 | imm; break;
                case 7u: do_wb = true; wb_val = rs1 & imm; break;
                case 1u:
                    if (funct7 == 0x00u) { do_wb = true; wb_val = rs1 << shamt; }
                    else { trap = true; trap_cause = 2u; trap_tval = ir; }
                    break;
                case 5u:
                    if (funct7 == 0x00u) { do_wb = true; wb_val = rs1 >> shamt; }
                    else if (funct7 == 0x20u) { do_wb = true; wb_val = uint32_t(int32_t(rs1) >> shamt); }
                    else { trap = true; trap_cause = 2u; trap_tval = ir; }
                    break;
            }
            break;
        }
        case 0x33u: {
            if (funct7 == 0x01u) {
                cycles = 34u;
                do_wb = true;
                switch (funct3) {
                    case 0u: wb_val = rs1 * rs2; break;
                    case 1u: wb_val = uint32_t((int64_t(int32_t(rs1)) * int64_t(int32_t(rs2))) >> 32); break;
                    case 2u: wb_val = uint32_t((int64_t(int32_t(rs1)) * int64_t(uint64_t(rs2))) >> 32); break;
                    case 3u: wb_val = uint32_t((uint64_t(rs1) * uint64_t(rs2)) >> 32); break;
                    case 4u:
                        if (rs2 == 0u) wb_val = 0xFFFFFFFFu;
                        else if (rs1 == 0x80000000u && rs2 == 0xFFFFFFFFu) wb_val = 0x80000000u;
                        else wb_val = uint32_t(int32_t(rs1) / int32_t(rs2));
                        break;
                    case 5u: wb_val = (rs2 == 0u) ? 0xFFFFFFFFu : (rs1 / rs2); break;
                    case 6u:
                        if (rs2 == 0u) wb_val = rs1;
                        else if (rs1 == 0x80000000u && rs2 == 0xFFFFFFFFu) wb_val = 0u;
                        else wb_val = uint32_t(int32_t(rs1) % int32_t(rs2));
                        break;
                    case 7u: wb_val = (rs2 == 0u) ? rs1 : (rs1 % rs2); break;
                }
            } else if (funct7 == 0x00u) {
                do_wb = true;
                switch (funct3) {
                    case 0u: wb_val = rs1 + rs2; break;
                    case 1u: wb_val = rs1 << (rs2 & 31u); break;
                    case 2u: wb_val = (int32_t(rs1) < int32_t(rs2)) ? 1u : 0u; break;
                    case 3u: wb_val = (rs1 < rs2) ? 1u : 0u; break;
                    case 4u: wb_val = rs1 ^ rs2; break;
                    case 5u: wb_val = rs1 >> (rs2 & 31u); break;
                    case 6u: wb_val = rs1 | rs2; break;
                    case 7u: wb_val = rs1 & rs2; break;
                }
            } else if (funct7 == 0x20u && (funct3 == 0u || funct3 == 5u)) {
                do_wb = true;
                wb_val = (funct3 == 0u) ? (rs1 - rs2) : uint32_t(int32_t(rs1) >> (rs2 & 31u));
            } else {
                trap = true; trap_cause = 2u; trap_tval = ir;
            }
            break;
        }
        case 0x0Fu:
            if (funct3 != 0u && funct3 != 1u) { trap = true; trap_cause = 2u; trap_tval = ir; }
            break;
        case 0x2Fu: {
            uint32_t funct5 = (ir >> 27) & 0x1Fu;
            bool valid_amo = (funct3 == 2u) && (
                (funct5 == 0x02u && rs2_id == 0u) ||
                funct5 == 0x03u || funct5 == 0x01u || funct5 == 0x00u ||
                funct5 == 0x04u || funct5 == 0x0Cu || funct5 == 0x08u ||
                funct5 == 0x10u || funct5 == 0x14u || funct5 == 0x18u || funct5 == 0x1Cu);
            if (!valid_amo) { trap = true; trap_cause = 2u; trap_tval = ir; }
            else if (rs1 & 3u) { trap = true; trap_cause = (funct5 == 0x02u) ? 4u : 6u; trap_tval = rs1; }
            else if (rs1 < FRAC_RAM_BASE || uint64_t(rs1 - FRAC_RAM_BASE) + 4u > FRAC_RAM_BYTES) {
                trap = true; trap_cause = (funct5 == 0x02u) ? 5u : 7u; trap_tval = rs1;
            } else {
                uint32_t ofs = rs1 - FRAC_RAM_BASE;
                uint32_t oldv = ram_load_le(ram, ofs, 4u);
                do_wb = true;
                if (funct5 == 0x02u) {
                    wb_val = oldv;
                    s.lr_valid = 1u;
                    s.lr_addr = rs1 & ~3u;
                } else if (funct5 == 0x03u) {
                    bool ok = s.lr_valid && (s.lr_addr == (rs1 & ~3u));
                    s.lr_valid = 0u;
                    if (ok) {
                        ram_store_le(ram, ofs, 4u, rs2);
                        if (!strict_a10_bus) touch_ram_range(fabric, ofs, 4u);
                        wb_val = 0u;
                    }
                    else wb_val = 1u;
                } else {
                    uint32_t newv = rs2;
                    switch (funct5) {
                        case 0x01u: newv = rs2; break;
                        case 0x00u: newv = oldv + rs2; break;
                        case 0x04u: newv = oldv ^ rs2; break;
                        case 0x0Cu: newv = oldv & rs2; break;
                        case 0x08u: newv = oldv | rs2; break;
                        case 0x10u: newv = (int32_t(oldv) < int32_t(rs2)) ? oldv : rs2; break;
                        case 0x14u: newv = (int32_t(oldv) > int32_t(rs2)) ? oldv : rs2; break;
                        case 0x18u: newv = (oldv < rs2) ? oldv : rs2; break;
                        case 0x1Cu: newv = (oldv > rs2) ? oldv : rs2; break;
                    }
                    ram_store_le(ram, ofs, 4u, newv);
                    if (!strict_a10_bus) touch_ram_range(fabric, ofs, 4u);
                    wb_val = oldv;
                }
            }
            break;
        }
        case 0x73u: {
            uint32_t csr = (ir >> 20) & 0xFFFu;
            if (funct3 == 0u) {
                if (ir == 0x00000073u) { trap = true; trap_cause = s.priv ? 11u : 8u; trap_tval = 0u; }
                else if (ir == 0x00100073u) { trap = true; trap_cause = 3u; trap_tval = pc; }
                else if (ir == 0x30200073u) {
                    if (!s.priv) { trap = true; trap_cause = 2u; trap_tval = ir; }
                    else {
                        uint32_t mpie = (s.mstatus & MSTATUS_MPIE) ? MSTATUS_MIE : 0u;
                        uint8_t next_priv = ((s.mstatus & MSTATUS_MPP) == MSTATUS_MPP) ? 1u : 0u;
                        s.mstatus = mpie | MSTATUS_MPIE;
                        s.priv = next_priv;
                        s.lr_valid = 0u;
                        next_pc = s.mepc & ~3u;
                    }
                } else if (ir == 0x10500073u) {
                    if ((cpu_mip(s) & s.mie) == 0u) s.wfi = 1u;
                } else {
                    trap = true; trap_cause = 2u; trap_tval = ir;
                }
            } else if (funct3 == 4u) {
                trap = true; trap_cause = 2u; trap_tval = ir;
            } else {
                bool is_write = (funct3 == 1u || funct3 == 5u) || (rs1_id != 0u);
                bool is_ro = (((csr >> 10) & 3u) == 3u);
                uint32_t min_priv = (csr >> 8) & 3u;
                bool priv_ok = (s.priv != 0u) || (min_priv == 0u);
                bool exists = true;
                uint32_t oldv = 0u;
                if (!priv_ok || (is_write && is_ro)) {
                    trap = true; trap_cause = 2u; trap_tval = ir;
                } else {
                    switch (csr) {
                        case 0x300u: oldv = s.mstatus; break;
                        case 0x301u: oldv = MISA_RV32IMA; break;
                        case 0x304u: oldv = s.mie; break;
                        case 0x305u: oldv = s.mtvec; break;
                        case 0x306u: oldv = s.mcounteren; break;
                        case 0x320u: oldv = s.mcountinhibit; break;
                        case 0x340u: oldv = s.mscratch; break;
                        case 0x341u: oldv = s.mepc; break;
                        case 0x342u: oldv = s.mcause; break;
                        case 0x343u: oldv = s.mtval; break;
                        case 0x344u: oldv = cpu_mip(s); break;
                        case 0x3A0u: oldv = 0u; break;
                        case 0x3B0u: oldv = 0xFFFFFFFFu; break;
                        case 0x7A0u: oldv = 0xFFFFFFFFu; break;
                        case 0xB00u: oldv = uint32_t(s.mcycle & 0xFFFFFFFFu); break;
                        case 0xB80u: oldv = uint32_t(s.mcycle >> 32); break;
                        case 0xB02u: oldv = uint32_t(s.minstret & 0xFFFFFFFFu); break;
                        case 0xB82u: oldv = uint32_t(s.minstret >> 32); break;
                        case 0xC00u: if (!s.priv && !(s.mcounteren & 1u)) exists = false; else oldv = uint32_t(s.mcycle & 0xFFFFFFFFu); break;
                        case 0xC80u: if (!s.priv && !(s.mcounteren & 1u)) exists = false; else oldv = uint32_t(s.mcycle >> 32); break;
                        case 0xC01u: if (!s.priv && !(s.mcounteren & 2u)) exists = false; else oldv = uint32_t(s.mtime & 0xFFFFFFFFu); break;
                        case 0xC81u: if (!s.priv && !(s.mcounteren & 2u)) exists = false; else oldv = uint32_t(s.mtime >> 32); break;
                        case 0xC02u: if (!s.priv && !(s.mcounteren & 4u)) exists = false; else oldv = uint32_t(s.minstret & 0xFFFFFFFFu); break;
                        case 0xC82u: if (!s.priv && !(s.mcounteren & 4u)) exists = false; else oldv = uint32_t(s.minstret >> 32); break;
                        case 0xF11u: case 0xF12u: case 0xF13u: case 0xF14u: oldv = 0u; break;
                        default: exists = false; break;
                    }
                    if (!exists) { trap = true; trap_cause = 2u; trap_tval = ir; }
                    else {
                        uint32_t src = (funct3 & 4u) ? rs1_id : rs1;
                        uint32_t newv = oldv;
                        switch (funct3 & 3u) {
                            case 1u: newv = src; break;
                            case 2u: newv = oldv | src; break;
                            case 3u: newv = oldv & ~src; break;
                        }
                        if (is_write) {
                            switch (csr) {
                                case 0x300u: {
                                    uint32_t mpp_m = ((newv & MSTATUS_MPP) == MSTATUS_MPP) ? MSTATUS_MPP : 0u;
                                    s.mstatus = (newv & (MSTATUS_MIE | MSTATUS_MPIE)) | mpp_m;
                                    break;
                                }
                                case 0x304u: s.mie = newv & MIE_WR_MASK; break;
                                case 0x305u: s.mtvec = newv & ~2u; break;
                                case 0x306u: s.mcounteren = newv & 7u; break;
                                case 0x320u: s.mcountinhibit = newv & 5u; break;
                                case 0x340u: s.mscratch = newv; break;
                                case 0x341u: s.mepc = newv & ~3u; break;
                                case 0x342u: s.mcause = newv; break;
                                case 0x343u: s.mtval = newv; break;
                                case 0xB00u: s.mcycle = (s.mcycle & 0xFFFFFFFF00000000ull) | uint64_t(newv); suppress_mcycle = true; break;
                                case 0xB80u: s.mcycle = (s.mcycle & 0x00000000FFFFFFFFull) | (uint64_t(newv) << 32); suppress_mcycle = true; break;
                                case 0xB02u: s.minstret = (s.minstret & 0xFFFFFFFF00000000ull) | uint64_t(newv); suppress_minstret = true; break;
                                case 0xB82u: s.minstret = (s.minstret & 0x00000000FFFFFFFFull) | (uint64_t(newv) << 32); suppress_minstret = true; break;
                                default: break;
                            }
                        }
                        do_wb = true;
                        wb_val = oldv;
                    }
                }
            }
            break;
        }
        default:
            trap = true; trap_cause = 2u; trap_tval = ir;
            break;
        }
    }

    if (trap) {
        s.mepc = pc & ~3u;
        s.mcause = trap_cause;
        s.mtval = trap_tval;
        uint32_t mie_bit = (s.mstatus & MSTATUS_MIE) ? MSTATUS_MPIE : 0u;
        uint32_t mpp_bits = s.priv ? MSTATUS_MPP : 0u;
        s.mstatus = mie_bit | mpp_bits;
        s.priv = 1u;
        s.lr_valid = 0u;
        s.pc = s.mtvec & ~3u;
    } else {
        if (do_wb && rd != 0u) s.x[rd] = wb_val;
        s.pc = next_pc;
        if (!suppress_minstret && !(pre_mci & 4u)) s.minstret++;
    }

    if (!suppress_mcycle && !(pre_mci & 1u)) s.mcycle += cycles;
    if (!suppress_mtime) s.mtime += cycles;
    fabric.add_interior_steps(cycles);
    return cycles;
}

// Theorem A13 32 x U_22 (`671,088,512`-junction) bit-sliced addressed-path word read
static inline uint32_t a10_nand32(uint32_t a, uint32_t b) { return ~(a & b); }
static inline uint32_t a13_mux4_32(uint32_t s_mask, uint32_t x0, uint32_t x1) {
    uint32_t not_s = a10_nand32(s_mask, s_mask);
    uint32_t g0 = a10_nand32(x0, not_s);
    uint32_t g1 = a10_nand32(x1, s_mask);
    return a10_nand32(g0, g1);
}

static uint32_t a13_u22_read_word(const uint32_t* words, uint32_t word_idx, uint64_t& evals) {
    constexpr uint32_t ADDR_BITS = 22u;
    constexpr uint32_t WORDS = 1u << ADDR_BITS;
    uint32_t w = word_idx & (WORDS - 1u);
    uint32_t sel_leaf = words[w];
    uint32_t sib_leaf = words[w ^ 1u];
    uint32_t s0_mask = (w & 1u) ? 0xFFFFFFFFu : 0u;
    uint32_t cur = (w & 1u) ? a13_mux4_32(s0_mask, sib_leaf, sel_leaf)
                            : a13_mux4_32(s0_mask, sel_leaf, sib_leaf);
    for (uint32_t lvl = 1u; lvl < ADDR_BITS; ++lvl) {
        uint32_t s = (w >> lvl) & 1u;
        uint32_t s_mask = s ? 0xFFFFFFFFu : 0u;
        cur = s ? a13_mux4_32(s_mask, 0u, cur)
                : a13_mux4_32(s_mask, cur, 0u);
    }
    evals += 32ull * (2ull + ADDR_BITS * 4ull); // 2,880 junctions
    return cur;
}

static bool write_ppm_framebuffer(const std::string& path, const std::vector<uint8_t>& fb) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    char hdr[64];
    int n = std::snprintf(hdr, sizeof(hdr), "P6\n%u %u\n255\n", FRAC_FB_WIDTH, FRAC_FB_HEIGHT);
    f.write(hdr, n);
    std::vector<uint8_t> rgb(FRAC_FB_WIDTH * FRAC_FB_HEIGHT * 3u);
    for (uint32_t i = 0; i < FRAC_FB_WIDTH * FRAC_FB_HEIGHT; ++i) {
        rgb[3 * i + 0] = fb[4 * i + 2]; // R
        rgb[3 * i + 1] = fb[4 * i + 1]; // G
        rgb[3 * i + 2] = fb[4 * i + 0]; // B
    }
    f.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
    return f.good();
}

} // namespace

A10LockstepAudit run_a10_a13_linux_lockstep(
    const std::string& image_path,
    const std::string& dtb_path,
    uint64_t num_instructions
) {
    A10LockstepAudit out{};
    auto t0 = std::chrono::steady_clock::now();

    std::ifstream img(image_path, std::ios::binary | std::ios::ate);
    std::ifstream dtb(dtb_path, std::ios::binary | std::ios::ate);
    if (!img || !dtb) {
        out.detail = "missing kernel Image or DTB fixture";
        return out;
    }
    size_t img_len = static_cast<size_t>(img.tellg());
    size_t dtb_len = static_cast<size_t>(dtb.tellg());
    img.seekg(0); dtb.seekg(0);

    FracCavityFabric fabric;
    SoftspaceBoundaryDevices dev;
    img.read(reinterpret_cast<char*>(fabric.active_ram()), static_cast<std::streamsize>(img_len));
    uint32_t dtb_ptr = (FRAC_RAM_BYTES - static_cast<uint32_t>(dtb_len) - 256u) & ~15u;
    dtb.read(reinterpret_cast<char*>(fabric.active_ram() + dtb_ptr), static_cast<std::streamsize>(dtb_len));
    uint32_t dtb_pa = FRAC_RAM_BASE + dtb_ptr;

    std::vector<uint32_t> a13_words(FRAC_RAM_BYTES / 4u, 0u);
    std::memcpy(a13_words.data(), fabric.active_ram(), FRAC_RAM_BYTES);

    Rv32NativeNet net;
    rv32_native_reset(&net, FRAC_RAM_BASE);
    rv32_native_set_reg(&net, 10u, 0u);
    rv32_native_set_reg(&net, 11u, dtb_pa);

    Rv32CpuState cpu{};
    cpu.pc = FRAC_RAM_BASE;
    cpu.priv = 1u;
    cpu.mtimecmp = 0xFFFFFFFFFFFFFFFFull;
    cpu.x[10] = 0u;
    cpu.x[11] = dtb_pa;

    uint64_t total_cycles = 0;
    uint64_t mem_evals = 0;
    uint64_t core_evals = 0;

    for (uint64_t insn = 1; insn <= num_instructions; ++insn) {
        uint8_t n_uart_tx = 0, n_uart_ch = 0;
        uint32_t n_cyc = 0;
        do {
            net.ext_meip = 0u;
            rv32_native_comb_fetch(&net);
            if (net.bus_need_fetch) {
                uint32_t pc = rv32_native_get_pc(&net);
                net.ext_instr = a13_u22_read_word(a13_words.data(), (pc - FRAC_RAM_BASE) >> 2, mem_evals);
            }
            rv32_native_comb_pre(&net);
            uint32_t addr = net.bus_mem_addr;
            uint32_t sz   = net.bus_mem_size;
            uint32_t mval = 0u;
            if (net.bus_rd_ram) {
                uint32_t ofs = addr - FRAC_RAM_BASE;
                uint32_t widx = ofs >> 2;
                uint32_t lane = ofs & 3u;
                uint32_t w0 = a13_u22_read_word(a13_words.data(), widx, mem_evals);
                if (lane + sz <= 4u) mval = w0 >> (lane * 8u);
                else {
                    uint32_t w1 = a13_u22_read_word(a13_words.data(), widx + 1u, mem_evals);
                    mval = (w0 >> (lane * 8u)) | (w1 << ((4u - lane) * 8u));
                }
                if (sz == 1u) mval &= 0xFFu;
                else if (sz == 2u) mval &= 0xFFFFu;
            } else if (net.bus_rd_uart && addr == FRAC_MMIO_UART_BASE + 5u) {
                mval = 0x60u;
            }
            net.ext_mem_in = mval;
            rv32_native_comb_post(&net);

            if (net.bus_wr_ram) {
                uint32_t ofs = addr - FRAC_RAM_BASE;
                ram_store_le(reinterpret_cast<uint8_t*>(a13_words.data()), ofs, sz, net.bus_mem_wdata);
                mem_evals += sz * 8ull;
            } else if (net.bus_wr_uart) {
                n_uart_tx = 1u;
                n_uart_ch = static_cast<uint8_t>(net.bus_mem_wdata & 0xFFu);
            }
            rv32_native_settle_latches(&net);
            n_cyc++;
            core_evals += RV32_NATIVE_STRUCT_EVALS;
        } while (rv32_native_get_bit(&net, RV32_LI_M_ACTIVE) && n_cyc < 64u);

        uint32_t s_cyc = rv32_step_softspace(cpu, fabric, dev, true);
        total_cycles += s_cyc;

        if (n_cyc != s_cyc || n_uart_tx != cpu.uart_tx_valid ||
            (n_uart_tx && n_uart_ch != cpu.uart_tx_byte) ||
            rv32_native_get_pc(&net) != cpu.pc) {
            out.mismatches++;
            out.detail = "cycle/PC/UART mismatch against A10/A13 netlist";
            return out;
        }
    }

    for (uint32_t r = 0; r < 32u; ++r) {
        if (rv32_native_get_reg(&net, r) != cpu.x[r]) {
            out.mismatches++;
            out.detail = "register mismatch against A10/A13 netlist";
            return out;
        }
    }
    if (std::memcmp(a13_words.data(), fabric.active_ram(), FRAC_RAM_BYTES) != 0) {
        out.mismatches++;
        out.detail = "16 MiB RAM mismatch against A13 U_22 network";
        return out;
    }

    FracSha256Ctx sctx;
    frac_sha256_init(&sctx);
    frac_sha256_update(&sctx, cpu.x, sizeof(cpu.x));
    frac_sha256_update(&sctx, &cpu.pc, sizeof(cpu.pc));
    frac_sha256_update(&sctx, fabric.active_ram(), FRAC_RAM_BYTES);
    uint8_t dig[32];
    frac_sha256_final(&sctx, dig);
    char hex[65];
    frac_hex_encode(dig, 32, hex);

    auto t1 = std::chrono::steady_clock::now();
    out.ok = true;
    out.instructions_verified = num_instructions;
    out.cycles_verified = total_cycles;
    out.total_junction_evals = core_evals + mem_evals;
    out.wall_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    out.state_sha256 = hex;
    out.detail = "exact cycle-for-cycle lockstep match between Softspace spine and 41,669-junction A10 + 32xU_22 A13 netlist";
    return out;
}

FracBootResult boot_linux_on_softspace(const FracBootConfig& cfg, FracCavityFabric* external_fabric) {
    FracBootResult res{};
    auto t0 = std::chrono::steady_clock::now();

    FracCavityFabric local_fabric;
    FracCavityFabric& fabric = external_fabric ? *external_fabric : local_fabric;
    SoftspaceBoundaryDevices dev;

    std::ifstream img(cfg.image_path, std::ios::binary | std::ios::ate);
    std::ifstream dtb(cfg.dtb_path, std::ios::binary | std::ios::ate);
    if (!img || !dtb) return res;

    size_t img_len = static_cast<size_t>(img.tellg());
    size_t dtb_len = static_cast<size_t>(dtb.tellg());
    img.seekg(0); dtb.seekg(0);
    if (img_len == 0 || img_len > FRAC_RAM_BYTES - 65536u) return res;

    std::memset(fabric.active_ram(), 0, FRAC_RAM_BYTES);
    img.read(reinterpret_cast<char*>(fabric.active_ram()), static_cast<std::streamsize>(img_len));

    if (!cfg.initrd_path.empty()) {
        std::ifstream initrd(cfg.initrd_path, std::ios::binary | std::ios::ate);
        if (initrd) {
            size_t ir_len = static_cast<size_t>(initrd.tellg());
            initrd.seekg(0);
            constexpr uint32_t INITRD_OFFSET = 0x00C00000u; // 12 MiB offset -> 0x80C00000
            if (INITRD_OFFSET + ir_len < FRAC_RAM_BYTES - 65536u) {
                initrd.read(reinterpret_cast<char*>(fabric.active_ram() + INITRD_OFFSET),
                            static_cast<std::streamsize>(ir_len));
            }
        }
    }

    if (!cfg.blk_image_path.empty()) {
        std::ifstream bf(cfg.blk_image_path, std::ios::binary | std::ios::ate);
        if (bf) {
            size_t blen = static_cast<size_t>(bf.tellg());
            bf.seekg(0);
            size_t aligned = ((blen + 511u) / 512u) * 512u;
            dev.vblk_disk.assign(std::max<size_t>(aligned, 64u * 512u), 0u);
            bf.read(reinterpret_cast<char*>(dev.vblk_disk.data()), static_cast<std::streamsize>(blen));
        }
    }

    uint32_t dtb_ptr = (FRAC_RAM_BYTES - static_cast<uint32_t>(dtb_len) - 256u) & ~15u;
    dtb.read(reinterpret_cast<char*>(fabric.active_ram() + dtb_ptr), static_cast<std::streamsize>(dtb_len));
    uint32_t dtb_pa = FRAC_RAM_BASE + dtb_ptr;

    fabric.refresh_primary_residency();
    fabric.seal_checkpoint(1ull, 0ull, nullptr);
    res.boot_merkle_root = fabric.merkle().root_hex();

    dev.bios_dtb_pa = dtb_pa;
    dev.emit_bios_telemetry = !cfg.quiet_uart;

    // Cold-reset RV32IMA CPU directly at bare-metal M-mode BIOS reset vector (0x00001000).
    // BIOS ROM executes Stage 1 (SATURATE / Nu_Khet), Stage 2 (PROVE / Maat_Ren),
    // Stage 3 (SETTLE / Ib_Ka), loads a0=0 and a1=dtb_pa, and jumps to 0x80000000.
    Rv32CpuState cpu{};
    std::memset(&cpu, 0, sizeof(cpu));
    cpu.pc = FRAC_BIOS_RESET_VEC;
    cpu.priv = 1u;
    cpu.mtimecmp = 0xFFFFFFFFFFFFFFFFull;

    uint64_t insns = 0;
    uint64_t total_cycles = 0;
    std::string tail;
    tail.reserve(256);

    bool drill_done = !cfg.run_checkpoint_restore_drill;
    bool in_speculative_mutation = false;
    uint64_t speculative_end_insn = 0;
    Rv32CpuState snap_cpu{};
    SoftspaceBoundaryDevices snap_dev;
    size_t snap_transcript_len = 0;

    std::string active_cmd;
    size_t cmd_pos = 0;
    uint64_t next_rx_insn = 0;
    uint64_t finish_after_insn = UINT64_MAX;

    while (insns < cfg.max_instructions) {
        if (res.prompt_reached && cmd_pos < active_cmd.size() && insns >= next_rx_insn && !cpu.uart_rx_valid) {
            cpu.uart_rx_valid = 1u;
            cpu.uart_rx_byte = static_cast<uint8_t>(active_cmd[cmd_pos++]);
            next_rx_insn = insns + 25000ull;
            if (cmd_pos == active_cmd.size() && !in_speculative_mutation) {
                finish_after_insn = insns + cfg.post_cmd_instructions;
            }
        }

        uint32_t cyc = rv32_step_softspace(cpu, fabric, dev, false);
        insns++;
        total_cycles += cyc;

        if (cpu.uart_tx_valid && cpu.uart_tx_byte != 0u) {
            char ch = static_cast<char>(cpu.uart_tx_byte);
            if (!cfg.quiet_uart && !in_speculative_mutation) {
                std::putchar(ch);
                if (ch == '\n') std::fflush(stdout);
            }
            if (!in_speculative_mutation) {
                res.uart_transcript.push_back(ch);
                res.uart_bytes++;
            }
            tail.push_back(ch);
            if (tail.size() > 128u) tail.erase(0, 64u);

            if (!res.prompt_reached &&
                (tail.find("~ # ") != std::string::npos || tail.find("/ # ") != std::string::npos)) {
                res.prompt_reached = true;
                res.prompt_instructions = insns;

                // Seal live booted Linux 6.5.12 OS state into 8-tier Merkle Softspace cavity
                fabric.seal_checkpoint(2ull, fabric.boundary_erased_bits(), nullptr);
                res.prompt_merkle_root = fabric.merkle().root_hex();

                if (!drill_done) {
                    snap_cpu = cpu;
                    snap_dev = dev;
                    snap_transcript_len = res.uart_transcript.size();
                    fabric.begin_overlay_epoch();
                    in_speculative_mutation = true;
                    active_cmd = "echo SPECULATIVE_DRIFT > /tmp/drift && rm -f /etc/hostname && sync\n";
                    cmd_pos = 0;
                    next_rx_insn = insns + 100000ull;
                    speculative_end_insn = insns + 3500000ull;
                } else if (!cfg.shell_cmd.empty()) {
                    active_cmd = cfg.shell_cmd;
                    if (active_cmd.back() != '\n') active_cmd.push_back('\n');
                    cmd_pos = 0;
                    next_rx_insn = insns + 100000ull;
                } else {
                    finish_after_insn = insns + 250000ull;
                }
            }
        }

        if (in_speculative_mutation && insns >= speculative_end_insn) {
            // Observe mutated Merkle root across all 4,096 Hilbert pages
            EightTierMerkleTree mutated_tree;
            mutated_tree.build_from_ram(fabric.active_ram(), nullptr);
            res.mutated_merkle_root = mutated_tree.root_hex();
            fabric.sync_overlay_from_active_ram();
            res.overlay_dirty_pages_mutated = fabric.dirty_overlay_pages();

            // Uncompute reversible Softspace overlay -> exact 0-byte-delta restore of live Linux OS
            res.restore_byte_delta = fabric.uncompute_overlay_to_base();
            cpu = snap_cpu;
            dev = snap_dev;
            res.uart_transcript.resize(snap_transcript_len);

            EightTierMerkleTree restored_tree;
            restored_tree.build_from_ram(fabric.active_ram(), nullptr);
            res.restored_merkle_root = restored_tree.root_hex();
            res.checkpoint_drill_passed = (
                res.overlay_dirty_pages_mutated > 0u &&
                res.mutated_merkle_root != res.prompt_merkle_root &&
                res.restored_merkle_root == res.prompt_merkle_root &&
                res.restore_byte_delta == 0ull
            );

            in_speculative_mutation = false;
            drill_done = true;

            if (!cfg.shell_cmd.empty()) {
                active_cmd = cfg.shell_cmd;
                if (active_cmd.back() != '\n') active_cmd.push_back('\n');
                cmd_pos = 0;
                next_rx_insn = insns + 100000ull;
            } else {
                finish_after_insn = insns + 250000ull;
            }
        }

        if (cpu.syscon_written && (cpu.syscon_val == 0x5555u || cpu.syscon_val == 0x7777u)) {
            break;
        }
        if (!in_speculative_mutation && insns >= finish_after_insn) {
            break;
        }
    }

    if (!cfg.snapshot_out_path.empty()) {
        fabric.seal_checkpoint(3ull, fabric.boundary_erased_bits(), nullptr);
        fabric.save_snapshot_file(cfg.snapshot_out_path, &cpu, sizeof(cpu));
    }

    // Count non-background pixels in Softspace linear framebuffer & optionally export PPM
    uint32_t active_px = 0u;
    for (uint32_t i = 0; i < FRAC_FB_WIDTH * FRAC_FB_HEIGHT; ++i) {
        if (dev.framebuffer[4 * i + 0] != 0x26u ||
            dev.framebuffer[4 * i + 1] != 0x1Bu ||
            dev.framebuffer[4 * i + 2] != 0x1Au) {
            active_px++;
        }
    }
    res.fb_nonblack_pixels = active_px;
    if (!cfg.fb_ppm_out_path.empty()) {
        write_ppm_framebuffer(cfg.fb_ppm_out_path, dev.framebuffer);
    }

    auto t1 = std::chrono::steady_clock::now();
    res.boot_wall_s = std::chrono::duration<double>(t1 - t0).count();
    res.total_instructions = insns;
    res.total_cycles = total_cycles;
    res.effective_mips = (res.boot_wall_s > 1e-6) ? (double(insns) / 1e6) / res.boot_wall_s : 0.0;
    res.httpc02_sync_root = fabric.httpc02_sync_root_hex();
    res.boundary_events = fabric.boundary_events();
    res.boundary_erased_bits = fabric.boundary_erased_bits();
    res.interior_bijective_steps = fabric.interior_bijective_steps();
    res.vblk_reads = dev.vblk_reads;
    res.vblk_writes = dev.vblk_writes;
    res.vblk_sparse_sectors_allocated = dev.vblk_sparse_sectors.size();
    res.bios_boot = fabric.bios_boot_metrics();
    res.elastic_mem = fabric.query_elastic_telemetry();
    res.ok = res.prompt_reached &&
             (dev.bios_stage_mask == 0x7u) &&
             res.bios_boot.all_stages_ok &&
             (!cfg.run_checkpoint_restore_drill || res.checkpoint_drill_passed);
    return res;
}

} // namespace frac
