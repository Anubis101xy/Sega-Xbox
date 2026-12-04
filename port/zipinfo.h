/* The game file inside a .zip: the first file with a ROM extension, or the
 * first file. Used by the loader (fileio.c) and the game list. */
#pragma once
#include <stdio.h>
#include <stdint.h>

typedef struct {
    char     name[128];
    uint16_t method;     /* 0 stored, 8 deflate */
    uint32_t csize, usize, local;
} zip_entry;

#ifdef __cplusplus
extern "C" {
#endif
/* f open for reading; returns 1 and fills *out if a file was found */
int zip_find(FILE *f, zip_entry *out);
/* reads up to maxsize bytes of it; returns how many */
int zip_read(FILE *f, const zip_entry *z, unsigned char *buffer, int maxsize);
#ifdef __cplusplus
}
#endif
