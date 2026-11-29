/* Native PSP MP3 decoding, with a bounded PCM queue consumed by the SDL
 * mixer. File I/O, codec calls and rate conversion never run in the audio
 * callback. This follows the Vita streaming design. */
#include <SDL3/SDL.h>
#include <pspiofilemgr.h>
#include <pspmp3.h>
#include <psputility_modules.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cosmo/opl.h"
#include "mp3_stream_psp.h"

enum { MUSIC_CAPACITY = 32768, PREBUFFER = OPL_SAMPLE_RATE * 150 / 1000,
       INPUT_BYTES = 16384, PCM_BYTES = 16384 };
struct PspMusicStream {
    SDL_AtomicInt read, written, cancelled, ready, failed, underruns;
    int16_t pcm[MUSIC_CAPACITY];
    SDL_Thread *worker;
    char *path;
    uint64_t started;
    bool playing; /* mixer thread only */
};

static bool decoder_initialized;
static bool module_loaded;
static bool cancelled(PspMusicStream *m) { return SDL_GetAtomicInt(&m->cancelled) != 0; }

static bool publish(PspMusicStream *m, const int16_t *pcm, unsigned count)
{
    unsigned write = (unsigned)SDL_GetAtomicInt(&m->written);
    while (count && !cancelled(m)) {
        unsigned used = write - (unsigned)SDL_GetAtomicInt(&m->read);
        unsigned pos = write % MUSIC_CAPACITY;
        unsigned n = SDL_min(count, SDL_min(MUSIC_CAPACITY - used, MUSIC_CAPACITY - pos));
        if (!n) { SDL_Delay(2); continue; }
        memcpy(m->pcm + pos, pcm, n * sizeof *pcm);
        write += n;
        SDL_SetAtomicInt(&m->written, (int)write);
        pcm += n;
        count -= n;
        if (!SDL_GetAtomicInt(&m->ready) && write >= PREBUFFER) {
            SDL_SetAtomicInt(&m->ready, 1);
            SDL_Log("Cosmo PSP MP3: prebuffer ready in %llu ms (%s)",
                    (unsigned long long)(SDL_GetTicks() - m->started), m->path);
        }
    }
    return count == 0;
}

typedef struct {
    unsigned rate, channels, position;
    int previous;
    bool have_previous;
} Converter;

static bool convert(PspMusicStream *m, Converter *c, const int16_t *pcm, unsigned samples)
{
    int16_t block[512];
    unsigned count = 0;
    if (c->channels == 1 && c->rate == OPL_SAMPLE_RATE)
        return publish(m, pcm, samples);
    for (unsigned i = 0; i < samples; i += c->channels) {
        int current = c->channels == 1 ? pcm[i] : ((int)pcm[i] + pcm[i+1]) / 2;
        if (c->have_previous) {
            while (c->position < OPL_SAMPLE_RATE) {
                int value = c->previous * (int)(OPL_SAMPLE_RATE - c->position) +
                            current * (int)c->position;
                block[count++] = (int16_t)(value / (int)OPL_SAMPLE_RATE);
                c->position += c->rate;
                if (count == SDL_arraysize(block)) {
                    if (!publish(m, block, count)) return false;
                    count = 0;
                }
            }
            c->position -= OPL_SAMPLE_RATE;
        }
        c->previous = current;
        c->have_previous = true;
    }
    return publish(m, block, count);
}

static bool codec_init(void)
{
    if (decoder_initialized) return true;
    int module = sceUtilityLoadModule(PSP_MODULE_AV_MP3);
    module_loaded = module >= 0;
    int result = sceMp3InitResource();
    if (result < 0) {
        SDL_Log("Cosmo PSP MP3: decoder init failed 0x%08x (module 0x%08x)",
                (unsigned)result, (unsigned)module);
        return false;
    }
    decoder_initialized = true;
    return true;
}

static bool feed(FILE *file, int handle)
{
    SceUChar8 *dst = NULL;
    SceInt32 bytes = 0, offset = 0;
    if (sceMp3GetInfoToAddStreamData(handle, &dst, &bytes, &offset) < 0 ||
        bytes < 0 || offset < 0 || (bytes && !dst)) return false;
    if (!bytes) return true;
    if (fseek(file, offset, SEEK_SET) != 0) return false;
    size_t got = fread(dst, 1, (size_t)bytes, file);
    if (ferror(file)) return false;
    return sceMp3NotifyAddStreamData(handle, (int)got) >= 0;
}

static int SDLCALL decode_worker(void *userdata)
{
    PspMusicStream *m = userdata;
    FILE *file = fopen(m->path, "rb");
    unsigned char *input = NULL, *pcm = NULL;
    int handle = -1, stage = 0, status = 0;
    long size = 0;
    bool ok = false;
    if (!file || fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 4 ||
        fseek(file, 0, SEEK_SET) != 0) goto done;
    stage = 1;
    if (!codec_init()) goto done;
    input = SDL_aligned_alloc(64, INPUT_BYTES);
    pcm = SDL_aligned_alloc(64, PCM_BYTES);
    if (!input || !pcm) goto done;
    SceMp3InitArg arg = {0};
    arg.mp3StreamStart = 0;
    arg.mp3StreamEnd = size;
    arg.mp3Buf = input;
    arg.mp3BufSize = INPUT_BYTES;
    arg.pcmBuf = pcm;
    arg.pcmBufSize = PCM_BYTES;
    stage = 2;
    handle = sceMp3ReserveMp3Handle(&arg);
    if (handle < 0) { status = handle; goto done; }
    stage = 3;
    if (!feed(file, handle)) goto done;
    status = sceMp3Init(handle);
    if (status < 0) goto done;
    stage = 4;
    int rate = sceMp3GetSamplingRate(handle);
    int channels = sceMp3GetMp3ChannelNum(handle);
    if (rate < 8000 || rate > 48000 || (channels != 1 && channels != 2)) goto done;
    SDL_Log("Cosmo PSP MP3: %d Hz %dch decoder ready (%s)", rate, channels, m->path);
    sceMp3SetLoopNum(handle, -1);
    Converter resample = {(unsigned)rate, (unsigned)channels, 0, 0, false};
    unsigned empty = 0;
#ifdef COSMO_PSP_PROFILE
    bool reported_pcm = false;
#endif
    while (!cancelled(m)) {
        int needed = sceMp3CheckStreamDataNeeded(handle);
        if (needed < 0) { status = needed; break; }
        if (needed && !feed(file, handle)) break;
        SceShort16 *output = NULL;
        status = sceMp3Decode(handle, &output);
        if (status <= 0) {
            if (++empty >= 24) break;
            SDL_Delay(2);
            continue;
        }
        empty = 0;
        if (!output || status > PCM_BYTES || status % (channels * (int)sizeof(int16_t))) break;
        #ifdef COSMO_PSP_PROFILE
        if (!reported_pcm) {
            for (unsigned i = 0; i < (unsigned)status / sizeof(int16_t); ++i) {
                if (output[i]) { SDL_Log("Cosmo PSP MP3: nonzero decoded PCM"); reported_pcm = true; break; }
            }
        }
#endif
        if (!convert(m, &resample, output, (unsigned)status / sizeof(int16_t))) break;
    }
    ok = cancelled(m);
done:
    if (handle >= 0) sceMp3ReleaseMp3Handle(handle);
    if (decoder_initialized) { sceMp3TermResource(); decoder_initialized = false; }
    if (module_loaded) { sceUtilityUnloadModule(PSP_MODULE_AV_MP3); module_loaded = false; }
    SDL_aligned_free(input);
    SDL_aligned_free(pcm);
    if (file) fclose(file);
    if (!ok && !cancelled(m)) {
        SDL_SetAtomicInt(&m->failed, 1);
        SDL_Log("Cosmo PSP MP3: stream failed stage=%d status=0x%08x (%s)",
                stage, (unsigned)status, m->path);
    }
    return 0;
}

PspMusicStream *psp_music_start(const char *path)
{
    if (!path) return NULL;
    PspMusicStream *m = SDL_calloc(1, sizeof *m);
    if (!m) return NULL;
    m->started = SDL_GetTicks();
    m->path = SDL_strdup(path);
    if (m->path) m->worker = SDL_CreateThread(decode_worker, "cosmo-psp-mp3", m);
    if (m->worker) {
        /* The decoder does its work off the main thread. Only wait for a
         * small prebuffer, not an entire song, and fall back to IMF on error. */
        uint64_t deadline = SDL_GetTicks() + 2000;
        while (!SDL_GetAtomicInt(&m->ready) && !SDL_GetAtomicInt(&m->failed) &&
               SDL_GetTicks() < deadline) SDL_Delay(2);
        if (SDL_GetAtomicInt(&m->ready) && !SDL_GetAtomicInt(&m->failed)) return m;
    }
    psp_music_stop(m);
    return NULL;
}

void psp_music_stop(PspMusicStream *m)
{
    if (!m) return;
    SDL_SetAtomicInt(&m->cancelled, 1);
    if (m->worker) SDL_WaitThread(m->worker, NULL);
    SDL_free(m->path);
    SDL_free(m);
}

void psp_music_render(PspMusicStream *m, int16_t *out, int frames)
{
    unsigned read = (unsigned)SDL_GetAtomicInt(&m->read);
    unsigned available = (unsigned)SDL_GetAtomicInt(&m->written) - read;
    if (!m->playing && available >= PREBUFFER) m->playing = true;
    unsigned n = m->playing ? SDL_min(available, (unsigned)frames) : 0;
    unsigned pos = read % MUSIC_CAPACITY;
    unsigned first = SDL_min(n, MUSIC_CAPACITY - pos);
    memcpy(out, m->pcm + pos, first * sizeof *out);
    memcpy(out + first, m->pcm, (n - first) * sizeof *out);
    SDL_SetAtomicInt(&m->read, (int)(read + n));
    if (m->playing && n < (unsigned)frames) {
        m->playing = false;
        SDL_AddAtomicInt(&m->underruns, 1);
    }
    memset(out + n, 0, ((unsigned)frames - n) * sizeof *out);
}

int psp_music_underruns(const PspMusicStream *m)
{
    return m ? SDL_GetAtomicInt((SDL_AtomicInt *)&m->underruns) : 0;
}

int psp_music_buffered_ms(const PspMusicStream *m)
{
    if (!m) return 0;
    unsigned read = (unsigned)SDL_GetAtomicInt((SDL_AtomicInt *)&m->read);
    unsigned written = (unsigned)SDL_GetAtomicInt((SDL_AtomicInt *)&m->written);
    return (int)((written - read) * 1000 / OPL_SAMPLE_RATE);
}