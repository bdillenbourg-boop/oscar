package fr.maisonsigne.oscar.audio

import android.content.Context
import android.media.AudioManager
import android.media.AudioPlaybackConfiguration
import android.media.AudioRecordingConfiguration
import android.os.Handler
import android.os.Looper
import android.util.Log

/**
 * OSCAR n'écoute pas et ne parle pas lui-même : Gemini s'en charge.
 * Il observe seulement si une application enregistre (Gemini écoute) ou joue un son (Gemini répond),
 * pour animer les yeux en conséquence. Aucun son n'est capté par OSCAR.
 */
class ActiviteAudio(contexte: Context) {
    private val TAG = "OSCAR-Audio"
    private val audio = contexte.getSystemService(Context.AUDIO_SERVICE) as AudioManager
    private val fil = Handler(Looper.getMainLooper())
    var onEcoute: (Boolean) -> Unit = {}
    var onParle: (Boolean) -> Unit = {}

    private val enregistrement = object : AudioManager.AudioRecordingCallback() {
        override fun onRecordingConfigChanged(configs: MutableList<AudioRecordingConfiguration>) {
            Log.d(TAG, "Enregistrements actifs : ${configs.size}")
            onEcoute(configs.isNotEmpty())
        }
    }

    private val lecture = object : AudioManager.AudioPlaybackCallback() {
        override fun onPlaybackConfigChanged(configs: MutableList<AudioPlaybackConfiguration>) {
            val actives = configs.filter { it.audioAttributes.usage != android.media.AudioAttributes.USAGE_NOTIFICATION }
            Log.d(TAG, "Lectures : " + actives.joinToString { "usage=${it.audioAttributes.usage}" })
            onParle(actives.isNotEmpty())
        }
    }

    fun demarrer() {
        audio.registerAudioRecordingCallback(enregistrement, fil)
        audio.registerAudioPlaybackCallback(lecture, fil)
        onEcoute(audio.activeRecordingConfigurations.isNotEmpty())
    }

    fun arreter() {
        audio.unregisterAudioRecordingCallback(enregistrement)
        audio.unregisterAudioPlaybackCallback(lecture)
    }
}
