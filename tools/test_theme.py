#!/usr/bin/env python3
"""Thème : un projet avec couleurs, fond et textes personnalisés doit se retrouver à l'écran (version texte, comme le web)
et dans les données compilées des consoles. Nettoie ensuite et ré-exporte la démo."""
import json, os, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
tmp = os.path.join("projects", "_th")
try:
    shutil.rmtree(tmp, ignore_errors=True)
    shutil.copytree(os.path.join("projects", "demo"), tmp)
    p = os.path.join(tmp, "game.json")
    g = json.load(open(p))
    g["theme"] = {"colors": {"0": "FF0000"}, "bgtop": "112233", "bgbot": "334455", "texts": {"PAUSE": "en pause"}}
    json.dump(g, open(p, "w"))
    subprocess.run([sys.executable, "tools/export.py", "_th"], check=True, stdout=subprocess.DEVNULL)
    txt = open(os.path.join(tmp, "game.txt")).read()
    assert "theme 0 FF0000" in txt and "bgtop 112233" in txt and "text PAUSE=EN PAUSE" in txt, "game.txt sans thème"
    c = open("runtime/generated/scene_data.c").read()
    assert "game_theme" in c and "0x1112233" in c, "scene_data.c sans thème"
    os.chdir("runtime")
    subprocess.run(["gcc", "-O1", "-std=gnu11", "-Iinclude", "-DPS_TEXT", '-DPS_SAVE_DIR="/tmp/pst/"', "src/render.c", "src/gfx_soft.c", "src/scene_load.c", "src/audio.c", "src/game.c", "src/app.c",
                    "platform/host/main_host.c", "platform/host/audio_none.c", "src/game_load.c", "-o", "/tmp/ps_theme", "-lm"], check=True)
    subprocess.run(["/tmp/ps_theme", "10", "/tmp/th.ppm", "0", "../projects/_th/game.txt", "title"], check=True, stdout=subprocess.DEVNULL)
    d = open("/tmp/th.ppm", "rb").read()
    w, h = 400, 240
    px = d[len(d) - w * h * 3:]
    top = tuple(px[(2 * w + 5) * 3:(2 * w + 5) * 3 + 3])
    assert top == (0x11, 0x22, 0x33), "fond personnalisé absent : %r" % (top,)
    reds = sum(1 for i in range(0, len(px), 3) if tuple(px[i:i + 3]) == (255, 0, 0))
    assert reds > 100, "couleur d'accent personnalisée absente"
    print("OK : thème appliqué (couleurs, fond, textes)")
finally:
    os.chdir(ROOT)
    shutil.rmtree(tmp, ignore_errors=True)
    subprocess.run([sys.executable, "tools/export.py", "demo"], stdout=subprocess.DEVNULL)
