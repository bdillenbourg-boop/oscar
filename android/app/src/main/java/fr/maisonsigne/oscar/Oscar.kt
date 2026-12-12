package fr.maisonsigne.oscar

import android.app.Application
import android.os.SystemClock
import fr.maisonsigne.oscar.liaison.EtatLiaison
import fr.maisonsigne.oscar.liaison.Liaison
import fr.maisonsigne.oscar.liaison.Protocole
import fr.maisonsigne.oscar.reglages.DepotReglages
import fr.maisonsigne.oscar.tete.Corps
import fr.maisonsigne.oscar.tete.Geste
import fr.maisonsigne.oscar.tete.Tete
import fr.maisonsigne.oscar.vision.Visage
import fr.maisonsigne.oscar.yeux.Humeur
import fr.maisonsigne.oscar.yeux.Yeux
import kotlinx.coroutines.flow.MutableStateFlow

/** État partagé entre le service (caméra, cou) et les vues (activité, fenêtre au-dessus de Gemini). */
class Oscar : Application() {
    override fun onCreate() {
        super.onCreate()
        instance = this
        reglages = DepotReglages(this)
    }

    companion object {
        lateinit var instance: Oscar; private set
        lateinit var reglages: DepotReglages; private set

        val yeux = Yeux()
        /** Réactions aux bruits et à la lumière de l'atelier. */
        val sens = fr.maisonsigne.oscar.sens.Sens(yeux)
        /** Liaison en service (Bluetooth ou simulée), fournie par le service. */
        var liaison: Liaison? = null
        val etatLiaison = MutableStateFlow(EtatLiaison.ARRETEE)
        val etatServos = MutableStateFlow<Protocole.Message.EtatServos?>(null)
        val visage = MutableStateFlow(Visage.ABSENT)
        val imagesParSeconde = MutableStateFlow(0f)
        val journal = MutableStateFlow<List<String>>(emptyList())
        val alerte = MutableStateFlow<String?>(null)
        /** L'activité est-elle à l'écran ? (sinon les yeux sont dessinés dans la fenêtre superposée) */
        val activiteVisible = MutableStateFlow(false)

        private val corps = object : Corps {
            override fun regarder(x: Double, y: Double) = yeux.regarder(x, y)
            override fun changerHumeur(h: Humeur) = yeux.changerHumeur(h)
            override fun cible(rotation: Double, inclinaison: Double, vitesse: Double) {
                liaison?.cible(rotation, inclinaison, vitesse)
            }
            override fun repos() { liaison?.envoyer(Protocole.repos()) }
        }
        val tete = Tete(corps, { reglages.actuels })

        fun maintenant() = SystemClock.uptimeMillis()
        fun geste(g: Geste) = tete.faireGeste(g, maintenant())

        fun noterCommande(ligne: String) {
            journal.value = (listOf(ligne) + journal.value).take(12)
        }
    }
}
