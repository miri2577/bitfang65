/* Bitfang 65 – Test der Registerlogik (firmware/src/regs.c) mit dem echten ROM.
 *
 * Zwei Maschinen laufen mit denselben Tasten:
 *   A  direkt über bf_pico (wie der Emulator)
 *   B  über bf_regs wie auf dem Pico: Kern 1 beantwortet die Zugriffe, Kern 0 arbeitet die
 *      Ereignisse in zufälligen Abständen ab (1 bis 400 CPU-Takte, gelegentlich 5000).
 * Am Ende jedes Abschnitts müssen Bildschirm, Farben, Grafik und Cursor gleich sein.
 *
 *   cc -O2 -I../emu/chipset -I../emu/core -Isrc test/regs_test.c src/regs.c \
 *      ../emu/core/cpu6502.c ../emu/core/machine.c ../emu/chipset/pico.c ../emu/chipset/font.c
 *   ./a.out ../basic/build/bitfang65.rom
 * Lizenz: MIT. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "machine.h"
#include "regs.h"

void bf_regs_lock(void) {}
void bf_regs_unlock(void) {}

/* ---------------------------------------------------------------- SD-Karte im Speicher */
typedef struct { char name[32]; uint8_t data[65536]; int len; } mfile;
typedef struct { mfile f[8]; int nf; int ch_file[4], ch_pos[4], ch_mode[4]; } mfs;
static mfs FS[2];

static mfile *find(mfs *fs, const char *n) {
    for (int i = 0; i < fs->nf; i++) if (!strcmp(fs->f[i].name, n)) return &fs->f[i];
    return NULL;
}
static int h_open(void *u, int ch, const char *name, int how) {
    mfs *fs = u;
    if (fs->ch_file[ch] >= 0) return 4;
    mfile *f = find(fs, name);
    if (how == 0 && !f) return 1;
    if (!f) { if (fs->nf >= 8) return 3; f = &fs->f[fs->nf++]; snprintf(f->name, sizeof f->name, "%s", name); f->len = 0; }
    if (how == 1) f->len = 0;
    fs->ch_file[ch] = (int)(f - fs->f);
    fs->ch_pos[ch] = how == 2 ? f->len : 0;
    fs->ch_mode[ch] = how;
    return 0;
}
static void h_close(void *u, int ch) { ((mfs *)u)->ch_file[ch] = -1; }
static int h_read(void *u, int ch, uint8_t *b, int n) {
    mfs *fs = u;
    if (fs->ch_file[ch] < 0) return 0;
    mfile *f = &fs->f[fs->ch_file[ch]];
    int k = f->len - fs->ch_pos[ch]; if (k > n) k = n; if (k < 0) k = 0;
    memcpy(b, f->data + fs->ch_pos[ch], (size_t)k);
    fs->ch_pos[ch] += k;
    return k;
}
static int h_write(void *u, int ch, const uint8_t *b, int n) {
    mfs *fs = u;
    if (fs->ch_file[ch] < 0) return 1;
    mfile *f = &fs->f[fs->ch_file[ch]];
    if (fs->ch_pos[ch] + n > (int)sizeof f->data) return 3;
    memcpy(f->data + fs->ch_pos[ch], b, (size_t)n);
    fs->ch_pos[ch] += n;
    if (fs->ch_pos[ch] > f->len) f->len = fs->ch_pos[ch];
    return 0;
}
static int h_dir(void *u, const char *pat, char *out, int max) {
    mfs *fs = u; int n = 0; (void)pat;
    for (int i = 0; i < fs->nf && n < max - 32; i++)
        n += snprintf(out + n, (size_t)(max - n), "%-16.16s %6d\r", fs->f[i].name, fs->f[i].len);
    return n;
}
static int h_del(void *u, const char *name) {
    mfs *fs = u; mfile *f = find(fs, name);
    if (!f) return 1;
    *f = fs->f[--fs->nf];
    return 0;
}
static void h_time(void *u, uint8_t o[6]) { (void)u; uint8_t t[6] = {12, 34, 56, 13, 12, 26}; memcpy(o, t, 6); }
static uint32_t h_random(void *u) { (void)u; return 0x12345678; }

/* ---------------------------------------------------------------- Maschinen */
static bf_machine MA, MB;
static bf_regs R;
static unsigned rng = 1;
static unsigned rnd(void) { rng = rng * 1103515245u + 12345u; return (rng >> 16) & 0x7FFF; }

static uint8_t b_read(void *ctx, uint16_t a) {
    if (a >= 0xC000 && a < 0xC010) return bf_regs_read(&R, (uint8_t)a);
    return bf_machine_read(ctx, a);
}
static void b_write(void *ctx, uint16_t a, uint8_t v) {
    if (a >= 0xC000 && a < 0xC010) { bf_regs_write(&R, (uint8_t)a, v); return; }
    bf_machine_write(ctx, a, v);
}

static long next_service;
static void run_both(long cycles) {
    uint64_t ea = MA.cpu.cycles + (uint64_t)cycles, eb = MB.cpu.cycles + (uint64_t)cycles;
    while (MA.cpu.cycles < ea) cpu_step(&MA.cpu);
    while (MB.cpu.cycles < eb) {
        cpu_step(&MB.cpu);
        if ((long)MB.cpu.cycles >= next_service) {
            bf_regs_service(&R, &MB.pico);
            next_service = (long)MB.cpu.cycles + (rnd() % 50 == 0 ? 5000 : 1 + (long)(rnd() % 400));
        }
    }
    while (bf_regs_service(&R, &MB.pico)) {}
}

static void key(uint8_t k) {
    bf_pico_key(&MA.pico, k);
    bf_regs_key(&R, &MB.pico, k);
    run_both(25000);
}

static void type(const char *t) { while (*t) key((uint8_t)(*t == '\n' ? 13 : *t)), t++; }

static int fails;
static void dump(const bf_pico *s) {
    for (int y = 0; y < BF_ROWS; y++) {
        char line[BF_COLS + 1];
        for (int x = 0; x < BF_COLS; x++) { uint8_t c = s->chr[y][x]; line[x] = (c >= 32 && c < 127) ? (char)c : '.'; }
        line[BF_COLS] = 0;
        printf("  |%s|\n", line);
    }
}
static void check(const char *what) {
    run_both(200000);
    const bf_pico *a = &MA.pico, *b = &MB.pico;
    int ok = !memcmp(a->chr, b->chr, sizeof a->chr) && !memcmp(a->col, b->col, sizeof a->col) &&
             !memcmp(a->gfx, b->gfx, sizeof a->gfx) && a->cx == b->cx && a->cy == b->cy &&
             a->mode == b->mode && a->fg == b->fg && a->bg == b->bg;
    /* der Schattencursor auf Kern 1 muss mit dem echten übereinstimmen, sobald alles abgearbeitet ist */
    int sh = R.cmd_pending || (R.cx == b->cx && R.cy == b->cy && R.wrap == b->wrap);
    printf("%-34s %s%s\n", what, ok ? "gleich" : "VERSCHIEDEN", sh ? "" : "  (Schattencursor falsch)");
    if (!ok || !sh) {
        fails++;
        printf(" A (Cursor %d,%d):\n", a->cx, a->cy); dump(a);
        printf(" B (Cursor %d,%d, Schatten %d,%d):\n", b->cx, b->cy, R.cx, R.cy); dump(b);
    }
}

/* Schattencursor gegen bf_pico_putc: zufällige Zeichen, Steuerzeichen und Cursor-Setzen */
static int shadow_test(void) {
    static bf_pico s;
    static bf_regs r;
    bf_pico_init(&s, NULL);
    bf_regs_init(&r, &s);
    static const uint8_t ctl[] = {8, 10, 12, 13, 17, 145, 29, 157, 19, 18, 146, 128, 150, 159, 0, 7, 27};
    for (long i = 0; i < 2000000; i++) {
        unsigned x = rnd() % 100;
        if (x < 3) bf_regs_write(&r, 14, (uint8_t)(rnd() % 50));        /* CURX, auch > 39 */
        else if (x < 5) bf_regs_write(&r, 15, (uint8_t)(rnd() % 30));   /* CURY */
        else if (x < 30) bf_regs_write(&r, 2, ctl[rnd() % sizeof ctl]);
        else bf_regs_write(&r, 2, (uint8_t)(32 + rnd() % 224));
        bf_regs_service(&r, &s);
        if (r.cx != s.cx || r.cy != s.cy || r.wrap != s.wrap) {
            printf("Schattencursor weicht nach %ld Zeichen ab: %d,%d,%d statt %d,%d,%d\n",
                   i, r.cx, r.cy, r.wrap, s.cx, s.cy, s.wrap);
            return 1;
        }
    }
    printf("%-34s gleich\n", "Schattencursor (2 Mio. Zeichen)");
    return 0;
}

int main(int argc, char **argv) {
    fails += shadow_test();
    const char *rom = argc > 1 ? argv[1] : "../basic/build/bitfang65.rom";
    FILE *f = fopen(rom, "rb");
    if (!f) { fprintf(stderr, "ROM %s fehlt (basic/build.sh)\n", rom); return 2; }
    static uint8_t img[0x3000];
    size_t n = fread(img, 1, sizeof img, f);
    fclose(f);
    bf_host h = {h_open, h_close, h_read, h_write, h_dir, h_del, h_time, h_random, 0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 2; i++) for (int c = 0; c < 4; c++) FS[i].ch_file[c] = -1;
    h.user = &FS[0]; bf_machine_init(&MA, &h);
    h.user = &FS[1]; bf_machine_init(&MB, &h);
    memcpy(MA.flash + 0x10000 - n, img, n);
    memcpy(MB.flash + 0x10000 - n, img, n);
    MB.cpu.read = b_read; MB.cpu.write = b_write;
    bf_regs_init(&R, &MB.pico);
    bf_machine_reset(&MA); bf_machine_reset(&MB);

    run_both(1500000);
    check("Start");
    type("PRINT 2+2\n");                                   check("PRINT 2+2");
    type("FOR I=1 TO 30:PRINT I,I*I:NEXT\n");             check("Ausgabe mit Rollen");
    type("PRINT \"");
    for (int i = 0; i < 70; i++) key((uint8_t)('A' + i % 26));
    type("\"\n");                                          check("lange Zeile (Umbruch)");
    type("10 PRINT \"HALLO\"\n20 GOTO 10\nLIST\n");      check("Programm eingeben, LIST");
    key(145); key(145); key(145); key(29); key(29); key(29); type("X\n");
                                                           check("Bildschirmeditor");
    key(147); type("LOCATE 10,5:PRINT \"MITTE\";\n");     check("CLS-Taste, LOCATE");
    type("PRINT CHR$(12);\"OBEN\"\n");                    check("CHR$(12)");
    type("FOR I=1 TO 45:PRINT \"X\";:NEXT\n");            check("Umbruch am Zeilenende");
    type("PRINT CHR$(18);\"INVERS\";CHR$(146);\"NORMAL\"\n"); check("Invers");
    type("COLOR 1,0,2\n");                                 check("COLOR");
    type("INPUT \"NAME\";A$\n");
    type("BITFANG\n");
    type("PRINT A$\n");                                    check("INPUT");
    type("NEW\n10 PRINT \"GESPEICHERT\"\nSAVE \"T1\"\nNEW\nLOAD \"T1\"\nLIST\n");
                                                           check("SAVE/LOAD");
    type("DIR\n");                                         check("DIR");
    type("LOAD \"FEHLT\"\n");                             check("Datei fehlt");
    type("MODE 1\n");                                      check("MODE 1");
    type("LINE 0,0,319,199:CIRCLE 160,100,50,2:BOX 10,10,60,40,5,1\n");
                                                           check("Grafik");
    type("PLOT 5,5,7:PRINT POINT(5,5)\n");                check("PLOT/POINT");
    type("FOR I=1 TO 30:PRINT I:NEXT\n");                 check("Text in Grafik, Rollen");
    type("MODE 0\n");                                      check("MODE 0");
    type("MON\n");                                         check("Monitor");
    type("D F000\n");                                      check("Monitor D");
    type("M 0300\n");                                      check("Monitor M");
    type("X\n");                                           check("Monitor verlassen");
    printf(fails ? "\n%d FEHLER\n" : "\nalles gleich\n", fails);
    return fails != 0;
}
