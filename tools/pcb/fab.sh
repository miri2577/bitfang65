#!/usr/bin/env bash
# Fertigungsdaten für JLCPCB: hardware/build/fab/ und hardware/build/bitfang65-fab.zip
set -e
cd "$(dirname "$0")/../../hardware"
KC="flatpak run --command=kicad-cli org.kicad.KiCad"
rm -rf build/fab && mkdir -p build/fab
$KC pcb drc --severity-error --exit-code-violations -o build/drc.rpt bitfang65.kicad_pcb || { echo "DRC-Fehler, siehe build/drc.rpt"; exit 1; }
$KC pcb export gerbers --layers "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Mask,B.Mask,F.Silkscreen,B.Silkscreen,Edge.Cuts" \
    --subtract-soldermask --no-x2 -o build/fab/ bitfang65.kicad_pcb >/dev/null
$KC pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 \
    -o build/fab/ bitfang65.kicad_pcb >/dev/null
$KC sch export bom --fields "Reference,Value,Footprint,\${QUANTITY}" --labels "Bauteile,Wert,Footprint,Anzahl" \
    --group-by "Value,Footprint" --ref-range-delimiter "" -o build/stueckliste.csv bitfang65.kicad_sch >/dev/null
(cd build/fab && rm -f ../bitfang65-fab.zip && zip -q ../bitfang65-fab.zip *)
ls build/fab; echo "→ build/bitfang65-fab.zip, build/stueckliste.csv"
