#!/usr/bin/env python3
"""Convertit projects/<nom>/scene.json en :
   - runtime/generated/scene_data.c  (données compilées dans les jeux 3DS / Wii / Wii U)
   - projects/<nom>/level.txt        (format lu à l'exécution : aperçu web, export HTML)
Le personnage importé (character.obj + character.mtl optionnel) est converti en triangles colorés."""
import array, json, os, re, sys, unicodedata

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAX_TRIS = 1500
MAX_LEVELS = 64
CLIP_SLOTS = 9 + MAX_LEVELS      # titre, 8 effets, puis une musique par niveau
MAX_CLIP_SAMPLES = 1 << 28       # plus de limite pratique : durée libre
WARN_TOTAL_SAMPLES = 12000000    # ~24 Mo de sons : au-delà, risque de manquer de mémoire sur console (simple avertissement)
LOGO_MAX_RUNS = 1400
CLIP_LEVEL0 = 9
LIMITS = {"key": 16, "door": 16, "power": 24, "boss": 2, "crumble": 32, "boost": 32, "portal": 32, "coin": 256, "enemy": 64, "mover": 64, "spring": 64, "hazard": 128, "box": 2048, "checkpoint": 64}


def color(s, default=0x909090):
    try:
        return int(str(s).lstrip("#"), 16) & 0xFFFFFF
    except Exception:
        return default


def f(x):
    return "%.4ff" % float(x)


def v(a, d=(0, 0, 0)):
    a = list(a) if a else list(d)
    a += [0] * (3 - len(a))
    return "{%s,%s,%s}" % (f(a[0]), f(a[1]), f(a[2]))


# ------------------------------------------------------------------ OBJ -> triangles
def parse_mtl(text):
    mats, cur = {}, None
    for line in (text or "").splitlines():
        t = line.split()
        if not t:
            continue
        if t[0] == "newmtl" and len(t) > 1:
            cur = " ".join(t[1:])
        elif t[0] == "Kd" and cur and len(t) >= 4:
            try:
                r, g, b = (max(0.0, min(1.0, float(x))) for x in t[1:4])
                mats[cur] = (int(r * 255) << 16) | (int(g * 255) << 8) | int(b * 255)
            except ValueError:
                pass
    return mats


def _tri_color(tri, mat, mats, vcols):
    if mat in mats:
        return ("m", mat)
    cs = [vcols[i] for i in tri if vcols[i]]
    return ("c", tuple(sum(c[a] for c in cs) / len(cs) for a in range(3))) if cs else ("m", None)


def decimate(verts, vcols, tris, mats, limit):
    """Simplification par regroupement de sommets (grille) : plus fine possible tout en gardant <= limit triangles.
    Chaque triangle garde sa couleur d'origine (matériau ou couleur de sommets)."""
    used = sorted({i for (t, _) in tris for i in t})
    lo = [min(verts[i][a] for i in used) for a in range(3)]
    hi = [max(verts[i][a] for i in used) for a in range(3)]
    size = max(hi[a] - lo[a] for a in range(3)) or 1.0
    colors = [_tri_color(t, m, mats, vcols) for (t, m) in tris]

    def run(res):
        cell = size / res
        key = lambda v: tuple(int((v[a] - lo[a]) / cell) for a in range(3))
        groups = {}
        remap = {}
        for i in used:
            k = key(verts[i])
            g = groups.setdefault(k, [len(groups), [0.0, 0.0, 0.0], 0])
            for a in range(3):
                g[1][a] += verts[i][a]
            g[2] += 1
            remap[i] = g[0]
        nv = [None] * len(groups)
        for g in groups.values():
            nv[g[0]] = tuple(c / g[2] for c in g[1])
        nt, seen = [], set()
        for n, (t, m) in enumerate(tris):
            a, b, c = remap[t[0]], remap[t[1]], remap[t[2]]
            if a == b or b == c or a == c:
                continue
            k = tuple(sorted((a, b, c)))
            if k in seen:                                   # triangle doublon (faces avant/arrière fusionnées)
                continue
            seen.add(k)
            nt.append(((a, b, c), n))
        return nv, nt

    a, b, best = 2, 512, None
    while a <= b:                                           # plus grande résolution qui respecte la limite
        mid = (a + b) // 2
        r = run(mid)
        if len(r[1]) <= limit:
            best, a = r, mid + 1
        else:
            b = mid - 1
    if best is None:
        return verts, vcols, []
    nv, nt = best
    out_tris, out_cols = [], [None] * len(nv)
    fake = {}
    for (t, n) in nt:
        kind, val = colors[n]
        out_tris.append((t, ("\0" + str(n)) if kind == "c" else val))
        if kind == "c":
            fake["\0" + str(n)] = val
    # les couleurs de sommets sont remplacées par un « matériau » par triangle
    mats.update({k: ((int(max(0, min(1, v[0])) * 255) << 16) | (int(max(0, min(1, v[1])) * 255) << 8)
                     | int(max(0, min(1, v[2])) * 255)) for k, v in fake.items()})
    return nv, out_cols, out_tris


def obj_to_tris(obj_text, mtl_text="", facing="-z", height=1.6):
    """Retourne (triangles, avertissement). Triangle = (9 flottants, couleur). Pieds en y=0, face avant vers -Z."""
    mats = parse_mtl(mtl_text)
    verts, vcols, faces, cur = [], [], [], None
    for line in obj_text.splitlines():
        t = line.split()
        if not t:
            continue
        if t[0] == "v" and len(t) >= 4:
            try:
                verts.append(tuple(float(x) for x in t[1:4]))
                vcols.append(tuple(float(x) for x in t[4:7]) if len(t) >= 7 else None)
            except ValueError:
                pass
        elif t[0] == "usemtl" and len(t) > 1:
            cur = " ".join(t[1:])
        elif t[0] == "f" and len(t) >= 4:
            idx = []
            for tok in t[1:]:
                try:
                    i = int(tok.split("/")[0])
                except ValueError:
                    continue
                idx.append(i - 1 if i > 0 else len(verts) + i)
            if len(idx) >= 3 and all(0 <= i < len(verts) for i in idx):
                faces.append((idx, cur))
    if not faces:
        return [], "Le fichier OBJ ne contient aucune face."
    tris = []
    for idx, mat in faces:
        for k in range(1, len(idx) - 1):
            tris.append(((idx[0], idx[k], idx[k + 1]), mat))
    note = None
    if len(tris) > MAX_TRIS:                                         # trop détaillé : simplification automatique
        n0 = len(tris)
        verts, vcols, tris = decimate(verts, vcols, tris, mats, MAX_TRIS)
        note = "Modèle simplifié automatiquement : %d -> %d triangles (limite console %d)." % (n0, len(tris), MAX_TRIS)
        if not tris:
            return [], "Le modèle est trop détaillé et n'a pas pu être simplifié."
    used = sorted({i for (tri, _) in tris for i in tri})
    xs, ys, zs = ([verts[i][a] for i in used] for a in range(3))
    h = max(ys) - min(ys)
    if h < 1e-6:
        return [], "Le modèle est plat (hauteur nulle)."
    s = height / h
    cx, cz, y0 = (min(xs) + max(xs)) / 2, (min(zs) + max(zs)) / 2, min(ys)
    flip = -1.0 if str(facing).lower() in ("+z", "z+") else 1.0       # un modèle orienté vers +Z est tourné de 180°
    out = []
    for tri, mat in tris:
        pts = []
        for i in tri:
            x, y, z = verts[i]
            pts += [round((x - cx) * s * flip, 4), round((y - y0) * s, 4), round((z - cz) * s * flip, 4)]
        if mat in mats:
            col = mats[mat]
        else:
            cs = [vcols[i] for i in tri if vcols[i]]
            if cs:
                r, g, b = (sum(c[a] for c in cs) / len(cs) for a in range(3))
                col = (int(max(0, min(1, r)) * 255) << 16) | (int(max(0, min(1, g)) * 255) << 8) | int(max(0, min(1, b)) * 255)
            else:
                col = 0xB0B0B0
        out.append((pts, col))
    return out, note


def compact_obj(tris):
    """Triangles normalisés (9 flottants + couleur) -> OBJ minimal avec couleurs de sommets (3 décimales)."""
    out, vi = ["# modèle compact (Homebrew Platformer Studio)"], 0
    for pts, col in tris:
        r, g, b = ((col >> 16) & 255) / 255.0, ((col >> 8) & 255) / 255.0, (col & 255) / 255.0
        for k in range(3):
            out.append("v %.3f %.3f %.3f %.3f %.3f %.3f" % (pts[3 * k], pts[3 * k + 1], pts[3 * k + 2], r, g, b))
        out.append("f %d %d %d" % (vi + 1, vi + 2, vi + 3))
        vi += 3
    return "\n".join(out) + "\n"


def load_character(project_dir, sc):
    p = os.path.join(project_dir, "character.obj")
    if not os.path.exists(p):
        return [], None
    with open(p, encoding="utf-8", errors="replace") as fh:
        obj = fh.read()
    mtl = ""
    mp = os.path.join(project_dir, "character.mtl")
    if os.path.exists(mp):
        with open(mp, encoding="utf-8", errors="replace") as fh:
            mtl = fh.read()
    ch = sc.get("character", {}) or {}
    return obj_to_tris(obj, mtl, ch.get("facing", "-z"), float(ch.get("height", 1.6)))


# ------------------------------------------------------------------ niveau
def cam_settings(sc):
    c = sc.get("camera", {}) or {}
    return (float(c.get("dist", 8.2)), float(c.get("pitch", 24)), float(c.get("fov", 60)), 1 if c.get("auto", True) else 0)


def level_text(sc, tris=None):
    """Format texte lu par le moteur à l'exécution (aperçu web, export HTML, lecteurs natifs)."""
    n = lambda a: " ".join("%g" % float(x) for x in (list(a or []) + [0, 0, 0])[:3])
    out = ["name " + fold(sc.get("name", "niveau")), "sky %06X" % color(sc.get("sky"), 0x7EC8F0)]
    d, p, fv, au = cam_settings(sc)
    out.append("camera %g %g %g %d" % (d, p, fv, au))
    for o in sc.get("objects", []):
        t, pos = o.get("type"), o.get("pos", [0, 0, 0])
        if t == "box":
            out.append("box %s %s %06X" % (n(pos), n(o.get("size", [2, 1, 2])), color(o.get("color"))))
        elif t == "hazard":
            out.append("hazard %s %s %06X" % (n(pos), n(o.get("size", [2, 0.5, 2])), color(o.get("color"), 0xD02020)))
        elif t == "mover":
            out.append("mover %s %s %06X %s %g" % (n(pos), n(o.get("size", [3, 1, 3])), color(o.get("color"), 0x8A8AD0),
                                                 n(o.get("range", [4, 0, 0])), float(o.get("speed", 1.0))))
        elif t == "door":
            out.append("door %s %s %06X" % (n(pos), n(o.get("size", [3, 4, 0.5])), color(o.get("color"), 0xD4A82A)))
        elif t == "crumble":
            out.append("crumble %s %s %06X" % (n(pos), n(o.get("size", [3, 0.6, 3])), color(o.get("color"), 0xC89B5A)))
        elif t == "boost":
            out.append("boost %s %g" % (n(pos), float(o.get("yaw", 0))))
        elif t == "boss":
            out.append("boss %s %s %d" % (n(pos), n(o.get("range", [6, 0, 6])), max(1, min(9, int(o.get("hp", 3))))))
        elif t == "power":
            out.append("power %s %d" % (n(pos), max(1, min(4, int(o.get("kind", 1))))))
        elif t == "portal":
            out.append("portal %s %d" % (n(pos), int(o.get("link", 1))))
        elif t == "enemy":
            out.append("enemy %s %s" % (n(pos), n(o.get("range", [2, 0, 0]))))
        elif t in ("coin", "start", "goal", "checkpoint", "spring", "key"):
            out.append("%s %s" % (t, n(pos)))
    for pts, col in tris or []:
        out.append("tri %s %06X" % (" ".join("%g" % x for x in pts), col))
    if sc.get("_bonus"):
        out.append("bonus %d" % sc["_bonus"])
    if sc.get("_intro"):
        out.append("intro " + sc["_intro"])
    if sc.get("_outro"):
        out.append("outro " + sc["_outro"])
    return "\n".join(out) + "\n"


def gen_level(L, sc, pdir, P):
    """Ajoute à L le code C du niveau (symboles préfixés par P) ; retourne (avertissements, triangles du personnage)."""
    objs = sc.get("objects", [])
    warnings = []
    by = lambda t: [o for o in objs if o.get("type") == t]
    boxes, coins, enemies, starts, goals = by("box"), by("coin"), by("enemy"), by("start"), by("goal")
    cps, movers, springs, hazards = by("checkpoint"), by("mover"), by("spring"), by("hazard")
    crumbles, boosts, portals = by("crumble"), by("boost"), by("portal")
    keys, doors = by("key"), by("door")
    powers, bosses = by("power"), by("boss")

    if not starts:
        warnings.append("Aucun point de départ : utilisation de (0, 2, 0).")
    if not goals:
        warnings.append("Aucune arrivée : le niveau ne pourra pas être terminé.")
    if not boxes and not movers:
        warnings.append("Aucune plateforme dans le niveau.")
    for t, lst in (("coin", coins), ("enemy", enemies), ("mover", movers), ("spring", springs), ("hazard", hazards), ("box", boxes), ("checkpoint", cps)):
        if len(lst) > LIMITS[t]:
            warnings.append("Limite dépassée pour « %s » (%d max) : l'excédent est ignoré." % (t, LIMITS[t]))
    for t, lst in (("crumble", crumbles), ("boost", boosts), ("portal", portals)):
        if len(lst) > LIMITS[t]:
            warnings.append("Limite dépassée pour « %s » (%d max) : l'excédent est ignoré." % (t, LIMITS[t]))
    if doors and not keys:
        warnings.append("Il y a des portes mais aucune clé : les portes resteront fermées.")
    for t, lst in (("key", keys), ("door", doors), ("power", powers), ("boss", bosses)):
        if len(lst) > LIMITS[t]:
            warnings.append("Limite dépassée pour « %s » (%d max) : l'excédent est ignoré." % (t, LIMITS[t]))
    links = {}
    for o in portals[:32]:
        links[int(o.get("link", 1))] = links.get(int(o.get("link", 1)), 0) + 1
    for k, cnt in sorted(links.items()):
        if cnt != 2:
            warnings.append("Portail n°%d : %d exemplaire(s) (il en faut exactement 2 avec le même numéro)." % (k, cnt))
    tris = []                                      # les personnages sont globaux au jeu (load_characters)

    start = starts[0]["pos"] if starts else [0, 2, 0]
    def arr(ctype, name, items, fmt, empty):
        L.append("static const %s %s%s[] = {" % (ctype, P, name))
        for it in items:
            L.append("  " + fmt(it) + ",")
        if not items:
            L.append("  " + empty + ",")
        L.append("};")

    arr("SceneBox", "boxes", boxes[:2048], lambda b: "{ %s, %s, 0x%06X }" % (v(b.get("pos")), v(b.get("size"), (2, 1, 2)), color(b.get("color"))), "{ {0,0,0}, {0,0,0}, 0 }")
    arr("SceneBox", "hazards", hazards[:128], lambda b: "{ %s, %s, 0x%06X }" % (v(b.get("pos")), v(b.get("size"), (2, .5, 2)), color(b.get("color"), 0xD02020)), "{ {0,0,0}, {0,0,0}, 0 }")
    arr("SceneMover", "movers", movers[:64], lambda m: "{ %s, %s, %s, %s, 0x%06X }" % (v(m.get("pos")), v(m.get("size"), (3, 1, 3)), v(m.get("range"), (4, 0, 0)), f(m.get("speed", 1.0)), color(m.get("color"), 0x8A8AD0)), "{ {0,0,0}, {0,0,0}, {0,0,0}, 0, 0 }")
    arr("SceneBox", "crumbles", crumbles[:32], lambda b: "{ %s, %s, 0x%06X }" % (v(b.get("pos")), v(b.get("size"), (3, .6, 3)), color(b.get("color"), 0xC89B5A)), "{ {0,0,0}, {0,0,0}, 0 }")
    arr("ScenePoint", "keys", keys[:16], lambda c: "{ %s }" % v(c.get("pos")), "{ {0,0,0} }")
    arr("SceneBox", "doors", doors[:16], lambda b: "{ %s, %s, 0x%06X }" % (v(b.get("pos")), v(b.get("size"), (3, 4, .5)), color(b.get("color"), 0xD4A82A)), "{ {0,0,0}, {0,0,0}, 0 }")
    arr("SceneThing", "boosts", boosts[:32], lambda b: "{ %s, %s, 0 }" % (v(b.get("pos")), f(b.get("yaw", 0))), "{ {0,0,0}, 0, 0 }")
    arr("SceneThing", "portals", portals[:32], lambda b: "{ %s, 0, %d }" % (v(b.get("pos")), int(b.get("link", 1))), "{ {0,0,0}, 0, 0 }")
    arr("SceneThing", "powers", powers[:24], lambda b: "{ %s, 0, %d }" % (v(b.get("pos")), max(1, min(4, int(b.get("kind", 1))))), "{ {0,0,0}, 0, 0 }")
    arr("SceneBoss", "bosses", bosses[:2], lambda b: "{ %s, %s, %d }" % (v(b.get("pos")), v(b.get("range"), (6, 0, 6)), max(1, min(9, int(b.get("hp", 3))))), "{ {0,0,0}, {0,0,0}, 0 }")
    arr("ScenePoint", "coins", coins[:256], lambda c: "{ %s }" % v(c.get("pos")), "{ {0,0,0} }")
    arr("ScenePoint", "springs", springs[:64], lambda c: "{ %s }" % v(c.get("pos")), "{ {0,0,0} }")
    arr("ScenePoint", "checkpoints", cps[:64], lambda c: "{ %s }" % v(c.get("pos")), "{ {0,0,0} }")
    arr("SceneEnemy", "enemies", enemies[:64], lambda e: "{ %s, %s }" % (v(e.get("pos")), v(e.get("range"), (2, 0, 0))), "{ {0,0,0}, {0,0,0} }")
    if tris:
        L.append("static const MeshTri %stris[] = {" % P)
        for pts, col in tris:
            L.append("  { { %s }, 0x%06X }," % (",".join("%.4ff" % x for x in pts), col))
        L.append("};")
        L.append("static const Mesh %scharacter = { %stris, %d };" % (P, P, len(tris)))
    d, p, fv, au = cam_settings(sc)
    L.append("static const SceneData %sscene = {" % P)
    L.append('  .name = "%s", .sky = 0x%06X,' % (str(sc.get("name", "niveau")).replace('"', "'").replace("\\", "/"), color(sc.get("sky"), 0x7EC8F0)))
    L.append("  .start = %s," % v(start))
    L.append("  .hasGoal = %s, .goal = %s," % ("true" if goals else "false", v(goals[0]["pos"] if goals else [0, 0, 0])))
    L.append("  .boxes = " + P + "boxes, .nboxes = %d," % len(boxes[:2048]))
    L.append("  .coins = " + P + "coins, .ncoins = %d," % len(coins[:256]))
    L.append("  .enemies = " + P + "enemies, .nenemies = %d," % len(enemies[:64]))
    L.append("  .checkpoints = " + P + "checkpoints, .ncheckpoints = %d," % len(cps[:64]))
    L.append("  .movers = " + P + "movers, .nmovers = %d," % len(movers[:64]))
    L.append("  .springs = " + P + "springs, .nsprings = %d," % len(springs[:64]))
    L.append("  .hazards = " + P + "hazards, .nhazards = %d," % len(hazards[:128]))
    L.append("  .keys = " + P + "keys, .nkeys = %d," % len(keys[:16]))
    L.append("  .doors = " + P + "doors, .ndoors = %d," % len(doors[:16]))
    L.append("  .powers = " + P + "powers, .npowers = %d," % len(powers[:24]))
    L.append("  .bosses = " + P + "bosses, .nbosses = %d, .bonusGems = %d," % (len(bosses[:2]), int(sc.get("_bonus", 0))))
    L.append('  .intro = "%s", .outro = "%s",' % (sc.get("_intro", ""), sc.get("_outro", "")))
    L.append("  .crumbles = " + P + "crumbles, .ncrumbles = %d," % len(crumbles[:32]))
    L.append("  .boosts = " + P + "boosts, .nboosts = %d," % len(boosts[:32]))
    L.append("  .portals = " + P + "portals, .nportals = %d," % len(portals[:32]))
    L.append("  .character = %s," % ("&" + P + "character" if tris else "0"))
    L.append("  .camDist = %s, .camPitch = %s, .camFov = %s, .camAuto = %s," % (f(d), f(p), f(fv), "true" if au else "false"))
    L.append("};")
    return warnings, tris



def fold(t, n=60):
    """Texte ASCII majuscule sûr pour la police intégrée (accents retirés)."""
    t = unicodedata.normalize("NFKD", str(t or "")).encode("ascii", "ignore").decode()
    return " ".join(t.replace("\n", " ").replace('"', "'").replace("\\", "/").split())[:n]


CHAR_MAX = 8
RIG_DEFAULT = {"hip": 0.46, "shoulder": 0.72, "torso": 0.16}


def clean_characters(raw, pdir, levels):
    """Liste des personnages du jeu : [{id, name, facing, height, hip, shoulder, torso}].
    Ancien format : un seul character.obj à la racine du projet (réglages dans scene.json) -> personnage « legacy »."""
    out = []
    if isinstance(raw, list):
        for c in raw[:CHAR_MAX]:
            if not isinstance(c, dict) or not re.fullmatch(r"[A-Za-z0-9_-]{1,16}", str(c.get("id", ""))):
                continue
            num = lambda k, d, lo, hi: max(lo, min(hi, float(c.get(k, d) if isinstance(c.get(k, d), (int, float)) else d)))
            out.append({"id": str(c["id"]), "name": fold(c.get("name") or "PERSO", 14).upper() or "PERSO",
                        "facing": "+z" if str(c.get("facing", "-z")).lower() in ("+z", "z+") else "-z",
                        "height": num("height", 1.6, 0.5, 3.0), "hip": num("hip", RIG_DEFAULT["hip"], 0.2, 0.7),
                        "shoulder": num("shoulder", RIG_DEFAULT["shoulder"], 0.4, 0.95), "torso": num("torso", RIG_DEFAULT["torso"], 0.03, 0.45)})
    elif os.path.exists(os.path.join(pdir, "character.obj")):
        facing, height = "-z", 1.6
        try:
            with open(os.path.join(pdir, levels[0]), encoding="utf-8") as fh:
                ch = json.load(fh).get("character") or {}
            facing, height = ch.get("facing", "-z"), float(ch.get("height", 1.6))
        except (OSError, ValueError, TypeError):
            pass
        out.append(dict({"id": "legacy", "name": "PERSO", "facing": facing, "height": max(0.5, min(3.0, height))}, **RIG_DEFAULT))
    return out


def char_file(pdir, cid):
    return os.path.join(pdir, "character.obj" if cid == "legacy" else os.path.join("characters", cid + ".obj"))


def rig_parts(tris, hip=0.46, shoulder=0.72, torso=0.16):
    """Squelette automatique : numéro de partie par triangle (0 corps, 1/2 jambe G/D, 3/4 bras G/D).
    Jambes : sous la hanche. Bras : hors du torse (|x| > torso x hauteur), entre la hanche et l'épaule.
    Retourne (parties, hauteur de hanche, hauteur d'épaule) en mètres."""
    H = max((max(p[1], p[4], p[7]) for p, _ in tris), default=1.0) or 1.0
    parts = []
    for p, _ in tris:
        cx, cy = (p[0] + p[3] + p[6]) / 3.0, (p[1] + p[4] + p[7]) / 3.0
        left = cx < 0
        if abs(cx) > torso * H and 0.8 * hip * H <= cy <= (shoulder + 0.04) * H:
            parts.append(3 if left else 4)
        elif cy < hip * H:
            parts.append(1 if left else 2)
        else:
            parts.append(0)
    return parts, hip * H, shoulder * H


def load_characters(pdir, game):
    """[{id, name, tris, parts, hipY, shoulderY}] pour les personnages importables du jeu."""
    out = []
    for ch in game.get("characters", []):
        p = char_file(pdir, ch["id"])
        if not os.path.exists(p):
            continue
        with open(p, encoding="utf-8", errors="replace") as fh:
            tris, _ = obj_to_tris(fh.read(), "", ch["facing"], ch["height"])
        if not tris:
            continue
        parts, hy, sy = rig_parts(tris, ch["hip"], ch["shoulder"], ch["torso"])
        out.append(dict(ch, tris=tris, parts=parts, hipY=hy, shoulderY=sy))
    return out


def clean_story(t):
    """Texte d'histoire : lignes séparées par « | » (les retours à la ligne de l'éditeur deviennent des « | »)."""
    return fold(str(t or "").replace("\r", "").replace("\n", "|"), 190)


def apply_info(sc, game, fn):
    """Réglages de niveau de game.json (bonus, textes) -> champs lus par level_text / gen_level."""
    inf = game.get("info", {}).get(fn, {})
    sc["_bonus"], sc["_intro"], sc["_outro"] = inf.get("bonus", 0), inf.get("intro", ""), inf.get("outro", "")


THEME_ROLES = 12
THEME_ALLOWED = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .:!?'/+,()<>*-")


def clean_theme(t):
    """Apparence : couleurs par rôle, fond en dégradé, textes remplacés (clé = texte français d'origine)."""
    out = {"colors": {}, "bgtop": "", "bgbot": "", "texts": {}}
    if not isinstance(t, dict):
        return out
    hexre = re.compile(r"#?([0-9A-Fa-f]{6})")
    for k, v in (t.get("colors") or {}).items():
        m = hexre.fullmatch(str(v))
        if str(k).isdigit() and 0 <= int(k) < THEME_ROLES and m:
            out["colors"][str(int(k))] = m.group(1).upper()
    for key in ("bgtop", "bgbot"):
        m = hexre.fullmatch(str(t.get(key) or ""))
        out[key] = m.group(1).upper() if m else ""
    for k, v in (t.get("texts") or {}).items():
        kk = "".join(c for c in str(k).upper() if c in THEME_ALLOWED)[:40]
        vv = "".join(c for c in fold(str(v), 40).upper() if c in THEME_ALLOWED)[:40]
        if kk and vv and len(out["texts"]) < 48:
            out["texts"][kk] = vv
    return out


def load_game(pdir):
    """game.json (titre, logo, niveaux, sons) ; valeurs par défaut si absent."""
    g = {}
    gp = os.path.join(pdir, "game.json")
    if os.path.exists(gp):
        with open(gp, encoding="utf-8") as fh:
            g = json.load(fh)
    levels = [x for x in g.get("levels", []) if re.fullmatch(r"[A-Za-z0-9_-]+\.json", str(x))] or ["scene.json"]
    chars = clean_characters(g.get("characters"), pdir, levels)
    return {"title": g.get("title", ""), "subtitle": g.get("subtitle", ""), "timer": bool(g.get("timer", True)), "ordered": bool(g.get("ordered", True)), "lang": "en" if g.get("lang") == "en" else "fr", "theme": clean_theme(g.get("theme")), "lives": max(0, min(9, int(g.get("lives", 0) or 0))),
            "worlds": [{"name": fold(w.get("name"), 15).upper() or "MONDE", "count": max(1, min(64, int(w.get("count", 1) or 1)))}
                       for w in (g.get("worlds") or [])[:8] if isinstance(w, dict)],
            "info": {str(k): {"bonus": max(0, min(64, int(v.get("bonus", 0) or 0))), "intro": clean_story(v.get("intro")), "outro": clean_story(v.get("outro"))}
                     for k, v in (g.get("info") or {}).items() if isinstance(v, dict)},
            "endtitle": fold(g.get("endtitle") or "FELICITATIONS !", 40), "endtext": fold(str(g.get("endtext") or "VOUS AVEZ TERMINE TOUS LES NIVEAUX.|MERCI D'AVOIR JOUE !").replace("\r", "").replace("\n", "|"), 250), "levels": levels[:MAX_LEVELS], "characters": chars,
            "logo": g.get("logo") or None, "audio": g.get("audio") or {}}


def mulaw_encode(arr):
    """PCM 16 bits -> µ-law 8 bits (G.711) : 2x plus compact, accès direct conservé."""
    out = bytearray(len(arr))
    for i, v in enumerate(arr):
        sign = 0x80 if v < 0 else 0
        m = min(abs(v), 32635) + 0x84
        e = max(0, m.bit_length() - 8)
        out[i] = ~(sign | (e << 4) | ((m >> (e + 3)) & 15)) & 255
    return bytes(out)


def mulaw_decode(b):
    res = []
    for u in b:
        v = ~u & 255
        e, m = (v >> 4) & 7, v & 15
        mag = (((m << 3) + 0x84) << e) - 0x84
        res.append(-mag if v & 0x80 else mag)
    return res


def read_clips(pdir, game, warnings):
    """Sons personnalisés : audio/<slot>.pcm (int16 LE mono) + fréquence dans game.json. Retourne {slot: (rate, samples)}."""
    clips, total = {}, 0
    for key, meta in sorted(game["audio"].items(), key=lambda kv: int(kv[0]) if str(kv[0]).isdigit() else 99):
        if not str(key).isdigit() or int(key) >= CLIP_SLOTS:
            continue
        path = os.path.join(pdir, "audio", "%d.pcm" % int(key))
        if not os.path.exists(path):
            continue
        with open(path, "rb") as fh:
            raw = fh.read()
        arr = array.array("h")
        arr.frombytes(raw[: len(raw) // 2 * 2])
        if sys.byteorder == "big":
            arr.byteswap()
        total += len(arr)
        clips[int(key)] = (int(meta.get("rate", 32000)), arr)
    if total > WARN_TOTAL_SAMPLES:
        warnings.append("Sons : %.0f Mo au total. Sur console (3DS/Wii surtout) cela peut manquer de mémoire ; "
                        "si le jeu plante au démarrage, raccourcissez ou retirez des musiques." % (total * 2 / 1048576.0))
    return clips


def theme_lines(t):
    L = ["theme %s %s" % (k, v) for k, v in sorted(t["colors"].items(), key=lambda kv: int(kv[0]))]
    if t["bgtop"] and t["bgbot"]:
        L += ["bgtop " + t["bgtop"], "bgbot " + t["bgbot"]]
    L += ["text %s=%s" % (k, v) for k, v in t["texts"].items()]
    return L


def theme_c(t):
    """Données du thème pour les consoles (generated/scene_data.c)."""
    cols = [("0x%X" % (0x1000000 | int(t["colors"][str(i)], 16))) if str(i) in t["colors"] else "0" for i in range(THEME_ROLES)]
    bg = (t["bgtop"] and t["bgbot"])
    tk = ", ".join('"%s"' % k for k in t["texts"]) or "0"
    tv = ", ".join('"%s"' % v for v in t["texts"].values()) or "0"
    return ('static const GameTheme theme = { { %s }, %s, %s, %d, { %s }, { %s } };\n'
            'const GameTheme *game_theme(void) { return &theme; }') % (", ".join(cols), ("0x%X" % (0x1000000 | int(t["bgtop"], 16))) if bg else "0",
                                                                      ("0x%X" % (0x1000000 | int(t["bgbot"], 16))) if bg else "0", len(t["texts"]), tk, tv)


def game_text(game, level_texts, chars=()):
    out = ["title " + fold(game["title"] or "JEU", 40), "subtitle " + fold(game["subtitle"], 80), "timer %d" % (1 if game["timer"] else 0),
           "ordered %d" % (1 if game["ordered"] else 0), "lives %d" % game["lives"], "lang " + game["lang"],
           *["world %d %s" % (w["count"], w["name"]) for w in game["worlds"]], "endtitle " + game["endtitle"], "endtext " + game["endtext"], *theme_lines(game["theme"])]
    lg = game["logo"]
    if lg and lg.get("runs"):
        out.append("logo %d %d" % (int(lg["w"]), int(lg["h"])))
        for x, y, w, c in lg["runs"][:LOGO_MAX_RUNS]:
            out.append("run %d %d %d %06X" % (int(x), int(y), int(w), color(c)))
    for t in level_texts:
        out.append("@level")
        out.append(t.rstrip("\n"))
    for c in chars:                                   # personnages importés : triangles + numéro de partie du squelette
        out.append("@char %d %d %s" % (round(c["hipY"] * 1000), round(c["shoulderY"] * 1000), c["name"]))
        for (pts, col), part in zip(c["tris"], c["parts"]):
            out.append("tri %s %06X %d" % (" ".join("%g" % x for x in pts), col, part))
    return "\n".join(out) + "\n"


def build_game_text(pdir):
    """game.txt en mémoire (pour l'aperçu web et l'export HTML), sans écrire de fichier."""
    game = load_game(pdir)
    texts, first = [], {}
    for i, fn in enumerate(game["levels"]):
        with open(os.path.join(pdir, fn), encoding="utf-8") as fh:
            sc = json.load(fh)
        if i == 0:
            first = dict(sc.get("meta") or {}, name=sc.get("name"))
        sc["name"] = fold(sc.get("name") or ("Niveau %d" % (i + 1)), 28) or ("Niveau %d" % (i + 1))
        apply_info(sc, game, fn)
        texts.append(level_text(sc))
    if not game["title"]:
        game["title"] = first.get("title") or first.get("name") or "Mon jeu"
    return game_text(game, texts, load_characters(pdir, game))


def export(scene_path, out_path):
    """Exporte tout le jeu du dossier de scene_path : scene_data.c (consoles), game.txt (web), level.txt (niveau 1)."""
    pdir = os.path.dirname(scene_path)
    game = load_game(pdir)
    warnings = []
    L = ['#include "ps.h"', "/* Fichier généré par tools/export.py - ne pas modifier */", ""]
    texts, names = [], []
    first_meta = {}
    for i, fn in enumerate(game["levels"]):
        with open(os.path.join(pdir, fn), encoding="utf-8") as fh:
            sc = json.load(fh)
        if i == 0:
            first_meta = dict(sc.get("meta") or {}, name=sc.get("name"))
        sc["name"] = fold(sc.get("name") or ("Niveau %d" % (i + 1)), 28) or ("Niveau %d" % (i + 1))
        apply_info(sc, game, fn)
        w, tris = gen_level(L, sc, pdir, "L%d_" % i)
        warnings += ["Niveau %d : %s" % (i + 1, x) for x in w]
        texts.append(level_text(sc))
    if not game["title"]:
        game["title"] = first_meta.get("title") or first_meta.get("name") or "Mon jeu"
    L.append("static const SceneData *const g_levels[] = {")
    for i in range(len(game["levels"])):
        L.append("  &L%d_scene," % i)
    L.append("};")
    lg = game["logo"] if game["logo"] and game["logo"].get("runs") else None
    if lg:
        L.append("static const LogoRun logo_runs[] = {")
        for x, y, w, c in lg["runs"][:LOGO_MAX_RUNS]:
            L.append("  { %d, %d, %d, 0x%06X }," % (int(x), int(y), int(w), color(c)))
        L.append("};")
    L.append('static const GameMeta meta = { "%s", "%s", %d, %d, %s, %d, %s, %s, "%s", "%s", %d, %d, { %s }, { %s }, %d };' % (
        fold(game["title"] or "JEU", 40), fold(game["subtitle"], 80), int(lg["w"]) if lg else 0, int(lg["h"]) if lg else 0,
        "logo_runs" if lg else "0", len(lg["runs"][:LOGO_MAX_RUNS]) if lg else 0, "true" if game["timer"] else "false",
        "true" if game["ordered"] else "false", game["endtitle"], game["endtext"], game["lives"], len(game["worlds"]),
        ", ".join('"%s"' % w["name"] for w in game["worlds"]) or "0", ", ".join(str(w["count"]) for w in game["worlds"]) or "0", 1 if game["lang"] == "en" else 0))
    chs = load_characters(pdir, game)
    for i, c in enumerate(chs):
        L.append("static const MeshTri char%d_tris[] = {" % i)
        for pts, col in c["tris"]:
            L.append("  { { %s }, 0x%06X }," % (",".join("%.4ff" % x for x in pts), col))
        L.append("};")
        L.append("static const unsigned char char%d_part[] = { %s };" % (i, ",".join(str(x) for x in c["parts"])))
        L.append("static const Mesh char%d = { char%d_tris, %d, char%d_part, %.4ff, %.4ff };" % (i, i, len(c["tris"]), i, c["hipY"], c["shoulderY"]))
    L.append("static const Mesh *const g_chars[] = { %s0 };" % "".join("&char%d, " % i for i in range(len(chs))))
    L.append("static const char *const g_char_names[] = { %s0 };" % "".join('"%s", ' % c["name"] for c in chs))
    L.append("int game_char_count(void) { return %d; }" % len(chs))
    L.append("const char *game_char_name(int i) { return (i >= 0 && i < %d) ? g_char_names[i] : \"\"; }" % len(chs))
    L.append("const Mesh *game_char_mesh(int i) { return (i >= 0 && i < %d) ? g_chars[i] : 0; }" % len(chs))
    clips = read_clips(pdir, game, warnings)
    for slot, (rate, arr) in clips.items():
        L.append("static const uint8_t clip_%d[] = {" % slot)        # µ-law 8 bits
        mu = mulaw_encode(arr)
        for k in range(0, len(mu), 32):
            L.append(" " + ",".join(str(x) for x in mu[k:k + 32]) + ",")
        L.append("};")
    L.append("int level_count(void) { return %d; }" % len(game["levels"]))
    L.append("const SceneData *level_open(int i) { return (i >= 0 && i < %d) ? g_levels[i] : 0; }" % len(game["levels"]))
    L.append("const GameMeta *game_meta(void) { return &meta; }")
    L.append(theme_c(game["theme"]))
    L.append("void game_audio_setup(void) {")
    for slot, (rate, arr) in clips.items():
        L.append("  audio_set_clip_mu(%d, clip_%d, %d, %d);" % (slot, slot, len(arr), rate))
    L.append("}")
    with open(os.path.join(pdir, "level.txt"), "w", encoding="utf-8") as fh:
        fh.write(texts[0])
    with open(os.path.join(pdir, "game.txt"), "w", encoding="utf-8") as fh:
        fh.write(game_text(game, texts, chs))
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(L) + "\n")
    return warnings


if __name__ == "__main__":
    proj = sys.argv[1] if len(sys.argv) > 1 else "demo"
    scene = os.path.join(ROOT, "projects", proj, "scene.json")
    out = os.path.join(ROOT, "runtime", "generated", "scene_data.c")
    for w in export(scene, out):
        print("Avertissement :", w)
    print("Export OK ->", out)


# ------------------------------------------------------------------ estimation de la mémoire
SLOT_NAMES = {0: "Musique du titre / menu", 1: "Effet : Saut", 2: "Effet : Double saut", 3: "Effet : Pièce",
              4: "Effet : Écrasement d'ennemi", 5: "Effet : Ressort", 6: "Effet : Chute / mort", 7: "Effet : Checkpoint", 8: "Effet : Victoire"}
# budget prudent de données (Mo) avant risque de manquer de mémoire, par console
MEM_BUDGET = {"3ds": ("Nintendo 3DS", 20), "3dssoft": ("Nintendo 3DS (secours)", 20), "wii": ("Wii", 40), "wiiu": ("Wii U", 64)}
ENGINE_BASE_MB = 6.0


def memory_report(pdir, target):
    """Estime la mémoire des données du jeu pour une console. Retourne (lignes de texte, depasse: bool)."""
    if target not in MEM_BUDGET:
        return [], False
    cname, budget = MEM_BUDGET[target]
    game = load_game(pdir)
    items = []                                              # (libellé, octets, catégorie)
    for key, meta in game["audio"].items():
        if not str(key).isdigit():
            continue
        path = os.path.join(pdir, "audio", "%d.pcm" % int(key))
        if os.path.exists(path) and int(key) < CLIP_SLOTS:
            k = int(key)
            label = SLOT_NAMES.get(k, "Musique du niveau %d" % (k - CLIP_LEVEL0 + 1))
            items.append((label, os.path.getsize(path) // 2, "son"))        # µ-law : 1 octet par échantillon
    nobj = 0
    for fn in game["levels"]:
        try:
            with open(os.path.join(pdir, fn), encoding="utf-8") as fh:
                nobj += len(json.load(fh).get("objects", []))
        except (OSError, ValueError):
            pass
    items.append(("Niveaux (%d niveaux, %d objets)" % (len(game["levels"]), nobj), nobj * 28 + len(game["levels"]) * 1024, "niveaux"))
    try:
        chs = load_characters(pdir, game)
        if chs:
            nt = sum(len(c["tris"]) for c in chs)
            items.append(("Personnages (%d, %d triangles)" % (len(chs), nt), nt * 49 * 2, "personnage"))
    except Exception:
        pass
    lg = game.get("logo")
    if lg and lg.get("runs"):
        items.append(("Logo du titre", len(lg["runs"][:LOGO_MAX_RUNS]) * 16, "logo"))
    mb = lambda b: b / 1048576.0
    total = ENGINE_BASE_MB + sum(mb(b) for _, b, _ in items)
    lines = ["Mémoire estimée pour %s : %.1f Mo sur %d Mo de budget prudent (moteur ~%.0f Mo + données)." % (cname, total, budget, ENGINE_BASE_MB)]
    over = total > budget
    if total > budget * 0.8:
        lines[0] += " ⚠ " + ("TROP ÉLEVÉ" if over else "proche de la limite")
        target_mb = budget * 0.75
        need = total - target_mb
        adv, saved = [], 0.0
        for label, b, cat in sorted(items, key=lambda x: -x[1]):
            if saved >= need:
                break
            if b < 256 * 1024:
                break
            if cat == "son":
                adv.append("retirez ou raccourcissez « %s » (%.1f Mo)" % (label, mb(b)))
            elif cat == "personnage":
                adv.append("simplifiez ou retirez le personnage importé (%.1f Mo)" % mb(b))
            elif cat == "niveaux":
                adv.append("réduisez le nombre de niveaux ou d'objets (%.1f Mo)" % mb(b))
            else:
                adv.append("retirez le logo (%.1f Mo)" % mb(b))
            saved += mb(b)
        if adv:
            lines.append("Pour que ça tienne en mémoire : " + " ; ".join(adv) + ". Gain estimé : %.1f Mo." % saved)
        else:
            lines.append("Aucun élément ne se détache : réduisez le contenu général (niveaux, objets).")
    else:
        sounds = sum(b for _, b, c in items if c == "son")
        if sounds:
            lines[0] += " (dont sons : %.1f Mo, compressés en µ-law 8 bits)" % mb(sounds)
    return lines, over
