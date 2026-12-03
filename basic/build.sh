#!/usr/bin/env bash
# Baut das ROM des eigenen Modus: BASIC (aus Microsofts Quelltext übersetzt) + BIOS → build/bitfang65.rom
#   BASIC_SRC – m6502.asm aus github.com/microsoft/BASIC-M6502 (Standard E:/Tools/BASIC-M6502/m6502.asm)
#   CC65      – Ordner mit ca65/ld65                             (Standard /e/Tools/cc65/bin)
#   PY        – Python 3                                         (Standard python)
set -euo pipefail
cd "$(dirname "$0")"
BASIC_SRC="${BASIC_SRC:-E:/Tools/BASIC-M6502/m6502.asm}"
CC65="${CC65:-/e/Tools/cc65/bin}"
PY="${PY:-python}"
mkdir -p build
"$PY" -I ../tools/m10toca65.py "$BASIC_SRC" msbasic.s
"$CC65/ca65" -o build/msbasic.o -l build/msbasic.lst msbasic.s
"$CC65/ca65" -o build/bios.o -l build/bios.lst bios.s
"$CC65/ca65" -o build/ext.o -l build/ext.lst ext.s
"$CC65/ca65" -o build/mon.o -l build/mon.lst mon.s
"$CC65/ld65" -C bitfang65.cfg -o build/bitfang65.rom -m build/bitfang65.map -Ln build/bitfang65.lbl \
    build/msbasic.o build/bios.o build/ext.o build/mon.o 2>&1 | grep -v 'BASIC_ZP\|Initialized data' || true
grep -E '^(BASIC_ROM|BIOS|VECTORS) ' build/bitfang65.map
echo "ROM: $(pwd)/build/bitfang65.rom"
