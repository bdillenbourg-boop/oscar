package fr.maisonsigne.oscar.liaison

import java.util.Locale

/**
 * Protocole texte entre le téléphone et l'ESP32 (voir docs/protocole.md).
 * Une commande = une ligne : une lettre, puis les arguments séparés par des espaces.
 */
object Protocole {
    const val UUID_SERVICE = "6f5c0001-6f73-4361-b200-4f5343415231"
    const val UUID_COMMANDE = "6f5c0002-6f73-4361-b200-4f5343415231"   // téléphone → ESP32 (écriture)
    const val UUID_ETAT = "6f5c0003-6f73-4361-b200-4f5343415231"       // ESP32 → téléphone (notification)
    const val NOM_BLE = "OSCAR"
    const val LONGUEUR_MAX = 190

    /** Cible de la tête en degrés ; vitesse de 1 à 100 %. */
    fun cible(rotation: Double, inclinaison: Double, vitesse: Double): String =
        String.format(Locale.ROOT, "T %.1f %.1f %d", rotation, inclinaison, vitesse.coerceIn(1.0, 100.0).let { Math.round(it) })

    fun repos() = "R"
    fun couple(actif: Boolean) = if (actif) "X 1" else "X 0"
    fun heure(secondesDepuis1970: Long) = "H $secondesDepuis1970"
    fun ping() = "P"
    fun humeur(nom: String) = propre("E $nom")
    fun dire(texte: String) = propre("D $texte")
    fun note(texte: String) = propre("N $texte")
    fun minuteur(id: Long, restant: Long, total: Long, libelle: String) = propre("M $id $restant $total $libelle")
    fun supprimerMinuteur(id: Long) = "K $id"

    /** Une ligne ne doit contenir ni retour à la ligne ni dépasser la taille d'une écriture BLE. */
    fun propre(ligne: String): String {
        val l = ligne.replace(Regex("[\\r\\n]+"), " ")
        return if (l.length <= LONGUEUR_MAX) l else l.substring(0, LONGUEUR_MAX)
    }

    /** Messages reçus de l'ESP32. */
    sealed interface Message {
        data class EtatServos(val rotation: Double, val inclinaison: Double, val tension: Double,
                              val temperature: Double, val couple: Boolean) : Message
        data class MinuteurArrete(val id: Long) : Message
        data class Alerte(val raison: String) : Message
        data object Pong : Message
        data class Inconnu(val ligne: String) : Message
    }

    fun decoder(ligneBrute: String): Message {
        val ligne = ligneBrute.trim()
        if (ligne.isEmpty()) return Message.Inconnu(ligneBrute)
        val m = ligne.split(Regex("\\s+"))
        return when (m[0]) {
            "S" -> {
                val v = m.drop(1).map { it.toDoubleOrNull() }
                if (v.size >= 5 && v.all { it != null })
                    Message.EtatServos(v[0]!!, v[1]!!, v[2]!!, v[3]!!, v[4]!! != 0.0)
                else Message.Inconnu(ligne)
            }
            "A" -> m.getOrNull(1)?.toLongOrNull()?.let { Message.MinuteurArrete(it) } ?: Message.Inconnu(ligne)
            "!" -> Message.Alerte(m.drop(1).joinToString(" "))
            "P" -> Message.Pong
            else -> Message.Inconnu(ligne)
        }
    }

    /** Une notification peut porter plusieurs lignes. */
    fun decoderTout(texte: String): List<Message> =
        texte.split('\n').filter { it.isNotBlank() }.map { decoder(it) }
}
