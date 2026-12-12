// OSCAR · les yeux, dessinés sur l'écran du S23 Ultra.
// Deux yeux menthe sur fond noir, placés au-dessus du masque « lunettes ».
// Le regard suit la personne, les paupières clignent et changent selon l'humeur.

import { reglages } from "./reglages.js";

const MENTHE = "#9FE1CB";

// Forme des paupières par humeur : haut / bas (0 = ouvert, 1 = fermé), inclinaison des sourcils
const HUMEURS = {
  neutre:     { haut: 0.0,  bas: 0.0,  pente: 0,     echelle: 1.0 },
  content:    { haut: 0.0,  bas: 0.45, pente: 0,     echelle: 1.0 },
  curieux:    { haut: 0.0,  bas: 0.0,  pente: 0,     echelle: 1.12, asym: true },
  concentre:  { haut: 0.35, bas: 0.15, pente: 0.25,  echelle: 0.95 },
  surpris:    { haut: 0.0,  bas: 0.0,  pente: 0,     echelle: 1.25 },
  triste:     { haut: 0.3,  bas: 0.0,  pente: -0.35, echelle: 0.95 },
  endormi:    { haut: 0.88, bas: 0.0,  pente: 0,     echelle: 1.0 },
  ecoute:     { haut: 0.0,  bas: 0.1,  pente: 0,     echelle: 1.06 },
};

export class Yeux {
  constructor(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext("2d");
    this.regard = { x: 0, y: 0 };       // cible du regard, de −1 à 1
    this.regardLisse = { x: 0, y: 0 };
    this.humeur = "neutre";
    this.forme = { ...HUMEURS.neutre };
    this.clignement = 0;                // 0 ouvert → 1 fermé
    this.prochainClignement = performance.now() + 2500;
    this.parle = false;
    this.niveauVoix = 0;
    this.saccade = { x: 0, y: 0, fin: 0 };
    new ResizeObserver(() => this.taille()).observe(canvas);
    this.taille();
    requestAnimationFrame((t) => this.boucle(t));
  }

  taille() {
    const r = this.canvas.getBoundingClientRect();
    const dpr = Math.min(devicePixelRatio || 1, 2);
    this.canvas.width = Math.round(r.width * dpr);
    this.canvas.height = Math.round(r.height * dpr);
  }

  regarder(x, y) { this.regard.x = Math.max(-1, Math.min(1, x)); this.regard.y = Math.max(-1, Math.min(1, y)); }
  changerHumeur(nom) { if (HUMEURS[nom]) this.humeur = nom; }
  cligner() { this.prochainClignement = 0; }

  boucle(t) {
    requestAnimationFrame((tt) => this.boucle(tt));
    const dt = Math.min(0.05, (t - (this.dernier || t)) / 1000);
    this.dernier = t;

    // Clignement automatique (plus rare quand OSCAR est concentré)
    if (t > this.prochainClignement && this.humeur !== "endormi") {
      this.debutClignement = t;
      this.prochainClignement = t + 2200 + Math.random() * 4200;
      if (Math.random() < 0.15) this.prochainClignement = t + 260;  // double clignement
    }
    const c = this.debutClignement ? (t - this.debutClignement) / 160 : 2;
    this.clignement = c < 1 ? Math.sin(c * Math.PI) : 0;

    // Petites saccades quand le regard est au repos : l'œil n'est jamais figé
    if (t > this.saccade.fin) {
      this.saccade = { x: (Math.random() - 0.5) * 0.08, y: (Math.random() - 0.5) * 0.06, fin: t + 600 + Math.random() * 1800 };
    }

    // Lissage du regard et des paupières
    const k = 1 - Math.exp(-dt * 14);
    const sens = reglages.inverserRegard ? -1 : 1;
    this.regardLisse.x += (sens * this.regard.x + this.saccade.x - this.regardLisse.x) * k;
    this.regardLisse.y += (this.regard.y + this.saccade.y - this.regardLisse.y) * k;
    const cible = HUMEURS[this.humeur];
    const kf = 1 - Math.exp(-dt * 8);
    for (const p of ["haut", "bas", "pente", "echelle"]) this.forme[p] += (cible[p] - this.forme[p]) * kf;
    this.forme.asym = cible.asym;

    this.dessiner(t);
  }

  dessiner(t) {
    const { ctx, canvas } = this;
    const W = canvas.width, H = canvas.height;
    ctx.fillStyle = "#000";
    ctx.fillRect(0, 0, W, H);

    // Zone utile : au-dessus du masque
    const hautMasque = (H * reglages.masqueHaut) / 100;
    const cy = hautMasque * 0.5;
    const taille = Math.min(hautMasque * 0.56, W * 0.17);
    const ecart = W * 0.21;
    const dx = this.regardLisse.x * W * 0.09;
    const dy = this.regardLisse.y * hautMasque * 0.14;
    const respiration = 1 + Math.sin(t / 900) * 0.012 + (this.parle ? this.niveauVoix * 0.06 : 0);

    for (const cote of [-1, 1]) {
      const asym = this.forme.asym && cote === 1 ? 0.88 : 1;
      this.oeil(W / 2 + cote * ecart + dx, cy + dy, taille * this.forme.echelle * respiration * asym, cote);
    }

    if (reglages.afficherMasque) {
      ctx.fillStyle = "rgba(156,122,60,.55)";
      ctx.fillRect(0, hautMasque, W, (H * (reglages.masqueBas - reglages.masqueHaut)) / 100);
    }
  }

  // L'œil est dessiné à part (forme + paupières découpées), puis posé avec sa lueur :
  // ainsi la lueur épouse la forme réelle de l'œil, paupières comprises.
  oeil(x, y, d, cote) {
    const f = this.forme;
    const l = d * 0.86, h = d;
    const fermeHaut = Math.min(1, f.haut + this.clignement);
    const fermeBas = f.bas * (1 - this.clignement);
    const marge = Math.ceil(d * 0.6);
    const W = Math.ceil(l + 2 * marge), H = Math.ceil(h + 2 * marge);
    const oc = this.calque ||= document.createElement("canvas");
    if (oc.width !== W || oc.height !== H) { oc.width = W; oc.height = H; }
    const c = oc.getContext("2d");
    c.clearRect(0, 0, W, H);
    c.save();
    c.translate(W / 2, H / 2);
    c.fillStyle = MENTHE;
    c.beginPath();
    c.roundRect(-l / 2, -h / 2, l, h, d * 0.42);
    c.fill();
    // Les paupières « effacent » l'œil : seule la partie visible reste
    c.globalCompositeOperation = "destination-out";
    const yHaut = -h / 2 - 2 + fermeHaut * (h + 4);
    const pente = f.pente * d * 0.5 * cote;
    c.beginPath();
    c.moveTo(-l, -h); c.lineTo(l, -h); c.lineTo(l, yHaut - pente); c.lineTo(-l, yHaut + pente);
    c.closePath(); c.fill();
    if (fermeBas > 0.01) {
      // Paupière basse arrondie : l'œil « sourit »
      c.beginPath();
      c.ellipse(0, h / 2 + h * 0.62 - fermeBas * h * 0.55, l * 0.62, h * 0.62, 0, 0, Math.PI * 2);
      c.fill();
    }
    c.restore();

    const { ctx } = this;
    ctx.save();
    ctx.shadowColor = MENTHE;
    ctx.shadowBlur = d * 0.3;
    ctx.drawImage(oc, x - W / 2, y - H / 2);
    ctx.restore();
  }
}
