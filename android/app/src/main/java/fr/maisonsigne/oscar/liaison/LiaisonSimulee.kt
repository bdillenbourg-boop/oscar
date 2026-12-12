package fr.maisonsigne.oscar.liaison

import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlin.math.abs
import kotlin.math.sign

/** Tête virtuelle qui obéit comme les vrais servos, sans ESP32. */
class LiaisonSimulee : Liaison() {
    data class TeteVirtuelle(val rotation: Double = 0.0, val inclinaison: Double = -35.0, val couple: Boolean = true)

    private val _tete = MutableStateFlow(TeteVirtuelle())
    val tete: StateFlow<TeteVirtuelle> = _tete
    private var cibleR = 0.0
    private var cibleI = -35.0
    private var vitesse = 30.0
    private var compteur = 0

    private val boucle = object : Runnable {
        override fun run() {
            avancer()
            if (++compteur % 10 == 0) {
                val t = _tete.value
                recevoir(String.format(java.util.Locale.ROOT, "S %.1f %.1f 12.1 31 %d", t.rotation, t.inclinaison, if (t.couple) 1 else 0))
            }
            fil.postDelayed(this, 50)
        }
    }

    override fun demarrer() {
        fil.removeCallbacks(boucle)
        fil.post(boucle)
        connexionEtablie()
    }

    override fun arreter() {
        fil.removeCallbacks(boucle)
        connexionPerdue(EtatLiaison.ARRETEE)
    }

    override fun ecrire(ligne: String, sansReponse: Boolean) {
        val a = ligne.split(" ")
        when (a[0]) {
            "T" -> {
                cibleR = (a.getOrNull(1)?.toDoubleOrNull() ?: cibleR).coerceIn(-120.0, 120.0)
                cibleI = (a.getOrNull(2)?.toDoubleOrNull() ?: cibleI).coerceIn(-60.0, 10.0)
                vitesse = a.getOrNull(3)?.toDoubleOrNull() ?: 50.0
            }
            "R" -> { cibleR = 0.0; cibleI = -35.0; vitesse = 15.0 }
            "X" -> _tete.value = _tete.value.copy(couple = a.getOrNull(1) == "1")
            "P" -> fil.postDelayed({ recevoir("P") }, 30)
        }
        fil.post { ecritureTerminee() }
    }

    private fun avancer() {
        val t = _tete.value
        if (!t.couple) return
        val pas = (2400 * vitesse / 100) * (360.0 / 4096) * 0.05   // degrés parcourus en 50 ms
        fun vers(v: Double, c: Double) = if (abs(c - v) <= pas) c else v + sign(c - v) * pas
        _tete.value = t.copy(rotation = vers(t.rotation, cibleR), inclinaison = vers(t.inclinaison, cibleI))
    }
}
