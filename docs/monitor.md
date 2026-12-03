# Bitfang 65 – Maschinensprache-Monitor

Der Monitor steckt im ROM des eigenen Modus (`basic/mon.s`). Er öffnet sich auf zwei Wegen:
- mit `MON` aus BASIC,
- bei jedem `BRK`, dann zeigt er die Register.

Die Bedienung folgt den Monitoren des C64. Alle Zahlen sind hexadezimal, ein `$` davor ist erlaubt.

| Befehl | Wirkung |
|---|---|
| `M aaaa [bbbb]` | Speicher zeigen, ohne Ende 16 Zeilen |
| `:aaaa xx xx …` | bis zu 8 Bytes schreiben |
| `D [aaaa [bbbb]]` | disassemblieren, ohne Ende 20 Zeilen; ohne Adresse geht es dort weiter, wo das letzte `D` aufgehört hat |
| `,aaaa …` | eine Zeile aus `D` neu assemblieren (der Befehl steht ab Spalte 17) |
| `A aaaa befehl` | assemblieren, z. B. `A 1000 LDA #$41`. Danach ist die nächste Adresse vorgegeben; eine leere Zeile beendet die Eingabe |
| `R` | Register zeigen |
| `;pppp sr ac xr yr sp` | Register setzen |
| `G [aaaa]` | Programm starten; `RTS` kehrt in den Monitor zurück |
| `F aaaa bbbb xx` | Bereich füllen |
| `T aaaa bbbb cccc` | Bereich kopieren (auch überlappend) |
| `L "name" [aaaa]` | laden; die ersten 2 Bytes der Datei sind die Ladeadresse, `aaaa` ersetzt sie |
| `S "name" aaaa bbbb` | speichern; `bbbb` ist das erste Byte **nach** dem Bereich (wie beim C64) |
| `X` | zurück zu BASIC (Programm und Variablen bleiben erhalten) |

**Zeilen ändern:** Die Zeilen von `M`, `D` und `R` beginnen mit `.:`, `.,` und `.;`. Man kann sie mit den Cursortasten ändern und mit RETURN übernehmen. Dafür liefert der Pico-Befehl `INPUT` mit P0 = 1 die ganze Bildschirmzeile.

**STOP:** bricht `M` und `D` ab.

**Aus BASIC:** `SYS adresse` ruft ein Maschinenprogramm auf; `RTS` kehrt zu BASIC zurück.

**Beispiel:**
```
MON
.A 1000 LDX #05
.A 1002 LDA #$41
.A 1004 STA C002
.A 1007 DEX
.A 1008 BNE 1002
.A 100A RTS
.A 100B
.G 1000
AAAAA
.X
```

## Speicher

- **Zero-Page:** $F2–$FE.
- **Register:** gesichert in $02F0–$02F6, hinter dem Eingabepuffer.
- **Stapel:** Der Monitor setzt ihn bei jedem Befehl auf $01F8.
- **Opcode-Tabellen:** `basic/montab.inc`, erzeugt von `tools/gen_montab.py`; nur die offiziellen NMOS-Befehle.
