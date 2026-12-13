/* Bitfang 65 – Test der Tonerzeugung (audio.c) auf dem PC: Notenlängen und Frequenzen. */
#include <stdio.h>
#include <stdint.h>
#include "audio.h"
uint32_t sample(void);
static int changes(int n, int *ones) {           /* Flanken zählen = 2 × Frequenz × Dauer */
    int prev = -1, c = 0, nz = 0;
    for (int i = 0; i < n; i++) {
        int v = (int)(sample() >> 16) - 512;
        int s = v > 0 ? 1 : v < 0 ? -1 : 0;
        if (s) nz++;
        if (s && prev && s != prev) c++;
        if (s) prev = s;
    }
    if (ones) *ones = nz;
    return c;
}
int main(void) {
    int fails = 0, nz;
    audio_sound(0, 440, 60, 15);                /* 1 s A4 */
    int c = changes(31500, &nz);
    printf("SOUND 440 Hz 1 s: %d Flanken (erwartet ~880), %d Werte mit Ton\n", c, nz);
    fails += c < 870 || c > 890 || nz != 31500;
    c = changes(31500, &nz);
    printf("danach Stille: %d Werte mit Ton\n", nz); fails += nz != 0;
    audio_play("T120L4O4CDEFGAB>C");            /* 8 Viertel bei 120 = 4 s */
    int busy_samples = 0;
    while (audio_busy() && busy_samples < 10 * 31500) { sample(); busy_samples++; }
    printf("PLAY 8 Viertel bei T120: %.3f s (erwartet 4,000)\n", busy_samples / 31500.0);
    fails += busy_samples < 4 * 31500 - 20 || busy_samples > 4 * 31500 + 20;
    audio_play("T60L2O4A");                     /* Halbe bei 60 = 2 s, 7/8 Ton */
    c = changes(2 * 31500, &nz);
    printf("PLAY A4 Halbe T60: %d Flanken (erwartet ~1540), Tonanteil %.3f (erwartet 0,875)\n", c, nz / 63000.0);
    fails += c < 1530 || c > 1550 || nz < 55000 || nz > 55200;
    audio_play("T120L4CR4C.,O5E");              /* zwei Stimmen, Pause, Punkt */
    busy_samples = 0;
    while (audio_busy() && busy_samples < 10 * 31500) { sample(); busy_samples++; }
    printf("PLAY 2 Stimmen (1+1+1,5 Viertel): %.3f s (erwartet 1,750)\n", busy_samples / 31500.0);
    fails += busy_samples < 1.75 * 31500 - 20 || busy_samples > 1.75 * 31500 + 20;
    printf(fails ? "FEHLER\n" : "alles richtig\n");
    return fails;
}
