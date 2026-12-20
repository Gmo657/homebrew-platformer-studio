/* Écrans titre / menu des niveaux et boucle d'application, communs à toutes les plateformes.
 * Tout est dessiné avec gfx_rect (rectangles) : police 5x7 intégrée, logo en bandes de pixels. */
#include "ps.h"
#include <string.h>

/* ---------- police 5x7 ---------- */
static const char FONT_CHARS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:-!?/+',()><*";
static const unsigned char FONT[][7] = {
    /* A */ { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 },
    /* B */ { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E },
    /* C */ { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E },
    /* D */ { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E },
    /* E */ { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F },
    /* F */ { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 },
    /* G */ { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F },
    /* H */ { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 },
    /* I */ { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E },
    /* J */ { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C },
    /* K */ { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 },
    /* L */ { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F },
    /* M */ { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 },
    /* N */ { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 },
    /* O */ { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
    /* P */ { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 },
    /* Q */ { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D },
    /* R */ { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 },
    /* S */ { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E },
    /* T */ { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 },
    /* U */ { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
    /* V */ { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 },
    /* W */ { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A },
    /* X */ { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 },
    /* Y */ { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 },
    /* Z */ { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F },
    /* 0 */ { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E },
    /* 1 */ { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },
    /* 2 */ { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F },
    /* 3 */ { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E },
    /* 4 */ { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 },
    /* 5 */ { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E },
    /* 6 */ { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E },
    /* 7 */ { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },
    /* 8 */ { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E },
    /* 9 */ { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C },
    /* . */ { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C },
    /* : */ { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 },
    /* - */ { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 },
    /* ! */ { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 },
    /* ? */ { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 },
    /* / */ { 0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10 },
    /* + */ { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 },
    /* apostrophe */ { 0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 },
    /* , */ { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 },
    /* ( */ { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 },
    /* ) */ { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 },
    /* > */ { 0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10 },
    /* < */ { 0x01, 0x02, 0x04, 0x08, 0x04, 0x02, 0x01 },
    /* * */ { 0x00, 0x15, 0x0E, 0x1F, 0x0E, 0x15, 0x00 },
};

static int glyph_of(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    for (int i = 0; FONT_CHARS[i]; i++) if (FONT_CHARS[i] == c) return i;
    return -1;
}
int text_width(const char *s, int scale) { int n = 0; while (*s++) n++; return n ? n * 6 * scale - scale : 0; }

void text_draw(int x, int y, int scale, const char *s, uint32_t color) {
    for (; *s; s++, x += 6 * scale) {
        int g = glyph_of(*s);
        if (g < 0) continue;
        for (int r = 0; r < 7; r++) {
            int bits = FONT[g][r], c = 0;
            while (c < 5) {
                if (!((bits >> (4 - c)) & 1)) { c++; continue; }
                int c0 = c;
                while (c < 5 && ((bits >> (4 - c)) & 1)) c++;
                gfx_rect(x + c0 * scale, y + r * scale, (c - c0) * scale, scale, color);
            }
        }
    }
}

static void text_center(int y, int scale, const char *s, uint32_t color, uint32_t shadow) {
    int x = (GFX_W - text_width(s, scale)) / 2;
    if (shadow != 0xFFFFFFFF) text_draw(x + scale, y + scale, scale, s, shadow);
    text_draw(x, y, scale, s, color);
}

/* ---------- état ---------- */
#define COLS 4
#define TW 84
#define TH 54
#define GAP 10
#define TX0 ((GFX_W - (COLS * TW + (COLS - 1) * GAP)) / 2)
#define TY0 46
#define ROWS 3

static uint32_t t_sky[PS_MAX_LEVELS];
static char t_name[PS_MAX_LEVELS][30];
static int last_px = -2, last_py = -2;

static void level_cache(int n) {
    for (int i = 0; i < n; i++) {
        const SceneData *s = level_open(i);
        t_sky[i] = s ? s->sky : 0x7EC8F0;
        const char *nm = s && s->name ? s->name : "";
        int k = 0;
        while (nm[k] && k < 29) { t_name[i][k] = nm[k]; k++; }
        t_name[i][k] = 0;
    }
}

static void open_level(App *a, int i) {
    const SceneData *s = level_open(i);
    if (!s) return;
    a->sc = s; a->cur = i;
    gfx_level(s);
    game_init(&a->game, s);
    a->screen = 2;
    audio_music_slot(CLIP_LEVEL0 + i);
}

static void go_menu(App *a) { a->screen = 1; audio_music_slot(CLIP_TITLE); }

void app_init(App *a, int startLevel) {
    memset(a, 0, sizeof *a);
    audio_init();
    game_audio_setup();
    a->nlev = level_count();
    if (a->nlev > PS_MAX_LEVELS) a->nlev = PS_MAX_LEVELS;
    level_cache(a->nlev);
    last_px = last_py = -2;
    if (startLevel >= 0 && startLevel < a->nlev) { a->direct = true; open_level(a, startLevel); }
    else { a->screen = 0; audio_music_slot(CLIP_TITLE); }
}

static int edge(float v, float *prev) {
    int e = 0;
    if (v > 0.6f && *prev <= 0.6f) e = 1; else if (v < -0.6f && *prev >= -0.6f) e = -1;
    *prev = v; return e;
}

static void tile_pos(const App *a, int i, int *x, int *y) {
    int first = a->sel / COLS - (ROWS - 1);
    if (first < 0) first = 0;
    int row = i / COLS - first;
    *x = TX0 + (i % COLS) * (TW + GAP);
    *y = TY0 + row * (TH + 10);
    if (row < 0 || row >= ROWS) *y = -1000;
}

static int tile_at(const App *a, int px, int py) {
    for (int i = 0; i < a->nlev; i++) {
        int x, y; tile_pos(a, i, &x, &y);
        if (px >= x && px < x + TW && py >= y && py < y + TH) return i;
    }
    return -1;
}

void app_update(App *a, const Input *in, float dt) {
    a->t += dt;
    float h = in->lx + in->rx; if (h > 1) h = 1; if (h < -1) h = -1;
    int hx = edge(h, &a->ax), vy = edge(in->ly, &a->ay);
    bool ok = in->jumpPressed || in->start;

    if (a->screen == 3) {                                   /* crédits : n'importe quelle validation revient au titre */
        if (ok || in->back || in->click || in->reset) a->screen = 0;
    } else if (a->screen == 0) {
        if (in->reset || (in->click && in->py >= 205)) a->screen = 3;
        else if (ok || in->click) { a->screen = 1; a->sel = 0; }
        else if (in->back) a->quit = true;
    } else if (a->screen == 1) {
        if (hx) a->sel += hx;
        if (vy) a->sel -= vy * COLS;
        if (a->sel < 0) a->sel = 0;
        if (a->sel >= a->nlev) a->sel = a->nlev - 1;
        if (in->px >= 0 && (in->px != last_px || in->py != last_py)) {
            int t = tile_at(a, in->px, in->py);
            if (t >= 0) a->sel = t;
            last_px = in->px; last_py = in->py;
        }
        if (in->click && in->px >= 0) { int t = tile_at(a, in->px, in->py); if (t >= 0) { a->sel = t; open_level(a, t); } }
        else if (ok) open_level(a, a->sel);
        else if (in->back) { a->screen = 0; }
    } else {
        game_update(&a->game, in, dt);
        if (a->direct) {
            if (a->game.finished) game_init(&a->game, a->sc);
        } else if (in->start || in->back) {
            go_menu(a);
        } else if (a->game.finished) {
            a->done[a->cur] = true;
            a->sel = a->cur + 1 < a->nlev ? a->cur + 1 : a->cur;
            go_menu(a);
        }
    }
}

/* ---------- rendu 2D ---------- */
static uint32_t mix(uint32_t a, uint32_t b, int k /*0..256*/) {
    int r = (int)(((a >> 16) & 255) * (256 - k) + ((b >> 16) & 255) * k) >> 8;
    int g = (int)(((a >> 8) & 255) * (256 - k) + ((b >> 8) & 255) * k) >> 8;
    int bl = (int)((a & 255) * (256 - k) + (b & 255) * k) >> 8;
    return (uint32_t)((r << 16) | (g << 8) | bl);
}

static void background(const App *a, uint32_t sky) {
    uint32_t top = mix(sky, 0x1030A0, 150);
    for (int y = 0; y < 200; y += 8) gfx_rect(0, y, GFX_W, 8, mix(top, sky, y * 256 / 200));
    for (int i = 0; i < 4; i++) {                                    /* nuages qui défilent */
        float x = a->t * (6.0f + i * 3.0f) + i * 110.0f;
        int cx = (int)x % (GFX_W + 80) - 60;
        int cy = 20 + i * 38;
        gfx_rect(cx, cy, 44, 10, 0xF4F8FF); gfx_rect(cx + 8, cy - 6, 26, 8, 0xF4F8FF);
    }
    gfx_rect(0, 200, GFX_W, 40, 0x3FA34D);
    gfx_rect(0, 200, GFX_W, 5, 0x6BD66F);
    for (int x = 0; x < GFX_W; x += 40) gfx_rect(x + ((int)(a->t * 20) % 40), 214, 20, 4, 0x2F8A3D);
}

static void hero(const App *a) {                                      /* petit héros qui saute */
    int x = 60 + (int)(a->t * 70) % 300;
    float ph = a->t * 5.0f; ph -= (float)(int)(ph / 3.14159f) * 3.14159f;
    int jump = (int)(sinf(ph) * 34.0f);
    int y = 200 - 24 - jump;
    gfx_rect(x, y + 10, 12, 14, 0x2F6FDB);
    gfx_rect(x + 1, y, 10, 10, 0xF2C29B);
    gfx_rect(x + 8, y + 3, 3, 3, 0xD04030);
}

static void draw_logo(const GameMeta *m, int cy) {
    int s = 300 / m->logoW; int s2 = 110 / m->logoH; if (s2 < s) s = s2;
    if (s < 1) s = 1;
    if (s > 4) s = 4;
    int ox = (GFX_W - m->logoW * s) / 2, oy = cy - (m->logoH * s) / 2;
    for (int i = 0; i < m->nlogo; i++)
        gfx_rect(ox + m->logo[i].x * s, oy + m->logo[i].y * s, m->logo[i].w * s, s, m->logo[i].color);
}

static void draw_title_screen(const App *a) {
    const GameMeta *m = game_meta();
    if (m && m->nlogo > 0 && m->logoW > 0 && m->logoH > 0) draw_logo(m, 84);
    else if (m && m->title) {
        int sc = 5; while (sc > 1 && text_width(m->title, sc) > 372) sc--;
        text_center(60 - sc * 3, sc, m->title, 0xFFE24A, 0x402000);
    }
    if (m && m->subtitle && m->subtitle[0]) text_center(142, 1, m->subtitle, 0xFFFFFF, 0x203060);
    if (((int)(a->t * 2.0f)) % 2 == 0) text_center(168, 2, "APPUYEZ SUR START", 0xFFFFFF, 0x203060);
    text_center(214, 1, "SELECT: CREDITS", 0xFFFFFF, 0x203060);
    text_center(228, 1, "HOMEBREW PLATFORMER STUDIO", 0xDDEEFF, 0xFFFFFFFF);
}

/* Écran « à propos » : qui a créé le jeu et avec quoi */
static void draw_credits(const App *a) {
    (void)a;
    const GameMeta *m = game_meta();
    gfx_rect(40, 14, 320, 208, 0x102040);
    gfx_rect(40, 14, 320, 3, 0xFFE24A); gfx_rect(40, 219, 320, 3, 0xFFE24A);
    gfx_rect(40, 14, 3, 208, 0xFFE24A); gfx_rect(357, 14, 3, 208, 0xFFE24A);
    text_center(26, 2, "A PROPOS", 0xFFE24A, 0x402000);
    if (m && m->title && m->title[0]) {
        int sc = 2; while (sc > 1 && text_width(m->title, sc) > 300) sc--;
        text_center(56, sc, m->title, 0xFFFFFF, 0x203060);
    }
    text_center(84, 1, "CE JEU A ETE CREE AVEC", 0xBBD0FF, 0xFFFFFFFF);
    text_center(100, 2, "HOMEBREW", 0xFFFFFF, 0x203060);
    text_center(120, 2, "PLATFORMER STUDIO", 0xFFFFFF, 0x203060);
    text_center(146, 1, "EDITEUR 3D POUR 3DS, WII ET WII U", 0xBBD0FF, 0xFFFFFFFF);
    text_center(162, 1, "CREE PAR GMO657", 0xFFE24A, 0xFFFFFFFF);
    text_center(176, 1, "CODE ECRIT AVEC CLAUDE (ANTHROPIC)", 0xFFFFFF, 0xFFFFFFFF);
    text_center(190, 1, "MOTEUR C - DEVKITPRO - CITRO3D", 0xFFFFFF, 0xFFFFFFFF);
    text_center(204, 1, "LICENCE MIT - B: RETOUR", 0xBBD0FF, 0xFFFFFFFF);
}

static void draw_menu(const App *a) {
    text_center(8, 2, "CHOISIR UN NIVEAU", 0xFFFFFF, 0x203060);
    char buf[48]; int k = 0;
    const char *pre = "NIVEAU ";
    while (*pre) buf[k++] = *pre++;
    int n = a->sel + 1;
    if (n >= 10) buf[k++] = (char)('0' + n / 10);
    buf[k++] = (char)('0' + n % 10); buf[k++] = ' '; buf[k++] = '-'; buf[k++] = ' ';
    for (const char *p = t_name[a->sel]; *p && k < 46; p++) buf[k++] = *p;
    buf[k] = 0;
    text_center(30, 1, buf, 0xFFE24A, 0x203060);
    int nd = 0; for (int i = 0; i < a->nlev; i++) nd += a->done[i];
    for (int i = 0; i < a->nlev; i++) {
        int x, y; tile_pos(a, i, &x, &y);
        if (y < 0) continue;
        if (i == a->sel) gfx_rect(x - 4, y - 4, TW + 8, TH + 8, ((int)(a->t * 6.0f) & 1) ? 0xFFFFFF : 0xFFD21E);
        gfx_rect(x, y, TW, TH, 0x202830);
        gfx_rect(x + 2, y + 2, TW - 4, TH - 4, t_sky[i]);
        gfx_rect(x + 2, y + TH - 14, TW - 4, 12, 0x3FA34D);
        char num[4]; int q = 0;
        if (i + 1 >= 10) num[q++] = (char)('0' + (i + 1) / 10);
        num[q++] = (char)('0' + (i + 1) % 10); num[q] = 0;
        text_draw(x + (TW - text_width(num, 3)) / 2 + 2, y + 12, 3, num, 0x203060);
        text_draw(x + (TW - text_width(num, 3)) / 2, y + 10, 3, num, 0xFFFFFF);
        if (a->done[i]) { gfx_rect(x + TW - 17, y + 5, 12, 12, 0x805A00); gfx_rect(x + TW - 16, y + 6, 10, 10, 0xFFD21E); gfx_rect(x + TW - 13, y + 9, 4, 4, 0xFFF2A0); }
    }
    char foot[32]; int f = 0;
    const char *t1 = "TERMINES ";
    while (*t1) foot[f++] = *t1++;
    foot[f++] = (char)('0' + nd / 10 % 10); foot[f++] = (char)('0' + nd % 10); foot[f++] = '/';
    foot[f++] = (char)('0' + a->nlev / 10 % 10); foot[f++] = (char)('0' + a->nlev % 10); foot[f] = 0;
    text_draw(8, 230, 1, foot, 0xFFFFFF);
    text_draw(GFX_W - 8 - text_width("A: JOUER  B: RETOUR", 1), 230, 1, "A: JOUER  B: RETOUR", 0xFFFFFF);
}

void app_render(App *a) {
    if (a->screen == 2) { game_render(&a->game); return; }
    uint32_t sky = a->nlev > 0 ? t_sky[a->screen == 1 ? a->sel : 0] : 0x7EC8F0;
    gfx_begin(sky, v3(0, 0, 0), v3(0, 0, -1), 60.0f);
    background(a, sky);
    if (a->screen == 0) { draw_title_screen(a); hero(a); }
    else if (a->screen == 3) draw_credits(a);
    else draw_menu(a);
    gfx_end();
}
