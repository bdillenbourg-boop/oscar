# OSCAR · protocole entre le téléphone et l’ESP32

La liaison passe par le Bluetooth basse consommation. L’ESP32 se présente sous le nom **OSCAR** avec un service et deux caractéristiques :

| Rôle | UUID |
|---|---|
| Service | `6f5c0001-6f73-4361-b200-4f5343415231` |
| Commandes, du téléphone vers l’ESP32 (écriture) | `6f5c0002-6f73-4361-b200-4f5343415231` |
| État, de l’ESP32 vers le téléphone (notification) | `6f5c0003-6f73-4361-b200-4f5343415231` |

Chaque message est une courte ligne de texte en UTF‑8 : une lettre, puis les arguments séparés par des espaces. Une même écriture peut contenir plusieurs lignes séparées par un retour à la ligne.

## Du téléphone vers l’ESP32

| Commande | Exemple | Effet |
|---|---|---|
| `T rotation inclinaison vitesse` | `T 25.0 -12.5 60` | Cible de la tête en degrés, vitesse de 1 à 100 %. Rotation positive : OSCAR tourne vers sa gauche ; inclinaison positive : il lève la tête. L’ESP32 applique ses propres butées. |
| `R` | `R` | Position de repos (tête baissée, mouvement lent). |
| `X 0` ou `X 1` | `X 0` | Relâche ou remet le couple des servos. |
| `H horodatage` | `H 1797071885` | Met l’horloge à l’heure (secondes depuis 1970, UTC). |
| `M id restant total libellé` | `M 17 300 300 Colle à bois` | Crée ou met à jour un minuteur affiché sur l’écran de la face. |
| `K id` | `K 17` | Retire un minuteur. |
| `N texte` | `N Commander des vis M5` | Note épinglée sur l’écran (texte vide pour l’effacer). |
| `D texte` | `D C'est parti pour 5 minutes.` | Dernière phrase prononcée, affichée en bas de l’écran. |
| `E humeur` | `E content` | Humeur courante (réservé à un affichage futur). |
| `P` | `P` | Test de liaison : l’ESP32 répond `P`. |
| `Y réseau<tab>mot de passe` | `Y Atelier\tsecret` | Identifiants Wi‑Fi, séparés par une tabulation. L’ESP32 les garde en mémoire et se reconnecte à chaque démarrage. On peut aussi les saisir dans la page de réglages de l’ESP32 (portail « OSCAR-reglages » au premier démarrage, puis `http://oscar.local`). |
| `W id génération adresse canal action` | `W 3 2 192.168.1.41 0 on` | Commande d’une prise Shelly relayée par l’ESP32 sur le réseau local. Génération `1` ou `2` (Plus, Pro et suivantes), action `on`, `off`, `toggle` ou `etat`. |

## De l’ESP32 vers le téléphone

| Message | Exemple | Sens |
|---|---|---|
| `S rotation inclinaison tension température couple` | `S 24.8 -12.4 12.1 34 1` | État mesuré, deux fois par seconde. |
| `A id` | `A 17` | Minuteur arrêté d’un appui sur l’écran de la face. |
| `! temperature` | `! temperature` | Refus de remettre le couple : servos encore trop chauds. |
| `P` | `P` | Réponse au test de liaison. |
| `y ok adresse` ou `y err` | `y ok 192.168.1.30` | Connexion Wi‑Fi réussie (avec l’adresse de l’ESP32) ou échouée après 20 secondes. |
| `w id résultat` | `w 3 on` | Réponse à une commande `W` : `on`, `off`, `injoignable`, `pas de Wi-Fi` ou `occupé`. |
| `C n° clé=valeur … : nom` | `C 33 l=1 t=17.4 h=58 b=90 : H&T BT Atelier` | Appareil Shelly de la maison dont l’état a changé (au plus toutes les 5 s par appareil). `n°` : rang dans `appareils.h`. Clés : `l` en ligne (0/1), `t` température (°C), `h` humidité (%), `b` pile (%), `c` consigne (°C), `r` relais (0/1), `o` ouvert (0/1), `f` fumée (0/1). Le nom vient après « : ». |

## Pourquoi l’ESP32 relaie les prises

L’application est servie en HTTPS, et Chrome interdit à une page sécurisée d’appeler une adresse locale en HTTP comme celle d’une prise Shelly. L’ESP32, lui, est sur le Wi‑Fi de l’atelier : il reçoit l’ordre en Bluetooth, appelle l’API locale de la prise (`/relay/0?turn=on` en génération 1, `/rpc/Switch.Set?id=0&on=true` ensuite) et renvoie l’état réel. Aucun service extérieur n’intervient.

## Sécurités côté ESP32

Les butées de `config.h` s’appliquent à toute commande, quelle que soit sa provenance. Au‑delà de 65 °C sur un servo, le couple est relâché. Si le téléphone reste déconnecté plus de 15 secondes, OSCAR rejoint lentement sa position de repos.
