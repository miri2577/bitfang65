"""Erzeugt den hierarchischen KiCad-9-Schaltplan aus der Schaltungsbeschreibung (design.py).

Jeder Pin bekommt einen kurzen Drahtstummel und ein Netzlabel. Netze, die auf mehreren
Blättern vorkommen, werden globale Labels, sonst lokale. Pins mit Netz None erhalten
eine No-Connect-Markierung. Fehlende Pinzuordnungen brechen die Erzeugung ab.

Aufruf: python -I gen.py <ausgabeordner>
"""
import os
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from sexp import S, Sym, dump, find, findall  # noqa: E402
import symlib  # noqa: E402
import design  # noqa: E402
import customlib  # noqa: E402
import customsyms  # noqa: E402

G = 2.54
NS = uuid.UUID('6b1f3d0e-65b6-4c3a-9b65-b17fa9e65000')
PAPERS = [('A3', 420, 297), ('A2', 594, 420), ('A1', 841, 594), ('A0', 1189, 841)]
STUB = 2.54


def uid(*parts):
    return str(uuid.uuid5(NS, '/'.join(str(p) for p in parts)))


def snap(v):
    return round(v / G) * G


def font(size=1.27):
    return S('effects', S('font', S('size', size, size)))


def label_len(text):
    return len(text) * 1.05 + 3.0


class Placement:
    def __init__(self, part, unit, sym, pins):
        self.part, self.unit, self.sym, self.pins = part, unit, sym, pins
        x0, y0, x1, y1 = symlib.bbox(sym, unit)
        self.box = (x0, y0, x1, y1)
        ext = {'l': 0, 'r': 0, 't': 0, 'b': 0}
        for p in pins:
            net = part.nets.get(p['number'])
            w = STUB + (label_len(net) if net else 1)
            side = {0: 'l', 180: 'r', 90: 'b', 270: 't'}[int(p['angle']) % 360]
            ext[side] = max(ext[side], w)
        self.ext = ext
        self.w = (x1 - x0) + ext['l'] + ext['r'] + 6 * G
        self.h = (y1 - y0) + ext['t'] + ext['b'] + 5 * G


def load_parts():
    syms = {}
    for part in design.PARTS:
        nick, name = part.lib_id.split(':', 1)
        key = part.lib_id
        if key not in syms:
            syms[key] = symlib.resolve(design.LIBS[nick], name)
        part.sym = syms[key]
        allpins = symlib.pins(part.sym)
        numbers = {p['number'] for p in allpins if p['etype'] != 'no_connect'}
        missing = sorted(numbers - set(part.nets), key=lambda s: (len(s), s))
        extra = sorted(set(part.nets) - {p['number'] for p in allpins})
        if missing or extra:
            raise SystemExit(f'{part.ref} ({part.lib_id}): fehlende Pins {missing}, unbekannte Pins {extra}')
        part.allpins = allpins
        if not part.fp:
            fpp = [x for x in findall(part.sym, 'property') if str(x[1]) == 'Footprint']
            part.fp = str(fpp[0][2]) if fpp else ''
    return syms


def net_sheets():
    where = {}
    for part in design.PARTS:
        for net in part.nets.values():
            if net:
                where.setdefault(net, set()).add(part.sheet)
    return where


def layout(sheet):
    pls = []
    for part in [p for p in design.PARTS if p.sheet == sheet]:
        n = symlib.unit_count(part.sym)
        for u in range(1, n + 1):
            pins = [p for p in part.allpins if p['unit'] in (0, u)]
            if not pins:
                continue
            pls.append(Placement(part, u, part.sym, pins))
    for name, pw, ph in PAPERS:
        x, y, rowh = 25.4, 30.0, 0
        ok = True
        for pl in pls:
            if x + pl.w > pw - 20:
                x, y = 25.4, y + rowh
                rowh = 0
            pl.ox = snap(x + pl.ext['l'] - pl.box[0] + 2 * G)
            pl.oy = snap(y + pl.ext['t'] + pl.box[3] + 2 * G)
            x += pl.w
            rowh = max(rowh, pl.h)
            if pl.w > pw - 40:
                ok = False
        if ok and y + rowh < ph - 45:
            return name, pls
    return PAPERS[-1][0], pls


def emit_symbol(pl, path, project):
    part = pl.part
    lib_id = part.lib_id
    x0, y0, x1, y1 = pl.box
    out = S('symbol', S('lib_id', lib_id), S('at', pl.ox, pl.oy, 0), S('unit', pl.unit),
            S('exclude_from_sim', Sym('no')), S('in_bom', Sym('no' if part.ref.startswith('#') else 'yes')),
            S('on_board', Sym('no' if part.ref.startswith('#') else 'yes')), S('dnp', Sym('no')),
            S('uuid', uid('sym', part.ref, pl.unit)))
    eff_l = S('effects', S('font', S('size', 1.27, 1.27)), S('justify', Sym('left')))
    out.append(S('property', 'Reference', part.ref, S('at', snap(pl.ox + x0), pl.oy - y1 - 1.27, 0), eff_l))
    eff_l2 = S('effects', S('font', S('size', 1.27, 1.27)), S('justify', Sym('left')))
    out.append(S('property', 'Value', part.value, S('at', snap(pl.ox + x0), pl.oy - y0 + 2.54, 0), eff_l2))
    for k, v in (('Footprint', part.fp), ('Datasheet', ''), ('Description', part.desc)):
        out.append(S('property', k, v, S('at', pl.ox, pl.oy, 0),
                     S('effects', S('font', S('size', 1.27, 1.27)), S('hide', Sym('yes')))))
    for p in pl.pins:
        out.append(S('pin', p['number'], S('uuid', uid('pin', part.ref, pl.unit, p['number']))))
    out.append(S('instances', S('project', project, S('path', path, S('reference', part.ref), S('unit', pl.unit)))))
    return out


def emit_connections(pl, where, sheet):
    items = []
    part = pl.part
    for p in pl.pins:
        if p['etype'] == 'no_connect':
            continue
        px, py = pl.ox + p['x'], pl.oy - p['y']
        net = part.nets[p['number']]
        key = (part.ref, pl.unit, p['number'])
        if net is None:
            items.append(S('no_connect', S('at', px, py), S('uuid', uid('nc', *key))))
            continue
        ang = int(p['angle']) % 360
        dx, dy = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[ang]
        ex, ey = px + dx * STUB, py + dy * STUB
        items.append(S('wire', S('pts', S('xy', px, py), S('xy', ex, ey)),
                       S('stroke', S('width', 0), S('type', Sym('default'))), S('uuid', uid('w', *key))))
        lang = {(1, 0): 0, (-1, 0): 180, (0, 1): 270, (0, -1): 90}[(dx, dy)]
        just = 'right' if lang in (180, 270) else 'left'
        if len(where[net]) > 1 or net in design.POWER_NETS:
            items.append(S('global_label', net, S('shape', Sym('passive')), S('at', ex, ey, lang),
                           S('fields_autoplaced', Sym('yes')),
                           S('effects', S('font', S('size', 1.27, 1.27)), S('justify', Sym(just))),
                           S('uuid', uid('gl', *key)),
                           S('property', 'Intersheetrefs', '${INTERSHEET_REFS}', S('at', ex, ey, lang),
                             S('effects', S('font', S('size', 1.27, 1.27)), S('hide', Sym('yes'))))))
        else:
            items.append(S('label', net, S('at', ex, ey, lang), S('fields_autoplaced', Sym('yes')),
                           S('effects', S('font', S('size', 1.27, 1.27)), S('justify', Sym(just), Sym('bottom'))),
                           S('uuid', uid('lb', *key))))
    return items


def lib_symbols(parts):
    seen, out = set(), []
    for part in parts:
        if part.lib_id in seen:
            continue
        seen.add(part.lib_id)
        sym = [Sym('symbol'), part.lib_id] + list(part.sym[2:])
        out.append(sym)
    return S('lib_symbols', *out)


def title_block(title, page_title):
    return S('title_block', S('title', f'Bitfang 65 – {page_title}'), S('date', design.DATE),
             S('rev', design.REV), S('company', 'github.com/miri2577/bitfang65'),
             S('comment', 1, 'Erzeugt mit tools/schgen aus design.py – nicht von Hand ändern'))


def write(path, tree):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(dump(tree) + '\n')


def main(outdir):
    os.makedirs(outdir, exist_ok=True)
    project = design.PROJECT
    customlib.write_lib(design.LIBS['bitfang65'], customsyms.SYMBOLS)
    with open(os.path.join(outdir, 'sym-lib-table'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('(sym_lib_table\n\t(version 7)\n\t(lib (name "bitfang65")(type "KiCad")'
                '(uri "${KIPRJMOD}/bitfang65.kicad_sym")(options "")(descr "Bitfang 65"))\n)\n')
    pro = os.path.join(outdir, f'{project}.kicad_pro')
    if not os.path.exists(pro):
        with open(pro, 'w', encoding='utf-8', newline='\n') as f:
            f.write('{\n  "meta": {"filename": "%s.kicad_pro", "version": 3},\n  "sheets": []\n}\n' % project)
    load_parts()
    where = net_sheets()
    root_uuid = uid('root')
    root_items = []
    bx, by = 25.4, 40.64
    for i, (sheet, title) in enumerate(design.SHEETS):
        s_uuid = uid('sheet', sheet)
        paper, pls = layout(sheet)
        parts = [p for p in design.PARTS if p.sheet == sheet]
        path = f'/{root_uuid}/{s_uuid}'
        items = []
        for pl in pls:
            items.append(emit_symbol(pl, path, project))
            items.extend(emit_connections(pl, where, sheet))
        tree = S('kicad_sch', S('version', Sym('20250114')), S('generator', 'bitfang65_schgen'),
                 S('generator_version', '9.0'), S('uuid', s_uuid), S('paper', paper),
                 title_block(project, title), lib_symbols(parts), *items)
        write(os.path.join(outdir, f'{sheet}.kicad_sch'), tree)
        # Blattsymbol im Wurzelblatt
        col, row = i % 4, i // 4
        x, y = bx + col * 60.96, by + row * 30.48
        root_items.append(S('sheet', S('at', x, y), S('size', 50.8, 20.32), S('exclude_from_sim', Sym('no')),
                            S('in_bom', Sym('yes')), S('on_board', Sym('yes')), S('dnp', Sym('no')),
                            S('fields_autoplaced', Sym('yes')),
                            S('stroke', S('width', 0.1524), S('type', Sym('solid'))),
                            S('fill', S('color', 0, 0, 0, 0.0)), S('uuid', s_uuid),
                            S('property', 'Sheetname', title, S('at', x, y - 0.7, 0),
                              S('effects', S('font', S('size', 1.27, 1.27)), S('justify', Sym('left'), Sym('bottom')))),
                            S('property', 'Sheetfile', f'{sheet}.kicad_sch', S('at', x, y + 20.32 + 0.6, 0),
                              S('effects', S('font', S('size', 1.27, 1.27)), S('justify', Sym('left'), Sym('top')))),
                            S('instances', S('project', project, S('path', f'/{root_uuid}', S('page', str(i + 2)))))))
        print(f'{sheet:10s} {paper}  {len(parts):3d} Bauteile  {len(pls):3d} Einheiten')
    root = S('kicad_sch', S('version', Sym('20250114')), S('generator', 'bitfang65_schgen'),
             S('generator_version', '9.0'), S('uuid', root_uuid), S('paper', 'A4'),
             title_block(project, 'Übersicht'), S('lib_symbols'), *root_items,
             S('sheet_instances', S('path', '/', S('page', '1'))))
    write(os.path.join(outdir, f'{project}.kicad_sch'), root)
    nets = sorted(where)
    print(f'{len(design.PARTS)} Bauteile, {len(nets)} Netze')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'hardware'))
