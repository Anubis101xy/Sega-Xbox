/* Reads .zip files with zlib's inflate (nxdk's zlib has no unzip code):
 * finds the game inside and unpacks it. */
#include "zipinfo.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <zlib.h>

/* nxdk builds zlib with Z_SOLO, which has no default memory functions:
 * without these, inflateInit fails on the Xbox (it works on a PC) */
static voidpf z_alloc(voidpf opaque, uInt items, uInt size) { (void)opaque; return calloc(items, size); }
static void z_free(voidpf opaque, voidpf address) { (void)opaque; free(address); }

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static const char *const rom_exts[] = {".md", ".gen", ".bin", ".smd", ".mdx", ".sms", ".gg", ".sg", ".sc", ".68k", NULL};

static int is_rom_name(const char *name)
{
    size_t n = strlen(name);
    for (int i = 0; rom_exts[i]; i++) {
        size_t k = strlen(rom_exts[i]);
        if (n > k) {
            int same = 1;
            for (size_t j = 0; j < k && same; j++)
                same = tolower((unsigned char)name[n - k + j]) == rom_exts[i][j];
            if (same) return 1;
        }
    }
    return 0;
}

int zip_find(FILE *f, zip_entry *out)
{
    /* the end record: the last 22 bytes (most zips), or before a comment of
     * up to 64K */
    static uint8_t tail[65535 + 22];
    if (fseek(f, 0, SEEK_END)) return 0;
    long size = ftell(f);
    if (size < 22) return 0;
    long cd_off = -1, entries = 0;
    for (int attempt = 0; attempt < 2 && cd_off < 0; attempt++) {
        long len = attempt == 0 ? 22 : (size < (long)sizeof tail ? size : (long)sizeof tail);
        fseek(f, size - len, SEEK_SET);
        if (fread(tail, 1, len, f) != (size_t)len) return 0;
        for (long i = len - 22; i >= 0; i--) {
            if (le32(tail + i) == 0x06054b50) {
                entries = le16(tail + i + 10);
                cd_off = le32(tail + i + 16);
                break;
            }
        }
    }
    if (cd_off < 0 || cd_off >= size) return 0;

    zip_entry first = {0}, pick = {0};
    long off = cd_off;
    for (long e = 0; e < entries && e < 4096; e++) {
        uint8_t h[46];
        fseek(f, off, SEEK_SET);
        if (fread(h, 1, 46, f) != 46 || le32(h) != 0x02014b50) break;
        zip_entry z;
        memset(&z, 0, sizeof z);
        z.method = le16(h + 10);
        z.csize = le32(h + 20);
        z.usize = le32(h + 24);
        int nlen = le16(h + 28), xlen = le16(h + 30), clen = le16(h + 32);
        z.local = le32(h + 42);
        int keep = nlen < (int)sizeof z.name - 1 ? nlen : (int)sizeof z.name - 1;
        if (fread(z.name, 1, keep, f) != (size_t)keep) break;
        z.name[keep] = 0;
        off += 46 + nlen + xlen + clen;
        size_t ln = strlen(z.name);
        if (!ln || z.name[ln - 1] == '/') continue;          /* a folder */
        if (!first.name[0]) first = z;
        if (is_rom_name(z.name)) { pick = z; break; }
    }
    if (!pick.name[0]) pick = first;
    if (!pick.name[0]) return 0;
    *out = pick;
    return 1;
}

int zip_read(FILE *f, const zip_entry *z, unsigned char *buffer, int maxsize)
{
    uint8_t h[30];
    fseek(f, z->local, SEEK_SET);
    if (fread(h, 1, 30, f) != 30 || le32(h) != 0x04034b50) return 0;
    fseek(f, z->local + 30 + le16(h + 26) + le16(h + 28), SEEK_SET);
    uint32_t want = z->usize < (uint32_t)maxsize ? z->usize : (uint32_t)maxsize;

    if (z->method == 0) {
        return (int)fread(buffer, 1, want, f);
    }
    if (z->method != 8) return 0;

    z_stream s;
    memset(&s, 0, sizeof s);
    s.zalloc = z_alloc;
    s.zfree = z_free;
    if (inflateInit2(&s, -MAX_WBITS) != Z_OK) return 0;
    static uint8_t in[32768];
    uint32_t left = z->csize;
    s.next_out = buffer;
    s.avail_out = want;
    int ret = Z_OK;
    while (s.avail_out && ret != Z_STREAM_END) {
        if (!s.avail_in) {
            uint32_t n = left < sizeof in ? left : (uint32_t)sizeof in;
            if (!n) break;
            if (fread(in, 1, n, f) != n) break;
            left -= n;
            s.next_in = in;
            s.avail_in = n;
        }
        ret = inflate(&s, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END) break;
    }
    int got = (int)(want - s.avail_out);
    inflateEnd(&s);
    return got;
}
