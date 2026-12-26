/* Backend Nintendo Wii (devkitPPC + libogc) : rendu GPU GX en 640x480 (4:3 ou 16:9 selon la console).
 * Manettes : Wiimote + Nunchuk, Classic Controller, ou manette GameCube.
 *   Nunchuk / Classic / GC : stick = bouger, A (ou Z du Nunchuk) = saut, croix gauche-droite / stick droit = caméra,
 *   +/- = zoom, 1 / Y = recommencer.   Wiimote seule (verticale) : croix = bouger, A = saut, +/- = caméra.
 *   HOME / START = quitter vers le Homebrew Channel.
 * 2 joueurs : sur l'écran titre, haut / bas choisit « JOUEURS : 2 ». Le joueur 2 utilise la 2e Wiimote (mêmes
 *   commandes, +/- ne servent alors qu'au joueur 1) ou la 2e manette GameCube ; caméra et menus restent au joueur 1.
 * NON TESTÉ sur console : à valider avec devkitPro / Dolphin. */
#include <gccore.h>
#include <ogc/lwp_watchdog.h>   /* gettime(), ticks_to_microsecs() (plus inclus par gccore.h dans libogc récent) */
#include <wiiuse/wpad.h>
#include <stdlib.h>
#include <string.h>
#include "ps.h"

static float dz(float v) { return (v > -0.15f && v < 0.15f) ? 0.0f : v; }
static float clampf(float v) { return v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v); }

/* Lit la Wiimote (+ extension) du canal ch et la manette GameCube de même numéro. p1 : ajoute caméra, zoom et menus. */
static void read_player(int ch, Input *in, bool p1) {
    u32 wd = WPAD_ButtonsDown(ch), wh = WPAD_ButtonsHeld(ch);
    u16 pd = PAD_ButtonsDown(ch), ph = PAD_ButtonsHeld(ch);
    memset(in, 0, sizeof *in);
    in->px = in->py = -1;
    if (p1) {
        in->start = (wd & WPAD_BUTTON_2) || (pd & PAD_BUTTON_START);
        in->back = (wd & WPAD_BUTTON_B) || (pd & PAD_BUTTON_B);
    }
    WPADData *d = WPAD_Data(ch);
    bool nun = d && d->exp.type == WPAD_EXP_NUNCHUK;

    if (nun) {
        float mag = d->exp.nunchuk.js.mag, ang = d->exp.nunchuk.js.ang * 0.01745329f;
        if (mag > 0.15f) { in->lx = sinf(ang) * mag; in->ly = cosf(ang) * mag; }
        in->jump = (wh & (WPAD_BUTTON_A | WPAD_NUNCHUK_BUTTON_Z)) != 0;
        in->jumpPressed = (wd & (WPAD_BUTTON_A | WPAD_NUNCHUK_BUTTON_Z)) != 0;
        if (p1) {
            if (wh & WPAD_BUTTON_RIGHT) in->rx += 1.0f;
            if (wh & WPAD_BUTTON_LEFT) in->rx -= 1.0f;
            if (wh & WPAD_BUTTON_UP) in->ry += 1.0f;
            if (wh & WPAD_BUTTON_DOWN) in->ry -= 1.0f;
        }
    } else if (d && d->exp.type == WPAD_EXP_CLASSIC) {
        float ml = d->exp.classic.ljs.mag, al = d->exp.classic.ljs.ang * 0.01745329f;
        float mr = d->exp.classic.rjs.mag, ar = d->exp.classic.rjs.ang * 0.01745329f;
        if (ml > 0.15f) { in->lx = sinf(al) * ml; in->ly = cosf(al) * ml; }
        if (p1 && mr > 0.15f) { in->rx = sinf(ar) * mr; in->ry = cosf(ar) * mr; }
        in->jump = (wh & WPAD_CLASSIC_BUTTON_A) != 0;
        in->jumpPressed = (wd & WPAD_CLASSIC_BUTTON_A) != 0;
        in->reset = (wd & WPAD_CLASSIC_BUTTON_Y) != 0;
    } else {                                              /* Wiimote seule, tenue verticalement */
        if (wh & WPAD_BUTTON_UP) in->ly += 1.0f;
        if (wh & WPAD_BUTTON_DOWN) in->ly -= 1.0f;
        if (wh & WPAD_BUTTON_RIGHT) in->lx += 1.0f;
        if (wh & WPAD_BUTTON_LEFT) in->lx -= 1.0f;
        in->jump = (wh & WPAD_BUTTON_A) != 0;
        in->jumpPressed = (wd & WPAD_BUTTON_A) != 0;
        if (p1) {
            if (wh & WPAD_BUTTON_PLUS) in->rx += 1.0f;
            if (wh & WPAD_BUTTON_MINUS) in->rx -= 1.0f;
        }
    }

    /* Manette GameCube (s'ajoute aux autres) */
    in->lx += dz(PAD_StickX(ch) / 80.0f);
    in->ly += dz(PAD_StickY(ch) / 80.0f);
    if (ph & PAD_BUTTON_A) in->jump = true;
    if (pd & PAD_BUTTON_A) in->jumpPressed = true;
    if (pd & PAD_BUTTON_Y) in->reset = true;
    if (wd & WPAD_BUTTON_1) in->reset = true;
    if (p1) {
        in->rx += dz(PAD_SubStickX(ch) / 80.0f);
        in->ry += dz(PAD_SubStickY(ch) / 80.0f);
        if (ph & PAD_TRIGGER_R) in->dzoom += 0.04f;
        if (ph & PAD_TRIGGER_L) in->dzoom -= 0.04f;
        if (nun) {                                        /* zoom au Wiimote : +/- */
            if (wh & WPAD_BUTTON_PLUS) in->dzoom += 0.04f;
            if (wh & WPAD_BUTTON_MINUS) in->dzoom -= 0.04f;
        }
    }
    in->lx = clampf(in->lx); in->ly = clampf(in->ly); in->rx = clampf(in->rx); in->ry = clampf(in->ry);
}

int main(void) {
    gfx_init(NULL);
    audio_out_init();
    PAD_Init();
    WPAD_Init();
    WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);
    WPAD_SetDataFormat(WPAD_CHAN_1, WPAD_FMT_BTNS_ACC_IR);

    static App app;
    app_init(&app, -1);
    app_set_multi(true);                                  /* écran titre : haut / bas = 1 ou 2 joueurs */
    u64 last = gettime();

    while (!app.quit) {
        WPAD_ScanPads();
        PAD_ScanPads();
        if (WPAD_ButtonsDown(0) & WPAD_BUTTON_HOME) exit(0);

        Input in, in2;
        read_player(0, &in, true);
        read_player(1, &in2, false);

        u64 now = gettime();
        float dt = ticks_to_microsecs(now - last) / 1000000.0f;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        app_update2(&app, &in, &in2, dt);
        audio_out_update();
        app_render(&app);              /* GX_CopyDisp + attente verticale dans gfx_end */
    }
    return 0;
}
