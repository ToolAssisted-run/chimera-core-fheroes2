/* vfs.h - the files of the machine fheroes2 runs in (vfs.cpp). */
#ifndef H2_VFS_H
#define H2_VFS_H

#include <stdio.h>

#include "h2-driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the C library's fopen, which the link wraps (seams.c): what Chimera mounted
 * for the project is opened with it */
FILE *__real_fopen(const char *path, const char *mode);

/* the machine's files, made from the project at Init: 0 with a reason in err
 * (a key of the language tables) when the game cannot have its data */
int h2vfs_init(const struct h2_settings *s, char *err, int errsize);

/* fopen for the game's paths: handled is 1 when the path is the machine's (and
 * the result, NULL or a stream, is the answer), 0 when it is for the host's
 * mounted files (slots, settings and the rest) */
FILE *h2vfs_fopen(const char *path, const char *mode, int *handled);

#ifdef __cplusplus
}
#endif

#endif
