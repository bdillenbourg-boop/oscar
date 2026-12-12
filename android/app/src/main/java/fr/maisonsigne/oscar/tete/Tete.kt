package fr.maisonsigne.oscar.tete

import fr.maisonsigne.oscar.reglages.Reglages
import fr.maisonsigne.oscar.vision.Visage
import fr.maisonsigne.oscar.yeux.Humeur
import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.sign
import kotlin.random.Random

/** Ce que la tête commande : les yeux et le cou. */
interface Corps {
    fun regarder(x: Double, y: Double)
    fun changerHumeur(h: Humeur)
    fun cible(rotation: Double, inclinaison: Double, vitesse: Double)
    fun repos()
}

enum class Mode { SUIVI, RECHERCHE, VEILLE, GESTE }

enum class Geste(val etapes: List<Triple<Double, Double, Long>>) {
    OUI(listOf(Triple(0.0, 9.0, 180L), Triple(0.0, -7.0, 180L), Triple(0.0, 8.0, 180L), Triple(0.0, 0.0, 200L))),
    NON(listOf(Triple(16.0, 0.0, 200L), Triple(-16.0, 0.0, 220L), Triple(12.0, 0.0, 200L), Triple(0.0, 0.0, 200L))),
    GAUCHE(listOf(Triple(45.0, 0.0, 600L), Triple(45.0, 0.0, 900L), Triple(0.0, 0.0, 600L))),
    DROITE(listOf(Triple(-45.0, 0.0, 600L), Triple(-45.0, 0.0, 900L), Triple(0.0, 0.0, 600L))),
    HAUT(listOf(Triple(0.0, 15.0, 500L), Triple(0.0, 15.0, 900L), Triple(0.0, 0.0, 500L))),
    BAS(listOf(Triple(0.0, -25.0, 500L), Triple(0.0, -25.0, 900L), Triple(0.0, 0.0, 500L))),
    ETONNE(listOf(Triple(0.0, 8.0, 150L), Triple(0.0, 6.0, 600L), Triple(0.0, 0.0, 300L)));
}

/**
 * Comportement de la tête, repris de telephone/js/tete.js : suivre la personne, chercher,
 * s'endormir au bout d'une minute, faire des gestes.
 * Convention : rotation positive = OSCAR tourne vers SA gauche ; inclinaison positive = il lève la tête.
 * Temps en millisecondes (horloge monotone), fourni par l'appelant : la classe se teste sans Android.
 */
class Tete(
    private val corps: Corps,
    private val reglages: () -> Reglages,
    private val hasard: Random = Random.Default,
) {
    companion object {
        const val CHAMP_H = 70.0   // champ horizontal approximatif de la caméra frontale en paysage (deg)
        const val CHAMP_V = 52.0
        const val ABSENCE_RECHERCHE = 4_000L
        const val ABSENCE_VEILLE = 60_000L
        const val CALME_AVANT_VIE = 2_000L     // la tête doit être immobile depuis 2 s
        const val VIE_ROTATION = 4.0           // amplitude des petits mouvements, pour une ampleur de 1 (deg)
        const val VIE_INCLINAISON = 3.0
    }

    var rotation = 0.0; private set
    var inclinaison = -10.0; private set
    var mode = Mode.VEILLE; private set
    var onReveil: () -> Unit = {}
    var onEndormi: () -> Unit = {}

    private var dernierVisage = Long.MIN_VALUE / 2
    private var prochaineRecherche = 0L
    private var regardNeutreA = Long.MAX_VALUE

    // Petits mouvements de vie : un décalage lent, ajouté à la cible sans fausser le suivi
    private var vieR = 0.0
    private var vieI = 0.0
    private var dernierMouvementSuivi = 0L
    private var prochaineVie = 0L

    private class EnCours(val geste: Geste, var i: Int, var fin: Long, val baseR: Double, val baseI: Double, val modePrecedent: Mode)
    private var geste: EnCours? = null

    /** Appelé à chaque image analysée. */
    fun visage(v: Visage, maintenant: Long) {
        if (!v.present) return
        val etaitAbsent = maintenant - dernierVisage > 3000
        dernierVisage = maintenant
        if (mode == Mode.VEILLE) { mode = Mode.SUIVI; onReveil() }
        if (etaitAbsent && mode != Mode.GESTE) corps.changerHumeur(Humeur.CONTENT)
        if (mode == Mode.GESTE) return
        if (mode != Mode.SUIVI) dernierMouvementSuivi = maintenant   // pas de petit mouvement dès l'arrivée
        mode = Mode.SUIVI

        // Les yeux regardent la personne tout de suite ; la tête suit plus calmement
        corps.regarder(-v.x * 1.2, v.y * 1.1)

        val zoneMorte = 0.1
        val ex = if (abs(v.x) > zoneMorte) v.x else 0.0
        val ey = if (abs(v.y) > zoneMorte) v.y else 0.0
        if (ex == 0.0 && ey == 0.0) return
        val g = reglages().gainSuivi * 0.35
        // Personne à gauche dans l'image = à gauche d'OSCAR : il tourne vers sa gauche (rotation positive)
        rotation -= ex * (CHAMP_H / 2) * g
        inclinaison -= ey * (CHAMP_V / 2) * g * reglages().gainInclinaison
        dernierMouvementSuivi = maintenant
        envoyer(25 + hypot(ex, ey) * 60)
    }

    /** À appeler environ dix fois par seconde. */
    fun tic(maintenant: Long) {
        if (maintenant >= regardNeutreA) {
            regardNeutreA = Long.MAX_VALUE
            if (mode == Mode.RECHERCHE) corps.regarder(0.0, 0.0)
        }
        if (mode == Mode.GESTE) { jouerGeste(maintenant); return }
        val absence = maintenant - dernierVisage

        if (mode == Mode.SUIVI && absence > ABSENCE_RECHERCHE) {
            mode = Mode.RECHERCHE
            corps.changerHumeur(Humeur.CURIEUX)
            prochaineRecherche = 0
        }
        if (mode == Mode.SUIVI) vivre(maintenant)
        if (mode == Mode.RECHERCHE) {
            if (absence > ABSENCE_VEILLE) { endormir(); return }
            if (maintenant > prochaineRecherche) {
                // Regarder ailleurs, au hasard, comme quelqu'un qui jette un œil dans l'atelier
                val r = (hasard.nextDouble() * 2 - 1) * reglages().rotationMax * 0.8
                val i = -25 + hasard.nextDouble() * 25
                corps.regarder(sign(r - rotation) * 0.6, 0.0)
                rotation = r; inclinaison = i
                envoyer(18.0)
                prochaineRecherche = maintenant + 3500 + (hasard.nextDouble() * 4000).toLong()
                regardNeutreA = maintenant + 900
            }
        }
    }

    /** Pendant le suivi, quand la tête est immobile : un petit mouvement lent toutes les 3 à 7 s. */
    private fun vivre(maintenant: Long) {
        val ampleur = reglages().mouvementsVie.toDouble()
        if (ampleur < 0.05) {
            if (vieR != 0.0 || vieI != 0.0) { vieR = 0.0; vieI = 0.0; envoyer(10.0) }
            return
        }
        if (maintenant - dernierMouvementSuivi < CALME_AVANT_VIE) { prochaineVie = maxOf(prochaineVie, maintenant + 1000); return }
        if (maintenant < prochaineVie) return
        // Une fois sur trois, retour au centre ; sinon un nouveau petit décalage
        if (hasard.nextInt(3) == 0) { vieR = 0.0; vieI = 0.0 }
        else {
            vieR = (hasard.nextDouble() * 2 - 1) * VIE_ROTATION * ampleur
            vieI = (hasard.nextDouble() * 2 - 1) * VIE_INCLINAISON * ampleur
        }
        envoyer(8.0)
        prochaineVie = maintenant + 3000 + (hasard.nextDouble() * 4000).toLong()
    }

    fun endormir() {
        vieR = 0.0; vieI = 0.0
        mode = Mode.VEILLE
        geste = null
        corps.changerHumeur(Humeur.ENDORMI)
        corps.regarder(0.0, 0.4)
        corps.repos()
        onEndormi()
    }

    fun reveiller(maintenant: Long) {
        if (mode == Mode.VEILLE) mode = Mode.RECHERCHE
        dernierVisage = maintenant - 3500
        corps.changerHumeur(Humeur.NEUTRE)
        inclinaison = -5.0
        envoyer(30.0)
    }

    fun faireGeste(g: Geste, maintenant: Long) {
        val precedent = if (mode == Mode.GESTE) Mode.SUIVI else mode
        geste = EnCours(g, -1, 0, rotation, inclinaison, precedent)
        mode = Mode.GESTE
        jouerGeste(maintenant)
    }

    private fun jouerGeste(maintenant: Long) {
        val g = geste ?: run { mode = Mode.SUIVI; return }
        if (maintenant < g.fin) return
        g.i++
        if (g.i >= g.geste.etapes.size) {
            mode = if (g.modePrecedent == Mode.VEILLE) Mode.RECHERCHE else g.modePrecedent
            geste = null
            dernierMouvementSuivi = maintenant
            return
        }
        val (dr, di, duree) = g.geste.etapes[g.i]
        rotation = g.baseR + dr
        inclinaison = g.baseI + di
        envoyer(minOf(100.0, (hypot(dr, di) / (duree / 1000.0)) / 1.6 + 20), sansBorneSuivi = true)
        g.fin = maintenant + duree
    }

    private fun envoyer(vitesse: Double, sansBorneSuivi: Boolean = false) {
        val r = reglages()
        val rMax = if (sansBorneSuivi) 120.0 else r.rotationMax.toDouble()
        rotation = rotation.coerceIn(-rMax, rMax)
        inclinaison = inclinaison.coerceIn(r.inclinaisonMin.toDouble(), r.inclinaisonMax.toDouble())
        // Les petits mouvements ne s'ajoutent que pendant le suivi, dans les mêmes butées
        val vivant = mode == Mode.SUIVI
        val rr = if (vivant) (rotation + vieR).coerceIn(-rMax, rMax) else rotation
        val ii = if (vivant) (inclinaison + vieI).coerceIn(r.inclinaisonMin.toDouble(), r.inclinaisonMax.toDouble()) else inclinaison
        val sr = if (r.inverserRotation) -rr else rr
        val si = if (r.inverserInclinaison) -ii else ii
        corps.cible(sr, si, vitesse.coerceIn(5.0, 100.0))
    }
}
