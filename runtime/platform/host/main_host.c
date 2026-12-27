/* Backend PC (sans fenêtre) : simule le jeu avec un "bot" et écrit une capture PPM.
 * Sert à vérifier le moteur et le niveau sans console.
 * Usage : ps_host [images] [sortie.ppm] [rotation_camera] [level.txt] */
#include "ps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 400
#define H 240

/* Capture de l'écran tactile du bas (320x240) : PS_UI=fichier.ppm */
static uint32_t ui_px[UI_W * UI_H];
static void ui_put(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (i >= 0 && j >= 0 && i < UI_W && j < UI_H) ui_px[j * UI_W + i] = c;
}
static void write_ui(const char *path) {
    FILE *f = fopen(path, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
    for (int i = 0; i < UI_W * UI_H; i++) { unsigned char rgb[3] = { (ui_px[i] >> 16) & 255, (ui_px[i] >> 8) & 255, ui_px[i] & 255 }; fwrite(rgb, 1, 3, f); }
    fclose(f);
}

static void write_ppm(const char *path, const Frame *fr) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    fprintf(f, "P6\n%d %d\n255\n", fr->w, fr->h);
    for (int i = 0; i < fr->w * fr->h; i++) {
        uint32_t c = fr->px[i];
        fputc((c >> 16) & 255, f); fputc((c >> 8) & 255, f); fputc(c & 255, f);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    int frames = argc > 1 ? atoi(argv[1]) : 120;
    const char *out = argc > 2 ? argv[2] : "shot.ppm";
    float rot = argc > 3 ? (float)atof(argv[3]) : 0.0f;
    const char *mode = argc > 5 ? argv[5] : "play";            /* play | title | menu | menuN (N = niveau sélectionné) */

    static uint32_t px[W * H]; static float inv[W * H];
    Frame fr = { W, H, px, inv };
#ifdef PS_TEXT
    static char buf[1 << 20];
    if (argc > 4) {                                   /* jeu texte (game.txt) chargé à l'exécution */
        FILE *lf = fopen(argv[4], "rb");
        int n = lf ? (int)fread(buf, 1, sizeof buf, lf) : 0;
        if (lf) fclose(lf);
        if (!game_parse(buf, n)) { fprintf(stderr, "jeu invalide\n"); return 1; }
    }
#endif
    gfx_soft_attach(&fr); gfx_init(NULL);
    static App app;
    bool play = strcmp(mode, "play") == 0 || strncmp(mode, "level", 5) == 0;     /* levelN : joue le niveau N (1 = premier) */
    app_init(&app, strcmp(mode, "play") == 0 ? 0 : (strncmp(mode, "level", 5) == 0 ? atoi(mode + 5) - 1 : -1));
    if (getenv("PS_LANG")) app_set_lang(strcmp(getenv("PS_LANG"), "en") == 0 ? 1 : 0);      /* PS_LANG=en : captures en anglais */
    Input in; memset(&in, 0, sizeof in); in.px = in.py = -1;
    if (!play && strncmp(mode, "menu", 4) == 0) {
        in.start = true; app_update(&app, &in, 1.0f / 60.0f); in.start = false;
        int n = atoi(mode + 4);
        for (int i = 0; i < n; i++) { in.rx = 1.0f; app_update(&app, &in, 1.0f / 60.0f); in.rx = 0; app_update(&app, &in, 1.0f / 60.0f); }
    }
    if (strcmp(mode, "pause") == 0 || strcmp(mode, "win") == 0) {      /* titre -> menu -> niveau 1 -> pause / victoire */
        for (int k = 0; k < 2; k++) { in.start = true; app_update(&app, &in, 1.0f / 60.0f); in.start = false; app_update(&app, &in, 1.0f / 60.0f); }
        if (app.screen == 5) { in.start = true; app_update(&app, &in, 1.0f / 60.0f); in.start = false; app_update(&app, &in, 1.0f / 60.0f); }      /* texte d'introduction */
        for (int k = 0; k < 90; k++) app_update(&app, &in, 1.0f / 60.0f);          /* 1,5 s de jeu */
        if (mode[0] == 'p') { in.start = true; app_update(&app, &in, 1.0f / 60.0f); in.start = false; in.ly = -1.0f; app_update(&app, &in, 1.0f / 60.0f); in.ly = 0; }
        else { app.game.state = 1; app.game.stateT = 0; app_update(&app, &in, 1.0f / 60.0f); }
    }
    if (strcmp(mode, "end") == 0) { app.screen = 4; app.skin = 7; game_set_skin(7); for (int i = 0; i < app.nlev; i++) { app.done[i] = true; app.full[i] = i % 3 == 0; app.best[i] = 30.0f + (float)i; } }
    if (strncmp(mode, "skin", 4) == 0) { app.skin = atoi(mode + 4); game_set_skin(app.skin); }
    if (strcmp(mode, "story") == 0) { app.screen = 5; app.storyLv = 3; app.storyOut = true; }
    if (strcmp(mode, "credits") == 0) { in.reset = true; app_update(&app, &in, 1.0f / 60.0f); in.reset = false; }
    bool two = strcmp(mode, "two") == 0;      /* essai du mode 2 joueurs en passant par l'écran de configuration, avec 2 manettes simulées */
    Input src[2];
    #define SRC_RESET() do { memset(src, 0, sizeof src); src[0].px = src[0].py = src[1].px = src[1].py = -1; } while (0)
    #define MTICK(N) do { for (int q_ = 0; q_ < (N); q_++) { app_update_multi(&app, src, 2, 1.0f / 60.0f); } SRC_RESET(); } while (0)
    if (strncmp(mode, "setup", 5) == 0) {                          /* captures de l'écran de configuration : setup0 .. setup3 */
        app_set_multi(true); app.screen = 6; app.setupStep = mode[5] - '0'; app.players = 2;
        if (app.setupStep == 1) app.pad[0] = 1;
        if (app.setupStep >= 2) { app.pad[0] = 1; app.pad[1] = 0; }
    }
    if (two) {
        app_set_multi(true); SRC_RESET();
        src[0].start = true; MTICK(1); MTICK(40);                           /* titre -> configuration */
        src[0].lx = 1.0f; MTICK(1); MTICK(5);                               /* 2 joueurs */
        src[0].jumpPressed = true; MTICK(1); MTICK(40);                     /* OK */
        src[1].jumpPressed = true; MTICK(1); MTICK(30);                     /* la manette 2 devient le joueur 1 */
        src[0].jumpPressed = true; MTICK(1); MTICK(40);                     /* la manette 1 devient le joueur 2 */
        src[1].jumpPressed = true; MTICK(1); MTICK(30);                     /* personnage du joueur 1 */
        src[0].jumpPressed = true; MTICK(1); MTICK(30);                     /* personnage du joueur 2 */
        src[1].jumpPressed = true; MTICK(1); MTICK(2);                      /* niveau 1 */
        if (app.screen == 5) { src[1].start = true; MTICK(1); MTICK(2); }
        printf("pad: J1=manette %d, J2=manette %d, ecran=%d, deux=%d\n", app.pad[0], app.pad[1], app.screen, app.game.two);
    }
    for (int i = 0; i < frames; i++) {
        memset(&in, 0, sizeof in); in.px = in.py = -1;
        Input in2; memset(&in2, 0, sizeof in2); in2.px = in2.py = -1;
        if (two) { src[1].ly = 1.0f; src[0].ly = 0.7f; src[0].jump = (i % 60) < 25; src[0].jumpPressed = (i % 60) == 0; }
        if (play) {
            in.ly = 1.0f; in.rx = rot;
            in.jump = (i % 50) < 20;
            in.jumpPressed = (i % 50) == 0;
        }
        if (two) { app_update_multi(&app, src, 2, 1.0f / 60.0f); SRC_RESET(); } else app_update2(&app, &in, 0, 1.0f / 60.0f);
    }
    app_render(&app);
    write_ppm(out, &fr);
    if (getenv("PS_UI")) {
        app_ui_draw(&app, ui_put); write_ui(getenv("PS_UI"));
        /* test du toucher : le premier bouton doit être trouvé en son centre */
        UiBtn b[24]; int nb = app_ui_buttons(&app, b, 24);
        for (int i = 0; i < nb; i++) if (app_ui_hit(&app, b[i].x + b[i].w / 2, b[i].y + b[i].h / 2) != b[i].id) { fprintf(stderr, "ECHEC toucher bouton %d\n", b[i].id); return 1; }
    }
    const Game *g = &app.game;
    if (two) printf("joueur2=(%.2f, %.2f, %.2f) deux=%d\n", g->p2.pos.x, g->p2.pos.y, g->p2.pos.z, g->two);
    printf("[%s] ecran=%d images=%d pos=(%.2f, %.2f, %.2f) sol=%d pieces=%d/%d morts=%d etat=%d niveaux=%d\n",
           app.sc ? app.sc->name : "-", app.screen, frames, g->p.pos.x, g->p.pos.y, g->p.pos.z, g->p.onGround,
           g->coins, app.sc ? app.sc->ncoins : 0, g->deaths, g->state, app.nlev);
    return 0;
}
