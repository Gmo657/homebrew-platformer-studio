#!/usr/bin/env python3
"""Import de personnages : convertit .obj / .stl / .ply / .glb / .gltf en texte OBJ (avec couleurs de sommets).
Bibliothèque standard uniquement. Les textures ne sont pas gérées (couleur du matériau ou des sommets)."""
import base64, json, math, struct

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

    def visit(ni, parent):
        n = doc["nodes"][ni]
        m = _mat_mul(parent, _node_matrix(n))
        if "mesh" in n:
            for prim in doc["meshes"][n["mesh"]].get("primitives", []):
                if prim.get("mode", 4) != 4 or "POSITION" not in prim.get("attributes", {}):
                    continue
                pos = read(prim["attributes"]["POSITION"])
                base = (0.7, 0.7, 0.7)
                if "material" in prim:
                    pbr = doc["materials"][prim["material"]].get("pbrMetallicRoughness", {})
                    base = tuple(pbr.get("baseColorFactor", [0.7, 0.7, 0.7, 1])[:3])
                vc = read(prim["attributes"]["COLOR_0"]) if "COLOR_0" in prim["attributes"] else None
                off = len(verts)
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
            return o[1].decode("utf-8", "replace"), (m[1].decode("utf-8", "replace") if m else None), None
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
    return None, None, ("Format non géré (%s). Formats acceptés : .obj (+.mtl), .glb, .gltf (+.bin), .stl, .ply. "
                        "Pour un .fbx ou .blend : exportez-le en .glb ou .obj depuis Blender." % ", ".join(names))
