# Platine (Etappe 5)

Die Platine wird wie der Schaltplan aus Skripten erzeugt; von Hand bearbeitet wird nur die Platzierungstabelle.

| Schritt | Befehl |
|---|---|
| Netzliste | `kicad-cli sch export netlist -o hardware/build/bf.net hardware/bitfang65.kicad_sch` |
| eigene Footprints | `python3 tools/pcb/footprints.py` → `hardware/bitfang65.pretty` |
| Platzieren | `python3 tools/pcb/make_pcb.py` (in KiCads Python) → `hardware/bitfang65.kicad_pcb` |
| Vorschau | `tools/pcb/preview.sh` → `hardware/build/preview.png` |
| Verlegen | `route.py export` → Freerouting (Java 21) → `route.py import` |
| Fertigungsdaten | `tools/pcb/fab.sh` → `hardware/build/bitfang65-fab.zip`, `stueckliste.csv` |

Mit KiCad als Flatpak: `flatpak run --command=python3 org.kicad.KiCad <skript>` bzw. `--command=kicad-cli`.
Das Flatpak hat ein eigenes `/tmp`; alle Ausgaben liegen deshalb in `hardware/build/`.

## Eckdaten

- **270 × 180 mm**, 4 Lagen: oben Signale + GND-Fläche, In1 = GND, In2 = +5V, unten Signale + GND-Fläche.
  Die zunächst geplanten 220 × 150 mm reichen für die 223 bedrahteten Teile nicht; 240 × 160 mm ließ sich
  platzieren, aber kaum verlegen.
- Bahnen 0,2 mm / Abstand 0,2 mm; Versorgungsnetze außer GND/+5V (3V3, 9V, 12V, 15V, VBUS, SID-VDD,
  Joystick-5V, USB-Host-5V, Wandler) 0,6 mm. Durchkontakte 0,6/0,3 mm.
- GND und +5V werden nicht verlegt: alle Pins sind bedrahtet und hängen direkt an den Innenlagen.
- 4 Befestigungslöcher M3, je 4 mm von den Ecken.

## Anordnung

- **Rückkante:** RS-232, USB-B (Strom) mit Schalter, Spannungswandler, Cinch Ton L/R und Bild, USB-A (Tastatur), HDMI-Modul.
- **Links:** zwei Joystickbuchsen, darunter das ESP32-C3-Modul.
- **Rechts:** WeAct-Pico (USB-C nach außen), darunter die drei 74LVC245, MCP23017, SN7407 und das SD-Modul.
- **Reihe 1:** CIA1, CIA2, VIA1, VIA2, YM2149, SID1, SID2, TL072 mit Tonfiltern.
- **Reihe 2:** 6502, CPLD (PLCC-84) mit JTAG, RAM, Flash, ACIA mit Quarz, MAX232.
- **Vorderkante:** Erweiterungsport 2×25, Tastaturleiste 1×20, beide Userports, Tasten RESET/MENÜ/RESTORE, LEDs.

## Vor dem Löten prüfen

- Cinch-Buchse RCJ-01x: welcher Stift der Mittelkontakt ist, ist aus der Zeichnung abgeleitet – mit dem Durchgangsprüfer nachmessen.
- WeAct RP2350B: den Platz für PSRAM/zweiten Flash leer lassen (CS liegt auf GP0 = Busdaten), siehe `firmware.md`.

## Stand Verlegen (13.12.2026)

Platziert und DRC-sauber bis auf die offenen Verbindungen; **noch nicht verlegt**. Freerouting 2.1.0
(`--gui.enabled=false -de bitfang65.dsn -do bitfang65.ses -mp 30 -mt 3`) auf einem Rechner mit 4 Kernen:

| Durchgang | Dauer | offene Verbindungen |
|---|---|---|
| 1 | 14 min | 334 |
| 2 | 17 min | 214 |
| 3 | 30 min | 168 |

Danach abgebrochen: Die Durchgänge werden immer länger. Engpass ist, dass mit GND und +5V auf den
Innenlagen nur zwei Signallagen bleiben. Möglichkeiten:

1. Auf einem schnelleren Rechner weiterlaufen lassen (SES erst am Ende), den Rest von Hand verlegen.
2. In2 zur Signallage machen, +5V als breite Bahnen (4 Lagen, gleicher Preis) – dafür in `make_pcb.py`
   die +5V-Zone weglassen, In2 als Signallage setzen und +5V in `route.py` zur Klasse `Versorgung` nehmen.
3. 6 Lagen mit zwei zusätzlichen Signallagen (teurer).

Weiter auf einem anderen Rechner: KiCad 10, Java 21 und Freerouting 2.x installieren, dann
`python3 tools/pcb/route.py export` in KiCads Python (Windows: KiCad-Eingabeaufforderung), Freerouting
auf `hardware/build/bitfang65.dsn`, danach `route.py import` und `fab.sh`. `make_pcb.py` findet die
KiCad-Footprints über `KICAD10_FOOTPRINT_DIR` (in der KiCad-Eingabeaufforderung gesetzt), sonst den Flatpak-Pfad.
