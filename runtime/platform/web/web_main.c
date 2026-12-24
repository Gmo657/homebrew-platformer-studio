/* Backend WebAssembly : le même moteur C, rendu logiciel, piloté par play.js (navigateur / Windows / tout OS).
 * Compilation : tools/build_wasm.sh */
#define PS_TEXT 1
#include "ps.h"
#include <string.h>

#define EXPORT(n) __attribute__((export_name(n)))
#define LEVEL_CAP (1 << 20)
#define CLIP_POOL 24000000      /* ~48 Mo de sons personnalisés dans l'aperçu */

void *memset(void *d, int v, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)v; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }

static uint32_t px[GFX_W * GFX_H];
static float inv[GFX_W * GFX_H];
static uint8_t rgba[GFX_W * GFX_H * 4];
static char levelBuf[LEVEL_CAP];
static Frame fr = { GFX_W, GFX_H, px, inv };
static App app;
static float inbuf[16];     /* lx ly rx ry dyaw dpitch dzoom jump jumpPressed reset start back click px py */
static bool loaded;
static int16_t clipPool[CLIP_POOL];
static int clipUsed;

EXPORT("ps_level_buffer") char *ps_level_buffer(void) { return levelBuf; }
EXPORT("ps_level_capacity") int ps_level_capacity(void) { return LEVEL_CAP; }
EXPORT("ps_input") float *ps_input(void) { return inbuf; }
EXPORT("ps_pixels") uint8_t *ps_pixels(void) { return rgba; }

EXPORT("ps_load") int ps_load(int len) {            /* game.txt : titre, logo, niveaux */
    loaded = false; clipUsed = 0; audio_clear_clips();
    if (!game_parse(levelBuf, len)) return 0;
    gfx_soft_attach(&fr);
    gfx_init(0);
    app_init(&app, -1);
    loaded = true;
    return 1;
}
EXPORT("ps_start") void ps_start(int level) { if (loaded) app_init(&app, level); }   /* -1 = écran titre */
EXPORT("ps_level_count") int ps_level_count(void) { return level_count(); }

/* Sons personnalisés : JS réserve une zone, y copie le PCM 16 bits mono, puis la lie à un emplacement */
EXPORT("ps_clip_alloc") int16_t *ps_clip_alloc(int slot, int n, int rate) {
    if (n <= 0 || clipUsed + n > CLIP_POOL) return 0;
    int16_t *p = clipPool + clipUsed; clipUsed += n;
    audio_set_clip(slot, p, n, rate);
    return p;
}

EXPORT("ps_frame") void ps_frame(float dt) {
    if (!loaded) return;
    Input in; memset(&in, 0, sizeof in);          /* tous les champs (ui, ...) à zéro : sinon du bruit déclenche un bouton tactile */
    in.lx = inbuf[0]; in.ly = inbuf[1]; in.rx = inbuf[2]; in.ry = inbuf[3];
    in.dyaw = inbuf[4]; in.dpitch = inbuf[5]; in.dzoom = inbuf[6];
    in.jump = inbuf[7] != 0; in.jumpPressed = inbuf[8] != 0; in.reset = inbuf[9] != 0;
    in.start = inbuf[10] != 0; in.back = inbuf[11] != 0; in.click = inbuf[12] != 0;
    in.px = (int)inbuf[13]; in.py = (int)inbuf[14];
    inbuf[4] = inbuf[5] = inbuf[6] = 0;                 /* deltas consommés */
    if (dt > 0.05f) dt = 0.05f;
    app_update(&app, &in, dt);
    app_render(&app);
    for (int i = 0; i < GFX_W * GFX_H; i++) {          /* 0x00RRGGBB -> octets R,G,B,A */
        uint32_t c = px[i];
        rgba[i * 4] = (c >> 16) & 255; rgba[i * 4 + 1] = (c >> 8) & 255; rgba[i * 4 + 2] = c & 255; rgba[i * 4 + 3] = 255;
    }
}

EXPORT("ps_screen") int ps_screen(void) { return app.screen; }
EXPORT("ps_selected") int ps_selected(void) { return app.sel; }
EXPORT("ps_coins") int ps_coins(void) { return app.game.coins; }
EXPORT("ps_total_coins") int ps_total_coins(void) { return app.sc ? app.sc->ncoins : 0; }
EXPORT("ps_deaths") int ps_deaths(void) { return app.game.deaths; }
EXPORT("ps_won") int ps_won(void) { return app.game.state; }

/* Diagnostics pour les tests : pos(3) vel(3) sol airJumps eye(3) tgt(3) mover0(3) camEff */
static float dbg[16];
EXPORT("ps_debug") float *ps_debug(void) {
    dbg[0] = app.game.p.pos.x; dbg[1] = app.game.p.pos.y; dbg[2] = app.game.p.pos.z;
    dbg[3] = app.game.p.vel.x; dbg[4] = app.game.p.vel.y; dbg[5] = app.game.p.vel.z;
    dbg[6] = app.game.p.onGround; dbg[7] = (float)app.game.p.airJumps;
    dbg[8] = app.game.camEye.x; dbg[9] = app.game.camEye.y; dbg[10] = app.game.camEye.z;
    dbg[11] = app.game.mpos[0].x; dbg[12] = app.game.mpos[0].y; dbg[13] = app.game.mpos[0].z; dbg[14] = app.game.camEff;
    return dbg;
}

static int16_t abuf[4096];
EXPORT("ps_audio_buffer") int16_t *ps_audio_buffer(void) { return abuf; }
EXPORT("ps_audio_mix") void ps_audio_mix(int frames) { if (frames > 4096) frames = 4096; audio_mix(abuf, frames); }
