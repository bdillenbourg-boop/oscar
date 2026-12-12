// Généré par outils/generer_appareils.py depuis outils/shelly_appareils.json : ne pas modifier à la main.
// Relevé : 2026-12-12, export Shelly Control. Aucun secret ici (clé cloud et Wi-Fi dans la page de réglages).
#pragma once
#include "maison.h"

namespace maison {

constexpr int NB_PIECES = 8;
constexpr const char* PIECES[NB_PIECES] = {"Séjour", "Cuisine", "Notre chambre", "Chambre Gabin", "Bureau", "Sous-sol", "Atelier", "Extérieur"};

// nom, pièce, type, id cloud à interroger, IP locale, id cloud propre, génération, composant,
// sur pile, commande à confirmer, capteur de référence de la pièce
constexpr int NB_APPAREILS = 42;
const Appareil APPAREILS[NB_APPAREILS] = {
  {"Passerelle 3", 0, appareil::PASSERELLE, "8cbfeaa69e20", "192.168.1.167", "8cbfeaa69e20", 3, 0, false, false, false},
  {"Jieldé", 0, appareil::RELAIS_MESURE, "80646fe1e46c", "192.168.1.132", "80646fe1e46c", 2, 0, false, false, false},
  {"Lampe Sam", 0, appareil::PRISE, "c82e1808da80", "192.168.1.2", "c82e1808da80", 2, 0, false, false, false},
  {"Ecl 1", 0, appareil::AMPOULE, "fcf5c4b265a8", "192.168.1.80", "fcf5c4b265a8", 1, 0, false, false, false},
  {"Radiateur salon", 0, appareil::RADIATEUR, "8cbfeaa69e20", "192.168.1.167", "8cbfeaa69e20_2201", 3, 2201, true, false, false},
  {"Radiateur entrée", 0, appareil::RADIATEUR, "8cbfeaa69e20", "192.168.1.167", "8cbfeaa69e20_2200", 3, 2200, true, false, false},
  {"Radiateur sam", 0, appareil::RADIATEUR, "8cbfeaa69e20", "192.168.1.167", "8cbfeaa69e20_2202", 3, 2202, true, false, false},
  {"Ecl 2", 0, appareil::AMPOULE, "fcf5c4b2d887", "192.168.1.60", "fcf5c4b2d887", 1, 0, false, false, false},
  {"Sonde volante", 0, appareil::THERMO, "e4b32331e674", "192.168.1.113", "e4b32331e674", 3, 0, true, false, false},
  {"H&t salon", 0, appareil::THERMO, "XB137192901146917", "", "XB137192901146917", 0, 0, true, false, true},
  {"Wall display", 1, appareil::ECRAN_MURAL, "02031aac9191", "", "02031aac9191", 2, 0, false, false, false},
  {"H&T Cuisine", 1, appareil::THERMO, "e4b32331e640", "192.168.1.61", "e4b32331e640", 3, 0, true, false, true},
  {"Plus Smoke Cuisine", 1, appareil::FUMEE, "209ba9d60338", "192.168.1.135", "209ba9d60338", 2, 0, true, false, false},
  {"Alarme", 1, appareil::ALARME, "02031aac9191", "", "02031aac9191_200", 2, 200, false, false, false},
  {"Radiateur dressing", 2, appareil::RADIATEUR, "8cbfeaa69e20", "192.168.1.167", "8cbfeaa69e20_2204", 3, 2204, true, false, false},
  {"Lumière dressing", 2, appareil::RELAIS_MESURE, "fcb467280060", "192.168.1.223", "fcb467280060", 2, 0, false, false, false},
  {"Radiateur chambre", 2, appareil::RADIATEUR, "8cbfeaa69e20", "192.168.1.167", "8cbfeaa69e20_2203", 3, 2203, true, false, false},
  {"Chambre", 2, appareil::AMPOULE, "0892724222e4", "192.168.1.182", "0892724222e4", 3, 0, false, false, false},
  {"H&T BT Chambre", 2, appareil::THERMO, "XB14224764100016", "", "XB14224764100016", 0, 0, true, false, true},
  {"Bouton dressing (4 touches)", 2, appareil::BOUTON, "XB137192910559753", "", "XB137192910559753", 0, 0, true, false, false},
  {"Passerelle étage", 3, appareil::PASSERELLE, "34cdb0786c54", "192.168.1.143", "34cdb0786c54", 3, 0, false, false, false},
  {"Radiateur Gabin", 3, appareil::RADIATEUR, "34cdb0786c54", "192.168.1.143", "34cdb0786c54_2200", 3, 2200, true, false, false},
  {"H&T BT Gabin", 3, appareil::THERMO, "XB137192906548386", "", "XB137192906548386", 0, 0, true, false, true},
  {"Plus Smoke Bureau", 4, appareil::FUMEE, "209ba9d50a4c", "192.168.1.15", "209ba9d50a4c", 2, 0, true, false, false},
  {"Radiateur bureau", 4, appareil::RADIATEUR, "34cdb0786c54", "192.168.1.143", "34cdb0786c54_2201", 3, 2201, true, false, false},
  {"H&T BT Bureau", 4, appareil::THERMO, "XB137192906618414", "", "XB137192906618414", 0, 0, true, false, true},
  {"ECL Sous sol", 5, appareil::RELAIS_MESURE, "d4d4da33eb94", "192.168.1.228", "d4d4da33eb94", 2, 0, false, false, false},
  {"Chaudière", 5, appareil::RELAIS, "30c9224c375c", "192.168.1.50", "30c9224c375c", 2, 0, false, true, false},
  {"H&T S.sol", 5, appareil::THERMO, "e4b32330a3e0", "192.168.1.31", "e4b32330a3e0", 3, 0, true, false, true},
  {"Détecteur Porte Jardin", 5, appareil::PORTE, "XB194372472043376", "", "XB194372472043376", 0, 0, true, false, false},
  {"BLU Button 1 escalier", 5, appareil::BOUTON, "XB137192906245128", "", "XB137192906245128", 0, 0, true, false, false},
  {"Interrupteur sous-sol (4 touches)", 5, appareil::BOUTON, "XB9592271703091", "", "XB9592271703091", 0, 0, true, false, false},
  {"Passerelle Atelier", 6, appareil::PASSERELLE, "34987a579854", "192.168.1.91", "34987a579854", 2, 0, false, false, false},
  {"Prise ECL", 6, appareil::PRISE, "e465b8b6b2e4", "192.168.1.139", "e465b8b6b2e4", 2, 0, false, false, false},
  {"Porte Garage", 6, appareil::RELAIS, "78ee4ccdd704", "192.168.1.26", "78ee4ccdd704", 2, 0, false, true, false},
  {"H&T BT Atelier", 6, appareil::THERMO, "XB137192907186832", "", "XB137192907186832", 0, 0, true, false, true},
  {"Détecteur Atelier", 6, appareil::PORTE, "XB194372471971425", "", "XB194372471971425", 0, 0, true, false, false},
  {"Interrupteur ECL (4 touches)", 6, appareil::BOUTON, "XB163492594861181", "", "XB163492594861181", 0, 0, true, false, false},
  {"Camera", 7, appareil::CAMERA, "d83eeba280c5", "192.168.1.134", "d83eeba280c5", 3, 0, false, false, false},
  {"Portail", 7, appareil::RELAIS, "30c9224c0c2c", "192.168.1.133", "30c9224c0c2c", 2, 0, false, true, false},
  {"Éclairage extérieur", 7, appareil::RELAIS_MESURE, "e86beaeacbe8", "192.168.1.122", "e86beaeacbe8", 2, 0, false, false, false},
  {"Weather Station", 7, appareil::METEO, "XB211299191713151", "", "XB211299191713151", 0, 0, true, false, true},
};

// Identifiants cloud distincts à interroger (les radiateurs passent par leur passerelle)
constexpr int NB_IDS_CLOUD = 34;
constexpr const char* IDS_CLOUD[NB_IDS_CLOUD] = {
  "02031aac9191",
  "0892724222e4",
  "209ba9d50a4c",
  "209ba9d60338",
  "30c9224c0c2c",
  "30c9224c375c",
  "34987a579854",
  "34cdb0786c54",
  "78ee4ccdd704",
  "80646fe1e46c",
  "8cbfeaa69e20",
  "XB137192901146917",
  "XB137192906245128",
  "XB137192906548386",
  "XB137192906618414",
  "XB137192907186832",
  "XB137192910559753",
  "XB14224764100016",
  "XB163492594861181",
  "XB194372471971425",
  "XB194372472043376",
  "XB211299191713151",
  "XB9592271703091",
  "c82e1808da80",
  "d4d4da33eb94",
  "d83eeba280c5",
  "e465b8b6b2e4",
  "e4b32330a3e0",
  "e4b32331e640",
  "e4b32331e674",
  "e86beaeacbe8",
  "fcb467280060",
  "fcf5c4b265a8",
  "fcf5c4b2d887"
};

}  // namespace maison
