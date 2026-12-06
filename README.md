<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="frac/visuals/frac-lockup-dark.svg">
    <img src="frac/visuals/frac-lockup.svg" alt="frac" width="480">
  </picture>
</p>

# `frac` — Native Linux for Softspace (Built on Omarchy)

`frac` programs Linux natively inside **Softspace** (`draft-lmtlssss-softspace-00`) using **[Omarchy](https://omarchy.org)** (`omacom/omarchy`, MIT) as its system and desktop base.

Instead of rewriting every application one by one for reversible computing, `frac` moves the Linux kernel, physical RAM pages, block storage, framebuffer scanout, and POSIX process address spaces directly inside a boundary-locked reversible Softspace medium ($S, \{f_i : S \to S\}, B, \pi : S \to Q$). Every interior transition $f_i$ is a bijection on $S$ erasing **zero logical bits**, confining mandatory Landauer erasure ($k_B T \ln 2$ per bit) strictly to the declared boundary cut $B$, while every unmodified Linux program—including legacy C/ELF Transformer LLMs and the Omarchy CLI/desktop workflow—runs natively inside Softspace cavity memory.

---

## Architecture Overview

1. **Softspace Cavity Memory Fabric (`frac/src/frac_cavity.cpp`, `frac/src/frac_metal_cavity.mm`):**
   - Maps `16 MiB` of Linux guest physical RAM (`0x80000000..0x80FFFFFF`, `4,096` `4 KiB` pages) bijectively onto the **`16 x 16 x 16` Skilling 3D Hilbert cube** (`4,096` sites with unit Manhattan step locality $|dx| + |dy| + |dz| = 1$, canonical non-adjacent Fibonacci Zeckendorf indices, and $D_{12}$ dihedral vessel sectors).
   - Encodes all `4,096` Hilbert pages into **`2,424,832` Pass H `57.585`-bit vessel-local 3D geometric particles** (`(xv, yv, zv, ring_xy)` across `106.03 MiB` of unified Apple Silicon Metal GPU buffers) with hardware-timed multi-step reversible cavity depth (`tau: 0 -> D -> 0`), `0` Pass H decode errors, `0` IEEE-754 restore errors, and `restore_abs_err = 0.0`.
   - Seals state commitments using the Softspace `"jolt.creature.v2\0"` domain-separated **eight-tier 4-ary SHA-256 Merkle tree** at fixed tier labels `(100, 94, 42, 33, 23, 18, 7, 1)` inside deterministic CBOR (RFC 8949) and `COSE_Sign1` (RFC 9052) envelopes, enforcing all five fail-closed relying-party checks before execution or restore.

2. **Native Linux 6.5.12 Boot & Unmodified ELF Execution (`frac/src/frac_kernel.cpp`, `frac/src/frac_exec.cpp`):**
   - **Full-System Linux Boot (`frac boot`):** Cold-boots unmodified RV32IMA Linux 6.5.12 (`Image`, verified in cycle-for-cycle lockstep against the `41,669`-junction Theorem A10 core and `32 x U_22` `671,088,512`-junction Theorem A13 memory network) to a live userland shell in ~`0.6s`, routing 16550A console (`0x10000000`), VirtIO-MMIO Softspace cavity block storage (`0x10001000`), `320x200` Wayland/SimpleFB linear scanout (`0x10002000` / `0x12000000`), co-rotating `HTTPC02` conjugate frames (`0x10003000`), and Softspace cavity control (`0x10004000`) across the declared boundary cut $B$.
   - **Unmodified Linux ELF & Legacy Transformer Depth (`frac run`, `frac llm`):** Loads standard `riscv32-unknown-linux-gnu` static ELF32 executables directly onto Softspace Hilbert cavity pages, running unmodified C Llama-2 Transformer inference (`RoPE` + `RMSNorm` + Multi-Head Causal Self-Attention with live `KV-Cache` + `SwiGLU`) both inside the booted Linux 6.5.12 kernel and via direct U-mode boundary-cut execution with instant zero-drift KV-cache snapshot, speculative branch mutation, and exact `0`-byte-delta reversible uncompute restore.

3. **Omarchy Base & Kernel Module Integration (`bin/frac`, `bin/omarchy-softspace`, `frac/kernel/softspace_cavity/`):**
   - Ships the `softspace_cavity` (`/dev/softspace0` character, `mmap`, and ioctl reversible overlay driver) and `virtio_softspace` (`0x5353`) Linux kernel modules (`Kconfig`, `Makefile`, `dkms.conf`) for Omarchy's Arch Linux kernel profile.
   - Integrates `frac` (`bin/frac`, `bin/frac-omarchy-*`, and `omarchy softspace ...`) directly with Omarchy's command router, Hyprland window/environment rules (`frac/omarchy/hypr-softspace.lua`), event-driven Quickshell status widget (`frac/omarchy/SoftspaceIndicator.qml`), and zero-drift system snapshots (`frac omarchy snapshot create|restore|list`).

---

## Workshop Quick Start

### 1. Build `frac` Engine & RV32IMA Linux Workloads

```bash
make all
```

### 2. Run Full Live End-to-End Verification (`receipts/FRAC-E2E-RECEIPT.json`)

Executes all six verification stages—Skilling 3D Hilbert/Zeckendorf/8-tier Merkle fail-closed tamper checks, Theorem A10/A13 netlist lockstep, cold Linux 6.5.12 boot + live OS reversible checkpoint/mutate/restore + in-kernel boundary probe & Transformer LLM, unmodified POSIX ELF execution, unmodified Llama-2 ELF mid-inference KV-cache reversible uncompute, and Apple Silicon Metal Pass H GPU residency (`D = 128`)—writing observed telemetry to `receipts/FRAC-E2E-RECEIPT.json`:

```bash
make verify
```

### 3. Boot Linux 6.5.12 Natively on Softspace Cavities

```bash
./bin/frac boot --checkpoint-drill --cmd "uname -a; /bin/omarchy-guest-status; /usr/bin/frac_guest_probe; poweroff"
```

### 4. Run Unmodified Legacy Llama-2 Transformer ELF with Reversible KV-Cache Depth

```bash
./bin/frac llm --steps 48 --prompt "Softspace" --depth 32
```

### 5. Create & Restore Zero-Drift Omarchy Softspace System Snapshots

```bash
./bin/frac omarchy snapshot create pre-upgrade
./bin/frac omarchy snapshot restore pre-upgrade
./bin/frac bench-metal --pages 4096 --depth 128
```

### 6. Build Linux Kernel Driver Modules (on Omarchy / Arch Linux Host with `linux-headers`)

```bash
make -C frac/kernel/softspace_cavity modules
```

See [`REPORT.md`](REPORT.md) and [`receipts/FRAC-E2E-RECEIPT.json`](receipts/FRAC-E2E-RECEIPT.json) for observed hardware receipts and verification logs.

---

## Visual System

<p align="center"><img src="themes/frac/backgrounds/0-construction.png" alt="The frac mark's construction sheet: the Gray-code seam of the cube in Schlegel view, with its dimensions and the fixed boundary cut" width="100%"></p>

The mark is the order-1 three-dimensional Hilbert generator, the 3-bit reflected Gray code `000 001 011 010 110 111 101 100`. Its ends differ in one bit, so it closes into a Hamiltonian cycle of the cube: the seam that splits the cube's surface into two congruent three-face halves. Every parallel projection of that seam crosses itself, so it is drawn in Schlegel perspective down its rotary-reflection axis from an eye √5 half-edges out, which sets the far face at exactly 1/φ² of the near. One rim edge, the Hilbert closing edge `100–000`, is opened as the fixed boundary cut. The metrics are Fibonacci: stroke 34, waist fillets 21 and 55, cut 55, width 377. The wordmark is drawn in the same stroke; its x-height is the mark's waist, and the `c` opens by the mark's cut.

- [`frac_mark.py`](frac/visuals/frac_mark.py), [`frac_lockup.py`](frac/visuals/frac_lockup.py) and [`frac_sheet.py`](frac/visuals/frac_sheet.py) in `frac/visuals/` regenerate the mark, `logo.svg` (and the path `default/splash/ui/Logo.qml` draws), and the construction sheet above from that geometry, byte for byte.
- The `frac` theme (`themes/frac/`) is a drafting sheet: vellum `#F6F4EE`, carbon ink `#0B0B0C`, pencil greys, and signal vermilion `#D13B27` kept for what is live, such as the focused window or a failed gate. Its boot splash prints the lockup in ink.
- The boot splash draws the three BIOS stages (I KHET.NU, II MAAT.REN, III IB.KA) as a title block under the logo (`default/splash/ui/Stages.qml`), from the `FRAC-STAGE` lines in `/run/frac/boot-stages.log`. It shows only what each line measured, and the addressable ceiling only as a reference dimension, `(1.000 × 10¹⁵ B addressable)`, beside the resident bytes it bounds. A boot without frac draws the stock splash.

## Upstream Omarchy Manual

`frac` preserves the complete upstream [Omarchy](https://omarchy.org) distribution and manual under [`manual/`](manual/):

- [Welcome to Omarchy!](manual/01-welcome-to-omarchy.md)
- [Installing Omarchy](manual/02-getting-started.md)
- [Supported Hardware & Virtual Machines](manual/03-omarchy-on.md)
- [Mac Support](manual/05-mac-support.md)
- [Windows & Workspaces](manual/08-navigation.md)
- [The Top Bar](manual/09-the-top-bar.md)
- [Hotkeys](manual/10-hotkeys.md)
- [Development Tools](manual/31-development-tools.md)
- [AI Agents](manual/32-ai.md)
- [The omarchy Command](manual/33-omarchy-cli.md)
- [System Snapshots](manual/48-system-snapshots.md)
- [Security](manual/49-security.md)

## License

`frac` and Omarchy are released under the [MIT License](LICENSE). Linux kernel driver sources under `frac/kernel/softspace_cavity/` are dual-licensed (`MIT OR GPL-2.0-only`) for Linux kernel module compatibility.
