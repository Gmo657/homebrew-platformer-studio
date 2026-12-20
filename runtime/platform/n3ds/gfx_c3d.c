/* Backend GPU 3DS (PICA200) via citro3d.
 * Optimisations : tout le niveau statique est cuit dans UN SEUL tampon de sommets (1 appel de dessin),
 * l'ombrage plat est précalculé dans les couleurs de sommets (shader minimal : 4 dp4 + 1 mul),
 * les objets dynamiques réutilisent un cube unitaire partagé (matrice MVP calculée sur CPU).
 * NON TESTÉ sur console : à valider avec devkitPro / Citra. */
#include <3ds.h>
#include <citro3d.h>
#include <string.h>
#include "ps.h"

void ps_trace(const char *msg);                 /* journal sdmc:/3ds/hps_log.txt (défini dans main_3ds.c) */

extern const u8 vshader_shbin[];
extern const u32 vshader_shbin_size;

#define TOP_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

/* IMPORTANT : le PICA200 ne normalise PAS les attributs GPU_UNSIGNED_BYTE : le shader reçoit 0..255 (pas 0..1).
 * Toutes les teintes sont donc multipliées par CN = 1/255 pour que (octet x teinte) retombe dans 0..1.
 * Sans cela, toutes les couleurs saturent au blanc. */
#define CN (1.0f / 255.0f)

typedef struct { float x, y, z; u8 r, g, b, a; } Vtx;   /* 16 octets */

static C3D_RenderTarget *top;
static DVLB_s *dvlb;
static shaderProgram_s prog;
static int uProj, uTint;
static C3D_Mtx projM, viewM, vpM, orthoM;
static C3D_BufInfo bufStatic, bufCube, bufQuad, bufMesh[2];
static Vtx *vStatic, *vCube, *vQuad, *vMesh[2];   /* tampon de maillage double : le GPU lit l'image précédente */
static int meshFrame;
#define RECT_MAX 12000                  /* rectangles 2D par image (regroupés en un seul tampon) */
static Vtx *vRect[2];
static C3D_BufInfo bufRect[2];
static int nRect, nRectDrawn, traceFrames;
static Vec3 camEye;
static int nStatic;
static u32 clearColor;
static const char *initErr;          /* message d'erreur affiché sur l'écran du bas */
const char *gfx_error(void) { return initErr; }

static const struct { float n[3]; float c[4][3]; } FACE[6] = {
    { { 1, 0, 0 }, { { 1,-1,-1 }, { 1, 1,-1 }, { 1, 1, 1 }, { 1,-1, 1 } } },
    { {-1, 0, 0 }, { {-1,-1,-1 }, {-1,-1, 1 }, {-1, 1, 1 }, {-1, 1,-1 } } },
    { { 0, 1, 0 }, { {-1, 1,-1 }, {-1, 1, 1 }, { 1, 1, 1 }, { 1, 1,-1 } } },
    { { 0,-1, 0 }, { {-1,-1,-1 }, { 1,-1,-1 }, { 1,-1, 1 }, {-1,-1, 1 } } },
    { { 0, 0, 1 }, { {-1,-1, 1 }, { 1,-1, 1 }, { 1, 1, 1 }, {-1, 1, 1 } } },
    { { 0, 0,-1 }, { {-1,-1,-1 }, {-1, 1,-1 }, { 1, 1,-1 }, { 1,-1,-1 } } },
};

static u8 sh(u32 c, int shift, float k) {
    float v = ((c >> shift) & 255) * k;
    return v > 255.0f ? 255 : (u8)v;
}

/* Écrit les 6 sommets (2 triangles) d'une boîte (centre, demi-taille h) ; k=1 pour le cube partagé */
static Vtx *emit_box(Vtx *o, Vec3 ctr, Vec3 h, u32 color) {
    static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
    for (int f = 0; f < 6; f++) {
        float nx = FACE[f].n[0], ny = FACE[f].n[1], nz = FACE[f].n[2];
        float d = 0.42f * nx + 0.80f * ny + 0.43f * nz;
        float k = 0.48f + 0.60f * (d > 0 ? d : 0);
        for (int t = 0; t < 6; t++) {
            const float *c = FACE[f].c[idx[t]];
            o->x = ctr.x + c[0] * h.x; o->y = ctr.y + c[1] * h.y; o->z = ctr.z + c[2] * h.z;
            o->r = sh(color, 16, k); o->g = sh(color, 8, k); o->b = sh(color, 0, k); o->a = 255;
            o++;
        }
    }
    return o;
}

static void setup_buf(C3D_BufInfo *bi, Vtx *v) {
    BufInfo_Init(bi);
    BufInfo_Add(bi, v, sizeof(Vtx), 2, 0x10);
}

/* Niveau statique : un seul tampon (recréé à chaque changement de niveau) */
void gfx_level(const SceneData *sc) {
    if (initErr || !sc) return;
    if (vStatic) { gspWaitForP3D(); linearFree(vStatic); vStatic = 0; }
    nStatic = sc->nboxes * 36;
    vStatic = (Vtx *)linearAlloc(sizeof(Vtx) * (nStatic ? nStatic : 1));
    if (!vStatic) { initErr = "memoire lineaire insuffisante (niveau trop gros)"; return; }
    Vtx *o = vStatic;
    for (int i = 0; i < sc->nboxes; i++)
        o = emit_box(o, sc->boxes[i].pos, v3mul(sc->boxes[i].size, 0.5f), sc->boxes[i].color);
    GSPGPU_FlushDataCache(vStatic, sizeof(Vtx) * nStatic);
    setup_buf(&bufStatic, vStatic);
}

void gfx_init(const SceneData *sc) {
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    ps_trace("gfx: C3D_Init ok");
    top = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, TOP_TRANSFER_FLAGS);
    ps_trace("gfx: cible de rendu ok");

    dvlb = DVLB_ParseFile((u32 *)vshader_shbin, vshader_shbin_size);
    if (!dvlb || dvlb->numDVLE < 1) { initErr = "shader PICA invalide (DVLB_ParseFile)"; return; }
    shaderProgramInit(&prog);
    shaderProgramSetVsh(&prog, &dvlb->DVLE[0]);
    C3D_BindProgram(&prog);
    ps_trace("gfx: shader lie ok");
    uProj = shaderInstanceGetUniformLocation(prog.vertexShader, "projection");
    uTint = shaderInstanceGetUniformLocation(prog.vertexShader, "tint");
    if (uProj < 0 || uTint < 0) { initErr = "uniformes shader introuvables"; return; }

    C3D_AttrInfo *ai = C3D_GetAttrInfo();
    AttrInfo_Init(ai);
    AttrInfo_AddLoader(ai, 0, GPU_FLOAT, 3);          /* v0 = position */
    AttrInfo_AddLoader(ai, 1, GPU_UNSIGNED_BYTE, 4);  /* v1 = couleur (0..255 non normalisé : voir CN) */

    C3D_TexEnv *env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
    C3D_CullFace(GPU_CULL_NONE);
    ps_trace("gfx: etats GPU ok");

    /* Cube unitaire partagé (blanc : la couleur vient de la teinte) */
    vCube = (Vtx *)linearAlloc(sizeof(Vtx) * 36);
    emit_box(vCube, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 0xFFFFFF);
    GSPGPU_FlushDataCache(vCube, sizeof(Vtx) * 36);
    setup_buf(&bufCube, vCube);
    ps_trace("gfx: cube ok");

    /* Quad 2D pour le HUD : [0,1]x[0,1] */
    vQuad = (Vtx *)linearAlloc(sizeof(Vtx) * 6);
    static const float q[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
    for (int i = 0; i < 6; i++) { vQuad[i].x = q[i][0]; vQuad[i].y = q[i][1]; vQuad[i].z = 0; vQuad[i].r = vQuad[i].g = vQuad[i].b = vQuad[i].a = 255; }
    GSPGPU_FlushDataCache(vQuad, sizeof(Vtx) * 6);
    setup_buf(&bufQuad, vQuad);
    ps_trace("gfx: quad ok");

    for (int i = 0; i < 2; i++) {                     /* personnage importé : transformé et éclairé par le CPU */
        vMesh[i] = (Vtx *)linearAlloc(sizeof(Vtx) * PS_MAX_TRIS * 3);
        setup_buf(&bufMesh[i], vMesh[i]);
    }

    for (int i = 0; i < 2; i++) {                     /* rectangles 2D (texte, logo, fond) : un seul appel de dessin */
        vRect[i] = (Vtx *)linearAlloc(sizeof(Vtx) * RECT_MAX * 6);
        if (!vRect[i]) { initErr = "memoire lineaire insuffisante (rectangles 2D)"; return; }
        setup_buf(&bufRect[i], vRect[i]);
    }
    ps_trace("gfx: tampons personnage ok");
    Mtx_OrthoTilt(&orthoM, 0.0f, GFX_W, GFX_H, 0.0f, 0.0f, 1.0f, true);   /* y vers le bas, pixels */
    gfx_level(sc);
    ps_trace("gfx: niveau ok");
}

/* Dessine d'un coup les rectangles 2D accumulés depuis le dernier envoi */
static void flush_rects(void) {
    int n = nRect - nRectDrawn;
    if (initErr || n <= 0) return;
    Vtx *first = vRect[meshFrame] + nRectDrawn * 6;
    GSPGPU_FlushDataCache(first, sizeof(Vtx) * n * 6);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_SetBufInfo(&bufRect[meshFrame]);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &orthoM);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, CN, CN, CN, CN);
    C3D_DrawArrays(GPU_TRIANGLES, nRectDrawn * 6, n * 6);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    nRectDrawn = nRect;
}

void gfx_begin(uint32_t sky, Vec3 eye, Vec3 target, float fovDeg) {
    if (initErr) return;
    clearColor = (sky << 8) | 0xFF;
    camEye = eye;
    meshFrame ^= 1;
    nRect = nRectDrawn = 0;
    if (traceFrames < 2) ps_trace("gfx_begin");
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C3D_RenderTargetClear(top, C3D_CLEAR_ALL, clearColor, 0);
    C3D_FrameDrawOn(top);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);

    Mtx_PerspTilt(&projM, C3D_AngleFromDegrees(fovDeg), C3D_AspectRatioTop, 0.15f, 90.0f, false);
    Mtx_LookAt(&viewM, FVec3_New(eye.x, eye.y, eye.z), FVec3_New(target.x, target.y, target.z),
               FVec3_New(0, 1, 0), false);
    Mtx_Multiply(&vpM, &projM, &viewM);
}

void gfx_draw_static(void) {
    if (initErr) return;
    flush_rects();
    if (!nStatic) return;
    C3D_SetBufInfo(&bufStatic);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &vpM);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, CN, CN, CN, CN);
    C3D_DrawArrays(GPU_TRIANGLES, 0, nStatic);
}

void gfx_draw_box(Vec3 c, Vec3 s, uint32_t color) {
    if (initErr) return;
    flush_rects();
    C3D_Mtx m, mvp;
    Mtx_Identity(&m);
    Mtx_Translate(&m, c.x, c.y, c.z, true);
    Mtx_Scale(&m, s.x, s.y, s.z);
    Mtx_Multiply(&mvp, &vpM, &m);
    C3D_SetBufInfo(&bufCube);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &mvp);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, ((color >> 16) & 255) / 255.0f * CN, ((color >> 8) & 255) / 255.0f * CN,
                  (color & 255) / 255.0f * CN, CN);
    C3D_DrawArrays(GPU_TRIANGLES, 0, 36);
}

void gfx_draw_mesh(const Mesh *m, Vec3 pos, float yaw) {
    if (initErr) return;
    flush_rects();
    int n = m->ntris < PS_MAX_TRIS ? m->ntris : PS_MAX_TRIS;
    if (!n) return;
    Vtx *o = vMesh[meshFrame];
    float sy = sinf(yaw), cy = cosf(yaw);
    for (int i = 0; i < n; i++) {
        Vec3 w[3];
        for (int k = 0; k < 3; k++) {
            float x = m->tris[i].v[k * 3], y = m->tris[i].v[k * 3 + 1], z = m->tris[i].v[k * 3 + 2];
            w[k] = v3(pos.x + x * cy - z * sy, pos.y + y, pos.z + x * sy + z * cy);
        }
        Vec3 nrm = v3norm(v3cross(v3sub(w[1], w[0]), v3sub(w[2], w[0])));
        Vec3 ctr = v3mul(v3add(v3add(w[0], w[1]), w[2]), 1.0f / 3.0f);
        if (v3dot(nrm, v3sub(camEye, ctr)) < 0) nrm = v3mul(nrm, -1.0f);     /* double face */
        float k = ps_shade(nrm);
        u32 c = m->tris[i].color;
        for (int j = 0; j < 3; j++, o++) {
            o->x = w[j].x; o->y = w[j].y; o->z = w[j].z;
            o->r = sh(c, 16, k); o->g = sh(c, 8, k); o->b = sh(c, 0, k); o->a = 255;
        }
    }
    GSPGPU_FlushDataCache(vMesh[meshFrame], sizeof(Vtx) * n * 3);
    C3D_SetBufInfo(&bufMesh[meshFrame]);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &vpM);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, CN, CN, CN, CN);
    C3D_DrawArrays(GPU_TRIANGLES, 0, n * 3);
}

void gfx_rect(int x, int y, int w, int h, uint32_t color) {
    if (initErr || nRect >= RECT_MAX || w <= 0 || h <= 0) return;
    Vtx *o = vRect[meshFrame] + nRect * 6;
    static const float q[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
    u8 r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
    for (int i = 0; i < 6; i++, o++) {
        o->x = (float)x + q[i][0] * w; o->y = (float)y + q[i][1] * h; o->z = 0.5f;
        o->r = r; o->g = g; o->b = b; o->a = 255;
    }
    nRect++;
}

void gfx_end(void) {
    if (initErr) return;
    if (traceFrames < 2) ps_trace("gfx_end: rectangles");
    flush_rects();
    if (traceFrames < 2) ps_trace("gfx_end: FrameEnd");
    C3D_FrameEnd(0);
    if (traceFrames < 2) { ps_trace("gfx_end: fin"); traceFrames++; }
}

void gfx_soft_attach(Frame *fr) { (void)fr; }   /* inutilisé sur 3DS */

void gfx_exit(void) {
    if (initErr) return;
    if (vStatic) linearFree(vStatic); linearFree(vCube); linearFree(vQuad); linearFree(vMesh[0]); linearFree(vMesh[1]); linearFree(vRect[0]); linearFree(vRect[1]);
    shaderProgramFree(&prog);
    DVLB_Free(dvlb);
    C3D_Fini();
}
