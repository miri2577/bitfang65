#!/usr/bin/env python3
"""Erzeugt basic/montab.inc: Opcode-Tabellen für Disassembler und Assembler des Monitors.

Adressierungsarten (Index in MDLEN/MDPRE/SUF1–3):
  0 implizit, 1 Akku (A), 2 #imm, 3 zp, 4 zp,X, 5 zp,Y, 6 abs, 7 abs,X, 8 abs,Y,
  9 (ind), 10 (zp,X), 11 (zp),Y, 12 relativ
Nur die offiziellen NMOS-Opcodes; alle anderen erscheinen als "???".
Lizenz: MIT."""
import os

MNEM = """ADC AND ASL BCC BCS BEQ BIT BMI BNE BPL BRK BVC BVS CLC CLD CLI CLV CMP CPX CPY DEC DEX DEY
EOR INC INX INY JMP JSR LDA LDX LDY LSR NOP ORA PHA PHP PLA PLP ROL ROR RTI RTS SBC SEC SED SEI STA STX
STY TAX TAY TSX TXA TXS TYA""".split()
assert len(MNEM) == 56

GRP = (2, 3, 4, 6, 7, 8, 10, 11)        # imm zp zpx abs absx absy indx indy
SHF = (1, 3, 4, 6, 7)                    # acc zp zpx abs absx
OPS = {}


def put(mn, codes, modes):
    for c, m in zip(codes, modes):
        if c is not None:
            assert c not in OPS, hex(c)
            OPS[c] = (mn, m)


for mn, base in [("ORA", 0x00), ("AND", 0x20), ("EOR", 0x40), ("ADC", 0x60), ("LDA", 0xA0),
                 ("CMP", 0xC0), ("SBC", 0xE0)]:
    put(mn, [base + 9, base + 5, base + 0x15, base + 0xD, base + 0x1D, base + 0x19, base + 1, base + 0x11], GRP)
put("STA", [None, 0x85, 0x95, 0x8D, 0x9D, 0x99, 0x81, 0x91], GRP)
for mn, base in [("ASL", 0x00), ("ROL", 0x20), ("LSR", 0x40), ("ROR", 0x60)]:
    put(mn, [base + 0xA, base + 6, base + 0x16, base + 0xE, base + 0x1E], SHF)
put("DEC", [0xC6, 0xD6, 0xCE, 0xDE], (3, 4, 6, 7))
put("INC", [0xE6, 0xF6, 0xEE, 0xFE], (3, 4, 6, 7))
put("LDX", [0xA2, 0xA6, 0xB6, 0xAE, 0xBE], (2, 3, 5, 6, 8))
put("LDY", [0xA0, 0xA4, 0xB4, 0xAC, 0xBC], (2, 3, 4, 6, 7))
put("STX", [0x86, 0x96, 0x8E], (3, 5, 6))
put("STY", [0x84, 0x94, 0x8C], (3, 4, 6))
put("CPX", [0xE0, 0xE4, 0xEC], (2, 3, 6))
put("CPY", [0xC0, 0xC4, 0xCC], (2, 3, 6))
put("BIT", [0x24, 0x2C], (3, 6))
put("JMP", [0x4C, 0x6C], (6, 9))
put("JSR", [0x20], (6,))
for mn, c in [("BPL", 0x10), ("BMI", 0x30), ("BVC", 0x50), ("BVS", 0x70), ("BCC", 0x90), ("BCS", 0xB0),
              ("BNE", 0xD0), ("BEQ", 0xF0)]:
    put(mn, [c], (12,))
for mn, c in [("BRK", 0x00), ("PHP", 0x08), ("CLC", 0x18), ("PLP", 0x28), ("SEC", 0x38), ("RTI", 0x40),
              ("PHA", 0x48), ("CLI", 0x58), ("RTS", 0x60), ("PLA", 0x68), ("SEI", 0x78), ("DEY", 0x88),
              ("TXA", 0x8A), ("TYA", 0x98), ("TXS", 0x9A), ("TAY", 0xA8), ("TAX", 0xAA), ("CLV", 0xB8),
              ("TSX", 0xBA), ("INY", 0xC8), ("DEX", 0xCA), ("CLD", 0xD8), ("INX", 0xE8), ("NOP", 0xEA),
              ("SED", 0xF8)]:
    put(mn, [c], (0,))
assert len(OPS) == 151, len(OPS)

MDLEN = [0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1]
MDPRE = [0, 0, ord('#'), 0, 0, 0, 0, 0, 0, ord('('), ord('('), ord('('), 0]
SUF = ["", "", "", "", ",X", ",Y", "", ",X", ",Y", ")", ",X)", "),Y", ""]

names = ["???"] + MNEM
opmn = [names.index(OPS[c][0]) if c in OPS else 0 for c in range(256)]
opmd = [OPS[c][1] if c in OPS else 0 for c in range(256)]


def rows(label, data):
    out = [label + ":"]
    for i in range(0, len(data), 16):
        out.append("        .byte " + ", ".join("$%02X" % v for v in data[i:i + 16]))
    return out


lines = ["; Erzeugt von tools/gen_montab.py – nicht von Hand ändern.", ""]
lines += rows("OPMN", opmn) + rows("OPMD", opmd)
for k in range(3):
    lines += rows("MN%d" % (k + 1), [ord(n[k]) for n in names])
lines += rows("MDLEN", MDLEN) + rows("MDPRE", MDPRE)
for k in range(3):
    lines += rows("SUF%d" % (k + 1), [ord(s[k]) if len(s) > k else 0 for s in SUF])
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "basic", "montab.inc")
open(out, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("montab.inc: %d Opcodes, %d Mnemonics" % (len(OPS), len(MNEM)))
