/* Backend Wii U (devkitPPC + WUT). Rendu logiciel 400x240 agrandi x3 sur l'écran TV via OSScreen.
 * Commandes : stick gauche = bouger, stick droit = caméra, A = saut, MINUS = recommencer, HOME = quitter.
 * PROTOTYPE NON TESTÉ sur console / Cemu : OSScreenPutPixelEx est lent ; l'étape suivante est un
 * rendu GX2 (texture plein écran). */
#include <coreinit/screen.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/time.h>
#include <whb/proc.h>
#include <vpad/input.h>
#include <string.h>
#include "ps.h"

#define W 400
#define H 240
#define SCALE 3
#define OUT_W 1280
#define OUT_H 720
#define OFF_X ((OUT_W - W * SCALE) / 2)
#define OFF_Y ((OUT_H - H * SCALE) / 2)

static uint32_t px[W * H];
static float inv[W * H];

static float dz(float v) { return (v > -0.12f && v < 0.12f) ? 0.0f : v; }

int main(void) {
    WHBProcInit();
    OSScreenInit();
    size_t tvSize = OSScreenGetBufferSizeEx(SCREEN_TV);
    size_t drcSize = OSScreenGetBufferSizeEx(SCREEN_DRC);
    void *tvBuf = MEMAllocFromDefaultHeapEx(tvSize, 0x100);
    void *drcBuf = MEMAllocFromDefaultHeapEx(drcSize, 0x100);
    OSScreenSetBufferEx(SCREEN_TV, tvBuf);
    OSScreenSetBufferEx(SCREEN_DRC, drcBuf);
    OSScreenEnableEx(SCREEN_TV, true);
    OSScreenEnableEx(SCREEN_DRC, true);

    Frame fr = { W, H, px, inv };
    gfx_soft_attach(&fr); gfx_init(0);
    static App app;
    app_init(&app, -1);
    OSTime last = OSGetTime();

    while (WHBProcIsRunning() && !app.quit) {
        VPADStatus st; VPADReadError err;
        VPADRead(VPAD_CHAN_0, &st, 1, &err);
        Input in;
        memset(&in, 0, sizeof in);
        in.px = in.py = -1;
        if (err == VPAD_READ_SUCCESS) {
            in.lx = dz(st.leftStick.x);
            in.ly = dz(st.leftStick.y);
            in.rx = dz(st.rightStick.x);
            in.ry = dz(st.rightStick.y);
            if (st.hold & VPAD_BUTTON_ZR) in.dzoom += 0.03f;
            if (st.hold & VPAD_BUTTON_ZL) in.dzoom -= 0.03f;
            in.jump = (st.hold & VPAD_BUTTON_A) != 0;
            in.jumpPressed = (st.trigger & VPAD_BUTTON_A) != 0;
            in.reset = (st.trigger & VPAD_BUTTON_MINUS) != 0;
            in.start = (st.trigger & VPAD_BUTTON_PLUS) != 0;
            in.back = (st.trigger & VPAD_BUTTON_B) != 0;
        }

        OSTime now = OSGetTime();
        float dt = (float)OSTicksToMicroseconds(now - last) / 1e6f;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        app_update(&app, &in, dt);
        app_render(&app);

        OSScreenClearBufferEx(SCREEN_TV, 0x000000FF);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                uint32_t c = px[y * W + x];
                uint32_t rgba = ((c & 0xFF) << 8) | (((c >> 8) & 0xFF) << 16) | (((c >> 16) & 0xFF) << 24) | 0xFF;
                for (int sy = 0; sy < SCALE; sy++)
                    for (int sx = 0; sx < SCALE; sx++)
                        OSScreenPutPixelEx(SCREEN_TV, OFF_X + x * SCALE + sx, OFF_Y + y * SCALE + sy, rgba);
            }
        OSScreenFlipBuffersEx(SCREEN_TV);
    }

    MEMFreeToDefaultHeap(tvBuf);
    MEMFreeToDefaultHeap(drcBuf);
    OSScreenShutdown();
    WHBProcShutdown();
    return 0;
}
