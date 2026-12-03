"""Erzeugt die //PIN-Zwangsbelegung für den ATF15xx-Fitter aus der Schaltung (tools/schgen/design.py).

Aufruf: python -I tools/cpld_pins.py > build/pins.txt
So bleiben Schaltplan und CPLD-Pinbelegung immer gleich.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'schgen'))
import design  # noqa: E402

SPECIAL = {'PHI2B': 'phi2', '~{PHI0_OUT}': 'nphi0', '~{RESET}': 'nreset', '~{INH}': 'ninh', 'R/W': 'rw'}


def port(net):
    if net in SPECIAL:
        return SPECIAL[net]
    low = net.startswith('~{')
    n = net[2:-1] if low else net
    m = re.fullmatch(r'A(\d+)', n)
    if m:
        return f'a_{m[1]}'
    m = re.fullmatch(r'D(\d)', n)
    if m:
        return f'd_{m[1]}'
    # Verilog zählt ab 0: ram_a[2:0] = RAM_A16..18, rom_a[4:0] = ROM_A14..18
    m = re.fullmatch(r'(MODE|SID2_ADR|RAM_A|ROM_A)(\d+)', n)
    if m:
        base = {'RAM_A': 16, 'ROM_A': 14}.get(m[1], 0)
        return f'{m[1].lower()}_{int(m[2]) - base}'
    m = re.fullmatch(r'EXP(\d)', n)
    if m and low:
        return f'exp_n_{m[1]}'
    if low:
        return n.lower() + '_n'
    raise KeyError(net)


def assignment():
    cpld = next(p for p in design.PARTS if p.ref == 'U2')
    skip = {'+5V', 'GND', 'CPLD_TDI', 'CPLD_TMS', 'CPLD_TCK', 'CPLD_TDO', None}
    return {port(net): int(pin) for pin, net in cpld.nets.items() if net not in skip}


def check(fit_report):
    """Vergleicht die Pins im Fitter-Bericht mit dem Schaltplan; Rückgabe 0 = gleich."""
    want = assignment()
    got = {}
    for line in open(fit_report, encoding='latin-1'):
        m = re.match(r'Pin (\d+)\s+=\s+(\S+?);', line)
        if m:
            got[m[2].lower()] = int(m[1])
    bad = [(k, v, got.get(k)) for k, v in sorted(want.items()) if got.get(k) != v]
    for k, v, g in bad:
        print(f'PIN FALSCH: {k}: Schaltplan {v}, Fitter {g}')
    print(f'Pinprüfung: {len(want) - len(bad)}/{len(want)} wie im Schaltplan')
    return 1 if bad else 0


def main():
    if len(sys.argv) == 3 and sys.argv[1] == '--check':
        sys.exit(check(sys.argv[2]))
    print('//PIN: CHIP "bitfang65_cpld" ASSIGNED TO AN PLCC84')
    for name, pin in sorted(assignment().items(), key=lambda kv: kv[1]):
        print(f'//PIN: {name:12s} : {pin}')


if __name__ == '__main__':
    main()
