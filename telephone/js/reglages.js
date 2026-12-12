// OSCAR · réglages conservés sur le téléphone (stockage local du navigateur)

const DEFAUTS = {
  cleApi: "",                    // clé API Claude (reste sur le téléphone)
  modele: "claude-opus-5-5",
  motEveil: "oscar",
  voix: "",                      // nom de la voix française choisie ("" = automatique)
  debitVoix: 1.05,
  masqueHaut: 70,                // bord haut du masque « lunettes », en % de la hauteur d'écran
  masqueBas: 84,                 // bord bas du masque
  afficherMasque: false,         // dessine la bande du masque (pour le calage)
  inverserRotation: false,
  inverserInclinaison: false,
  inverserRegard: false,         // si les yeux regardent du mauvais côté
  gainSuivi: 0.9,                // réactivité de la tête (0,3 à 2)
  rotationMax: 100,              // amplitude utilisée par le suivi (deg)
  inclinaisonMin: -45,
  inclinaisonMax: 8,
  simulation: false,             // sans ESP32 : tout est simulé à l'écran
};

const CLE = "oscar.reglages";

export const reglages = { ...DEFAUTS, ...JSON.parse(localStorage.getItem(CLE) || "{}") };

export function enregistrer(modifs) {
  Object.assign(reglages, modifs);
  localStorage.setItem(CLE, JSON.stringify(reglages));
}

export function reinitialiser() {
  localStorage.removeItem(CLE);
  Object.assign(reglages, DEFAUTS);
}
