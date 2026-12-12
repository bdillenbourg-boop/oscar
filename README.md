# O.S.C.A.R

**Outil de Suivi, de Commande et d'Aide au Rangement**

OSCAR est un robot compagnon d'atelier. Son visage est un Samsung Galaxy S23 Ultra qui affiche des yeux animés, suit la personne du regard, répond à la voix et commande les prises connectées de l'atelier. Il est perché sur un cou motorisé à deux axes, piloté par une petite carte à écran tactile.

Projet personnel, en cours de construction.

---

## Architecture (V1, tête fixe)

```
 ┌───────────────────────────────┐
 │  TÉLÉPHONE  S23 Ultra         │  visage animé, suivi du visage, voix (Gemini Live),
 │  application basée sur Orbit  │  commande des Shelly
 └───────────────┬───────────────┘
                 │ BLE
 ┌───────────────┴───────────────┐
 │  ÉCRAN DE CONTRÔLE  ES3C40P   │  ESP32-S3, écran 4" 320 × 480, tactile
 └───────────────┬───────────────┘
                 │ UART
 ┌───────────────┴───────────────┐
 │  ADAPTATEUR SERVOS Waveshare  │  bus série des servos
 └───────────────┬───────────────┘
                 │
 ┌───────────────┴───────────────┐
 │  COU : 2 servos ST3215 (12 V) │  panoramique + inclinaison
 └───────────────────────────────┘
```

L'application du téléphone part du projet open source **Orbit** de Mike Warren : [github.com/dinosaurmike/Orbit](https://github.com/dinosaurmike/Orbit).

## Contenu du dépôt

| Dossier | Contenu | État |
| --- | --- | --- |
| [`docs/`](docs/) | Matériel, câblage et principes de la V1 ; [logiciel V0.2](docs/logiciel.md) et [protocole BLE](docs/protocole.md) | à compléter |
| [`android/`](android/) | Application Android native du S23 Ultra : yeux au-dessus de la bande, Gemini en dessous pour la voix, suivi du visage hors ligne, cou en Bluetooth, simulation ([docs/android.md](docs/android.md)) | V1.0, essayée sur le S23 |
| [`telephone/`](telephone/) | Application web du S23 Ultra : yeux, suivi du visage, voix Gemini Live, prises Shelly, minuteurs et notes, mode simulation | V0.2, à essayer sur le téléphone |
| [`firmware/ecran-es3c40p/`](firmware/ecran-es3c40p/) | Programme de la carte écran : liaison BLE, pilotage des servos, affichage, relais Wi‑Fi des Shelly ([`oscar_esp32/`](firmware/ecran-es3c40p/oscar_esp32/)) | V0.2 compilée, à essayer sur la carte |
| [`tests/`](tests/) | Tests sur ordinateur (protocole, servos, Shelly, minuteurs) | à jour |
| [`v2-base-roulante/`](v2-base-roulante/) | Étude de la V2 : OSCAR sur une base roulante faite avec deux moteurs-roues de trottinette | étude |

## Feuille de route

1. Programme de test de la carte ES3C40P : écran, tactile, liaison série vers les servos.
2. Firmware définitif : ordres reçus du téléphone en BLE, pilotage des deux servos, interface de contrôle.
3. Adaptation de l'application Orbit sur le S23 Ultra (cou à servos à bus, commande des Shelly).
4. V2 : base roulante, navigation dans l'atelier, retour automatique à la base de recharge.

## Documents de référence

- Maquette 3D et notice de montage (artefact Claude privé) : « OSCAR · maquette 3D et notice »
- Plans de fabrication cotés (artefact Claude privé) : « OSCAR · plans de fabrication »
- Documentation de la carte écran : [manuel utilisateur ES3C40P (lcdwiki.com)](https://www.lcdwiki.com/res/ES3C40P/4.0inch_IPS_ESP32-S3_ES3C40P_User_Manual.pdf)
