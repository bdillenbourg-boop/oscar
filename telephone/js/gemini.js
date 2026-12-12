// OSCAR · conversation vocale avec Gemini Live.
// Le micro est envoyé à Gemini (PCM 16 bits, 16 kHz) seulement pendant une conversation,
// ouverte par le mot d'éveil ; la voix de Gemini revient en PCM 24 kHz et passe dans le haut-parleur.

import { reglages } from "./reglages.js";
import { DECLARATIONS, prisesConnues } from "./outils.js";

const SDK = "https://esm.sh/@google/genai@3.9.0";

const CONSIGNES = `Tu es OSCAR, un petit robot compagnon d'atelier. Tu as une tête en contreplaqué et alu, tes yeux sont l'écran d'un téléphone, et tu peux tourner et incliner la tête. Tu vis dans un atelier de menuiserie et de bricolage et tu aides la personne qui y travaille.

Parle toujours en français, en une à trois phrases courtes, sur un ton chaleureux, simple et un peu espiègle. Si une réponse demande du détail, donne l'essentiel et propose d'approfondir.

Tu entends tout l'atelier : ne réponds qu'à ce qui t'est adressé. Ignore les bruits de machines, la radio et les conversations entre d'autres personnes.

Utilise les outils quand c'est utile : minuteurs, notes, prises Shelly de l'atelier, gestes de la tête, expressions des yeux. Après une action, confirme en quelques mots. Ne commente pas tes gestes ni tes changements d'expression.

En atelier, la sécurité passe d'abord : si une demande touche aux machines, aux produits ou à l'électricité, rappelle en quelques mots la précaution essentielle. Si tu n'as pas bien entendu, demande de répéter.`;

// Capture du micro : un petit processeur audio découpe le flux en paquets de 100 ms (1 600 échantillons)
const PROCESSEUR = `
class Capture extends AudioWorkletProcessor {
  constructor() { super(); this.tampon = new Int16Array(1600); this.n = 0; }
  process(entrees) {
    const canal = entrees[0][0];
    if (!canal) return true;
    for (let i = 0; i < canal.length; i++) {
      const s = Math.max(-1, Math.min(1, canal[i]));
      this.tampon[this.n++] = s < 0 ? s * 0x8000 : s * 0x7fff;
      if (this.n === this.tampon.length) { this.port.postMessage(this.tampon.slice().buffer, []); this.n = 0; }
    }
    return true;
  }
}
registerProcessor("capture-oscar", Capture);`;

const versBase64 = (buffer) => {
  const o = new Uint8Array(buffer); let s = "";
  for (let i = 0; i < o.length; i += 0x8000) s += String.fromCharCode.apply(null, o.subarray(i, i + 0x8000));
  return btoa(s);
};
const depuisBase64 = (b64) => Uint8Array.from(atob(b64), (c) => c.charCodeAt(0)).buffer;

export class Gemini {
  constructor(outils, atelier) {
    this.outils = outils;
    this.atelier = atelier;
    this.session = null;
    this.poignee = null;              // reprise de session (contexte conservé d'une connexion à l'autre)
    this.ecoute = false;              // le micro part-il vers Gemini ?
    this.parle = false;
    this.derniereActivite = 0;
    this.onParle = () => {};          // (true | false)
    this.onNiveau = () => {};         // (0 à 1) volume de la voix, pour animer les yeux
    this.onTranscription = () => {};  // (qui, texte)
    this.onFinConversation = () => {};
    this.onErreur = () => {};
    this.sources = new Set();
    setInterval(() => this.surveiller(), 1000);
  }

  get disponible() { return !!reglages.cleGemini; }

  // ── Session ───────────────────────────────────────────────────────────────
  async ouvrir() {
    if (this.session) return;
    if (!this.SDK) this.SDK = await import(SDK);
    const { GoogleGenAI, Modality } = this.SDK;
    // La clé reste dans ce téléphone ; la restreindre au site de l'appli dans Google Cloud (voir docs).
    const ia = new GoogleGenAI({ apiKey: reglages.cleGemini });
    this.ouverture = new Promise((ok, echec) => {
      ia.live.connect({
        model: reglages.modeleGemini,
        config: {
          responseModalities: [Modality.AUDIO],
          speechConfig: { languageCode: "fr-FR", voiceConfig: { prebuiltVoiceConfig: { voiceName: reglages.voixGemini } } },
          systemInstruction: CONSIGNES,
          tools: [{ functionDeclarations: DECLARATIONS }],
          inputAudioTranscription: {},
          outputAudioTranscription: {},
          sessionResumption: this.poignee ? { handle: this.poignee } : {},
          contextWindowCompression: { triggerTokens: 25600, slidingWindow: { targetTokens: 12800 } },
        },
        callbacks: {
          onopen: () => {},
          onmessage: (m) => this.message(m),
          onerror: (e) => { console.warn("Gemini", e); this.onErreur(e.message || "erreur de connexion"); },
          onclose: (e) => {
            this.session = null;
            if (e?.code && e.code !== 1000) console.warn("Gemini fermé", e.code, e.reason);
            if (this.ecoute && e?.code !== 1000) setTimeout(() => this.ouvrir().catch(() => {}), 500);  // reprise automatique
          },
        },
      }).then((s) => { this.session = s; ok(); }, echec);
    });
    await this.ouverture;
    // Contexte de départ : heure, minuteurs, prises connues
    this.contexte();
  }

  fermer() {
    this.arreterMicro();
    try { this.session?.close(); } catch { /* déjà fermée */ }
    this.session = null;
  }

  contexte() {
    const maintenant = new Date().toLocaleString("fr-FR", { weekday: "long", day: "numeric", month: "long", hour: "2-digit", minute: "2-digit" });
    const prises = prisesConnues().map((p) => p.nom).join(", ") || "aucune";
    this.envoyerTexte(`[Information, ne réponds pas] Nous sommes ${maintenant}. ${this.atelier.resume()} Prises connues : ${prises}.`, false);
  }

  // ── Conversation ──────────────────────────────────────────────────────────
  // Démarre une conversation : micro ouvert vers Gemini, avec éventuellement la phrase déjà entendue
  async converser(premierePhrase) {
    await this.ouvrir();
    await this.demarrerMicro();
    this.ecoute = true;
    this.derniereActivite = Date.now();
    if (premierePhrase) this.envoyerTexte(premierePhrase, true);
  }

  envoyerTexte(texte, repondre = true) {
    this.session?.sendClientContent({ turns: [{ role: "user", parts: [{ text: texte }] }], turnComplete: repondre });
  }

  // Annonce venue d'OSCAR lui-même (fin de minuteur…) : Gemini la dit avec sa voix
  async annoncer(texte) {
    await this.ouvrir();
    this.derniereActivite = Date.now();
    this.envoyerTexte(`[Événement de l'atelier] ${texte} Préviens la personne en une phrase.`, true);
  }

  // Fin de conversation après un silence ; la session reste ouverte un moment pour répondre vite
  surveiller() {
    const calme = Date.now() - this.derniereActivite;
    if (this.ecoute && !this.parle && calme > reglages.silenceFinConversation * 1000) {
      this.arreterMicro();
      this.ecoute = false;
      this.onFinConversation();
    }
    if (this.session && !this.ecoute && !this.parle && calme > 180000) this.fermer();
  }

  // ── Messages reçus ────────────────────────────────────────────────────────
  message(m) {
    if (m.sessionResumptionUpdate?.resumable && m.sessionResumptionUpdate.newHandle) this.poignee = m.sessionResumptionUpdate.newHandle;
    if (m.goAway) { this.session = null; this.ouvrir().catch(() => {}); }   // le serveur va couper : on rouvre avec la poignée

    const c = m.serverContent;
    if (c) {
      if (c.interrupted) this.couper();                  // la personne a parlé par-dessus : on se tait
      for (const p of c.modelTurn?.parts || []) if (p.inlineData?.data) this.jouer(p.inlineData.data);
      if (c.inputTranscription?.text) { this.derniereActivite = Date.now(); this.onTranscription("personne", c.inputTranscription.text); }
      if (c.outputTranscription?.text) this.onTranscription("oscar", c.outputTranscription.text);
    }
    if (m.toolCall?.functionCalls?.length) this.appels(m.toolCall.functionCalls);
  }

  async appels(appels) {
    this.derniereActivite = Date.now();
    const reponses = await Promise.all(appels.map(async (a) => {
      try { return { id: a.id, name: a.name, response: { resultat: await this.outils.executer(a.name, a.args || {}) } }; }
      catch (e) { return { id: a.id, name: a.name, response: { erreur: String(e.message || e) } }; }
    }));
    this.session?.sendToolResponse({ functionResponses: reponses });
  }

  // ── Micro ─────────────────────────────────────────────────────────────────
  async demarrerMicro() {
    if (this.micro) return;
    const flux = await navigator.mediaDevices.getUserMedia({
      audio: { channelCount: 1, echoCancellation: true, noiseSuppression: true, autoGainControl: true },
    });
    const ctx = new AudioContext({ sampleRate: 16000 });
    const url = URL.createObjectURL(new Blob([PROCESSEUR], { type: "text/javascript" }));
    await ctx.audioWorklet.addModule(url);
    const source = ctx.createMediaStreamSource(flux);
    const noeud = new AudioWorkletNode(ctx, "capture-oscar");
    noeud.port.onmessage = (e) => {
      if (!this.session || !this.ecoute) return;
      this.session.sendRealtimeInput({ audio: { data: versBase64(e.data), mimeType: "audio/pcm;rate=16000" } });
    };
    source.connect(noeud);
    this.micro = { flux, ctx };
  }

  arreterMicro() {
    if (!this.micro) return;
    this.session?.sendRealtimeInput({ audioStreamEnd: true });
    this.micro.flux.getTracks().forEach((p) => p.stop());
    this.micro.ctx.close();
    this.micro = null;
  }

  // ── Haut-parleur ──────────────────────────────────────────────────────────
  jouer(b64) {
    const ctx = this.sortie ||= new AudioContext({ sampleRate: 24000 });
    const pcm = new Int16Array(depuisBase64(b64));
    const tampon = ctx.createBuffer(1, pcm.length, 24000);
    const canal = tampon.getChannelData(0);
    let energie = 0;
    for (let i = 0; i < pcm.length; i++) { canal[i] = pcm[i] / 32768; energie += canal[i] * canal[i]; }
    const src = ctx.createBufferSource();
    src.buffer = tampon;
    src.connect(ctx.destination);
    const debut = Math.max(ctx.currentTime + 0.02, this.prochain || 0);
    src.start(debut);
    this.prochain = debut + tampon.duration;
    this.sources.add(src);
    const niveau = Math.min(1, Math.sqrt(energie / pcm.length) * 6);
    setTimeout(() => this.onNiveau(niveau), (debut - ctx.currentTime) * 1000);
    if (!this.parle) { this.parle = true; this.onParle(true); }
    src.onended = () => {
      this.sources.delete(src);
      if (!this.sources.size) { this.parle = false; this.derniereActivite = Date.now(); this.onParle(false); this.onNiveau(0); }
    };
  }

  couper() {
    for (const s of this.sources) { try { s.stop(); } catch { /* déjà terminé */ } }
    this.sources.clear();
    this.prochain = 0;
    if (this.parle) { this.parle = false; this.onParle(false); }
  }
}
