/* Panneau « Apparence du jeu » : couleurs des menus, fond en dégradé et textes de l'interface.
 * Les réglages sont enregistrés dans le projet (game.json -> theme) et appliqués au jeu exporté (web, 3DS, Wii, Wii U). */
(function () {
  "use strict";
  const ROLES = [   // [rôle, libellé, couleur d'origine] — l'ordre doit rester celui de TH_DEF dans runtime/src/app.c
    ["Titres et sélection", "#FFE24A"], ["Texte", "#FFFFFF"], ["Texte secondaire", "#BBD0FF"], ["Ombre du texte", "#203060"],
    ["Ombre des titres", "#402000"], ["Fond des panneaux", "#102040"], ["Élément sélectionné", "#25417A"], ["Boutons (écran tactile)", "#2F6FDB"],
    ["Fond de l'écran tactile", "#14233F"], ["Succès", "#60FF80"], ["Alerte", "#FF6070"], ["Sol du menu", "#3FA34D"],
  ];
  let th = { colors: {}, bgtop: "", bgbot: "", texts: {} };
  const $ = (s) => document.querySelector(s);
  const tr = (s) => (window.PSI18N ? window.PSI18N.tr(s) : s);
  let timer = null;
  function save() {
    clearTimeout(timer);
    timer = setTimeout(() => { if (window.api) api("game", { theme: th }); }, 300);
  }
  function colorRow(label, def, get, set) {
    const row = document.createElement("div"); row.className = "row";
    const sp = document.createElement("span"); sp.textContent = label; sp.style.flex = "1";
    const inp = document.createElement("input"); inp.type = "color"; inp.value = get() ? "#" + get() : def;
    const rst = document.createElement("button"); rst.textContent = "✕"; rst.title = "Couleur d'origine"; rst.style.visibility = get() ? "visible" : "hidden";
    inp.addEventListener("input", () => { set(inp.value.slice(1).toUpperCase()); rst.style.visibility = "visible"; save(); });
    rst.addEventListener("click", () => { set(""); inp.value = def; rst.style.visibility = "hidden"; save(); });
    row.append(sp, inp, rst); return row;
  }
  function render() {
    const host = $("#themePanel"); if (!host) return;
    const g = (typeof gameInfo !== "undefined" && gameInfo) || {};
    th = { colors: Object.assign({}, (g.theme || {}).colors), bgtop: (g.theme || {}).bgtop || "", bgbot: (g.theme || {}).bgbot || "", texts: Object.assign({}, (g.theme || {}).texts) };
    host.textContent = "";
    ROLES.forEach(([label, def], i) => host.append(colorRow(label, def, () => th.colors[i] || "", (v) => { if (v) th.colors[i] = v; else delete th.colors[i]; })));
    const bgTop = colorRow("Fond du menu : haut", "#1030A0", () => th.bgtop, (v) => { th.bgtop = v; if (!v) th.bgbot = ""; else if (!th.bgbot) th.bgbot = "7EC8F0"; });
    const bgBot = colorRow("Fond du menu : bas", "#7EC8F0", () => th.bgbot, (v) => { th.bgbot = v; if (!v) th.bgtop = ""; else if (!th.bgtop) th.bgtop = "1030A0"; });
    host.append(bgTop, bgBot);
    const small = document.createElement("small"); small.className = "help";
    small.textContent = "Chaque couleur remplace celle d'origine dans les menus. ✕ = couleur d'origine. Le fond est un dégradé (sans réglage : le ciel de chaque niveau).";
    host.append(small);
    const det = document.createElement("details"); const sm = document.createElement("summary"); sm.textContent = "Textes de l'interface"; det.append(sm);
    const en = ((g.lang || "fr") === "en");
    (window.PS_UI_TEXTS || []).forEach(([fr, eng]) => {
      const lab = document.createElement("label"); lab.append(document.createTextNode(""));
      const inp = document.createElement("input"); inp.maxLength = 40; inp.style.width = "130px"; inp.style.textTransform = "uppercase";
      inp.placeholder = en ? eng : fr; inp.value = th.texts[fr] || "";
      lab.firstChild.data = (en ? eng : fr) + " ";
      lab.setAttribute("data-noi18n", "");
      inp.addEventListener("change", () => { const v = inp.value.trim(); if (v) th.texts[fr] = v.toUpperCase(); else delete th.texts[fr]; save(); });
      lab.append(inp); det.append(lab);
    });
    host.append(det);
    const rs = document.createElement("button"); rs.textContent = "Réinitialiser l'apparence";
    rs.addEventListener("click", () => { th = { colors: {}, bgtop: "", bgbot: "", texts: {} }; if (window.api) api("game", { theme: th }).then(() => { if (typeof gameInfo !== "undefined" && gameInfo) gameInfo.theme = th; render(); }); });
    host.append(rs);
  }
  window.renderTheme = render;
  window.addEventListener("ps-lang", render);
})();
