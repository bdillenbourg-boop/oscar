// OSCAR · réglages conservés sur le téléphone (stockage local du navigateur)

const DEFAUTS = {
  cleGemini: "",                 // clé API Gemini (reste sur le téléphone)
  modeleGemini: "gemini-4-live",
  voixGemini: "Charon",          // voix de Gemini (Charon, Puck, Kore, Fenrir, Aoede, Zephyr…)
  silenceFinConversation: 12,    // secondes de silence avant de refermer le micro
  prises: "",                    // une prise Shelly par ligne : Nom ; IP ; génération ; canal
  wifiReseau: "",                // Wi-Fi de l'atelier, transmis à l'ESP32 pour joindre les Shelly
  wifiMotDePasse: "",
  modeEcoute: "silencieux",
  patience: 2,
  motEveil: "oscar",
  voix: "",                      // voix de secours du téléphone (sans Gemini)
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
