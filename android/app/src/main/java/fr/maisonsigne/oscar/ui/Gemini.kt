package fr.maisonsigne.oscar.ui

import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.util.Log

/** Ouvre Gemini (application de Google) en plein écran, sous la fenêtre des yeux d'OSCAR. */
object Gemini {
    private const val PAQUET = "com.google.android.apps.bard"

    fun ouvrir(contexte: Context): Boolean {
        val intentions = listOfNotNull(
            contexte.packageManager.getLaunchIntentForPackage(PAQUET),
            Intent(Intent.ACTION_ASSIST),
            Intent("android.intent.action.VOICE_ASSIST"),
        )
        for (i in intentions) {
            try {
                contexte.startActivity(i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                return true
            } catch (e: ActivityNotFoundException) {
                Log.w("OSCAR", "Impossible d'ouvrir ${i.action ?: i.`package`}")
            } catch (e: SecurityException) {
                Log.w("OSCAR", "Ouverture refusée", e)
            }
        }
        return false
    }
}
