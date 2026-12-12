// OSCAR · oreilles et voix : reconnaissance vocale et synthèse vocale de Chrome, en français.
// OSCAR n'écoute vraiment qu'après son nom (« Oscar, … »), puis quelques secondes de plus.

import { reglages } from "./reglages.js";

const Reconnaissance = window.SpeechRecognition || window.webkitSpeechRecognition;

export const sansAccents = (s) => s.normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase();

export class Voix {
  constructor() {
    this.disponible = !!Reconnaissance;
    this.onDemande = () => {};       // (texte) phrase adressée à OSCAR
    this.onEcoute = () => {};        // (true | false) OSCAR attend la suite après son nom
    this.onParle = () => {};         // (true | false)
    this.onEntendu = () => {};       // (texte provisoire) pour l'affichage de contrôle
    this.parle = false;
    this.attenteJusqua = 0;          // fenêtre d'écoute après le mot d'éveil
    this.actif = false;
    this.suspendu = false;           // micro laissé à Gemini pendant une conversation
  }

  // Pendant une conversation Gemini, le micro lui appartient : on arrête la reconnaissance
  suspendre() {
    this.suspendu = true;
    try { this.rec?.abort(); } catch { /* déjà arrêtée */ }
  }
  reprendre() { this.suspendu = false; this.lancerEcoute(); }

  demarrer() {
    if (!this.disponible) throw new Error("Reconnaissance vocale indisponible dans ce navigateur.");
    this.actif = true;
    this.lancerEcoute();
  }

  lancerEcoute() {
    if (!this.actif || this.parle || this.suspendu || this.rec) return;
    const rec = new Reconnaissance();
    rec.lang = "fr-FR";
    rec.continuous = true;
    rec.interimResults = true;
    rec.maxAlternatives = 1;
    rec.onresult = (e) => {
      for (let i = e.resultIndex; i < e.results.length; i++) {
        const texte = e.results[i][0].transcript.trim();
        this.onEntendu(texte);
        if (e.results[i].isFinal) this.phrase(texte);
      }
    };
    // Chrome arrête l'écoute après un silence : on relance aussitôt
    rec.onend = () => { this.rec = null; setTimeout(() => this.lancerEcoute(), 250); };
    rec.onerror = (e) => { if (e.error === "not-allowed") this.actif = false; };
    this.rec = rec;
    try { rec.start(); } catch { this.rec = null; }
  }

  phrase(texte) {
    const propre = sansAccents(texte);
    const mot = sansAccents(reglages.motEveil);
    const i = propre.indexOf(mot);
    if (i >= 0) {
      const suite = texte.slice(i + mot.length).replace(/^[\s,.!?:;-]+/, "").trim();
      if (suite.length > 2) { this.ecoute(false); this.onDemande(suite); }
      else { this.attenteJusqua = Date.now() + 8000; this.ecoute(true); }
    } else if (Date.now() < this.attenteJusqua && texte.length > 1) {
      this.attenteJusqua = 0;
      this.ecoute(false);
      this.onDemande(texte);
    }
  }

  ecoute(oui) {
    this.onEcoute(oui);
    if (oui) setTimeout(() => { if (Date.now() >= this.attenteJusqua) this.onEcoute(false); }, 8100);
  }

  // Prolonge l'écoute après une réponse : on peut enchaîner sans redire « Oscar »
  prolongerEcoute(ms = 6000) { this.attenteJusqua = Date.now() + ms; this.ecoute(true); }

  dire(texte) {
    return new Promise((fin) => {
      if (!texte) return fin();
      // On coupe les oreilles pendant qu'OSCAR parle, pour qu'il ne s'entende pas lui-même
      this.parle = true;
      this.onParle(true);
      try { this.rec?.abort(); } catch { /* déjà arrêté */ }
      const u = new SpeechSynthesisUtterance(texte);
      u.lang = "fr-FR";
      u.rate = reglages.debitVoix;
      const voix = speechSynthesis.getVoices().filter((v) => v.lang.startsWith("fr"));
      u.voice = voix.find((v) => v.name === reglages.voix) || voix.find((v) => /google/i.test(v.name)) || voix[0] || null;
      const terminer = () => {
        if (!this.parle) return;
        this.parle = false;
        this.onParle(false);
        setTimeout(() => this.lancerEcoute(), 300);
        fin();
      };
      u.onend = terminer;
      u.onerror = terminer;
      speechSynthesis.cancel();
      speechSynthesis.speak(u);
      // Sécurité : certains téléphones n'émettent jamais « onend »
      setTimeout(terminer, 1500 + texte.length * 90);
    });
  }

  static voixFrancaises() {
    return speechSynthesis.getVoices().filter((v) => v.lang.startsWith("fr"));
  }
}
