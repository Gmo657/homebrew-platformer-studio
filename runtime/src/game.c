/* Logique de jeu : plateforme 3D (course, double saut, collisions AABB, plateformes mobiles, ressorts,
 * dangers, pièces, ennemis, checkpoints, arrivée) + caméra de poursuite lissée avec collision. */
#include "ps.h"
#include <string.h>

#define GRAVITY      (-26.0f)
#define RUN_SPEED    6.5f
#define JUMP_SPEED   10.5f
#define SPRING_SPEED 19.0f
#define STEP_HEIGHT  0.35f
#define EPS          1e-4f
#define PI_F         3.14159265f
#define DEG2RAD      0.01745329f

/* ---------- solides : plateformes fixes puis mobiles ---------- */
static int n_movers(const Game *g) { return g->sc->nmovers < PS_MAX_MOVERS ? g->sc->nmovers : PS_MAX_MOVERS; }
static int n_crumbles(const Game *g) { return g->sc->ncrumbles < PS_MAX_CRUMBLES ? g->sc->ncrumbles : PS_MAX_CRUMBLES; }
static int n_doors(const Game *g) { return g->sc->ndoors < PS_MAX_DOORS ? g->sc->ndoors : PS_MAX_DOORS; }
static int solid_count(const Game *g) { return g->sc->nboxes + n_movers(g) + n_crumbles(g) + n_doors(g); }
#define CRUMBLE_DELAY 0.6f      /* secousse avant la chute */
#define CRUMBLE_BACK  3.6f      /* réapparition */
#define BOOST_SPEED   17.0f
static SceneBox solid(const Game *g, int i) {
    if (i < g->sc->nboxes) return g->sc->boxes[i];
    int m = i - g->sc->nboxes;
    if (m >= n_movers(g) + n_crumbles(g)) {                                  /* porte : solide tant que toutes les clés ne sont pas ramassées */
        SceneBox d = g->sc->doors[m - n_movers(g) - n_crumbles(g)];
        if (g->doorsOpened) { d.pos = v3(0, -1000.0f, 0); d.size = v3(0, 0, 0); }
        return d;
    }
    if (m >= n_movers(g)) {                                                  /* plateforme fragile : solide tant qu'elle n'est pas tombée */
        int c = m - n_movers(g);
        SceneBox cb = g->sc->crumbles[c];
        if (g->cr[c] >= CRUMBLE_DELAY) { cb.pos = v3(0, -1000.0f, 0); cb.size = v3(0, 0, 0); }
        return cb;
    }
    SceneBox b = { g->mpos[m], g->sc->movers[m].size, g->sc->movers[m].color };
    return b;
}
static Vec3 mover_pos(const SceneData *sc, int i, float t) {
    const SceneMover *m = &sc->movers[i];
    float s = sinf(t * m->speed + (float)i);
    return v3(m->pos.x + m->range.x * s, m->pos.y + m->range.y * s, m->pos.z + m->range.z * s);
}

static float wrap_pi(float a) {
    while (a > PI_F) a -= 2 * PI_F;
    while (a < -PI_F) a += 2 * PI_F;
    return a;
}

typedef struct { const char *name; uint32_t legs, body, head, nose; } Skin;
static const Skin SKINS[] = {
    { "BLEU",   0x24408F, 0x2F6FDB, 0xF2C29B, 0xD04030 },
    { "ROUGE",  0x8F2424, 0xDB3030, 0xF2C29B, 0x2040C0 },
    { "VERT",   0x1F6B2E, 0x38B84C, 0xF2C29B, 0xE0B020 },
    { "JAUNE",  0xA07A10, 0xF0C020, 0xF2C29B, 0x2F6FDB },
    { "VIOLET", 0x55308F, 0x8E50DB, 0xF2C29B, 0xF0D040 },
    { "ROSE",   0xA8406F, 0xF070A8, 0xF2C29B, 0x8030B0 },
    { "ORANGE", 0x9A4A10, 0xF08A20, 0xF2C29B, 0x2F6FDB },
    { "NINJA",  0x15151C, 0x2A2A38, 0xE8C8A8, 0xD02020 },
    { "ROBOT",  0x4A5868, 0x8FA3B8, 0xC8D4E0, 0x40E0F0 },
};
#define N_SKINS ((int)(sizeof SKINS / sizeof SKINS[0]))
static int s_skin, s_skin2 = 1, s_players = 1;
int game_skin_count(void) { return N_SKINS; }
const char *game_skin_name(int i) { return SKINS[(i % N_SKINS + N_SKINS) % N_SKINS].name; }
static bool s_race;
void game_set_race(bool race) { s_race = race; }
void game_set_players(int n) { s_players = n >= 2 ? 2 : 1; }
void game_set_skin2(int i) { s_skin2 = (i % N_SKINS + N_SKINS) % N_SKINS; }
void game_set_skin(int i) { s_skin = (i % N_SKINS + N_SKINS) % N_SKINS; }
void game_skin_colors(int i, uint32_t *legs, uint32_t *body, uint32_t *head, uint32_t *nose) {
    const Skin *k = &SKINS[(i % N_SKINS + N_SKINS) % N_SKINS];
    *legs = k->legs; *body = k->body; *head = k->head; *nose = k->nose;
}

static bool s_gOn; static Vec3 s_gPos; static float s_gYaw;
void game_set_ghost(const Vec3 *pos, float yaw, bool on) { s_gOn = on && pos; if (pos) s_gPos = *pos; s_gYaw = yaw; }

static const Mesh *s_cmesh;                                       /* personnage importé choisi (NULL : héros en blocs) */
void game_set_character(const Mesh *m) { s_cmesh = m; }
static const Mesh *s_cmesh2;
void game_set_character2(const Mesh *m) { s_cmesh2 = m; }

/* Squelette automatique : fait pivoter jambes et bras autour de l'axe X (hanche / épaule).
 * phase : balancement de la marche ; amp : 0 (immobile) à 1 (course) ; air : pose de saut. */
int game_pose(const Mesh *m, float phase, float amp, bool air, MeshTri *out) {
    int n = m->ntris < PS_MAX_TRIS ? m->ntris : PS_MAX_TRIS;
    float sw = sinf(phase) * 0.75f * amp;
    float ang[5] = { 0, air ? 0.55f : sw, air ? -0.35f : -sw, air ? 2.1f : -sw * 0.9f, air ? 2.4f : sw * 0.9f };
    float cs[5], sn[5];
    for (int k = 0; k < 5; k++) { cs[k] = cosf(ang[k]); sn[k] = sinf(ang[k]); }
    for (int i = 0; i < n; i++) {
        out[i] = m->tris[i];
        int pt = m->part ? m->part[i] : 0;
        if (pt <= 0 || pt > 4) continue;
        float py = pt <= 2 ? m->hipY : m->shoulderY;
        for (int k = 0; k < 3; k++) {
            float y = out[i].v[k * 3 + 1] - py, z = out[i].v[k * 3 + 2];
            out[i].v[k * 3 + 1] = py + y * cs[pt] - z * sn[pt];
            out[i].v[k * 3 + 2] = y * sn[pt] + z * cs[pt];
        }
    }
    return n;
}

static int s_lives0;
void game_set_lives(int n) { s_lives0 = n < 0 ? 0 : (n > 9 ? 9 : n); }

static void respawn(Game *g) {
    g->p.pos = g->respawnPos;
    if (g->pass2) g->p.pos.x += 1.0f;                                /* le joueur 2 apparaît à côté */
    g->p.vel = v3(0, 0, 0);
    g->p.onGround = false;
    g->p.coyote = 0;
    g->p.airJumps = 1;
    for (int i = 0; i < PS_MAX_CRUMBLES; i++) g->cr[i] = 0;
    g->p.boostT = 0; g->p.portalCD = 0;
    g->p.wallT = 0; g->p.wjT = 0;
}

static void swap_players(Game *g) { Player t = g->p; g->p = g->p2; g->p2 = t; g->pass2 = !g->pass2; }

/* ---------- caméra ---------- */
static bool ray_aabb(Vec3 o, Vec3 d, Vec3 c, Vec3 h, float *tout) {
    float t0 = 0, t1 = 1e9f;
    const float oo[3] = { o.x, o.y, o.z }, dd[3] = { d.x, d.y, d.z }, cc[3] = { c.x, c.y, c.z }, hh[3] = { h.x, h.y, h.z };
    for (int i = 0; i < 3; i++) {
        float lo = cc[i] - hh[i], hi = cc[i] + hh[i];
        if (fabsf(dd[i]) < 1e-8f) { if (oo[i] < lo || oo[i] > hi) return false; continue; }
        float a = (lo - oo[i]) / dd[i], b = (hi - oo[i]) / dd[i];
        if (a > b) { float t = a; a = b; b = t; }
        if (a > t0) t0 = a;
        if (b < t1) t1 = b;
        if (t0 > t1) return false;
    }
    *tout = t0;
    return true;
}

static void update_camera(Game *g, const Input *in, float dt, bool snap) {
    const SceneData *sc = g->sc;
    Player *p = &g->p;

    bool manual = fabsf(in->rx) > 0.05f || fabsf(in->dyaw) > 1e-4f;
    g->camYaw += in->rx * 2.4f * dt + in->dyaw;
    g->camPitch += in->ry * 1.4f * dt + in->dpitch;
    if (g->camPitch < 0.06f) g->camPitch = 0.06f;
    if (g->camPitch > 1.35f) g->camPitch = 1.35f;
    g->camDist *= 1.0f - in->dzoom * 0.1f;
    if (g->camDist < 3.0f) g->camDist = 3.0f;
    if (g->camDist > 22.0f) g->camDist = 22.0f;

    /* 2 joueurs : la caméra suit le milieu des deux héros et recule quand ils s'éloignent */
    Vec3 fpos = p->pos, fvel = p->vel; float extra = 0.0f; bool fground = p->onGround;
    if (g->two) {
        const Player *q = &g->p2; float ex = q->pos.x - p->pos.x, ez = q->pos.z - p->pos.z;
        fpos = v3((p->pos.x + q->pos.x) * 0.5f, (p->pos.y + q->pos.y) * 0.5f, (p->pos.z + q->pos.z) * 0.5f);
        fvel = v3((p->vel.x + q->vel.x) * 0.5f, 0, (p->vel.z + q->vel.z) * 0.5f);
        extra = sqrtf(ex * ex + ez * ez) * 0.6f + fabsf(q->pos.y - p->pos.y) * 0.4f; if (extra > 10.0f) extra = 10.0f;
        fground = p->onGround || q->onGround;
    }
    float speed = sqrtf(fvel.x * fvel.x + fvel.z * fvel.z);

    /* Recentrage automatique derrière le joueur quand il avance sans toucher à la caméra */
    if (sc->camAuto && !manual && speed > 2.5f) {
        float d = wrap_pi(atan2f(fvel.x, -fvel.z) - g->camYaw);
        if (fabsf(d) < 1.75f) g->camYaw += d * fminf(1.0f, 1.3f * dt);
    }

    /* Cible : suit le joueur, avec un décalage vers l'avant et un suivi vertical amorti */
    float ty = fpos.y + 1.2f;
    float ky = fground ? 9.0f : 3.5f;
    if (snap) g->camTy = ty; else g->camTy += (ty - g->camTy) * fminf(1.0f, ky * dt);
    Vec3 tgt = v3(fpos.x + fvel.x * 0.10f, g->camTy, fpos.z + fvel.z * 0.10f);

    float cp = cosf(g->camPitch), sp = sinf(g->camPitch);
    float sy = sinf(g->camYaw), cy = cosf(g->camYaw);
    Vec3 back = v3(-sy * cp, sp, cy * cp);                 /* direction cible -> caméra (norme 1) */

    /* Collision : on rapproche la caméra si une plateforme s'interpose */
    float want = g->camDist + extra, hit = want;
    for (int i = 0; i < solid_count(g); i++) {
        SceneBox b = solid(g, i);
        Vec3 h = v3(b.size.x * 0.5f + 0.3f, b.size.y * 0.5f + 0.3f, b.size.z * 0.5f + 0.3f);
        float t;
        if (ray_aabb(tgt, back, b.pos, h, &t) && t > 0.001f && t - 0.1f < hit) hit = t - 0.1f;
    }
    if (hit < 1.2f) hit = 1.2f;
    if (snap || hit < g->camEff) g->camEff = hit;                       /* rapprochement immédiat */
    else g->camEff += (hit - g->camEff) * fminf(1.0f, 4.0f * dt);        /* éloignement progressif */

    float fov = sc->camFov + (speed > 7.0f ? 7.0f : speed) * 0.6f;      /* léger effet de vitesse */
    if (snap) g->camFov = fov; else g->camFov += (fov - g->camFov) * fminf(1.0f, 5.0f * dt);

    g->camTgt = tgt;
    g->camEye = v3add(tgt, v3mul(back, g->camEff));
}

/* ---------- initialisation ---------- */
void game_init(Game *g, const SceneData *sc) {
    memset(g, 0, sizeof *g);
    g->sc = sc;
    g->lives = s_lives0;
    g->respawnPos = sc->start;
    g->cpIdx = -1;
    respawn(g);
    g->race = false; g->winner = 0;
    if (s_players == 2) { g->two = true; g->race = s_race; g->p2 = g->p; swap_players(g); respawn(g); swap_players(g); }       /* joueur 2 : même départ, un pas à droite */
    for (int i = 0; i < sc->nenemies && i < PS_MAX_ENEMIES; i++) {
        g->en[i].pos = sc->enemies[i].pos;
        g->en[i].alive = true;
    }
    for (int i = 0; i < sc->nbosses && i < PS_MAX_BOSSES; i++) { g->boss[i].pos = sc->bosses[i].pos; g->boss[i].hp = sc->bosses[i].hp; g->boss[i].alive = true; g->boss[i].t = (float)i; }
    for (int i = 0; i < n_movers(g); i++) g->mpos[i] = mover_pos(sc, i, 0);
    g->camPitch = sc->camPitch * DEG2RAD;
    g->camDist = sc->camDist;
    Input none; memset(&none, 0, sizeof none);
    update_camera(g, &none, 0.0f, true);
}

/* ---------- collisions du joueur ---------- */
static bool overlap_box(Vec3 p, const SceneBox *b) {
    Vec3 h = v3mul(b->size, 0.5f);
    float hw = PS_PLAYER_W * 0.5f;
    return p.x + hw > b->pos.x - h.x + EPS && p.x - hw < b->pos.x + h.x - EPS &&
           p.y + PS_PLAYER_H > b->pos.y - h.y + EPS && p.y < b->pos.y + h.y - EPS &&
           p.z + hw > b->pos.z - h.z + EPS && p.z - hw < b->pos.z + h.z - EPS;
}

/* Déplacement sur un axe horizontal (0 = X, 2 = Z) avec marche automatique */
static void move_axis(Game *g, int axis, float delta) {
    Player *p = &g->p;
    float *c = axis == 0 ? &p->pos.x : &p->pos.z;
    float *v = axis == 0 ? &p->vel.x : &p->vel.z;
    *c += delta;
    float hw = PS_PLAYER_W * 0.5f;
    for (int i = 0; i < solid_count(g); i++) {
        SceneBox b = solid(g, i);
        if (!overlap_box(p->pos, &b)) continue;
        float top = b.pos.y + b.size.y * 0.5f;
        if (p->onGround && top - p->pos.y <= STEP_HEIGHT) { p->pos.y = top; continue; }
        float bc = axis == 0 ? b.pos.x : b.pos.z;
        float bh = (axis == 0 ? b.size.x : b.size.z) * 0.5f;
        *c = delta > 0 ? bc - bh - hw - EPS : bc + bh + hw + EPS;
        *v = 0;
        if (!p->onGround && fabsf(delta) > 1e-5f && top - p->pos.y > STEP_HEIGHT) {      /* contact mural */
            p->wallT = 0.12f; p->wallNx = axis == 0 ? (delta > 0 ? -1.0f : 1.0f) : 0.0f; p->wallNz = axis == 2 ? (delta > 0 ? -1.0f : 1.0f) : 0.0f;
        }
    }
}

static void move_y(Game *g, float delta) {
    Player *p = &g->p;
    p->pos.y += delta;
    p->onGround = false;
    for (int i = 0; i < solid_count(g); i++) {
        SceneBox b = solid(g, i);
        if (!overlap_box(p->pos, &b)) continue;
        if (delta <= 0) { p->pos.y = b.pos.y + b.size.y * 0.5f; p->onGround = true; }
        else            { p->pos.y = b.pos.y - b.size.y * 0.5f - PS_PLAYER_H - EPS; }
        p->vel.y = 0;
    }
}


/* ---------- effets : particules, ombre, animation ---------- */
static float rnd(Game *g) { g->rng = g->rng * 1664525u + 1013904223u; return (float)((g->rng >> 8) & 0xFFFF) / 65535.0f; }

static void burst(Game *g, Vec3 pos, int n, uint32_t color, float speed, float up) {
    for (int k = 0; k < n; k++) {
        int slot = -1; float low = 1e9f;
        for (int i = 0; i < PS_MAX_PARTS; i++) if (g->pt[i].life < low) { low = g->pt[i].life; slot = i; }
        if (slot < 0 || low > 0.0f) return;                                  /* tableau plein : on n'écrase pas */
        Particle *q = &g->pt[slot];
        float a = rnd(g) * 6.2832f, s = speed * (0.4f + rnd(g) * 0.6f);
        q->pos = pos; q->vel = v3(cosf(a) * s, up * (0.5f + rnd(g)), sinf(a) * s);
        q->max = q->life = 0.35f + rnd(g) * 0.35f; q->size = 0.10f + rnd(g) * 0.10f; q->color = color;
    }
}

/* Dégât (ennemi, danger) ou chute dans le vide (pit). Le bouclier absorbe un dégât ; sans vies (0) on réapparaît indéfiniment. */
static void hurt(Game *g, bool pit) {
    Player *p = &g->p;
    if (!pit && g->tShield > 0.0f) {
        g->tShield = 0.0f; burst(g, p->pos, 12, 0x60A8FF, 4.0f, 3.0f); p->vel.y = 8.0f; p->onGround = false; audio_play(SFX_STOMP);
        return;
    }
    g->deaths++; audio_play(SFX_DEATH);
    if (s_lives0 > 0) {
        g->lives--;
        if (g->lives <= 0) { g->lives = 0; g->state = 2; g->stateT = 0; return; }
    }
    respawn(g);
}

static void update_particles(Game *g, float dt) {
    for (int i = 0; i < PS_MAX_PARTS; i++) {
        Particle *q = &g->pt[i];
        if (q->life <= 0.0f) continue;
        q->life -= dt;
        q->vel.y -= 14.0f * dt;
        q->pos = v3add(q->pos, v3mul(q->vel, dt));
    }
}

/* Hauteur du sol sous le joueur (pour l'ombre) ; retourne false si rien dessous */
static bool ground_below(const Game *g, const Player *p, float *out) {
    float best = -1e9f; bool found = false;
    for (int i = 0; i < solid_count(g); i++) {
        SceneBox b = solid(g, i);
        float top = b.pos.y + b.size.y * 0.5f;
        if (top > p->pos.y + 0.15f || top <= best) continue;
        if (fabsf(p->pos.x - b.pos.x) <= b.size.x * 0.5f && fabsf(p->pos.z - b.pos.z) <= b.size.z * 0.5f) { best = top; found = true; }
    }
    *out = best; return found;
}

static void player_pass(Game *g, const Input *in, float dt, bool primary);
void game_update(Game *g, const Input *in, float dt) { game_update2(g, in, 0, dt); }
void game_update2(Game *g, const Input *in, const Input *in2, float dt) {
    const SceneData *sc = g->sc;
    g->t += dt;

    update_particles(g, dt);
    if (g->state == 1) {                       /* niveau gagné : on repart après 2,5 s */
        g->stateT += dt;
        g->confettiT -= dt;                    /* confettis autour du drapeau */
        if (g->confettiT <= 0.0f && g->stateT < 1.8f && sc->hasGoal) {
            g->confettiT = 0.12f;
            static const uint32_t cc[4] = { 0xFFD21E, 0x30C050, 0x3060E0, 0xE04040 };
            burst(g, v3(sc->goal.x, sc->goal.y + 3.0f, sc->goal.z), 3, cc[(int)(rnd(g) * 3.99f)], 3.0f, 7.0f);
        }
        update_camera(g, in, dt, false);
        if (g->stateT > 2.5f) g->finished = true;
        return;
    }
    if (g->state == 2) { g->stateT += dt; update_camera(g, in, dt, false); return; }          /* plus de vies : l'appli propose de recommencer */
    g->time += dt;
    if (g->tSpeed > 0) g->tSpeed -= dt;
    if (g->tJump > 0) g->tJump -= dt;
    if (g->tShield > 0) g->tShield -= dt;
    player_pass(g, in, dt, true);
    if (g->two && g->state == 0) {                                   /* joueur 2 : même physique, entrées de la 2e manette */
        static const Input idle;
        swap_players(g); player_pass(g, in2 ? in2 : &idle, dt, false); swap_players(g);
        float ex = g->p2.pos.x - g->p.pos.x, ez = g->p2.pos.z - g->p.pos.z;
        if (!g->race && (ex * ex + ez * ez > 22.0f * 22.0f || fabsf(g->p2.pos.y - g->p.pos.y) > 16.0f)) {      /* trop loin : le joueur 2 rejoint le 1 */
            g->p2.pos = v3(g->p.pos.x + 1.0f, g->p.pos.y, g->p.pos.z); g->p2.vel = v3(0, 0, 0);
        }
    }
    update_camera(g, in, dt, false);
}

/* Un joueur : déplacement, collisions, objets. primary = vrai pour le joueur 1 qui fait aussi avancer le monde (minuteries, boss) */
static void player_pass(Game *g, const Input *in, float dt, bool primary) {
    const SceneData *sc = g->sc;
    Player *p = &g->p;
    if (in->reset) respawn(g);

    /* Plateformes mobiles : on emporte le joueur s'il se tient dessus */
    for (int m = 0; m < n_movers(g); m++) {
        Vec3 np, old;
        if (primary) { np = mover_pos(sc, m, g->t); old = g->mpos[m]; g->mprev[m] = old; } else { np = g->mpos[m]; old = g->mprev[m]; }
        const SceneMover *mv = &sc->movers[m];
        float top = old.y + mv->size.y * 0.5f;
        if (p->onGround && fabsf(p->pos.y - top) < 0.1f &&
            fabsf(p->pos.x - old.x) < mv->size.x * 0.5f + PS_PLAYER_W * 0.5f &&
            fabsf(p->pos.z - old.z) < mv->size.z * 0.5f + PS_PLAYER_W * 0.5f)
            p->pos = v3add(p->pos, v3sub(np, old));
        if (primary) g->mpos[m] = np;
    }

    /* Déplacement relatif à la caméra */
    float sy = sinf(g->camYaw), cy = cosf(g->camYaw);
    Vec3 F = v3(sy, 0, -cy), R = v3(cy, 0, sy);
    Vec3 wish = v3add(v3mul(F, in->ly), v3mul(R, in->lx));
    float mag = sqrtf(v3dot(wish, wish));
    if (mag > 1.0f) wish = v3mul(wish, 1.0f / mag);
    if (p->boostT > 0) p->boostT -= dt;
    if (p->portalCD > 0) p->portalCD -= dt;
    Vec3 target = v3mul(wish, RUN_SPEED * (g->tSpeed > 0 ? 1.5f : 1.0f));
    if (p->boostT > 0) target = v3add(target, v3mul(p->boostDir, BOOST_SPEED * (p->boostT / 0.7f)));
    if (p->wjT > 0) p->wjT -= dt;
    if (p->wallT > 0) p->wallT -= dt;
    float acc = (p->onGround ? 55.0f : (p->wjT > 0 ? 7.0f : 22.0f)) * dt;
    float dx = target.x - p->vel.x, dz = target.z - p->vel.z;
    float dl = sqrtf(dx * dx + dz * dz);
    if (dl > acc) { dx *= acc / dl; dz *= acc / dl; }
    p->vel.x += dx; p->vel.z += dz;
    if (mag > 0.2f) p->yaw = atan2f(wish.x, -wish.z);

    /* Saut : coyote time, saut variable, double saut */
    const float JS = JUMP_SPEED * (g->tJump > 0 ? 1.3f : 1.0f);
    if (p->onGround) p->airJumps = 1;
    p->coyote = p->onGround ? 0.1f : p->coyote - dt;
    if (in->jumpPressed) {
        if (p->coyote > 0) { burst(g, p->pos, 4, 0xE8E8E0, 1.6f, 1.5f); p->vel.y = JS; p->coyote = 0; p->onGround = false; p->cutOk = true; audio_play(SFX_JUMP); }
        else if (p->wallT > 0 && !p->onGround) {                                           /* saut mural */
            burst(g, p->pos, 6, 0xE8E8E0, 2.0f, 0.8f); p->vel.y = JS * 0.95f; p->vel.x = p->wallNx * 7.5f; p->vel.z = p->wallNz * 7.5f;
            p->yaw = atan2f(p->wallNx, -p->wallNz); p->wallT = 0; p->wjT = 0.28f; p->airJumps = 1; p->cutOk = false; audio_play(SFX_DJUMP);
        }
        else if (p->airJumps > 0) { burst(g, p->pos, 6, 0xBFE8FF, 2.0f, 0.5f); p->vel.y = JS * 0.88f; p->airJumps--; p->cutOk = true; audio_play(SFX_DJUMP); }
    }
    if (p->cutOk && !in->jump && p->vel.y > 4.5f) p->vel.y = 4.5f;
    p->vel.y += GRAVITY * dt;
    if (p->wallT > 0 && !p->onGround && p->vel.y < -3.0f) {                           /* glissade le long du mur */
        p->vel.y = -3.0f;
        if (rnd(g) < 0.25f) burst(g, p->pos, 1, 0xE8E8E0, 0.8f, 0.3f);
    }
    if (p->vel.y < -40.0f) p->vel.y = -40.0f;

    move_axis(g, 0, p->vel.x * dt);
    move_axis(g, 2, p->vel.z * dt);
    bool wasGround = p->onGround; float vyBefore = p->vel.y;
    move_y(g, p->vel.y * dt);
    if (!wasGround && p->onGround && vyBefore < -6.0f) burst(g, p->pos, 7, 0xE8E8E0, 2.4f, 1.2f);     /* poussière à l'atterrissage */
    { float spd = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z);                                   /* animation de marche */
      if (p->onGround && spd > 0.5f) p->walk += spd * dt * 1.7f; else if (!p->onGround) p->walk += dt * 2.0f; else p->walk *= 0.8f; }

    if (p->pos.y < -25.0f) hurt(g, true);

    /* Ressorts */
    for (int i = 0; i < sc->nsprings && i < PS_MAX_SPRINGS; i++) {
        SceneBox sb = { v3(sc->springs[i].pos.x, sc->springs[i].pos.y + 0.15f, sc->springs[i].pos.z), v3(0.9f, 0.3f, 0.9f), 0 };
        if (overlap_box(p->pos, &sb) && p->vel.y <= 0.5f) {
            burst(g, p->pos, 6, 0xFFA040, 2.2f, 2.0f); p->vel.y = SPRING_SPEED; p->onGround = false; p->airJumps = 1; p->coyote = 0; p->cutOk = false; audio_play(SFX_SPRING);
        }
    }

    /* Clés : toutes ramassées -> les portes s'ouvrent */
    for (int i = 0; i < sc->nkeys && i < PS_MAX_KEYS; i++) {
        if (g->keyGot[i]) continue;
        Vec3 d = v3sub(v3(p->pos.x, p->pos.y + 0.8f, p->pos.z), sc->keys[i].pos);
        if (v3dot(d, d) < 1.2f) {
            g->keyGot[i] = true; g->keys++; audio_play(SFX_COIN); burst(g, sc->keys[i].pos, 10, 0xFFE070, 3.0f, 3.5f);
            if (g->keys >= sc->nkeys && sc->ndoors > 0 && !g->doorsOpened) {
                g->doorsOpened = true; audio_play(SFX_CHECK);
                for (int k = 0; k < n_doors(g); k++) burst(g, sc->doors[k].pos, 12, 0xE8C040, 4.0f, 3.0f);
            }
        }
    }

    /* Pouvoirs : 1 vitesse (8 s), 2 grand saut (10 s), 3 bouclier (20 s), 4 coeur (+1 vie) */
    for (int i = 0; i < sc->npowers && i < PS_MAX_POWERS; i++) {
        if (g->powerGot[i]) continue;
        Vec3 d = v3sub(v3(p->pos.x, p->pos.y + 0.8f, p->pos.z), v3(sc->powers[i].pos.x, sc->powers[i].pos.y + 0.3f, sc->powers[i].pos.z));
        if (v3dot(d, d) > 1.3f) continue;
        int kd = sc->powers[i].link;
        static const uint32_t pc[5] = { 0xFFFFFF, 0x30E0FF, 0x40E070, 0x4080FF, 0xFF4060 };
        g->powerGot[i] = true; audio_play(kd == 4 ? SFX_CHECK : SFX_COIN); burst(g, sc->powers[i].pos, 12, pc[kd >= 1 && kd <= 4 ? kd : 0], 3.5f, 3.5f);
        if (kd == 1) g->tSpeed = 8.0f; else if (kd == 2) g->tJump = 10.0f; else if (kd == 3) g->tShield = 20.0f;
        else if (kd == 4 && s_lives0 > 0 && g->lives < 9) g->lives++;
    }

    /* Tapis d'accélération */
    for (int i = 0; i < sc->nboosts && i < PS_MAX_BOOSTS; i++) {
        float bx = p->pos.x - sc->boosts[i].pos.x, bz = p->pos.z - sc->boosts[i].pos.z, by = p->pos.y - sc->boosts[i].pos.y;
        if (bx * bx + bz * bz < 0.75f * 0.75f && by > -0.3f && by < 0.5f) {
            float yr = sc->boosts[i].a * DEG2RAD;
            if (p->boostT < 0.3f) { burst(g, p->pos, 6, 0x60E8FF, 3.0f, 1.0f); audio_play(SFX_SPRING); }
            p->boostDir = v3(sinf(yr), 0, -cosf(yr)); p->boostT = 0.7f;
            p->vel.x = p->boostDir.x * BOOST_SPEED; p->vel.z = p->boostDir.z * BOOST_SPEED;          /* coup de fouet immédiat */
            if (p->onGround) { p->vel.y = 4.0f; p->onGround = false; p->cutOk = false; }
        }
    }

    /* Portails : deux portails de même numéro sont reliés */
    for (int i = 0; i < sc->nportals && i < PS_MAX_PORTALS && p->portalCD <= 0; i++) {
        float qx = p->pos.x - sc->portals[i].pos.x, qz = p->pos.z - sc->portals[i].pos.z, qy = p->pos.y - sc->portals[i].pos.y;
        if (qx * qx + qz * qz < 0.8f * 0.8f && qy > -0.5f && qy < 2.0f) {
            for (int j = 0; j < sc->nportals && j < PS_MAX_PORTALS; j++) {
                if (j == i || sc->portals[j].link != sc->portals[i].link) continue;
                burst(g, p->pos, 8, 0xD890FF, 2.5f, 2.0f);
                p->pos = sc->portals[j].pos; p->pos.y += 0.05f;
                burst(g, p->pos, 8, 0xD890FF, 2.5f, 2.0f);
                p->portalCD = 0.9f; audio_play(SFX_CHECK);
                break;
            }
            break;
        }
    }

    /* Plateformes fragiles : la minuterie démarre quand on se tient dessus */
    for (int i = 0; i < n_crumbles(g); i++) {
        const SceneBox *cb = &sc->crumbles[i];
        float top = cb->pos.y + cb->size.y * 0.5f;
        bool on = p->onGround && fabsf(p->pos.y - top) < 0.1f &&
                  fabsf(p->pos.x - cb->pos.x) <= cb->size.x * 0.5f + PS_PLAYER_W * 0.5f &&
                  fabsf(p->pos.z - cb->pos.z) <= cb->size.z * 0.5f + PS_PLAYER_W * 0.5f;
        if (g->cr[i] == 0.0f && on) { g->cr[i] = 0.0001f; burst(g, v3(cb->pos.x, top, cb->pos.z), 4, 0xC8A878, 1.5f, 1.0f); }
        if (g->cr[i] > 0.0f && primary) {                                  /* la minuterie n'avance qu'une fois par image */
            g->cr[i] += dt;
            if (g->cr[i] >= CRUMBLE_BACK) {
                #define CR_INSIDE(pp) (fabsf((pp)->pos.x - cb->pos.x) <= cb->size.x * 0.5f + PS_PLAYER_W * 0.5f && \
                                       fabsf((pp)->pos.z - cb->pos.z) <= cb->size.z * 0.5f + PS_PLAYER_W * 0.5f && \
                                       (pp)->pos.y > cb->pos.y - cb->size.y * 0.5f - PS_PLAYER_H && (pp)->pos.y < top + 0.1f)
                bool inside = CR_INSIDE(p) || (g->two && CR_INSIDE(&g->p2));
                #undef CR_INSIDE
                g->cr[i] = inside ? CRUMBLE_BACK - 0.05f : 0.0f;          /* attend que le joueur soit parti */
            }
        }
    }

    /* Dangers (lave, pics...) */
    for (int i = 0; i < sc->nhazards && i < PS_MAX_HAZARDS; i++) {
        if (overlap_box(p->pos, &sc->hazards[i])) { hurt(g, false); break; }
    }

    /* Pièces */
    Vec3 center = v3(p->pos.x, p->pos.y + PS_PLAYER_H * 0.5f, p->pos.z);
    for (int i = 0; i < sc->ncoins && i < PS_MAX_COINS; i++) {
        if (g->coinGot[i]) continue;
        Vec3 d = v3sub(sc->coins[i].pos, center);
        if (v3dot(d, d) < 1.0f) { g->coinGot[i] = true; g->coins++; audio_play(SFX_COIN); burst(g, sc->coins[i].pos, 8, 0xFFE55C, 3.0f, 3.5f); }
    }

    /* Checkpoints */
    for (int i = 0; i < sc->ncheckpoints; i++) {
        float cx = p->pos.x - sc->checkpoints[i].pos.x, cz = p->pos.z - sc->checkpoints[i].pos.z;
        float cyy = p->pos.y - sc->checkpoints[i].pos.y;
        if (i != g->cpIdx && cx * cx + cz * cz < 1.3f * 1.3f && cyy > -1.0f && cyy < 3.0f) {
            g->cpIdx = i; g->respawnPos = sc->checkpoints[i].pos; audio_play(SFX_CHECK);
        }
    }

    /* Ennemis : patrouille + écrasement */
    for (int i = 0; i < sc->nenemies && i < PS_MAX_ENEMIES; i++) {
        EnemyState *e = &g->en[i];
        if (!e->alive) continue;
        float s = sinf(g->t * 1.6f + i);
        e->pos = v3(sc->enemies[i].pos.x + s * sc->enemies[i].range.x,
                    sc->enemies[i].pos.y,
                    sc->enemies[i].pos.z + s * sc->enemies[i].range.z);
        SceneBox eb = { v3(e->pos.x, e->pos.y + 0.45f, e->pos.z), v3(0.9f, 0.9f, 0.9f), 0 };
        if (overlap_box(p->pos, &eb)) {
            if (p->vel.y < 0 && p->pos.y > e->pos.y + 0.5f) { e->alive = false; burst(g, v3(e->pos.x, e->pos.y + 0.5f, e->pos.z), 10, 0xE05050, 3.5f, 4.0f); p->vel.y = 9.0f; p->airJumps = 1; p->cutOk = false; audio_play(SFX_STOMP); }
            else hurt(g, false);
        }
    }

    /* Boss : poursuit le joueur dans son arène et saute ; trois écrasements (par défaut) l'abattent */
    bool bossAlive = false;
    for (int i = 0; i < sc->nbosses && i < PS_MAX_BOSSES; i++) {
        BossState *b = &g->boss[i]; const SceneBoss *sb = &sc->bosses[i];
        if (!b->alive) continue;
        bossAlive = true;
        if (primary) {                                                     /* le boss avance une fois par image, vers le héros le plus proche */
        b->t += dt; if (b->hit > 0) b->hit -= dt;
        const Player *tp = p;
        if (g->two) { float d1 = (p->pos.x - b->pos.x) * (p->pos.x - b->pos.x) + (p->pos.z - b->pos.z) * (p->pos.z - b->pos.z), d2 = (g->p2.pos.x - b->pos.x) * (g->p2.pos.x - b->pos.x) + (g->p2.pos.z - b->pos.z) * (g->p2.pos.z - b->pos.z); if (d2 < d1) tp = &g->p2; }
        float rx = sb->range.x > 0.5f ? sb->range.x : 6.0f, rz = sb->range.z > 0.5f ? sb->range.z : 6.0f;
        float spd = 1.6f + (float)(sb->hp - b->hp) * 0.8f;
        float dx = tp->pos.x - b->pos.x, dz = tp->pos.z - b->pos.z, dl = sqrtf(dx * dx + dz * dz);
        if (dl > 0.3f && b->hit <= 0.3f) { b->pos.x += dx / dl * spd * dt; b->pos.z += dz / dl * spd * dt; }
        if (b->pos.x < sb->pos.x - rx) b->pos.x = sb->pos.x - rx;
        if (b->pos.x > sb->pos.x + rx) b->pos.x = sb->pos.x + rx;
        if (b->pos.z < sb->pos.z - rz) b->pos.z = sb->pos.z - rz;
        if (b->pos.z > sb->pos.z + rz) b->pos.z = sb->pos.z + rz;
        b->vy += GRAVITY * dt; b->pos.y += b->vy * dt;                        /* petits bonds réguliers : impossible de l'attendre sans bouger */
        if (b->pos.y <= sb->pos.y) { b->pos.y = sb->pos.y; b->vy = 0; b->hopT += dt; if (b->hopT > 2.4f) { b->hopT = 0; b->vy = 8.0f; } }
        }
        SceneBox bb = { v3(b->pos.x, b->pos.y + 1.0f, b->pos.z), v3(2.0f, 2.0f, 2.0f), 0 };
        if (overlap_box(p->pos, &bb)) {
            if (p->vel.y < 0 && p->pos.y > b->pos.y + 1.5f) {
                if (b->hit <= 0.0f) {
                    b->hp--; b->hit = 1.0f; burst(g, v3(b->pos.x, b->pos.y + 2.0f, b->pos.z), 14, 0xFFE060, 4.5f, 4.5f); audio_play(SFX_STOMP);
                    if (b->hp <= 0) { b->alive = false; burst(g, v3(b->pos.x, b->pos.y + 1.0f, b->pos.z), 40, 0xD060FF, 7.0f, 7.0f); audio_play(SFX_WIN); }
                }
                p->vel.y = 11.5f; p->airJumps = 1; p->cutOk = false; p->onGround = false;
            } else if (b->hit <= 0.0f) hurt(g, false);
        }
    }
    g->bossLeft = bossAlive;

    /* Arrivée */
    if (sc->hasGoal && !bossAlive) {
        float gx = p->pos.x - sc->goal.x, gz = p->pos.z - sc->goal.z, gy = p->pos.y - sc->goal.y;
        if (gx * gx + gz * gz < 1.4f * 1.4f && gy > -1.0f && gy < 3.5f) { g->state = 1; g->stateT = 0; g->winner = g->pass2 ? 2 : 1; audio_play(SFX_WIN); }
    }

}

/* ---------------------------------------------------------------- ciel et textures (communs à toutes les plateformes) */
/* Effets décoratifs (ciel, textures) : un seul réglage, identique sur toutes les plateformes, pensé pour rester fluide partout. */
/* Qualité réglable (menu pause) : 0 basse, 1 moyenne (réglage universel d'origine), 2 haute */
static int s_q = 1;
static const int Q_BANDS[3] = { 6, 14, 20 }, Q_CLOUDS[3] = { 2, 5, 7 }, Q_STARS[3] = { 0, 20, 36 }, Q_BUDGET[3] = { 0, 60, 110 }, Q_TILES[3] = { 1, 4, 5 };
static const float Q_DIST[3] = { 0.0f, 14.0f, 18.0f };
#define FX_BANDS  Q_BANDS[s_q]
#define FX_CLOUDS Q_CLOUDS[s_q]
#define FX_STARS  Q_STARS[s_q]
#define FX_BUDGET Q_BUDGET[s_q]
#define FX_TILES  Q_TILES[s_q]
#define FX_DIST   Q_DIST[s_q]
void game_set_quality(int q) { s_q = q < 0 ? 0 : (q > 2 ? 2 : q); }
int game_quality(void) { return s_q; }

static uint32_t mixc(uint32_t a, uint32_t b, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    int r = (int)(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t), g = (int)(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t), bl = (int)((a & 255) * (1 - t) + (b & 255) * t);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}
static float angdiff(float a) { while (a > PI_F) a -= 2 * PI_F; while (a < -PI_F) a += 2 * PI_F; return a; }
static void disc(int cx, int cy, int r, uint32_t col) {
    for (int dy = -r; dy <= r; dy++) {
        int w = (int)sqrtf((float)(r * r - dy * dy));
        gfx_rect(cx - w, cy + dy, 2 * w + 1, 1, col);
    }
}
static void draw_sky(const Game *g) {
    uint32_t sky = g->sc->sky;
    float lum = (0.3f * ((sky >> 16) & 255) + 0.59f * ((sky >> 8) & 255) + 0.11f * (sky & 255)) / 255.0f;
    int nb = FX_BANDS, bh = 240 / nb;
    for (int i = 0; i < nb; i++) {                                           /* dégradé : plus profond en haut, brume à l'horizon */
        float k = (float)i / (float)(nb - 1);
        uint32_t c = k < 0.7f ? mixc(sky, 0x1030A0, (0.7f - k) / 0.7f * 0.28f) : mixc(sky, 0xFFFFFF, (k - 0.7f) / 0.3f * 0.35f);
        gfx_rect(0, i * bh, 400, i == nb - 1 ? 240 - i * bh : bh, c);
    }
    float yaw = atan2f(g->camTgt.x - g->camEye.x, g->camTgt.z - g->camEye.z);
    const float PXR = 263.0f;                                                /* pixels par radian (champ horizontal ~87°) */
    if (lum < 0.4f) {                                                         /* ciel sombre : étoiles et lune */
        for (int i = 0; i < FX_STARS; i++) {
            float az = (float)(i * 37 % 63) / 63.0f * 2 * PI_F, el = 6.0f + (float)(i * 53 % 29) * 4.5f;
            float dx = angdiff(az - yaw);
            if (dx > -0.85f && dx < 0.85f) gfx_rect(200 + (int)(dx * PXR), (int)el, (i & 3) == 0 ? 2 : 1, (i & 3) == 0 ? 2 : 1, 0xF4F4FF);
        }
        float dm = angdiff(2.2f - yaw);
        if (dm > -0.9f && dm < 0.9f) { int mx = 200 + (int)(dm * PXR); disc(mx, 36, 13, 0xEDEFFF); disc(mx + 4, 33, 11, mixc(sky, 0xFFFFFF, 0.15f)); disc(mx - 3, 40, 2, 0xC9CCE8); }
        return;
    }
    float ds = angdiff(0.9f - yaw);
    if (ds > -1.0f && ds < 1.0f) { int sx = 200 + (int)(ds * PXR); disc(sx, 40, 22, mixc(sky, 0xFFF3B0, 0.35f)); disc(sx, 40, 15, 0xFFE46B); disc(sx, 40, 11, 0xFFF6A8); }
    for (int i = 0; i < FX_CLOUDS; i++) {                              /* nuages qui dérivent lentement */
        float az = (float)i * 0.95f + g->t * 0.012f * (1.0f + (float)(i & 1) * 0.6f), dx = angdiff(az - yaw);
        if (dx < -1.0f || dx > 1.0f) continue;
        int x = 200 + (int)(dx * PXR), y = 22 + (i * 37 % 46), w = 22 + (i * 13 % 16);
        uint32_t wh = mixc(sky, 0xFFFFFF, 0.88f), sh = mixc(sky, 0xFFFFFF, 0.55f);
        gfx_rect(x - w, y + 6, 2 * w, 5, sh); gfx_rect(x - w, y, 2 * w, 7, wh);
        gfx_rect(x - w / 2, y - 6, w, 7, wh); gfx_rect(x - w + 5, y - 3, w - 6, 4, wh);
    }
}

static void draw_decor(const Game *g) {                                      /* motifs sur le dessus des plateformes : damier, planches */
    const SceneData *sc = g->sc;
    int budget = FX_BUDGET;
    float maxd = FX_DIST;
    for (int i = 0; i < sc->nboxes && budget > 0; i++) {
        const SceneBox *b = &sc->boxes[i];
        float ex = fabsf(b->pos.x - g->p.pos.x) - b->size.x * 0.5f, ez = fabsf(b->pos.z - g->p.pos.z) - b->size.z * 0.5f;
        if (ex < 0) ex = 0;
        if (ez < 0) ez = 0;
        if (ex * ex + ez * ez > maxd * maxd || b->size.x < 1.5f || b->size.z < 1.5f) continue;
        int nx = (int)(b->size.x + 0.5f), nz = (int)(b->size.z + 0.5f);
        if (nx > FX_TILES) nx = FX_TILES;
        if (nz > FX_TILES) nz = FX_TILES;
        float tw = b->size.x / nx, td = b->size.z / nz, top = b->pos.y + b->size.y * 0.5f + 0.012f;
        float x0 = b->pos.x - b->size.x * 0.5f, z0 = b->pos.z - b->size.z * 0.5f;
        int r = (b->color >> 16) & 255, gg = (b->color >> 8) & 255, bl = b->color & 255;
        bool grass = gg > r + 12 && gg > bl + 12, wood = !grass && r > gg + 10 && gg > bl + 5 && r < 200;
        if (wood) {                                                          /* planches : joints sombres + teintes alternées */
            for (int ix = 0; ix < nx && budget > 0; ix++, budget--) {
                float cx = x0 + (ix + 0.5f) * tw;
                if (ix & 1) gfx_draw_box(v3(cx, top, b->pos.z), v3(tw, 0.024f, b->size.z), mixc(b->color, 0x000000, 0.10f));
                gfx_draw_box(v3(x0 + ix * tw, top + 0.004f, b->pos.z), v3(0.07f, 0.024f, b->size.z), mixc(b->color, 0x000000, 0.45f));
            }
            continue;
        }
        uint32_t alt = grass ? mixc(b->color, 0xE8FF90, 0.16f) : mixc(b->color, 0x000000, 0.09f);
        for (int ix = 0; ix < nx; ix++)
            for (int iz = 0; iz < nz; iz++) {
                if (!((ix + iz) & 1)) continue;
                if (budget-- <= 0) return;
                gfx_draw_box(v3(x0 + (ix + 0.5f) * tw, top, z0 + (iz + 0.5f) * td), v3(tw, 0.024f, td), alt);
            }
    }
}

static void draw_player(const Game *g, const Player *p, int skin, const Mesh *cm) {
    /* Ombre ronde (carrée ici) sous le joueur : repère de hauteur indispensable en 3D */
    { float gy;
      if (ground_below(g, p, &gy)) {
          float h = p->pos.y - gy; if (h < 0) h = 0;
          float sz = 0.95f - (h > 6.0f ? 6.0f : h) * 0.09f;
          gfx_draw_box(v3(p->pos.x, gy + 0.03f, p->pos.z), v3(sz, 0.02f, sz), 0x25301F);
      } }

    /* Joueur : personnage importé, sinon blocs animés (jambes, bras, tête, "nez" indiquant la direction) */
    if (cm && cm->ntris > 0) {
        if (cm->part) {                                           /* personnage animé par le squelette automatique */
            static MeshTri pose[PS_MAX_TRIS];
            float spd = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z) / RUN_SPEED;
            Mesh tm = { pose, 0, 0, 0, 0 };
            tm.ntris = game_pose(cm, p->walk, p->onGround ? (spd > 1.0f ? 1.0f : spd) : 0.0f, !p->onGround, pose);
            gfx_draw_mesh(&tm, v3(p->pos.x, p->pos.y + (p->onGround ? fabsf(sinf(p->walk)) * 0.04f * (spd > 1.0f ? 1.0f : spd) : 0.0f), p->pos.z), p->yaw);
        } else gfx_draw_mesh(cm, p->pos, p->yaw);
    } else {
        float sy = sinf(p->yaw), cy = cosf(p->yaw);               /* avant = (sy, -cy), droite = (cy, sy) */
        float sw = sinf(p->walk), bob = p->onGround ? fabsf(sw) * 0.05f : 0.0f;
        float air = p->onGround ? 0.0f : 1.0f;
        float lsw = p->onGround ? sw * 0.28f : 0.22f * air, asw = p->onGround ? -sw * 0.25f : -0.18f;
        Vec3 P = p->pos;
        const Skin *sk = &SKINS[skin];
        #define PART(a_rx, a_fw, a_h, a_sx, a_sy, a_sz, a_col) gfx_draw_box(v3(P.x + cy * (a_rx) + sy * (a_fw), P.y + (a_h) + bob, P.z + sy * (a_rx) - cy * (a_fw)), v3(a_sx, a_sy, a_sz), a_col)
        PART(-0.2f,  lsw, 0.22f, 0.3f, 0.44f, 0.3f, sk->legs);     /* jambes */
        PART( 0.2f, -lsw, 0.22f, 0.3f, 0.44f, 0.3f, sk->legs);
        PART(0.0f, 0.0f, 0.78f, 0.8f, 0.68f, 0.7f, sk->body);       /* torse */
        PART(-0.52f,  asw, 0.78f, 0.2f, 0.6f, 0.22f, sk->body);    /* bras */
        PART( 0.52f, -asw, 0.78f, 0.2f, 0.6f, 0.22f, sk->body);
        PART(0.0f, 0.0f, 1.42f, 0.6f, 0.6f, 0.6f, sk->head);        /* tête */
        PART(0.0f, 0.38f, 1.42f, 0.2f, 0.2f, 0.2f, sk->nose);       /* nez */
        #undef PART
    }
}

void game_draw(Game *g) {
    const SceneData *sc = g->sc;

    gfx_begin(sc->sky, g->camEye, g->camTgt, g->camFov);
    draw_sky(g);
    gfx_draw_static();
    draw_decor(g);

    for (int i = 0; i < n_movers(g); i++)
        gfx_draw_box(g->mpos[i], sc->movers[i].size, sc->movers[i].color);

    for (int i = 0; i < sc->nbosses && i < PS_MAX_BOSSES; i++) {      /* boss : gros cube à pointes et yeux, clignote blanc quand il est touché */
        const BossState *b = &g->boss[i];
        if (!b->alive) continue;
        bool fl = b->hit > 0 && ((int)(b->t * 14.0f) & 1);
        uint32_t body = fl ? 0xFFFFFF : 0x8A2A9A, dark = fl ? 0xFFE0E0 : 0x5A1A6A;
        Vec3 c = v3(b->pos.x, b->pos.y + 1.0f, b->pos.z);
        float sy = sinf(g->t * 2.0f) * 0.05f;
        gfx_draw_box(v3(c.x, c.y + sy, c.z), v3(2.0f, 2.0f, 2.0f), body);
        gfx_draw_box(v3(c.x, c.y + 1.1f, c.z), v3(1.6f, 0.2f, 1.6f), dark);
        for (int k = -1; k <= 1; k += 2) gfx_draw_box(v3(c.x + (float)k * 0.65f, c.y + 1.35f, c.z), v3(0.3f, 0.5f, 0.3f), 0xFFD21E);        /* pointes */
        float ex = g->p.pos.x - c.x, ez = g->p.pos.z - c.z, el = sqrtf(ex * ex + ez * ez) + 0.001f; ex /= el; ez /= el;       /* yeux tournés vers le joueur */
        for (int k = -1; k <= 1; k += 2) {
            gfx_draw_box(v3(c.x + ex * 1.02f - ez * 0.45f * (float)k, c.y + 0.35f, c.z + ez * 1.02f + ex * 0.45f * (float)k), v3(0.4f, 0.4f, 0.4f), 0xFFFFFF);
            gfx_draw_box(v3(c.x + ex * 1.1f - ez * 0.45f * (float)k, c.y + 0.35f, c.z + ez * 1.1f + ex * 0.45f * (float)k), v3(0.2f, 0.2f, 0.2f), 0x101010);
        }
    }
    for (int i = 0; i < sc->npowers && i < PS_MAX_POWERS; i++) {      /* pouvoirs : cube coloré qui tourne et flotte */
        if (g->powerGot[i]) continue;
        static const uint32_t pc[5] = { 0xFFFFFF, 0x30E0FF, 0x40E070, 0x4080FF, 0xFF4060 };
        int kd = sc->powers[i].link; uint32_t col = pc[kd >= 1 && kd <= 4 ? kd : 0];
        Vec3 k = sc->powers[i].pos; float bob = sinf(g->t * 3.0f + (float)i) * 0.12f;
        gfx_draw_box(v3(k.x, k.y + 0.4f + bob, k.z), v3(0.5f, 0.5f, 0.5f), col);
        gfx_draw_box(v3(k.x, k.y + 0.4f + bob, k.z), v3(0.62f, 0.14f, 0.62f), 0xFFFFFF);
        gfx_draw_box(v3(k.x, k.y + 0.4f + bob, k.z), v3(0.14f, 0.62f, 0.14f), 0xFFFFFF);
    }
    for (int i = 0; i < sc->nkeys && i < PS_MAX_KEYS; i++) {         /* clés : anneau + tige qui tournent */
        if (g->keyGot[i]) continue;
        Vec3 k = sc->keys[i].pos; float a = g->t * 2.2f, ca = cosf(a), sa = sinf(a), bob = sinf(g->t * 3.0f + i) * 0.08f;
        gfx_draw_box(v3(k.x - ca * 0.18f, k.y + 0.25f + bob, k.z - sa * 0.18f), v3(0.28f, 0.28f, 0.28f), 0xFFD21E);
        gfx_draw_box(v3(k.x, k.y + bob, k.z), v3(0.1f, 0.5f, 0.1f), 0xE0B000);
        gfx_draw_box(v3(k.x + ca * 0.1f, k.y - 0.15f + bob, k.z + sa * 0.1f), v3(0.22f, 0.08f, 0.08f), 0xE0B000);
    }
    if (!g->doorsOpened)
        for (int i = 0; i < n_doors(g); i++) {
            SceneBox d = sc->doors[i];
            gfx_draw_box(d.pos, d.size, d.color);
            gfx_draw_box(v3(d.pos.x, d.pos.y + d.size.y * 0.15f, d.pos.z), v3(d.size.x * 1.02f, 0.12f, d.size.z * 1.02f), 0x7A5A10);   /* bande : repère « porte » */
        }
    for (int i = 0; i < n_crumbles(g); i++) {                       /* plateformes fragiles : secousse puis chute */
        SceneBox cb = sc->crumbles[i];
        float t = g->cr[i], dx = 0, dy = 0;
        if (t > 0 && t < CRUMBLE_DELAY) dx = sinf(t * 70.0f) * 0.05f;
        else if (t >= CRUMBLE_DELAY) { float f = t - CRUMBLE_DELAY; dy = -f * f * 14.0f; if (dy < -30.0f || t > CRUMBLE_BACK - 0.5f) continue; }
        gfx_draw_box(v3(cb.pos.x + dx, cb.pos.y + dy, cb.pos.z), cb.size, cb.color);
        gfx_draw_box(v3(cb.pos.x + dx, cb.pos.y + dy + cb.size.y * 0.5f + 0.01f, cb.pos.z), v3(cb.size.x * 0.6f, 0.03f, 0.12f), 0x7A5A30);   /* fissure */
    }
    for (int i = 0; i < sc->nboosts && i < PS_MAX_BOOSTS; i++) {   /* tapis : plaque + flèches qui défilent */
        Vec3 b = sc->boosts[i].pos; float yr = sc->boosts[i].a * DEG2RAD, fx = sinf(yr), fz = -cosf(yr);
        gfx_draw_box(v3(b.x, b.y + 0.05f, b.z), v3(1.2f, 0.1f, 1.2f), 0x0E7A90);
        for (int k = 0; k < 3; k++) {
            float u = g->t * 1.5f + k * 0.33f;
            float ph = (u - (float)(int)u) - 0.5f;
            gfx_draw_box(v3(b.x + fx * ph * 1.0f, b.y + 0.12f, b.z + fz * ph * 1.0f), v3(0.5f, 0.05f, 0.14f), 0x60E8FF);
        }
    }
    for (int i = 0; i < sc->nportals && i < PS_MAX_PORTALS; i++) {   /* portails : disque + cubes en orbite */
        static const uint32_t pc[4] = { 0xB050FF, 0x30D0FF, 0xFF60B0, 0x80FF60 };
        Vec3 q = sc->portals[i].pos; uint32_t col = pc[(sc->portals[i].link - 1) & 3];
        gfx_draw_box(v3(q.x, q.y + 0.05f, q.z), v3(1.4f, 0.1f, 1.4f), 0x201838);
        for (int k = 0; k < 4; k++) {
            float a = g->t * 2.5f + k * 1.5708f;
            gfx_draw_box(v3(q.x + cosf(a) * 0.6f, q.y + 0.9f + sinf(g->t * 3.0f + k) * 0.5f, q.z + sinf(a) * 0.6f), v3(0.2f, 0.2f, 0.2f), col);
        }
    }
    for (int i = 0; i < sc->nhazards && i < PS_MAX_HAZARDS; i++)
        gfx_draw_box(sc->hazards[i].pos, sc->hazards[i].size, sc->hazards[i].color);

    for (int i = 0; i < sc->nsprings && i < PS_MAX_SPRINGS; i++) {
        Vec3 s = sc->springs[i].pos;
        float squash = 0.0f;
        gfx_draw_box(v3(s.x, s.y + 0.08f, s.z), v3(0.9f, 0.16f, 0.9f), 0x707070);
        gfx_draw_box(v3(s.x, s.y + 0.24f - squash, s.z), v3(0.7f, 0.2f, 0.7f), 0xFF8A20);
    }

    for (int i = 0; i < sc->ncoins && i < PS_MAX_COINS; i++) {
        if (g->coinGot[i]) continue;
        float spin = fabsf(cosf(g->t * 3.5f + i)) * 0.4f + 0.1f;
        Vec3 c = v3(sc->coins[i].pos.x, sc->coins[i].pos.y + sinf(g->t * 3.0f + i) * 0.12f, sc->coins[i].pos.z);
        gfx_draw_box(c, v3(spin, 0.55f, 0.55f), 0xFFD21E);
    }

    for (int i = 0; i < sc->nenemies && i < PS_MAX_ENEMIES; i++) {
        if (!g->en[i].alive) continue;
        Vec3 e = g->en[i].pos;
        gfx_draw_box(v3(e.x, e.y + 0.45f, e.z), v3(0.9f, 0.9f, 0.9f), 0xC03030);
        gfx_draw_box(v3(e.x, e.y + 0.75f, e.z), v3(0.95f, 0.18f, 0.95f), 0x401010);
    }

    for (int i = 0; i < sc->ncheckpoints; i++) {
        Vec3 c = sc->checkpoints[i].pos;
        gfx_draw_box(v3(c.x, c.y + 1.0f, c.z), v3(0.14f, 2.0f, 0.14f), 0xE8E8E8);
        gfx_draw_box(v3(c.x + 0.4f, c.y + 1.7f, c.z), v3(0.7f, 0.4f, 0.05f), i == g->cpIdx ? 0x30E060 : 0x3060E0);
    }

    if (sc->hasGoal) {
        Vec3 gl = sc->goal;
        gfx_draw_box(v3(gl.x, gl.y + 1.5f, gl.z), v3(0.2f, 3.0f, 0.2f), 0xE8E8E8);
        gfx_draw_box(v3(gl.x + 0.55f, gl.y + 2.6f, gl.z), v3(0.9f, 0.6f, 0.06f), 0x30C050);
    }

    draw_player(g, &g->p, s_skin, s_cmesh ? s_cmesh : sc->character);
    if (g->two) draw_player(g, &g->p2, s_skin2, s_cmesh2);

    if (s_gOn) {                                                  /* fantôme : héros pâle qui rejoue le meilleur temps */
        float sy = sinf(s_gYaw), cy = cosf(s_gYaw), sw = sinf(g->t * 9.0f) * 0.25f;
        Vec3 P = s_gPos;
        #define GPART(a_rx, a_fw, a_h, a_sx, a_sy, a_sz, a_col) gfx_draw_box(v3(P.x + cy * (a_rx) + sy * (a_fw), P.y + (a_h), P.z + sy * (a_rx) - cy * (a_fw)), v3(a_sx, a_sy, a_sz), a_col)
        GPART(-0.2f,  sw, 0.22f, 0.3f, 0.44f, 0.3f, 0x9FB8D8);
        GPART( 0.2f, -sw, 0.22f, 0.3f, 0.44f, 0.3f, 0x9FB8D8);
        GPART(0.0f, 0.0f, 0.78f, 0.8f, 0.68f, 0.7f, 0xC8DCF4);
        GPART(0.0f, 0.0f, 1.42f, 0.6f, 0.6f, 0.6f, 0xEAF4FF);
        GPART(0.0f, 0.38f, 1.42f, 0.2f, 0.2f, 0.2f, 0x9FB8D8);
        #undef GPART
    }

    /* Particules */
    for (int i = 0; i < PS_MAX_PARTS; i++) {
        const Particle *q = &g->pt[i];
        if (q->life <= 0.0f) continue;
        float k = q->life / q->max, s2 = q->size * (0.4f + 0.6f * k);
        gfx_draw_box(q->pos, v3(s2, s2, s2), q->color);
    }

    /* HUD sans police : une pastille par pièce (pleine = récupérée) */
    for (int i = 0; i < sc->ncoins && i < 40; i++)
        gfx_rect(6 + i * 8, 6, 6, 6, g->coinGot[i] ? 0xFFD21E : 0x50501E);
    for (int i = 0; i < sc->nkeys && i < PS_MAX_KEYS; i++)           /* clés : pastilles bleues sous les pièces */
        gfx_rect(6 + i * 10, 16, 8, 6, g->keyGot[i] ? 0xFFE070 : 0x30406A);
    for (int i = 0; i < sc->nbosses && i < PS_MAX_BOSSES; i++) {          /* barre de vie du boss, en haut au centre */
        const BossState *b = &g->boss[i];
        if (!b->alive) continue;
        int w = 12 * sc->bosses[i].hp;
        gfx_rect(200 - w / 2 - 2, 6 + i * 12, w + 4, 10, 0x101820);
        for (int k = 0; k < b->hp; k++) gfx_rect(200 - w / 2 + k * 12 + 1, 8 + i * 12, 10, 6, 0xE03070);
    }
    if (s_lives0 > 0)                                                  /* vies : coeurs rouges */
        for (int i = 0; i < g->lives && i < 9; i++) { gfx_rect(6 + i * 11, 26, 9, 8, 0x601020); gfx_rect(7 + i * 11, 27, 7, 6, 0xFF4060); gfx_rect(9 + i * 11, 28, 2, 2, 0xFFB0C0); }
    { float tt[3] = { g->tSpeed, g->tJump, g->tShield }; uint32_t tc[3] = { 0x30E0FF, 0x40E070, 0x4080FF }; int row = 0;       /* pouvoirs actifs : barres qui se vident */
      for (int i = 0; i < 3; i++) if (tt[i] > 0) { gfx_rect(6, 38 + row * 8, 42, 6, 0x101820); gfx_rect(7, 39 + row * 8, (int)(40.0f * (tt[i] > 10 ? 10 : tt[i]) / 10.0f), 4, tc[i]); row++; } }
    if (g->state == 1) {
        int b = 4;
        gfx_rect(0, 0, GFX_W, b, 0x30E060); gfx_rect(0, GFX_H - b, GFX_W, b, 0x30E060);
        gfx_rect(0, 0, b, GFX_H, 0x30E060); gfx_rect(GFX_W - b, 0, b, GFX_H, 0x30E060);
    }
}

void game_render(Game *g) {
    game_draw(g);
    gfx_end();
}
