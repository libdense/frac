#!/bin/bash

set -euo pipefail

source "$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)/base-test.sh"

# default/splash/ui/Stages.qml draws frac's boot stages under the boot splash
# from the FRAC-STAGE lines its BIOS hook writes to /run/frac/boot-stages.log.
# Reading those lines is plain JavaScript, so it runs here without Qt.

run_node_test <<'JS'
const fs = require('fs')
const source = fs.readFileSync(root + '/default/splash/ui/Stages.qml', 'utf8')
const functions = ['parse', 'grouped', 'reference', 'rows'].map(name => {
  const match = source.match(new RegExp('function ' + name + '\\([^]*?\\n  \\}'))
  return match ? match[0] : ''
}).join('\n')
const plate = new Function('plate', functions + '\nreturn {parse, rows}')({rowSlots: 5})

const stages = plate.parse([
  'FRAC-STAGE 1 SATURATE organ=Nu_Khet cavities=606208 particles=4849664 resident_bytes=77594624 device=Apple_M1_Metal_Pass_H ms=6.167 interior_erasure=0 status=pass',
  'frac  I   KHET.NU   The vessel fills ...........  SATURATE  pass  nigredo  cavities=606208',
  'FRAC-STAGE 2 PROVE organ=Maat_Ren resident_bytes=2277376 addressable_ref_bytes=1000000000000000 ren=282956087ba01a6c decode_err=0 uncompute_err=0 restore_abs_err=0.0 ms=101.135 status=pass',
  'FRAC-STAGE 3 SETTLE organ=Ib_Ka active_pages=4096 resident_bytes=16777216 gbps=31.35 status=pass',
  'FRAC-STAGE 3 SETTLE organ=Ib_Ka active_pages=4096 resident_bytes=16777216 gbps=30.02 status=fail',
].join('\n'))

assertDeepEqual(stages.map(stage => stage.number + ' ' + stage.verb), ['1 SATURATE', '2 PROVE', '3 SETTLE'],
  'one cell a stage, and the console plates in the log are skipped')
assertEqual(stages[2].values.status, 'fail', "a stage's latest line wins")
assertDeepEqual(plate.parse('').length, 0, 'a boot without frac draws no plate')
assertDeepEqual(plate.rows(stages[1]).slice(1, 3).map(row => row.value), ['2,277,376 B', '(1.000 × 10¹⁵ B addressable)'],
  'the addressable ceiling is a reference dimension under the resident bytes')
assertDeepEqual(plate.rows(stages[2]).map(row => row.label), ['resident', 'active pages', 'throughput'],
  'a key the line leaves out is left out')
JS
