/* Bitfang 65 – Emulator für den eigenen Modus.
 *   bitfang65 [rom.bin] [--sd ordner] [--scale n]
 *   bitfang65 rom.bin --headless --frames n [--type "PRINT 2+2\r"]  → Bildschirm als Text
 * rom.bin: 64 KB (Abbild für $0000–$FFFF, genutzt ab $D000) oder 512 KB (ganzes Flash).
 * Lizenz: MIT. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "core/machine.h"

#ifndef BF_HEADLESS_ONLY
#define SDL_MAIN_HANDLED
#include <SDL.h>
#endif

static bf_machine M;
static const char *sd_dir = "sd";
static char rom_path[1024];
static FILE *chan[4];

/* ---------------------------------------------------------------- Host: SD-Karte = Ordner */
static void sd_path(char *out, size_t n, const char *name) { snprintf(out, n, "%s/%s", sd_dir, name); }

static int h_open(void *u, int ch, const char *name, int how) {
    (void)u;
    char p[1200];
    if (chan[ch]) return 4;
    sd_path(p, sizeof p, name);
    chan[ch] = fopen(p, how == 0 ? "rb" : how == 1 ? "wb" : "ab");
    return chan[ch] ? 0 : 1;
}
static void h_close(void *u, int ch) { (void)u; if (chan[ch]) { fclose(chan[ch]); chan[ch] = NULL; } }
static int h_read(void *u, int ch, uint8_t *b, int n) { (void)u; return chan[ch] ? (int)fread(b, 1, (size_t)n, chan[ch]) : 0; }
static int h_write(void *u, int ch, const uint8_t *b, int n) {
    (void)u;
    if (!chan[ch]) return 1;
    return fwrite(b, 1, (size_t)n, chan[ch]) == (size_t)n ? 0 : 3;
}
static int h_del(void *u, const char *name) { (void)u; char p[1200]; sd_path(p, sizeof p, name); return remove(p) == 0 ? 0 : 1; }

#ifdef _WIN32
#include <windows.h>
static int h_dir(void *u, const char *pat, char *out, int max) {
    (void)u;
    char p[1200]; WIN32_FIND_DATAA fd; int n = 0;
    snprintf(p, sizeof p, "%s/%s", sd_dir, (pat && *pat) ? pat : "*");
    HANDLE h = FindFirstFileA(p, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        n += snprintf(out + n, (size_t)(max - n), "%-16.16s %6lu\r", fd.cFileName, (unsigned long)fd.nFileSizeLow);
    } while (n < max - 32 && FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}
#else
static int h_dir(void *u, const char *pat, char *out, int max) { (void)u; (void)pat; (void)out; (void)max; return 0; }
#endif

static void h_time(void *u, uint8_t o[6]) {
    (void)u;
    time_t t = time(NULL); struct tm *tm = localtime(&t);
    o[0] = (uint8_t)tm->tm_hour; o[1] = (uint8_t)tm->tm_min; o[2] = (uint8_t)tm->tm_sec;
    o[3] = (uint8_t)tm->tm_mday; o[4] = (uint8_t)(tm->tm_mon + 1); o[5] = (uint8_t)(tm->tm_year - 100);
}
static uint32_t h_random(void *u) { (void)u; return ((uint32_t)rand() << 16) ^ (uint32_t)rand(); }
static void h_turbo(void *u, int on) { (void)u; M.turbo = on; }

/* ---------------------------------------------------------------- ROM */
static int load_rom(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "ROM %s nicht gefunden\n", path); return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n == 65536 || n == BF_FLASH_SIZE) {
        if (fread(M.flash, 1, (size_t)n, f) != (size_t)n) n = 0;
    } else if (n > 0 && n <= 0x3000) {          /* nacktes ROM für $D000–$FFFF, rechtsbündig */
        if (fread(M.flash + 0x10000 - n, 1, (size_t)n, f) != (size_t)n) n = 0;
    } else {
        fprintf(stderr, "ROM %s: Größe %ld passt nicht (64 KB, 512 KB oder bis 12 KB)\n", path, n);
        n = 0;
    }
    fclose(f);
    return n > 0;
}

static void save_flash(void) {
    if (!M.flash_dirty || !rom_path[0]) return;
    char p[1100]; snprintf(p, sizeof p, "%s.flash", rom_path);
    FILE *f = fopen(p, "wb");
    if (f) { fwrite(M.flash, 1, BF_FLASH_SIZE, f); fclose(f); M.flash_dirty = 0; }
}

static void dump_screen(void) {
    for (int y = 0; y < BF_ROWS; y++) {
        char line[BF_COLS + 1];
        for (int x = 0; x < BF_COLS; x++) { uint8_t c = M.pico.chr[y][x]; line[x] = (c >= 32 && c < 127) ? (char)c : '.'; }
        int e = BF_COLS; while (e > 0 && line[e - 1] == ' ') e--;
        line[e] = 0;
        printf("%s\n", line);
    }
}

static int cycles_per_frame(void) { return M.turbo ? 2000000 / 60 : 1000000 / 60; }

/* Escape-Folgen in --type: \r, \n, \\ */
static const char *type_text(const char *t) {
    /* füllt nur nach, solange der Tastaturpuffer Platz hat; liefert den Rest */
    while (*t) {
        uint8_t n = (uint8_t)((M.pico.khead + 1) % sizeof M.pico.kbuf);
        if (n == M.pico.ktail) break;
        uint8_t c = (uint8_t)*t;
        if (c == '\\' && t[1] == 'x' && t[2] && t[3]) {          /* \xHH = Tastencode */
            char h[3] = {t[2], t[3], 0};
            c = (uint8_t)strtol(h, NULL, 16);
            t += 3;
        } else if (c == '\\' && t[1]) { t++; c = *t == 'r' ? 13 : *t == 'n' ? 13 : (uint8_t)*t; }
        bf_pico_key(&M.pico, c);
        t++;
    }
    return t;
}

int main(int argc, char **argv) {
    const char *rom = NULL, *type = NULL, *shot = NULL;
    int headless = 0, frames = 300, scale = 3;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--headless")) headless = 1;
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--type") && i + 1 < argc) type = argv[++i];
        else if (!strcmp(argv[i], "--sd") && i + 1 < argc) sd_dir = argv[++i];
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else rom = argv[i];
    }
    bf_host host = {0};
    host.open = h_open; host.close = h_close; host.read = h_read; host.write = h_write;
    host.dir = h_dir; host.del = h_del; host.time = h_time; host.random = h_random; host.turbo = h_turbo;
    bf_machine_init(&M, &host);
    srand((unsigned)time(NULL));
    if (rom) {
        snprintf(rom_path, sizeof rom_path, "%s", rom);
        char fl[1100]; snprintf(fl, sizeof fl, "%s.flash", rom);
        FILE *t = fopen(fl, "rb");                  /* beschriebenes Flash bevorzugen */
        if (t) { fclose(t); if (!load_rom(fl)) return 1; }
        else if (!load_rom(rom)) return 1;
    }
    bf_machine_reset(&M);

    if (headless) {
        for (int f = 0; f < frames; f++) {
            if (type && *type && f >= 30) type = type_text(type);
            bf_machine_run(&M, (uint64_t)cycles_per_frame());
            if (M.cpu.jammed) { printf("CPU angehalten bei $%04X\n", M.cpu.pc); break; }
        }
        dump_screen();
        if (shot) {                                   /* Bild als PPM (P6) */
            static uint32_t fb[BF_FB_W * BF_FB_H];
            bf_pico_render(&M.pico, fb, 0);
            FILE *f = fopen(shot, "wb");
            if (f) {
                fprintf(f, "P6\n%d %d\n255\n", BF_FB_W, BF_FB_H);
                for (int i = 0; i < BF_FB_W * BF_FB_H; i++) {
                    uint8_t rgb[3] = {(uint8_t)(fb[i] >> 16), (uint8_t)(fb[i] >> 8), (uint8_t)fb[i]};
                    fwrite(rgb, 1, 3, f);
                }
                fclose(f);
            }
        }
        save_flash();
        return 0;
    }

#ifdef BF_HEADLESS_ONLY
    fprintf(stderr, "ohne SDL gebaut, nur --headless\n");
    return 1;
#else
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("Bitfang 65", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       BF_FB_W * scale, BF_FB_H * scale, SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_RenderSetLogicalSize(ren, BF_FB_W, BF_FB_H);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, BF_FB_W, BF_FB_H);
    static uint32_t fb[BF_FB_W * BF_FB_H];
    SDL_StartTextInput();
    int run = 1, frame = 0;
    uint32_t next = SDL_GetTicks();
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = 0;
            else if (e.type == SDL_TEXTINPUT) {
                /* UTF-8 → Latin-1 (Umlaute), sonst ASCII */
                const unsigned char *t = (const unsigned char *)e.text.text;
                while (*t) {
                    unsigned c = *t++;
                    if (c >= 0xC0 && c < 0xE0 && *t) c = ((c & 0x1F) << 6) | (*t++ & 0x3F);
                    else if (c >= 0x80) { while (*t >= 0x80 && *t < 0xC0) t++; continue; }
                    if (c < 256) bf_pico_key(&M.pico, (uint8_t)c);
                }
            } else if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                int ctrl = (e.key.keysym.mod & KMOD_CTRL) != 0;
                if (ctrl && k == SDLK_c) bf_pico_stop(&M.pico);
                else if (k == SDLK_PAUSE) bf_pico_stop(&M.pico);
                else if (k == SDLK_F12) { bf_machine_reset(&M); }
                else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) bf_pico_key(&M.pico, 13);
                else if (k == SDLK_BACKSPACE) bf_pico_key(&M.pico, 8);
                else if (k == SDLK_ESCAPE) bf_pico_key(&M.pico, 27);
                else if (k == SDLK_UP) bf_pico_key(&M.pico, 145);
                else if (k == SDLK_DOWN) bf_pico_key(&M.pico, 17);
                else if (k == SDLK_LEFT) bf_pico_key(&M.pico, 157);
                else if (k == SDLK_RIGHT) bf_pico_key(&M.pico, 29);
                else if (k == SDLK_HOME) bf_pico_key(&M.pico, (e.key.keysym.mod & KMOD_SHIFT) ? 147 : 19);
                else if (k == SDLK_INSERT) bf_pico_key(&M.pico, 148);
                else if (k >= SDLK_F1 && k <= SDLK_F8) bf_pico_key(&M.pico, (uint8_t)(133 + (k - SDLK_F1)));
            }
        }
        bf_machine_run(&M, (uint64_t)cycles_per_frame());
        bf_pico_render(&M.pico, fb, (frame / 20) & 1);
        SDL_UpdateTexture(tex, NULL, fb, BF_FB_W * 4);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        frame++;
        next += 1000 / 60;
        uint32_t now = SDL_GetTicks();
        if (next > now) SDL_Delay(next - now); else next = now;
        if (frame % 300 == 0) save_flash();
    }
    save_flash();
    SDL_Quit();
    return 0;
#endif
}
