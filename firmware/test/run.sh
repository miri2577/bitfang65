#!/usr/bin/env bash
# Bitfang 65 – Tests der Firmware auf dem PC (ohne Hardware). Braucht cc und das ROM (basic/build.sh).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-test
E=../emu
cc -O2 -Wall -I$E/chipset -I$E/core -Isrc test/regs_test.c src/regs.c $E/core/cpu6502.c $E/core/machine.c \
   $E/chipset/pico.c $E/chipset/font.c -o build-test/regs_test
cc -O2 -Wall -DAUDIO_HOST_TEST -Isrc test/audio_test.c src/audio.c -lm -o build-test/audio_test
cc -O2 -Wall -DKB_TRANSLATE_ONLY -Isrc test/keyboard_test.c src/keyboard.c -o build-test/keyboard_test
python3 -I test/pio_slots.py src/bus.pio
./build-test/regs_test ../basic/build/bitfang65.rom
./build-test/audio_test
./build-test/keyboard_test
