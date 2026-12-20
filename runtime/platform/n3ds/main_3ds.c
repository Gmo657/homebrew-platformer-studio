/* Backend Nintendo 3DS (devkitARM + libctru + citro3d) : rendu GPU PICA200 sur l'écran du haut.
 * Commandes : cercle = bouger, L/R (ou stick C) = caméra, A = saut, SELECT = recommencer, START = menu, B = retour (HOME pour quitter).
 * NON TESTÉ sur console : à valider avec devkitPro / Citra. */
#include <3ds.h>
#include <string.h>
#include <stdio.h>
#include "ps.h"

void gfx_exit(void);
const char *gfx_error(void);

static float axis(int v) {                      /* -156..156 -> -1..1 avec zone morte */
    float f = v / 150.0f;
    if (f > -0.12f && f < 0.12f) return 0.0f;
    return f > 1.0f ? 1.0f : (f < -1.0f ? -1.0f : f);
}

int main(void) {
    gfxInitDefault();
    gfxSet3D(false);
    gfx_init(NULL);
    if (gfx_error()) {                              /* seul cas où l'écran du bas affiche du texte : GPU inutilisable */
        consoleInit(GFX_BOTTOM, NULL);
        printf("ERREUR GPU : %s\n\nUtilisez la version 'secours'\n(make -f Makefile.3ds SOFT=1)\n\nSTART = quitter\n", gfx_error());
        while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gspWaitForVBlank(); }
        gfx_exit(); gfxExit(); return 1;
    }
    audio_out_init();

    static App app;
    app_init(&app, -1);
    u64 last = osGetTime();

    while (aptMainLoop() && !app.quit) {
        hidScanInput();
        u32 down = hidKeysDown(), held = hidKeysHeld();

        circlePosition cp, cs;
        hidCircleRead(&cp);
        hidCstickRead(&cs);

        Input in;
        memset(&in, 0, sizeof in);
        in.lx = axis(cp.dx);
        in.ly = axis(cp.dy);
        in.rx = axis(cs.dx);
        in.ry = axis(cs.dy);
        if (held & KEY_DUP) in.dzoom += 0.03f;
        if (held & KEY_DDOWN) in.dzoom -= 0.03f;
        if (held & KEY_R) in.rx += 1.0f;
        if (held & KEY_L) in.rx -= 1.0f;
        in.jump = (held & KEY_A) != 0;
        in.jumpPressed = (down & KEY_A) != 0;
        in.reset = (down & KEY_SELECT) != 0;
        in.start = (down & KEY_START) != 0;
        in.back = (down & KEY_B) != 0;
        in.px = in.py = -1;

        u64 now = osGetTime();
        float dt = (now - last) / 1000.0f;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        app_update(&app, &in, dt);
        audio_out_update();
        app_render(&app);                          /* GPU : synchro verticale dans C3D_FrameBegin */
    }
    audio_out_exit();
    gfx_exit();
    gfxExit();
    return 0;
}
