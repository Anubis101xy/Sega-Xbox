/* The front end the Genesis Plus GX core expects, written for Sega Xbox:
 * settings, game loading, the frame loop (picture, sound, timing),
 * controllers, battery saves, save states and the in-game menu. */
#include "shared.h"
#include "md_ntsc.h"
#include "sms_ntsc.h"
#include <zlib.h>
#ifdef NXDK
#include <windows.h>
#endif

#include "emu.h"
#include "plat.h"
#include "screen.h"
#include "overlay.h"

t_config config;

char GG_ROM[260], AR_ROM[260], SK_ROM[260], SK_UPMEM[260], GG_BIOS[260], MD_BIOS[260];
char CD_BIOS_EU[260], CD_BIOS_US[260], CD_BIOS_JP[260], MS_BIOS_US[260], MS_BIOS_EU[260], MS_BIOS_JP[260];

/* the core's NTSC filters are not used, but vdp_render.c refers to these */
md_ntsc_t *md_ntsc;
sms_ntsc_t *sms_ntsc;

static emu_config cfg;
static uint16_t frame_buf[720 * 576];       /* the core draws into this */
static int16_t  sound_buf[4096 * 2];
static uint8_t  state_buf[STATE_SIZE];
static int      audio_rate;                 /* 0: no sound */
static int      audio_clock;                /* 1: the sound sets the speed (0: the clock does) */
static unsigned long frames;
static int      handheld;                   /* Game Gear: square pixels */

/* Sound queue levels (in 48 kHz frames). The emulator runs a game frame,
 * then waits while more than AUDIO_HIGH are queued, so the sound card's
 * clock sets the speed. Below AUDIO_LOW the next frame isn't drawn, to
 * catch up. */
#define AUDIO_HIGH 1800
#define AUDIO_LOW  700

/* ------------------------------------------------------------ helpers */

static void path_join(char *out, size_t n, const char *dir, const char *file)
{
    char sep = strchr(dir, '/') ? '/' : '\\';
    size_t len = strlen(dir);
    if (len && (dir[len - 1] == '\\' || dir[len - 1] == '/')) snprintf(out, n, "%s%s", dir, file);
    else snprintf(out, n, "%s%c%s", dir, sep, file);
}

/* file name of path without folder and extension */
static void base_name(char *out, size_t n, const char *path)
{
    const char *s = path;
    for (const char *p = path; *p; p++) if (*p == '\\' || *p == '/') s = p + 1;
    snprintf(out, n, "%s", s);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = 0;
}

/* The name save files start with: the game's file name, shortened with a
 * checksum of its path if needed, because the Xbox's file system allows
 * only 42 characters ("Long Game Name (USA).srm" must fit). */
static void save_base(char *out, size_t n)
{
    char base[96];
    base_name(base, sizeof base, cfg.path);
    if (strlen(base) <= 37) {
        snprintf(out, n, "%s", base);
        return;
    }
    base[28] = 0;
    for (int i = 27; i > 0 && strchr(" -_.,(", base[i]); i--) base[i] = 0;
    snprintf(out, n, "%s_%08lX", base, (unsigned long)crc32(0, (const Bytef *)cfg.path, (uInt)strlen(cfg.path)));
}

static int read_file(const char *path, void *buf, int max)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int n = (int)fread(buf, 1, max, f);
    fclose(f);
    return n;
}

static int write_file(const char *path, const void *buf, int len)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = (int)fwrite(buf, 1, len, f) == len;
    fclose(f);
    return ok;
}

static void make_dir(const char *path)
{
#ifdef NXDK
    CreateDirectoryA(path, NULL);
#else
    extern int mkdir(const char *, unsigned int);
    char p[EMU_PATH];
    snprintf(p, sizeof p, "%s", path);
    for (char *c = p; *c; c++) if (*c == '\\') *c = '/';
    mkdir(p, 0755);
#endif
}

void error(char *format, ...)
{
    static int count;
    if (count++ > 100) return;
    char buf[256];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof buf, format, ap);
    va_end(ap);
    size_t n = strlen(buf);
    while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
    plat_log("core: %s", buf);
}

static const char *system_name(void)
{
    switch (system_hw) {
    case SYSTEM_SG: case SYSTEM_SGII: case SYSTEM_SGII_RAM_EXT: return "SG-1000";
    case SYSTEM_MARKIII: return "Mark III";
    case SYSTEM_SMS: case SYSTEM_SMS2: return "Master System";
    case SYSTEM_GG: case SYSTEM_GGMS: return "Game Gear";
    case SYSTEM_MCD: return "Mega-CD";
    case SYSTEM_PICO: return "Pico";
    default: return "Mega Drive";
    }
}

static const char *region_name(void)
{
    switch (region_code) {
    case REGION_USA: return "USA";
    case REGION_EUROPE: return "Europe";
    case REGION_JAPAN_PAL: return "Japan (PAL)";
    default: return "Japan";
    }
}

/* ------------------------------------------------------------ settings for the core */

static void set_defaults(void)
{
    memset(&config, 0, sizeof config);
    config.psg_preamp = 150;
    config.fm_preamp = 100;
    config.cdda_volume = 100;
    config.pcm_volume = 100;
    config.hq_fm = 1;
    config.hq_psg = 1;
    config.filter = 1;
    config.low_freq = 200;
    config.high_freq = 8000;
    config.lg = config.mg = config.hg = 100;
    config.lp_range = 0x9999;          /* 0.6 */
    config.ym2612 = YM2612_DISCRETE;
    config.ym2413 = 2;                 /* automatic */
    config.mono = 0;
    config.system = 0;                 /* automatic */
    config.region_detect = cfg.region >= 1 && cfg.region <= 3 ? cfg.region : 0;
    config.vdp_mode = 0;
    config.master_clock = 0;
    config.force_dtack = 0;
    config.addr_error = 1;
    config.bios = 0;
    config.lock_on = 0;
    config.add_on = 0;                 /* automatic */
    config.cd_latency = 1;
    config.overscan = 0;
    config.gg_extra = 0;
    config.render = 0;
    config.ntsc = 0;
    config.lcd = 0;
    config.no_sprite_limit = cfg.no_sprite_limit ? 1 : 0;
    input.system[0] = SYSTEM_GAMEPAD;
    input.system[1] = SYSTEM_GAMEPAD;
    for (int i = 0; i < MAX_INPUTS; i++)
        config.input[i].padtype = cfg.pad == 1 ? DEVICE_PAD3B : cfg.pad == 2 ? DEVICE_PAD6B
                                                               : (DEVICE_PAD2B | DEVICE_PAD3B | DEVICE_PAD6B);
    config.gun_cursor[0] = config.gun_cursor[1] = 1;
}

static void set_bios_paths(void)
{
    static const struct { char *var; const char *file; } files[] = {
        {GG_ROM, "ggenie.bin"}, {AR_ROM, "areplay.bin"}, {SK_ROM, "sk.bin"}, {SK_UPMEM, "sk2chip.bin"},
        {MD_BIOS, "bios_MD.bin"}, {GG_BIOS, "bios.gg"},
        {MS_BIOS_US, "bios_U.sms"}, {MS_BIOS_EU, "bios_E.sms"}, {MS_BIOS_JP, "bios_J.sms"},
    };
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++)
        path_join(files[i].var, 260, cfg.bios_dir, files[i].file);
    snprintf(CD_BIOS_US, sizeof CD_BIOS_US, "%s", cfg.cd_bios[0]);
    snprintf(CD_BIOS_EU, sizeof CD_BIOS_EU, "%s", cfg.cd_bios[1]);
    snprintf(CD_BIOS_JP, sizeof CD_BIOS_JP, "%s", cfg.cd_bios[2]);
}

/* ------------------------------------------------------------ controllers */

static plat_pad pads[4];
static int npads;

int segaxbox_input_update(void)
{
    const int dead = 16000;
    int player = 0;
    for (int i = 0; i < MAX_INPUTS; i++) {
        input.pad[i] = 0;
        if (input.dev[i] == NO_DEVICE) continue;
        const plat_pad *p = player < 4 ? &pads[player] : NULL;
        player++;
        if (!p || !p->connected) continue;
        uint32_t b = p->buttons;
        uint16 v = 0;
        if ((b & PAD_UP) || p->ly < -dead)    v |= INPUT_UP;
        if ((b & PAD_DOWN) || p->ly > dead)   v |= INPUT_DOWN;
        if ((b & PAD_LEFT) || p->lx < -dead)  v |= INPUT_LEFT;
        if ((b & PAD_RIGHT) || p->lx > dead)  v |= INPUT_RIGHT;
        if ((v & INPUT_UP) && (v & INPUT_DOWN)) v &= ~(INPUT_UP | INPUT_DOWN);
        if ((v & INPUT_LEFT) && (v & INPUT_RIGHT)) v &= ~(INPUT_LEFT | INPUT_RIGHT);
        /* bottom row A B C on X A B (left, bottom, right); Master System
         * buttons 1 and 2 are B and C, so A and B on the Xbox pad */
        if (b & PAD_X) v |= INPUT_A;
        if (b & PAD_A) v |= INPUT_B;
        if (b & PAD_B) v |= INPUT_C;
        /* top row X Y Z on White Y Black, or the triggers for X and Z */
        if ((b & PAD_WHITE) || p->lt > 12000) v |= INPUT_X;
        if (b & PAD_Y) v |= INPUT_Y;
        if ((b & PAD_BLACK) || p->rt > 12000) v |= INPUT_Z;
        if (b & PAD_START)  v |= INPUT_START;
        if (b & PAD_LSTICK) v |= INPUT_MODE;
        input.pad[i] = v;
    }
    return 1;
}

/* ------------------------------------------------------------ battery saves */

static char srm_path[EMU_PATH], brm_path[EMU_PATH], cart_brm_path[EMU_PATH];
static uint32_t srm_crc, brm_crc, cart_brm_crc;

/* a formatted Mega-CD backup RAM ends with this */
static uint8 brm_format[0x40] = {
    0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x5f,0x00,0x00,0x00,0x00,0x40,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x53,0x45,0x47,0x41,0x5f,0x43,0x44,0x5f,0x52,0x4f,0x4d,0x00,0x01,0x00,0x00,0x00,
    0x52,0x41,0x4d,0x5f,0x43,0x41,0x52,0x54,0x52,0x49,0x44,0x47,0x45,0x5f,0x5f,0x5f
};

static uint32_t crc_of(const void *p, int len) { return (uint32_t)crc32(0, (const Bytef *)p, len); }

static void load_saves(void)
{
    char base[96];
    save_base(base, sizeof base);
    char file[128];
    snprintf(file, sizeof file, "%s.srm", base);
    path_join(srm_path, sizeof srm_path, cfg.save_dir, file);

    if (system_hw == SYSTEM_MCD) {
        /* the Mega-CD's own backup RAM, one per region like a real console */
        const char *r = region_code == REGION_USA ? "U" : region_code == REGION_EUROPE ? "E" : "J";
        snprintf(file, sizeof file, "scd_%s.brm", r);
        path_join(brm_path, sizeof brm_path, cfg.save_dir, file);
        path_join(cart_brm_path, sizeof cart_brm_path, cfg.save_dir, "cart.brm");
        int n = read_file(brm_path, scd.bram, 0x2000);
        plat_log("saves: %s %s", brm_path, n == 0x2000 ? "loaded" : "not found");
        if (memcmp(scd.bram + 0x2000 - 0x20, brm_format + 0x20, 0x20)) {
            memset(scd.bram, 0, 0x200);
            brm_format[0x10] = brm_format[0x12] = brm_format[0x14] = brm_format[0x16] = 0x00;
            brm_format[0x11] = brm_format[0x13] = brm_format[0x15] = brm_format[0x17] = (sizeof(scd.bram) / 64) - 3;
            memcpy(scd.bram + 0x2000 - 0x40, brm_format, 0x40);
        }
        brm_crc = crc_of(scd.bram, 0x2000);
        if (scd.cartridge.id) {
            int size = scd.cartridge.mask + 1;
            read_file(cart_brm_path, scd.cartridge.area, size);
            if (memcmp(scd.cartridge.area + size - 0x20, brm_format + 0x20, 0x20)) {
                memset(scd.cartridge.area, 0, size);
                brm_format[0x10] = brm_format[0x12] = brm_format[0x14] = brm_format[0x16] = ((size / 64) - 3) >> 8;
                brm_format[0x11] = brm_format[0x13] = brm_format[0x15] = brm_format[0x17] = ((size / 64) - 3) & 0xff;
                memcpy(scd.cartridge.area + size - 0x40, brm_format, 0x40);
            }
            cart_brm_crc = crc_of(scd.cartridge.area, size);
        }
    }
    if (sram.on) {
        int n = read_file(srm_path, sram.sram, 0x10000);
        plat_log("saves: %s %s", srm_path, n > 0 ? "loaded" : "not found (new)");
        srm_crc = crc_of(sram.sram, 0x10000);
    }
}

/* Writes the battery RAM that changed since it was last written. */
static void flush_saves(const char *why)
{
    if (sram.on) {
        uint32_t c = crc_of(sram.sram, 0x10000);
        if (c != srm_crc) {
            make_dir(cfg.save_dir);
            int ok = write_file(srm_path, sram.sram, 0x10000);
            plat_log("saves: %s written (%s)%s", srm_path, why, ok ? "" : " - FAILED");
            if (ok) srm_crc = c;
        }
    }
    if (system_hw == SYSTEM_MCD) {
        uint32_t c = crc_of(scd.bram, 0x2000);
        if (c != brm_crc && !memcmp(scd.bram + 0x2000 - 0x20, brm_format + 0x20, 0x20)) {
            make_dir(cfg.save_dir);
            if (write_file(brm_path, scd.bram, 0x2000)) brm_crc = c;
            plat_log("saves: %s written (%s)", brm_path, why);
        }
        if (scd.cartridge.id) {
            int size = scd.cartridge.mask + 1;
            c = crc_of(scd.cartridge.area, size);
            if (c != cart_brm_crc && !memcmp(scd.cartridge.area + size - 0x20, brm_format + 0x20, 0x20)) {
                make_dir(cfg.save_dir);
                if (write_file(cart_brm_path, scd.cartridge.area, size)) cart_brm_crc = c;
                plat_log("saves: %s written (%s)", cart_brm_path, why);
            }
        }
    }
}

/* ------------------------------------------------------------ save states */

static void state_path(char *out, size_t n, int slot)
{
    char base[96], file[128];
    save_base(base, sizeof base);
    snprintf(file, sizeof file, "%s.st%d", base, slot);
    path_join(out, n, cfg.state_dir, file);
}

static int state_exists(int slot)
{
    char path[EMU_PATH];
    state_path(path, sizeof path, slot);
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static int save_state(int slot)
{
    char path[EMU_PATH];
    state_path(path, sizeof path, slot);
    int len = state_save(state_buf);
    make_dir(cfg.state_dir);
    int ok = len > 0 && write_file(path, state_buf, len);
    plat_log("state: saved %s, %d bytes%s", path, len, ok ? "" : " - FAILED");
    return ok;
}

static int load_state(int slot)
{
    char path[EMU_PATH];
    state_path(path, sizeof path, slot);
    int n = read_file(path, state_buf, STATE_SIZE);
    int ok = n > 0 && state_load(state_buf) > 0;
    plat_log("state: load %s, %d bytes: %s", path, n, ok ? "ok" : "FAILED");
    return ok;
}

/* ------------------------------------------------------------ picture */

static int frame_w(void) { return bitmap.viewport.w + 2 * bitmap.viewport.x; }
static int frame_h(void) { return bitmap.viewport.h + 2 * bitmap.viewport.y; }

static void present(void)
{
    plat_present((const uint16_t *)bitmap.data, frame_w(), frame_h(), bitmap.pitch, cfg.picture, handheld);
}

static void capture(void)
{
    overlay_capture((const uint16_t *)bitmap.data, frame_w(), frame_h(), bitmap.pitch, cfg.picture, handheld);
}

/* ------------------------------------------------------------ in-game menu */

static void wait_release(uint32_t mask)
{
    for (int i = 0; i < 200; i++) {
        plat_read_pads(pads);
        if (!(pads[0].buttons & mask)) break;
        plat_sleep_us(10000);
    }
}

/* Switches the TV signal and asks to keep it: if A isn't pressed within ten
 * seconds (say the TV shows nothing), it goes back on its own. */
static void switch_tv_signal(int pal)
{
    int was = plat_video_is_pal();
    plat_video_set_pal(pal);
    if (!pal) {
        if (cfg.save_setting) cfg.save_setting("video", "own");
        cfg.video_pal = 0;
        return;
    }
    int held = 1;
    for (uint64_t start = plat_time_us(), now = start; now - start < 10000000u; now = plat_time_us()) {
        char line[48];
        snprintf(line, sizeof line, "Press A to keep it (%d)", 10 - (int)((now - start) / 1000000u));
        const char *items[2] = {"Can you see this?", line};
        overlay_draw_menu("PAL 50 Hz picture", items, 2, -1, "B: go back");
        plat_show(overlay_screen());
        plat_sleep_us(30000);
        plat_read_pads(pads);
        if (!(pads[0].buttons & PAD_A)) held = 0;
        else if (!held) {
            if (cfg.save_setting) cfg.save_setting("video", "pal50");
            cfg.video_pal = 1;
            plat_log("tv: PAL 50 Hz kept");
            return;
        }
        if (pads[0].buttons & PAD_B) break;
    }
    plat_log("tv: PAL 50 Hz not confirmed, going back");
    plat_video_set_pal(was);
    if (cfg.video_pal == 2 && cfg.save_setting) cfg.save_setting("video", "own");
    cfg.video_pal = was;
}

void emu_quit(void)
{
    flush_saves("quit");
    plat_audio_stop();
    plat_log("quit after %lu frames", frames);
    plat_video_stop();
    plat_back_to_menu();
}

static void ingame_menu(void)
{
    enum { M_RESUME, M_SAVE, M_LOAD, M_PICTURE, M_TV, M_RESET, M_QUIT, M_COUNT };
    int sel = 0, slot = cfg.state_slot >= 0 && cfg.state_slot <= 9 ? cfg.state_slot : 0;
    char message[48] = "";
    plat_audio_pause(1);
    flush_saves("menu");
    capture();
    uint32_t prev = PAD_BACK | PAD_A | PAD_B | PAD_START, held_since = 0;

    for (;;) {
        char save_line[48], load_line[48], pic_line[48], hint[48];
        snprintf(save_line, sizeof save_line, "Save state      < slot %d >", slot);
        snprintf(load_line, sizeof load_line, "Load state      < slot %d >%s", slot,
                 state_exists(slot) ? "" : " empty");
        snprintf(pic_line, sizeof pic_line, "Picture: %s", cfg.picture == SCREEN_PIC_PIXEL ? "pixel perfect" : "like a TV");
        const char *tv_line = !plat_video_pal_possible() ? "TV signal: console's own"
                            : plat_video_is_pal() ? "TV signal: PAL 50 Hz" : "TV signal: console's own";
        const char *items[M_COUNT] = {"Back to the game", save_line, load_line, pic_line, tv_line,
                                      "Reset the console", "Quit to the game list"};
        snprintf(hint, sizeof hint, "%s", message[0] ? message : "A choose   B back");
        overlay_draw_menu(cfg.name, items, M_COUNT, sel, hint);
        plat_show(overlay_screen());

        plat_sleep_us(16000);
        plat_read_pads(pads);
        uint32_t b = pads[0].buttons;
        if (pads[0].ly < -16000) b |= PAD_UP;
        if (pads[0].ly > 16000) b |= PAD_DOWN;
        if (pads[0].lx < -16000) b |= PAD_LEFT;
        if (pads[0].lx > 16000) b |= PAD_RIGHT;
        uint32_t pressed = b & ~prev;
        uint32_t now = (uint32_t)(plat_time_us() / 1000);
        const uint32_t rep = PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT;
        if (b & rep) {                               /* repeat while held */
            if (!(prev & rep)) held_since = now;
            else if (now - held_since > 350) { pressed |= b & rep; held_since += 90; }
        }
        prev = b;
        if (pressed & PAD_UP)   { sel = (sel + M_COUNT - 1) % M_COUNT; message[0] = 0; }
        if (pressed & PAD_DOWN) { sel = (sel + 1) % M_COUNT; message[0] = 0; }
        if ((sel == M_SAVE || sel == M_LOAD) && (pressed & (PAD_LEFT | PAD_RIGHT))) {
            slot = (slot + ((pressed & PAD_RIGHT) ? 1 : 9)) % 10;
            message[0] = 0;
        }
        if (pressed & (PAD_B | PAD_BACK)) break;
        if (pressed & PAD_A) {
            if (sel == M_RESUME) break;
            if (sel == M_SAVE) {
                int ok = save_state(slot);
                snprintf(message, sizeof message, ok ? "Saved in slot %d" : "Couldn't save in slot %d", slot);
                cfg.state_slot = slot;
                if (ok && cfg.save_setting) { char v[8]; snprintf(v, sizeof v, "%d", slot); cfg.save_setting("state_slot", v); }
                continue;
            }
            if (sel == M_LOAD) {
                if (!state_exists(slot)) { snprintf(message, sizeof message, "Slot %d is empty", slot); continue; }
                if (load_state(slot)) {
                    cfg.state_slot = slot;
                    break;
                }
                snprintf(message, sizeof message, "Couldn't load slot %d", slot);
                continue;
            }
            if (sel == M_PICTURE) {
                cfg.picture = cfg.picture == SCREEN_PIC_PIXEL ? SCREEN_PIC_TV : SCREEN_PIC_PIXEL;
                if (cfg.save_setting) cfg.save_setting("picture", cfg.picture == SCREEN_PIC_PIXEL ? "pixel" : "tv");
                capture();
                continue;
            }
            if (sel == M_TV && plat_video_pal_possible()) {
                switch_tv_signal(!plat_video_is_pal());
                continue;
            }
            if (sel == M_RESET) {
                plat_log("reset");
                system_reset();
                break;
            }
            if (sel == M_QUIT) emu_quit();
        }
    }
    wait_release(PAD_A | PAD_B | PAD_BACK | PAD_START);
    plat_audio_pause(0);
}

/* ------------------------------------------------------------ the frame loop */

static void run_frame(int skip)
{
    if (system_hw == SYSTEM_MCD) system_frame_scd(skip);
    else if ((system_hw & SYSTEM_PBC) == SYSTEM_MD) system_frame_gen(skip);
    else system_frame_sms(skip);
}

static double frame_rate(void)
{
    double clock = vdp_pal ? 53203424.0 : 53693175.0;
    return clock / (3420.0 * (vdp_pal ? 313 : 262));
}

static void crash_info(void)
{
    plat_log("  game: %s, %s, frame %lu, 68k pc %08X", cfg.name, system_name(), frames,
             m68k_get_reg(M68K_REG_PC));
}

/* Shown after the emulator crashed: stays up until A or Back is pressed. */
static void crash_screen(void)
{
    static const char *const lines[] = {"Details: end of sega-xbox.log", "in the Sega Xbox folder."};
    capture();
    overlay_draw_menu("The emulator crashed", lines, 2, -1, "A: back to the game list");
    plat_show(overlay_screen());
    for (int held = 1;;) {
        plat_read_pads(pads);
        int down = 0;
        for (int i = 0; i < 4; i++) down |= pads[i].buttons & (PAD_A | PAD_BACK);
        if (!down) held = 0;
        else if (!held) break;
        plat_sleep_us(20000);
    }
}

static void run_loop(void *arg)
{
    (void)arg;
    uint64_t next = plat_time_us();
    double period = 1000000.0 / frame_rate();
    uint32_t prev_buttons = PAD_BACK;
    int skipped = 0;
    /* statistics for the log */
    uint64_t busy_us = 0, busy_max = 0;
    unsigned long stat_frames = 0, stat_skips = 0, stat_low = 0, next_stat = 600;

    for (;;) {
        npads = plat_read_pads(pads);
        uint32_t b = pads[0].buttons;
        if ((b & PAD_BACK) && !(prev_buttons & PAD_BACK)) {
            ingame_menu();
            next = plat_time_us();
            b = pads[0].buttons;
        }
        prev_buttons = b;

        /* a second in and the sound chip hasn't taken anything: time by the
         * clock instead (the game plays silently rather than at 10 fps) */
        if (audio_clock && frames == 60 && plat_audio_taken() == 0) {
            audio_clock = 0;
            next = plat_time_us();
            plat_log("sound: not playing after a second, timing by the clock instead");
        }

        /* behind with the sound: don't draw this frame */
        int skip = 0;
        if (audio_clock && frames > 120 && !skipped && plat_audio_queued() < AUDIO_LOW) {
            skip = 1;
            stat_skips++;
        }
        if (audio_clock && frames > 120 && plat_audio_queued() == 0) stat_low++;

        uint64_t t0 = plat_time_us();
        run_frame(skip);
        if (audio_rate) {
            int n = audio_update(sound_buf);
            if (n > 0) plat_audio_push(sound_buf, n);
        }
        if (!skip) present();
        skipped = skip;
        frames++;
        uint64_t t1 = plat_time_us();
        busy_us += t1 - t0;
        if (t1 - t0 > busy_max) busy_max = t1 - t0;
        stat_frames++;

        /* (whole numbers only: the Xbox C library's printf has no %f) */
        if (frames == 1) plat_log("first frame: %dx%d, %s, %s %s, %u.%03u fps", frame_w(), frame_h(), system_name(),
                                  region_name(), vdp_pal ? "PAL" : "NTSC", (unsigned)frame_rate(),
                                  (unsigned)(frame_rate() * 1000) % 1000);
        if (frames == next_stat) {
            unsigned long avg = (unsigned long)(busy_us / stat_frames / 100), max = (unsigned long)(busy_max / 100);
            plat_log("frames %lu: %lu.%lu ms a frame (max %lu.%lu, %lu.%lu allowed), %lu not drawn, "
                     "sound ran dry %lu times, queue %d",
                     frames, avg / 10, avg % 10, max / 10, max % 10, (unsigned long)(period / 1000),
                     (unsigned long)(period / 100) % 10, stat_skips, stat_low,
                     audio_clock ? plat_audio_queued() : -1);
            busy_us = busy_max = 0;
            stat_frames = stat_skips = stat_low = 0;
            next_stat += frames < 7200 ? 600 : 3600;
        }
        if (frames % 300 == 0) flush_saves("timer");

        /* PAL 50 Hz chosen in Settings: try it a second in, and ask */
        if (cfg.video_pal == 2 && vdp_pal && frames == 50 && plat_video_pal_possible()) {
            plat_audio_pause(1);
            capture();
            switch_tv_signal(1);
            plat_audio_pause(0);
            next = plat_time_us();
        }

        /* wait for this frame's time */
        if (audio_clock) {
            uint64_t start = plat_time_us();
            while (plat_audio_queued() > AUDIO_HIGH && plat_time_us() - start < 100000) plat_idle_ms(1);
        } else {
            next += (uint64_t)period;
            uint64_t now = plat_time_us();
            if (now < next) plat_sleep_us((uint32_t)(next - now));
            else if (now - next > 200000) next = now;
        }
    }
}

void emu_run(const emu_config *c, char *why, int why_size)
{
    cfg = *c;
    why[0] = 0;
    plat_log("emu_run: %s (%s)", cfg.name, cfg.path);
    set_defaults();
    set_bios_paths();

    memset(&bitmap, 0, sizeof bitmap);
    bitmap.width = 720;
    bitmap.height = 576;
    bitmap.pitch = 720 * 2;
    bitmap.data = (uint8 *)frame_buf;
    bitmap.viewport.changed = 3;

    if (!load_rom(cfg.path)) {
        if (cdd.loaded || romtype == SYSTEM_MCD || system_hw == SYSTEM_MCD) {
            const char *r = region_code == REGION_USA ? "USA" : region_code == REGION_EUROPE ? "Europe" : "Japan";
            snprintf(why, why_size, "No Mega-CD BIOS for %s found", r);
        } else {
            snprintf(why, why_size, "The game file couldn't be read");
        }
        plat_log("load: %s - %s", cfg.path, why);
        return;
    }
    handheld = system_hw == SYSTEM_GG || system_hw == SYSTEM_GGMS;
    plat_log("load: %s, %s, region %s (%s), %u KB", system_name(), rominfo.international[0] > ' ' ?
             rominfo.international : rominfo.domestic, region_name(), vdp_pal ? "PAL" : "NTSC",
             (unsigned)(cart.romsize / 1024));

    audio_rate = cfg.no_sound ? 0 : plat_audio_start();
    audio_clock = audio_rate != 0;
    audio_init(audio_rate ? audio_rate : 48000, 0);
    system_init();
    load_saves();
    system_reset();
    plat_log("pads: %s, sound %s", cfg.pad == 1 ? "3 button" : cfg.pad == 2 ? "6 button" : "automatic",
             audio_rate ? "on" : "off");

    plat_video_start(cfg.video_pal == 1 && vdp_pal);
    if (plat_guarded("emulator", run_loop, NULL, crash_info) != 0) {
        plat_audio_stop();
        crash_screen();
        flush_saves("crash");
        plat_back_to_menu();
    }
}
