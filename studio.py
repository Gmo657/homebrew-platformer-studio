#!/usr/bin/env python3
"""PlatformStudio : serveur local de l'éditeur.  Lancer :  python3 studio.py  (puis ouvrir http://127.0.0.1:8765)"""
import json, os, re, shutil, struct, subprocess, sys, threading, webbrowser, zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

ROOT = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import export as exporter  # noqa: E402
import meshimport  # noqa: E402

RUNTIME = os.path.join(ROOT, "runtime")
PORT = 8765
NAME_RE = re.compile(r"^[A-Za-z0-9_-]{1,40}$")
TARGETS = {
    "3ds":  {"makefile": "Makefile.3ds",  "artifact": "game3ds.3dsx", "label": "Nintendo 3DS"},
    "3dssoft": {"makefile": "Makefile.3ds", "artifact": "game3ds_soft.3dsx", "label": "Nintendo 3DS (secours CPU)"},
    "wii":  {"makefile": "Makefile.wii",  "artifact": "boot.dol",     "label": "Nintendo Wii"},
    "wiiu": {"makefile": "Makefile.wiiu", "artifact": "gamewiiu.rpx", "label": "Nintendo Wii U"},
}
ASSET_NAMES = {"logo_src", "icon48", "icon128", "wii_icon", "banner256", "tv", "drc", "icon_src", "banner_src"}


def devkitpro_env():
    env = dict(os.environ)
    if os.name == "nt":                       # installeur Windows : C:\\devkitPro (avec msys2)
        dk = "C:\\devkitPro" if os.path.isdir("C:\\devkitPro") else ""
        return env, dk
    dk = env.get("DEVKITPRO") or ("/opt/devkitpro" if os.path.isdir("/opt/devkitpro") else "")
    if dk:
        env["DEVKITPRO"] = dk
        env.setdefault("DEVKITARM", os.path.join(dk, "devkitARM"))
        env.setdefault("DEVKITPPC", os.path.join(dk, "devkitPPC"))
        env["PATH"] = os.pathsep.join([os.path.join(dk, "tools", "bin"),
                                        os.path.join(env["DEVKITARM"], "bin"),
                                        os.path.join(env["DEVKITPPC"], "bin"), env["PATH"]])
    return env, dk


def run(cmd, cwd, env=None, timeout=600):
    try:
        r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, timeout=timeout)
        return r.returncode, (r.stdout + r.stderr)
    except Exception as e:  # noqa: BLE001
        return 1, str(e)


def project_dir(name):
    if not name or not NAME_RE.match(name):
        raise ValueError("Nom de projet invalide")
    d = os.path.join(ROOT, "projects", name)
    os.makedirs(d, exist_ok=True)
    return d


def ppm_to_png(ppm_path):
    with open(ppm_path, "rb") as f:
        data = f.read()
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    pix = parts[3]
    raw = b"".join(b"\x00" + pix[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def level_for(name):
    """Texte du jeu complet (titre, logo, tous les niveaux) lu par le moteur WebAssembly."""
    return exporter.build_game_text(project_dir(name))


# ---------------------------------------------------------------- jeu : niveaux, logo, sons
def raw_game(name):
    p = os.path.join(project_dir(name), "game.json")
    if os.path.exists(p):
        with open(p, encoding="utf-8") as f:
            return json.load(f)
    return {}


def write_game(name, g):
    with open(os.path.join(project_dir(name), "game.json"), "w", encoding="utf-8") as f:
        json.dump(g, f, indent=1, ensure_ascii=False)


def level_files(name):
    return exporter.load_game(project_dir(name))["levels"]


def level_path(name, idx):
    files = level_files(name)
    i = int(idx or 0)
    if not 0 <= i < len(files):
        raise ValueError("Niveau inconnu")
    return os.path.join(project_dir(name), files[i])


def game_info(name):
    g = exporter.load_game(project_dir(name))
    pdir = project_dir(name)
    levels = []
    for fn in g["levels"]:
        try:
            with open(os.path.join(pdir, fn), encoding="utf-8") as f:
                sc = json.load(f)
        except OSError:
            sc = {}
        inf = g["info"].get(fn, {})
        levels.append({"file": fn, "name": sc.get("name") or fn, "sky": sc.get("sky", "#7EC8F0"), "objects": len(sc.get("objects", [])),
                       "bonus": inf.get("bonus", 0), "intro": inf.get("intro", "").replace("|", "\n"), "outro": inf.get("outro", "").replace("|", "\n")})
    audio = {}
    for k, m in g["audio"].items():
        pp = os.path.join(pdir, "audio", "%s.pcm" % k)
        if str(k).isdigit() and os.path.isfile(pp):
            audio[k] = {"rate": int(m.get("rate", 32000)), "name": clean_text(m.get("name", "son"), 40), "n": os.path.getsize(pp) // 2}
    return {"title": g["title"], "subtitle": g["subtitle"], "timer": g["timer"], "characters": chars_info(name), "ordered": g.get("ordered", True), "lives": g.get("lives", 0), "worlds": g["worlds"], "endtitle": g.get("endtitle", ""), "endtext": g.get("endtext", ""), "lang": g.get("lang", "fr"), "theme": g.get("theme") or {}, "logo": g["logo"], "levels": levels, "audio": audio}


def set_game_fields(name, d):
    g = raw_game(name)
    if "title" in d:
        g["title"] = clean_text(d["title"], 40)
    if "subtitle" in d:
        g["subtitle"] = clean_text(d["subtitle"], 80)
    if "timer" in d:
        g["timer"] = bool(d["timer"])
    if "lives" in d:
        try:
            g["lives"] = max(0, min(9, int(d["lives"])))
        except (TypeError, ValueError):
            pass
    if "ordered" in d:
        g["ordered"] = bool(d["ordered"])
    if "worlds" in d:                      # [{name, count}] : les niveaux sont répartis dans l'ordre
        ws = []
        for w in list(d["worlds"] or [])[:8]:
            try:
                ws.append({"name": clean_text(w.get("name"), 15).upper() or "MONDE", "count": max(1, min(64, int(w.get("count", 1))))})
            except (TypeError, ValueError, AttributeError):
                pass
        if ws:
            g["worlds"] = ws
        else:
            g.pop("worlds", None)
    if "level_info" in d:                  # réglages d'un niveau : gemmes pour le débloquer (bonus), texte avant / après
        li = d["level_info"]
        fn = str(li.get("file", ""))
        if fn in level_files(name):
            try:
                bonus = max(0, min(64, int(li.get("bonus", 0) or 0)))
            except (TypeError, ValueError):
                bonus = 0
            rec = {"bonus": bonus,
                   "intro": "|".join(clean_text(x, 60) for x in str(li.get("intro", "")).split("\n")[:8]).strip("|")[:190],
                   "outro": "|".join(clean_text(x, 60) for x in str(li.get("outro", "")).split("\n")[:8]).strip("|")[:190]}
            info = g.setdefault("info", {})
            if bonus or rec["intro"] or rec["outro"]:
                info[fn] = rec
            else:
                info.pop(fn, None)
    if "theme" in d:
        g["theme"] = exporter.clean_theme(d["theme"])
    if "lang" in d:
        g["lang"] = "en" if d["lang"] == "en" else "fr"
    if "endtitle" in d:
        g["endtitle"] = clean_text(d["endtitle"], 40)
    if "endtext" in d:
        g["endtext"] = "\n".join(clean_text(x, 60) for x in str(d["endtext"]).split("\n")[:6])
    if "logo" in d:
        lg = d["logo"]
        if not lg:
            g.pop("logo", None)
        else:
            w, h = int(lg["w"]), int(lg["h"])
            if not (1 <= w <= 128 and 1 <= h <= 128):
                raise ValueError("Logo trop grand (128x128 maximum)")
            runs = [[int(x), int(y), int(rw), "%06X" % (int(str(c).lstrip("#"), 16) & 0xFFFFFF)] for x, y, rw, c in lg["runs"]][:exporter.LOGO_MAX_RUNS]
            g["logo"] = {"w": w, "h": h, "runs": runs}
    if "levels" not in g:
        g["levels"] = level_files(name)
    write_game(name, g)


def level_add(name):
    g = raw_game(name)
    files = level_files(name)
    if len(files) >= exporter.MAX_LEVELS:
        raise ValueError("Maximum %d niveaux" % exporter.MAX_LEVELS)
    k = 2
    while "level%d.json" % k in files or os.path.exists(os.path.join(project_dir(name), "level%d.json" % k)):
        k += 1
    fn = "level%d.json" % k
    sc = {"name": "Niveau %d" % (len(files) + 1), "sky": "#7EC8F0", "objects": [
        {"type": "start", "pos": [0, 0, 0]}, {"type": "box", "pos": [0, -0.5, 0], "size": [10, 1, 10], "color": "#5DB04A"}]}
    with open(os.path.join(project_dir(name), fn), "w", encoding="utf-8") as f:
        json.dump(sc, f, indent=1, ensure_ascii=False)
    g["levels"] = files + [fn]
    write_game(name, g)
    return len(files)


def level_delete(name, idx):
    g = raw_game(name)
    files = level_files(name)
    i = int(idx)
    if len(files) <= 1 or not 0 <= i < len(files):
        raise ValueError("Impossible de supprimer ce niveau")
    fn = files.pop(i)
    if fn != "scene.json":
        try:
            os.remove(os.path.join(project_dir(name), fn))
        except OSError:
            pass
    g["levels"] = files
    g.get("info", {}).pop(fn, None)
    # les sons de niveau suivent leur niveau
    pdir = os.path.join(project_dir(name), "audio")
    aud = g.get("audio", {})
    new = {}
    for k, m in aud.items():
        slot = int(k)
        base = exporter.CLIP_LEVEL0 if hasattr(exporter, "CLIP_LEVEL0") else 9
        if slot < base:
            new[k] = m
        elif slot - base < i:
            new[k] = m
        elif slot - base == i:
            try:
                os.remove(os.path.join(pdir, "%d.pcm" % slot))
            except OSError:
                pass
        else:
            os.replace(os.path.join(pdir, "%d.pcm" % slot), os.path.join(pdir, "%d.pcm" % (slot - 1))) if os.path.exists(os.path.join(pdir, "%d.pcm" % slot)) else None
            new[str(slot - 1)] = m
    g["audio"] = new
    write_game(name, g)


def level_move(name, idx, d):
    g = raw_game(name)
    files = level_files(name)
    i, j = int(idx), int(idx) + int(d)
    if not (0 <= i < len(files) and 0 <= j < len(files)):
        raise ValueError("Déplacement impossible")
    files[i], files[j] = files[j], files[i]
    g["levels"] = files
    base = 9
    pdir = os.path.join(project_dir(name), "audio")
    aud = g.get("audio", {})
    a, b = str(base + i), str(base + j)
    pa, pb = os.path.join(pdir, a + ".pcm"), os.path.join(pdir, b + ".pcm")
    tmp = pa + ".tmp"
    ea, eb = os.path.exists(pa), os.path.exists(pb)
    if ea: os.replace(pa, tmp)
    if eb: os.replace(pb, pa)
    if ea: os.replace(tmp, pb)
    ma, mb = aud.pop(a, None), aud.pop(b, None)
    if ma: aud[b] = ma
    if mb: aud[a] = mb
    g["audio"] = aud
    write_game(name, g)


def save_audio(name, d):
    import base64
    slot = int(d.get("slot"))
    if not 0 <= slot < exporter.CLIP_SLOTS:
        raise ValueError("Emplacement de son invalide")
    g = raw_game(name)
    if "levels" not in g:
        g["levels"] = level_files(name)
    aud = g.setdefault("audio", {})
    adir = os.path.join(project_dir(name), "audio")
    os.makedirs(adir, exist_ok=True)
    path = os.path.join(adir, "%d.pcm" % slot)
    if d.get("clear"):
        aud.pop(str(slot), None)
        if os.path.exists(path):
            os.remove(path)
    else:
        raw = base64.b64decode(d.get("pcm", ""))
        rate = int(d.get("rate", 32000))
        if not 8000 <= rate <= 48000 or len(raw) < 2 or len(raw) // 2 > exporter.MAX_CLIP_SAMPLES:
            raise ValueError("Son invalide")
        with open(path, "wb") as f:
            f.write(raw[: len(raw) // 2 * 2])
        aud[str(slot)] = {"rate": rate, "name": clean_text(d.get("name", "son"), 40) or "son"}
    write_game(name, g)


def export_html(name):
    """Un seul fichier .html : lecteur + moteur WebAssembly + niveau. Jouable sous Windows, macOS, Linux, mobile."""
    import base64
    ed = os.path.join(ROOT, "editor")
    with open(os.path.join(ed, "ps.wasm"), "rb") as f:
        wasm = base64.b64encode(f.read()).decode()
    with open(os.path.join(ed, "play.js"), encoding="utf-8") as f:
        playjs = f.read()
    level = level_for(name)
    clips = {}
    info = game_info(name)
    for k, m in info["audio"].items():
        with open(os.path.join(project_dir(name), "audio", "%s.pcm" % k), "rb") as f:
            clips[k] = {"rate": m["rate"], "pcm": base64.b64encode(f.read()).decode()}
    title = (info["title"] or name).replace("<", "")
    page = f"""<!DOCTYPE html><html lang="fr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{title}</title><style>html,body{{margin:0;height:100%;background:#111;color:#ddd;font:14px system-ui}}
body{{display:flex;flex-direction:column;align-items:center;justify-content:center;gap:8px}}
canvas{{width:min(98vw,calc(96vh*400/240));image-rendering:pixelated;background:#000}}small{{color:#889}}</style></head>
<body><canvas id="c"></canvas><div id="h"></div><small>ZQSD / WASD / flèches : bouger · Q/E : caméra · Espace : saut / valider · Entrée : START · Échap : retour · M : muet · clic : choisir un niveau</small>
<script>{playjs}</script>
<script>
const W="{wasm}";const L={json.dumps(level)};const CL={json.dumps(clips)};
const b=Uint8Array.from(atob(W),c=>c.charCodeAt(0));
PSPlay.start(document.getElementById("c"),b,L,s=>{{document.getElementById("h").textContent="Pièces "+s.coins+"/"+s.total+" · Chutes "+s.deaths+(s.won?" · NIVEAU TERMINÉ !":"")}},{{level:-1,clips:CL}}).catch(e=>{{document.getElementById("h").textContent=e.message}});
</script></body></html>"""
    dist = os.path.join(project_dir(name), "dist")
    os.makedirs(dist, exist_ok=True)
    out = os.path.join(dist, name + ".html")
    with open(out, "w", encoding="utf-8") as f:
        f.write(page)
    return out


def do_export(name):
    return exporter.export(os.path.join(project_dir(name), "scene.json"),
                           os.path.join(RUNTIME, "generated", "scene_data.c"))


def clean_text(t, limit=60):
    """Texte sûr pour la ligne de commande et les fichiers meta (lettres, chiffres, ponctuation simple)."""
    keep = "".join(ch for ch in str(t or "") if ch.isalnum() or ch in " -_.,!?:()'")
    return keep.replace("'", "").strip()[:limit]


def sh_quote(v):
    return "'" + str(v).replace("'", "'\\''") + "'"


def project_meta(name):
    with open(os.path.join(project_dir(name), "scene.json"), encoding="utf-8") as f:
        sc = json.load(f)
    m = sc.get("meta", {}) or {}
    title = clean_text(m.get("title") or sc.get("name") or name) or name
    return {"title": title, "short": clean_text(m.get("short") or title, 40) or title,
            "author": clean_text(m.get("author"), 40) or "PlatformStudio",
            "desc": clean_text(m.get("desc") or "Jeu cree avec PlatformStudio", 100),
            "version": clean_text(m.get("version") or "1.0", 12) or "1.0"}


def run_make(dk, env, makefile, args):
    """Lance make dans runtime/ (sous Windows : dans le shell msys2 de devkitPro)."""
    if os.name == "nt":
        bash = os.path.join(dk, "msys2", "usr", "bin", "bash.exe")
        win = RUNTIME.replace("\\", "/")
        cmd = 'cd "$(cygpath -u "%s")" && make -f %s %s' % (win, makefile, " ".join(sh_quote(a) for a in args))
        return run([bash, "-lc", cmd], RUNTIME, env)
    return run(["make", "-f", makefile] + args, RUNTIME, env)


def asset_path(name, key):
    return os.path.join(project_dir(name), "assets", key + ".png")


def do_build(name, target):
    warnings = do_export(name)
    log = ["Export du niveau : OK"] + ["Avertissement : " + w for w in warnings]
    mem_lines, _over = exporter.memory_report(project_dir(name), target)
    log += mem_lines
    if target == "host":
        code, out = run(["make", "-f", "Makefile.host"], RUNTIME)
        return code == 0, "\n".join(log) + "\n" + out, None
    t = TARGETS[target]
    env, dk = devkitpro_env()
    if not dk or not os.path.isdir(dk):
        return False, ("devkitPro est introuvable. Installez-le (https://devkitpro.org/wiki/Getting_Started) "
                       "puis définissez DEVKITPRO, ou installez-le dans /opt/devkitpro."), None
    meta = project_meta(name)
    rel = lambda key: "../projects/%s/assets/%s.png" % (name, key) if os.path.exists(asset_path(name, key)) else ""
    dist = os.path.join(project_dir(name), "dist")
    os.makedirs(dist, exist_ok=True)

    args = []
    if target == "3dssoft":
        args = ["SOFT=1", "APP_TITLE=" + meta["short"], "APP_DESC=" + meta["desc"], "APP_AUTHOR=" + meta["author"]]
        if rel("icon48"):
            args.append("ICON=" + rel("icon48"))
    if target == "3ds":
        args = ["APP_TITLE=" + meta["short"], "APP_DESC=" + meta["desc"], "APP_AUTHOR=" + meta["author"]]
        if rel("icon48"):
            args.append("ICON=" + rel("icon48"))
    code, out = run_make(dk, env, t["makefile"], args)
    log.append(out)
    if code != 0:
        return False, "\n".join(log), None

    done = []
    if target == "3dssoft":
        shutil.copy(os.path.join(RUNTIME, t["artifact"]), os.path.join(dist, name + "-secours.3dsx"))
        done.append(name + "-secours.3dsx (rendu CPU : à essayer si l'écran reste sans couleur)")
    elif target == "3ds":
        shutil.copy(os.path.join(RUNTIME, t["artifact"]), os.path.join(dist, name + ".3dsx"))
        done.append(name + ".3dsx" + (" (icône et titre intégrés)" if rel("icon48") else ""))
        if rel("banner256") and shutil.which("bannertool"):         # bannière pour un futur CIA (facultatif)
            wav = os.path.join(project_dir(name), "assets", "silence.wav")
            c2, o2 = run_make(dk, env, t["makefile"], ["banner", "BANNER=" + rel("banner256"), "AUDIO=../projects/%s/assets/silence.wav" % name])
            if c2 == 0 and os.path.exists(os.path.join(RUNTIME, "game3ds.bnr")) and os.path.exists(wav):
                shutil.copy(os.path.join(RUNTIME, "game3ds.bnr"), os.path.join(dist, name + ".bnr")); done.append(name + ".bnr (bannière CIA)")
    elif target == "wii":
        app = os.path.join(dist, "wii", "apps", name)
        os.makedirs(app, exist_ok=True)
        shutil.copy(os.path.join(RUNTIME, "boot.dol"), os.path.join(app, "boot.dol"))
        stamp = __import__("datetime").datetime.now().strftime("%Y%m%d%H%M%S")
        esc = lambda x: x.replace("&", "et").replace("<", "").replace(">", "")
        with open(os.path.join(app, "meta.xml"), "w", encoding="utf-8") as f:
            f.write('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n<app version="1">\n'
                    "  <name>%s</name>\n  <coder>%s</coder>\n  <version>%s</version>\n  <release_date>%s</release_date>\n"
                    "  <short_description>%s</short_description>\n  <long_description>%s</long_description>\n</app>\n"
                    % (esc(meta["title"]), esc(meta["author"]), esc(meta["version"]), stamp, esc(meta["short"]), esc(meta["desc"])))
        if os.path.exists(asset_path(name, "wii_icon")):
            shutil.copy(asset_path(name, "wii_icon"), os.path.join(app, "icon.png"))
        done.append("wii/apps/%s/ (boot.dol, meta.xml%s) : copiez le dossier « apps » sur la carte SD" % (name, ", icon.png" if os.path.exists(os.path.join(app, "icon.png")) else ""))
    else:
        shutil.copy(os.path.join(RUNTIME, t["artifact"]), os.path.join(dist, name + ".rpx"))
        done.append(name + ".rpx")
        wargs = ["wuhb", "APP_NAME=" + meta["title"], "APP_SHORT=" + meta["short"], "APP_AUTHOR=" + meta["author"]]
        for var, key in (("ICON", "icon128"), ("TV", "tv"), ("DRC", "drc")):
            if rel(key):
                wargs.append("%s=%s" % (var, rel(key)))
        c2, o2 = run_make(dk, env, t["makefile"], wargs)
        log.append(o2)
        w = os.path.join(RUNTIME, "gamewiiu.wuhb")
        if c2 == 0 and os.path.exists(w):
            shutil.copy(w, os.path.join(dist, name + ".wuhb")); done.append(name + ".wuhb (icône et écrans de démarrage intégrés)")
        else:
            log.append("Avertissement : le paquet .wuhb n'a pas pu être créé (wuhbtool absent ?) ; le .rpx reste utilisable.")
    return True, "\n".join(log) + "\nPrêt dans projects/%s/dist/ : %s" % (name, " ; ".join(done)), done[0]


def save_assets(name, data):
    """Enregistre les images (dataURL PNG) générées par l'éditeur ; crée aussi un WAV silencieux pour la bannière 3DS."""
    import base64, wave
    d = os.path.join(project_dir(name), "assets")
    os.makedirs(d, exist_ok=True)
    saved = []
    for key, url in data.items():
        if key not in ASSET_NAMES or not isinstance(url, str) or not url.startswith("data:image/png;base64,"):
            continue
        raw = base64.b64decode(url.split(",", 1)[1])
        if len(raw) > 8 * 1024 * 1024:
            continue
        with open(os.path.join(d, key + ".png"), "wb") as f:
            f.write(raw)
        saved.append(key)
    with wave.open(os.path.join(d, "silence.wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(b"\x00\x00" * 16000)
    return saved


def project_chars(name):
    """Personnages du jeu (liste nettoyée). L'ancien character.obj du projet devient le personnage « legacy »."""
    g = raw_game(name)
    d = project_dir(name)
    levels = [x for x in g.get("levels", []) if isinstance(x, str)] or ["scene.json"]
    return exporter.clean_characters(g.get("characters"), d, levels)


def store_chars(name, chars):
    g = raw_game(name)
    g["characters"] = chars
    write_game(name, g)


def count_tris(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return sum(1 for ln in f if ln.startswith("f "))
    except OSError:
        return 0


def chars_info(name):
    d = project_dir(name)
    return [dict(c, tris=count_tris(exporter.char_file(d, c["id"]))) for c in project_chars(name)]


def save_character(name, obj, mtl, cid=None, label=None):
    """Importe un modèle : nouveau personnage (cid=None) ou remplacement du fichier d'un personnage existant."""
    d = project_dir(name)
    ok_tris, note = exporter.obj_to_tris(obj, mtl or "", "-z", 1.0)       # validation + simplification + normalisation
    if not ok_tris:
        return False, note or "Modèle vide.", 0, None, None
    chars = project_chars(name)
    if cid is None:
        if len(chars) >= exporter.CHAR_MAX:
            return False, "Maximum %d personnages : retirez-en un d'abord." % exporter.CHAR_MAX, 0, None, None
        k = 1
        while any(c["id"] == "c%d" % k for c in chars):
            k += 1
        cid = "c%d" % k
        chars.append(dict({"id": cid, "name": exporter.fold(label or "PERSO", 14).upper() or "PERSO", "facing": "-z", "height": 1.6}, **exporter.RIG_DEFAULT))
    elif not any(c["id"] == cid for c in chars):
        return False, "Personnage inconnu.", 0, None, None
    path = exporter.char_file(d, cid)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:                       # forme compacte : <= 1500 triangles, couleurs intégrées
        f.write(exporter.compact_obj(ok_tris))
    mp = os.path.join(d, "character.mtl")
    if cid == "legacy" and os.path.exists(mp):
        os.remove(mp)
    store_chars(name, chars)
    return True, None, len(ok_tris), note, cid


def set_character(name, d):
    chars = project_chars(name)
    cid = str(d.get("id", ""))
    c = next((x for x in chars if x["id"] == cid), None)
    if c is None:
        return False
    if d.get("remove"):
        p = exporter.char_file(project_dir(name), cid)
        if os.path.exists(p):
            os.remove(p)
        chars = [x for x in chars if x["id"] != cid]
    else:
        if "name" in d:
            c["name"] = exporter.fold(d["name"], 14).upper() or "PERSO"
        if "facing" in d:
            c["facing"] = "+z" if str(d["facing"]).lower() in ("+z", "z+") else "-z"
        for k in ("height", "hip", "shoulder", "torso"):
            if k in d:
                try:
                    c[k] = float(d[k])
                except (TypeError, ValueError):
                    pass
    store_chars(name, exporter.clean_characters(chars, project_dir(name), ["scene.json"]))
    return True


def character_mesh(name, cid):
    game = exporter.load_game(project_dir(name))
    for c in exporter.load_characters(project_dir(name), game):
        if c["id"] == cid:
            return {"tris": [[p, col, pt] for (p, col), pt in zip(c["tris"], c["parts"])], "hipY": c["hipY"], "shoulderY": c["shoulderY"]}
    return {"tris": []}


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, body, ctype="application/json"):
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode()
        elif isinstance(body, str):
            body = body.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        u = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        try:
            if u.path == "/api/env":
                _, dk = devkitpro_env()
                self.send(200, {"devkitpro": dk or None,
                                "arm": bool(dk) and os.path.isdir(os.path.join(dk, "devkitARM")),
                                "ppc": bool(dk) and os.path.isdir(os.path.join(dk, "devkitPPC")),
                                "projects": sorted(d for d in os.listdir(os.path.join(ROOT, "projects"))
                                                   if os.path.isdir(os.path.join(ROOT, "projects", d)))})
            elif u.path == "/api/character_mesh":
                self.send(200, character_mesh(q.get("project"), q.get("id", "")))
            elif u.path == "/api/asset":
                key = q.get("name", "")
                p = asset_path(q.get("project"), key) if key in ASSET_NAMES else ""
                if p and os.path.isfile(p):
                    with open(p, "rb") as f:
                        self.send(200, f.read(), "image/png")
                else:
                    self.send(204, b"", "image/png")             # pas d'image source : réponse vide, sans erreur console
            elif u.path == "/api/level":
                self.send(200, level_for(q.get("project")), "text/plain; charset=utf-8")
            elif u.path == "/api/game":
                self.send(200, game_info(q.get("project")))
            elif u.path == "/api/audio":
                p = os.path.join(project_dir(q.get("project")), "audio", "%d.pcm" % int(q.get("slot")))
                if os.path.isfile(p):
                    with open(p, "rb") as f:
                        self.send(200, f.read(), "application/octet-stream")
                else:
                    self.send(204, b"", "application/octet-stream")
            elif u.path == "/api/scene":
                files = level_files(q.get("project"))
                li = int(q.get("level", 0))
                p = level_path(q.get("project"), li) if 0 <= li < len(files) else ""
                if p and os.path.exists(p):
                    with open(p, encoding="utf-8") as f:
                        self.send(200, f.read())
                else:
                    self.send(200, {"name": q.get("project"), "sky": "#7EC8F0", "objects": [
                        {"type": "start", "pos": [0, 0, 0]},
                        {"type": "box", "pos": [0, -0.5, 0], "size": [10, 1, 10], "color": "#5DB04A"}]})
            else:
                rel = "index.html" if u.path in ("/", "") else u.path.lstrip("/")
                p = os.path.normpath(os.path.join(ROOT, "editor", rel))
                if not p.startswith(os.path.join(ROOT, "editor")) or not os.path.isfile(p):
                    return self.send(404, "introuvable", "text/plain")
                ct = {".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm"}.get(
                    os.path.splitext(p)[1], "application/octet-stream")
                with open(p, "rb") as f:
                    self.send(200, f.read(), ct + "; charset=utf-8")
        except Exception as e:  # noqa: BLE001
            self.send(400, {"error": str(e)})

    def do_POST(self):
        u = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        n = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(n) if n else b""
        try:
            name = q.get("project")
            if u.path == "/api/game":
                set_game_fields(name, json.loads(body))
                self.send(200, {"ok": True})
            elif u.path == "/api/level_add":
                self.send(200, {"ok": True, "index": level_add(name)})
            elif u.path == "/api/level_delete":
                level_delete(name, q.get("level")); self.send(200, {"ok": True})
            elif u.path == "/api/level_move":
                level_move(name, q.get("level"), q.get("dir")); self.send(200, {"ok": True})
            elif u.path == "/api/audio":
                save_audio(name, json.loads(body)); self.send(200, {"ok": True})
            elif u.path == "/api/scene":
                data = json.loads(body)
                with open(level_path(name, q.get("level", 0)), "w", encoding="utf-8") as f:
                    json.dump(data, f, indent=1, ensure_ascii=False)
                self.send(200, {"ok": True})
            elif u.path == "/api/assets":
                self.send(200, {"ok": True, "saved": save_assets(name, json.loads(body))})
            elif u.path == "/api/character":
                d = json.loads(body)
                cerr = None
                if d.get("files"):                       # .obj/.mtl/.glb/.gltf/.bin/.stl/.ply (contenu en base64)
                    import base64
                    obj, mtl, cerr = meshimport.convert([(f["name"], base64.b64decode(f["data"])) for f in d["files"]])
                else:
                    obj, mtl = d.get("obj", ""), d.get("mtl")
                if cerr:
                    self.send(200, {"ok": False, "error": cerr, "tris": 0})
                else:
                    label = os.path.splitext(d["files"][0]["name"])[0] if d.get("files") else None
                    ok, err, n, note, cid = save_character(name, obj, mtl, d.get("id") or None, label)
                    self.send(200, {"ok": ok, "error": err, "tris": n, "note": note, "id": cid})
            elif u.path == "/api/character_set":
                self.send(200, {"ok": set_character(name, json.loads(body))})
            elif u.path == "/api/export_html":
                out = export_html(name)
                self.send(200, {"ok": True, "path": os.path.relpath(out, ROOT)})
            elif u.path == "/api/export":
                self.send(200, {"ok": True, "warnings": do_export(name)})
            elif u.path == "/api/build":
                target = q.get("target")
                if target not in TARGETS:
                    raise ValueError("Cible inconnue")
                ok, log, art = do_build(name, target)
                self.send(200, {"ok": ok, "log": log, "artifact": art})
            elif u.path == "/api/preview":      # aperçu PC : le vrai moteur C simulé, image PNG
                ok, log, _ = do_build(name, "host")
                if not ok:
                    return self.send(200, {"ok": False, "log": log})
                ppm = os.path.join(RUNTIME, "preview.ppm")
                frames = str(int(q.get("frames", 0)))
                code, out = run([os.path.join(RUNTIME, "ps_host"), frames, ppm], RUNTIME)
                if code != 0:
                    return self.send(200, {"ok": False, "log": out})
                self.send(200, ppm_to_png(ppm), "image/png")
            else:
                self.send(404, {"error": "introuvable"})
        except Exception as e:  # noqa: BLE001
            self.send(400, {"error": str(e)})


def open_ui(url, app):
    """--app : fenêtre sans barre d'onglets (Edge est présent sur tout Windows 10/11), sinon navigateur par défaut."""
    if app:
        cands = []
        if os.name == "nt":
            for base in (os.environ.get("ProgramFiles(x86)"), os.environ.get("ProgramFiles"), os.environ.get("LocalAppData")):
                if base:
                    cands += [os.path.join(base, "Microsoft", "Edge", "Application", "msedge.exe"),
                              os.path.join(base, "Google", "Chrome", "Application", "chrome.exe")]
        for exe in cands:
            if os.path.isfile(exe):
                subprocess.Popen([exe, "--app=" + url, "--window-size=1360,860"])
                return
    webbrowser.open(url)


if __name__ == "__main__":
    srv = ThreadingHTTPServer(("127.0.0.1", PORT), H)
    url = "http://127.0.0.1:%d" % PORT
    print("PlatformStudio : %s  (Ctrl+C pour quitter)" % url)
    if "--no-browser" not in sys.argv:
        threading.Timer(0.6, lambda: open_ui(url, "--app" in sys.argv)).start()
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
