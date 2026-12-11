/* Writes small ZIP archives for the tests (stored entries, or entries whose deflate data is given). */
#ifndef BIING_ZIP_FIXTURE_H
#define BIING_ZIP_FIXTURE_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    const uint8_t *data; /* as stored in the archive */
    uint32_t packed, size, crc;
    uint16_t method; /* 0 stored, 8 deflated */
} ZipFixtureEntry;

static uint32_t zip_fixture_crc(const uint8_t *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

static void zip_fixture_16(FILE *f, unsigned v) { fputc((int)(v & 255), f), fputc((int)(v >> 8 & 255), f); }
static void zip_fixture_32(FILE *f, uint32_t v) { zip_fixture_16(f, v & 0xFFFFu), zip_fixture_16(f, v >> 16); }

/* 0 or -1 */
static int zip_fixture_write(const char *path, const ZipFixtureEntry *e, int n, const char *comment) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    uint32_t at[16];
    for (int i = 0; i < n; i++) {
        at[i] = (uint32_t)ftell(f);
        zip_fixture_32(f, 0x04034B50u), zip_fixture_16(f, 20), zip_fixture_16(f, 0), zip_fixture_16(f, e[i].method);
        zip_fixture_32(f, 0), zip_fixture_32(f, e[i].crc), zip_fixture_32(f, e[i].packed), zip_fixture_32(f, e[i].size);
        zip_fixture_16(f, (unsigned)strlen(e[i].name)), zip_fixture_16(f, 3);
        fputs(e[i].name, f);
        fwrite("abc", 1, 3, f); /* an extra field, to be skipped */
        fwrite(e[i].data, 1, e[i].packed, f);
    }
    uint32_t dir = (uint32_t)ftell(f);
    for (int i = 0; i < n; i++) {
        zip_fixture_32(f, 0x02014B50u), zip_fixture_16(f, 20), zip_fixture_16(f, 20), zip_fixture_16(f, 0);
        zip_fixture_16(f, e[i].method), zip_fixture_32(f, 0), zip_fixture_32(f, e[i].crc);
        zip_fixture_32(f, e[i].packed), zip_fixture_32(f, e[i].size);
        zip_fixture_16(f, (unsigned)strlen(e[i].name)), zip_fixture_16(f, 0), zip_fixture_16(f, 0);
        zip_fixture_16(f, 0), zip_fixture_16(f, 0), zip_fixture_32(f, 0), zip_fixture_32(f, at[i]);
        fputs(e[i].name, f);
    }
    uint32_t end = (uint32_t)ftell(f);
    zip_fixture_32(f, 0x06054B50u), zip_fixture_16(f, 0), zip_fixture_16(f, 0);
    zip_fixture_16(f, (unsigned)n), zip_fixture_16(f, (unsigned)n), zip_fixture_32(f, end - dir), zip_fixture_32(f, dir);
    zip_fixture_16(f, (unsigned)strlen(comment)), fputs(comment, f);
    return fclose(f) ? -1 : 0;
}

#endif
