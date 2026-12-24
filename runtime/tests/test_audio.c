/* Test : un clip µ-law 8 bits sonne comme le même clip en PCM 16 bits. clip.h est généré par tools/selftest.sh */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "ps.h"
#include "clip.h"

static int peak(const int16_t *b, int n) { int p = 0; for (int i = 0; i < n; i++) if (abs(b[i]) > p) p = abs(b[i]); return p; }

int main(void) {
    static int16_t a[4000], b[4000];
    audio_init();
    audio_set_clip_mu(CLIP_SFX0 + SFX_COIN, CLIP_MU, CLIP_N, 16000);
    audio_play(SFX_COIN); audio_mix(a, 2000);
    audio_init();
    audio_set_clip(CLIP_SFX0 + SFX_COIN, CLIP_PCM, CLIP_N, 16000);
    audio_play(SFX_COIN); audio_mix(b, 2000);
    int pa = peak(a, 4000), pb = peak(b, 4000);
    double worst = 0;
    for (int i = 0; i < 4000; i++) { double d = fabs((double)a[i] - b[i]); if (d > worst) worst = d; }
    printf("pic mu=%d pcm=%d ecart max=%.0f\n", pa, pb, worst);
    if (pa < 3000 || pb < 3000) { fprintf(stderr, "ECHEC : clip silencieux\n"); return 1; }
    if (worst > 0.06 * pb + 60) { fprintf(stderr, "ECHEC : µ-law trop différent du PCM\n"); return 1; }
    puts("OK : audio µ-law");
    return 0;
}
