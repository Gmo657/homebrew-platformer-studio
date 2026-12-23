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
static int solid_count(const Game *g) { return g->sc->nboxes + n_movers(g); }
static SceneBox solid(const Game *g, int i) {
    if (i < g->sc->nboxes) return g->sc->boxes[i];
    int m = i - g->sc->nboxes;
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

static void respawn(Game *g) {
    g->p.pos = g->respawnPos;
    g->p.vel = v3(0, 0, 0);
    g->p.onGround = false;
    g->p.coyote = 0;
    g->p.airJumps = 1;
}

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

    float speed = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z);

    /* Recentrage automatique derrière le joueur quand il avance sans toucher à la caméra */
    if (sc->camAuto && !manual && speed > 2.5f) {
        float d = wrap_pi(atan2f(p->vel.x, -p->vel.z) - g->camYaw);
        if (fabsf(d) < 1.75f) g->camYaw += d * fminf(1.0f, 1.3f * dt);
    }

    /* Cible : suit le joueur, avec un décalage vers l'avant et un suivi vertical amorti */
    float ty = p->pos.y + 1.2f;
    float ky = p->onGround ? 9.0f : 3.5f;
    if (snap) g->camTy = ty; else g->camTy += (ty - g->camTy) * fminf(1.0f, ky * dt);
    Vec3 tgt = v3(p->pos.x + p->vel.x * 0.10f, g->camTy, p->pos.z + p->vel.z * 0.10f);

    float cp = cosf(g->camPitch), sp = sinf(g->camPitch);
    float sy = sinf(g->camYaw), cy = cosf(g->camYaw);
    Vec3 back = v3(-sy * cp, sp, cy * cp);                 /* direction cible -> caméra (norme 1) */

    /* Collision : on rapproche la caméra si une plateforme s'interpose */
    float want = g->camDist, hit = want;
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
    g->respawnPos = sc->start;
    g->cpIdx = -1;
    respawn(g);
    for (int i = 0; i < sc->nenemies && i < PS_MAX_ENEMIES; i++) {
        g->en[i].pos = sc->enemies[i].pos;
        g->en[i].alive = true;
    }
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

void game_update(Game *g, const Input *in, float dt) {
    const SceneData *sc = g->sc;
    Player *p = &g->p;
    g->t += dt;

    if (g->state == 1) {                       /* niveau gagné : on repart après 2,5 s */
        g->stateT += dt;
        update_camera(g, in, dt, false);
        if (g->stateT > 2.5f) g->finished = true;
        return;
    }
    if (in->reset) respawn(g);
    g->time += dt;

    /* Plateformes mobiles : on emporte le joueur s'il se tient dessus */
    for (int m = 0; m < n_movers(g); m++) {
        Vec3 np = mover_pos(sc, m, g->t), old = g->mpos[m];
        const SceneMover *mv = &sc->movers[m];
        float top = old.y + mv->size.y * 0.5f;
        if (p->onGround && fabsf(p->pos.y - top) < 0.1f &&
            fabsf(p->pos.x - old.x) < mv->size.x * 0.5f + PS_PLAYER_W * 0.5f &&
            fabsf(p->pos.z - old.z) < mv->size.z * 0.5f + PS_PLAYER_W * 0.5f)
            p->pos = v3add(p->pos, v3sub(np, old));
        g->mpos[m] = np;
    }

    /* Déplacement relatif à la caméra */
    float sy = sinf(g->camYaw), cy = cosf(g->camYaw);
    Vec3 F = v3(sy, 0, -cy), R = v3(cy, 0, sy);
    Vec3 wish = v3add(v3mul(F, in->ly), v3mul(R, in->lx));
    float mag = sqrtf(v3dot(wish, wish));
    if (mag > 1.0f) wish = v3mul(wish, 1.0f / mag);
    Vec3 target = v3mul(wish, RUN_SPEED);
    float acc = (p->onGround ? 55.0f : 22.0f) * dt;
    float dx = target.x - p->vel.x, dz = target.z - p->vel.z;
    float dl = sqrtf(dx * dx + dz * dz);
    if (dl > acc) { dx *= acc / dl; dz *= acc / dl; }
    p->vel.x += dx; p->vel.z += dz;
    if (mag > 0.2f) p->yaw = atan2f(wish.x, -wish.z);

    /* Saut : coyote time, saut variable, double saut */
    if (p->onGround) p->airJumps = 1;
    p->coyote = p->onGround ? 0.1f : p->coyote - dt;
    if (in->jumpPressed) {
        if (p->coyote > 0) { p->vel.y = JUMP_SPEED; p->coyote = 0; p->onGround = false; p->cutOk = true; audio_play(SFX_JUMP); }
        else if (p->airJumps > 0) { p->vel.y = JUMP_SPEED * 0.88f; p->airJumps--; p->cutOk = true; audio_play(SFX_DJUMP); }
    }
    if (p->cutOk && !in->jump && p->vel.y > 4.5f) p->vel.y = 4.5f;
    p->vel.y += GRAVITY * dt;
    if (p->vel.y < -40.0f) p->vel.y = -40.0f;

    move_axis(g, 0, p->vel.x * dt);
    move_axis(g, 2, p->vel.z * dt);
    move_y(g, p->vel.y * dt);

    if (p->pos.y < -25.0f) { g->deaths++; audio_play(SFX_DEATH); respawn(g); }

    /* Ressorts */
    for (int i = 0; i < sc->nsprings && i < PS_MAX_SPRINGS; i++) {
        SceneBox sb = { v3(sc->springs[i].pos.x, sc->springs[i].pos.y + 0.15f, sc->springs[i].pos.z), v3(0.9f, 0.3f, 0.9f), 0 };
        if (overlap_box(p->pos, &sb) && p->vel.y <= 0.5f) {
            p->vel.y = SPRING_SPEED; p->onGround = false; p->airJumps = 1; p->coyote = 0; p->cutOk = false; audio_play(SFX_SPRING);
        }
    }

    /* Dangers (lave, pics...) */
    for (int i = 0; i < sc->nhazards && i < PS_MAX_HAZARDS; i++) {
        if (overlap_box(p->pos, &sc->hazards[i])) { g->deaths++; audio_play(SFX_DEATH); respawn(g); break; }
    }

    /* Pièces */
    Vec3 center = v3(p->pos.x, p->pos.y + PS_PLAYER_H * 0.5f, p->pos.z);
    for (int i = 0; i < sc->ncoins && i < PS_MAX_COINS; i++) {
        if (g->coinGot[i]) continue;
        Vec3 d = v3sub(sc->coins[i].pos, center);
        if (v3dot(d, d) < 1.0f) { g->coinGot[i] = true; g->coins++; audio_play(SFX_COIN); }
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
            if (p->vel.y < 0 && p->pos.y > e->pos.y + 0.5f) { e->alive = false; p->vel.y = 9.0f; p->airJumps = 1; p->cutOk = false; audio_play(SFX_STOMP); }
            else { g->deaths++; audio_play(SFX_DEATH); respawn(g); }
        }
    }

    /* Arrivée */
    if (sc->hasGoal) {
        float gx = p->pos.x - sc->goal.x, gz = p->pos.z - sc->goal.z, gy = p->pos.y - sc->goal.y;
        if (gx * gx + gz * gz < 1.4f * 1.4f && gy > -1.0f && gy < 3.5f) { g->state = 1; g->stateT = 0; audio_play(SFX_WIN); }
    }

    update_camera(g, in, dt, false);
}

void game_draw(Game *g) {
    const SceneData *sc = g->sc;
    Player *p = &g->p;

    gfx_begin(sc->sky, g->camEye, g->camTgt, g->camFov);
    gfx_draw_static();

    for (int i = 0; i < n_movers(g); i++)
        gfx_draw_box(g->mpos[i], sc->movers[i].size, sc->movers[i].color);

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

    /* Joueur : personnage importé, sinon blocs (corps, tête, "nez" indiquant la direction) */
    if (sc->character && sc->character->ntris > 0) {
        gfx_draw_mesh(sc->character, p->pos, p->yaw);
    } else {
        gfx_draw_box(v3(p->pos.x, p->pos.y + 0.55f, p->pos.z), v3(0.8f, 1.1f, 0.8f), 0x2F6FDB);
        gfx_draw_box(v3(p->pos.x, p->pos.y + 1.3f, p->pos.z), v3(0.6f, 0.6f, 0.6f), 0xF2C29B);
        gfx_draw_box(v3(p->pos.x + sinf(p->yaw) * 0.38f, p->pos.y + 1.3f, p->pos.z - cosf(p->yaw) * 0.38f),
                     v3(0.2f, 0.2f, 0.2f), 0xD04030);
    }

    /* HUD sans police : une pastille par pièce (pleine = récupérée) */
    for (int i = 0; i < sc->ncoins && i < 40; i++)
        gfx_rect(6 + i * 8, 6, 6, 6, g->coinGot[i] ? 0xFFD21E : 0x50501E);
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
