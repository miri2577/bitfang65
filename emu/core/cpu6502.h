/* Bitfang 65 – NMOS-6502-Kern (dokumentierte Befehle, Dezimalmodus, Zyklen). */
#ifndef CPU6502_H
#define CPU6502_H
#include <stdint.h>

typedef uint8_t (*cpu_read_fn)(void *ctx, uint16_t addr);
typedef void (*cpu_write_fn)(void *ctx, uint16_t addr, uint8_t val);

typedef struct {
    uint16_t pc;
    uint8_t a, x, y, s, p;
    uint64_t cycles;
    int irq_line;      /* Pegel: 1 = IRQ angefordert */
    int nmi_pending;   /* Flanke */
    int jammed;        /* ungültiger Befehl (KIL) */
    void *ctx;
    cpu_read_fn read;
    cpu_write_fn write;
} cpu6502;

enum { FL_C = 1, FL_Z = 2, FL_I = 4, FL_D = 8, FL_B = 16, FL_U = 32, FL_V = 64, FL_N = 128 };

void cpu_reset(cpu6502 *c);
int cpu_step(cpu6502 *c);   /* führt einen Befehl aus, liefert Zyklen */
void cpu_nmi(cpu6502 *c);

#endif
