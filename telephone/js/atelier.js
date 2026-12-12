// OSCAR · outils d'atelier : minuteurs et notes.
// Le téléphone garde la liste de référence ; l'ESP32 l'affiche sur l'écran de la face.

const CLE_NOTES = "oscar.notes";
const CLE_MINUTEURS = "oscar.minuteurs";

export class Atelier {
  constructor(liaison) {
    this.liaison = liaison;
    this.minuteurs = JSON.parse(localStorage.getItem(CLE_MINUTEURS) || "[]");   // {id, libelle, fin, total}
    this.notes = JSON.parse(localStorage.getItem(CLE_NOTES) || "[]");           // {texte, date}
    this.onFin = () => {};          // (minuteur) quand un minuteur sonne
    this.onChange = () => {};
    this.prochainId = Date.now() % 100000;
    setInterval(() => this.verifier(), 500);
  }

  // ── Minuteurs ─────────────────────────────────────────────────────────────
  lancer(secondes, libelle = "Minuteur") {
    secondes = Math.max(1, Math.round(secondes));
    const m = { id: ++this.prochainId, libelle: libelle.slice(0, 40), fin: Date.now() + secondes * 1000, total: secondes };
    this.minuteurs.push(m);
    this.sauver();
    this.envoyerMinuteur(m);
    return m;
  }

  annuler(critere) {
    const m = this.trouver(critere);
    if (!m) return null;
    this.retirer(m.id);
    return m;
  }

  trouver(critere) {
    if (critere == null || critere === "") return this.minuteurs[0] || null;
    if (typeof critere === "number") return this.minuteurs.find((m) => m.id === critere) || null;
    const c = String(critere).toLowerCase();
    return this.minuteurs.find((m) => m.libelle.toLowerCase().includes(c)) || null;
  }

  retirer(id) {
    this.minuteurs = this.minuteurs.filter((m) => m.id !== id);
    this.sauver();
    this.liaison.envoyer(`K ${id}`);
  }

  restant(m) { return Math.max(0, Math.round((m.fin - Date.now()) / 1000)); }

  verifier() {
    for (const m of this.minuteurs) {
      if (!m.sonne && Date.now() >= m.fin) {
        m.sonne = true;
        this.sauver();
        this.onFin(m);
      }
    }
  }

  envoyerMinuteur(m) {
    this.liaison.envoyer(`M ${m.id} ${this.restant(m)} ${m.total} ${m.libelle}`);
  }

  // Après une (re)connexion, l'ESP32 reçoit l'heure, la note et les minuteurs en cours
  synchroniser() {
    this.liaison.envoyer(`H ${Math.floor(Date.now() / 1000)}`);
    this.minuteurs.filter((m) => !m.sonne).forEach((m) => this.envoyerMinuteur(m));
    if (this.notes.length) this.liaison.envoyer(`N ${this.notes[this.notes.length - 1].texte}`);
  }

  // ── Notes ─────────────────────────────────────────────────────────────────
  noter(texte) {
    this.notes.push({ texte: texte.slice(0, 200), date: new Date().toISOString() });
    if (this.notes.length > 100) this.notes.shift();
    localStorage.setItem(CLE_NOTES, JSON.stringify(this.notes));
    this.liaison.envoyer(`N ${texte.slice(0, 110)}`);
    this.onChange();
  }

  effacerNote(index) {
    this.notes.splice(index, 1);
    localStorage.setItem(CLE_NOTES, JSON.stringify(this.notes));
    this.liaison.envoyer(`N ${this.notes.at(-1)?.texte || ""}`);
    this.onChange();
  }

  // Résumé lisible, transmis à Gemini au début de chaque conversation
  resume() {
    const ms = this.minuteurs.map((m) => `« ${m.libelle} » (${m.sonne ? "terminé" : formaterDuree(this.restant(m)) + " restantes"})`);
    return ms.length ? `Minuteurs : ${ms.join(", ")}.` : "Aucun minuteur en cours.";
  }

  sauver() {
    localStorage.setItem(CLE_MINUTEURS, JSON.stringify(this.minuteurs));
    this.onChange();
  }
}

export function formaterDuree(s) {
  const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), sec = s % 60;
  if (h) return `${h} h ${String(m).padStart(2, "0")}`;
  if (m) return sec ? `${m} min ${String(sec).padStart(2, "0")}` : `${m} min`;
  return `${sec} s`;
}

// Lecture d'une durée en français : « 5 minutes », « 1 h 30 », « une heure et demie », « 90 secondes »…
export function lireDuree(texte) {
  const t = texte.toLowerCase()
    .replace(/\bune?\b/g, "1").replace(/\bdeux\b/g, "2").replace(/\btrois\b/g, "3").replace(/\bquatre\b/g, "4")
    .replace(/\bcinq\b/g, "5").replace(/\bsix\b/g, "6").replace(/\bsept\b/g, "7").replace(/\bhuit\b/g, "8")
    .replace(/\bneuf\b/g, "9").replace(/\bdix\b/g, "10").replace(/\bquinze\b/g, "15").replace(/\bvingt\b/g, "20")
    .replace(/\btrente\b/g, "30").replace(/\bquarante\b/g, "40").replace(/\bcinquante\b/g, "50")
    .replace(/,/g, ".");
  let s = 0, trouve = false;
  const re = /(\d+(?:\.\d+)?)\s*(h(?:eures?)?|min(?:utes?)?|mn|s(?:ec(?:ondes?)?)?)\b(?:\s*(et demie?|et quart))?/g;
  let r;
  while ((r = re.exec(t))) {
    const n = parseFloat(r[1]);
    const u = r[2][0] === "h" ? 3600 : r[2][0] === "s" ? 1 : 60;
    s += n * u; trouve = true;
    if (r[3]) s += u * (r[3].includes("quart") ? 0.25 : 0.5);
  }
  // « 1 h 30 » : minutes sous-entendues après les heures
  const hm = t.match(/(\d+)\s*h\s*(\d{1,2})(?!\s*(?:min|s|h))/);
  if (hm) { s = +hm[1] * 3600 + +hm[2] * 60; trouve = true; }
  if (!trouve && /demi-?heure/.test(t)) { s = 1800; trouve = true; }
  if (!trouve && /quart d.heure/.test(t)) { s = 900; trouve = true; }
  return trouve ? Math.round(s) : null;
}
