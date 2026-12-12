package fr.maisonsigne.oscar.reglages

import android.content.Context
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

/** Lecture et écriture des réglages dans les préférences de l'application (rien ne sort du téléphone). */
class DepotReglages(contexte: Context) {
    private val prefs = contexte.getSharedPreferences("oscar.reglages", Context.MODE_PRIVATE)
    private val _reglages = MutableStateFlow(lire())
    val reglages: StateFlow<Reglages> = _reglages
    val actuels: Reglages get() = _reglages.value

    private fun lire(): Reglages {
        val d = Reglages()
        return Reglages(
            modeGemini = prefs.getBoolean("modeGemini", d.modeGemini),
            masqueHaut = prefs.getFloat("masqueHaut", d.masqueHaut),
            masqueBas = prefs.getFloat("masqueBas", d.masqueBas),
            afficherMasque = prefs.getBoolean("afficherMasque", d.afficherMasque),
            inverserRotation = prefs.getBoolean("inverserRotation", d.inverserRotation),
            inverserInclinaison = prefs.getBoolean("inverserInclinaison", d.inverserInclinaison),
            inverserRegard = prefs.getBoolean("inverserRegard", d.inverserRegard),
            reagirSons = prefs.getBoolean("reagirSons", d.reagirSons),
            reagirLumiere = prefs.getBoolean("reagirLumiere", d.reagirLumiere),
            gainSuivi = prefs.getFloat("gainSuivi", d.gainSuivi),
            gainInclinaison = prefs.getFloat("gainInclinaison", d.gainInclinaison),
            mouvementsVie = prefs.getFloat("mouvementsVie", d.mouvementsVie),
            rotationMax = prefs.getFloat("rotationMax", d.rotationMax),
            inclinaisonMin = prefs.getFloat("inclinaisonMin", d.inclinaisonMin),
            inclinaisonMax = prefs.getFloat("inclinaisonMax", d.inclinaisonMax),
            cameraActive = prefs.getBoolean("cameraActive", d.cameraActive),
            porteeLointaine = prefs.getBoolean("porteeLointaine", d.porteeLointaine),
            simulation = prefs.getBoolean("simulation", d.simulation),
            demarrageAuto = prefs.getBoolean("demarrageAuto", d.demarrageAuto),
        )
    }

    fun modifier(f: (Reglages) -> Reglages) {
        val r = f(_reglages.value)
        prefs.edit()
            .putBoolean("modeGemini", r.modeGemini)
            .putFloat("masqueHaut", r.masqueHaut)
            .putFloat("masqueBas", r.masqueBas)
            .putBoolean("afficherMasque", r.afficherMasque)
            .putBoolean("inverserRotation", r.inverserRotation)
            .putBoolean("inverserInclinaison", r.inverserInclinaison)
            .putBoolean("inverserRegard", r.inverserRegard)
            .putBoolean("reagirSons", r.reagirSons)
            .putBoolean("reagirLumiere", r.reagirLumiere)
            .putFloat("gainSuivi", r.gainSuivi)
            .putFloat("gainInclinaison", r.gainInclinaison)
            .putFloat("mouvementsVie", r.mouvementsVie)
            .putFloat("rotationMax", r.rotationMax)
            .putFloat("inclinaisonMin", r.inclinaisonMin)
            .putFloat("inclinaisonMax", r.inclinaisonMax)
            .putBoolean("cameraActive", r.cameraActive)
            .putBoolean("porteeLointaine", r.porteeLointaine)
            .putBoolean("simulation", r.simulation)
            .putBoolean("demarrageAuto", r.demarrageAuto)
            .apply()
        _reglages.value = r
    }

    fun reinitialiser() = modifier { Reglages() }
}
