// OSCAR · assemblage : yeux, repérage, tête, liaison, voix, Gemini, outils, atelier.

import { reglages, enregistrer, reinitialiser } from "./reglages.js";
import { Yeux } from "./yeux.js";
import { Suivi } from "./suivi.js";
import { LiaisonBluetooth, LiaisonSimulee } from "./liaison.js";
import { Tete } from "./tete.js";
import { Atelier, formaterDuree } from "./atelier.js";
import { Voix } from "./voix.js";
import { Eveil } from "./eveil.js";
import { Outils, prisesConnues } from "./outils.js";
import { Gemini } from "./gemini.js";
import { Sens } from "./sens.js";

const $ = (id) => document.getElementById(id);
const yeux = new Yeux($("visage"));
const sens = new Sens(yeux);
yeux.changerHumeur("endormi");

let liaison, tete, atelier, voix, outils, gemini, suivi;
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
    const eveil = new Eveil();
    if (eveil.disponible) {
      voix.eveil = eveil;
      eveil.onNom = () => voix.ecouterMaintenant();
      eveil.onNiveau = (rms) => sens.son(rms);
      eveil.onEtat = (etat, detail) => {
        if (etat === "guette") micro("guette");
        else if (etat === "chargement") micro("demarrage", detail);
        else if (etat === "erreur") micro("erreur", "Écoute silencieuse indisponible (" + detail + "), retour à l'écoute Google");
      };
    }
    outils = new Outils({ atelier, tete, yeux, liaison });
    gemini = new Gemini(outils, atelier);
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
    suivi.onLumiere = (l) => sens.lumiere(l);
    suivi.demarrer().catch((e) => { console.warn(e); sousTitre("Caméra indisponible : " + e.message); });

    if (voix.disponible) voix.demarrer();
    else { micro("erreur", "Reconnaissance vocale indisponible : ouvre OSCAR dans Chrome"); }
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
    if (ok) {
      atelier.synchroniser();
      tete.envoyer(20);
      if (reglages.wifiReseau) liaison.wifi(reglages.wifiReseau, reglages.wifiMotDePasse);
    }
  };
  liaison.onEtat = (ligne) => {
    const [l, ...a] = ligne.trim().split(" ");
    if (l === "S") {
      const [r, i, v, t, c] = a.map(Number);
      $("etatServos").textContent = `Servos : rotation ${r.toFixed(0)}°, inclinaison ${i.toFixed(0)}°, ${v.toFixed(1)} V, ${t} °C${c ? "" : ", couple relâché"}.`;
      if (sim()) dessinerSimulation(r, i);
      if (t >= 65) sousTitre("Servos trop chauds : OSCAR se repose.");
    } else if (l === "y") {
      $("etatWifi").textContent = a[0] === "ok" ? `ESP32 connecté au Wi-Fi (${a[1]}).` : "L'ESP32 n'arrive pas à se connecter au Wi-Fi.";
    } else if (l === "A") {
      atelier.retirer(Number(a[0]));       // minuteur arrêté depuis l'écran de la face
    }
  };
  if (sim()) liaison.onCommande = () => majEcranFace();

  atelier.onFin = async (m) => {
    yeux.changerHumeur("surpris");
    tete.faireGeste("etonne");
    await annoncer(`Le minuteur « ${m.libelle} » est terminé.`, `Le minuteur ${m.libelle} est terminé !`);
    yeux.changerHumeur("neutre");
    // Rappel au bout de 30 secondes, puis on le retire au bout de 3 minutes
    setTimeout(() => atelier.trouver(m.id) && annoncer(`Rappel : le minuteur « ${m.libelle} » est terminé depuis 30 secondes.`, `Je te rappelle : ${m.libelle}, c'est terminé.`), 30000);
    setTimeout(() => atelier.trouver(m.id) && atelier.retirer(m.id), 180000);
  };
  atelier.onChange = () => { majListes(); if (sim()) majEcranFace(); };

  // « Oscar » seul : avec Gemini, la conversation s'ouvre tout de suite
  voix.onEcoute = (oui) => {
    if (oui && gemini.disponible) return converser(null);
    yeux.changerHumeur(oui ? "ecoute" : "neutre");
    if (oui) yeux.cligner();
  };
  voix.onEntendu = (t) => {
    $("entendu").textContent = `Entendu : « ${t} »`;
    micro("ecoute", `« ${t} »`);
    clearTimeout(minuterieMicro);
    minuterieMicro = setTimeout(() => micro(voix.rec ? "ecoute" : "pause"), 4000);
  };
  // On n'écoute que si quelqu'un a été vu dans les 20 dernières secondes : moins de bips
  voix.presence = () => performance.now() - tete.dernierVisage < 20000;
  voix.onIgnore = (t) => micro("pause", `« ${t} » : pas pour moi, dis « Oscar » d'abord`);
  voix.onEtat = (etat, detail) => {
    if (etat === "veille") return micro("pause", reglages.modeEcoute === "toucher" ? "Touche mes yeux pour parler" : "Micro en veille : personne devant moi");
    if (etat === "erreur") return micro("erreur", "Micro : " + detail);
    // Chrome relance l'écoute toutes les quelques secondes : on n'affiche la pause que si elle dure
    if (etat === "pause") return setTimeout(() => {
      if (voix.parle || voix.suspendu) return;
      // Écoute demandée mais Chrome ne l'a pas encore confirmée : on le dit, c'est utile au diagnostic
      if (voix.rec) { if (!voix.enCours) micro("demarrage"); } else micro("pause");
    }, 1500);
    if (Date.now() < affichageMicroJusqua) return $("pastilleMicro").className = "pastille " + etat;
    micro(etat);
  };
  voix.onParle = (oui) => { yeux.parle = oui; };

  gemini.onParle = (oui) => { yeux.parle = oui; if (oui && yeux.humeur === "concentre") yeux.changerHumeur("neutre"); };
  gemini.onNiveau = (n) => { yeux.niveauVoix = n; };
  gemini.onTranscription = (qui, t) => {
    if (qui === "personne") { phraseOscar = ""; $("entendu").textContent = `Entendu : « ${t} »`; return; }
    phraseOscar += t;
    sousTitre(phraseOscar.trim());
    clearTimeout(minuterieSousTitre);
    clearTimeout(minuteriePhrase);
    minuteriePhrase = setTimeout(() => { liaison.envoyer(`D ${phraseOscar.trim().slice(0, 150)}`); minuterieSousTitre = setTimeout(() => sousTitre(""), 3000); }, 900);
  };
  gemini.onFinConversation = () => { yeux.changerHumeur("neutre"); voix.reprendre(); };
  gemini.onErreur = (m) => sousTitre(`Gemini : ${m}`);
  voix.onDemande = (texte) => traiterDemande(texte);
  outils.ouvrirGemini = ouvrirGemini;
  // Toucher les yeux revient à dire « Oscar » : utile si le nom passe mal
  $("visage").addEventListener("click", () => voix?.ecouterMaintenant());

  tete.onReveil = () => { yeux.changerHumeur("content"); setTimeout(() => yeux.changerHumeur("neutre"), 1500); };
  tete.onEndormi = () => sousTitre("");
}

// Animation de la voix : les yeux « respirent » pendant qu'OSCAR parle
// (avec Gemini, le niveau vient de la vraie voix ; avec la voix de secours, on l'imite)
setInterval(() => { if (voix?.parle) yeux.niveauVoix = 0.4 + Math.random() * 0.6; }, 120);
let phraseOscar = "", minuteriePhrase;

// Phrase adressée à OSCAR (après son nom, ou écrite dans les réglages)
async function traiterDemande(texte, ecrit = false) {
  sousTitre(`« ${texte} »`);
  tete.reveiller();
  yeux.changerHumeur("concentre");
  if (gemini.disponible) {
    if (!ecrit) return converser(texte);
    try { await gemini.ouvrir(); gemini.envoyerTexte(texte); return; }
    catch (e) { console.warn(e); }
  }
  const reponse = (await outils.local(texte)) ?? (gemini.disponible
    ? "Je n'arrive pas à joindre Gemini. Le téléphone est-il connecté à internet ?"
    : `J'ai entendu : « ${texte} ». Je ne sais pas encore faire ça. Dis « Oscar, aide » pour savoir ce que je sais faire.`);
  if (yeux.humeur === "concentre") yeux.changerHumeur("neutre");
  await dire(reponse);
  voix?.prolongerEcoute();
}

// Conversation avec Gemini : le micro passe de la reconnaissance de Chrome à Gemini
async function converser(premierePhrase) {
  tete.reveiller();
  voix.suspendre();
  yeux.changerHumeur(premierePhrase ? "concentre" : "ecoute");
  yeux.cligner();
  try {
    await gemini.converser(premierePhrase);
  } catch (e) {
    console.warn(e);
    voix.reprendre();
    const repli = premierePhrase && (await outils.local(premierePhrase));
    await dire(repli || "Je n'arrive pas à joindre Gemini. Vérifie la clé et la connexion internet.");
  }
}

// Annonce d'un événement : par Gemini si possible, sinon par la voix du téléphone
async function annoncer(pourGemini, texteSecours) {
  if (gemini.disponible) {
    try { await gemini.annoncer(pourGemini); return; } catch (e) { console.warn(e); }
  }
  await dire(texteSecours);
}

async function dire(texte) {
  if (!texte) return;
  clearTimeout(minuterieSousTitre);
  sousTitre(texte);
  liaison?.envoyer(`D ${texte.slice(0, 150)}`);
  if (voix) await voix.dire(texte);
  minuterieSousTitre = setTimeout(() => sousTitre(""), 2500);
}

// « Oscar, ouvre Gemini » : Chrome n'autorise l'ouverture d'une autre application qu'après un
// toucher de l'écran. OSCAR libère donc le micro (pour que « Hey Google » fonctionne) et affiche
// un grand bouton pendant 30 secondes.
let minuterieGemini;
function ouvrirGemini() {
  const bouton = $("boutonGemini");
  bouton.hidden = false;
  clearTimeout(minuterieGemini);
  setTimeout(() => voix?.suspendre(), 2500);          // après sa réponse
  minuterieGemini = setTimeout(() => { bouton.hidden = true; voix?.reprendre(); }, 30000);
}
$("boutonGemini").addEventListener("click", () => { clearTimeout(minuterieGemini); setTimeout(() => { $("boutonGemini").hidden = true; }, 1000); });

// En arrière-plan (Gemini ouvert, écran éteint…), OSCAR rend le micro ; il le reprend au retour
document.addEventListener("visibilitychange", () => {
  if (!voix) return;
  if (document.hidden) voix.suspendre();
  else { $("boutonGemini").hidden = true; clearTimeout(minuterieGemini); voix.reprendre(); }
});

// Témoin du micro, à côté du statut : écoute (vert), parle (doré), pause (gris), erreur (rouge)
let minuterieMicro, affichageMicroJusqua = 0;
function micro(etat, texte) {
  const libelles = { ecoute: reglages.modeEcoute === "toucher" ? "Je t'écoute" : "J'écoute (dis « Oscar »)", parle: "Je parle", demarrage: "Micro en démarrage…", guette: "Dis « Oscar », puis attends le bip", pause: "Micro en pause", erreur: "Micro coupé" };
  $("pastilleMicro").className = "pastille " + (etat === "erreur" ? "" : etat === "guette" ? "ok" : etat);
  $("texteMicro").textContent = texte || libelles[etat] || "";
  affichageMicroJusqua = texte ? Date.now() + 4000 : 0;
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

const CHAMPS = ["cleGemini", "modeleGemini", "voixGemini", "silenceFinConversation", "prises", "wifiReseau", "wifiMotDePasse",
  "modeEcoute", "patience", "motEveil", "voix", "debitVoix", "masqueHaut", "masqueBas", "afficherMasque",
  "inverserRegard", "reagirSons", "reagirLumiere", "gainSuivi", "rotationMax", "inverserRotation", "inverserInclinaison"];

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
    if (c === "cleGemini" || c === "modeleGemini" || c === "voixGemini") gemini?.fermer();
    if (c === "afficherMasque" || c.startsWith("masque")) yeux.taille();
  });
}

$("envoyerSaisie").addEventListener("click", () => {
  const t = $("saisie").value.trim();
  if (!t || !gemini) return;
  $("saisie").value = "";
  dlg.close();
  traiterDemande(t, true);
});
$("saisie").addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); $("envoyerSaisie").click(); } });

$("connecter").addEventListener("click", async () => {
  if (!liaison) return;
  try { await liaison.connecter(); } catch (e) { $("etatServos").textContent = `Connexion impossible : ${e.message}`; }
});
document.querySelectorAll("[data-geste]").forEach((b) => b.addEventListener("click", () => tete?.faireGeste(b.dataset.geste)));
$("centrer").addEventListener("click", () => { if (!tete) return; tete.rotation = 0; tete.inclinaison = 0; tete.envoyer(25, true); });
$("repos").addEventListener("click", () => tete?.endormir());
$("envoyerWifi").addEventListener("click", () => {
  if (!liaison?.connecte) { $("etatWifi").textContent = "Connecte d'abord l'ESP32."; return; }
  liaison.wifi(reglages.wifiReseau, reglages.wifiMotDePasse);
  $("etatWifi").textContent = "Identifiants envoyés à l'ESP32…";
});
$("testerPrises").addEventListener("click", async () => {
  if (!outils) return;
  const lignes = [];
  for (const p of prisesConnues()) lignes.push(`${p.nom} : ${await liaison.shelly(p, "etat")}`);
  $("etatPrises").textContent = lignes.join(" · ") || "Aucune prise déclarée.";
});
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

// Service hors ligne : l'appli s'ouvre même sans réseau (Gemini, lui, demande internet)
// Quand une nouvelle version arrive, on recharge une fois, tant qu'OSCAR n'est pas encore réveillé
if ("serviceWorker" in navigator) {
  const avaitUneVersion = !!navigator.serviceWorker.controller;
  navigator.serviceWorker.register("sw.js", { updateViaCache: "none" }).then((r) => r.update()).catch(() => {});
  navigator.serviceWorker.addEventListener("controllerchange", () => {
    if (avaitUneVersion && !$("demarrage").hidden) location.reload();
  });
}
