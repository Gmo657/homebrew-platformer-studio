/* Backend Nintendo Wii (devkitPPC + libogc) : rendu GPU GX en 640x480 (4:3 ou 16:9 selon la console).
 * Manettes : Wiimote + Nunchuk, Classic Controller, ou manette GameCube.
 *   Nunchuk / Classic / GC : stick = bouger, A (ou Z du Nunchuk) = saut, croix gauche-droite / stick droit = caméra,
 *   +/- = zoom, 1 / Y = recommencer.   Wiimote seule (verticale) : croix = bouger, A = saut, +/- = caméra.
 *   HOME / START = quitter vers le Homebrew Channel.
 * 2 joueurs : START ouvre la configuration (nombre de joueurs, puis chaque joueur appuie sur A avec SA manette —
 *   Wiimote 1-4 ou manette GameCube 1-4 —, puis choisit son personnage). Les menus acceptent toutes les manettes.
 * NON TESTÉ sur console : à valider avec devkitPro / Dolphin. */
#include <gccore.h>
#include <ogc/lwp_watchdog.h>   /* gettime(), ticks_to_microsecs() (plus inclus par gccore.h dans libogc récent) */
#include <wiiuse/wpad.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "ps.h"

static float dz(float v) { return (v > -0.15f && v < 0.15f) ? 0.0f : v; }
static float clampf(float v) { return v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v); }

/* Une Wiimote (+ Nunchuk ou Classic Controller) = une manette. cam : ajoute caméra, zoom et boutons de menu. */
static void read_wiimote(int ch, Input *in) {
    u32 wd = WPAD_ButtonsDown(ch), wh = WPAD_ButtonsHeld(ch);
    memset(in, 0, sizeof *in);
    in->px = in->py = -1;
    in->start = (wd & WPAD_BUTTON_2) != 0;
    in->back = (wd & WPAD_BUTTON_B) != 0;
    in->reset = (wd & WPAD_BUTTON_1) != 0;
    WPADData *d = WPAD_Data(ch);
    bool nun = d && d->exp.type == WPAD_EXP_NUNCHUK;
    if (nun) {
        float mag = d->exp.nunchuk.js.mag, ang = d->exp.nunchuk.js.ang * 0.01745329f;
        if (mag > 0.15f) { in->lx = sinf(ang) * mag; in->ly = cosf(ang) * mag; }
        in->jump = (wh & (WPAD_BUTTON_A | WPAD_NUNCHUK_BUTTON_Z)) != 0;
        in->jumpPressed = (wd & (WPAD_BUTTON_A | WPAD_NUNCHUK_BUTTON_Z)) != 0;
        if (wh & WPAD_BUTTON_RIGHT) in->rx += 1.0f;
        if (wh & WPAD_BUTTON_LEFT) in->rx -= 1.0f;
        if (wh & WPAD_BUTTON_UP) in->ry += 1.0f;
        if (wh & WPAD_BUTTON_DOWN) in->ry -= 1.0f;
        if (wh & WPAD_BUTTON_PLUS) in->dzoom += 0.04f;
        if (wh & WPAD_BUTTON_MINUS) in->dzoom -= 0.04f;
    } else if (d && d->exp.type == WPAD_EXP_CLASSIC) {
        float ml = d->exp.classic.ljs.mag, al = d->exp.classic.ljs.ang * 0.01745329f;
        float mr = d->exp.classic.rjs.mag, ar = d->exp.classic.rjs.ang * 0.01745329f;
        if (ml > 0.15f) { in->lx = sinf(al) * ml; in->ly = cosf(al) * ml; }
        if (mr > 0.15f) { in->rx = sinf(ar) * mr; in->ry = cosf(ar) * mr; }
        in->jump = (wh & WPAD_CLASSIC_BUTTON_A) != 0;
        in->jumpPressed = (wd & WPAD_CLASSIC_BUTTON_A) != 0;
        if (wd & WPAD_CLASSIC_BUTTON_Y) in->reset = true;
    } else {                                              /* Wiimote seule, tenue verticalement */
        if (wh & WPAD_BUTTON_UP) in->ly += 1.0f;
        if (wh & WPAD_BUTTON_DOWN) in->ly -= 1.0f;
        if (wh & WPAD_BUTTON_RIGHT) in->lx += 1.0f;
        if (wh & WPAD_BUTTON_LEFT) in->lx -= 1.0f;
        in->jump = (wh & WPAD_BUTTON_A) != 0;
        in->jumpPressed = (wd & WPAD_BUTTON_A) != 0;
        if (wh & WPAD_BUTTON_PLUS) in->rx += 1.0f;
        if (wh & WPAD_BUTTON_MINUS) in->rx -= 1.0f;
    }
    in->lx = clampf(in->lx); in->ly = clampf(in->ly); in->rx = clampf(in->rx); in->ry = clampf(in->ry);
}

/* Une manette GameCube = une manette. */
static void read_gcpad(int ch, Input *in) {
    u16 pd = PAD_ButtonsDown(ch), ph = PAD_ButtonsHeld(ch);
    memset(in, 0, sizeof *in);
    in->px = in->py = -1;
    in->start = (pd & PAD_BUTTON_START) != 0;
    in->back = (pd & PAD_BUTTON_B) != 0;
    in->lx = dz(PAD_StickX(ch) / 80.0f);
    in->ly = dz(PAD_StickY(ch) / 80.0f);
    in->rx = dz(PAD_SubStickX(ch) / 80.0f);
    in->ry = dz(PAD_SubStickY(ch) / 80.0f);
    in->jump = (ph & PAD_BUTTON_A) != 0;
    in->jumpPressed = (pd & PAD_BUTTON_A) != 0;
    in->reset = (pd & PAD_BUTTON_Y) != 0;
    if (ph & PAD_TRIGGER_R) in->dzoom += 0.04f;
    if (ph & PAD_TRIGGER_L) in->dzoom -= 0.04f;
    in->lx = clampf(in->lx); in->ly = clampf(in->ly); in->rx = clampf(in->rx); in->ry = clampf(in->ry);
}

int main(void) {
    gfx_init(NULL);
    audio_out_init();
    PAD_Init();
    WPAD_Init();
    WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);
    WPAD_SetDataFormat(WPAD_CHAN_1, WPAD_FMT_BTNS_ACC_IR);
    WPAD_SetDataFormat(WPAD_CHAN_2, WPAD_FMT_BTNS_ACC_IR);
    WPAD_SetDataFormat(WPAD_CHAN_3, WPAD_FMT_BTNS_ACC_IR);

    static App app;
    app_init(&app, -1);
    app_set_multi(true);                                  /* START -> configuration : joueurs, manettes, personnages */
    for (int i = 0; i < 4; i++) {                          /* sources : Wiimotes 0-3 puis manettes GameCube 0-3 */
        char nm[16]; snprintf(nm, sizeof nm, "WIIMOTE %d", i + 1); app_set_source_name(i, nm);
        snprintf(nm, sizeof nm, "GAMECUBE %d", i + 1); app_set_source_name(4 + i, nm);
    }
    u64 last = gettime();

    while (!app.quit) {
        WPAD_ScanPads();
        PAD_ScanPads();
        if (WPAD_ButtonsDown(0) & WPAD_BUTTON_HOME) exit(0);

        Input src[8];
        for (int i = 0; i < 4; i++) { read_wiimote(i, &src[i]); read_gcpad(i, &src[4 + i]); }

        u64 now = gettime();
        float dt = ticks_to_microsecs(now - last) / 1000000.0f;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        app_update_multi(&app, src, 8, dt);
        audio_out_update();
        app_render(&app);              /* GX_CopyDisp + attente verticale dans gfx_end */
    }
    return 0;
}
