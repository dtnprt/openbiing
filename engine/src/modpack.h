/* A mod in one file: a ZIP archive named *.biingmod in game/mods, with the same paths inside as the mods folder
 * (images/NNNN.png). One file is easier to copy to a phone or handheld than a folder of pictures. Entries may be
 * stored or deflated (any ZIP tool's default); ZIP64, encryption and multi-part archives are not read. Written from
 * the ZIP application note and RFC 1951; no library and no SDL needed. */
#ifndef BIING_MODPACK_H
#define BIING_MODPACK_H

#include <stddef.h>
#include <stdint.h>

#define MODPACK_EXT ".biingmod"

typedef struct ModPack ModPack;

/* Reads the archive's table of contents; NULL with a message in stderr when it is not a ZIP file this can read. */
ModPack *modpack_open(const char *path);
void modpack_close(ModPack *p);
/* Whether the archive has an entry of that name (exact, '/' between folders). */
int modpack_has(const ModPack *p, const char *name);
/* The entry's bytes in a malloc'd buffer (the caller frees it) and their count; NULL when it is missing or broken
 * (a broken one is reported in stderr). */
uint8_t *modpack_read(ModPack *p, const char *name, size_t *size);

/* RFC 1951 raw deflate data into exactly out_size bytes: 0, or -1 when the data is broken or does not fill out. */
int modpack_inflate(const uint8_t *in, size_t in_size, uint8_t *out, size_t out_size);

#endif
