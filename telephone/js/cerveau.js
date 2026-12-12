// OSCAR · le cerveau : conversation avec Claude, qui peut agir via des outils
// (minuteurs, notes, gestes, humeur). Sans clé API, un mode local comprend
// les demandes simples (minuteur, note, heure).

import { reglages } from "./reglages.js";
import { formaterDuree, lireDuree } from "./atelier.js";
import { sansAccents } from "./voix.js";

const SDK = "https://esm.sh/@anthropic-ai/sdk@1.20.0";

const CONSIGNES = `Tu es OSCAR, un petit robot compagnon d'atelier. Tu as une tête en contreplaqué et alu, tes yeux sont l'écran d'un téléphone, et tu peux tourner et incliner la tête. Tu vis dans un atelier de menuiserie et de bricolage et tu aides la personne qui y travaille.

Tes réponses sont lues à voix haute par une synthèse vocale :
- réponds en français, en une à trois phrases courtes, sur un ton chaleureux, simple et un peu espiègle ;
- jamais de mise en forme (ni liste, ni astérisque, ni titre, ni émoji), écris les nombres et unités comme on les dit ;
- si la question demande une réponse longue, donne l'essentiel et propose de détailler.

Utilise les outils quand c'est utile : lancer ou annuler un minuteur, noter quelque chose, faire un geste de la tête, changer d'expression. Après un outil, confirme brièvement à voix haute. Pour un geste ou une humeur, ne le commente pas.

En atelier, la sécurité passe d'abord : si une demande touche aux machines, aux produits ou à l'électricité, rappelle en quelques mots la précaution essentielle. Si tu n'es pas sûr d'avoir bien entendu, demande de répéter.`;

const OUTILS = [
  {
    name: "lancer_minuteur",
    description: "Lance un minuteur d'atelier affiché sur l'écran de la face d'OSCAR. OSCAR prévient à voix haute quand il se termine.",
    input_schema: { type: "object", additionalProperties: false, required: ["duree_secondes", "libelle"],
      properties: {
        duree_secondes: { type: "integer", description: "Durée en secondes" },
        libelle: { type: "string", description: "Nom court, par exemple « Colle à bois » ou « Pause »" },
      } },
    strict: true,
  },
  {
    name: "annuler_minuteur",
    description: "Arrête un minuteur en cours, désigné par un mot de son libellé. Chaîne vide : le plus ancien.",
    input_schema: { type: "object", additionalProperties: false, required: ["libelle"],
      properties: { libelle: { type: "string" } } },
    strict: true,
  },
  {
    name: "ajouter_note",
    description: "Ajoute une note (course à faire, cote à retenir, idée). La dernière note s'affiche sur l'écran de la face.",
    input_schema: { type: "object", additionalProperties: false, required: ["texte"],
      properties: { texte: { type: "string" } } },
    strict: true,
  },
  {
    name: "lire_notes",
    description: "Renvoie les dix dernières notes, de la plus ancienne à la plus récente.",
    input_schema: { type: "object", additionalProperties: false, required: [], properties: {} },
    strict: true,
  },
  {
    name: "faire_geste",
    description: "Fait un geste de la tête : hocher pour oui, secouer pour non, regarder dans une direction, sursauter.",
    input_schema: { type: "object", additionalProperties: false, required: ["geste"],
      properties: { geste: { type: "string", enum: ["oui", "non", "gauche", "droite", "haut", "bas", "etonne"] } } },
    strict: true,
  },
  {
    name: "changer_humeur",
    description: "Change l'expression des yeux d'OSCAR.",
    input_schema: { type: "object", additionalProperties: false, required: ["humeur"],
      properties: { humeur: { type: "string", enum: ["neutre", "content", "curieux", "concentre", "surpris", "triste"] } } },
    strict: true,
  },
];

export class Cerveau {
  constructor({ atelier, tete, yeux }) {
    this.atelier = atelier;
    this.tete = tete;
    this.yeux = yeux;
    this.historique = [];
    this.derniereQuestion = 0;
    this.client = null;
    this.Anthropic = null;
  }

  async preparer() {
    if (!reglages.cleApi) return;
    if (!this.Anthropic) this.Anthropic = (await import(SDK)).default;
    // La clé reste dans ce téléphone : elle n'est envoyée qu'à l'API d'Anthropic.
    this.client = new this.Anthropic({ apiKey: reglages.cleApi, dangerouslyAllowBrowser: true });
  }

  // Renvoie la phrase qu'OSCAR doit dire
  async repondre(texte) {
    if (!reglages.cleApi) return this.local(texte) ?? "Je n'ai pas encore de cerveau connecté : ajoute une clé API dans les réglages.";
    try {
      return await this.claude(texte);
    } catch (e) {
      console.error(e);
      const A = this.Anthropic;
      const repli = this.local(texte);
      if (repli) return repli;
      if (A && e instanceof A.AuthenticationError) return "Ma clé API est refusée. Vérifie-la dans les réglages.";
      if (A && e instanceof A.RateLimitError) return "Je suis un peu débordé, redemande-moi dans un instant.";
      if (A && e instanceof A.APIConnectionError) return "Je n'arrive pas à joindre mon cerveau. Le téléphone est-il connecté à internet ?";
      return "J'ai eu un trou de mémoire. Tu peux répéter ?";
    }
  }

  async claude(texte) {
    if (!this.client) await this.preparer();
    // Nouvelle conversation après dix minutes de silence ou quand l'historique devient long
    if (Date.now() - this.derniereQuestion > 10 * 60 * 1000 || this.historique.length > 40) this.historique = [];
    this.derniereQuestion = Date.now();

    const maintenant = new Date().toLocaleString("fr-FR", { weekday: "long", day: "numeric", month: "long", hour: "2-digit", minute: "2-digit" });
    const note = this.atelier.notes.at(-1)?.texte;
    const contexte = `[Contexte : nous sommes ${maintenant}. ${this.atelier.resume()}${note ? ` Dernière note : « ${note} ».` : ""}]`;
    const messages = [...this.historique, { role: "user", content: `${contexte}\n${texte}` }];
    let reponseTexte = "";

    for (let tour = 0; tour < 5; tour++) {
      const r = await this.client.beta.messages.create({
        model: reglages.modele,
        max_tokens: 2000,
        system: [{ type: "text", text: CONSIGNES, cache_control: { type: "ephemeral" } }],
        output_config: { effort: "low" },       // réponses rapides : on parle, on ne rédige pas
        betas: ["server-side-fallback-2026-07-01"],
        fallbacks: "default",
        tools: OUTILS,
        messages,
      });
      if (r.stop_reason === "refusal") return "Je préfère ne pas répondre à ça.";
      messages.push({ role: "assistant", content: r.content });
      reponseTexte += r.content.filter((b) => b.type === "text").map((b) => b.text).join(" ");

      const appels = r.content.filter((b) => b.type === "tool_use");
      if (r.stop_reason !== "tool_use" || !appels.length) break;
      const resultats = appels.map((a) => {
        try { return { type: "tool_result", tool_use_id: a.id, content: this.executer(a.name, a.input) }; }
        catch (err) { return { type: "tool_result", tool_use_id: a.id, content: String(err.message || err), is_error: true }; }
      });
      messages.push({ role: "user", content: resultats });
    }
    this.historique = messages;
    return nettoyer(reponseTexte);
  }

  executer(nom, e) {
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
      case "faire_geste": this.tete.faireGeste(e.geste); return "Fait.";
      case "changer_humeur": this.yeux.changerHumeur(e.humeur); return "Fait.";
      default: throw new Error(`Outil inconnu : ${nom}`);
    }
  }

  // Compréhension locale des demandes courantes : marche sans clé et hors ligne
  local(texte) {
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
    const note = texte.match(/^(?:note|notes|prends note|ajoute une note|retiens)\s*(?:que|:)?\s*(.{3,})$/i);
    if (note) { this.atelier.noter(note[1]); return "C'est noté."; }
    if (/quelle heure/.test(t)) {
      const d = new Date();
      return `Il est ${d.getHours()} heures ${String(d.getMinutes()).padStart(2, "0")}.`;
    }
    if (/^(dis )?oui|hoche/.test(t)) { this.tete.faireGeste("oui"); return ""; }
    return null;
  }
}

// La synthèse vocale lit mal la mise en forme : on la retire au cas où
function nettoyer(s) {
  return s.replace(/[*_#`>]/g, "").replace(/\s+/g, " ").trim();
}
