/* Traduction de l'éditeur : le français est la langue d'origine, l'anglais est appliqué par-dessus.
 * - Les textes de la page (nœuds texte, title, placeholder) sont remplacés par leur traduction quand la langue est « en »
 *   (l'original est mémorisé, on peut donc revenir au français à tout moment).
 * - Un MutationObserver traduit aussi le texte ajouté plus tard par editor.js (statuts, inspecteur, listes...).
 * - alert / confirm sont traduits de la même façon.
 * Pour ajouter une langue ou corriger une phrase : modifier le dictionnaire D (exact) ou FRAG (morceaux de phrases). */
(function () {
  "use strict";
  const D = {
    "3DS (secours)": "3DS (fallback)",
    "Affiché une seule fois, quand le joueur termine le dernier niveau restant. Le joueur choisit son personnage sur l'écran titre (◀ ▶).": "Shown once, when the player finishes the last remaining level. The player picks a character on the title screen (◀ ▶).",
    "Ajouter un objet": "Add an object",
    "Annuler (Ctrl+Z)": "Undo (Ctrl+Z)",
    "Arrivée": "Goal",
    "Arrivée du niveau": "Level goal",
    "Aucune limite de durée imposée. Sans fichier, le jeu utilise ses sons intégrés. Les très gros sons peuvent manquer de mémoire sur console.": "No duration limit is enforced. Without a file, the game uses its built-in sounds. Very large sounds may run out of memory on console.",
    "Auteur": "Author",
    "Bannière (large)": "Banner (wide)",
    "Bleu/vert = jambes, orange/rouge = bras, couleur d'origine = corps. Réglez hanche, épaule et torse jusqu'à ce que chaque membre soit bien coloré, puis lancez le jeu.": "Blue/green = legs, orange/red = arms, original color = body. Adjust hip, shoulder and torso until each limb is colored correctly, then run the game.",
    "Boss": "Boss",
    "Boss de fin de monde : à écraser plusieurs fois, l'arrivée s'ouvre après sa défaite": "End-of-world boss: stomp it several times, the goal opens after its defeat",
    "Champ de vision °": "Field of view °",
    "Chaque modèle ajouté devient un personnage au choix sur l'écran titre du jeu (◀ ▶). Squelette automatique : jambes et bras s'animent à la marche et au saut.": "Each added model becomes a selectable character on the game's title screen (◀ ▶). Automatic skeleton: legs and arms animate when walking and jumping.",
    "Checkpoint": "Checkpoint",
    "Chronomètre et records": "Timer and records",
    "Ciel": "Sky",
    "Clic : sélectionner · glisser un objet : déplacer · glisser le vide : orbite · clic droit / Maj+glisser : panoramique · molette : zoom · flèches / PgUp / PgDn : déplacer de 0,5 · Suppr : supprimer": "Click: select · drag an object: move · drag empty space: orbit · right-click / Shift+drag: pan · wheel: zoom · arrows / PgUp / PgDn: move by 0.5 · Del: delete",
    "Cliquez sur un objet.": "Click an object.",
    "Clé": "Key",
    "Clé : ouvre les portes du niveau": "Key: opens the level's doors",
    "Compiler": "Build",
    "Danger": "Hazard",
    "Dangers": "Hazards",
    "Description": "Description",
    "Difficile": "Hard",
    "Difficulté": "Difficulty",
    "Distance": "Distance",
    "Dupliquer": "Duplicate",
    "Dupliquer l'objet sélectionné": "Duplicate the selected object",
    "Départ": "Start",
    "Déplacer le niveau vers la gauche": "Move the level left",
    "Déplacer vers la droite": "Move right",
    "Ennemi": "Enemy",
    "Ennemi qui patrouille": "Patrolling enemy",
    "Face avant vers": "Front faces",
    "Facile": "Easy",
    "Fermer (Échap)": "Close (Esc)",
    "Fragile": "Fragile",
    "Graine": "Seed",
    "Hanche (jambes)": "Hip (legs)",
    "Hauteur (m)": "Height (m)",
    "Icône (carrée)": "Icon (square)",
    "Inclinaison °": "Pitch °",
    "Largeur du torse": "Torso width",
    "Le logo est réduit (96×48 max) et dessiné en pixels : il s'affiche sur l'écran « APPUYEZ SUR START » de la console.": "The logo is downscaled (96×48 max) and drawn in pixels: it appears on the console's “PRESS START” screen.",
    "Les niveaux sont répartis dans l'ordre. Le menu affiche « MONDE 1 - NOM ». Laisser vide = pas de mondes.": "Levels are distributed in order. The menu shows “WORLD 1 - NAME”. Leave empty = no worlds.",
    "Logo (image)": "Logo (image)",
    "Longueur": "Length",
    "Message (1 ligne = 1 ligne à l'écran)": "Message (1 line = 1 line on screen)",
    "Mobile": "Moving",
    "Mondes (1 ligne = « NOM, nombre de niveaux »)": "Worlds (1 line = “NAME, number of levels”)",
    "Morceaux de niveau": "Level pieces",
    "Moyen": "Medium",
    "Niveau aléatoire": "Random level",
    "Niveau bonus : gemmes requises (0 = niveau normal)": "Bonus level: gems required (0 = normal level)",
    "Niveaux": "Levels",
    "Niveaux dans l'ordre (verrouillés)": "Levels in order (locked)",
    "Nom": "Name",
    "Objet": "Object",
    "Objets": "Objects",
    "Options avancées": "Advanced options",
    "PRAIRIE, 4\nGROTTE, 4": "MEADOW, 4\nCAVE, 4",
    "Pièce": "Coin",
    "Plateforme": "Platform",
    "Plateforme fixe": "Fixed platform",
    "Plateforme mobile": "Moving platform",
    "Plateforme fragile": "Fragile platform",
    "Plateforme qui s'effondre": "Platform that collapses",
    "Point de départ": "Starting point",
    "Point de passage": "Checkpoint",
    "Portail": "Portal",
    "Portail (deux portails de même numéro sont liés)": "Portal (two portals with the same number are linked)",
    "Porte": "Door",
    "Porte (s'ouvre avec toutes les clés)": "Door (opens with all the keys)",
    "Pouvoir": "Power-up",
    "Pouvoir à ramasser : vitesse, grand saut, bouclier ou coeur (+1 vie)": "Collectible power-up: speed, high jump, shield or heart (+1 life)",
    "Projet": "Project",
    "Prêt.": "Ready.",
    "Recentrage auto": "Auto-recenter",
    "Recharger le projet": "Reload the project",
    "Remplace le niveau par un niveau aléatoire faisable (même graine = même niveau)": "Replaces the level with a feasible random level (same seed = same level)",
    "Rendu CPU, sans GPU : seulement si la 3DS reste sans couleur": "CPU rendering, no GPU: only if the 3DS stays colorless",
    "Repères": "Markers",
    "Ressort": "Spring",
    "Retirer le logo": "Remove the logo",
    "Rétablir (Ctrl+Y)": "Redo (Ctrl+Y)",
    "Sans image, une icône et une bannière sont générées automatiquement. Tailles produites : 3DS 48×48, Wii 128×48, Wii U 128×128 + écrans 1280×720 et 854×480.": "Without an image, an icon and a banner are generated automatically. Sizes produced: 3DS 48×48, Wii 128×48, Wii U 128×128 + screens 1280×720 and 854×480.",
    "Sous-titre": "Subtitle",
    "Supprimer ce niveau": "Delete this level",
    "Supprimer": "Delete",
    "Supprimer l'objet sélectionné (Suppr)": "Delete the selected object (Del)",
    "Supprimer le niveau": "Delete level",
    "Tapis": "Conveyor",
    "Tapis d'accélération": "Speed conveyor",
    "Terrain": "Terrain",
    "Tester le niveau ouvert": "Test the open level",
    "Texte après le niveau": "Text after the level",
    "Texte avant le niveau": "Text before the level",
    "Titre": "Title",
    "Titre court": "Short title",
    "Titre en texte": "Text title",
    "Titre, menu et tous les niveaux": "Title, menu and all levels",
    "Un seul fichier .html jouable partout": "A single .html file playable anywhere",
    "Une gemme = un niveau terminé avec toutes les pièces. Les textes (majuscules, sans accents) apparaissent sur un écran « histoire ». Un niveau bonus ne bloque pas la suite.": "One gem = one level finished with all coins. Texts (uppercase, no accents) appear on a “story” screen. A bonus level does not block progress.",
    "Version": "Version",
    "Vide = aucun texte": "Empty = no text",
    "Vies par niveau (0 = illimitées)": "Lives per level (0 = unlimited)",
    "Voir le squelette": "Show skeleton",
    "Vous avez termine tous les niveaux.\nMerci d'avoir joue !": "You finished all the levels.\nThanks for playing!",
    "FELICITATIONS !": "CONGRATULATIONS!",
    "ZQSD / WASD / flèches : bouger · Q/E ou ← → : caméra (ou souris) · molette : zoom · Espace : saut (2 fois = double saut) · R : recommencer · Entrée = START · M : muet · manette et écran tactile acceptés": "ZQSD / WASD / arrows: move · Q/E or ← →: camera (or mouse) · wheel: zoom · Space: jump (twice = double jump) · R: restart · Enter = START · M: mute · gamepad and touch screen supported",
    "Zone dangereuse": "Danger zone",
    "Épaule (bras)": "Shoulder (arms)",
    "Ce niveau": "This level",
    "Tout le jeu": "Whole game",
    "Ajouter un modèle": "Add a model",
    "Exporter (.html)": "Export (.html)",
    "Caméra du jeu": "Game camera",
    "Écran titre du jeu": "Game title screen",
    "Enregistrer": "Save",
    "Remplacer le fichier": "Replace the file",
    "Ouvrir": "Open",
    "Application (icônes)": "App (icons)",
    "Sons (MP3, WAV, OGG…)": "Sounds (MP3, WAV, OGG…)",
    "Retirer": "Remove",
    "Mondes et histoire": "Worlds and story",
    "Écran de fin": "End screen",
    "Niveau": "Level",
    "Personnages": "Characters",
    "Langue du jeu": "Game language",
    "Apparence du jeu": "Game appearance",
    "Titres et sélection": "Titles and selection", "Texte secondaire": "Secondary text", "Ombre du texte": "Text shadow", "Ombre des titres": "Title shadow",
    "Fond des panneaux": "Panel background", "Élément sélectionné": "Selected item", "Boutons (écran tactile)": "Buttons (touch screen)",
    "Fond de l'écran tactile": "Touch screen background", "Succès": "Success", "Alerte": "Warning", "Sol du menu": "Menu ground",
    "Fond du menu : haut": "Menu background: top", "Fond du menu : bas": "Menu background: bottom",
    "Couleur d'origine": "Original color",
    "Chaque couleur remplace celle d'origine dans les menus. ✕ = couleur d'origine. Le fond est un dégradé (sans réglage : le ciel de chaque niveau).": "Each color replaces the original one in the menus. ✕ = original color. The background is a gradient (unset: each level's sky).",
    "Textes de l'interface": "Interface texts",
    "Réinitialiser l'apparence": "Reset appearance",
    "Langue de l'éditeur": "Editor language",
    "La langue des textes du jeu exporté (menus, pause, écran de fin...). Indépendante de la langue de l'éditeur.": "Language of the exported game's texts (menus, pause, end screen...). Independent of the editor language.",
    // JS (editor.js, pieces.js, play.js)
    "Arène ±": "Arena ±",
    "Patr.": "Patrol",
    "Pos.": "Pos.",
    "Taille": "Size",
    "Course": "Travel",
    "Couleur": "Color",
    "Vitesse": "Speed",
    "Cap (°)": "Heading (°)",
    "Type": "Type",
    "Paire n°": "Pair no.",
    "Points de vie": "Hit points",
    "Vitesse (8 s)": "Speed (8 s)", "Grand saut (10 s)": "High jump (10 s)", "Bouclier (20 s)": "Shield (20 s)", "Coeur (+1 vie)": "Heart (+1 life)",
    "0° = vers -Z (« devant » au départ)": "0° = toward -Z (“front” at the start)",
    "Deux portails avec le même numéro sont reliés.": "Two portals with the same number are linked.",
    "Le boss se bat en sautant dessus (comme un ennemi). L'arrivée du niveau ne s'active qu'une fois le boss vaincu. 2 boss maximum par niveau.": "The boss is fought by jumping on it (like an enemy). The level goal only activates once the boss is defeated. 2 bosses max per level.",
    "Le coeur ne sert que si « Vies par niveau » est supérieur à 0.": "The heart is only useful if “Lives per level” is above 0.",
    "Aucun : le héros est en blocs (9 couleurs au choix dans le jeu).": "None: the hero is made of blocks (9 colors to choose from in the game).",
    "Plateforme + pièces": "Platform + coins", "Escalier": "Stairs", "Pont étroit": "Narrow bridge", "Zigzag": "Zigzag", "Tuiles fragiles": "Fragile tiles",
    "Ressort (montée)": "Spring (climb)", "Ennemis": "Enemies", "Zone de lave": "Lava zone", "Tapis + grand saut": "Conveyor + high jump", "Tour à ressorts": "Spring tower", "Arène de boss": "Boss arena",
    "Prairie": "Meadow", "Désert": "Desert", "Neige": "Snow", "Volcan": "Volcano", "Bonbons": "Candy",
    "Saut": "Jump", "Double saut": "Double jump", "Écrasement d'ennemi": "Enemy stomp", "Chute / mort": "Fall / death", "Victoire": "Victory",
    "Musique du titre / menu": "Title / menu music",
    "Son intégré (synthétisé)": "Built-in sound (synthesized)",
    "Créer un nouveau niveau": "Create a new level",
    "Replier / déplier": "Collapse / expand",
    "Écouter": "Listen",
    "Remplacer tous les objets de ce niveau par un niveau aléatoire ? (annulable avec Ctrl+Z)": "Replace all objects in this level with a random level? (undo with Ctrl+Z)",
    "Retirer ce personnage ?": "Remove this character?",
    "Fichier introuvable": "File not found",
    "Nouveau niveau créé.": "New level created.",
    "Jeu complet : titre → menu → niveaux (Entrée = START, Échap = retour, M = muet).": "Full game: title → menu → levels (Enter = START, Esc = back, M = mute).",
    "Test du niveau (moteur C compilé en WebAssembly, même logique que sur console).": "Level test (C engine compiled to WebAssembly, same logic as on console).",
    "devkitPro introuvable (compilation 3DS / Wii / Wii U indisponible)": "devkitPro not found (3DS / Wii / Wii U builds unavailable)",
    "⚠ Très long : sur 3DS/Wii, un gros son peut manquer de mémoire.": "⚠ Very long: on 3DS/Wii, a large sound may run out of memory.",
    "✘ Image illisible.": "✘ Unreadable image.",
    "Jeu invalide (aucun niveau jouable ?)": "Invalid game (no playable level?)",
    "Niveau trop grand": "Level too large",
    "Nom de projet invalide": "Invalid project name", "Niveau inconnu": "Unknown level",
    "Impossible de supprimer ce niveau": "Cannot delete this level", "Déplacement impossible": "Cannot move",
    "Emplacement de son invalide": "Invalid sound slot", "Son invalide": "Invalid sound", "Cible inconnue": "Unknown target", "introuvable": "not found",
    "Logo trop grand (128x128 maximum)": "Logo too large (128x128 maximum)",
  };
  /* Morceaux de phrases (textes assemblés par editor.js) : remplacés dans l'ordre, du plus long au plus court. */
  const FRAG = [
    ["enregistré (projects/", "saved (projects/"],
    ["Niveau aléatoire n° ", "Random level no. "],
    ["toujours faisable avec les sauts du jeu.", "always feasible with the game's jumps."],
    ["Morceau « ", "Piece “"], [" » posé (", "” placed ("], [" objets) : il se prolonge vers -Z.", " objects): it extends toward -Z."],
    ["(peut prendre un moment)", "(this may take a moment)"],
    ["Compilation ", "Building "],
    ["… import du personnage (", "… importing the character ("],
    ["✔ Personnage remplacé", "✔ Character replaced"], ["✔ Personnage ajouté", "✔ Character added"],
    [" triangles", " triangles"],
    ["Squelette automatique placé : vérifiez les couleurs jambes/bras et réglez hanche, épaule et torse si besoin. Réglez « Face avant vers » si le modèle regarde du mauvais côté.", "Automatic skeleton placed: check the leg/arm colors and adjust hip, shoulder and torso if needed. Set “Front faces” if the model looks the wrong way."],
    ["✔ Logo ajouté (", "✔ Logo added ("], [" bandes).", " strips)."],
    ["✔ Son ajouté (", "✔ Sound added ("], [" Mo une fois compacté", " MB once compacted"],
    ["✘ Fichier audio illisible : ", "✘ Unreadable audio file: "],
    ["✘ Import impossible : ", "✘ Import failed: "],
    ["✔ Jeu exporté : ", "✔ Game exported: "],
    ["\n(un seul fichier, jouable dans n'importe quel navigateur, sous Windows comme ailleurs)", "\n(a single file, playable in any browser, on Windows or elsewhere)"],
    ["Projet « ", "Project “"], [" » ouvert (", "” opened ("], [" objets).", " objects)."],
    ["Supprimer définitivement le niveau ", "Permanently delete level "],
    ["Musique du niveau ", "Level music "], ["Effet : ", "Effect: "],
    ["✔ Succès", "✔ Success"], ["✘ Échec", "✘ Failure"], ["Erreur : ", "Error: "], ["échec", "failure"],
    ["Pièces ", "Coins "], [" · Chutes ", " · Falls "], [" · NIVEAU TERMINÉ !", " · LEVEL COMPLETE!"],
    [" tri", " tri"], ["Aléatoire ", "Random "], ["Niveau ", "Level "], [" ?", "?"],
  ].sort((a, b) => b[0].length - a[0].length);

  const RE_LEAD = /^([^A-Za-zÀ-ÿ0-9«"(<\-+]*)([\s\S]*?)(\s*)$/;
  function tr(s) {
    if (!s || !/[A-Za-zÀ-ÿ]/.test(s)) return s;
    const m = RE_LEAD.exec(s); if (!m) return s;
    const core = m[2];
    if (D[core] !== undefined) return m[1] + D[core] + m[3];
    let out = s, ch = false;
    for (const [a, b] of FRAG) if (out.indexOf(a) >= 0) { out = out.split(a).join(b); ch = true; }
    return ch ? out : s;
  }

  let lang = "fr";
  try { lang = localStorage.getItem("ps_ui_lang") || ((navigator.language || "fr").toLowerCase().startsWith("fr") ? "fr" : "en"); } catch (e) { lang = "fr"; }
  const orig = new WeakMap(), setTxt = new WeakMap();
  const ATTRS = ["title", "placeholder", "aria-label"];

  function doText(n) {
    const cur = n.data;
    if (setTxt.get(n) === cur) return;                           // notre propre traduction : rien à refaire
    if (lang === "en") { const t = tr(cur); if (t !== cur) { orig.set(n, cur); setTxt.set(n, t); n.data = t; } else orig.delete(n); }
    else orig.delete(n);
  }
  function doAttr(el, a) {
    const key = "i18n_" + a, cur = el.getAttribute(a); if (cur == null) return;
    const rec = el[key];
    if (rec && rec.t === cur) return;
    if (lang === "en") { const t = tr(cur); if (t !== cur) { el[key] = { o: cur, t }; el.setAttribute(a, t); } else el[key] = null; }
    else el[key] = null;
  }
  function walk(root) {
    if (root.nodeType === 3) { if (!root.parentNode || !root.parentNode.closest || !root.parentNode.closest("[data-noi18n],script,style")) doText(root); return; }
    if (root.nodeType !== 1 || (root.closest && root.closest("[data-noi18n]")) || /^(SCRIPT|STYLE)$/.test(root.tagName)) return;
    for (const a of ATTRS) if (root.hasAttribute(a)) doAttr(root, a);
    for (let c = root.firstChild; c; c = c.nextSibling) walk(c);
  }
  function restore(root) {                                         // retour au français
    if (root.nodeType === 3) { if (orig.has(root)) { root.data = orig.get(root); orig.delete(root); setTxt.delete(root); } return; }
    if (root.nodeType !== 1) return;
    for (const a of ATTRS) { const r = root["i18n_" + a]; if (r) { root.setAttribute(a, r.o); root["i18n_" + a] = null; } }
    for (let c = root.firstChild; c; c = c.nextSibling) restore(c);
  }
  const obs = new MutationObserver((ms) => {
    if (lang !== "en") return;
    for (const m of ms) {
      if (m.type === "childList") m.addedNodes.forEach((n) => walk(n));
      else if (m.type === "characterData") doText(m.target);
      else if (m.type === "attributes") doAttr(m.target, m.attributeName);
    }
  });
  function apply() {
    document.documentElement.lang = lang;
    if (lang === "en") walk(document.body); else restore(document.body);
    document.querySelectorAll("[data-lang]").forEach((b) => b.classList.toggle("on", b.dataset.lang === lang));
    document.title = "Homebrew Platformer Studio";
  }
  function setLang(l) {
    lang = l === "en" ? "en" : "fr";
    try { localStorage.setItem("ps_ui_lang", lang); } catch (e) { /* stockage indisponible : la langue ne sera pas mémorisée */ }
    apply();
    window.dispatchEvent(new CustomEvent("ps-lang", { detail: lang }));
  }
  const _alert = window.alert.bind(window), _confirm = window.confirm.bind(window);
  window.alert = (m) => _alert(lang === "en" ? tr(String(m)) : m);
  window.confirm = (m) => _confirm(lang === "en" ? tr(String(m)) : m);
  window.PSI18N = { tr: (s) => (lang === "en" ? tr(s) : s), setLang, get lang() { return lang; } };

  document.addEventListener("DOMContentLoaded", () => {
    document.querySelectorAll("[data-lang]").forEach((b) => b.addEventListener("click", () => setLang(b.dataset.lang)));
    obs.observe(document.body, { childList: true, subtree: true, characterData: true, attributes: true, attributeFilter: ATTRS });
    apply();
  });
})();
