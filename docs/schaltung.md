# Bitfang 65 – Schaltungsbeschreibung (Rev C, Schaltplan-Grundlage)

Diese Datei hält jede Verbindungsentscheidung fest. Der KiCad-Schaltplan in `hardware/` wird daraus mit
`tools/schgen` erzeugt (Quelle der Wahrheit: `tools/schgen/design.py`).
Stand: Etappe 2, 3.12.2026. Punkte mit **[prüfen]** werden vor der Fertigung am Datenblatt oder am Muster verifiziert.

## 1. Versorgung

| Netz | Quelle | Verbraucher |
|---|---|---|
| `+5V` | USB-B → Polyfuse 3 A → Schalter | alle 5-V-Chips, CPLD, WeAct-Pin „5V“, ESP32-C3 (5V), DVI-Modul, Joystick-Pin 7 (über Polyfuse 500 mA), Erweiterungsport |
| `+3V3` | LDL1117S33 / LM1117-3.3 (TO-220, 800 mA) aus `+5V` | 3× 74LVC245, MCP23017, SD-Modul |
| `+3V3_PICO` | LDO auf dem WeAct-Board | nur Pico selbst, **nicht** mit `+3V3` verbinden |
| `+15V` | MC34063 Aufwärtswandler aus `+5V` (~150 mA) | Linearregler |
| `+12V` | 7812 aus `+15V` | SID-VDD (6581), TL072, Erweiterungsport |
| `+9V` | 78L09 aus `+12V` | SID-VDD (8580), per Jumper je SID |

- Jeder Chip bekommt 100 nF direkt am Versorgungspin, jede Chipreihe einen 10-µF-Elko.
- 4-Lagen-Aufbau: L2 = GND-Fläche, L3 = `+5V`-Fläche mit Inseln für `+3V3` und `+12V`.

## 2. Takt und Reset

- Der Pico erzeugt den CPU-Takt per PIO an **GP9**, invertiert. Ein Gatter des 74ACT04 (U21) macht daraus `PHI0` (33 Ω in Serie) für den 6502 (Pin 37). Die Frequenz hängt vom Modus ab: 0,985 MHz (C64 PAL), 1,023 MHz (Apple), 1,0 MHz (eigener Modus), Turbo 2 MHz nur im eigenen Modus.
- 6502 `PHI2` (Pin 39) → zwei 74ACT04-Gatter → 33 Ω → `PHI2B`. Ein 74HCT04 wäre zu langsam: `PHI2B` muss 0–20 ns nach PHI2 fallen (siehe `docs/timing.md`). `PHI2B` versorgt CIAs, VIAs, ACIA, SIDs, CPLD, YM2149-CLOCK und den Erweiterungsport.
- `/PHI0_OUT` geht zusätzlich direkt an den CPLD (GCLK2): Er beendet dort Schreibimpulse und übernimmt die Register etwa 40 ns vor dem Ende von PHI2 (siehe `docs/timing.md`).
- Für Turbo **6502A oder 6502B** kaufen. CIAs und SIDs werden im Turbo vom CPLD nicht angesprochen.
- `/RESET`: DS1813-5 (Open Drain, 4,7 kΩ Pull-up, entprellt die RESET-Taste) plus SN7407-Kanal, gesteuert vom MCP23017 GPA4. Geht an 6502, CIAs, VIAs, ACIA, SIDs, YM2149 (über VIA2 PB2 zusätzlich), CPLD, Erweiterungsport.
- `/IRQ` wird verdrahtet-ODER zusammengeführt, mit 3,3 kΩ Pull-up. Quellen: CIA1 /IRQ, VIA1 /IRQ, VIA2 /IRQ, ACIA /IRQ, SN7407 (Pico GP26), Erweiterungsport.
- `/NMI` wird verdrahtet-ODER zusammengeführt, mit 3,3 kΩ Pull-up. Quellen: CIA2 /IRQ (wie beim C64), SN7407 (Pico GP27; der Pico löst damit auch RESTORE aus), Erweiterungsport.
- `RDY`: Pull-up 3,3 kΩ, SN7407 (Pico GP25) für das Anhalten der CPU wie bei den VIC-II-Badlines. Dazu kommt der Erweiterungsport.
- 6502 `SO` (Pin 38) über 4,7 kΩ an `+5V`. `SYNC` (Pin 7) geht an den Erweiterungsport.

## 3. Bus und Pico (RP2350B, WeAct Core)

Gemultiplext wie bei A2Pico: Acht Pico-Pins `PD0–PD7` lesen nacheinander A0–A7, A8–A15 und D0–D7.

| Chip | A-Seite (5 V) | B-Seite (Pico) | DIR | /OE |
|---|---|---|---|---|
| U14 74LVC245 | A0–A7 | PD0–PD7 | fest A→B | GP10 `OE_AL` |
| U15 74LVC245 | A8–A15 | PD0–PD7 | fest A→B | GP11 `OE_AH` |
| U16 74LVC245 | D0–D7 | PD0–PD7 | GP21 `D_DIR` | GP20 `OE_D` |

- Alle drei mit VCC = `+3V3`. LVC-Eingänge vertragen 5 V. Wenn der Pico antwortet, treibt U16 B→A mit 3,3 V; das genügt dem NMOS-6502 (VIH 2,0 V).
- `/INH` (GP24 → CPLD): Der Pico meldet, dass er diesen Lesezyklus selbst beantwortet. Der CPLD sperrt dann RAM, ROM und alle Chip-Selects.
- R/W liest der Pico direkt an GP8. Das geht, weil die RP2350-Pins 5 V vertragen.

### Pinbelegung Pico

| GPIO | Signal | GPIO | Signal |
|---|---|---|---|
| 0–7 | `PD0–PD7` | 28 | 74HCT595 SER |
| 8 | `R/W` (Eingang) | 29 | 74HCT595 SRCLK |
| 9 | `/PHI0_OUT` | 30 | 74HCT595 RCLK |
| 10 | `OE_AL` | 31 | Ton-PWM |
| 11 | `OE_AH` | 32–35 | SD: MISO, CS, SCK, MOSI (SPI0) |
| 12–19 | HSTX → DVI: 12/13 D0±, 14/15 CK±, 16/17 D2±, 18/19 D1± (wie Adafruit und pico-examples) | 36, 37 | UART zum ESP32-C3 (TX, RX) |
| 20 | `OE_D` | 38, 39 | USB-Host D+, D− (PIO-USB) |
| 21 | `D_DIR` | 40, 41 | Audio-ADC L, R |
| 22, 23 | I²C1 SDA, SCL (GP23 hat 5,1 kΩ Pull-up auf dem Board) | 42–45 | Cinch-Bild-DAC (4 Bit, binär gewichtet) |
| 24 | `/INH` | 46 | `TOD` 50/60 Hz an beide CIAs |
| 25 | `RDY` über SN7407 (Board-LED leuchtet, solange die CPU läuft) | 47 | frei |
| 26 | `/IRQ` über SN7407 | | |
| 27 | `/NMI` über SN7407 | | |

Belegt: 47 von 48 Pins.

- 5-V-fest sind nur die reinen Digitalpins und nur bei versorgtem IOVDD. **GP40–47 sind ADC-Pins und nicht
  5-V-fest**; dort liegen nur 3,3-V-Signale (ADC, Bild-DAC, TOD).
- Erratum RP2350-E9 (Stepping A2): Eingänge mit Pegel zwischen VIL und VIH hängen bei ca. 2,2 V. PD0–7 werden
  immer von einem 245 getrieben, solange der Pico liest. Trotzdem ein Board mit RP2350 **A4** kaufen.

### MCP23017 (I²C-Adresse 0x20, VDD = `+3V3`)

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| GPA0 | CPLD TCK | GPB0–2 | `MODE0–2` an CPLD |
| GPA1 | CPLD TMS | GPB3–4 | `SID2_ADR0–1` an CPLD ($D420 / $D500 / $DE00) |
| GPA2 | CPLD TDI | GPB5 | SID 2 bestückt (Jumper JP3, Eingang) |
| GPA3 | CPLD TDO (Eingang, 10k/20k-Teiler 5 V → 3,3 V) | GPB6 | ESP32-C3 Boot (IO9) |
| GPA4 | `/RESET` über SN7407 | GPB7 | DISK-LED |
| GPA5 | Taste MENÜ (Eingang) | | |
| GPA6 | RESTORE (Taste + C64-Tastatur, Eingang) | | |
| GPA7 | SID 1 bestückt (Jumper JP2, Eingang) | | |

Modus-Codes: 0 eigen, 1 Apple IIe, 2 C64, 3 PET, 4 VIC-20, 5–7 frei.

## 4. CPLD ATF1508AS-10JU84 (PLCC-84, 5 V)

- JTAG: TDI 14, TMS 23, TCK 62, TDO 71 (bestätigt durch das KiCad-Symbol). Zusätzlich ein 10-poliger JTAG-Stecker J13 (Altera-Belegung) für einen externen Programmer als Rückfallebene.
- Eingänge (31): A0–A15, R/W, PHI2B, /PHI0_OUT, /INH, /RESET, MODE0–2, D0–D2 (C64-Port $01, Flash-Schreibfreigabe), SID2_ADR0–1, frei 1.
- Ausgänge (25): RAM /CE /OE /WE A16–A18; Flash /CE /OE /WE A14–A18; /CS für CIA1, CIA2, VIA1, VIA2, ACIA, SID1, SID2; /EXP0–3.
- Belegt: 4 Eingangspins + 54 von 60 freien I/O, 6 bleiben Reserve. Die Pinzuordnung im Schaltplan ist vorläufig
  und wird beim Routen (Etappe 3) an die Lage angepasst.
- Lesezugriffe auf $00/$01 (C64) und die Apple-Statusregister $C011–$C01F beantwortet der Pico über `/INH`;
  der CPLD muss dafür den Datenbus nicht treiben.
- Intern: Apple-IIe-Schalter ($C000–$C00F schreiben, $C050–$C05F, Language Card $C080–$C08F mit doppeltem Lesezugriff), C64-Port $00/$01 (LORAM, HIRAM, CHAREN), Modus-Speicherkarten.

## 5. Speicher

- RAM AS6C4008 (512 KB): A0–A15 vom Bus, A16–A18 vom CPLD. JP1 wählt Pin 30 als A17 (4008) oder CE2 (1008, dann auf `+5V`).
- Flash SST39SF040 (512 KB): A0–A13 vom Bus, A14–A18 vom CPLD, /WE vom CPLD (nur bei gesetzter Schreibfreigabe). Der SST39SF010A passt ohne Jumper (Pin 1 und 30 sind dort unbelegt).

## 6. Ein-/Ausgabe-Chips

| Chip | Register | Ports |
|---|---|---|
| CIA1 6526 (U5) | RS0–3 = A0–A3 | PA0–7 = Tastatur-Spalten + Joystick 2; PB0–7 = Tastatur-Zeilen + Joystick 1 + Einspeisung über SN7407; PA6/PA7 steuern den 74HC4066 (Paddles) |
| CIA2 6526 (U6) | RS0–3 = A0–A3 | PA, PB, PC, FLAG, SP, CNT → Userport-Leiste J10 (2×12, mit +5V/GND); /IRQ → `/NMI` |
| VIA1 W65C22N (U7) | RS0–3 = A0–A3, CS1 = `+5V` | PA, PB, CA1/2, CB1/2 → Userport-Leiste J11 (2×12, mit +5V/GND) |
| VIA2 W65C22N (U8) | RS0–3 = A0–A3, CS1 = `+5V` | PA0–7 → YM2149 DA0–7; PB0 → BC1, PB1 → BDIR, PB2 → YM /RESET (wie Mockingboard) |
| ACIA W65C51N (U9, 28-polig) | RS0/1 = A0/A1, CS0 = `+5V`, /CS1 vom CPLD | Oszillator X1 1,8432 MHz (DIP-8) an XTLI, XTLO offen; /DCD, /DSR an GND |
| SID1/SID2 6581/8580 (U11/U12) | A0–A4 | POTX/POTY über 74HC4066; CAP1/CAP2 je 470 pF, plus 22 nF per Jumper (8580); VDD-Jumper 12 V / 9 V; AUDIO OUT mit 1 kΩ nach GND (beim 8580 unschädlich); EXT IN über 100 nF an AUDIO_IN wie beim C64 |
| YM2149F (U10) | über VIA2 | BC2 an `+5V`, A8 an `+5V`, /A9 an GND, SEL offen (kein Teiler), CLOCK = PHI2B; Kanäle A/B/C mit je 1 kΩ nach GND |

- CIA-Pins CNT und SP bekommen 3,3 kΩ Pull-ups wie beim C64.
- Seriell: Die ACIA TxD geht an MAX232 T1IN und über einen 2,2k/3,3k-Teiler an den ESP RX. RxD wählt Jumper JP10 zwischen MAX232 R1OUT und ESP TX; der ESP-Weg läuft über zwei 74ACT04-Gatter, damit 3,3 V als 5-V-Pegel ankommen. /CTS kommt von MAX232 R2OUT oder per Jumper JP11 von GND.

## 7. Tastatur, Joysticks, Paddles

- Tastaturmatrix-Einspeisung: Pico → 74HCT595 → 2× SN7407 → CIA1 PB0–PB7 (Open Collector, zieht nur nach unten).
- Der Pico erfährt die gewählte Spalte, indem er die Schreibzugriffe auf $DC00/$DC02 mitliest.
- C64-Tastaturstecker J3 (1×20): 1 GND, 2 Kodierung, 3 RESTORE, 4 +5V, 5 PB3, 6 PB6, 7 PB5, 8 PB4, 9 PB7, 10 PB2, 11 PB1, 12 PB0, 13 PA0, 14 PA6, 15 PA5, 16 PA4, 17 PA3, 18 PA2, 19 PA1, 20 PA7 (geprüft am Schaltplan 250466 und C64-Wiki).
- Joystick 1 (J4, DB9): Pins 1–4 → PB0–PB3, Pin 6 → PB4, Pin 7 +5V über Polyfuse, Pin 8 GND, Pins 5/9 POTY/POTX → 74HC4066.
- Joystick 2 (J5) entsprechend an PA0–PA4.
- Der 74HC4066 schaltet POT von Port 1 (gesteuert von PA6) bzw. Port 2 (PA7) auf SID1 POTX/POTY.

## 8. Ton

- TL072 an `+12V`, mit Mittenspannung 6 V aus einem Teiler.
  - Links: SID1, YM A, ½ YM B, Pico-PWM.
  - Rechts: SID2, SID1 (Jumper JP12 „SID1 auch rechts“, Standard an), YM C, ½ YM B, Pico-PWM.
  - Ein Eingang vom Erweiterungsport (`AUDIO_IN`) geht auf beide Seiten.
- Die Ausgänge laufen über 10 µF und 100 Ω auf die Cinch-Buchsen J7/J8 (weiß/rot), mit 47 kΩ nach GND.
- Für den Pico-ADC wird der Ausgang wechselspannungsgekoppelt, über 10k zu 10k/10k auf 1:3 geteilt, auf 1,65 V
  vorgespannt und an GP40/GP41 gegeben.

## 9. Bild

- HDMI: RP2350 HSTX (GP12–19) über 0-Ω-Brücken zum Adafruit DVI Breakout 4984 (M3). Das Modul hat 220 Ω je
  TMDS-Leitung und keinen ESD-Schutz; 5 V kommen an JP1-Pin 1 (Monitore erwarten sie von der Quelle) **[prüfen: Pinbelegung, Serienwiderstände]**.
- Cinch J9: binär gewichteter 4-Bit-DAC an GP45…GP42 mit 240 Ω / 470 Ω / 1 kΩ / 2 kΩ; Abschluss 75 Ω im Fernseher.
  Alle Bits an: 3,3 V · 75 / (75 + 128) ≈ 1,22 V. Sync, Helligkeit und Farbträger erzeugt die Software.
- USB-Host J2 (USB-A): PIO-USB an GP38/GP39 über je 22 Ω, 5 V über Polyfuse 500 mA.
- SD-Modul M4 (3,3 V, SPI0), CS mit 10 kΩ Pull-up.

## 10. Erweiterungsport J12 (2×25)

| Gruppe | Signale |
|---|---|
| Adressen und Daten | A0–A15, D0–D7 |
| Steuerung | R/W, PHI2B, PHI0, SYNC, /RESET, /IRQ, /NMI, RDY, /INH |
| Chip-Selects | /EXP0–/EXP3 |
| Ton | AUDIO_IN |
| Versorgung | +5V ×2, +3V3, +12V, GND ×6 |

Bleiben 2 Pins frei. AUDIO_IN hat 100 kΩ nach GND.

## 11. Schaltplan erzeugen und prüfen

```
python -I tools/schgen/gen.py hardware
kicad-cli sch erc hardware/bitfang65.kicad_sch
kicad-cli sch export pdf -o hardware/bitfang65-schaltplan.pdf hardware/bitfang65.kicad_sch
```

Bekannte ERC-Meldungen, die so gewollt sind:
- 16× „Tri-state und Output verbunden“: Die Adresspuffer U14/U15 hängen an den Ausgängen des 6502. Ihre Richtung ist fest A→B, sie treiben den Bus nie.
- 1× „Open emitter und Power output“: MC34063 SwE (Pin 2) liegt laut Datenblatt im Aufwärtswandler auf GND.
- 6× fehlende Footprint-Bibliothek `bitfang65`: Die Footprints der Module (WeAct, ESP32-C3, DVI) und der Cinch-Buchsen entstehen in Etappe 3.
