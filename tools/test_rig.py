#!/usr/bin/env python3
"""Test du squelette automatique : un humanoïde en boîtes (OBJ) est découpé en corps / jambes / bras."""
import os, sys, tempfile, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import export as ex

def box(x0, x1, y0, y1, z0, z1, base):
    v = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
    f = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    return v, [tuple(base + i + 1 for i in q) for q in f]

def humanoid():
    parts = [(-0.18, -0.03, 0, 0.75, -0.1, 0.1), (0.03, 0.18, 0, 0.75, -0.1, 0.1),        # jambes
             (-0.2, 0.2, 0.75, 1.35, -0.12, 0.12),                                          # torse
             (-0.45, -0.22, 0.75, 1.35, -0.08, 0.08), (0.22, 0.45, 0.75, 1.35, -0.08, 0.08),   # bras
             (-0.15, 0.15, 1.35, 1.75, -0.15, 0.15)]                                        # tête
    V, F = [], []
    for p in parts:
        v, f = box(*p, len(V)); V += v; F += f
    lines = ["v %g %g %g" % t for t in V] + ["f %d %d %d %d" % q for q in F]
    return "\n".join(lines) + "\n"

tris, _ = ex.obj_to_tris(humanoid(), "", "-z", 1.6)
parts, hy, sy = ex.rig_parts(tris, **ex.RIG_DEFAULT)
cnt = [parts.count(i) for i in range(5)]
ok = True
def chk(c, m):
    global ok
    if not c:
        print("ECHEC :", m, cnt); ok = False
chk(cnt[1] > 0 and cnt[2] > 0 and cnt[3] > 0 and cnt[4] > 0, "chaque jambe et chaque bras detectes")
chk(cnt[0] > 0, "le corps reste fixe")
chk(abs(cnt[1] - cnt[2]) <= 2 and abs(cnt[3] - cnt[4]) <= 2, "gauche / droite symetriques")
# la tête et le torse ne doivent pas être pris pour des membres
for (p, _), pt in zip(tris, parts):
    cy = (p[1] + p[4] + p[7]) / 3
    if cy > 0.95 * 1.6 * 0.9:
        chk(pt == 0, "la tete est dans le corps")
# export complet : personnage global dans scene_data.c et game.txt
with tempfile.TemporaryDirectory() as d:
    os.makedirs(os.path.join(d, "characters"))
    for fn in ("scene.json",):
        json.dump({"name": "t", "objects": [{"type": "start", "pos": [0, 1, 0]}, {"type": "box", "pos": [0, -0.5, 0], "size": [10, 1, 10]}]}, open(os.path.join(d, fn), "w"))
    t2, _ = ex.obj_to_tris(humanoid(), "", "-z", 1.0)
    open(os.path.join(d, "characters", "c1.obj"), "w").write(ex.compact_obj(t2))
    json.dump({"title": "T", "levels": ["scene.json"], "characters": [{"id": "c1", "name": "Bob", "height": 1.6}]}, open(os.path.join(d, "game.json"), "w"))
    out = os.path.join(d, "out.c")
    ex.export(os.path.join(d, "scene.json"), out)
    c = open(out).read(); g = open(os.path.join(d, "game.txt")).read()
    chk("char0_part" in c and 'game_char_name' in c and "BOB" in c, "personnage emis dans scene_data.c")
    chk("@char" in g and "BOB" in g and g.count("\ntri ") > 20, "personnage emis dans game.txt")
    chk("L0_character" not in c, "plus de copie du personnage par niveau")
if "--project" in sys.argv:                       # projet de démonstration + personnage coloré, pour la comparaison compilé / texte
    import shutil
    d = sys.argv[sys.argv.index("--project") + 1]
    shutil.rmtree(d, ignore_errors=True)
    shutil.copytree(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "projects", "demo"), d)
    os.makedirs(os.path.join(d, "characters"))
    t3 = [(p, 0xE8B070 if (p[1] + p[4] + p[7]) / 3 > 0.78 else (0xC03030 if abs((p[0] + p[3] + p[6]) / 3) > 0.14 else 0x3050C0)) for p, _ in ex.obj_to_tris(humanoid(), "", "-z", 1.0)[0]]
    open(os.path.join(d, "characters", "c1.obj"), "w").write(ex.compact_obj(t3))
    g = json.load(open(os.path.join(d, "game.json"))); g["characters"] = [{"id": "c1", "name": "BOB", "height": 1.6}]
    json.dump(g, open(os.path.join(d, "game.json"), "w"))
    ex.export(os.path.join(d, "scene.json"), os.path.join(d, "scene_data.c"))
print("OK : squelette automatique" if ok else "ECHEC")
sys.exit(0 if ok else 1)
