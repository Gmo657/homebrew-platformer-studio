global.window={alert(){},confirm(){},addEventListener(){},dispatchEvent(){}};global.document={documentElement:{},addEventListener(){}};
global.localStorage={getItem:()=>"en",setItem(){}};global.navigator={language:"fr"};global.MutationObserver=class{observe(){}};global.CustomEvent=class{};
require(require('path').join(__dirname,'..','editor','i18n.js'));
const t=window.PSI18N.tr, assert=require('assert');
assert.equal(t("🌐 Exporter (.html)"),"🌐 Export (.html)");
assert.equal(t("Niveau 3 enregistré (projects/demo)"),"Level 3 saved (projects/demo)");
assert.equal(t("Pièces 3/10 · Chutes 2 · NIVEAU TERMINÉ !"),"Coins 3/10 · Falls 2 · LEVEL COMPLETE!");
assert.equal(t("Mon propre texte"),"Mon propre texte");
console.log("i18n ok");
// uitexts.js doit rester synchronisé avec TR_TAB (runtime/src/app.c)
{
  const fs = require("fs"), path = require("path");
  global.window = global.window || {};
  eval(fs.readFileSync(path.join(__dirname, "..", "editor", "uitexts.js"), "utf8"));
  const src = fs.readFileSync(path.join(__dirname, "..", "runtime", "src", "app.c"), "utf8");
  const tab = src.slice(src.indexOf("TR_TAB[] = {"), src.indexOf("static const char *tr("));
  const keys = [...tab.matchAll(/\{ "((?:[^"\\]|\\.)*)", "((?:[^"\\]|\\.)*)" \},/g)].map((m) => m[1]);
  const listed = new Set(window.PS_UI_TEXTS.map((x) => x[0]));
  for (const [fr] of window.PS_UI_TEXTS) assert.ok(keys.includes(fr), "texte inconnu du jeu : " + fr);
  for (const k of keys) if (k === k.trim() && !["MONDE", "JOUEUR", "JOUEURS", "MANETTE"].includes(k)) assert.ok(listed.has(k), "texte non personnalisable : " + k);
  console.log("uitexts ok (" + listed.size + ")");
}
