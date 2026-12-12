// OSCAR · cache de l'application pour qu'elle s'ouvre sans réseau.
const VERSION = "oscar-v0.13";
const FICHIERS = ["./", "index.html", "style.css", "manifest.webmanifest",
  "js/app.js", "js/reglages.js", "js/yeux.js", "js/suivi.js", "js/liaison.js",
  "js/tete.js", "js/atelier.js", "js/voix.js", "js/gemini.js", "js/outils.js", "js/eveil.js", "js/sens.js"];

// La nouvelle version prend la main tout de suite, sans attendre la fermeture de l'appli
self.addEventListener("install", (e) => { self.skipWaiting(); e.waitUntil(caches.open(VERSION).then((c) => c.addAll(FICHIERS.map((f) => new Request(f, { cache: "reload" }))))); });
self.addEventListener("activate", (e) => e.waitUntil(
  caches.keys().then((cles) => Promise.all(cles.filter((k) => k.startsWith("oscar-v") && k !== VERSION).map((k) => caches.delete(k)))).then(() => self.clients.claim())));

// Réseau d'abord (pour recevoir les mises à jour), cache en secours
self.addEventListener("fetch", (e) => {
  const url = new URL(e.request.url);
  if (e.request.method !== "GET" || url.origin !== location.origin) return;
  if (url.pathname.endsWith(".tar.gz")) return;   // le modèle d'écoute a son propre cache (eveil.js)
  // « no-cache » : on demande toujours au serveur si le fichier a changé
  e.respondWith(fetch(e.request, { cache: "no-cache" }).then((r) => {
    const copie = r.clone();
    caches.open(VERSION).then((c) => c.put(e.request, copie));
    return r;
  }).catch(() => caches.match(e.request)));
});
