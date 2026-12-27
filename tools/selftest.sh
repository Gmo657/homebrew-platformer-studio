#!/usr/bin/env bash
# Tests automatiques (PC, sans devkitPro) : bash tools/selftest.sh
# Vérifie : export, compilation PC (avertissements = erreurs), sanitizers, rendu identique données compilées / game.txt,
# écrans titre / menu / jeu / pause / victoire / crédits, import de personnages, WebAssembly (si clang est présent).
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD
SAVE=$(mktemp -d)/; export SAVE
fail() { echo "ÉCHEC : $*" >&2; exit 1; }

echo "== export du projet demo"
python3 tools/export.py demo >/dev/null
test -f projects/demo/game.txt || fail "game.txt absent"

cd runtime
echo "== compilation PC (-Werror)"
make -f Makefile.host clean >/dev/null 2>&1 || true
make -f Makefile.host PS_SAVE_DIR="$SAVE" EXTRA=-Werror >/dev/null || fail "compilation données compilées"
make -f Makefile.host text PS_SAVE_DIR="$SAVE" EXTRA=-Werror >/dev/null || fail "compilation game.txt"

echo "== sanitizers (ASan + UBSan)"
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -std=gnu11 -Iinclude -DPS_SAVE_DIR=\"$SAVE\""
gcc $SAN src/render.c src/gfx_soft.c src/scene_load.c src/audio.c src/game.c src/app.c platform/host/main_host.c platform/host/audio_none.c generated/scene_data.c -o /tmp/ps_san -lm || fail "compilation sanitizers"
for m in play title menu menu1 pause win credits; do /tmp/ps_san 150 /tmp/san_$m.ppm 0 "" $m >/dev/null || fail "sanitizer ($m)"; done

echo "== logique des objets (plateformes fragiles, tapis, portails)"
gcc $SAN tests/test_objects.c src/render.c src/gfx_soft.c src/scene_load.c src/audio.c src/game.c platform/host/audio_none.c -o /tmp/ps_obj -lm || fail "compilation test objets"
/tmp/ps_obj >/dev/null || fail "test objets"

echo "== niveaux dans l'ordre, personnages, écran de fin"
rm -f "$SAVE"/hps_*.sav
gcc $SAN tests/test_app.c src/render.c src/gfx_soft.c src/scene_load.c src/audio.c src/game.c src/app.c platform/host/audio_none.c generated/scene_data.c -o /tmp/ps_app -lm || fail "compilation test appli"
/tmp/ps_app || fail "test appli"

echo "== personnage importé : squelette automatique, identique compilé / game.txt"
python3 ../tools/test_rig.py --project /tmp/rigtest || fail "test squelette"
gcc -O1 -std=gnu11 -Iinclude -DPS_SAVE_DIR=\"$SAVE\" src/render.c src/gfx_soft.c src/scene_load.c src/audio.c src/game.c src/app.c platform/host/main_host.c platform/host/audio_none.c /tmp/rigtest/scene_data.c -o /tmp/ps_rigc -lm || fail "compilation personnage"
for m in skin9 play; do
  rm -f "$SAVE"*.sav; /tmp/ps_rigc 60 /tmp/rc_$m.ppm 0.4 "" $m >/dev/null || fail "personnage ($m)"
  rm -f "$SAVE"*.sav; ./ps_host_text 60 /tmp/rt_$m.ppm 0.4 /tmp/rigtest/game.txt $m >/dev/null || fail "personnage texte ($m)"
  cmp -s /tmp/rc_$m.ppm /tmp/rt_$m.ppm || fail "personnage : rendu différent ($m)"
done

echo "== écran tactile (boutons touchables sur chaque écran)"
for m in title menu pause win credits play story; do PS_UI=/tmp/ui_$m.ppm ./ps_host 3 /tmp/x.ppm 0 "" $m >/dev/null || fail "écran tactile ($m)"; done

echo "== rendu identique : données compilées / game.txt"
for m in play title menu menu1 pause credits; do
  rm -f "$SAVE"*.sav
  ./ps_host 120 /tmp/a_$m.ppm 0 "" $m >/dev/null
  rm -f "$SAVE"*.sav
  ./ps_host_text 120 /tmp/b_$m.ppm 0 ../projects/demo/game.txt $m >/dev/null
  cmp -s /tmp/a_$m.ppm /tmp/b_$m.ppm || fail "rendu différent ($m)"
done

echo "== sauvegarde : le record est relu après redémarrage"
rm -f "$SAVE"*.sav
./ps_host 2 /tmp/w.ppm 0 "" win >/dev/null
ls "$SAVE"*.sav >/dev/null 2>&1 || fail "fichier de sauvegarde non créé"
./ps_host 2 /tmp/m.ppm 0 "" menu | grep -q "niveaux=17" || fail "menu"

cd "$ROOT"
echo "== audio µ-law (clip compact = clip PCM)"
python3 - <<'PY' || fail "génération clip.h"
import math, sys
sys.path.insert(0, "tools")
import export as ex
pcm = [int(18000 * math.sin(i * 0.12)) for i in range(6000)]
mu = ex.mulaw_encode(pcm)
dec = ex.mulaw_decode(mu)
open("/tmp/clip.h", "w").write("#define CLIP_N %d\nstatic const unsigned char CLIP_MU[] = {%s};\nstatic const short CLIP_PCM[] = {%s};\n" % (len(pcm), ",".join(map(str, mu)), ",".join(map(str, dec))))
PY
( cd runtime && gcc -O1 -Wall -Wextra -Werror -std=gnu11 -Iinclude -I/tmp tests/test_audio.c src/audio.c -o /tmp/ps_audio -lm && /tmp/ps_audio ) || fail "audio µ-law"

echo "== générateur de niveau aléatoire + bibliothèque de morceaux (faisabilité)"
if command -v node >/dev/null 2>&1; then node tools/test_pieces.js || fail "générateur de niveaux"; else echo "(node absent : test ignoré)"; fi
if command -v node >/dev/null 2>&1; then node tools/test_i18n.js || fail "traduction de l'éditeur"; fi

echo "== plus de 16 niveaux (40 niveaux, pages du menu tactile)"
rm -rf projects/_big && python3 - <<'PY' || fail "projet 40 niveaux"
import json, shutil
src, dst = "projects/demo", "projects/_big"
shutil.copytree(src, dst)
g = json.load(open(dst + "/game.json")); base = g["levels"][:]; lv = []
for i in range(40):
    fn = "scene.json" if i == 0 else "level%d.json" % (i + 1)
    shutil.copy(src + "/" + base[i % len(base)], dst + "/" + fn); lv.append(fn)
g["levels"] = lv; json.dump(g, open(dst + "/game.json", "w"))
PY
python3 tools/export.py _big >/dev/null || fail "export 40 niveaux"
( cd runtime && make -f Makefile.host clean >/dev/null; make -f Makefile.host PS_SAVE_DIR=/tmp/sv_big/ EXTRA=-Werror >/dev/null && mkdir -p /tmp/sv_big && rm -f /tmp/sv_big/*.sav \
  && ./ps_host 2 /tmp/big.ppm 0 "" menu | grep -q "niveaux=40" && PS_UI=/tmp/ui_big.ppm ./ps_host 2 /tmp/big.ppm 0 "" menu33 >/dev/null ) || fail "menu 40 niveaux"
rm -rf projects/_big; python3 tools/export.py demo >/dev/null
( cd runtime && make -f Makefile.host clean >/dev/null; make -f Makefile.host PS_SAVE_DIR="$SAVE" >/dev/null )

echo "== thème (couleurs, fond, textes)"
python3 tools/test_theme.py || fail "thème personnalisé"

echo "== import de personnages"
python3 tools/make_demo.py >/dev/null || fail "génération de la démo"
python3 tools/test_meshimport.py >/dev/null || fail "import de personnages"
python3 tools/test_compact.py >/dev/null || fail "compaction / rapport mémoire"

if command -v clang >/dev/null && command -v wasm-ld >/dev/null; then
  echo "== WebAssembly"
  bash tools/build_wasm.sh >/dev/null || fail "build wasm"
fi
echo "TOUS LES TESTS SONT PASSÉS"
