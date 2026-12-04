# Genesis Plus GX core sources and flags, shared by the Xbox Makefile and
# the PC test build (tools/host/Makefile). Set GPGX to the core folder first.

GPGX_FILES = \
	z80/z80 m68k/m68kcpu m68k/s68kcpu \
	genesis vdp_ctrl vdp_render system io_ctrl mem68k memz80 membnk state loadrom \
	input_hw/input input_hw/gamepad input_hw/lightgun input_hw/mouse input_hw/activator \
	input_hw/xe_1ap input_hw/teamplayer input_hw/paddle input_hw/smash input_hw/sportspad \
	input_hw/terebi_oekaki input_hw/graphic_board \
	sound/sound sound/psg sound/ym2413 sound/ym2612 sound/blip_buf sound/eq \
	cart_hw/sram cart_hw/svp/svp cart_hw/svp/ssp16 cart_hw/ggenie cart_hw/areplay \
	cart_hw/eeprom_93c cart_hw/eeprom_i2c cart_hw/eeprom_spi cart_hw/flash_cfi cart_hw/yx5200 \
	cart_hw/md_cart cart_hw/sms_cart cart_hw/megasd \
	cd_hw/scd cd_hw/cdd cd_hw/cdc cd_hw/gfx cd_hw/pcm cd_hw/cd_cart \
	ntsc/sms_ntsc ntsc/md_ntsc

# Tremor: Ogg Vorbis CD audio tracks (.ogg next to a .cue)
GPGX_FILES += $(addprefix sound/tremor/, bitwise block codebook floor0 floor1 framing info \
	mapping0 mdct registry res012 sharedbook synthesis vorbisfile window)

# libchdr: compressed CD images (.chd)
CHD = cd_hw/libchdr
GPGX_FILES += $(addprefix $(CHD)/src/, libchdr_bitstream libchdr_cdrom libchdr_chd libchdr_flac libchdr_huffman)
GPGX_FILES += $(addprefix $(CHD)/deps/lzma-24.05/src/, LzFind LzmaDec LzmaEnc CpuArch)
GPGX_FILES += $(addprefix $(CHD)/deps/zstd-1.5.6/lib/, decompress/zstd_decompress decompress/huf_decompress \
	decompress/zstd_decompress_block decompress/zstd_ddict common/entropy_common common/error_private \
	common/fse_decompress common/xxhash common/zstd_common)

GPGX_SRCS = $(addprefix $(GPGX)/, $(addsuffix .c, $(GPGX_FILES)))

GPGX_INCLUDES = -I$(GPGX) -I$(GPGX)/z80 -I$(GPGX)/m68k -I$(GPGX)/sound -I$(GPGX)/sound/minimp3 \
	-I$(GPGX)/sound/tremor -I$(GPGX)/input_hw -I$(GPGX)/cart_hw -I$(GPGX)/cart_hw/svp \
	-I$(GPGX)/cd_hw -I$(GPGX)/ntsc -I$(GPGX)/$(CHD)/include -I$(GPGX)/$(CHD)/deps/lzma-24.05/include \
	-I$(GPGX)/$(CHD)/deps/zstd-1.5.6/lib -I$(GPGX)/$(CHD)/deps/zstd-1.5.6/lib/common

GPGX_DEFINES = -DLSB_FIRST -DUSE_16BPP_RENDERING -DUSE_LIBTREMOR -DUSE_LIBCHDR -DZ7_ST \
	-DZSTD_DISABLE_ASM -DMAXROMSIZE=10485760 \
	-DMINIMP3_NO_SIMD -DMINIMP3_NO_STDIO -DZ7_NO_UNICODE
