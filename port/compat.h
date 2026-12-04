/* C library bits the Genesis Plus GX core and its CD libraries use that
 * the Xbox C library (nxdk/pdclib) lacks or keeps elsewhere. Included by
 * osd.h, and before every core file (see the Makefile). */
#pragma once
#ifdef NXDK
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <malloc.h>
#endif
