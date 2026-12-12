// OSCAR · les actions que l'intelligence (Gemini) peut déclencher, et la
// compréhension locale des demandes simples quand Gemini n'est pas disponible.

import { reglages } from "./reglages.js";
import { formaterDuree, lireDuree } from "./atelier.js";
import { sansAccents } from "./voix.js";

// Déclarations au format Gemini (schéma JSON standard)
export const DECLARATIONS = [
  {
    name: "lancer_minuteur",
    description: "Lance un minuteur d'atelier, affiché sur l'écran de la face d'OSCAR. OSCAR prévient quand il se termine.",
    parametersJsonSchema: { type: "object", required: ["duree_secondes", "libelle"], properties: {
      duree_secondes: { type: "integer", description: "Durée en secondes" },
      libelle: { type: "string", description: "Nom court, par exemple « Colle à bois » ou « Pause »" } } },
  },
  {
    name: "annuler_minuteur",
    description: "Arrête un minuteur en cours, désigné par un mot de son libellé. Chaîne vide : le plus ancien.",
    parametersJsonSchema: { type: "object", required: ["libelle"], properties: { libelle: { type: "string" } } },
  },
  {
    name: "ajouter_note",
    description: "Ajoute une note (course à faire, cote à retenir, idée). La dernière note s'affiche sur l'écran de la face.",
    parametersJsonSchema: { type: "object", required: ["texte"], properties: { texte: { type: "string" } } },
  },
  {
    name: "lire_notes",
    description: "Renvoie les dix dernières notes, de la plus ancienne à la plus récente.",
    parametersJsonSchema: { type: "object", properties: {} },
  },
  {
    name: "commander_prise",
    description: "Allume, éteint ou bascule une prise ou un relais Shelly de l'atelier (aspirateur, éclairage, compresseur…). Renvoie l'état réel après l'ordre.",
    parametersJsonSchema: { type: "object", required: ["prise", "action"], properties: {
      prise: { type: "string", description: "Nom de la prise, tel que dans la liste des prises connues" },
      action: { type: "string", enum: ["allumer", "eteindre", "basculer"] } } },
  },
  {
    name: "etat_prise",
    description: "Indique si une prise Shelly est allumée ou éteinte.",
    parametersJsonSchema: { type: "object", required: ["prise"], properties: { prise: { type: "string" } } },
  },
  {
    name: "faire_geste",
    description: "Fait un geste de la tête : hocher pour oui, secouer pour non, regarder dans une direction, sursauter.",
    parametersJsonSchema: { type: "object", required: ["geste"], properties: {
      geste: { type: "string", enum: ["oui", "non", "gauche", "droite", "haut", "bas", "etonne"] } } },
  },
  {
    name: "changer_humeur",
    description: "Change l'expression des yeux d'OSCAR.",
    parametersJsonSchema: { type: "object", required: ["humeur"], properties: {
      humeur: { type: "string", enum: ["neutre", "content", "curieux", "concentre", "surpris", "triste"] } } },
  },
];

// Prises déclarées dans les réglages, une par ligne : « Nom ; adresse IP ; génération (1 ou 2) ; canal »
export function prisesConnues() {
  return reglages.prises.split("\n").map((l) => l.split(";").map((x) => x.trim())).filter((p) => p[0] && p[1])
    .map(([nom, ip, gen = "2", canal = "0"]) => ({ nom, ip, gen: gen === "1" ? 1 : 2, canal: parseInt(canal, 10) || 0 }));
}

export const AIDE = "Je sais lancer un minuteur, dire combien de temps il reste, prendre et relire des notes, allumer ou éteindre les prises, donner l'heure et la date, et faire oui ou non de la tête. Pour discuter librement, dis : ouvre Gemini.";

// Mots utiles d'un nom : « la lumière de l'établi » → lumiere, etabli
const motsUtiles = (x) => sansAccents(x).replace(/’/g, "'").replace(/\b[ldjmts]'/g, " ")
  .split(/[^a-z0-9]+/).filter((m) => m.length > 2 && !["les", "des", "une", "aux", "pour", "sur", "dans"].includes(m));

function trouverPrise(nom) {
  const demande = motsUtiles(nom || "");
  if (!demande.length) return null;
  let meilleure = null, score = 0;
  for (const p of prisesConnues()) {
    const mots = motsUtiles(p.nom);
    const communs = mots.filter((m) => demande.some((d) => d === m || (m.length > 4 && d.startsWith(m.slice(0, -1))))).length;
    // Tous les mots de la prise doivent être cités, ou bien la demande tient entièrement dans le nom
    const s = communs === mots.length ? communs + 1 : (communs === demande.length ? communs : 0);
    if (s > score) { score = s; meilleure = p; }
  }
  return meilleure;
}

export class Outils {
  constructor({ atelier, tete, yeux, liaison }) {
    Object.assign(this, { atelier, tete, yeux, liaison });
  }

  async executer(nom, e) {
    switch (nom) {
      case "lancer_minuteur": {
        if (!(e.duree_secondes > 0)) throw new Error("Durée invalide.");
        const m = this.atelier.lancer(e.duree_secondes, e.libelle || "Minuteur");
        return `Minuteur « ${m.libelle} » lancé pour ${formaterDuree(m.total)}.`;
      }
      case "annuler_minuteur": {
        const m = this.atelier.annuler(e.libelle);
        return m ? `Minuteur « ${m.libelle} » arrêté.` : "Aucun minuteur ne correspond.";
      }
      case "ajouter_note": this.atelier.noter(e.texte); return "Note enregistrée.";
      case "lire_notes": {
        const n = this.atelier.notes.slice(-10).map((x) => x.texte);
        return n.length ? n.join(" | ") : "Aucune note.";
      }
      case "commander_prise":
      case "etat_prise": {
        const p = trouverPrise(e.prise);
        if (!p) return `Prise inconnue. Prises connues : ${prisesConnues().map((x) => x.nom).join(", ") || "aucune"}.`;
        const action = nom === "etat_prise" ? "etat" : { allumer: "on", eteindre: "off", basculer: "toggle" }[e.action];
        const r = await this.liaison.shelly(p, action);
        return r === "on" ? `${p.nom} est allumé.` : r === "off" ? `${p.nom} est éteint.` : `${p.nom} ne répond pas (${r}).`;
      }
      case "faire_geste": this.tete.faireGeste(e.geste); return "Fait.";
      case "changer_humeur": this.yeux.changerHumeur(e.humeur); return "Fait.";
      default: throw new Error(`Outil inconnu : ${nom}`);
    }
  }

  // Compréhension locale, gratuite et sans réseau : renvoie la phrase à dire, ou null
  async local(texte) {
    const t = sansAccents(texte).replace(/’/g, "'").replace(/[?!.,]/g, " ").replace(/\s+/g, " ").trim();
    const a = this.atelier;

    // Minuteurs
    if (/(annule|arrete|stop|supprime).*(minuteur|chrono|compte a rebours)/.test(t)) {
      const m = a.annuler("");
      return m ? (m.libelle === "Minuteur" ? "J'arrête le minuteur." : `J'arrête le minuteur ${m.libelle}.`) : "Il n'y a aucun minuteur en cours.";
    }
    if (/(combien de temps|il reste|reste.t.il|ou en est|ou en sont|quels? minuteurs?)/.test(t) && !lireDuree(t)) {
      if (!a.minuteurs.length) return "Aucun minuteur en cours.";
      return a.minuteurs.map((m) => `${m.libelle} : encore ${formaterDuree(a.restant(m))}`).join(". ") + ".";
    }
    if (/(minuteur|timer|chrono|compte a rebours|alarme|sonnerie|minuterie)/.test(t) || (/\bdans\b/.test(t) && /(previens|rappelle|dis.moi|avertis|reveille|sonne)/.test(t))) {
      const s = lireDuree(t);
      if (!s) return "Pour combien de temps ?";
      const libre = (texte.match(/pour (?:la |le |les |l')?([^\d]{3,30})$/i) || texte.match(/(?:minutes?|heures?|secondes?|min|h) (?:de |d'|pour )([^\d]{3,40})$/i))?.[1]?.trim().replace(/[?!.]+$/, "");
      const m = a.lancer(s, libre ? libre[0].toUpperCase() + libre.slice(1) : "Minuteur");
      return `C'est parti pour ${formaterDuree(m.total)}.`;
    }

    // Prises
    const prises = prisesConnues();
    const tout = /\b(tout|toutes les prises|tous les appareils)\b/.test(t);
    const ordre = t.match(/\b(allumer?|rallumer?|eteins|eteint|eteindre|couper?|demarrer?|lancer?|arreter?|mets en marche|mettre en marche)\b\s+(?:moi\s+)?(?:l'|la |le |les )?(.+)$/);
    if (ordre && (tout || trouverPrise(ordre[2]))) {
      const on = /allum|demarr|lanc|marche/.test(ordre[1]);
      const cibles = tout ? prises : [trouverPrise(ordre[2])];
      const r = await Promise.all(cibles.map((p) => this.liaison.shelly(p, on ? "on" : "off")));
      if (tout) return r.every((x) => x === (on ? "on" : "off")) ? (on ? "Tout est allumé." : "Tout est éteint.") : "Certaines prises ne répondent pas.";
      return r[0] === "on" || r[0] === "off" ? `${cibles[0].nom} ${r[0] === "on" ? "allumé" : "éteint"}.` : `${cibles[0].nom} ne répond pas.`;
    }
    const etat = t.match(/(?:est.ce que |est.ce qu')?(?:l'|la |le |les )?(.+?) (?:est|sont)(?:.il|.elle)? (?:allume|eteint|en marche|branche)/);
    if (etat && trouverPrise(etat[1])) {
      const p = trouverPrise(etat[1]);
      const r = await this.liaison.shelly(p, "etat");
      return r === "on" ? `Oui, ${p.nom} est allumé.` : r === "off" ? `Non, ${p.nom} est éteint.` : `${p.nom} ne répond pas.`;
    }
    if (/(quelles? prises|liste des prises|qu'est.ce que tu (peux )?commandes?)/.test(t))
      return prises.length ? `Je commande : ${prises.map((p) => p.nom).join(", ")}.` : "Aucune prise n'est déclarée dans mes réglages.";

    // Notes
    if (/(lis|relis|quelles sont|qu'est.ce que j'ai note|dernieres? notes?|mes notes)/.test(t) && /note/.test(t)) {
      const n = a.notes.slice(-3).map((x) => x.texte);
      return n.length ? `Tes dernières notes : ${n.join(". ")}.` : "Tu n'as aucune note.";
    }
    if (/(efface|supprime|oublie) (la |ta |ma )?(derniere )?note/.test(t)) {
      if (!a.notes.length) return "Il n'y a aucune note.";
      a.effacerNote(a.notes.length - 1); return "J'ai effacé la dernière note.";
    }
    const note = texte.match(/^(?:note|notes|prends note|ajoute une note|ajoute à la liste|ajoute sur la liste|ajoute|retiens|n'oublie pas|pense à|il faudra|rappelle-toi)\s*(?:que|qu'|:|de|d')?\s*(.{3,})$/i);
    if (note) { a.noter(note[1]); return "C'est noté."; }

    // Heure et date
    const d = new Date();
    if (/quelle heure|l'heure/.test(t)) return `Il est ${d.getHours()} heures ${String(d.getMinutes()).padStart(2, "0")}.`;
    if (/quel jour|on est le combien|quelle date|la date|quel mois/.test(t))
      return `Nous sommes ${d.toLocaleDateString("fr-FR", { weekday: "long", day: "numeric", month: "long" })}.`;

    // Gestes et expressions
    const geste = [[/(fais|dis) oui|hoche/, "oui", "Oui !"], [/(fais|dis) non|secoue/, "non", "Non !"],
      [/regarde (a |vers la )?gauche/, "gauche", ""], [/regarde (a |vers la )?droite/, "droite", ""],
      [/regarde (en )?haut|leve la tete/, "haut", ""], [/regarde (en )?bas|baisse la tete/, "bas", ""]]
      .find(([re]) => re.test(t));
    if (geste) { this.tete.faireGeste(geste[1]); return geste[2] || "Voilà."; }

    // Conversation libre : on passe la main à l'application Gemini du téléphone (gratuite)
    if (/(gemini|gemeni|geminy|jemini|gimini|jimini|gemma|j'ai mini|j ai mini|germini|gemi ni|gemmi)/.test(t) ||
        /\b(ouvre|ouvrir|lance|lancer|demarre|appelle|passe.moi)\b.*\b(j|g)e?m+[iy]/.test(t)) {
      this.ouvrirGemini?.();
      return "Touche le bouton pour ouvrir Gemini, ou dis : Hey Google.";
    }

    // Politesse et présentation
    if (/^(bonjour|salut|coucou|hello|bonsoir|hey)\b/.test(t)) { this.yeux.changerHumeur("content"); return d.getHours() >= 18 ? "Bonsoir ! Je suis là." : "Bonjour ! Je suis là."; }
    if (/\bmerci\b/.test(t)) { this.yeux.changerHumeur("content"); return "Avec plaisir."; }
    if (/(tu m'entends|t'es la|tu es la|es.tu la|tu me recois)/.test(t)) { this.yeux.changerHumeur("content"); return "Oui, je suis là."; }
    if (/^(stop|arrete|tais.toi|chut|silence)$/.test(t)) return "D'accord.";
    if (/(ca va|comment vas.tu|comment tu vas|tu vas bien)/.test(t)) { this.yeux.changerHumeur("content"); return "Très bien, merci. Les servos sont au chaud et l'atelier est calme."; }
    if (/(qui es.tu|tu es qui|comment tu t'appelles|presente.toi)/.test(t))
      return "Je suis OSCAR, ton compagnon d'atelier. Je surveille les minuteurs, je retiens tes notes et je commande les prises.";
    if (/(bravo|bien joue|t'es (trop )?fort|gentil)/.test(t)) { this.yeux.changerHumeur("content"); this.tete.faireGeste("oui"); return "Merci !"; }
    if (/(au revoir|a plus|bonne nuit|a demain)/.test(t)) { this.yeux.changerHumeur("content"); return "À plus tard."; }
    if (/(qu'est.ce que tu sais faire|que sais.tu faire|aide.moi|\baide\b|tu sers a quoi)/.test(t)) return AIDE;
    return null;
  }
}
