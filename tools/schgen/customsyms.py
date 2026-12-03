"""Projekteigene Symbole (Chips ohne KiCad-Symbol und Fertigmodule).

Pinlisten nach Datenblatt; Prüfstand in docs/schaltung.md, Abschnitt Quellen.
"""
from customlib import make_symbol

DIP40 = 'Package_DIP:DIP-40_W15.24mm_Socket'
DIP28 = 'Package_DIP:DIP-28_W15.24mm_Socket'


def r(a, b, prefix, typ):
    return [(n, f'{prefix}{i}', typ) for i, n in zip(range(len(a)), a)]


SYMBOLS = []


def add(*a, **k):
    SYMBOLS.append(make_symbol(*a, **k))


# NMOS 6502 (MOS/Rockwell/Synertek), DIP-40
add('6502',
    left=[(37, 'PHI0', 'in'), (40, '~{RES}', 'in'), (2, 'RDY', 'in'), (4, '~{IRQ}', 'in'), (6, '~{NMI}', 'in'),
          (38, 'SO', 'in'), None, (34, 'R/~{W}', 'out'), (7, 'SYNC', 'out'), (3, 'PHI1', 'out'), (39, 'PHI2', 'out'),
          None, (8, 'VCC', 'pwr'), (1, 'VSS', 'pwr'), (21, 'VSS', 'pwr'), (5, 'NC', 'nc'), (35, 'NC', 'nc'), (36, 'NC', 'nc')],
    right=[(9 + i, f'A{i}', 'out') for i in range(12)] + [(22 + i, f'A{12 + i}', 'out') for i in range(4)] + [None]
    + [(33 - i, f'D{i}', 'tri') for i in range(8)],
    footprint=DIP40, desc='NMOS 6502 CPU (6502A/B für 2 MHz)')

# MOS 6526 CIA, DIP-40
add('6526',
    left=[(33 - i, f'D{i}', 'tri') for i in range(8)] + [None]
    + [(38 - i, f'RS{i}', 'in') for i in range(4)] + [None]
    + [(22, 'R/~{W}', 'in'), (23, '~{CS}', 'in'), (25, 'PHI2', 'in'), (34, '~{RES}', 'in'), (21, '~{IRQ}', 'oc'),
       (19, 'TOD', 'in'), None, (20, 'VCC', 'pwr'), (1, 'VSS', 'pwr')],
    right=[(2 + i, f'PA{i}', 'bi') for i in range(8)] + [None] + [(10 + i, f'PB{i}', 'bi') for i in range(8)] + [None]
    + [(18, '~{PC}', 'out'), (24, '~{FLAG}', 'in'), (39, 'SP', 'bi'), (40, 'CNT', 'bi')],
    footprint=DIP40, desc='MOS 6526 CIA')

# MOS 6581/8580 SID, DIP-28
add('SID',
    left=[(15 + i, f'D{i}', 'tri') for i in range(8)] + [None]
    + [(9 + i, f'A{i}', 'in') for i in range(5)] + [None]
    + [(7, 'R/~{W}', 'in'), (8, '~{CS}', 'in'), (6, 'PHI2', 'in'), (5, '~{RES}', 'in'), None,
       (25, 'VCC', 'pwr'), (28, 'VDD', 'pwr'), (14, 'GND', 'pwr')],
    right=[(1, 'CAP1A', 'pas'), (2, 'CAP1B', 'pas'), (3, 'CAP2A', 'pas'), (4, 'CAP2B', 'pas'), None,
           (24, 'POTX', 'bi'), (23, 'POTY', 'bi'), None, (26, 'EXT_IN', 'in'), (27, 'AUDIO_OUT', 'out')],
    footprint=DIP28, desc='MOS 6581 (12 V) oder 8580 (9 V) SID', value='6581/8580')

# WDC W65C22N VIA, DIP-40 (N: /IRQ open drain)
add('W65C22N',
    left=[(33 - i, f'D{i}', 'tri') for i in range(8)] + [None]
    + [(38 - i, f'RS{i}', 'in') for i in range(4)] + [None]
    + [(22, 'R/~{W}', 'in'), (24, 'CS1', 'in'), (23, '~{CS2}', 'in'), (25, 'PHI2', 'in'), (34, '~{RES}', 'in'),
       (21, '~{IRQ}', 'oc'), None, (20, 'VDD', 'pwr'), (1, 'VSS', 'pwr')],
    right=[(2 + i, f'PA{i}', 'bi') for i in range(8)] + [(40, 'CA1', 'in'), (39, 'CA2', 'bi'), None]
    + [(10 + i, f'PB{i}', 'bi') for i in range(8)] + [(18, 'CB1', 'bi'), (19, 'CB2', 'bi')],
    footprint=DIP40, desc='WDC W65C22N VIA')

# WDC W65C51N ACIA, DIP-28
add('W65C51N',
    left=[(18 + i, f'D{i}', 'tri') for i in range(8)] + [None]
    + [(13, 'RS0', 'in'), (14, 'RS1', 'in'), (28, 'R/~{W}', 'in'), (2, 'CS0', 'in'), (3, '~{CS1}', 'in'),
       (27, 'PHI2', 'in'), (4, '~{RES}', 'in'), (26, '~{IRQ}', 'oc'), None, (15, 'VDD', 'pwr'), (1, 'VSS', 'pwr')],
    right=[(6, 'XTLI', 'in'), (7, 'XTLO', 'out'), (5, 'RXC', 'bi'), None,
           (10, 'TXD', 'out'), (12, 'RXD', 'in'), (8, '~{RTS}', 'out'), (9, '~{CTS}', 'in'),
           (11, '~{DTR}', 'out'), (16, '~{DCD}', 'in'), (17, '~{DSR}', 'in')],
    footprint=DIP28, desc='WDC W65C51N ACIA')

# Dallas DS1813-5 Reset-Baustein, TO-92
add('DS1813',
    left=[(2, 'VCC', 'pwr'), (3, 'GND', 'pwr')], right=[(1, '~{RST}', 'oc')],
    footprint='Package_TO_SOT_THT:TO-92_Inline', desc='Reset-Überwachung 5 V, Open Drain, Tastereingang')

# WeAct Studio RP2350B Core: eigene Nummerierung, siehe docs/schaltung.md
#   1–30: Leiste GP0–24 (ungerade = Randreihe, gerade = Innenreihe), Paar 1 = VBUS/5V
#   31–60: Leiste GP25–47, Paar 1 = GND/GND
h1 = [('VBUS', 'pwr'), ('5V', 'pwr'), ('GND', 'pwr'), ('GND', 'pwr'), ('VREF', 'pas'), ('GP0', 'bi')]
for k in range(1, 25, 2):
    h1 += [(f'GP{k}', 'bi'), (f'GP{k + 1}', 'bi')]
h2 = [('GND', 'pwr'), ('GND', 'pwr'), ('GND', 'pwr'), ('EN', 'in'), ('3V3', 'pwro'), ('3V3', 'pwro'),
      ('RUN', 'in'), ('GP47', 'bi')]
for k in range(46, 25, -2):
    h2 += [(f'GP{k}', 'bi'), (f'GP{k - 1}', 'bi')]
WEACT = {i + 1: n for i, n in enumerate(h1 + h2)}
_gp = sorted([(int(n[2:]), num, t) for num, (n, t) in WEACT.items() if n.startswith('GP')])
_pw = [(num, n, t) for num, (n, t) in WEACT.items() if not n.startswith('GP')]
add('WeAct_RP2350B_Core',
    left=[(num, f'GP{g}', t) for g, num, t in _gp[:24]] + [None] + [(num, n, t) for num, n, t in _pw[:6]],
    right=[(num, f'GP{g}', t) for g, num, t in _gp[24:]] + [None] + [(num, n, t) for num, n, t in _pw[6:]],
    ref='M', footprint='bitfang65:WeAct_RP2350B_Core', desc='WeAct Studio RP2350B Core, 2× 2×15, 41,4 × 41,1 mm')

# ESP32-C3 SuperMini: 1–8 Reihe 5V…GPIO0, 9–16 Reihe GPIO5…GPIO21, je ab USB-Ende, Reihenabstand 15,24 mm
add('ESP32C3_SuperMini',
    left=[(1, '5V', 'pwr'), (2, 'GND', 'pwr'), (3, '3V3', 'pwro'), (4, 'GPIO4', 'bi'), (5, 'GPIO3', 'bi'),
          (6, 'GPIO2', 'bi'), (7, 'GPIO1', 'bi'), (8, 'GPIO0', 'bi')],
    right=[(9, 'GPIO5', 'bi'), (10, 'GPIO6', 'bi'), (11, 'GPIO7', 'bi'), (12, 'GPIO8', 'bi'), (13, 'GPIO9', 'bi'),
           (14, 'GPIO10', 'bi'), (15, 'GPIO20/RX', 'bi'), (16, 'GPIO21/TX', 'bi')],
    ref='M', footprint='bitfang65:ESP32C3_SuperMini', desc='ESP32-C3 SuperMini als WLAN-Modem')

# Adafruit DVI Breakout 4984: JP3 1×11 = Pins 1–11, JP1 1×3 = Pins 12–14 (220 Ω je TMDS-Leitung auf dem Modul)
add('DVI_Breakout',
    left=[(2, 'CK+', 'in'), (1, 'CK-', 'in'), (5, 'D0+', 'in'), (4, 'D0-', 'in'), (8, 'D1+', 'in'), (7, 'D1-', 'in'),
          (11, 'D2+', 'in'), (10, 'D2-', 'in')],
    right=[(12, '5V', 'pwr'), (13, 'SDA', 'bi'), (14, 'SCL', 'bi'), None, (3, 'GND', 'pwr'), (6, 'GND', 'pwr'),
           (9, 'GND', 'pwr')],
    ref='M', footprint='bitfang65:DVI_Breakout', desc='HDMI-Buchse als Modul (DVI-Signale vom RP2350-HSTX)')

# Micro-SD-Modul, 3,3 V ohne Pegelwandler, 1×6
add('SD_Module',
    left=[(1, 'CS', 'in'), (2, 'SCK', 'in'), (3, 'MOSI', 'in'), (4, 'MISO', 'out')],
    right=[(5, '3V3', 'pwr'), (6, 'GND', 'pwr')],
    ref='M', footprint='Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical', desc='Micro-SD-Modul 3,3 V (SPI)')
