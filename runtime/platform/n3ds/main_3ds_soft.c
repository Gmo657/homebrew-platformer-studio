/* 3DS "secours" : rendu 100 % logiciel (CPU) copié dans l'écran du haut, sans citro3d ni shader GPU.
 * Plus lent que la version GPU mais utilise le même rendu que l'aperçu PC/web (vérifié).
 * Compilation : make -f Makefile.3ds SOFT=1 */
#include <3ds.h>
#include <string.h>
#include <stdio.h>
#include "ps.h"

static float axis(int v) {
    float f = v / 150.0f;
    if (f > -0.12f && f < 0.12f) return 0.0f;
    return f > 1.0f ? 1.0f : (f < -1.0f ? -1.0f : f);
}

static uint32_t px[GFX_W * GFX_H];
static float inv[GFX_W * GFX_H];

void ui3ds_init(void);
int ui3ds_frame(const App *a, u32 down);

int main(void) {
    gfxInitDefault();
    ui3ds_init();
    gfxSet3D(false);
    Frame fr = { GFX_W, GFX_H, px, inv };
    gfx_soft_attach(&fr);
    gfx_init(NULL);
    audio_out_init();

    static App app;
    app_init(&app, -1);
    game_set_quality(0);                                  /* rendu CPU : effets minimaux */
    u64 last = osGetTime();

    while (aptMainLoop() && !app.quit) {
        hidScanInput();
        u32 down = hidKeysDown(), held = hidKeysHeld();
        circlePosition cp, cs;
        hidCircleRead(&cp); hidCstickRead(&cs);

        Input in; memset(&in, 0, sizeof in);
        in.lx = axis(cp.dx); in.ly = axis(cp.dy); in.rx = axis(cs.dx); in.ry = axis(cs.dy);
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
        float dt = (now - last) / 1000.0f; last = now;
        if (dt > 0.05f) dt = 0.05f;
        app_update(&app, &in, dt);
        audio_out_update();
        app_render(&app);

        u8 *fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);   /* 240x400, colonnes, BGR8 */
        for (int x = 0; x < GFX_W; x++) {
            u8 *col = fb + x * GFX_H * 3;
            for (int y = 0; y < GFX_H; y++) {
                uint32_t c = px[y * GFX_W + x];
                u8 *d = col + (GFX_H - 1 - y) * 3;
                d[0] = c & 255; d[1] = (c >> 8) & 255; d[2] = (c >> 16) & 255;
            }
        }
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    audio_out_exit();
    gfxExit();
    return 0;
}
