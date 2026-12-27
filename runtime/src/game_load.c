/* Fournisseur de jeu à partir d'un texte (game.txt) : aperçu web, export HTML, PC.
 * Format : lignes "title ...", "subtitle ...", "logo L H", "run x y l RRGGBB", puis une ou plusieurs
 * sections de niveau introduites par une ligne "@level" (contenu = format de scene_load.c). */
#define PS_TEXT 1
#include "ps.h"

static char s_wn[8][16]; static unsigned char s_wc[8];
static char s_title[64], s_sub[100], s_endt[48], s_endx[260];
static LogoRun s_logo[1400];
static GameMeta s_meta;
static GameTheme s_theme; static char s_tk[PS_THEME_TEXTS][44], s_tv[PS_THEME_TEXTS][44];
static const char *s_text;
static int s_off[PS_MAX_LEVELS], s_len[PS_MAX_LEVELS], s_n;
static int s_coff[PS_MAX_CHARS], s_clen[PS_MAX_CHARS], s_cn;            /* personnages : sections « @char » */
static float s_chip[PS_MAX_CHARS], s_csh[PS_MAX_CHARS];
static char s_cname[PS_MAX_CHARS][16];
static MeshTri s_ctris[PS_MAX_TRIS]; static unsigned char s_cpart[PS_MAX_TRIS]; static Mesh s_cmesh; static int s_cloaded = -1;
static SceneData s_cur;

static int to_int(const char **p, const char *e) {
    while (*p < e && (**p == ' ' || **p == '\t')) (*p)++;
    int v = 0, neg = 0;
    if (*p < e && **p == '-') { neg = 1; (*p)++; }
    while (*p < e && **p >= '0' && **p <= '9') v = v * 10 + (*(*p)++ - '0');
    return neg ? -v : v;
}
static unsigned to_hex(const char **p, const char *e) {
    while (*p < e && (**p == ' ' || **p == '\t')) (*p)++;
    unsigned v = 0;
    for (; *p < e; (*p)++) {
        char c = **p; int d;
        if (c >= '0' && c <= '9') d = c - '0'; else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10; else break;
        v = (v << 4) | (unsigned)d;
    }
    return v & 0xFFFFFF;
}
static void set_str(char *d, const char *s) { while ((*d++ = *s++)) {} }
static bool starts(const char *p, const char *e, const char *kw) {
    while (*kw) { if (p >= e || *p != *kw) return false; p++; kw++; }
    return p >= e || *p == ' ' || *p == '\n' || *p == '\r';
}
static void copy_rest(const char *p, const char *e, char *out, int cap) {
    while (p < e && *p == ' ') p++;
    int n = 0;
    while (p < e && *p != '\n' && *p != '\r' && n < cap - 1) out[n++] = *p++;
    out[n] = 0;
}

bool game_parse(const char *text, int len) {
    s_text = text; s_n = 0; s_cn = 0; s_cloaded = -1; s_title[0] = s_sub[0] = 0;
    s_meta.title = s_title; s_meta.subtitle = s_sub; s_meta.logoW = s_meta.logoH = 0; s_meta.logo = s_logo; s_meta.nlogo = 0; s_meta.timer = true; s_meta.ordered = true; s_meta.lives = 0; s_meta.nworlds = 0; s_meta.lang = 0;
    { unsigned char *z = (unsigned char *)&s_theme; for (unsigned i = 0; i < sizeof s_theme; i++) z[i] = 0; }
    set_str(s_endt, "FELICITATIONS !"); set_str(s_endx, "VOUS AVEZ TERMINE TOUS LES NIVEAUX.|MERCI D'AVOIR JOUE !"); s_meta.endTitle = s_endt; s_meta.endText = s_endx;
    const char *p = text, *end = text + len;
    int cur = -1, ccur = -1;
    while (p < end) {
        const char *le = p;
        while (le < end && *le != '\n') le++;
        if (starts(p, le, "@char")) {                                 /* @char hancheMm epauleMm NOM */
            if (cur >= 0) { s_len[cur] = (int)(p - text) - s_off[cur]; cur = -1; }
            if (ccur >= 0) s_clen[ccur] = (int)(p - text) - s_coff[ccur];
            if (s_cn < PS_MAX_CHARS) {
                ccur = s_cn++; const char *q = p + 5;
                s_chip[ccur] = (float)to_int(&q, le) * 0.001f; s_csh[ccur] = (float)to_int(&q, le) * 0.001f;
                copy_rest(q, le, s_cname[ccur], sizeof s_cname[ccur]);
                s_coff[ccur] = (int)(le < end ? le + 1 - text : le - text);
            } else ccur = -1;
        } else if (starts(p, le, "@level")) {
            if (ccur >= 0) { s_clen[ccur] = (int)(p - text) - s_coff[ccur]; ccur = -1; }
            if (cur >= 0) s_len[cur] = (int)(p - text) - s_off[cur];
            if (s_n < PS_MAX_LEVELS) { cur = s_n++; s_off[cur] = (int)(le < end ? le + 1 - text : le - text); }
            else cur = -1;
        } else if (cur < 0 && ccur < 0) {
            const char *q;
            if (starts(p, le, "title")) copy_rest(p + 5, le, s_title, sizeof s_title);
            else if (starts(p, le, "subtitle")) copy_rest(p + 8, le, s_sub, sizeof s_sub);
            else if (starts(p, le, "ordered")) { q = p + 7; s_meta.ordered = to_int(&q, le) != 0; }
            else if (starts(p, le, "world") && s_meta.nworlds < 8) {
                q = p + 5; int k = s_meta.nworlds++; s_wc[k] = (unsigned char)to_int(&q, le);
                copy_rest(q, le, s_wn[k], sizeof s_wn[k]); s_meta.wname[k] = s_wn[k]; s_meta.wcount[k] = s_wc[k];
            }
            else if (starts(p, le, "theme")) { q = p + 5; int i = to_int(&q, le); unsigned c = to_hex(&q, le); if (i >= 0 && i < PS_THEME_COLORS) s_theme.col[i] = 0x1000000u | c; }
            else if (starts(p, le, "bgtop")) { q = p + 5; s_theme.bgTop = 0x1000000u | to_hex(&q, le); }
            else if (starts(p, le, "bgbot")) { q = p + 5; s_theme.bgBottom = 0x1000000u | to_hex(&q, le); }
            else if (starts(p, le, "text") && s_theme.ntext < PS_THEME_TEXTS) {      /* text CLE=VALEUR (la clé est le texte français d'origine) */
                q = p + 4; while (q < le && *q == ' ') q++;
                const char *eq = q; while (eq < le && *eq != '=') eq++;
                if (eq < le) {
                    int n = s_theme.ntext, k = 0;
                    for (; q < eq && k < 43; q++) s_tk[n][k++] = *q;
                    s_tk[n][k] = 0; k = 0;
                    for (q = eq + 1; q < le && *q != '\r' && k < 43; q++) s_tv[n][k++] = *q;
                    s_tv[n][k] = 0;
                    s_theme.tkey[n] = s_tk[n]; s_theme.tval[n] = s_tv[n]; s_theme.ntext++;
                }
            }
            else if (starts(p, le, "lang")) { q = p + 4; while (q < le && *q == ' ') q++; s_meta.lang = (q + 1 < le && q[0] == 'e' && q[1] == 'n') ? 1 : 0; }
            else if (starts(p, le, "lives")) { q = p + 5; s_meta.lives = to_int(&q, le); }
            else if (starts(p, le, "endtitle")) copy_rest(p + 8, le, s_endt, sizeof s_endt);
            else if (starts(p, le, "endtext")) copy_rest(p + 7, le, s_endx, sizeof s_endx);
            else if (starts(p, le, "timer")) { q = p + 5; s_meta.timer = to_int(&q, le) != 0; }
            else if (starts(p, le, "logo")) { q = p + 4; s_meta.logoW = to_int(&q, le); s_meta.logoH = to_int(&q, le); }
            else if (starts(p, le, "run") && s_meta.nlogo < 1400) {
                q = p + 3; LogoRun *r = &s_logo[s_meta.nlogo++];
                r->x = (short)to_int(&q, le); r->y = (short)to_int(&q, le); r->w = (short)to_int(&q, le); r->color = to_hex(&q, le);
            }
        }
        p = le < end ? le + 1 : end;
    }
    if (cur >= 0) s_len[cur] = len - s_off[cur];
    if (ccur >= 0) s_clen[ccur] = len - s_coff[ccur];
    return s_n > 0;
}

const GameMeta *game_meta(void) { return &s_meta; }
const GameTheme *game_theme(void) { return &s_theme; }
int level_count(void) { return s_n; }
const SceneData *level_open(int i) {
    if (i < 0 || i >= s_n) return 0;
    return scene_parse(s_text + s_off[i], s_len[i], &s_cur) ? &s_cur : 0;
}
void game_audio_setup(void) {}
int game_char_count(void) { return s_cn; }
const char *game_char_name(int i) { return (i >= 0 && i < s_cn) ? s_cname[i] : ""; }
const Mesh *game_char_mesh(int i) {
    if (i < 0 || i >= s_cn) return 0;
    if (s_cloaded != i) {
        int n = mesh_parse_text(s_text + s_coff[i], s_clen[i], s_ctris, s_cpart, PS_MAX_TRIS);
        s_cmesh.tris = s_ctris; s_cmesh.ntris = n; s_cmesh.part = s_cpart; s_cmesh.hipY = s_chip[i]; s_cmesh.shoulderY = s_csh[i];
        s_cloaded = i;
    }
    return s_cmesh.ntris > 0 ? &s_cmesh : 0;
}
