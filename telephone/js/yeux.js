// OSCAR · les yeux, dessinés sur l'écran du S23 Ultra.
// Style « lampe à acétylène à grille de protection » : deux lampes de mineur en laiton,
// une flamme vivante derrière une grille, sur fond noir, au-dessus du masque « lunettes ».
// Le regard suit la personne, les paupières clignent, la flamme change selon l'humeur,
// et les yeux réagissent aux bruits et à la lumière de l'atelier (voir sens.js).

import { reglages } from "./reglages.js";

// Palette : laiton, ambre, flamme orangée ou bleue (flamme de chalumeau bien réglée)
const LAITON_SOMBRE = "#412402";
const LAITON = "#BA7517";
const LAITON_CLAIR = "#EF9F27";
const GRILLE = "#878787";
const FLAMME = { ext: [239, 159, 39], int: [250, 199, 117] };       // orangée
const FLAMME_BLEUE = { ext: [133, 183, 235], int: [230, 241, 251] }; // bleue
const BASE_FLAMME = "#378ADD";

// Par humeur :
//   haut / bas : paupières (0 = ouvert, 1 = fermé)   pente : inclinaison de la paupière haute
//   echelle : taille de la lampe   flamme : hauteur de la flamme   bleu : 0 orangée → 1 bleue
//   vif : agitation de la flamme   asym : l'œil droit plus petit (curiosité)
const HUMEURS = {
  neutre:    { haut: 0.0,  bas: 0.0,  pente: 0,     echelle: 1.0,  flamme: 1.0,  bleu: 0,   vif: 1.0 },
  content:   { haut: 0.0,  bas: 0.42, pente: 0,     echelle: 1.0,  flamme: 1.2,  bleu: 0,   vif: 1.2 },
  curieux:   { haut: 0.0,  bas: 0.0,  pente: 0,     echelle: 1.1,  flamme: 1.3,  bleu: 0,   vif: 1.3, asym: true },
  concentre: { haut: 0.3,  bas: 0.12, pente: 0.25,  echelle: 0.95, flamme: 0.8,  bleu: 1,   vif: 0.5 },
  surpris:   { haut: 0.0,  bas: 0.0,  pente: 0,     echelle: 1.2,  flamme: 1.8,  bleu: 0,   vif: 2.2 },
  triste:    { haut: 0.3,  bas: 0.0,  pente: -0.35, echelle: 0.92, flamme: 0.5,  bleu: 0,   vif: 0.6 },
  endormi:   { haut: 0.82, bas: 0.0,  pente: 0,     echelle: 1.0,  flamme: 0.2,  bleu: 0,   vif: 0.3 },
  ecoute:    { haut: 0.0,  bas: 0.08, pente: 0,     echelle: 1.05, flamme: 1.0,  bleu: 0.4, vif: 0.9 },
};
const PARAMS = ["haut", "bas", "pente", "echelle", "flamme", "bleu", "vif"];

const mixer = (a, b, k) => `rgb(${a.map((v, i) => Math.round(v + (b[i] - v) * k)).join(",")})`;
const borne = (v) => Math.max(0, Math.min(1, v));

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
    this.voixLisse = 0;
    this.saccade = { x: 0, y: 0, fin: 0 };
    this.calques = [];
    // Ambiance de l'atelier, de 0 à 1, fournie par sens.js : obscurité et bruit de fond
    this.ambiance = { obscurite: 0, bruit: 0 };
    this.ambianceLisse = { obscurite: 0, bruit: 0 };
    this.eclair = 0;                    // poussée brève de la flamme (sursaut)
    this.plisse = 0;                    // yeux plissés (ébloui), retombe tout seul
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

  // Bruit soudain : la flamme s'emballe, OSCAR écarquille les yeux puis revient à son humeur.
  // Endormi, il sursaute et se rendort.
  sursaut() {
    this.eclair = 1;
    const avant = this.humeur === "surpris" ? this.humeurAvantSursaut || "neutre" : this.humeur;
    this.humeurAvantSursaut = avant;
    this.humeur = "surpris";
    this.cligner();
    clearTimeout(this.minuteurSursaut);
    this.minuteurSursaut = setTimeout(() => {
      if (this.humeur === "surpris") this.humeur = avant;   // sauf si quelqu'un a changé l'humeur entre-temps
      this.humeurAvantSursaut = null;
    }, 1300);
  }

  // Lumière qui s'allume d'un coup : OSCAR cligne et plisse les yeux quelques secondes
  eblouir() {
    this.plisse = 1;
    this.cligner();
    setTimeout(() => this.cligner(), 280);
  }

  boucle(t) {
    requestAnimationFrame((tt) => this.boucle(tt));
    const dt = Math.min(0.05, (t - (this.dernier || t)) / 1000);
    this.dernier = t;

    // Clignement automatique (jamais quand OSCAR dort)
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

    // Lissage du regard, de la voix, de l'ambiance et de la forme
    const k = 1 - Math.exp(-dt * 14);
    const sens = reglages.inverserRegard ? -1 : 1;
    this.regardLisse.x += (sens * this.regard.x + this.saccade.x - this.regardLisse.x) * k;
    this.regardLisse.y += (this.regard.y + this.saccade.y - this.regardLisse.y) * k;
    this.voixLisse += ((this.parle ? this.niveauVoix : 0) - this.voixLisse) * (1 - Math.exp(-dt * 18));
    const ka = 1 - Math.exp(-dt * 1.5);
    for (const p of ["obscurite", "bruit"]) this.ambianceLisse[p] += (borne(this.ambiance[p]) - this.ambianceLisse[p]) * ka;
    this.eclair *= Math.exp(-dt * 2.5);
    this.plisse *= Math.exp(-dt * 0.6);
    const cible = HUMEURS[this.humeur];
    const kf = 1 - Math.exp(-dt * 6);
    for (const p of PARAMS) this.forme[p] += (cible[p] - this.forme[p]) * kf;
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
    const respiration = 1 + Math.sin(t / 900) * 0.012 + this.voixLisse * 0.04 + this.eclair * 0.05;

    for (const [i, cote] of [-1, 1].entries()) {
      const asym = this.forme.asym && cote === 1 ? 0.88 : 1;
      this.oeil(i, W / 2 + cote * ecart + dx, cy + dy, taille * this.forme.echelle * respiration * asym, cote, t);
    }

    if (reglages.afficherMasque) {
      ctx.fillStyle = "rgba(156,122,60,.55)";
      ctx.fillRect(0, hautMasque, W, (H * (reglages.masqueBas - reglages.masqueHaut)) / 100);
    }
  }

  // Chaque lampe est dessinée à part (laiton, lueur, flamme, grille), les paupières la découpent,
  // puis elle est posée avec un halo ambré qui épouse sa forme réelle.
  oeil(i, x, y, d, cote, t) {
    const f = this.forme;
    const amb = this.ambianceLisse;
    const R = d * 0.5;
    // Ébloui : yeux plissés. Endormi, la lumière ne change rien aux paupières.
    const plisse = this.humeur === "endormi" ? 0 : this.plisse;
    const fermeHaut = Math.min(1, f.haut + plisse * 0.35 + this.clignement);
    const fermeBas = Math.min(0.6, f.bas + plisse * 0.25) * (1 - this.clignement);
    // Dans la pénombre, la lampe éclaire davantage ; dans le bruit, la flamme s'agite
    const hauteurFlamme = f.flamme + amb.obscurite * 0.5 + this.eclair * 0.8 + this.voixLisse * 0.35 - plisse * 0.3;
    const vif = f.vif + amb.bruit * 1.2 + this.eclair * 1.5;

    const marge = Math.ceil(d * 0.7);
    const W = Math.ceil(d + 2 * marge), H = Math.ceil(d * 1.4 + 2 * marge);
    const oc = this.calques[i] ||= document.createElement("canvas");
    if (oc.width !== W || oc.height !== H) { oc.width = W; oc.height = H; }
    const c = oc.getContext("2d");
    c.clearRect(0, 0, W, H);
    c.save();
    c.translate(W / 2, H / 2);

    // Corps de la lampe et réflecteur éclairé par la flamme
    const eclat = borne(0.18 + hauteurFlamme * 0.22);
    c.fillStyle = LAITON_SOMBRE;
    c.beginPath(); c.arc(0, 0, R, 0, Math.PI * 2); c.fill();
    c.globalAlpha = eclat;
    c.fillStyle = LAITON;
    c.beginPath(); c.arc(0, 0, R * 0.9, 0, Math.PI * 2); c.fill();
    c.globalAlpha = 1;

    // Flamme, légèrement penchée vers le regard
    const h = R * 0.75 * Math.max(0.12, Math.min(2.2, hauteurFlamme));
    c.save();
    c.beginPath(); c.arc(0, 0, R * 0.95, 0, Math.PI * 2); c.clip();   // la flamme reste dans la lampe
    this.flamme(c, this.regardLisse.x * R * 0.12, R * 0.35, h, t, f.bleu, vif, cote);
    c.restore();

    // Grille de protection : barreaux horizontaux, montant vertical, cerclage en laiton
    c.strokeStyle = GRILLE;
    c.lineWidth = Math.max(1.5, R * 0.04);
    c.beginPath();
    for (let j = -3; j <= 3; j++) {
      const yy = j * R * 0.27, demi = Math.sqrt(Math.max(0, R * R - yy * yy));
      c.moveTo(-demi, yy); c.lineTo(demi, yy);
    }
    c.moveTo(0, -R); c.lineTo(0, R);
    c.stroke();
    c.strokeStyle = LAITON_CLAIR;
    c.lineWidth = Math.max(3, R * 0.085);
    c.beginPath(); c.arc(0, 0, R, 0, Math.PI * 2); c.stroke();

    // Les paupières « effacent » la lampe : seule la partie visible reste
    c.globalCompositeOperation = "destination-out";
    const hb = R * 1.15;                               // demi-hauteur couverte par la paupière
    const yHaut = -hb - 2 + fermeHaut * (2 * hb + 4);
    const pente = f.pente * R * cote;
    c.beginPath();
    c.moveTo(-W, -H); c.lineTo(W, -H); c.lineTo(W, yHaut - pente); c.lineTo(-W, yHaut + pente);
    c.closePath(); c.fill();
    if (fermeBas > 0.01) {
      // Paupière basse arrondie : l'œil « sourit »
      c.beginPath();
      c.ellipse(0, hb + R * 1.25 - fermeBas * R * 1.1, R * 1.25, R * 1.25, 0, 0, Math.PI * 2);
      c.fill();
    }
    c.restore();

    const { ctx } = this;
    ctx.save();
    ctx.shadowColor = f.bleu > 0.5 ? "rgba(133,183,235,.7)" : "rgba(239,159,39,.7)";
    ctx.shadowBlur = d * (0.12 + eclat * 0.25);
    ctx.drawImage(oc, x - W / 2, y - H / 2);
    ctx.restore();
  }

  // Flamme vivante : enveloppe extérieure, cœur clair et petite base bleue
  flamme(c, x, y, h, t, bleu, vif, cote) {
    const w = h * 0.32;
    const fl = (Math.sin(t / 90 + cote) * 0.08 + Math.sin(t / 53 + cote * 2) * 0.05) * vif;

    c.fillStyle = mixer(FLAMME.ext, FLAMME_BLEUE.ext, bleu);
    c.globalAlpha = 0.9;
    c.beginPath();
    c.moveTo(x + fl * w, y - h * (1 + fl));
    c.bezierCurveTo(x + w * 1.3, y - h * 0.4, x + w, y, x, y + h * 0.12);
    c.bezierCurveTo(x - w, y, x - w * 1.3, y - h * 0.4, x + fl * w, y - h * (1 + fl));
    c.fill();

    c.fillStyle = mixer(FLAMME.int, FLAMME_BLEUE.int, bleu);
    c.globalAlpha = 1;
    c.beginPath();
    c.moveTo(x + fl * w * 0.6, y - h * 0.62 * (1 + fl));
    c.bezierCurveTo(x + w * 0.7, y - h * 0.25, x + w * 0.5, y, x, y + h * 0.05);
    c.bezierCurveTo(x - w * 0.5, y, x - w * 0.7, y - h * 0.25, x + fl * w * 0.6, y - h * 0.62 * (1 + fl));
    c.fill();

    c.fillStyle = BASE_FLAMME;
    c.beginPath();
    c.ellipse(x, y + h * 0.02, w * 0.35, Math.max(1, h * 0.08), 0, 0, Math.PI * 2);
    c.fill();
  }
}
