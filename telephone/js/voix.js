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
    this.onIgnore = () => {};        // (texte) phrase entendue mais pas adressée à OSCAR
    this.presence = () => true;
    this.eveil = null;               // écoute silencieuse du nom (eveil.js), si disponible
    this.eveilEchec = false;      // quelqu'un est-il devant OSCAR ? (sinon on n'écoute pas : moins de bips)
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
    this.eveil?.arreter();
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
      if (!this.rec && !this.eveil?.actif) this.lancerEcoute();
    }, 3000);
  }

  // Faut-il écouter ? Chaque démarrage fait biper Android : on n'écoute que si c'est utile
  utile() {
    if (Date.now() < this.attenteJusqua) return true;                 // on attend une réponse
    if (reglages.modeEcoute === "toucher") return false;              // seulement après un appui sur les yeux
    if (this.silencieux()) return false;                              // le nom est guetté par Vosk
    return this.presence();                                           // quelqu'un est devant OSCAR
  }

  silencieux() { return reglages.modeEcoute === "silencieux" && !!this.eveil && !this.eveilEchec; }

  // Guette « Oscar » sans bruit ; en cas d'échec, on revient à l'écoute de Chrome
  guetter() {
    if (!this.actif || this.parle || this.suspendu || this.rec || this.eveil.actif) return;
    this.eveil.demarrer().catch((e) => {
      console.warn(e);
      this.eveilEchec = true;
      this.lancerEcoute();
    });
  }

  lancerEcoute() {
    if (!this.actif || this.parle || this.suspendu || this.rec) return;
    if (!this.utile()) { if (this.silencieux()) this.guetter(); else this.onEtat("veille"); return; }
    this.eveil?.arreter();           // le micro doit être libre pour Chrome
    const rec = new Reconnaissance();
    rec.lang = "fr-FR";
    rec.continuous = true;
    rec.interimResults = true;
    rec.maxAlternatives = 1;
    rec.onstart = () => { this.enCours = true; this.derniereActivite = Date.now(); this.onEtat("ecoute"); };
    // Android découpe souvent la parole en plusieurs morceaux (« Oscar » | « quelle heure est-il ») :
    // on lit toujours l'ensemble des morceaux pas encore traités, comme une seule phrase
    rec.premier = 0;                 // premier morceau pas encore traité
    rec.onresult = (e) => {
      this.derniereActivite = Date.now();
      // Un « Oscar » resté seul plus de 8 s n'est plus rattaché à ce qui suit
      if (rec.eveil && Date.now() - rec.eveil.a > 8000) { rec.premier = rec.eveil.fin; rec.eveil = null; }
      const morceaux = Array.from(e.results).slice(rec.premier);
      const texte = morceaux.map((r) => r[0].transcript.trim()).filter(Boolean).join(" ").trim();
      if (!texte) return;
      this.onEntendu(texte);
      const debut = this.provisoire?.rec === rec ? this.provisoire.debut : Date.now();
      const fin = e.results.length;
      this.provisoire = { rec, texte, fin, debut };
      // On agit quand la phrase ne bouge plus ; plus vite si Android l'a validée et qu'elle semble complète
      const valide = e.results[fin - 1].isFinal;
      const attente = this.patience(texte);
      const delai = valide && attente <= (reglages.patience || 2) * 1000 ? 800 : attente;
      clearTimeout(this.minuterieStable);
      this.minuterieStable = setTimeout(() => {
        const p = this.provisoire;
        if (p && p.rec === rec && p.texte === texte) this.traiter(rec, texte, fin, debut);
      }, delai);
    };
    // Chrome arrête l'écoute après un silence : on traite ce qui restait en suspens, puis on relance
    rec.onend = () => {
      this.enCours = false;
      if (this.rec === rec) this.rec = null;
      const p = this.provisoire;
      if (p && p.rec === rec && !this.parle && !this.suspendu) this.traiter(rec, p.texte, p.fin, p.debut);
      if (this.provisoire?.rec === rec) this.provisoire = null;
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

  // Temps de silence avant d'agir : plus long si la phrase est visiblement inachevée
  patience(texte) {
    const base = (reglages.patience || 2) * 1000;
    const t = sansAccents(texte).replace(/[’']/g, "' ").trim();
    const mots = t.split(/\s+/);
    const inacheve = /\b(de|du|des|la|le|les|l'|un|une|pour|a|au|aux|et|ou|dans|sur|en|avec|mon|ma|mes|ton|ta|tes|son|sa|ses|que|qu'|combien|quel|quelle|minuteur|note|allume|eteins|mets|lance)$/.test(t);
    if (inacheve || (this.motif().test(t) && mots.length <= 2)) return base + 2000;
    return base;
  }

  traiter(rec, texte, fin, debut) {
    clearTimeout(this.minuterieStable);
    this.provisoire = null;
    // « Oscar » seul : on garde les morceaux ouverts, la suite de la phrase s'y ajoutera
    if (this.phrase(texte, debut) === "eveil") rec.eveil = { a: Date.now(), fin };
    else { rec.premier = fin; rec.eveil = null; }
  }

  phrase(texte, debut = Date.now()) {
    const propre = sansAccents(texte);   // même longueur que le texte d'origine (accents retirés un à un)
    const trouve = this.motif().exec(propre);
    if (trouve) {
      const suite = texte.slice(trouve.index + trouve[0].length).replace(/^[\s,.!?:;'’-]+/, "").trim();
      if (suite.length > 2) { this.ecoute(false); this.onDemande(suite); return "demande"; }
      this.attenteJusqua = Date.now() + 8000; this.ecoute(true); return "eveil";
    } else if (debut < this.attenteJusqua + 1500 && texte.length > 1) {
      this.attenteJusqua = 0;
      this.ecoute(false);
      this.onDemande(texte);
      return "demande";
    }
    this.onIgnore(texte);
    return "ignore";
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
      this.eveil?.arreter();          // il ne doit pas se réveiller en s'entendant dire son nom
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
