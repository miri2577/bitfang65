"""Minimaler S-Ausdruck-Leser und -Schreiber für KiCad-Dateien."""
import re

_TOKEN = re.compile(r'\s*(?:(\()|(\))|("(?:[^"\\]|\\.)*")|([^\s()"]+))')


class Sym(str):
    """Unquotiertes Atom (Schlüsselwort, Zahl)."""


def parse(text):
    stack, cur = [], []
    pos = 0
    n = len(text)
    while pos < n:
        m = _TOKEN.match(text, pos)
        if not m:
            if text[pos:].strip() == '':
                break
            raise ValueError(f'Unerwartetes Zeichen bei {pos}: {text[pos:pos+30]!r}')
        pos = m.end()
        lp, rp, s, a = m.groups()
        if lp:
            stack.append(cur)
            cur = []
        elif rp:
            done = cur
            cur = stack.pop()
            cur.append(done)
        elif s is not None:
            cur.append(bytes(s[1:-1], 'utf-8').decode('unicode_escape').encode('latin-1').decode('utf-8'))
        elif a is not None:
            cur.append(Sym(a))
    if len(cur) != 1:
        raise ValueError('Datei enthält nicht genau einen Wurzelausdruck')
    return cur[0]


def q(s):
    return '"' + str(s).replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'


def dump(node, indent=0):
    """Gibt einen Ausdruck als Text aus. Strings werden quotiert, Sym bleibt roh."""
    if isinstance(node, list):
        if not node:
            return '()'
        simple = all(not isinstance(x, list) for x in node)
        head = dump(node[0])
        if simple:
            return '(' + ' '.join(dump(x) for x in node) + ')'
        pad = '\t' * (indent + 1)
        parts = [head]
        for x in node[1:]:
            if isinstance(x, list):
                parts.append('\n' + pad + dump(x, indent + 1))
            else:
                parts.append(' ' + dump(x))
        return '(' + ''.join(parts) + '\n' + '\t' * indent + ')'
    if isinstance(node, Sym):
        return str(node)
    if isinstance(node, bool):
        return 'yes' if node else 'no'
    if isinstance(node, (int, float)):
        return fmt(node)
    return q(node)


def fmt(v):
    if isinstance(v, int):
        return str(v)
    s = f'{v:.4f}'.rstrip('0').rstrip('.')
    return s if s not in ('-0', '') else '0'


def find(node, key):
    for x in node:
        if isinstance(x, list) and x and x[0] == key:
            return x
    return None


def findall(node, key):
    return [x for x in node if isinstance(x, list) and x and x[0] == key]


def S(*items):
    """Baut eine Liste; erstes Element wird Sym."""
    out = [Sym(items[0])]
    out.extend(items[1:])
    return out
