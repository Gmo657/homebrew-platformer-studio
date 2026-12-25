/* Backend Nintendo 3DS (devkitARM + libctru + citro3d) : rendu GPU PICA200 sur l'écran du haut.
 * Commandes : cercle = bouger, L/R (ou stick C) = caméra, A = saut, SELECT = recommencer, START = menu, B = retour (HOME pour quitter).
 * NON TESTÉ sur console : à valider avec devkitPro / Citra. */
#include <3ds.h>
#include <string.h>
#include <stdio.h>
#include "ps.h"

/* Journal de débogage : chaque étape est écrite (et fermée) tout de suite ; après un plantage,
 * la dernière ligne de sdmc:/3ds/hps_log.txt indique où le programme s'est arrêté. */
void ps_trace(const char *msg) {
    FILE *f = fopen("sdmc:/3ds/hps_log.txt", "a");
    if (f) { fputs(msg, f); fputc('\n', f); fclose(f); }
}

void gfx_exit(void);
const char *gfx_error(void);

static float axis(int v) {                      /* -156..156 -> -1..1 avec zone morte */
    float f = v / 150.0f;
    if (f > -0.12f && f < 0.12f) return 0.0f;
    return f > 1.0f ? 1.0f : (f < -1.0f ? -1.0f : f);
}

void ui3ds_init(void);
int ui3ds_frame(const App *a, u32 down);

int main(void) {
    { FILE *f = fopen("sdmc:/3ds/hps_log.txt", "w"); if (f) { fputs("debut\n", f); fclose(f); } }   /* journal neuf */
    gfxInitDefault();
    ps_trace("gfxInitDefault ok");
    gfxSet3D(false);
    gfx_init(NULL);
    ps_trace("gfx_init termine");
    if (gfx_error()) {                              /* seul cas où l'écran du bas affiche du texte : GPU inutilisable */
        consoleInit(GFX_BOTTOM, NULL);
        printf("ERREUR GPU : %s\n\nUtilisez la version 'secours'\n(make -f Makefile.3ds SOFT=1)\n\nSTART = quitter\n", gfx_error());
        while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gspWaitForVBlank(); }
        gfx_exit(); gfxExit(); return 1;
    }
    ui3ds_init();
    ps_trace(audio_out_init() ? "audio ok" : "audio indisponible (dspfirm.cdc absent ?)");

    static App app;
    app_init(&app, -1);
    { bool n3 = false; APT_CheckNew3DS(&n3); game_set_quality(n3 ? 1 : 0); ps_trace(n3 ? "qualité moyenne (New 3DS)" : "qualité basse (3DS d'origine)"); }
    ps_trace("app_init ok");
    int frameNo = 0;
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
        in.ui = ui3ds_frame(&app, down);                  /* écran tactile du bas */
        in.px = in.py = -1;

        u64 now = osGetTime();
        float dt = (now - last) / 1000.0f;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        if (frameNo < 3) ps_trace("image: update");
        app_update(&app, &in, dt);
        audio_out_update();
        if (frameNo < 3) ps_trace("image: render");
        app_render(&app);
        if (frameNo < 3) { ps_trace("image: fin"); frameNo++; }                          /* GPU : synchro verticale dans C3D_FrameBegin */
    }
    audio_out_exit();
    gfx_exit();
    gfxExit();
    return 0;
}
