#include "cosmo/save_slots.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Save test failed at %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    char dir[96], path[128];
    SDL_snprintf(dir, sizeof dir, "cosmo-save-test-%llu",
                 (unsigned long long)SDL_GetPerformanceCounter());
    CHECK(SDL_CreateDirectory(dir));
    CosmoSaveInfo info;
    CosmoSaveState state = {4, 1234567890u, 12, 8, 9, 3, 0, 1, 2, 1};
    CHECK(cosmo_save_read(dir, "COSMO1", 'A', &info) == COSMO_SAVE_EMPTY);
    CHECK(cosmo_save_write(dir, "COSMO1", 'A', &state));
    CHECK(cosmo_save_read(dir, "COSMO1", 'A', &info) == COSMO_SAVE_VALID);
    CHECK(info.state.score == state.score && info.state.level == 8 && info.state.stars == 12);
    CHECK(info.state.pounce_hint == state.pounce_hint);
    CHECK(cosmo_save_read(dir, "COSMO2", 'A', &info) == COSMO_SAVE_EMPTY);
    CHECK(cosmo_save_read(dir, "COSMO1", '1', &info) == COSMO_SAVE_EMPTY);
    CHECK(cosmo_save_write(dir, "COSMO1", '1', &state));
    state.score = 999;
    state.level = 9;
    CHECK(cosmo_save_write(dir, "COSMO1", 'A', &state));
    CHECK(cosmo_save_read(dir, "COSMO1", 'A', &info) == COSMO_SAVE_VALID);
    CHECK(info.state.score == 999 && info.state.level == 9);
    CHECK(cosmo_save_read(dir, "COSMO1", '1', &info) == COSMO_SAVE_VALID);
    CHECK(info.state.score == 1234567890u && info.state.level == 8);
    /* Known legacy bytes, including a 32-bit score and little-endian checksum. */
    const unsigned char legacy[24] = {
        4,0, 0x78,0x56,0x34,0x12, 12,0, 8,0, 9,0, 3,0,
        0,0, 1,0, 2,0, 1,0, 36,0
    };
    SDL_snprintf(path, sizeof path, "%s/COSMO1.SV9", dir);
    CHECK(SDL_SaveFile(path, legacy, sizeof legacy));
    CHECK(cosmo_save_read(dir, "COSMO1", '9', &info) == COSMO_SAVE_VALID);
    CHECK(info.state.score == 0x12345678u && info.state.level == 8);
    CHECK(SDL_SaveFile(path, legacy, 23));
    CHECK(cosmo_save_read(dir, "COSMO1", '9', &info) == COSMO_SAVE_INVALID);
    CHECK(SDL_SaveFile(path, legacy + 1, 23));
    CHECK(cosmo_save_read(dir, "COSMO1", '9', &info) == COSMO_SAVE_INVALID);
    CHECK(SDL_RemovePath(path));
    SDL_snprintf(path, sizeof path, "%s/COSMO1.SV1", dir);
    CHECK(SDL_RemovePath(path));
    SDL_snprintf(path, sizeof path, "%s/COSMO1.SVA", dir);
    CHECK(SDL_RemovePath(path));
    CHECK(SDL_RemovePath(dir));
    puts("save slot tests passed");
    return 0;
}
