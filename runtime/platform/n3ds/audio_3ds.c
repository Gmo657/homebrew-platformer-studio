/* Sortie audio 3DS via ndsp. Sur une vraie console il faut le firmware DSP : sdmc:/3ds/dspfirm.cdc
 * (à extraire de sa propre console avec l'outil DSP1). Sans ce fichier, ndspInit échoue : jeu muet. */
#include <3ds.h>
#include <string.h>
#include "ps.h"

#define CHUNK 640
#define NBUF 4
static ndspWaveBuf wb[NBUF];
static s16 *buf;
static bool ok;

bool audio_out_init(void) {
    if (R_FAILED(ndspInit())) return false;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, (float)AUDIO_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
    float mix[12]; memset(mix, 0, sizeof mix); mix[0] = 1.0f; mix[1] = 1.0f;
    ndspChnSetMix(0, mix);
    buf = (s16 *)linearAlloc(sizeof(s16) * CHUNK * NBUF);
    if (!buf) { ndspExit(); return false; }
    memset(wb, 0, sizeof wb);
    for (int i = 0; i < NBUF; i++) { wb[i].data_vaddr = buf + i * CHUNK; wb[i].nsamples = CHUNK; wb[i].status = NDSP_WBUF_DONE; }
    ok = true;
    return true;
}

void audio_out_update(void) {
    if (!ok) return;
    for (int i = 0; i < NBUF; i++) {
        if (wb[i].status != NDSP_WBUF_DONE) continue;
        audio_mix(buf + i * CHUNK, CHUNK);
        DSP_FlushDataCache(buf + i * CHUNK, sizeof(s16) * CHUNK);
        ndspChnWaveBufAdd(0, &wb[i]);
    }
}

void audio_out_exit(void) {
    if (!ok) return;
    ndspChnReset(0); ndspExit(); linearFree(buf); ok = false;
}
