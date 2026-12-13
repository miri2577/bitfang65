"""Platzierung der Bitfang-65-Platine (270 × 180 mm, Draufsicht, y nach unten, Rückseite oben = y 0).

PLACE: ref → (x, y, Drehung, Art)
    Art 'box':    x/y = linke obere Ecke des Courtyards nach dem Drehen
    Art 'origin': x/y = Ursprung des Footprints (für Teile, die über die Kante ragen)
NEAR:  ref → Anker; wird automatisch so nah wie möglich am Anker abgelegt.
Kleinteile ohne Eintrag landen neben dem Chip, nach dem design.py sie anlegt.
"""

W, H = 270.0, 180.0

PLACE = {
    # ── Rückkante, Öffnungen nach außen (-y)
    'J6':  (9.0,   0.0, 180, 'box'),        # RS-232 DB9
    'J1':  (44.0,  0.0,  90, 'box'),        # Strom USB-B
    'SW5': (68.0,  3.0,   0, 'origin'),     # Ein/Aus
    'J7':  (145.0, 2.6,   0, 'origin'),     # Cinch Ton L
    'J8':  (160.0, 2.6,   0, 'origin'),     # Cinch Ton R
    'J9':  (190.0, 2.6,   0, 'origin'),     # Cinch Bild
    'J2':  (202.0, 0.0, 180, 'box'),        # USB-Host USB-A
    'M3':  (246.0, 9.525, 0, 'origin'),     # HDMI-Modul, Buchse bündig mit der Kante
    # ── Stromversorgung hinter USB-B und Schalter
    'U30': (80.0,  2.0, 0, 'box'),          # MC34063
    'L1':  (94.0,  2.0, 0, 'box'),
    'D3':  (108.0, 2.0, 0, 'box'),
    'U31': (108.0, 9.0, 0, 'box'),          # 7812
    'U29': (80.0, 16.0, 0, 'box'),          # LM1117-3.3
    # ── Pico hinten rechts, USB-C an der rechten Kante; Pegelwandler darunter
    'M1':  (248.7, 50.0, 180, 'origin'),
    'U14': (220.0, 82.0, 0, 'box'),
    'U15': (234.0, 82.0, 0, 'box'),
    'U16': (248.0, 82.0, 0, 'box'),
    'U17': (212.0, 116.0, 90, 'box'),       # MCP23017 quer
    'M4':  (264.0, 118.0, 0, 'box'),        # SD-Modul an der rechten Kante
    # ── linke Kante: Joysticks, darunter WLAN
    'J4':  (0.0, 30.0, 270, 'box'),
    'J5':  (0.0, 66.0, 270, 'box'),
    'M2':  (0.0, 106.0,  0, 'box'),
    # ── Reihe 1: Ein-/Ausgabe und Ton
    'U5':  (22.0, 30.0, 0, 'box'),          # CIA1
    'U6':  (47.0, 30.0, 0, 'box'),          # CIA2
    'U7':  (72.0, 30.0, 0, 'box'),          # VIA1
    'U8':  (97.0, 30.0, 0, 'box'),          # VIA2
    'U10': (122.0, 30.0, 0, 'box'),         # YM2149
    'U11': (147.0, 30.0, 0, 'box'),         # SID1
    'U12': (172.0, 30.0, 0, 'box'),         # SID2
    'U24': (200.0, 32.0, 0, 'box'),         # TL072
    # ── Reihe 2: CPU, CPLD, Speicher, ACIA
    'U1':  (22.0, 100.0, 0, 'box'),         # 6502
    'U2':  (74.0, 108.0, 0, 'origin'),      # CPLD PLCC-84
    'U3':  (101.0, 100.0, 0, 'box'),        # RAM
    'U4':  (126.0, 100.0, 0, 'box'),        # Flash
    'U9':  (151.0, 100.0, 0, 'box'),        # ACIA
    'U23': (182.0, 104.0, 0, 'box'),        # MAX232 neben der ACIA
    # ── Vorderkante
    'J12': (9.0,  171.0, 90, 'box'),        # Erweiterungsport 2×25
    'J3':  (84.0, 174.0, 270, 'box'),       # C64-Tastatur 1×20
    'J10': (142.0, 171.0, 90, 'box'),       # Userport CIA2
    'J11': (180.0, 171.0, 90, 'box'),       # Userport VIA1
    'SW1': (224.0, 170.0, 0, 'box'),        # RESET
    'SW3': (236.0, 170.0, 0, 'box'),        # MENÜ
    'SW4': (248.0, 160.0, 0, 'box'),        # RESTORE
}

NEAR = {
    'U21': 'U1', 'J13': 'U2', 'U18': 'U17', 'U19': 'U17', 'U20': 'U17', 'U22': 'U5',
    'X1': 'U9', 'JP10': 'U9', 'JP11': 'U9',
    'JP1': 'U3', 'JP2': 'U11', 'JP4': 'U11', 'JP6': 'U11', 'JP7': 'U11',
    'JP3': 'U12', 'JP5': 'U12', 'JP8': 'U12', 'JP9': 'U12', 'JP12': 'U24',
    'SW2': 'M1', 'D1': 'SW3', 'D2': 'J1', 'U25': 'U1',
    'U32': 'U31',
}

# Anker für Kleinteile, wo die Reihenfolge in design.py nicht passt
GROUP_FIX = {'J7': 'U24', 'J8': 'U24', 'M3': 'M1', 'JP12': 'U24', 'J12': 'J12', 'M4': 'M4'}

# Befestigungslöcher M3 (Mitte), 4 mm vom Rand
HOLES = [(4.0, 4.0), (266.0, 4.0), (4.0, 176.0), (266.0, 176.0)]
