/* Test de la logique de jeu (sans affichage) : plateformes fragiles, tapis d'accélération, portails. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "ps.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("ECHEC : %s\n", msg); fails++; } } while (0)

static const char *LEVEL =
    "name test\nstart 0 0 0\n"
    "box 0 -0.5 0 10 1 10 5DB04A\n"
    "crumble 0 -0.3 -8 4 0.6 4 C89B5A\n"       /* plateforme fragile : dessus à y = 0 */
    "boost 6 0 6 0\n"
    "portal -6 0 6 1\nportal 6 0 -6 1\n";

static Input none(void) { Input i; memset(&i, 0, sizeof i); i.px = i.py = -1; return i; }

int main(void) {
    static SceneData sc; static Game g;
    CHECK(scene_parse(LEVEL, (int)strlen(LEVEL), &sc), "scene_parse");
    CHECK(sc.ncrumbles == 1 && sc.nboosts == 1 && sc.nportals == 2, "comptage des objets");
    Input in = none();

    /* 1. plateforme fragile */
    game_init(&g, &sc);
    g.p.pos = v3(0, 0.0f, -8); g.p.vel = v3(0, 0, 0);
    for (int i = 0; i < 20; i++) game_update(&g, &in, 1 / 60.0f);
    CHECK(g.p.onGround, "debout sur la plateforme fragile");
    CHECK(g.cr[0] > 0, "la minuterie demarre");
    for (int i = 0; i < 60; i++) game_update(&g, &in, 1 / 60.0f);             /* > 0,6 s : elle tombe */
    CHECK(g.cr[0] >= 0.6f, "la plateforme est tombee");
    CHECK(g.p.pos.y < -0.5f, "le joueur tombe avec elle");
    game_init(&g, &sc);                                                          /* réapparition sans joueur dessus */
    g.cr[0] = 3.55f;
    for (int i = 0; i < 20; i++) game_update(&g, &in, 1 / 60.0f);
    CHECK(g.cr[0] == 0.0f, "la plateforme reapparait");

    /* 2. tapis d'accélération (cap 0° = vers -Z) */
    game_init(&g, &sc);
    g.p.pos = v3(6, 0, 6); g.p.vel = v3(0, 0, 0);
    float vmax = 0;
    for (int i = 0; i < 20; i++) { game_update(&g, &in, 1 / 60.0f); float v = -g.p.vel.z; if (v > vmax) vmax = v; }
    CHECK(vmax > 12.0f, "le tapis accelere vers -Z");

    /* 3. portails */
    game_init(&g, &sc);
    g.p.pos = v3(-6, 0, 6); g.p.vel = v3(0, 0, 0);
    for (int i = 0; i < 5; i++) game_update(&g, &in, 1 / 60.0f);
    CHECK(fabsf(g.p.pos.x - 6.0f) < 1.0f && fabsf(g.p.pos.z + 6.0f) < 1.0f, "teleportation vers l'autre portail");
    for (int i = 0; i < 30; i++) game_update(&g, &in, 1 / 60.0f);
    CHECK(fabsf(g.p.pos.x - 6.0f) < 1.0f, "pas de rebond immediat (delai de recharge)");

    /* 4. clés et portes */
    static const char *L2 = "name test2\nstart 0 0 0\nbox 0 -0.5 0 20 1 30 5DB04A\ndoor 0 2 -4 6 4 0.5 D4A82A\nkey 0 1 3\n";
    static SceneData sc2; static Game g2;
    CHECK(scene_parse(L2, (int)strlen(L2), &sc2), "scene_parse 2");
    CHECK(sc2.nkeys == 1 && sc2.ndoors == 1, "comptage cles / portes");
    game_init(&g2, &sc2);
    g2.p.pos = v3(0, 0, -1); Input fw = none(); fw.ly = 1.0f;
    for (int i = 0; i < 240; i++) game_update(&g2, &fw, 1 / 60.0f);
    CHECK(g2.p.pos.z > -4.0f && !g2.doorsOpened, "la porte fermee bloque le passage");
    g2.p.pos = v3(0, 0, 3);                                                     /* ramasse la clé */
    for (int i = 0; i < 5; i++) game_update(&g2, &in, 1 / 60.0f);
    CHECK(g2.keys == 1 && g2.doorsOpened, "la cle ouvre les portes");
    g2.p.pos = v3(0, 0, -1);
    float zmin = 0;
    for (int i = 0; i < 240; i++) { game_update(&g2, &fw, 1 / 60.0f); if (g2.p.pos.z < zmin) zmin = g2.p.pos.z; }
    CHECK(zmin < -6.0f, "on passe la porte ouverte");

    /* 5. saut mural : glissade le long du mur puis impulsion vers l'exterieur */
    static const char *L3 = "name wall\nstart 0 0 0\nbox 0 -0.5 0 20 1 20 5DB04A\nbox 0 6 -3 8 12 1 888888\n";
    static SceneData sc3; static Game g3;
    CHECK(scene_parse(L3, (int)strlen(L3), &sc3), "scene_parse 3");
    game_init(&g3, &sc3);
    g3.p.pos = v3(0, 8, -2.05f); g3.p.vel = v3(0, 0, 0); g3.p.onGround = false;
    Input push = none(); push.ly = 1.0f;
    float vmin = 0;
    for (int i = 0; i < 40; i++) { game_update(&g3, &push, 1 / 60.0f); if (i > 4 && g3.p.vel.y < vmin) vmin = g3.p.vel.y; }
    CHECK(g3.p.wallT > 0, "contact mural detecte");
    CHECK(vmin > -3.3f, "glissade limitee le long du mur");
    Input jp = push; jp.jump = true; jp.jumpPressed = true;
    game_update(&g3, &jp, 1 / 60.0f);
    CHECK(g3.p.vel.z > 4.0f && g3.p.vel.y > 8.0f, "saut mural : repousse du mur et monte");
    game_init(&g3, &sc3);
    g3.p.pos = v3(0, 8, 3); g3.p.onGround = false;
    { Input z = none(); game_update(&g3, &z, 1 / 60.0f); }
    CHECK(g3.p.wallT <= 0, "pas de contact mural loin du mur");

    /* 6. pouvoirs, vies, bouclier */
    static const char *L4 = "name pw\nstart 0 0 0\nbox 0 -0.5 0 20 1 20 5DB04A\npower 0 0 -2 1\npower 2 0 -2 3\npower 4 0 -2 4\nhazard 0 0.2 4 2 0.4 2 D02020\n";
    static SceneData sc4; static Game g4;
    CHECK(scene_parse(L4, (int)strlen(L4), &sc4), "scene_parse 4");
    CHECK(sc4.npowers == 3 && sc4.powers[1].link == 3, "comptage des pouvoirs");
    game_set_lives(2);
    game_init(&g4, &sc4);
    CHECK(g4.lives == 2, "vies de depart");
    g4.p.pos = v3(0, 0, -2);
    { Input z = none(); for (int i = 0; i < 3; i++) game_update(&g4, &z, 1 / 60.0f); }
    CHECK(g4.powerGot[0] && g4.tSpeed > 7.0f, "pouvoir de vitesse ramasse");
    g4.p.pos = v3(2, 0, -2);
    { Input z = none(); game_update(&g4, &z, 1 / 60.0f); }
    CHECK(g4.tShield > 19.0f, "bouclier ramasse");
    g4.p.pos = v3(0, 0, 4);                                   /* danger : le bouclier absorbe le coup */
    { Input z = none(); game_update(&g4, &z, 1 / 60.0f); }
    CHECK(g4.lives == 2 && g4.tShield <= 0.0f && g4.state == 0, "le bouclier protege d'un danger");
    g4.p.pos = v3(0, 0, 4); g4.p.vel = v3(0, 0, 0);
    { Input z = none(); game_update(&g4, &z, 1 / 60.0f); }
    CHECK(g4.lives == 1 && g4.state == 0, "une vie perdue");
    g4.p.pos = v3(4, 0, -2);
    { Input z = none(); game_update(&g4, &z, 1 / 60.0f); }
    CHECK(g4.lives == 2, "le coeur rend une vie");
    g4.p.pos = v3(0, 0, 4); { Input z = none(); game_update(&g4, &z, 1 / 60.0f); }
    g4.p.pos = v3(0, 0, 4); { Input z = none(); game_update(&g4, &z, 1 / 60.0f); }
    CHECK(g4.state == 2, "plus de vies : game over");
    game_set_lives(0);

    /* 7. boss : l'arrivee ne s'ouvre qu'apres deux ecrasements */
    static const char *L5 = "name boss\nstart 0 0 8\nbox 0 -0.5 0 40 1 40 5DB04A\nboss 0 0 -6 6 0 6 2\ngoal 0 0 -14\nbonus 3\nintro BONJOUR|LA SUITE\n";
    static SceneData sc5; static Game g5;
    CHECK(scene_parse(L5, (int)strlen(L5), &sc5), "scene_parse 5");
    CHECK(sc5.nbosses == 1 && sc5.bosses[0].hp == 2 && sc5.bonusGems == 3 && sc5.intro && sc5.intro[0] == 'B', "boss, bonus et intro lus");
    game_init(&g5, &sc5);
    CHECK(g5.boss[0].alive && g5.boss[0].hp == 2 && g5.bossLeft == 0, "boss vivant au depart");
    g5.p.pos = v3(0, 0, -14); g5.p.vel = v3(0, 0, 0);
    { Input z = none(); for (int i = 0; i < 5; i++) game_update(&g5, &z, 1 / 60.0f); }
    CHECK(g5.state == 0, "arrivee fermee tant que le boss vit");
    for (int k = 0; k < 2; k++) {
        g5.boss[0].hit = 0; g5.p.pos = v3(g5.boss[0].pos.x, g5.boss[0].pos.y + 1.9f, g5.boss[0].pos.z); g5.p.vel = v3(0, -6, 0); g5.p.onGround = false;
        { Input z = none(); game_update(&g5, &z, 1 / 60.0f); }
    }
    CHECK(!g5.boss[0].alive && g5.state == 0, "boss vaincu par deux ecrasements");
    g5.p.pos = v3(0, 0, -14); g5.p.vel = v3(0, 0, 0);
    { Input z = none(); for (int i = 0; i < 3; i++) game_update(&g5, &z, 1 / 60.0f); }
    CHECK(g5.state == 1, "arrivee ouverte apres le boss");

    /* 8. deux joueurs : deux heros independants, vies / pouvoirs / camera partages */
    static const char *L6 = "name duo\nstart 0 0 0\nbox 0 -0.5 0 60 1 60 5DB04A\ncoin 8 0.8 0\ngoal 12 0 0\n";
    static SceneData sc6; static Game g6;
    CHECK(scene_parse(L6, (int)strlen(L6), &sc6), "scene_parse 6");
    sc6.camAuto = false; game_set_players(2); game_init(&g6, &sc6);
    CHECK(g6.two && g6.p2.pos.x > g6.p.pos.x + 0.5f, "le joueur 2 apparait a cote du joueur 1");
    { Input a1 = none(), a2 = none(); a2.lx = 1.0f;
      for (int i = 0; i < 40; i++) game_update2(&g6, &a1, &a2, 1 / 60.0f);
      CHECK(fabsf(g6.p.pos.x) < 0.05f && g6.p2.pos.x > 3.0f, "le joueur 2 bouge seul, le joueur 1 reste immobile");
      for (int i = 0; i < 60 && g6.coins == 0; i++) game_update2(&g6, &a1, &a2, 1 / 60.0f);
      CHECK(g6.coins == 1, "le joueur 2 ramasse les pieces");
      CHECK(g6.camTgt.x > g6.p.pos.x + 0.5f, "la camera vise le milieu des deux heros");
      g6.p2.pos = v3(50, 0, 0);
      game_update2(&g6, &a1, &a2, 1 / 60.0f);
      CHECK(fabsf(g6.p2.pos.x - g6.p.pos.x) < 3.0f, "un joueur trop loin rejoint l'autre");
      g6.p2.pos = v3(12, 0, 0); g6.p2.vel = v3(0, 0, 0); a2.lx = 0;
      for (int i = 0; i < 5; i++) game_update2(&g6, &a1, &a2, 1 / 60.0f);
      CHECK(g6.state == 1, "l'arrivee compte pour l'equipe");
    }
    /* 9. course : le premier arrive gagne, le retardataire n'est pas teleporte */
    game_set_race(true); game_init(&g6, &sc6);
    CHECK(g6.two && g6.race && g6.winner == 0, "mode course initialise");
    { Input a1 = none(), a2 = none();
      g6.p2.pos = v3(50, 0, 0); game_update2(&g6, &a1, &a2, 1 / 60.0f);
      CHECK(g6.p2.pos.x > 40.0f, "en course, le retardataire n'est pas teleporte");
      g6.p.pos = v3(0, 0, 0); g6.p2.pos = v3(12, 0, 0); g6.p2.vel = v3(0, 0, 0);
      for (int i = 0; i < 5; i++) game_update2(&g6, &a1, &a2, 1 / 60.0f);
      CHECK(g6.state == 1 && g6.winner == 2, "le joueur 2 arrive le premier : il gagne");
      game_init(&g6, &sc6); g6.p.pos = v3(12, 0, 0); g6.p.vel = v3(0, 0, 0); g6.p2.pos = v3(0, 0, 0);
      for (int i = 0; i < 5; i++) game_update2(&g6, &a1, &a2, 1 / 60.0f);
      CHECK(g6.state == 1 && g6.winner == 1, "le joueur 1 arrive le premier : il gagne");
    }
    game_set_race(false); game_set_players(1);
    game_init(&g6, &sc6);
    CHECK(!g6.two && !g6.race, "retour a un seul joueur");

    if (!fails) puts("OK : logique des objets");
    return fails ? 1 : 0;
}
