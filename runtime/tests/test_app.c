/* Test de l'appli : niveaux dans l'ordre, choix du personnage, écran de fin. */
#include <stdio.h>
#include <string.h>
#include "ps.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("ECHEC : %s\n", msg); fails++; } } while (0)
static Input none(void) { Input i; memset(&i, 0, sizeof i); i.px = i.py = -1; return i; }

int main(void) {
    static App a; Input in = none();
    app_init(&a, -1);
    CHECK(game_meta()->ordered, "niveaux dans l'ordre par defaut");
    CHECK(a.nlev >= 3, "assez de niveaux");
    /* personnage : droite / gauche sur l'ecran titre */
    int s0 = a.skin; in.lx = 1.0f; app_update(&a, &in, 1 / 60.0f); in.lx = 0; app_update(&a, &in, 1 / 60.0f);
    CHECK(a.skin == s0 + 1, "droite : personnage suivant");
    in.lx = -1.0f; app_update(&a, &in, 1 / 60.0f); in.lx = 0; app_update(&a, &in, 1 / 60.0f);
    in.lx = -1.0f; app_update(&a, &in, 1 / 60.0f); in.lx = 0; app_update(&a, &in, 1 / 60.0f);
    CHECK(a.skin == game_skin_count() - 1, "gauche : on boucle sur le dernier personnage");
    /* niveau verrouille */
    in.start = true; app_update(&a, &in, 1 / 60.0f); in.start = false;
    CHECK(a.screen == 1, "menu des niveaux");
    a.sel = 1; in.jumpPressed = true; app_update(&a, &in, 1 / 60.0f); in.jumpPressed = false;
    CHECK(a.screen == 1, "niveau 2 verrouille tant que le 1 n'est pas fini");
    a.done[0] = true; in.jumpPressed = true; app_update(&a, &in, 1 / 60.0f); in.jumpPressed = false;
    CHECK(a.screen == 2 && a.cur == 1, "niveau 2 s'ouvre apres le niveau 1");
    /* ecran de fin : seulement quand le dernier niveau restant est termine */
    app_init(&a, -1);
    for (int i = 0; i < a.nlev - 1; i++) a.done[i] = true;
    a.screen = 1; a.sel = a.nlev - 1; in.jumpPressed = true; app_update(&a, &in, 1 / 60.0f); in.jumpPressed = false;
    CHECK(a.screen == 2 && a.cur == a.nlev - 1, "dernier niveau ouvert");
    a.game.state = 1; a.game.finished = true;
    app_update(&a, &in, 1 / 60.0f); app_update(&a, &in, 1 / 60.0f);
    CHECK(a.screen == 4, "ecran de fin apres le dernier niveau");
    in.start = true; app_update(&a, &in, 1 / 60.0f); in.start = false;
    CHECK(a.screen == 0, "retour au titre");
    /* fantome : la course est enregistree, le record la conserve, elle est relue a la reouverture du niveau */
    app_init(&a, -1);
    a.timerOn = true; a.screen = 1; a.sel = 0; in.jumpPressed = true; app_update(&a, &in, 1 / 60.0f); in.jumpPressed = false;
    in.ly = 1.0f; for (int i = 0; i < 90; i++) app_update(&a, &in, 1 / 60.0f); in.ly = 0;
    CHECK(app_ghost_samples(0) >= 25, "course enregistree (20 echantillons par seconde)");
    a.game.state = 1; a.game.time = 4.0f; app_update(&a, &in, 1 / 60.0f);
    CHECK(a.newRecord && app_ghost_samples(1) >= 25, "nouveau record : fantome conserve");
    app_init(&a, -1); a.timerOn = true; a.screen = 1; a.sel = 0; in.jumpPressed = true; app_update(&a, &in, 1 / 60.0f); in.jumpPressed = false;
    CHECK(app_ghost_samples(1) >= 25, "fantome relu depuis le fichier");
    if (!fails) puts("OK : niveaux ordonnes, personnages, fin");
    return fails ? 1 : 0;
}
