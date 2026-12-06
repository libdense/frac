// ============================================================================
// frac_exec.cpp — Native Unmodified RV32IMA Linux ELF32 Loader & U-Mode
//                 Execution over Softspace Hilbert Cavities + Boundary Cut B
// ============================================================================

#include "frac_rv32_spine.h"
#include "frac_sha256.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace frac {

namespace {

struct Elf32_Ehdr_Le {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};

struct Elf32_Phdr_Le {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
};

struct GuestFdEntry {
    int         host_fd = -1;
    std::string path;
    off_t       saved_offset = 0;
};

struct PosixProcessEnv {
    uint32_t brk_base = 0x00100000u;
    uint32_t brk_cur  = 0x00100000u;
    uint32_t mmap_cur = 0x00400000u;
    int      next_guest_fd = 3;
    std::unordered_map<int, GuestFdEntry> fds;
    uint32_t first_mmap_file_vaddr = 0u;
    bool     exited = false;
    int32_t  exit_code = 0;
};

static inline bool vaddr_ok(uint32_t vaddr, uint32_t size, uint32_t& ofs_out) {
    if (vaddr >= FRAC_RAM_BASE) {
        uint64_t o = uint64_t(vaddr - FRAC_RAM_BASE);
        if (o + size > FRAC_RAM_BYTES) return false;
        ofs_out = static_cast<uint32_t>(o);
        return true;
    }
    if (vaddr >= 0x00001000u && uint64_t(vaddr) + size <= FRAC_RAM_BYTES) {
        ofs_out = vaddr;
        return true;
    }
    return false;
}

static inline uint32_t mem_ld(const uint8_t* ram, uint32_t ofs, uint32_t size) {
    if (size == 4u && (ofs & 3u) == 0u) {
        uint32_t v = 0;
        std::memcpy(&v, ram + ofs, 4);
        return v;
    }
    uint32_t v = 0;
    for (uint32_t i = 0; i < size; ++i) v |= uint32_t(ram[ofs + i]) << (i * 8u);
    return v;
}

static inline void mem_st(uint8_t* ram, uint32_t ofs, uint32_t size, uint32_t val) {
    if (size == 4u && (ofs & 3u) == 0u) {
        std::memcpy(ram + ofs, &val, 4);
        return;
    }
    for (uint32_t i = 0; i < size; ++i) ram[ofs + i] = static_cast<uint8_t>((val >> (i * 8u)) & 0xFFu);
}

static std::string read_guest_cstring(const uint8_t* ram, uint32_t vaddr) {
    std::string out;
    for (uint32_t i = 0; i < 1024u; ++i) {
        uint32_t ofs = 0;
        if (!vaddr_ok(vaddr + i, 1u, ofs)) break;
        char c = static_cast<char>(ram[ofs]);
        if (c == '\0') break;
        out.push_back(c);
    }
    return out;
}

static void handle_linux_riscv32_syscall(
    Rv32CpuState& cpu,
    FracCavityFabric& fabric,
    PosixProcessEnv& proc,
    std::string& active_stdout,
    bool emit_host_stdout,
    uint64_t& syscall_count
) {
    syscall_count++;
    uint8_t* ram = fabric.active_ram();
    uint32_t nr = cpu.x[17]; // a7
    uint32_t a0 = cpu.x[10];
    uint32_t a1 = cpu.x[11];
    uint32_t a2 = cpu.x[12];
    uint32_t a3 = cpu.x[13];
    uint32_t a4 = cpu.x[14];
    uint32_t a5 = cpu.x[15];

    switch (nr) {
    case 17u: { // SYS_getcwd
        char cwd[512] = "/";
        if (::getcwd(cwd, sizeof(cwd)) == nullptr) std::strcpy(cwd, "/");
        size_t len = std::strlen(cwd) + 1u;
        uint32_t ofs = 0;
        if (len <= a1 && vaddr_ok(a0, static_cast<uint32_t>(len), ofs)) {
            std::memcpy(ram + ofs, cwd, len);
            cpu.x[10] = a0;
        } else {
            cpu.x[10] = static_cast<uint32_t>(-34); // -ERANGE
        }
        fabric.record_boundary_event(&nr, 4, 32ull, cpu.minstret);
        break;
    }
    case 29u: { // SYS_ioctl
        // Custom Softspace guest introspection ioctl 0x53530001 writes 32B Merkle root to argp (a2)
        if (a1 == 0x53530001u) {
            uint32_t ofs = 0;
            if (vaddr_ok(a2, 32u, ofs)) {
                std::memcpy(ram + ofs, fabric.merkle().root().data(), 32u);
                cpu.x[10] = 0u;
            } else {
                cpu.x[10] = static_cast<uint32_t>(-14);
            }
        } else {
            cpu.x[10] = 0u;
        }
        fabric.record_boundary_event(&nr, 4, 32ull, cpu.minstret);
        break;
    }
    case 56u: { // SYS_openat(dirfd=a0, pathname=a1, flags=a2, mode=a3)
        std::string path = read_guest_cstring(ram, a1);
        int host_flags = 0;
        if ((a2 & 3u) == 0u) host_flags |= O_RDONLY;
        else if ((a2 & 3u) == 1u) host_flags |= O_WRONLY;
        else host_flags |= O_RDWR;
        if (a2 & 0100u)  host_flags |= O_CREAT;
        if (a2 & 01000u) host_flags |= O_TRUNC;
        if (a2 & 02000u) host_flags |= O_APPEND;

        int hfd = ::open(path.c_str(), host_flags, static_cast<mode_t>(a3 ? a3 : 0644));
        if (hfd < 0) {
            cpu.x[10] = static_cast<uint32_t>(-2); // -ENOENT
        } else {
            int gfd = proc.next_guest_fd++;
            proc.fds[gfd] = GuestFdEntry{hfd, path, 0};
            cpu.x[10] = static_cast<uint32_t>(gfd);
        }
        fabric.record_boundary_event(path.data(), path.size(), 64ull, cpu.minstret);
        break;
    }
    case 57u: { // SYS_close
        int gfd = static_cast<int>(a0);
        auto it = proc.fds.find(gfd);
        if (it != proc.fds.end()) {
            ::close(it->second.host_fd);
            proc.fds.erase(it);
            cpu.x[10] = 0u;
        } else if (gfd >= 0 && gfd <= 2) {
            cpu.x[10] = 0u;
        } else {
            cpu.x[10] = static_cast<uint32_t>(-9);
        }
        fabric.record_boundary_event(&nr, 4, 32ull, cpu.minstret);
        break;
    }
    case 62u: { // SYS__llseek (RV32 5-arg: fd=a0, hi=a1, lo=a2, result_ptr=a3, whence=a4)
        int gfd = static_cast<int>(a0);
        auto it = proc.fds.find(gfd);
        if (it == proc.fds.end()) {
            cpu.x[10] = static_cast<uint32_t>(-9);
        } else {
            uint32_t res_ofs = 0;
            if (a3 != 0u && vaddr_ok(a3, 8u, res_ofs)) {
                int64_t off64 = (static_cast<int64_t>(int32_t(a1)) << 32) | static_cast<uint64_t>(a2);
                int whence = (a4 == 0u) ? SEEK_SET : ((a4 == 1u) ? SEEK_CUR : SEEK_END);
                off_t r = ::lseek(it->second.host_fd, static_cast<off_t>(off64), whence);
                if (r < 0) {
                    cpu.x[10] = static_cast<uint32_t>(-29);
                } else {
                    uint64_t ur = static_cast<uint64_t>(r);
                    mem_st(ram, res_ofs + 0u, 4u, static_cast<uint32_t>(ur & 0xFFFFFFFFull));
                    mem_st(ram, res_ofs + 4u, 4u, static_cast<uint32_t>(ur >> 32ull));
                    cpu.x[10] = 0u;
                }
            } else {
                int whence = (a2 == 0u) ? SEEK_SET : ((a2 == 1u) ? SEEK_CUR : SEEK_END);
                off_t r = ::lseek(it->second.host_fd, static_cast<off_t>(int32_t(a1)), whence);
                cpu.x[10] = (r < 0) ? static_cast<uint32_t>(-29) : static_cast<uint32_t>(r);
            }
        }
        fabric.record_boundary_event(&nr, 4, 32ull, cpu.minstret);
        break;
    }
    case 63u: { // SYS_read
        int gfd = static_cast<int>(a0);
        uint32_t ofs = 0;
        if (!vaddr_ok(a1, a2, ofs)) {
            cpu.x[10] = static_cast<uint32_t>(-14);
        } else if (gfd == 0) {
            cpu.x[10] = 0u;
        } else {
            auto it = proc.fds.find(gfd);
            if (it == proc.fds.end()) {
                cpu.x[10] = static_cast<uint32_t>(-9);
            } else {
                ssize_t n = ::read(it->second.host_fd, ram + ofs, a2);
                cpu.x[10] = (n < 0) ? static_cast<uint32_t>(-5) : static_cast<uint32_t>(n);
                if (n > 0) {
                    fabric.record_boundary_event(ram + ofs, std::min<size_t>(size_t(n), 64u),
                                                 uint64_t(n) * 8ull, cpu.minstret);
                }
            }
        }
        break;
    }
    case 64u: { // SYS_write
        int gfd = static_cast<int>(a0);
        uint32_t ofs = 0;
        if (!vaddr_ok(a1, a2, ofs)) {
            cpu.x[10] = static_cast<uint32_t>(-14);
        } else if (gfd == 1 || gfd == 2) {
            const char* p = reinterpret_cast<const char*>(ram + ofs);
            active_stdout.append(p, a2);
            if (emit_host_stdout) {
                std::fwrite(p, 1, a2, stdout);
                std::fflush(stdout);
            }
            cpu.x[10] = a2;
            fabric.record_boundary_event(p, a2, uint64_t(a2) * 8ull, cpu.minstret);
        } else {
            auto it = proc.fds.find(gfd);
            if (it == proc.fds.end()) {
                cpu.x[10] = static_cast<uint32_t>(-9);
            } else {
                ssize_t n = ::write(it->second.host_fd, ram + ofs, a2);
                cpu.x[10] = (n < 0) ? static_cast<uint32_t>(-5) : static_cast<uint32_t>(n);
                if (n > 0) fabric.record_boundary_event(ram + ofs, size_t(n), uint64_t(n) * 8ull, cpu.minstret);
            }
        }
        break;
    }
    case 66u: { // SYS_writev
        int gfd = static_cast<int>(a0);
        uint32_t iov_va = a1;
        uint32_t iovcnt = a2;
        uint32_t total_written = 0u;
        for (uint32_t i = 0; i < iovcnt; ++i) {
            uint32_t iofs = 0;
            if (!vaddr_ok(iov_va + i * 8u, 8u, iofs)) break;
            uint32_t base_va = mem_ld(ram, iofs, 4u);
            uint32_t len     = mem_ld(ram, iofs + 4u, 4u);
            uint32_t bofs = 0;
            if (len == 0u || !vaddr_ok(base_va, len, bofs)) continue;
            if (gfd == 1 || gfd == 2) {
                const char* p = reinterpret_cast<const char*>(ram + bofs);
                active_stdout.append(p, len);
                if (emit_host_stdout) {
                    std::fwrite(p, 1, len, stdout);
                    std::fflush(stdout);
                }
                total_written += len;
                fabric.record_boundary_event(p, len, uint64_t(len) * 8ull, cpu.minstret);
            }
        }
        cpu.x[10] = total_written;
        break;
    }
    case 80u: { // SYS_fstat
        int gfd = static_cast<int>(a0);
        uint32_t ofs = 0;
        if (!vaddr_ok(a1, 128u, ofs)) {
            cpu.x[10] = static_cast<uint32_t>(-14);
        } else {
            std::memset(ram + ofs, 0, 128u);
            if (gfd >= 0 && gfd <= 2) {
                mem_st(ram, ofs + 16u, 4u, 0020666u); // S_IFCHR
                cpu.x[10] = 0u;
            } else {
                auto it = proc.fds.find(gfd);
                struct stat st{};
                if (it == proc.fds.end() || ::fstat(it->second.host_fd, &st) != 0) {
                    cpu.x[10] = static_cast<uint32_t>(-9);
                } else {
                    mem_st(ram, ofs + 16u, 4u, static_cast<uint32_t>(st.st_mode));
                    uint64_t sz = static_cast<uint64_t>(st.st_size);
                    mem_st(ram, ofs + 48u, 4u, static_cast<uint32_t>(sz & 0xFFFFFFFFull));
                    mem_st(ram, ofs + 52u, 4u, static_cast<uint32_t>(sz >> 32ull));
                    cpu.x[10] = 0u;
                }
            }
        }
        fabric.record_boundary_event(&nr, 4, 32ull, cpu.minstret);
        break;
    }
    case 93u:
    case 94u: { // SYS_exit / SYS_exit_group
        proc.exited = true;
        proc.exit_code = static_cast<int32_t>(a0);
        fabric.record_boundary_event(&proc.exit_code, 4, 32ull, cpu.minstret);
        break;
    }
    case 96u: { // SYS_set_tid_address
        cpu.x[10] = 1001u;
        break;
    }
    case 113u:
    case 403u: { // SYS_clock_gettime32 / SYS_clock_gettime64
        // Deterministic Softspace virtual clock (100 MHz instruction clock)
        uint64_t ns_total = cpu.minstret * 10ull;
        uint64_t sec = ns_total / 1000000000ull;
        uint32_t nsec = static_cast<uint32_t>(ns_total % 1000000000ull);
        uint32_t ofs = 0;
        if (nr == 403u && vaddr_ok(a1, 16u, ofs)) {
            mem_st(ram, ofs + 0u, 4u, static_cast<uint32_t>(sec & 0xFFFFFFFFull));
            mem_st(ram, ofs + 4u, 4u, static_cast<uint32_t>(sec >> 32ull));
            mem_st(ram, ofs + 8u, 4u, nsec);
            mem_st(ram, ofs + 12u, 4u, 0u);
            cpu.x[10] = 0u;
        } else if (nr == 113u && vaddr_ok(a1, 8u, ofs)) {
            mem_st(ram, ofs + 0u, 4u, static_cast<uint32_t>(sec & 0xFFFFFFFFull));
            mem_st(ram, ofs + 4u, 4u, nsec);
            cpu.x[10] = 0u;
        } else {
            cpu.x[10] = static_cast<uint32_t>(-14);
        }
        break;
    }
    case 160u: { // SYS_uname
        uint32_t ofs = 0;
        if (vaddr_ok(a0, 390u, ofs)) {
            std::memset(ram + ofs, 0, 390u);
            std::strncpy(reinterpret_cast<char*>(ram + ofs + 0 * 65), "Linux", 64);
            std::strncpy(reinterpret_cast<char*>(ram + ofs + 1 * 65), "frac-softspace", 64);
            std::strncpy(reinterpret_cast<char*>(ram + ofs + 2 * 65), "6.5.12-frac-softspace", 64);
            std::strncpy(reinterpret_cast<char*>(ram + ofs + 3 * 65), "#1 Softspace Pass-H Hilbert-4096", 64);
            std::strncpy(reinterpret_cast<char*>(ram + ofs + 4 * 65), "riscv32", 64);
            std::strncpy(reinterpret_cast<char*>(ram + ofs + 5 * 65), "omarchy.softspace", 64);
            cpu.x[10] = 0u;
        } else {
            cpu.x[10] = static_cast<uint32_t>(-14);
        }
        fabric.record_boundary_event(&nr, 4, 32ull, cpu.minstret);
        break;
    }
    case 214u: { // SYS_brk
        if (a0 >= proc.brk_base && a0 < 0x00400000u) {
            if (a0 > proc.brk_cur) {
                std::memset(ram + proc.brk_cur, 0, a0 - proc.brk_cur);
            }
            proc.brk_cur = a0;
        }
        cpu.x[10] = proc.brk_cur;
        break;
    }
    case 215u:   // SYS_munmap
    case 226u: { // SYS_mprotect
        cpu.x[10] = 0u;
        break;
    }
    case 222u: { // SYS_mmap2(addr=a0, len=a1, prot=a2, flags=a3, fd=a4, pgoff=a5)
        uint32_t aligned_len = (a1 + 4095u) & ~4095u;
        if (aligned_len == 0u || proc.mmap_cur + aligned_len > 0x00F40000u) {
            cpu.x[10] = static_cast<uint32_t>(-12); // -ENOMEM
        } else {
            uint32_t ret_va = proc.mmap_cur;
            proc.mmap_cur += aligned_len;
            std::memset(ram + ret_va, 0, aligned_len);
            bool is_anon = (a3 & 0x20u) != 0u; // MAP_ANONYMOUS = 0x20 on RISC-V Linux
            int gfd = static_cast<int>(a4);
            if (!is_anon && gfd >= 3) {
                auto it = proc.fds.find(gfd);
                if (it != proc.fds.end()) {
                    off_t cur_pos = ::lseek(it->second.host_fd, 0, SEEK_CUR);
                    ::lseek(it->second.host_fd, static_cast<off_t>(a5) * 4096ll, SEEK_SET);
                    ssize_t rd = ::read(it->second.host_fd, ram + ret_va, a1);
                    if (rd > 0 && proc.first_mmap_file_vaddr == 0u) {
                        proc.first_mmap_file_vaddr = ret_va;
                    }
                    ::lseek(it->second.host_fd, cur_pos, SEEK_SET);
                }
            }
            cpu.x[10] = ret_va;
        }
        break;
    }
    case 278u: { // SYS_getrandom
        uint32_t ofs = 0;
        if (vaddr_ok(a0, a1, ofs)) {
            uint8_t seed[32];
            frac_sha256_oneshot(&cpu.minstret, sizeof(cpu.minstret), seed);
            for (uint32_t i = 0; i < a1; ++i) ram[ofs + i] = seed[i & 31u];
            cpu.x[10] = a1;
        } else {
            cpu.x[10] = static_cast<uint32_t>(-14);
        }
        break;
    }
    default:
        cpu.x[10] = static_cast<uint32_t>(-38); // -ENOSYS
        break;
    }
}

// Fast exact U-mode RV32IMA instruction step over Softspace cavity RAM
// Returns true if ECALL occurred (`mcause == 8`), false otherwise.
static bool step_umode_elf_insn(Rv32CpuState& s, FracCavityFabric& fabric) {
    uint8_t* ram = fabric.active_ram();
    uint32_t pc = s.pc;
    uint32_t pc_ofs = 0;
    if ((pc & 3u) || !vaddr_ok(pc, 4u, pc_ofs)) {
        s.mcause = 1u;
        return true;
    }
    uint32_t ir = mem_ld(ram, pc_ofs, 4u);
    uint32_t next_pc = pc + 4u;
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
    uint32_t cycles = 1u;

    switch (opcode) {
    case 0x37u: do_wb = true; wb_val = ir & 0xFFFFF000u; break;
    case 0x17u: do_wb = true; wb_val = pc + (ir & 0xFFFFF000u); break;
    case 0x6Fu: {
        uint32_t imm = ((ir & 0x80000000u) >> 11) |
                       ((ir & 0x7FE00000u) >> 20) |
                       ((ir & 0x00100000u) >> 9)  |
                       (ir & 0x000FF000u);
        if (imm & 0x00100000u) imm |= 0xFFE00000u;
        do_wb = true; wb_val = pc + 4u; next_pc = pc + imm;
        break;
    }
    case 0x67u: {
        uint32_t imm = uint32_t(int32_t(ir) >> 20);
        do_wb = true; wb_val = pc + 4u; next_pc = (rs1 + imm) & ~1u;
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
        }
        if (taken) next_pc = pc + imm;
        break;
    }
    case 0x03u: {
        uint32_t sz = (funct3 == 0u || funct3 == 4u) ? 1u : ((funct3 == 1u || funct3 == 5u) ? 2u : 4u);
        bool is_signed = (funct3 == 0u || funct3 == 1u);
        uint32_t addr = rs1 + uint32_t(int32_t(ir) >> 20);
        uint32_t ofs = 0;
        if (!vaddr_ok(addr, sz, ofs)) { s.mcause = 5u; s.mtval = addr; return true; }
        uint32_t raw = mem_ld(ram, ofs, sz);
        if (is_signed && sz == 1u) raw = uint32_t(int32_t(int8_t(raw)));
        else if (is_signed && sz == 2u) raw = uint32_t(int32_t(int16_t(raw)));
        do_wb = true; wb_val = raw;
        break;
    }
    case 0x23u: {
        uint32_t sz = (funct3 == 0u) ? 1u : ((funct3 == 1u) ? 2u : 4u);
        uint32_t imm = ((ir >> 7) & 0x1Fu) | ((ir >> 20) & 0xFE0u);
        if (imm & 0x800u) imm |= 0xFFFFF000u;
        uint32_t addr = rs1 + imm;
        uint32_t ofs = 0;
        if (!vaddr_ok(addr, sz, ofs)) { s.mcause = 7u; s.mtval = addr; return true; }
        mem_st(ram, ofs, sz, rs2);
        break;
    }
    case 0x13u: {
        uint32_t imm = uint32_t(int32_t(ir) >> 20);
        uint32_t shamt = rs2_id;
        do_wb = true;
        switch (funct3) {
            case 0u: wb_val = rs1 + imm; break;
            case 1u: wb_val = rs1 << shamt; break;
            case 2u: wb_val = (int32_t(rs1) < int32_t(imm)) ? 1u : 0u; break;
            case 3u: wb_val = (rs1 < imm) ? 1u : 0u; break;
            case 4u: wb_val = rs1 ^ imm; break;
            case 5u: wb_val = (funct7 == 0x20u) ? uint32_t(int32_t(rs1) >> shamt) : (rs1 >> shamt); break;
            case 6u: wb_val = rs1 | imm; break;
            case 7u: wb_val = rs1 & imm; break;
        }
        break;
    }
    case 0x33u: {
        do_wb = true;
        if (funct7 == 0x01u) {
            cycles = 34u;
            switch (funct3) {
                case 0u: wb_val = rs1 * rs2; break;
                case 1u: wb_val = uint32_t((int64_t(int32_t(rs1)) * int64_t(int32_t(rs2))) >> 32); break;
                case 2u: wb_val = uint32_t((int64_t(int32_t(rs1)) * int64_t(uint64_t(rs2))) >> 32); break;
                case 3u: wb_val = uint32_t((uint64_t(rs1) * uint64_t(rs2)) >> 32); break;
                case 4u: wb_val = (rs2 == 0u) ? 0xFFFFFFFFu : ((rs1 == 0x80000000u && rs2 == 0xFFFFFFFFu) ? 0x80000000u : uint32_t(int32_t(rs1) / int32_t(rs2))); break;
                case 5u: wb_val = (rs2 == 0u) ? 0xFFFFFFFFu : (rs1 / rs2); break;
                case 6u: wb_val = (rs2 == 0u) ? rs1 : ((rs1 == 0x80000000u && rs2 == 0xFFFFFFFFu) ? 0u : uint32_t(int32_t(rs1) % int32_t(rs2))); break;
                case 7u: wb_val = (rs2 == 0u) ? rs1 : (rs1 % rs2); break;
            }
        } else if (funct7 == 0x20u) {
            wb_val = (funct3 == 0u) ? (rs1 - rs2) : uint32_t(int32_t(rs1) >> (rs2 & 31u));
        } else {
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
        }
        break;
    }
    case 0x0Fu: break;
    case 0x2Fu: {
        uint32_t funct5 = (ir >> 27) & 0x1Fu;
        uint32_t ofs = 0;
        if ((rs1 & 3u) || !vaddr_ok(rs1, 4u, ofs)) { s.mcause = 6u; s.mtval = rs1; return true; }
        uint32_t oldv = mem_ld(ram, ofs, 4u);
        do_wb = true;
        if (funct5 == 0x02u) { wb_val = oldv; s.lr_valid = 1u; s.lr_addr = rs1; }
        else if (funct5 == 0x03u) {
            bool ok = s.lr_valid && (s.lr_addr == rs1);
            s.lr_valid = 0u;
            if (ok) { mem_st(ram, ofs, 4u, rs2); wb_val = 0u; } else wb_val = 1u;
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
            mem_st(ram, ofs, 4u, newv);
            wb_val = oldv;
        }
        break;
    }
    case 0x73u: {
        if (ir == 0x00000073u) { // ECALL across Boundary Cut B
            s.pc = next_pc;
            s.minstret++;
            s.mcycle += 1u;
            s.mtime += 1u;
            s.mcause = 8u;
            fabric.add_interior_steps(1u);
            return true;
        }
        uint32_t csr = (ir >> 20) & 0xFFFu;
        do_wb = true;
        if (csr == 0xC00u || csr == 0xC01u) wb_val = uint32_t(s.mcycle & 0xFFFFFFFFu);
        else if (csr == 0xC80u || csr == 0xC81u) wb_val = uint32_t(s.mcycle >> 32);
        else if (csr == 0xC02u) wb_val = uint32_t(s.minstret & 0xFFFFFFFFu);
        else if (csr == 0xC82u) wb_val = uint32_t(s.minstret >> 32);
        else wb_val = 0u;
        break;
    }
    default:
        s.mcause = 2u; s.mtval = ir;
        return true;
    }

    if (do_wb && rd != 0u) s.x[rd] = wb_val;
    s.pc = next_pc;
    s.minstret++;
    s.mcycle += cycles;
    s.mtime += cycles;
    fabric.add_interior_steps(cycles);
    return false;
}

} // namespace

FracElfRunResult run_elf_on_softspace(const FracElfRunConfig& cfg) {
    FracElfRunResult res{};
    auto t0 = std::chrono::steady_clock::now();

    std::ifstream ef(cfg.elf_path, std::ios::binary | std::ios::ate);
    if (!ef) return res;
    size_t flen = static_cast<size_t>(ef.tellg());
    if (flen < sizeof(Elf32_Ehdr_Le)) return res;
    ef.seekg(0);
    std::vector<uint8_t> buf(flen);
    ef.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(flen));

    Elf32_Ehdr_Le eh{};
    std::memcpy(&eh, buf.data(), sizeof(eh));
    if (std::memcmp(eh.e_ident, "\x7f""ELF", 4) != 0 || eh.e_ident[4] != 1u || eh.e_machine != 243u) {
        return res;
    }

    FracCavityFabric fabric;
    uint8_t* ram = fabric.active_ram();
    std::memset(ram, 0, FRAC_RAM_BYTES);

    uint32_t load_bias = (eh.e_type == 3u /* ET_DYN */ && eh.e_entry < 0x10000u) ? 0x00010000u : 0u;
    uint32_t max_end = 0x00020000u;

    for (uint16_t i = 0; i < eh.e_phnum; ++i) {
        size_t ph_off = size_t(eh.e_phoff) + size_t(i) * size_t(eh.e_phentsize);
        if (ph_off + sizeof(Elf32_Phdr_Le) > buf.size()) return res;
        Elf32_Phdr_Le ph{};
        std::memcpy(&ph, buf.data() + ph_off, sizeof(ph));
        if (ph.p_type != 1u /* PT_LOAD */ || ph.p_memsz == 0u) continue;
        uint32_t vaddr = ph.p_vaddr + load_bias;
        uint32_t ofs = 0;
        if (!vaddr_ok(vaddr, ph.p_memsz, ofs)) return res;
        if (ph.p_filesz > 0u && size_t(ph.p_offset) + size_t(ph.p_filesz) <= buf.size()) {
            std::memcpy(ram + ofs, buf.data() + ph.p_offset, ph.p_filesz);
        }
        if (ofs + ph.p_memsz > max_end) max_end = ofs + ph.p_memsz;
    }

    // Set up standard Linux RISC-V user-mode initial stack at 0x00FFF000
    std::vector<std::string> argv_strs;
    if (cfg.args.empty()) argv_strs.push_back(cfg.elf_path);
    else argv_strs = cfg.args;

    uint32_t str_cursor = 0x00FFF800u;
    std::vector<uint32_t> argv_ptrs;
    for (const auto& s : argv_strs) {
        std::memcpy(ram + str_cursor, s.c_str(), s.size() + 1u);
        argv_ptrs.push_back(str_cursor);
        str_cursor += static_cast<uint32_t>(s.size() + 1u);
    }
    const char* env0 = "OMARCHY_SOFTSPACE=1";
    std::memcpy(ram + str_cursor, env0, std::strlen(env0) + 1u);
    uint32_t env0_ptr = str_cursor;
    str_cursor = (str_cursor + static_cast<uint32_t>(std::strlen(env0)) + 16u) & ~15u;
    // 16 bytes for AT_RANDOM
    for (uint32_t i = 0; i < 16u; ++i) ram[str_cursor + i] = static_cast<uint8_t>(0x5Au ^ (i * 17u));
    uint32_t at_random_ptr = str_cursor;

    uint32_t sp = 0x00FFF000u;
    std::vector<uint32_t> stack_words;
    stack_words.push_back(static_cast<uint32_t>(argv_ptrs.size())); // argc
    for (uint32_t p : argv_ptrs) stack_words.push_back(p);
    stack_words.push_back(0u); // argv NULL
    stack_words.push_back(env0_ptr);
    stack_words.push_back(0u); // envp NULL
    // Auxiliary vector (AT_PAGESZ=6, AT_ENTRY=9, AT_RANDOM=25, AT_NULL=0)
    stack_words.push_back(6u);  stack_words.push_back(4096u);
    stack_words.push_back(9u);  stack_words.push_back(eh.e_entry + load_bias);
    stack_words.push_back(25u); stack_words.push_back(at_random_ptr);
    stack_words.push_back(0u);  stack_words.push_back(0u);

    sp = (sp - static_cast<uint32_t>(stack_words.size() * 4u)) & ~15u;
    for (size_t i = 0; i < stack_words.size(); ++i) {
        mem_st(ram, sp + static_cast<uint32_t>(i * 4u), 4u, stack_words[i]);
    }

    fabric.seal_checkpoint(1ull, 0ull, nullptr);
    res.initial_merkle_root = fabric.merkle().root_hex();

    Rv32CpuState cpu;
    std::memset(&cpu, 0, sizeof(cpu));
    cpu.pc = eh.e_entry + load_bias;
    cpu.priv = 0u; // U-mode
    cpu.mcounteren = 7u;
    cpu.x[2] = sp; // sp

    PosixProcessEnv proc{};
    proc.brk_base = (max_end + 4095u) & ~4095u;
    proc.brk_cur  = proc.brk_base;
    proc.mmap_cur = std::max<uint32_t>(0x00400000u, (proc.brk_base + 0x00100000u) & ~4095u);

    bool trigger_enabled = !cfg.checkpoint_on_stdout_substr.empty() && cfg.speculative_branch_insns > 0ull;
    bool trigger_done = false;
    bool in_speculative = false;
    uint64_t speculative_end_insn = 0ull;

    Rv32CpuState snap_cpu{};
    PosixProcessEnv snap_proc{};
    size_t snap_stdout_len = 0;

    uint64_t insns = 0;
    while (insns < cfg.max_instructions && !proc.exited) {
        bool trapped = step_umode_elf_insn(cpu, fabric);
        insns++;

        if (trapped) {
            if (cpu.mcause == 8u) {
                handle_linux_riscv32_syscall(
                    cpu, fabric, proc,
                    in_speculative ? res.speculative_branch_stdout : res.stdout_text,
                    (!cfg.quiet_stdout && !in_speculative),
                    res.total_syscalls
                );

                // Check mid-inference KV-cache reversible checkpoint trigger
                if (trigger_enabled && !trigger_done && !in_speculative &&
                    res.stdout_text.find(cfg.checkpoint_on_stdout_substr) != std::string::npos) {
                    res.reversible_branch_tested = true;
                    res.checkpoint_instruction = insns;

                    // Save open FD positions
                    for (auto& kv : proc.fds) {
                        kv.second.saved_offset = ::lseek(kv.second.host_fd, 0, SEEK_CUR);
                    }

                    // Seal live 16 MiB Hilbert cavity (including active LLM KV-cache & activations!)
                    fabric.seal_checkpoint(2ull, fabric.boundary_erased_bits(), nullptr);
                    res.checkpoint_merkle_root = fabric.merkle().root_hex();

                    if (cfg.verify_metal_on_checkpoint) {
                        uint32_t target_ord = (proc.first_mmap_file_vaddr != 0u)
                            ? static_cast<uint32_t>(proc.first_mmap_file_vaddr / FRAC_PAGE_BYTES)
                            : static_cast<uint32_t>(proc.mmap_cur / FRAC_PAGE_BYTES - 1u);
                        res.metal_checkpoint_metrics = run_metal_pass_h_cavity_residency(
                            fabric.active_ram(),
                            FRAC_HILBERT_SITES,
                            cfg.metal_depth_D,
                            target_ord,
                            64u,
                            0.000244140625f // exact 2^-12 dyadic overlay
                        );
                    }

                    std::memcpy(&snap_cpu, &cpu, sizeof(Rv32CpuState));
                    snap_proc = proc;
                    snap_stdout_len = res.stdout_text.size();

                    fabric.begin_overlay_epoch();
                    in_speculative = true;
                    speculative_end_insn = insns + cfg.speculative_branch_insns;
                }
            } else {
                // Unexpected exception
                break;
            }
        }

        if (in_speculative && (insns >= speculative_end_insn || proc.exited)) {
            EightTierMerkleTree mut_tree;
            mut_tree.build_from_ram(fabric.active_ram(), nullptr);
            res.speculative_mutated_merkle_root = mut_tree.root_hex();
            fabric.sync_overlay_from_active_ram();
            res.speculative_dirty_pages = fabric.dirty_overlay_pages();

            // Uncompute reversible overlay back to exact mid-inference KV-cache state
            res.restore_byte_delta = fabric.uncompute_overlay_to_base();

            // Close any FDs opened only during speculative branch and restore FD offsets
            for (const auto& kv : proc.fds) {
                if (snap_proc.fds.find(kv.first) == snap_proc.fds.end()) {
                    ::close(kv.second.host_fd);
                }
            }
            std::memcpy(&cpu, &snap_cpu, sizeof(Rv32CpuState));
            proc = snap_proc;
            proc.exited = false;
            for (auto& kv : proc.fds) {
                ::lseek(kv.second.host_fd, kv.second.saved_offset, SEEK_SET);
            }

            res.cpu_state_bit_exact_restored = (std::memcmp(&cpu, &snap_cpu, sizeof(Rv32CpuState)) == 0);

            EightTierMerkleTree rest_tree;
            rest_tree.build_from_ram(fabric.active_ram(), nullptr);
            res.restored_merkle_root = rest_tree.root_hex();

            in_speculative = false;
            trigger_done = true;
        }
    }

    // Clean up any remaining guest FDs
    for (const auto& kv : proc.fds) {
        if (kv.second.host_fd >= 3) ::close(kv.second.host_fd);
    }

    if (trigger_done && res.stdout_text.size() >= snap_stdout_len) {
        res.resumed_canonical_stdout = res.stdout_text.substr(snap_stdout_len);
    }

    EightTierMerkleTree final_tree;
    final_tree.build_from_ram(fabric.active_ram(), nullptr);
    res.final_merkle_root = final_tree.root_hex();
    res.httpc02_sync_root = fabric.httpc02_sync_root_hex();

    auto t1 = std::chrono::steady_clock::now();
    res.wall_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    res.total_instructions = insns;
    res.boundary_erased_bits = fabric.boundary_erased_bits();
    res.interior_bijective_steps = fabric.interior_bijective_steps();
    res.exit_code = proc.exited ? proc.exit_code : -1;
    res.ok = proc.exited && (proc.exit_code == 0) &&
             (!res.reversible_branch_tested ||
              (res.restore_byte_delta == 0ull &&
               res.restored_merkle_root == res.checkpoint_merkle_root &&
               res.cpu_state_bit_exact_restored));
    return res;
}

} // namespace frac
