"""Footprints der Fertigmodule und der Cinch-Buchse → hardware/bitfang65.pretty.

Quellen (Maße):
  WeAct RP2350B Core   vendor/weact/尺寸图.pdf (WeActStudio.RP2350BCoreBoard/HDK): 41,402 × 41,148 mm,
                       Außenreihen 38,1 mm auseinander, je 2×15 im 2,54-mm-Raster, USB-C an der linken Kante
  ESP32-C3 SuperMini   22,52 × 18 mm, 2×8, Reihen 15,24 mm; Draufsicht mit USB oben:
                       rechts 5V/GND/3V3/GPIO4…0, links GPIO5…21 (Pinout von lastminuteengineers.com)
  Adafruit DVI 4984    vendor/adafruit/dvi.brd (Adafruit-DVI-Breakout-Board-PCB): 30,48 × 19,05 mm
  Cinch CUI RCJ-01x    vendor/rca/rcj-01.pdf: Reihe 3 Löcher (Ø2,6 / Ø1,7 / Ø2,6, 5 mm Abstand) vorn,
                       Einzelloch Ø2,6 4,5 mm dahinter = Mittelkontakt
Aufruf: python3 -I tools/pcb/footprints.py
"""
import os

OUT = os.path.join(os.path.dirname(__file__), '..', '..', 'hardware', 'bitfang65.pretty')


def pad(num, x, y, drill=1.0, size=1.7, square=False):
    shape = 'rect' if square else 'circle'
    return (f'  (pad "{num}" thru_hole {shape} (at {x:.3f} {y:.3f}) (size {size} {size}) (drill {drill}) '
            f'(layers "*.Cu" "*.Mask"))\n')


def rect(layer, x1, y1, x2, y2, w=0.12):
    return f'  (fp_rect (start {x1:.3f} {y1:.3f}) (end {x2:.3f} {y2:.3f}) (stroke (width {w}) (type solid)) (fill no) (layer "{layer}"))\n'


def text(kind, val, x, y, layer, hide=False):
    h = ' hide' if hide else ''
    return (f'  (fp_text {kind} "{val}" (at {x:.3f} {y:.3f}) (layer "{layer}"){h}\n'
            f'    (effects (font (size 1 1) (thickness 0.15))))\n')


def write(name, descr, body, ref_y, val_y):
    s = f'(footprint "{name}" (version 20240108) (generator "bitfang65")\n  (layer "F.Cu")\n  (descr "{descr}")\n  (attr through_hole)\n'
    s += text('reference', 'REF**', 0, ref_y, 'F.SilkS') + text('value', name, 0, val_y, 'F.Fab')
    s += body + ')\n'
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, name + '.kicad_mod'), 'w', encoding='utf-8') as f:
        f.write(s)


def weact():
    b = ''
    for n in range(1, 61):
        if n <= 30:                        # untere Leiste: GP0–24, Paar 1 = VBUS/5V
            col, outer, y_o, y_i = (n - 1) // 2, n % 2 == 1, 19.05, 16.51
        else:                              # obere Leiste: GP25–47, Paar 1 = GND/GND
            m = n - 31
            col, outer, y_o, y_i = m // 2, m % 2 == 0, -19.05, -16.51
        x = -17.78 + 2.54 * col
        b += pad(n, x, y_o if outer else y_i, square=n in (1, 31))
    b += rect('F.SilkS', -20.80, -20.67, 20.80, 20.67)
    b += rect('F.Fab', -20.701, -20.574, 20.701, 20.574, 0.1)
    b += rect('F.Fab', -22.0, -4.5, -18.5, 4.5, 0.1)       # USB-C ragt etwas über die Kante
    b += rect('F.CrtYd', -22.5, -21.0, 21.0, 21.0, 0.05)
    b += '  (fp_text user "USB-C" (at -16 0 90) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))\n'
    write('WeAct_RP2350B_Core', 'WeAct Studio RP2350B Core, 2x 2x15 Buchsenleiste, USB-C links', b, -22.2, 0)


def esp32c3():
    b = ''
    for k in range(8):
        y = -8.89 + 2.54 * k
        b += pad(1 + k, 7.62, y, square=k == 0)      # rechts: 5V GND 3V3 GPIO4 3 2 1 0
        b += pad(9 + k, -7.62, y)                    # links:  GPIO5 6 7 8 9 10 20 21
    b += rect('F.SilkS', -9.1, -12.5, 9.1, 10.25)
    b += rect('F.Fab', -9.0, -12.39, 9.0, 10.13, 0.1)
    b += rect('F.Fab', -4.5, -13.6, 4.5, -8.0, 0.1)        # USB-C
    b += rect('F.CrtYd', -9.5, -14.0, 9.5, 10.6, 0.05)
    b += '  (fp_text user "USB" (at 0 -10.5) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))\n'
    b += '  (fp_text user "Antenne" (at 0 8.5) (layer "F.SilkS") (effects (font (size 0.8 0.8) (thickness 0.12))))\n'
    write('ESP32C3_SuperMini', 'ESP32-C3 SuperMini, 2x8, Reihen 15,24 mm, USB oben', b, -15.0, 0)


def dvi():
    b = ''
    for n in range(1, 12):
        b += pad(n, 27.94 - 2.54 * (n - 1) - 15.24, 6.985, square=n == 1)
    for m in range(12, 15):
        b += pad(m, 12.70, 9.525 - (7.62 + 2.54 * (m - 12)), square=m == 12)
    b += rect('F.SilkS', -15.34, -9.625, 15.34, 9.625)
    b += rect('F.Fab', -15.24, -9.525, 15.24, 9.525, 0.1)
    b += rect('F.Fab', -7.6, -10.6, 7.6, -3.0, 0.1)          # HDMI-Buchse, Öffnung oben
    b += rect('F.CrtYd', -15.8, -11.0, 15.8, 10.1, 0.05)
    b += '  (fp_text user "HDMI" (at 0 -6.5) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))\n'
    write('DVI_Breakout', 'Adafruit DVI Breakout 4984, JP3 1x11 unten, JP1 1x3 rechts, HDMI oben', b, 11.5, 0)


def cinch():
    # Öffnung zeigt nach -y (Platinenkante); Reihe vorn auf y = 0, Mittelkontakt 4,5 mm dahinter
    b = pad(1, 0, 4.5, drill=2.6, size=3.8, square=True)    # Mittelkontakt = Signal
    b += pad(2, -5.0, 0, drill=2.6, size=3.8)               # Mantel
    b += pad(2, 5.0, 0, drill=2.6, size=3.8)
    b += pad('', 0, 0, drill=1.7, size=2.6)                 # vordere Lasche, ohne Netz
    b += rect('F.SilkS', -5.6, -0.6, 5.6, 5.9)
    b += rect('F.Fab', -5.5, -0.5, 5.5, 5.75, 0.1)
    b += rect('F.Fab', -4.15, -8.75, 4.15, -0.5, 0.1)       # Hülse ragt über die Kante
    b += rect('F.CrtYd', -6.2, -9.2, 6.2, 6.4, 0.05)
    write('RCA_Cinch_PCB', 'Cinch-Buchse CUI RCJ-01x, abgewinkelt, Öffnung nach -y', b, 7.5, -3)


if __name__ == '__main__':
    weact(); esp32c3(); dvi(); cinch()
    print('Footprints in', os.path.normpath(OUT))
