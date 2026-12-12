package fr.maisonsigne.oscar.ui

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.lifecycle.lifecycleScope
import fr.maisonsigne.oscar.Oscar
import fr.maisonsigne.oscar.liaison.LiaisonSimulee
import fr.maisonsigne.oscar.service.OscarService
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/**
 * Écran principal : les yeux en plein écran (paysage, écran toujours allumé).
 * En mode Gemini, il ouvre Gemini au démarrage ; les yeux passent alors dans une fenêtre
 * posée au-dessus de la bande, dessinée par le service.
 */
class MainActivity : ComponentActivity() {
    companion object { const val EXTRA_REGLAGES = "reglages" }

    private val reglagesOuverts = mutableStateOf(false)
    private var geminiLance = false

    private val demande = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
        OscarService.demarrer(this)
        lancerGeminiSiBesoin()
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        if (Build.VERSION.SDK_INT >= 27) { setShowWhenLocked(true); setTurnScreenOn(true) }
        WindowCompat.setDecorFitsSystemWindows(window, false)
        window.attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
        pleinEcran()
        reglagesOuverts.value = intent?.getBooleanExtra(EXTRA_REGLAGES, false) == true

        setContent {
            val reglages by Oscar.reglages.reglages.collectAsState()
            if (reglagesOuverts.value) {
                EcranReglages(onFermer = { reglagesOuverts.value = false; pleinEcran() })
            } else {
                Box(Modifier.fillMaxSize().background(Color.Black)) {
                    VueYeux(Oscar.yeux, reglages)
                    // Appui long dans le coin haut gauche : réglages
                    Box(Modifier.align(Alignment.TopStart).size(140.dp).pointerInput(Unit) {
                        detectTapGestures(onLongPress = { reglagesOuverts.value = true })
                    })
                    // Sous la bande : passage à Gemini
                    if (reglages.modeGemini) {
                        Box(Modifier.align(Alignment.BottomCenter).fillMaxWidth()
                            .fillMaxHeight(((100f - reglages.masqueBas) / 100f).coerceIn(0.05f, 0.5f)),
                            contentAlignment = Alignment.Center) {
                            Button(onClick = { ouvrirGemini() },
                                colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF1E3A32), contentColor = Color(0xFF9FE1CB))) {
                                Text("Parler à Gemini")
                            }
                        }
                    }
                    val liaison = Oscar.liaison
                    if (reglages.simulation && liaison is LiaisonSimulee) {
                        VueSimulation(liaison, Modifier.align(Alignment.BottomStart).padding(16.dp))
                    }
                }
            }
        }
        demanderAutorisations()
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        if (intent.getBooleanExtra(EXTRA_REGLAGES, false)) reglagesOuverts.value = true
    }

    override fun onResume() {
        super.onResume()
        Oscar.activiteVisible.value = true
        pleinEcran()
    }

    override fun onPause() {
        Oscar.activiteVisible.value = false
        super.onPause()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) pleinEcran()
    }

    private fun pleinEcran() {
        WindowInsetsControllerCompat(window, window.decorView).apply {
            hide(WindowInsetsCompat.Type.systemBars())
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        }
    }

    private fun demanderAutorisations() {
        val voulues = buildList {
            add(Manifest.permission.CAMERA)
            add(Manifest.permission.RECORD_AUDIO)
            if (Build.VERSION.SDK_INT >= 31) { add(Manifest.permission.BLUETOOTH_SCAN); add(Manifest.permission.BLUETOOTH_CONNECT) }
            else add(Manifest.permission.ACCESS_FINE_LOCATION)
            if (Build.VERSION.SDK_INT >= 33) add(Manifest.permission.POST_NOTIFICATIONS)
        }.filter { ContextCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED }
        if (voulues.isEmpty()) { OscarService.demarrer(this); lancerGeminiSiBesoin() }
        else demande.launch(voulues.toTypedArray())
    }

    /** Au premier démarrage en mode Gemini, OSCAR ouvre Gemini et se place au-dessus. */
    private fun lancerGeminiSiBesoin() {
        if (geminiLance || reglagesOuverts.value || !Oscar.reglages.actuels.modeGemini) return
        if (!Settings.canDrawOverlays(this)) return
        geminiLance = true
        lifecycleScope.launch { delay(1500); if (!reglagesOuverts.value) Gemini.ouvrir(this@MainActivity) }
    }

    private fun ouvrirGemini() {
        if (!Settings.canDrawOverlays(this)) { reglagesOuverts.value = true; return }
        Gemini.ouvrir(this)
    }
}
