/* Bibliothèque de morceaux de niveau + générateur de niveau aléatoire.
 * Chaque morceau est bâti le long de l'axe -z à partir d'un curseur {x, y, z} (bord avant de la dernière plateforme) ;
 * tous les écarts respectent les limites du saut (écart <= 4.2, <= 3.4 si la montée dépasse 0.4, montée <= 1.2),
 * sauf avec un ressort (montée jusqu'à 4.5) ou un tapis d'accélération (grand écart). Le générateur enchaîne des morceaux. */
(function (root) {
  const GRASS = "#5DB04A", STONE = "#9A9AA8", SAND = "#E3C77A", ICE = "#E8F4FA", ROCK = "#6B4A4A", WOOD = "#B98A56", MINT = "#7FD6B0", CANDY = "#F2A6C6";
  const THEMES = [
    { name: "Prairie", sky: "#7EC8F0", cols: [GRASS, STONE] },
    { name: "Désert", sky: "#F2C98A", cols: [SAND, WOOD] },
    { name: "Neige", sky: "#BFD8F0", cols: [ICE, STONE] },
    { name: "Volcan", sky: "#5A2A2A", cols: [ROCK, STONE] },
    { name: "Bonbons", sky: "#F7C6E0", cols: [CANDY, MINT] },
  ];

  function rng(seed) {                                    // mulberry32 : même graine = même niveau
    let a = (seed >>> 0) || 1;
    const f = () => { a = (a + 0x6D2B79F5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
    f.int = (lo, hi) => lo + Math.floor(f() * (hi - lo + 1));
    f.pick = (arr) => arr[Math.floor(f() * arr.length)];
    return f;
  }

  const add = (c, o) => c.out.push(o);
  function gap(c, g, dy) { c.z -= g; c.y += dy || 0; }
  function plat(c, w, l, col, dx) {                       // plateforme devant le curseur ; renvoie son centre
    c.x += dx || 0;
    const ctr = [c.x, c.y, c.z - l / 2];
    add(c, { type: "box", pos: [ctr[0], c.y - 0.5, ctr[2]], size: [w, 1, l], color: col || c.col });
    c.z -= l; c.last = { ctr, w, l };
    return ctr;
  }
  const at = (c, t, ctr, dx, dz, extra) => add(c, Object.assign({ type: t, pos: [ctr[0] + (dx || 0), ctr[1], ctr[2] + (dz || 0)] }, extra || {}));
  function coins(c, ctr, n, along, off) {
    for (let i = 0; i < n; i++) {
      const d = (i - (n - 1) / 2) * 1.6;
      add(c, { type: "coin", pos: [ctr[0] + (along === "x" ? d : off || 0), ctr[1] + 1.3, ctr[2] + (along === "z" ? d : 0)] });
    }
  }

  // build(c, r, lead) : lead = écart avant le morceau (0 quand on le pose à la main depuis la bibliothèque)
  const PIECES = {
    plate: { label: "Plateforme + pièces", icon: "🟩", diff: 1, w: 3, build(c, r, lead) { gap(c, lead); const p = plat(c, r.int(5, 7), r.int(5, 7)); coins(c, p, 3, "z"); } },
    stairs: { label: "Escalier", icon: "🪜", diff: 1, w: 2, build(c, r, lead) {
      const n = r.int(3, 5);
      for (let i = 0; i < n; i++) { gap(c, i === 0 ? lead : 2.0, i === 0 ? 0 : 0.8); const p = plat(c, 4, 4); if (i % 2) coins(c, p, 2, "z"); }
    } },
    bridge: { label: "Pont étroit", icon: "🌉", diff: 2, w: 2, build(c, r, lead) { gap(c, lead + 0.4); const p = plat(c, 2, r.int(9, 12), c.col2); coins(c, p, 4, "z"); gap(c, 0); plat(c, 5, 4); } },
    zigzag: { label: "Zigzag", icon: "〰️", diff: 1, w: 3, build(c, r, lead) {
      const n = r.int(3, 5);
      for (let i = 0; i < n; i++) { gap(c, i === 0 ? lead : 2.0); const p = plat(c, 4, 4, null, i === 0 ? 0 : (i % 2 ? 2.5 : -2.5)); coins(c, p, 1, "z"); }
    } },
    crumbles: { label: "Tuiles fragiles", icon: "🟫", diff: 2, w: 2, build(c, r, lead) {
      const n = r.int(3, 4); gap(c, lead);
      const z0 = c.z;
      for (let i = 0; i < n; i++) {
        const cz = c.z - 1.5;
        add(c, { type: "crumble", pos: [c.x, c.y - 0.3, cz], size: [3, 0.6, 3], color: "#C89B5A" });
        add(c, { type: "coin", pos: [c.x, c.y + 1.2, cz] });
        c.z -= 4.2;
      }
      c.z = z0 - (n - 1) * 4.2 - 3; c.last = { ctr: [c.x, c.y, c.z], w: 3, l: 3 };
      gap(c, 1.4); plat(c, 5, 4);
    } },
    spring: { label: "Ressort (montée)", icon: "🔼", diff: 1, w: 2, build(c, r, lead) {
      gap(c, lead); const p = plat(c, 4, 4, c.col2); at(c, "spring", p);
      gap(c, 2.4, 4.5); const q = plat(c, 5, 5); coins(c, q, 3, "x");
    } },
    mover: { label: "Plateforme mobile", icon: "↔️", diff: 2, w: 2, build(c, r, lead) {
      gap(c, lead); const G = 8.0;
      add(c, { type: "mover", pos: [c.x, c.y - 0.3, c.z - G / 2], size: [3, 0.6, 3], color: "#8A8AD0", range: [0, 0, G / 2 - 1.5], speed: 0.9 + r() * 0.6 });
      c.z -= G; const p = plat(c, 6, 5); coins(c, p, 3, "x");
    } },
    enemies: { label: "Ennemis", icon: "👾", diff: 2, w: 3, build(c, r, lead) {
      gap(c, lead); const p = plat(c, 7, 9);
      at(c, "enemy", p, 0, 1.5, { range: [r.pick([0, 2]), 0, r.pick([2.5, 0])] });
      if (r() < 0.5) at(c, "enemy", p, 0, -2.5, { range: [2, 0, 0] });
      coins(c, p, 3, "x", 3);
    } },
    lava: { label: "Zone de lave", icon: "🔥", diff: 3, w: 2, build(c, r, lead) {
      gap(c, lead); const p = plat(c, 7, 10, ROCK);
      at(c, "hazard", p, -2, 3, { size: [3, 0.4, 3], color: "#D02020" }); at(c, "hazard", p, 2, -3, { size: [3, 0.4, 3], color: "#D02020" });
      coins(c, p, 3, "z");
    } },
    boost: { label: "Tapis + grand saut", icon: "⏩", diff: 2, w: 1, build(c, r, lead) {
      gap(c, lead); const p = plat(c, 6, 6, STONE); at(c, "boost", p, 0, 2, { yaw: 0 });
      gap(c, 6.5); const q = plat(c, 7, 7); coins(c, q, 3, "z");
    } },
    tower: { label: "Tour à ressorts", icon: "🗼", diff: 3, w: 1, build(c, r, lead) {
      gap(c, lead);
      for (let i = 0; i < 2; i++) { const p = plat(c, 4, 4, STONE); at(c, "spring", p); gap(c, 2.4, 4.5); }
      const q = plat(c, 5, 5); coins(c, q, 3, "x"); add(c, { type: "power", pos: [q[0], q[1], q[2] - 1], kind: 3 });
    } },
    checkpoint: { label: "Point de passage", icon: "🚩", diff: 1, w: 1, build(c, r, lead) { gap(c, lead); const p = plat(c, 6, 6); at(c, "checkpoint", p); at(c, "power", p, 2, 0, { kind: r.int(1, 2) }); } },
    arena: { label: "Arène de boss", icon: "👹", diff: 3, w: 0, build(c, r, lead) {
      gap(c, lead); const p = plat(c, 16, 16, STONE);
      at(c, "boss", p, 0, 0, { range: [6, 0, 6], hp: 3 });
      add(c, { type: "goal", pos: [p[0], p[1], p[2] - 6.5] });
    } },
  };

  function newCursor(x, y, z, th) { return { x, y, z, out: [], col: th.cols[0], col2: th.cols[1], last: null }; }

  // Niveau aléatoire : { name, sky, objects }. opts : length (morceaux), difficulty 1..3, boss (bool), theme (index)
  function generate(seed, opts) {
    opts = opts || {};
    const r = rng(seed), th = THEMES[(opts.theme >= 0 ? opts.theme : r.int(0, THEMES.length - 1)) % THEMES.length];
    const len = Math.max(3, Math.min(20, opts.length || 8)), diff = Math.max(1, Math.min(3, opts.difficulty || 2));
    const c = newCursor(0, 0, 0, th);
    const s = plat(c, 8, 8); add(c, { type: "start", pos: [s[0], s[1], s[2] + 2] }); coins(c, s, 3, "x", -2);
    const pool = Object.keys(PIECES).filter((k) => PIECES[k].w > 0 && PIECES[k].diff <= diff);
    const bag = []; pool.forEach((k) => { for (let i = 0; i < PIECES[k].w; i++) bag.push(k); });
    let prev = "", cpDone = false;
    for (let i = 0; i < len; i++) {
      let k = r.pick(bag); if (k === prev && r() < 0.7) k = r.pick(bag);
      if (!cpDone && i >= len / 2) { k = "checkpoint"; cpDone = true; }
      PIECES[k].build(c, r, 2.2); prev = k;
    }
    if (opts.boss) PIECES.arena.build(c, r, 2.2);
    else { gap(c, 2.2); const g = plat(c, 7, 7); add(c, { type: "goal", pos: [g[0], g[1], g[2]] }); }
    return { name: ("Aléatoire " + (seed % 1000)).slice(0, 24), sky: th.sky, objects: c.out, theme: th.name };
  }

  // Pose un morceau depuis la bibliothèque : renvoie les objets, le curseur (x, y, z) étant le bord de départ
  function place(name, x, y, z, seed) {
    const th = THEMES[0], c = newCursor(x, y, z, th);
    PIECES[name].build(c, rng(seed || 1), 0);
    return c.out;
  }

  const api = { PIECES, THEMES, generate, place, rng };
  if (typeof module !== "undefined" && module.exports) module.exports = api; else root.Pieces = api;
})(typeof window !== "undefined" ? window : globalThis);
