// OSCAR · réactions aux bruits et à la lumière de l'atelier.
// Reçoit le niveau sonore du micro (eveil.js) et la luminosité de la caméra (suivi.js),
// compare chaque mesure à l'ambiance habituelle et fait réagir les yeux :
//   bruit soudain (chute d'une planche, coup de marteau) → sursaut ;
//   bruit continu (scie, aspirateur, compresseur)        → flamme agitée ;
//   lumière qui s'allume d'un coup                         → OSCAR cligne et plisse les yeux ;
//   pénombre                                                → la lampe éclaire davantage.
// Tout reste dans le téléphone : seuls des niveaux moyens sont calculés.

import { reglages } from "./reglages.js";

// Réglages fins, à ajuster sur place si OSCAR est trop ou pas assez sensible
const SON = {
  ecartSursaut: 18,      // dB au-dessus du bruit de fond pour déclencher un sursaut
  planchersursaut: -38,  // dB minimum : un petit bruit dans un atelier silencieux ne compte pas
  pauseSursaut: 4000,    // ms entre deux sursauts
  bruitMin: -45,         // dB à partir duquel le bruit agite la flamme
  bruitMax: -18,         // dB où l'agitation est maximale
};
const LUMIERE = {
  ecartEblouissement: 0.18,  // hausse soudaine de luminosité (0 à 1) qui éblouit OSCAR
  ecartExtinction: 0.18,     // baisse soudaine qui le surprend
  seuilPenombre: 0.22,       // en dessous, la lampe commence à éclairer davantage
  pauseReaction: 5000,       // ms entre deux réactions à la lumière
};

export class Sens {
  constructor(yeux) {
    this.yeux = yeux;
    this.fond = null;          // bruit de fond (dB), moyenne lente
    this.moyen = -60;          // niveau sur une seconde environ (dB)
    this.dernierSon = 0;
    this.dernierSursaut = 0;
    this.lumiereLente = null;  // luminosité habituelle, moyenne lente
    this.derniereLumiere = 0;
    this.derniereReaction = 0;
  }

  // rms : niveau efficace d'un bloc de micro (0 à 1), environ 10 fois par seconde
  son(rms) {
    const maintenant = performance.now();
    const dt = this.dernierSon ? Math.min(1, (maintenant - this.dernierSon) / 1000) : 0.1;
    this.dernierSon = maintenant;
    const db = 20 * Math.log10(rms + 1e-6);

    if (!reglages.reagirSons) { this.yeux.ambiance.bruit = 0; return; }
    // Sa propre voix ne doit pas le faire sursauter
    if (this.yeux.parle) return;

    if (this.fond === null) this.fond = db;
    const ecart = db - this.fond;
    if (ecart > SON.ecartSursaut && db > SON.planchersursaut && maintenant - this.dernierSursaut > SON.pauseSursaut) {
      this.dernierSursaut = maintenant;
      this.yeux.sursaut();
    }
    // Moyennes : le fond suit lentement (≈ 10 s) et monte moins vite qu'il ne descend,
    // pour qu'un bruit bref ne soit pas absorbé dans le fond
    const kf = 1 - Math.exp(-dt / (ecart > 0 ? 10 : 3));
    this.fond += (db - this.fond) * kf;
    this.moyen += (db - this.moyen) * (1 - Math.exp(-dt / 1.2));
    this.yeux.ambiance.bruit = (this.moyen - SON.bruitMin) / (SON.bruitMax - SON.bruitMin);
  }

  // l : luminosité moyenne de l'image de la caméra (0 noir → 1 blanc), environ 2 fois par seconde
  lumiere(l) {
    const maintenant = performance.now();
    const dt = this.derniereLumiere ? Math.min(2, (maintenant - this.derniereLumiere) / 1000) : 0.5;
    this.derniereLumiere = maintenant;

    if (!reglages.reagirLumiere) { this.yeux.ambiance.obscurite = 0; return; }
    if (this.lumiereLente === null) this.lumiereLente = l;
    const ecart = l - this.lumiereLente;
    const libre = maintenant - this.derniereReaction > LUMIERE.pauseReaction;
    if (libre && ecart > LUMIERE.ecartEblouissement) {
      this.derniereReaction = maintenant;
      this.yeux.eblouir();
    } else if (libre && -ecart > LUMIERE.ecartExtinction) {
      this.derniereReaction = maintenant;
      this.yeux.sursaut();
    }
    // La caméra corrige elle-même son exposition en quelques secondes : seule une moyenne
    // lente sert de référence, et la pénombre se juge sur la valeur réelle
    this.lumiereLente += (l - this.lumiereLente) * (1 - Math.exp(-dt / 8));
    this.yeux.ambiance.obscurite = (LUMIERE.seuilPenombre - l) / LUMIERE.seuilPenombre;
  }
}
