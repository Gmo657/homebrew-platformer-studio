#!/usr/bin/env python3
"""Tests de la compaction : audio µ-law, personnage compact, rapport de mémoire."""
import json, math, os, shutil, sys, tempfile, array
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import export as ex

# µ-law : aller-retour avec une erreur faible (<= ~3 % du signal) et moitié moins d'octets
pcm = [int(20000 * math.sin(i * 0.05)) for i in range(4000)] + [0, 1, -1, 32767, -32768, 100, -100]
mu = ex.mulaw_encode(pcm)
dec = ex.mulaw_decode(mu)
assert len(mu) == len(pcm)
worst = max(abs(a - b) / max(abs(a), 400) for a, b in zip(pcm, dec))
assert worst < 0.05, worst
print("µ-law OK, erreur relative max %.3f, taille /2" % worst)

# personnage compact : même nombre de triangles, forme normalisée
obj = "v 0 0 0\nv 2 0 0\nv 0 4 0\nv 0 0 2\nf 1 2 3\nf 1 3 4\nf 1 2 4\n"
tris, _ = ex.obj_to_tris(obj, "", "-z", 1.0)
small = ex.compact_obj(tris)
t2, _ = ex.obj_to_tris(small, "", "-z", 1.6)
assert len(t2) == len(tris) == 3
ys = [p[3 * k + 1] for p, _ in t2 for k in range(3)]
assert abs(min(ys)) < 1e-3 and abs(max(ys) - 1.6) < 1e-2, (min(ys), max(ys))
print("personnage compact OK")

# rapport de mémoire : conseils quand les sons sont trop gros
d = tempfile.mkdtemp()
try:
    shutil.copytree(os.path.join(ex.ROOT, "projects", "demo"), os.path.join(d, "p"))
    pd = os.path.join(d, "p")
    g = json.load(open(os.path.join(pd, "game.json")))
    os.makedirs(os.path.join(pd, "audio"), exist_ok=True)
    g["audio"] = {}
    for slot, mb in ((0, 9), (10, 7), (12, 4)):                      # 9 + 7 + 4 Mo d'échantillons
        with open(os.path.join(pd, "audio", "%d.pcm" % slot), "wb") as fh:
            fh.write(bytes(mb * 1048576 * 2))
        g["audio"][str(slot)] = {"rate": 16000, "name": "x"}
    json.dump(g, open(os.path.join(pd, "game.json"), "w"))
    lines, over = ex.memory_report(pd, "3ds")
    print("\n".join(lines))
    assert over and "Musique du titre" in lines[1] and "Pour que ça tienne" in lines[1]
    lines, over = ex.memory_report(pd, "wiiu")
    assert not over
    assert ex.memory_report(pd, "host") == ([], False)
finally:
    shutil.rmtree(d)
print("RAPPORT MÉMOIRE OK")
