"""Verlegen mit Freerouting – läuft in KiCads Python:
    route.py export   hardware/bitfang65.kicad_pcb → hardware/build/bitfang65.dsn (Versorgung 0,6 mm breit)
    route.py import   hardware/build/bitfang65.ses → Leiterbahnen übernehmen, GND-Flächen außen, Zonen füllen
GND und +5V liegen als Flächen auf In1/In2; alle Bauteile sind bedrahtet und berühren die Flächen direkt.
"""
import os
import re
import sys

import pcbnew

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
PCB = os.path.join(ROOT, 'hardware', 'bitfang65.kicad_pcb')
DSN = os.path.join(ROOT, 'hardware', 'build', 'bitfang65.dsn')
SES = os.path.join(ROOT, 'hardware', 'build', 'bitfang65.ses')
POWER = ['+3V3', '+12V', '+15V', '+9V', 'VBUS', 'VIN_F', 'SID1_VDD', 'SID2_VDD',
         '/Ein-{slash}Ausgabe/JOY_5V', 'USBH_5V', '/Versorgung, Erweiterung/BST_SW', '/Versorgung, Erweiterung/BST_IPK']
MM = pcbnew.FromMM


def export():
    board = pcbnew.LoadBoard(PCB)
    if not pcbnew.ExportSpecctraDSN(board, DSN):
        raise SystemExit('DSN-Export fehlgeschlagen')
    s = open(DSN, encoding='utf-8').read()
    m = re.search(r'\(class kicad_default(.*?)\(circuit', s, re.S)
    names = m.group(1)
    power = []
    for n in POWER:
        q = f'"{n}"' if (' ' in n or '{' in n or '/' in n) else n
        for cand in (q, n):
            pat = r'(?<![^\s(])' + re.escape(cand) + r'(?![^\s)])'
            if re.search(pat, names):
                names = re.sub(pat, '', names, count=1)
                power.append(cand)
                break
    s = s[:m.start(1)] + names + s[m.end(1):]
    via = re.search(r'\(use_via ([^)]*)\)', s).group(1)
    cls = (f'    (class Versorgung {" ".join(power)}\n      (circuit (use_via {via}))\n'
           f'      (rule (width 600) (clearance 250))\n    )\n')
    i = s.rindex('(wiring')
    j = s.rindex(')', 0, s.rindex('(network') + s[s.rindex('(network'):].index('(wiring'))
    s = s[:j] + cls + s[j:]
    open(DSN, 'w', encoding='utf-8').write(s)
    print('DSN:', DSN, '– Versorgungsnetze:', len(power))


def add_pour(board, layer):
    net = board.FindNet('GND')
    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNet(net)
    ol = z.Outline()
    ol.NewOutline()
    w, h = pcbnew.ToMM(board.GetBoardEdgesBoundingBox().GetWidth()), pcbnew.ToMM(board.GetBoardEdgesBoundingBox().GetHeight())
    for x, y in ((0.5, 0.5), (w - 0.5, 0.5), (w - 0.5, h - 0.5), (0.5, h - 0.5)):
        ol.Append(MM(x), MM(y))
    z.SetLocalClearance(MM(0.3))
    z.SetMinThickness(MM(0.25))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetAssignedPriority(0)
    board.Add(z)


def do_import():
    board = pcbnew.LoadBoard(PCB)
    if not pcbnew.ImportSpecctraSES(board, SES):
        raise SystemExit('SES-Import fehlgeschlagen')
    add_pour(board, pcbnew.F_Cu)
    add_pour(board, pcbnew.B_Cu)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(PCB)
    print('verlegt und gefüllt:', PCB, len(board.GetTracks()), 'Bahnen/Durchkontakte')


if __name__ == '__main__':
    {'export': export, 'import': do_import}[sys.argv[1]]()
