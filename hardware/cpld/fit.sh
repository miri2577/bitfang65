#!/usr/bin/env bash
# Baut die JED-Datei für den ATF1508AS:  Yosys → EDIF → Microchip-Fitter fit1508.exe
#   OSS_CAD  – Ordner der OSS CAD Suite      (Standard E:/Tools/oss-cad-suite)
#   ATF15XX  – Ordner von atf15xx_yosys       (Standard E:/Tools/atf15xx_yosys, Windows-Pfad für Yosys)
#   FITTER   – Ordner mit fit1508.exe, aprim.lib, atmel.std (Standard $ATF15XX/vendor)
#   PY       – Python 3                        (Standard python)
# Ergebnis in hardware/cpld/build/: bitfang65_cpld.jed, .fit (Bericht), .vo (Gatter-Netzliste)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$HERE/../.."
OSS_CAD="${OSS_CAD:-/e/Tools/oss-cad-suite}"
ATF15XX="${ATF15XX:-E:/Tools/atf15xx_yosys}"
FITTER="${FITTER:-$ATF15XX/vendor}"
PY="${PY:-python}"
export PATH="$OSS_CAD/bin:$OSS_CAD/lib:$PATH"

mkdir -p "$HERE/build" && cd "$HERE/build"
N=bitfang65_cpld
{ cat "$HERE/$N.v"; echo; "$PY" -I "$ROOT/tools/cpld_pins.py"; } > "$N.v"

yosys -q -l yosys.log -p "
read_liberty -lib $ATF15XX/cells.lib
read_verilog $N.v
tribuf
synth -flatten -noabc -auto-top
techmap -map $ATF15XX/techmap.v -D skip_DFFE_XX_
simplemap
dfflibmap -liberty $ATF15XX/cells.lib
abc -liberty $ATF15XX/cells.lib
iopadmap -bits -inpad INBUF Q:A -outpad BUF A:Q -toutpad TRI ENA:A:Q -tinoutpad bibuf EN:Q:A:PAD
clean
hierarchy
splitnets -format _
rename -wire -suffix _reg t:*DFF*
rename -wire -suffix _comb
delete t:\$scopeinfo
write_edif -lsbidx $N.edif"

grep '^//PIN:' "$N.v" | sed 's#^//PIN: ##' > "$N.pin"
rm -f "$N.fit"
WF="$(cygpath -w "$FITTER")"
"$FITTER/fit1508.exe" -i "$N.edif" -ifmt edif -o "$N.jed" -lib "$WF\\aprim.lib" \
    -tech ATF1508AS -device PLCC84 -tpd 10 \
    -preassign keep -tdi_pullup on -tms_pullup on -output_fast off -xor_synthesis on > fitter.log 2>&1 || true

[ -f "$N.fit" ] || { echo "Kein Fitter-Bericht, siehe build/fitter.log"; tail -20 fitter.log; exit 1; }
grep -E '^Total|^\$Device|^[A-H]:' "$N.fit" || true
[ -f "$N.jed" ] && echo "JED: $HERE/build/$N.jed"
