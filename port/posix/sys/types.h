/* sega-xbox: minimal POSIX types for the core's Ogg decoder (nxdk has no
 * sys/types.h). Only used for the core's files. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>
typedef int32_t  off_t;
typedef int32_t  ssize_t;
typedef uint32_t mode_t;
