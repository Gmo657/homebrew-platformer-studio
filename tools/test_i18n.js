global.window={alert(){},confirm(){},addEventListener(){},dispatchEvent(){}};global.document={documentElement:{},addEventListener(){}};
global.localStorage={getItem:()=>"en",setItem(){}};global.navigator={language:"fr"};global.MutationObserver=class{observe(){}};global.CustomEvent=class{};
require(require('path').join(__dirname,'..','editor','i18n.js'));
const t=window.PSI18N.tr, assert=require('assert');
assert.equal(t("🌐 Exporter (.html)"),"🌐 Export (.html)");
assert.equal(t("Niveau 3 enregistré (projects/demo)"),"Level 3 saved (projects/demo)");
assert.equal(t("Pièces 3/10 · Chutes 2 · NIVEAU TERMINÉ !"),"Coins 3/10 · Falls 2 · LEVEL COMPLETE!");
assert.equal(t("Mon propre texte"),"Mon propre texte");
console.log("i18n ok");
