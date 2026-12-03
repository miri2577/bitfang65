"""Erzeugt die projekteigene Symbolbibliothek bitfang65.kicad_sym aus einfachen Pinlisten.

Jedes Symbol ist ein Rechteck mit Pins links und rechts (optional oben/unten).
Pinlisten: (nummer, name, typ). Typ-Kürzel: in, out, bi, tri, pas, pwr, pwro, oc, nc.
Ein Eintrag None erzeugt eine Lücke.
"""
from sexp import S, Sym, dump

TYPES = dict(**{'in': 'input', 'out': 'output', 'bi': 'bidirectional', 'tri': 'tri_state',
                'pas': 'passive', 'pwr': 'power_in', 'pwro': 'power_out', 'oc': 'open_collector',
                'nc': 'no_connect', 'any': 'unspecified'})
G = 2.54


def _font():
    return S('effects', S('font', S('size', 1.27, 1.27)))


def _prop(name, value, x, y, hide=False):
    eff = S('effects', S('font', S('size', 1.27, 1.27)))
    if hide:
        eff.append(S('hide', Sym('yes')))
    return S('property', name, value, S('at', x, y, 0), eff)


def make_symbol(name, left, right, top=(), bottom=(), ref='U', footprint='', desc='', width=None, value=None):
    nl, nr = len(left), len(right)
    rows = max(nl, nr, 1)
    if width is None:
        longest = max([len(p[1]) for p in list(left) + list(right) if p] + [4])
        width = max(10.16, round((longest * 1.27 * 2 + 5) / G) * G)
        tb = max(len(top), len(bottom))
        width = max(width, (tb + 1) * G)
    half_w = round(width / 2 / G) * G
    height = (rows + 1) * G
    top_y = round(height / 2 / G) * G
    pins = []

    def add(p, x, y, ang):
        if p is None:
            return
        num, pname, typ = p
        pins.append(S('pin', Sym(TYPES[typ]), Sym('line'), S('at', x, y, ang), S('length', 5.08),
                      S('name', pname, _font()), S('number', str(num), _font())))

    for i, p in enumerate(left):
        add(p, -half_w - 5.08, top_y - G * (i + 1), 0)
    for i, p in enumerate(right):
        add(p, half_w + 5.08, top_y - G * (i + 1), 180)
    bot_y = top_y - G * (rows + 1)
    for i, p in enumerate(top):
        x = -half_w + G * (i + 1)
        add(p, x, top_y + 5.08, 270)
    for i, p in enumerate(bottom):
        x = -half_w + G * (i + 1)
        add(p, x, bot_y - 5.08, 90)
    sym = S('symbol', name,
            S('pin_names', S('offset', 1.016)),
            S('exclude_from_sim', Sym('no')), S('in_bom', Sym('yes')), S('on_board', Sym('yes')),
            _prop('Reference', ref, -half_w, top_y + 1.27 + (5.08 if top else 0)),
            _prop('Value', value or name, -half_w, bot_y - 1.27 - (5.08 if bottom else 0)),
            _prop('Footprint', footprint, 0, 0, True),
            _prop('Datasheet', '', 0, 0, True),
            _prop('Description', desc, 0, 0, True),
            S('symbol', f'{name}_0_1',
              S('rectangle', S('start', -half_w, top_y), S('end', half_w, bot_y),
                S('stroke', S('width', 0.254), S('type', Sym('default'))),
                S('fill', S('type', Sym('background'))))),
            S('symbol', f'{name}_1_1', *pins))
    return sym


def write_lib(path, symbols):
    lib = S('kicad_symbol_lib', S('version', Sym('20241209')), S('generator', 'bitfang65_schgen'),
            S('generator_version', '1.0'), *symbols)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(dump(lib) + '\n')
