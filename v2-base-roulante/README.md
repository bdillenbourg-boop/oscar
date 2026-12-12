# OSCAR V2 · base roulante

Étude en cours, rien n'est commandé.

La V2 ne remplace pas la V1 : elle la porte. La tête de la V1 (téléphone, cou à servos, écran ES3C40P) est posée telle quelle sur un corps roulant d'environ 70 cm de haut, qui se déplace dans l'atelier, vient à l'établi quand on l'appelle et retourne seul à sa base de recharge.

## Principes retenus

- **Corps** : squelette en tube carré habillé de tôle (aluminium 2 mm conseillé pour limiter le poids). Lot réalisé par Big.
- **Propulsion** : deux moteurs-roues à capteurs Hall récupérés sur deux trottinettes électriques, placés au centre, avec deux roulettes folles à l'avant et à l'arrière pour tourner sur place.
- **Variateurs** : deux ZS-X11H (jusqu'à 60 V, marche arrière possible).
- **Contrôleur de base** : un ESP32 qui pilote les variateurs et compte les impulsions des capteurs Hall (odométrie), relié au Raspberry Pi par USB.
- **Navigation** : Raspberry Pi 5 (8 Go) sous ROS 2, lidar Slamtec RPLIDAR C1.
- **Énergie** : réutilisation possible d'une batterie de trottinette (36 V nominal, 42 V en pleine charge) dans un coffret métallique, avec fusible et coupe-batterie. Les convertisseurs doivent alors accepter 48 V.
- **Sécurité** : arrêt d'urgence coupant les moteurs, pare-chocs, capteurs d'obstacles et capteurs de vide.
- **Recharge** : contacts à ressort sur une base fixe pour le retour automatique.

## Points ouverts

- marque, modèle, puissance des moteurs et état des batteries des deux trottinettes ;
- batterie réutilisable telle quelle ou non (certaines batteries ne délivrent du courant qu'après dialogue avec leur contrôleur) ;
- dimensions exactes du corps et emplacement de la tête ;
- plan de l'atelier : largeur des passages, seuils, marches, nature du sol ;
- emplacement de la base de recharge.

> Le document d'étude complet `Projet OSCAR V2.md` (nomenclature, budget, feuille de route) est à déposer dans ce dossier.
