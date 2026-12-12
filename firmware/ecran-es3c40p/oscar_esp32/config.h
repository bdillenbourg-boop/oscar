// ─────────────────────────────────────────────────────────────────────────────
//  OSCAR · réglages du programme ESP32 (carte ES3C40P)
//  Tout ce qui dépend du montage réel est regroupé ici.
//  Les valeurs marquées « À VÉRIFIER » doivent être contrôlées sur le matériel.
// ─────────────────────────────────────────────────────────────────────────────
#pragma once

// ── Bluetooth ───────────────────────────────────────────────────────────────
#define OSCAR_NOM_BLE        "OSCAR"
#define OSCAR_UUID_SERVICE   "6f5c0001-6f73-4361-b200-4f5343415231"
#define OSCAR_UUID_COMMANDE  "6f5c0002-6f73-4361-b200-4f5343415231"  // téléphone → ESP32
#define OSCAR_UUID_ETAT      "6f5c0003-6f73-4361-b200-4f5343415231"  // ESP32 → téléphone

// ── Bus des servos ST3215 (protocole Feetech STS) ───────────────────────────
// Liaison série vers la carte d'adaptation du bus servo (TX/RX TTL).
// À VÉRIFIER : broches libres du connecteur de l'ES3C40P (UART0 par défaut).
#define BUS_TX_PIN           43
#define BUS_RX_PIN           44
#define BUS_VITESSE          1000000   // 1 Mbit/s, valeur d'usine des ST3215
#define BUS_ECHO             false     // true si l'adaptateur renvoie l'écho de l'émission

#define SERVO_ID_ROTATION    1         // servo sous le plateau (pan)
#define SERVO_ID_INCLINAISON 2         // servo sur le bras droit de l'étrier (tilt)

// Position « zéro » de chaque servo (0 à 4095, 2048 = milieu de course).
// À VÉRIFIER : régler pour que le visage regarde droit devant, bien horizontal.
#define ROTATION_CENTRE      2048
#define INCLINAISON_CENTRE   2048

// Sens de rotation : +1 ou -1 selon le montage.
// Convention OSCAR : angle de rotation positif = OSCAR tourne vers SA gauche,
//                    angle d'inclinaison positif = OSCAR lève la tête.
#define ROTATION_SENS        (+1)
#define INCLINAISON_SENS     (+1)

// Butées logicielles, en degrés (les plans prévoient −60° à +10° en inclinaison).
#define ROTATION_MIN_DEG     (-120.0f)
#define ROTATION_MAX_DEG     (+120.0f)
#define INCLINAISON_MIN_DEG  (-60.0f)
#define INCLINAISON_MAX_DEG  (+10.0f)

// Mouvements
#define VITESSE_MAX_PAS_S    2400      // vitesse servo à 100 % (pas/s ; 4096 pas = 1 tour)
#define ACCELERATION         40        // unité : 100 pas/s² (0 = maximum)
#define POSE_REPOS_ROTATION  0.0f      // position de repos (deg)
#define POSE_REPOS_INCLIN    (-35.0f)  // tête baissée, « endormi »
#define DELAI_REPOS_MS       15000     // retour au repos si le téléphone se tait

// Sécurité thermique et électrique
#define TEMPERATURE_MAX_C    65        // au-delà, OSCAR relâche le couple
#define TENSION_MIN_V        6.0f      // en dessous, alerte affichée

// ── Écran ES3C40P (ST7796S 480 × 320, tactile FT6336U) ──────────────────────
#define LCD_SCLK   12
#define LCD_MOSI   11
#define LCD_MISO   13
#define LCD_CS     10
#define LCD_DC     46
#define LCD_RST    -1
#define LCD_BL     45
#define TOUCH_SDA  16
#define TOUCH_SCL  15
#define TOUCH_INT  17
#define TOUCH_RST  18
#define ECRAN_ROTATION 1               // 1 ou 3 selon le sens de pose dans la face

// Fuseau horaire pour l'horloge (Paris, heure d'été automatique)
#define FUSEAU "CET-1CEST,M3.5.0,M10.5.0/3"
