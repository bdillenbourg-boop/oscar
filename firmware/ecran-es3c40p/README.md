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

## Version V0.1 disponible

Le dossier [`oscar_esp32/`](oscar_esp32/) contient une première version du firmware de l'étape 2 : serveur BLE (protocole décrit dans [`docs/protocole.md`](../../docs/protocole.md)), pilotage des deux ST3215 avec butées et coupure thermique, écran de la face (heure, minuteurs, note), et console USB de mise en service (`scan`, `id`, `calage`, `couple`). Le brochage utilisé est celui des projets publics pour l'ES3C40P ; celui du port UART reste à confirmer dans `config.h`. Mode d'emploi : [`docs/logiciel.md`](../../docs/logiciel.md).
