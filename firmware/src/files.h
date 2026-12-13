/* Bitfang 65 – Dateien auf der SD-Karte (Rückrufe für bf_host). Lizenz: MIT. */
#ifndef BF_FILES_H
#define BF_FILES_H
#include <stdint.h>

int files_open(void *u, int ch, const char *name, int how);
void files_close(void *u, int ch);
int files_read(void *u, int ch, uint8_t *buf, int n);
int files_write(void *u, int ch, const uint8_t *buf, int n);
int files_dir(void *u, const char *pattern, char *out, int max);
int files_delete(void *u, const char *name);
int files_card_ok(void);

#endif
