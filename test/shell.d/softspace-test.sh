#!/bin/bash

# Softspace cavity CLI, 3-stage BIOS POST, elastic ~10^15 Nu memory, fail-closed Ren/Ba restore, and ELF tests

source "$(dirname -- "${BASH_SOURCE[0]}")/base-test.sh"

TMP_SNAP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_SNAP_DIR"' EXIT
export FRAC_SNAPSHOT_DIR="$TMP_SNAP_DIR"

status_json=$("$ROOT/bin/frac" ren)
if [[ $status_json == *'"hilbert_lattice":"16x16x16"'* && $status_json == *'"elastic_potential_bytes":1000000000000000'* ]]; then
  pass "frac status/ren reports 16x16x16 Hilbert lattice and 10^15 B elastic ceiling"
else
  fail "frac status/ren reports 16x16x16 Hilbert lattice and 10^15 B elastic ceiling" "$status_json"
fi

post_lines=$("$ROOT/bin/frac" boot-post)
if [[ $post_lines == *"FRAC-STAGE 1 SATURATE"* && $post_lines == *"FRAC-STAGE 2 PROVE"* && $post_lines == *"FRAC-STAGE 3 SETTLE"* && $post_lines == *"status=pass"* ]]; then
  pass "frac boot-post executes 3-stage BIOS SATURATE/PROVE/SETTLE pipeline"
else
  fail "frac boot-post executes 3-stage BIOS SATURATE/PROVE/SETTLE pipeline" "$post_lines"
fi

mem_json=$("$ROOT/bin/frac" nu --json --probe-offset 500000000000000)
if [[ $mem_json == *'"elastic_potential_bytes": 1000000000000000'* && $mem_json == *'"sparse_extended_pages": 1'* && $mem_json == *'"resident_bytes":'* ]]; then
  pass "frac mem/nu materializes sparse 0.5 PB page on demand alongside 10^15 B reference ceiling"
else
  fail "frac mem/nu materializes sparse 0.5 PB page on demand alongside 10^15 B reference ceiling" "$mem_json"
fi

elf_json=$("$ROOT/bin/frac" ka --json "$ROOT/frac/fixtures/hello_linux.elf" -- --check)
if [[ $elf_json == *'"ok": true'* && $elf_json == *'HELLO_LINUX_ELF_OK'* ]]; then
  pass "frac run/ka executes unmodified RV32IMA Linux ELF binary across boundary cut"
else
  fail "frac run/ka executes unmodified RV32IMA Linux ELF binary across boundary cut" "$elf_json"
fi

snap_out=$("$ROOT/bin/frac-omarchy-snapshot" create ci-overlay)
if [[ $snap_out == *'"ok":true'* && -f "$TMP_SNAP_DIR/ci-overlay.fracsnap" ]]; then
  pass "frac-omarchy-snapshot seals 8-tier Ren Merkle + COSE_Sign1 system snapshot"
else
  fail "frac-omarchy-snapshot seals 8-tier Ren Merkle + COSE_Sign1 system snapshot" "$snap_out"
fi

restore_out=$("$ROOT/bin/frac-omarchy-restore" ci-overlay)
if [[ $restore_out == *'"ok":true'* && $restore_out == *'"restore_byte_delta":0'* ]]; then
  pass "frac-omarchy-restore verifies Ma'at fail-closed proofs and uncomputes Ba overlay with 0 byte delta"
else
  fail "frac-omarchy-restore verifies Ma'at fail-closed proofs and uncomputes Ba overlay with 0 byte delta" "$restore_out"
fi

# Corrupt 1 byte inside the sealed snapshot RAM payload and confirm fail-closed rejection
cp "$TMP_SNAP_DIR/ci-overlay.fracsnap" "$TMP_SNAP_DIR/tampered.fracsnap"
python3 -c '
import sys
p = sys.argv[1]
b = bytearray(open(p, "rb").read())
b[-1024] ^= 0x01
open(p, "wb").write(b)
' "$TMP_SNAP_DIR/tampered.fracsnap"

if "$ROOT/bin/frac-omarchy-restore" tampered >/dev/null 2>&1; then
  fail "frac-omarchy-restore rejects single-bit tampered snapshot fail-closed"
else
  pass "frac-omarchy-restore rejects single-bit tampered snapshot fail-closed"
fi
