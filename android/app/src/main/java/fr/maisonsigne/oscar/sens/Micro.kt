package fr.maisonsigne.oscar.sens

import android.annotation.SuppressLint
import android.media.AudioFormat
import android.media.AudioRecord
import android.media.MediaRecorder
import android.os.SystemClock
import android.util.Log
import kotlin.concurrent.thread
import kotlin.math.max
import kotlin.math.sqrt

/**
 * Mesure du niveau sonore de l'atelier, dix fois par seconde. Seul un niveau moyen est calculé :
 * aucun son n'est enregistré, transmis ni reconnu. Quand Gemini écoute, Android lui donne la priorité
 * et OSCAR ne reçoit plus que du silence, ce qui est voulu.
 */
class Micro(private val onNiveau: (rms: Double, t: Long) -> Unit) {
    private val TAG = "OSCAR-Micro"
    @Volatile private var actif = false
    private var fil: Thread? = null

    /** La permission RECORD_AUDIO doit avoir été accordée. */
    @SuppressLint("MissingPermission")
    fun demarrer() {
        if (actif) return
        actif = true
        fil = thread(name = "oscar-micro", isDaemon = true) {
            val frequence = 16000
            val bloc = frequence / 10
            val taille = max(AudioRecord.getMinBufferSize(frequence, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT), bloc * 2 * 2)
            val enreg = try {
                AudioRecord(MediaRecorder.AudioSource.MIC, frequence, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT, taille)
            } catch (e: Exception) { Log.w(TAG, "Micro indisponible", e); actif = false; return@thread }
            if (enreg.state != AudioRecord.STATE_INITIALIZED) { Log.w(TAG, "Micro non initialisé"); enreg.release(); actif = false; return@thread }
            val tampon = ShortArray(bloc)
            try {
                enreg.startRecording()
                Log.i(TAG, "Écoute du niveau sonore démarrée")
                while (actif) {
                    val n = enreg.read(tampon, 0, bloc)
                    if (n <= 0) { Thread.sleep(100); continue }
                    var s = 0.0
                    for (i in 0 until n) { val v = tampon[i] / 32768.0; s += v * v }
                    onNiveau(sqrt(s / n), SystemClock.uptimeMillis())
                }
            } catch (e: Exception) {
                Log.w(TAG, "Lecture du micro interrompue", e)
            } finally {
                try { enreg.stop() } catch (_: Exception) { }
                enreg.release()
            }
        }
    }

    fun arreter() {
        actif = false
        fil?.join(500)
        fil = null
    }
}
