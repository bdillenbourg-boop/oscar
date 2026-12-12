# Prompt pour Claude Code : application Android d'OSCAR

À coller dans Claude Code, lancé dans le dossier du dépôt `oscar` cloné sur l'ordinateur, avec le Samsung Galaxy S23 Ultra branché en USB (débogage USB activé).

---

Tu reprends le projet OSCAR, robot compagnon d'atelier. Le dépôt courant est https://github.com/bdillenbourg-boop/oscar. Lis d'abord `README.md`, `docs/logiciel.md`, `docs/protocole.md`, puis le code de `telephone/js/` (surtout `yeux.js`, `suivi.js`, `tete.js`, `voix.js`, `eveil.js`, `outils.js`, `atelier.js`, `liaison.js`) et `firmware/ecran-es3c40p/oscar_esp32/` (surtout `config.h` et `protocole.h`). L'application web actuelle sert de référence de comportement ; elle reste en place.

## Objectif

Créer dans `android/` une application Android native qui remplace l'application web sur le S23 Ultra et fonctionne **entièrement sans internet** : yeux animés, suivi du visage, écoute du nom « Oscar », compréhension des commandes vocales, réponse à voix haute, minuteurs et notes, **commande vocale des prises Shelly** en direct sur le Wi‑Fi local, et liaison Bluetooth avec l'ESP32 qui pilote les deux servos du cou.

## Matériel et contexte

- Samsung Galaxy S23 Ultra posé **en paysage**, caméra frontale **à droite**, perché à environ 2 m de haut dans l'atelier, branché en permanence.
- Carte ES3C40P (ESP32‑S3) dans la face : elle pilote les servos ST3215 (rotation et inclinaison) et affiche heure, minuteurs et notes sur son écran de 4 pouces. Son firmware existe déjà et ne doit pas changer, sauf nécessité argumentée.
- Liaison téléphone vers ESP32 : Bluetooth basse consommation, protocole texte décrit dans `docs/protocole.md` (service `6f5c0001-6f73-4361-b200-4f5343415231`, écriture `…0002…`, notifications `…0003…`). Commandes utiles : `T rotation inclinaison vitesse`, `R`, `X 0|1`, `H horodatage`, `M id restant total libellé`, `K id`, `N texte`, `D texte`, `P`. Messages reçus : `S …` (état des servos), `A id` (minuteur arrêté sur l'écran), `! temperature`.
- Prises Shelly : génération 1 (`/relay/<canal>?turn=on|off|toggle`, champ `ison`) et génération 2 et suivantes (`/rpc/Switch.Set?id=<canal>&on=true|false`, `/rpc/Switch.Toggle?id=<canal>`, `/rpc/Switch.GetStatus?id=<canal>`, champ `output`). L'application les appelle **directement en HTTP local** ; le relais par l'ESP32 (commandes `Y` et `W`) devient facultatif.

## Choix techniques demandés

- **Kotlin**, Jetpack Compose, minSdk 29 au moins, cible la dernière version stable d'Android. Projet Gradle complet avec wrapper, construisible en ligne de commande (`./gradlew assembleDebug`).
- **Yeux** : dessin sur Canvas Compose, en reprenant le comportement de `telephone/js/yeux.js` (clignements, saccades, respiration, humeurs : neutre, content, curieux, concentré, surpris, triste, endormi, à l'écoute ; regard qui suit la personne ; animation pendant la parole ; masque « lunettes » réglable). Plein écran immersif, écran toujours allumé, orientation paysage verrouillée.
- **Suivi du visage** : CameraX et ML Kit Face Detection **en version intégrée à l'application** (modèle embarqué, pas la version téléchargée par les services Google Play), pour fonctionner hors ligne. Reprendre la logique de `tete.js` : suivi, recherche quand personne n'est là, veille au bout d'une minute, gestes oui, non, gauche, droite, haut, bas, étonné. Vérifier la portée de détection pour une personne à 2 à 4 m sous un téléphone placé à 2 m de haut, et ajuster (résolution d'analyse, mode précis) si besoin.
- **Écoute** : Vosk pour Android (`com.alphacephei:vosk-android`, depuis Maven Central) avec le modèle français déjà présent dans `telephone/vosk/modele-fr.tar.gz` (vosk-model-small-fr-pguyot-0.3, licence CC BY-NC-SA 4.0, usage non commercial ; garder `LICENCE-modele.txt` et l'attribution). Écoute continue, **sans aucun bip**, dans un service au premier plan si nécessaire. Le nom « Oscar » déclenche l'écoute d'une demande ; « Oscar, allume l'aspirateur » d'une seule traite doit marcher. Mesure la fiabilité avec deux approches et garde la meilleure : vocabulaire complet du modèle, ou grammaire restreinte construite dynamiquement à partir des commandes connues et des noms des prises déclarées (en gardant `[unk]` pour éviter les fausses alertes).
- **Compréhension** : porter en Kotlin la compréhension locale de `telephone/js/outils.js` (méthode `local`) et `lireDuree` de `atelier.js`, avec leurs tests ; minuteurs (lancer, annuler, temps restant), notes (prendre, relire, effacer), prises (allumer, éteindre, basculer, état, « éteins tout »), heure, date, gestes, salutations, aide. Reprendre la tolérance aux transcriptions approximatives et la recherche des prises par mots utiles (« la lumière de l'établi » trouve « Lumière établi »).
- **Voix d'OSCAR** : `TextToSpeech` d'Android en français, hors ligne ; couper l'écoute pendant qu'il parle pour qu'il ne s'entende pas.
- **Shelly** : écran de réglage pour déclarer les prises (nom, adresse IP, génération, canal), bouton de test, et si possible découverte automatique sur le réseau local (NsdManager, services `_shelly._tcp` et `_http._tcp`). Autoriser le trafic HTTP en clair vers les adresses locales uniquement (`network_security_config`). Délais courts, état réel relu après chaque ordre, réponse vocale claire si une prise ne répond pas.
- **Bluetooth** : client BLE vers l'ESP32 « OSCAR », reconnexion automatique, envoi des cibles de tête à 20 Hz au plus, heure transmise à la connexion, minuteurs et notes synchronisés. Un **mode simulation** sans ESP32 affiche la tête virtuelle et le journal des commandes, comme l'application web.
- **Réglages** accessibles par un appui long dans le coin haut gauche : prises, mot d'éveil, sensibilité, masque, inversions de sens, gains et butées du suivi, voix et débit, simulation.
- **Démarrage** : l'application peut se lancer au démarrage du téléphone (option), et reste au premier plan.
- **Gemini** : pas dans cette version. Prévoir seulement une interface (`Cerveau`) pour brancher plus tard une conversation en ligne facultative.

## Méthode de travail

1. Vérifie l'environnement : JDK, SDK Android, `adb devices` (le S23 doit apparaître). S'il manque quelque chose, dis-moi précisément quoi installer.
2. Propose un plan court (structure des modules, bibliothèques et versions), puis avance par étapes, chacune installée et vérifiée sur le S23 avec `adb install` et `adb logcat` : (a) yeux en plein écran, (b) suivi du visage, (c) écoute de « Oscar » et compréhension avec réponses vocales, (d) prises Shelly, (e) Bluetooth ESP32 et simulation, (f) réglages et finitions.
3. Écris des tests unitaires pour la compréhension des phrases, la lecture des durées, le protocole et les URL Shelly. Fais-les passer avant chaque commit.
4. Après chaque étape qui marche sur le téléphone, commite sur une branche `android` avec un message clair en français, et pousse. Ne crée pas de pull request sans me le demander.
5. Ajoute la compilation de l'APK par GitHub Actions (`.github/workflows/android.yml`), qui publie l'APK de débogage en artefact, et un document `docs/android.md` : installation, réglages, commandes vocales reconnues, limites connues.

## Exigences

- Aucun secret dans le dépôt : ni mot de passe Wi‑Fi, ni clé. Les réglages restent dans le téléphone.
- Textes de l'interface et documentation en français soigné, avec la typographie française (espaces insécables avant « : ; ? ! », guillemets « »). N'utilise pas le tiret cadratin ni le tiret demi-cadratin pour introduire une incise.
- Rends compte honnêtement : ce qui a été vérifié sur le téléphone, ce qui ne l'a été qu'en test, ce qui reste à valider (notamment la portée du suivi du visage et la fiabilité de l'écoute dans le bruit de l'atelier).
