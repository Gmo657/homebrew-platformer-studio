/* Parseur de niveau texte, sans libc ni allocation (utilisable en WebAssembly).
 * Format, une instruction par ligne :
 *   name <texte> | sky RRGGBB | camera dist pitch fov auto
 *   start x y z | goal x y z | checkpoint x y z | coin x y z | spring x y z
 *   box x y z sx sy sz RRGGBB | hazard x y z sx sy sz RRGGBB | crumble x y z sx sy sz RRGGBB
 *   key x y z | door x y z sx sy sz RRGGBB
 *   boost x y z capDegres | portal x y z numeroDePaire
 *   mover x y z sx sy sz RRGGBB rx ry rz vitesse | enemy x y z rx ry rz
 *   tri x1 y1 z1 x2 y2 z2 x3 y3 z3 RRGGBB   (triangle du personnage importé)                  */
#include "ps.h"

static SceneBox   s_boxes[PS_MAX_BOXES], s_hazards[PS_MAX_HAZARDS], s_crumbles[PS_MAX_CRUMBLES];
static SceneThing s_boosts[PS_MAX_BOOSTS], s_portals[PS_MAX_PORTALS];
static ScenePoint s_keys[PS_MAX_KEYS];
static SceneThing s_powers[PS_MAX_POWERS];
static SceneBoss  s_bosses[PS_MAX_BOSSES];
static char s_intro[200], s_outro[200];
static SceneBox   s_doors[PS_MAX_DOORS];
static ScenePoint s_coins[PS_MAX_COINS], s_cps[PS_MAX_CPS], s_springs[PS_MAX_SPRINGS];
static SceneEnemy s_enemies[PS_MAX_ENEMIES];
static SceneMover s_movers[PS_MAX_MOVERS];
static MeshTri    s_tris[PS_MAX_TRIS];
static Mesh       s_mesh;
static char s_name[64];

typedef struct { const char *p, *e; } Cur;

static void skip_ws(Cur *c) { while (c->p < c->e && (*c->p == ' ' || *c->p == '\t' || *c->p == '\r')) c->p++; }

static bool word(Cur *c, char *out, int cap) {
    skip_ws(c); int n = 0;
    while (c->p < c->e && *c->p != ' ' && *c->p != '\t' && *c->p != '\r' && *c->p != '\n') { if (n < cap - 1) out[n++] = *c->p; c->p++; }
    out[n] = 0; return n > 0;
}
static bool is(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

static float num(Cur *c) {
    skip_ws(c);
    bool neg = false; float v = 0;
    if (c->p < c->e && (*c->p == '-' || *c->p == '+')) { neg = *c->p == '-'; c->p++; }
    while (c->p < c->e && *c->p >= '0' && *c->p <= '9') v = v * 10 + (*c->p++ - '0');
    if (c->p < c->e && *c->p == '.') {
        c->p++; float k = 0.1f;
        while (c->p < c->e && *c->p >= '0' && *c->p <= '9') { v += (*c->p++ - '0') * k; k *= 0.1f; }
    }
    if (c->p < c->e && (*c->p == 'e' || *c->p == 'E')) {           /* exposant éventuel (ex. 1e-05) */
        c->p++; bool en = false; int ex = 0;
        if (c->p < c->e && (*c->p == '-' || *c->p == '+')) { en = *c->p == '-'; c->p++; }
        while (c->p < c->e && *c->p >= '0' && *c->p <= '9') ex = ex * 10 + (*c->p++ - '0');
        while (ex-- > 0) v = en ? v * 0.1f : v * 10.0f;
    }
    return neg ? -v : v;
}

static uint32_t hex(Cur *c) {
    skip_ws(c); uint32_t v = 0;
    for (; c->p < c->e; c->p++) {
        char ch = *c->p; int d;
        if (ch >= '0' && ch <= '9') d = ch - '0'; else if (ch >= 'a' && ch <= 'f') d = ch - 'a' + 10;
        else if (ch >= 'A' && ch <= 'F') d = ch - 'A' + 10; else break;
        v = (v << 4) | (uint32_t)d;
    }
    return v & 0xFFFFFF;
}

static Vec3 vec(Cur *c) { float x = num(c), y = num(c), z = num(c); return v3(x, y, z); }

bool scene_parse(const char *text, int len, SceneData *o) {
    int nb = 0, nc = 0, ne = 0, ncp = 0, nm = 0, ns = 0, nh = 0, nt = 0, ncr = 0, nbo = 0, npo = 0, nk = 0, nd = 0, npw = 0, nbs = 0, bonus = 0;
    s_intro[0] = s_outro[0] = 0;
    o->name = "niveau"; o->sky = 0x7EC8F0; o->start = v3(0, 2, 0); o->hasGoal = false; o->goal = v3(0, 0, 0);
    o->camDist = 8.2f; o->camPitch = 24.0f; o->camFov = 60.0f; o->camAuto = true;
    s_name[0] = 0;
    Cur c = { text, text + len };
    while (c.p < c.e) {
        char w[16];
        if (word(&c, w, sizeof w)) {
            if (is(w, "name")) {                                        /* reste de la ligne */
                skip_ws(&c); int n = 0;
                while (c.p < c.e && *c.p != '\n' && n < 63) { if (*c.p != '\r') s_name[n++] = *c.p; c.p++; }
                s_name[n] = 0; if (n) o->name = s_name;
            } else if (is(w, "sky")) o->sky = hex(&c);
            else if (is(w, "camera")) { o->camDist = num(&c); o->camPitch = num(&c); o->camFov = num(&c); o->camAuto = num(&c) != 0; }
            else if (is(w, "start")) o->start = vec(&c);
            else if (is(w, "goal")) { o->goal = vec(&c); o->hasGoal = true; }
            else if (is(w, "checkpoint")) { Vec3 p = vec(&c); if (ncp < PS_MAX_CPS) s_cps[ncp++].pos = p; }
            else if (is(w, "coin")) { Vec3 p = vec(&c); if (nc < PS_MAX_COINS) s_coins[nc++].pos = p; }
            else if (is(w, "spring")) { Vec3 p = vec(&c); if (ns < PS_MAX_SPRINGS) s_springs[ns++].pos = p; }
            else if (is(w, "key")) { Vec3 p = vec(&c); if (nk < PS_MAX_KEYS) s_keys[nk++].pos = p; }
            else if (is(w, "door")) {
                SceneBox b; b.pos = vec(&c); b.size = vec(&c); b.color = hex(&c);
                if (nd < PS_MAX_DOORS) s_doors[nd++] = b;
            } else if (is(w, "crumble")) {
                SceneBox b; b.pos = vec(&c); b.size = vec(&c); b.color = hex(&c);
                if (ncr < PS_MAX_CRUMBLES) s_crumbles[ncr++] = b;
            } else if (is(w, "boost")) {
                SceneThing t; t.pos = vec(&c); t.a = num(&c); t.link = 0;
                if (nbo < PS_MAX_BOOSTS) s_boosts[nbo++] = t;
            } else if (is(w, "boss")) {
                SceneBoss b; b.pos = vec(&c); b.range = vec(&c); b.hp = (int)num(&c);
                if (b.hp < 1) b.hp = 1;
                if (nbs < PS_MAX_BOSSES) s_bosses[nbs++] = b;
            } else if (is(w, "bonus")) {
                bonus = (int)num(&c);
            } else if (is(w, "intro") || is(w, "outro")) {
                char *d = w[0] == 'i' ? s_intro : s_outro; int k = 0;
                skip_ws(&c);
                while (c.p < c.e && *c.p != '\n' && *c.p != '\r' && k < 199) d[k++] = *c.p++;
                d[k] = 0;
            } else if (is(w, "power")) {
                SceneThing t; t.pos = vec(&c); t.a = 0; t.link = (int)num(&c);
                if (npw < PS_MAX_POWERS) s_powers[npw++] = t;
            } else if (is(w, "portal")) {
                SceneThing t; t.pos = vec(&c); t.a = 0; t.link = (int)num(&c);
                if (npo < PS_MAX_PORTALS) s_portals[npo++] = t;
            } else if (is(w, "box") || is(w, "hazard")) {
                SceneBox b; b.pos = vec(&c); b.size = vec(&c); b.color = hex(&c);
                if (w[0] == 'b') { if (nb < PS_MAX_BOXES) s_boxes[nb++] = b; }
                else if (nh < PS_MAX_HAZARDS) s_hazards[nh++] = b;
            } else if (is(w, "mover")) {
                SceneMover m; m.pos = vec(&c); m.size = vec(&c); m.color = hex(&c); m.range = vec(&c); m.speed = num(&c);
                if (nm < PS_MAX_MOVERS) s_movers[nm++] = m;
            } else if (is(w, "enemy")) {
                SceneEnemy e; e.pos = vec(&c); e.range = vec(&c);
                if (ne < PS_MAX_ENEMIES) s_enemies[ne++] = e;
            } else if (is(w, "tri")) {
                MeshTri t; for (int i = 0; i < 9; i++) t.v[i] = num(&c);
                t.color = hex(&c);
                if (nt < PS_MAX_TRIS) s_tris[nt++] = t;
            }
        }
        while (c.p < c.e && *c.p != '\n') c.p++;                  /* fin de ligne */
        if (c.p < c.e) c.p++;
    }
    o->boxes = s_boxes; o->nboxes = nb; o->coins = s_coins; o->ncoins = nc;
    o->enemies = s_enemies; o->nenemies = ne; o->checkpoints = s_cps; o->ncheckpoints = ncp;
    o->movers = s_movers; o->nmovers = nm; o->springs = s_springs; o->nsprings = ns;
    o->hazards = s_hazards; o->nhazards = nh;
    o->crumbles = s_crumbles; o->ncrumbles = ncr; o->boosts = s_boosts; o->nboosts = nbo; o->portals = s_portals; o->nportals = npo;
    o->keys = s_keys; o->nkeys = nk; o->doors = s_doors; o->ndoors = nd; o->powers = s_powers; o->npowers = npw;
    o->bosses = s_bosses; o->nbosses = nbs; o->bonusGems = bonus; o->intro = s_intro; o->outro = s_outro;
    s_mesh.tris = s_tris; s_mesh.ntris = nt;
    o->character = nt > 0 ? &s_mesh : 0;
    return nb > 0 || nm > 0;
}

/* Lit les lignes « tri x1 y1 z1 x2 y2 z2 x3 y3 z3 RRGGBB [partie] » d'un personnage (web / PC). */
int mesh_parse_text(const char *text, int len, MeshTri *tris, unsigned char *parts, int cap) {
    Cur c = { text, text + len }; int n = 0; char w[8];
    while (c.p < c.e && n < cap) {
        if (word(&c, w, sizeof w) && is(w, "tri")) {
            MeshTri t; for (int i = 0; i < 9; i++) t.v[i] = num(&c);
            t.color = hex(&c);
            skip_ws(&c);
            int part = 0;
            if (c.p < c.e && *c.p >= '0' && *c.p <= '9') part = (int)num(&c);
            tris[n] = t; parts[n] = (unsigned char)(part >= 0 && part <= 4 ? part : 0); n++;
        }
        while (c.p < c.e && *c.p != '\n') c.p++;
        if (c.p < c.e) c.p++;
    }
    return n;
}
