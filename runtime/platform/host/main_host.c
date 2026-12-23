/* Backend PC (sans fenêtre) : simule le jeu avec un "bot" et écrit une capture PPM.
 * Sert à vérifier le moteur et le niveau sans console.
 * Usage : ps_host [images] [sortie.ppm] [rotation_camera] [level.txt] */
#include "ps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 400
#define H 240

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
    bool play = strcmp(mode, "play") == 0;
    app_init(&app, play ? 0 : -1);
    Input in; memset(&in, 0, sizeof in); in.px = in.py = -1;
    if (!play && strncmp(mode, "menu", 4) == 0) {
        in.start = true; app_update(&app, &in, 1.0f / 60.0f); in.start = false;
        int n = atoi(mode + 4);
        for (int i = 0; i < n; i++) { in.rx = 1.0f; app_update(&app, &in, 1.0f / 60.0f); in.rx = 0; app_update(&app, &in, 1.0f / 60.0f); }
    }
    if (strcmp(mode, "pause") == 0 || strcmp(mode, "win") == 0) {      /* titre -> menu -> niveau 1 -> pause / victoire */
        for (int k = 0; k < 2; k++) { in.start = true; app_update(&app, &in, 1.0f / 60.0f); in.start = false; app_update(&app, &in, 1.0f / 60.0f); }
        for (int k = 0; k < 90; k++) app_update(&app, &in, 1.0f / 60.0f);          /* 1,5 s de jeu */
        if (mode[0] == 'p') { in.start = true; app_update(&app, &in, 1.0f / 60.0f); in.start = false; in.ly = -1.0f; app_update(&app, &in, 1.0f / 60.0f); in.ly = 0; }
        else { app.game.state = 1; app.game.stateT = 0; app_update(&app, &in, 1.0f / 60.0f); }
    }
    if (strcmp(mode, "credits") == 0) { in.reset = true; app_update(&app, &in, 1.0f / 60.0f); in.reset = false; }
    for (int i = 0; i < frames; i++) {
        memset(&in, 0, sizeof in); in.px = in.py = -1;
        if (play) {
            in.ly = 1.0f; in.rx = rot;
            in.jump = (i % 50) < 20;
            in.jumpPressed = (i % 50) == 0;
        }
        app_update(&app, &in, 1.0f / 60.0f);
    }
    app_render(&app);
    write_ppm(out, &fr);
    const Game *g = &app.game;
    printf("[%s] ecran=%d images=%d pos=(%.2f, %.2f, %.2f) sol=%d pieces=%d/%d morts=%d etat=%d niveaux=%d\n",
           app.sc ? app.sc->name : "-", app.screen, frames, g->p.pos.x, g->p.pos.y, g->p.pos.z, g->p.onGround,
           g->coins, app.sc ? app.sc->ncoins : 0, g->deaths, g->state, app.nlev);
    return 0;
}
