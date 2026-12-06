#!/bin/bash
set -euo pipefail

ROOT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
FIXTURES="$ROOT_DIR/frac/fixtures"
SYSROOT_INC="$ROOT_DIR/frac/workloads/rv32_linux_sysroot/include"
SYSROOT_RT="$ROOT_DIR/frac/workloads/rv32_linux_sysroot/rv32_libc_libm_rt.c"
BUILD_DIR="$ROOT_DIR/frac/build"

mkdir -p "$FIXTURES" "$BUILD_DIR"

# Locate LLVM Clang with RISC-V target + lld support
RV_CLANG=""
for cand in "/opt/homebrew/opt/llvm/bin/clang" "$(command -v clang || true)"; do
  if [[ -n $cand && -x $cand ]] && "$cand" --print-targets 2>/dev/null | grep -q riscv32; then
    RV_CLANG="$cand"
    break
  fi
done

PYTHON3="python3"
for py in "/usr/bin/python3" "/opt/homebrew/bin/python3" "$(command -v python3 || true)"; do
  if [[ -n $py && -x $py ]] && "$py" -c "import numpy" 2>/dev/null; then
    PYTHON3="$py"
    break
  fi
done

export PATH="/opt/homebrew/opt/llvm/bin:/opt/homebrew/bin:$PATH"

if [[ -z $RV_CLANG ]]; then
  if [[ -f "$FIXTURES/legacy_llama2.elf" && -f "$FIXTURES/frac_initrd.cpio" ]]; then
    echo "[workloads] Using prebuilt RV32IMA ELF & initramfs fixtures"
    exit 0
  fi
  echo "ERROR: RISC-V capable clang not found and prebuilt fixtures missing" >&2
  exit 1
fi

# Train/export deterministic 4-layer Llama2 fp32 checkpoint if needed
if [[ ! -f "$FIXTURES/frac_tiny_llm.bin" ]]; then
  "$PYTHON3" "$ROOT_DIR/frac/workloads/train_tiny_weights.py" "$FIXTURES/frac_tiny_llm.bin"
fi

# Linker script for contiguous 0-based PIE ELF -> uClinux bFLT v4 conversion
BFLT_LD="$BUILD_DIR/rv32_bflt.ld"
cat >"$BFLT_LD" <<'EOF'
ENTRY(_start)
SECTIONS {
  . = 0x0;
  .text : {
    *(.text.start)
    *(.text .text.*)
  }
  .rodata : ALIGN(16) {
    *(.rodata .rodata.* .srodata .srodata.*)
  }
  .rela.dyn : ALIGN(4) {
    *(.rela.*)
  }
  .got : ALIGN(16) {
    *(.got .got.*)
  }
  .data : ALIGN(16) {
    *(.data .data.* .sdata .sdata.*)
  }
  .bss : ALIGN(16) {
    *(.bss .bss.* .sbss .sbss.* COMMON)
  }
  /DISCARD/ : {
    *(.comment .note* .eh_frame*)
  }
}
EOF

COMMON_RV_FLAGS=(
  --target=riscv32-unknown-linux-gnu
  -march=rv32ima
  -mabi=ilp32
  -O2
  -ffreestanding
  -fno-builtin
  -nostdlib
  -nostdinc
  -isystem "$SYSROOT_INC"
  -isystem "$("$RV_CLANG" -print-resource-dir)/include"
  -fuse-ld=lld
  -mno-relax
)

build_elf_and_bflt() {
  local src="$1"
  local name="$2"

  # 1. Standard static Linux RISC-V ELF32 executable (`ET_EXEC` at default 0x10000)
  "$RV_CLANG" "${COMMON_RV_FLAGS[@]}" \
    -static -Wl,-e,_start \
    "$SYSROOT_RT" "$src" \
    -o "$FIXTURES/${name}.elf"

  # 2. Position-independent 0-based RV32IMA ELF -> uClinux bFLT v4 for in-kernel Linux 6.5.12 execution
  "$RV_CLANG" "${COMMON_RV_FLAGS[@]}" \
    -fPIE -pie -Wl,--no-dynamic-linker -Wl,-T,"$BFLT_LD" \
    "$SYSROOT_RT" "$src" \
    -o "$BUILD_DIR/${name}_pie.elf"

  python3 "$ROOT_DIR/frac/tools/elf2bflt.py" "$BUILD_DIR/${name}_pie.elf" "$FIXTURES/${name}.bflt"
}

build_elf_and_bflt "$ROOT_DIR/frac/workloads/hello_linux_elf.c" "hello_linux"
build_elf_and_bflt "$ROOT_DIR/frac/workloads/frac_guest_probe.c" "frac_guest_probe"
build_elf_and_bflt "$ROOT_DIR/frac/workloads/frac_mem_guest.c" "frac_mem_guest"
build_elf_and_bflt "$ROOT_DIR/frac/workloads/legacy_llama2_c.c" "legacy_llama2"

python3 "$ROOT_DIR/frac/tools/pack_initramfs.py" "$ROOT_DIR"
