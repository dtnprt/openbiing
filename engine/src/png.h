/* A PNG writer for the asset export: 8-bit palette or RGBA pictures, uncompressed (stored deflate blocks), so no
 * library is needed. Written from the PNG and zlib specifications. */
#ifndef BIING_PNG_H
#define BIING_PNG_H

#include <stdint.h>

/* Colour indices with a palette of 256 RGB triples; transparent = the index shown through, or -1. 0 or -1. */
int png_write_indexed(const char *path, int w, int h, const uint8_t *px, const uint8_t pal[768], int transparent);
/* w * h pixels of R, G, B, A bytes. 0 or -1. */
int png_write_rgba(const char *path, int w, int h, const uint8_t *rgba);

#endif
