/* Moteur audio portable : effets (carré / triangle / bruit) et petite musique en boucle, sans fichier ni libc. */
#include "ps.h"

typedef struct { float delay, dur, f0, f1, vol; int wave; } Note;       /* wave : 0 carré, 1 triangle, 2 bruit */
typedef struct { Note n[5]; int count; } Sfx;

static const Sfx SFX[SFX_COUNT] = {
    [SFX_JUMP]   = { { { 0, 0.16f, 330, 700, 0.22f, 0 } }, 1 },
    [SFX_DJUMP]  = { { { 0, 0.18f, 480, 980, 0.22f, 0 } }, 1 },
    [SFX_COIN]   = { { { 0, 0.07f, 988, 988, 0.20f, 0 }, { 0.07f, 0.22f, 1319, 1319, 0.20f, 0 } }, 2 },
    [SFX_STOMP]  = { { { 0, 0.12f, 1, 1, 0.30f, 2 }, { 0, 0.14f, 220, 70, 0.30f, 1 } }, 2 },
    [SFX_SPRING] = { { { 0, 0.30f, 200, 1000, 0.25f, 1 } }, 1 },
    [SFX_DEATH]  = { { { 0, 0.60f, 440, 90, 0.25f, 0 } }, 1 },
    [SFX_CHECK]  = { { { 0, 0.10f, 523, 523, 0.20f, 0 }, { 0.10f, 0.10f, 659, 659, 0.20f, 0 }, { 0.20f, 0.22f, 784, 784, 0.20f, 0 } }, 3 },
    [SFX_WIN]    = { { { 0, 0.14f, 523, 523, 0.22f, 0 }, { 0.14f, 0.14f, 659, 659, 0.22f, 0 }, { 0.28f, 0.14f, 784, 784, 0.22f, 0 },
                       { 0.42f, 0.14f, 1047, 1047, 0.22f, 0 }, { 0.56f, 0.45f, 1319, 1319, 0.22f, 0 } }, 5 },
};

#define NVOICES 12
typedef struct { const int16_t *d; const uint8_t *mu; int n; int rate; } Clip;      /* d = PCM 16 bits, mu = µ-law 8 bits (2x plus compact) */
static int16_t mu_lut[256]; static bool mu_ready;
static void mu_init(void) {
    for (int u = 0; u < 256; u++) {
        int v = ~u & 255, e = (v >> 4) & 7, m = v & 15, mag = (((m << 3) + 0x84) << e) - 0x84;
        mu_lut[u] = (int16_t)((v & 0x80) ? -mag : mag);
    }
    mu_ready = true;
}
#define CLIP_OK(c) ((c)->d || (c)->mu)
#define CLIP_S(c, i) ((float)((c)->mu ? mu_lut[(c)->mu[i]] : (c)->d[i]))
static Clip clips[CLIP_SLOTS];
static const Clip *music_clip;     /* musique personnalisée en cours (NULL = synthèse) */
static float music_pos;
typedef struct { bool on; Note n; float t, phase; uint32_t seed; float hold; const Clip *clip; float pos; } Voice;
static Voice voices[NVOICES];
static volatile uint32_t pending;
static bool music_on;
static float m_t, m_lead, m_bass;
static uint32_t rng = 12345;

/* Mélodie (pentatonique de do), un pas = 0.2 s ; 0 = silence. Basse : une note toutes les 4 pas. */
static const float LEAD[32] = {
    523, 0, 659, 0, 784, 0, 659, 0,   587, 0, 784, 0, 880, 0, 784, 0,
    523, 0, 659, 0, 784, 0, 1047, 0,  880, 0, 784, 0, 659, 0, 587, 0 };
static const float BASS[8] = { 131, 131, 175, 175, 131, 131, 196, 196 };

void audio_init(void) {
    for (int i = 0; i < NVOICES; i++) voices[i].on = false;
    pending = 0; m_t = m_lead = m_bass = 0; music_on = true;
}
void audio_set_clip(int slot, const int16_t *data, int n, int rate) {
    if (slot < 0 || slot >= CLIP_SLOTS) return;
    clips[slot].d = n > 0 ? data : 0; clips[slot].mu = 0; clips[slot].n = n; clips[slot].rate = rate > 0 ? rate : AUDIO_RATE;
}
void audio_set_clip_mu(int slot, const uint8_t *data, int n, int rate) {
    if (slot < 0 || slot >= CLIP_SLOTS) return;
    if (!mu_ready) mu_init();
    clips[slot].d = 0; clips[slot].mu = n > 0 ? data : 0; clips[slot].n = n; clips[slot].rate = rate > 0 ? rate : AUDIO_RATE;
}
void audio_clear_clips(void) { for (int i = 0; i < CLIP_SLOTS; i++) clips[i].d = 0, clips[i].mu = 0; music_clip = 0; }
void audio_music_slot(int slot) {
    const Clip *c = (slot >= 0 && slot < CLIP_SLOTS && CLIP_OK(&clips[slot])) ? &clips[slot] : 0;
    if (c != music_clip) { music_clip = c; music_pos = 0; m_t = 0; }
}
void audio_play(int sfx) { if (sfx >= 0 && sfx < SFX_COUNT) pending |= 1u << sfx; }
void audio_music(bool on) { music_on = on; }

static void start(int sfx) {
    const Sfx *s = &SFX[sfx];
    if (CLIP_OK(&clips[CLIP_SFX0 + sfx])) {                                  /* effet personnalisé */
        int slot = 0;
        for (int i = 0; i < NVOICES; i++) if (!voices[i].on) { slot = i; break; }
        Voice *v = &voices[slot];
        v->on = true; v->clip = &clips[CLIP_SFX0 + sfx]; v->pos = 0; v->t = 0; v->n.delay = 0; v->n.dur = 1e9f;
        return;
    }
    for (int k = 0; k < s->count; k++) {
        int slot = 0;
        for (int i = 0; i < NVOICES; i++) if (!voices[i].on) { slot = i; break; }     /* sinon on vole la voix 0 */
        Voice *v = &voices[slot];
        v->clip = 0;
        v->on = true; v->n = s->n[k]; v->t = 0; v->phase = 0; v->seed = rng += 7919; v->hold = 0;
    }
}

static inline float tri(float p) { float x = p < 0.5f ? p : 1.0f - p; return x * 4.0f - 1.0f; }

void audio_mix(int16_t *out, int frames) {
    uint32_t p = pending; pending = 0;
    for (int i = 0; i < SFX_COUNT; i++) if (p & (1u << i)) start(i);
    const float dt = 1.0f / AUDIO_RATE;

    for (int f = 0; f < frames; f++) {
        float acc = 0;
        for (int i = 0; i < NVOICES; i++) {
            Voice *v = &voices[i];
            if (!v->on) continue;
            if (v->clip) {                                           /* lecture d'un clip (interpolation linéaire) */
                int i0 = (int)v->pos;
                if (i0 >= v->clip->n - 1) { v->on = false; continue; }
                float fr = v->pos - (float)i0;
                acc += (CLIP_S(v->clip, i0) * (1.0f - fr) + CLIP_S(v->clip, i0 + 1) * fr) * (0.8f / 32768.0f);
                v->pos += (float)v->clip->rate * dt;
                continue;
            }
            v->t += dt;
            float lt = v->t - v->n.delay;
            if (lt < 0) continue;
            if (lt >= v->n.dur) { v->on = false; continue; }
            float k = lt / v->n.dur;
            float freq = v->n.f0 + (v->n.f1 - v->n.f0) * k;
            float env = (lt < 0.003f ? lt / 0.003f : 1.0f) * (1.0f - k);
            float s;
            v->phase += freq * dt; if (v->phase >= 1.0f) v->phase -= 1.0f;
            if (v->n.wave == 0) s = v->phase < 0.5f ? 1.0f : -1.0f;
            else if (v->n.wave == 1) s = tri(v->phase);
            else {                                                   /* bruit : une valeur toutes les 3 échantillons */
                if (v->hold <= 0) { v->seed ^= v->seed << 13; v->seed ^= v->seed >> 17; v->seed ^= v->seed << 5; v->hold = 3; }
                v->hold -= 1; s = (float)(v->seed >> 16) / 32768.0f - 1.0f;
            }
            acc += s * env * v->n.vol;
        }
        if (music_on && music_clip) {                                /* musique personnalisée en boucle */
            int i0 = (int)music_pos;
            if (i0 >= music_clip->n - 1) { music_pos = 0; i0 = 0; }
            float fr = music_pos - (float)i0;
            acc += (CLIP_S(music_clip, i0) * (1.0f - fr) + CLIP_S(music_clip, i0 + 1) * fr) * (0.55f / 32768.0f);
            music_pos += (float)music_clip->rate * dt;
        } else if (music_on) {
            m_t += dt;
            int step = (int)(m_t / 0.2f);
            if (step >= 32) { m_t -= 6.4f; step -= 32; }
            float lf = LEAD[step], bf = BASS[step >> 2];
            if (lf > 0) { m_lead += lf * dt; if (m_lead >= 1.0f) m_lead -= 1.0f; acc += (m_lead < 0.5f ? 1.0f : -1.0f) * 0.035f; }
            m_bass += bf * dt; if (m_bass >= 1.0f) m_bass -= 1.0f; acc += tri(m_bass) * 0.07f;
        }
        if (acc > 0.95f) acc = 0.95f; else if (acc < -0.95f) acc = -0.95f;
        out[f] = (int16_t)(acc * 30000.0f);
    }
}
