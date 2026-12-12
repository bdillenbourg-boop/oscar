package fr.maisonsigne.oscar.vision

/**
 * Visage repéré dans l'image, en coordonnées normalisées :
 * x et y de −1 (gauche, haut) à 1 (droite, bas), taille = largeur du visage / largeur de l'image.
 */
data class Visage(val present: Boolean, val x: Double = 0.0, val y: Double = 0.0, val taille: Double = 0.0, val largeurPx: Int = 0) {
    companion object {
        val ABSENT = Visage(false)

        /**
         * Convertit un cadre (en pixels de l'image redressée) en position normalisée.
         * On vise les yeux (42 % de la hauteur du cadre), pas le centre du visage.
         */
        fun depuisCadre(gauche: Float, haut: Float, largeur: Float, hauteur: Float, largeurImage: Int, hauteurImage: Int): Visage {
            val x = ((gauche + largeur / 2) / largeurImage) * 2 - 1
            val y = ((haut + hauteur * 0.42f) / hauteurImage) * 2 - 1
            return Visage(true, x.toDouble().coerceIn(-1.0, 1.0), y.toDouble().coerceIn(-1.0, 1.0),
                (largeur / largeurImage).toDouble(), largeur.toInt())
        }
    }
}
