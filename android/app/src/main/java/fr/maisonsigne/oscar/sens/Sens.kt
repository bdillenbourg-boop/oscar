package fr.maisonsigne.oscar.sens

import fr.maisonsigne.oscar.yeux.Yeux
import kotlin.math.exp
import kotlin.math.log10
import kotlin.math.min

/**
 * Réactions d'OSCAR aux bruits et à la lumière de l'atelier.
 * Reçoit le niveau sonore du micro ([Micro]) et la luminosité de la caméra ([fr.maisonsigne.oscar.vision.Suivi]),
 * compare chaque mesure à l'ambiance habituelle et fait réagir les yeux :
 *  - bruit soudain (planche qui tombe, coup de marteau) → sursaut ;
 *  - bruit continu (scie, aspirateur, compresseur)       → flamme agitée ;
 *  - lumière qui s'allume d'un coup                       → OSCAR cligne et plisse les yeux ;
 *  - lumière qui s'éteint d'un coup                       → sursaut ;
 *  - pénombre                                              → la lampe éclaire davantage.
 * Sans dépendance Android, testable sur ordinateur. Le temps est en millisecondes.
 */
class Sens(private val yeux: Yeux) {
    var reagirSons = true
        set(v) { field = v; if (!v) yeux.bruit = 0.0 }
    var reagirLumiere = true
        set(v) { field = v; if (!v) yeux.obscurite = 0.0 }

    private var fond = Double.NaN        // bruit de fond (dB), moyenne lente
    private var moyen = -60.0            // niveau sur une seconde environ (dB)
    private var dernierSon = -1L
    private var dernierSursaut = Long.MIN_VALUE / 2
    private var lumiereLente = Double.NaN
    private var derniereLumiere = -1L
    private var derniereReaction = Long.MIN_VALUE / 2

    /** [rms] : niveau efficace d'un bloc de micro (0 à 1), environ 10 fois par seconde. */
    @Synchronized fun son(rms: Double, t: Long) {
        val dt = if (dernierSon >= 0) min(1.0, (t - dernierSon) / 1000.0) else 0.1
        dernierSon = t
        if (!reagirSons) return
        // Ni sa propre voix (Gemini qui répond), ni celle de la personne qui parle à Gemini
        if (yeux.parle || yeux.ecoute) return
        val db = 20 * log10(rms + 1e-6)
        if (fond.isNaN()) fond = db
        val ecart = db - fond
        if (ecart > ECART_SURSAUT && db > PLANCHER_SURSAUT && t - dernierSursaut > PAUSE_SURSAUT) {
            dernierSursaut = t
            yeux.sursaut()
        }
        // Le fond suit lentement et monte moins vite qu'il ne descend : un bruit bref n'y est pas absorbé
        fond += (db - fond) * (1 - exp(-dt / if (ecart > 0) 10.0 else 3.0))
        moyen += (db - moyen) * (1 - exp(-dt / 1.2))
        yeux.bruit = ((moyen - BRUIT_MIN) / (BRUIT_MAX - BRUIT_MIN)).coerceIn(0.0, 1.0)
    }

    /** [l] : luminosité moyenne de l'image de la caméra (0 noir → 1 blanc), environ 2 fois par seconde. */
    @Synchronized fun lumiere(l: Double, t: Long) {
        val dt = if (derniereLumiere >= 0) min(2.0, (t - derniereLumiere) / 1000.0) else 0.5
        derniereLumiere = t
        if (!reagirLumiere) return
        if (lumiereLente.isNaN()) lumiereLente = l
        val ecart = l - lumiereLente
        val libre = t - derniereReaction > PAUSE_LUMIERE
        if (libre && ecart > ECART_LUMIERE) { derniereReaction = t; yeux.eblouir() }
        else if (libre && -ecart > ECART_LUMIERE) { derniereReaction = t; yeux.sursaut() }
        // La caméra corrige son exposition en quelques secondes : une moyenne lente sert de référence,
        // et la pénombre se juge sur la valeur réelle
        lumiereLente += (l - lumiereLente) * (1 - exp(-dt / 8.0))
        yeux.obscurite = ((SEUIL_PENOMBRE - l) / SEUIL_PENOMBRE).coerceIn(0.0, 1.0)
    }

    companion object {
        // Réglages fins, à ajuster sur place si OSCAR est trop ou pas assez sensible
        const val ECART_SURSAUT = 18.0      // dB au-dessus du bruit de fond
        const val PLANCHER_SURSAUT = -38.0  // dB minimum : un petit bruit dans un atelier silencieux ne compte pas
        const val PAUSE_SURSAUT = 4000L     // ms entre deux sursauts
        const val BRUIT_MIN = -45.0         // dB à partir duquel le bruit agite la flamme
        const val BRUIT_MAX = -18.0         // dB où l'agitation est maximale
        const val ECART_LUMIERE = 0.18      // variation soudaine de luminosité (0 à 1)
        const val SEUIL_PENOMBRE = 0.22     // en dessous, la lampe éclaire davantage
        const val PAUSE_LUMIERE = 5000L     // ms entre deux réactions à la lumière
    }
}
