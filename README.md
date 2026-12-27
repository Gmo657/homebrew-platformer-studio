🌐 **English** · [Français](README.fr.md)

<div align="center">

# 🎮 Homebrew Platformer Studio

**Create 3D platform games for Nintendo 3DS, Wii and Wii U — in your browser, with a real C engine behind it.**

WebGL level editor · title screen & level menu · custom sounds · homebrew icons and banners · instant preview

![Licence MIT](https://img.shields.io/badge/licence-MIT-green)
![Plateformes](https://img.shields.io/badge/cibles-3DS%20%7C%20Wii%20%7C%20Wii%20U-red)
![Moteur](https://img.shields.io/badge/moteur-C%20%2B%20WebAssembly-blue)
![Dépendances](https://img.shields.io/badge/éditeur-sans%20dépendances-brightgreen)
![Statut](https://img.shields.io/badge/consoles-non%20test%C3%A9%20sur%20mat%C3%A9riel-orange)

<img src="docs/title.png" width="31%"> <img src="docs/menu.png" width="31%"> <img src="docs/gameplay2.png" width="31%">

</div>

> ## 🧪 Project status: tested on 3DS and Wii, Wii U to be confirmed
>
> | Platform | Status |
> |---|---|
> | Editor + web preview | ✅ works, automatically verified (see [What has been verified](#-what-has-been-verified)) |
> | **New 3DS** (real hardware) | ✅ game completed from start to finish |
> | **Wii** (emulator) | ✅ works |
> | **Wii U** | ⏳ not confirmed yet (build fixed, TV + GamePad display still to be checked) |
> | **Windows** (`PlatformStudio.bat`) | ✅ works |
> | Wii on real hardware | ⏳ not tested yet |
>
> Bug reports and pull requests are welcome — see [Contributing](#-contributing).

---

## ✨ Features

| | |
|---|---|
| 🧱 **3D level editor** | Platforms, moving platforms, springs, hazards, coins, enemies, start, finish, checkpoints. Undo / redo. |
| 🗂️ **Multiple levels** | Up to **64 levels** per game, created with one click on a tile, reorderable. The menu scrolls on the top screen and is paginated (16 per page) on the 3DS touch screen. |
| 🎬 **Title screen + menu** | Logo (any image) + "PRESS START", then level selection with progress. |
| 🔊 **Custom sounds** | Import MP3 / WAV / OGG for the title music, each level's music, and every effect. Otherwise: built-in synthesized sounds. |
| 🎥 **Polished camera** | Smoothed, wall collision, automatic re-centering, zoom, adjustable field of view. |
| 🤖 **Importable character** | `.obj` + `.mtl` model (up to 1500 triangles), material colors. |
| 🖼️ **Icons & banners** | All sizes generated: 3DS 48×48, Wii 128×48, Wii U 128×128, boot screens 1280×720 and 854×480. |
| ▶️ **Instant testing** | The *same* C engine compiled to WebAssembly runs in the editor: what you test is what the console will run. |
| 📦 **`.html` export** | A single file playable anywhere, with keyboard, gamepad or touch screen. |
| 🪟 **Windows** | `PlatformStudio.bat` launcher, nothing to install apart from Python 3. |

<div align="center">
<img src="docs/editor.png" width="90%">
<br><em>The editor: level tiles at the top, game settings (title, logo, sounds) on the right.</em>
</div>

---

## 🆕 What's new
- **Best-time ghost**: with the timer enabled, your best run is recorded (20 frames per second, up to 150 s) and replayed as a pale character when you replay the level ("GHOST" at the top right). One `.gho` file per level is written next to the save file (in the web version, the ghost lasts as long as the page stays open). It is replaced with each new record.
- **Adjustable quality**: in the pause menu (also on the 3DS touch screen), "Quality: low / medium / high" controls the sky, clouds, stars and textures. "Medium" is the original universal setting; "low" lightens the load for slow consoles. The choice is saved.
- **Lives**: "Lives per level" setting in the editor (0 = unlimited, as before). Each fall or hit costs one life (red hearts at the top left); at zero, a "NO LIVES LEFT" screen appears and you restart the level. The demo uses 5 lives.
- **Collectible power-ups** (⚡ button in the editor): speed (8 s), high jump (10 s), shield (absorbs one hit, 20 s) and heart (+1 life). Active power-ups are shown as bars under the hearts. Present in the demo (levels 4, 12, 15, 16).
- **Your own characters (up to 8) with an automatic skeleton**: in the editor, "Characters" section → "Add a model" (.obj+.mtl+image, .glb/.gltf, .stl, .ply, PNG/JPG). Each model becomes a character you can pick on the title screen, with an animated preview (also on the 3DS touch screen). The engine places a skeleton automatically: legs below the hip, arms outside the torso, swinging when walking and raised when jumping. The model is color-coded in the editor (blue/green = legs, orange/red = arms) and three sliders (hip, shoulder, torso width) let you adjust it. "Replace the file" swaps in a different model while keeping the settings. The single character of existing projects is carried over automatically. Characters are stored once for the whole game (instead of one copy per level: less memory).
- **Character selection**: on the title screen, left/right (or ◀ ▶ on the 3DS touch screen) changes the hero's color among 9 characters (Blue, Red, Green, Yellow, Purple, Pink, Orange, Ninja, Robot), with an animated preview. The choice is saved. The 3D characters you import are added to this list (see below).
- **Levels in order**: the next level is locked (padlock) until the previous one is completed. "Levels in order" checkbox in the editor to turn this off.
- **Customizable ending screen**: when the player finishes the last remaining level, a thank-you screen is shown (confetti, levels, gems, total time). Title and message are set in the editor ("Ending screen" section, one line of text = one line on screen).
- **Wall jump**: in the air against a wall, you slide slowly down the surface, and A bounces you away from the wall (then you get your double jump back). No new button, so it is the same on every console. Automatically tested.

- **Up to 64 levels** per game (instead of 16), each with its own optional music. Old record saves are ignored (new format).
- **3DS: touch screen without a black area**: the bottom menu is drawn off-screen and then copied in one go, which removes the black area that was visible when moving around the menu.
- **"All coins" gems**: finishing a level after collecting all its coins shows a cyan gem on its menu tile (top screen and 3DS touch screen) and a message on the victory screen. Stored in the save file (compatible with old saves).
- **Sky and textures**: gradient sky with sun, drifting clouds and parallax following the camera; dark sky = moon and stars. Platform tops are textured according to their color: grass checkerboard, wooden planks with joints, stone/sand slabs (tiles added by the engine, up to 60 per frame, around the player). A single setting, identical on all platforms (14 sky bands, 5 clouds, 60 tiles max, 4×4 patterns), chosen to stay smooth everywhere, with no texture file.
- **Automatic compaction of imported files**: sounds are stored as 8-bit µ-law (half the memory and generated code of 16-bit PCM) and their sample rate adapts to the duration (22 kHz up to 90 s, then 16, 12 and 8 kHz); the imported character is simplified, welded and rewritten as a minimal OBJ of at most 1500 triangles (textures baked into colors); the logo is reduced to strips of pixels; icons and banners are cropped to the exact sizes of each console.
- **Memory estimate at build time**: before each 3DS/Wii/Wii U build, the log shows the estimated memory (engine + sounds + levels + character + logo) against a conservative budget per console (3DS 20 MB, Wii 40 MB, Wii U 64 MB). If it is too much, it names **what to remove** (for example "remove or shorten Level 7 music (3.2 MB)"). The build continues anyway: these are estimates, not locks.
- **No imposed limit on sounds**: no more maximum duration (before: 60 s / 3 s), no more 4.8 MB cap; the export only warns if the total exceeds about 24 MB (risk of running out of memory on 3DS/Wii). Imported music is 22 kHz mono, effects 32 kHz.
- **Revamped editor**: object palette with icons and groups (terrain, objects, hazards, markers), clearer action bar ("3DS (fallback)" button moved into the ⋯ menu), icons on the buttons, the build buttons and each section of the right panel, collapsible right-panel sections (state remembered), scrollable level list with a counter.
- **Icons**: the default generated icon and banner have been redrawn (sun, clouds, hills, platform, coin, hero with a cap, flag).
- **End-of-world boss**: "Boss" object (adjustable hit points and arena) that must be stomped several times; the level's finish only opens after its defeat.
- **Worlds** ("PRAIRIE, 4" = 4 levels) shown in the menu, **bonus levels** unlocked with gems (levels finished with all coins) and **story texts** before / after a level, adjustable in the editor.
- **2-player mode (Wii and Wii U)**: START on the title screen opens the setup: 1) number of players, 2) each player presses A with THEIR controller to claim it (Wii: Wiimotes 1-4 or GameCube controllers 1-4; Wii U: GamePad or wireless controllers), 3) each player picks their character with their own controller. After that, each controller only drives its own hero. Co-op: shared camera that zooms out when they move apart, shared lives and power-ups, the finish counts for the team; the player furthest away is brought back near the other. No record or ghost in 2-player mode.
- **Race mode (2 players)**: in the setup menu, pick *Co-op* or *Race*. In a race, the first player to reach the goal wins (“PLAYER n WINS!”); the trailing player is not teleported and there are no records or ghost.
- **Customizable appearance**: the *Game appearance* panel in the editor changes the menu colors (titles, text, panels, buttons, touch screen…), the menu background gradient and any interface text (e.g. “PRESS START”). Works on web, 3DS, Wii and Wii U. Texts are uppercase without accents.
- **Level piece library** (staircase, bridge, zigzag, fragile tiles, springs, moving platform, lava, conveyor, tower, boss arena…) to drop in with one click in the editor, and a **random level generator** (🎲 seed, length, difficulty, boss): every generated level is always completable with the game's jumps (verified by a test on 900 levels).
- **17-level demo**: 4 worlds, 4 bosses and a bonus level, using every object in the studio (see below).
- **Touch menu (3DS)**: the bottom screen shows real buttons (play, levels, pause, resume, restart, timer, menu). The game remains playable with the buttons.
- **Characters with textures**: import an `.obj` + `.mtl` + image (`.png`/`.jpg`), or a textured `.glb`/`.gltf`. The engine draws solid-color triangles: the texture is "baked" into colors and the highest-contrast areas are subdivided within the 1500-triangle limit. Select all the files at once.
- **Keys and doors**: collect all the keys in a level to open its doors (key indicators in the HUD).
- **Wii U**: direct rendering into the buffers (much faster than pixel by pixel), image also on the GamePad, GamePad touch screen usable in the menus.
- **New objects** in the editor: **fragile platform** (shakes, then falls, respawns), **speed conveyor** (choose the heading in degrees), **portals** (two portals with the same number are linked).
- **Optional timer**: "Timer and records" checkbox in the editor (creator's setting); the player can also turn it on/off in the pause menu (remembered on the SD card).
- **Effects**: shadow under the player, particles, walk animation.
- **Pause menu** (START in game), per-level **records**, **save file** on the SD card.
- **"About" screen** on the title (SELECT / 1 / MINUS / R depending on the platform).
- **Character import**: `.obj` (+`.mtl`), `.glb`, `.gltf`, `.stl`, `.ply`; automatic simplification of overly detailed models.
- **Automated tests**: `bash tools/selftest.sh` (and a GitHub check on every change).

## 🛠️ Console troubleshooting

- **3DS: crash at startup**: the log `sdmc:/3ds/hps_log.txt` shows the last step reached. Also try the "fallback" version: `make -f Makefile.3ds SOFT=1`.
- **Wii U: `cannot find -lwhb`**: fixed, the project no longer uses `libwhb` (built-in ProcUI loop). If you still see this message, update `Makefile.wiiu`.
- **Wii: `implicit declaration of gettime`**: the header `ogc/lwp_watchdog.h` is now explicitly included (required with recent compilers).
- A build error? Open an issue with the full output of `make`.

## 🚀 Quick start

**Windows**: install [Python 3](https://www.python.org/downloads/) (check "Add python.exe to PATH"), then double-click `PlatformStudio.bat`.
**Linux / macOS**:

```bash
git clone https://github.com/Gmo657/homebrew-platformer-studio
cd homebrew-platformer-studio
python3 studio.py        # ouvre l'éditeur sur http://127.0.0.1:8765
```

Nothing else is needed to create and test levels. A complete demo project (`projects/demo`, **17 levels**) is included:

| Level | Theme | Featured objects |
|---|---|---|
| 1 | First steps | platforms, coins |
| 2 | Springs | springs, checkpoint |
| 3 | Guardians | enemies |
| 4 | Shuttles | moving platforms |
| 5 | Lava | hazard zones |
| 6 | Waypoints | checkpoints in a row |
| 7 | Quicksand | fragile platforms |
| 8 | Turbo | speed conveyors |
| 9 | Portals | linked portals (isolated islands) |
| 10 | The golden key | key + door |
| 11 | Winter sky | fragile platforms, conveyors, enemy, spring |
| 12 | The tower | vertical climb, springs |
| 13 | Two locks | two keys, two doors |
| 14 | Crazy run | conveyors, fragile platforms, enemies, hazard |
| 15 | Volcano | lava, shuttles, fragile platforms, spring |
| 16 | Grand finale | everything, including key + door and portals |

They are generated by `python3 tools/make_demo.py` (jump gaps verified), then `python3 tools/export.py demo`. Feel free to edit them in the editor.

### Workflow

1. **Build** a level (buttons `+ Platform`, `+ Coin`, `+ Enemy`, `Start`, `Finish`…).
2. **Add levels** with the `+` tile, set the **title**, the **logo** and the **sounds** in the right panel.
3. **▶ This level** tests the open level · **▶ Whole game** plays title → menu → levels.
4. **Export game (.html)** to share a game playable in a browser.
5. **Build 3DS / Wii / Wii U** (requires [devkitPro](https://devkitpro.org/wiki/Getting_Started): `3ds-dev`, `wii-dev`, `wiiu-dev`):
   - 3DS → `projects/<name>/dist/<name>.3dsx` (+ "fallback" version `-secours.3dsx`)
   - Wii → `dist/wii/apps/<name>/` (`boot.dol`, `meta.xml`, `icon.png`) to copy to the SD card
   - Wii U → `<name>.wuhb` (Aroma) and `<name>.rpx`

---

## 🔍 Snippets

### A level in JSON (what the editor saves)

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

### The exported game as text (read by the WebAssembly engine)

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

For consoles, `tools/export.py` instead generates plain C (`runtime/generated/scene_data.c`): levels, logo and sounds become `static const` arrays, with no text parsing at runtime.

### A tiny graphics API, one backend per console

The game only talks to these functions ([`runtime/include/ps.h`](runtime/include/ps.h)):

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

| Backend | File | Technique |
|---|---|---|
| 3DS | `platform/n3ds/gfx_c3d.c` | citro3d (PICA200 GPU), picasso shader, **the whole static level in a single vertex buffer** |
| Wii | `platform/wii/gfx_gx.c` | libogc / GX, **display list** replayed by the GPU without going through the CPU |
| Wii U | `platform/wiiu/main_wiiu.c` | software rendering + OSScreen (prototype; GX2 coming) |
| PC / Web | `src/gfx_soft.c` | software rasterizer, used by the preview and the tests |

### An audio engine with no files, that accepts your files

Effects are described by a few synthesized voices (square / triangle / noise); an imported clip replaces them:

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

### A title screen drawn with simple rectangles

Built-in 5×7 font and logo turned into strips of pixels: no textures, so the same code on every platform.

```c
void app_update(App *a, const Input *in, float dt);   /* titre → menu → jeu */
void app_render(App *a);
```

---

## 🎮 Controls

| | Keyboard / mouse | Gamepad (browser) | 3DS | Wii | Wii U |
|---|---|---|---|---|---|
| Move | ZQSD / WASD / ↑↓ | left stick | circle pad | Nunchuk / Classic / GC stick | left stick |
| Camera | Q/E, ←→, mouse | right stick | L/R, C-stick | D-pad ←→ (Nunchuk), right stick | right stick |
| Zoom | wheel, PageUp/Down | | D-pad ↑↓ | R/L (GC), +/- | ZR/ZL |
| Jump (2× = double jump) | Space | A | A | A or Z | A |
| START / confirm | Enter | Start | START | 2 / START (GC) | + |
| Back | Esc | B | B | B | B |
| Restart | R | Back | SELECT | 1 / Y | − |

On a phone or tablet (preview and `.html` export): left half = virtual stick, bottom right = jump, top right = camera, top-left corner = back; touching a tile launches it.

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

- `runtime/src/`: shared engine — physics, enemies, coins, camera, audio, title/menu screens.
- `runtime/platform/{n3ds,wii,wiiu,host,web}`: one entry point and one graphics/audio backend per platform.
- `editor/`: library-free WebGL editor, `play.js` player.
- `tools/`: level exporter, WebAssembly build script (clang).
- `examples/`: a robot `.obj` + `.mtl` to test character import.

---

## ✅ What has been verified

- Editor: objects, multiple levels, character import, logo, sounds, undo/redo, generation of the 6 icon sizes, `.html` export.
- Full run-through in a browser: title → menu → level → back to the menu, with keyboard, click and touch.
- Mechanics tested automatically: spring, moving platform, hazard, double jump, camera collision and re-centering, playback of custom sounds.
- Rendering **byte-for-byte identical** between the PC version, WebAssembly and the data compiled for console.
- C code compiled with gcc and clang, with no errors and no undefined behavior detected (sanitizers).

## 🚧 What has not been tested yet

- Running on **Wii U** (the code compiles against the WUT headers but has not been confirmed on a console or on Cemu) and on **Wii on real hardware**.
- devkitPro builds on Windows (launching the editor with `PlatformStudio.bat` works).
- Icon tools: `smdhtool`, `wuhbtool`, `bannertool`.
- Sound on console (3DS: requires `sdmc:/3ds/dspfirm.cdc` on real hardware; Wii: ASND).

## ⚠️ Known limitations

- **Wii U**: slow software rendering (OSScreen), **no sound**; a GX2 backend remains to be written.
- **3DS**: if the screen stays colorless, use the **"fallback"** version (`make -f Makefile.3ds SOFT=1`), which draws with the CPU; the bottom screen shows an error if the GPU fails to start.
- No in-game textures (they are baked into colors at import), characters limited to 1500 triangles.
- Wii: no channel banner (WAD).
- Game texts support French and English (language chosen per game in the editor: "Game language"); the built-in font is uppercase-only without accents, so accents are removed from names.
- Sounds: no maximum duration imposed; beyond about 24 MB of sounds in total, the export warns (risk of running out of memory on 3DS/Wii).

## 🗺️ Roadmap

- [ ] Validate all three consoles on emulator, then on hardware
- [ ] **GX2** backend for the Wii U + audio
- [ ] Touch menu on the 3DS bottom screen / Wii U GamePad
- [ ] Textures
- [ ] Native Windows player
- [ ] Splitting the level into zones (culling)
- [ ] Object rotation, object scripts

---

## 🤝 Contributing

The most helpful thing right now: **try it on a console or emulator and open an issue** with the exact error message (output of `make`, the 3DS bottom screen, the emulator log). Pull requests fixing build problems are especially welcome.

## ⚖️ Legal

Independent, unofficial project, **not affiliated with Nintendo**. "Nintendo", "3DS", "Wii" and "Wii U" are trademarks of their respective owners. The tool contains no Nintendo code or assets; the console libraries (libctru, citro3d, libogc, WUT) are provided separately by devkitPro.

Licence [MIT](LICENSE).
