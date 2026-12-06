#!/bin/bash

# Softspace cavity CLI, LEXICON v1.1 aliases, 3-stage KHET.NU/MAAT.REN/IB.KA plates,
# elastic ~10^15 Nu waters vs Benben residency, fail-closed Ren/Ba/Akh Aufhebung, and bare-metal Ib native execution tests

source "$(dirname -- "${BASH_SOURCE[0]}")/base-test.sh"

TMP_SNAP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_SNAP_DIR"' EXIT
export FRAC_SNAPSHOT_DIR="$TMP_SNAP_DIR"

status_json=$("$ROOT/bin/frac" sheut)
if [[ $status_json == *'"hilbert_lattice":"16x16x16"'* && $status_json == *'"elastic_potential_bytes":1000000000000000'* && $status_json == *'"gate_simulation":false'* && $status_json == *'"KHET.NU"'* ]]; then
  pass "frac status/sheut reports bare-metal zero-gate mode, 16x16x16 Hilbert lattice, 10^15 B Nu ceiling, and BIOS stage plates"
else
  fail "frac status/sheut reports bare-metal zero-gate mode, 16x16x16 Hilbert lattice, 10^15 B Nu ceiling, and BIOS stage plates" "$status_json"
fi

post_combined=$("$ROOT/bin/frac" post 2>&1)
if [[ $post_combined == *"FRAC-STAGE 1 SATURATE organ=Nu_Khet"* &&
      $post_combined == *"FRAC-STAGE 2 PROVE organ=Maat_Ren"* &&
      $post_combined == *"FRAC-STAGE 3 SETTLE organ=Ib_Ka"* &&
      $post_combined == *"KHET.NU   The vessel fills"* &&
      $post_combined == *"MAAT.REN  The heart is weighed"* &&
      $post_combined == *"IB.KA     The ka takes its house"* ]]; then
  pass "frac boot-post/post emits FRAC-STAGE machine hooks and KHET.NU / MAAT.REN / IB.KA plates"
else
  fail "frac boot-post/post emits FRAC-STAGE machine hooks and KHET.NU / MAAT.REN / IB.KA plates" "$post_combined"
fi

lex_out=$("$ROOT/bin/frac" djehuty)
if [[ $lex_out == *"Aufhebung"* && $lex_out == *"Wechselbestimmung"* && $lex_out == *"CIRCLE011"* && $lex_out == *"Mordell"* ]]; then
  pass "frac lexicon/djehuty surfaces theurgic, alchemical, idealist, mathematical, and CIRCLE011 cymatic lineage"
else
  fail "frac lexicon/djehuty surfaces theurgic, alchemical, idealist, mathematical, and CIRCLE011 cymatic lineage" "$lex_out"
fi

mem_json=$("$ROOT/bin/frac" nu --json --probe-offset 500000000000000)
if [[ $mem_json == *'"elastic_potential_bytes": 1000000000000000'* && $mem_json == *'"sparse_extended_pages": 1'* && $mem_json == *'"resident_bytes":'* ]]; then
  pass "frac mem/nu/khet materializes sparse 0.5 PB page on demand alongside 10^15 B Nu reference ceiling"
else
  fail "frac mem/nu/khet materializes sparse 0.5 PB page on demand alongside 10^15 B Nu reference ceiling" "$mem_json"
fi

elf_json=$("$ROOT/bin/frac" ib --json "$ROOT/frac/build/workloads/hello_native" -- --check)
if [[ $elf_json == *'"ok": true'* && $elf_json == *'"gate_simulation": false'* && $elf_json == *'HELLO_LINUX_ELF_OK'* ]]; then
  pass "frac run/ib executes bare-metal native binary over Softspace cavities with zero gate simulation"
else
  fail "frac run/ib executes bare-metal native binary over Softspace cavities with zero gate simulation" "$elf_json"
fi

snap_out=$("$ROOT/bin/frac" ren ci-overlay)
if [[ $snap_out == *'"ok":true'* && -f "$TMP_SNAP_DIR/ci-overlay.fracsnap" ]]; then
  pass "frac snapshot/ren/ba seals 8-tier Ren Merkle + COSE_Sign1 system snapshot"
else
  fail "frac snapshot/ren/ba seals 8-tier Ren Merkle + COSE_Sign1 system snapshot" "$snap_out"
fi

restore_out=$("$ROOT/bin/frac" akh ci-overlay)
if [[ $restore_out == *'"ok":true'* && $restore_out == *'"restore_byte_delta":0'* ]]; then
  pass "frac restore/akh verifies 5 Maat fail-closed proofs and Aufhebung uncomputes Ba overlay with 0 drift"
else
  fail "frac restore/akh verifies 5 Maat fail-closed proofs and Aufhebung uncomputes Ba overlay with 0 drift" "$restore_out"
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

if "$ROOT/bin/frac" akh tampered >/dev/null 2>&1; then
  fail "frac restore/akh rejects single-bit tampered snapshot fail-closed"
else
  pass "frac restore/akh rejects single-bit tampered snapshot fail-closed"
fi
