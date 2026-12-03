#include "png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STORED_MAX 65535u

static uint32_t crc32_of(const uint8_t *p, size_t n) {
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1;
            table[i] = c;
        }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = table[(c ^ p[i]) & 255] ^ c >> 8;
    return c ^ 0xFFFFFFFFu;
}

static void be32_put(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v;
}

/* a chunk whose type and data are already at buf + 4; buf has 4 bytes before and after them */
static int chunk(FILE *f, uint8_t *buf, size_t n) {
    be32_put(buf, (uint32_t)n);
    be32_put(buf + 8 + n, crc32_of(buf + 4, n + 4));
    return fwrite(buf, 1, n + 12, f) == n + 12 ? 0 : -1;
}

static int small_chunk(FILE *f, const char *type, const uint8_t *data, size_t n) {
    uint8_t buf[768 + 12];
    memcpy(buf + 4, type, 4);
    if (n) memcpy(buf + 8, data, n);
    return chunk(f, buf, n);
}

/* IDAT: a zlib stream of stored blocks over the rows, each led by filter byte 0 */
static int image_data(FILE *f, int w, int h, int bytes, const uint8_t *px) {
    size_t row = (size_t)w * (size_t)bytes, raw = (row + 1) * (size_t)h;
    size_t blocks = raw / STORED_MAX + 1, n = 2 + raw + 5 * blocks + 4;
    uint8_t *plain = malloc(raw ? raw : 1), *buf = malloc(n + 12);
    if (!plain || !buf) {
        free(plain), free(buf);
        return -1;
    }
    for (int y = 0; y < h; y++) {
        plain[(size_t)y * (row + 1)] = 0;
        memcpy(plain + (size_t)y * (row + 1) + 1, px + (size_t)y * row, row);
    }
    uint8_t *o = buf + 8;
    memcpy(buf + 4, "IDAT", 4);
    *o++ = 0x78, *o++ = 0x01;
    uint32_t a = 1, b = 0;
    size_t at = 0;
    for (size_t k = 0; k < blocks; k++) {
        size_t len = raw - at < STORED_MAX ? raw - at : STORED_MAX;
        *o++ = k == blocks - 1; /* the final block, type stored */
        *o++ = (uint8_t)len, *o++ = (uint8_t)(len >> 8);
        *o++ = (uint8_t)~len, *o++ = (uint8_t)(~len >> 8);
        memcpy(o, plain + at, len);
        o += len;
        for (size_t i = 0; i < len; i++) a = (a + plain[at + i]) % 65521u, b = (b + a) % 65521u;
        at += len;
    }
    be32_put(o, b << 16 | a);
    int rc = chunk(f, buf, n);
    free(plain), free(buf);
    return rc;
}

static int write_png(const char *path, int w, int h, const uint8_t *px, const uint8_t *pal, int transparent) {
    if (w <= 0 || h <= 0) return -1;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    static const uint8_t magic[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    uint8_t head[13] = {0};
    be32_put(head, (uint32_t)w), be32_put(head + 4, (uint32_t)h);
    head[8] = 8, head[9] = pal ? 3 : 6; /* bit depth; palette or RGBA */
    int bad = fwrite(magic, 1, 8, f) != 8 || small_chunk(f, "IHDR", head, 13);
    if (pal) bad = bad || small_chunk(f, "PLTE", pal, 768);
    if (pal && transparent >= 0) {
        uint8_t alpha[256];
        memset(alpha, 255, sizeof alpha);
        alpha[transparent] = 0;
        bad = bad || small_chunk(f, "tRNS", alpha, (size_t)transparent + 1);
    }
    bad = bad || image_data(f, w, h, pal ? 1 : 4, px) || small_chunk(f, "IEND", NULL, 0);
    if (fclose(f)) bad = 1;
    return bad ? -1 : 0;
}

int png_write_indexed(const char *path, int w, int h, const uint8_t *px, const uint8_t pal[768], int transparent) {
    return write_png(path, w, h, px, pal, transparent);
}

int png_write_rgba(const char *path, int w, int h, const uint8_t *rgba) { return write_png(path, w, h, rgba, NULL, -1); }
