# PC test build: the emulator without a window (emu_test) and the game list
# drawn to an image (preview). Run from the repo root: make -f tools/host/Makefile
ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
GPGX = $(ROOT)/core/genplus
include $(ROOT)/core/genplus.mk

OUT = $(ROOT)/build/host
CC ?= cc
CFLAGS = -O2 -g -std=gnu11 -Wno-unused-result -I$(ROOT)/port $(GPGX_INCLUDES) $(GPGX_DEFINES) -DHAVE_ALLOCA_H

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

$(OUT)/emu_test: $(CORE_OBJS) $(PORT_OBJS) $(ROOT)/tools/host/emu_test.c
	@$(CC) $(CFLAGS) -Wall $(ROOT)/tools/host/emu_test.c $(CORE_OBJS) $(PORT_OBJS) -lz -lm -o $@

MENU = $(ROOT)/src/gfx.c $(ROOT)/src/library.c $(ROOT)/src/util.c $(ROOT)/src/options.c $(ROOT)/src/gamecfg.c \
       $(ROOT)/port/zip.c
$(OUT)/preview: $(ROOT)/tools/host/preview.c $(ROOT)/src/main.c $(MENU)
	$(CC) -O1 -g -std=gnu11 -Wall -D_DEFAULT_SOURCE -I$(ROOT)/tools/host -I$(ROOT)/src -I$(ROOT)/port \
	    $(ROOT)/tools/host/preview.c $(MENU) -lz -o $@

clean:
	rm -rf $(OUT)

emu_test: $(OUT)/emu_test
preview: $(OUT)/preview
.PHONY: all emu_test preview clean
