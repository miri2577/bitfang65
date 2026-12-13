/* Bitfang 65 – Register $C000–$C00F zwischen den Kernen (siehe regs.h). Lizenz: MIT. */
#include "regs.h"
#include <string.h>

#ifdef PICO_BUILD
#include "pico.h"
#define FAST __not_in_flash_func
#else
#define FAST(f) f
#endif

#define FENCE() __atomic_thread_fence(__ATOMIC_SEQ_CST)

enum { R_KBD, R_KSTAT, R_CHROUT, R_STATUS, R_P0, R_CMD = 12, R_DATA, R_CURX, R_CURY };

void bf_regs_init(bf_regs *r, const bf_pico *s) {
    memset(r, 0, sizeof *r);
    r->data_fresh = 1;
    r->cx = s->cx; r->cy = s->cy; r->wrap = s->wrap;
}

/* ---------------------------------------------------------------- Kern 1 */

/* Cursor so nachführen, wie bf_pico_putc ihn bewegt (emu/chipset/pico.c) */
static void FAST(track)(bf_regs *r, uint8_t ch) {
    if (ch < 32 || (ch >= 128 && ch < 160)) {
        if (ch == 8 && r->wrap) { r->wrap = 0; return; }
        r->wrap = 0;
    }
    switch (ch) {
    case 8: case 157:
        if (r->cx > 0) r->cx--;
        else if (r->cy > 0) { r->cy--; r->cx = BF_COLS - 1; }
        break;
    case 10: case 17: if (r->cy < BF_ROWS - 1) r->cy++; break;
    case 12: case 19: r->cx = r->cy = 0; break;
    case 13: r->cx = 0; if (r->cy < BF_ROWS - 1) r->cy++; break;
    case 145: if (r->cy > 0) r->cy--; break;
    case 29: if (++r->cx >= BF_COLS) { r->cx = 0; if (r->cy < BF_ROWS - 1) r->cy++; } break;
    case 18: case 146: break;
    default:
        if (ch >= 32) {
            if (r->wrap) { r->wrap = 0; r->cx = 0; if (r->cy < BF_ROWS - 1) r->cy++; }
            if (r->cx == BF_COLS - 1) r->wrap = 1;
            else r->cx++;
        }
        break;
    }
}

/* Ergebnis eines fertigen Befehls übernehmen */
static inline void sync(bf_regs *r) {
    if (r->cmd_pending && !r->busy) {
        FENCE();
        r->cmd_pending = 0;
        for (int i = 0; i < 8; i++) r->p[i] = r->res_p[i];   /* kein memcpy: liegt im Flash */
        r->cx = r->pub_cx; r->cy = r->pub_cy; r->wrap = r->pub_wrap;
        if (r->new_data) { r->new_data = 0; r->dout_pos = 0; }
    }
}

static void FAST(event)(bf_regs *r, uint8_t reg, uint8_t v) {
    uint8_t h = r->ehead;
    while ((uint8_t)(h + 1) == r->etail) { /* voll: warten, Kern 0 holt ab (Takt steht so lange) */ }
    r->evq[h] = (uint16_t)(reg << 8 | v);
    FENCE();
    r->ehead = (uint8_t)(h + 1);
}

uint8_t FAST(bf_regs_read)(bf_regs *r, uint8_t reg) {
    sync(r);
    switch (reg & 15) {
    case R_KBD: {
        uint8_t k = 0;
        bf_regs_lock();
        if (r->ktail != r->khead) { k = r->kring[r->ktail]; r->ktail = (uint8_t)((r->ktail + 1) % BF_KRING); }
        bf_regs_unlock();
        return k;
    }
    case R_KSTAT: {
        uint8_t v = (uint8_t)((r->kmod & 0x3F) | (r->stop ? 0x40 : 0) | (r->khead != r->ktail ? 0x80 : 0));
        r->stop = 0;
        return v;
    }
    case R_STATUS: {
        if (r->cmd_pending) return 0x80;
        uint8_t v = r->err;
        if ((uint8_t)(r->ehead - r->etail) > BF_EVQ - 16) v |= 0x80;   /* CHROUT-Puffer fast voll */
        if (r->dout_pos < r->dout_len) v |= 0x40;
        return v;
    }
    case R_CMD: return r->cmd;
    case R_DATA:
        if (!r->cmd_pending && r->dout_pos < r->dout_len) return r->dout[r->dout_pos++];
        return 0;
    case R_CURX: return r->cx;
    case R_CURY: return r->cy;
    case R_CHROUT: return 0xFF;
    default: return r->p[(reg & 15) - R_P0];
    }
}

void FAST(bf_regs_write)(bf_regs *r, uint8_t reg, uint8_t v) {
    sync(r);
    reg &= 15;
    switch (reg) {
    case R_KBD: case R_KSTAT: case R_STATUS: break;
    case R_CHROUT: track(r, v); event(r, reg, v); break;
    case R_CURX: r->cx = v < BF_COLS ? v : BF_COLS - 1; r->wrap = 0; event(r, reg, v); break;
    case R_CURY: r->cy = v < BF_ROWS ? v : BF_ROWS - 1; r->wrap = 0; event(r, reg, v); break;
    case R_CMD:
        r->cmd = v;
        r->busy = 1;
        r->cmd_pending = 1;
        r->data_fresh = 1;
        event(r, reg, v);
        break;
    case R_DATA:
        if (r->data_fresh) { r->din_len = 0; r->data_fresh = 0; }
        if (r->din_len < sizeof r->din) r->din[r->din_len++] = v;
        break;
    default: r->p[reg - R_P0] = v; break;
    }
}

/* ---------------------------------------------------------------- Kern 0 */

static void finish(bf_regs *r, bf_pico *s) {
    memcpy(r->res_p, s->p, 8);
    if (s->dout_len > 0) {
        int n = s->dout_len < (int)sizeof r->dout ? s->dout_len : (int)sizeof r->dout;
        memcpy(r->dout, s->dout, (size_t)n);
        r->dout_len = (uint16_t)n;
        r->new_data = 1;
    }
    r->err = s->status & 1;
    r->pub_cx = s->cx; r->pub_cy = s->cy; r->pub_wrap = s->wrap;
    r->input_active = 0;
    FENCE();
    r->busy = 0;
}

static void command(bf_regs *r, bf_pico *s, uint8_t cmd) {
    /* Kern 0 liest P und DATA erst jetzt: Die CPU wartet auf STATUS und schreibt nichts nach */
    FENCE();
    memcpy(s->p, r->p, 8);
    memcpy(s->din, r->din, r->din_len);
    s->din_len = r->din_len;
    s->data_fresh = 0;
    s->dout_len = s->dout_pos = 0;
    if (cmd == 0x09) {                 /* INPUT: schon getippte Tasten gehören dem Editor */
        bf_regs_lock();
        while (r->ktail != r->khead) {
            uint8_t n = (uint8_t)((s->khead + 1) % sizeof s->kbuf);
            if (n == s->ktail) break;
            s->kbuf[s->khead] = r->kring[r->ktail];
            s->khead = n;
            r->ktail = (uint8_t)((r->ktail + 1) % BF_KRING);
        }
        bf_regs_unlock();
    }
    bf_pico_write(s, R_CMD, cmd);
    if (cmd == 0x09 && s->editing) { r->input_active = 1; return; }
    finish(r, s);
}

int bf_regs_service(bf_regs *r, bf_pico *s) {
    int n = 0;
    while (r->etail != r->ehead && !r->input_active) {
        FENCE();
        uint16_t e = r->evq[r->etail];
        FENCE();
        r->etail = (uint8_t)(r->etail + 1);
        uint8_t reg = (uint8_t)(e >> 8), v = (uint8_t)e;
        if (reg == R_CHROUT) bf_pico_putc(s, v);
        else if (reg == R_CMD) command(r, s, v);
        else bf_pico_write(s, reg, v);
        n++;
    }
    return n;
}

void bf_regs_key(bf_regs *r, bf_pico *s, uint8_t code) {
    if (r->input_active) {
        bf_pico_key(s, code);
        if (!s->editing) finish(r, s);
        return;
    }
    bf_regs_lock();
    uint8_t n = (uint8_t)((r->khead + 1) % BF_KRING);
    if (n != r->ktail) { r->kring[r->khead] = code; FENCE(); r->khead = n; }
    bf_regs_unlock();
}

void bf_regs_stop(bf_regs *r) { r->stop = 1; }
