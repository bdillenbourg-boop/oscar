# OSCAR · logiciel V0.2 (téléphone et carte ES3C40P)

*MAISON SIGNÉ · Projet O.S.C.A.R · V0.2 du 12/12/2026*

OSCAR est un robot compagnon d’atelier. Son visage est un Samsung Galaxy S23 Ultra posé en paysage dans un berceau qui s’incline, monté sur un plateau qui tourne. Le dépôt contient tout le logiciel, en deux parties qui se parlent en Bluetooth.

**Le téléphone est le cerveau.** Une application web, ouverte dans Chrome en plein écran, dessine les yeux, repère les visages avec la caméra frontale, écoute et parle en français, gère les minuteurs et les notes, converse avec Gemini Live et commande les prises connectées Shelly. Elle décide des mouvements et les envoie à l’ESP32.

**L’ESP32 est le corps.** La carte ES3C40P (ESP32‑S3 avec écran tactile de 4 pouces) pilote les deux servos ST3215, surveille leur tension et leur température, applique les butées de sécurité et affiche l’atelier sur l’écran de la face : heure, minuteurs en cours, note épinglée et dernière phrase d’OSCAR.

```
oscar/
├── telephone/          application du S23 Ultra (HTML, CSS, JavaScript, sans compilation)
│   ├── index.html
│   ├── js/             yeux, suivi, tête, liaison, voix, éveil, gemini, outils, atelier, réglages
│   └── vosk/           écoute silencieuse du nom (bibliothèque et modèle français, licences)
├── firmware/ecran-es3c40p/oscar_esp32/  programme de la carte ES3C40P (Arduino)
│   ├── config.h        tous les réglages du montage : broches, identifiants, centres, butées
│   ├── oscar.cpp       programme principal
│   ├── sts.h           pilote des servos Feetech ST3215
│   ├── protocole.h     décodage des commandes
│   ├── shelly.h        requêtes vers les prises Shelly
│   └── ecran.h         affichage de la face
├── docs/protocole.md   format des messages Bluetooth
└── tests/              tests sur ordinateur
```

## Ce que sait faire OSCAR dans cette version

Ses **yeux** clignent, respirent, bougent par petites saccades et changent d’expression : neutre, content, curieux, concentré, surpris, triste, endormi, à l’écoute. Ils restent au‑dessus du masque « lunettes », dont la position se règle.

Le **suivi du visage** repère la personne la plus proche. Les yeux la regardent aussitôt, la tête la suit plus calmement. Sans personne pendant quatre secondes, OSCAR jette des coups d’œil dans l’atelier ; au bout d’une minute, il baisse la tête et s’endort. Il se réveille dès qu’un visage réapparaît.

L’**écoute de son nom est silencieuse** : le téléphone guette le mot « Oscar » lui-même, hors ligne, grâce à Vosk (modèle français libre de 46 Mo, téléchargé une seule fois au premier réveil). Android ne bipe donc plus en permanence : un seul bip, quand OSCAR commence à t’écouter. On dit « Oscar », on attend le bip et l’ouverture des yeux, puis on parle. Les autres modes restent proposés dans le réglage « Écoute ».

La **conversation vocale** démarre par son nom : « Oscar, mets un minuteur de dix minutes pour la colle. » Sans clé, OSCAR fonctionne **gratuitement et sans abonnement** : la reconnaissance et la voix sont celles du téléphone, et il comprend les demandes courantes de l’atelier : lancer, annuler ou consulter un minuteur, prendre, relire ou effacer une note, allumer, éteindre ou interroger une prise (ou « éteins tout »), donner l’heure et la date, faire oui ou non de la tête, regarder dans une direction, saluer. « Oscar, aide » rappelle ce qu’il sait faire. Pour une conversation libre, « Oscar, ouvre Gemini » passe la main à l’application Gemini du téléphone, gratuite avec un compte Google. OSCAR agit quand la phrase ne bouge plus pendant deux secondes, quatre si elle semble inachevée (« mets un minuteur de… ») ; ce délai se règle (« Silence avant d’agir »). Dans le réglage « Écoute », le mode « appui sur les yeux » supprime les bips d’Android ; si Chrome bloque l’ouverture, un grand bouton « Ouvrir Gemini » apparaît vingt secondes. En bas à gauche de l’écran, un témoin indique l’état du micro : vert quand OSCAR écoute (avec la dernière phrase entendue), doré quand il parle, orange quand Chrome n’a pas encore lancé l’écoute, rouge avec la raison en cas de problème.

Avec une clé Gemini, facultative, la conversation passe à **Gemini Live**, qui écoute et répond de vive voix, sans délai de transcription, et qu’on peut interrompre en parlant. Tant que l’échange continue, inutile de répéter son nom ; après une douzaine de secondes de silence, OSCAR referme le micro et attend à nouveau son nom. Gemini agit par des outils : minuteurs, notes, gestes, humeur et prises connectées. Sans clé, ou sans réseau, OSCAR comprend quand même les demandes simples : minuteurs, notes, heure, « allume l’aspirateur ».

Les **prises Shelly** se déclarent dans les réglages, une par ligne : `Aspirateur ; 192.168.1.41 ; 2 ; 0` (nom, adresse IP, génération 1 ou 2, canal). On dit ensuite « Oscar, allume l’aspirateur » ou « éteins la lumière de l’établi ». L’ordre part en Bluetooth vers l’ESP32, qui appelle la prise sur le Wi‑Fi de l’atelier et renvoie son état réel.

Les **outils d’atelier** sont les minuteurs et les notes. Ils sont conservés sur le téléphone et affichés sur l’écran de la face ; un appui sur un minuteur l’arrête.

## Mise en route de l’ESP32

1. Installer l’IDE Arduino, le paquet de cartes **esp32** d’Espressif, puis les bibliothèques **NimBLE‑Arduino** (version 2.x) et **LovyanGFX**.
2. Ouvrir `firmware/ecran-es3c40p/oscar_esp32/oscar_esp32.ino`. Choisir la carte « ESP32S3 Dev Module » avec Flash 16 Mo, PSRAM « OPI PSRAM » et « USB CDC On Boot » activé.
3. **Donner un identifiant à chaque servo.** Les ST3215 sortent tous d’usine avec l’identifiant 1. Brancher **uniquement** le servo d’inclinaison, téléverser le programme, ouvrir le moniteur série à 115 200 bauds et taper `scan`, puis `id 1 2`. Rebrancher ensuite les deux servos : `scan` doit trouver 1 et 2.
4. **Caler les centres.** Taper `calage` : les servos se relâchent. Placer la tête bien droite, face devant, relever les deux positions affichées et les reporter dans `config.h` (`ROTATION_CENTRE`, `INCLINAISON_CENTRE`). Téléverser à nouveau.
5. Vérifier dans `config.h` les broches du bus servo (`BUS_TX_PIN`, `BUS_RX_PIN`) selon le connecteur réellement utilisé sur l’ES3C40P et la carte d’adaptation du bus.

## Mise en route du téléphone

Chrome n’autorise la caméra, le micro et le Bluetooth que sur une page sécurisée. Il faut donc héberger le dossier `telephone/` en HTTPS. Le plus simple est GitHub Pages : on dépose le dossier dans un dépôt, on active Pages, et l’on obtient une adresse du type `https://…github.io/oscar/`.

Sur le S23 Ultra, ouvrir cette adresse dans **Chrome**, puis « Ajouter à l’écran d’accueil » pour lancer OSCAR en plein écran. Appuyer sur « Réveiller OSCAR », choisir **OSCAR** dans la liste Bluetooth et accepter caméra et micro.

Les réglages s’ouvrent par un appui long sur le coin haut gauche de l’écran (touche R sur ordinateur). On y trouve la clé Gemini, le modèle et la voix, les prises Shelly et le Wi‑Fi de l’atelier, le calage du masque, les inversions de sens, les gestes de test et un champ pour écrire à OSCAR sans parler.

La clé Gemini est facultative. Elle s’obtient sur Google AI Studio (aistudio.google.com, rubrique « Get API key »). Elle est conservée uniquement dans le téléphone et n’est envoyée qu’à Google. Comme elle se trouve dans une page web, il est prudent de la **restreindre** dans la console Google Cloud : restriction « Sites web » limitée à `bdillenbourg-boop.github.io/*` et restriction d’API limitée à « Generative Language API ». Le modèle par défaut est `gemini-4-live` ; la voix par défaut est Charon, grave et posée.

Pour les prises, saisir dans les réglages le nom et le mot de passe du Wi‑Fi de l’atelier puis « Envoyer à l’ESP32 » (réseau 2,4 GHz). L’ESP32 les garde en mémoire. Le bouton « Tester les prises » interroge chacune et affiche son état.

## Essayer sans matériel

Sur un ordinateur, depuis le dossier `telephone/` :

```bash
python3 -m http.server 8000
```

Ouvrir `http://localhost:8000` dans Chrome, cocher « Mode simulation » et réveiller OSCAR. La webcam sert de caméra frontale ; une tête virtuelle (vue de dessus et de côté) et une copie de l’écran de la face montrent ce que ferait le robot, avec le journal des commandes envoyées.

## Tests

```bash
node tests/test_telephone.mjs
```

```bash
g++ -std=c++17 -I firmware/ecran-es3c40p/oscar_esp32 tests/test_esp32.cpp -o test_esp32 && ./test_esp32
```

## À valider sur le matériel

Les points suivants n’ont pas encore pu être vérifiés sans les pièces réelles : les broches du bus servo sur l’ES3C40P et le besoin éventuel d’ignorer l’écho (`BUS_ECHO`) selon la carte d’adaptation ; le sens de rotation de chaque servo et les centres ; l’orientation de l’écran 4 pouces (`ECRAN_ROTATION`) ; la position du masque sur l’écran du S23 ; la réponse réelle des prises Shelly déclarées ; le comportement de Gemini Live dans le bruit d’un atelier ; enfin la portée du repérage des visages, conçu pour une personne à moins de deux mètres environ, alors qu’OSCAR est posé à deux mètres de hauteur.
