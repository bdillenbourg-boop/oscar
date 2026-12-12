// OSCAR · comportement de la tête : suivre la personne, chercher, s'endormir, faire des gestes.
// Convention : rotation positive = OSCAR tourne vers SA gauche ; inclinaison positive = il lève la tête.

import { reglages } from "./reglages.js";

const CHAMP_H = 70;   // champ horizontal approximatif de la caméra frontale en paysage (deg)
const CHAMP_V = 52;

export class Tete {
  constructor(liaison, yeux) {
    this.liaison = liaison;
    this.yeux = yeux;
    this.rotation = 0;
    this.inclinaison = -10;
    this.mode = "veille";          // suivi | recherche | veille | geste
    this.dernierVisage = 0;
    this.prochaineRecherche = 0;
    this.geste = null;
    this.onReveil = () => {};
    this.onEndormi = () => {};
    setInterval(() => this.tic(), 100);
  }

  // Appelé par le repérage à chaque image analysée
  visage(v) {
    const maintenant = performance.now();
    if (!v.present) return;
    const etaitAbsent = maintenant - this.dernierVisage > 3000;
    this.dernierVisage = maintenant;
    if (this.mode === "veille") { this.mode = "suivi"; this.onReveil(); }
    if (etaitAbsent && this.mode !== "geste") this.yeux.changerHumeur("content");
    if (this.mode === "geste") return;
    this.mode = "suivi";

    // Les yeux regardent la personne tout de suite ; la tête suit plus calmement
    this.yeux.regarder(-v.x * 1.2, v.y * 1.1);

    const zoneMorte = 0.1;
    const ex = Math.abs(v.x) > zoneMorte ? v.x : 0;
    const ey = Math.abs(v.y) > zoneMorte ? v.y : 0;
    if (!ex && !ey) return;
    const g = reglages.gainSuivi * 0.35;
    // Personne à gauche dans l'image = à gauche d'OSCAR : il tourne vers sa gauche (rotation positive)
    this.rotation -= ex * (CHAMP_H / 2) * g;
    this.inclinaison -= ey * (CHAMP_V / 2) * g;
    const erreur = Math.hypot(ex, ey);
    this.envoyer(25 + erreur * 60);
  }

  tic() {
    const maintenant = performance.now();
    if (this.mode === "geste") return this.jouerGeste(maintenant);
    const absence = maintenant - this.dernierVisage;

    if (this.mode === "suivi" && absence > 4000) {
      this.mode = "recherche";
      this.yeux.changerHumeur("curieux");
      this.prochaineRecherche = 0;
    }
    if (this.mode === "recherche") {
      if (absence > 60000) return this.endormir();
      if (maintenant > this.prochaineRecherche) {
        // Regarder ailleurs, au hasard, comme quelqu'un qui jette un œil dans l'atelier
        const r = (Math.random() * 2 - 1) * reglages.rotationMax * 0.8;
        const i = -25 + Math.random() * 25;
        this.yeux.regarder(Math.sign(r - this.rotation) * 0.6, 0);
        this.rotation = r; this.inclinaison = i;
        this.envoyer(18);
        this.prochaineRecherche = maintenant + 3500 + Math.random() * 4000;
        setTimeout(() => this.mode === "recherche" && this.yeux.regarder(0, 0), 900);
      }
    }
  }

  endormir() {
    this.mode = "veille";
    this.yeux.changerHumeur("endormi");
    this.yeux.regarder(0, 0.4);
    this.liaison.envoyer("R");
    this.onEndormi();
  }

  reveiller() {
    if (this.mode === "veille") this.mode = "recherche";
    this.dernierVisage = performance.now() - 3500;
    this.yeux.changerHumeur("neutre");
    this.inclinaison = -5; this.envoyer(30);
  }

  // Gestes : suite de positions relatives à la pose actuelle (deg), durée en ms
  faireGeste(nom) {
    const G = {
      oui:      [[0, 9, 180], [0, -7, 180], [0, 8, 180], [0, 0, 200]],
      non:      [[16, 0, 200], [-16, 0, 220], [12, 0, 200], [0, 0, 200]],
      gauche:   [[45, 0, 600], [45, 0, 900], [0, 0, 600]],
      droite:   [[-45, 0, 600], [-45, 0, 900], [0, 0, 600]],
      haut:     [[0, 15, 500], [0, 15, 900], [0, 0, 500]],
      bas:      [[0, -25, 500], [0, -25, 900], [0, 0, 500]],
      etonne:   [[0, 8, 150], [0, 6, 600], [0, 0, 300]],
    }[nom];
    if (!G) return false;
    this.geste = { etapes: G, i: -1, fin: 0, base: [this.rotation, this.inclinaison], modePrecedent: this.mode === "geste" ? "suivi" : this.mode };
    this.mode = "geste";
    this.jouerGeste(performance.now());
    return true;
  }

  jouerGeste(maintenant) {
    const g = this.geste;
    if (maintenant < g.fin) return;
    g.i++;
    if (g.i >= g.etapes.length) { this.mode = g.modePrecedent === "veille" ? "recherche" : g.modePrecedent; this.geste = null; return; }
    const [dr, di, duree] = g.etapes[g.i];
    this.rotation = g.base[0] + dr;
    this.inclinaison = g.base[1] + di;
    this.envoyer(Math.min(100, (Math.hypot(dr, di) / (duree / 1000)) / 1.6 + 20), true);
    g.fin = maintenant + duree;
  }

  envoyer(vitesse, sansBorneSuivi = false) {
    const rMax = sansBorneSuivi ? 120 : reglages.rotationMax;
    this.rotation = Math.max(-rMax, Math.min(rMax, this.rotation));
    this.inclinaison = Math.max(reglages.inclinaisonMin, Math.min(reglages.inclinaisonMax, this.inclinaison));
    const r = reglages.inverserRotation ? -this.rotation : this.rotation;
    const i = reglages.inverserInclinaison ? -this.inclinaison : this.inclinaison;
    this.liaison.cible(r, i, Math.max(5, Math.min(100, vitesse)));
  }
}
