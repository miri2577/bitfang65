"""Erzeugt hardware/bitfang65.kicad_pcb aus der Netzliste (unverlegt) – läuft in KiCads Python:
    flatpak run --command=python3 org.kicad.KiCad tools/pcb/make_pcb.py
Netzliste vorher: kicad-cli sch export netlist -o hardware/build/bf.net hardware/bitfang65.kicad_sch
"""
import math
import os
import sys

import pcbnew

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'schgen'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'pcb'))
import sexp          # noqa: E402
import placement as PL  # noqa: E402
import design        # noqa: E402

LIBDIR = os.path.join(os.environ.get('KICAD10_FOOTPRINT_DIR', '/app/extensions/Library/footprints'), '')
OWN = os.path.join(ROOT, 'hardware', 'bitfang65.pretty')
MM = pcbnew.FromMM


def find(n, k):
    return [c for c in n if isinstance(c, list) and c and c[0] == k]


def load_netlist(path):
    t = sexp.parse(open(path, encoding='utf-8').read())
    comps = []
    for c in find(find(t, 'components')[0], 'comp'):
        comps.append((find(c, 'ref')[0][1], find(c, 'value')[0][1], find(c, 'footprint')[0][1]))
    pins = {}
    for net in find(find(t, 'nets')[0], 'net'):
        name = find(net, 'name')[0][1]
        for nd in find(net, 'node'):
            pins[(find(nd, 'ref')[0][1], find(nd, 'pin')[0][1])] = name
    return comps, pins


def box(fp):
    c = fp.GetCourtyard(pcbnew.F_CrtYd)
    b = c.BBox() if c.OutlineCount() else fp.GetBoundingBox(False)
    return [pcbnew.ToMM(b.GetLeft()), pcbnew.ToMM(b.GetTop()), pcbnew.ToMM(b.GetRight()), pcbnew.ToMM(b.GetBottom())]


def overlaps(a, b, gap=0.25):
    return not (a[2] + gap <= b[0] or b[2] + gap <= a[0] or a[3] + gap <= b[1] or b[3] + gap <= a[1])


def main():
    comps, pins = load_netlist(os.path.join(ROOT, 'hardware', 'build', 'bf.net'))
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(4)
    board.SetLayerType(pcbnew.In1_Cu, pcbnew.LT_POWER)
    board.SetLayerType(pcbnew.In2_Cu, pcbnew.LT_POWER)
    ds = board.GetDesignSettings()
    ds.m_TrackMinWidth = MM(0.2)
    ds.m_MinClearance = MM(0.2)
    ds.m_ViasMinSize = MM(0.6)
    ds.m_MinThroughDrill = MM(0.3)
    ds.m_HoleToHoleMin = MM(0.5)
    ds.m_CopperEdgeClearance = MM(0.4)

    nets = {}
    for name in sorted(set(pins.values())):
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        nets[name] = ni

    fps = {}
    for ref, val, fpname in comps:
        lib, name = fpname.split(':')
        path = OWN if lib == 'bitfang65' else LIBDIR + lib + '.pretty'
        fp = pcbnew.FootprintLoad(path, name)
        if fp is None:
            raise SystemExit(f'Footprint fehlt: {fpname}')
        fp.SetReference(ref)
        fp.SetValue(val)
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        for p in fp.Pads():
            n = pins.get((ref, p.GetNumber()))
            if n:
                p.SetNet(nets[n])
        board.Add(fp)
        fps[ref] = fp

    occupied = []
    PARK = [0.0]
    # Ränder und Befestigungslöcher frei halten
    for hx, hy in PL.HOLES:
        occupied.append([hx - 3.5, hy - 3.5, hx + 3.5, hy + 3.5])

    def put(ref, x, y, rot, mode):
        fp = fps[ref]
        fp.SetOrientationDegrees(rot)
        if mode == 'origin':
            fp.SetPosition(pcbnew.VECTOR2I(MM(x), MM(y)))
        else:
            fp.SetPosition(pcbnew.VECTOR2I(0, 0))
            b = box(fp)
            fp.SetPosition(pcbnew.VECTOR2I(MM(x - b[0]), MM(y - b[1])))
        b = box(fp)
        occupied.append(b)
        return b

    for ref, (x, y, rot, mode) in PL.PLACE.items():
        put(ref, x, y, rot, mode)

    def free(b, ignore_edge=False):
        if not ignore_edge and (b[0] < 0.5 or b[1] < 0.5 or b[2] > PL.W - 0.5 or b[3] > PL.H - 0.5):
            return False
        return not any(overlaps(b, o) for o in occupied)

    def near(ref, anchor):
        fp = fps[ref]
        ab = box(fps[anchor])
        acx, acy = (ab[0] + ab[2]) / 2, (ab[1] + ab[3]) / 2
        best = None
        for rot in (0, 90):
            fp.SetOrientationDegrees(rot)
            fp.SetPosition(pcbnew.VECTOR2I(0, 0))
            b0 = box(fp)
            if b0[2] - b0[0] > PL.W / 2:
                continue
            w, h = b0[2] - b0[0], b0[3] - b0[1]
            step = 0.5
            for ring in range(0, 200):
                d = ring * step
                cands = []
                x0, y0, x1, y1 = ab[0] - d - w, ab[1] - d - h, ab[2] + d, ab[3] + d
                k = x0
                while k <= x1:
                    cands += [(k, y0), (k, y1)]
                    k += step
                k = y0
                while k <= y1:
                    cands += [(x0, k), (x1, k)]
                    k += step
                hit = None
                for (cx, cy) in cands:
                    b = [cx, cy, cx + w, cy + h]
                    if free(b):
                        dist = math.hypot(cx + w / 2 - acx, cy + h / 2 - acy)
                        if hit is None or dist < hit[0]:
                            hit = (dist, cx, cy)
                if hit:
                    if best is None or hit[0] < best[0]:
                        best = (hit[0], rot, hit[1] - b0[0], hit[2] - b0[1], w, h)
                    break
        if best is None:
            print(f'kein Platz für {ref} bei {anchor}')
            fp.SetOrientationDegrees(0)
            fp.SetPosition(pcbnew.VECTOR2I(0, 0))
            b0 = box(fp)
            px = PL.W + 10 + PARK[0]
            fp.SetPosition(pcbnew.VECTOR2I(MM(px - b0[0]), MM(10 - b0[1])))
            PARK[0] += b0[2] - b0[0] + 2
            return
        _, rot, ox, oy, w, h = best
        fp.SetOrientationDegrees(rot)
        fp.SetPosition(pcbnew.VECTOR2I(MM(ox), MM(oy)))
        occupied.append(box(fp))

    for ref, anchor in PL.NEAR.items():
        near(ref, anchor)

    # Kleinteile nach der Reihenfolge in design.py
    anchor = None
    placed = set(PL.PLACE) | set(PL.NEAR)
    for p in design.PARTS:
        if p.ref.startswith('#'):
            continue
        if p.ref[0] in 'UMJ' or p.ref.startswith('SW'):
            anchor = PL.GROUP_FIX.get(p.ref, p.ref)
            continue
        if p.ref in placed or p.ref not in fps:
            continue
        near(p.ref, anchor)
        placed.add(p.ref)
    missing = [r for r in fps if r not in placed and r not in PL.PLACE]
    for r in missing:
        print('ohne Platz:', r)

    # Umriss
    pts = [(0, 0), (PL.W, 0), (PL.W, PL.H), (0, PL.H)]
    for i in range(4):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pcbnew.VECTOR2I(MM(pts[i][0]), MM(pts[i][1])))
        s.SetEnd(pcbnew.VECTOR2I(MM(pts[(i + 1) % 4][0]), MM(pts[(i + 1) % 4][1])))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(MM(0.1))
        board.Add(s)

    # Befestigungslöcher M3
    for i, (hx, hy) in enumerate(PL.HOLES):
        fp = pcbnew.FootprintLoad(LIBDIR + 'MountingHole.pretty', 'MountingHole_3.2mm_M3')
        fp.SetReference(f'H{i + 1}')
        fp.SetPosition(pcbnew.VECTOR2I(MM(hx), MM(hy)))
        board.Add(fp)

    # Innenlagen: GND und +5V vollflächig
    for layer, net in ((pcbnew.In1_Cu, 'GND'), (pcbnew.In2_Cu, '+5V')):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(nets[net])
        ol = z.Outline()
        ol.NewOutline()
        for x, y in ((0.3, 0.3), (PL.W - 0.3, 0.3), (PL.W - 0.3, PL.H - 0.3), (0.3, PL.H - 0.3)):
            ol.Append(MM(x), MM(y))
        z.SetLocalClearance(MM(0.3))
        z.SetMinThickness(MM(0.25))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetThermalReliefGap(MM(0.4))
        z.SetThermalReliefSpokeWidth(MM(0.5))
        board.Add(z)

    out = os.environ.get('BF_PCB_OUT') or os.path.join(ROOT, 'hardware', 'bitfang65.kicad_pcb')
    board.Save(out)
    print('gespeichert:', out, len(fps), 'Bauteile')


main()
