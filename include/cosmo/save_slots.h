#ifndef COSMO_SAVE_SLOTS_H
#define COSMO_SAVE_SLOTS_H
#include <stdint.h>

/* Same 24-byte DOS-compatible state as COSMOx.SV1 through SV9. */
typedef struct CosmoSaveState {
    uint16_t health;
    uint32_t score;
    uint16_t stars, level, bombs, health_cells, used_cheat;
    uint16_t bomb_hint, pounce_hint, health_hint;
} CosmoSaveState;

enum { COSMO_SAVE_EMPTY, COSMO_SAVE_VALID, COSMO_SAVE_INVALID };

typedef struct CosmoSaveInfo {
    CosmoSaveState state;
    int status;
    int64_t modified_time;
    char date[20];
} CosmoSaveInfo;

/* A = autosave, T = temporary level-start snapshot, 1-9 = manual slots. */
int cosmo_save_read(const char *dir, const char *base, char slot, CosmoSaveInfo *info);
int cosmo_save_write(const char *dir, const char *base, char slot, const CosmoSaveState *state);
#endif
