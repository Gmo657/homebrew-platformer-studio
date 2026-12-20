/* Sortie audio Wii via ASND (libogc) : voix 0, mono 16 bits, deux tampons alternés. */
#include <asndlib.h>
#include <ogc/cache.h>
#include <malloc.h>
#include <string.h>
#include "ps.h"

#define CHUNK 1024
static s16 *buf[2];
static int cur;
static bool ok;

bool audio_out_init(void) {
    ASND_Init();
    ASND_Pause(0);
    for (int i = 0; i < 2; i++) {
        buf[i] = (s16 *)memalign(32, CHUNK * sizeof(s16));
        if (!buf[i]) return false;
        memset(buf[i], 0, CHUNK * sizeof(s16));
    }
    ok = true;
    return true;
}

void audio_out_update(void) {
    if (!ok) return;
    int st = ASND_StatusVoice(0);
    if (st != SND_UNUSED && st != SND_WAITING) return;
    audio_mix(buf[cur], CHUNK);
    DCFlushRange(buf[cur], CHUNK * sizeof(s16));
    if (st == SND_UNUSED) ASND_SetVoice(0, VOICE_MONO_16BIT, AUDIO_RATE, 0, buf[cur], CHUNK * sizeof(s16), 255, 255, NULL);
    else ASND_AddVoice(0, buf[cur], CHUNK * sizeof(s16));
    cur ^= 1;
}

void audio_out_exit(void) { if (ok) ASND_End(); ok = false; }
