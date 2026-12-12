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

function trouverPrise(nom) {
  const n = sansAccents(nom || "");
  const prises = prisesConnues();
  return prises.find((p) => sansAccents(p.nom) === n) || prises.find((p) => sansAccents(p.nom).includes(n) || n.includes(sansAccents(p.nom))) || null;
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

  // Compréhension locale (sans clé ou sans réseau) : renvoie la phrase à dire, ou null
  async local(texte) {
    const t = sansAccents(texte);
    if (/(annule|arrete|stop).*(minuteur|chrono|compte a rebours)/.test(t)) {
      const m = this.atelier.annuler("");
      return m ? `J'arrête le minuteur ${m.libelle}.` : "Il n'y a aucun minuteur en cours.";
    }
    if (/(minuteur|chrono|compte a rebours|previens.moi dans|rappelle.moi dans)/.test(t)) {
      const s = lireDuree(t);
      if (!s) return "Pour combien de temps ?";
      const libre = texte.match(/pour (?:la |le |les |l')?([^\d]{3,30})$/i)?.[1]?.trim();
      const m = this.atelier.lancer(s, libre ? libre[0].toUpperCase() + libre.slice(1) : "Minuteur");
      return `C'est parti pour ${formaterDuree(m.total)}.`;
    }
    const allume = t.match(/\b(allume|eteins|eteint|coupe|demarre|arrete)\b\s+(?:l'|la |le |les )?(.+)$/);
    if (allume) {
      const p = trouverPrise(allume[2]);
      if (p) {
        const on = /allume|demarre/.test(allume[1]);
        const r = await this.liaison.shelly(p, on ? "on" : "off");
        return r === "on" || r === "off" ? `${p.nom} ${r === "on" ? "allumé" : "éteint"}.` : `${p.nom} ne répond pas.`;
      }
    }
    const note = texte.match(/^(?:note|notes|prends note|ajoute une note|retiens)\s*(?:que|:)?\s*(.{3,})$/i);
    if (note) { this.atelier.noter(note[1]); return "C'est noté."; }
    if (/quelle heure/.test(t)) {
      const d = new Date();
      return `Il est ${d.getHours()} heures ${String(d.getMinutes()).padStart(2, "0")}.`;
    }
    return null;
  }
}
