/* Bitfang 65 – Ton über PWM an GP31: drei Rechteckstimmen für SOUND, Melodien für PLAY
 * (MSX-Schreibweise). DMA gibt die Abtastwerte mit 31,5 kHz aus, Kern 0 füllt nach.
 * Lizenz: MIT. */
#include "audio.h"
#ifndef AUDIO_HOST_TEST
#include "board.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#define AUDIO_STATIC static
#define AUDIO_UNUSED
#else
#define AUDIO_STATIC
#define AUDIO_UNUSED __attribute__((unused))
#endif
#include <math.h>
#include <stdint.h>
#include <string.h>

#define RATE 31500
#define RING 1024                       /* Wörter, 4 KB, ausgerichtet für den DMA-Ring */
#define PWM_TOP 1023

AUDIO_UNUSED static uint32_t ring[RING] __attribute__((aligned(RING * 4)));
AUDIO_UNUSED static int dma_ch;
AUDIO_UNUSED static uint32_t wpos;

typedef struct { uint32_t phase, inc; int vol; int32_t left; } voice;   /* left < 0: endlos */
static voice V[3];

/* PLAY: je Stimme eine Folge von Noten */
typedef struct { uint16_t hz; uint8_t vol; uint32_t on, off; } note;    /* Längen in Abtastwerten */
#define MAXN 256
typedef struct { note n[MAXN]; int count, pos, ph; int32_t left; } seq;
static seq S[3];

static void set_voice(int v, int hz, int vol, int32_t samples) {
    V[v].inc = hz > 0 ? (uint32_t)((uint64_t)hz * 4294967296ull / RATE) : 0;
    V[v].vol = vol;
    V[v].left = samples;
}

void audio_sound(int v, int hz, int dur60, int vol) {
    if (v < 0 || v > 2) return;
    S[v].count = S[v].pos = 0;
    set_voice(v, hz, vol & 15, dur60 ? dur60 * (RATE / 60) : -1);
}

void audio_quiet(void) {
    for (int v = 0; v < 3; v++) { S[v].count = S[v].pos = 0; V[v].vol = 0; V[v].left = 0; }
}

/* ---------------------------------------------------------------- PLAY */
static int num(const char **p, int def) {
    if (**p < '0' || **p > '9') return def;
    int n = 0;
    while (**p >= '0' && **p <= '9') n = n * 10 + (*(*p)++ - '0');
    return n;
}

static void parse(seq *s, const char *p, const char *end) {
    int oct = 4, len = 4, tempo = 120, vol = 8;
    s->count = s->pos = 0; s->left = 0; s->ph = 0;
    static const int semi[7] = {9, 11, 0, 2, 4, 5, 7};   /* A B C D E F G */
    while (p < end && s->count < MAXN) {
        char c = *p++;
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        int l = len, n = -1;
        if (c >= 'A' && c <= 'G') {
            n = semi[c - 'A'] + oct * 12;
            if (*p == '#' || *p == '+') { n++; p++; } else if (*p == '-') { n--; p++; }
            l = num(&p, len);
        } else if (c == 'N') {
            int k = num(&p, 0);
            n = k ? k + 11 : -2;                      /* N1 = C der Oktave 1; N0 = Pause */
        } else if (c == 'R') {
            n = -2; l = num(&p, len);
        } else if (c == 'O') { oct = num(&p, 4); continue; }
        else if (c == 'L') { len = num(&p, 4); continue; }
        else if (c == 'T') { tempo = num(&p, 120); continue; }
        else if (c == 'V') { vol = num(&p, 8) & 15; continue; }
        else if (c == '>') { if (oct < 8) oct++; continue; }
        else if (c == '<') { if (oct > 1) oct--; continue; }
        else continue;
        if (l < 1) l = 1;
        if (tempo < 32) tempo = 32;
        /* Ganze Note = 4 Viertel; tempo = Viertel je Minute */
        uint32_t samples = (uint32_t)((uint64_t)RATE * 240 / (uint64_t)(tempo * l));
        uint32_t ext = samples;
        while (*p == '.') { ext /= 2; samples += ext; p++; }
        note *t = &s->n[s->count++];
        t->vol = (uint8_t)vol;
        t->hz = n >= 0 ? (uint16_t)(440.0f * powf(2.0f, (float)(n - 57) / 12.0f) + 0.5f) : 0;
        t->on = n >= 0 ? samples * 7 / 8 : 0;
        t->off = samples - t->on;
    }
}

void audio_play(const char *mml) {
    const char *p = mml;
    for (int v = 0; v < 3; v++) {
        const char *e = p;
        while (*e && *e != ',') e++;
        parse(&S[v], p, e);
        V[v].vol = 0; V[v].left = 0;
        p = *e ? e + 1 : e;
        if (!*e) { for (int w = v + 1; w < 3; w++) S[w].count = S[w].pos = 0; break; }
    }
}

/* je Abtastwert: Phase 0 = Note beginnt, 1 = Ton, 2 = Pause danach */
static void seq_tick(int v) {
    seq *s = &S[v];
    while (s->pos < s->count && s->left == 0) {
        note *t = &s->n[s->pos];
        if (s->ph == 0) { s->ph = 1; s->left = (int32_t)t->on; set_voice(v, t->hz, t->vol, -1); }
        else if (s->ph == 1) { s->ph = 2; s->left = (int32_t)t->off; set_voice(v, 0, 0, 0); }
        else { s->ph = 0; s->pos++; }
    }
    if (s->left > 0) s->left--;
    if (s->pos >= s->count) { s->count = s->pos = 0; set_voice(v, 0, 0, 0); }
}

int audio_busy(void) {
    for (int v = 0; v < 3; v++) if (S[v].count || V[v].left) return 1;
    return 0;
}

/* ---------------------------------------------------------------- Ausgabe */
AUDIO_STATIC uint32_t sample(void) {
    int32_t acc = 0;
    for (int v = 0; v < 3; v++) {
        if (S[v].count) seq_tick(v);
        voice *x = &V[v];
        if (!x->vol || !x->inc) continue;
        if (x->left == 0) { x->vol = 0; continue; }
        if (x->left > 0) x->left--;
        x->phase += x->inc;
        acc += (x->phase & 0x80000000u) ? x->vol * 10 : -x->vol * 10;
    }
    return (uint32_t)(512 + acc) << 16;       /* Kanal B (GP31) in der oberen Hälfte von CC */
}

#ifndef AUDIO_HOST_TEST
void audio_init(void) {
    uint slice = pwm_gpio_to_slice_num(PIN_AUDIO);
    gpio_set_function(PIN_AUDIO, GPIO_FUNC_PWM);
    pwm_config c = pwm_get_default_config();
    pwm_config_set_wrap(&c, PWM_TOP);           /* 252 MHz / 1024 = 246 kHz Träger */
    pwm_init(slice, &c, true);
    for (int i = 0; i < RING; i++) ring[i] = 512u << 16;

    dma_ch = dma_claim_unused_channel(true);
    int timer = dma_claim_unused_timer(true);
    dma_timer_set_fraction((uint)timer, 1, (uint16_t)(clock_get_hz(clk_sys) / RATE));  /* 252 MHz / 8000 */
    dma_channel_config d = dma_channel_get_default_config(dma_ch);
    channel_config_set_read_increment(&d, true);
    channel_config_set_write_increment(&d, false);
    channel_config_set_ring(&d, false, 12);     /* 4 KB Lesering */
    channel_config_set_dreq(&d, dma_get_timer_dreq((uint)timer));
    dma_channel_configure(dma_ch, &d, &pwm_hw->slice[slice].cc, ring, dma_encode_endless_transfer_count(), true);
    wpos = 0;
}

void audio_task(void) {
    uint32_t rpos = (uint32_t)((uintptr_t)dma_hw->ch[dma_ch].read_addr - (uintptr_t)ring) / 4;
    /* bis 512 Werte vor die Leseposition auffüllen */
    while (((wpos - rpos) & (RING - 1)) < RING / 2) {
        ring[wpos] = sample();
        wpos = (wpos + 1) & (RING - 1);
    }
}
#endif
