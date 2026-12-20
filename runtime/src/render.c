/* Rasteriseur logiciel : triangles plats + z-buffer (1/z). Portable, sans GPU. */
#include "ps.h"
#include <string.h>

#define NEAR_Z 0.15f
#define FAR_DIST 90.0f

void cam_look(Camera *c, const Frame *fr, Vec3 eye, Vec3 target, float fovYDeg) {
    c->eye = eye;
    c->fwd = v3norm(v3sub(target, eye));
    c->right = v3norm(v3cross(c->fwd, v3(0, 1, 0)));
    c->up = v3cross(c->right, c->fwd);
    c->f = (fr->h * 0.5f) / tanf(fovYDeg * 0.5f * 3.14159265f / 180.0f);
}

void fr_clear(Frame *fr, uint32_t sky) {
    int n = fr->w * fr->h;
    for (int i = 0; i < n; i++) { fr->px[i] = sky; fr->inv[i] = 0.0f; }
}

void fr_rect(Frame *fr, int x, int y, int w, int h, uint32_t color) {
    for (int j = y; j < y + h; j++) {
        if (j < 0 || j >= fr->h) continue;
        for (int i = x; i < x + w; i++) {
            if (i < 0 || i >= fr->w) continue;
            fr->px[j * fr->w + i] = color;
        }
    }
}

static uint32_t shade(uint32_t c, float k) {
    if (k > 1.0f) k = 1.0f;
    uint32_t r = (uint32_t)(((c >> 16) & 255) * k);
    uint32_t g = (uint32_t)(((c >> 8) & 255) * k);
    uint32_t b = (uint32_t)((c & 255) * k);
    return (r << 16) | (g << 8) | b;
}

typedef struct { float x, y, iz; } SV;   /* sommet écran + 1/z */

static void tri(Frame *fr, SV a, SV b, SV c, uint32_t col) {
    float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (fabsf(area) < 1e-4f) return;
    float minx = fminf(a.x, fminf(b.x, c.x)), maxx = fmaxf(a.x, fmaxf(b.x, c.x));
    float miny = fminf(a.y, fminf(b.y, c.y)), maxy = fmaxf(a.y, fmaxf(b.y, c.y));
    int x0 = (int)floorf(minx); if (x0 < 0) x0 = 0;
    int y0 = (int)floorf(miny); if (y0 < 0) y0 = 0;
    int x1 = (int)ceilf(maxx);  if (x1 > fr->w - 1) x1 = fr->w - 1;
    int y1 = (int)ceilf(maxy);  if (y1 > fr->h - 1) y1 = fr->h - 1;
    float inva = 1.0f / area;
    for (int y = y0; y <= y1; y++) {
        float py = y + 0.5f;
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f;
            float w0 = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) * inva;
            float w1 = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) * inva;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            float iz = w0 * a.iz + w1 * b.iz + w2 * c.iz;
            int idx = y * fr->w + x;
            if (iz > fr->inv[idx]) { fr->inv[idx] = iz; fr->px[idx] = col; }
        }
    }
}

/* Polygone convexe en espace vue -> clip plan proche -> projection -> éventail */
static void poly(Frame *fr, const Camera *cam, const Vec3 *v, int n, uint32_t col) {
    Vec3 out[8]; int m = 0;
    for (int i = 0; i < n; i++) {
        Vec3 a = v[i], b = v[(i + 1) % n];
        bool ia = a.z >= NEAR_Z, ib = b.z >= NEAR_Z;
        if (ia) out[m++] = a;
        if (ia != ib) {
            float t = (NEAR_Z - a.z) / (b.z - a.z);
            out[m++] = v3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, NEAR_Z);
        }
    }
    if (m < 3) return;
    SV s[8];
    for (int i = 0; i < m; i++) {
        float iz = 1.0f / out[i].z;
        s[i].x = fr->w * 0.5f + out[i].x * iz * cam->f;
        s[i].y = fr->h * 0.5f - out[i].y * iz * cam->f;
        s[i].iz = iz;
    }
    for (int i = 1; i + 1 < m; i++) tri(fr, s[0], s[i], s[i + 1], col);
}

static const struct { Vec3 n; int8_t c[4][3]; } FACES[6] = {
    { {  1, 0, 0 }, { { 1,-1,-1 }, { 1, 1,-1 }, { 1, 1, 1 }, { 1,-1, 1 } } },
    { { -1, 0, 0 }, { {-1,-1,-1 }, {-1,-1, 1 }, {-1, 1, 1 }, {-1, 1,-1 } } },
    { {  0, 1, 0 }, { {-1, 1,-1 }, {-1, 1, 1 }, { 1, 1, 1 }, { 1, 1,-1 } } },
    { {  0,-1, 0 }, { {-1,-1,-1 }, { 1,-1,-1 }, { 1,-1, 1 }, {-1,-1, 1 } } },
    { {  0, 0, 1 }, { {-1,-1, 1 }, { 1,-1, 1 }, { 1, 1, 1 }, {-1, 1, 1 } } },
    { {  0, 0,-1 }, { {-1,-1,-1 }, {-1, 1,-1 }, { 1, 1,-1 }, { 1,-1,-1 } } },
};

void draw_box(Frame *fr, const Camera *cam, Vec3 ctr, Vec3 size, uint32_t color) {
    Vec3 d = v3sub(ctr, cam->eye);
    float dist2 = v3dot(d, d);
    float rad = 0.5f * (fabsf(size.x) + fabsf(size.y) + fabsf(size.z));
    if (dist2 > (FAR_DIST + rad) * (FAR_DIST + rad)) return;
    if (v3dot(d, cam->fwd) < -rad) return;                    /* derrière la caméra */

    static const Vec3 LIGHT = { 0.42f, 0.80f, 0.43f };
    Vec3 h = v3mul(size, 0.5f);
    for (int f = 0; f < 6; f++) {
        Vec3 n = FACES[f].n;
        Vec3 fc = v3(ctr.x + n.x * h.x, ctr.y + n.y * h.y, ctr.z + n.z * h.z);
        if (v3dot(n, v3sub(cam->eye, fc)) <= 0) continue;     /* face arrière */
        float k = 0.48f + 0.60f * fmaxf(0.0f, v3dot(n, LIGHT));
        Vec3 vs[4];
        for (int i = 0; i < 4; i++) {
            Vec3 w = v3(ctr.x + FACES[f].c[i][0] * h.x,
                        ctr.y + FACES[f].c[i][1] * h.y,
                        ctr.z + FACES[f].c[i][2] * h.z);
            Vec3 r = v3sub(w, cam->eye);
            vs[i] = v3(v3dot(r, cam->right), v3dot(r, cam->up), v3dot(r, cam->fwd));
        }
        poly(fr, cam, vs, 4, shade(color, k));
    }
}

/* Triangle à double face (personnages importés) : la normale est orientée vers la caméra pour l'éclairage */
void draw_tri(Frame *fr, const Camera *cam, Vec3 a, Vec3 b, Vec3 c, uint32_t color) {
    Vec3 n = v3norm(v3cross(v3sub(b, a), v3sub(c, a)));
    Vec3 ctr = v3mul(v3add(v3add(a, b), c), 1.0f / 3.0f);
    if (v3dot(n, v3sub(cam->eye, ctr)) < 0) n = v3mul(n, -1.0f);
    Vec3 p3[3] = { a, b, c }, vs[3];
    for (int i = 0; i < 3; i++) {
        Vec3 r = v3sub(p3[i], cam->eye);
        vs[i] = v3(v3dot(r, cam->right), v3dot(r, cam->up), v3dot(r, cam->fwd));
    }
    poly(fr, cam, vs, 3, shade(color, ps_shade(n)));
}
