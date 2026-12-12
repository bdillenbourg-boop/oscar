// Tests des outils d'atelier côté téléphone : node tests/test_telephone.mjs
import assert from "node:assert/strict";

// Environnement minimal de navigateur
globalThis.localStorage = { d: {}, getItem(k) { return this.d[k] ?? null; }, setItem(k, v) { this.d[k] = v; }, removeItem(k) { delete this.d[k]; } };
const { lireDuree, formaterDuree, Atelier } = await import("../telephone/js/atelier.js");

const cas = {
  "mets un minuteur de 5 minutes": 300,
  "minuteur 10 min pour la colle": 600,
  "rappelle-moi dans 1 h 30": 5400,
  "une heure et demie": 5400,
  "deux minutes trente secondes": 150,
  "90 secondes": 90,
  "un quart d'heure": 900,
  "une demi-heure": 1800,
  "dans 1,5 minute": 90,
  "minuteur de vingt minutes": 1200,
  "bonjour": null,
};
for (const [texte, attendu] of Object.entries(cas)) assert.equal(lireDuree(texte), attendu, texte);

assert.equal(formaterDuree(300), "5 min");
assert.equal(formaterDuree(150), "2 min 30");
assert.equal(formaterDuree(5400), "1 h 30");
assert.equal(formaterDuree(42), "42 s");

const envoyes = [];
const atelier = new Atelier({ envoyer: (l) => envoyes.push(l) });
const m = atelier.lancer(300, "Colle à bois");
assert.match(envoyes.at(-1), new RegExp(`^M ${m.id} 300 300 Colle à bois$`));
assert.equal(atelier.trouver("colle").id, m.id);
atelier.noter("Commander des vis M5");
assert.equal(envoyes.at(-1), "N Commander des vis M5");
assert.match(atelier.resume(), /Colle à bois/);
atelier.annuler("colle");
assert.equal(envoyes.at(-1), `K ${m.id}`);
assert.equal(atelier.minuteurs.length, 0);

console.log("Tests téléphone : tout est conforme.");
process.exit(0);
