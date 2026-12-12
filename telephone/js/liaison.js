// OSCAR · liaison Bluetooth entre le téléphone et l'ESP32 (Web Bluetooth).
// Les commandes sont de courtes lignes de texte, décrites dans docs/protocole.md.
// En mode simulation, la même interface est fournie sans matériel.

export const UUID = {
  service: "6f5c0001-6f73-4361-b200-4f5343415231",
  commande: "6f5c0002-6f73-4361-b200-4f5343415231",
  etat: "6f5c0003-6f73-4361-b200-4f5343415231",
};

const encodeur = new TextEncoder();
const decodeur = new TextDecoder();

class Base {
  constructor() {
    this.connecte = false;
    this.onEtat = () => {};          // (ligne reçue de l'ESP32)
    this.onConnexion = () => {};     // (true | false)
    this.file = [];                  // commandes en attente d'envoi
    this.cibleEnAttente = null;      // seule la dernière cible de position compte
    this.envoiEnCours = false;
    this.attentes = new Map();       // réponses Shelly attendues, par numéro de demande
    this.numero = 0;
  }

  // Toute ligne reçue de l'ESP32 passe ici
  recevoir(ligne) {
    const [l, id, ...reste] = ligne.trim().split(" ");
    if (l === "w" && this.attentes.has(id)) { this.attentes.get(id)(reste.join(" ")); this.attentes.delete(id); return; }
    this.onEtat(ligne);
  }

  // Ordre à une prise Shelly, relayé par l'ESP32 en Wi-Fi. Résout « on », « off » ou un message d'erreur.
  shelly(prise, action) {
    if (!this.connecte) return Promise.resolve("ESP32 non connecté");
    const id = String(++this.numero);
    return new Promise((ok) => {
      this.attentes.set(id, ok);
      this.envoyer(`W ${id} ${prise.gen} ${prise.ip} ${prise.canal} ${action}`);
      setTimeout(() => { if (this.attentes.delete(id)) ok("pas de réponse"); }, 6000);
    });
  }

  // Identifiants Wi-Fi de l'atelier, mémorisés par l'ESP32
  wifi(reseau, motDePasse) { this.envoyer(`Y ${reseau}\t${motDePasse}`); }

  // Les ordres de position sont fusionnés : inutile d'envoyer une cible déjà dépassée
  cible(rotation, inclinaison, vitesse) {
    this.cibleEnAttente = `T ${rotation.toFixed(1)} ${inclinaison.toFixed(1)} ${Math.round(vitesse)}`;
    this.pomper();
  }

  envoyer(ligne) {
    this.file.push(ligne.replace(/\n/g, " ").slice(0, 190));
    this.pomper();
  }

  async pomper() {
    if (this.envoiEnCours || !this.connecte) return;
    this.envoiEnCours = true;
    try {
      while (this.connecte && (this.file.length || this.cibleEnAttente)) {
        let ligne;
        if (this.file.length) ligne = this.file.shift();
        else { ligne = this.cibleEnAttente; this.cibleEnAttente = null; }
        await this.ecrire(ligne);
      }
    } catch (e) {
      console.warn("Envoi impossible", e);
    } finally {
      this.envoiEnCours = false;
    }
  }
}

export class LiaisonBluetooth extends Base {
  async connecter() {
    if (!navigator.bluetooth) throw new Error("Ce navigateur ne gère pas le Bluetooth (utiliser Chrome sur Android).");
    this.appareil = await navigator.bluetooth.requestDevice({
      filters: [{ services: [UUID.service] }, { name: "OSCAR" }],
      optionalServices: [UUID.service],
    });
    this.appareil.addEventListener("gattserverdisconnected", () => this.perdu());
    await this.ouvrir();
  }

  async ouvrir() {
    const serveur = await this.appareil.gatt.connect();
    const service = await serveur.getPrimaryService(UUID.service);
    this.carCommande = await service.getCharacteristic(UUID.commande);
    const carEtat = await service.getCharacteristic(UUID.etat);
    carEtat.addEventListener("characteristicvaluechanged", (e) => this.recevoir(decodeur.decode(e.target.value)));
    await carEtat.startNotifications();
    this.connecte = true;
    this.onConnexion(true);
    this.pomper();
  }

  // Reconnexion automatique : l'ESP32 peut redémarrer, le téléphone se mettre en veille…
  async perdu() {
    this.connecte = false;
    this.onConnexion(false);
    for (let essai = 0; essai < 1000 && !this.connecte; essai++) {
      await new Promise((r) => setTimeout(r, Math.min(1000 * (essai + 1), 10000)));
      try { await this.ouvrir(); } catch { /* nouvel essai */ }
    }
  }

  async ecrire(ligne) {
    const octets = encodeur.encode(ligne);
    // Les ordres de position partent sans accusé de réception (plus rapide)
    if (ligne[0] === "T" && this.carCommande.writeValueWithoutResponse) await this.carCommande.writeValueWithoutResponse(octets);
    else await this.carCommande.writeValueWithResponse(octets);
  }
}

// Simulation : une tête virtuelle qui obéit comme les vrais servos.
export class LiaisonSimulee extends Base {
  constructor() {
    super();
    this.tete = { rotation: 0, inclinaison: -35, cibleR: 0, cibleI: -35, vitesse: 30 };
    this.journal = [];
    this.onCommande = () => {};
  }

  async connecter() {
    this.connecte = true;
    this.onConnexion(true);
    this.minuterie = setInterval(() => this.avancer(), 50);
    this.etat = setInterval(() => {
      const t = this.tete;
      this.recevoir(`S ${t.rotation.toFixed(1)} ${t.inclinaison.toFixed(1)} 12.1 31 1`);
    }, 500);
  }

  async ecrire(ligne) {
    const [lettre, ...args] = ligne.split(" ");
    if (lettre === "T") {
      this.tete.cibleR = Math.max(-120, Math.min(120, +args[0]));
      this.tete.cibleI = Math.max(-60, Math.min(10, +args[1]));
      this.tete.vitesse = +args[2] || 50;
    } else if (lettre === "R") {
      Object.assign(this.tete, { cibleR: 0, cibleI: -35, vitesse: 15 });
    }
    if (lettre === "W") {
      // Prise simulée : on mémorise son état
      const [id, , ip, canal, action] = args;
      const cle = `${ip}/${canal}`;
      this.prises ||= {};
      if (action === "on") this.prises[cle] = true;
      else if (action === "off") this.prises[cle] = false;
      else if (action === "toggle") this.prises[cle] = !this.prises[cle];
      setTimeout(() => this.recevoir(`w ${id} ${this.prises[cle] ? "on" : "off"}`), 150);
    }
    if (lettre !== "T") { this.journal.unshift(ligne); this.journal.length = Math.min(this.journal.length, 12); }
    this.onCommande(ligne);
  }

  avancer() {
    const t = this.tete;
    const pas = (2400 * t.vitesse / 100) * (360 / 4096) * 0.05;  // degrés parcourus en 50 ms
    const vers = (v, c) => (Math.abs(c - v) <= pas ? c : v + Math.sign(c - v) * pas);
    t.rotation = vers(t.rotation, t.cibleR);
    t.inclinaison = vers(t.inclinaison, t.cibleI);
  }
}
