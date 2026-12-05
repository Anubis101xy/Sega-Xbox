# PC test build: the emulator without a window (emu_test) and the game list
# drawn to an image (preview). Run from the repo root: make -f tools/host/Makefile
ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
GPGX = $(ROOT)/core/genplus
include $(ROOT)/core/genplus.mk

OUT = $(ROOT)/build/host
CC ?= cc
CFLAGS = -O2 -g -std=gnu11 -Wno-unused-result -I$(ROOT)/port $(GPGX_INCLUDES) $(GPGX_DEFINES) -DHAVE_ALLOCA_H

# ZLIB_SRC=nxdk/lib/zlib/zlib builds zlib from source the way nxdk does
# (Z_SOLO: no default memory functions), to catch what only fails on the
# Xbox. Without it the system's zlib is used.
ifneq ($(ZLIB_SRC),)
ZLIB_OBJS = $(patsubst %,$(OUT)/zlib/%.o,adler32 crc32 inffast inflate inftrees zutil)
CFLAGS += -DZ_SOLO -I$(abspath $(ZLIB_SRC))
ZLIB_LINK = $(ZLIB_OBJS)
$(OUT)/zlib/%.o: $(abspath $(ZLIB_SRC))/%.c
	@mkdir -p $(dir $@)
	@$(CC) -O2 -DZ_SOLO -w -c $< -o $@
else
ZLIB_LINK = -lz
endif

PORT = $(ROOT)/port/glue.c $(ROOT)/port/fileio.c $(ROOT)/port/zip.c $(ROOT)/port/screen.c $(ROOT)/port/overlay.c $(ROOT)/port/plat_host.c

CORE_OBJS = $(patsubst $(ROOT)/%.c,$(OUT)/%.o,$(GPGX_SRCS))
PORT_OBJS = $(patsubst $(ROOT)/%.c,$(OUT)/%.o,$(PORT))

all: $(OUT)/emu_test $(OUT)/preview

$(OUT)/%.o: $(ROOT)/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -w -c $< -o $@

$(OUT)/port/%.o: $(ROOT)/port/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -Wall -c $< -o $@

$(OUT)/emu_test: $(CORE_OBJS) $(PORT_OBJS) $(ROOT)/tools/host/emu_test.c $(ZLIB_OBJS)
	@$(CC) $(CFLAGS) -Wall $(ROOT)/tools/host/emu_test.c $(CORE_OBJS) $(PORT_OBJS) $(ZLIB_LINK) -lm -o $@

MENU = $(ROOT)/src/gfx.c $(ROOT)/src/library.c $(ROOT)/src/util.c $(ROOT)/src/options.c $(ROOT)/src/gamecfg.c \
       $(ROOT)/port/zip.c
$(OUT)/preview: $(ROOT)/tools/host/preview.c $(ROOT)/src/main.c $(MENU) $(ZLIB_OBJS)
	$(CC) -O1 -g -std=gnu11 -Wall -D_DEFAULT_SOURCE $(if $(ZLIB_SRC),-DZ_SOLO -I$(abspath $(ZLIB_SRC))) \
	    -I$(ROOT)/tools/host -I$(ROOT)/src -I$(ROOT)/port $(ROOT)/tools/host/preview.c $(MENU) $(ZLIB_LINK) -o $@

clean:
	rm -rf $(OUT)

emu_test: $(OUT)/emu_test
preview: $(OUT)/preview
.PHONY: all emu_test preview clean
