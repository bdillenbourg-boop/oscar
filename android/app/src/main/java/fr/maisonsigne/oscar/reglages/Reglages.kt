package fr.maisonsigne.oscar.reglages

/** Réglages d'OSCAR, conservés dans le téléphone. */
data class Reglages(
    val modeGemini: Boolean = true,        // OSCAR au-dessus, Gemini en dessous de la bande
    val masqueHaut: Float = 70f,           // bord haut du masque « lunettes », en % de la hauteur d'écran
    val masqueBas: Float = 84f,            // bord bas du masque
    val afficherMasque: Boolean = false,   // dessine la bande (pour le calage)
    val inverserRotation: Boolean = false,
    val inverserInclinaison: Boolean = false,
    val inverserRegard: Boolean = false,
    val reagirSons: Boolean = true,        // sursaut aux bruits soudains, flamme agitée dans le bruit (micro)
    val reagirLumiere: Boolean = true,     // ébloui quand la lumière s'allume, lampe plus vive dans la pénombre (caméra)
    val gainSuivi: Float = 0.9f,           // réactivité de la tête (0,3 à 2)
    val gainInclinaison: Float = 1.6f,     // le suivi vertical est amplifié d'autant (0,5 à 3)
    val mouvementsVie: Float = 1f,         // ampleur des petits mouvements spontanés (0 = aucun, 2 = marqués)
    val rotationMax: Float = 100f,         // amplitude utilisée par le suivi (deg)
    val inclinaisonMin: Float = -45f,
    val inclinaisonMax: Float = 20f,
    val cameraActive: Boolean = true,
    val porteeLointaine: Boolean = true,   // analyse en 1920 × 1080, mode précis : visages jusqu'à 4 m environ
    val simulation: Boolean = false,       // sans ESP32 : tête virtuelle et journal des commandes
    val demarrageAuto: Boolean = false,    // lancer OSCAR au démarrage du téléphone
)
