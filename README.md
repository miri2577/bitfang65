# Bitfang 65

Ein selbst entworfener 8-Bit-Rechner auf einer Platine: echter NMOS-6502, echte Commodore-Chips (2× CIA, SID nachrüstbar), ein Yamaha YM2149 – und ein RP2350B als „Chipsatz“, der nachbildet, was es nicht mehr zu kaufen gibt.

**Ziel:** möglichst viele 8-Bit-Programme auf einem Gerät – eigenes BASIC, Apple IIe und C64, später PET und VIC-20.

> Stand: **Etappe 5 läuft (Dezember 2026)**. Schaltplan, CPLD, Emulator, ROM und Pico-Grundfirmware sind fertig; die Platine ist platziert, das Verlegen läuft.

## Eckdaten

| | |
|---|---|
| CPU | NMOS 6502, 0,985 / 1,023 / 2 MHz (vom Pico erzeugt) |
| Speicher | 512 KB SRAM (AS6C4008), 512 KB Flash mit ROM-Bänken (SST39SF040); 128-KB-Typen passen (RAM per Jumper) |
| Modi | eigener Modus mit MS BASIC 1.1, Apple IIe, C64; PET und VIC-20 später |
| Chipsatz | WeAct Studio RP2350B Core (48 GPIO): Takt, Video, Disk II/1541, USB-Host, Menü |
| Bild | HDMI (Adafruit DVI Breakout) und Cinch PAL, erzeugt vom RP2350B |
| Ton | YM2149 als Mockingboard, Pico-PWM; zwei SID-Fassungen zum Nachrüsten (6581/8580/ARMSID/SwinSID/FPGASID, SID 2 als Stereo-SID); Mischung auf Cinch L/R und über HDMI |
| Ein-/Ausgabe | 2× CIA 6526, 2× W65C22, W65C51 (RS-232 + WLAN-Modem über ESP32-C3) |
| Eingabe | USB-Tastatur/-Maus/-Gamepad, 2 Joystick-Ports (Atari-Standard), Stecker für Original-C64-Tastatur |
| Speicher extern | SD-Karte am Pico: Disk II / ProDOS (Apple), 1541 (C64), Dateien (eigener Modus) |
| Logik | CPLD ATF1508AS (MMU/PLA-Ersatz, Chip-Selects), 3× 74LVC245 als Pegelwandler |
| Platine | 270 × 180 mm, 4 Lagen, Durchsteckteile, alle Chips gesockelt, 3D-Druck-Gehäuse |
| Reserven | Erweiterungsport 2×25 (kompletter Bus, 5/3,3/12 V), MCP23017 mit 16 Zusatzpins am Pico, 3-A-Versorgung |
| Kosten | ca. 131 € Bauteile pro Gerät ohne SID, ca. 60 € für 5 Platinen, je SID ca. 35 €, Programmer XGecu T48 einmalig ca. 50 € |

## Inhalt

- **Konzept online:** https://miri2577.github.io/bitfang65/ – Platinenbild, Blockschaltbild, Speicherkarten, Pin-Budget, Stückliste, Bauplan und Risiken.
- [`konzept/index.html`](konzept/index.html) – dieselbe Seite als Datei.
- [`hardware/bitfang65-schaltplan.pdf`](hardware/bitfang65-schaltplan.pdf) – Schaltplan (KiCad 10, 6 Blätter), Projekt in [`hardware/`](hardware/).
- [`docs/schaltung.md`](docs/schaltung.md) – jede Verbindungsentscheidung mit Begründung, Pinbelegungen, bekannte ERC-Meldungen.
- [`docs/cpld.md`](docs/cpld.md) – Speicherkarten aller Modi, Apple-IIe-MMU, C64-PLA; Logik in [`hardware/cpld/`](hardware/cpld/) mit Testbench.
- [`docs/timing.md`](docs/timing.md) – Bus-Timing bei 1 und 2 MHz mit Datenblattwerten.
- [`docs/pico-schnittstelle.md`](docs/pico-schnittstelle.md) – Register $C000–$C00F zwischen 6502 und Pico (eigener Modus).
- [`emu/`](emu/) – Emulator für den eigenen Modus; Bauen mit CMake + MSVC + SDL2, `cputest` prüft den CPU-Kern.
- [`basic/`](basic/) – ROM des eigenen Modus: `build.sh` übersetzt Microsofts `m6502.asm` und baut mit cc65 `build/bitfang65.rom`.
- [`tools/schgen/`](tools/schgen/) – Generator: Der Schaltplan entsteht aus `design.py` (`python -I tools/schgen/gen.py hardware`).

## Bauplan

1. ✓ Konzept
2. ✓ Schaltplan in KiCad 10 (erzeugt, ERC sauber), CPLD-Logik simuliert und gefittet (76/128 Makrozellen, Pins wie im Schaltplan), Timing gerechnet
3. ✓ Emulator und eigenes ROM: Emulator (C/SDL2, `emu/`) läuft, 6502-Kern besteht Dormanns Funktionstest; Microsofts BASIC 1.1 aus dem MIT-Quelltext übersetzt (`tools/m10toca65.py`, `basic/`), startet mit 48 383 Bytes frei; dazu Bildschirmeditor wie beim C64 und eigene Befehle für Grafik, Ton und SD-Karte ([`docs/basic.md`](docs/basic.md)), Maschinensprache-Monitor mit Assembler ([`docs/monitor.md`](docs/monitor.md)).; Selbsttest-ROM für die Inbetriebnahme ([`docs/selbsttest.md`](docs/selbsttest.md))
4. ✓ Pico-Grundfirmware für den RP2350B (`firmware/`): Bus-Schnittstelle per PIO auf eigenem Kern, Takt 1/2 MHz, HDMI 640×480, USB-Tastatur DE/US, SD-Karte (FatFs), Ton mit PLAY, Menü; gebaut und am PC getestet, Prüfung an der Hardware in Etappe 6 ([`docs/firmware.md`](docs/firmware.md))
5. Layout und Bestellung – Platine aus Skripten erzeugt und platziert (270 × 180 mm, `tools/pcb/`), Verlegen mit Freerouting offen ([`docs/platine.md`](docs/platine.md))
6. Bestücken, eigener Modus
7. Apple-IIe-Modus
8. C64-Modus (VIC-II-Nachbildung)
9. Gehäuse
10. Später: HDMI-Ton, PET, VIC-20, WLAN-Download, BASIC-Konverter

## ROMs

Dieses Repository enthält **keine** urheberrechtlich geschützten ROM-Abbilder. Für den C64-Modus gibt es die freien OpenROMs des MEGA65-Projekts oder lizenzierte Original-ROMs (z. B. C64 Forever). Für den Apple-IIe-Modus wird ein Abbild aus einem eigenen Gerät benötigt.

## Lizenz

- **Hardware** (Schaltplan, Platinenlayout, Gehäuse, Konzept-Dokumentation): [CERN-OHL-S-2.0](LICENSE-HARDWARE). Wer die Hardware verändert und weitergibt, muss die geänderten Quellen ebenfalls offenlegen.
- **Software** (ROM-Quelltexte, Pico- und ESP32-Firmware, Werkzeuge): [MIT](LICENSE-SOFTWARE).

Fremde ROM-Abbilder sind von diesen Lizenzen nicht erfasst und nicht Teil des Repositorys.
