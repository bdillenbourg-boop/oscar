# OSCAR · application Android

*Application native du S23 Ultra, dans le dossier [`android/`](../android/). Elle remplace l'application web sur le téléphone ; l'application web reste en place comme référence.*

## Le partage de l'écran

L'écran du S23 est partagé au niveau de la bande verte abîmée, couverte par le masque « lunettes » :

- **au-dessus de la bande**, OSCAR : les yeux animés, le suivi du visage avec la caméra frontale et le cou motorisé, piloté en Bluetooth par l'ESP32 ;
- **sous la bande**, Gemini, l'application de Google : c'est lui qui écoute, comprend et répond.

OSCAR ne capte aucun son et ne parle pas. Il observe seulement si une application utilise le micro (Gemini écoute : les yeux prennent l'air attentif et OSCAR se réveille s'il dormait) ou joue un son (Gemini répond : les yeux s'animent).

Pour se poser au-dessus de Gemini, OSCAR affiche ses yeux dans une fenêtre placée par-dessus les autres applications, qui couvre l'écran du haut jusqu'au bord bas du masque. Gemini, ouvert en plein écran dessous, reste visible et utilisable sous la bande. L'écran partagé d'Android n'a pas été retenu : en paysage, il coupe l'écran en deux moitiés gauche et droite.

Tout fonctionne sans internet du côté d'OSCAR : l'application ne demande même pas l'autorisation d'accéder au réseau. Le repérage des visages utilise le modèle ML Kit embarqué dans l'APK. Gemini, lui, a besoin du réseau.

## Installation

### Depuis GitHub

Chaque envoi sur le dépôt qui touche `android/` déclenche la compilation (onglet *Actions*, flux « Application Android »). L'APK de débogage se télécharge dans l'artefact `oscar-debug-apk`. Sur le téléphone, autoriser l'installation d'applications inconnues pour le navigateur ou le gestionnaire de fichiers utilisé, puis ouvrir l'APK.

### Depuis un ordinateur

Il faut un JDK 21 et le SDK Android (plateforme 37.2, build-tools 37). Avec `JAVA_HOME` et `ANDROID_HOME` définis :

```bash
cd android
./gradlew testDebugUnitTest assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Sous Windows, le pilote USB Samsung pour Android est nécessaire pour qu'`adb devices` voie le téléphone, et le débogage USB doit être activé dans les Options de développement.

### Premier lancement

1. Ouvrir OSCAR et accepter la caméra, les appareils à proximité (Bluetooth) et les notifications.
2. Faire un appui long dans le coin haut gauche pour ouvrir les réglages, puis toucher « Autoriser l'affichage par-dessus » et activer OSCAR dans la liste.
3. Revenir à OSCAR : il ouvre Gemini et se pose au-dessus. Le bouton « Parler à Gemini », sous la bande, fait de même à tout moment.

Une notification permanente indique qu'OSCAR veille : c'est le service qui garde la caméra et la liaison Bluetooth actives pendant que Gemini occupe l'écran.

### Fermer OSCAR

- Balayer OSCAR dans les applications récentes l'arrête complètement : yeux, caméra et Bluetooth.
- La notification « OSCAR veille sur l'atelier » propose aussi « Arrêter OSCAR » et « Réglages ».
- Le bouton « Arrêter OSCAR », en bas des réglages, fait de même.

La fenêtre des yeux ne s'affiche qu'en paysage, la position du robot. Quand on prend le téléphone en main et qu'il passe en portrait, elle disparaît et le téléphone s'utilise normalement ; elle revient dès qu'il repasse en paysage.

## Réglages

Ils s'ouvrent par un appui long dans le coin haut gauche, aussi bien en plein écran que dans la fenêtre posée au-dessus de Gemini. Ils restent dans le téléphone.

| Réglage | Rôle |
| --- | --- |
| Gemini sous la bande | Active le partage de l'écran ; sinon OSCAR occupe tout l'écran. |
| Bord haut et bord bas du masque | Position de la bande, en pourcentage de la hauteur de l'écran. Les yeux sont centrés au-dessus du bord haut ; Gemini reste visible sous le bord bas. |
| Montrer la bande du masque | Dessine la bande en doré pour le calage. |
| Inverser le regard, la rotation, l'inclinaison | Si les yeux ou la tête partent du mauvais côté. |
| Caméra active, portée lointaine | La portée lointaine analyse l'image en 1920 × 1080 en mode précis, pour repérer une personne à 3 ou 4 m. |
| Réactivité, rotation maximale, inclinaisons | Gain et butées du suivi (l'ESP32 applique en plus ses propres butées). |
| Simulation sans ESP32 | Affiche une tête virtuelle (vue de dessus et de côté) et le journal des commandes envoyées. |
| Gestes | Oui, non, gauche, droite, haut, bas, étonné, repos, réveil ; relâcher ou remettre le couple des servos. |
| Lancer OSCAR au démarrage du téléphone | Demande aussi l'autorisation d'affichage par-dessus les autres applis. |

Le diagnostic du suivi affiche la largeur du visage repéré, en pixels et en pourcentage de l'image, et le nombre d'analyses par seconde : c'est l'outil pour mesurer la portée réelle dans l'atelier.

## Comportement

- **Yeux** : clignements (parfois doubles), petites saccades, respiration, humeurs neutre, content, curieux, concentré, surpris, triste, endormi et à l'écoute ; le regard suit la personne aussitôt.
- **Tête** : elle suit la personne la plus proche, plus calmement que les yeux. Sans personne pendant quatre secondes, OSCAR jette des coups d'œil dans l'atelier ; au bout d'une minute, il baisse la tête et s'endort. Il se réveille dès qu'un visage réapparaît ou qu'on parle à Gemini.
- **Liaison** : OSCAR cherche l'ESP32 « OSCAR » par son service Bluetooth, s'y connecte, lui donne l'heure, puis lui envoie les cibles de la tête, vingt par seconde au plus (seule la dernière compte). Après une coupure, il se reconnecte tout seul. Le protocole est décrit dans [protocole.md](protocole.md) ; le firmware de l'ESP32 n'a pas changé.

## Ce qui a changé par rapport à l'application web

La voix est entièrement confiée à Gemini. L'application Android n'a donc ni écoute du nom (Vosk), ni synthèse vocale, ni compréhension locale des commandes. Les minuteurs, les notes et les prises Shelly passent eux aussi par Gemini et par ses propres outils (Horloge, Google Keep, Google Home). Gemini ne peut pas piloter le cou d'OSCAR ni afficher un minuteur sur l'écran de la face : l'écran de l'ESP32 n'affiche plus que l'heure.

## Limites connues et points à valider

- **Portée du suivi** : à 4 m, un visage n'occupe qu'environ 3 % de la largeur de l'image de la caméra frontale (une cinquantaine de pixels en 1920 × 1080). La détection est réglée pour ces petits visages, mais la portée réelle, l'éclairage de l'atelier et l'angle de vue depuis 2 m de haut restent à mesurer avec le diagnostic.
- **Sens des axes** : le côté vers lequel OSCAR tourne et l'orientation de l'image (caméra frontale à droite, écran en paysage inversé) sont à confirmer sur le matériel ; les inversions des réglages corrigent un sens erroné.
- **Réactions à Gemini** : Android ne dit pas quelle application enregistre ou joue un son. Les yeux réagissent donc à toute application qui utilise le micro ou le haut-parleur.
- **Fenêtre au-dessus de Gemini** : la barre d'état d'Android peut apparaître par-dessus le haut des yeux quand Gemini l'affiche.
- **Démarrage du téléphone** : si l'écran de verrouillage est protégé par un code, OSCAR s'ouvre derrière lui ; il faut déverrouiller une première fois.

## Yeux « lampe à acétylène » et réactions à l'atelier (version 1.1)

Les yeux sont deux lampes de mineur en laiton, avec une flamme derrière une grille de protection. La flamme suit l'humeur : vive quand OSCAR est content ou curieux, très haute quand il est surpris, bleue comme une flamme de chalumeau quand il se concentre, réduite à une veilleuse quand il dort.

OSCAR réagit aussi à ce qui se passe dans l'atelier :

- **bruit soudain** (planche qui tombe, coup de marteau) : il sursaute, la flamme s'emballe, puis il revient à son humeur ; endormi, il sursaute et se rendort ;
- **bruit continu** (scie, aspirateur, compresseur) : la flamme s'agite ;
- **lumière allumée d'un coup** : il cligne deux fois et plisse les yeux quelques secondes ;
- **lumière éteinte d'un coup** : il sursaute ;
- **pénombre** : la lampe éclaire davantage.

Le micro ne sert qu'à mesurer un niveau sonore moyen, dix fois par seconde : rien n'est enregistré, reconnu ni transmis. Il est ignoré pendant que Gemini écoute ou répond, et Android donne de toute façon la priorité du micro à Gemini. La luminosité est la moyenne de l'image de la caméra déjà utilisée pour le suivi. Les deux réactions se coupent dans les réglages (section Affichage). Les seuils se règlent dans `sens/Sens.kt`.

Android affiche en permanence le témoin vert du micro tant que la réaction aux bruits est active. Au démarrage automatique du téléphone, Android peut refuser le micro au service : il revient dès qu'on ouvre OSCAR une fois.

## Signature de l'APK

Depuis la version 1.1, l'APK est signé avec la clé `android/app/oscar-debug.keystore` conservée dans le dépôt : qu'il soit compilé par GitHub ou sur un ordinateur, il s'installe par-dessus la version précédente. Une seule fois, en passant de la version 1.0 à la 1.1, il faut désinstaller l'ancienne version (signée avec une autre clé) ; les réglages sont alors à refaire.
