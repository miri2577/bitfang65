#!/usr/bin/env bash
# Baut das Selbsttest-ROM build/selftest.rom (12 KB, $D000–$FFFF) mit cc65.
set -euo pipefail
cd "$(dirname "$0")"
CC65="${CC65:-/e/Tools/cc65/bin}"
mkdir -p build
"$CC65/ca65" -o build/selftest.o -l build/selftest.lst selftest.s
"$CC65/ld65" -C selftest.cfg -o build/selftest.rom -m build/selftest.map build/selftest.o
grep -E '^(CODE|VECTORS) ' build/selftest.map
# Erwartete Flash-Summe (so zeigt sie der Test bei "FLASH-SUMME" an)
od -An -v -tu1 build/selftest.rom | awk '{for(i=1;i<=NF;i++)s+=$i} END{printf "Summe D000-FFFF: %04X\n", s%65536}'
