#!/usr/bin/env python3
"""Génère le jeu de démonstration : 16 niveaux qui utilisent tous les objets du moteur.
Usage : python3 tools/make_demo.py   (réécrit projects/demo/*.json puis lancez tools/export.py demo)
Les niveaux sont bâtis le long de l'axe -z avec des écarts toujours franchissables (vérifiés par assertions)."""
import json, os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "projects", "demo")
GRASS, STONE, SAND, ICE, ROCK, NIGHT, CANDY, WOOD, SNOW, MINT = (
    "#5DB04A", "#9A9AA8", "#E3C77A", "#E8F4FA", "#6B4A4A", "#4A4A86", "#F2A6C6", "#B98A56", "#F4F8FF", "#7FD6B0")


class Lv:
    def __init__(s, name, sky, dist=8.5, pitch=24):
        s.name, s.sky, s.cam, s.o = name, sky, (dist, pitch), []
        s.x = s.y = s.z = 0.0
        s.last = None

    def add(s, **kw):
        s.o.append(kw)

    def plat(s, w=6, l=6, col=GRASS, dx=0.0):
        s.x += dx
        c = (s.x, s.y, s.z - l / 2)
        s.add(type="box", pos=[c[0], s.y - 0.5, c[2]], size=[w, 1, l], color=col)
        s.z -= l
        s.last = (c, w, l, col)
        return c

    def gap(s, g=2.5, dy=0.0, free=False):
        if not free:                                    # écart franchissable avec un simple saut
            assert g <= 4.2 and dy <= 1.2 and (dy <= 0.4 or g <= 3.4), (s.name, g, dy)
        s.z -= g
        s.y += dy

    def begin(s, w=8, l=8, col=GRASS):
        c = s.plat(w, l, col)
        s.add(type="start", pos=[c[0], c[1], c[2] + l / 4])
        return c

    def goal(s, w=6, l=6, col=GRASS):
        c = s.plat(w, l, col)
        s.add(type="goal", pos=[c[0], c[1], c[2]])
        return c

    def coins(s, c, n=3, along="z", step=1.6, h=1.3, off=0.0):
        for i in range(n):
            d = (i - (n - 1) / 2) * step
            p = [c[0] + (d if along == "x" else off), c[1] + h, c[2] + (d if along == "z" else 0)]
            s.add(type="coin", pos=p)

    def at(s, c, t, dx=0.0, dz=0.0, **kw):
        s.add(type=t, pos=[c[0] + dx, c[1], c[2] + dz], **kw)

    def spring_hop(s, dy=4.5, col=STONE):               # petite plateforme à ressort + plateforme plus haute
        c = s.plat(4, 4, col)
        s.at(c, "spring")
        s.gap(2.4, dy, free=True)
        return c

    def mover_gap(s, G=8.0, axis="z", speed=1.0, col="#8A8AD0"):
        y = s.y - 0.3
        s.add(type="mover", pos=[s.x, y, s.z - G / 2], size=[3, 0.6, 3], color=col, range=[0, 0, G / 2 - 1.5], speed=speed)
        s.z -= G

    def crumbles(s, n=4, col="#C89B5A", step=4.2):
        out, z0 = [], s.z
        for i in range(n):
            c = (s.x, s.y, s.z - 1.5)
            s.add(type="crumble", pos=[c[0], s.y - 0.3, c[2]], size=[3, 0.6, 3], color=col)
            s.z -= step
            out.append(c)
        s.z = z0 - (n - 1) * step - 3                     # bord de la dernière tuile
        return out

    def side(s, key=True, left=False, col=STONE):        # îlot latéral relié par un saut ; clé dessus
        (c, w, l, _) = s.last
        dx = (w / 2 + 2.4 + 2) * (-1 if left else 1)
        s.add(type="box", pos=[c[0] + dx, c[1] - 0.5, c[2]], size=[4, 1, 4], color=col)
        sc = (c[0] + dx, c[1], c[2])
        if key:
            s.add(type="key", pos=[sc[0], sc[1] + 1.2, sc[2]])
        return sc

    def arena(s, w=16, l=16, col=STONE, hp=3):          # arène de boss : l'arrivée (au fond) ne s'ouvre qu'après sa défaite
        c = s.plat(w, l, col)
        s.at(c, "boss", range=[6, 0, 6], hp=hp)
        s.add(type="goal", pos=[c[0], c[1], c[2] - l / 2 + 1.5])
        return c

    def door(s, c, w=3):
        s.add(type="door", pos=[c[0], c[1] + 3, c[2]], size=[w + 0.6, 6, 0.5], color="#D4A82A")

    def json(s, first=None):
        d = dict(first or {})
        d.update(name=s.name, sky=s.sky, objects=s.o, camera={"dist": s.cam[0], "pitch": s.cam[1], "fov": 60, "auto": True})
        return d


def make():
    L = []

    # 1 — premiers pas : plateformes, pièces
    v = Lv("Premiers pas", "#7EC8F0")
    c = v.begin(); v.coins(c, 3, off=0)
    for i in range(4):
        v.gap(2.0); c = v.plat(5, 5, GRASS, dx=(1.5 if i % 2 else -1.5)); v.coins(c, 3)
    v.gap(2.2); v.goal(); L.append(v)

    # 2 — ressorts
    v = Lv("Ressorts", "#9BD7F5")
    v.begin(); c0 = v.spring_hop(4.5); c = v.plat(6, 5, GRASS); v.coins(c, 3)
    v.spring_hop(5.0, STONE); c = v.plat(6, 5, GRASS); v.coins(c, 4)
    v.gap(2.0, 0); c = v.plat(5, 5, SAND); v.at(c, "checkpoint")
    v.spring_hop(5.5, SAND); v.goal(); L.append(v)

    # 3 — ennemis
    v = Lv("Gardiens", "#A9DDF6")
    v.begin()
    for i in range(3):
        v.gap(2.2); c = v.plat(7, 10, GRASS); v.at(c, "enemy", range=[0, 0, 3.0]); v.coins(c, 3, off=2.4)
    v.gap(2.2); c = v.plat(9, 10, STONE); v.at(c, "checkpoint", dz=4.0); v.at(c, "enemy", dx=-2, range=[4, 0, 0]); v.at(c, "enemy", dx=2, dz=-2, range=[-3, 0, 0])
    v.gap(2.2); v.goal(); L.append(v)

    # 4 — plateformes mobiles
    v = Lv("Navettes", "#8FD3F7")
    c = v.begin(6, 6); v.at(c, "power", dx=2, kind=1)        # vitesse
    for i in range(3):
        v.mover_gap(8.0, speed=0.9 + 0.15 * i, col="#8A8AD0"); c = v.plat(5, 4, GRASS); v.coins(c, 2)
    v.gap(2.2); c = v.plat(5, 4, SAND); v.at(c, "checkpoint")
    v.mover_gap(8.0, speed=1.3); v.arena(16, 16, STONE, hp=2); L.append(v)

    # 5 — zone dangereuse
    v = Lv("Lave", "#F4B27A", 9, 26)
    v.begin(8, 6, ROCK)
    for i in range(3):
        v.gap(2.2); c = v.plat(7, 12, ROCK)
        for k in range(2):
            v.at(c, "hazard", dx=(-2 if (i + k) % 2 else 2), dz=(-2.5 if k else 2.5), size=[3, 0.4, 3], color="#D02020")
        v.coins(c, 3, off=(2 if i % 2 else -2))
    v.gap(2.2); c = v.plat(6, 6, STONE); v.at(c, "checkpoint"); v.gap(2.2); v.goal(7, 6, ROCK); L.append(v)

    # 6 — points de passage
    v = Lv("Points de passage", "#7EC8F0")
    v.begin()
    for i in range(3):
        for k in range(3):
            v.gap(2.4 + 0.3 * k); c = v.plat(4.5, 4.5, GRASS, dx=(2 if k == 1 else -1 if k == 2 else 0)); v.coins(c, 2)
        v.gap(2.2); c = v.plat(6, 5, SAND); v.at(c, "checkpoint")
    v.gap(2.2); v.goal(); L.append(v)

    # 7 — plateformes fragiles
    v = Lv("Sables mouvants", "#F7DDA0")
    v.begin(7, 6, SAND); v.gap(1.0)
    for r in range(3):
        for c in v.crumbles(5):
            v.add(type="coin", pos=[c[0], c[1] + 1.2, c[2]])
        v.gap(1.2); c = v.plat(6, 5, SAND)
        if r < 2: v.at(c, "checkpoint")
    v.gap(1.4); v.goal(7, 6, SAND); L.append(v)

    # 8 — tapis d'accélération
    v = Lv("Turbo", "#BDE6FF", 10, 22)
    v.begin(6, 6, STONE)
    c = v.plat(5, 8, STONE); v.at(c, "boost", yaw=0); v.coins(c, 3)
    v.gap(6.0, free=True); c = v.plat(5, 6, STONE); v.coins(c, 2)
    c = v.plat(5, 8, STONE); v.at(c, "boost", yaw=0)
    v.gap(8.0, free=True); c = v.plat(6, 6, MINT); v.at(c, "checkpoint")
    c = v.plat(5, 8, STONE); v.at(c, "boost", yaw=0)
    v.gap(8.0, free=True); v.arena(16, 16, MINT, hp=2); L.append(v)

    # 9 — portails
    v = Lv("Portails", "#3B3F8F", 9, 26)
    v.begin(7, 6, NIGHT); c = v.plat(5, 5, NIGHT); v.at(c, "portal", link=1)
    v.x += 0; v.z -= 20; v.y += 2                       # îlot isolé : seul le portail y mène
    c = v.plat(6, 6, "#6A6AC0"); v.at(c, "portal", link=1, dz=-1); v.coins(c, 3, along="x", off=-1)
    v.gap(2.4); c = v.plat(5, 5, NIGHT); v.at(c, "portal", link=2)
    v.z -= 22; v.y -= 1; v.x += 8
    c = v.plat(6, 6, "#6A6AC0"); v.at(c, "portal", link=2, dz=-1); v.at(c, "checkpoint", dz=1.5)
    v.gap(2.4); v.goal(6, 6, NIGHT); L.append(v)

    # 10 — clé et porte
    v = Lv("La clé d'or", "#9BD7F5")
    v.begin(); v.gap(2.2); c = v.plat(6, 6, GRASS); v.side(True)
    v.gap(2.2); c = v.plat(3, 10, WOOD); v.door((c[0], c[1], c[2]), 3);
    v.gap(2.2); v.goal(); L.append(v)

    # 11 — ciel d'hiver
    v = Lv("Ciel d'hiver", "#BFE3F5", 9, 26)
    v.begin(7, 7, ICE); v.gap(2.4)
    c = v.plat(5, 5, SNOW);
    for c in v.crumbles(3, ICE):
        v.add(type="coin", pos=[c[0], c[1] + 1.2, c[2]])
    v.gap(1.4); c = v.plat(6, 6, SNOW); v.at(c, "checkpoint"); v.at(c, "boost", yaw=0, dz=0)
    v.gap(8.0, free=True); c = v.plat(6, 8, ICE); v.at(c, "enemy", range=[2.5, 0, 0]); v.coins(c, 3)
    v.spring_hop(5.0, SNOW); v.goal(6, 6, SNOW); L.append(v)

    # 12 — la tour
    v = Lv("La tour", "#CFE6FF", 10, 32)
    c = v.begin(6, 6, STONE); v.at(c, "power", dx=2, kind=2)        # grand saut pour monter la tour
    for i in range(6):
        v.gap(2.2, 1.1); c = v.plat(4, 4, STONE if i % 2 else WOOD, dx=(1.8 if i % 2 else -1.8)); v.coins(c, 1)
        if i == 2: v.at(c, "checkpoint")
    v.spring_hop(5.0, SAND); c = v.plat(5, 5, MINT); v.at(c, "checkpoint")
    v.spring_hop(5.0, SAND); v.arena(16, 16, MINT, hp=3); L.append(v)

    # 13 — deux serrures
    v = Lv("Deux serrures", "#8FA8D8")
    v.begin(); v.gap(2.2); c = v.plat(6, 6, STONE); v.side(True, left=False)
    v.gap(2.2); c = v.plat(3, 8, WOOD); v.door(c, 3)
    v.gap(2.2); c = v.plat(6, 6, STONE); v.side(True, left=True); v.at(c, "checkpoint")
    v.gap(2.2); c = v.plat(3, 8, WOOD); v.door(c, 3)
    v.gap(2.2); v.goal(); L.append(v)

    # 14 — course de vitesse
    v = Lv("Course folle", "#FFD9A0", 10, 22)
    v.begin(6, 6, SAND)
    c = v.plat(5, 8, STONE); v.at(c, "boost", yaw=0)
    v.gap(8.0, free=True); c = v.plat(6, 10, SAND); v.at(c, "enemy", range=[2.0, 0, 0]); v.at(c, "checkpoint", dz=4)
    v.gap(2.2)
    for c in v.crumbles(4, "#C89B5A"):
        v.add(type="coin", pos=[c[0], c[1] + 1.2, c[2]])
    v.gap(1.4); c = v.plat(5, 8, STONE); v.at(c, "boost", yaw=0)
    v.gap(8.0, free=True); c = v.plat(6, 6, SAND); v.at(c, "hazard", dx=2, size=[2, 0.4, 3], color="#D02020")
    v.gap(2.2); v.goal(); L.append(v)

    # 15 — volcan
    v = Lv("Volcan", "#F28C5A", 9, 28)
    c = v.begin(8, 6, ROCK); v.at(c, "power", dx=2, kind=3); v.gap(2.2)      # bouclier contre la lave
    c = v.plat(7, 8, ROCK); v.at(c, "hazard", dx=2, size=[3, 0.4, 3], color="#D02020"); v.at(c, "enemy", dx=-1.5, range=[0, 0, 2.5])
    v.mover_gap(8.0, speed=1.1, col="#9A5A5A"); c = v.plat(5, 5, STONE); v.at(c, "checkpoint")
    for c in v.crumbles(4, "#B06A4A"):
        v.add(type="coin", pos=[c[0], c[1] + 1.2, c[2]])
    v.gap(1.4); c = v.plat(7, 10, ROCK)
    v.at(c, "hazard", dx=-2, dz=3, size=[3, 0.4, 3], color="#D02020"); v.at(c, "hazard", dx=2, dz=-3, size=[3, 0.4, 3], color="#D02020")
    v.coins(c, 3, off=0)
    v.spring_hop(5.0, STONE); v.mover_gap(8.0, speed=1.4, col="#9A5A5A"); v.goal(7, 6, ROCK); L.append(v)

    # 16 — grand final : tout y est
    v = Lv("Grand final", "#6FB0F0", 9.5, 26)
    c = v.begin(8, 8, GRASS); v.coins(c, 3, along="x", off=-2); v.at(c, "power", dx=2.5, kind=4)
    v.gap(2.2); c = v.plat(6, 6, STONE); v.at(c, "boost", yaw=0, dz=2)
    v.gap(6.5, free=True); c = v.plat(7, 8, GRASS); v.at(c, "enemy", range=[0, 0, 2.5]); v.at(c, "checkpoint", dz=3)
    v.mover_gap(8.0, speed=1.0); c = v.plat(6, 6, SAND); v.side(True)
    for cc in v.crumbles(3, "#C89B5A"):
        v.add(type="coin", pos=[cc[0], cc[1] + 1.2, cc[2]])
    v.gap(1.4); c = v.plat(7, 8, ROCK); v.at(c, "hazard", dx=2, size=[3, 0.4, 3], color="#D02020"); v.at(c, "portal", link=1, dx=-2, dz=-2)
    v.z -= 18; v.y += 2; c = v.plat(6, 6, "#6A6AC0"); v.at(c, "portal", link=1, dz=1); v.at(c, "checkpoint", dz=-1.5)
    v.spring_hop(5.0, ICE); c = v.plat(5, 6, ICE); v.side(True, left=True)
    v.gap(2.2); c = v.plat(3, 8, WOOD); v.door(c, 3)
    v.gap(2.2); c = v.plat(8, 8, MINT); v.at(c, "boost", yaw=0, dz=2)
    v.gap(8.0, free=True); v.arena(16, 16, MINT, hp=3); L.append(v)

    # 17 — niveau bonus : débloqué avec des gemmes (niveaux terminés avec toutes les pièces)
    v = Lv("Bonus etoiles", "#2A1A5A", 9.0, 26)
    c = v.begin(8, 8, CANDY); v.coins(c, 5, along="x", off=-2)
    for i in range(6):
        v.gap(2.4); c = v.plat(4, 4, CANDY, dx=(2.0 if i % 2 else -2.0)); v.coins(c, 3, along="x", off=0.5)
        if i == 2: v.at(c, "power", dz=-0.8, kind=1)
    v.gap(2.4); v.goal(8, 8, CANDY); L.append(v)
    return L


def main():
    levels = make()
    base = json.load(open(os.path.join(ROOT, "scene.json"), encoding="utf-8"))
    names = []
    for i, lv in enumerate(levels):
        fn = "scene.json" if i == 0 else "level%d.json" % (i + 1)
        d = lv.json(base if i == 0 else None)
        with open(os.path.join(ROOT, fn), "w", encoding="utf-8") as f:
            json.dump(d, f, indent=1, ensure_ascii=False)
        names.append(fn)
    g = json.load(open(os.path.join(ROOT, "game.json"), encoding="utf-8"))
    g["levels"] = names
    g["title"] = "Demo Plateformes"
    g["subtitle"] = "17 niveaux - boss, mondes et bonus"
    g["lives"] = 5
    g["worlds"] = [{"name": "PRAIRIE", "count": 4}, {"name": "DESERT", "count": 4}, {"name": "NEIGE", "count": 4}, {"name": "VOLCAN", "count": 5}]
    fn = lambda n: "scene.json" if n == 1 else "level%d.json" % n
    g["info"] = {
        fn(1): {"intro": "BIENVENUE DANS LA PRAIRIE !|RAMASSEZ TOUTES LES PIECES D'UN NIVEAU POUR GAGNER UNE GEMME."},
        fn(4): {"outro": "BRAVO ! LE GARDIEN DE LA PRAIRIE EST VAINCU."},
        fn(5): {"intro": "LE DESERT : ATTENTION AUX PLATEFORMES FRAGILES !"},
        fn(8): {"outro": "LE SCARABEE GEANT S'EST ECROULE.|LA NEIGE VOUS ATTEND..."},
        fn(12): {"outro": "LE GOLEM DE GLACE A FONDU !|PLUS QU'UN MONDE."},
        fn(16): {"outro": "LE ROI DU VOLCAN EST VAINCU !|UN NIVEAU SECRET S'OUVRE AVEC 6 GEMMES."},
        fn(17): {"bonus": 6, "intro": "NIVEAU SECRET : RAMASSEZ TOUT !"},
    }
    with open(os.path.join(ROOT, "game.json"), "w", encoding="utf-8") as f:
        json.dump(g, f, indent=1, ensure_ascii=False)
    print("OK : %d niveaux" % len(levels))


if __name__ == "__main__":
    main()
