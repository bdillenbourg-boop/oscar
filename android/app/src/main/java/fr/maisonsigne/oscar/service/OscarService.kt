package fr.maisonsigne.oscar.service

import android.Manifest
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.graphics.PixelFormat
import android.os.Build
import android.provider.Settings
import android.util.Log
import android.view.Gravity
import android.view.WindowManager
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.unit.dp
import androidx.core.app.NotificationCompat
import androidx.core.app.ServiceCompat
import androidx.core.content.ContextCompat
import androidx.lifecycle.LifecycleService
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.savedstate.SavedStateRegistry
import androidx.savedstate.SavedStateRegistryController
import androidx.savedstate.SavedStateRegistryOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner
import fr.maisonsigne.oscar.Oscar
import fr.maisonsigne.oscar.R
import fr.maisonsigne.oscar.audio.ActiviteAudio
import fr.maisonsigne.oscar.liaison.EtatLiaison
import fr.maisonsigne.oscar.liaison.Liaison
import fr.maisonsigne.oscar.liaison.LiaisonBle
import fr.maisonsigne.oscar.liaison.LiaisonSimulee
import fr.maisonsigne.oscar.liaison.Protocole
import fr.maisonsigne.oscar.reglages.Reglages
import fr.maisonsigne.oscar.sens.Micro
import fr.maisonsigne.oscar.tete.Mode
import fr.maisonsigne.oscar.ui.MainActivity
import fr.maisonsigne.oscar.ui.VueYeux
import fr.maisonsigne.oscar.vision.Suivi
import fr.maisonsigne.oscar.yeux.Humeur
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

/**
 * Service au premier plan : il garde la caméra, le comportement de la tête et la liaison avec l'ESP32
 * actifs pendant que Gemini occupe l'écran, et pose la fenêtre des yeux au-dessus de la bande.
 */
class OscarService : LifecycleService(), SavedStateRegistryOwner {
    private val TAG = "OSCAR-Service"
    private val controleur = SavedStateRegistryController.create(this)
    override val savedStateRegistry: SavedStateRegistry get() = controleur.savedStateRegistry

    private var suivi: Suivi? = null
    private var audio: ActiviteAudio? = null
    private var micro: Micro? = null
    private var fenetre: ComposeView? = null
    private var hauteurFenetre = 0

    override fun onCreate() {
        controleur.performAttach()
        controleur.performRestore(null)
        super.onCreate()
        paysage.value = resources.configuration.orientation == android.content.res.Configuration.ORIENTATION_LANDSCAPE
        passerAuPremierPlan()

        // Comportement de la tête, dix fois par seconde
        lifecycleScope.launch { while (isActive) { Oscar.tete.tic(Oscar.maintenant()); delay(100) } }

        // L'écran du corps (ESP32) suit l'humeur : rythme du cœur, rouages, sommeil
        lifecycleScope.launch {
            var envoyee: Humeur? = null
            var connecte = false
            while (isActive) {
                val h = Oscar.yeux.humeurVisible
                val c = Oscar.etatLiaison.value == EtatLiaison.CONNECTEE
                if (c && (h != envoyee || !connecte)) {
                    Oscar.liaison?.envoyer(Protocole.humeur(h.name.lowercase()))
                    envoyee = h
                }
                connecte = c
                delay(250)
            }
        }

        // Journal de contrôle du suivi, toutes les deux secondes (adb logcat -s OSCAR-Service)
        lifecycleScope.launch {
            while (isActive) {
                delay(2000)
                val v = Oscar.visage.value
                Log.i(TAG, "mode=${Oscar.tete.mode} visage=${if (v.present) "x=%.2f y=%.2f %d px (%.1f %%)".format(v.x, v.y, v.largeurPx, v.taille * 100) else "aucun"} " +
                    "analyses/s=%.1f rotation=%.1f inclinaison=%.1f liaison=${Oscar.etatLiaison.value} humeur=${Oscar.yeux.humeurVisible}"
                        .format(Oscar.imagesParSeconde.value, Oscar.tete.rotation, Oscar.tete.inclinaison))
            }
        }

        // Liaison Bluetooth ou simulée, selon le réglage
        lifecycleScope.launch {
            Oscar.reglages.reglages.map { it.simulation }.distinctUntilChanged().collect { changerLiaison(it) }
        }

        // Caméra et repérage des visages
        lifecycleScope.launch {
            Oscar.reglages.reglages.map { it.cameraActive to it.porteeLointaine }.distinctUntilChanged().collect { (active, loin) ->
                suivi?.arreter(); suivi = null
                if (active && autorise(Manifest.permission.CAMERA)) {
                    suivi = Suivi(this@OscarService, this@OscarService).apply {
                        onVisage = { v -> Oscar.visage.value = v; Oscar.tete.visage(v, Oscar.maintenant()) }
                        onCadence = { Oscar.imagesParSeconde.value = it }
                        onLumiere = { l, t -> Oscar.sens.lumiere(l, t) }
                        demarrer(loin)
                    }
                }
            }
        }

        // Réactions aux bruits et à la lumière, selon les réglages
        lifecycleScope.launch {
            Oscar.reglages.reglages.map { it.reagirSons to it.reagirLumiere }.distinctUntilChanged().collect { (sons, lumiere) ->
                Oscar.sens.reagirSons = sons
                Oscar.sens.reagirLumiere = lumiere
                micro?.arreter(); micro = null
                if (sons && autorise(Manifest.permission.RECORD_AUDIO)) {
                    passerAuPremierPlan()   // le service doit être déclaré « micro » pour écouter en arrière-plan
                    micro = Micro { rms, t -> Oscar.sens.son(rms, t) }.apply { demarrer() }
                }
            }
        }

        // Gemini écoute ou parle : les yeux réagissent, et OSCAR se réveille s'il dormait
        audio = ActiviteAudio(this).apply {
            onEcoute = { oui ->
                Oscar.yeux.ecoute = oui
                if (oui && Oscar.tete.mode == Mode.VEILLE) Oscar.tete.reveiller(Oscar.maintenant())
            }
            onParle = { oui -> Oscar.yeux.parle = oui }
            demarrer()
        }

        // Fenêtre des yeux au-dessus de Gemini, quand l'activité n'est pas à l'écran
        lifecycleScope.launch {
            // Seulement en paysage, la position du robot : en portrait, le téléphone tenu en main redevient normal
            combine(Oscar.reglages.reglages, Oscar.activiteVisible, paysage) { r, visible, p -> Triple(r.modeGemini && !visible && p, r.masqueBas, r) }
                .collect { (montrer, _, r) -> if (montrer) poserFenetre(r) else retirerFenetre() }
        }
    }

    private val paysage = kotlinx.coroutines.flow.MutableStateFlow(true)

    override fun onConfigurationChanged(newConfig: android.content.res.Configuration) {
        super.onConfigurationChanged(newConfig)
        retirerFenetre()   // la hauteur de l'écran a changé : la fenêtre sera reposée si besoin
        paysage.value = newConfig.orientation == android.content.res.Configuration.ORIENTATION_LANDSCAPE
        if (paysage.value && Oscar.reglages.actuels.modeGemini && !Oscar.activiteVisible.value) poserFenetre(Oscar.reglages.actuels)
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        super.onStartCommand(intent, flags, startId)
        if (intent?.action == ACTION_ARRETER) { arreterTout(); return START_NOT_STICKY }
        passerAuPremierPlan()
        return START_STICKY
    }

    private fun autorise(p: String) = ContextCompat.checkSelfPermission(this, p) == PackageManager.PERMISSION_GRANTED

    private fun passerAuPremierPlan() {
        val canal = "oscar"
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(NotificationChannel(canal, "OSCAR actif", NotificationManager.IMPORTANCE_LOW))
        val ouvrir = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        val reglages = PendingIntent.getActivity(this, 1,
            Intent(this, MainActivity::class.java).putExtra(MainActivity.EXTRA_REGLAGES, true).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
        val arreter = PendingIntent.getService(this, 2, Intent(this, OscarService::class.java).setAction(ACTION_ARRETER), PendingIntent.FLAG_IMMUTABLE)
        val notif: Notification = NotificationCompat.Builder(this, canal)
            .setSmallIcon(R.drawable.ic_oscar)
            .setContentTitle("OSCAR veille sur l'atelier")
            .setContentText("Yeux, suivi du visage et cou actifs")
            .setOngoing(true)
            .setContentIntent(ouvrir)
            .addAction(0, "Arrêter OSCAR", arreter)
            .addAction(0, "Réglages", reglages)
            .build()
        var types = ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE
        if (Oscar.reglages.actuels.cameraActive && autorise(Manifest.permission.CAMERA)) types = types or ServiceInfo.FOREGROUND_SERVICE_TYPE_CAMERA
        val avecMicro = Oscar.reglages.actuels.reagirSons && autorise(Manifest.permission.RECORD_AUDIO)
        if (avecMicro) types = types or ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE
        try {
            ServiceCompat.startForeground(this, 1, notif, types)
        } catch (e: Exception) {
            // Démarré sans être au premier plan (au démarrage du téléphone, par exemple) : Android refuse
            // la caméra et le micro. On essaie sans le micro, puis on garde au moins le cou.
            Log.w(TAG, "Premier plan refusé avec les types $types", e)
            try {
                ServiceCompat.startForeground(this, 1, notif, types and ServiceInfo.FOREGROUND_SERVICE_TYPE_MICROPHONE.inv())
            } catch (e2: Exception) {
                ServiceCompat.startForeground(this, 1, notif, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
            }
        }
    }

    private fun changerLiaison(simulation: Boolean) {
        Oscar.liaison?.arreter()
        val l: Liaison = if (simulation) LiaisonSimulee() else LiaisonBle(this)
        l.onCommande = { Oscar.noterCommande(it) }
        l.onMessage = { m ->
            when (m) {
                is Protocole.Message.EtatServos -> Oscar.etatServos.value = m
                is Protocole.Message.Alerte -> { Oscar.alerte.value = m.raison; Oscar.yeux.changerHumeur(Humeur.TRISTE) }
                else -> Log.d(TAG, "Reçu : $m")
            }
        }
        Oscar.liaison = l
        lifecycleScope.launch { l.etat.collect { Oscar.etatLiaison.value = it } }
        if (simulation || autoriseBluetooth()) l.demarrer() else Log.w(TAG, "Bluetooth non autorisé")
    }

    private fun autoriseBluetooth() =
        if (Build.VERSION.SDK_INT >= 31) autorise(Manifest.permission.BLUETOOTH_CONNECT) && autorise(Manifest.permission.BLUETOOTH_SCAN)
        else autorise(Manifest.permission.ACCESS_FINE_LOCATION)

    private fun hauteurEcran(): Int {
        val wm = getSystemService(WindowManager::class.java)
        return if (Build.VERSION.SDK_INT >= 30) wm.maximumWindowMetrics.bounds.height()
        else { val p = android.graphics.Point(); @Suppress("DEPRECATION") wm.defaultDisplay.getRealSize(p); p.y }
    }

    private fun poserFenetre(r: Reglages) {
        if (!Settings.canDrawOverlays(this)) { Log.w(TAG, "Superposition non autorisée"); return }
        val wm = getSystemService(WindowManager::class.java)
        val hEcran = hauteurEcran()
        val h = (hEcran * r.masqueBas / 100f).toInt()
        if (fenetre != null && h == hauteurFenetre) return
        retirerFenetre()
        hauteurFenetre = h
        val params = WindowManager.LayoutParams(
            WindowManager.LayoutParams.MATCH_PARENT, h,
            WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or
                WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN or
                WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON,
            PixelFormat.OPAQUE,
        ).apply {
            gravity = Gravity.TOP
            if (Build.VERSION.SDK_INT >= 28) layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
        }
        val vue = ComposeView(this).apply {
            setViewTreeLifecycleOwner(this@OscarService)
            setViewTreeSavedStateRegistryOwner(this@OscarService)
            setContent {
                val reglages by Oscar.reglages.reglages.collectAsState()
                Box(Modifier.fillMaxSize()) {
                    VueYeux(Oscar.yeux, reglages, hauteurEcran = hEcran.toFloat())
                    // Appui long dans le coin haut gauche : réglages
                    Box(Modifier.align(Alignment.TopStart).size(140.dp).pointerInput(Unit) {
                        detectTapGestures(onLongPress = { ouvrirReglages() })
                    })
                }
            }
        }
        try {
            wm.addView(vue, params)
            fenetre = vue
        } catch (e: Exception) {
            Log.e(TAG, "Fenêtre des yeux impossible", e)
        }
    }

    private fun retirerFenetre() {
        fenetre?.let { try { getSystemService(WindowManager::class.java).removeView(it) } catch (_: Exception) { } }
        fenetre = null
    }

    /** Balayer OSCAR des applications récentes l'arrête complètement (yeux, caméra, Bluetooth). */
    override fun onTaskRemoved(rootIntent: Intent?) {
        arreterTout()
        super.onTaskRemoved(rootIntent)
    }

    private fun arreterTout() {
        Log.i(TAG, "Arrêt d'OSCAR")
        retirerFenetre()
        ServiceCompat.stopForeground(this, ServiceCompat.STOP_FOREGROUND_REMOVE)
        stopSelf()
    }

    private fun ouvrirReglages() {
        startActivity(Intent(this, MainActivity::class.java)
            .putExtra(MainActivity.EXTRA_REGLAGES, true)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_REORDER_TO_FRONT))
    }

    override fun onDestroy() {
        retirerFenetre()
        suivi?.arreter()
        audio?.arreter()
        micro?.arreter()
        Oscar.liaison?.arreter()
        Oscar.liaison = null
        super.onDestroy()
    }

    companion object {
        const val ACTION_ARRETER = "fr.maisonsigne.oscar.ARRETER"
        fun demarrer(contexte: Context) {
            ContextCompat.startForegroundService(contexte, Intent(contexte, OscarService::class.java))
        }
        fun arreter(contexte: Context) {
            contexte.stopService(Intent(contexte, OscarService::class.java))
        }
    }
}
