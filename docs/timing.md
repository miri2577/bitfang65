# Bitfang 65 – Bus-Timing (Rev C)

Rechnung für den ungünstigsten Fall bei **1 MHz** (alle Modi) und **2 MHz** (Turbo, nur eigener Modus).
Zeitpunkt 0 ist die steigende Flanke von PHI2 am 6502 (Pin 39). Bei 2 MHz fällt PHI2 bei 250 ns, bei 1 MHz bei 500 ns.

## Kennwerte

| Bauteil | Wert | Quelle |
|---|---|---|
| 6502, 1 MHz / 2 MHz (6502A) | Adresse und R/W gültig spätestens 225 / 140 ns nach Zyklusbeginn (T<sub>ADS</sub>, T<sub>RWS</sub>) | Rockwell R650x, Juni 1987, S. 13 |
| | Lesedaten-Setup vor Ende PHI2: 100 / 50 ns (T<sub>DSU</sub>); Lesedaten-Halten 10 ns (T<sub>HR</sub>) | ebd. |
| | Schreibdaten gültig spätestens 175 / 100 ns nach Beginn PHI2 (T<sub>MDS</sub>); Halten 30 ns (T<sub>HW</sub>) | ebd. |
| | Adresse und R/W halten 30 ns nach Ende PHI2 (T<sub>HA</sub>, T<sub>HRW</sub>) | ebd. |
| | PHI0 high und low mindestens 460 / 240 ns | ebd. |
| | Verzögerung PHI0 → PHI2: nicht spezifiziert, Annahme 0–75 ns | **[am Muster messen]** |
| 74ACT04 | t<sub>pd</sub> 1,5–9 ns je Gatter | **[Datenblatt prüfen]** |
| ATF1508AS-10 | t<sub>PD</sub> ≤ 10 ns (Pin zu Pin), t<sub>SU</sub> ≤ 7 ns, t<sub>H</sub> 0 ns | **[Datenblatt prüfen]** |
| AS6C4008-55 | t<sub>ACE</sub> = t<sub>AA</sub> = 55 ns, t<sub>OE</sub> 30 ns, t<sub>WP</sub> 45 ns, t<sub>DW</sub> 25 ns, t<sub>DH</sub> 0 | **[Datenblatt prüfen]** |
| SST39SF040-70 | t<sub>CE</sub> = t<sub>AA</sub> = 70 ns, t<sub>OE</sub> 35 ns, t<sub>WP</sub> 40 ns, t<sub>DS</sub> 30 ns, t<sub>DH</sub> 0 | **[Datenblatt prüfen]** |

## Taktbaum

```
Pico GP9 (/PHI0_OUT) ──┬── 74ACT04 ── 33 Ω ── PHI0 ── 6502 Pin 37
                       └── CPLD GCLK2 (Register, Ende des Schreibimpulses)
6502 PHI2 (Pin 39) ── 74ACT04 ── 74ACT04 ── 33 Ω ── PHI2B ── CPLD GCLK1, CIA, VIA, ACIA, SID, YM, Port
```

- **PHI2B** liegt 3–19 ns hinter PHI2. Die 65xx-Peripherie übernimmt Schreibdaten mit fallendem PHI2B. Der 6502 hält die Daten 30 ns, eine W65C22 braucht danach noch etwa 10 ns. Also muss PHI2B 0–20 ns nach PHI2 fallen.
  - Mit zwei 74HCT04-Gattern (bis 48 ns) wäre das verletzt. Deshalb ist U21 ein **74ACT04**.
- Lesedaten der Peripherie bleiben nach dem fallenden PHI2B noch mindestens 10 ns stehen. Der 6502 übernimmt vorher, bei PHI2 + 0 ns, und braucht 10 ns Haltezeit. Das passt.

## Lesezyklus RAM/Flash

| | 1 MHz | 2 MHz |
|---|---|---|
| Adresse gültig | −275 ns | −110 ns |
| Chip-Select im CPLD fertig (+10) | −265 | −100 |
| /CE aktiv: PHI2B (+19) + CPLD (+10) | +29 | +29 |
| Daten vom RAM (+55) / Flash (+70) | +84 / +99 | +84 / +99 |
| 6502 braucht Daten ab (Ende PHI2 − T<sub>DSU</sub>) | +400 | +200 |
| **Reserve RAM / Flash** | **316 / 301 ns** | **116 / 101 ns** |

Haltezeit: /CE endet mit PHI2B + CPLD, also 3–29 ns nach PHI2. Die Daten bleiben also mindestens bis PHI2 + 3 ns plus Ausgangshaltezeit stehen; der 6502 braucht PHI2 + 10 ns. Das reicht knapp, aber sicher: RAM und Flash halten ihre Ausgänge nach /CE noch mindestens 0–5 ns, und die Buskapazität trägt den Pegel weit länger. **[Am Muster messen.]**

## Schreibzyklus RAM/Flash

Der Schreibimpuls ist `R/W = 0 · PHI2B · PHI0` (im CPLD: `wr && phi2 && !nphi0`). Er endet mit der steigenden Flanke von /PHI0_OUT, also **vor** dem Ende von PHI2.

| | 1 MHz | 2 MHz |
|---|---|---|
| /WE beginnt (PHI2B + CPLD) | ≤ +29 ns | ≤ +29 ns |
| Schreibdaten gültig (T<sub>MDS</sub>) | +175 | +100 |
| /PHI0_OUT steigt (PHI2-Ende − 74ACT04 − PHI0→PHI2): frühestens | +416 | +166 |
| /WE endet (+3 bis +10 ns) | ≥ +419 | ≥ +169 |
| Daten-Setup vor Ende /WE (braucht 25 / 30 ns) | ≥ 244 ns | **≥ 69 ns** |
| Impulsbreite (braucht 45 / 40 ns) | ≥ 390 ns | **≥ 140 ns** |
| Ende /WE spätestens (Daten halten bis PHI2 + 30) | PHI2 + 9 ns | PHI2 + 9 ns |

Die Daten bleiben also nach dem Schreibende noch mindestens 21 ns stabil (RAM/Flash brauchen 0 ns). Mit dem früheren `PHI2B`-Ende hätte der Schreibimpuls bis 48 ns hinter PHI2 gereicht, über die garantierten 30 ns Datenhaltezeit hinaus.

## Zustandsregister im CPLD

Takt ist die steigende Flanke von /PHI0_OUT, also mindestens 166 ns (2 MHz) nach Beginn von PHI2:
- **Setup:** Adresse und R/W liegen seit −110 ns an, D0–D2 seit +100 ns. Das gibt mindestens 66 ns Setup bei 7 ns Bedarf.
- **Hold:** Der Takt kommt vor dem Ende von PHI2, Adresse und Daten halten bis PHI2 + 30 ns. Das gibt mindestens 30 ns Hold bei 0 ns Bedarf.

## Chip-Selects der Peripherie

Die Chip-Selects sind rein kombinatorisch aus der Adresse und damit spätestens bei −100 ns (2 MHz) gültig, lange vor PHI2B.
- **Hold nach PHI2B:** Die Adresse hält bis PHI2 + 30 ns, die CPLD-Laufzeit von mindestens 3 ns kommt dazu. PHI2B fällt spätestens bei +19 ns. Das gibt mindestens 14 ns Hold.
- **6526 und 6581 gibt es nur für 1 MHz.** Deshalb sperrt die Software im Turbo diese Chips. Die 2-MHz-Typen 6526A/8580 gehen, sind aber nicht vorausgesetzt.
- **Der YM2149 bekommt PHI2B als Takt.** Im Turbo verschieben sich dadurch die Tonhöhen; der Treiber rechnet um.

## Pico am Bus

- **Mitlesen:** Die Adresse ist bei 1 MHz 275 ns vor PHI2 gültig, bei 2 MHz 110 ns. Der Pico liest A0–7, dann A8–15 über U14/U15 (je etwa 8 ns Freigabe plus Abtasten) und danach in PHI2 die Daten über U16.
- **Schreibdaten:** Der Pico tastet sie kurz vor seiner eigenen /PHI0_OUT-Flanke ab. Dann sind sie gültig, ab +175 bzw. +100 ns.
- **/INH:** Muss am CPLD anliegen, bevor /CE aktiv wird, also vor PHI2B + 3 ns.
  - Bei 1 MHz bleiben dem Pico ab gültiger Adresse 275 ns. Das ist genug für eine Tabellenabfrage (A2Pico arbeitet genauso).
  - Bei 2 MHz wären es nur etwa 110 ns. Deshalb gibt es Turbo nur im eigenen Modus: Dort braucht der Pico kein /INH, weil der CPLD in $C000–$C00F ohnehin nichts auswählt.
- **Antwortdaten:** Sie müssen bei 1 MHz ab +400 ns gültig sein, bei 2 MHz ab +200 ns. U16 schaltet B→A in etwa 8 ns um.

## Offene Messungen am Muster (Etappe 6)

1. Verzögerung PHI0 → PHI2 am verwendeten 6502 (Rockwell, MOS, Synertek). Die Rechnung oben nimmt bis zu 75 ns an.
2. Lesedaten-Haltezeit RAM/Flash nach /CE gegen die 10 ns des 6502.
3. Überschwingen an PHI0/PHI2B mit 33 Ω; bei Bedarf 47 Ω.
