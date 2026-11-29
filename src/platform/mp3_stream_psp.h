#ifndef COSMO_MP3_STREAM_PSP_H
#define COSMO_MP3_STREAM_PSP_H
#include <stdint.h>
typedef struct PspMusicStream PspMusicStream;
PspMusicStream *psp_music_start(const char *path);
void psp_music_stop(PspMusicStream *music);
void psp_music_render(PspMusicStream *music, int16_t *out, int frames);
int psp_music_underruns(const PspMusicStream *music);
int psp_music_buffered_ms(const PspMusicStream *music);
#endif