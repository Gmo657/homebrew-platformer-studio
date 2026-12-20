/* Backend graphique logiciel (PC et prototype Wii U) : s'appuie sur render.c */
#include "ps.h"

static Frame *F;
static Camera cam;
static const SceneData *S;

void gfx_soft_attach(Frame *fr) { F = fr; }
void gfx_init(const SceneData *sc) { S = sc; }
void gfx_level(const SceneData *sc) { S = sc; }

void gfx_begin(uint32_t sky, Vec3 eye, Vec3 target, float fov) {
    fr_clear(F, sky);
    cam_look(&cam, F, eye, target, fov);
}
void gfx_draw_static(void) {
    if (!S) return;
    for (int i = 0; i < S->nboxes; i++) draw_box(F, &cam, S->boxes[i].pos, S->boxes[i].size, S->boxes[i].color);
}
void gfx_draw_box(Vec3 c, Vec3 s, uint32_t col) { draw_box(F, &cam, c, s, col); }
void gfx_draw_mesh(const Mesh *m, Vec3 pos, float yaw) {
    float sy = sinf(yaw), cy = cosf(yaw);
    for (int i = 0; i < m->ntris; i++) {
        Vec3 w[3];
        for (int k = 0; k < 3; k++) {
            float x = m->tris[i].v[k * 3], y = m->tris[i].v[k * 3 + 1], z = m->tris[i].v[k * 3 + 2];
            w[k] = v3(pos.x + x * cy - z * sy, pos.y + y, pos.z + x * sy + z * cy);   /* rotation d'axe Y : -Z -> direction du joueur */
        }
        draw_tri(F, &cam, w[0], w[1], w[2], m->tris[i].color);
    }
}
void gfx_rect(int x, int y, int w, int h, uint32_t col) { fr_rect(F, x, y, w, h, col); }
void gfx_end(void) {}
