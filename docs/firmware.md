# Bitfang 65 – Pico-Grundfirmware (Etappe 4)

Firmware für den RP2350B (WeAct Studio RP2350B Core) im eigenen Modus. Quelltext in [`firmware/`](../firmware/).

## Aufteilung

| Teil | Wo | Datei |
|---|---|---|
| Takt und Bus | PIO0 (1 Zustandsautomat, 31 Befehle) + Kern 1 | `src/bus.pio`, `src/bus.c` |
| Register $C000–$C00F | Kern 1 antwortet, Kern 0 rechnet | `src/regs.c` |
| Bildschirm, Befehle, Editor | Kern 0, derselbe Code wie im Emulator | `emu/chipset/pico.c` |
| HDMI 640 × 480 bei 60 Hz | HSTX + 2 DMA-Kanäle, ein kurzer Interrupt je Zeile | `src/video.c` |
| USB-Tastatur (Deutsch/US) | PIO1 (PIO-USB, Pinfenster GP16–47) + TinyUSB-Host | `src/keyboard.c` |
| SD-Karte (FAT, lange Namen) | SPI0, FatFs R0.15a | `src/sdcard.c`, `src/files.c` |
| Ton: SOUND, PLAY, QUIET | PWM an GP31, DMA mit 31,5 kHz | `src/audio.c` |
| Modus, /RESET, Tasten, Jumper, DISK-LED | MCP23017 an I²C1 | `src/mcp.c` |
| Menü (F12 oder Taste MENÜ) | Kern 0, CPU steht über RDY | `src/menu.c` |
| TOD 50 Hz, 74HCT595 auf „keine Taste“ | PWM, GPIO | `src/main.c` |

Systemtakt 252 MHz (Kernspannung 1,20 V, Flash mit 84 MHz). Daraus ergeben sich genau 25,2 MHz Pixeltakt und ein PIO-Teiler von 3,9375 für 1 MHz.

## Busablauf

Ein Buszyklus hat im PIO-Programm genau 64 Schritte. Die Frequenz stellt der Teiler ein: 1,0 MHz (eigener Modus), 2 MHz (Turbo); 0,985 und 1,023 MHz folgen mit C64 und Apple.

1. **Schritt 0–31 (PHI2 low):** Ab Schritt 28 liest der PIO A0–A7 über U14, dann A8–A15 und R/W über U15.
2. **Schritt 32:** PHI2 beginnt. Der PIO schickt Adresse und R/W an Kern 1.
3. **Lesezyklus:** Kern 1 antwortet in jedem Zyklus. Liegt die Adresse in $C000–$C00F, treibt U16 die Daten ab Schritt 41 auf den Bus, bis Schritt 16 des nächsten Zyklus.
4. **Schreibzyklus:** Der PIO liest die Daten in Schritt 62 und schickt sie an Kern 1.

Antwortet Kern 1 zu spät, hält der PIO an (PHI2 bleibt high). Der Zyklus wird dann länger, bleibt aber richtig. Der heiße Pfad in Kern 1 braucht etwa zehn Befehle. Kern 1 läuft ohne Interrupts und nur aus dem SRAM; `firmware/test/pio_slots.py` zählt die Schritte nach.

## Register zwischen den Kernen

Kern 1 hält selbst alles, was die CPU sofort zurücklesen kann:
- Parameter P0–P7
- DATA-Puffer in beide Richtungen
- Tastaturpuffer
- eine Schattenkopie des Cursors, die CHROUT genauso nachführt wie `pico.c`

Schreibzugriffe gehen als Ereignisse in Schreibreihenfolge an Kern 0. Ein Befehl setzt sofort `STATUS` Bit 7. Kern 0 löscht es, sobald das Ergebnis bereitliegt; danach übernimmt Kern 1 Parameter, Daten und Cursor.

## Bauen

```
# einmalig: Arm GNU Toolchain 14.2, pico-sdk 2.2.0 (mit tinyusb), Pico-PIO-USB
export PATH=…/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi/bin:$PATH
cmake -S firmware -B firmware/build -DPICO_SDK_PATH=…/pico-sdk -DPICO_PIO_USB_PATH=…/Pico-PIO-USB
cmake --build firmware/build
```

Ergebnis: `firmware/build/bitfang65_fw.uf2` (etwa 95 KB Flash, 72 % RAM, davon 256 KB Bildspeicher).

**Aufspielen:** Am WeAct-Board BOOT halten und RST drücken, dann die UF2-Datei auf das Laufwerk `RP2350` kopieren.

## Tests ohne Hardware

`firmware/test/run.sh` übersetzt und startet:

| Test | Prüft |
|---|---|
| `pio_slots.py` | 64 Schritte je Zyklus in allen drei Fällen, Zeitpunkte der Signalwechsel |
| `regs_test.c` | Das echte BASIC-ROM läuft zweimal im Emulator: direkt und über `regs.c`, wobei Kern 0 zufällig 1–5000 Takte zu spät kommt. Die Bildschirme werden in 24 Abschnitten verglichen (Rollen, Editor, INPUT, SAVE/LOAD, DIR, Grafik, Monitor). Dazu kommen 2 Mio. Zufallszeichen für den Schattencursor. |
| `audio_test.c` | Frequenz und Länge von SOUND, Notenlängen, Punkte, Pausen und Stimmen von PLAY |
| `keyboard_test.c` | Deutsche und US-Belegung, AltGr, Sondertasten |

## Erst am Muster prüfbar (Etappe 6)

- **Bus:** Abtastzeitpunkte am Oszilloskop gegen `docs/timing.md` messen. Bei Bedarf die Schritte im PIO-Programm verschieben; nur die Gesamtzahl 64 muss bleiben.
- **HDMI:** Bild am Monitor prüfen (RGB565-Kanalzuordnung, Polarität der Paare).
- **Peripherie:** USB-Tastaturen mit Low- und Full-Speed, SD-Karten SDSC/SDHC/SDXC.
- **Takt:** 252 MHz bei 1,20 V. Falls ein Board das nicht schafft, gibt es zwei Auswege: 240 MHz mit leicht falschem Pixeltakt oder eine zweite PLL für HSTX.

## Später

Cinch-Bild (GP42–45), Uhrzeit vom ESP32-C3, Einstellungen im Flash speichern, Maus und Gamepad, CPLD über JTAG am MCP23017 programmieren, Apple- und C64-Modus.

## Hinweis zum WeAct-Board

Unter dem Board gibt es einen Platz für ein zweites Flash oder PSRAM, dessen CS an GP0 hängt. GP0 ist bei uns PD0. Den Platz **leer lassen**.
