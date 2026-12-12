package fr.maisonsigne.oscar.yeux

import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.min
import kotlin.math.sin
import kotlin.random.Random

/** Forme des paupières par humeur (reprise de telephone/js/yeux.js). */
enum class Humeur(val haut: Double, val bas: Double, val pente: Double, val echelle: Double, val asym: Boolean = false) {
    NEUTRE(0.0, 0.0, 0.0, 1.0),
    CONTENT(0.0, 0.45, 0.0, 1.0),
    CURIEUX(0.0, 0.0, 0.0, 1.12, asym = true),
    CONCENTRE(0.35, 0.15, 0.25, 0.95),
    SURPRIS(0.0, 0.0, 0.0, 1.25),
    TRISTE(0.3, 0.0, -0.35, 0.95),
    ENDORMI(0.88, 0.0, 0.0, 1.0),
    ECOUTE(0.0, 0.1, 0.0, 1.06);
}

/**
 * État animé des yeux : clignements, saccades, lissage du regard, forme des paupières.
 * Sans dépendance Android : la vue appelle [avancer] à chaque image puis lit les valeurs.
 * Le temps est en millisecondes, sur une horloge monotone.
 */
class Yeux(private val hasard: Random = Random.Default) {
    // Cible du regard, de −1 à 1
    private var cibleX = 0.0
    private var cibleY = 0.0
    var regardX = 0.0; private set
    var regardY = 0.0; private set

    /** Humeur demandée par le comportement (tête, réglages). */
    var humeur = Humeur.NEUTRE; private set
    /** Quelqu'un parle à Gemini : les yeux se font attentifs. */
    @Volatile var ecoute = false
    /** Gemini répond : les yeux « parlent ». */
    @Volatile var parle = false

    val humeurVisible: Humeur get() = if (ecoute && humeur != Humeur.ENDORMI) Humeur.ECOUTE else humeur

    var haut = 0.0; private set
    var bas = 0.0; private set
    var pente = 0.0; private set
    var echelle = 1.0; private set
    var asym = false; private set
    var clignement = 0.0; private set
    var niveauVoix = 0.0; private set

    private var dernier = -1L
    private var prochainClignement = 2500L
    private var debutClignement = -1L
    private var saccadeX = 0.0
    private var saccadeY = 0.0
    private var finSaccade = 0L
    private var initialise = false

    fun regarder(x: Double, y: Double) {
        cibleX = x.coerceIn(-1.0, 1.0)
        cibleY = y.coerceIn(-1.0, 1.0)
    }

    fun changerHumeur(h: Humeur) { humeur = h }
    fun cligner() { prochainClignement = 0 }

    fun avancer(t: Long, inverserRegard: Boolean = false) {
        if (!initialise) { initialise = true; prochainClignement = t + 2500; dernier = t }
        if (t < dernier) return
        val dt = min(0.05, (t - dernier) / 1000.0)
        dernier = t
        val visible = humeurVisible

        // Clignement automatique ; parfois double
        if (t > prochainClignement && visible != Humeur.ENDORMI) {
            debutClignement = t
            prochainClignement = t + 2200 + (hasard.nextDouble() * 4200).toLong()
            if (hasard.nextDouble() < 0.15) prochainClignement = t + 260
        }
        val c = if (debutClignement >= 0) (t - debutClignement) / 160.0 else 2.0
        clignement = if (c < 1) sin(c * PI) else 0.0

        // Petites saccades : l'œil n'est jamais figé
        if (t > finSaccade) {
            saccadeX = (hasard.nextDouble() - 0.5) * 0.08
            saccadeY = (hasard.nextDouble() - 0.5) * 0.06
            finSaccade = t + 600 + (hasard.nextDouble() * 1800).toLong()
        }

        val k = 1 - exp(-dt * 14)
        val sens = if (inverserRegard) -1 else 1
        regardX += (sens * cibleX + saccadeX - regardX) * k
        regardY += (cibleY + saccadeY - regardY) * k

        val kf = 1 - exp(-dt * 8)
        haut += (visible.haut - haut) * kf
        bas += (visible.bas - bas) * kf
        pente += (visible.pente - pente) * kf
        echelle += (visible.echelle - echelle) * kf
        asym = visible.asym

        // Pendant que Gemini parle, une pulsation imite le niveau de la voix
        niveauVoix = if (parle) 0.5 + 0.5 * sin(t / 85.0) * sin(t / 230.0 + 1.3) else niveauVoix * (1 - kf)
    }

    /** Légère respiration, amplifiée pendant la parole. */
    fun respiration(t: Long) = 1 + sin(t / 900.0) * 0.012 + niveauVoix * 0.06
}
