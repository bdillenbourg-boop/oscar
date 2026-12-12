package fr.maisonsigne.oscar.yeux

import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.min
import kotlin.math.sin
import kotlin.random.Random

/**
 * Forme et flamme des yeux par humeur.
 *  haut / bas : paupières (0 = ouvert, 1 = fermé)   pente : inclinaison de la paupière haute
 *  echelle : taille de la lampe   flamme : hauteur de la flamme   bleu : 0 orangée → 1 bleue
 *  vif : agitation de la flamme   asym : l'œil droit plus petit (curiosité)
 */
enum class Humeur(
    val haut: Double, val bas: Double, val pente: Double, val echelle: Double,
    val flamme: Double = 1.0, val bleu: Double = 0.0, val vif: Double = 1.0, val asym: Boolean = false,
) {
    NEUTRE(0.0, 0.0, 0.0, 1.0),
    CONTENT(0.0, 0.42, 0.0, 1.0, flamme = 1.2, vif = 1.2),
    CURIEUX(0.0, 0.0, 0.0, 1.1, flamme = 1.3, vif = 1.3, asym = true),
    CONCENTRE(0.3, 0.12, 0.25, 0.95, flamme = 0.8, bleu = 1.0, vif = 0.5),
    SURPRIS(0.0, 0.0, 0.0, 1.2, flamme = 1.8, vif = 2.2),
    TRISTE(0.3, 0.0, -0.35, 0.92, flamme = 0.5, vif = 0.6),
    ENDORMI(0.88, 0.0, 0.0, 1.0, flamme = 0.2, vif = 0.3),
    ECOUTE(0.0, 0.08, 0.0, 1.05, flamme = 1.0, bleu = 0.4, vif = 0.9);
}

/**
 * État animé des yeux « lampe à acétylène » : clignements, saccades, lissage du regard,
 * paupières, flamme, et réactions à l'atelier (bruits, lumière, voir [fr.maisonsigne.oscar.sens.Sens]).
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

    /** Ambiance de l'atelier, de 0 à 1, fournie par Sens depuis d'autres fils. */
    @Volatile var obscurite = 0.0
    @Volatile var bruit = 0.0
    @Volatile private var demandeSursaut = false
    @Volatile private var demandeEblouissement = false

    private var surprisJusqua = -1L

    val humeurVisible: Humeur get() = when {
        surprisJusqua >= 0 -> Humeur.SURPRIS
        ecoute && humeur != Humeur.ENDORMI -> Humeur.ECOUTE
        else -> humeur
    }

    var haut = 0.0; private set
    var bas = 0.0; private set
    var pente = 0.0; private set
    var echelle = 1.0; private set
    var flamme = 1.0; private set
    var bleu = 0.0; private set
    var vif = 1.0; private set
    var asym = false; private set
    var clignement = 0.0; private set
    var niveauVoix = 0.0; private set
    /** Poussée brève de la flamme après un sursaut. */
    var eclair = 0.0; private set
    /** Yeux plissés après un éblouissement ; retombe tout seul. */
    var plisse = 0.0; private set
    var obscuriteLisse = 0.0; private set
    var bruitLisse = 0.0; private set

    private var dernier = -1L
    private var prochainClignement = 2500L
    private var secondClignement = -1L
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

    /** Bruit soudain ou lumière coupée : la flamme s'emballe, OSCAR écarquille les yeux puis revient à son humeur. */
    fun sursaut() { demandeSursaut = true }

    /** Lumière allumée d'un coup : OSCAR cligne deux fois et plisse les yeux quelques secondes. */
    fun eblouir() { demandeEblouissement = true }

    fun avancer(t: Long, inverserRegard: Boolean = false) {
        if (!initialise) { initialise = true; prochainClignement = t + 2500; dernier = t }
        if (t < dernier) return
        val dt = min(0.05, (t - dernier) / 1000.0)
        dernier = t

        // Le sursaut passe par-dessus l'humeur sans la modifier : OSCAR endormi sursaute puis se rendort
        if (demandeSursaut) {
            demandeSursaut = false
            eclair = 1.0
            surprisJusqua = t + 1300
            prochainClignement = 0
        }
        if (surprisJusqua in 0..t) surprisJusqua = -1
        if (demandeEblouissement) {
            demandeEblouissement = false
            plisse = 1.0
            prochainClignement = 0
            secondClignement = t + 280
        }
        if (secondClignement in 0..t) { secondClignement = -1; prochainClignement = 0 }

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
        flamme += (visible.flamme - flamme) * kf
        bleu += (visible.bleu - bleu) * kf
        vif += (visible.vif - vif) * kf
        asym = visible.asym

        // Ambiance : lente, pour que la lampe change d'éclat en douceur
        val ka = 1 - exp(-dt * 1.5)
        obscuriteLisse += (obscurite.coerceIn(0.0, 1.0) - obscuriteLisse) * ka
        bruitLisse += (bruit.coerceIn(0.0, 1.0) - bruitLisse) * ka
        eclair *= exp(-dt * 2.5)
        plisse *= exp(-dt * 0.6)

        // Pendant que Gemini parle, une pulsation imite le niveau de la voix
        niveauVoix = if (parle) 0.5 + 0.5 * sin(t / 85.0) * sin(t / 230.0 + 1.3) else niveauVoix * (1 - kf)
    }

    private val plisseEffectif: Double get() = if (humeurVisible == Humeur.ENDORMI) 0.0 else plisse

    /** Paupière haute effective (humeur, éblouissement, clignement). Endormi, la lumière ne change rien. */
    val fermeHaut: Double get() = min(1.0, haut + plisseEffectif * 0.35 + clignement)
    val fermeBas: Double get() = min(0.6, bas + plisseEffectif * 0.25) * (1 - clignement)

    /** Hauteur de la flamme : humeur, pénombre (la lampe éclaire davantage), sursaut, voix. */
    val hauteurFlamme: Double get() =
        (flamme + obscuriteLisse * 0.5 + eclair * 0.8 + niveauVoix * 0.35 - plisseEffectif * 0.3).coerceIn(0.12, 2.2)

    /** Agitation de la flamme : humeur, bruit de l'atelier, sursaut. */
    val agitation: Double get() = vif + bruitLisse * 1.2 + eclair * 1.5

    /** Légère respiration, amplifiée pendant la parole et au sursaut. */
    fun respiration(t: Long) = 1 + sin(t / 900.0) * 0.012 + niveauVoix * 0.04 + eclair * 0.05
}
