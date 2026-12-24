/* Backend Wii U (devkitPPC + WUT). Rendu logiciel 400x240 : agrandi x3 sur la TV, x2 sur le GamePad, via OSScreen.
 * Les pixels sont écrits directement dans les tampons (le pas de ligne est détecté au démarrage avec un pixel-test) ;
 * si la détection échoue, repli sur OSScreenPutPixelEx (très lent mais correct).
 * Commandes : stick gauche = bouger, stick droit = caméra, A = saut, PLUS = pause, MINUS = recommencer / crédits,
 * écran tactile du GamePad = cliquer sur les boutons et les niveaux, HOME = quitter.
 * NON TESTÉ sur console / Cemu : l'étape suivante possible est un rendu GX2 (texture plein écran). */
#include <coreinit/screen.h>
#include <coreinit/memdefaultheap.h>
#include <coreinit/time.h>
#include <coreinit/cache.h>
#include <coreinit/core.h>
#include <coreinit/exit.h>
#include <coreinit/foreground.h>
#include <coreinit/title.h>
#include <coreinit/systeminfo.h>
#include <proc_ui/procui.h>
#include <sysapp/launch.h>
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

#define DRC_W 854
#define DRC_H 480
#define DRC_SCALE 2
#define DRC_OFF_X ((DRC_W - W * DRC_SCALE) / 2)
#define DRC_OFF_Y ((DRC_H - H * DRC_SCALE) / 2)

static uint32_t px[W * H];
static float inv[W * H];

/* Pas de ligne (en pixels) d'un tampon OSScreen : on écrit un pixel connu en (10, 1) et on le cherche en mémoire. 0 = échec */
static int detect_pitch(OSScreenID id, void *buf, size_t size, int minPitch, int maxPitch) {
    const uint32_t MARK = 0x12345678u;
    OSScreenClearBufferEx(id, 0);
    OSScreenPutPixelEx(id, 10, 1, MARK);
    const uint32_t *w = (const uint32_t *)buf;
    size_t n = size / 4;
    for (size_t i = 11; i < n && i < (size_t)(maxPitch + 11); i++)
        if (w[i] == MARK) { int pitch = (int)i - 10; return (pitch >= minPitch && pitch <= maxPitch) ? pitch : 0; }
    return 0;
}

static inline uint32_t to_rgba(uint32_t c) {
    return ((c & 0xFF) << 8) | (((c >> 8) & 0xFF) << 16) | (((c >> 16) & 0xFF) << 24) | 0xFF;
}

/* Copie l'image 400x240 agrandie dans un écran OSScreen */
static void present(OSScreenID id, void *buf, size_t size, int pitch, int scale, int offx, int offy) {
    OSScreenClearBufferEx(id, 0x000000FF);
    if (pitch > 0) {
        uint32_t *base = (uint32_t *)buf;
        for (int y = 0; y < H; y++)
            for (int sy = 0; sy < scale; sy++) {
                uint32_t *row = base + (size_t)(offy + y * scale + sy) * pitch + offx;
                for (int x = 0; x < W; x++) {
                    uint32_t c = to_rgba(px[y * W + x]);
                    for (int sx = 0; sx < scale; sx++) row[x * scale + sx] = c;
                }
            }
        DCFlushRange(buf, size);
    } else {
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                uint32_t c = to_rgba(px[y * W + x]);
                for (int sy = 0; sy < scale; sy++)
                    for (int sx = 0; sx < scale; sx++)
                        OSScreenPutPixelEx(id, offx + x * scale + sx, offy + y * scale + sy, c);
            }
    }
    OSScreenFlipBuffersEx(id);
}

/* Boucle ProcUI locale (équivalent de WHBProc* de libwhb, qui n'existe pas dans toutes les installations de WUT). */
#define HBL_TITLE_ID (0x0005000013374842ULL)
static uint32_t s_mainCore;
static bool s_running, s_fromHBL;
static uint32_t proc_save_cb(void *c) { (void)c; OSSavesDone_ReadyToRelease(); return 0; }
static uint32_t proc_home_denied(void *c) { (void)c; if (s_fromHBL) s_running = false; return 0; }
static void proc_init(void) {
    uint64_t id = OSGetTitleID();
    if (id == HBL_TITLE_ID || id == 0x000500101004A000ULL || id == 0x000500101004A100ULL || id == 0x000500101004A200ULL) {
        OSEnableHomeButtonMenu(false);                 /* doit précéder ProcUIInitEx ; le bouton HOME sert alors à quitter */
        s_fromHBL = true;
    }
    s_mainCore = OSGetCoreId();
    s_running = true;
    ProcUIInitEx(&proc_save_cb, NULL);
    if (s_fromHBL) ProcUIRegisterCallback(PROCUI_CALLBACK_HOME_BUTTON_DENIED, &proc_home_denied, NULL, 100);
}
static bool proc_running(void) {
    if (s_mainCore != OSGetCoreId()) { ProcUISubProcessMessages(true); return s_running; }
    ProcUIStatus st = ProcUIProcessMessages(true);
    if (st == PROCUI_STATUS_EXITING) s_running = false;
    else if (st == PROCUI_STATUS_RELEASE_FOREGROUND) ProcUIDrawDoneRelease();
    if (!s_running) ProcUIShutdown();
    return s_running;
}
static void proc_shutdown(void) {
    s_running = false;
    if (s_fromHBL) SYSRelaunchTitle(0, NULL);
}

static float dz(float v) { return (v > -0.12f && v < 0.12f) ? 0.0f : v; }

int main(void) {
    proc_init();
    OSScreenInit();
    size_t tvSize = OSScreenGetBufferSizeEx(SCREEN_TV);
    size_t drcSize = OSScreenGetBufferSizeEx(SCREEN_DRC);
    void *tvBuf = MEMAllocFromDefaultHeapEx(tvSize, 0x100);
    void *drcBuf = MEMAllocFromDefaultHeapEx(drcSize, 0x100);
    OSScreenSetBufferEx(SCREEN_TV, tvBuf);
    OSScreenSetBufferEx(SCREEN_DRC, drcBuf);
    OSScreenEnableEx(SCREEN_TV, true);
    OSScreenEnableEx(SCREEN_DRC, true);

    int tvPitch = detect_pitch(SCREEN_TV, tvBuf, tvSize, OUT_W, 4096);
    int drcPitch = detect_pitch(SCREEN_DRC, drcBuf, drcSize, DRC_W, 2048);

    Frame fr = { W, H, px, inv };
    gfx_soft_attach(&fr); gfx_init(0);
    static App app;
    app_init(&app, -1);
    OSTime last = OSGetTime();
    bool wasTouched = false;

    while (proc_running() && !app.quit) {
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
            if (st.tpNormal.touched) {                          /* écran tactile du GamePad -> pointeur dans l'image 400x240 */
                VPADTouchData cal;
                VPADGetTPCalibratedPoint(VPAD_CHAN_0, &cal, &st.tpNormal);
                int gx = cal.x * DRC_W / 1280, gy = cal.y * DRC_H / 720;
                int ix = (gx - DRC_OFF_X) / DRC_SCALE, iy = (gy - DRC_OFF_Y) / DRC_SCALE;
                if (ix >= 0 && ix < W && iy >= 0 && iy < H) { in.px = ix; in.py = iy; in.click = !wasTouched; }
            }
            wasTouched = st.tpNormal.touched != 0;
        }

        OSTime now = OSGetTime();
        float dt = (float)OSTicksToMicroseconds(now - last) / 1e6f;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        app_update(&app, &in, dt);
        app_render(&app);

        present(SCREEN_TV, tvBuf, tvSize, tvPitch, SCALE, OFF_X, OFF_Y);
        present(SCREEN_DRC, drcBuf, drcSize, drcPitch, DRC_SCALE, DRC_OFF_X, DRC_OFF_Y);
    }

    MEMFreeToDefaultHeap(tvBuf);
    MEMFreeToDefaultHeap(drcBuf);
    OSScreenShutdown();
    proc_shutdown();
    return 0;
}
