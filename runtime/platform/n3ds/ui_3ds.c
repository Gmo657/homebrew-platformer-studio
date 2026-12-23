/* Écran tactile du bas de la 3DS : dessin logiciel (320x240) du menu défini dans app.c, et lecture du toucher. */
#include <3ds.h>
#include "ps.h"

static u8 *fb;
static unsigned lastSig = 0xFFFFFFFFu;
static int redraw;

static void put(int x, int y, int w, int h, uint32_t c) {
    if (!fb) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > UI_W) w = UI_W - x;
    if (y + h > UI_H) h = UI_H - y;
    u8 b = c & 255, g = (c >> 8) & 255, r = (c >> 16) & 255;
    for (int i = 0; i < w; i++) {
        u8 *p = fb + ((x + i) * UI_H + (UI_H - 1 - y)) * 3;      /* framebuffer 3DS : colonnes, de bas en haut, BGR8 */
        for (int j = 0; j < h; j++, p -= 3) { p[0] = b; p[1] = g; p[2] = r; }
    }
}

void ui3ds_init(void) { gfxSetDoubleBuffering(GFX_BOTTOM, false); }

/* À appeler à chaque image : redessine si besoin, renvoie l'id du bouton touché (0 = aucun) */
int ui3ds_frame(const App *a, u32 down) {
    unsigned s = app_ui_signature(a);
    if (s != lastSig) { lastSig = s; redraw = 2; }
    if (redraw > 0) {
        u16 w, h;
        fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h);
        app_ui_draw(a, put);
        gfxFlushBuffers();
        redraw--;
    }
    if (down & KEY_TOUCH) {
        touchPosition tp; hidTouchRead(&tp);
        return app_ui_hit(a, tp.px, tp.py);
    }
    return 0;
}
