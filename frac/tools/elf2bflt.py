#!/usr/bin/env python3
"""
elf2bflt.py — Convert a position-independent RV32IMA ELF32 (`-fPIE -pie`, base 0x0)
into a uClinux `bFLT` v4 (`FLAT_FLAG_RAM = 0x1`) executable for in-kernel execution
on nommu Linux 6.5.12 (`riscv32`).
"""

import struct
import sys


def convert_elf_to_bflt(elf_path: str, bflt_path: str, stack_size: int = 0x10000):
    data = open(elf_path, "rb").read()
    if data[:4] != b"\x7fELF" or data[4] != 1:
        raise ValueError(f"{elf_path}: not a 32-bit ELF")

    (
        e_type,
        e_machine,
        e_version,
        e_entry,
        e_phoff,
        e_shoff,
        e_flags,
        e_ehsize,
        e_phentsize,
        e_phnum,
        e_shentsize,
        e_shnum,
        e_shstrndx,
    ) = struct.unpack("<HHIIIIIHHHHHH", data[16:52])

    if e_machine != 243:
        raise ValueError(f"{elf_path}: not EM_RISCV (got {e_machine})")

    # Compute total PT_LOAD memory span from base 0x0
    max_vaddr = 0
    loads = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack(
            "<IIIIIIII", data[off : off + 32]
        )
        if p_type == 1 and p_memsz > 0:  # PT_LOAD
            loads.append((p_vaddr, p_offset, p_filesz, p_memsz))
            if p_vaddr + p_memsz > max_vaddr:
                max_vaddr = p_vaddr + p_memsz

    mem_len = (max_vaddr + 15) & ~15
    img = bytearray(mem_len)
    for p_vaddr, p_offset, p_filesz, _ in loads:
        if p_filesz > 0:
            img[p_vaddr : p_vaddr + p_filesz] = data[p_offset : p_offset + p_filesz]

    # Collect R_RISCV_RELATIVE (3) and R_RISCV_32 (1) dynamic/static relocations
    relocs = []
    SHT_RELA = 4
    SHT_SYMTAB = 2
    SHT_DYNSYM = 11

    symtabs = {}
    for i in range(e_shnum):
        soff = e_shoff + i * e_shentsize
        sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize = struct.unpack(
            "<IIIIIIIIII", data[soff : soff + 40]
        )
        if sh_type in (SHT_SYMTAB, SHT_DYNSYM) and sh_entsize > 0:
            syms = []
            for s in range(sh_size // sh_entsize):
                st_name, st_value, st_size, st_info, st_other, st_shndx = struct.unpack(
                    "<IIIBBH", data[sh_offset + s * sh_entsize : sh_offset + (s + 1) * sh_entsize]
                )
                syms.append(st_value)
            symtabs[i] = syms

    for i in range(e_shnum):
        soff = e_shoff + i * e_shentsize
        sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize = struct.unpack(
            "<IIIIIIIIII", data[soff : soff + 40]
        )
        # Only process allocated runtime RELA sections (e.g. .rela.dyn with SHF_ALLOC=0x2)
        if sh_type == SHT_RELA and (sh_flags & 0x2) and sh_entsize == 12:
            syms = symtabs.get(sh_link, [])
            for r in range(sh_size // 12):
                r_offset, r_info, r_addend = struct.unpack(
                    "<IIi", data[sh_offset + r * 12 : sh_offset + (r + 1) * 12]
                )
                r_type = r_info & 0xFF
                r_sym = r_info >> 8
                if r_type == 3:  # R_RISCV_RELATIVE
                    target = (r_addend) & 0xFFFFFFFF
                    struct.pack_into(">I", img, r_offset, target)
                    relocs.append(r_offset)
                elif r_type == 1:  # R_RISCV_32
                    sval = syms[r_sym] if r_sym < len(syms) else 0
                    target = (sval + r_addend) & 0xFFFFFFFF
                    struct.pack_into(">I", img, r_offset, target)
                    relocs.append(r_offset)

    relocs = sorted(set(relocs))

    hdr_size = 0x40
    entry = hdr_size + e_entry
    data_start = hdr_size + mem_len
    data_end = data_start
    bss_end = data_end + 64
    reloc_start = data_end
    reloc_count = len(relocs)
    flags = 0x1  # FLAT_FLAG_RAM

    hdr = struct.pack(
        ">4sIIIIIIIIII5I",
        b"bFLT",
        4,
        entry,
        data_start,
        data_end,
        bss_end,
        stack_size,
        reloc_start,
        reloc_count,
        flags,
        0,
        0, 0, 0, 0, 0,
    )
    assert len(hdr) == 64

    reloc_bytes = b"".join(struct.pack(">I", r) for r in relocs)
    with open(bflt_path, "wb") as out:
        out.write(hdr)
        out.write(img)
        out.write(reloc_bytes)

    print(
        f"[elf2bflt] {elf_path} -> {bflt_path} (entry=0x{entry:x}, mem={mem_len}B, relocs={reloc_count})"
    )


if __name__ == "__main__":
    convert_elf_to_bflt(sys.argv[1], sys.argv[2])
