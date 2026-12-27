🌐 [English](README.md) · **Français**

<div align="center">

# 🎮 Homebrew Platformer Studio

**Créez des jeux de plateforme 3D pour Nintendo 3DS, Wii et Wii U — dans votre navigateur, avec un vrai moteur C derrière.**

Éditeur de niveaux WebGL · écran titre & menu de niveaux · sons personnalisés · icônes et bannières homebrew · aperçu instantané

![Licence MIT](https://img.shields.io/badge/licence-MIT-green)
![Plateformes](https://img.shields.io/badge/cibles-3DS%20%7C%20Wii%20%7C%20Wii%20U-red)
![Moteur](https://img.shields.io/badge/moteur-C%20%2B%20WebAssembly-blue)
![Dépendances](https://img.shields.io/badge/éditeur-sans%20dépendances-brightgreen)
![Statut](https://img.shields.io/badge/consoles-non%20test%C3%A9%20sur%20mat%C3%A9riel-orange)

<img src="docs/title.png" width="31%"> <img src="docs/menu.png" width="31%"> <img src="docs/gameplay2.png" width="31%">

</div>

> ## 🧪 État du projet : testé sur 3DS et Wii, Wii U à confirmer
>
> | Plateforme | État |
> |---|---|
> | Éditeur + aperçu web | ✅ fonctionne, vérifié automatiquement (voir [Ce qui a été vérifié](#-ce-qui-a-été-vérifié)) |
> | **New 3DS** (matériel réel) | ✅ jeu terminé de A à Z |
> | **Wii** (émulateur) | ✅ fonctionne |
> | **Wii U** | ⏳ pas encore confirmé (compilation corrigée, affichage TV + GamePad à vérifier) |
> | **Windows** (`PlatformStudio.bat`) | ✅ fonctionne |
> | Wii sur matériel réel | ⏳ pas encore testé |
>
> Les rapports de bugs et les pull requests sont les bienvenus — voir [Contribuer](#-contribuer).

---

## ✨ Fonctionnalités

| | |
|---|---|
| 🧱 **Éditeur de niveaux 3D** | Plateformes, plateformes mobiles, ressorts, dangers, pièces, ennemis, départ, arrivée, checkpoints. Annuler / rétablir. |
| 🗂️ **Plusieurs niveaux** | Jusqu'à **64 niveaux** par jeu, créés d'un clic sur une tuile, réordonnables. Le menu défile sur l'écran du haut et se pagine (16 par page) sur l'écran tactile de la 3DS. |
| 🎬 **Écran titre + menu** | Logo (n'importe quelle image) + « APPUYEZ SUR START », puis sélection des niveaux avec progression. |
| 🔊 **Sons personnalisés** | Importez MP3 / WAV / OGG pour la musique du titre, de chaque niveau, et pour chaque effet. Sinon : sons synthétisés intégrés. |
| 🎥 **Caméra soignée** | Lissée, collision avec les murs, recentrage automatique, zoom, champ de vision réglable. |
| 🤖 **Personnage importable** | Modèle `.obj` + `.mtl` (jusqu'à 1500 triangles), couleurs du matériau. |
| 🖼️ **Icônes & bannières** | Toutes les tailles générées : 3DS 48×48, Wii 128×48, Wii U 128×128, écrans de démarrage 1280×720 et 854×480. |
| ▶️ **Test instantané** | Le *même* moteur C compilé en WebAssembly tourne dans l'éditeur : ce que vous testez est ce que la console exécutera. |
| 📦 **Export `.html`** | Un fichier unique jouable partout, clavier, manette ou écran tactile. |
| 🪟 **Windows** | Lanceur `PlatformStudio.bat`, aucune installation hormis Python 3. |

<div align="center">
<img src="docs/editor.png" width="90%">
<br><em>L'éditeur : tuiles de niveaux en haut, réglages du jeu (titre, logo, sons) à droite.</em>
</div>

---

## 🆕 Nouveautés
- **Fantôme du meilleur temps** : avec le chronomètre activé, ta meilleure course est enregistrée (20 images par seconde, jusqu'à 150 s) et rejouée sous forme d'un personnage pâle quand tu rejoues le niveau (« FANTOME » en haut à droite). Un fichier `.gho` par niveau est écrit à côté de la sauvegarde (sur la version web, le fantôme dure tant que la page reste ouverte). Il est remplacé à chaque nouveau record.
- **Qualité réglable** : dans le menu pause (aussi sur l'écran tactile 3DS), « Qualité : basse / moyenne / haute » règle le ciel, les nuages, les étoiles et les textures. « Moyenne » est le réglage universel d'origine ; « basse » allège pour les consoles lentes. Le choix est sauvegardé.
- **Vies** : réglage « Vies par niveau » dans l'éditeur (0 = illimitées, comme avant). Chaque chute ou coup fait perdre une vie (coeurs rouges en haut à gauche) ; à zéro, écran « PLUS DE VIES » : on recommence le niveau. La démo utilise 5 vies.
- **Pouvoirs à ramasser** (bouton ⚡ de l'éditeur) : vitesse (8 s), grand saut (10 s), bouclier (absorbe un coup, 20 s) et coeur (+1 vie). Les pouvoirs actifs s'affichent en barres sous les coeurs. Présents dans la démo (niveaux 4, 12, 15, 16).
- **Vos propres personnages (jusqu'à 8) avec squelette automatique** : dans l'éditeur, section « Personnages » → « Ajouter un modèle » (.obj+.mtl+image, .glb/.gltf, .stl, .ply, PNG/JPG). Chaque modèle devient un personnage au choix sur l'écran titre, avec aperçu animé (aussi sur l'écran tactile 3DS). Le moteur place tout seul un squelette : jambes sous la hanche, bras hors du torse, qui se balancent à la marche et se lèvent au saut. Le modèle est colorisé dans l'éditeur (bleu/vert = jambes, orange/rouge = bras) et trois curseurs (hanche, épaule, largeur du torse) permettent d'ajuster. « Remplacer le fichier » remet un autre modèle à la place en gardant les réglages. L'ancien personnage unique des projets existants est repris automatiquement. Les personnages sont enregistrés une seule fois pour tout le jeu (au lieu d'une copie par niveau : mémoire en moins).
- **Choix du personnage** : sur l'écran titre, gauche/droite (ou ◀ ▶ sur l'écran tactile 3DS) change la couleur du héros parmi 9 personnages (Bleu, Rouge, Vert, Jaune, Violet, Rose, Orange, Ninja, Robot), avec un aperçu animé. Le choix est sauvegardé. Les personnages 3D que tu importes s'ajoutent à cette liste (voir ci-dessous).
- **Niveaux dans l'ordre** : le niveau suivant est verrouillé (cadenas) tant que le précédent n'est pas terminé. Case « Niveaux dans l'ordre » dans l'éditeur pour le désactiver.
- **Écran de fin personnalisable** : quand le joueur termine le dernier niveau restant, un écran de remerciements s'affiche (confettis, niveaux, gemmes, temps total). Titre et message se règlent dans l'éditeur (section « Écran de fin », une ligne de texte = une ligne à l'écran).
- **Saut mural** : en l'air contre un mur, on glisse lentement le long de la paroi, et A fait rebondir loin du mur (puis on retrouve le double saut). Aucun nouveau bouton, donc identique sur toutes les consoles. Testé automatiquement.

- **Jusqu'à 64 niveaux** par jeu (au lieu de 16), chacun avec sa propre musique possible. Les anciennes sauvegardes de records sont ignorées (nouveau format).
- **3DS : écran tactile sans zone noire** : le menu du bas est dessiné hors écran puis copié d'un coup, ce qui supprime la zone noire visible quand on se déplace dans le menu.
- **Gemmes « toutes les pièces »** : terminer un niveau en ramassant toutes ses pièces affiche une gemme cyan sur sa tuile du menu (écran du haut et écran tactile 3DS) et un message sur l'écran de victoire. Enregistré dans la sauvegarde (compatible avec les anciennes sauvegardes).
- **Ciel et textures** : ciel en dégradé avec soleil, nuages qui dérivent et parallaxe selon la caméra ; ciel sombre = lune et étoiles. Dessus des plateformes texturé selon leur couleur : damier d'herbe, planches de bois avec joints, dalles de pierre/sable (tuiles ajoutées par le moteur, jusqu'à 60 par image, autour du joueur). Un seul réglage, identique sur toutes les plateformes (14 bandes de ciel, 5 nuages, 60 tuiles max, motifs 4×4), choisi pour rester fluide partout, sans fichier de texture.
- **Compaction automatique des fichiers importés** : les sons sont stockés en µ-law 8 bits (2 fois moins de mémoire et de code généré que le PCM 16 bits) et leur fréquence s'adapte à la durée (22 kHz jusqu'à 90 s, puis 16, 12 et 8 kHz) ; le personnage importé est simplifié, soudé et réécrit en un OBJ minimal de 1500 triangles maximum (textures cuites en couleurs) ; le logo est réduit en bandes de pixels ; icônes et bannières sont recadrées aux tailles exactes de chaque console.
- **Estimation de la mémoire à la compilation** : avant chaque compilation 3DS/Wii/Wii U, le journal affiche la mémoire estimée (moteur + sons + niveaux + personnage + logo) face à un budget prudent par console (3DS 20 Mo, Wii 40 Mo, Wii U 64 Mo). Si c'est trop, il nomme **ce qu'il faut retirer** (par exemple « retirez ou raccourcissez Musique du niveau 7 (3,2 Mo) »). La compilation continue quand même : ce sont des estimations, pas des verrous.
- **Sons sans limite imposée** : plus de durée maximale (avant : 60 s / 3 s), plus de plafond de 4,8 Mo ; l'export avertit seulement si le total dépasse environ 24 Mo (risque de manquer de mémoire sur 3DS/Wii). Musiques importées en 22 kHz mono, effets en 32 kHz.
- **Éditeur remanié** : palette d'objets avec icônes et groupes (terrain, objets, dangers, repères), barre d'actions plus claire (bouton « 3DS (secours) » rangé dans le menu ⋯), icônes sur les boutons, les boutons de compilation et chaque section du panneau de droite, sections du panneau de droite repliables (état mémorisé), liste de niveaux défilante avec compteur.
- **Icônes** : l'icône et la bannière générées par défaut sont redessinées (soleil, nuages, collines, plateforme, pièce, héros à casquette, drapeau).
- **Boss de fin de monde** : objet « Boss » (points de vie et arène réglables) à écraser plusieurs fois ; l'arrivée du niveau ne s'ouvre qu'après sa défaite.
- **Mondes** (« PRAIRIE, 4 » = 4 niveaux) affichés dans le menu, **niveaux bonus** débloqués avec des gemmes (niveaux finis avec toutes les pièces) et **textes d'histoire** avant / après un niveau, réglables dans l'éditeur.
- **Mode 2 joueurs (Wii et Wii U)** : START sur l'écran titre ouvre la configuration : 1) nombre de joueurs, 2) chaque joueur appuie sur A avec SA manette pour se l'attribuer (Wii : Wiimotes 1-4 ou manettes GameCube 1-4 ; Wii U : GamePad ou manettes sans fil), 3) chaque joueur choisit son personnage avec sa propre manette. Ensuite chaque manette ne pilote que son héros. Coopération : caméra partagée qui recule quand ils s'éloignent, vies et pouvoirs communs, l'arrivée compte pour l'équipe ; le joueur le plus éloigné est ramené près de l'autre. Pas de record ni de fantôme à deux.
- **Mode course (2 joueurs)** : dans le menu de configuration, choisis *Coop* ou *Course*. En course, le premier arrivé à l'objectif gagne (« JOUEUR n GAGNE ! ») ; le retardataire n'est pas téléporté et il n'y a ni record ni fantôme.
- **Apparence personnalisable** : le panneau *Apparence du jeu* de l'éditeur change les couleurs des menus (titres, texte, panneaux, boutons, écran tactile…), le dégradé de fond et n'importe quel texte de l'interface (ex. « APPUYEZ SUR START »). Fonctionne sur le web, la 3DS, la Wii et la Wii U. Les textes sont en majuscules sans accents.
- **Bibliothèque de morceaux de niveau** (escalier, pont, zigzag, tuiles fragiles, ressorts, plateforme mobile, lave, tapis, tour, arène de boss…) à poser en un clic dans l'éditeur, et **générateur de niveau aléatoire** (🎲 graine, longueur, difficulté, boss) : chaque niveau généré est toujours faisable avec les sauts du jeu (vérifié par un test sur 900 niveaux).
- **Démo de 17 niveaux** : 4 mondes, 4 boss et un niveau bonus, qui utilise tous les objets du studio (voir plus bas).
- **Menu tactile (3DS)** : l'écran du bas affiche de vrais boutons (jouer, niveaux, pause, reprendre, recommencer, chrono, menu). Le jeu reste jouable aux boutons.
- **Personnages avec textures** : importez un `.obj` + `.mtl` + image (`.png`/`.jpg`), ou un `.glb`/`.gltf` texturé. Le moteur dessine des triangles unis : la texture est « cuite » en couleurs et les zones les plus contrastées sont subdivisées dans la limite de 1500 triangles. Sélectionnez tous les fichiers d'un coup.
- **Clés et portes** : ramassez toutes les clés d'un niveau pour ouvrir ses portes (pastilles de clés dans le HUD).
- **Wii U** : rendu direct dans les tampons (beaucoup plus rapide que pixel par pixel), image aussi sur le GamePad, écran tactile du GamePad utilisable dans les menus.
- **Nouveaux objets** dans l'éditeur : **plateforme fragile** (tremble puis tombe, réapparaît), **tapis d'accélération** (choisissez le cap en degrés), **portails** (deux portails avec le même numéro sont reliés).
- **Chronomètre optionnel** : case « Chronomètre et records » dans l'éditeur (réglage du créateur) ; le joueur peut aussi l'activer/désactiver dans le menu pause (mémorisé sur la carte SD).
- **Effets** : ombre sous le joueur, particules, animation de marche.
- **Menu pause** (START en jeu), **records** par niveau, **sauvegarde** sur la carte SD.
- **Écran « À propos »** sur le titre (SELECT / 1 / MINUS / R selon la plateforme).
- **Import de personnage** : `.obj` (+`.mtl`), `.glb`, `.gltf`, `.stl`, `.ply` ; simplification automatique des modèles trop détaillés.
- **Tests automatiques** : `bash tools/selftest.sh` (et vérification GitHub à chaque modification).

## 🛠️ Dépannage console

- **3DS : plantage au démarrage** : le journal `sdmc:/3ds/hps_log.txt` indique la dernière étape atteinte. Essayez aussi la version « secours » : `make -f Makefile.3ds SOFT=1`.
- **Wii U : `cannot find -lwhb`** : corrigé, le projet n'utilise plus `libwhb` (boucle ProcUI intégrée). Si vous voyez encore ce message, mettez à jour le `Makefile.wiiu`.
- **Wii : `implicit declaration of gettime`** : l'en-tête `ogc/lwp_watchdog.h` est inclus explicitement (nécessaire avec les compilateurs récents).
- Une erreur de compilation ? Ouvrez une issue avec la sortie complète de `make`.

## 🚀 Démarrage rapide

**Windows** : installez [Python 3](https://www.python.org/downloads/) (cochez « Add python.exe to PATH »), puis double-cliquez sur `PlatformStudio.bat`.
**Linux / macOS** :

```bash
git clone https://github.com/Gmo657/homebrew-platformer-studio
cd homebrew-platformer-studio
python3 studio.py        # ouvre l'éditeur sur http://127.0.0.1:8765
```

Rien d'autre n'est nécessaire pour créer et tester des niveaux. Un projet de démonstration complet (`projects/demo`, **17 niveaux**) est fourni :

| Niveau | Thème | Objets mis en avant |
|---|---|---|
| 1 | Premiers pas | plateformes, pièces |
| 2 | Ressorts | ressorts, checkpoint |
| 3 | Gardiens | ennemis |
| 4 | Navettes | plateformes mobiles |
| 5 | Lave | zones dangereuses |
| 6 | Points de passage | checkpoints en série |
| 7 | Sables mouvants | plateformes fragiles |
| 8 | Turbo | tapis d'accélération |
| 9 | Portails | portails liés (îlots isolés) |
| 10 | La clé d'or | clé + porte |
| 11 | Ciel d'hiver | fragiles, tapis, ennemi, ressort |
| 12 | La tour | montée verticale, ressorts |
| 13 | Deux serrures | deux clés, deux portes |
| 14 | Course folle | tapis, fragiles, ennemis, danger |
| 15 | Volcan | lave, navettes, fragiles, ressort |
| 16 | Grand final | tout, y compris clé + porte et portails |

Ils sont générés par `python3 tools/make_demo.py` (écarts de saut vérifiés), puis `python3 tools/export.py demo`. Modifiez-les librement dans l'éditeur.

### Workflow

1. **Construire** un niveau (boutons `+ Plateforme`, `+ Pièce`, `+ Ennemi`, `Départ`, `Arrivée`…).
2. **Ajouter des niveaux** avec la tuile `+`, régler le **titre**, le **logo** et les **sons** dans le panneau de droite.
3. **▶ Ce niveau** teste le niveau ouvert · **▶ Tout le jeu** joue titre → menu → niveaux.
4. **Exporter jeu (.html)** pour partager un jeu jouable dans un navigateur.
5. **Compiler 3DS / Wii / Wii U** (nécessite [devkitPro](https://devkitpro.org/wiki/Getting_Started) : `3ds-dev`, `wii-dev`, `wiiu-dev`) :
   - 3DS → `projects/<nom>/dist/<nom>.3dsx` (+ version « secours » `-secours.3dsx`)
   - Wii → `dist/wii/apps/<nom>/` (`boot.dol`, `meta.xml`, `icon.png`) à copier sur la carte SD
   - Wii U → `<nom>.wuhb` (Aroma) et `<nom>.rpx`

---

## 🔍 Extraits

### Un niveau en JSON (ce que l'éditeur enregistre)

```json
{
  "name": "Demo Plateformes",
  "sky": "#7ec8f0",
  "objects": [
    { "type": "start", "pos": [0, 0, 0] },
    { "type": "box",   "pos": [0, -0.5, 0],  "size": [8, 1, 8], "color": "#5DB04A" },
    { "type": "box",   "pos": [0, -0.5, -8], "size": [3, 1, 3], "color": "#D9A44A" }
  ]
}
```

### Le jeu exporté en texte (lu par le moteur WebAssembly)

```text
title Demo Plateformes
subtitle Un jeu cree avec Homebrew Platformer Studio
@level
name Demo Plateformes
sky 7EC8F0
camera 8.2 24 60 1
start 0 0 0
box 0 -0.5 0 8 1 8 5DB04A
box 0 -0.5 -8 3 1 3 D9A44A
```

Pour les consoles, `tools/export.py` génère à la place du C pur (`runtime/generated/scene_data.c`) : niveaux, logo et sons deviennent des tableaux `static const`, sans analyse de texte à l'exécution.

### Une API graphique minuscule, un backend par console

Le jeu ne parle qu'à ces fonctions ([`runtime/include/ps.h`](runtime/include/ps.h)) :

```c
void gfx_init(const SceneData *sc);   /* initialise le GPU */
void gfx_level(const SceneData *sc);  /* (re)prépare le niveau statique */
void gfx_begin(uint32_t sky, Vec3 eye, Vec3 target, float fovYDeg);
void gfx_draw_static(void);           /* toutes les plateformes fixes, 1 appel GPU */
void gfx_draw_box(Vec3 center, Vec3 size, uint32_t color);
void gfx_draw_mesh(const Mesh *m, Vec3 pos, float yaw);
void gfx_rect(int x, int y, int w, int h, uint32_t color);   /* HUD / menus */
void gfx_end(void);
```

| Backend | Fichier | Technique |
|---|---|---|
| 3DS | `platform/n3ds/gfx_c3d.c` | citro3d (GPU PICA200), shader picasso, **tout le niveau fixe dans un seul tampon de sommets** |
| Wii | `platform/wii/gfx_gx.c` | libogc / GX, **display list** rejouée par le GPU sans passer par le CPU |
| Wii U | `platform/wiiu/main_wiiu.c` | rendu logiciel + OSScreen (prototype ; GX2 à venir) |
| PC / Web | `src/gfx_soft.c` | rasteriseur logiciel, utilisé par l'aperçu et les tests |

### Un moteur audio sans fichier, qui accepte vos fichiers

Les effets sont décrits par quelques voix synthétisées (carré / triangle / bruit) ; un clip importé les remplace :

```c
[SFX_COIN] = { { { 0,    0.07f,  988,  988, 0.20f, 0 },     /* si */
                 { 0.07f, 0.22f, 1319, 1319, 0.20f, 0 } }, 2 },   /* mi aigu */
```

```c
#define CLIP_TITLE  0     /* musique du titre / menu */
#define CLIP_SFX0   1     /* 1..8 : effets (SFX_* + 1) */
#define CLIP_LEVEL0 9     /* 9+i : musique du niveau i */
void audio_set_clip(int slot, const int16_t *data, int n, int rate);
```

### Un écran titre dessiné avec de simples rectangles

Police 5×7 intégrée et logo transformé en bandes de pixels : aucune texture, donc le même code sur toutes les plateformes.

```c
void app_update(App *a, const Input *in, float dt);   /* titre → menu → jeu */
void app_render(App *a);
```

---

## 🎮 Commandes

| | Clavier / souris | Manette (navigateur) | 3DS | Wii | Wii U |
|---|---|---|---|---|---|
| Bouger | ZQSD / WASD / ↑↓ | stick gauche | cercle | stick Nunchuk / Classic / GC | stick gauche |
| Caméra | Q/E, ←→, souris | stick droit | L/R, stick C | croix ←→ (Nunchuk), stick droit | stick droit |
| Zoom | molette, PageUp/Down | | croix ↑↓ | R/L (GC), +/- | ZR/ZL |
| Saut (2× = double saut) | Espace | A | A | A ou Z | A |
| START / valider | Entrée | Start | START | 2 / START (GC) | + |
| Retour | Échap | B | B | B | B |
| Recommencer | R | Retour | SELECT | 1 / Y | − |

Sur téléphone ou tablette (aperçu et export `.html`) : moitié gauche = stick virtuel, bas droite = saut, haut droite = caméra, coin haut-gauche = retour ; toucher une tuile la lance.

---

## 🧠 Architecture

```text
 ┌─────────────── Éditeur (navigateur) ───────────────┐
 │  editor/*.js  WebGL       ps.wasm  (moteur C)       │
 └───────────────┬─────────────────────▲───────────────┘
                 │ scene.json, game.json│ aperçu identique à la console
        ┌────────▼────────┐             │
        │    studio.py    │  serveur local Python (stdlib uniquement)
        └────────┬────────┘
                 │ tools/export.py
     ┌───────────▼───────────┐
     │  runtime/generated/   │  scene_data.c  (niveaux, logo, sons)
     └───────────┬───────────┘
                 │ make
   ┌─────────────┼───────────────┬──────────────┐
   ▼             ▼               ▼              ▼
 3DS .3dsx    Wii boot.dol    Wii U .wuhb    Web / PC
 (citro3d)    (libogc, GX)    (WUT)          (rasteriseur)
```

- `runtime/src/` : moteur commun — physique, ennemis, pièces, caméra, audio, écrans titre/menu.
- `runtime/platform/{n3ds,wii,wiiu,host,web}` : un point d'entrée et un backend graphique/audio par plateforme.
- `editor/` : éditeur WebGL sans bibliothèque, lecteur `play.js`.
- `tools/` : exporteur de niveaux, script de compilation WebAssembly (clang).
- `examples/` : un robot `.obj` + `.mtl` pour tester l'import de personnage.

---

## ✅ Ce qui a été vérifié

- Éditeur : objets, plusieurs niveaux, import de personnage, logo, sons, annuler/rétablir, génération des 6 tailles d'icônes, export `.html`.
- Parcours complet dans un navigateur : titre → menu → niveau → retour au menu, au clavier, au clic et au toucher.
- Mécaniques testées automatiquement : ressort, plateforme mobile, danger, double saut, collision et recentrage de la caméra, lecture des sons personnalisés.
- Rendu **identique octet pour octet** entre la version PC, WebAssembly et les données compilées pour console.
- Code C compilé avec gcc et clang, sans erreur ni comportement indéfini détecté (sanitizers).

## 🚧 Ce qui n'a pas encore été testé

- Exécution sur **Wii U** (le code compile d'après les en-têtes WUT mais n'a pas été confirmé sur console ni sur Cemu) et sur **Wii en matériel réel**.
- La compilation devkitPro sous Windows (le lancement de l'éditeur par `PlatformStudio.bat` fonctionne).
- Outils d'icônes : `smdhtool`, `wuhbtool`, `bannertool`.
- Le son sur console (3DS : nécessite `sdmc:/3ds/dspfirm.cdc` sur matériel réel ; Wii : ASND).

## ⚠️ Limites connues

- **Wii U** : rendu logiciel lent (OSScreen), **pas de son** ; un backend GX2 est à écrire.
- **3DS** : si l'écran reste sans couleur, utilisez la version **« secours »** (`make -f Makefile.3ds SOFT=1`), qui dessine avec le CPU ; l'écran du bas affiche une erreur si le GPU ne démarre pas.
- Pas de textures en jeu (elles sont cuites en couleurs à l'import), personnages limités à 1500 triangles.
- Wii : pas de bannière de chaîne (WAD).
- Les accents sont retirés des noms (la police intégrée est en majuscules sans accents).
- Sons : aucune durée maximale imposée ; au-delà d'environ 24 Mo de sons au total, l'export avertit (risque de manquer de mémoire sur 3DS/Wii).

## 🗺️ Feuille de route

- [ ] Valider les trois consoles sur émulateur puis sur matériel
- [ ] Backend **GX2** pour la Wii U + audio
- [ ] Menu tactile sur l'écran du bas de la 3DS / GamePad Wii U
- [ ] Textures
- [ ] Lecteur Windows natif
- [ ] Découpage du niveau par zones (culling)
- [ ] Rotation des objets, scripts d'objets

---

## 🤝 Contribuer

Le plus utile en ce moment : **essayer sur console ou émulateur et ouvrir une issue** avec le message d'erreur exact (sortie de `make`, écran du bas de la 3DS, journal de l'émulateur). Les pull requests de correction de compilation sont particulièrement bienvenues.

## ⚖️ Légal

Projet indépendant et non officiel, **non affilié à Nintendo**. « Nintendo », « 3DS », « Wii » et « Wii U » sont des marques de leurs propriétaires. L'outil ne contient aucun code ni asset Nintendo ; les bibliothèques de console (libctru, citro3d, libogc, WUT) sont fournies séparément par devkitPro.

Licence [MIT](LICENSE).
