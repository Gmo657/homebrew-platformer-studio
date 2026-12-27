/* Écrans titre / menu des niveaux et boucle d'application, communs à toutes les plateformes.
 * Tout est dessiné avec gfx_rect (rectangles) : police 5x7 intégrée, logo en bandes de pixels. */
#include "ps.h"
#include <string.h>
#include <stddef.h>

#ifndef PS_RESET_NAME
#define PS_RESET_NAME "SELECT"      /* nom de la touche « recommencer / crédits » (Wii : 1, Wii U : MINUS, web : R) */
#endif

/* ---------- thème : couleurs et textes personnalisables (voir « Apparence » dans l'éditeur) ----------
 * Chaque rôle remplace une couleur d'origine du menu : toute couleur dessinée qui vaut la couleur d'origine est remplacée
 * (les sprites des personnages ne sont pas touchés). Les textes personnalisés remplacent le texte français d'origine. */
static void ps_rect_raw(int x, int y, int w, int h, uint32_t c) { gfx_rect(x, y, w, h, c); }
static const uint32_t TH_DEF[PS_THEME_COLORS] = { 0xFFE24A, 0xFFFFFF, 0xBBD0FF, 0x203060, 0x402000, 0x102040, 0x25417A, 0x2F6FDB, 0x14233F, 0x60FF80, 0xFF6070, 0x3FA34D };
static uint32_t thc(uint32_t c) {
    const GameTheme *t = game_theme();
    if (!t) return c;
    for (int i = 0; i < PS_THEME_COLORS; i++) if (t->col[i] && c == TH_DEF[i]) return t->col[i] & 0xFFFFFF;
    return c;
}
static void themed_rect(int x, int y, int w, int h, uint32_t c) { ps_rect_raw(x, y, w, h, thc(c)); }
static void (*s_uiraw)(int, int, int, int, uint32_t);
static void ui_rect(int x, int y, int w, int h, uint32_t c) { s_uiraw(x, y, w, h, thc(c)); }
#define gfx_rect themed_rect

/* ---------- Sauvegarde (niveaux terminés + meilleurs temps) ----------
 * Active seulement si la plateforme définit PS_SAVE_DIR (3DS, Wii, Wii U, PC). Un échec d'écriture est sans conséquence. */
#ifdef PS_SAVE_DIR
#include <stdio.h>
typedef struct { char magic[4]; int n; float best[PS_MAX_LEVELS]; unsigned char done[PS_MAX_LEVELS]; unsigned char timerPref; unsigned char full[PS_MAX_LEVELS]; unsigned char skin; unsigned char quality; } SaveData;   /* full, skin : ajoutés après coup, lus s'ils existent */

static void save_path(char *out, int cap) {
    const GameMeta *m = game_meta();
    int k = 0;
    for (const char *p = PS_SAVE_DIR "hps_"; *p && k < cap - 1; p++) out[k++] = *p;
    if (m && m->title)
        for (const char *p = m->title; *p && k < cap - 12; p++)
            if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9')) out[k++] = *p;
    for (const char *p = ".sav"; *p && k < cap - 1; p++) out[k++] = *p;
    out[k] = 0;
}
static void save_load(App *a) {
    char path[160]; save_path(path, sizeof path);
    FILE *f = fopen(path, "rb"); if (!f) return;
    SaveData d; memset(&d, 0, sizeof d);
    size_t got = fread(&d, 1, sizeof d, f);
    if (got >= offsetof(SaveData, full) && d.magic[0] == 'H' && d.magic[1] == 'P' && d.magic[2] == 'S' && d.magic[3] == '2')
        for (int i = 0; i < a->nlev && i < PS_MAX_LEVELS; i++) {
            a->done[i] = d.done[i] != 0;
            a->full[i] = d.full[i] != 0;
            a->best[i] = (d.best[i] > 0.0f && d.best[i] < 100000.0f) ? d.best[i] : 0.0f;
        }
    a->timerPref = d.timerPref <= 2 ? d.timerPref : 0;
    if (got > offsetof(SaveData, quality) && d.quality <= 2) a->quality = d.quality;
    if (got > offsetof(SaveData, skin)) a->skin = d.skin < game_skin_count() + game_char_count() ? d.skin : a->skin;
    fclose(f);
}
static void save_store(const App *a) {
    char path[160]; save_path(path, sizeof path);
    SaveData d; memset(&d, 0, sizeof d);
    d.magic[0] = 'H'; d.magic[1] = 'P'; d.magic[2] = 'S'; d.magic[3] = '2'; d.n = a->nlev; d.timerPref = a->timerPref; d.skin = (unsigned char)a->skin; d.quality = (unsigned char)a->quality;
    for (int i = 0; i < a->nlev && i < PS_MAX_LEVELS; i++) { d.best[i] = a->best[i]; d.done[i] = a->done[i]; d.full[i] = a->full[i]; }
    FILE *f = fopen(path, "wb"); if (!f) return;
    fwrite(&d, sizeof d, 1, f); fclose(f);
}
#else
static void save_load(App *a) { (void)a; }
static void save_store(const App *a) { (void)a; }
#endif

/* « M:SS.D » (secondes -> texte) */
static void fmt_time(char *o, float t) {
    if (t < 0) t = 0;
    if (t > 5999.9f) t = 5999.9f;
    int d = (int)(t * 10.0f + 0.5f), m = d / 600, sec = (d / 10) % 60, k = 0;
    if (m >= 10) o[k++] = (char)('0' + m / 10);
    o[k++] = (char)('0' + m % 10); o[k++] = ':';
    o[k++] = (char)('0' + sec / 10); o[k++] = (char)('0' + sec % 10); o[k++] = '.'; o[k++] = (char)('0' + d % 10); o[k] = 0;
}
/* ---------- langue du jeu : le français est la langue d'origine, l'anglais est appliqué à l'affichage ----------
 * La langue vient du jeu (réglage « Langue du jeu » de l'éditeur, ligne « lang » de game.txt) ; app_set_lang() la force.
 * tr() remplace un texte entier ; text_width / text_draw / cat l'appliquent, donc tout le jeu est traduit sans autre changement. */
static int s_lang = -1;
void app_set_lang(int l) { s_lang = l < 0 ? -1 : (l ? 1 : 0); }
int app_lang(void) { if (s_lang >= 0) return s_lang; const GameMeta *m = game_meta(); return m ? m->lang : 0; }
static const struct { const char *fr, *en; } TR_TAB[] = {
    { "APPUYEZ SUR START", "PRESS START" },
    { "NOUVELLE PARTIE", "NEW GAME" },
    { "COMBIEN DE JOUEURS ?", "HOW MANY PLAYERS?" },
    { "1 JOUEUR", "1 PLAYER" },
    { "2 JOUEURS", "2 PLAYERS" },
    { "< > : CHOISIR   A : OK   B : RETOUR", "< > : SELECT   A : OK   B : BACK" },
    { "ASSOCIEZ LES MANETTES", "ASSIGN THE CONTROLLERS" },
    { "JOUEUR 1", "PLAYER 1" },
    { "JOUEUR 2", "PLAYER 2" },
    { "MANETTE ", "CONTROLLER " },
    { "PRET !", "READY!" },
    { "APPUYEZ SUR", "PRESS" },
    { "A SUR VOTRE MANETTE", "A ON YOUR CONTROLLER" },
    { "EN ATTENTE...", "WAITING..." },
    { "PLUS TARD", "LATER" },
    { "B : RETOUR", "B : BACK" },
    { "JOUEUR 2 : CHOISISSEZ VOTRE PERSONNAGE", "PLAYER 2: CHOOSE YOUR CHARACTER" },
    { "JOUEUR 1 : CHOISISSEZ VOTRE PERSONNAGE", "PLAYER 1: CHOOSE YOUR CHARACTER" },
    { "CHOISISSEZ VOTRE PERSONNAGE", "CHOOSE YOUR CHARACTER" },
    { "< > : CHANGER   A : OK   B : RETOUR", "< > : CHANGE   A : OK   B : BACK" },
    { "FELICITATIONS !", "CONGRATULATIONS!" },
    { "VOUS AVEZ TERMINE TOUS LES NIVEAUX.", "YOU FINISHED ALL THE LEVELS." },
    { "MERCI D'AVOIR JOUE !", "THANKS FOR PLAYING!" },
    { "NIVEAUX ", "LEVELS " },
    { "   GEMMES ", "   GEMS " },
    { "TEMPS TOTAL ", "TOTAL TIME " },
    { "A: RETOUR AU TITRE", "A: BACK TO TITLE" },
    { "A PROPOS", "ABOUT" },
    { "CE JEU A ETE CREE AVEC", "THIS GAME WAS MADE WITH" },
    { "EDITEUR 3D POUR 3DS, WII ET WII U", "3D EDITOR FOR 3DS, WII AND WII U" },
    { "CREE PAR GMO657", "MADE BY GMO657" },
    { "CODE ECRIT AVEC CLAUDE (ANTHROPIC)", "CODE WRITTEN WITH CLAUDE (ANTHROPIC)" },
    { "MOTEUR C - DEVKITPRO - CITRO3D", "C ENGINE - DEVKITPRO - CITRO3D" },
    { "LICENCE MIT - B: RETOUR", "MIT LICENSE - B: BACK" },
    { "CHOISIR UN NIVEAU", "SELECT A LEVEL" },
    { "MONDE ", "WORLD " },
    { "MONDE", "WORLD" },
    { "NIVEAU ", "LEVEL " },
    { "BONUS : ", "BONUS: " },
    { " GEMMES (VOUS : ", " GEMS (YOU: " },
    { "TERMINEZ D'ABORD LE NIVEAU ", "LOCKED: FINISH LEVEL " },
    { "TERMINES ", "COMPLETED " },
    { "A: JOUER  B: RETOUR", "A: PLAY  B: BACK" },
    { "A: CONTINUER", "A: CONTINUE" },
    { "FANTOME", "GHOST" },
    { "NIVEAU TERMINE", "LEVEL COMPLETE" },
    { "COOP", "CO-OP" }, { "COURSE", "RACE" }, { "JOUEUR ", "PLAYER " }, { " GAGNE !", " WINS!" },
    { "TEMPS ", "TIME " },
    { "START: CONTINUER", "START: CONTINUE" },
    { "NOUVEAU RECORD!", "NEW RECORD!" },
    { "RECORD ", "BEST " },
    { "TOUTES LES PIECES!", "ALL COINS!" },
    { "PLUS DE VIES", "NO LIVES LEFT" },
    { "START: RECOMMENCER", "START: RETRY" },
    { "QUALITE: BASSE", "QUALITY: LOW" },
    { "QUALITE: MOYENNE", "QUALITY: MEDIUM" },
    { "QUALITE: HAUTE", "QUALITY: HIGH" },
    { "REPRENDRE", "RESUME" },
    { "RECOMMENCER", "RESTART" },
    { "CHRONO: OUI", "TIMER: ON" },
    { "CHRONO: NON", "TIMER: OFF" },
    { "JOUER", "PLAY" },
    { "RETOUR", "BACK" },
    { "CONTINUER", "CONTINUE" },
    { "BRAVO !", "WELL DONE!" },
    { "PREPAREZ-VOUS !", "GET READY!" },
    { "JOUEURS", "PLAYERS" },
    { "JOUEUR", "PLAYER" },
    { "JOUEUR 1 : APPUYEZ SUR A", "PLAYER 1: PRESS A" },
    { "JOUEUR 2 : APPUYEZ SUR A", "PLAYER 2: PRESS A" },
    { "SUR VOTRE MANETTE", "ON YOUR CONTROLLER" },
    { "JOUEUR 1 : PRET !", "PLAYER 1: READY!" },
    { "PERSONNAGE", "CHARACTER" },
    { "JEU", "GAME" },
    { "TOUCHEZ UN BOUTON", "TOUCH A BUTTON" },
    { "AVEC CLAUDE (ANTHROPIC)", "WITH CLAUDE (ANTHROPIC)" },
    { "MOTEUR C - DEVKITPRO", "C ENGINE - DEVKITPRO" },
    { "LICENCE MIT", "MIT LICENSE" },
    { "PIECES ", "COINS " },
    { "BLEU", "BLUE" },
    { "ROUGE", "RED" },
    { "VERT", "GREEN" },
    { "JAUNE", "YELLOW" },
    { "VIOLET", "PURPLE" },
    { "ROSE", "PINK" },
};
static const char *tr(const char *s) {
    if (!s) return s;
    { const GameTheme *t = game_theme();                          /* textes personnalisés : prioritaires, quelle que soit la langue */
      for (int i = 0; t && i < t->ntext; i++) { const char *a = s, *b = t->tkey[i]; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return t->tval[i]; } }
    if (app_lang() != 1) return s;
    for (unsigned i = 0; i < sizeof TR_TAB / sizeof TR_TAB[0]; i++) {
        const char *a = s, *b = TR_TAB[i].fr;
        while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) return TR_TAB[i].en;
    }
    return s;
}

static void cat(char *dst, int cap, const char *src) {
    src = tr(src);
    int k = 0; while (dst[k]) k++;
    while (*src && k < cap - 1) dst[k++] = *src++;
    dst[k] = 0;
}


/* ---------- police 5x7 ---------- */
static const char FONT_CHARS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:-!?/+',()><*";
static const unsigned char FONT[][7] = {
    /* A */ { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 },
    /* B */ { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E },
    /* C */ { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E },
    /* D */ { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E },
    /* E */ { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F },
    /* F */ { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 },
    /* G */ { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F },
    /* H */ { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 },
    /* I */ { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E },
    /* J */ { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C },
    /* K */ { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 },
    /* L */ { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F },
    /* M */ { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 },
    /* N */ { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 },
    /* O */ { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
    /* P */ { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 },
    /* Q */ { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D },
    /* R */ { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 },
    /* S */ { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E },
    /* T */ { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 },
    /* U */ { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
    /* V */ { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 },
    /* W */ { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A },
    /* X */ { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 },
    /* Y */ { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 },
    /* Z */ { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F },
    /* 0 */ { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E },
    /* 1 */ { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },
    /* 2 */ { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F },
    /* 3 */ { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E },
    /* 4 */ { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 },
    /* 5 */ { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E },
    /* 6 */ { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E },
    /* 7 */ { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },
    /* 8 */ { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E },
    /* 9 */ { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C },
    /* . */ { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C },
    /* : */ { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 },
    /* - */ { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 },
    /* ! */ { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 },
    /* ? */ { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 },
    /* / */ { 0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10 },
    /* + */ { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 },
    /* apostrophe */ { 0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 },
    /* , */ { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 },
    /* ( */ { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 },
    /* ) */ { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 },
    /* > */ { 0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10 },
    /* < */ { 0x01, 0x02, 0x04, 0x08, 0x04, 0x02, 0x01 },
    /* * */ { 0x00, 0x15, 0x0E, 0x1F, 0x0E, 0x15, 0x00 },
};

static int glyph_of(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    for (int i = 0; FONT_CHARS[i]; i++) if (FONT_CHARS[i] == c) return i;
    return -1;
}
int text_width(const char *s, int scale) { s = tr(s); int n = 0; while (*s++) n++; return n ? n * 6 * scale - scale : 0; }

static void (*s_rect)(int, int, int, int, uint32_t);      /* destination des rectangles : NULL = écran principal (gfx_rect) */
static void rect_(int x, int y, int w, int h, uint32_t c) { if (s_rect) s_rect(x, y, w, h, c); else themed_rect(x, y, w, h, c); }

void text_draw(int x, int y, int scale, const char *s, uint32_t color) {
    s = tr(s);
    for (; *s; s++, x += 6 * scale) {
        int g = glyph_of(*s);
        if (g < 0) continue;
        for (int r = 0; r < 7; r++) {
            int bits = FONT[g][r], c = 0;
            while (c < 5) {
                if (!((bits >> (4 - c)) & 1)) { c++; continue; }
                int c0 = c;
                while (c < 5 && ((bits >> (4 - c)) & 1)) c++;
                rect_(x + c0 * scale, y + r * scale, (c - c0) * scale, scale, color);
            }
        }
    }
}

static void text_center(int y, int scale, const char *s, uint32_t color, uint32_t shadow) {
    int x = (GFX_W - text_width(s, scale)) / 2;
    if (shadow != 0xFFFFFFFF) text_draw(x + scale, y + scale, scale, s, shadow);
    text_draw(x, y, scale, s, color);
}

/* ---------- état ---------- */
#define COLS 4
#define TW 84
#define TH 54
#define GAP 10
#define TX0 ((GFX_W - (COLS * TW + (COLS - 1) * GAP)) / 2)
#define TY0 46
#define ROWS 3

static uint32_t t_sky[PS_MAX_LEVELS];
static char t_name[PS_MAX_LEVELS][30];
static char s_srcName[PS_MAX_SOURCES][16];                    /* noms des manettes (facultatifs) */
void app_set_source_name(int i, const char *n) { if (i < 0 || i >= PS_MAX_SOURCES) return; int k = 0; while (n && n[k] && k < 15) { s_srcName[i][k] = n[k]; k++; } s_srcName[i][k] = 0; }
static float s_ax2;                                           /* front du stick de la manette d'un joueur (écran 6) */
static int s_uih; static bool s_uiok;                         /* boutons tactiles de l'image : flèche / OK */
static const Input *s_src; static int s_nsrc;                /* manettes de cette image (app_update_multi) */
static bool s_multi;                                       /* la plateforme a deux manettes */
void app_set_multi(bool on) { s_multi = on; }
static int t_bonus[PS_MAX_LEVELS];                         /* gemmes nécessaires (0 = niveau normal) */
static char t_intro[PS_MAX_LEVELS][200], t_outro[PS_MAX_LEVELS][200];
static int last_px = -2, last_py = -2;

static void level_cache(int n) {
    for (int i = 0; i < n; i++) {
        const SceneData *s = level_open(i);
        t_sky[i] = s ? s->sky : 0x7EC8F0;
        const char *nm = s && s->name ? s->name : "";
        int k = 0;
        while (nm[k] && k < 29) { t_name[i][k] = nm[k]; k++; }
        t_name[i][k] = 0;
        t_bonus[i] = s ? s->bonusGems : 0;
        const char *tx[2] = { s ? s->intro : 0, s ? s->outro : 0 };
        for (int w = 0; w < 2; w++) {
            char *d = w ? t_outro[i] : t_intro[i]; int j = 0;
            while (tx[w] && tx[w][j] && j < 199) { d[j] = tx[w][j]; j++; }
            d[j] = 0;
        }
    }
}

/* ---------- Fantôme du meilleur temps ----------
 * La course est échantillonnée 20 fois par seconde (position 1/64 m en 16 bits, cap en 8 bits) ; la meilleure est
 * rejouée en fantôme pâle. Sur console / PC elle est enregistrée dans un fichier par niveau (hps_<titre>_gN.gho). */
#define GH_HZ 20.0f
#define GH_MAX 3000                                              /* 150 s de course : au-delà, pas de fantôme */
typedef struct { short x, y, z; signed char yaw; unsigned char pad; } GhostS;
static GhostS s_rec[GH_MAX], s_best[GH_MAX];
static int s_nrec, s_nbest, s_bestLevel = -1; static bool s_recOver; static float s_recAcc;
int app_ghost_samples(int which) { return which ? s_nbest : s_nrec; }

static short gq(float v) { v *= 64.0f; if (v > 32000.0f) v = 32000.0f; if (v < -32000.0f) v = -32000.0f; return (short)(v < 0 ? v - 0.5f : v + 0.5f); }
static void ghost_reset(void) { s_nrec = 0; s_recOver = false; s_recAcc = 0.0f; }
static void ghost_record(const Game *g, float dt) {
    s_recAcc += dt;
    while (s_recAcc >= 1.0f / GH_HZ) {
        s_recAcc -= 1.0f / GH_HZ;
        if (s_nrec >= GH_MAX) { s_recOver = true; return; }
        GhostS *q = &s_rec[s_nrec++];
        q->x = gq(g->p.pos.x); q->y = gq(g->p.pos.y); q->z = gq(g->p.pos.z); q->yaw = (signed char)(g->p.yaw / 3.14159265f * 127.0f); q->pad = 0;
    }
}
/* Position du fantôme à t secondes (interpolée) ; false une seconde après la fin de sa course */
static bool ghost_at(float t, Vec3 *pos, float *yaw) {
    if (s_nbest < 2 || t < 0.0f) return false;
    float f = t * GH_HZ; int i = (int)f; float k = f - (float)i;
    if (i >= s_nbest - 1) { if (t > (float)s_nbest / GH_HZ + 1.0f) return false; i = s_nbest - 2; k = 1.0f; }
    const GhostS *p = &s_best[i], *q = &s_best[i + 1];
    *pos = v3(((float)p->x + (float)(q->x - p->x) * k) / 64.0f, ((float)p->y + (float)(q->y - p->y) * k) / 64.0f, ((float)p->z + (float)(q->z - p->z) * k) / 64.0f);
    *yaw = (float)q->yaw / 127.0f * 3.14159265f;
    return true;
}
#ifdef PS_SAVE_DIR
static void ghost_path(char *out, int cap, int lvl) {
    char base[160]; save_path(base, sizeof base);
    int k = 0; while (base[k + 4] && k < cap - 16) { out[k] = base[k]; k++; }             /* sans « .sav » */
    out[k++] = '_'; out[k++] = 'g'; if (lvl >= 10) out[k++] = (char)('0' + lvl / 10); out[k++] = (char)('0' + lvl % 10);
    const char *e = ".gho"; while (*e) out[k++] = *e++;
    out[k] = 0;
}
static void ghost_store(int lvl) {
    char path[200]; ghost_path(path, sizeof path, lvl);
    FILE *f = fopen(path, "wb"); if (!f) return;
    int n = s_nbest; fwrite("GHS1", 1, 4, f); fwrite(&n, sizeof n, 1, f); fwrite(s_best, sizeof(GhostS), (size_t)n, f); fclose(f);
}
static void ghost_load(int lvl) {
    s_nbest = 0; s_bestLevel = lvl;
    char path[200]; ghost_path(path, sizeof path, lvl);
    FILE *f = fopen(path, "rb"); if (!f) return;
    char mg[4]; int n = 0;
    if (fread(mg, 1, 4, f) == 4 && mg[0] == 'G' && mg[1] == 'H' && mg[2] == 'S' && mg[3] == '1' && fread(&n, sizeof n, 1, f) == 1 && n > 1 && n <= GH_MAX)
        s_nbest = (int)fread(s_best, sizeof(GhostS), (size_t)n, f);
    fclose(f);
}
#else
static void ghost_store(int lvl) { (void)lvl; }
static void ghost_load(int lvl) { if (s_bestLevel != lvl) s_nbest = 0; s_bestLevel = lvl; }       /* web : fantôme gardé tant que la page reste ouverte */
#endif
static void ghost_commit(int lvl) {                              /* nouveau record : la course enregistrée devient le fantôme */
    if (s_recOver || s_nrec < 2) return;
    memcpy(s_best, s_rec, sizeof(GhostS) * (size_t)s_nrec);
    s_nbest = s_nrec; s_bestLevel = lvl; ghost_store(lvl);
}

static void start_level(App *a, int i) {
    const SceneData *s = level_open(i);
    if (!s) return;
    a->sc = s; a->cur = i;
    gfx_level(s);
    game_set_players(s_multi && a->players == 2 && !a->direct ? 2 : 1);
    game_set_race(a->race);
    game_init(&a->game, s);
    a->screen = 2; a->paused = false; a->winSaved = false; a->newRecord = false;
    audio_music_slot(CLIP_LEVEL0 + i);
    ghost_reset(); ghost_load(i);
}

static void open_level(App *a, int i) {               /* texte d'introduction éventuel avant le niveau */
    if (!a->direct && t_intro[i][0]) { a->screen = 5; a->storyLv = i; a->storyOut = false; return; }
    start_level(a, i);
}
static void go_menu(App *a) { a->screen = 1; audio_music_slot(CLIP_TITLE); }

/* Niveaux dans l'ordre : le niveau i s'ouvre quand le précédent est terminé */
static int gems_owned(const App *a) { int n = 0; for (int i = 0; i < a->nlev; i++) n += a->full[i] ? 1 : 0; return n; }
static bool unlocked(const App *a, int i) {
    const GameMeta *m = game_meta();
    if (a->direct) return true;
    if (t_bonus[i] > 0) return gems_owned(a) >= t_bonus[i];      /* niveau bonus : à débloquer avec des gemmes */
    if (!m || !m->ordered) return true;
    for (int j = i - 1; j >= 0; j--) if (t_bonus[j] <= 0) return a->done[j];       /* précédent niveau normal */
    return true;
}
static bool all_done(const App *a) { int n = 0; for (int i = 0; i < a->nlev; i++) if (t_bonus[i] <= 0) { if (!a->done[i]) return false; n++; } return n > 0; }
/* monde d'un niveau (les niveaux sont répartis dans l'ordre selon game.json) : -1 si aucun */
static int world_of(int lv) {
    const GameMeta *m = game_meta();
    if (!m || m->nworlds <= 0) return -1;
    int acc = 0;
    for (int w = 0; w < m->nworlds; w++) { acc += m->wcount[w]; if (lv < acc) return w; }
    return m->nworlds - 1;
}
static int n_skins(void) { return game_skin_count() + game_char_count(); }
static const char *skin_name(int s) { return s < game_skin_count() ? game_skin_name(s) : game_char_name(s - game_skin_count()); }
static void apply_skin(const App *a) {                  /* héros en blocs (couleurs) ou personnage importé (squelette automatique) */
    if (a->skin < game_skin_count()) { game_set_skin(a->skin); game_set_character(0); }
    else game_set_character(game_char_mesh(a->skin - game_skin_count()));
    int n = n_skins(), s2 = a->skin2 % n;                       /* joueur 2 : son propre personnage */
    if (s2 < game_skin_count()) { game_set_skin2(s2); game_set_character2(0); }
    else game_set_character2(game_char_mesh(s2 - game_skin_count()));
}
static void skin_step2(App *a, int d) {                  /* personnage du joueur 2 (différent de celui du joueur 1 s'il y a le choix) */
    int n = n_skins();
    a->skin2 = ((a->skin2 + d) % n + n) % n;
    if (n > 1 && a->skin2 == a->skin) a->skin2 = ((a->skin2 + d) % n + n) % n;
    apply_skin(a);
}
static void skin_step(App *a, int d) {
    int n = n_skins();
    a->skin = ((a->skin + d) % n + n) % n;
    apply_skin(a);
    save_store(a);
}
/* retour après une victoire : l'écran de fin s'affiche une seule fois, quand le dernier niveau est terminé */
static void after_win_menu(App *a) {
    a->sel = a->cur + 1 < a->nlev ? a->cur + 1 : a->cur;
    if (a->endPending) { a->endPending = false; a->screen = 4; audio_music_slot(CLIP_TITLE); }
    else go_menu(a);
}
static void after_win(App *a) {
    if (!a->direct && t_outro[a->cur][0]) { a->screen = 5; a->storyLv = a->cur; a->storyOut = true; return; }
    after_win_menu(a);
}

/* Chrono : réglage du créateur (game.json) sauf si le joueur a choisi dans le menu pause */
static void set_timer(App *a) {
    const GameMeta *m = game_meta();
    a->timerOn = a->timerPref == 1 || (a->timerPref == 0 && (!m || m->timer));
}

void app_init(App *a, int startLevel) {
    memset(a, 0, sizeof *a);
    a->quality = 1;
    audio_init();
    game_audio_setup();
    a->nlev = level_count();
    if (a->nlev > PS_MAX_LEVELS) a->nlev = PS_MAX_LEVELS;
    level_cache(a->nlev);
    if (game_char_count() > 0) a->skin = game_skin_count();          /* par défaut : le premier personnage importé */
    if (startLevel < 0) save_load(a);          /* progression : pas en mode « Ce niveau » de l'éditeur */
    a->skin2 = (a->skin + 1) % n_skins();
    a->pad[0] = a->pad[1] = -1;
    apply_skin(a);
    game_set_quality(a->quality);
    game_set_lives(game_meta() ? game_meta()->lives : 0);
    set_timer(a);
    last_px = last_py = -2;
    if (startLevel >= 0 && startLevel < a->nlev) { a->direct = true; open_level(a, startLevel); }
    else { a->screen = 0; audio_music_slot(CLIP_TITLE); }
}

static int edge(float v, float *prev) {
    int e = 0;
    if (v > 0.6f && *prev <= 0.6f) e = 1; else if (v < -0.6f && *prev >= -0.6f) e = -1;
    *prev = v; return e;
}

static void tile_pos(const App *a, int i, int *x, int *y) {
    int first = a->sel / COLS - (ROWS - 1);
    if (first < 0) first = 0;
    int row = i / COLS - first;
    *x = TX0 + (i % COLS) * (TW + GAP);
    *y = TY0 + row * (TH + 10);
    if (row < 0 || row >= ROWS) *y = -1000;
}

static int tile_at(const App *a, int px, int py) {
    for (int i = 0; i < a->nlev; i++) {
        int x, y; tile_pos(a, i, &x, &y);
        if (px >= x && px < x + TW && py >= y && py < y + TH) return i;
    }
    return -1;
}

void app_update(App *a, const Input *in_, float dt) { s_src = 0; s_nsrc = 0; app_update2(a, in_, 0, dt); }
/* ---------- Configuration d'une partie (Wii / Wii U) : nombre de joueurs, manettes, personnages ---------- */
static const Input *src_of(int i) { return (s_src && i >= 0 && i < s_nsrc) ? &s_src[i] : 0; }
static void setup_update(App *a, const Input *in, int hx, int vy, bool ok, float dt) {
    if (a->setupCool > 0) a->setupCool -= dt;
    bool cool = a->setupCool > 0;
    if (in->back && !cool) {                                    /* B : étape précédente */
        a->setupCool = 0.25f;
        if (a->setupStep == 0) a->screen = 0;
        else if (a->setupStep == 1) { a->setupStep = 0; a->pad[0] = a->pad[1] = -1; }
        else if (a->setupStep == 2) { a->setupStep = a->players == 2 ? 1 : 0; a->pad[0] = a->pad[1] = -1; }
        else a->setupStep = 2;
        return;
    }
    switch (a->setupStep) {
    case 0:                                                     /* combien de joueurs ? */
        if (hx || vy) {                                        /* 1 joueur -> 2 joueurs coop -> 2 joueurs course */
            int m = a->players != 2 ? 0 : a->race ? 2 : 1;
            m = (m + (hx < 0 || vy < 0 ? 2 : 1)) % 3;
            a->players = m ? 2 : 1; a->race = m == 2;
        }
        if (ok && !cool) { a->setupStep = a->players == 2 ? 1 : 2; a->setupCool = 0.4f; a->pad[0] = a->pad[1] = -1; }
        break;
    case 1:                                                     /* chaque joueur appuie sur A avec SA manette */
        if (!cool) for (int i = 0; i < s_nsrc; i++) {
            if (!s_src[i].jumpPressed || i == a->pad[0]) continue;
            if (a->pad[0] < 0) { a->pad[0] = i; a->setupCool = 0.35f; }
            else { a->pad[1] = i; a->setupCool = 0.4f; a->setupStep = 2; }
            break;
        }
        break;
    default: {                                                  /* choix du personnage du joueur concerné (2 : J1, 3 : J2) */
        const Input *pi = a->players == 2 ? src_of(a->pad[a->setupStep == 3 ? 1 : 0]) : 0;
        int h = hx; bool go = ok;
        if (pi) {                                               /* 2 joueurs : seule la manette du joueur compte */
            float hh = pi->lx + pi->rx; if (hh > 1) hh = 1; if (hh < -1) hh = -1;
            h = s_uih ? s_uih : edge(hh, &s_ax2);
            go = pi->jumpPressed || pi->start || s_uiok;                 /* le GamePad tactile reste utilisable */
        }
        if (h) { if (a->setupStep == 3) skin_step2(a, h); else skin_step(a, h); }
        if (go && !cool) {
            a->setupCool = 0.3f;
            if (a->setupStep == 2 && a->players == 2) { if (a->skin2 == a->skin) skin_step2(a, 1); a->setupStep = 3; }
            else { a->screen = 1; a->sel = 0; }
        }
    } }
}

void app_update2(App *a, const Input *in_, const Input *in2, float dt) {
    int uih = 0; s_uih = 0; s_uiok = false;
    Input lin = *in_;                                       /* copie : un bouton tactile devient l'action clavier équivalente */
    const Input *in = &lin;
    if (lin.ui) {
        int u = lin.ui; lin.ui = 0;
        if (u == UI_PLAY) s_uiok = true;
        if (u == UI_PLAY || u == UI_PAUSE || u == UI_NEXT) lin.start = true;
        else if (u == UI_CREDITS) lin.reset = true;
        else if (u == UI_BACK) lin.back = true;
        else if ((u == UI_SKINPREV || u == UI_SKINNEXT) && a->screen == 0) skin_step(a, u == UI_SKINNEXT ? 1 : -1);
        else if ((u == UI_SKINPREV || u == UI_SKINNEXT) && a->screen == 6) uih = s_uih = u == UI_SKINNEXT ? 1 : -1;
        else if (u == UI_PGPREV && a->screen == 1) { a->sel -= 16; if (a->sel < 0) a->sel = 0; }
        else if (u == UI_PGNEXT && a->screen == 1) { a->sel += 16; if (a->sel >= a->nlev) a->sel = a->nlev - 1; }
        else if (u >= UI_LEVEL0 && a->screen == 1) { a->sel = u - UI_LEVEL0; lin.jumpPressed = true; }
        else if (u >= UI_RESUME && u <= UI_MENU && a->paused) { a->pauseSel = u == UI_RESUME ? 0 : u == UI_RESTART ? 1 : u == UI_TIMER ? 2 : u == UI_QUALITY ? 3 : 4; lin.jumpPressed = true; }
    }
    a->t += dt;
    if (a->screen != 2) game_set_ghost(0, 0, false);
    float h = in->lx + in->rx; if (h > 1) h = 1; if (h < -1) h = -1;
    int hx = edge(h, &a->ax), vy = edge(in->ly, &a->ay);
    if (uih) hx = uih;
    bool ok = in->jumpPressed || in->start;

    if (a->screen == 3 || a->screen == 4) {                 /* crédits, fin : n'importe quelle validation revient au titre */
        if (ok || in->back || in->click || in->reset) a->screen = 0;
    } else if (a->screen == 5) {                            /* histoire : texte avant / après le niveau */
        if (ok || in->back || in->click) { if (a->storyOut) after_win_menu(a); else start_level(a, a->storyLv); }
    } else if (a->screen == 6) {
        setup_update(a, in, hx, vy, ok, dt);
    } else if (a->screen == 0) {
        if (in->reset || (in->click && in->py >= 205)) a->screen = 3;
        else if (hx && !s_multi) skin_step(a, hx);           /* gauche / droite : choix du personnage (sans manettes multiples) */
        else if (ok || in->click) {
            if (s_multi) { a->screen = 6; a->setupStep = 0; a->setupCool = 0.4f; a->pad[0] = a->pad[1] = -1; }      /* joueurs, manettes, personnages */
            else { a->screen = 1; a->sel = 0; }
        }
        else if (in->back) a->quit = true;
    } else if (a->screen == 1) {
        if (hx) a->sel += hx;
        if (vy) a->sel -= vy * COLS;
        if (a->sel < 0) a->sel = 0;
        if (a->sel >= a->nlev) a->sel = a->nlev - 1;
        if (in->px >= 0 && (in->px != last_px || in->py != last_py)) {
            int t = tile_at(a, in->px, in->py);
            if (t >= 0) a->sel = t;
            last_px = in->px; last_py = in->py;
        }
        if (in->click && in->px >= 0) { int t = tile_at(a, in->px, in->py); if (t >= 0) { a->sel = t; if (unlocked(a, t)) open_level(a, t); } }
        else if (ok) { if (unlocked(a, a->sel)) open_level(a, a->sel); }
        else if (in->back) { a->screen = 0; }
    } else {                                                /* jeu */
        Game *g = &a->game;
        int items = a->direct ? 4 : 5;
        if (a->paused) {                                    /* menu pause : le jeu est figé */
            if (vy) a->pauseSel -= vy;
            if (a->pauseSel < 0) a->pauseSel = 0;
            if (a->pauseSel >= items) a->pauseSel = items - 1;
            int pick = -1;
            if (in->start || in->back) pick = 0;
            else if (in->jumpPressed) pick = a->pauseSel;
            else if (in->click && in->px >= 100 && in->px < 300)
                for (int i = 0; i < items; i++) if (in->py >= 84 + i * 24 && in->py < 104 + i * 24) { a->pauseSel = i; pick = i; }
            if (pick == 0) a->paused = false;
            else if (pick == 1) { game_init(g, a->sc); a->paused = false; a->winSaved = false; a->newRecord = false; ghost_reset(); }
            else if (pick == 2) { a->timerPref = a->timerOn ? 2 : 1; set_timer(a); if (!a->direct) save_store(a); }     /* bascule du chrono (la pause reste ouverte) */
            else if (pick == 3) { a->quality = (a->quality + 1) % 3; game_set_quality(a->quality); if (!a->direct) save_store(a); }   /* qualité : la pause reste ouverte */
            else if (pick == 4) { a->paused = false; go_menu(a); }
            return;
        }
        if (in->start && g->state == 0 && !a->direct) { a->paused = true; a->pauseSel = 0; return; }
        if (in->start && g->state == 0 && a->direct) { a->paused = true; a->pauseSel = 0; return; }
        if (g->state == 2) {                                /* plus de vies : recommencer le niveau ou retourner au menu */
            if (in->start || in->jumpPressed) { game_init(g, a->sc); a->winSaved = false; a->newRecord = false; ghost_reset(); return; }
            if (in->back && !a->direct) { go_menu(a); return; }
        }
        game_update2(g, in, in2, dt);
        if (a->timerOn && !a->direct && !g->two) {                      /* fantôme : enregistre la course, rejoue la meilleure */
            if (g->state == 0) ghost_record(g, dt);
            Vec3 gp; float gy;
            if (g->state == 0 && ghost_at(g->time, &gp, &gy)) game_set_ghost(&gp, gy, true); else game_set_ghost(0, 0, false);
        } else game_set_ghost(0, 0, false);
        if (g->state == 1 && !a->winSaved) {                /* victoire : temps, record, progression */
            a->winSaved = true; a->newRecord = false;
            if (!a->direct) {
                if (a->timerOn && !g->two && (a->best[a->cur] <= 0.0f || g->time < a->best[a->cur])) { a->best[a->cur] = g->time; a->newRecord = true; ghost_commit(a->cur); }
                bool had = all_done(a);
                a->done[a->cur] = true;
                if (!had && all_done(a)) a->endPending = true;
                if (g->sc->ncoins > 0 && g->coins >= g->sc->ncoins) a->full[a->cur] = true;      /* toutes les pièces */
                save_store(a);
            }
        }
        if (a->direct) {
            if (g->finished) game_init(g, a->sc), a->winSaved = false;
        } else if (g->state == 1 && (in->start || in->back)) {
            after_win(a);
        } else if (g->finished) {
            after_win(a);
        }
    }
}

/* ---------- rendu 2D ---------- */
static uint32_t mix(uint32_t a, uint32_t b, int k /*0..256*/) {
    int r = (int)(((a >> 16) & 255) * (256 - k) + ((b >> 16) & 255) * k) >> 8;
    int g = (int)(((a >> 8) & 255) * (256 - k) + ((b >> 8) & 255) * k) >> 8;
    int bl = (int)((a & 255) * (256 - k) + (b & 255) * k) >> 8;
    return (uint32_t)((r << 16) | (g << 8) | bl);
}

static void background(const App *a, uint32_t sky) {
    uint32_t top = mix(sky, 0x1030A0, 150);
    { const GameTheme *t = game_theme(); if (t && t->bgTop && t->bgBottom) { top = t->bgTop & 0xFFFFFF; sky = t->bgBottom & 0xFFFFFF; } }      /* fond personnalisé */
    for (int y = 0; y < 200; y += 8) gfx_rect(0, y, GFX_W, 8, mix(top, sky, y * 256 / 200));
    for (int i = 0; i < 4; i++) {                                    /* nuages qui défilent */
        float x = a->t * (6.0f + i * 3.0f) + i * 110.0f;
        int cx = (int)x % (GFX_W + 80) - 60;
        int cy = 20 + i * 38;
        gfx_rect(cx, cy, 44, 10, 0xF4F8FF); gfx_rect(cx + 8, cy - 6, 26, 8, 0xF4F8FF);
    }
    gfx_rect(0, 200, GFX_W, 40, 0x3FA34D);
    gfx_rect(0, 200, GFX_W, 5, 0x6BD66F);
    for (int x = 0; x < GFX_W; x += 40) gfx_rect(x + ((int)(a->t * 20) % 40), 214, 20, 4, 0x2F8A3D);
}

typedef void (*RectFn)(int, int, int, int, uint32_t);
/* Héros (12x24 px x échelle) aux couleurs d'un personnage ; ph = phase de l'animation */
static void draw_hero(RectFn r, int x, int y, int s, int skin, float ph) {
    uint32_t legs, body, head, nose; game_skin_colors(skin, &legs, &body, &head, &nose);
    int sw = (int)(sinf(ph * 6.0f) * 2.0f), hop = (int)(fabsf(sinf(ph * 3.0f)) * 3.0f);
    y -= hop * s;
    r(x + (1 + sw) * s, y + 18 * s, 4 * s, 6 * s, legs); r(x + (7 - sw) * s, y + 18 * s, 4 * s, 6 * s, legs);
    r(x - 2 * s, y + 11 * s, 2 * s, 7 * s, body); r(x + 12 * s, y + 11 * s, 2 * s, 7 * s, body);
    r(x, y + 10 * s, 12 * s, 9 * s, body);
    r(x + s, y, 10 * s, 10 * s, head);
    r(x + 7 * s, y + 3 * s, 2 * s, 2 * s, 0x202020);
    r(x + 9 * s, y + 5 * s, 3 * s, 3 * s, nose);
}

/* Aperçu d'un personnage importé : triangles posés par le squelette, vus de 3/4 qui oscille, remplis ligne par ligne (peintre, tri par seaux) */
static void draw_char_preview(RectFn r, int cx, int footY, int hpx, int ci, float t) {
    static MeshTri pv[PS_MAX_TRIS]; static float sx[PS_MAX_TRIS * 3], sy[PS_MAX_TRIS * 3], sz[PS_MAX_TRIS]; static unsigned short ord[PS_MAX_TRIS];
    const Mesh *m = game_char_mesh(ci);
    if (!m || m->ntris <= 0) return;
    int n = game_pose(m, t * 6.0f, 0.8f, false, pv);
    float top = 0.01f; for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) if (pv[i].v[k * 3 + 1] > top) top = pv[i].v[k * 3 + 1];
    float yaw = sinf(t * 0.9f) * 0.8f + 0.5f, cyw = cosf(yaw), syw = sinf(yaw), s = (float)hpx / top;
    float zmin = 1e9f, zmax = -1e9f;
    for (int i = 0; i < n; i++) {
        float zc = 0;
        for (int k = 0; k < 3; k++) {
            float x = pv[i].v[k * 3], y = pv[i].v[k * 3 + 1], z = pv[i].v[k * 3 + 2];
            float xr = x * cyw - z * syw, zr = x * syw + z * cyw;           /* caméra côté -Z : x écran = -xr, plus proche = plus petit zr */
            sx[i * 3 + k] = (float)cx - xr * s; sy[i * 3 + k] = (float)footY - y * s; zc += zr;
        }
        sz[i] = zc / 3.0f;
        if (sz[i] < zmin) zmin = sz[i];
        if (sz[i] > zmax) zmax = sz[i];
    }
    enum { NB = 24 }; int cnt[NB + 1]; memset(cnt, 0, sizeof cnt);
    float kb = (NB - 1) / (zmax - zmin + 1e-6f);
    for (int i = 0; i < n; i++) cnt[NB - 1 - (int)((sz[i] - zmin) * kb) + 1]++;       /* lointain (grand z) d'abord */
    for (int b = 0; b < NB; b++) cnt[b + 1] += cnt[b];
    for (int i = 0; i < n; i++) ord[cnt[NB - 1 - (int)((sz[i] - zmin) * kb)]++] = (unsigned short)i;
    for (int q = 0; q < n; q++) {
        int i = ord[q]; const float *X = &sx[i * 3], *Y = &sy[i * 3];
        float ymn = Y[0], ymx = Y[0];
        for (int k = 1; k < 3; k++) {
            if (Y[k] < ymn) ymn = Y[k];
            if (Y[k] > ymx) ymx = Y[k];
        }
        for (int y = (int)ymn; y <= (int)ymx; y++) {
            float fy = (float)y + 0.5f, xa = 1e9f, xb = -1e9f;
            for (int k = 0; k < 3; k++) {
                int k2 = (k + 1) % 3; float y1 = Y[k], y2 = Y[k2];
                if ((fy < y1 && fy < y2) || (fy > y1 && fy > y2) || y1 == y2) continue;
                float x = X[k] + (X[k2] - X[k]) * (fy - y1) / (y2 - y1);
                if (x < xa) xa = x;
                if (x > xb) xb = x;
            }
            if (xb < xa) { if (ymx - ymn < 1.0f) { xa = X[0]; xb = X[0] + 1; } else continue; }
            r((int)xa, y, (int)xb - (int)xa + 1, 1, pv[i].color);
        }
    }
}

/* Personnage du menu : héros en blocs (12x24 px x s) ou personnage importé de même hauteur (x, y = coin haut gauche) */
static void draw_skin(RectFn r, int x, int y, int s, int skin, float ph) {
    if (skin < game_skin_count()) draw_hero(r, x, y, s, skin, ph);
    else draw_char_preview(r, x + 6 * s, y + 24 * s, 24 * s, skin - game_skin_count(), ph / 6.0f);
}

static void draw_logo(const GameMeta *m, int cy) {
    int s = 300 / m->logoW; int s2 = 110 / m->logoH; if (s2 < s) s = s2;
    if (s < 1) s = 1;
    if (s > 4) s = 4;
    int ox = (GFX_W - m->logoW * s) / 2, oy = cy - (m->logoH * s) / 2;
    for (int i = 0; i < m->nlogo; i++)
        gfx_rect(ox + m->logo[i].x * s, oy + m->logo[i].y * s, m->logo[i].w * s, s, m->logo[i].color);
}

static void panel(int x, int y, int w, int h);
static void draw_title_screen(const App *a) {
    const GameMeta *m = game_meta();
    if (m && m->nlogo > 0 && m->logoW > 0 && m->logoH > 0) draw_logo(m, 84);
    else if (m && m->title) {
        int sc = 5; while (sc > 1 && text_width(m->title, sc) > 372) sc--;
        text_center(60 - sc * 3, sc, m->title, 0xFFE24A, 0x402000);
    }
    if (m && m->subtitle && m->subtitle[0]) text_center(142, 1, m->subtitle, 0xFFFFFF, 0x203060);
    if (((int)(a->t * 2.0f)) % 2 == 0) text_center(155, 2, "APPUYEZ SUR START", 0xFFFFFF, 0x203060);
    if (!s_multi) {                                                    /* sélecteur de personnage : < apercu NOM > (avec plusieurs manettes : écran de configuration) */
        const int x = 100, y = 176, w = 200, h = 34; int bl = ((int)(a->t * 3.0f)) & 1;
        panel(x, y, w, h);
        text_draw(x + 12 - bl * 2, y + 10, 2, "<", 0xFFE24A);
        text_draw(x + w - 24 + bl * 2, y + 10, 2, ">", 0xFFE24A);
        draw_skin(ps_rect_raw, x + 44, y + 5, 1, a->skin, a->t);
        { const char *nm = skin_name(a->skin); int ns = text_width(nm, 2) <= 96 ? 2 : 1; text_draw(x + 70, y + (ns == 2 ? 10 : 13), ns, nm, 0xFFFFFF); }
    }
    { char hint[32]; hint[0] = 0; cat(hint, sizeof hint, PS_RESET_NAME); cat(hint, sizeof hint, ": CREDITS");
      text_center(216, 1, hint, 0xFFFFFF, 0x203060);
      text_center(228, 1, "HOMEBREW PLATFORMER STUDIO", 0xDDEEFF, 0xFFFFFFFF); }
}

/* ---------- Configuration (écran 6) : joueurs, manettes, personnages ---------- */
static void num_str(char *o, int v);
static void draw_setup(const App *a) {
    int st = a->setupStep, bl = ((int)(a->t * 3.0f)) & 1;
    text_center(10, 2, "NOUVELLE PARTIE", 0xFFE24A, 0x402000);
    char ln[48];
    if (st == 0) {
        text_center(40, 1, "COMBIEN DE JOUEURS ?", 0xFFFFFF, 0x203060);
        for (int k = 0; k < 3; k++) {
            const int x = 14 + k * 129, y = 62, w = 118, h = 104; bool sel = (a->players == 2 ? (a->race ? 2 : 1) : 0) == k;
            panel(x, y, w, h);
            if (sel) { gfx_rect(x + 3, y + 3, w - 6, h - 6, 0x25417A); gfx_rect(x - 3, y - 3, w + 6, 3, 0xFFFFFF); gfx_rect(x - 3, y + h, w + 6, 3, 0xFFFFFF); gfx_rect(x - 3, y - 3, 3, h + 6, 0xFFFFFF); gfx_rect(x + w, y - 3, 3, h + 6, 0xFFFFFF); }
            if (k == 0) draw_skin(ps_rect_raw, x + w / 2 - 12, y + 14, 2, a->skin, a->t);
            else { draw_skin(ps_rect_raw, x + w / 2 - 38, y + 14, 2, a->skin, a->t); draw_skin(ps_rect_raw, x + w / 2 + 14, y + 14, 2, a->skin2, a->t + 1.0f); }
            const char *lb = k == 0 ? "1 JOUEUR" : "2 JOUEURS", *l2 = k == 1 ? "COOP" : k == 2 ? "COURSE" : 0;
            uint32_t c = sel ? 0xFFE24A : 0xFFFFFF;
            if (l2) { text_draw(x + (w - text_width(lb, 1)) / 2, y + h - 40, 1, lb, 0xBBD0FF); text_draw(x + (w - text_width(l2, 2)) / 2, y + h - 26, 2, l2, c); }
            else text_draw(x + (w - text_width(lb, 2)) / 2, y + h - 26, 2, lb, c);
        }
        text_center(184, 1, "< > : CHOISIR   A : OK   B : RETOUR", 0xFFFFFF, 0x203060);
    } else if (st == 1) {
        text_center(40, 1, "ASSOCIEZ LES MANETTES", 0xFFFFFF, 0x203060);
        for (int k = 0; k < 2; k++) {
            const int x = 50 + k * 160, y = 62, w = 140, h = 104; bool ready = a->pad[k] >= 0, cur = !ready && (k == 0 || a->pad[0] >= 0);
            panel(x, y, w, h);
            if (ready) gfx_rect(x + 3, y + 3, w - 6, h - 6, 0x1E5A34); else if (cur) gfx_rect(x + 3, y + 3, w - 6, h - 6, 0x25417A);
            ln[0] = 0; cat(ln, sizeof ln, k == 0 ? "JOUEUR 1" : "JOUEUR 2");
            text_draw(x + (w - text_width(ln, 2)) / 2, y + 10, 2, ln, k == 0 ? 0x6AB0FF : 0xFF7A7A);
            if (ready) {
                char nn[8]; ln[0] = 0;
                if (a->pad[k] < PS_MAX_SOURCES && s_srcName[a->pad[k]][0]) cat(ln, sizeof ln, s_srcName[a->pad[k]]);
                else { cat(ln, sizeof ln, "MANETTE "); num_str(nn, a->pad[k] + 1); cat(ln, sizeof ln, nn); }
                text_draw(x + (w - text_width(ln, 1)) / 2, y + 48, 1, ln, 0xFFFFFF);
                text_draw(x + (w - text_width("PRET !", 2)) / 2, y + 68, 2, "PRET !", 0x60FF80);
            } else if (cur) {
                if (!bl) { text_draw(x + (w - text_width("APPUYEZ SUR", 1)) / 2, y + 46, 1, "APPUYEZ SUR", 0xFFFFFF); text_draw(x + (w - text_width("A SUR VOTRE MANETTE", 1)) / 2, y + 60, 1, "A SUR VOTRE MANETTE", 0xFFE24A); }
                else text_draw(x + (w - text_width("EN ATTENTE...", 1)) / 2, y + 54, 1, "EN ATTENTE...", 0xBBD0FF);
            } else text_draw(x + (w - text_width("PLUS TARD", 1)) / 2, y + 54, 1, "PLUS TARD", 0x8090B0);
        }
        text_center(184, 1, "B : RETOUR", 0xFFFFFF, 0x203060);
    } else {
        bool p2 = st == 3; int sk = p2 ? a->skin2 : a->skin;
        ln[0] = 0;
        if (a->players == 2) cat(ln, sizeof ln, p2 ? "JOUEUR 2 : CHOISISSEZ VOTRE PERSONNAGE" : "JOUEUR 1 : CHOISISSEZ VOTRE PERSONNAGE");
        else cat(ln, sizeof ln, "CHOISISSEZ VOTRE PERSONNAGE");
        text_center(40, 1, ln, a->players == 2 ? (p2 ? 0xFF9A9A : 0x8EC4FF) : 0xFFFFFF, 0x203060);
        const int x = 100, y = 62, w = 200, h = 108;
        panel(x, y, w, h);
        text_draw(x + 12 - bl * 2, y + 40, 3, "<", 0xFFE24A);
        text_draw(x + w - 30 + bl * 2, y + 40, 3, ">", 0xFFE24A);
        draw_skin(ps_rect_raw, x + w / 2 - 18, y + 10, 3, sk, a->t);
        { const char *nm = skin_name(sk); int ns = text_width(nm, 2) <= 170 ? 2 : 1; text_draw(x + (w - text_width(nm, ns)) / 2, y + h - 22, ns, nm, 0xFFFFFF); }
        text_center(184, 1, "< > : CHANGER   A : OK   B : RETOUR", 0xFFFFFF, 0x203060);
    }
}

/* Cadenas des niveaux verrouillés (s = échelle) */
static void draw_lock(RectFn r, int x, int y, int s) {
    r(x + 3 * s, y, 8 * s, 2 * s, 0xC0C8D8); r(x + 3 * s, y, 2 * s, 7 * s, 0xC0C8D8); r(x + 9 * s, y, 2 * s, 7 * s, 0xC0C8D8);
    r(x, y + 6 * s, 14 * s, 10 * s, 0xE8B830); r(x, y + 6 * s, 14 * s, s, 0xFFE070);
    r(x + 6 * s, y + 9 * s, 2 * s, 4 * s, 0x604000);
}

/* Texte à lignes séparées par '|' : renvoie la ligne suivante dans out, false à la fin */
static bool next_line(const char **p, char *out, int cap) {
    if (!*p || !**p) return false;
    int n = 0;
    while (**p && **p != '|') { if (n < cap - 1) out[n++] = **p; (*p)++; }
    if (**p == '|') (*p)++;
    out[n] = 0;
    return true;
}

/* Écran de fin : remerciements personnalisés (titre et texte réglés dans l'éditeur) */
static void draw_ending(const App *a) {
    const GameMeta *m = game_meta();
    static const uint32_t cc[4] = { 0xFFD21E, 0x30C050, 0x3060E0, 0xE04040 };
    for (int i = 0; i < 36; i++) {                                      /* confettis */
        int x = (i * 53 + (int)(sinf(a->t * 1.3f + (float)i) * 10.0f)) % GFX_W, y = ((int)(a->t * (30.0f + (float)(i % 5) * 9.0f)) + i * 41) % 232;
        gfx_rect(x, y, 4, 4, cc[i & 3]);
    }
    panel(30, 12, 340, 216);
    const char *tt = (m && m->endTitle && m->endTitle[0]) ? m->endTitle : "FELICITATIONS !";
    int sc = 3; while (sc > 1 && text_width(tt, sc) > 316) sc--;
    text_center(24, sc, tt, 0xFFE24A, 0x402000);
    const char *tx = (m && m->endText) ? m->endText : ""; char ln[80]; int y = 24 + sc * 7 + 14, nl = 0, ls = 2;
    { const char *q = tx; while (nl < 6 && next_line(&q, ln, sizeof ln)) { if (text_width(ln, 2) > 316) ls = 1; nl++; } if (nl > 3) ls = 1; }
    nl = 0;
    while (nl < 6 && next_line(&tx, ln, sizeof ln)) { text_center(y, ls, ln, 0xFFFFFF, 0x203060); y += ls * 7 + 6; nl++; }
    int nd = 0, ng = 0; float tot = 0; bool allT = true;
    for (int i = 0; i < a->nlev; i++) { nd += a->done[i]; ng += a->full[i]; if (a->best[i] > 0) tot += a->best[i]; else allT = false; }
    char st[64]; int k = 0; const char *p0 = tr("NIVEAUX ");
    while (*p0) st[k++] = *p0++;
    if (nd >= 10) st[k++] = (char)('0' + nd / 10 % 10);
    st[k++] = (char)('0' + nd % 10); st[k++] = '/'; if (a->nlev >= 10) st[k++] = (char)('0' + a->nlev / 10 % 10);
    st[k++] = (char)('0' + a->nlev % 10); p0 = tr("   GEMMES "); while (*p0) st[k++] = *p0++;
    if (ng >= 10) st[k++] = (char)('0' + ng / 10 % 10);
    st[k++] = (char)('0' + ng % 10); st[k] = 0;
    text_center(132, 1, st, 0xBBD0FF, 0xFFFFFFFF);
    if (a->timerOn && allT) { char tb[24]; fmt_time(tb, tot); char tl[40]; tl[0] = 0; cat(tl, sizeof tl, "TEMPS TOTAL "); cat(tl, sizeof tl, tb); text_center(146, 1, tl, 0xFFE24A, 0xFFFFFFFF); }
    draw_skin(ps_rect_raw, 188, 166, 2, a->skin, a->t * 1.5f);
    if (((int)(a->t * 2.0f)) % 2 == 0) text_center(212, 1, "A: RETOUR AU TITRE", 0xFFFFFF, 0xFFFFFFFF);
}

/* Écran « à propos » : qui a créé le jeu et avec quoi */
static void draw_credits(const App *a) {
    (void)a;
    const GameMeta *m = game_meta();
    gfx_rect(40, 14, 320, 208, 0x102040);
    gfx_rect(40, 14, 320, 3, 0xFFE24A); gfx_rect(40, 219, 320, 3, 0xFFE24A);
    gfx_rect(40, 14, 3, 208, 0xFFE24A); gfx_rect(357, 14, 3, 208, 0xFFE24A);
    text_center(26, 2, "A PROPOS", 0xFFE24A, 0x402000);
    if (m && m->title && m->title[0]) {
        int sc = 2; while (sc > 1 && text_width(m->title, sc) > 300) sc--;
        text_center(56, sc, m->title, 0xFFFFFF, 0x203060);
    }
    text_center(84, 1, "CE JEU A ETE CREE AVEC", 0xBBD0FF, 0xFFFFFFFF);
    text_center(100, 2, "HOMEBREW", 0xFFFFFF, 0x203060);
    text_center(120, 2, "PLATFORMER STUDIO", 0xFFFFFF, 0x203060);
    text_center(146, 1, "EDITEUR 3D POUR 3DS, WII ET WII U", 0xBBD0FF, 0xFFFFFFFF);
    text_center(162, 1, "CREE PAR GMO657", 0xFFE24A, 0xFFFFFFFF);
    text_center(176, 1, "CODE ECRIT AVEC CLAUDE (ANTHROPIC)", 0xFFFFFF, 0xFFFFFFFF);
    text_center(190, 1, "MOTEUR C - DEVKITPRO - CITRO3D", 0xFFFFFF, 0xFFFFFFFF);
    text_center(204, 1, "LICENCE MIT - B: RETOUR", 0xBBD0FF, 0xFFFFFFFF);
}

/* titre du menu : "MONDE k - NOM" quand le jeu définit des mondes */
static void menu_title(const App *a, char *o, int cap) {
    o[0] = 0;
    int w = world_of(a->sel); const GameMeta *m = game_meta();
    if (w < 0) { cat(o, cap, "CHOISIR UN NIVEAU"); return; }
    char nn[4]; nn[0] = (char)('1' + w); nn[1] = 0;
    cat(o, cap, "MONDE "); cat(o, cap, nn); cat(o, cap, " - "); cat(o, cap, m->wname[w]);
}
static void num_str(char *o, int v) { int q = 0; if (v >= 100) o[q++] = (char)('0' + v / 100 % 10); if (v >= 10) o[q++] = (char)('0' + v / 10 % 10); o[q++] = (char)('0' + v % 10); o[q] = 0; }
static void draw_star(void (*r)(int, int, int, int, uint32_t), int x, int y, int u) {      /* petite étoile (niveau bonus) */
    r(x + 2 * u, y, u, 5 * u, 0xFFD21E); r(x, y + 2 * u, 5 * u, u, 0xFFD21E); r(x + u, y + u, 3 * u, 3 * u, 0xFFD21E); r(x + 2 * u, y + 2 * u, u, u, 0xFFF2A0);
}

static void draw_menu(const App *a) {
    { char mt[40]; menu_title(a, mt, sizeof mt); text_center(8, 2, mt, 0xFFFFFF, 0x203060); }
    char buf[48]; int k = 0;
    const char *pre = tr("NIVEAU ");
    while (*pre) buf[k++] = *pre++;
    int n = a->sel + 1;
    if (n >= 10) buf[k++] = (char)('0' + n / 10);
    buf[k++] = (char)('0' + n % 10); buf[k++] = ' '; buf[k++] = '-'; buf[k++] = ' ';
    for (const char *p = t_name[a->sel]; *p && k < 46; p++) buf[k++] = *p;
    buf[k] = 0;
    if (unlocked(a, a->sel)) text_center(30, 1, buf, 0xFFE24A, 0x203060);      /* verrouillé : le message prend sa place (sinon il couvrait les tuiles) */
    int nd = 0; for (int i = 0; i < a->nlev; i++) nd += a->done[i];
    for (int i = 0; i < a->nlev; i++) {
        int x, y; tile_pos(a, i, &x, &y);
        if (y < 0) continue;
        if (i == a->sel) gfx_rect(x - 4, y - 4, TW + 8, TH + 8, ((int)(a->t * 6.0f) & 1) ? 0xFFFFFF : 0xFFD21E);
        gfx_rect(x, y, TW, TH, 0x202830);
        gfx_rect(x + 2, y + 2, TW - 4, TH - 4, t_sky[i]);
        gfx_rect(x + 2, y + TH - 14, TW - 4, 12, 0x3FA34D);
        char num[4]; int q = 0;
        if (i + 1 >= 10) num[q++] = (char)('0' + (i + 1) / 10);
        num[q++] = (char)('0' + (i + 1) % 10); num[q] = 0;
        text_draw(x + (TW - text_width(num, 3)) / 2 + 2, y + 12, 3, num, 0x203060);
        text_draw(x + (TW - text_width(num, 3)) / 2, y + 10, 3, num, 0xFFFFFF);
        if (a->timerOn && a->best[i] > 0) {
            char bt[16]; fmt_time(bt, a->best[i]);
            text_draw(x + (TW - text_width(bt, 1)) / 2, y + TH - 11, 1, bt, 0xFFFFFF);
        }
        if (t_bonus[i] > 0) draw_star(ps_rect_raw, x + TW / 2 - 18, y + TH - 12, 1);
        if (a->full[i]) { gfx_rect(x + 5, y + 5, 12, 12, 0x004A60); gfx_rect(x + 6, y + 6, 10, 10, 0x3FE0F0); gfx_rect(x + 9, y + 9, 4, 4, 0xE0FFFF); }       /* gemme : toutes les pièces */
        if (a->done[i]) { gfx_rect(x + TW - 17, y + 5, 12, 12, 0x805A00); gfx_rect(x + TW - 16, y + 6, 10, 10, 0xFFD21E); gfx_rect(x + TW - 13, y + 9, 4, 4, 0xFFF2A0); }
        if (!unlocked(a, i)) { gfx_rect(x + 2, y + 2, TW - 4, TH - 4, 0x3A4256); draw_lock(ps_rect_raw, x + (TW - 14) / 2, y + (TH - 16) / 2, 1); }
    }
    if (!unlocked(a, a->sel)) {
        char msg[48]; msg[0] = 0; char nn[8];
        if (t_bonus[a->sel] > 0) {
            cat(msg, sizeof msg, "BONUS : "); num_str(nn, t_bonus[a->sel]); cat(msg, sizeof msg, nn);
            cat(msg, sizeof msg, " GEMMES (VOUS : "); num_str(nn, gems_owned(a)); cat(msg, sizeof msg, nn); cat(msg, sizeof msg, ")");
        } else {
            int pj = a->sel - 1; while (pj > 0 && t_bonus[pj] > 0) pj--;
            cat(msg, sizeof msg, "TERMINEZ D'ABORD LE NIVEAU "); num_str(nn, pj + 1); cat(msg, sizeof msg, nn);
        }
        text_center(30, 1, msg, 0xFFE24A, 0x402000);
    }
    char foot[32]; int f = 0;
    const char *t1 = tr("TERMINES ");
    while (*t1) foot[f++] = *t1++;
    foot[f++] = (char)('0' + nd / 10 % 10); foot[f++] = (char)('0' + nd % 10); foot[f++] = '/';
    foot[f++] = (char)('0' + a->nlev / 10 % 10); foot[f++] = (char)('0' + a->nlev % 10); foot[f] = 0;
    text_draw(8, 230, 1, foot, 0xFFFFFF);
    text_draw(GFX_W - 8 - text_width("A: JOUER  B: RETOUR", 1), 230, 1, "A: JOUER  B: RETOUR", 0xFFFFFF);
}

/* ---------- Histoire : texte avant / après un niveau ('|' = retour à la ligne) ---------- */
static int wrap_text(const char *s, int maxc, char out[][40], int maxl) {
    int n = 0, k = 0;
    while (*s && n < maxl) {
        if (*s == '|') { out[n][k] = 0; n++; k = 0; s++; continue; }
        const char *e = s; int wl = 0; while (e[wl] && e[wl] != ' ' && e[wl] != '|') wl++;
        if (k > 0 && k + 1 + wl > maxc) { out[n][k] = 0; n++; k = 0; if (n >= maxl) break; }
        if (k > 0) out[n][k++] = ' ';
        for (int i = 0; i < wl && k < 39; i++) out[n][k++] = s[i];
        s += wl; while (*s == ' ') s++;
    }
    if (n < maxl && k > 0) { out[n][k] = 0; n++; }
    return n;
}
static void draw_story(const App *a) {
    const char *tx = a->storyOut ? t_outro[a->storyLv] : t_intro[a->storyLv];
    char ttl[48]; ttl[0] = 0; char nn[8];
    cat(ttl, sizeof ttl, "NIVEAU "); num_str(nn, a->storyLv + 1); cat(ttl, sizeof ttl, nn);
    panel(20, 18, GFX_W - 40, 204);
    text_center(30, 2, ttl, 0xFFE24A, 0x402000);
    text_center(52, 1, t_name[a->storyLv], 0xBBD0FF, 0xFFFFFFFF);
    char ln[9][40]; int n = wrap_text(tx, 28, ln, 9);
    int y = 82; for (int i = 0; i < n; i++) { text_center(y, 2, ln[i], 0xFFFFFF, 0x203060); y += 16; }
    text_center(200, 1, "A: CONTINUER", 0xBBD0FF, 0xFFFFFFFF);
}

/* Surcouche du jeu : chrono, écran de victoire, menu pause */
static void panel(int x, int y, int w, int h) {
    gfx_rect(x, y, w, h, 0x102040);
    gfx_rect(x, y, w, 3, 0xFFE24A); gfx_rect(x, y + h - 3, w, 3, 0xFFE24A);
    gfx_rect(x, y, 3, h, 0xFFE24A); gfx_rect(x + w - 3, y, 3, h, 0xFFE24A);
}

static void draw_play_overlay(const App *a) {
    const Game *g = &a->game;
    char t[24]; fmt_time(t, g->time);
    int tw = text_width(t, 1);
    if (a->timerOn) {
        text_draw(GFX_W - 8 - tw + 1, 7, 1, t, 0x203060);
        text_draw(GFX_W - 8 - tw, 6, 1, t, 0xFFFFFF);
        if (!a->direct && s_nbest > 1 && g->state == 0) text_draw(GFX_W - 8 - text_width("FANTOME", 1), 17, 1, "FANTOME", 0xBFD8F0);
    }
    if (g->state == 1) {
        panel(90, 60, 220, a->timerOn ? 104 : 78);
        if (g->race) { char w[32]; w[0] = 0; cat(w, sizeof w, "JOUEUR "); { int n = 0; while (w[n]) n++; w[n] = (char)('0' + g->winner); w[n + 1] = 0; } cat(w, sizeof w, " GAGNE !"); text_center(70, 2, w, g->winner == 1 ? 0x6AB0FF : 0xFF7A7A, 0x203060); }
        else text_center(70, 2, "NIVEAU TERMINE", 0xFFE24A, 0x402000);
        char l[40]; l[0] = 0; cat(l, sizeof l, "TEMPS "); cat(l, sizeof l, t);
        if (!a->timerOn) text_center(104, 1, "START: CONTINUER", 0xBBD0FF, 0xFFFFFFFF);
        else text_center(100, 1, l, 0xFFFFFF, 0x203060);
        if (!a->timerOn) {}
        else if (a->newRecord) text_center(120, 2, "NOUVEAU RECORD!", 0x60FF80, 0x103020);
        else if (a->best[a->cur] > 0) {
            char b[16]; fmt_time(b, a->best[a->cur]); l[0] = 0; cat(l, sizeof l, "RECORD "); cat(l, sizeof l, b);
            text_center(122, 1, l, 0xBBD0FF, 0xFFFFFFFF);
        }
        if (a->timerOn) text_center(146, 1, "START: CONTINUER", 0xBBD0FF, 0xFFFFFFFF);
        if (g->sc->ncoins > 0 && g->coins >= g->sc->ncoins) text_center(a->timerOn ? 134 : 92, 1, "TOUTES LES PIECES!", 0x60E8F8, 0x103040);
    }
    if (g->state == 2) {
        panel(90, 70, 220, 90);
        text_center(82, 2, "PLUS DE VIES", 0xFF6070, 0x402000);
        text_center(116, 1, "START: RECOMMENCER", 0xBBD0FF, 0xFFFFFFFF);
        if (!a->direct) text_center(132, 1, "B: MENU", 0xBBD0FF, 0xFFFFFFFF);
    }
    if (a->paused) {
        panel(100, 46, 200, 164);
        text_center(54, 2, "PAUSE", 0xFFE24A, 0x402000);
        static const char *qn[3] = { "QUALITE: BASSE", "QUALITE: MOYENNE", "QUALITE: HAUTE" };
        const char *names[5] = { "REPRENDRE", "RECOMMENCER", a->timerOn ? "CHRONO: OUI" : "CHRONO: NON", qn[a->quality % 3], "MENU" };
        int items = a->direct ? 4 : 5;
        for (int i = 0; i < items; i++) {
            bool on = i == a->pauseSel;
            if (on) gfx_rect(110, 84 + i * 24, 180, 20, 0x2F6FDB);
            text_center(90 + i * 24, 1, names[i], on ? 0xFFFFFF : 0xBBD0FF, 0xFFFFFFFF);
        }
    }
}


/* ---------- Menu tactile (écran du bas, 320x240) ---------- */
static int ui_cols(int n) { return n <= 4 ? 2 : (n <= 9 ? 3 : 4); }

static void merge_inputs(Input *m, const Input *s, int n) {
    memset(m, 0, sizeof *m); m->px = m->py = -1;
    #define AX(F) do { if (fabsf(s[i].F) > fabsf(m->F)) m->F = s[i].F; } while (0)
    #define BT(F) do { if (s[i].F) m->F = true; } while (0)
    for (int i = 0; i < n; i++) {
        AX(lx); AX(ly); AX(rx); AX(ry); AX(dyaw); AX(dpitch); AX(dzoom);
        BT(jump); BT(jumpPressed); BT(reset); BT(start); BT(back); BT(click);
        if (m->px < 0 && s[i].px >= 0) { m->px = s[i].px; m->py = s[i].py; }
        if (!m->ui && s[i].ui) m->ui = s[i].ui;
    }
    #undef AX
    #undef BT
}
void app_update_multi(App *a, const Input *src, int n, float dt) {
    if (n > PS_MAX_SOURCES) n = PS_MAX_SOURCES;
    s_src = src; s_nsrc = n;
    Input m, in2; merge_inputs(&m, src, n); memset(&in2, 0, sizeof in2); in2.px = in2.py = -1;
    bool two = a->screen == 2 && !a->paused && a->game.two && src_of(a->pad[0]) && src_of(a->pad[1]) && a->pad[0] != a->pad[1];
    if (two) {                                              /* en jeu à deux : chaque joueur n'a que sa propre manette (menus et pause : toutes) */
        const Input *p1 = &src[a->pad[0]], *p2 = &src[a->pad[1]];
        m.lx = p1->lx; m.ly = p1->ly; m.rx = p1->rx; m.ry = p1->ry; m.dzoom = p1->dzoom; m.jump = p1->jump; m.jumpPressed = p1->jumpPressed; m.reset = p1->reset;
        in2.lx = p2->lx; in2.ly = p2->ly; in2.jump = p2->jump; in2.jumpPressed = p2->jumpPressed; in2.reset = p2->reset;
    }
    app_update2(a, &m, two ? &in2 : 0, dt);
}

int app_ui_buttons(const App *a, UiBtn *o, int max) {
    int n = 0;
    #define B(X, Y, W, H, ID, LAB) do { if (n < max) { o[n].x = X; o[n].y = Y; o[n].w = W; o[n].h = H; o[n].id = ID; o[n].label = LAB; n++; } } while (0)
    if (a->screen == 0) { B(50, 66, 220, 52, UI_PLAY, "JOUER"); B(50, 124, 220, 38, UI_CREDITS, "CREDITS"); B(30, 178, 60, 44, UI_SKINPREV, "<"); B(230, 178, 60, 44, UI_SKINNEXT, ">"); }
    else if (a->screen == 6) {
        B(8, 208, 100, 26, UI_BACK, "RETOUR");
        if (a->setupStep != 1) { B(20, 96, 60, 60, UI_SKINPREV, "<"); B(240, 96, 60, 60, UI_SKINNEXT, ">"); B(110, 170, 100, 44, UI_PLAY, "OK"); }
    }
    else if (a->screen == 3) B(50, 170, 220, 48, UI_BACK, "RETOUR");
    else if (a->screen == 4 || a->screen == 5) B(50, 170, 220, 48, UI_BACK, "CONTINUER");
    else if (a->screen == 1) {
        int start = a->nlev > 16 ? (a->sel / 16) * 16 : 0, cnt = a->nlev - start; if (cnt > 16) cnt = 16;      /* pages de 16 niveaux */
        int cols = ui_cols(cnt), w = (UI_W - 16 - (cols - 1) * 8) / cols;
        int rows = (cnt + cols - 1) / cols, h = (172 - (rows - 1) * 6) / rows;      /* les rangées tiennent au-dessus de RETOUR (y=208) */
        if (h > 44) h = 44;
        for (int i = 0; i < cnt; i++) B(8 + (i % cols) * (w + 8), 30 + (i / cols) * (h + 6), w, h, UI_LEVEL0 + start + i, 0);
        if (a->nlev > 16) { B(150, 208, 50, 26, UI_PGPREV, "<"); B(262, 208, 50, 26, UI_PGNEXT, ">"); }
        B(8, 208, 100, 26, UI_BACK, "RETOUR");
    } else if (a->paused) {
        static const char *qn[3] = { "QUALITE: BASSE", "QUALITE: MOYENNE", "QUALITE: HAUTE" };
        B(50, 30, 220, 32, UI_RESUME, "REPRENDRE"); B(50, 68, 220, 32, UI_RESTART, "RECOMMENCER");
        B(50, 106, 220, 32, UI_TIMER, a->timerOn ? "CHRONO: OUI" : "CHRONO: NON"); B(50, 144, 220, 32, UI_QUALITY, qn[a->quality % 3]);
        if (!a->direct) B(50, 182, 220, 32, UI_MENU, "MENU");
    } else if (a->game.state == 1) B(50, 150, 220, 50, UI_NEXT, "CONTINUER");
    else if (a->game.state == 2) B(50, 150, 220, 50, UI_NEXT, "RECOMMENCER");
    else B(50, 160, 220, 56, UI_PAUSE, "PAUSE");
    #undef B
    return n;
}

int app_ui_hit(const App *a, int x, int y) {
    UiBtn b[24]; int n = app_ui_buttons(a, b, 24);
    for (int i = 0; i < n; i++) if (x >= b[i].x && x < b[i].x + b[i].w && y >= b[i].y && y < b[i].y + b[i].h) return b[i].id;
    return 0;
}

unsigned app_ui_signature(const App *a) {
    unsigned s = (unsigned)a->screen * 3u + (a->paused ? 1u : 0u);
    s = s * 31u + (unsigned)a->sel * 7u + (unsigned)a->pauseSel + (a->timerOn ? 101u : 0u) + (unsigned)a->quality * 17u + (unsigned)a->nlev + (unsigned)a->skin * 13u + (unsigned)a->storyLv * 19u + (a->storyOut ? 211u : 0u);
    for (int i = 0; i < a->nlev; i++) s = s * 33u + (a->done[i] ? 1u : 0u) + (a->full[i] ? 2u : 0u) + (unsigned)(a->best[i] * 10.0f);
    if (a->screen == 2) s = s * 31u + (unsigned)a->game.coins * 5u + (unsigned)a->game.state * 11u + (a->timerOn && !a->paused ? (unsigned)(a->game.time * 10.0f) : 0u);
    return s;
}

void app_ui_draw(const App *a, void (*rect)(int, int, int, int, uint32_t)) {
    s_uiraw = rect; rect = ui_rect; s_rect = ui_rect;
    rect(0, 0, UI_W, UI_H, 0x14233F);
    rect(0, 0, UI_W, 4, 0x2F6FDB);
    UiBtn b[24]; int n = app_ui_buttons(a, b, 24);
    const GameMeta *m = game_meta();
    char buf[48];
    if (a->screen == 5) {
        char ttl[32]; ttl[0] = 0; char nn[8]; cat(ttl, sizeof ttl, "NIVEAU "); num_str(nn, a->storyLv + 1); cat(ttl, sizeof ttl, nn);
        text_draw((UI_W - text_width(ttl, 2)) / 2, 40, 2, ttl, 0xFFE24A);
        text_draw((UI_W - text_width(t_name[a->storyLv], 1)) / 2, 66, 1, t_name[a->storyLv], 0xBBD0FF);
        text_draw((UI_W - text_width(a->storyOut ? "BRAVO !" : "PREPAREZ-VOUS !", 2)) / 2, 100, 2, a->storyOut ? "BRAVO !" : "PREPAREZ-VOUS !", 0xFFFFFF);
    } else if (a->screen == 6) {
        int st = a->setupStep; char ln[40];
        text_draw((UI_W - text_width("NOUVELLE PARTIE", 2)) / 2, 14, 2, "NOUVELLE PARTIE", 0xFFE24A);
        if (st == 0) {
            text_draw((UI_W - text_width("COMBIEN DE JOUEURS ?", 1)) / 2, 50, 1, "COMBIEN DE JOUEURS ?", 0xBBD0FF);
            text_draw((UI_W - text_width(a->players == 2 ? "2" : "1", 4)) / 2, 106, 4, a->players == 2 ? "2" : "1", 0xFFFFFF);
            text_draw((UI_W - text_width(a->players == 2 ? "JOUEURS" : "JOUEUR", 1)) / 2, 146, 1, a->players == 2 ? "JOUEURS" : "JOUEUR", 0xFFE24A);
        } else if (st == 1) {
            ln[0] = 0; cat(ln, sizeof ln, a->pad[0] < 0 ? "JOUEUR 1 : APPUYEZ SUR A" : "JOUEUR 2 : APPUYEZ SUR A");
            text_draw((UI_W - text_width(ln, 1)) / 2, 80, 1, ln, 0xFFFFFF);
            text_draw((UI_W - text_width("SUR VOTRE MANETTE", 1)) / 2, 96, 1, "SUR VOTRE MANETTE", 0xFFE24A);
            if (a->pad[0] >= 0) text_draw((UI_W - text_width("JOUEUR 1 : PRET !", 1)) / 2, 130, 1, "JOUEUR 1 : PRET !", 0x60FF80);
        } else {
            bool p2 = st == 3; int sk = p2 ? a->skin2 : a->skin;
            ln[0] = 0; cat(ln, sizeof ln, a->players == 2 ? (p2 ? "JOUEUR 2" : "JOUEUR 1") : "PERSONNAGE");
            text_draw((UI_W - text_width(ln, 2)) / 2, 44, 2, ln, p2 ? 0xFF9A9A : 0xFFFFFF);
            draw_skin(s_uiraw, 148, 98, 2, sk, a->t);
            text_draw((UI_W - text_width(skin_name(sk), 1)) / 2, 156, 1, skin_name(sk), 0xFFE24A);
        }
    } else if (a->screen == 0 || a->screen == 3 || a->screen == 4) {
        const char *t = (a->screen == 4 && m && m->endTitle && m->endTitle[0]) ? m->endTitle : (m && m->title && m->title[0]) ? m->title : "JEU";
        int sc = 2; while (sc > 1 && text_width(t, sc) > 300) sc--;
        text_draw((UI_W - text_width(t, sc)) / 2, 22, sc, t, 0xFFE24A);
        { const char *sub = a->screen == 0 ? "TOUCHEZ UN BOUTON" : a->screen == 4 ? "BRAVO !" : "HOMEBREW PLATFORMER STUDIO";
          text_draw((UI_W - text_width(sub, 1)) / 2, 52, 1, sub, 0xBBD0FF); }
        if (a->screen == 0) {
            draw_skin(s_uiraw, 148, 172, 2, a->skin, a->t);
            text_draw((UI_W - text_width(skin_name(a->skin), 1)) / 2, 228, 1, skin_name(a->skin), 0xFFE24A);
        }
        if (a->screen == 4) {
            const char *tx = (m && m->endText) ? m->endText : ""; char ln[80]; int y = 80, nl = 0;
            while (nl < 6 && next_line(&tx, ln, sizeof ln)) { text_draw((UI_W - text_width(ln, 1)) / 2, y, 1, ln, 0xFFFFFF); y += 14; nl++; }
        }
        if (a->screen == 3) {
            text_draw((UI_W - text_width("CREE PAR GMO657", 1)) / 2, 90, 1, "CREE PAR GMO657", 0xFFFFFF);
            text_draw((UI_W - text_width("AVEC CLAUDE (ANTHROPIC)", 1)) / 2, 108, 1, "AVEC CLAUDE (ANTHROPIC)", 0xFFFFFF);
            text_draw((UI_W - text_width("MOTEUR C - DEVKITPRO", 1)) / 2, 126, 1, "MOTEUR C - DEVKITPRO", 0xFFFFFF);
            text_draw((UI_W - text_width("LICENCE MIT", 1)) / 2, 144, 1, "LICENCE MIT", 0xBBD0FF);
        }
    } else if (a->screen == 1) {
        { char mt[40]; menu_title(a, mt, sizeof mt); text_draw((UI_W - text_width(mt, 2)) / 2, 8, 2, mt, 0xFFFFFF); }
        if (a->nlev > 16) {
            char pg[16]; int q = 0, pgn = a->sel / 16 + 1, pgt = (a->nlev + 15) / 16;
            if (pgn >= 10) pg[q++] = (char)('0' + pgn / 10);
            pg[q++] = (char)('0' + pgn % 10); pg[q++] = '/';
            if (pgt >= 10) pg[q++] = (char)('0' + pgt / 10);
            pg[q++] = (char)('0' + pgt % 10); pg[q] = 0;
            text_draw(206 + (50 - text_width(pg, 1)) / 2, 217, 1, pg, 0xFFFFFF);
        }
    } else if (a->paused) {
        text_draw((UI_W - text_width("PAUSE", 2)) / 2, 10, 2, "PAUSE", 0xFFE24A);
    } else {
        const char *nm = t_name[a->cur];
        text_draw((UI_W - text_width(nm, 1)) / 2, 14, 1, nm, 0xFFE24A);
        int k = 0; const char *p = tr("PIECES ");
        while (*p) buf[k++] = *p++;
        int c = a->game.coins, tc = a->game.sc ? a->game.sc->ncoins : 0;
        if (c >= 100) buf[k++] = (char)('0' + c / 100 % 10);
        if (c >= 10) buf[k++] = (char)('0' + c / 10 % 10);
        buf[k++] = (char)('0' + c % 10); buf[k++] = '/';
        if (tc >= 100) buf[k++] = (char)('0' + tc / 100 % 10);
        if (tc >= 10) buf[k++] = (char)('0' + tc / 10 % 10);
        buf[k++] = (char)('0' + tc % 10); buf[k] = 0;
        text_draw((UI_W - text_width(buf, 2)) / 2, 50, 2, buf, 0xFFFFFF);
        if (a->timerOn) {
            char t[16]; fmt_time(t, a->game.time);
            text_draw((UI_W - text_width(t, 3)) / 2, 90, 3, t, 0xBBD0FF);
        }
        if (a->game.state == 1) {
            char w[32]; w[0] = 0;
            if (a->game.race) { cat(w, sizeof w, "JOUEUR "); { int n = 0; while (w[n]) n++; w[n] = (char)('0' + a->game.winner); w[n + 1] = 0; } cat(w, sizeof w, " GAGNE !"); }
            else cat(w, sizeof w, "NIVEAU TERMINE");
            text_draw((UI_W - text_width(w, 2)) / 2, 122, 2, w, 0x60FF80);
        }
        if (a->game.state == 2) text_draw((UI_W - text_width("PLUS DE VIES", 2)) / 2, 122, 2, "PLUS DE VIES", 0xFF6070);
    }
    for (int i = 0; i < n; i++) {
        const UiBtn *u = &b[i];
        bool on = (u->id >= UI_LEVEL0 && u->id - UI_LEVEL0 == a->sel) || (a->paused && ((u->id == UI_RESUME && a->pauseSel == 0) || (u->id == UI_RESTART && a->pauseSel == 1) || (u->id == UI_TIMER && a->pauseSel == 2) || (u->id == UI_QUALITY && a->pauseSel == 3) || (u->id == UI_MENU && a->pauseSel == 4)));
        bool lk = u->id >= UI_LEVEL0 && !unlocked(a, u->id - UI_LEVEL0);
        uint32_t fill = u->id >= UI_LEVEL0 ? (lk ? 0x3A4256 : t_sky[u->id - UI_LEVEL0]) : 0x2F6FDB;
        rect(u->x, u->y, u->w, u->h, on ? 0xFFE24A : 0x0A1426);
        rect(u->x + 3, u->y + 3, u->w - 6, u->h - 6, fill);
        if (lk) draw_lock(s_uiraw, u->x + (u->w - 14) / 2, u->y + (u->h - 16) / 2, 1);
        else if (u->id >= UI_LEVEL0) {
            int lv = u->id - UI_LEVEL0;
            rect(u->x + 3, u->y + u->h - 13, u->w - 6, 10, 0x3FA34D);
            char num[4]; int q = 0;
            if (lv + 1 >= 10) num[q++] = (char)('0' + (lv + 1) / 10);
            num[q++] = (char)('0' + (lv + 1) % 10); num[q] = 0;
            text_draw(u->x + (u->w - text_width(num, 2)) / 2 + 1, u->y + 7, 2, num, 0x203060);
            text_draw(u->x + (u->w - text_width(num, 2)) / 2, u->y + 6, 2, num, 0xFFFFFF);
            if (a->timerOn && a->best[lv] > 0) { char bt[16]; fmt_time(bt, a->best[lv]); text_draw(u->x + (u->w - text_width(bt, 1)) / 2, u->y + u->h - 12, 1, bt, 0xFFFFFF); }
            if (a->done[lv]) { rect(u->x + u->w - 14, u->y + 5, 9, 9, 0x805A00); rect(u->x + u->w - 13, u->y + 6, 7, 7, 0xFFD21E); }
            if (t_bonus[lv] > 0) draw_star(s_uiraw, u->x + u->w / 2 - 12, u->y + u->h - 11, 1);
            if (a->full[lv]) { rect(u->x + 5, u->y + 5, 9, 9, 0x004A60); rect(u->x + 6, u->y + 6, 7, 7, 0x3FE0F0); }
        } else if (u->label) {
            int sc = u->h >= 48 ? 2 : 1; if (u->h >= 40 && u->h < 48) sc = 2;
            text_draw(u->x + (u->w - text_width(u->label, sc)) / 2, u->y + (u->h - 7 * sc) / 2, sc, u->label, 0xFFFFFF);
        }
    }
    s_rect = 0;
}

void app_render(App *a) {
    if (a->screen == 2) {
        game_draw(&a->game);
        draw_play_overlay(a);
        gfx_end();
        return;
    }
    uint32_t sky = a->nlev > 0 ? t_sky[a->screen == 1 ? a->sel : 0] : 0x7EC8F0;
    gfx_begin(sky, v3(0, 0, 0), v3(0, 0, -1), 60.0f);
    background(a, sky);
    if (a->screen == 0) draw_title_screen(a);
    else if (a->screen == 3) draw_credits(a);
    else if (a->screen == 4) draw_ending(a);
    else if (a->screen == 5) draw_story(a);
    else if (a->screen == 6) draw_setup(a);
    else draw_menu(a);
    gfx_end();
}
