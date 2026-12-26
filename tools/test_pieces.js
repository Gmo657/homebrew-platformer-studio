// Test du générateur de niveau et de la bibliothèque : chaque niveau doit être faisable (chemin départ -> arrivée)
// avec les limites de saut du moteur, et respecter les limites d'objets de l'exporteur.
const P = require("../editor/pieces.js");
const LIMITS = { key: 16, door: 16, power: 24, boss: 2, crumble: 32, boost: 32, portal: 32, coin: 256, enemy: 64, mover: 64, spring: 64, hazard: 128, box: 2048, checkpoint: 64 };
let fails = 0;
const fail = (m) => { console.log("ECHEC : " + m); fails++; };

function platforms(objs) {
  const out = [];
  for (const o of objs) {
    if (o.type === "box" || o.type === "crumble") out.push({ x0: o.pos[0] - o.size[0] / 2, x1: o.pos[0] + o.size[0] / 2, z0: o.pos[2] - o.size[2] / 2, z1: o.pos[2] + o.size[2] / 2, top: o.pos[1] + o.size[1] / 2 });
    else if (o.type === "mover") out.push({ x0: o.pos[0] - o.size[0] / 2 - o.range[0], x1: o.pos[0] + o.size[0] / 2 + o.range[0], z0: o.pos[2] - o.size[2] / 2 - o.range[2], z1: o.pos[2] + o.size[2] / 2 + o.range[2], top: o.pos[1] + o.size[1] / 2 });
  }
  return out;
}
const inside = (p, x, z) => x >= p.x0 - 0.01 && x <= p.x1 + 0.01 && z >= p.z0 - 0.01 && z <= p.z1 + 0.01;
function reachable(objs) {
  const pl = platforms(objs);
  const st = objs.find((o) => o.type === "start"), go = objs.find((o) => o.type === "goal");
  if (!st || !go) return "départ ou arrivée manquant";
  const has = (t, p) => objs.some((o) => o.type === t && inside(p, o.pos[0], o.pos[2]) && Math.abs(o.pos[1] - p.top) < 0.3);
  const si = pl.findIndex((p) => inside(p, st.pos[0], st.pos[2]) && Math.abs(p.top - st.pos[1]) < 0.1);
  const gi = pl.findIndex((p) => inside(p, go.pos[0], go.pos[2]) && Math.abs(p.top - go.pos[1]) < 0.1);
  if (si < 0 || gi < 0) return "départ ou arrivée hors plateforme";
  const seen = new Set([si]), q = [si];
  while (q.length) {
    const a = pl[q.shift()], spring = has("spring", a), boost = has("boost", a);
    pl.forEach((b, j) => {
      if (seen.has(j)) return;
      const dx = Math.max(0, a.x0 - b.x1, b.x0 - a.x1), dz = Math.max(0, a.z0 - b.z1, b.z0 - a.z1), g = Math.hypot(dx, dz), r = b.top - a.top;
      const ok = (r <= 1.2 && g <= (r > 0.4 ? 3.4 : 4.2)) || (spring && r <= 4.6 && g <= 3.2) || (boost && r <= 1.2 && g <= 7);
      if (ok) { seen.add(j); q.push(j); }
    });
  }
  return seen.has(gi) ? null : "arrivée inaccessible";
}
function limits(objs, tag) {
  const n = {}; objs.forEach((o) => { n[o.type] = (n[o.type] || 0) + 1; });
  for (const k in LIMITS) if ((n[k] || 0) > LIMITS[k]) fail(tag + " : trop de " + k + " (" + n[k] + ")");
  if (objs.some((o) => o.pos.some((v) => !Number.isFinite(v)))) fail(tag + " : coordonnée invalide");
}

let total = 0;
for (let seed = 1; seed <= 300; seed++) {
  for (const diff of [1, 2, 3]) {
    const boss = seed % 3 === 0, len = 3 + (seed % 15);
    const lv = P.generate(seed, { length: len, difficulty: diff, boss });
    const tag = `graine ${seed} difficulté ${diff} longueur ${len}${boss ? " boss" : ""}`;
    const e = reachable(lv.objects); if (e) fail(tag + " : " + e);
    limits(lv.objects, tag); total++;
    if (boss && !lv.objects.some((o) => o.type === "boss")) fail(tag + " : pas de boss");
  }
}
const a = JSON.stringify(P.generate(42, { length: 8 })), b = JSON.stringify(P.generate(42, { length: 8 })), c = JSON.stringify(P.generate(43, { length: 8 }));
if (a !== b) fail("même graine, niveaux différents");
if (a === c) fail("graines différentes, niveaux identiques");
// bibliothèque : chaque morceau se pose sans valeurs invalides et contient au moins une plateforme
for (const k of Object.keys(P.PIECES)) {
  const objs = P.place(k, 3, 2, -5, 7);
  if (!objs.some((o) => o.type === "box" || o.type === "crumble" || o.type === "mover")) fail("morceau " + k + " sans plateforme");
  limits(objs, "morceau " + k);
}
if (!fails) console.log("OK : %d niveaux aléatoires faisables, %d morceaux", total, Object.keys(P.PIECES).length);
process.exit(fails ? 1 : 0);
