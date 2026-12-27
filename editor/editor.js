"use strict";
// Éditeur 3D sans dépendance (canvas 2D, algorithme du peintre). Repère : main droite, Y vers le haut,
// identique au moteur C (runtime/src/render.c).
const $ = (s) => document.querySelector(s);
const cv = $("#view"), ov = $("#ov"), ctx = ov.getContext("2d");
const gl = cv.getContext("webgl", { antialias: true });
let scene = { name: "niveau", sky: "#7EC8F0", objects: [] };
let sel = -1;
const cam = { yaw: 0.6, pitch: 0.55, dist: 22, target: [4, 1, -2] };

const DEFAULTS = {
  box:   () => ({ type: "box", pos: [0, 0, 0], size: [4, 1, 4], color: "#5DB04A" }),
  coin:  () => ({ type: "coin", pos: [0, 1.5, 0] }),
  enemy: () => ({ type: "enemy", pos: [0, 0, 0], range: [2, 0, 0] }),
  start: () => ({ type: "start", pos: [0, 0, 0] }),
  goal:  () => ({ type: "goal", pos: [0, 0, 0] }),
  checkpoint: () => ({ type: "checkpoint", pos: [0, 0, 0] }),
  mover: () => ({ type: "mover", pos: [0, 0, 0], size: [3, 0.6, 3], color: "#8A8AD0", range: [4, 0, 0], speed: 1 }),
  spring: () => ({ type: "spring", pos: [0, 0, 0] }),
  hazard: () => ({ type: "hazard", pos: [0, 0, 0], size: [3, 0.4, 3], color: "#D02020" }),
  key:   () => ({ type: "key", pos: [0, 1.2, 0] }),
  door:  () => ({ type: "door", pos: [0, 2, 0], size: [3, 4, 0.5], color: "#D4A82A" }),
  crumble: () => ({ type: "crumble", pos: [0, 0, 0], size: [3, 0.6, 3], color: "#C89B5A" }),
  boost: () => ({ type: "boost", pos: [0, 0, 0], yaw: 0 }),
  portal: () => ({ type: "portal", pos: [0, 0, 0], link: 1 }),
  power: () => ({ type: "power", pos: [0, 1, 0], kind: 1 }),
  boss:  () => ({ type: "boss", pos: [0, 0, 0], range: [6, 0, 6], hp: 3 }),
};

// Boîte visuelle d'un objet : centre, taille, couleur (mêmes dimensions que le jeu)
function boxOf(o) {
  const [x, y, z] = o.pos;
  switch (o.type) {
    case "box":   return { c: [x, y, z], s: o.size, col: o.color || "#909090" };
    case "coin":  return { c: [x, y, z], s: [0.4, 0.55, 0.55], col: "#FFD21E" };
    case "enemy": return { c: [x, y + 0.45, z], s: [0.9, 0.9, 0.9], col: "#C03030" };
    case "start": return { c: [x, y + 0.8, z], s: [0.8, 1.6, 0.8], col: "#2F6FDB" };
    case "goal":  return { c: [x, y + 1.5, z], s: [0.3, 3, 0.3], col: "#30C050" };
    case "checkpoint": return { c: [x, y + 1, z], s: [0.3, 2, 0.3], col: "#3060E0" };
    case "mover": return { c: [x, y, z], s: o.size, col: o.color || "#8A8AD0" };
    case "hazard": return { c: [x, y, z], s: o.size, col: o.color || "#D02020" };
    case "key":   return { c: [x, y, z], s: [0.3, 0.6, 0.2], col: "#FFD21E" };
    case "door":  return { c: [x, y, z], s: o.size, col: o.color || "#D4A82A" };
    case "crumble": return { c: [x, y, z], s: o.size, col: o.color || "#C89B5A" };
    case "boost": return { c: [x, y + 0.06, z], s: [1.2, 0.12, 1.2], col: "#18C8E8" };
    case "portal": return { c: [x, y + 0.06, z], s: [1.4, 0.12, 1.4], col: ["#B050FF", "#30D0FF", "#FF60B0", "#80FF60"][((o.link || 1) - 1) & 3] };
    case "power": return { c: [x, y + 0.4, z], s: [0.5, 0.5, 0.5], col: ["#30E0FF", "#40E070", "#4080FF", "#FF4060"][((o.kind || 1) - 1) & 3] };
    case "boss":  return { c: [x, y + 1, z], s: [2, 2, 2], col: "#8A2A9A" };
    case "spring": return { c: [x, y + 0.15, z], s: [0.9, 0.3, 0.9], col: "#FF8A20" };
  }
}

// ---------- maths ----------
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const mul = (a, k) => [a[0] * k, a[1] * k, a[2] * k];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = (a) => { const l = Math.hypot(...a) || 1; return mul(a, 1 / l); };

function basis() {
  const cp = Math.cos(cam.pitch);
  const eye = add(cam.target, mul([cp * Math.sin(cam.yaw), Math.sin(cam.pitch), cp * Math.cos(cam.yaw)], cam.dist));
  const fwd = norm(sub(cam.target, eye));
  const right = norm(cross(fwd, [0, 1, 0]));
  const up = cross(right, fwd);
  const f = (cv.height * 0.5) / Math.tan((50 * Math.PI) / 360);
  return { eye, fwd, right, up, f };
}
function toView(B, p) { const r = sub(p, B.eye); return [dot(r, B.right), dot(r, B.up), dot(r, B.fwd)]; }
function toScreen(B, v) { return [cv.width / 2 + (v[0] / v[2]) * B.f, cv.height / 2 - (v[1] / v[2]) * B.f]; }
function rayAt(B, mx, my) {
  const nx = (mx - cv.width / 2) / B.f, ny = -(my - cv.height / 2) / B.f;
  return { o: B.eye, d: norm(add(add(B.fwd, mul(B.right, nx)), mul(B.up, ny))) };
}
function rayBox(r, b) {
  let t0 = 0, t1 = 1e9;
  for (let i = 0; i < 3; i++) {
    const lo = b.c[i] - b.s[i] / 2, hi = b.c[i] + b.s[i] / 2;
    if (Math.abs(r.d[i]) < 1e-9) { if (r.o[i] < lo || r.o[i] > hi) return null; continue; }
    let a = (lo - r.o[i]) / r.d[i], c = (hi - r.o[i]) / r.d[i];
    if (a > c) [a, c] = [c, a];
    t0 = Math.max(t0, a); t1 = Math.min(t1, c);
    if (t0 > t1) return null;
  }
  return t0;
}

// ---------- rendu WebGL ----------
// Un cube unitaire partagé + une matrice MVP par objet ; l'ombrage plat est calculé dans le shader
// (même éclairage que le moteur du jeu).
const VS = `attribute vec3 p; attribute vec3 n; uniform mat4 mvp; uniform vec3 nm0; varying float k;
void main(){ gl_Position = mvp * vec4(p,1.0); float d = max(0.0, dot(n, normalize(vec3(0.42,0.8,0.43))));
 k = 0.48 + 0.6 * d; }`;
const FS = `precision mediump float; uniform vec3 col; varying float k; void main(){ gl_FragColor = vec4(min(col * k, 1.0), 1.0); }`;
const VSL = `attribute vec3 p; uniform mat4 mvp; void main(){ gl_Position = mvp * vec4(p,1.0); }`;
const FSL = `precision mediump float; uniform vec4 col; void main(){ gl_FragColor = col; }`;
function prog(vs, fs) {
  const mk = (t, s) => { const x = gl.createShader(t); gl.shaderSource(x, s); gl.compileShader(x);
    if (!gl.getShaderParameter(x, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(x)); return x; };
  const pr = gl.createProgram(); gl.attachShader(pr, mk(gl.VERTEX_SHADER, vs)); gl.attachShader(pr, mk(gl.FRAGMENT_SHADER, fs));
  gl.linkProgram(pr); return pr;
}
const P3 = prog(VS, FS), PL = prog(VSL, FSL);
const VSM = `attribute vec3 p; attribute vec3 n; attribute vec3 c; uniform mat4 mvp; varying vec3 vn; varying vec3 vc;
void main(){ gl_Position = mvp * vec4(p,1.0); vn = n; vc = c; }`;
const FSM = `precision mediump float; varying vec3 vn; varying vec3 vc;
void main(){ vec3 n = normalize(vn); if (!gl_FrontFacing) n = -n;
 float k = 0.48 + 0.6 * max(0.0, dot(n, normalize(vec3(0.42,0.8,0.43)))); gl_FragColor = vec4(min(vc * k, 1.0), 1.0); }`;
const PM = prog(VSM, FSM);
let charBuf = null, charCount = 0;
function setCharMesh(tris) {           // tris = [[9 flottants, couleur], ...] (même repère que le moteur)
  charCount = tris.length * 3;
  if (!tris.length) { charBuf = null; return; }
  const d = [];
  for (const [v, col] of tris) {
    const a = v.slice(0, 3), b = v.slice(3, 6), c = v.slice(6, 9);
    const n = norm(cross(sub(b, a), sub(c, a))), rgb = hex3("#" + col.toString(16).padStart(6, "0"));
    for (const p of [a, b, c]) d.push(...p, ...n, ...rgb);
  }
  charBuf = charBuf || gl.createBuffer();
  gl.bindBuffer(gl.ARRAY_BUFFER, charBuf); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(d), gl.STATIC_DRAW);
}
const FACES = [
  [[1, 0, 0], [[1, -1, -1], [1, 1, -1], [1, 1, 1], [1, -1, 1]]],
  [[-1, 0, 0], [[-1, -1, -1], [-1, -1, 1], [-1, 1, 1], [-1, 1, -1]]],
  [[0, 1, 0], [[-1, 1, -1], [-1, 1, 1], [1, 1, 1], [1, 1, -1]]],
  [[0, -1, 0], [[-1, -1, -1], [1, -1, -1], [1, -1, 1], [-1, -1, 1]]],
  [[0, 0, 1], [[-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]]],
  [[0, 0, -1], [[-1, -1, -1], [-1, 1, -1], [1, 1, -1], [1, -1, -1]]],
];
const cubeData = [];
for (const [n, cs] of FACES) for (const i of [0, 1, 2, 0, 2, 3]) cubeData.push(...cs[i].map((v) => v * 0.5), ...n);
const cubeBuf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, cubeBuf); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(cubeData), gl.STATIC_DRAW);
const wire = [];
for (let i = 0; i < 8; i++) for (const bit of [1, 2, 4]) if (!(i & bit)) {
  const P = (k) => [(k & 1 ? 0.5 : -0.5), (k & 2 ? 0.5 : -0.5), (k & 4 ? 0.5 : -0.5)];
  wire.push(...P(i), ...P(i | bit));
}
const wireBuf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, wireBuf); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(wire), gl.STATIC_DRAW);
const grid = [];
for (let i = -40; i <= 40; i += 2) grid.push(i, -0.01, -40, i, -0.01, 40, -40, -0.01, i, 40, -0.01, i);
const gridBuf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, gridBuf); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(grid), gl.STATIC_DRAW);
const axBuf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, axBuf);
gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, 0.02, 0, 6, 0.02, 0, 0, 0.02, 0, 0, 0.02, 6]), gl.STATIC_DRAW);

// matrices colonne-major
function mmul(a, b) { const o = new Float32Array(16);
  for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) { let s = 0; for (let k = 0; k < 4; k++) s += a[k * 4 + r] * b[c * 4 + k]; o[c * 4 + r] = s; } return o; }
function persp(fovDeg, asp, n, f) { const t = 1 / Math.tan((fovDeg * Math.PI) / 360), m = new Float32Array(16);
  m[0] = t / asp; m[5] = t; m[10] = (f + n) / (n - f); m[11] = -1; m[14] = (2 * f * n) / (n - f); return m; }
function lookAt(B) { const m = new Float32Array(16), { right: r, up: u, fwd: f, eye: e } = B;
  m[0] = r[0]; m[4] = r[1]; m[8] = r[2]; m[12] = -dot(r, e);
  m[1] = u[0]; m[5] = u[1]; m[9] = u[2]; m[13] = -dot(u, e);
  m[2] = -f[0]; m[6] = -f[1]; m[10] = -f[2]; m[14] = dot(f, e); m[15] = 1; return m; }
function model(c, s) { const m = new Float32Array(16); m[0] = s[0]; m[5] = s[1]; m[10] = s[2]; m[15] = 1; m[12] = c[0]; m[13] = c[1]; m[14] = c[2]; return m; }
const hex3 = (h) => { const n = parseInt(h.slice(1), 16); return [(n >> 16 & 255) / 255, (n >> 8 & 255) / 255, (n & 255) / 255]; };

function bindAttr(pr, name, size, stride, off) {
  const l = gl.getAttribLocation(pr, name); if (l < 0) return;
  gl.enableVertexAttribArray(l); gl.vertexAttribPointer(l, size, gl.FLOAT, false, stride, off);
}
function draw() {
  const B = basis(), VP = mmul(persp(50, cv.width / cv.height, 0.1, 400), lookAt(B));
  const bg = hex3(scene.sky);
  gl.viewport(0, 0, cv.width, cv.height); gl.clearColor(bg[0], bg[1], bg[2], 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
  gl.enable(gl.DEPTH_TEST); gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK);

  // grille et axes
  gl.disable(gl.CULL_FACE); gl.useProgram(PL);
  gl.uniformMatrix4fv(gl.getUniformLocation(PL, "mvp"), false, VP);
  gl.bindBuffer(gl.ARRAY_BUFFER, gridBuf); bindAttr(PL, "p", 3, 12, 0);
  gl.uniform4f(gl.getUniformLocation(PL, "col"), 1, 1, 1, 0.35); gl.drawArrays(gl.LINES, 0, grid.length / 3);
  gl.bindBuffer(gl.ARRAY_BUFFER, axBuf); bindAttr(PL, "p", 3, 12, 0);
  gl.uniform4f(gl.getUniformLocation(PL, "col"), 0.9, 0.2, 0.2, 1); gl.drawArrays(gl.LINES, 0, 2);
  gl.uniform4f(gl.getUniformLocation(PL, "col"), 0.25, 0.4, 0.95, 1); gl.drawArrays(gl.LINES, 2, 2);

  // objets : un seul cube partagé
  gl.enable(gl.CULL_FACE); gl.useProgram(P3);
  gl.bindBuffer(gl.ARRAY_BUFFER, cubeBuf); bindAttr(P3, "p", 3, 24, 0); bindAttr(P3, "n", 3, 24, 12);
  const uM = gl.getUniformLocation(P3, "mvp"), uC = gl.getUniformLocation(P3, "col");
  for (const o of scene.objects) {
    if (o.type === "start" && charBuf) continue;                 // remplacé par le personnage importé
    const b = boxOf(o);
    gl.uniformMatrix4fv(uM, false, mmul(VP, model(b.c, b.s)));
    gl.uniform3fv(uC, hex3(b.col)); gl.drawArrays(gl.TRIANGLES, 0, 36);
  }
  const st = scene.objects.find((o) => o.type === "start");
  if (charBuf && st) {                                            // personnage importé au point de départ
    gl.disable(gl.CULL_FACE); gl.useProgram(PM);
    const m = new Float32Array(16); m[0] = m[5] = m[10] = m[15] = 1; m[12] = st.pos[0]; m[13] = st.pos[1]; m[14] = st.pos[2];
    gl.bindBuffer(gl.ARRAY_BUFFER, charBuf);
    bindAttr(PM, "p", 3, 36, 0); bindAttr(PM, "n", 3, 36, 12); bindAttr(PM, "c", 3, 36, 24);
    gl.uniformMatrix4fv(gl.getUniformLocation(PM, "mvp"), false, mmul(VP, m));
    gl.drawArrays(gl.TRIANGLES, 0, charCount); gl.enable(gl.CULL_FACE);
  }
  const mv = scene.objects[sel];
  if (mv && mv.type === "mover") {                                // extrémités de la course (fantômes filaires)
    gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE); gl.useProgram(PL);
    gl.bindBuffer(gl.ARRAY_BUFFER, wireBuf); bindAttr(PL, "p", 3, 12, 0);
    gl.uniform4f(gl.getUniformLocation(PL, "col"), 0.6, 0.6, 1, 1);
    for (const sgn of [-1, 1]) {
      const c = [mv.pos[0] + sgn * mv.range[0], mv.pos[1] + sgn * mv.range[1], mv.pos[2] + sgn * mv.range[2]];
      gl.uniformMatrix4fv(gl.getUniformLocation(PL, "mvp"), false, mmul(VP, model(c, mv.size)));
      gl.drawArrays(gl.LINES, 0, 24);
    }
    gl.enable(gl.DEPTH_TEST);
  }
  if (sel >= 0 && scene.objects[sel]) {                      // contour de sélection (par-dessus)
    const b = boxOf(scene.objects[sel]); gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE); gl.useProgram(PL);
    gl.bindBuffer(gl.ARRAY_BUFFER, wireBuf); bindAttr(PL, "p", 3, 12, 0);
    gl.uniformMatrix4fv(gl.getUniformLocation(PL, "mvp"), false, mmul(VP, model(b.c, b.s.map((v) => v * 1.01))));
    gl.uniform4f(gl.getUniformLocation(PL, "col"), 1, 0.88, 0.25, 1); gl.drawArrays(gl.LINES, 0, 24);
  }
  // étiquettes (canvas 2D superposé)
  ctx.clearRect(0, 0, ov.width, ov.height); ctx.fillStyle = "#000b"; ctx.font = "11px sans-serif";
  scene.objects.forEach((o) => {
    if (o.type === "start" || o.type === "goal") {
      const b = boxOf(o), v = toView(B, [b.c[0], b.c[1] + b.s[1] / 2 + 0.4, b.c[2]]);
      if (v[2] > 0.1) { const p = toScreen(B, v); ctx.fillText(o.type === "start" ? "DÉPART" : "ARRIVÉE", p[0] - 20, p[1]); }
    }
  });
}

// ---------- interaction ----------
let drag = null;
const snap = (v) => Math.round(v * 2) / 2;
function mpos(e) { const r = cv.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; }
function pick(mx, my) {
  const r = rayAt(basis(), mx, my); let best = -1, bt = 1e9;
  scene.objects.forEach((o, i) => { const t = rayBox(r, boxOf(o)); if (t !== null && t < bt) { bt = t; best = i; } });
  return { i: best, r, t: bt };
}
cv.addEventListener("contextmenu", (e) => e.preventDefault());
cv.addEventListener("mousedown", (e) => {
  const [mx, my] = mpos(e);
  if (e.button === 0 && !e.shiftKey) {
    const h = pick(mx, my);
    select(h.i);
    if (h.i >= 0) {
      const o = scene.objects[h.i], hit = add(h.r.o, mul(h.r.d, h.t));
      pushUndo();
      drag = { mode: "move", y: hit[1], off: [hit[0] - o.pos[0], hit[2] - o.pos[2]] };
    } else drag = { mode: "orbit", x: mx, y: my };
  } else drag = { mode: "pan", x: mx, y: my };
});
window.addEventListener("mouseup", () => { drag = null; });
window.addEventListener("mousemove", (e) => {
  if (!drag) return;
  const [mx, my] = mpos(e);
  if (drag.mode === "orbit") {
    cam.yaw -= (mx - drag.x) * 0.008;
    cam.pitch = Math.max(0.05, Math.min(1.5, cam.pitch + (my - drag.y) * 0.008));
    drag.x = mx; drag.y = my;
  } else if (drag.mode === "pan") {
    const B = basis(), k = cam.dist * 0.0015;
    const fl = norm([B.fwd[0], 0, B.fwd[2]]);
    cam.target = add(add(cam.target, mul(B.right, -(mx - drag.x) * k)), mul(fl, (my - drag.y) * k));
    drag.x = mx; drag.y = my;
  } else if (drag.mode === "move" && sel >= 0) {
    const r = rayAt(basis(), mx, my);
    if (Math.abs(r.d[1]) > 1e-4) {
      const t = (drag.y - r.o[1]) / r.d[1];
      if (t > 0) {
        const o = scene.objects[sel];
        o.pos[0] = snap(r.o[0] + r.d[0] * t - drag.off[0]);
        o.pos[2] = snap(r.o[2] + r.d[2] * t - drag.off[1]);
        refreshInspector();
      }
    }
  }
  draw();
});
cv.addEventListener("wheel", (e) => {
  e.preventDefault();
  cam.dist = Math.max(3, Math.min(120, cam.dist * (e.deltaY > 0 ? 1.1 : 0.9)));
  draw();
}, { passive: false });

window.addEventListener("keydown", (e) => {
  if (e.key === "Escape" && !$("#pv").hidden) { if (playMode === "level") closePlay(); return; }
  if (e.ctrlKey && e.key === "s") { e.preventDefault(); save(); return; }
  if (!/INPUT|TEXTAREA/.test(document.activeElement.tagName) && e.ctrlKey && (e.key === "z" || e.key === "y")) { e.preventDefault(); e.key === "z" ? undo() : redo(); return; }
  if (/INPUT|TEXTAREA/.test(document.activeElement.tagName)) return;
  if (e.ctrlKey && e.key === "d") { e.preventDefault(); duplicate(); return; }
  if (sel < 0) return;
  const o = scene.objects[sel], m = { ArrowLeft: [0, -0.5], ArrowRight: [0, 0.5], ArrowUp: [2, -0.5], ArrowDown: [2, 0.5], PageUp: [1, 0.5], PageDown: [1, -0.5] }[e.key];
  if (m) { e.preventDefault(); pushUndo(); o.pos[m[0]] += m[1]; refreshInspector(); draw(); }
  if (e.key === "Delete" || e.key === "Backspace") remove();
});

// ---------- annuler / rétablir ----------
const undoStack = [], redoStack = [];
const snapshot = () => JSON.stringify(scene.objects);
function pushUndo() { undoStack.push(snapshot()); if (undoStack.length > 100) undoStack.shift(); redoStack.length = 0; }
function restore(str) { scene.objects = JSON.parse(str); sel = Math.min(sel, scene.objects.length - 1); $("#inspector").dataset.sel = ""; select(sel); }
function undo() { if (!undoStack.length) return; redoStack.push(snapshot()); restore(undoStack.pop()); }
function redo() { if (!redoStack.length) return; undoStack.push(snapshot()); restore(redoStack.pop()); }

// ---------- objets ----------
function add_(type) {
  pushUndo();
  const o = DEFAULTS[type]();
  if (type === "start" || type === "goal") scene.objects = scene.objects.filter((x) => x.type !== type);
  const t = cam.target;
  o.pos = [snap(t[0]), type === "box" ? snap(t[1] - 0.5) : snap(t[1]), snap(t[2])];
  scene.objects.push(o);
  select(scene.objects.indexOf(o)); draw();
}
function duplicate() {
  if (sel < 0) return;
  pushUndo();
  const c = JSON.parse(JSON.stringify(scene.objects[sel]));
  c.pos[0] += 1; c.pos[2] += 1;
  scene.objects.push(c); select(scene.objects.length - 1); draw();
}
function remove() { if (sel < 0) return; pushUndo(); scene.objects.splice(sel, 1); select(-1); draw(); }
function select(i) { sel = i; refreshInspector(); draw(); }

const LABELS = { box: "Plateforme", coin: "Pièce", enemy: "Ennemi", start: "Départ", goal: "Arrivée", checkpoint: "Checkpoint", mover: "Plateforme mobile", spring: "Ressort", hazard: "Danger", crumble: "Plateforme fragile", key: "Clé", door: "Porte", boost: "Tapis d'accélération", portal: "Portail", power: "Pouvoir", boss: "Boss" };
function numRow(label, arr, key) {
  return `<div class="row"><span>${label}</span>` + [0, 1, 2].map((i) =>
    `<input type="number" step="0.5" data-k="${key}" data-i="${i}" value="${arr[i]}" style="width:56px">`).join("") + "</div>";
}
function refreshInspector() {
  const el = $("#inspector"), o = scene.objects[sel];
  if (!o) { el.innerHTML = "<i>Cliquez sur un objet.</i>"; return; }
  if (el.dataset.sel === String(sel) && el.contains(document.activeElement)) {
    el.querySelectorAll("input[data-k]").forEach((inp) => { if (inp !== document.activeElement) inp.value = o[inp.dataset.k][inp.dataset.i]; });
    return;
  }
  el.dataset.sel = sel;
  el.innerHTML = `<b>${LABELS[o.type]}</b>` + numRow("Pos.", o.pos, "pos") +
    (["box", "mover", "hazard", "crumble", "door"].includes(o.type) ? numRow("Taille", o.size, "size") + `<label>Couleur <input type="color" id="col" value="${o.color}"></label>` : "") +
    (o.type === "enemy" ? numRow("Patr.", o.range, "range") : "") +
    (o.type === "boss" ? numRow("Arène ±", o.range, "range") + `<label>Points de vie <input type="number" step="1" min="1" max="9" id="bhp" value="${o.hp ?? 3}"></label><small>Le boss se bat en sautant dessus (comme un ennemi). L'arrivée du niveau ne s'active qu'une fois le boss vaincu. 2 boss maximum par niveau.</small>` : "") +
    (o.type === "boost" ? `<label>Cap (°) <input type="number" step="15" id="yaw" value="${o.yaw ?? 0}"></label><small>0° = vers -Z (« devant » au départ)</small>` : "") +
    (o.type === "portal" ? `<label>Paire n° <input type="number" step="1" min="1" id="lnk" value="${o.link ?? 1}"></label><small>Deux portails avec le même numéro sont reliés.</small>` : "") +
    (o.type === "power" ? `<label>Type <select id="pwk">${["Vitesse (8 s)", "Grand saut (10 s)", "Bouclier (20 s)", "Coeur (+1 vie)"].map((t, i) => `<option value="${i + 1}"${(o.kind ?? 1) === i + 1 ? " selected" : ""}>${t}</option>`).join("")}</select></label><small>Le coeur ne sert que si « Vies par niveau » est supérieur à 0.</small>` : "") +
    (o.type === "mover" ? numRow("Course", o.range, "range") + `<label>Vitesse <input type="number" step="0.1" id="spd" value="${o.speed ?? 1}"></label>` : "");
  el.querySelectorAll("input[data-k]").forEach((inp) => inp.addEventListener("focus", pushUndo));
  el.querySelectorAll("input[data-k]").forEach((inp) => inp.addEventListener("input", () => {
    const v = parseFloat(inp.value); if (isNaN(v)) return;
    o[inp.dataset.k][inp.dataset.i] = v; draw();
  }));
  const c = $("#col"); if (c) { c.addEventListener("focus", pushUndo); c.addEventListener("input", () => { o.color = c.value; draw(); }); }
  const yw = $("#yaw"); if (yw) { yw.addEventListener("focus", pushUndo); yw.addEventListener("input", () => { const v = parseFloat(yw.value); if (!isNaN(v)) { o.yaw = v; draw(); } }); }
  const lk = $("#lnk"); if (lk) { lk.addEventListener("focus", pushUndo); lk.addEventListener("input", () => { const v = parseInt(lk.value, 10); if (!isNaN(v) && v > 0) { o.link = v; draw(); } }); }
  const pk = $("#pwk"); if (pk) { pk.addEventListener("focus", pushUndo); pk.addEventListener("change", () => { o.kind = parseInt(pk.value, 10); draw(); }); }
  const bh = $("#bhp"); if (bh) { bh.addEventListener("focus", pushUndo); bh.addEventListener("input", () => { const v = parseInt(bh.value, 10); if (!isNaN(v)) { o.hp = Math.max(1, Math.min(9, v)); draw(); } }); }
  const sp = $("#spd"); if (sp) { sp.addEventListener("focus", pushUndo); sp.addEventListener("input", () => { const v = parseFloat(sp.value); if (!isNaN(v)) { o.speed = v; draw(); } }); }
}

// ---------- serveur ----------
const log = (t) => { const l = $("#log"); l.textContent = t; l.scrollTop = l.scrollHeight; };
const proj = () => $("#project").value.trim();
async function api(path, body, raw) {
  const r = await fetch(`/api/${path}${path.includes("?") ? "&" : "?"}project=${encodeURIComponent(proj())}`, body === undefined ? {} : { method: "POST", body: body === null ? "" : JSON.stringify(body) });
  return raw ? r : r.json();
}
let curLevel = 0, gameInfo = null;
async function load() {
  scene = await api("scene?level=" + curLevel);
  $("#levelName").value = scene.name || ""; $("#sky").value = scene.sky || "#7EC8F0";
  fillSettings(); await loadAssets(); await loadGame(); await loadCharMesh();
  select(-1); log(`Projet « ${proj()} » ouvert (${scene.objects.length} objets).`);
}
async function save() {
  scene.name = $("#levelName").value; scene.sky = $("#sky").value; readSettings();
  const r = await api("scene?level=" + curLevel, scene);
  log(r.ok ? "Niveau " + (curLevel + 1) + " enregistré (projects/" + proj() + ")" : "Erreur : " + r.error);
  if (r.ok && gameInfo && gameInfo.levels[curLevel]) { gameInfo.levels[curLevel].name = scene.name || ("Niveau " + (curLevel + 1)); gameInfo.levels[curLevel].sky = scene.sky; renderTiles(); }
  return r.ok;
}
async function build(target) {
  if (!(await save())) return;
  log("Compilation " + target + "… (peut prendre un moment)");
  await pushAssets();
  const r = await api("build?target=" + target, null);
  log((r.ok ? "✔ Succès\n" : "✘ Échec\n") + (r.log || r.error));
}
// ---------- réglages : caméra, personnage, application ----------
let iconData = null, bannerData = null;
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
function ensureSettings() {
  scene.camera = Object.assign({ dist: 8.2, pitch: 24, fov: 60, auto: true }, scene.camera || {});
  scene.character = Object.assign({ facing: "-z", height: 1.6 }, scene.character || {});
  scene.meta = Object.assign({ title: scene.name || proj(), short: "", author: "", desc: "", version: "1.0" }, scene.meta || {});
}
function fillSettings() {
  ensureSettings();
  const c = scene.camera, m = scene.meta;
  $("#camDist").value = c.dist; $("#camPitch").value = c.pitch; $("#camFov").value = c.fov; $("#camAuto").checked = !!c.auto;
  $("#mTitle").value = m.title; $("#mShort").value = m.short; $("#mAuthor").value = m.author; $("#mDesc").value = m.desc; $("#mVersion").value = m.version;
}
function readSettings() {
  ensureSettings();
  const n = (id, d) => { const v = parseFloat($(id).value); return isNaN(v) ? d : v; };
  scene.camera = { dist: clamp(n("#camDist", 8.2), 3, 22), pitch: clamp(n("#camPitch", 24), 4, 77), fov: clamp(n("#camFov", 60), 30, 90), auto: $("#camAuto").checked };
  scene.meta = { title: $("#mTitle").value, short: $("#mShort").value, author: $("#mAuthor").value, desc: $("#mDesc").value, version: $("#mVersion").value };
}
// ---------- personnages importés (plusieurs, avec squelette automatique) ----------
let curChar = null, charData = null, rigTimer = null;
const RIG_TINT = [null, 0x4A7BFF, 0x38D8A0, 0xFFA030, 0xFF5050];     // parties : corps, jambe G/D, bras G/D
function mixCol(c, t, k) { const m = (s) => Math.round(((c >> s) & 255) * (1 - k) + ((t >> s) & 255) * k); return (m(16) << 16) | (m(8) << 8) | m(0); }
function posedTris(tris, hipY, shY, t) {                 // même calcul que game_pose du moteur
  const sw = Math.sin(t * 6) * 0.6, ang = [0, sw, -sw, -sw * 0.9, sw * 0.9], out = [];
  for (const [v, col, pt] of tris) {
    if (!pt) { out.push([v, col, 0]); continue; }
    const py = pt <= 2 ? hipY : shY, c = Math.cos(ang[pt]), s = Math.sin(ang[pt]), w = v.slice();
    for (let k = 0; k < 3; k++) { const y = v[k * 3 + 1] - py, z = v[k * 3 + 2]; w[k * 3 + 1] = py + y * c - z * s; w[k * 3 + 2] = y * s + z * c; }
    out.push([w, col, pt]);
  }
  return out;
}
function showChar(t) {
  if (!charData || !charData.tris.length) { setCharMesh([]); draw(); return; }
  const rig = $("#charRig").checked;
  let tris = charData.tris;
  if (rig) tris = posedTris(tris, charData.hipY, charData.shoulderY, t || 0);
  setCharMesh(tris.map(([v, col, pt]) => [v, rig && RIG_TINT[pt] ? mixCol(col, RIG_TINT[pt], 0.55) : col]));
  draw();
}
function rigLoop() {
  clearInterval(rigTimer); rigTimer = null;
  if ($("#charRig").checked && charData && charData.tris.length) rigTimer = setInterval(() => showChar(performance.now() / 1000), 80);
  else showChar(0);
}
async function loadCharMesh() {
  if (!curChar) { charData = null; $("#charStatus").textContent = ""; rigLoop(); return; }
  charData = await api("character_mesh?id=" + encodeURIComponent(curChar));
  $("#charStatus").textContent = charData.tris.length ? charData.tris.length + " triangles" : "Fichier introuvable";
  rigLoop();
}
function renderChars() {
  const list = (gameInfo && gameInfo.characters) || [];
  if (!list.some((c) => c.id === curChar)) curChar = list.length ? list[0].id : null;
  $("#charList").innerHTML = "";
  for (const c of list) {
    const b = document.createElement("button");
    b.className = "tile" + (c.id === curChar ? " on" : ""); b.style.width = "100%"; b.style.height = "30px"; b.style.flexDirection = "row"; b.style.alignItems = "center";
    b.innerHTML = `<span>🧍 ${c.name}</span><small>${c.tris} tri</small>`;
    b.onclick = () => { curChar = c.id; renderChars(); loadCharMesh(); };
    $("#charList").appendChild(b);
  }
  if (!list.length) $("#charList").innerHTML = "<i>Aucun : le héros est en blocs (9 couleurs au choix dans le jeu).</i>";
  const c = list.find((x) => x.id === curChar);
  $("#charEdit").hidden = !c;
  if (c) {
    $("#charName").value = c.name; $("#charFacing").value = c.facing; $("#charHeight").value = c.height;
    $("#charHip").value = Math.round(c.hip * 100); $("#charSho").value = Math.round(c.shoulder * 100); $("#charTor").value = Math.round(c.torso * 100);
  }
}
const readText = (file) => new Promise((res) => { const f = new FileReader(); f.onload = () => res(f.result); f.readAsText(file); });
const readUrl = (file) => new Promise((res) => { const f = new FileReader(); f.onload = () => res(f.result); f.readAsDataURL(file); });
const readB64 = (file) => new Promise((res) => { const f = new FileReader(); f.onload = () => res(String(f.result).split(",")[1] || ""); f.readAsDataURL(file); });
const IMG_RE = /\.(png|jpe?g|bmp|gif|webp|tga)$/i;
async function textureToPng(file) {                  // JPG/WebP/... -> PNG réduit (256 px max) : lisible par l'import sans bibliothèque
  try {
    const bmp = await createImageBitmap(file);
    const k = Math.min(1, 256 / Math.max(bmp.width, bmp.height));
    const c = document.createElement("canvas"); c.width = Math.max(1, Math.round(bmp.width * k)); c.height = Math.max(1, Math.round(bmp.height * k));
    const g = c.getContext("2d"); g.fillStyle = "#fff"; g.fillRect(0, 0, c.width, c.height); g.imageSmoothingQuality = "high"; g.drawImage(bmp, 0, 0, c.width, c.height);
    const blob = await new Promise((r) => c.toBlob(r, "image/png"));
    return blob ? await readB64(blob) : null;
  } catch (e) { return null; }
}
async function importCharacter(files, replaceId) {
  const list = [];
  for (const f of files) {
    let data = null;
    if (IMG_RE.test(f.name)) data = await textureToPng(f);      // le nom reste celui référencé par le .mtl / glTF
    list.push({ name: f.name, data: data || await readB64(f) });
  }
  if (!list.length) return;
  log("… import du personnage (" + list.map((f) => f.name).join(", ") + ")");
  let r;
  try { r = await api("character", { files: list, id: replaceId || "" }); } catch (err) { log("✘ Import impossible : " + err); return; }
  if (!r.ok) { log("✘ " + r.error); return; }
  curChar = r.id; await loadGame(); await loadCharMesh();
  log(`✔ Personnage ${replaceId ? "remplacé" : "ajouté"} (${r.tris} triangles). ` + (r.note ? r.note + " " : "") + "Squelette automatique placé : vérifiez les couleurs jambes/bras et réglez hanche, épaule et torse si besoin. Réglez « Face avant vers » si le modèle regarde du mauvais côté.");
}
async function saveChar(extra) {
  if (!curChar) return;
  await api("character_set", Object.assign({ id: curChar }, extra));
  await loadGame(); await loadCharMesh();
}
function drawCover(c, img, w, h) {
  const k = Math.max(w / img.width, h / img.height), dw = img.width * k, dh = img.height * k;
  c.drawImage(img, (w - dw) / 2, (h - dh) / 2, dw, dh);
}
function defaultArt(c, w, h, title, withText) {                  // icône / bannière générée : ciel, soleil, collines, plateforme, pièce, héros
  const R = (x, y, ww, hh, col) => { c.fillStyle = col; c.fillRect(Math.round(x), Math.round(y), Math.max(1, Math.round(ww)), Math.max(1, Math.round(hh))); };
  const E = (x, y, rx, ry, col) => { c.fillStyle = col; c.beginPath(); c.ellipse(x, y, rx, ry, 0, 0, Math.PI * 2); c.fill(); };
  const g = c.createLinearGradient(0, 0, 0, h); g.addColorStop(0, scene.sky || "#4FA3EA"); g.addColorStop(1, "#dff3ff");
  c.fillStyle = g; c.fillRect(0, 0, w, h);
  const u = Math.min(w, h * 1.6) / (withText ? 13 : 10), gy = h * 0.78;
  E(w * 0.84, h * 0.2, h * 0.17, h * 0.17, "#FFF4B0aa"); E(w * 0.84, h * 0.2, h * 0.1, h * 0.1, "#FFD93B");   // soleil
  for (const [cx, cy, k] of [[0.3, 0.2, 1], [0.62, 0.12, 0.7]]) {                                           // nuages
    E(w * cx, h * cy, u * 1.5 * k, u * 0.55 * k, "#ffffffee"); E(w * cx + u * 0.9 * k, h * cy - u * 0.25 * k, u * 0.9 * k, u * 0.5 * k, "#fff"); E(w * cx - u * 0.9 * k, h * cy + u * 0.05, u * 0.8 * k, u * 0.4 * k, "#fff");
  }
  E(w * 0.18, gy, w * 0.32, h * 0.2, "#4E9E5A"); E(w * 0.78, gy, w * 0.36, h * 0.26, "#3F8A4B");              // collines
  R(0, gy, w, h - gy, "#8A5A32"); R(0, gy, w, Math.max(2, h * 0.07), "#6FCB52"); R(0, gy + Math.max(2, h * 0.07), w, Math.max(1, h * 0.025), "#4C9C3A");
  for (let x = 0; x < w; x += u * 1.6) R(x, gy + h * 0.13, u * 0.8, Math.max(1, h * 0.02), "#6E4524");     // motif de terre
  const px = w * (withText ? 0.66 : 0.64), py = h * (withText ? 0.52 : 0.5);                               // plateforme flottante
  R(px, py, u * 3.2, u * 0.45, "#6FCB52"); R(px, py + u * 0.45, u * 3.2, u * 0.7, "#A56B3A");
  E(px + u * 1.6, py - u * 0.85, u * 0.5, u * 0.55, "#C98E00"); E(px + u * 1.6, py - u * 0.85, u * 0.4, u * 0.46, "#FFD21E"); R(px + u * 1.5, py - u * 1.2, u * 0.12, u * 0.7, "#FFF2A0");   // pièce
  const hx = w * (withText ? 0.2 : 0.3), hy = gy;                                                          // héros
  R(hx - u * 0.1, hy - u * 0.7, u * 0.5, u * 0.7, "#23324F"); R(hx + u * 0.65, hy - u * 0.7, u * 0.5, u * 0.7, "#23324F");
  R(hx - u * 0.1, hy - u * 2.0, u * 1.35, u * 1.4, "#2F6FDB"); R(hx - u * 0.1, hy - u * 1.35, u * 1.35, u * 0.2, "#1E4FA8");
  R(hx - u * 0.35, hy - u * 1.9, u * 0.3, u * 0.8, "#F2C29B"); R(hx + u * 1.25, hy - u * 1.9, u * 0.3, u * 0.8, "#F2C29B");
  R(hx + u * 0.0, hy - u * 3.0, u * 1.15, u * 1.05, "#F2C29B"); R(hx + u * 0.65, hy - u * 2.65, u * 0.18, u * 0.28, "#23324F"); R(hx + u * 0.3, hy - u * 2.65, u * 0.18, u * 0.28, "#23324F");
  R(hx - u * 0.1, hy - u * 3.3, u * 1.35, u * 0.5, "#D8312B"); R(hx + u * 0.4, hy - u * 3.0, u * 1.1, u * 0.2, "#B02320");              // casquette
  if (withText) { R(w * 0.93, gy - u * 2.6, Math.max(1, u * 0.12), u * 2.6, "#E8E8E8"); R(w * 0.93 + u * 0.12, gy - u * 2.6, u * 0.9, u * 0.6, "#1FA24A"); }   // drapeau
  if (withText && title) {
    let fs = h * 0.2; c.font = `bold ${fs}px system-ui, sans-serif`;
    while (c.measureText(title).width > w * 0.9 && fs > 6) { fs -= 1; c.font = `bold ${fs}px system-ui, sans-serif`; }
    c.textAlign = "center"; c.fillStyle = "#0008"; c.fillText(title, w / 2 + fs * 0.05, h * 0.3 + fs * 0.05);
    c.fillStyle = "#fff"; c.fillText(title, w / 2, h * 0.3); c.textAlign = "start";
  }
}
function makeImage(w, h, img, title, withText) {
  const cv2 = document.createElement("canvas"); cv2.width = w; cv2.height = h; const c = cv2.getContext("2d");
  if (img) drawCover(c, img, w, h); else defaultArt(c, w, h, title, withText && w >= 100);
  return cv2;
}
const loadImg = (url) => new Promise((res) => { if (!url) return res(null); const i = new Image(); i.onload = () => res(i); i.onerror = () => res(null); i.src = url; });
let iconImg = null, bannerImg = null;
function refreshPreviews() {
  const t = (scene.meta && (scene.meta.title || scene.name)) || proj();
  for (const [id, img, w, h, txt] of [["#prevIcon", iconImg, 48, 48, false], ["#prevBanner", bannerImg, 128, 48, true]]) {
    const el = $(id), c = el.getContext("2d"); c.clearRect(0, 0, w, h); c.drawImage(makeImage(w, h, img, t, txt), 0, 0);
  }
}
async function pushAssets() {
  readSettings();
  const t = scene.meta.title || scene.name || proj();
  const sizes = { icon48: [48, 48, "i"], icon128: [128, 128, "i"], wii_icon: [128, 48, "b"], banner256: [256, 128, "b"], tv: [1280, 720, "b"], drc: [854, 480, "b"] };
  const body = {};
  for (const [k, [w, h, kind]] of Object.entries(sizes)) body[k] = makeImage(w, h, kind === "i" ? iconImg : bannerImg, t, kind === "b").toDataURL("image/png");
  if (iconData) body.icon_src = iconData; if (bannerData) body.banner_src = bannerData;
  await api("assets", body);
}
async function loadAssets() {
  iconData = bannerData = null;
  for (const k of ["icon_src", "banner_src"]) {
    const r = await fetch(`/api/asset?project=${encodeURIComponent(proj())}&name=${k}`);
    if (r.status === 200) { const url = await readUrl(await r.blob()); k === "icon_src" ? (iconData = url) : (bannerData = url); }
  }
  iconImg = await loadImg(iconData); bannerImg = await loadImg(bannerData); refreshPreviews();
}
function bindSettings() {
  for (const id of ["#camDist", "#camPitch", "#camFov", "#camAuto", "#mTitle", "#mShort", "#mAuthor", "#mDesc", "#mVersion"])
    $(id).addEventListener("change", async () => {
      readSettings(); refreshPreviews();
    });
  $("#charAdd").onclick = () => $("#charFile").click();
  $("#charFile").addEventListener("change", (e) => { if (e.target.files.length) importCharacter(e.target.files, null); });
  $("#charReplace").onclick = () => $("#charReplaceFile").click();
  $("#charReplaceFile").addEventListener("change", (e) => { if (e.target.files.length) importCharacter(e.target.files, curChar); });
  $("#charClear").onclick = async () => { if (!curChar || !confirm("Retirer ce personnage ?")) return; await api("character_set", { id: curChar, remove: true }); curChar = null; await loadGame(); await loadCharMesh(); };
  $("#charName").addEventListener("change", () => saveChar({ name: $("#charName").value }));
  $("#charFacing").addEventListener("change", () => saveChar({ facing: $("#charFacing").value }));
  $("#charHeight").addEventListener("change", () => saveChar({ height: parseFloat($("#charHeight").value) || 1.6 }));
  let rigDeb = null;
  for (const [id, key] of [["#charHip", "hip"], ["#charSho", "shoulder"], ["#charTor", "torso"]])
    $(id).addEventListener("input", () => { clearTimeout(rigDeb); rigDeb = setTimeout(() => saveChar({ [key]: $(id).value / 100 }), 160); });
  $("#charRig").addEventListener("change", rigLoop);
  $("#iconFile").addEventListener("change", async (e) => { const f = e.target.files[0]; if (!f) return; iconData = await readUrl(f); iconImg = await loadImg(iconData); refreshPreviews(); });
  $("#bannerFile").addEventListener("change", async (e) => { const f = e.target.files[0]; if (!f) return; bannerData = await readUrl(f); bannerImg = await loadImg(bannerData); refreshPreviews(); });
}

// ---------- jeu : niveaux, écran titre, logo, sons ----------
const SLOT_FX = ["Saut", "Double saut", "Pièce", "Écrasement d'ennemi", "Ressort", "Chute / mort", "Checkpoint", "Victoire"];
async function loadGame() {
  gameInfo = await api("game");
  if (curLevel >= gameInfo.levels.length) curLevel = 0;
  $("#gTitle").value = gameInfo.title || ""; $("#gSub").value = gameInfo.subtitle || ""; $("#gTimer").checked = gameInfo.timer !== false;
  $("#gLang").value = gameInfo.lang === "en" ? "en" : "fr"; $("#gOrdered").checked = gameInfo.ordered !== false; $("#gLives").value = gameInfo.lives || 0; $("#gEndTitle").value = gameInfo.endtitle || ""; $("#gEndText").value = (gameInfo.endtext || "").replace(/\|/g, "\n");
  $("#gWorlds").value = (gameInfo.worlds || []).map((w) => `${w.name}, ${w.count}`).join("\n");
  fillLevelInfo();
  renderChars(); renderTiles(); drawLogo(); renderSounds();
  if (window.renderTheme) window.renderTheme();
}
function fillLevelInfo() {
  const lv = gameInfo.levels[curLevel] || {};
  $("#liTitle").textContent = "Niveau " + (curLevel + 1);
  $("#liBonus").value = lv.bonus || 0; $("#liIntro").value = lv.intro || ""; $("#liOutro").value = lv.outro || "";
}
function saveLevelInfo() {
  const lv = gameInfo.levels[curLevel]; if (!lv) return;
  lv.bonus = parseInt($("#liBonus").value, 10) || 0; lv.intro = $("#liIntro").value; lv.outro = $("#liOutro").value;
  api("game", { level_info: { file: lv.file, bonus: lv.bonus, intro: lv.intro, outro: lv.outro } }).then(() => { renderTiles(); });
}
function saveWorlds() {
  const ws = $("#gWorlds").value.split("\n").map((l) => l.trim()).filter(Boolean).map((l) => {
    const m = l.match(/^(.*?)[,;:\s]+(\d+)$/); return m ? { name: m[1].trim() || "MONDE", count: parseInt(m[2], 10) } : { name: l, count: 4 };
  });
  api("game", { worlds: ws }).then(() => loadGame());
}
function renderTiles() {
  const box = $("#tiles"); box.innerHTML = "";
  gameInfo.levels.forEach((lv, i) => {
    const b = document.createElement("button");
    b.className = "tile" + (i === curLevel ? " on" : "");
    b.style.background = `linear-gradient(${lv.sky || "#7EC8F0"} 60%, #3FA34D 60%)`;
    b.innerHTML = `<span>${i + 1}${lv.bonus ? " ⭐" : ""}</span><small></small>`; b.querySelector("small").textContent = lv.name;
    b.onclick = () => switchLevel(i);
    box.appendChild(b);
  });
  if (gameInfo.levels.length < 64) {
    const a = document.createElement("button"); a.className = "tile add"; a.textContent = "+"; a.title = "Créer un nouveau niveau";
    a.onclick = async () => { if (!(await save())) return; const r = await api("level_add", null); if (r.ok) { curLevel = r.index; await load(); log("Nouveau niveau créé."); } else log("✘ " + r.error); };
    box.appendChild(a);
  }
  $("#lvCount").textContent = `(${gameInfo.levels.length}/64)`;
  $("#lvLeft").disabled = curLevel === 0; $("#lvRight").disabled = curLevel >= gameInfo.levels.length - 1; $("#lvDel").disabled = gameInfo.levels.length <= 1;
}
async function switchLevel(i) { if (i === curLevel) return; if (!(await save())) return; curLevel = i; undoStack.length = redoStack.length = 0; await load(); }
async function moveLevel(d) { if (!(await save())) return; const r = await api(`level_move?level=${curLevel}&dir=${d}`, null); if (r.ok) { curLevel += d; await load(); } else log("✘ " + r.error); }
async function deleteLevel() {
  if (gameInfo.levels.length <= 1 || !confirm("Supprimer définitivement le niveau " + (curLevel + 1) + " ?")) return;
  const r = await api("level_delete?level=" + curLevel, null);
  if (r.ok) { curLevel = Math.max(0, curLevel - 1); await load(); } else log("✘ " + r.error);
}
function drawLogo() {
  const c = $("#prevLogo").getContext("2d"); c.clearRect(0, 0, 192, 96);
  const lg = gameInfo && gameInfo.logo;
  $("#logoStatus").textContent = lg ? `Logo ${lg.w}×${lg.h}` : "Titre en texte";
  if (!lg) return;
  const k = Math.max(1, Math.min(Math.floor(192 / lg.w), Math.floor(96 / lg.h)));
  for (const [x, y, w, col] of lg.runs) { c.fillStyle = "#" + String(col).padStart(6, "0"); c.fillRect(x * k, y * k, w * k, k); }
}
async function importLogo(file) {
  const img = await loadImg(await readUrl(file)); if (!img) return log("✘ Image illisible.");
  for (const bits of [3, 2]) {                                   // réduit la précision des couleurs si trop de bandes
    const sc = Math.min(96 / img.width, 48 / img.height, 1), w = Math.max(1, Math.round(img.width * sc)), h = Math.max(1, Math.round(img.height * sc));
    const cv2 = document.createElement("canvas"); cv2.width = w; cv2.height = h;
    const c = cv2.getContext("2d"); c.imageSmoothingQuality = "high"; c.drawImage(img, 0, 0, w, h);
    const d = c.getImageData(0, 0, w, h).data, runs = [], lv = (1 << bits) - 1, q = (v) => Math.round((v * lv) / 255) * (255 / lv) | 0;
    for (let y = 0; y < h; y++) {
      let x = 0;
      while (x < w) {
        const i = (y * w + x) * 4;
        if (d[i + 3] < 128) { x++; continue; }
        const col = (q(d[i]) << 16) | (q(d[i + 1]) << 8) | q(d[i + 2]); let x2 = x + 1;
        while (x2 < w) { const j = (y * w + x2) * 4; if (d[j + 3] < 128 || ((q(d[j]) << 16) | (q(d[j + 1]) << 8) | q(d[j + 2])) !== col) break; x2++; }
        runs.push([x, y, x2 - x, col.toString(16).padStart(6, "0").toUpperCase()]); x = x2;
      }
    }
    if (runs.length <= 1400 || bits === 2) {
      const r = await api("game", { logo: { w, h, runs: runs.slice(0, 1400) } });
      if (!r.ok) return log("✘ " + r.error);
      await api("assets", { logo_src: cv2.toDataURL("image/png") });
      await loadGame(); return log(`✔ Logo ajouté (${w}×${h}, ${runs.length} bandes).`);
    }
  }
}
// décodage audio du navigateur (MP3, WAV, OGG, M4A…) -> PCM 16 bits mono à la fréquence voulue
async function importSound(slot, file) {
  const music = slot === 0 || slot >= 9;
  let rate = music ? 22050 : 32000;                                    // plus de durée maximale ; la fréquence s'adapte à la durée (compaction)
  try {
    const ctx = new (window.AudioContext || window.webkitAudioContext)();
    const buf = await ctx.decodeAudioData(await file.arrayBuffer()); ctx.close();
    const sec = buf.duration;
    if (music) rate = sec <= 90 ? 22050 : sec <= 180 ? 16000 : sec <= 360 ? 12000 : 8000; else if (sec > 10) rate = 22050;
    const n = Math.max(2, Math.ceil(sec * rate));
    const off = new OfflineAudioContext(1, n, rate), src = off.createBufferSource(); src.buffer = buf; src.connect(off.destination); src.start();
    const data = (await off.startRendering()).getChannelData(0), pcm = new Int16Array(n);
    let peak = 0.0001; for (let i = 0; i < n; i++) peak = Math.max(peak, Math.abs(data[i]));
    const g = Math.min(1 / peak, 4) * 0.95;                            // normalisation douce
    for (let i = 0; i < n; i++) pcm[i] = Math.max(-32768, Math.min(32767, Math.round(data[i] * g * 32767)));
    if (n > 40) for (let i = 0; i < 32; i++) { pcm[n - 1 - i] = Math.round(pcm[n - 1 - i] * (i / 32)); }   // évite le clic de fin
    const u8 = new Uint8Array(pcm.buffer); let bin = ""; for (let i = 0; i < u8.length; i += 8192) bin += String.fromCharCode.apply(null, u8.subarray(i, i + 8192));
    const r = await api("audio", { slot, rate, name: file.name.replace(/\.[^.]+$/, ""), pcm: btoa(bin) });
    if (!r.ok) return log("✘ " + r.error);
    log(`✔ Son ajouté (${sec.toFixed(1)} s, ${(rate / 1000).toFixed(1)} kHz mono, ${(n / 1048576).toFixed(1)} Mo une fois compacté).` + (n > 12 * 1048576 ? " ⚠ Très long : sur 3DS/Wii, un gros son peut manquer de mémoire." : "")); await loadGame();
  } catch (e) { log("✘ Fichier audio illisible : " + e.message); }
}
let previewCtx = null;
async function previewSound(slot) {
  const r = await fetch(`/api/audio?project=${encodeURIComponent(proj())}&slot=${slot}`); if (r.status !== 200) return;
  const pcm = new Int16Array(await r.arrayBuffer()), rate = gameInfo.audio[slot].rate;
  previewCtx = previewCtx || new (window.AudioContext || window.webkitAudioContext)();
  const b = previewCtx.createBuffer(1, pcm.length, rate), ch = b.getChannelData(0); for (let i = 0; i < pcm.length; i++) ch[i] = pcm[i] / 32768;
  const s = previewCtx.createBufferSource(); s.buffer = b; s.connect(previewCtx.destination); s.start();
}
function renderSounds() {
  const box = $("#sounds"); box.innerHTML = "";
  const rows = [[0, "Musique du titre / menu"], [9 + curLevel, `Musique du niveau ${curLevel + 1}`], ...SLOT_FX.map((n, i) => [1 + i, "Effet : " + n])];
  for (const [slot, label] of rows) {
    const a = gameInfo.audio[slot], d = document.createElement("div"); d.className = "snd";
    d.innerHTML = `<b></b><span><button class="pl" title="Écouter">▶</button> <button class="cl" title="Retirer">✕</button></span><input type="file" accept="audio/*,.mp3,.wav,.ogg,.m4a"><span class="st"></span>`;
    d.querySelector("b").textContent = label;
    d.querySelector(".st").textContent = a ? `${a.name} · ${(a.n / a.rate).toFixed(1)} s` : "Son intégré (synthétisé)";
    d.querySelector(".pl").style.visibility = d.querySelector(".cl").style.visibility = a ? "visible" : "hidden";
    d.querySelector(".pl").onclick = () => previewSound(slot);
    d.querySelector(".cl").onclick = async () => { await api("audio", { slot, clear: true }); await loadGame(); };
    d.querySelector("input").onchange = (e) => e.target.files[0] && importSound(slot, e.target.files[0]);
    box.appendChild(d);
  }
}
function bindGame() {
  $("#gTitle").addEventListener("change", () => api("game", { title: $("#gTitle").value }).then(() => loadGame()));
  $("#gSub").addEventListener("change", () => api("game", { subtitle: $("#gSub").value }));
  $("#gTimer").addEventListener("change", () => api("game", { timer: $("#gTimer").checked }));
  $("#gLives").addEventListener("change", () => api("game", { lives: $("#gLives").value }));
  $("#gOrdered").addEventListener("change", () => api("game", { ordered: $("#gOrdered").checked }));
  $("#gWorlds").addEventListener("change", saveWorlds);
  for (const id of ["#liBonus", "#liIntro", "#liOutro"]) $(id).addEventListener("change", saveLevelInfo);
  $("#gLang").addEventListener("change", () => api("game", { lang: $("#gLang").value }));
  $("#gEndTitle").addEventListener("change", () => api("game", { endtitle: $("#gEndTitle").value }));
  $("#gEndText").addEventListener("change", () => api("game", { endtext: $("#gEndText").value }));
  $("#logoFile").addEventListener("change", (e) => e.target.files[0] && importLogo(e.target.files[0]));
  $("#logoClear").onclick = async () => { await api("game", { logo: null }); await loadGame(); };
  $("#lvLeft").onclick = () => moveLevel(-1); $("#lvRight").onclick = () => moveLevel(1); $("#lvDel").onclick = deleteLevel;
}

let game = null, wasmCache = null, playMode = "level";
async function play(mode) {
  if (!(await save())) return;
  playMode = mode === "game" ? "game" : "level";
  try {
    await loadGame();
    const clips = {};
    for (const k of Object.keys(gameInfo.audio)) {
      const r = await fetch(`/api/audio?project=${encodeURIComponent(proj())}&slot=${k}`);
      if (r.status === 200) clips[k] = { rate: gameInfo.audio[k].rate, samples: new Int16Array(await r.arrayBuffer()) };
    }
    if (!wasmCache) wasmCache = await (await fetch("/ps.wasm")).arrayBuffer();
    const text = await (await fetch("/api/level?project=" + encodeURIComponent(proj()))).text();
    $("#pv").hidden = false;
    if (document.activeElement && document.activeElement.blur) document.activeElement.blur();
    if (game) game.stop();
    game = await PSPlay.start($("#game"), wasmCache, text, (s) => {
      $("#hud").textContent = s.screen === 2 ? `Pièces ${s.coins}/${s.total} · Chutes ${s.deaths}` + (s.won ? " · NIVEAU TERMINÉ !" : "") : "";
    }, { level: playMode === "game" ? -1 : curLevel, clips });
    log(playMode === "game" ? "Jeu complet : titre → menu → niveaux (Entrée = START, Échap = retour, M = muet)." : "Test du niveau (moteur C compilé en WebAssembly, même logique que sur console).");
  } catch (err) { $("#pv").hidden = true; log("✘ " + err.message); }
}
function closePlay() { if (game) game.stop(); game = null; $("#pv").hidden = true; }
async function exportHtml() {
  if (!(await save())) return;
  const r = await api("export_html", null);
  log(r.ok ? "✔ Jeu exporté : " + r.path + "\n(un seul fichier, jouable dans n'importe quel navigateur, sous Windows comme ailleurs)" : "✘ " + (r.error || "échec"));
}

function resize() { const r = cv.getBoundingClientRect(); cv.width = ov.width = r.width; cv.height = ov.height = r.height; draw(); }
window.addEventListener("resize", resize);
// ---------- bibliothèque de morceaux et niveau aléatoire (pieces.js) ----------
function placePiece(name) {
  pushUndo();
  const t = cam.target, n = scene.objects.length;
  const objs = Pieces.place(name, snap(t[0]), snap(t[1]), snap(t[2]), Math.floor(Math.random() * 1e6) + 1);
  objs.forEach((o) => { if (o.type === "start" || o.type === "goal") scene.objects = scene.objects.filter((x) => x.type !== o.type); scene.objects.push(o); });
  select(Math.max(0, scene.objects.length - 1)); draw();
  log(`Morceau « ${Pieces.PIECES[name].label} » posé (${objs.length} objets) : il se prolonge vers -Z.`);
}
function generateLevel() {
  if (scene.objects.length > 2 && !confirm("Remplacer tous les objets de ce niveau par un niveau aléatoire ? (annulable avec Ctrl+Z)")) return;
  pushUndo();
  const seed = Math.max(1, parseInt($("#genSeed").value, 10) || 1);
  const lv = Pieces.generate(seed, { length: parseInt($("#genLen").value, 10) || 8, difficulty: parseInt($("#genDiff").value, 10), boss: $("#genBoss").checked });
  scene.objects = lv.objects; scene.sky = lv.sky; $("#sky").value = lv.sky; $("#levelName").value = lv.name;
  cam.target = [0, 1, -20]; select(-1); draw();
  $("#genSeed").value = seed + 1;                                   // le prochain clic donne un autre niveau
  log(`Niveau aléatoire n° ${seed} (${lv.theme}, ${lv.objects.length} objets) : toujours faisable avec les sauts du jeu.`);
}
for (const k of Object.keys(Pieces.PIECES)) {
  const p = Pieces.PIECES[k]; if (!p.w && k !== "arena") continue;
  const b = document.createElement("button"); b.title = p.label; b.innerHTML = `<i>${p.icon}</i>${p.label}`;
  b.addEventListener("click", () => placePiece(k)); $("#pieceBtns").appendChild(b);
}
$("#genBtn").addEventListener("click", generateLevel);
document.querySelectorAll("[data-add]").forEach((b) => b.addEventListener("click", () => add_(b.dataset.add)));
$("#dup").onclick = duplicate; $("#del").onclick = remove; $("#save").onclick = save; $("#load").onclick = load;
$("#b3ds").onclick = () => build("3ds"); $("#b3dss").onclick = () => build("3dssoft"); $("#bwii").onclick = () => build("wii"); $("#bwiiu").onclick = () => build("wiiu"); $("#play").onclick = () => play("level"); $("#playgame").onclick = () => play("game"); $("#exphtml").onclick = exportHtml; $("#undo").onclick = undo; $("#redo").onclick = redo;
$("#pvclose").onclick = closePlay;
$("#sky").addEventListener("input", () => { scene.sky = $("#sky").value; draw(); });
$("#levelName").addEventListener("input", () => { scene.name = $("#levelName").value; });

fetch("/api/env").then((r) => r.json()).then((e) => {
  $("#env").innerHTML = e.devkitpro ? `<span class="ok">devkitPro ✔ ${e.arm ? "ARM (3DS) " : ""}${e.ppc ? "PPC (Wii, Wii U)" : ""}</span>` : `<span class="ko">devkitPro introuvable (compilation 3DS / Wii / Wii U indisponible)</span>`;
});
bindSettings(); bindGame(); resize(); load();


// ---------- panneau de droite : sections repliables (état mémorisé si possible) ----------
(function foldSections() {
  let st = {};
  try { st = JSON.parse(localStorage.getItem("hps_fold") || "{}"); } catch (e) { st = {}; }
  const apply = (h, closed) => {
    h.classList.toggle("closed", closed);
    for (let n = h.nextElementSibling; n && n.tagName !== "H3"; n = n.nextElementSibling) n.classList.toggle("fold", closed);
  };
  document.querySelectorAll("aside h3").forEach((h) => {
    const key = h.textContent.trim();
    if (key.endsWith("Objet")) return;                                   // l'inspecteur reste toujours ouvert
    apply(h, !!st[key]);
    h.title = "Replier / déplier";
    h.addEventListener("click", () => {
      const closed = !h.classList.contains("closed");
      apply(h, closed); st[key] = closed;
      try { localStorage.setItem("hps_fold", JSON.stringify(st)); } catch (e) { /* stockage indisponible */ }
    });
  });
})();
