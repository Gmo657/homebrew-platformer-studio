/* Backend Wii U (devkitPPC + WUT). Rendu logiciel 400x240 : agrandi x3 sur la TV, x2 sur le GamePad, via OSScreen.
 * Les pixels sont écrits directement dans les tampons (le pas de ligne est détecté au démarrage avec un pixel-test) ;
 * si la détection échoue, repli sur OSScreenPutPixelEx (très lent mais correct).
 * Commandes : stick gauche = bouger, stick droit = caméra, A = saut, PLUS = pause, MINUS = recommencer / crédits,
 * écran tactile du GamePad = cliquer sur les boutons et les niveaux, HOME = quitter.
 * 2 joueurs : START ouvre la configuration (nombre de joueurs, puis chaque joueur appuie sur A avec SA manette : GamePad,
 * Pro Controller, Classic Controller, Wiimote + Nunchuk ou Wiimote seule), puis choisit son personnage.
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
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#include <string.h>
#include <stdio.h>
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

/* Une manette sans fil (canal 0-3 de KPAD) = une source. Non connectée : Input vide. */
static void read_kpad(int chan, Input *in) {
    memset(in, 0, sizeof *in);
    in->px = in->py = -1;
    KPADStatus ks; KPADError kerr = KPAD_ERROR_OK;
    memset(&ks, 0, sizeof ks);
    if (KPADReadEx((KPADChan)chan, &ks, 1, &kerr) < 1 || kerr != KPAD_ERROR_OK) return;
    switch (ks.extensionType) {
    case WPAD_EXT_PRO_CONTROLLER:
        in->lx = dz(ks.pro.leftStick.x); in->ly = dz(ks.pro.leftStick.y);
        in->jump = (ks.pro.hold & WPAD_PRO_BUTTON_A) != 0;
        in->jumpPressed = (ks.pro.trigger & WPAD_PRO_BUTTON_A) != 0;
        in->reset = (ks.pro.trigger & WPAD_PRO_BUTTON_MINUS) != 0;
        in->start = (ks.pro.trigger & WPAD_PRO_BUTTON_PLUS) != 0;
        in->back = (ks.pro.trigger & WPAD_PRO_BUTTON_B) != 0;
        in->rx = dz(ks.pro.rightStick.x); in->ry = dz(ks.pro.rightStick.y);
        break;
    case WPAD_EXT_CLASSIC:
    case WPAD_EXT_MPLUS_CLASSIC:
        in->lx = dz(ks.classic.leftStick.x); in->ly = dz(ks.classic.leftStick.y);
        in->jump = (ks.classic.hold & WPAD_CLASSIC_BUTTON_A) != 0;
        in->jumpPressed = (ks.classic.trigger & WPAD_CLASSIC_BUTTON_A) != 0;
        in->reset = (ks.classic.trigger & WPAD_CLASSIC_BUTTON_MINUS) != 0;
        in->start = (ks.classic.trigger & WPAD_CLASSIC_BUTTON_PLUS) != 0;
        in->back = (ks.classic.trigger & WPAD_CLASSIC_BUTTON_B) != 0;
        in->rx = dz(ks.classic.rightStick.x); in->ry = dz(ks.classic.rightStick.y);
        break;
    case WPAD_EXT_NUNCHUK:
    case WPAD_EXT_MPLUS_NUNCHUK:
        in->lx = dz(ks.nunchuk.stick.x); in->ly = dz(ks.nunchuk.stick.y);
        in->jump = ((ks.hold | ks.nunchuk.hold) & (WPAD_BUTTON_A | WPAD_NUNCHUK_BUTTON_Z)) != 0;
        in->jumpPressed = ((ks.trigger | ks.nunchuk.trigger) & (WPAD_BUTTON_A | WPAD_NUNCHUK_BUTTON_Z)) != 0;
        in->reset = (ks.trigger & WPAD_BUTTON_1) != 0;
        in->start = (ks.trigger & WPAD_BUTTON_2) != 0;
        in->back = (ks.trigger & WPAD_BUTTON_B) != 0;
        break;
    default:                                              /* Wiimote seule, tenue verticalement */
        if (ks.hold & WPAD_BUTTON_UP) in->ly += 1.0f;
        if (ks.hold & WPAD_BUTTON_DOWN) in->ly -= 1.0f;
        if (ks.hold & WPAD_BUTTON_RIGHT) in->lx += 1.0f;
        if (ks.hold & WPAD_BUTTON_LEFT) in->lx -= 1.0f;
        in->jump = (ks.hold & WPAD_BUTTON_A) != 0;
        in->jumpPressed = (ks.trigger & WPAD_BUTTON_A) != 0;
        in->reset = (ks.trigger & WPAD_BUTTON_1) != 0;
        in->start = (ks.trigger & WPAD_BUTTON_2) != 0;
        in->back = (ks.trigger & WPAD_BUTTON_B) != 0;
        break;
    }
}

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
    app_set_multi(true);                                  /* START -> configuration : joueurs, manettes, personnages */
    app_set_source_name(0, "GAMEPAD");
    for (int i = 0; i < 4; i++) { char nm[16]; snprintf(nm, sizeof nm, "MANETTE %d", i + 1); app_set_source_name(1 + i, nm); }
    KPADInit();
    WPADEnableURCC(true);                                 /* Pro Controllers */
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
        Input src[5];
        src[0] = in;                                           /* source 0 = GamePad, 1-4 = manettes sans fil */
        for (int i = 0; i < 4; i++) read_kpad(i, &src[1 + i]);
        app_update_multi(&app, src, 5, dt);
        app_render(&app);

        present(SCREEN_TV, tvBuf, tvSize, tvPitch, SCALE, OFF_X, OFF_Y);
        present(SCREEN_DRC, drcBuf, drcSize, drcPitch, DRC_SCALE, DRC_OFF_X, DRC_OFF_Y);
    }

    KPADShutdown();
    MEMFreeToDefaultHeap(tvBuf);
    MEMFreeToDefaultHeap(drcBuf);
    OSScreenShutdown();
    proc_shutdown();
    return 0;
}
