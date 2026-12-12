// OSCAR · écoute silencieuse de son nom, directement dans le téléphone (Vosk, hors ligne).
// La reconnaissance de Chrome fait biper Android à chaque relance : ici, seul le mot « Oscar »
// est guetté, en continu et sans bruit. Quand il est entendu, la reconnaissance de Chrome prend
// le relais pour comprendre la demande.

const MODELE = "vosk/modele-fr.tar.gz";
const CACHE_MODELE = "oscar-modele-fr-1";   // conservé d'une version de l'appli à l'autre

function chargerScript(src) {
  return new Promise((ok, ko) => {
    const s = document.createElement("script");
    s.src = src; s.onload = ok; s.onerror = () => ko(new Error("Chargement de " + src + " impossible"));
    document.head.append(s);
  });
}

// Le modèle (46 Mo) est téléchargé une seule fois puis gardé dans le téléphone
async function fichierModele(progression) {
  const cache = await caches.open(CACHE_MODELE);
  let rep = await cache.match(MODELE);
  if (!rep) {
    const r = await fetch(MODELE);
    if (!r.ok) throw new Error("Modèle introuvable");
    const total = Number(r.headers.get("content-length")) || 46e6;
    const lecteur = r.body.getReader();
    const morceaux = [];
    let recu = 0;
    for (;;) {
      const { done, value } = await lecteur.read();
      if (done) break;
      morceaux.push(value); recu += value.length;
      progression(Math.min(99, Math.round((recu / total) * 100)));
    }
    const blob = new Blob(morceaux, { type: "application/gzip" });
    await cache.put(MODELE, new Response(blob, { headers: { "content-type": "application/gzip" } }));
    return blob;
  }
  return rep.blob();
}

export class Eveil {
  constructor() {
    this.onNom = () => {};           // « Oscar » entendu
    this.onEtat = () => {};          // (etat, détail) : chargement | guette | erreur
    this.onNiveau = () => {};        // niveau sonore efficace (0 à 1) de chaque bloc, pour sens.js
    this.pret = false;
    this.actif = false;
    this.dernier = 0;
    this.tour = 0;
  }

  get disponible() { return "caches" in window && typeof WebAssembly === "object" && !!navigator.mediaDevices; }

  async charger() {
    if (this.pret) return;
    this.chargement ??= (async () => {
      this.onEtat("chargement", "Préparation de l'écoute silencieuse…");
      if (!window.Vosk) await chargerScript("vosk/vosk.js");
      const blob = await fichierModele((p) => this.onEtat("chargement", `Téléchargement de l'écoute silencieuse : ${p} %`));
      this.onEtat("chargement", "Préparation de l'écoute silencieuse…");
      this.modele = await window.Vosk.createModel(URL.createObjectURL(blob));
      this.pret = true;
    })();
    try { await this.chargement; } catch (e) { this.chargement = null; throw e; }
  }

  async demarrer() {
    if (this.actif) return;
    this.actif = true;
    const tour = ++this.tour;          // un arrêt pendant le chargement annule ce démarrage
    const annule = () => tour !== this.tour || !this.actif;
    try {
      await this.charger();
      if (annule()) return;
      const flux = await navigator.mediaDevices.getUserMedia({
        audio: { channelCount: 1, echoCancellation: true, noiseSuppression: true, autoGainControl: true },
      });
      if (annule()) { flux.getTracks().forEach((p) => p.stop()); return; }
      this.flux = flux;
      this.ctx ??= new AudioContext();
      await this.ctx.resume();
      if (annule()) return this.liberer();
      // Vocabulaire complet : « oscar » doit l’emporter sur tous les autres mots, ce qui évite les
      // fausses alertes (une liste réduite à « oscar » se déclenchait sur n’importe quelle phrase)
      this.rec = new this.modele.KaldiRecognizer(this.ctx.sampleRate);
      const verifier = (t) => { if (/\boscar\b/.test(t || "")) this.declencher(); };
      this.rec.on("partialresult", (m) => verifier(m.result.partial));
      this.rec.on("result", (m) => verifier(m.result.text));
      this.source = this.ctx.createMediaStreamSource(this.flux);
      this.noeud = this.ctx.createScriptProcessor(4096, 1, 1);
      this.noeud.onaudioprocess = (e) => {
        if (!this.actif || !this.rec) return;
        const d = e.inputBuffer.getChannelData(0);
        let s = 0;
        for (let i = 0; i < d.length; i++) s += d[i] * d[i];
        this.onNiveau(Math.sqrt(s / d.length));
        try { this.rec.acceptWaveform(e.inputBuffer); } catch (err) { console.warn(err); }
      };
      this.source.connect(this.noeud);
      this.noeud.connect(this.ctx.destination);   // nécessaire pour que Chrome fasse tourner le nœud (sortie muette)
      this.onEtat("guette");
    } catch (e) {
      if (annule()) return;
      this.actif = false;
      this.liberer();
      this.onEtat("erreur", e.message);
      throw e;
    }
  }

  declencher() {
    const maintenant = Date.now();
    if (!this.actif || maintenant - this.dernier < 2000) return;
    this.dernier = maintenant;
    this.arreter();
    this.onNom();
  }

  // Libère le micro (la reconnaissance de Chrome en a besoin pour elle seule)
  arreter() {
    this.actif = false;
    this.tour++;
    this.liberer();
  }

  liberer() {
    try { this.source?.disconnect(); this.noeud?.disconnect(); } catch { /* déjà débranché */ }
    if (this.noeud) this.noeud.onaudioprocess = null;
    try { this.rec?.remove(); } catch { /* déjà retiré */ }
    this.flux?.getTracks().forEach((p) => p.stop());
    this.flux = this.source = this.noeud = this.rec = null;
  }
}
