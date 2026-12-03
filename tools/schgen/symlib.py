"""Symbole aus .kicad_sym-Bibliotheken laden, Ableitungen auflösen, Pins auslesen."""
import copy
import os
from sexp import parse, find, findall, Sym

_cache = {}


def load_lib(path):
    if path not in _cache:
        with open(path, encoding='utf-8') as f:
            tree = parse(f.read())
        syms = {}
        for s in findall(tree, 'symbol'):
            syms[str(s[1])] = s
        _cache[path] = syms
    return _cache[path]


def _rename_units(sym, old, new):
    for sub in findall(sym, 'symbol'):
        name = str(sub[1])
        if name.startswith(old + '_'):
            sub[1] = new + name[len(old):]


def resolve(libpath, name):
    """Liefert eine flache Kopie des Symbols (extends aufgelöst), Name ohne Bibliothekspräfix."""
    syms = load_lib(libpath)
    if name not in syms:
        raise KeyError(f'Symbol {name} nicht in {os.path.basename(libpath)}')
    sym = copy.deepcopy(syms[name])
    ext = find(sym, 'extends')
    if ext:
        base = resolve(libpath, str(ext[1]))
        # Eigenschaften des abgeleiteten Symbols gewinnen
        props = {str(p[1]): p for p in findall(sym, 'property')}
        out = [Sym('symbol'), name]
        for item in base[2:]:
            if isinstance(item, list) and item and item[0] == 'property' and str(item[1]) in props:
                out.append(props.pop(str(item[1])))
            else:
                out.append(item)
        for p in props.values():
            out.append(p)
        _rename_units(out, str(base[1]), name)
        sym = out
    return sym


def pins(sym):
    """Liste aller Pins: dict(number, name, x, y, angle, length, etype, unit)."""
    name = str(sym[1])
    res = []
    for sub in findall(sym, 'symbol'):
        sub_name = str(sub[1])
        parts = sub_name[len(name) + 1:].split('_')
        unit = int(parts[0]) if parts and parts[0].isdigit() else 0
        style = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 1
        if style == 2:  # De-Morgan-Variante überspringen
            continue
        for p in findall(sub, 'pin'):
            at = find(p, 'at')
            ln = find(p, 'length')
            nm = find(p, 'name')
            nr = find(p, 'number')
            res.append(dict(
                number=str(nr[1]), name=str(nm[1]),
                x=float(at[1]), y=float(at[2]), angle=float(at[3]) if len(at) > 3 else 0.0,
                length=float(ln[1]) if ln else 0.0, etype=str(p[1]), unit=unit,
                hidden=any(isinstance(t, Sym) and t == 'hide' for t in p) or bool(find(p, 'hide')),
            ))
    return res


def unit_count(sym):
    n = 0
    name = str(sym[1])
    for sub in findall(sym, 'symbol'):
        parts = str(sub[1])[len(name) + 1:].split('_')
        if parts and parts[0].isdigit():
            n = max(n, int(parts[0]))
    return max(n, 1)


def bbox(sym, unit):
    """Grobe Ausdehnung eines Units (Pins und Rechtecke) in Bibliothekskoordinaten."""
    xs, ys = [0.0], [0.0]
    name = str(sym[1])
    for sub in findall(sym, 'symbol'):
        parts = str(sub[1])[len(name) + 1:].split('_')
        u = int(parts[0]) if parts and parts[0].isdigit() else 0
        if u not in (0, unit):
            continue
        for r in findall(sub, 'rectangle'):
            s, e = find(r, 'start'), find(r, 'end')
            xs += [float(s[1]), float(e[1])]
            ys += [float(s[2]), float(e[2])]
        for p in findall(sub, 'pin'):
            at = find(p, 'at')
            xs.append(float(at[1]))
            ys.append(float(at[2]))
    return min(xs), min(ys), max(xs), max(ys)
