XBE_TITLE = Sega\ Xbox
NXDK_DIR ?= $(CURDIR)/nxdk
NXDK_SDL = y

# Game list
MENU_SRCS = $(addprefix $(CURDIR)/src/, main.c gfx.c library.c util.c options.c gamecfg.c)

# Glue between the game list, the Xbox and the emulator core
PORT_SRCS = $(addprefix $(CURDIR)/port/, glue.c fileio.c zip.c screen.c overlay.c plat_xbox.c compat.c)

# Genesis Plus GX emulator core, see core/genplus/README.md
GPGX = $(CURDIR)/core/genplus
include $(CURDIR)/core/genplus.mk

SRCS = $(MENU_SRCS) $(PORT_SRCS) $(GPGX_SRCS)

CFLAGS += -O2 -I$(CURDIR)/port
# the emulator needs more than the default 64 KB of stack
LDFLAGS += -stack:1048576
# symbol map, to turn crash addresses in the log back into function names
LDFLAGS += -lldmap:$(CURDIR)/main.map

include $(NXDK_DIR)/Makefile

# Flags for the core and the files that use it (not for nxdk's own libraries)
CORE_OBJS = $(GPGX_SRCS:.c=.obj) $(CURDIR)/port/glue.obj $(CURDIR)/port/fileio.obj
$(CORE_OBJS): CFLAGS += -I$(CURDIR)/port/posix $(GPGX_INCLUDES) $(GPGX_DEFINES) -include $(CURDIR)/port/compat.h -Wno-everything

# Warnings for the game list and platform code
$(MENU_SRCS:.c=.obj) $(filter-out $(CORE_OBJS),$(PORT_SRCS:.c=.obj)): CFLAGS += -Wall -Wno-unused-function
