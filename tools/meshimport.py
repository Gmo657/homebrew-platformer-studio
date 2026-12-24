#!/usr/bin/env python3
"""Import de personnages : convertit .obj / .stl / .ply / .glb / .gltf en texte OBJ (avec couleurs de sommets).
Bibliothèque standard uniquement (Pillow est utilisé s'il est installé, pour lire JPG & co).
Textures (.png/.jpg…) : le moteur dessine des triangles de couleur unie ; la texture est donc « cuite » dans les
couleurs : chaque triangle prend la couleur de la texture à son emplacement, et les triangles les plus
contrastés sont subdivisés tant qu'il reste du budget (MAX_TRIS)."""
import base64, heapq, json, math, struct, zlib

Z_UP_FORMATS = (".stl", ".ply")      # ces formats sont presque toujours en Z vers le haut


def _obj_text(verts, cols, tris):
    out = ["# converti par Homebrew Platformer Studio"]
    for v, c in zip(verts, cols):
        if c:
            out.append("v %.5f %.5f %.5f %.4f %.4f %.4f" % (v[0], v[1], v[2], c[0], c[1], c[2]))
        else:
            out.append("v %.5f %.5f %.5f" % v)
    for a, b, c in tris:
        out.append("f %d %d %d" % (a + 1, b + 1, c + 1))
    return "\n".join(out) + "\n"


def _zup_to_yup(verts):
    return [(x, z, -y) for (x, y, z) in verts]


def _weld(points, tris_pts):
    """Soude les sommets identiques (STL) ; points = liste de tuples, renvoie (verts, tris)."""
    idx, verts, tris = {}, [], []
    for tri in tris_pts:
        t = []
        for p in tri:
            k = (round(p[0], 5), round(p[1], 5), round(p[2], 5))
            if k not in idx:
                idx[k] = len(verts); verts.append(p)
            t.append(idx[k])
        tris.append(tuple(t))
    return verts, tris


def _stl(data):
    tris_pts = []
    head = data[:5].lstrip().lower()
    if head == b"solid" and b"facet" in data[:400].lower():          # STL texte
        pts = []
        for line in data.decode("utf-8", "replace").splitlines():
            t = line.split()
            if len(t) == 4 and t[0] == "vertex":
                pts.append(tuple(float(x) for x in t[1:4]))
                if len(pts) == 3:
                    tris_pts.append(tuple(pts)); pts = []
    else:                                                              # STL binaire
        if len(data) < 84:
            raise ValueError("Fichier STL trop court.")
        n = struct.unpack_from("<I", data, 80)[0]
        if len(data) < 84 + n * 50:
            raise ValueError("Fichier STL tronqué.")
        for i in range(n):
            f = struct.unpack_from("<12f", data, 84 + i * 50)
            tris_pts.append(((f[3], f[4], f[5]), (f[6], f[7], f[8]), (f[9], f[10], f[11])))
    if not tris_pts:
        raise ValueError("Le fichier STL ne contient aucun triangle.")
    verts, tris = _weld(None, tris_pts)
    return _zup_to_yup(verts), [None] * len(verts), tris


_PLY_TYPES = {"char": "b", "int8": "b", "uchar": "B", "uint8": "B", "short": "h", "int16": "h", "ushort": "H",
              "uint16": "H", "int": "i", "int32": "i", "uint": "I", "uint32": "I", "float": "f", "float32": "f",
              "double": "d", "float64": "d"}


def _ply(data):
    end = data.find(b"end_header")
    if end < 0:
        raise ValueError("En-tête PLY invalide.")
    nl = data.find(b"\n", end)
    header = data[:end].decode("ascii", "replace").splitlines()
    body = data[nl + 1:]
    fmt, elems = "ascii", []
    for line in header:
        t = line.split()
        if not t:
            continue
        if t[0] == "format":
            fmt = t[1]
        elif t[0] == "element":
            elems.append([t[1], int(t[2]), []])
        elif t[0] == "property" and elems:
            elems[-1][2].append(t[1:])
    verts, cols, tris = [], [], []
    if fmt == "ascii":
        vals = body.decode("ascii", "replace").split()
        p = 0
        for name, count, props in elems:
            for _ in range(count):
                rec = {}
                for pr in props:
                    if pr[0] == "list":
                        n = int(float(vals[p])); p += 1
                        rec[pr[-1]] = [int(float(x)) for x in vals[p:p + n]]; p += n
                    else:
                        rec[pr[-1]] = float(vals[p]); p += 1
                if name == "vertex":
                    verts.append((rec["x"], rec["y"], rec["z"]))
                    cols.append(((rec["red"] / 255, rec["green"] / 255, rec["blue"] / 255) if "red" in rec else None))
                elif name == "face":
                    f = rec.get("vertex_indices") or rec.get("vertex_index") or []
                    for k in range(1, len(f) - 1):
                        tris.append((f[0], f[k], f[k + 1]))
    else:
        en = "<" if "little" in fmt else ">"
        p = 0
        for name, count, props in elems:
            for _ in range(count):
                rec = {}
                for pr in props:
                    if pr[0] == "list":
                        ct, it = _PLY_TYPES[pr[1]], _PLY_TYPES[pr[2]]
                        n = struct.unpack_from(en + ct, body, p)[0]; p += struct.calcsize(ct)
                        rec[pr[-1]] = list(struct.unpack_from(en + str(n) + it, body, p)); p += n * struct.calcsize(it)
                    else:
                        c = _PLY_TYPES[pr[0]]
                        rec[pr[-1]] = struct.unpack_from(en + c, body, p)[0]; p += struct.calcsize(c)
                if name == "vertex":
                    verts.append((rec["x"], rec["y"], rec["z"]))
                    cols.append(((rec["red"] / 255, rec["green"] / 255, rec["blue"] / 255) if "red" in rec else None))
                elif name == "face":
                    f = rec.get("vertex_indices") or rec.get("vertex_index") or []
                    for k in range(1, len(f) - 1):
                        tris.append((f[0], f[k], f[k + 1]))
    if not tris:
        raise ValueError("Le fichier PLY ne contient aucune face.")
    return _zup_to_yup(verts), cols, tris


# ---------- glTF / GLB ----------
_CT = {5120: ("b", 1), 5121: ("B", 1), 5122: ("h", 2), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}
_NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def _mat_mul(a, b):                      # matrices 4x4 en colonnes (liste de 16)
    return [sum(a[k * 4 + r] * b[c * 4 + k] for k in range(4)) for c in range(4) for r in range(4)]


def _node_matrix(n):
    if "matrix" in n:
        return list(n["matrix"])
    t = n.get("translation", [0, 0, 0]); q = n.get("rotation", [0, 0, 0, 1]); s = n.get("scale", [1, 1, 1])
    x, y, z, w = q
    r = [1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0,
         2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0,
         2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0, 0, 0, 0, 1]
    for c in range(3):
        for rr in range(3):
            r[c * 4 + rr] *= s[c]
    r[12], r[13], r[14] = t
    return r


# ---------------------------------------------------------------- textures -> couleurs de triangles
BAKE_BUDGET = 1500                  # = MAX_TRIS du moteur
IMG_EXT = (".png", ".jpg", ".jpeg", ".bmp", ".gif", ".webp", ".tga")
TEX_MAX = 256


class Tex:
    def __init__(self, w, h, rgb):
        self.w, self.h, self.rgb = w, h, rgb

    def at(self, u, v):             # v = fraction depuis le HAUT de l'image ; répétition (wrap)
        if not (math.isfinite(u) and math.isfinite(v)):
            return (0.7, 0.7, 0.7)
        x = int((u - math.floor(u)) * self.w) % self.w
        y = int((v - math.floor(v)) * self.h) % self.h
        i = (y * self.w + x) * 3
        d = self.rgb
        return (d[i] / 255.0, d[i + 1] / 255.0, d[i + 2] / 255.0)


def _png_decode(data):
    """Décodeur PNG minimal (bibliothèque standard) -> (w, h, rgb bytes)."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("pas un PNG")
    p, idat, pal, hdr = 8, [], None, None
    while p + 8 <= len(data):
        ln, ty = struct.unpack_from(">I4s", data, p)
        ch = data[p + 8:p + 8 + ln]
        p += 12 + ln
        if ty == b"IHDR":
            hdr = struct.unpack(">IIBBBBB", ch)
        elif ty == b"PLTE":
            pal = ch
        elif ty == b"IDAT":
            idat.append(ch)
        elif ty == b"IEND":
            break
    if not hdr or not idat:
        raise ValueError("PNG incomplet")
    w, h, bd, ct, _, _, inter = hdr
    if inter:
        raise ValueError("PNG entrelacé non géré : réenregistrez-le sans entrelacement (ou importez-le via l'éditeur)")
    nch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(ct)
    if nch is None or bd not in (1, 2, 4, 8, 16):
        raise ValueError("format PNG non géré")
    raw = zlib.decompress(b"".join(idat))
    stride = (w * nch * bd + 7) // 8
    bpp = max(1, nch * bd // 8)
    rows, prev = [], bytearray(stride)
    q = 0
    for _ in range(h):
        f = raw[q]
        cur = bytearray(raw[q + 1:q + 1 + stride])
        q += 1 + stride
        if f == 1:
            for i in range(bpp, stride):
                cur[i] = (cur[i] + cur[i - bpp]) & 255
        elif f == 2:
            for i in range(stride):
                cur[i] = (cur[i] + prev[i]) & 255
        elif f == 3:
            for i in range(stride):
                cur[i] = (cur[i] + (((cur[i - bpp] if i >= bpp else 0) + prev[i]) >> 1)) & 255
        elif f == 4:
            for i in range(stride):
                a = cur[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                cur[i] = (cur[i] + (a if pa <= pb and pa <= pc else (b if pb <= pc else c))) & 255
        rows.append(cur)
        prev = cur
    out = bytearray(w * h * 3)
    o = 0
    for cur in rows:
        if bd == 8:
            samples = cur
        elif bd == 16:
            samples = cur[0::2]
        else:
            samples, mask = [], (1 << bd) - 1
            for byte in cur:
                for sh in range(8 - bd, -1, -bd):
                    samples.append((byte >> sh) & mask)
            samples = samples[:w * nch]
        sc = 255 // ((1 << bd) - 1) if bd < 8 else 1
        for x in range(w):
            if ct == 3:
                k = samples[x]
                if pal is None or k * 3 + 2 >= len(pal):
                    raise ValueError("palette PNG invalide")
                r, g, b = pal[k * 3], pal[k * 3 + 1], pal[k * 3 + 2]
            elif ct in (0, 4):
                r = g = b = samples[x * nch] * sc
            else:
                r, g, b = samples[x * nch] * sc, samples[x * nch + 1] * sc, samples[x * nch + 2] * sc
            out[o] = r; out[o + 1] = g; out[o + 2] = b
            o += 3
    return w, h, bytes(out)


def _shrink(w, h, rgb, limit):
    f = max(w, h) // limit
    if f < 2:
        return w, h, rgb
    nw, nh = w // f, h // f
    out = bytearray(nw * nh * 3)
    n = f * f
    for y in range(nh):
        for x in range(nw):
            for c in range(3):
                t = 0
                for dy in range(f):
                    base = ((y * f + dy) * w + x * f) * 3 + c
                    for dx in range(f):
                        t += rgb[base + dx * 3]
                out[(y * nw + x) * 3 + c] = t // n
    return nw, nh, bytes(out)


def load_texture(data, label="texture"):
    """PNG/JPG/... -> Tex (réduite à 256 px max). Pillow si disponible, sinon décodeur PNG intégré."""
    try:
        from PIL import Image
        import io
        im = Image.open(io.BytesIO(data))
        im.load()
        if im.mode in ("RGBA", "LA", "P"):
            im = im.convert("RGBA")
            bg = Image.new("RGB", im.size, (255, 255, 255))
            bg.paste(im, mask=im.split()[3])
            im = bg
        im = im.convert("RGB")
        im.thumbnail((TEX_MAX, TEX_MAX))
        return Tex(im.width, im.height, im.tobytes())
    except ImportError:
        pass
    except Exception as e:                                   # Pillow n'a pas pu lire : on tente le décodeur interne
        if data[:8] != b"\x89PNG\r\n\x1a\n":
            raise ValueError("image « %s » illisible (%s)" % (label, e))
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("« %s » n'est pas un PNG : importez-la depuis l'éditeur (conversion automatique) "
                         "ou installez Pillow (pip install pillow), ou enregistrez-la en PNG." % label)
    try:
        w, h, rgb = _png_decode(data)
    except (zlib.error, struct.error, IndexError) as e:
        raise ValueError("PNG « %s » corrompu (%s)" % (label, e))
    w, h, rgb = _shrink(w, h, rgb, TEX_MAX)
    return Tex(w, h, rgb)


_BAR = [(1 / 3, 1 / 3, 1 / 3)] + [tuple(0.6 if i == k else 0.2 for i in range(3)) for k in range(3)] + \
       [tuple(0.1 if i == k else 0.45 for i in range(3)) for k in range(3)]


def _tri_eval(P, UV, tex, tint):
    if tex is None or UV is None:
        return tint, 0.0
    sm = []
    for a, b, c in _BAR:
        sm.append(tex.at(a * UV[0][0] + b * UV[1][0] + c * UV[2][0], a * UV[0][1] + b * UV[1][1] + c * UV[2][1]))
    n = len(sm)
    mean = [sum(s[k] for s in sm) / n for k in range(3)]
    var = sum(sum((s[k] - mean[k]) ** 2 for s in sm) / n for k in range(3))
    return (mean[0] * tint[0], mean[1] * tint[1], mean[2] * tint[2]), var


def _mid(a, b):
    return tuple((x + y) * 0.5 for x, y in zip(a, b))


def bake(items, budget=BAKE_BUDGET):
    """items : (P[3 points], UV[3 (u,v)] ou None, Tex ou None, teinte). Renvoie (verts, cols, tris) en « soupe »
    de triangles, la couleur de chaque triangle = texture échantillonnée ; subdivision adaptative du plus contrasté."""
    heap, done, cnt = [], [], 0
    for P, UV, tex, tint in items:
        col, var = _tri_eval(P, UV, tex, tint)
        heap.append((-var, cnt, 0, P, UV, tex, tint, col))
        cnt += 1
    heapq.heapify(heap)
    while heap and -heap[0][0] > 0.0004 and len(heap) + len(done) + 3 <= budget:
        _, _, depth, P, UV, tex, tint, col = heapq.heappop(heap)
        if depth >= 7:
            done.append((P, col))
            continue
        m01, m12, m20 = _mid(P[0], P[1]), _mid(P[1], P[2]), _mid(P[2], P[0])
        u01, u12, u20 = _mid(UV[0], UV[1]), _mid(UV[1], UV[2]), _mid(UV[2], UV[0])
        for Q, W in (((P[0], m01, m20), (UV[0], u01, u20)), ((m01, P[1], m12), (u01, UV[1], u12)),
                     ((m20, m12, P[2]), (u20, u12, UV[2])), ((m01, m12, m20), (u01, u12, u20))):
            c2, v2 = _tri_eval(Q, W, tex, tint)
            heapq.heappush(heap, (-v2 if depth < 6 else 0.0, cnt, depth + 1, Q, W, tex, tint, c2))
            cnt += 1
    for e in heap:
        done.append((e[3], e[7]))
    verts, cols, tris = [], [], []
    for P, col in done:
        o = len(verts)
        verts.extend(P)
        cols.extend([col] * 3)
        tris.append((o, o + 1, o + 2))
    return verts, cols, tris


def _parse_mtl(text):
    mats, cur = {}, None
    for ln in (text or "").splitlines():
        t = ln.split()
        if not t:
            continue
        k = t[0].lower()
        if k == "newmtl":
            cur = mats.setdefault(" ".join(t[1:]), {"kd": (0.8, 0.8, 0.8), "map": None})
        elif cur is not None and k == "kd" and len(t) >= 4:
            cur["kd"] = tuple(float(x) for x in t[1:4])
        elif cur is not None and k == "map_kd" and len(t) >= 2:
            cur["map"] = t[-1].replace("\\", "/").split("/")[-1].lower()
    return mats


def _obj_textured(obj, mtl, images):
    """OBJ avec UV + texture(s) -> texte OBJ à couleurs de sommets ; None si rien à cuire."""
    mats = _parse_mtl(mtl)
    v, vt, items, cur, cache = [], [], [], None, {}
    used_tex = False

    def tex_for(mname):
        m = mats.get(mname) or {"kd": (0.8, 0.8, 0.8), "map": None}
        nm = m["map"]
        data = images.get(nm) if nm else None
        if data is None and nm:
            if not images:
                raise ValueError("Texture « %s » manquante : sélectionnez aussi l'image (.png/.jpg) avec le .obj et le .mtl." % nm)
            if len(images) > 1:
                raise ValueError("Texture « %s » manquante parmi les fichiers sélectionnés." % nm)
        if data is None and images and len(images) == 1:
            data = next(iter(images.values()))            # nom différent / pas de .mtl : l'unique image sert de texture
        if data is None:
            return None, m["kd"]
        if id(data) not in cache:
            cache[id(data)] = load_texture(data, nm or "texture")
        kd = m["kd"] if sum(m["kd"]) > 0.05 else (1.0, 1.0, 1.0)
        return cache[id(data)], kd

    for ln in obj.splitlines():
        t = ln.split()
        if not t:
            continue
        k = t[0]
        if k == "v" and len(t) >= 4:
            v.append((float(t[1]), float(t[2]), float(t[3])))
        elif k == "vt" and len(t) >= 2:
            vt.append((float(t[1]), 1.0 - (float(t[2]) if len(t) > 2 else 0.0)))     # OBJ : v vers le haut
        elif k == "usemtl":
            cur = " ".join(t[1:])
        elif k == "f" and len(t) >= 4:
            idx = []
            for tok in t[1:]:
                p = tok.split("/")
                vi = int(p[0])
                vi = vi - 1 if vi > 0 else len(v) + vi
                ti = None
                if len(p) > 1 and p[1]:
                    ti = int(p[1])
                    ti = ti - 1 if ti > 0 else len(vt) + ti
                idx.append((vi, ti))
            tex, kd = None, (0.8, 0.8, 0.8)
            if any(i[1] is not None for i in idx):
                tex, kd = tex_for(cur)
            else:
                kd = (mats.get(cur) or {"kd": (0.8, 0.8, 0.8)})["kd"]
            if tex is not None:
                used_tex = True
            for j in range(1, len(idx) - 1):
                tri = (idx[0], idx[j], idx[j + 1])
                P = tuple(v[a] for a, _ in tri)
                UV = tuple(vt[b] for _, b in tri) if tex is not None and all(b is not None for _, b in tri) else None
                items.append((P, UV, tex if UV else None, kd))
    if not used_tex:
        return None
    verts, cols, tris = bake(items)
    return _obj_text(verts, cols, tris)


def _gltf(data, name, extra):
    buffers = []
    if data[:4] == b"glTF":
        ln = struct.unpack_from("<I", data, 8)[0]
        p, doc, binchunk = 12, None, b""
        while p + 8 <= min(ln, len(data)):
            cl, ct = struct.unpack_from("<II", data, p)
            chunk = data[p + 8:p + 8 + cl]
            if ct == 0x4E4F534A:
                doc = json.loads(chunk.decode("utf-8"))
            elif ct == 0x004E4942 and not binchunk:
                binchunk = chunk
            p += 8 + cl
        if doc is None:
            raise ValueError("Fichier GLB invalide.")
    else:
        doc = json.loads(data.decode("utf-8"))
        binchunk = b""
    for b in doc.get("buffers", []):
        uri = b.get("uri")
        if uri is None:
            buffers.append(binchunk)
        elif uri.startswith("data:"):
            buffers.append(base64.b64decode(uri.split(",", 1)[1]))
        else:
            fn = uri.replace("\\", "/").split("/")[-1].lower()
            if fn not in extra:
                raise ValueError("Fichier « %s » manquant : sélectionnez aussi le .bin du modèle." % uri)
            buffers.append(extra[fn])

    def read(ai):
        a = doc["accessors"][ai]
        bv = doc["bufferViews"][a["bufferView"]] if "bufferView" in a else None
        if bv is None:
            return [(0,) * _NC[a["type"]]] * a["count"]
        fmt, size = _CT[a["componentType"]]
        nc = _NC[a["type"]]
        stride = bv.get("byteStride") or size * nc
        base = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        buf = buffers[bv["buffer"]]
        out = []
        for i in range(a["count"]):
            v = struct.unpack_from("<" + fmt * nc, buf, base + i * stride)
            if a.get("normalized") and fmt != "f":
                m = {"B": 255.0, "H": 65535.0, "b": 127.0, "h": 32767.0}[fmt]
                v = tuple(min(1.0, x / m) for x in v)
            out.append(v)
        return out

    verts, cols, tris = [], [], []
    scenes = doc.get("scenes", [])
    roots = scenes[doc.get("scene", 0)].get("nodes", []) if scenes else list(range(len(doc.get("nodes", []))))
    ident = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]

    def srgb(c):                                           # le .mtl/.obj sont en valeurs directes : on garde tel quel
        return c

    textured, tex_cache = [], {}

    def get_tex(ti):
        t = doc["textures"][ti]
        ii = t.get("source")
        if ii is None:
            return None
        if ii not in tex_cache:
            im = doc["images"][ii]
            if "bufferView" in im:
                bv = doc["bufferViews"][im["bufferView"]]
                o = bv.get("byteOffset", 0)
                raw = buffers[bv["buffer"]][o:o + bv["byteLength"]]
                label = im.get("name", "texture")
            elif im.get("uri", "").startswith("data:"):
                raw, label = base64.b64decode(im["uri"].split(",", 1)[1]), im.get("name", "texture")
            else:
                label = im.get("uri", "").replace("\\", "/").split("/")[-1]
                raw = extra.get(label.lower())
                if raw is None:
                    raise ValueError("Texture « %s » manquante : sélectionnez aussi l'image avec le modèle." % label)
            tex_cache[ii] = load_texture(raw, label)
        return tex_cache[ii]

    def visit(ni, parent):
        n = doc["nodes"][ni]
        m = _mat_mul(parent, _node_matrix(n))
        if "mesh" in n:
            for prim in doc["meshes"][n["mesh"]].get("primitives", []):
                if prim.get("mode", 4) != 4 or "POSITION" not in prim.get("attributes", {}):
                    continue
                pos = read(prim["attributes"]["POSITION"])
                base = (0.7, 0.7, 0.7)
                tex, tcoord = None, 0
                if "material" in prim:
                    pbr = doc["materials"][prim["material"]].get("pbrMetallicRoughness", {})
                    base = tuple(pbr.get("baseColorFactor", [0.7, 0.7, 0.7, 1])[:3])
                    bt = pbr.get("baseColorTexture")
                    if bt is not None and ("TEXCOORD_%d" % bt.get("texCoord", 0)) in prim["attributes"]:
                        tex, tcoord = get_tex(bt["index"]), bt.get("texCoord", 0)
                vc = read(prim["attributes"]["COLOR_0"]) if "COLOR_0" in prim["attributes"] else None
                off = len(verts)
                if tex is not None:                      # texture : cuite en couleurs de triangles (voir bake)
                    uvs = read(prim["attributes"]["TEXCOORD_%d" % tcoord])
                    wp = [(m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
                           m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]) for p in pos]
                    ix = [i[0] for i in read(prim["indices"])] if "indices" in prim else list(range(len(pos)))
                    for k in range(0, len(ix) - 2, 3):
                        a, b, c = ix[k], ix[k + 1], ix[k + 2]
                        textured.append(((wp[a], wp[b], wp[c]), (uvs[a][:2], uvs[b][:2], uvs[c][:2]), tex, base))
                    continue
                for i, p in enumerate(pos):
                    x, y, z = p[:3]
                    verts.append((m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
                                  m[2] * x + m[6] * y + m[10] * z + m[14]))
                    c = base
                    if vc:
                        c = tuple(base[k] * vc[i][k] for k in range(3))
                    cols.append(srgb(c))
                idx = [i[0] for i in read(prim["indices"])] if "indices" in prim else list(range(len(pos)))
                for k in range(0, len(idx) - 2, 3):
                    tris.append((off + idx[k], off + idx[k + 1], off + idx[k + 2]))
        for c in n.get("children", []):
            visit(c, m)

    for r in roots:
        visit(r, ident)
    if textured:
        bv_, bc_, bt_ = bake(textured, max(len(textured), BAKE_BUDGET - len(tris)))
        off = len(verts)
        verts.extend(bv_); cols.extend(bc_); tris.extend((a + off, b + off, c + off) for a, b, c in bt_)
    if not tris:
        raise ValueError("Le fichier glTF/GLB ne contient aucun triangle.")
    return verts, cols, tris


def convert(files):
    """files : liste de (nom, octets). Renvoie (obj_text, mtl_text|None, erreur|None)."""
    by = {n.lower(): d for n, d in files}
    names = [n for n, _ in files]
    pick = lambda *ext: next(((n, d) for n, d in files if n.lower().endswith(ext)), None)
    try:
        o = pick(".obj")
        if o:
            m = pick(".mtl")
            otxt = o[1].decode("utf-8", "replace")
            mtxt = m[1].decode("utf-8", "replace") if m else None
            images = {n.lower().replace("\\", "/").split("/")[-1]: d for n, d in files if n.lower().endswith(IMG_EXT)}
            if "\nvt " in "\n" + otxt.replace("\r", ""):
                baked = _obj_textured(otxt, mtxt, images)
                if baked is not None:
                    return baked, None, None
            return otxt, mtxt, None
        for ext, fn in ((".stl", _stl), (".ply", _ply)):
            f = pick(ext)
            if f:
                v, c, t = fn(f[1])
                return _obj_text(v, c, t), None, None
        g = pick(".glb", ".gltf")
        if g:
            extra = {n.lower().replace("\\", "/").split("/")[-1]: d for n, d in files}
            v, c, t = _gltf(g[1], g[0], extra)
            return _obj_text(v, c, t), None, None
    except (ValueError, KeyError, IndexError, struct.error, json.JSONDecodeError) as e:
        return None, None, "Fichier illisible : %s" % e
    return None, None, ("Format non géré (%s). Formats acceptés : .obj (+.mtl +texture png/jpg), .glb, .gltf (+.bin), .stl, .ply. "
                        "Pour un .fbx ou .blend : exportez-le en .glb ou .obj depuis Blender." % ", ".join(names))
