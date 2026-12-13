#!/usr/bin/env bash
# Vorschau der Platzierung als PNG: hardware/build/preview.png
set -e
cd "$(dirname "$0")/../../hardware"
KC="flatpak run --command=kicad-cli org.kicad.KiCad"
$KC pcb export svg --mode-single --fit-page-to-board --exclude-drawing-sheet \
    --layers "Edge.Cuts,F.Courtyard,F.Fab,F.Cu,B.Cu" -o build/preview.svg bitfang65.kicad_pcb >/dev/null
inkscape build/preview.svg --export-type=png --export-filename=build/preview.png --export-width=${1:-1800} --export-background=white >/dev/null 2>&1
echo build/preview.png
