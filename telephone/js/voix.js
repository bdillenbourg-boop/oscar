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
    this.onEtat = () => {};          // (etat, détail) : ecoute | parle | pause | erreur
    this.provisoire = "";            // dernière phrase non finalisée (Android la finalise parfois mal)
    this.derniereActivite = 0;
  }

  // Le nom peut être mal transcrit : « Oskar », « aussi car »… On accepte les variantes courantes
  motif() {
    const mot = sansAccents(reglages.motEveil || "oscar").trim();
    const variantes = [mot.replace(/\s+/g, "\\s*")];
    if (mot === "oscar") variantes.push("oskar", "oscard?", "oscare", "osca\\b", "o\\s?scar", "aussi\\s?car", "au\\s?scar", "hoskar");
    return new RegExp(`(?:^|[^a-z])(?:${variantes.join("|")})(?:[^a-z]|$)`);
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
    // Chien de garde : si Chrome a cessé d'écouter sans prévenir, on relance
    clearInterval(this.garde);
    this.garde = setInterval(() => {
      if (this.actif && !this.parle && !this.suspendu && this.rec && Date.now() - this.derniereActivite > 20000) {
        try { this.rec.abort(); } catch { /* déjà arrêtée */ }
        this.rec = null;
      }
      if (!this.rec) this.lancerEcoute();
    }, 3000);
  }

  lancerEcoute() {
    if (!this.actif || this.parle || this.suspendu || this.rec) return;
    const rec = new Reconnaissance();
    rec.lang = "fr-FR";
    rec.continuous = true;
    rec.interimResults = true;
    rec.maxAlternatives = 1;
    rec.onstart = () => { this.enCours = true; this.derniereActivite = Date.now(); this.onEtat("ecoute"); };
    rec.onresult = (e) => {
      this.derniereActivite = Date.now();
      for (let i = e.resultIndex; i < e.results.length; i++) {
        const texte = e.results[i][0].transcript.trim();
        if (!texte) continue;
        this.onEntendu(texte);
        if (e.results[i].isFinal) { this.provisoire = ""; this.phrase(texte); }
        else this.provisoire = texte;
      }
    };
    // Chrome arrête l'écoute après un silence : on traite ce qui restait en suspens, puis on relance
    rec.onend = () => {
      this.enCours = false;
      if (this.rec === rec) this.rec = null;
      const reste = this.provisoire;
      this.provisoire = "";
      if (reste && !this.parle && !this.suspendu) this.phrase(reste);
      if (!this.parle && !this.suspendu) this.onEtat("pause");
      setTimeout(() => this.lancerEcoute(), this.pauseErreur || 250);
      this.pauseErreur = 0;
    };
    rec.onerror = (e) => {
      if (e.error === "no-speech" || e.error === "aborted") return;
      if (e.error === "not-allowed" || e.error === "service-not-allowed") {
        this.actif = false;
        this.onEtat("erreur", "micro refusé : autorise le micro pour ce site dans Chrome");
      } else if (e.error === "audio-capture") {
        this.pauseErreur = 2000; this.onEtat("erreur", "micro occupé par une autre appli");
      } else if (e.error === "network") {
        this.pauseErreur = 2000; this.onEtat("erreur", "pas de réseau pour la reconnaissance vocale");
      } else if (e.error === "language-not-supported") {
        this.actif = false; this.onEtat("erreur", "français non installé pour la reconnaissance vocale");
      } else {
        this.pauseErreur = 1000; this.onEtat("erreur", e.error);
      }
    };
    this.rec = rec;
    try { rec.start(); } catch (err) { this.rec = null; this.onEtat("erreur", err.message); }
  }

  phrase(texte) {
    const propre = sansAccents(texte);   // même longueur que le texte d'origine (accents retirés un à un)
    const trouve = this.motif().exec(propre);
    if (trouve) {
      const suite = texte.slice(trouve.index + trouve[0].length).replace(/^[\s,.!?:;'’-]+/, "").trim();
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

  // Appui sur les yeux : comme si l'on avait dit « Oscar »
  ecouterMaintenant() {
    if (!this.actif) { this.actif = true; }
    this.attenteJusqua = Date.now() + 8000;
    this.ecoute(true);
    if (!this.rec && !this.parle) this.lancerEcoute();
  }

  // Prolonge l'écoute après une réponse : on peut enchaîner sans redire « Oscar »
  prolongerEcoute(ms = 6000) { this.attenteJusqua = Date.now() + ms; this.ecoute(true); }

  dire(texte) {
    return new Promise((fin) => {
      if (!texte) return fin();
      // On coupe les oreilles pendant qu'OSCAR parle, pour qu'il ne s'entende pas lui-même
      this.parle = true;
      this.onParle(true);
      this.onEtat("parle");
      try { this.rec?.abort(); } catch { /* déjà arrêté */ }
      const terminer = () => {
        if (!this.parle) return;
        this.parle = false;
        this.onParle(false);
        this.onEtat(this.rec ? "ecoute" : "pause");
        setTimeout(() => this.lancerEcoute(), 300);
        fin();
      };
      // Sécurité posée avant tout : certains téléphones n'émettent jamais « onend »,
      // et OSCAR ne doit jamais rester sourd parce que la synthèse a échoué
      setTimeout(terminer, 1500 + texte.length * 90);
      try {
        const u = new SpeechSynthesisUtterance(texte);
        u.lang = "fr-FR";
        u.rate = reglages.debitVoix;
        const voix = speechSynthesis.getVoices().filter((v) => v.lang.startsWith("fr"));
        u.voice = voix.find((v) => v.name === reglages.voix) || voix.find((v) => /google/i.test(v.name)) || voix[0] || null;
        u.onend = terminer;
        u.onerror = terminer;
        speechSynthesis.cancel();
        speechSynthesis.speak(u);
      } catch (e) { console.warn(e); terminer(); }
    });
  }

  static voixFrancaises() {
    return speechSynthesis.getVoices().filter((v) => v.lang.startsWith("fr"));
  }
}
