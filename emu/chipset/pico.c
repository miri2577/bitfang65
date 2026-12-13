/* Bitfang 65 – Chipsatz des eigenen Modus (siehe pico.h). Lizenz: MIT. */
#include "bfpico.h"
#include "font.h"
#include <string.h>

/* C64-Farben (Messwerte nach Pepto) */
const uint32_t bf_palette[16] = {
    0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879, 0xB8C76F,
    0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284, 0x6C5EB5, 0x959595,
};

enum { R_KBD, R_KSTAT, R_CHROUT, R_STATUS, R_P0, R_CMD = 12, R_DATA, R_CURX, R_CURY };

static void cls(bf_pico *s) {
    memset(s->chr, ' ', sizeof s->chr);
    memset(s->col, s->fg, sizeof s->col);
    memset(s->gfx, s->bg, sizeof s->gfx);
    memset(s->link, 0, sizeof s->link);
    s->cx = s->cy = 0;
    s->wrap = 0;
}

void bf_pico_init(bf_pico *s, const bf_host *host) {
    memset(s, 0, sizeof *s);
    if (host) s->host = *host;
    s->fg = 14; s->bg = 6; s->border = 14;
    s->data_fresh = 1;
    cls(s);
}

/* ---------------------------------------------------------------- Text */
static void scroll(bf_pico *s) {
    memmove(s->chr[0], s->chr[1], (BF_ROWS - 1) * BF_COLS);
    memmove(s->col[0], s->col[1], (BF_ROWS - 1) * BF_COLS);
    memset(s->chr[BF_ROWS - 1], ' ', BF_COLS);
    memset(s->col[BF_ROWS - 1], s->fg, BF_COLS);
    memmove(s->link, s->link + 1, BF_ROWS - 1);
    s->link[BF_ROWS - 1] = 0;
    if (s->editing && s->ed_row > 0) s->ed_row--;
    if (s->mode == 1) {
        memmove(s->gfx[0], s->gfx[8], (BF_GFX_H - 8) * BF_GFX_W);
        memset(s->gfx[BF_GFX_H - 8], s->bg, 8 * BF_GFX_W);
    }
}

static void newline(bf_pico *s) {
    if (++s->cy >= BF_ROWS) { s->cy = BF_ROWS - 1; scroll(s); }
}

static void gfx_char(bf_pico *s, int cx, int cy, uint8_t ch, uint8_t c) {
    for (int y = 0; y < 8; y++) {
        uint8_t row = bf_font[ch][y];
        for (int x = 0; x < 8; x++) {
            int on = (row >> x) & 1;
            if (c & 0x80) on = !on;
            s->gfx[cy * 8 + y][cx * 8 + x] = on ? (c & 15) : s->bg;
        }
    }
}

static void put(bf_pico *s, uint8_t ch) {
    uint8_t c = (uint8_t)(s->fg | (s->inverse ? 0x80 : 0));
    if (s->wrap) { s->wrap = 0; s->cx = 0; newline(s); s->link[s->cy] = 1; }
    s->chr[s->cy][s->cx] = ch;
    s->col[s->cy][s->cx] = c;
    if (s->mode == 1) gfx_char(s, s->cx, s->cy, ch, c);
    if (s->cx == BF_COLS - 1) s->wrap = 1;   /* wie ein Terminal: erst das nächste Zeichen bricht um */
    else s->cx++;
}

void bf_pico_putc(bf_pico *s, uint8_t ch) {
    if (ch < 32 || (ch >= 128 && ch < 160)) {
        if (ch == 8 && s->wrap) {               /* Rückschritt löscht das Zeichen in der letzten Spalte */
            s->wrap = 0;
            s->chr[s->cy][s->cx] = ' ';
            if (s->mode == 1) gfx_char(s, s->cx, s->cy, ' ', s->fg);
            return;
        }
        s->wrap = 0;
    }
    switch (ch) {
    case 8:
        if (s->cx > 0) s->cx--;
        else if (s->cy > 0) { s->cy--; s->cx = BF_COLS - 1; }
        s->chr[s->cy][s->cx] = ' ';
        if (s->mode == 1) gfx_char(s, s->cx, s->cy, ' ', s->fg);
        break;
    case 10: newline(s); break;
    case 12: cls(s); break;
    case 13: s->cx = 0; newline(s); s->link[s->cy] = 0; break;
    case 17: newline(s); break;
    case 145: if (s->cy > 0) s->cy--; break;
    case 29: if (++s->cx >= BF_COLS) { s->cx = 0; newline(s); } break;
    case 157: if (s->cx > 0) s->cx--; else if (s->cy > 0) { s->cy--; s->cx = BF_COLS - 1; } break;
    case 19: s->cx = s->cy = 0; break;
    case 18: s->inverse = 1; break;
    case 146: s->inverse = 0; break;
    default:
        if (ch >= 32) put(s, ch);
        break;
    }
}

/* ---------------------------------------------------------------- Bildschirmeditor
 * Wie beim C64: Cursor frei bewegen, überschreiben, RETURN übernimmt die logische Zeile unter
 * dem Cursor (verkettete Bildschirmzeilen). Liegt der Cursor noch in der Zeile, in der die
 * Eingabe begann, zählt erst ab der Startspalte – so bleibt ein "? " von INPUT draußen. */
static void lline(const bf_pico *s, int row, int *first, int *last) {
    int a = row, b = row;
    while (a > 0 && s->link[a]) a--;
    while (b + 1 < BF_ROWS && s->link[b + 1]) b++;
    *first = a; *last = b;
}

static void set_cell(bf_pico *s, int r, int c, uint8_t ch) {
    s->chr[r][c] = ch;
    s->col[r][c] = s->fg;
    if (s->mode == 1) gfx_char(s, c, r, ch, s->fg);
}

static void ed_delete(bf_pico *s) {          /* Rückschritt: links löschen, Rest nachziehen */
    int a, b;
    lline(s, s->cy, &a, &b);
    int pos = (s->cy - a) * BF_COLS + s->cx;
    if (pos == 0) return;
    int len = (b - a + 1) * BF_COLS;
    for (int p = pos - 1; p < len - 1; p++)
        set_cell(s, a + p / BF_COLS, p % BF_COLS, s->chr[a + (p + 1) / BF_COLS][(p + 1) % BF_COLS]);
    set_cell(s, b, BF_COLS - 1, ' ');
    pos--;
    s->cy = (uint8_t)(a + pos / BF_COLS);
    s->cx = (uint8_t)(pos % BF_COLS);
}

static void ed_insert(bf_pico *s) {          /* Einfg: Leerzeichen einfügen, Zeilenende fällt weg */
    int a, b;
    lline(s, s->cy, &a, &b);
    int pos = (s->cy - a) * BF_COLS + s->cx;
    int len = (b - a + 1) * BF_COLS;
    for (int p = len - 1; p > pos; p--)
        set_cell(s, a + p / BF_COLS, p % BF_COLS, s->chr[a + (p - 1) / BF_COLS][(p - 1) % BF_COLS]);
    set_cell(s, s->cy, s->cx, ' ');
}

static void ed_return(bf_pico *s) {
    int a, b;
    lline(s, s->cy, &a, &b);
    int from = 0;
    if (s->ed_row >= a && s->ed_row <= b) from = (s->ed_row - a) * BF_COLS + s->ed_col;
    int len = (b - a + 1) * BF_COLS;
    while (len > from && s->chr[a + (len - 1) / BF_COLS][(len - 1) % BF_COLS] == ' ') len--;
    s->dout_len = s->dout_pos = 0;
    for (int p = from; p < len && s->dout_len < 239; p++)
        s->dout[s->dout_len++] = s->chr[a + p / BF_COLS][p % BF_COLS];
    s->p[0] = (uint8_t)s->dout_len;
    s->dout[s->dout_len++] = 0;
    s->cy = (uint8_t)b; s->cx = 0; s->wrap = 0;
    newline(s);
    s->link[s->cy] = 0;
    s->editing = 0;
    s->status = 0x40;                        /* fertig, Zeile liegt in DATA */
}

/* eine Taste im Editor verarbeiten */
static void ed_key(bf_pico *s, uint8_t k) {
    switch (k) {
    case 13: ed_return(s); break;
    case 8: s->wrap = 0; ed_delete(s); break;
    case 148: s->wrap = 0; ed_insert(s); break;
    case 12: case 19: case 17: case 145: case 29: case 157: bf_pico_putc(s, k); break;
    case 147: bf_pico_putc(s, 12); break;    /* Umschalt+Pos1 = Bildschirm löschen */
    default:
        if ((k >= 32 && k < 128) || k >= 160) put(s, k);
        break;
    }
}

static void ed_start(bf_pico *s, int whole) {
    if (s->wrap) { s->wrap = 0; s->cx = 0; newline(s); s->link[s->cy] = 1; }
    s->editing = 1;
    s->ed_row = s->cy;
    s->ed_col = whole ? 0 : s->cx;          /* whole: ganze Zeile samt Vorgabe liefern */
    s->status = 0x80;                        /* läuft, bis RETURN */
    while (s->editing && s->khead != s->ktail) {   /* schon getippte Tasten */
        uint8_t k = s->kbuf[s->ktail];
        s->ktail = (uint8_t)((s->ktail + 1) % sizeof s->kbuf);
        ed_key(s, k);
    }
}

/* ---------------------------------------------------------------- Grafik */
static void pset(bf_pico *s, int x, int y, uint8_t c) {
    if (x >= 0 && y >= 0 && x < BF_GFX_W && y < BF_GFX_H) s->gfx[y][x] = (uint8_t)(c & 15);
}

static void line(bf_pico *s, int x0, int y0, int x1, int y1, uint8_t c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pset(s, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void circle(bf_pico *s, int cx, int cy, int r, uint8_t c) {
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        pset(s, cx + x, cy + y, c); pset(s, cx + y, cy + x, c);
        pset(s, cx - y, cy + x, c); pset(s, cx - x, cy + y, c);
        pset(s, cx - x, cy - y, c); pset(s, cx - y, cy - x, c);
        pset(s, cx + y, cy - x, c); pset(s, cx + x, cy - y, c);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

/* ---------------------------------------------------------------- Befehle */
static void out_reset(bf_pico *s) { s->dout_len = s->dout_pos = 0; }

static const char *din_str(bf_pico *s) {
    if (s->din_len >= (int)sizeof s->din) s->din_len = sizeof s->din - 1;
    s->din[s->din_len] = 0;
    return (const char *)s->din;
}

/* Farbe 255 = aktuelle Vordergrundfarbe */
static uint8_t pcol(const bf_pico *s, uint8_t c) { return c == 255 ? s->fg : c; }

static void command(bf_pico *s, uint8_t cmd) {
    bf_host *h = &s->host;
    uint8_t *p = s->p;
    int x1 = p[0] | (p[1] << 8), y1 = p[2];
    s->status = 0;
    switch (cmd) {
    case 0x01: cls(s); break;
    case 0x02:
        if (p[0] != 255) s->fg = p[0] & 15;
        if (p[1] != 255) s->bg = p[1] & 15;
        if (p[2] != 255) s->border = p[2] & 15;
        break;
    case 0x03: s->mode = p[0] ? 1 : 0; cls(s); break;
    case 0x04: pset(s, x1, y1, pcol(s, p[3])); break;
    case 0x05: line(s, x1, y1, p[3] | (p[4] << 8), p[5], pcol(s, p[6])); break;
    case 0x06: {
        int x2 = p[3] | (p[4] << 8), y2 = p[5];
        p[6] = pcol(s, p[6]);
        if (p[7]) {
            for (int y = y1 < y2 ? y1 : y2; y <= (y1 < y2 ? y2 : y1); y++)
                line(s, x1, y, x2, y, p[6]);
        } else {
            line(s, x1, y1, x2, y1, p[6]); line(s, x2, y1, x2, y2, p[6]);
            line(s, x2, y2, x1, y2, p[6]); line(s, x1, y2, x1, y1, p[6]);
        }
    } break;
    case 0x07: circle(s, x1, y1, p[3], pcol(s, p[4])); break;
    case 0x08: p[0] = (x1 < BF_GFX_W && y1 < BF_GFX_H) ? s->gfx[y1][x1] : 0; break;
    case 0x09: ed_start(s, p[0] & 1); s->data_fresh = 1; return;
    case 0x10: if (h->sound) h->sound(h->user, p[0], p[1] | (p[2] << 8), p[3], p[4]); break;
    case 0x11: if (h->play) h->play(h->user, din_str(s)); break;
    case 0x12: if (h->quiet) h->quiet(h->user); break;
    case 0x20: p[0] = (uint8_t)(h->open ? h->open(h->user, p[0] & 3, din_str(s), p[1]) : 2); break;
    case 0x21: if (h->close) h->close(h->user, p[0] & 3); break;
    case 0x22: {
        int want = p[1] ? p[1] : 256;
        out_reset(s);
        int got = h->read ? h->read(h->user, p[0] & 3, s->dout, want) : 0;
        s->dout_len = got > 0 ? got : 0;
        p[1] = (uint8_t)s->dout_len;
        p[0] = (uint8_t)(got > 0 ? 0 : 5);
    } break;
    case 0x23: p[0] = (uint8_t)(h->write ? h->write(h->user, p[0] & 3, s->din, s->din_len) : 2); break;
    case 0x24:
        out_reset(s);
        s->dout_len = h->dir ? h->dir(h->user, din_str(s), (char *)s->dout, sizeof s->dout - 1) : 0;
        s->dout[s->dout_len++] = 0;
        break;
    case 0x25: p[0] = (uint8_t)(h->del ? h->del(h->user, din_str(s)) : 2); break;
    case 0x30: if (h->time) h->time(h->user, p); break;
    case 0x31: { uint32_t r = h->random ? h->random(h->user) : 4; memcpy(p, &r, 4); } break;
    case 0x40: if (h->turbo) h->turbo(h->user, p[0]); break;
    case 0x41: if (h->menu) h->menu(h->user); break;
    case 0xFF: p[0] = 1; p[1] = 1; break;
    default: s->status |= 1; break;
    }
    if (s->dout_pos < s->dout_len) s->status |= 0x40;
    s->data_fresh = 1;
}

/* ---------------------------------------------------------------- Register */
uint8_t bf_pico_read(bf_pico *s, uint8_t reg) {
    switch (reg & 15) {
    case R_KBD:
        if (s->khead == s->ktail) return 0;
        { uint8_t k = s->kbuf[s->ktail]; s->ktail = (uint8_t)((s->ktail + 1) % sizeof s->kbuf); return k; }
    case R_KSTAT: {
        uint8_t v = (uint8_t)(s->kstat | (s->khead != s->ktail ? 0x80 : 0));
        s->kstat &= (uint8_t)~0x40;
        return v;
    }
    case R_STATUS: return s->status;
    case R_CMD: return s->cmd;
    case R_DATA:
        if (s->dout_pos < s->dout_len) {
            uint8_t v = s->dout[s->dout_pos++];
            if (s->dout_pos >= s->dout_len) s->status &= (uint8_t)~0x40;
            return v;
        }
        return 0;
    case R_CURX: return s->cx;
    case R_CURY: return s->cy;
    default:
        if ((reg & 15) >= R_P0 && (reg & 15) < R_P0 + 8) return s->p[(reg & 15) - R_P0];
        return 0xFF;
    }
}

void bf_pico_write(bf_pico *s, uint8_t reg, uint8_t v) {
    switch (reg & 15) {
    case R_CHROUT: bf_pico_putc(s, v); break;
    case R_CMD: s->cmd = v; command(s, v); break;
    case R_DATA:
        if (s->data_fresh) { s->din_len = 0; s->data_fresh = 0; }
        if (s->din_len < (int)sizeof s->din) s->din[s->din_len++] = v;
        break;
    case R_CURX: s->cx = v < BF_COLS ? v : BF_COLS - 1; s->wrap = 0; break;
    case R_CURY: s->cy = v < BF_ROWS ? v : BF_ROWS - 1; s->wrap = 0; break;
    default:
        if ((reg & 15) >= R_P0 && (reg & 15) < R_P0 + 8) s->p[(reg & 15) - R_P0] = v;
        break;
    }
}

void bf_pico_key(bf_pico *s, uint8_t code) {
    if (s->editing) { ed_key(s, code); return; }
    uint8_t n = (uint8_t)((s->khead + 1) % sizeof s->kbuf);
    if (n == s->ktail) return; /* voll */
    s->kbuf[s->khead] = code;
    s->khead = n;
}

void bf_pico_stop(bf_pico *s) { s->kstat |= 0x40; }

/* ---------------------------------------------------------------- Bild */
void bf_pico_render(const bf_pico *s, uint32_t *fb, int blink) {
    uint32_t border = bf_palette[s->border & 15], bg = bf_palette[s->bg & 15];
    for (int i = 0; i < BF_FB_W * BF_FB_H; i++) fb[i] = border;
    for (int y = 0; y < BF_GFX_H; y++) {
        uint32_t *row = fb + (y + BF_BORDER) * BF_FB_W + BF_BORDER;
        if (s->mode == 1) {
            for (int x = 0; x < BF_GFX_W; x++) row[x] = bf_palette[s->gfx[y][x] & 15];
        } else {
            int cy = y >> 3, fy = y & 7;
            for (int cx = 0; cx < BF_COLS; cx++) {
                uint8_t c = s->col[cy][cx], bits = bf_font[s->chr[cy][cx]][fy];
                int inv = (c & 0x80) != 0;
                if (blink && cx == s->cx && cy == s->cy) inv = !inv;
                uint32_t f = bf_palette[c & 15];
                for (int x = 0; x < 8; x++) {
                    int on = ((bits >> x) & 1) ^ inv;
                    row[cx * 8 + x] = on ? f : bg;
                }
            }
        }
    }
    if (s->mode == 1 && blink) { /* Cursor im Grafikmodus: Unterstrich */
        uint32_t *row = fb + (s->cy * 8 + 7 + BF_BORDER) * BF_FB_W + BF_BORDER + s->cx * 8;
        for (int x = 0; x < 8; x++) row[x] = bf_palette[s->fg & 15];
    }
}
