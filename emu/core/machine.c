/* Bitfang 65 – Maschine im eigenen Modus. Lizenz: MIT. */
#include "machine.h"
#include <string.h>

void bf_machine_init(bf_machine *m, const bf_host *host) {
    memset(m, 0, sizeof *m);
    memset(m->flash, 0xFF, sizeof m->flash);
    bf_pico_init(&m->pico, host);
    m->cpu.ctx = m;
    m->cpu.read = bf_machine_read;
    m->cpu.write = bf_machine_write;
}

void bf_machine_reset(bf_machine *m) {
    m->fwin = m->fwe = 0;
    m->obank = 0;
    m->fpage = 0;
    m->fl_step = 0;
    m->fl_id = 0;
    cpu_reset(&m->cpu);
}

/* ---------------------------------------------------------------- Flash SST39SF040 */
static uint8_t flash_read(bf_machine *m, uint32_t off) {
    if (m->fl_id) return (off & 1) ? 0xB7 : 0xBF; /* Hersteller SST, Typ 39SF040 */
    return m->flash[off & (BF_FLASH_SIZE - 1)];
}

static void flash_write(bf_machine *m, uint32_t off, uint8_t v) {
    uint32_t a = off & 0x7FFF;
    off &= BF_FLASH_SIZE - 1;
    if (m->fl_step == 0 && v == 0xF0) { m->fl_id = 0; return; }
    switch (m->fl_step) {
    case 0: case 3: m->fl_step = (a == 0x5555 && v == 0xAA) ? m->fl_step + 1 : 0; break;
    case 1: case 4: m->fl_step = (a == 0x2AAA && v == 0x55) ? m->fl_step + 1 : 0; break;
    case 2:
        m->fl_step = 0;
        if (a != 0x5555) break;
        if (v == 0xA0) m->fl_step = 6;                 /* Byte programmieren */
        else if (v == 0x80) m->fl_step = 3;            /* Löschen, zweite Hälfte folgt */
        else if (v == 0x90) m->fl_id = 1;              /* Software-ID */
        else if (v == 0xF0) m->fl_id = 0;
        break;
    case 5:
        m->fl_step = 0;
        if (v == 0x30) { memset(m->flash + (off & ~0xFFFu), 0xFF, 4096); m->flash_dirty = 1; }
        else if (v == 0x10 && a == 0x5555) { memset(m->flash, 0xFF, BF_FLASH_SIZE); m->flash_dirty = 1; }
        break;
    case 6:
        m->fl_step = 0;
        m->flash[off] &= v;                            /* nur 1 → 0 möglich */
        m->flash_dirty = 1;
        break;
    }
}

/* ---------------------------------------------------------------- Bus */
uint8_t bf_machine_read(void *ctx, uint16_t a) {
    bf_machine *m = ctx;
    if (a < 0x8000) return m->ram[a];
    if (a < 0xC000) {
        if (m->fwin) return flash_read(m, (uint32_t)m->fpage * 0x4000 + (a & 0x3FFF));
        return m->ram[(uint32_t)(4 + m->obank) * 0x10000 + a];
    }
    if (a >= 0xD000) return flash_read(m, a);          /* Abbild 0 = CPU-Adresse */
    if (a < 0xC010) return bf_pico_read(&m->pico, (uint8_t)a);
    /* VIA, ACIA, CIA, SID, Erweiterungen: noch nicht nachgebildet */
    return 0xFF;
}

void bf_machine_write(void *ctx, uint16_t a, uint8_t v) {
    bf_machine *m = ctx;
    if (a < 0x8000) { m->ram[a] = v; return; }
    if (a < 0xC000) {
        if (m->fwin) { if (m->fwe) flash_write(m, (uint32_t)m->fpage * 0x4000 + (a & 0x3FFF), v); }
        else m->ram[(uint32_t)(4 + m->obank) * 0x10000 + a] = v;
        return;
    }
    if (a >= 0xD000) { m->ram[a] = v; return; }        /* Schreiben unter das ROM */
    if (a < 0xC010) { bf_pico_write(&m->pico, (uint8_t)a, v); return; }
    if (a >= 0xC0D0 && a <= 0xC0D7) { m->fwin = v & 1; m->obank = (v >> 1) & 3; return; }
    if (a >= 0xC0D8 && a <= 0xC0DF) { m->fwe = v & 1; return; }
    if (a >= 0xC0E0 && a <= 0xC0FF) { m->fpage = a & 31; return; }
}

void bf_machine_run(bf_machine *m, uint64_t cycles) {
    uint64_t end = m->cpu.cycles + cycles;
    while (m->cpu.cycles < end && !m->cpu.jammed) cpu_step(&m->cpu);
}
