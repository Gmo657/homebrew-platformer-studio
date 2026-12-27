/* PlatformStudio runtime - types communs (3DS / Wii / Wii U / PC / Web)
 * Repère : main droite, Y vers le haut. Couleurs : 0x00RRGGBB. */
#ifndef PS_H
#define PS_H

#include <stdint.h>
#include <stdbool.h>
#include <math.h>

typedef struct { float x, y, z; } Vec3;

static inline Vec3 v3(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }
static inline Vec3 v3add(Vec3 a, Vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline Vec3 v3sub(Vec3 a, Vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline Vec3 v3mul(Vec3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float v3dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 v3cross(Vec3 a, Vec3 b) {
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline Vec3 v3norm(Vec3 a) {
    float l = sqrtf(v3dot(a, a));
    return l > 1e-6f ? v3mul(a, 1.0f / l) : v3(0, 0, 0);
}
/* Éclairage plat commun à tous les backends (lumière directionnelle fixe) */
static inline float ps_shade(Vec3 n) {
    float d = 0.42f * n.x + 0.80f * n.y + 0.43f * n.z;
    return 0.48f + 0.60f * (d > 0 ? d : 0);
}

/* ---------- Données de niveau (générées par tools/export.py ou lues dans level.txt) ---------- */
#define PS_MAX_COINS    256
#define PS_MAX_ENEMIES  64
#define PS_MAX_MOVERS   64
#define PS_MAX_SPRINGS  64
#define PS_MAX_CRUMBLES 32
#define PS_MAX_BOOSTS   32
#define PS_MAX_PORTALS  32
#define PS_MAX_POWERS   24
#define PS_MAX_BOSSES   2
#define PS_MAX_KEYS     16
#define PS_MAX_DOORS    16
#define PS_MAX_HAZARDS  128
#define PS_MAX_BOXES    2048
#define PS_MAX_CPS      64
#define PS_MAX_TRIS     1500

typedef struct { Vec3 pos, size; uint32_t color; } SceneBox;      /* pos = centre */
typedef struct { Vec3 pos; float a; int link; } SceneThing;        /* a = cap en degrés (tapis), link = numéro de paire (portail) */
typedef struct { Vec3 pos; } ScenePoint;                          /* pièce : centre ; ressort, checkpoint : pieds */
typedef struct { Vec3 pos, range; int hp; } SceneBoss;              /* boss : pos = pieds (centre de l'arène), range = demi-arène, hp = points de vie */
typedef struct { Vec3 pos, range; } SceneEnemy;                   /* pos = pieds, range = amplitude de patrouille */
typedef struct { Vec3 pos, size, range; float speed; uint32_t color; } SceneMover;   /* plateforme mobile */
typedef struct { float v[9]; uint32_t color; } MeshTri;           /* 3 sommets xyz, pieds en y=0, face avant vers -Z */
/* Maillage ; part (facultatif) = numéro de partie du squelette par triangle :
 * 0 corps, 1/2 jambe gauche/droite (pivot à hipY), 3/4 bras gauche/droit (pivot à shoulderY) -> marche et saut animés */
typedef struct { const MeshTri *tris; int ntris; const unsigned char *part; float hipY, shoulderY; } Mesh;
#define PS_MAX_CHARS 8

typedef struct {
    const char *name;
    uint32_t sky;
    Vec3 start;               /* pieds du joueur */
    bool hasGoal;
    Vec3 goal;                /* pieds du mât d'arrivée */
    const SceneBox *boxes;      int nboxes;
    const ScenePoint *coins;    int ncoins;
    const SceneEnemy *enemies;  int nenemies;
    const ScenePoint *checkpoints; int ncheckpoints;
    const SceneMover *movers;   int nmovers;
    const ScenePoint *springs;  int nsprings;
    const SceneBox *hazards;    int nhazards;
    const SceneBox *crumbles;   int ncrumbles;     /* plateformes qui s'effondrent */
    const SceneThing *boosts;   int nboosts;       /* tapis d'accélération */
    const SceneThing *portals;  int nportals;      /* portails (deux par numéro de paire) */
    const ScenePoint *keys;     int nkeys;         /* clés : toutes ramassées -> les portes s'ouvrent */
    const SceneBox *doors;      int ndoors;
    const SceneThing *powers;   int npowers;       /* pouvoirs à ramasser : link = 1 vitesse, 2 grand saut, 3 bouclier, 4 coeur (+1 vie) */
    const SceneBoss *bosses;    int nbosses;       /* boss : l'arrivée reste inactive tant qu'un boss est vivant */
    int bonusGems;              /* > 0 : niveau bonus, débloqué avec ce nombre de gemmes */
    const char *intro, *outro;  /* textes avant / après le niveau (lignes séparées par '|') */
    const Mesh *character;      /* NULL = joueur en blocs */
    float camDist, camPitch, camFov;   /* distance, inclinaison (degrés), champ de vision (degrés) */
    bool camAuto;                      /* recentrage automatique derrière le joueur */
} SceneData;

/* ---------- Jeu complet : titre, logo, liste de niveaux ----------
 * Les données viennent de generated/scene_data.c (consoles) ou de game.txt (web, via src/game_load.c). */
#define PS_MAX_LEVELS 64          /* niveaux par jeu */
typedef struct { short x, y, w; uint32_t color; } LogoRun;          /* bande horizontale de pixels du logo */
typedef struct {
    const char *title, *subtitle;
    int logoW, logoH; const LogoRun *logo; int nlogo;               /* logo facultatif (nlogo = 0 : titre en texte) */
    bool timer;                                                      /* chronomètre et records activés par défaut */
    bool ordered;                                                    /* niveaux à faire dans l'ordre (le suivant se débloque) */
    const char *endTitle, *endText;                                  /* écran de fin ; endText : lignes séparées par '|' */
    int lives;                                                       /* vies par niveau (0 = illimitées) */
    int nworlds; const char *wname[8]; unsigned char wcount[8];      /* mondes : groupes de niveaux consécutifs */
    int lang;                                                        /* langue des textes du jeu : 0 = français, 1 = anglais */
} GameMeta;

const GameMeta  *game_meta(void);

/* Apparence personnalisée (facultative) : couleurs par rôle (0 = couleur d'origine, sinon 0x1000000 | RRGGBB), fond du menu en dégradé,
 * textes remplacés (clé = texte français d'origine). Données : game.txt (web) ou generated/scene_data.c (consoles). */
#define PS_THEME_COLORS 12
#define PS_THEME_TEXTS  48
typedef struct {
    uint32_t col[PS_THEME_COLORS];
    uint32_t bgTop, bgBottom;                                         /* 0 = fond d'origine (ciel du niveau) */
    int ntext; const char *tkey[PS_THEME_TEXTS], *tval[PS_THEME_TEXTS];
} GameTheme;
const GameTheme *game_theme(void);
/* Personnages importés dans l'éditeur (en plus des héros en blocs) */
int          game_char_count(void);
const char  *game_char_name(int i);
const Mesh  *game_char_mesh(int i);       /* le pointeur précédent peut devenir invalide (web) */
void         game_set_character(const Mesh *m);                                   /* NULL = héros en blocs */
int          game_pose(const Mesh *m, float phase, float amp, bool air, MeshTri *out);   /* applique le squelette : retourne le nombre de triangles */
int          mesh_parse_text(const char *text, int len, MeshTri *tris, unsigned char *parts, int cap);
/* Personnages (couleurs du héros en blocs ; un personnage importé dans l'éditeur les remplace) */
int         game_skin_count(void);
const char *game_skin_name(int i);
void        game_set_skin(int i);
void        game_skin_colors(int i, uint32_t *legs, uint32_t *body, uint32_t *head, uint32_t *nose);
int              level_count(void);
const SceneData *level_open(int i);       /* le pointeur précédent peut devenir invalide (web) */
void             game_audio_setup(void);  /* enregistre les sons personnalisés (consoles) */
#ifdef PS_TEXT
bool game_parse(const char *text, int len);   /* game.txt -> titre, logo, niveaux (web / PC) */
#endif

/* Charge un niveau au format texte (level.txt). Retourne false si invalide. Aucune allocation. */
bool scene_parse(const char *text, int len, SceneData *out);

/* ---------- Entrées (remplies par chaque plateforme) ---------- */
typedef struct {
    float lx, ly;        /* stick gauche, -1..1 (ly > 0 = avant) */
    float rx, ry;        /* caméra : vitesse de rotation / inclinaison, -1..1 */
    float dyaw, dpitch;  /* caméra : rotation immédiate en radians (souris) */
    float dzoom;         /* caméra : zoom immédiat (+1 = rapprocher) */
    bool jump;           /* bouton maintenu */
    bool jumpPressed;    /* front montant */
    bool reset;
    bool start;          /* front montant : START / Entrée */
    bool back;           /* front montant : B / Échap */
    bool click;          /* front montant : clic souris (web) */
    int  px, py;         /* pointeur en pixels 400x240, -1 = absent */
    int  ui;             /* bouton de l'écran tactile (voir app_ui_hit), 0 = aucun */
} Input;

/* ---------- Rendu logiciel ---------- */
typedef struct { int w, h; uint32_t *px; float *inv; } Frame;
typedef struct { Vec3 eye, right, up, fwd; float f; } Camera;

void cam_look(Camera *c, const Frame *fr, Vec3 eye, Vec3 target, float fovYDeg);
void fr_clear(Frame *fr, uint32_t sky);
void fr_rect(Frame *fr, int x, int y, int w, int h, uint32_t color);
void draw_box(Frame *fr, const Camera *c, Vec3 center, Vec3 size, uint32_t color);
void draw_tri(Frame *fr, const Camera *c, Vec3 a, Vec3 b, Vec3 cc, uint32_t color);   /* double face */

/* ---------- Jeu ---------- */
typedef struct {
    Vec3 pos;            /* pieds */
    Vec3 vel;
    bool onGround;
    float yaw;           /* orientation visuelle */
    float coyote;
    int airJumps;        /* sauts en l'air restants (double saut) */
    float walk;          /* phase de l'animation de marche */
    float wallT;         /* > 0 : on touche un mur (temps restant de tolérance) */
    float wallNx, wallNz;/* normale du mur touché (vers l'extérieur) */
    float wjT;           /* > 0 : saut mural récent (contrôle aérien réduit) */
    bool cutOk;          /* l'élan vient d'un saut : relâcher le bouton le raccourcit (pas pour ressorts / rebonds) */
    float boostT, portalCD; Vec3 boostDir;   /* tapis d'accélération / portail : propres à chaque joueur */
} Player;

typedef struct { Vec3 pos; bool alive; } EnemyState;
typedef struct { Vec3 pos; float vy, hit, t, hopT; int hp; bool alive; } BossState;
#define PS_MAX_PARTS 40
typedef struct { Vec3 pos, vel; float life, max, size; uint32_t color; } Particle;     /* petit cube d'effet */

typedef struct {
    const SceneData *sc;
    Player p;
    float t;
    int coins;
    bool coinGot[PS_MAX_COINS];
    EnemyState en[PS_MAX_ENEMIES];
    Particle pt[PS_MAX_PARTS];
    unsigned rng;
    float landVy, confettiT;
    float cr[PS_MAX_CRUMBLES];   /* minuterie des plateformes qui s'effondrent (0 = intacte) */
    bool keyGot[PS_MAX_KEYS]; int keys;
    bool doorsOpened;
    bool powerGot[PS_MAX_POWERS];
    BossState boss[PS_MAX_BOSSES];
    bool bossLeft;
    float tSpeed, tJump, tShield;   /* durées restantes des pouvoirs (s) */
    int lives;                  /* vies restantes (0 = illimitées) */
    Vec3 mpos[PS_MAX_MOVERS];   /* position courante des plateformes mobiles */
    Vec3 mprev[PS_MAX_MOVERS];  /* position à l'image précédente (le 2e joueur est emporté lui aussi) */
    bool race; int winner;      /* course à 2 : le premier arrivé gagne (winner = 1 ou 2, 0 = personne) ; pas de téléportation du retardataire */
    Player p2; bool two, pass2; /* mode 2 joueurs (Wii / Wii U) : le 2e héros, partagé caméra, vies et pouvoirs */
    int state;           /* 0 = jeu, 1 = niveau gagné, 2 = plus de vies */
    bool finished;       /* vrai 2,5 s après la victoire : l'appli peut changer d'écran */
    float time;          /* temps de jeu du niveau (s), arrêté à la victoire */
    float stateT;
    int deaths;
    Vec3 respawnPos;     /* dernier checkpoint */
    int cpIdx;           /* checkpoint actif, -1 = départ */
    /* caméra */
    float camYaw, camPitch, camDist, camEff, camTy, camFov;
    Vec3 camEye, camTgt;
} Game;

void game_init(Game *g, const SceneData *sc);
void game_set_ghost(const Vec3 *pos, float yaw, bool on);   /* fantôme du meilleur temps (dessiné par game_draw) */
int  app_ghost_samples(int which);   /* tests : échantillons du fantôme enregistré (0) ou du meilleur (1) */
void game_set_lives(int n);          /* vies par niveau pour les prochains game_init (0 = illimitées) */
void game_set_quality(int q);        /* 0 basse, 1 moyenne, 2 haute (ciel, textures) */
int  game_quality(void);
void game_update(Game *g, const Input *in, float dt);
void game_update2(Game *g, const Input *in, const Input *in2, float dt);      /* 2 joueurs : in2 pilote le deuxième héros (si game_set_players(2)) */
void game_set_race(bool race);                 /* avec 2 joueurs : course (vrai) ou coopération (faux) ; s'applique au prochain game_init */
void game_set_players(int n);                  /* 1 ou 2 : s'applique au prochain game_init */
void game_set_skin2(int i);                    /* héros en blocs du joueur 2 */
void game_set_character2(const Mesh *m);       /* ou personnage importé (NULL = héros en blocs) */
void game_draw(Game *g);     /* scène + HUD, SANS gfx_end (l'appli ajoute ses surcouches) */
void game_render(Game *g);   /* game_draw + gfx_end */   /* dessine via l'API gfx_* ci-dessous */

/* ---------- Couche graphique (un backend par plateforme) ----------
 *  gfx_soft.c    : rasteriseur logiciel (PC, Web, Wii U prototype)
 *  gfx_c3d.c     : GPU PICA200 via citro3d (3DS)
 *  gfx_gx.c      : GPU Flipper/Hollywood via GX / libogc (Wii) */
#define GFX_W 400
#define GFX_H 240
void gfx_init(const SceneData *sc);          /* initialise le GPU ; sc peut être NULL (niveau chargé ensuite) */
void gfx_level(const SceneData *sc);         /* (re)prépare le niveau statique (maillage unique sur GPU) */
void gfx_begin(uint32_t sky, Vec3 eye, Vec3 target, float fovYDeg);
void gfx_draw_static(void);                  /* toutes les plateformes fixes du niveau */
void gfx_draw_box(Vec3 center, Vec3 size, uint32_t color);   /* objets dynamiques */
void gfx_draw_mesh(const Mesh *m, Vec3 pos, float yaw);      /* personnage importé */
void gfx_rect(int x, int y, int w, int h, uint32_t color);   /* HUD 2D, pixels 400x240 */
void gfx_end(void);
void gfx_soft_attach(Frame *fr);             /* backend logiciel : cible de rendu */

/* ---------- Audio (synthétisé, aucun fichier) ----------
 * Le moteur produit du PCM 16 bits mono à 32 kHz ; chaque plateforme l'envoie à sa sortie sonore
 * (ndsp sur 3DS, ASND sur Wii, WebAudio dans le navigateur). */
#define AUDIO_RATE 32000
enum { SFX_JUMP, SFX_DJUMP, SFX_COIN, SFX_STOMP, SFX_SPRING, SFX_DEATH, SFX_CHECK, SFX_WIN, SFX_COUNT };
void audio_init(void);
void audio_play(int sfx);                       /* déclenche un effet (sans attente, sans allocation) */
void audio_music(bool on);
/* Sons personnalisés : PCM 16 bits mono. Emplacements : 0 = musique du titre/menu, 1..8 = effets (SFX_*+1),
 * 9.. = musique du niveau i (9+i). Un emplacement vide utilise le son synthétisé. */
#define CLIP_TITLE 0
#define CLIP_SFX0  1
#define CLIP_LEVEL0 9
#define CLIP_SLOTS (CLIP_LEVEL0 + PS_MAX_LEVELS)
void audio_set_clip(int slot, const int16_t *data, int n, int rate);
void audio_set_clip_mu(int slot, const uint8_t *data, int n, int rate);      /* µ-law 8 bits : moitié moins de mémoire */
void audio_clear_clips(void);
void audio_music_slot(int slot);                /* musique en boucle : clip du slot, sinon synthèse */
void audio_mix(int16_t *out, int frames);       /* remplit `frames` échantillons mono */
/* Sortie sonore propre à la plateforme (3DS : ndsp, Wii : ASND). Renvoie false si indisponible. */
bool audio_out_init(void);
void audio_out_update(void);                    /* à appeler à chaque image */
void audio_out_exit(void);

/* ---------- Texte (police 5x7 intégrée, MAJUSCULES) et application ---------- */
void text_draw(int x, int y, int scale, const char *s, uint32_t color);
int  text_width(const char *s, int scale);

/* ---------- Menu tactile (écran du bas : 3DS, 320x240) ---------- */
enum { UI_NONE, UI_PLAY, UI_CREDITS, UI_BACK, UI_PAUSE, UI_RESUME, UI_RESTART, UI_TIMER, UI_QUALITY, UI_MENU, UI_NEXT, UI_PGPREV, UI_PGNEXT, UI_SKINPREV, UI_SKINNEXT, UI_LEVEL0 = 100 };
typedef struct { short x, y, w, h; int id; const char *label; } UiBtn;
#define UI_W 320
#define UI_H 240

typedef struct {
    int screen;                  /* 0 titre, 1 menu des niveaux, 2 jeu, 3 crédits, 4 fin du jeu, 5 histoire, 6 configuration (joueurs, manettes, personnages) */
    int quality;                 /* qualité des effets (0..2) */
    int skin;                    /* personnage choisi (game_skin_*) */
    bool endPending;             /* le dernier niveau vient d'être terminé : afficher la fin */
    float t;
    int sel, cur, nlev;
    bool done[PS_MAX_LEVELS];
    bool full[PS_MAX_LEVELS];    /* niveau terminé avec TOUTES les pièces */
    bool direct;                 /* éditeur : jeu direct dans un niveau, sans menu */
    bool paused; int pauseSel;   /* menu pause (écran 2) */
    bool timerOn; unsigned char timerPref;   /* chrono actif ; préférence du joueur : 0 = réglage du jeu, 1 = oui, 2 = non */
    bool winSaved, newRecord;    /* victoire déjà enregistrée / nouveau meilleur temps */
    float best[PS_MAX_LEVELS];   /* meilleurs temps en secondes, 0 = aucun */
    bool quit;
    float ax, ay;                /* axes précédents (fronts du menu) */
    const SceneData *sc;
    Game game;
    bool race;                   /* 2 joueurs : course (le premier arrivé gagne) au lieu de la coopération */
    int players;                 /* 1 ou 2 (Wii / Wii U : choix dans l'écran de configuration 6) */
    int pad[2];                  /* 2 joueurs : numéro de la manette (source) de chaque joueur, -1 = pas encore associée */
    int setupStep; float setupCool;   /* écran 6 : 0 nombre de joueurs, 1 association des manettes, 2 / 3 personnage du joueur 1 / 2 */
    int skin2;                   /* personnage du joueur 2 */
    int storyLv; bool storyOut;  /* écran 5 : texte avant / après le niveau storyLv */
} App;

void app_init(App *a, int startLevel);          /* startLevel < 0 : écran titre */
void app_update(App *a, const Input *in, float dt);
void app_update2(App *a, const Input *in, const Input *in2, float dt);
/* Plusieurs manettes : src[0..n-1] = une entrée par manette physique (Wii : Wiimotes 0-3 puis manettes GameCube 0-3 ;
 * Wii U : GamePad puis manettes sans fil). Les menus acceptent toutes les manettes ; en jeu, chaque joueur n'utilise que
 * la manette qu'il a associée dans l'écran de configuration (appui sur A). */
#define PS_MAX_SOURCES 12
void app_update_multi(App *a, const Input *src, int n, float dt);
void app_set_lang(int lang);                              /* force la langue (0 = FR, 1 = EN, -1 = celle du jeu) */
int  app_lang(void);
void app_set_source_name(int i, const char *name);       /* nom affiché pour la manette i (« WIIMOTE 2 »…), facultatif */   /* in2 : 2e manette (mode 2 joueurs) */
void app_set_multi(bool available);                                      /* la plateforme gère 2 manettes : l'écran titre propose « 2 JOUEURS » */
void app_render(App *a);

#define PS_PLAYER_W 0.8f
#define PS_PLAYER_H 1.6f

int      app_ui_buttons(const App *a, UiBtn *out, int max);                         /* boutons de l'écran courant */
int      app_ui_hit(const App *a, int x, int y);                                    /* id du bouton touché, 0 sinon */
unsigned app_ui_signature(const App *a);                                            /* change quand l'écran du bas doit être redessiné */
void     app_ui_draw(const App *a, void (*rect)(int x, int y, int w, int h, uint32_t color));

#endif
