#include "modpack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- inflate (RFC 1951) ------------------------------------------------------------------------------------ */

typedef struct {
    const uint8_t *in;
    size_t in_size, pos;
    uint32_t bits;
    int nbits;
    uint8_t *out;
    size_t out_size, len;
} Inflate;

/* the next n bits, least significant first; -1 past the end */
static int bits(Inflate *s, int n) {
    while (s->nbits < n) {
        if (s->pos >= s->in_size) return -1;
        s->bits |= (uint32_t)s->in[s->pos++] << s->nbits;
        s->nbits += 8;
    }
    int v = (int)(s->bits & ((1u << n) - 1));
    s->bits >>= n;
    s->nbits -= n;
    return v;
}

/* a canonical Huffman code: how many codes of each length, then the symbols in code order */
typedef struct {
    short count[16];
    short symbol[288];
} Huffman;

/* 0, or -1 for lengths that oversubscribe the code (an incomplete code is allowed, as zlib does for one distance) */
static int huffman_build(Huffman *h, const uint8_t *length, int n) {
    short offs[16];
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++) h->count[length[i]]++;
    if (h->count[0] == n) return 0;
    int left = 1;
    for (int len = 1; len < 16; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) return -1;
    }
    offs[1] = 0;
    for (int len = 1; len < 15; len++) offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (int i = 0; i < n; i++)
        if (length[i]) h->symbol[offs[length[i]]++] = (short)i;
    return 0;
}

static int decode(Inflate *s, const Huffman *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        int b = bits(s, 1);
        if (b < 0) return -1;
        code |= b;
        int count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static const short len_base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                   35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const short len_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const short dist_base[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
                                    1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const short dist_extra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

static int codes(Inflate *s, const Huffman *lit, const Huffman *dist) {
    for (;;) {
        int sym = decode(s, lit);
        if (sym < 0) return -1;
        if (sym < 256) {
            if (s->len >= s->out_size) return -1;
            s->out[s->len++] = (uint8_t)sym;
        } else if (sym == 256) {
            return 0;
        } else {
            sym -= 257;
            if (sym >= 29) return -1;
            int e = bits(s, len_extra[sym]);
            if (e < 0) return -1;
            size_t n = (size_t)(len_base[sym] + e);
            int d = decode(s, dist);
            if (d < 0 || d >= 30) return -1;
            e = bits(s, dist_extra[d]);
            if (e < 0) return -1;
            size_t back = (size_t)(dist_base[d] + e);
            if (back > s->len || n > s->out_size - s->len) return -1;
            for (size_t i = 0; i < n; i++, s->len++) s->out[s->len] = s->out[s->len - back];
        }
    }
}

static int stored(Inflate *s) {
    s->pos -= (size_t)(s->nbits / 8); /* whole bytes read ahead go back; the rest of the byte is dropped */
    s->bits = 0, s->nbits = 0;
    if (s->in_size - s->pos < 4) return -1;
    unsigned n = s->in[s->pos] | (unsigned)s->in[s->pos + 1] << 8;
    unsigned ncheck = s->in[s->pos + 2] | (unsigned)s->in[s->pos + 3] << 8;
    s->pos += 4;
    if (n != (~ncheck & 0xFFFFu) || n > s->in_size - s->pos || n > s->out_size - s->len) return -1;
    memcpy(s->out + s->len, s->in + s->pos, n);
    s->pos += n, s->len += n;
    return 0;
}

static int fixed(Inflate *s) {
    static Huffman lit, dist;
    static int built;
    if (!built) {
        uint8_t l[288];
        for (int i = 0; i < 288; i++) l[i] = (uint8_t)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
        huffman_build(&lit, l, 288);
        memset(l, 5, 30);
        huffman_build(&dist, l, 30);
        built = 1;
    }
    return codes(s, &lit, &dist);
}

static int dynamic(Inflate *s) {
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    int nlen = bits(s, 5), ndist = bits(s, 5), ncode = bits(s, 4);
    if (nlen < 0 || ndist < 0 || ncode < 0) return -1;
    nlen += 257, ndist += 1, ncode += 4;
    if (nlen > 286 || ndist > 30) return -1;
    uint8_t lengths[320] = {0};
    for (int i = 0; i < ncode; i++) {
        int b = bits(s, 3);
        if (b < 0) return -1;
        lengths[order[i]] = (uint8_t)b;
    }
    Huffman lencode, lit, dist;
    if (huffman_build(&lencode, lengths, 19)) return -1;
    memset(lengths, 0, sizeof lengths);
    for (int i = 0; i < nlen + ndist;) {
        int sym = decode(s, &lencode);
        if (sym < 0) return -1;
        if (sym < 16) {
            lengths[i++] = (uint8_t)sym;
            continue;
        }
        int repeat, value = 0;
        if (sym == 16) {
            if (!i) return -1;
            value = lengths[i - 1];
            repeat = bits(s, 2), repeat = repeat < 0 ? -1 : 3 + repeat;
        } else if (sym == 17) {
            repeat = bits(s, 3), repeat = repeat < 0 ? -1 : 3 + repeat;
        } else {
            repeat = bits(s, 7), repeat = repeat < 0 ? -1 : 11 + repeat;
        }
        if (repeat < 0 || i + repeat > nlen + ndist) return -1;
        while (repeat--) lengths[i++] = (uint8_t)value;
    }
    if (!lengths[256]) return -1; /* no end-of-block code */
    if (huffman_build(&lit, lengths, nlen) || huffman_build(&dist, lengths + nlen, ndist)) return -1;
    return codes(s, &lit, &dist);
}

int modpack_inflate(const uint8_t *in, size_t in_size, uint8_t *out, size_t out_size) {
    Inflate s = {in, in_size, 0, 0, 0, out, out_size, 0};
    int last;
    do {
        last = bits(&s, 1);
        int type = bits(&s, 2);
        if (last < 0 || type < 0) return -1;
        int err = type == 0 ? stored(&s) : type == 1 ? fixed(&s) : type == 2 ? dynamic(&s) : -1;
        if (err) return -1;
    } while (!last);
    return s.len == out_size ? 0 : -1;
}

/* ---- the archive ------------------------------------------------------------------------------------------- */

typedef struct {
    char *name;
    uint32_t crc, packed, size, header; /* header: the local header's offset */
    uint16_t method;
} Entry;

struct ModPack {
    FILE *f;
    char *path;
    Entry *entry;
    int n;
};

static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }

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

static int read_at(FILE *f, long at, void *buf, size_t n) {
    return fseek(f, at, SEEK_SET) || fread(buf, 1, n, f) != n ? -1 : 0;
}

static ModPack *fail(ModPack *p, const char *why) {
    fprintf(stderr, "[WARN] mod %s: %s\n", p->path, why);
    modpack_close(p);
    return NULL;
}

ModPack *modpack_open(const char *path) {
    ModPack *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->path = malloc(strlen(path) + 1);
    if (!p->path) return free(p), NULL;
    strcpy(p->path, path);
    p->f = fopen(path, "rb");
    if (!p->f) return fail(p, "cannot open");
    /* the end-of-central-directory record: in the last 22 bytes, or before a comment of up to 64 KiB */
    if (fseek(p->f, 0, SEEK_END)) return fail(p, "cannot read");
    long end = ftell(p->f);
    if (end < 22) return fail(p, "not a ZIP file");
    long from = end > 22 + 65535 ? end - 22 - 65535 : 0;
    size_t tail_n = (size_t)(end - from);
    uint8_t *tail = malloc(tail_n);
    if (!tail || read_at(p->f, from, tail, tail_n)) return free(tail), fail(p, "cannot read");
    long eocd = -1;
    for (long i = (long)tail_n - 22; i >= 0 && eocd < 0; i--)
        if (le32(tail + i) == 0x06054B50u && (size_t)i + 22 + le16(tail + i + 20) == tail_n) eocd = i;
    if (eocd < 0) return free(tail), fail(p, "not a ZIP file");
    const uint8_t *e = tail + eocd;
    uint32_t disks = le16(e + 4) | le16(e + 6), count = le16(e + 10), dir_size = le32(e + 12), dir_at = le32(e + 16);
    free(tail);
    if (disks) return fail(p, "a multi-part archive");
    if (count == 0xFFFF || dir_at == 0xFFFFFFFFu) return fail(p, "ZIP64 is not supported");
    if ((long)dir_at + (long)dir_size > end) return fail(p, "broken table of contents");
    uint8_t *dir = malloc(dir_size ? dir_size : 1);
    p->entry = calloc(count ? count : 1, sizeof *p->entry);
    if (!dir || !p->entry || read_at(p->f, (long)dir_at, dir, dir_size)) return free(dir), fail(p, "cannot read");
    size_t at = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (at + 46 > dir_size || le32(dir + at) != 0x02014B50u) return free(dir), fail(p, "broken table of contents");
        const uint8_t *c = dir + at;
        size_t name_n = le16(c + 28), more = name_n + le16(c + 30) + le16(c + 32);
        if (at + 46 + more > dir_size) return free(dir), fail(p, "broken table of contents");
        Entry *en = &p->entry[p->n];
        en->name = malloc(name_n + 1);
        if (!en->name) return free(dir), fail(p, "out of memory");
        memcpy(en->name, c + 46, name_n);
        en->name[name_n] = 0;
        en->method = (uint16_t)le16(c + 10);
        en->crc = le32(c + 16), en->packed = le32(c + 20), en->size = le32(c + 24), en->header = le32(c + 42);
        if (le16(c + 8) & 1) en->method = 0xFFFF; /* encrypted: refused when read */
        p->n++;
        at += 46 + more;
    }
    free(dir);
    return p;
}

void modpack_close(ModPack *p) {
    if (!p) return;
    if (p->f) fclose(p->f);
    for (int i = 0; i < p->n; i++) free(p->entry[i].name);
    free(p->entry);
    free(p->path);
    free(p);
}

static const Entry *find(const ModPack *p, const char *name) {
    for (int i = 0; p && i < p->n; i++)
        if (!strcmp(p->entry[i].name, name)) return &p->entry[i];
    return NULL;
}

int modpack_has(const ModPack *p, const char *name) { return find(p, name) != NULL; }

uint8_t *modpack_read(ModPack *p, const char *name, size_t *size) {
    const Entry *e = find(p, name);
    if (!e) return NULL;
    const char *why = NULL;
    uint8_t local[30], *packed = NULL, *out = NULL;
    if (e->method != 0 && e->method != 8) why = "packed in a way that is not supported (only stored or deflated)";
    else if (read_at(p->f, (long)e->header, local, 30) || le32(local) != 0x04034B50u) why = "broken entry";
    else if (!(out = malloc(e->size ? e->size : 1)) || !(packed = malloc(e->packed ? e->packed : 1))) why = "out of memory";
    else if (read_at(p->f, (long)e->header + 30 + (long)le16(local + 26) + (long)le16(local + 28), packed, e->packed))
        why = "cannot read";
    else if (e->method == 0 ? e->packed != e->size || (memcpy(out, packed, e->size), 0)
                            : modpack_inflate(packed, e->packed, out, e->size))
        why = "broken data";
    else if (crc32_of(out, e->size) != e->crc) why = "wrong checksum";
    free(packed);
    if (why) {
        fprintf(stderr, "[WARN] mod %s, %s: %s\n", p->path, name, why);
        free(out);
        return NULL;
    }
    *size = e->size;
    return out;
}
