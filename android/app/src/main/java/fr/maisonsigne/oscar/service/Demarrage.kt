package fr.maisonsigne.oscar.service

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.util.Log
import fr.maisonsigne.oscar.Oscar
import fr.maisonsigne.oscar.ui.MainActivity

/**
 * Lancement d'OSCAR au démarrage du téléphone (si le réglage est coché).
 * Android n'autorise une application à s'ouvrir seule que si elle peut s'afficher par-dessus les autres.
 */
class Demarrage : BroadcastReceiver() {
    override fun onReceive(contexte: Context, intent: Intent) {
        if (!Oscar.reglages.actuels.demarrageAuto) return
        Log.i("OSCAR", "Démarrage du téléphone : lancement d'OSCAR")
        contexte.startActivity(Intent(contexte, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }
}
