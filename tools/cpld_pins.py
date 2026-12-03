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
    m = re.fullmatch(r'(MODE|SID2_ADR|RAM_A|ROM_A)(\d+)', n)
    if m:
        return f'{m[1].lower()}_{m[2]}'
    m = re.fullmatch(r'EXP(\d)', n)
    if m and low:
        return f'exp_n_{m[1]}'
    if low:
        return n.lower() + '_n'
    raise KeyError(net)


def main():
    cpld = next(p for p in design.PARTS if p.ref == 'U2')
    skip = {'+5V', 'GND', 'CPLD_TDI', 'CPLD_TMS', 'CPLD_TCK', 'CPLD_TDO', None}
    print('//PIN: CHIP "bitfang65_cpld" ASSIGNED TO AN PLCC84')
    for pin, net in sorted(cpld.nets.items(), key=lambda kv: int(kv[0])):
        if net in skip:
            continue
        print(f'//PIN: {port(net):12s} : {pin}')


if __name__ == '__main__':
    main()
