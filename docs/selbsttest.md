# Bitfang 65 – Selbsttest-ROM

Das Selbsttest-ROM (`selftest/`) ist für die erste Inbetriebnahme gedacht (Etappe 6). Es wird statt des BASIC-ROMs als Flash-Abbild 0 geladen. Es braucht weder BASIC noch RAM außer der Zero-Page.

Bauen und im Emulator starten:
```
bash selftest/build.sh
emu/build/bitfang65.exe selftest/build/selftest.rom
```
`build.sh` gibt die erwartete Flash-Summe aus. Der Test zeigt sie bei „FLASH-SUMME“ an. Weicht sie ab, ist das Flash falsch beschrieben oder eine Adress- oder Datenleitung des Flash defekt.

## Ablauf

| Schritt | POST-Code | Prüfung |
|---|---|---|
| 1 | $01 | Zero-Page und Stapel $0000–$01FF: Muster $55/$AA und Adressmuster. Benutzt kein RAM. Bei einem Fehler: Code $E1, Meldung „ZERO-PAGE/STAPEL DEFEKT“, Halt |
| 2 | $02 | Pico: Befehl `INFO` mit Zeitlimit. Ohne Pico läuft der Test weiter, sichtbar ist er dann nur am POST-Code |
| 3 | $03 | RAM Bank 0, $0200–$7FFF: Adressmuster (lo xor hi), dann invertiert. Meldet die erste fehlerhafte Adresse |
| 4 | $04 | RAM Bank 4–7 über `obank` ($C0D0): zuerst eine Kennung je Bank, um Spiegelungen zu finden (z. B. eine fehlende Leitung RAM_A17/18), dann Muster wie bei Bank 0 |
| 5 | $05 | Flash: Kennung (SST39SF040 = $BF $B7) über das Flashfenster und 16-Bit-Summe über $D000–$FFFF. Die Kennung wird aus dem RAM gelesen, weil das Flash im Kennungsmodus keine Befehle liefert. Damit sind auch `fwin`, `fwe` und `fpage` im CPLD geprüft |
| 6 | $06 | VIA1/VIA2: DDRA mit $55/$AA beschreiben und zurücklesen |
| 7 | $07 | ACIA: Steuerregister zurücklesen |
| 8 | $08 | CIA1/CIA2: DDRA zurücklesen |
| Ende | $00 bzw. $F0 + Anzahl Fehler | Ergebnis, danach Tastentest: jede Taste zeigt ihren Code und gibt einen kurzen Ton |

**POST-Codes:** Sie stehen an VIA1 Port B ($C010) und lassen sich dort mit LEDs oder einem Logiktester ablesen. Bleibt der Code auf einem Schritt stehen, hängt dieser Schritt.

**Nicht geprüft:** Die SIDs lassen sich nicht zurücklesen. Für sie bleibt nur der Hörtest, bisher nur über den Pico-Ton.

**Im Emulator:** VIA, ACIA und CIA melden dort „FEHLT“, weil er diese Bausteine nicht nachbildet.
