#include "cosmo/save_slots.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

enum { SAVE_BYTES = 24, SAVE_PATH = 1024 };

static int slot_path(char path[SAVE_PATH], const char *dir, const char *base, char slot)
{
    if ((slot < '1' || slot > '9') && slot != 'A' && slot != 'T') return 0;
    int n = snprintf(path, SAVE_PATH, "%s%s%s.SV%c", dir, *dir ? "/" : "", base, slot);
    return n > 0 && n < SAVE_PATH;
}

static uint16_t read16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((unsigned)p[1] << 8));
}

static void write16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static uint16_t checksum(const CosmoSaveState *s)
{
    return (uint16_t)(s->health + s->stars + s->level + s->bombs + s->health_cells);
}

int cosmo_save_read(const char *dir, const char *base, char slot, CosmoSaveInfo *info)
{
    char path[SAVE_PATH];
    SDL_PathInfo pi;
    size_t size;
    memset(info, 0, sizeof *info);
    if (!slot_path(path, dir, base, slot)) return info->status = COSMO_SAVE_INVALID;
    if (!SDL_GetPathInfo(path, &pi)) return info->status = COSMO_SAVE_EMPTY;
    if (pi.type != SDL_PATHTYPE_FILE || pi.size != SAVE_BYTES)
        return info->status = COSMO_SAVE_INVALID;
    uint8_t *bytes = SDL_LoadFile(path, &size);
    if (!bytes || size != SAVE_BYTES) {
        SDL_free(bytes);
        return info->status = COSMO_SAVE_INVALID;
    }
    CosmoSaveState *s = &info->state;
    s->health = read16(bytes);
    s->score = (uint32_t)read16(bytes + 2) | ((uint32_t)read16(bytes + 4) << 16);
    s->stars = read16(bytes + 6);
    s->level = read16(bytes + 8);
    s->bombs = read16(bytes + 10);
    s->health_cells = read16(bytes + 12);
    s->used_cheat = read16(bytes + 14);
    s->bomb_hint = read16(bytes + 16);
    s->pounce_hint = read16(bytes + 18);
    s->health_hint = read16(bytes + 20);
    uint16_t stored = read16(bytes + 22);
    SDL_free(bytes);
    if (stored != checksum(s)) return info->status = COSMO_SAVE_INVALID;
    info->modified_time = pi.modify_time;
    SDL_DateTime date;
    if (pi.modify_time > 0 && SDL_TimeToDateTime(pi.modify_time, &date, true))
        SDL_snprintf(info->date, sizeof info->date, "%04d-%02d-%02d %02d:%02d",
                     date.year, date.month, date.day, date.hour, date.minute);
    return info->status = COSMO_SAVE_VALID;
}

int cosmo_save_write(const char *dir, const char *base, char slot, const CosmoSaveState *s)
{
    char path[SAVE_PATH], temp[SAVE_PATH + 32];
    uint8_t bytes[SAVE_BYTES];
    if (!slot_path(path, dir, base, slot)) return 0;
    write16(bytes, s->health);
    write16(bytes + 2, (uint16_t)s->score);
    write16(bytes + 4, (uint16_t)(s->score >> 16));
    write16(bytes + 6, s->stars);
    write16(bytes + 8, s->level);
    write16(bytes + 10, s->bombs);
    write16(bytes + 12, s->health_cells);
    write16(bytes + 14, s->used_cheat);
    write16(bytes + 16, s->bomb_hint);
    write16(bytes + 18, s->pounce_hint);
    write16(bytes + 20, s->health_hint);
    write16(bytes + 22, checksum(s));
    SDL_snprintf(temp, sizeof temp, "%s.%llu.tmp", path,
                 (unsigned long long)SDL_GetPerformanceCounter());
    /* Never truncate a good save until the new one has been written completely. */
    if (!SDL_SaveFile(temp, bytes, sizeof bytes) || !SDL_RenamePath(temp, path)) {
        SDL_RemovePath(temp);
        return 0;
    }
    return 1;
}
