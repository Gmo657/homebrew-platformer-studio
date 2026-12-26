/* Test de l'appli : niveaux dans l'ordre, choix du personnage, écran de fin. */
#include <stdio.h>
#include <string.h>
#include "ps.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("ECHEC : %s\n", msg); fails++; } } while (0)
static Input none(void) { Input i; memset(&i, 0, sizeof i); i.px = i.py = -1; return i; }

static void press(App *a, Input *in) { in->start = true; app_update(a, in, 1 / 60.0f); in->start = false; app_update(a, in, 1 / 60.0f); }
static void open_sel(App *a, Input *in) {              /* ouvre le niveau choisi ; passe l'ecran d'histoire s'il y en a un */
    in->jumpPressed = true; app_update(a, in, 1 / 60.0f); in->jumpPressed = false;
    if (a->screen == 5) press(a, in);
}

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
    a.sel = 1; open_sel(&a, &in);
    CHECK(a.screen == 1, "niveau 2 verrouille tant que le 1 n'est pas fini");
    a.done[0] = true; open_sel(&a, &in);
    CHECK(a.screen == 2 && a.cur == 1, "niveau 2 s'ouvre apres le niveau 1");
    /* ecran de fin : seulement quand le dernier niveau restant est termine */
    app_init(&a, -1);
    int lastN = a.nlev - 1; while (lastN > 0 && level_open(lastN)->bonusGems > 0) lastN--;      /* dernier niveau normal (hors bonus) */
    for (int i = 0; i < lastN; i++) a.done[i] = true;
    a.screen = 1; a.sel = lastN; open_sel(&a, &in);
    CHECK(a.screen == 2 && a.cur == lastN, "dernier niveau ouvert");
    a.game.state = 1; a.game.finished = true;
    app_update(&a, &in, 1 / 60.0f);
    if (a.screen == 5) CHECK(a.storyOut, "texte apres le niveau");
    for (int k = 0; k < 3 && a.screen == 5; k++) press(&a, &in);
    app_update(&a, &in, 1 / 60.0f);
    CHECK(a.screen == 4, "ecran de fin apres le dernier niveau (les bonus ne comptent pas)");
    in.start = true; app_update(&a, &in, 1 / 60.0f); in.start = false;
    CHECK(a.screen == 0, "retour au titre");
    /* fantome : la course est enregistree, le record la conserve, elle est relue a la reouverture du niveau */
    app_init(&a, -1);
    a.timerOn = true; a.screen = 1; a.sel = 0; open_sel(&a, &in);
    in.ly = 1.0f; for (int i = 0; i < 90; i++) app_update(&a, &in, 1 / 60.0f); in.ly = 0;
    CHECK(app_ghost_samples(0) >= 25, "course enregistree (20 echantillons par seconde)");
    a.game.state = 1; a.game.time = 4.0f; app_update(&a, &in, 1 / 60.0f);
    CHECK(a.newRecord && app_ghost_samples(1) >= 25, "nouveau record : fantome conserve");
    app_init(&a, -1); a.timerOn = true; a.screen = 1; a.sel = 0; open_sel(&a, &in);
    CHECK(app_ghost_samples(1) >= 25, "fantome relu depuis le fichier");
    /* histoire : texte d'introduction avant le niveau 1, puis le niveau demarre */
    app_init(&a, -1); a.screen = 1; a.sel = 0;
    in.jumpPressed = true; app_update(&a, &in, 1 / 60.0f); in.jumpPressed = false;
    CHECK(a.screen == 5 && !a.storyOut && a.storyLv == 0, "texte d'introduction avant le niveau 1");
    press(&a, &in);
    CHECK(a.screen == 2 && a.cur == 0, "le niveau demarre apres le texte");
    /* mondes et niveaux bonus */
    CHECK(game_meta()->nworlds == 4, "4 mondes dans la demo");
    int b = -1; for (int i = 0; i < a.nlev; i++) if (level_open(i)->bonusGems > 0) b = i;
    CHECK(b > 0, "un niveau bonus existe");
    if (b > 0) {
        int need = level_open(b)->bonusGems;
        app_init(&a, -1); for (int i = 0; i < b; i++) a.done[i] = true;
        a.screen = 1; a.sel = b; open_sel(&a, &in);
        CHECK(a.screen == 1, "bonus verrouille sans gemmes");
        for (int i = 0; i < need; i++) a.full[i] = true;
        open_sel(&a, &in);
        CHECK(a.screen == 2 && a.cur == b, "bonus ouvert avec assez de gemmes");
    }
    /* 2 joueurs : le choix n'existe que si la plateforme a deux manettes ; haut / bas sur l'ecran titre */
    app_init(&a, -1);
    in.ly = -1.0f; app_update(&a, &in, 1 / 60.0f); in.ly = 0; app_update(&a, &in, 1 / 60.0f);
    CHECK(a.players != 2, "pas de choix 2 joueurs sans deuxieme manette");
    app_set_multi(true);
    in.ly = -1.0f; app_update(&a, &in, 1 / 60.0f); in.ly = 0; app_update(&a, &in, 1 / 60.0f);
    CHECK(a.players == 2, "haut / bas : 2 joueurs");
    a.screen = 1; a.sel = 1; a.done[0] = true; open_sel(&a, &in);
    CHECK(a.screen == 2 && a.game.two, "le niveau demarre a deux");
    a.game.state = 1; a.game.time = 3.0f; app_update(&a, &in, 1 / 60.0f);
    CHECK(!a.newRecord, "pas de record en mode 2 joueurs");
    app_set_multi(false);

    if (!fails) puts("OK : niveaux ordonnes, personnages, fin");
    return fails ? 1 : 0;
}
