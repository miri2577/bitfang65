# Bitfang 65 BASIC (eigener Modus)

Grundlage ist Microsofts BASIC 1.1 für den 6502 von 1978. Microsoft hat den Quelltext unter der MIT-Lizenz freigegeben ([microsoft/BASIC-M6502](https://github.com/microsoft/BASIC-M6502)).
- **Übersetzung:** `tools/m10toca65.py` übersetzt ihn für ca65. Eine Patchliste hängt Bildschirm, Tastatur und die eigenen Befehle an.
- **Speicher:** 48 383 Bytes für Programme ($0300–$BFFF). Fragen nach Speichergröße oder Zeilenbreite gibt es beim Start nicht.
- **Fehlermeldungen:** in voller Länge, z. B. `?SYNTAX ERROR`.
- **Bildschirmeditor:** wie beim C64. Den Cursor frei bewegen, eine Zeile ändern und mit RETURN übernehmen.

Bauen: `basic/build.sh` erzeugt `basic/build/bitfang65.rom`. Starten: `emu/build/bitfang65.exe basic/build/bitfang65.rom`.

## Eigene Befehle

Die Befehle reichen ihre Parameter nur an den Pico weiter (`basic/ext.s`, [Pico-Schnittstelle](pico-schnittstelle.md)). Werte in `[ ]` sind optional.

| Befehl | Wirkung |
|---|---|
| `CLS` | Bildschirm löschen |
| `COLOR f[,h[,r]]` | Vordergrund-, Hintergrund- und Rahmenfarbe (0–15, C64-Palette) |
| `LOCATE spalte,zeile` | Cursor setzen (0–39, 0–24) |
| `MODE n` | 0 = Text 40 × 25, 1 = Grafik 320 × 200 |
| `PLOT x,y[,f]` | Punkt |
| `LINE x1,y1,x2,y2[,f]` | Linie |
| `BOX x1,y1,x2,y2[,f[,voll]]` | Rechteck; `voll` = 1 gefüllt |
| `CIRCLE x,y,r[,f]` | Kreis |
| `SOUND stimme,hz,dauer[,lautst]` | Ton auf Stimme 0–2, Dauer in 1/60 s, Lautstärke 0–15 (Vorgabe 15) |
| `PLAY "mml"` | Melodie in MSX-Schreibweise |
| `QUIET` | Ton aus |
| `LOAD "name"` | Programm von der SD-Karte laden |
| `SAVE "name"` | Programm speichern |
| `DIR ["muster"]` | Inhaltsverzeichnis |
| `KILL "name"` | Datei löschen |
| `MON` | Maschinensprache-Monitor ([monitor.md](monitor.md)) |
| `SYS adresse` | Maschinenprogramm aufrufen, `RTS` kehrt zurück |

Ohne Farbangabe zeichnen die Grafikbefehle in der Vordergrundfarbe. Im Grafikmodus erscheinen `PRINT`-Ausgaben als Zeichen in der Grafik.

**Dateifehler:** `?FILE NOT FOUND`, `?NO CARD`, `?DISK FULL`, `?FILE OPEN`, `?END OF FILE`, jeweils mit `ERROR`.

## Technische Hinweise

- **Schlüsselworttabelle:** Mit den eigenen Befehlen ist sie länger als 256 Bytes. CRUNCH und LIST lesen sie deshalb über einen Zeiger in $F0/$F1 statt mit einem 8-Bit-Index.
- **Zero-Page:** BASIC belegt $00–$96. $F0/$F1 ist der Tabellenzeiger, der Rest ist frei.
- **Dateiformat:** `SAVE` schreibt den Programmspeicher unverändert (TXTTAB bis VARTAB). `LOAD` verkettet die Zeilen danach neu.
