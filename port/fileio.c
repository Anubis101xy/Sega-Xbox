/* load_archive() for the Genesis Plus GX core: reads a game file, or the
 * game inside a .zip (zip.c), into the core's ROM buffer. */
#include "shared.h"
#include "zipinfo.h"

static void last3(char *extension, const char *name)
{
    if (!extension) return;
    size_t n = strlen(name);
    const char *e = n >= 3 ? name + n - 3 : name;
    memcpy(extension, e, strlen(e) + 1);
}

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int load_archive(char *filename, unsigned char *buffer, int maxsize, char *extension)
{
    FILE *f = fopen(filename, "rb");
    if (!f) return 0;
    uint8_t sig[4] = {0};
    int got = (int)fread(sig, 1, 4, f);
    int size = 0;
    if (got == 4 && le32(sig) == 0x04034b50) {
        zip_entry z;
        if (zip_find(f, &z)) {
            size = zip_read(f, &z, buffer, maxsize);
            last3(extension, z.name);
        }
    } else {
        fseek(f, 0, SEEK_END);
        long len = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (len > maxsize) len = maxsize;
        size = len > 0 ? (int)fread(buffer, 1, len, f) : 0;
        last3(extension, filename);
    }
    fclose(f);
    return size;
}
