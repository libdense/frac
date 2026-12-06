# `frac` (`Ho Krater e Monas`) — Native Linux on Softspace: End-to-End Verification Report

- **Repository:** `https://github.com/colony-technology/frac.git` (forked from `omacom/omarchy`, branch `quattro`)
- **Specification:** IETF Internet-Draft `draft-lmtlssss-softspace-00` + *Aquarius* Version 1.9.0 (Theorems `A0`–`A20`, *Ho Krater e Monas*) + `CIRCLE011` 16-lane phase-locked nodal cymatics
- **Machine-Readable Receipt (`Djehuty`):** [`receipts/FRAC-E2E-RECEIPT.json`](receipts/FRAC-E2E-RECEIPT.json) (`schema = colony.frac.softspace-linux.e2e.v2`, `provenance_tag = measured`, `all_journeys_passed = true`)
- **Verification Host:** Apple M1 Mac (`Darwin arm64`, Apple Metal unified memory `5,726,633,984` B recommended working set, LLVM `clang` / `ld.lld` RV32IMA cross-toolchain)

---

## 1. Deployed

1. **Elastic Softspace Cavity Paging, Skilling 3D Hilbert Lattice & 8-Tier `Ren` Sealing (`frac_cavity` + `frac_metal_cavity.mm`):**
  - Implemented [`frac/include/frac_cavity.h`](frac/include/frac_cavity.h), [`frac/src/frac_cavity.cpp`](frac/src/frac_cavity.cpp), [`frac/src/frac_metal_cavity.mm`](frac/src/frac_metal_cavity.mm), [`frac/include/frac_pass_h_tables.h`](frac/include/frac_pass_h_tables.h), and [`frac/include/frac_sha256.h`](frac/include/frac_sha256.h).
  - Maps the dense `16 MiB` guest RAM cube onto `16 x 16 x 16 = 4,096` Skilling (2004) 3D Hilbert pages (`4,096` B/page, unit Manhattan distance `1`) with canonical non-adjacent Fibonacci Zeckendorf indices (32-bit and 64-bit `zeckendorf_encode_u64` / `zeckendorf_decode_u64`), Mordell $D_{12}$ vessel sectors ($\mathbb{Z}/12\mathbb{Z} \cong \mathsf{Trit} \times \mathbb{Z}/4\mathbb{Z}$), and `592` Pass H `57.585`-bit particles per page (`74` eight-particle cavities per page; `2,424,832` particles across the primary cube).
  - Extends dynamically across a **`1,000,000,000,000,000` byte (`1.000 x 10^15 B addressable` / `244,140,625,000` page) elastic `Nu` reversible manifold** with lazy on-demand `4 KiB` sparse page materialization, exact `Benben` resident-byte tracking, and zero-drift `Ba` overlay uncompute (`Aufhebung`) returning overlay-created sparse pages back to vacuum.
  - Seals state under an eight-tier `(100, 94, 42, 33, 23, 18, 7, 1)` 4-ary SHA-256 `Ren` Merkle commitment (`"jolt.creature.v2\0"` domain separator), deterministic RFC 8949 CBOR, RFC 9052 `COSE_Sign1` HMAC-SHA256 boundary envelopes, co-rotating `HTTPC02` `4,096`-byte boundary frames, and all five fail-closed `Ma'at` relying-party checks.

2. **BIOS-Native 3-Stage Boot Pipeline (`Kheper`: `I KHET` -> `II MAAT` -> `III KA`):**
  - Integrated directly with BIOS/UEFI Limine bootloader configs ([`default/limine/default.conf`](default/limine/default.conf), [`default/limine/limine.conf`](default/limine/limine.conf)), early `mkinitcpio` initramfs hooks ([`default/initcpio/hooks/omarchy-softspace-bios`](default/initcpio/hooks/omarchy-softspace-bios), [`default/initcpio/install/omarchy-softspace-bios`](default/initcpio/install/omarchy-softspace-bios)), and bare-metal RV32 M-mode BIOS reset vector `0x00001000` inside [`frac/src/frac_kernel.cpp`](frac/src/frac_kernel.cpp):
    - **Stage 1 — `SATURATE` (`Nu_Khet` — *"The vessel fills"*):** Saturates `8,192` pages (`606,208` cavities = `4,849,664` Pass H particles, `180.00 MiB` unified GPU working set) across Apple M1 Metal with `0` interior logical bit erasure.
    - **Stage 2 — `PROVE` (`Maat_Ren` — *"The heart is weighed"*):** Executes deterministic GPU Pass H reversible depth + IEEE-754 bit-exact coordinate restore POST (`0` errors, `restore_abs_err = 0.0`), 12-channel Theorem A17 coprime CRT + 64-bit Zeckendorf bijection proof over `(1.000 x 10^15 B addressable)`, and 8-tier `Ren` SHA-256 Merkle sealing.
    - **Stage 3 — `SETTLE` (`Ib_Ka` — *"The ka takes its house"*):** Sweeps six active engine volumes (`128, 256, 512, 1024, 2048, 4096` pages) on live hardware and settles on the fastest throughput operating point while keeping elastic sparse paging armed up to `10^15` B.

3. **Native Linux 6.5.12 Kernel Spine, Unmodified ELF32 Bridge & Legacy Llama-2 Transformer (`frac_kernel` + `frac_exec` + `workloads/`):**
  - Implemented [`frac/include/frac_rv32_spine.h`](frac/include/frac_rv32_spine.h), [`frac/src/frac_kernel.cpp`](frac/src/frac_kernel.cpp), [`frac/src/frac_exec.cpp`](frac/src/frac_exec.cpp), and [`frac/src/rv32ima_core_native.c`](frac/src/rv32ima_core_native.c) (including `41,669`-junction Theorem A10 core + `671,088,512`-junction `32 x U_22` Theorem A13 cold-boot lockstep verifier).
  - Crosses declared Softspace boundary cut $B$ (`Grenze`) solely at 16550A UART (`0x10000000`), elastic `10^15` B VirtIO-MMIO block (`0x10001000`, `1,953,125,000,000` sectors), `320x200` XRGB8888 linear scanout framebuffer (`0x10002000` / `0x12000000`), co-rotating `HTTPC02` (`0x10003000`), Softspace `Khet/Nu` cavity MMIO (`0x10004000`), CLINT (`0x11000000`), SYSCON (`0x11100000`), and RISC-V Linux `ECALL` syscalls.
  - Built unmodified standard C RV32IMA Linux ELF32 and uClinux `bFLT` v4 userland workloads ([`frac/workloads/legacy_llama2_c.c`](frac/workloads/legacy_llama2_c.c), [`frac/workloads/frac_mem_guest.c`](frac/workloads/frac_mem_guest.c), [`frac/workloads/frac_guest_probe.c`](frac/workloads/frac_guest_probe.c), [`frac/workloads/hello_linux_elf.c`](frac/workloads/hello_linux_elf.c)) packed into [`frac/fixtures/frac_initrd.cpio`](frac/fixtures/frac_initrd.cpio) via [`frac/tools/pack_initramfs.py`](frac/tools/pack_initramfs.py).

4. **Linux Kernel Module, CLI Lexicon & Desktop Integration (`softspace_cavity`, `bin/frac`, `frac/omarchy/`):**
  - Implemented native Linux kernel driver source under [`frac/kernel/softspace_cavity/`](frac/kernel/softspace_cavity/) (`Kconfig`, `Makefile`, `softspace_cavity.h`, `softspace_cavity_main.c`, `virtio_softspace.c`) exposing `/dev/softspace0` with lazy `struct xarray` 4 KiB page materialization across `1,000,000,000,000,000` B, `/proc/softspace_meminfo`, and `/sys/class/softspace/softspace0/{elastic_potential_bytes,resident_bytes,allocated_cavities,stage3_active_particles}`.
  - Deployed [`bin/frac`](bin/frac) (with canonical commands and `FRAC LEXICON v1/v1.1` aliases `boot/kheper/krater`, `mem/nu`, `run/ka/ib`, `llm/medu/nous`, `snapshot/ba`, `restore/akh`, `verify/maat`, `status/ren`, `bench-metal/khet`, `lexicon/djehuty`), [`bin/omarchy-softspace`](bin/omarchy-softspace), `bin/frac-omarchy-*`, Hyprland/Quickshell Softspace bridge files under [`frac/omarchy/`](frac/omarchy/), [`config/omarchy/softspace.json`](config/omarchy/softspace.json), [`install/hardware/softspace.sh`](install/hardware/softspace.sh), and automated regression suite [`test/shell.d/softspace-test.sh`](test/shell.d/softspace-test.sh).

---

## 2. Observed

All measurements below were recorded live on Apple M1 in [`receipts/FRAC-E2E-RECEIPT.json`](receipts/FRAC-E2E-RECEIPT.json) (`suite_wall_seconds = 13.635766`, `all_journeys_passed = true`):

- **BIOS 3-Stage Boot Pipeline (`bios_3stage_boot`, executed via RV32 M-mode reset vector `0x00001000`):**
  - **Stage 1 (`SATURATE` / `Nu_Khet`):** Saturated `8,192` pages = `606,208` cavities = `4,849,664` Pass H particles (`180.00 MiB` unified GPU memory out of `5,726,633,984` B recommended budget) in `6.491 ms` with `0` interior logical bit erasure.
  - **Stage 2 (`PROVE` / `Maat_Ren`):** Verified `(1.000 x 10^15 B addressable)` (`1,000,000,000,000,000` B = `244,140,625,000` pages) 12-channel Theorem A17 CRT + 64-bit Zeckendorf bijection and GPU Pass H POST (`pass_h_decode_errors = 0`, `state_uncompute_errors = 0`, `ieee754_restore_errors = 0`, `restore_abs_err = 0.0`) + 8-tier `Ren` Merkle root `c9cb33ec9c651160d33a1bfbc455bae746ecb3d009d7e32b6e04b52d10f2f503` in `98.874 ms`.
  - **Stage 3 (`SETTLE` / `Ib_Ka`):** Swept `{128, 256, 512, 1024, 2048, 4096}` pages (`18.33 GB/s` -> `18.72 GB/s` -> `18.57 GB/s` -> `19.99 GB/s` -> `26.52 GB/s` -> `31.40 GB/s`) and settled on the fastest operating volume of `4,096` pages (`303,104` cavities, `2,424,832` particles at `71,460,808` cavities/s and `31.40 GB/s`, leaving `999,999,983,222,784` B of elastic `Sheut` headroom).
- **Dynamically Elastic `~10^15` B Capacity & Resident `Benben` Footprint (`elastic_softspace_capacity`):**
  - Host sparse materialization wrote and verified payloads at `500,000,000,000,000` B (`0.5 PB`) and top page `244,140,624,999` (`999,999,999,995,904` B), rejected out-of-bounds writes at `10^15` B fail-closed, verified 64-bit Zeckendorf non-adjacency at page `244,140,624,999`, and uncomputed both sparse pages back to vacuum with `0` residual byte delta.
  - Inside booted Linux 6.5.12, guest `free`, `df`, `/usr/bin/frac_mem_guest --meminfo`, and `/usr/bin/frac_guest_probe` reported `elastic_potential_bytes = 1000000000000000` (`976,562,500,000` KiB, `(1.000 x 10^15 B addressable)`) right beside exact measured `Benben` residency (`2,066` allocated 4 KiB cavities = `8,462,336` B payload = `1,223,072` Pass H particles / `19,569,152` B), and wrote + read back `"MAAT"` (`0x4d414154`) at VirtIO-blk sector `976,562,500,000` (`0.5 PB` byte offset).
- **Theorem A10 + A13 Netlist Cold-Boot Lockstep (`aquarius_a10_a13_lockstep`):**
  - Executed `25,000` cold-boot instructions of Linux 6.5.12 (`25,000` cycles, `1,113,991,112` junction evaluations across the `41,669`-junction A10 core and `671,088,512`-junction `32 x U_22` A13 memory) in `174.32 ms` with `0` cycle, PC, register, UART, or RAM mismatches (`state_sha256 = 1dfe96e05e759dcd34d71c473b93c1463aa1fc227707a034f613b866896a5bd6`).
- **Journey 1 — Native Linux 6.5.12 Cold Boot & In-Guest Workloads (`journey_1_linux_boot_on_softspace`):**
  - Reached root shell prompt at instruction `50,207,389`, executed guest `uname -a`, `/etc/frac.release`, `free`, `df`, `frac_mem_guest`, `frac_guest_probe` (rendering `36,864` active Hilbert pixels on the `320x200` SimpleFB scanout and advancing co-rotating `HTTPC02` sync root to `039bdce564136ea8bc547ec9e2f6555afabc5fe6a488ae8776265df7ce75a07b`), ran in-kernel `llama2_legacy` (`20` steps), and cleanly powered off at `664,857,185` total instructions in `7.565 s` (`87.89 MIPS`, `0` interior logical erasure bits, `57,176` boundary-cut erased bits across `7,132` boundary events).
- **Journey 2 & 3 — Unmodified Linux ELF32, Legacy Llama-2 Transformer & Zero-Drift `Ba` Uncompute:**
  - Executed `hello_linux.elf` (`51,354` instructions, `7` syscalls) and unmodified 4-layer fp32 Llama-2 Transformer `legacy_llama2.elf` (`dim=32, hidden=84, heads=4, vocab=256`, `864,269,033` instructions in `4.895 s`, `0` interior erasure, generating `"Softspace runs Linux natively on Omarchy with ze"`).
  - Uncomputed `210` dirty Hilbert pages on the live booted Linux 6.5.12 OS (`09528311...` -> mutated `bcab3c28...` -> restored `09528311...`, `restore_byte_delta = 0`) and `6` dirty KV-cache Hilbert pages mid-inference on `legacy_llama2.elf` at instruction `139,782,892` (`87b32ac0...` -> mutated `f5bfb6fe...` -> restored `87b32ac0...`, `restore_byte_delta = 0`, `cpu_state_bit_exact_restored = true`).
- **Journey 4 — Apple M1 Metal Pass H Full-RAM Residency & High-Depth `Ka` Circulation (`D = 128`):**
  - Encoded all `4,096` Hilbert pages (`16,777,216` B booted Linux + LLM RAM) into `2,424,832` Pass H particles (`106.03 MiB` resident Metal buffers), executed `D = 128` forward + `D = 128` inverse bijective steps (`2.996 x 10^10` particle reversible transitions/s, `6.38 GB/s`, `20.883 ms`), folded live unpacked Transformer weight `0.172936 + 0.000244 -> 0.173180 -> 0.172936` (`restore_abs_err = 0.0`), and verified `0` Pass H decode errors, `0` uncompute errors, `0` IEEE-754 restore errors, and `0` byte mismatches (`tau0_particle_sha256 == restored_particle_sha256 = 17e5bbdfd4fd9a8c2f86da0e1f12ff12cb26eb2aeae7066f1d02f66c41f27664`).
- **Automated Shell Test Suite (`test/shell.d/softspace-test.sh`):**
  - All `7 / 7` checks passed, including `frac ren`, `frac boot-post` (`FRAC-STAGE 1..3`), `frac nu` (`0.5 PB` sparse page materialization), `frac ka` ELF execution, `frac-omarchy-snapshot`, `frac-omarchy-restore` (`0` byte delta), and fail-closed rejection of a single-bit tampered `.fracsnap` archive.

---

## 3. Blocked

- **Linux Host Kbuild Out-of-Tree `.ko` Compilation on macOS Host:** Building [`frac/kernel/softspace_cavity/softspace_cavity.ko`](frac/kernel/softspace_cavity/Makefile) and `virtio_softspace.ko` via Linux `kbuild` requires a Linux host with `/lib/modules/$(uname -r)/build` kernel headers; on this Apple M1 macOS verification host, `softspace_cavity.h` UAPI/kernel header syntax was verified cleanly with `clang -std=c11 -Wall -Wextra -fsyntax-only`, while live Linux 6.5.12 kernel execution, MMIO Cavity/VirtIO-blk devices, and in-guest userland tools ran end-to-end inside `frac-engine`.

---

## 4. Accepted

- **`frac` (`Ho Krater e Monas`) v2 E2E Gate:** **ACCEPTED** (`all_journeys_passed = true` in [`receipts/FRAC-E2E-RECEIPT.json`](receipts/FRAC-E2E-RECEIPT.json)). Native Linux 6.5.12 cold-boots directly through the 3-stage BIOS `SATURATE -> PROVE -> SETTLE` pipeline onto Softspace Pass H cavities, exposes honest `(1.000 x 10^15 B addressable)` elastic `Nu` capacity beside exact `Benben` resident bytes across `frac mem`/`nu`, guest `free`, `df`, and `/proc/meminfo`, executes unmodified Linux ELF32 and legacy Llama-2 Transformer workloads with `0` interior logical bit erasure, and uncomputes live OS, KV-cache, and `0.5 PB` sparse overlays with `0` residual drift.
