/* Bitfang 65 – Ton (PWM an GP31). Lizenz: MIT. */
#ifndef BF_AUDIO_H
#define BF_AUDIO_H

void audio_init(void);
void audio_task(void);                               /* oft aufrufen: füllt den Puffer nach */
void audio_sound(int voice, int hz, int dur60, int vol);   /* dur60 = 0: bis QUIET */
void audio_play(const char *mml);                    /* bis zu drei Stimmen, durch Komma getrennt */
void audio_quiet(void);
int audio_busy(void);

#endif
