/* biing-export <BIING!-dir> <new folder>: the game's graphics as PNG (export.h). */
#include <stdio.h>

#include "export.h"

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <BIING!-dir> <new or empty folder>\n", argv[0]);
        return 2;
    }
    ExportCount n;
    if (export_assets(argv[1], argv[2], &n)) return 2;
    printf("%d images, %d sprites, %d pictures, %d animation frames, %d fonts, %d failed -> %s\n", n.images,
           n.sprites, n.pictures, n.frames, n.fonts, n.failed, argv[2]);
    printf("These are your game's files: keep them to yourself and out of version control.\n");
    return n.failed ? 1 : 0;
}
