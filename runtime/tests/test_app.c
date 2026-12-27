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
    /* 2 joueurs : configuration (nombre, manettes, personnages) ; la manette de chaque joueur est celle ou A a ete presse */
    {
        Input sr[2]; Input z; memset(&z, 0, sizeof z); z.px = z.py = -1;
        #define SRC0() do { sr[0] = z; sr[1] = z; } while (0)
        #define TICKM(N) do { for (int q = 0; q < (N); q++) { app_update_multi(&a, sr, 2, 1 / 60.0f); } SRC0(); } while (0)
        app_init(&a, -1); SRC0();
        sr[0].start = true; TICKM(1); TICKM(2);
        CHECK(a.screen == 1, "sans manettes multiples : START ouvre le menu des niveaux");
        app_init(&a, -1); SRC0(); app_set_multi(true);
        sr[0].start = true; TICKM(1); TICKM(40);
        CHECK(a.screen == 6 && a.setupStep == 0, "START ouvre la configuration");
        sr[1].lx = 1.0f; TICKM(1); TICKM(3);
        CHECK(a.players == 2 && !a.race, "choix de 2 joueurs en coop (n'importe quelle manette)");
        sr[1].lx = 1.0f; TICKM(1); TICKM(3);
        CHECK(a.players == 2 && a.race, "deuxieme appui : course");
        sr[1].lx = 1.0f; TICKM(1); TICKM(3);
        CHECK(a.players == 1 && !a.race, "troisieme appui : retour a 1 joueur");
        sr[1].lx = 1.0f; TICKM(1); TICKM(3);
        CHECK(a.players == 2 && !a.race, "quatrieme appui : coop de nouveau");
        sr[0].jumpPressed = true; TICKM(1); TICKM(40);
        CHECK(a.setupStep == 1, "etape association des manettes");
        sr[1].jumpPressed = true; TICKM(1); TICKM(40);
        CHECK(a.pad[0] == 1 && a.pad[1] == -1, "la manette 2 devient le joueur 1");
        sr[1].jumpPressed = true; TICKM(1);
        CHECK(a.pad[1] == -1, "une manette deja associee ne devient pas le joueur 2");
        TICKM(30); sr[0].jumpPressed = true; TICKM(1); TICKM(40);
        CHECK(a.pad[0] == 1 && a.pad[1] == 0 && a.setupStep == 2, "la manette 1 devient le joueur 2");
        int s1 = a.skin;
        sr[0].lx = 1.0f; TICKM(1); TICKM(3);
        CHECK(a.skin == s1 && a.setupStep == 2, "la manette du joueur 2 ne choisit pas le personnage du joueur 1");
        sr[1].lx = 1.0f; TICKM(1); TICKM(3);
        CHECK(a.skin != s1, "la manette du joueur 1 choisit son personnage");
        sr[1].jumpPressed = true; TICKM(1); TICKM(40);
        CHECK(a.setupStep == 3 && a.skin2 != a.skin, "personnage du joueur 2 : different du joueur 1");
        int s2 = a.skin2;
        sr[1].lx = 1.0f; TICKM(1); TICKM(3);
        CHECK(a.skin2 == s2, "la manette du joueur 1 ne choisit pas le personnage du joueur 2");
        sr[0].jumpPressed = true; TICKM(1); TICKM(40);
        CHECK(a.screen == 1, "configuration terminee : menu des niveaux");
        a.sel = 1; a.done[0] = true; sr[0].jumpPressed = true; TICKM(1);
        if (a.screen == 5) { sr[0].start = true; TICKM(1); }
        TICKM(2);
        CHECK(a.screen == 2 && a.game.two, "le niveau demarre a deux");
        float x1 = a.game.p.pos.x, z1 = a.game.p.pos.z, x2 = a.game.p2.pos.x, z2 = a.game.p2.pos.z;
        for (int i = 0; i < 40; i++) { sr[0].ly = 1.0f; app_update_multi(&a, sr, 2, 1 / 60.0f); SRC0(); }          /* seule la manette 1 (= joueur 2) avance */
        CHECK(fabsf(a.game.p.pos.z - z1) < 0.05f && fabsf(a.game.p.pos.x - x1) < 0.05f, "la manette du joueur 2 ne deplace pas le joueur 1");
        CHECK(fabsf(a.game.p2.pos.z - z2) + fabsf(a.game.p2.pos.x - x2) > 1.0f, "la manette du joueur 2 deplace le joueur 2");
        TICKM(90);                                                                                          /* le joueur 2 s'arrete */
        x1 = a.game.p.pos.x; z1 = a.game.p.pos.z; x2 = a.game.p2.pos.x; z2 = a.game.p2.pos.z;
        for (int i = 0; i < 40; i++) { sr[1].ly = 1.0f; app_update_multi(&a, sr, 2, 1 / 60.0f); SRC0(); }
        CHECK(fabsf(a.game.p2.pos.z - z2) + fabsf(a.game.p2.pos.x - x2) < 0.05f, "la manette du joueur 1 ne deplace pas le joueur 2");
        CHECK(fabsf(a.game.p.pos.z - z1) + fabsf(a.game.p.pos.x - x1) > 1.0f, "la manette du joueur 1 deplace le joueur 1");
        a.game.state = 1; a.game.time = 3.0f; app_update_multi(&a, sr, 2, 1 / 60.0f);
        CHECK(!a.newRecord, "pas de record en mode 2 joueurs");
        /* retour : B depuis la 1re etape ramene au titre */
        app_init(&a, -1); SRC0(); app_set_multi(true);
        sr[0].start = true; TICKM(1); TICKM(40); sr[0].back = true; TICKM(1);
        CHECK(a.screen == 0, "B quitte la configuration");
        /* 1 joueur : toutes les manettes servent, puis choix du personnage */
        app_init(&a, -1); SRC0(); app_set_multi(true);
        sr[0].start = true; TICKM(1); TICKM(40); sr[1].jumpPressed = true; TICKM(1); TICKM(40);
        CHECK(a.setupStep == 2 && a.players != 2, "1 joueur : directement le choix du personnage");
        sr[1].jumpPressed = true; TICKM(1); TICKM(2);
        CHECK(a.screen == 1, "1 joueur : menu des niveaux");
        #undef SRC0
        #undef TICKM
    }
    app_set_multi(false);

    if (!fails) puts("OK : niveaux ordonnes, personnages, fin");
    return fails ? 1 : 0;
}
