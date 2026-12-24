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

echo "== écran tactile (boutons touchables sur chaque écran)"
for m in title menu pause win credits play; do PS_UI=/tmp/ui_$m.ppm ./ps_host 3 /tmp/x.ppm 0 "" $m >/dev/null || fail "écran tactile ($m)"; done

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
./ps_host 2 /tmp/m.ppm 0 "" menu | grep -q "niveaux=16" || fail "menu"

cd "$ROOT"
echo "== import de personnages"
python3 tools/make_demo.py >/dev/null || fail "génération de la démo"
python3 tools/test_meshimport.py >/dev/null || fail "import de personnages"

if command -v clang >/dev/null && command -v wasm-ld >/dev/null; then
  echo "== WebAssembly"
  bash tools/build_wasm.sh >/dev/null || fail "build wasm"
fi
echo "TOUS LES TESTS SONT PASSÉS"
