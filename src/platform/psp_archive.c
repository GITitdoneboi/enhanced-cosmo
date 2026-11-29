/* PSP-only read-through cache for the user's immutable STN/VOL game archives.
 * The generated game code still uses the standard FILE API. Memory streams
 * keep individual file positions independent, including nested entry reads.
 * Saves, mod overrides and all write modes use ordinary filesystem I/O. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { CACHE_SLOTS = 6, CACHE_LIMIT = 8 * 1024 * 1024 };
static struct archive {
    char *path;
    unsigned char *bytes;
    size_t size;
} archives[CACHE_SLOTS];
static size_t cached_bytes;

static int is_archive(const char *path)
{
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    return strlen(name) == 10 && !strncasecmp(name, "COSMO", 5) &&
           name[5] >= '1' && name[5] <= '3' && name[6] == '.' &&
           (!strcasecmp(name + 7, "STN") || !strcasecmp(name + 7, "VOL"));
}

FILE *cosmo_psp_fopen(const char *path, const char *mode)
{
    if (!path || !mode || (strcmp(mode, "rb") && strcmp(mode, "r")) ||
        !is_archive(path)) return fopen(path, mode);

    struct archive *slot = NULL;
    for (unsigned i = 0; i < CACHE_SLOTS; ++i) {
        if (archives[i].path && !strcmp(archives[i].path, path)) {
            FILE *stream = fmemopen(archives[i].bytes, archives[i].size, "rb");
            return stream ? stream : fopen(path, mode);
        }
        if (!slot && !archives[i].path) slot = &archives[i];
    }
    if (!slot) return fopen(path, mode);

    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    long size;
    if (fseek(fp, 0, SEEK_END) != 0 || (size = ftell(fp)) <= 0 ||
        (size_t)size > CACHE_LIMIT - cached_bytes || fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return fopen(path, mode);
    }
    unsigned char *bytes = malloc((size_t)size);
    char *key = malloc(strlen(path) + 1);
    if (!bytes || !key || fread(bytes, 1, (size_t)size, fp) != (size_t)size) {
        free(bytes);
        free(key);
        fclose(fp);
        return fopen(path, mode);
    }
    fclose(fp);
    FILE *stream = fmemopen(bytes, (size_t)size, "rb");
    if (!stream) {
        free(bytes);
        free(key);
        return fopen(path, mode);
    }
    strcpy(key, path);
    slot->path = key;
    slot->bytes = bytes;
    slot->size = (size_t)size;
    cached_bytes += (size_t)size;
    return stream;
}
