#!/usr/bin/env python3
"""
pack_initramfs.py — Build deterministic `newc` (070701) Softspace/Omarchy initrd
overlay (`frac/fixtures/frac_initrd.cpio`) and compile `frac/fixtures/frac_softspace.dtb`
binding `linux,initrd-start`, `linux,initrd-end`, and Softspace Boundary Cut MMIO nodes.
"""

import os
import subprocess
import sys


def align4(n: int) -> int:
    return (n + 3) & ~3


class CpioBuilder:
    def __init__(self):
        self.buf = bytearray()
        self.ino = 700000

    def add_entry(self, name: str, mode: int, content: bytes = b""):
        self.ino += 1
        name_bytes = name.encode("utf-8") + b"\x00"
        filesize = len(content) if (mode & 0o170000) != 0o040000 else 0
        nlink = 2 if (mode & 0o170000) == 0o040000 else 1
        hdr = (
            "070701"
            f"{self.ino:08x}"
            f"{mode:08x}"
            f"{0:08x}"
            f"{0:08x}"
            f"{nlink:08x}"
            f"{1700000000:08x}"
            f"{filesize:08x}"
            f"{0:08x}"
            f"{0:08x}"
            f"{0:08x}"
            f"{0:08x}"
            f"{len(name_bytes):08x}"
            f"{0:08x}"
        ).encode("ascii")
        assert len(hdr) == 110
        self.buf.extend(hdr)
        self.buf.extend(name_bytes)
        while len(self.buf) % 4 != 0:
            self.buf.append(0)
        if filesize > 0:
            self.buf.extend(content)
            while len(self.buf) % 4 != 0:
                self.buf.append(0)

    def finish(self) -> bytes:
        self.add_entry("TRAILER!!!", 0, b"")
        while len(self.buf) % 512 != 0:
            self.buf.append(0)
        return bytes(self.buf)


def build_initrd_and_dtb(root_dir: str):
    fixtures = os.path.join(root_dir, "frac", "fixtures")
    cpio = CpioBuilder()

    cpio.add_entry("etc", 0o040755)
    cpio.add_entry("bin", 0o040755)
    cpio.add_entry("usr", 0o040755)
    cpio.add_entry("usr/bin", 0o040755)

    release_txt = (
        b"NAME=\"frac (Ho Krater e Monas / Softspace Linux)\"\n"
        b"ID=frac\n"
        b"ID_LIKE=omarchy\n"
        b"VERSION=\"4.6.0-quattro-softspace\"\n"
        b"SOFTSPACE_SPEC=\"draft-lmtlssss-softspace-00\"\n"
        b"CAVITY_LATTICE=\"16x16x16-Skilling-Hilbert-PassH-CIRCLE011\"\n"
        b"ELASTIC_NU_REF_BYTES=\"1000000000000000\"\n"
    )
    cpio.add_entry("etc/frac.release", 0o100644, release_txt)
    cpio.add_entry("etc/omarchy-softspace.release", 0o100644, release_txt)

    # Override BusyBox ash NOFORK `free` builtin via login shell function so bare `free`
    # inside booted Linux 6.5.12 invokes `/bin/free` (BusyBox `free` + Softspace Nu/Benben row).
    profile_sh = (
        b"export PATH=\"/bin:/sbin:/usr/bin:/usr/sbin\"\n"
        b"free() { /bin/free \"$@\"; }\n"
        b"df() { /bin/df \"$@\"; }\n"
    )
    cpio.add_entry("etc/profile", 0o100644, profile_sh)

    guest_status_sh = (
        b"#!/bin/sh\n"
        b"echo \"OMARCHY_SOFTSPACE_GUEST_OK distro=frac krater=monas arch=$(uname -m) kernel=$(uname -r)\"\n"
    )
    cpio.add_entry("bin/frac-guest-status", 0o100755, guest_status_sh)
    cpio.add_entry("bin/omarchy-guest-status", 0o100755, guest_status_sh)

    free_wrapper_sh = (
        b"#!/bin/sh\n"
        b"/bin/busybox free \"$@\"\n"
        b"/usr/bin/frac_mem_guest --free\n"
    )
    cpio.add_entry("bin/free", 0o100755, free_wrapper_sh)
    cpio.add_entry("usr/bin/free", 0o100755, free_wrapper_sh)

    df_wrapper_sh = (
        b"#!/bin/sh\n"
        b"/bin/busybox df \"$@\"\n"
        b"/usr/bin/frac_mem_guest --df\n"
    )
    cpio.add_entry("bin/df", 0o100755, df_wrapper_sh)
    cpio.add_entry("usr/bin/df", 0o100755, df_wrapper_sh)

    frac_mem_sh = (
        b"#!/bin/sh\n"
        b"exec /usr/bin/frac_mem_guest \"$@\"\n"
    )
    cpio.add_entry("bin/frac-mem", 0o100755, frac_mem_sh)
    cpio.add_entry("usr/bin/frac-mem", 0o100755, frac_mem_sh)

    probe_bflt = open(os.path.join(fixtures, "frac_guest_probe.bflt"), "rb").read()
    mem_bflt = open(os.path.join(fixtures, "frac_mem_guest.bflt"), "rb").read()
    llm_bflt = open(os.path.join(fixtures, "legacy_llama2.bflt"), "rb").read()
    llm_weights = open(os.path.join(fixtures, "frac_tiny_llm.bin"), "rb").read()

    cpio.add_entry("usr/bin/frac_guest_probe", 0o100755, probe_bflt)
    cpio.add_entry("usr/bin/frac_mem_guest", 0o100755, mem_bflt)
    cpio.add_entry("usr/bin/llama2_legacy", 0o100755, llm_bflt)
    cpio.add_entry("etc/frac_tiny_llm.bin", 0o100644, llm_weights)

    cpio_bytes = cpio.finish()
    initrd_path = os.path.join(fixtures, "frac_initrd.cpio")
    with open(initrd_path, "wb") as f:
        f.write(cpio_bytes)

    initrd_start = 0x80C00000
    initrd_end = initrd_start + len(cpio_bytes)

    dts = f"""/dts-v1/;

/ {{
\t#address-cells = <0x02>;
\t#size-cells = <0x02>;
\tcompatible = "riscv-minimal-nommu";
\tmodel = "frac-softspace-omarchy,rv32ima";

\tchosen {{
\t\tbootargs = "earlycon=uart8250,mmio,0x10000000 console=ttyS0";
\t\tlinux,initrd-start = <0x00 0x{initrd_start:08x}>;
\t\tlinux,initrd-end = <0x00 0x{initrd_end:08x}>;
\t}};

\tmemory@80000000 {{
\t\tdevice_type = "memory";
\t\treg = <0x00 0x80000000 0x00 0xffe000>;
\t}};

\tcpus {{
\t\t#address-cells = <0x01>;
\t\t#size-cells = <0x00>;
\t\ttimebase-frequency = <0xf4240>;

\t\tcpu@0 {{
\t\t\tphandle = <0x01>;
\t\t\tdevice_type = "cpu";
\t\t\treg = <0x00>;
\t\t\tstatus = "okay";
\t\t\tcompatible = "riscv";
\t\t\triscv,isa = "rv32ima";
\t\t\tmmu-type = "riscv,none";

\t\t\tinterrupt-controller {{
\t\t\t\t#interrupt-cells = <0x01>;
\t\t\t\tinterrupt-controller;
\t\t\t\tcompatible = "riscv,cpu-intc";
\t\t\t\tphandle = <0x02>;
\t\t\t}};
\t\t}};

\t\tcpu-map {{
\t\t\tcluster0 {{
\t\t\t\tcore0 {{
\t\t\t\t\tcpu = <0x01>;
\t\t\t\t}};
\t\t\t}};
\t\t}};
\t}};

\tsoc {{
\t\t#address-cells = <0x02>;
\t\t#size-cells = <0x02>;
\t\tcompatible = "simple-bus";
\t\tranges;

\t\tuart@10000000 {{
\t\t\tclock-frequency = <0x1000000>;
\t\t\treg = <0x00 0x10000000 0x00 0x100>;
\t\t\tcompatible = "ns16550a";
\t\t}};

\t\tvirtio_mmio@10001000 {{
\t\t\tcompatible = "virtio,mmio";
\t\t\treg = <0x00 0x10001000 0x00 0x1000>;
\t\t}};

\t\tsoftspace_fb@10002000 {{
\t\t\tcompatible = "colony,softspace-fb";
\t\t\treg = <0x00 0x10002000 0x00 0x1000>;
\t\t}};

\t\tsoftspace_httpc02@10003000 {{
\t\t\tcompatible = "colony,softspace-httpc02";
\t\t\treg = <0x00 0x10003000 0x00 0x1000>;
\t\t}};

\t\tsoftspace_cavity@10004000 {{
\t\t\tcompatible = "colony,softspace-cavity";
\t\t\treg = <0x00 0x10004000 0x00 0x1000>;
\t\t}};

\t\tpoweroff {{
\t\t\tvalue = <0x5555>;
\t\t\toffset = <0x00>;
\t\t\tregmap = <0x04>;
\t\t\tcompatible = "syscon-poweroff";
\t\t}};

\t\treboot {{
\t\t\tvalue = <0x7777>;
\t\t\toffset = <0x00>;
\t\t\tregmap = <0x04>;
\t\t\tcompatible = "syscon-reboot";
\t\t}};

\t\tsyscon@11100000 {{
\t\t\tphandle = <0x04>;
\t\t\treg = <0x00 0x11100000 0x00 0x1000>;
\t\t\tcompatible = "syscon";
\t\t}};

\t\tclint@11000000 {{
\t\t\tinterrupts-extended = <0x02 0x03 0x02 0x07>;
\t\t\treg = <0x00 0x11000000 0x00 0x10000>;
\t\t\tcompatible = "sifive,clint0\\0riscv,clint0";
\t\t}};
\t}};
}};
"""
    dts_path = os.path.join(fixtures, "frac_softspace.dts")
    dtb_path = os.path.join(fixtures, "frac_softspace.dtb")
    with open(dts_path, "w") as f:
        f.write(dts)

    dtc = "/opt/homebrew/bin/dtc" if os.path.exists("/opt/homebrew/bin/dtc") else "dtc"
    subprocess.run([dtc, "-Wno-unit_address_vs_reg", "-I", "dts", "-O", "dtb", "-o", dtb_path, dts_path], check=True)
    print(f"[pack_initramfs] Built {initrd_path} ({len(cpio_bytes)} bytes) & {dtb_path} ({os.path.getsize(dtb_path)} bytes)")


if __name__ == "__main__":
    root = sys.argv[1] if len(sys.argv) > 1 else "."
    build_initrd_and_dtb(root)
