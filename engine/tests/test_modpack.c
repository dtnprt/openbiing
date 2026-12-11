/* Mod files (modpack.h): inflate and the ZIP table of contents, on synthetic data only. The deflate streams were
 * made from the texts below with zlib (raw deflate, level 9). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "modpack.h"
#include "zip_fixture.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

/* "hello hello hello, mods!", fixed Huffman codes */
static const uint8_t fixed_data[17] = {203, 72, 205, 201, 201, 87, 200, 64, 144, 58, 10, 185, 249, 41, 197, 138, 0};
/* 2000 bytes of "abcdefgh"[(i * i / 7) % 8], dynamic Huffman codes */
static const uint8_t dynamic_data[41] = {237, 201, 193, 13, 0, 32, 12, 195, 192, 89, 147, 134, 210, 253, 39, 0, 198,
                                         64, 178, 253, 60, 73, 174, 244, 56, 219, 75, 119, 239, 120, 58, 101, 189, 48,
                                         12, 195, 48, 12, 251, 192, 14};

int main(int argc, char **argv) {
    CHECK(argc == 2);
    const char *hello = "hello hello hello, mods!";
    static uint8_t pattern[2000], out[2000];
    for (int i = 0; i < 2000; i++) pattern[i] = (uint8_t)"abcdefgh"[(i * i / 7) % 8];

    /* inflate: fixed and dynamic codes, a stored block; wrong sizes and cut data fail */
    CHECK(!modpack_inflate(fixed_data, sizeof fixed_data, out, strlen(hello)) && !memcmp(out, hello, strlen(hello)));
    CHECK(!modpack_inflate(dynamic_data, sizeof dynamic_data, out, 2000) && !memcmp(out, pattern, 2000));
    CHECK(modpack_inflate(dynamic_data, sizeof dynamic_data, out, 1999) == -1);
    CHECK(modpack_inflate(dynamic_data, sizeof dynamic_data, out, 2001) == -1);
    CHECK(modpack_inflate(dynamic_data, 20, out, 2000) == -1);
    const uint8_t stored[] = {1, 3, 0, 0xFC, 0xFF, 'a', 'b', 'c'};
    CHECK(!modpack_inflate(stored, sizeof stored, out, 3) && !memcmp(out, "abc", 3));
    const uint8_t bad_stored[] = {1, 3, 0, 0xFC, 0xFE, 'a', 'b', 'c'};
    CHECK(modpack_inflate(bad_stored, sizeof bad_stored, out, 3) == -1);

    /* an archive with a stored and a deflated entry and a comment */
    char path[1200];
    snprintf(path, sizeof path, "%s.biingmod", argv[1]);
    ZipFixtureEntry e[3] = {
        {"mod.txt", (const uint8_t *)hello, (uint32_t)strlen(hello), (uint32_t)strlen(hello),
         zip_fixture_crc((const uint8_t *)hello, strlen(hello)), 0},
        {"images/0007.png", dynamic_data, sizeof dynamic_data, 2000, zip_fixture_crc(pattern, 2000), 8},
        {"images/0008.png", dynamic_data, sizeof dynamic_data, 2000, 12345, 8}, /* a wrong checksum */
    };
    CHECK(!zip_fixture_write(path, e, 3, "a comment"));
    ModPack *p = modpack_open(path);
    CHECK(p);
    CHECK(modpack_has(p, "mod.txt") && modpack_has(p, "images/0007.png") && !modpack_has(p, "images/0009.png"));
    size_t n = 0;
    uint8_t *data = modpack_read(p, "mod.txt", &n);
    CHECK(data && n == strlen(hello) && !memcmp(data, hello, n));
    free(data);
    data = modpack_read(p, "images/0007.png", &n);
    CHECK(data && n == 2000 && !memcmp(data, pattern, 2000));
    free(data);
    CHECK(!modpack_read(p, "images/0008.png", &n));
    CHECK(!modpack_read(p, "images/0009.png", &n));
    modpack_close(p);

    /* not an archive */
    FILE *f = fopen(path, "wb");
    CHECK(f && fputs("this is not a zip file at all, just text", f) >= 0 && !fclose(f));
    CHECK(!modpack_open(path));
    remove(path);
    CHECK(!modpack_open(path));
    return 0;
}
