package fr.maisonsigne.oscar.liaison

import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

enum class EtatLiaison { ARRETEE, RECHERCHE, CONNEXION, CONNECTEE }

/**
 * Liaison avec l'ESP32 : file de commandes, fusion des cibles de position (seule la dernière compte)
 * et cadence limitée à 20 cibles par seconde. Tout se passe sur le fil principal.
 */
abstract class Liaison {
    protected val fil = Handler(Looper.getMainLooper())
    protected val _etat = MutableStateFlow(EtatLiaison.ARRETEE)
    val etat: StateFlow<EtatLiaison> = _etat
    val connectee get() = _etat.value == EtatLiaison.CONNECTEE

    /** Messages reçus de l'ESP32. */
    var onMessage: (Protocole.Message) -> Unit = {}
    /** Commandes envoyées (hors cibles de position), pour le journal. */
    var onCommande: (String) -> Unit = {}

    private val file = ArrayDeque<String>()
    private var cibleEnAttente: String? = null
    private var derniereCible = 0L
    protected var ecritureEnCours = false

    abstract fun demarrer()
    abstract fun arreter()

    /** Écrit une ligne ; l'implémentation appelle [ecritureTerminee] quand elle peut en recevoir une autre. */
    protected abstract fun ecrire(ligne: String, sansReponse: Boolean)

    fun cible(rotation: Double, inclinaison: Double, vitesse: Double) {
        cibleEnAttente = Protocole.cible(rotation, inclinaison, vitesse)
        pomper()
    }

    fun envoyer(ligne: String) {
        file.addLast(Protocole.propre(ligne))
        if (file.size > 50) file.removeFirst()
        pomper()
    }

    protected fun connexionEtablie() {
        _etat.value = EtatLiaison.CONNECTEE
        ecritureEnCours = false
        // L'ESP32 reçoit l'heure à chaque connexion
        file.addFirst(Protocole.heure(System.currentTimeMillis() / 1000))
        pomper()
    }

    protected fun connexionPerdue(etat: EtatLiaison) {
        _etat.value = etat
        ecritureEnCours = false
    }

    protected fun ecritureTerminee() {
        ecritureEnCours = false
        pomper()
    }

    protected fun recevoir(texte: String) {
        Protocole.decoderTout(texte).forEach { onMessage(it) }
    }

    private val relance = Runnable { pomper() }

    protected fun pomper() {
        if (ecritureEnCours || !connectee) return
        val ligne: String
        if (file.isNotEmpty()) {
            ligne = file.removeFirst()
        } else {
            val c = cibleEnAttente ?: return
            val attente = derniereCible + 50 - SystemClock.uptimeMillis()
            if (attente > 0) { fil.removeCallbacks(relance); fil.postDelayed(relance, attente); return }
            cibleEnAttente = null
            derniereCible = SystemClock.uptimeMillis()
            ligne = c
        }
        val estCible = ligne.startsWith("T ")
        if (!estCible) onCommande(ligne)
        ecritureEnCours = true
        ecrire(ligne, sansReponse = estCible)
    }
}
