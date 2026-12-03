/* Prüft den CPU-Kern mit Klaus Dormanns 6502_functional_test.bin
 * (github.com/Klaus2m5/6502_65C02_functional_tests, GPL – deshalb nicht im Repo).
 * Aufruf: cputest 6502_functional_test.bin   → Ausgang 0 bei Erfolg ($3469 erreicht). */
#include <stdio.h>
#include <stdlib.h>
#include "../core/cpu6502.h"

static uint8_t mem[65536];
static uint8_t rd(void *c, uint16_t a) { (void)c; return mem[a]; }
static void wr(void *c, uint16_t a, uint8_t v) { (void)c; mem[a] = v; }

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "Aufruf: cputest 6502_functional_test.bin\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f || fread(mem, 1, sizeof mem, f) != sizeof mem) { fprintf(stderr, "Datei fehlt\n"); return 2; }
    fclose(f);
    cpu6502 c = {0};
    c.read = rd; c.write = wr;
    c.pc = 0x0400; c.s = 0xFF; c.p = FL_U | FL_I;
    uint16_t last = 0xFFFF;
    for (;;) {
        uint16_t pc = c.pc;
        cpu_step(&c);
        if (c.pc == pc) {
            if (pc == 0x3469) { printf("Erfolg: alle Tests bestanden, %llu Zyklen\n", (unsigned long long)c.cycles); return 0; }
            printf("FEHLER: Falle bei $%04X (vorher $%04X)  A=%02X X=%02X Y=%02X P=%02X S=%02X  Test-Nr. $%02X\n",
                   pc, last, c.a, c.x, c.y, c.p, c.s, mem[0x0200]);
            return 1;
        }
        if (c.jammed) { printf("FEHLER: KIL bei $%04X\n", pc); return 1; }
        last = pc;
    }
}
