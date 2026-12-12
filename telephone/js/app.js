// OSCAR · assemblage : yeux, repérage, tête, liaison, voix, cerveau, atelier.

import { reglages, enregistrer, reinitialiser } from "./reglages.js";
import { Yeux } from "./yeux.js";
import { Suivi } from "./suivi.js";
import { LiaisonBluetooth, LiaisonSimulee } from "./liaison.js";
import { Tete } from "./tete.js";
import { Atelier, formaterDuree } from "./atelier.js";
import { Voix } from "./voix.js";
import { Cerveau } from "./cerveau.js";

const $ = (id) => document.getElementById(id);
const yeux = new Yeux($("visage"));
yeux.changerHumeur("endormi");

let liaison, tete, atelier, voix, cerveau, suivi;
const sim = () => reglages.simulation;

$("caseSimulation").checked = reglages.simulation;

// ── Démarrage ───────────────────────────────────────────────────────────────
$("boutonDemarrer").addEventListener("click", async () => {
  $("erreurDemarrage").textContent = "";
  enregistrer({ simulation: $("caseSimulation").checked });
  try {
    await pleinEcran();
    liaison = sim() ? new LiaisonSimulee() : new LiaisonBluetooth();
    atelier = new Atelier(liaison);
    tete = new Tete(liaison, yeux);
    voix = new Voix();
    cerveau = new Cerveau({ atelier, tete, yeux });
    brancher();

    // Le Bluetooth demande un geste de l'utilisateur : c'est le moment
    statut("Connexion…");
    try { await liaison.connecter(); }
    catch (e) { console.warn(e); statut("ESP32 non connecté (réglages pour réessayer)"); }

    $("demarrage").hidden = true;
    $("simulation").hidden = !sim();
    document.body.classList.toggle("simulation", sim());
    yeux.taille();
    yeux.changerHumeur("neutre");
    tete.reveiller();

    suivi = new Suivi($("camera"));
    suivi.onVisage = (v) => tete.visage(v);
    suivi.demarrer().catch((e) => { console.warn(e); sousTitre("Caméra indisponible : " + e.message); });

    if (voix.disponible) voix.demarrer();
    else sousTitre("Reconnaissance vocale indisponible : utilise Chrome sur Android.");
    cerveau.preparer().catch(console.warn);
    setTimeout(() => dire("Bonjour ! Je suis prêt."), 600);
  } catch (e) {
    console.error(e);
    $("erreurDemarrage").textContent = e.message;
  }
});

async function pleinEcran() {
  try { await document.documentElement.requestFullscreen({ navigationUI: "hide" }); } catch { /* facultatif */ }
  try { await screen.orientation.lock("landscape"); } catch { /* facultatif */ }
  garderEcranAllume();
}

// L'écran du téléphone doit rester allumé : ce sont les yeux d'OSCAR
let verrou = null;
async function garderEcranAllume() {
  try { verrou = await navigator.wakeLock?.request("screen"); } catch { /* facultatif */ }
}
document.addEventListener("visibilitychange", () => { if (document.visibilityState === "visible" && (!verrou || verrou.released)) garderEcranAllume(); });

// ── Liens entre les modules ─────────────────────────────────────────────────
function brancher() {
  liaison.onConnexion = (ok) => {
    $("pastilleLiaison").classList.toggle("ok", ok);
    statut(ok ? (sim() ? "Simulation" : "ESP32 connecté") : "ESP32 déconnecté, nouvelle tentative…");
    if (ok) { atelier.synchroniser(); tete.envoyer(20); }
  };
  liaison.onEtat = (ligne) => {
    const [l, ...a] = ligne.trim().split(" ");
    if (l === "S") {
      const [r, i, v, t, c] = a.map(Number);
      $("etatServos").textContent = `Servos : rotation ${r.toFixed(0)}°, inclinaison ${i.toFixed(0)}°, ${v.toFixed(1)} V, ${t} °C${c ? "" : ", couple relâché"}.`;
      if (sim()) dessinerSimulation(r, i);
      if (t >= 65) sousTitre("Servos trop chauds : OSCAR se repose.");
    } else if (l === "A") {
      atelier.retirer(Number(a[0]));       // minuteur arrêté depuis l'écran de la face
    }
  };
  if (sim()) liaison.onCommande = () => majEcranFace();

  atelier.onFin = async (m) => {
    yeux.changerHumeur("surpris");
    tete.faireGeste("etonne");
    await dire(`Le minuteur ${m.libelle} est terminé !`);
    yeux.changerHumeur("neutre");
    // Rappel au bout de 30 secondes, puis on le retire au bout de 3 minutes
    setTimeout(() => atelier.trouver(m.id) && dire(`Je te rappelle : ${m.libelle}, c'est terminé.`), 30000);
    setTimeout(() => atelier.trouver(m.id) && atelier.retirer(m.id), 180000);
  };
  atelier.onChange = () => { majListes(); if (sim()) majEcranFace(); };

  voix.onEcoute = (oui) => { yeux.changerHumeur(oui ? "ecoute" : "neutre"); if (oui) yeux.cligner(); };
  voix.onEntendu = (t) => { $("entendu").textContent = `Entendu : « ${t} »`; };
  voix.onParle = (oui) => { yeux.parle = oui; };
  voix.onDemande = (texte) => traiterDemande(texte);

  tete.onReveil = () => { yeux.changerHumeur("content"); setTimeout(() => yeux.changerHumeur("neutre"), 1500); };
  tete.onEndormi = () => sousTitre("");
}

// Animation de la voix : les yeux « respirent » pendant qu'OSCAR parle
setInterval(() => { yeux.niveauVoix = yeux.parle ? 0.4 + Math.random() * 0.6 : 0; }, 120);

async function traiterDemande(texte) {
  sousTitre(`« ${texte} »`);
  tete.reveiller();
  yeux.changerHumeur("concentre");
  // Petite marque d'attention : un hochement léger, tête vers la personne
  const reponse = await cerveau.repondre(texte);
  if (yeux.humeur === "concentre") yeux.changerHumeur("neutre");
  await dire(reponse);
  voix?.prolongerEcoute();
}

async function dire(texte) {
  if (!texte) return;
  clearTimeout(minuterieSousTitre);
  sousTitre(texte);
  liaison?.envoyer(`D ${texte.slice(0, 150)}`);
  if (voix) await voix.dire(texte);
  minuterieSousTitre = setTimeout(() => sousTitre(""), 2500);
}

function statut(t) { $("texteStatut").textContent = t; }
let minuterieSousTitre;
function sousTitre(t) {
  const el = $("sousTitre");
  el.textContent = t;
  el.classList.toggle("visible", !!t);
}

// ── Simulation ──────────────────────────────────────────────────────────────
function dessinerSimulation(rotation, inclinaison) {
  // Vue de dessus : rotation positive = vers la gauche d'OSCAR (sens trigonométrique vu de dessus)
  $("teteDessus").setAttribute("transform", `rotate(${-rotation})`);
  $("teteCote").setAttribute("transform", `rotate(${-inclinaison})`);
}

function majEcranFace() {
  const el = $("ecranFace");
  el.textContent = "";
  const titre = document.createElement("div");
  titre.textContent = `Écran de la face · ${new Date().toLocaleTimeString("fr-FR", { hour: "2-digit", minute: "2-digit" })}`;
  titre.className = "discret";
  el.append(titre);
  for (const m of atelier.minuteurs.slice(0, 3)) {
    const d = document.createElement("div"); d.className = "min";
    const s = document.createElement("span"); s.textContent = m.libelle;
    const b = document.createElement("b"); b.textContent = m.sonne ? "Terminé" : formaterDuree(atelier.restant(m));
    d.append(s, b); el.append(d);
  }
  const n = atelier.notes.at(-1);
  if (n) { const d = document.createElement("div"); d.className = "note"; d.textContent = `Note : ${n.texte}`; el.append(d); }
  const j = $("journal"); j.textContent = "";
  for (const c of liaison.journal || []) { const li = document.createElement("li"); li.textContent = c; j.append(li); }
}
setInterval(() => { if (sim() && atelier) majEcranFace(); }, 1000);

// ── Réglages ────────────────────────────────────────────────────────────────
const dlg = $("reglages");
let appuiLong;
$("coin").addEventListener("pointerdown", () => { appuiLong = setTimeout(ouvrirReglages, 700); });
["pointerup", "pointerleave", "pointercancel"].forEach((e) => $("coin").addEventListener(e, () => clearTimeout(appuiLong)));
document.addEventListener("keydown", (e) => { if (e.key === "r" && !dlg.open && $("demarrage").hidden) ouvrirReglages(); });

const CHAMPS = ["cleApi", "modele", "motEveil", "voix", "debitVoix", "masqueHaut", "masqueBas", "afficherMasque",
  "inverserRegard", "gainSuivi", "rotationMax", "inverserRotation", "inverserInclinaison"];

function ouvrirReglages() {
  const choixVoix = $("voix");
  choixVoix.textContent = "";
  const auto = new Option("Automatique", ""); choixVoix.add(auto);
  for (const v of Voix.voixFrancaises()) choixVoix.add(new Option(`${v.name} (${v.lang})`, v.name));
  for (const c of CHAMPS) {
    const el = $(c);
    if (el.type === "checkbox") el.checked = reglages[c]; else el.value = reglages[c];
  }
  majListes();
  dlg.showModal();
}

for (const c of CHAMPS) {
  $(c).addEventListener("input", (e) => {
    const el = e.target;
    const v = el.type === "checkbox" ? el.checked : el.type === "range" ? Number(el.value) : el.value.trim();
    enregistrer({ [c]: v });
    if (c === "cleApi" || c === "modele") cerveau?.preparer().catch(console.warn);
    if (c === "afficherMasque" || c.startsWith("masque")) yeux.taille();
  });
}

$("envoyerSaisie").addEventListener("click", () => {
  const t = $("saisie").value.trim();
  if (!t || !cerveau) return;
  $("saisie").value = "";
  dlg.close();
  traiterDemande(t);
});
$("saisie").addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); $("envoyerSaisie").click(); } });

$("connecter").addEventListener("click", async () => {
  if (!liaison) return;
  try { await liaison.connecter(); } catch (e) { $("etatServos").textContent = `Connexion impossible : ${e.message}`; }
});
document.querySelectorAll("[data-geste]").forEach((b) => b.addEventListener("click", () => tete?.faireGeste(b.dataset.geste)));
$("centrer").addEventListener("click", () => { if (!tete) return; tete.rotation = 0; tete.inclinaison = 0; tete.envoyer(25, true); });
$("repos").addEventListener("click", () => tete?.endormir());
$("relacher").addEventListener("click", () => liaison?.envoyer("X 0"));
$("reinitialiser").addEventListener("click", () => { reinitialiser(); dlg.close(); ouvrirReglages(); });

function majListes() {
  if (!atelier) return;
  const lm = $("listeMinuteurs"); lm.textContent = "";
  for (const m of atelier.minuteurs) {
    const li = document.createElement("li");
    li.textContent = `${m.libelle} · ${m.sonne ? "terminé" : formaterDuree(atelier.restant(m))}`;
    const b = document.createElement("button"); b.type = "button"; b.textContent = "Arrêter";
    b.onclick = () => atelier.retirer(m.id);
    li.append(b); lm.append(li);
  }
  if (!atelier.minuteurs.length) lm.innerHTML = '<li class="discret">Aucun minuteur.</li>';
  const ln = $("listeNotes"); ln.textContent = "";
  atelier.notes.slice().reverse().slice(0, 15).forEach((n, k) => {
    const li = document.createElement("li");
    li.textContent = n.texte;
    const b = document.createElement("button"); b.type = "button"; b.textContent = "Effacer";
    b.onclick = () => atelier.effacerNote(atelier.notes.length - 1 - k);
    li.append(b); ln.append(li);
  });
  if (!atelier.notes.length) ln.innerHTML = '<li class="discret">Aucune note.</li>';
}

// Service hors ligne : l'appli s'ouvre même sans réseau (Claude, lui, demande internet)
if ("serviceWorker" in navigator) navigator.serviceWorker.register("sw.js").catch(() => {});
