/* C library functions the core's CHD and LZMA code need that nxdk lacks
 * (Xbox build only). */
#include <stdio.h>
#include <stdint.h>

/* 64-bit seek and tell: Xbox files are read with 32-bit offsets, so CD
 * images up to 2 GB (every Mega-CD game) */
int _fseeki64(FILE *f, int64_t off, int whence) { return fseek(f, (long)off, whence); }
int64_t _ftelli64(FILE *f) { return ftell(f); }

/* The LZMA decoder's Windows CPU checks, only used to pick optional fast
 * code paths: report an old Windows with no extra features. */
unsigned long GetVersion(void) { return 5; }
int IsProcessorFeaturePresent(unsigned long feature) { (void)feature; return 0; }
