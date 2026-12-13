/* Bitfang 65 – Dateien auf der SD-Karte für die Befehle OPEN/CLOSE/READ/WRITE/DIR/DELETE.
 * Verhalten wie im Emulator (emu/main.c). Lizenz: MIT. */
#include "files.h"
#include "ff.h"
#include <stdio.h>
#include <string.h>

static FATFS fs;
static int mounted;
static FIL ch[4];
static uint8_t open_ch[4];

static int mount(void) {
    if (mounted) return 1;
    if (f_mount(&fs, "", 1) == FR_OK) mounted = 1;
    return mounted;
}

static int err(FRESULT r) {
    switch (r) {
    case FR_OK: return 0;
    case FR_NO_FILE: case FR_NO_PATH: case FR_INVALID_NAME: return 1;
    case FR_DENIED: return 3;
    case FR_NOT_READY: case FR_DISK_ERR: case FR_NOT_ENABLED: case FR_NO_FILESYSTEM:
        mounted = 0;                      /* Karte gezogen? Beim nächsten Mal neu einbinden */
        for (int i = 0; i < 4; i++) open_ch[i] = 0;
        return 2;
    default: return 1;
    }
}

int files_open(void *u, int c, const char *name, int how) {
    (void)u;
    if (open_ch[c]) return 4;
    if (!mount()) return 2;
    BYTE mode = how == 0 ? FA_READ : how == 1 ? (FA_WRITE | FA_CREATE_ALWAYS) : (FA_WRITE | FA_OPEN_APPEND);
    int e = err(f_open(&ch[c], name, mode));
    if (!e) open_ch[c] = 1;
    return e;
}

void files_close(void *u, int c) {
    (void)u;
    if (open_ch[c]) { f_close(&ch[c]); open_ch[c] = 0; }
}

int files_read(void *u, int c, uint8_t *buf, int n) {
    (void)u;
    if (!open_ch[c]) return 0;
    UINT got = 0;
    if (f_read(&ch[c], buf, (UINT)n, &got) != FR_OK) return 0;
    return (int)got;
}

int files_write(void *u, int c, const uint8_t *buf, int n) {
    (void)u;
    if (!open_ch[c]) return 1;
    UINT put = 0;
    int e = err(f_write(&ch[c], buf, (UINT)n, &put));
    if (!e && put != (UINT)n) e = 3;
    return e;
}

int files_dir(void *u, const char *pat, char *out, int max) {
    (void)u;
    if (!mount()) return snprintf(out, (size_t)max, "?KEINE KARTE\r");
    DIR d;
    FILINFO fi;
    int n = 0;
    FRESULT r = f_findfirst(&d, &fi, "", (pat && *pat) ? pat : "*");
    while (r == FR_OK && fi.fname[0] && n < max - 32) {
        if (!(fi.fattrib & (AM_DIR | AM_HID | AM_SYS)))
            n += snprintf(out + n, (size_t)(max - n), "%-16.16s %6lu\r", fi.fname, (unsigned long)fi.fsize);
        r = f_findnext(&d, &fi);
    }
    f_closedir(&d);
    if (r != FR_OK) err(r);
    return n;
}

int files_delete(void *u, const char *name) {
    (void)u;
    if (!mount()) return 2;
    return err(f_unlink(name));
}

int files_card_ok(void) { return mount(); }
