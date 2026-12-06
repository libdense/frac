#ifndef FRAC_RV32_SPINE_H
#define FRAC_RV32_SPINE_H

// ============================================================================
// frac_rv32_spine.h — RV32IMA + Zicsr + Zicntr Execution Spine over Softspace
//                     Cavities & Declared Boundary Cut B (UART, VirtIO-Blk,
//                     Linear Framebuffer, CLINT, SYSCON, Co-Rotating HTTPC02)
// ============================================================================

#include "frac_cavity.h"
#include <cstdint>
#include <string>
#include <vector>

namespace frac {

// Declared Softspace Boundary Cut B & RV32 BIOS Firmware Map
static constexpr uint32_t FRAC_BIOS_RESET_VEC     = 0x00001000u; // Bare-metal RV32 M-mode BIOS ROM
static constexpr uint32_t FRAC_BIOS_ROM_BYTES     = 64u;
static constexpr uint32_t FRAC_MMIO_UART_BASE     = 0x10000000u; // 16550A console
static constexpr uint32_t FRAC_MMIO_VBLK_BASE     = 0x10001000u; // VirtIO-MMIO Softspace Block
static constexpr uint32_t FRAC_MMIO_VGPU_BASE     = 0x10002000u; // Softspace Framebuffer Control
static constexpr uint32_t FRAC_MMIO_HTTPC02_BASE  = 0x10003000u; // Co-rotating HTTPC02 Rotor
static constexpr uint32_t FRAC_MMIO_CAVITY_BASE   = 0x10004000u; // Softspace Cavity Seal/Overlay MMIO
static constexpr uint32_t FRAC_MMIO_CLINT_BASE    = 0x11000000u; // RISC-V CLINT Timer
static constexpr uint32_t FRAC_MMIO_SYSCON_ADDR   = 0x11100000u; // SYSCON Poweroff/Reboot
static constexpr uint32_t FRAC_FB_PADDR_BASE      = 0x12000000u; // Linear XRGB8888 Scanout Aperture
static constexpr uint32_t FRAC_FB_WIDTH           = 320u;
static constexpr uint32_t FRAC_FB_HEIGHT          = 200u;
static constexpr uint32_t FRAC_FB_BYTES           = FRAC_FB_WIDTH * FRAC_FB_HEIGHT * 4u; // 256,000 B

struct Rv32CpuState {
    uint32_t x[32]{};
    uint32_t pc = FRAC_RAM_BASE;
    uint8_t  priv = 1u; // 1 = M-mode, 0 = U-mode
    uint8_t  wfi = 0u;
    uint8_t  msip = 0u;
    uint8_t  lr_valid = 0u;
    uint32_t lr_addr = 0u;
    uint32_t mstatus = 0u;
    uint32_t mie = 0u;
    uint32_t mtvec = 0u;
    uint32_t mcounteren = 0u;
    uint32_t mcountinhibit = 0u;
    uint32_t mscratch = 0u;
    uint32_t mepc = 0u;
    uint32_t mcause = 0u;
    uint32_t mtval = 0u;
    uint64_t mcycle = 0ull;
    uint64_t minstret = 0ull;
    uint64_t mtime = 0ull;
    uint64_t mtimecmp = 0xFFFFFFFFFFFFFFFFull;
    uint8_t  ext_meip = 0u;
    uint8_t  uart_ier = 0u;
    uint8_t  uart_lcr = 0u;
    uint8_t  uart_mcr = 0u;
    uint8_t  uart_scr = 0u;
    uint8_t  uart_rx_valid = 0u;
    uint8_t  uart_rx_byte = 0u;
    uint8_t  uart_tx_valid = 0u;
    uint8_t  uart_tx_byte = 0u;
    uint32_t syscon_val = 0u;
    uint8_t  syscon_written = 0u;
};

struct A10LockstepAudit {
    bool        ok = false;
    uint64_t    instructions_verified = 0;
    uint64_t    cycles_verified = 0;
    uint32_t    core_junctions = 41669u;
    uint64_t    ram_junctions = 671088512ull;
    uint64_t    total_junction_evals = 0;
    uint32_t    mismatches = 0;
    double      wall_ms = 0.0;
    std::string state_sha256;
    std::string detail;
};

struct FracBootConfig {
    std::string image_path;
    std::string dtb_path;
    std::string initrd_path;
    std::string blk_image_path;
    std::string shell_cmd;
    std::string snapshot_out_path;
    std::string fb_ppm_out_path;
    uint64_t    max_instructions = 85000000ull;
    uint64_t    post_cmd_instructions = 14000000ull;
    bool        quiet_uart = false;
    bool        run_checkpoint_restore_drill = false;
};

struct FracBootResult {
    bool        ok = false;
    bool        prompt_reached = false;
    uint64_t    prompt_instructions = 0;
    uint64_t    total_instructions = 0;
    uint64_t    total_cycles = 0;
    double      boot_wall_s = 0.0;
    double      effective_mips = 0.0;
    uint64_t    uart_bytes = 0;
    std::string uart_transcript;
    std::string boot_merkle_root;
    std::string prompt_merkle_root;
    std::string mutated_merkle_root;
    std::string restored_merkle_root;
    std::string httpc02_sync_root;
    uint64_t    boundary_events = 0;
    uint64_t    boundary_erased_bits = 0;
    uint64_t    interior_bijective_steps = 0;
    uint32_t    overlay_dirty_pages_mutated = 0;
    uint64_t    restore_byte_delta = 0;
    bool        checkpoint_drill_passed = false;
    uint32_t    fb_nonblack_pixels = 0;
    uint64_t    vblk_reads = 0;
    uint64_t    vblk_writes = 0;
    uint64_t    vblk_sparse_sectors_allocated = 0;
    BiosBootPipelineMetrics bios_boot;
    ElasticCavityTelemetry  elastic_mem;
};

struct FracElfRunConfig {
    std::string              elf_path;
    std::vector<std::string> args;
    uint64_t                 max_instructions = 1500000000ull;
    bool                     quiet_stdout = false;
    // Optional mid-execution reversible checkpoint/mutate/restore trigger
    // Triggered when guest writes to stdout matching `checkpoint_on_stdout_substr`
    std::string              checkpoint_on_stdout_substr;
    uint64_t                 speculative_branch_insns = 0;
    uint32_t                 metal_depth_D = 16u;
    bool                     verify_metal_on_checkpoint = false;
};

struct FracElfRunResult {
    bool              ok = false;
    int32_t           exit_code = -1;
    uint64_t          total_instructions = 0;
    uint64_t          total_syscalls = 0;
    uint64_t          boundary_erased_bits = 0;
    uint64_t          interior_bijective_steps = 0;
    double            wall_ms = 0.0;
    std::string       stdout_text;
    std::string       initial_merkle_root;
    std::string       final_merkle_root;
    std::string       httpc02_sync_root;

    // Reversible KV-cache / heap depth checkpoint-mutate-restore proof
    bool              reversible_branch_tested = false;
    uint64_t          checkpoint_instruction = 0;
    std::string       checkpoint_merkle_root;
    std::string       speculative_mutated_merkle_root;
    std::string       restored_merkle_root;
    uint32_t          speculative_dirty_pages = 0;
    uint64_t          restore_byte_delta = 0;
    bool              cpu_state_bit_exact_restored = false;
    std::string       speculative_branch_stdout;
    std::string       resumed_canonical_stdout;
    MetalBenchMetrics metal_checkpoint_metrics;
};

// Theorem A10/A13 41,669-junction + 671,088,512-junction Cold Linux Boot Lockstep Audit
A10LockstepAudit run_a10_a13_linux_lockstep(
    const std::string& image_path,
    const std::string& dtb_path,
    uint64_t num_instructions
);

// Native Linux 6.5.12 Cold Boot on Softspace Cavities
FracBootResult boot_linux_on_softspace(const FracBootConfig& cfg, FracCavityFabric* external_fabric = nullptr);

// Native Unmodified RV32IMA Linux ELF32 Execution over Softspace Cavities
FracElfRunResult run_elf_on_softspace(const FracElfRunConfig& cfg);

} // namespace frac

#endif // FRAC_RV32_SPINE_H
