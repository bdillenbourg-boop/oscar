// OSCAR · cache de l'application pour qu'elle s'ouvre sans réseau.
const VERSION = "oscar-v0.2";
const FICHIERS = ["./", "index.html", "style.css", "manifest.webmanifest",
  "js/app.js", "js/reglages.js", "js/yeux.js", "js/suivi.js", "js/liaison.js",
  "js/tete.js", "js/atelier.js", "js/voix.js", "js/gemini.js", "js/outils.js"];

self.addEventListener("install", (e) => e.waitUntil(caches.open(VERSION).then((c) => c.addAll(FICHIERS))));
self.addEventListener("activate", (e) => e.waitUntil(
  caches.keys().then((cles) => Promise.all(cles.filter((k) => k !== VERSION).map((k) => caches.delete(k))))));

// Réseau d'abord (pour recevoir les mises à jour), cache en secours
self.addEventListener("fetch", (e) => {
  if (e.request.method !== "GET" || new URL(e.request.url).origin !== location.origin) return;
  e.respondWith(fetch(e.request).then((r) => {
    const copie = r.clone();
    caches.open(VERSION).then((c) => c.put(e.request, copie));
    return r;
  }).catch(() => caches.match(e.request)));
});
