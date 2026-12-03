/* Bitfang 65 – NMOS-6502-Kern.
 * Dokumentierte Befehle mit NMOS-Dezimalmodus und exakter Zykelzahl (inkl. Seitenwechsel
 * und Sprünge), dazu die stabilen undokumentierten Befehle (LAX, SAX, DCP, ISC, SLO, RLA,
 * SRE, RRA, NOPs, ANC, ALR, ARR, SBX, SBC #$EB). KIL-Befehle halten die CPU an.
 * Lizenz: MIT (siehe LICENSE-SOFTWARE). */
#include "cpu6502.h"

static const uint8_t cyc[256] = {
    7,6,0,8,3,3,5,5,3,2,2,2,4,4,6,6, 2,5,0,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,0,8,3,3,5,5,4,2,2,2,4,4,6,6, 2,5,0,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,0,8,3,3,5,5,3,2,2,2,3,4,6,6, 2,5,0,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,0,8,3,3,5,5,4,2,2,2,5,4,6,6, 2,5,0,8,4,4,6,6,2,4,2,7,4,4,7,7,
    2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,6,0,6,4,4,4,4,2,5,2,5,5,5,5,5,
    2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,5,0,5,4,4,4,4,2,4,2,4,4,4,4,4,
    2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,0,8,4,4,6,6,2,4,2,7,4,4,7,7,
    2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,0,8,4,4,6,6,2,4,2,7,4,4,7,7,
};

#define RD(a) c->read(c->ctx, (uint16_t)(a))
#define WR(a, v) c->write(c->ctx, (uint16_t)(a), (uint8_t)(v))

static uint16_t rd16(cpu6502 *c, uint16_t a) { return (uint16_t)(RD(a) | (RD((uint16_t)(a + 1)) << 8)); }
static uint16_t rd16zp(cpu6502 *c, uint8_t a) { return (uint16_t)(RD(a) | (RD((uint8_t)(a + 1)) << 8)); }
static void push(cpu6502 *c, uint8_t v) { WR(0x100 | c->s, v); c->s--; }
static uint8_t pull(cpu6502 *c) { c->s++; return RD(0x100 | c->s); }
static void setnz(cpu6502 *c, uint8_t v) {
    c->p = (uint8_t)((c->p & ~(FL_N | FL_Z)) | (v & FL_N) | (v ? 0 : FL_Z));
}
static void flag(cpu6502 *c, uint8_t f, int on) { if (on) c->p |= f; else c->p &= (uint8_t)~f; }

void cpu_reset(cpu6502 *c) {
    c->s = 0xFD;
    c->p = FL_I | FL_U;
    c->pc = rd16(c, 0xFFFC);
    c->jammed = 0;
    c->cycles += 7;
}

static void interrupt(cpu6502 *c, uint16_t vec, int brk) {
    push(c, (uint8_t)(c->pc >> 8));
    push(c, (uint8_t)c->pc);
    push(c, (uint8_t)((c->p | FL_U | (brk ? FL_B : 0)) & (brk ? 0xFF : ~FL_B)));
    c->p |= FL_I;
    c->pc = rd16(c, vec);
}

void cpu_nmi(cpu6502 *c) { c->nmi_pending = 1; }

static void adc(cpu6502 *c, uint8_t v) {
    unsigned carry = c->p & FL_C;
    if (c->p & FL_D) {
        unsigned t = (c->a & 0x0F) + (v & 0x0F) + carry;
        if (t > 9) t += 6;
        t = (t <= 0x0F) ? (t & 0x0F) + (c->a & 0xF0) + (v & 0xF0)
                        : (t & 0x0F) + (c->a & 0xF0) + (v & 0xF0) + 0x10;
        flag(c, FL_Z, ((c->a + v + carry) & 0xFF) == 0);
        flag(c, FL_N, t & 0x80);
        flag(c, FL_V, ((c->a ^ t) & 0x80) && !((c->a ^ v) & 0x80));
        if ((t & 0x1F0) > 0x90) t += 0x60;
        flag(c, FL_C, (t & 0xFF0) > 0xF0);
        c->a = (uint8_t)t;
    } else {
        unsigned t = c->a + v + carry;
        flag(c, FL_V, !((c->a ^ v) & 0x80) && ((c->a ^ t) & 0x80));
        flag(c, FL_C, t > 0xFF);
        c->a = (uint8_t)t;
        setnz(c, c->a);
    }
}

static void sbc(cpu6502 *c, uint8_t v) {
    unsigned borrow = (c->p & FL_C) ? 0 : 1;
    unsigned t = (unsigned)c->a - v - borrow;
    if (c->p & FL_D) {
        unsigned ta = (c->a & 0x0F) - (v & 0x0F) - borrow;
        if (ta & 0x10) ta = ((ta - 6) & 0x0F) | ((c->a & 0xF0) - (v & 0xF0) - 0x10);
        else ta = (ta & 0x0F) | ((c->a & 0xF0) - (v & 0xF0));
        if (ta & 0x100) ta -= 0x60;
        flag(c, FL_C, t < 0x100);
        setnz(c, (uint8_t)t);
        flag(c, FL_V, ((c->a ^ t) & 0x80) && ((c->a ^ v) & 0x80));
        c->a = (uint8_t)ta;
    } else {
        flag(c, FL_C, t < 0x100);
        flag(c, FL_V, ((c->a ^ t) & 0x80) && ((c->a ^ v) & 0x80));
        c->a = (uint8_t)t;
        setnz(c, c->a);
    }
}

static void cmp(cpu6502 *c, uint8_t r, uint8_t v) {
    flag(c, FL_C, r >= v);
    setnz(c, (uint8_t)(r - v));
}
static uint8_t asl(cpu6502 *c, uint8_t v) { flag(c, FL_C, v & 0x80); v <<= 1; setnz(c, v); return v; }
static uint8_t lsr(cpu6502 *c, uint8_t v) { flag(c, FL_C, v & 1); v >>= 1; setnz(c, v); return v; }
static uint8_t rol(cpu6502 *c, uint8_t v) {
    uint8_t n = (uint8_t)((v << 1) | (c->p & FL_C)); flag(c, FL_C, v & 0x80); setnz(c, n); return n;
}
static uint8_t ror(cpu6502 *c, uint8_t v) {
    uint8_t n = (uint8_t)((v >> 1) | ((c->p & FL_C) << 7)); flag(c, FL_C, v & 1); setnz(c, n); return n;
}

int cpu_step(cpu6502 *c) {
    if (c->jammed) { c->cycles += 1; return 1; }
    if (c->nmi_pending) {
        c->nmi_pending = 0;
        interrupt(c, 0xFFFA, 0);
        c->cycles += 7;
        return 7;
    }
    if (c->irq_line && !(c->p & FL_I)) {
        interrupt(c, 0xFFFE, 0);
        c->cycles += 7;
        return 7;
    }

    uint8_t op = RD(c->pc++);
    int n = cyc[op];
    uint16_t ea = 0;
    int cross = 0;
    int mode = 0; /* 0 impl, 1 imm, 2 zp, 3 zpx, 4 zpy, 5 abs, 6 absx, 7 absy, 8 indx, 9 indy, 10 rel, 11 ind */

    /* Adressierungsart aus dem Opcode-Raster ableiten */
    switch (op & 0x1F) {
    case 0x00: mode = (op == 0x20) ? 5 : (op >= 0x80 ? 1 : 0); break;
    case 0x01: case 0x03: mode = 8; break;
    case 0x02: mode = (op >= 0x80) ? 1 : 0; break;
    case 0x04: case 0x05: case 0x06: case 0x07: mode = 2; break;
    case 0x08: case 0x0A: case 0x18: case 0x1A: mode = 0; break;
    case 0x09: case 0x0B: mode = 1; break;
    case 0x0C: case 0x0D: case 0x0E: case 0x0F: mode = (op == 0x6C) ? 11 : 5; break;
    case 0x10: mode = 10; break;
    case 0x11: case 0x13: mode = 9; break;
    case 0x12: mode = 0; break;
    case 0x14: case 0x15: mode = 3; break;
    case 0x16: case 0x17: mode = (op == 0x96 || op == 0xB6 || op == 0x97 || op == 0xB7) ? 4 : 3; break;
    case 0x19: case 0x1B: mode = 7; break;
    case 0x1C: case 0x1D: mode = 6; break;
    case 0x1E: case 0x1F: mode = (op == 0x9E || op == 0xBE || op == 0x9F || op == 0xBF) ? 7 : 6; break;
    }
    if (op == 0x40 || op == 0x60) mode = 0;

    switch (mode) {
    case 1: ea = c->pc++; break;
    case 2: ea = RD(c->pc++); break;
    case 3: ea = (uint8_t)(RD(c->pc++) + c->x); break;
    case 4: ea = (uint8_t)(RD(c->pc++) + c->y); break;
    case 5: ea = rd16(c, c->pc); c->pc += 2; break;
    case 6: { uint16_t b = rd16(c, c->pc); c->pc += 2; ea = (uint16_t)(b + c->x); cross = (b ^ ea) > 0xFF; } break;
    case 7: { uint16_t b = rd16(c, c->pc); c->pc += 2; ea = (uint16_t)(b + c->y); cross = (b ^ ea) > 0xFF; } break;
    case 8: ea = rd16zp(c, (uint8_t)(RD(c->pc++) + c->x)); break;
    case 9: { uint16_t b = rd16zp(c, RD(c->pc++)); ea = (uint16_t)(b + c->y); cross = (b ^ ea) > 0xFF; } break;
    case 10: ea = c->pc++; break;
    case 11: { uint16_t p = rd16(c, c->pc); c->pc += 2;
               ea = (uint16_t)(RD(p) | (RD((p & 0xFF00) | ((p + 1) & 0xFF)) << 8)); } break; /* JMP-Seitenfehler */
    }
#define V RD(ea)
#define XC n += cross /* Lesebefehle: +1 bei Seitenwechsel */
#define BR(cond) do { int8_t d = (int8_t)RD(ea); if (cond) { uint16_t t = (uint16_t)(c->pc + d); \
                     n += 1 + (((c->pc ^ t) & 0xFF00) != 0); c->pc = t; } } while (0)

    switch (op) {
    /* Laden und Speichern */
    case 0xA9: case 0xA5: case 0xB5: case 0xAD: case 0xBD: case 0xB9: case 0xA1: case 0xB1:
        c->a = V; setnz(c, c->a); XC; break;
    case 0xA2: case 0xA6: case 0xB6: case 0xAE: case 0xBE: c->x = V; setnz(c, c->x); XC; break;
    case 0xA0: case 0xA4: case 0xB4: case 0xAC: case 0xBC: c->y = V; setnz(c, c->y); XC; break;
    case 0x85: case 0x95: case 0x8D: case 0x9D: case 0x99: case 0x81: case 0x91: WR(ea, c->a); break;
    case 0x86: case 0x96: case 0x8E: WR(ea, c->x); break;
    case 0x84: case 0x94: case 0x8C: WR(ea, c->y); break;
    /* Transfer */
    case 0xAA: c->x = c->a; setnz(c, c->x); break;
    case 0xA8: c->y = c->a; setnz(c, c->y); break;
    case 0x8A: c->a = c->x; setnz(c, c->a); break;
    case 0x98: c->a = c->y; setnz(c, c->a); break;
    case 0xBA: c->x = c->s; setnz(c, c->x); break;
    case 0x9A: c->s = c->x; break;
    /* Stapel */
    case 0x48: push(c, c->a); break;
    case 0x08: push(c, c->p | FL_B | FL_U); break;
    case 0x68: c->a = pull(c); setnz(c, c->a); break;
    case 0x28: c->p = (uint8_t)((pull(c) & ~FL_B) | FL_U); break;
    /* Logik und Arithmetik */
    case 0x29: case 0x25: case 0x35: case 0x2D: case 0x3D: case 0x39: case 0x21: case 0x31:
        c->a &= V; setnz(c, c->a); XC; break;
    case 0x09: case 0x05: case 0x15: case 0x0D: case 0x1D: case 0x19: case 0x01: case 0x11:
        c->a |= V; setnz(c, c->a); XC; break;
    case 0x49: case 0x45: case 0x55: case 0x4D: case 0x5D: case 0x59: case 0x41: case 0x51:
        c->a ^= V; setnz(c, c->a); XC; break;
    case 0x69: case 0x65: case 0x75: case 0x6D: case 0x7D: case 0x79: case 0x61: case 0x71:
        adc(c, V); XC; break;
    case 0xE9: case 0xEB: case 0xE5: case 0xF5: case 0xED: case 0xFD: case 0xF9: case 0xE1: case 0xF1:
        sbc(c, V); XC; break;
    case 0xC9: case 0xC5: case 0xD5: case 0xCD: case 0xDD: case 0xD9: case 0xC1: case 0xD1:
        cmp(c, c->a, V); XC; break;
    case 0xE0: case 0xE4: case 0xEC: cmp(c, c->x, V); break;
    case 0xC0: case 0xC4: case 0xCC: cmp(c, c->y, V); break;
    case 0x24: case 0x2C: { uint8_t v = V;
        c->p = (uint8_t)((c->p & ~(FL_N | FL_V | FL_Z)) | (v & (FL_N | FL_V)) | ((c->a & v) ? 0 : FL_Z)); } break;
    /* Zähler */
    case 0xE6: case 0xF6: case 0xEE: case 0xFE: { uint8_t v = V; WR(ea, v); v++; WR(ea, v); setnz(c, v); } break;
    case 0xC6: case 0xD6: case 0xCE: case 0xDE: { uint8_t v = V; WR(ea, v); v--; WR(ea, v); setnz(c, v); } break;
    case 0xE8: c->x++; setnz(c, c->x); break;
    case 0xC8: c->y++; setnz(c, c->y); break;
    case 0xCA: c->x--; setnz(c, c->x); break;
    case 0x88: c->y--; setnz(c, c->y); break;
    /* Schieben (Lese-Schreib-Schreib wie die echte NMOS-CPU) */
    case 0x0A: c->a = asl(c, c->a); break;
    case 0x4A: c->a = lsr(c, c->a); break;
    case 0x2A: c->a = rol(c, c->a); break;
    case 0x6A: c->a = ror(c, c->a); break;
    case 0x06: case 0x16: case 0x0E: case 0x1E: { uint8_t v = V; WR(ea, v); WR(ea, asl(c, v)); } break;
    case 0x46: case 0x56: case 0x4E: case 0x5E: { uint8_t v = V; WR(ea, v); WR(ea, lsr(c, v)); } break;
    case 0x26: case 0x36: case 0x2E: case 0x3E: { uint8_t v = V; WR(ea, v); WR(ea, rol(c, v)); } break;
    case 0x66: case 0x76: case 0x6E: case 0x7E: { uint8_t v = V; WR(ea, v); WR(ea, ror(c, v)); } break;
    /* Sprünge */
    case 0x4C: case 0x6C: c->pc = ea; break;
    case 0x20: { uint16_t r = (uint16_t)(c->pc - 1); push(c, (uint8_t)(r >> 8)); push(c, (uint8_t)r); c->pc = ea; } break;
    case 0x60: { uint16_t r = pull(c); r |= (uint16_t)(pull(c) << 8); c->pc = (uint16_t)(r + 1); } break;
    case 0x40: c->p = (uint8_t)((pull(c) & ~FL_B) | FL_U); { uint16_t r = pull(c); r |= (uint16_t)(pull(c) << 8); c->pc = r; } break;
    case 0x00: c->pc++; interrupt(c, 0xFFFE, 1); break;
    case 0x10: BR(!(c->p & FL_N)); break;
    case 0x30: BR(c->p & FL_N); break;
    case 0x50: BR(!(c->p & FL_V)); break;
    case 0x70: BR(c->p & FL_V); break;
    case 0x90: BR(!(c->p & FL_C)); break;
    case 0xB0: BR(c->p & FL_C); break;
    case 0xD0: BR(!(c->p & FL_Z)); break;
    case 0xF0: BR(c->p & FL_Z); break;
    /* Flags */
    case 0x18: c->p &= (uint8_t)~FL_C; break;
    case 0x38: c->p |= FL_C; break;
    case 0x58: c->p &= (uint8_t)~FL_I; break;
    case 0x78: c->p |= FL_I; break;
    case 0xB8: c->p &= (uint8_t)~FL_V; break;
    case 0xD8: c->p &= (uint8_t)~FL_D; break;
    case 0xF8: c->p |= FL_D; break;
    case 0xEA: break;

    /* ---- undokumentierte, stabile Befehle ---- */
    case 0x1A: case 0x3A: case 0x5A: case 0x7A: case 0xDA: case 0xFA: break;           /* NOP */
    case 0x80: case 0x82: case 0x89: case 0xC2: case 0xE2:                              /* NOP # */
    case 0x04: case 0x44: case 0x64: case 0x14: case 0x34: case 0x54: case 0x74: case 0xD4: case 0xF4:
    case 0x0C: (void)V; break;
    case 0x1C: case 0x3C: case 0x5C: case 0x7C: case 0xDC: case 0xFC: (void)V; XC; break;
    case 0xA7: case 0xB7: case 0xAF: case 0xBF: case 0xA3: case 0xB3:                   /* LAX */
        c->a = c->x = V; setnz(c, c->a); XC; break;
    case 0x87: case 0x97: case 0x8F: case 0x83: WR(ea, c->a & c->x); break;            /* SAX */
    case 0xC7: case 0xD7: case 0xCF: case 0xDF: case 0xDB: case 0xC3: case 0xD3:       /* DCP */
        { uint8_t v = V; WR(ea, v); v--; WR(ea, v); cmp(c, c->a, v); } break;
    case 0xE7: case 0xF7: case 0xEF: case 0xFF: case 0xFB: case 0xE3: case 0xF3:       /* ISC */
        { uint8_t v = V; WR(ea, v); v++; WR(ea, v); sbc(c, v); } break;
    case 0x07: case 0x17: case 0x0F: case 0x1F: case 0x1B: case 0x03: case 0x13:       /* SLO */
        { uint8_t v = V; WR(ea, v); v = asl(c, v); WR(ea, v); c->a |= v; setnz(c, c->a); } break;
    case 0x27: case 0x37: case 0x2F: case 0x3F: case 0x3B: case 0x23: case 0x33:       /* RLA */
        { uint8_t v = V; WR(ea, v); v = rol(c, v); WR(ea, v); c->a &= v; setnz(c, c->a); } break;
    case 0x47: case 0x57: case 0x4F: case 0x5F: case 0x5B: case 0x43: case 0x53:       /* SRE */
        { uint8_t v = V; WR(ea, v); v = lsr(c, v); WR(ea, v); c->a ^= v; setnz(c, c->a); } break;
    case 0x67: case 0x77: case 0x6F: case 0x7F: case 0x7B: case 0x63: case 0x73:       /* RRA */
        { uint8_t v = V; WR(ea, v); v = ror(c, v); WR(ea, v); adc(c, v); } break;
    case 0x0B: case 0x2B: c->a &= V; setnz(c, c->a); flag(c, FL_C, c->a & 0x80); break; /* ANC */
    case 0x4B: c->a &= V; c->a = lsr(c, c->a); break;                                  /* ALR */
    case 0x6B: { c->a &= V; c->a = (uint8_t)((c->a >> 1) | ((c->p & FL_C) << 7)); setnz(c, c->a);  /* ARR */
                 flag(c, FL_C, c->a & 0x40); flag(c, FL_V, ((c->a >> 6) ^ (c->a >> 5)) & 1); } break;
    case 0xCB: { unsigned t = (unsigned)(c->a & c->x) - V; flag(c, FL_C, t < 0x100);    /* SBX */
                 c->x = (uint8_t)t; setnz(c, c->x); } break;
    default:
        /* KIL und die instabilen Befehle (ANE, LXA, SHA, SHX, SHY, TAS, LAS) */
        if ((op & 0x0F) == 0x02 && op != 0xA2) { c->jammed = 1; c->pc--; n = 2; }
        break;
    }
    c->cycles += (uint64_t)n;
    return n;
}
