"use strict";
// Lecteur de jeu : charge le moteur C compilé en WebAssembly (ps.wasm) et le pilote
// (clavier, manette, boucle d'animation). Utilisé par l'éditeur (bouton Jouer) et par les jeux HTML exportés.
// Touches (positions physiques, donc ZQSD sur clavier AZERTY) : WASD / flèches haut-bas = bouger,
// flèches gauche-droite ou Q/E physiques (A/E en AZERTY) = caméra (ou glisser à la souris), molette / PageUp-PageDown = zoom, Espace = saut, R = recommencer.
window.PSPlay = (function () {
  const f32 = Math.fround;
  const env = {
    sinf: (x) => f32(Math.sin(x)), cosf: (x) => f32(Math.cos(x)),
    tanf: (x) => f32(Math.tan(x)), atan2f: (y, x) => f32(Math.atan2(y, x)),
  };

  async function start(canvas, wasm, levelText, onFrame, opts) {
    opts = opts || {};
    const { instance } = await WebAssembly.instantiate(wasm, { env });
    const e = instance.exports, mem = e.memory;
    const lvl = new TextEncoder().encode(levelText);
    if (lvl.length >= e.ps_level_capacity()) throw new Error("Niveau trop grand");
    new Uint8Array(mem.buffer).set(lvl, e.ps_level_buffer());
    if (!e.ps_load(lvl.length)) throw new Error("Jeu invalide (aucun niveau jouable ?)");
    // sons personnalisés : {slot: {rate, pcm: base64 int16 LE}} ou {slot: {rate, samples: Int16Array}}
    for (const [slot, c] of Object.entries(opts.clips || {})) {
      let samples = c.samples;
      if (!samples) { const bin = atob(c.pcm); const u8 = new Uint8Array(bin.length); for (let i = 0; i < bin.length; i++) u8[i] = bin.charCodeAt(i); samples = new Int16Array(u8.buffer, 0, u8.length >> 1); }
      const ptr = e.ps_clip_alloc(+slot, samples.length, c.rate);
      if (ptr) new Int16Array(mem.buffer, ptr, samples.length).set(samples);
    }
    e.ps_start(opts.level === undefined ? -1 : opts.level);

    canvas.width = 400; canvas.height = 240;
    const ctx = canvas.getContext("2d");
    const img = new ImageData(new Uint8ClampedArray(mem.buffer, e.ps_pixels(), 400 * 240 * 4), 400, 240);

    const keys = new Set(), tapped = new Set();
    const kh = (c) => keys.has(c) || tapped.has(c);   // une touche pressée entre deux images compte quand même
    const GAME_KEYS = ["Enter", "Space", "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight"];
    let startEdge = false, backEdge = false, clickEdge = false, ptrX = -1, ptrY = -1, prevPadStart = false, prevPadB = false;
    const kd = (ev) => {
      if (GAME_KEYS.includes(ev.code)) ev.preventDefault();
      if (!ev.repeat) { if (ev.code === "Enter") startEdge = true; if (ev.code === "Escape" || ev.code === "Backspace") backEdge = true; }
      keys.add(ev.code); tapped.add(ev.code);
    };
    const ku = (ev) => keys.delete(ev.code);
    window.addEventListener("keydown", kd); window.addEventListener("keyup", ku);

    const inp = new Float32Array(mem.buffer, e.ps_input(), 16);
    // souris : glisser = tourner / incliner la caméra ; molette = zoom
    let dragging = false;
    const place = (ev) => { const r = canvas.getBoundingClientRect(); ptrX = Math.floor(((ev.clientX - r.left) / r.width) * 400); ptrY = Math.floor(((ev.clientY - r.top) / r.height) * 240); };
    let clickX = -1, clickY = -1;
    const leave = (ev) => { if (!ev || ev.pointerType !== "touch") ptrX = ptrY = -1; };
    // tactile : moitié gauche = stick virtuel, moitié droite bas = saut, droite haut = caméra, coin haut-gauche = retour
    let tStick = null, tCam = null; const tJump = new Set();
    canvas.style.touchAction = "none";
    const md = (ev) => {
      place(ev); clickEdge = true; clickX = ptrX; clickY = ptrY; canvas.setPointerCapture && canvas.setPointerCapture(ev.pointerId);
      if (ev.pointerType === "touch") {
        const r = canvas.getBoundingClientRect(), fx = (ev.clientX - r.left) / r.width, fy = (ev.clientY - r.top) / r.height;
        if (fx < 0.12 && fy < 0.15) backEdge = true;
        else if (fx < 0.45) { if (!tStick) tStick = { id: ev.pointerId, x0: ev.clientX, y0: ev.clientY, x: ev.clientX, y: ev.clientY }; }
        else if (fy > 0.5) tJump.add(ev.pointerId);
        else tCam = { id: ev.pointerId, x: ev.clientX, y: ev.clientY };
        return;
      }
      dragging = true;
    };
    const mu = (ev) => {
      dragging = false;
      if (ev && tStick && ev.pointerId === tStick.id) tStick = null;
      if (ev && tCam && ev.pointerId === tCam.id) tCam = null;
      if (ev) tJump.delete(ev.pointerId);
    };
    const mm = (ev) => {
      place(ev);
      if (ev.pointerType === "touch") {
        if (tStick && ev.pointerId === tStick.id) { tStick.x = ev.clientX; tStick.y = ev.clientY; }
        if (tCam && ev.pointerId === tCam.id) { inp[4] += (ev.clientX - tCam.x) * 0.01; inp[5] += (ev.clientY - tCam.y) * 0.01; tCam.x = ev.clientX; tCam.y = ev.clientY; }
        return;
      }
      if (dragging) { inp[4] += ev.movementX * 0.008; inp[5] += ev.movementY * 0.008; }
    };
    const wh = (ev) => { ev.preventDefault(); inp[6] += ev.deltaY < 0 ? 1 : -1; };
    canvas.addEventListener("pointerdown", md); canvas.addEventListener("pointerup", mu); canvas.addEventListener("pointercancel", mu);
    canvas.addEventListener("pointermove", mm); canvas.addEventListener("pointerleave", leave); canvas.addEventListener("wheel", wh, { passive: false });

    // ---- son : le moteur synthétise en 32 kHz, WebAudio le lit (M = muet) ----
    let actx = null, muted = false, proc = null;
    function initAudio() {
      if (actx || !e.ps_audio_mix) return;
      try {
        const AC = window.AudioContext || window.webkitAudioContext;
        try { actx = new AC({ sampleRate: 32000 }); } catch (err) { actx = new AC(); }   // vieux Safari : fréquence imposée
        proc = actx.createScriptProcessor(2048, 0, 1);
        let carry = 0, prevS = 0;                                      // rééchantillonnage linéaire si la fréquence diffère
        proc.onaudioprocess = (ev) => {
          const out = ev.outputBuffer.getChannelData(0), n = out.length;
          if (muted || !running) { out.fill(0); return; }
          const ratio = 32000 / actx.sampleRate;
          if (ratio === 1) {
            e.ps_audio_mix(n);
            const pcm = new Int16Array(mem.buffer, e.ps_audio_buffer(), n);
            for (let i = 0; i < n; i++) out[i] = pcm[i] / 32768;
            return;
          }
          const need = Math.min(4000, Math.ceil(n * ratio) + 2);
          e.ps_audio_mix(need);
          const pcm = new Int16Array(mem.buffer, e.ps_audio_buffer(), need);
          let pos = 0;
          for (let i = 0; i < n; i++) {
            const i0 = Math.floor(pos), fr = pos - i0, a0 = i0 < need ? pcm[i0] : 0, a1 = i0 + 1 < need ? pcm[i0 + 1] : a0;
            out[i] = (a0 * (1 - fr) + a1 * fr) / 32768; pos += ratio;
          }
        };
        proc.connect(actx.destination);
      } catch (err) { actx = null; }
      if (actx && actx.state === "suspended") actx.resume();
    }
    const unlock = (ev) => { if (ev.code === "KeyM" && ev.type === "keydown") muted = !muted; initAudio(); if (actx && actx.state === "suspended") actx.resume(); };
    window.addEventListener("keydown", unlock); canvas.addEventListener("pointerdown", unlock);

    let raf = 0, last = performance.now(), prevJump = false, running = true;
    function frame(now) {
      if (!running) return;
      const dt = Math.min(0.05, (now - last) / 1000); last = now;
      let lx = 0, ly = 0, rx = 0, ry = 0, jump = kh("Space"), reset = kh("KeyR");
      if (kh("KeyA")) lx -= 1;
      if (kh("KeyD")) lx += 1;
      if (kh("KeyW") || kh("ArrowUp")) ly += 1;
      if (kh("KeyS") || kh("ArrowDown")) ly -= 1;
      if (kh("ArrowRight") || kh("KeyE")) rx += 1;
      if (kh("ArrowLeft") || kh("KeyQ")) rx -= 1;
      if (kh("PageUp")) inp[6] += 0.05;
      if (kh("PageDown")) inp[6] -= 0.05;
      if (tStick) {                                           // stick virtuel (rayon 50 px)
        const dx = (tStick.x - tStick.x0) / 50, dy = (tStick.y - tStick.y0) / 50, m = Math.hypot(dx, dy);
        if (m > 0.2) { lx += dx / Math.max(1, m); ly -= dy / Math.max(1, m); }
      }
      if (tJump.size) jump = true;
      const pad = (navigator.getGamepads ? navigator.getGamepads() : []).find((g) => g && g.connected);
      if (pad) {                                              // manette standard (Xbox, etc.)
        const dz = (v) => (Math.abs(v) < 0.15 ? 0 : v);
        lx += dz(pad.axes[0] || 0); ly -= dz(pad.axes[1] || 0); rx += dz(pad.axes[2] || 0); ry -= dz(pad.axes[3] || 0);
        jump = jump || !!(pad.buttons[0] && pad.buttons[0].pressed);
        reset = reset || !!(pad.buttons[8] && pad.buttons[8].pressed);
        const ps = !!(pad.buttons[9] && pad.buttons[9].pressed), pb = !!(pad.buttons[1] && pad.buttons[1].pressed);
        if (ps && !prevPadStart) startEdge = true; if (pb && !prevPadB) backEdge = true;
        prevPadStart = ps; prevPadB = pb;
      }
      const cl = (v) => Math.max(-1, Math.min(1, v));
      inp[0] = cl(lx); inp[1] = cl(ly); inp[2] = cl(rx); inp[3] = cl(ry);
      inp[7] = jump ? 1 : 0; inp[8] = jump && !prevJump ? 1 : 0; inp[9] = reset ? 1 : 0;
      prevJump = jump;
      inp[10] = startEdge ? 1 : 0; inp[11] = backEdge ? 1 : 0; inp[12] = clickEdge ? 1 : 0; inp[13] = clickEdge ? clickX : ptrX; inp[14] = clickEdge ? clickY : ptrY;
      startEdge = backEdge = clickEdge = false; tapped.clear();
      e.ps_frame(dt);
      ctx.putImageData(img, 0, 0);
      if (onFrame) onFrame({ screen: e.ps_screen(), coins: e.ps_coins(), total: e.ps_total_coins(), deaths: e.ps_deaths(), won: e.ps_won() });
      raf = requestAnimationFrame(frame);
    }
    raf = requestAnimationFrame(frame);
    return {
      stop() { running = false; cancelAnimationFrame(raf); canvas.removeEventListener("pointerdown", md); canvas.removeEventListener("pointerup", mu); canvas.removeEventListener("pointercancel", mu); canvas.removeEventListener("pointermove", mm); canvas.removeEventListener("pointerleave", leave); canvas.removeEventListener("wheel", wh); window.removeEventListener("keydown", kd); window.removeEventListener("keyup", ku); window.removeEventListener("keydown", unlock); canvas.removeEventListener("pointerdown", unlock); if (proc) proc.disconnect(); if (actx) actx.close(); },
    };
  }
  return { start };
})();
