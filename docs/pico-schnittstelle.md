# Bitfang 65 – Schnittstelle 6502 ↔ Pico (eigener Modus)

Im eigenen Modus belegt der CPLD $C000–$C00F nicht. Diese 16 Register beantwortet der Pico:
- **Lesen:** Der Pico treibt den Datenbus über U16.
- **Schreiben:** Er liest den Wert mit.

Der Emulator (`emu/`) und die Pico-Firmware benutzen dafür denselben Code (`emu/chipset/`).

## Register

| Adresse | Name | Lesen | Schreiben |
|---|---|---|---|
| $C000 | `KBD` | nächstes Zeichen aus dem Tastaturpuffer, 0 = leer (holt es heraus) | – |
| $C001 | `KSTAT` | Bit 7 = Zeichen da, Bit 6 = STOP gedrückt (wird beim Lesen gelöscht), Bit 0–5 Umschalttasten | – |
| $C002 | `CHROUT` | – | Zeichen auf den Bildschirm (Steuerzeichen siehe unten) |
| $C003 | `STATUS` | Bit 7 = Befehl läuft, Bit 6 = Daten bereit in `DATA`, Bit 0 = Fehler beim letzten Befehl | – |
| $C004–$C00B | `P0`–`P7` | Parameter zurücklesen (Ergebnis eines Befehls) | Parameter für den nächsten Befehl |
| $C00C | `CMD` | letzter Befehl | Befehl ausführen (siehe Tabelle) |
| $C00D | `DATA` | nächstes Datenbyte (Datei lesen, Verzeichnis, Uhrzeit) | Datenbyte (Datei schreiben, Dateiname) |
| $C00E | `CURX` | Cursorspalte | Cursorspalte setzen |
| $C00F | `CURY` | Cursorzeile | Cursorzeile setzen |

Nach dem Schreiben von `CMD` fragt die CPU `STATUS` Bit 7 ab, bis es 0 ist. Bei Bildschirmbefehlen dauert das wenige Mikrosekunden. Dateibefehle können länger brauchen.

`CHROUT` braucht kein Warten: Der Pico puffert 256 Zeichen. Ist der Puffer voll, zeigt `STATUS` Bit 7 das an.

## Zeichensatz und Steuerzeichen

Ein- und Ausgabe arbeiten mit **ASCII**. Codes ab 128 sind Blockgrafik (PETSCII-artig, eigener Zeichensatz, siehe `emu/chipset/font.c`).

| Code | Wirkung |
|---|---|
| 8 | Rückschritt (löscht links vom Cursor) |
| 10 | Zeile tiefer (ohne Wagenrücklauf) |
| 12 | Bildschirm löschen, Cursor nach links oben |
| 13 | Wagenrücklauf + Zeile tiefer |
| 17 / 145 | Cursor runter / hoch |
| 29 / 157 | Cursor rechts / links |
| 19 | Cursor nach links oben |
| 18 / 146 | Invers an / aus |

**Tasten:**
- Zeichen: ASCII-Codes.
- Cursortasten: 17, 145, 29, 157.
- Weitere Codes: RETURN 13, Rückschritt 8, ESC 27, F1–F8 133–140.
- **Editor:** Einfg 148, Umschalt+Pos1 147 (Bildschirm löschen), Pos1 19.
- **STOP:** Strg+C bzw. Pause setzt `KSTAT` Bit 6. Es kommt **nicht** in den Puffer.

## Befehle (`CMD`)

| Nr. | Befehl | Parameter | Ergebnis |
|---|---|---|---|
| $01 | `CLS` | – | – |
| $02 | `COLOR` | P0 = Vordergrund, P1 = Hintergrund, P2 = Rahmen (0–15, C64-Palette; 255 = unverändert) | – |
| $03 | `MODE` | P0: 0 = Text 40 × 25, 1 = Grafik 320 × 200 (16 Farben) | – |
| $04 | `PLOT` | P0/P1 = x (lo/hi), P2 = y, P3 = Farbe | – |
| $05 | `LINE` | P0/P1 = x1, P2 = y1, P3/P4 = x2, P5 = y2, P6 = Farbe | – |
| $06 | `BOX` | wie `LINE`, P7 = 1 gefüllt | – |
| $07 | `CIRCLE` | P0/P1 = x, P2 = y, P3 = Radius, P4 = Farbe | – |
| $08 | `POINT` | P0/P1 = x, P2 = y | P0 = Farbe |
| $09 | `INPUT` | P0 Bit 0 = ganze Zeile ab Spalte 0 liefern (Monitor) | Zeile über den Bildschirmeditor; `STATUS` Bit 7, bis RETURN gedrückt ist. Danach steht die Zeile in `DATA` (mit 0 abgeschlossen), P0 = Länge |
| $10 | `SOUND` | P0 = Stimme 0–2, P1/P2 = Frequenz Hz, P3 = Dauer in 1/60 s, P4 = Lautstärke 0–15 | – |
| $11 | `PLAY` | Text über `DATA`, abgeschlossen mit 0 (MSX-Schreibweise) | – |
| $12 | `QUIET` | – | Ton aus |
| $20 | `OPEN` | P0 = Kanal 0–3, P1 = 0 lesen / 1 schreiben / 2 anhängen; Name über `DATA` mit 0 abgeschlossen | P0 = Fehlercode |
| $21 | `CLOSE` | P0 = Kanal | – |
| $22 | `READ` | P0 = Kanal, P1 = Anzahl (0 = 256) | Bytes in `DATA`, P1 = tatsächlich gelesen, `STATUS` Bit 6 |
| $23 | `WRITE` | P0 = Kanal; Bytes vorher über `DATA` | P0 = Fehlercode |
| $24 | `DIR` | Muster über `DATA` | Verzeichnistext zeilenweise in `DATA`, Ende 0 |
| $25 | `DELETE` | Name über `DATA` | P0 = Fehlercode |
| $30 | `TIME` | – | P0–P5 = Stunde, Minute, Sekunde, Tag, Monat, Jahr − 2000 |
| $31 | `RANDOM` | – | P0–P3 = Zufallszahl |
| $40 | `TURBO` | P0: 0 = 1 MHz, 1 = 2 MHz | – |
| $41 | `MENU` | – | Pico-Menü öffnen (Modus wechseln) |
| $FF | `INFO` | – | P0 = Schnittstellenversion (1), P1 = Firmware-Version |

Mit `DATA` schreiben beginnt ein Puffer neu, sobald ein Befehl ausgeführt wurde.

**Fehlercodes:**

| Code | Bedeutung |
|---|---|
| 0 | ok |
| 1 | nicht gefunden |
| 2 | Karte fehlt |
| 3 | voll |
| 4 | Kanal belegt |
| 5 | Dateiende |

Bei `PLOT`, `LINE`, `BOX` und `CIRCLE` bedeutet Farbe 255 die aktuelle Vordergrundfarbe.

## Bildschirmeditor

`INPUT` arbeitet wie der Editor des C64:
- **Cursor und Tippen:** Der Cursor lässt sich frei bewegen, Tippen überschreibt.
- **Rückschritt und Einfg:** Rückschritt löscht links vom Cursor und zieht den Rest der Zeile nach, Einfg fügt ein Leerzeichen ein.
- **RETURN:** liefert die *logische* Zeile unter dem Cursor. Das sind alle Bildschirmzeilen, über die eine lange Zeile umgebrochen wurde.
- **Fragetext:** Steht der Cursor noch in der Zeile, in der die Eingabe begann, zählt der Text erst ab der Startspalte. So bleibt das `? ` von `INPUT` draußen.

## Grafikmodus

Im Grafikmodus werden Textausgaben über `CHROUT` als Zeichen in die Grafik gezeichnet, im 8 × 8-Raster. So funktionieren `PRINT` und `LOCATE` weiter.
