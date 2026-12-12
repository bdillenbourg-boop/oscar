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

// Compréhension locale, sans clé ni réseau
globalThis.window ??= {};
// Reconnaissance vocale factice : on garde chaque instance pour lui envoyer des résultats
const instances = [];
window.webkitSpeechRecognition = class { constructor() { instances.push(this); } start() { this.onstart?.(); } abort() { this.onend?.(); } };
localStorage.setItem("oscar.reglages", JSON.stringify({ prises: "Aspirateur ; 192.168.1.41 ; 2 ; 0\nLumière établi ; 192.168.1.42 ; 1 ; 0" }));
const { Outils } = await import("../telephone/js/outils.js");
const ordres = [], gestes = [];
const etats = {};
const outils = new Outils({
  atelier: new Atelier({ envoyer() {} }),
  tete: { faireGeste: (g) => gestes.push(g) },
  yeux: { changerHumeur() {} },
  liaison: { shelly: async (p, a) => { ordres.push(`${p.nom} ${a}`); if (a !== "etat") etats[p.nom] = a; return etats[p.nom] ?? "off"; } },
});
const dialogue = [
  ["allume l’aspirateur", "Aspirateur allumé."],
  ["est-ce que l'aspirateur est allumé ?", "Oui, Aspirateur est allumé."],
  ["éteins la lumière de l'établi", "Lumière établi éteint."],
  ["éteins tout", "Tout est éteint."],
  ["mets un minuteur de 10 minutes pour la colle", "C'est parti pour 10 min."],
  ["combien de temps il reste ?", /^Colle : encore (10|9 min)/],
  ["note que il faut des vis M5", "C'est noté."],
  ["lis mes notes", /^Tes dernières notes : .*il faut des vis M5\.$/],
  ["fais oui de la tête", "Oui !"],
  ["bonjour", /^Bon(jour|soir) !/],
  ["qu'est-ce que tu sais faire ?", /^Je sais lancer un minuteur/],
  ["quelles prises tu commandes ?", "Je commande : Aspirateur, Lumière établi."],
  ["ouvre Gemini", "Touche le bouton pour ouvrir Gemini, ou dis : Hey Google."],
  ["raconte-moi une blague", null],
];
for (const [phrase, attendu] of dialogue) {
  const r = await outils.local(phrase);
  if (attendu instanceof RegExp) assert.match(r ?? "", attendu, phrase); else assert.equal(r, attendu, phrase);
}
assert.deepEqual(gestes, ["oui"]);
assert.ok(ordres.includes("Lumière établi off"));

// Mot d'éveil : variantes de transcription
const { Voix } = await import("../telephone/js/voix.js");
const v = new Voix();
const recu = [];
v.onDemande = (t) => recu.push(t);
v.onEcoute = (oui) => oui && recu.push("(écoute)");
for (const p of ["Oscar, mets un minuteur de 5 minutes", "oskar quelle heure est-il", "aussi car allume l'aspirateur",
  "Oscar", "il fait beau aujourd'hui", "Pascal est passé"]) v.phrase(p);
assert.deepEqual(recu.slice(0, 4), ["mets un minuteur de 5 minutes", "quelle heure est-il", "allume l'aspirateur", "(écoute)"]);
assert.equal(recu.length, 5);   // la phrase suivant « Oscar » seul lui est adressée, « Pascal » ne réveille pas
assert.equal(recu[4], "il fait beau aujourd'hui");

// Android : phrase jamais validée (isFinal absent) : OSCAR agit après 1,2 s de stabilité, une seule fois
const v2 = new Voix();
const demandes = [];
v2.onDemande = (t) => demandes.push(t);
let quelquun = false;
v2.presence = () => quelquun;
v2.demarrer();
assert.equal(v2.rec, undefined, "personne devant : pas d'écoute, donc pas de bip");
quelquun = true;
v2.lancerEcoute();
const rec = instances.at(-1);
const resultat = (texte, isFinal = false) => rec.onresult({ resultIndex: 0, results: [Object.assign([{ transcript: texte }], { isFinal })] });
resultat("Oscar quelle");
resultat("Oscar quelle heure est-il");
await new Promise((r) => setTimeout(r, 2300));
assert.deepEqual(demandes, ["quelle heure est-il"]);
resultat("Oscar quelle heure est-il", true);   // validation tardive : ignorée, déjà exécutée
rec.onend();
assert.deepEqual(demandes, ["quelle heure est-il"]);
// Coupure avant la stabilité : la phrase en suspens est exécutée à la fin de l'écoute
v2.lancerEcoute();
const rec2 = instances.at(-1);
rec2.onresult({ resultIndex: 0, results: [Object.assign([{ transcript: "Oscar éteins tout" }], { isFinal: false })] });
rec2.onend();
assert.deepEqual(demandes, ["quelle heure est-il", "éteins tout"]);
// Phrase inachevée : OSCAR attend plus longtemps et ne coupe pas la parole
v2.lancerEcoute();
const rec3 = instances.at(-1);
const r3 = (t) => rec3.onresult({ resultIndex: 0, results: [Object.assign([{ transcript: t }], { isFinal: false })] });
r3("Oscar");
await new Promise((r) => setTimeout(r, 2300));
r3("Oscar mets un minuteur de");
await new Promise((r) => setTimeout(r, 2300));
assert.equal(demandes.length, 2, "pas encore : la phrase finit par « de »");
r3("Oscar mets un minuteur de 5 minutes pour la colle");
await new Promise((r) => setTimeout(r, 2300));
assert.equal(demandes.at(-1), "mets un minuteur de 5 minutes pour la colle");
// « Oscar », pause, puis la suite dans un second morceau : une seule demande, complète
rec3.onend();
await new Promise((r) => setTimeout(r, 400));   // OSCAR relance l'écoute tout seul
const rec4 = instances.at(-1);
assert.notEqual(rec4, rec3);
const morceau = (t, f) => Object.assign([{ transcript: t }], { isFinal: f });
rec4.onresult({ resultIndex: 0, results: [morceau("Oscar", true)] });
rec4.onresult({ resultIndex: 1, results: [morceau("Oscar", true), morceau("quelle heure", false)] });
rec4.onresult({ resultIndex: 1, results: [morceau("Oscar", true), morceau("quelle heure est-il", false)] });
await new Promise((r) => setTimeout(r, 2300));
assert.equal(demandes.at(-1), "quelle heure est-il");
clearInterval(v2.garde);

console.log("Tests téléphone : tout est conforme.");
process.exit(0);
