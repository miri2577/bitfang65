# Bitfang 65 – CPLD-Logik (ATF1508AS)

Quelle: [`hardware/cpld/bitfang65_cpld.v`](../hardware/cpld/bitfang65_cpld.v). Die Testbench [`tb_cpld.v`](../hardware/cpld/tb_cpld.v) prüft 142 Buszyklen in allen Modi.

```
export PATH=/e/Tools/oss-cad-suite/bin:/e/Tools/oss-cad-suite/lib:$PATH
cd hardware/cpld && iverilog -g2012 -o tb.vvp tb_cpld.v bitfang65_cpld.v && vvp -n tb.vvp
```

## Grundregeln

- **RAM 512 KB** = 8 Bänke à 64 KB (RAM_A16–18 vom CPLD, A0–A15 vom Bus).
  - Bank 0: Hauptspeicher.
  - Bank 1: Apple-Zusatzspeicher.
  - Bank 2: Apple-Language-Card Bank 1 (Haupt) bzw. C64-Farb-RAM.
  - Bank 3: Language Card Bank 1 (Zusatz).
  - Bank 4–7: eigener Modus, umschaltbares Fenster.
- **Flash 512 KB** = je Modus ein 64-KB-Abbild, das Byte für Byte der CPU-Adresse entspricht. Es gilt ROM_A18–16 = Modus und ROM_A15–14 = A15–14.
  - Die ROM-Abbilder lassen sich also direkt aus den Originaldateien zusammensetzen.
  - Ausnahme: Die Apple-Slot-ROMs liegen bei Flash-Offset $8100–$8FFF des Apple-Abbilds.
- **/INH vom Pico:** sperrt bei Lesezyklen RAM, Flash und alle Chip-Selects. Schreibzyklen laufen normal weiter.
- **Registertakt:** steigende Flanke von /PHI0_OUT, etwa 40 ns vor Ende PHI2 (siehe [timing.md](timing.md)).
- **Lesen von CPLD-Registern:** geht nicht, der CPLD treibt den Datenbus nie. Wo Software lesen muss, also C64 $00/$01 und Apple-Status $C011–$C01F, liest der Pico jeden Schreibzugriff mit und antwortet über /INH.

## Eigener Modus (MODE 0)

| Adresse | Inhalt |
|---|---|
| $0000–$7FFF | RAM Bank 0 |
| $8000–$BFFF | RAM Bank 4–7 (Register `obank`), oder bei `fwin` = 1 Flashfenster (16-KB-Seite `fpage`), beschreibbar nur bei `fwe` = 1 |
| $C000–$C00F | Pico (Tastatur, Bild, SD, Menü) |
| $C010 / $C020 | VIA1 / VIA2 (YM2149) |
| $C030 | ACIA |
| $C040 / $C050 | CIA1 / CIA2 |
| $C060–$C07F / $C080–$C09F | SID1 / SID2 |
| $C0A0–$C0BF / $C0C0–$C0CF | /EXP0 / /EXP1 |
| $C0D0–$C0D7 (schreiben) | D0 = `fwin` Flashfenster einblenden, D1–D2 = `obank` |
| $C0D8–$C0DF (schreiben) | D0 = `fwe` Flash im Fenster beschreibbar |
| $C0E0–$C0FF (schreiben) | `fpage` = A4–A0 (Flashseite 0–31) |
| $C100–$C7FF / $C800–$CFFF | /EXP2 / /EXP3 |
| $D000–$FFFF | Flash lesen (Abbild 0), Schreiben geht ins RAM darunter |

**Flash beschreiben (SST39SF040, Befehlsadressen $5555/$2AAA):** Das Programm läuft im RAM unter $8000 und sperrt die IRQs.
1. `fwin` und `fwe` setzen. Zum bloßen Lesen von Flashseiten (z. B. ROM-Erweiterungen) genügt `fwin`; Schreibzugriffe gehen dann ins Leere.
2. Für jeden Befehlszyklus mit `fpage` das Flash-Bit A14 einstellen:
   - $5555: Seite mit A14 = 1, Zugriff auf $9555.
   - $2AAA: Seite mit A14 = 0, Zugriff auf $AAAA.
3. Die Seitenwechsel selbst sind CPLD-Zugriffe und unterbrechen die Befehlsfolge des Flash nicht.

## Apple IIe (MODE 1)

- **Schalter $C000–$C00B (schreiben):** 80STORE, RAMRD, RAMWRT, INTCXROM, ALTZP, SLOTC3ROM.
- **Video $C054–$C057 (jeder Zugriff):** PAGE2, HIRES. Der CPLD braucht beide für 80STORE.
- **Zusatzspeicher:**
  - $0000–$01FF und $D000–$FFFF folgen ALTZP.
  - $0200–$BFFF folgen RAMRD/RAMWRT.
  - Bei 80STORE folgen $0400–$07FF (und mit HIRES auch $2000–$3FFF) stattdessen PAGE2.
- **Language Card $C080–$C08F:**
  - A3 wählt die Bank (1 = Bank 1).
  - RAM lesen gilt bei A1 = A0.
  - Schreiben erlauben zwei aufeinanderfolgende Lesezugriffe auf eine ungerade Adresse.
  - Ein Zugriff auf eine gerade Adresse sperrt das Schreiben wieder, ein Schreibzugriff auf eine ungerade Adresse löscht die Vorstufe.
  - Nach Reset: ROM lesen, RAM Bank 2 schreiben (wie im IIe).
- **$C100–$CFFF:**
  - Der interne ROM gilt bei INTCXROM.
  - Für $C300 gilt er bei SLOTC3ROM = 0.
  - Für $C800–$CFFF gilt er nach einem $C3xx-Zugriff, bis $CFFF gelesen wird (INTC8ROM).
  - Sonst gelten die Slot-ROMs: Slot 2 Super Serial, Slot 6 Disk II, $C800 Erweiterungs-ROM der SSC.
- **Slot-Belegung:**

  | Adresse | Belegung |
  |---|---|
  | $C0A8–$C0AF | ACIA (Slot 2, Super Serial Card) |
  | $C400–$C4FF | VIA2 + YM2149 (Mockingboard Slot 4, eine Hälfte) |
  | $C0D0 | /EXP0 (Slot 5) |
  | $C0F0 | /EXP1 (Slot 7) |
  | $C0E0 | Disk II (Slot 6), im Pico |

## C64 (MODE 2)

- **Prozessorport:** $0000 (DDR) und $0001 (Port) werden beim Schreiben mitgelesen.
  - Eingangsbits gelten als 1, wie die Pull-ups im C64.
  - Es zählen LORAM, HIRAM und CHAREN. Ohne Modul gilt GAME = EXROM = 1.
- **Speicherkarte:**

  | Adresse | Lesen | Schreiben |
  |---|---|---|
  | $A000–$BFFF | BASIC-ROM, wenn LORAM und HIRAM, sonst RAM | RAM |
  | $D000–$DFFF | I/O, wenn CHAREN und (LORAM oder HIRAM); Zeichensatz-ROM, wenn nicht CHAREN; RAM, wenn LORAM = HIRAM = 0 | wie beim Lesen, statt ROM aber RAM |
  | $E000–$FFFF | KERNAL, wenn HIRAM | RAM |

- **I/O-Bereich:**

  | Adresse | Inhalt |
  |---|---|
  | $D000–$D3FF | VIC-II (Pico) |
  | $D400–$D7FF | SID1 mit Spiegeln; SID2 je nach `SID2_ADR` auf $D420, $D500 oder $DE00 |
  | $D800–$DBFF | Farb-RAM, RAM Bank 2 |
  | $DC00 / $DD00 | CIA1 / CIA2 |
  | $DE00–$DE7F | ACIA (wie SwiftLink), außer SID2 liegt auf $DE00 |
  | $DE80–$DEFF | /EXP0 |
  | $DF00–$DFFF | /EXP1 |

## PET (MODE 3) und VIC-20 (MODE 4), vorläufig

- **PET:** RAM $0000–$8FFF, ROM $9000–$FFFF; $E800–$EFFF Ein-/Ausgabe im Pico.
- **VIC-20:** RAM $0000–$7FFF und $A000–$BFFF; ROM $8000–$8FFF und $C000–$FFFF; $9000–$9FFF Ein-/Ausgabe im Pico.

Beide Modi werden in Etappe 10 genauer ausgearbeitet. Die VIAs des VIC-20 bildet dort der Pico nach.

## Fit und JED-Datei

Gebaut mit `hardware/cpld/fit.sh`: Yosys → EDIF → Microchip-Fitter `fit1508.exe` (Version 1918, aus ProChip 5.0.1) nach dem Ablauf von [atf15xx_yosys](https://github.com/hoglet67/atf15xx_yosys).
- **Ergebnis:** [`bitfang65_cpld.jed`](../hardware/cpld/bitfang65_cpld.jed), Bericht [`bitfang65_cpld.fit`](../hardware/cpld/bitfang65_cpld.fit). ATF1508AS-10 im PLCC84, JTAG an.
- **Belegung:**

  | Größe | Belegt | Anteil |
  |---|---|---|
  | Makrozellen | 76 von 128 | 59 % |
  | Flipflops | 28 | |
  | Produktterme | 260 | |
  | I/O-Pins | 54 von 64 | |
  | dedizierte Eingänge | 4 von 4 | |

  Zusammen mit Foldback-Logik sind 104 von 128 Zellen belegt (81 %). Für den Ausbau von PET und VIC-20 ist das knapp. Notfalls wandert deren Ein-/Ausgabe ganz in den Pico.
- **Pinbelegung:** `tools/cpld_pins.py` erzeugt sie aus `design.py`, und `fit.sh` prüft sie nach dem Fit gegen den Bericht. Ergebnis: 54 von 54 Pins wie im Schaltplan.

**Werkzeuge einrichten (einmalig):**
- OSS CAD Suite holen.
- `git clone https://github.com/hoglet67/atf15xx_yosys`.
- Aus `ProChip5_setup.exe` mit `innoextract -I app\Prochip\pldfit` die Dateien `fit1508.exe`, `aprim.lib` und `atmel.std` nach `atf15xx_yosys/vendor/` kopieren. Die SHA1-Summen stehen im README von atf15xx_yosys.
- Falle: Der Fitter muss mit `atmel.std` im Arbeitsordner laufen. Sonst meldet er nur „Checking Extra wiring failed“.

**Brennen:** Die JED-Datei spielt der Pico per JTAG ein. Ersatzweise geht es über den JTAG-Stecker J13 mit ATDH1150USB oder OpenOCD/FT232H (SVF aus der JED).
