# Firmware de la carte écran ES3C40P

Programme de l'ESP32-S3 qui sert d'écran de contrôle et de pilote du cou d'OSCAR.

## Étape 1 · programme de test (à écrire)

Objectif : valider la carte avant le montage.

- affichage d'une mire et d'un texte sur l'écran ST7796S ;
- lecture du tactile FT6336U (coordonnées affichées à l'écran) ;
- ping des deux servos ST3215 par l'UART, lecture de leur position, petit mouvement de va-et-vient ;
- bip sur le haut-parleur au démarrage.

Outils prévus : PlatformIO (ou Arduino IDE), bibliothèques LovyanGFX ou TFT_eSPI pour l'écran, bibliothèque Waveshare SCServo pour les servos.

**Prérequis** : déposer dans `firmware/ecran-es3c40p/ressources/` le pack de démos officiel de l'ES3C40P téléchargé sur lcdwiki.com. Il contient le brochage exact dont le code a besoin.

## Étape 2 · firmware définitif

- serveur BLE recevant les consignes d'angle envoyées par le téléphone ;
- pilotage des deux servos avec butées logicielles et limitation de vitesse ;
- interface tactile : état de la connexion, angles, centrage, arrêt.
