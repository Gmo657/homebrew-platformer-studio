/* Backend GPU Wii (Flipper/Hollywood) via GX / libogc.
 * Le niveau statique est enregistré dans une liste d'affichage GX (display list) : le GPU la rejoue sans
 * repasser par le CPU. Objets dynamiques : cube transformé par matrice GX ; personnage importé : transformé
 * et éclairé par le CPU. Aucune texture, un seul étage TEV (couleur de sommet). NON TESTÉ : à valider avec devkitPro / Dolphin. */
#include <gccore.h>
#include <ogc/conf.h>
#include <malloc.h>
#include <string.h>
#include "ps.h"

#define FIFO_SIZE (256 * 1024)

static GXRModeObj *rmode;
static void *xfb[2];
static int fb;
static void *fifo;
static void *dl;
static u32 dlUsed;
static Mtx view;
static float aspect = 4.0f / 3.0f;
static bool firstFrame = true;
static Mtx44 proj3d;
static bool mode2d;      /* vrai tant que la projection orthographique (gfx_rect) est active */

/* gfx_rect (ciel, étoiles, HUD) charge une projection orthographique sans test de profondeur : avant tout dessin 3D qui
 * suit (fond du ciel dessiné avant le niveau), on remet la projection en perspective et le tampon de profondeur. */
static void set_3d(void) {
    if (!mode2d) return;
    mode2d = false;
    GX_LoadProjectionMtx(proj3d, GX_PERSPECTIVE);
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
}

static const struct { float n[3]; float c[4][3]; } FACE[6] = {
    { { 1, 0, 0 }, { { 1,-1,-1 }, { 1, 1,-1 }, { 1, 1, 1 }, { 1,-1, 1 } } },
    { {-1, 0, 0 }, { {-1,-1,-1 }, {-1,-1, 1 }, {-1, 1, 1 }, {-1, 1,-1 } } },
    { { 0, 1, 0 }, { {-1, 1,-1 }, {-1, 1, 1 }, { 1, 1, 1 }, { 1, 1,-1 } } },
    { { 0,-1, 0 }, { {-1,-1,-1 }, { 1,-1,-1 }, { 1,-1, 1 }, {-1,-1, 1 } } },
    { { 0, 0, 1 }, { {-1,-1, 1 }, { 1,-1, 1 }, { 1, 1, 1 }, {-1, 1, 1 } } },
    { { 0, 0,-1 }, { {-1,-1,-1 }, {-1, 1,-1 }, { 1, 1,-1 }, { 1,-1,-1 } } },
};

static u8 ch(u32 c, int shift, float k) {
    float v = ((c >> shift) & 255) * k;
    return v > 255.0f ? 255 : (u8)v;
}

/* Émet les 24 sommets (6 quads) d'une boîte directement dans le flux GX (ou la display list en cours) */
static void emit_box(Vec3 c, Vec3 h, u32 color) {
    for (int f = 0; f < 6; f++) {
        float k = ps_shade(v3(FACE[f].n[0], FACE[f].n[1], FACE[f].n[2]));
        u8 r = ch(color, 16, k), g = ch(color, 8, k), b = ch(color, 0, k);
        for (int i = 0; i < 4; i++) {
            GX_Position3f32(c.x + FACE[f].c[i][0] * h.x, c.y + FACE[f].c[i][1] * h.y, c.z + FACE[f].c[i][2] * h.z);
            GX_Color4u8(r, g, b, 255);
        }
    }
}

void gfx_level(const SceneData *sc) {
    if (!sc) return;
    GX_DrawDone();                                    /* le GPU ne doit plus lire l'ancienne liste */
    if (dl) { free(dl); dl = 0; }
    dlUsed = 0;
    if (sc->nboxes > 0) {
        u32 cap = ((u32)sc->nboxes * 24 * 16 + 128 + 31) & ~31u;
        dl = memalign(32, cap);
        memset(dl, 0, cap);
        DCInvalidateRange(dl, cap);
        GX_BeginDispList(dl, cap);
        GX_Begin(GX_QUADS, GX_VTXFMT0, (u16)(sc->nboxes * 24));
        for (int i = 0; i < sc->nboxes; i++)
            emit_box(sc->boxes[i].pos, v3mul(sc->boxes[i].size, 0.5f), sc->boxes[i].color);
        GX_End();
        dlUsed = GX_EndDispList();
    }
}

void gfx_init(const SceneData *sc) {
    VIDEO_Init();
    CONF_Init();
    rmode = VIDEO_GetPreferredMode(NULL);
    if (CONF_GetAspectRatio() == CONF_ASPECT_16_9) aspect = 16.0f / 9.0f;
    xfb[0] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
    xfb[1] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
    VIDEO_Configure(rmode);
    VIDEO_SetNextFramebuffer(xfb[0]);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (rmode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();

    fifo = memalign(32, FIFO_SIZE);
    memset(fifo, 0, FIFO_SIZE);
    GX_Init(fifo, FIFO_SIZE);
    GXColor black = { 0, 0, 0, 255 };
    GX_SetCopyClear(black, GX_MAX_Z24);
    GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
    f32 yscale = GX_GetYScaleFactor(rmode->efbHeight, rmode->xfbHeight);
    u32 xfbHeight = GX_SetDispCopyYScale(yscale);
    GX_SetScissor(0, 0, rmode->fbWidth, rmode->efbHeight);
    GX_SetDispCopySrc(0, 0, rmode->fbWidth, rmode->efbHeight);
    GX_SetDispCopyDst(rmode->fbWidth, xfbHeight);
    GX_SetCopyFilter(rmode->aa, rmode->sample_pattern, GX_TRUE, rmode->vfilter);
    GX_SetFieldMode(rmode->field_rendering, ((rmode->viHeight == 2 * rmode->xfbHeight) ? GX_ENABLE : GX_DISABLE));
    GX_SetCullMode(GX_CULL_NONE);                       /* double face : pas de dépendance au sens des triangles */
    GX_SetDispCopyGamma(GX_GM_1_0);

    /* Format de sommet : position + couleur, un seul étage TEV qui laisse passer la couleur */
    GX_ClearVtxDesc();
    GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
    GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetNumChans(1);
    GX_SetNumTexGens(0);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);

    gfx_level(sc);
}

void gfx_begin(uint32_t sky, Vec3 eye, Vec3 target, float fovDeg) {
    GXColor bg = { (u8)(sky >> 16), (u8)(sky >> 8), (u8)sky, 255 };
    GX_SetCopyClear(bg, GX_MAX_Z24);
    GX_SetViewport(0, 0, rmode->fbWidth, rmode->efbHeight, 0, 1);
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GX_SetColorUpdate(GX_TRUE);

    guPerspective(proj3d, fovDeg, aspect, 0.15f, 90.0f);
    GX_LoadProjectionMtx(proj3d, GX_PERSPECTIVE);
    mode2d = false;
    guVector cam = { eye.x, eye.y, eye.z }, up = { 0, 1, 0 }, look = { target.x, target.y, target.z };
    guLookAt(view, &cam, &up, &look);
    GX_LoadPosMtxImm(view, GX_PNMTX0);
}

void gfx_draw_static(void) {
    if (!dlUsed) return;
    set_3d();
    GX_LoadPosMtxImm(view, GX_PNMTX0);
    GX_CallDispList(dl, dlUsed);
}

void gfx_draw_box(Vec3 c, Vec3 s, uint32_t color) {
    set_3d();
    GX_LoadPosMtxImm(view, GX_PNMTX0);
    GX_Begin(GX_QUADS, GX_VTXFMT0, 24);
    emit_box(c, v3mul(s, 0.5f), color);
    GX_End();
}

void gfx_draw_mesh(const Mesh *m, Vec3 pos, float yaw) {
    int n = m->ntris < PS_MAX_TRIS ? m->ntris : PS_MAX_TRIS;
    if (!n) return;
    set_3d();
    /* position de l'oeil = colonne de la matrice de vue inverse ; on le recalcule depuis la vue */
    Mtx inv; guMtxInverse(view, inv);
    Vec3 eye = v3(inv[0][3], inv[1][3], inv[2][3]);
    float sy = sinf(yaw), cy = cosf(yaw);
    GX_LoadPosMtxImm(view, GX_PNMTX0);
    GX_Begin(GX_TRIANGLES, GX_VTXFMT0, (u16)(n * 3));
    for (int i = 0; i < n; i++) {
        Vec3 w[3];
        for (int k = 0; k < 3; k++) {
            float x = m->tris[i].v[k * 3], y = m->tris[i].v[k * 3 + 1], z = m->tris[i].v[k * 3 + 2];
            w[k] = v3(pos.x + x * cy - z * sy, pos.y + y, pos.z + x * sy + z * cy);
        }
        Vec3 nrm = v3norm(v3cross(v3sub(w[1], w[0]), v3sub(w[2], w[0])));
        Vec3 ctr = v3mul(v3add(v3add(w[0], w[1]), w[2]), 1.0f / 3.0f);
        if (v3dot(nrm, v3sub(eye, ctr)) < 0) nrm = v3mul(nrm, -1.0f);
        float k = ps_shade(nrm);
        u32 c = m->tris[i].color;
        u8 r = ch(c, 16, k), g = ch(c, 8, k), b = ch(c, 0, k);
        for (int j = 0; j < 3; j++) { GX_Position3f32(w[j].x, w[j].y, w[j].z); GX_Color4u8(r, g, b, 255); }
    }
    GX_End();
}

void gfx_rect(int x, int y, int w, int h, uint32_t color) {
    Mtx44 o; Mtx id;
    mode2d = true;
    guOrtho(o, 0, GFX_H, 0, GFX_W, 0, 1);
    GX_LoadProjectionMtx(o, GX_ORTHOGRAPHIC);
    guMtxIdentity(id);
    GX_LoadPosMtxImm(id, GX_PNMTX0);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    u8 r = color >> 16, g = color >> 8, b = color;
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    GX_Position3f32((f32)x, (f32)y, -0.5f);             GX_Color4u8(r, g, b, 255);
    GX_Position3f32((f32)(x + w), (f32)y, -0.5f);       GX_Color4u8(r, g, b, 255);
    GX_Position3f32((f32)(x + w), (f32)(y + h), -0.5f); GX_Color4u8(r, g, b, 255);
    GX_Position3f32((f32)x, (f32)(y + h), -0.5f);       GX_Color4u8(r, g, b, 255);
    GX_End();
}

void gfx_end(void) {
    mode2d = false;
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GX_SetColorUpdate(GX_TRUE);
    GX_CopyDisp(xfb[fb], GX_TRUE);
    GX_DrawDone();
    VIDEO_SetNextFramebuffer(xfb[fb]);
    if (firstFrame) { VIDEO_SetBlack(FALSE); firstFrame = false; }
    VIDEO_Flush();
    VIDEO_WaitVSync();
    fb ^= 1;
}

void gfx_soft_attach(Frame *fr) { (void)fr; }
