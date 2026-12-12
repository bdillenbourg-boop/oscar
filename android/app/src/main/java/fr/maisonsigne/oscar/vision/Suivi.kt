package fr.maisonsigne.oscar.vision

import android.content.Context
import android.hardware.display.DisplayManager
import android.os.SystemClock
import android.util.Log
import android.util.Size
import android.view.Display
import androidx.annotation.OptIn
import androidx.camera.core.CameraSelector
import androidx.camera.core.ExperimentalGetImage
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.ImageProxy
import androidx.camera.core.resolutionselector.ResolutionSelector
import androidx.camera.core.resolutionselector.ResolutionStrategy
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.core.content.ContextCompat
import androidx.lifecycle.LifecycleOwner
import com.google.mlkit.vision.common.InputImage
import com.google.mlkit.vision.face.FaceDetection
import com.google.mlkit.vision.face.FaceDetector
import com.google.mlkit.vision.face.FaceDetectorOptions
import java.util.concurrent.Executors

/**
 * Repérage des visages avec la caméra frontale (CameraX) et ML Kit, modèle embarqué :
 * tout se fait dans le téléphone, aucune image n'en sort.
 * « Portée lointaine » : analyse en 1920 × 1080 et mode précis, pour des visages
 * qui n'occupent que 2 à 3 % de la largeur de l'image (personne à 3 ou 4 m).
 */
class Suivi(private val contexte: Context, private val proprietaire: LifecycleOwner) {
    private val TAG = "OSCAR-Suivi"
    var onVisage: (Visage) -> Unit = {}
    var onCadence: (Float) -> Unit = {}
    /** Luminosité moyenne de l'image (0 noir → 1 blanc), environ deux fois par seconde. */
    var onLumiere: (Double, Long) -> Unit = { _, _ -> }
    private var derniereLumiere = 0L

    private var fournisseur: ProcessCameraProvider? = null
    private var detecteur: FaceDetector? = null          // visages proches : rapide, à chaque image
    private var detecteurLointain: FaceDetector? = null  // petits visages : seulement si personne n'est vu de près
    private val executeur = Executors.newSingleThreadExecutor()
    private var dernierTraitement = 0L
    private var images = 0
    private var debutComptage = SystemClock.uptimeMillis()
    @Volatile private var enCours = false

    fun demarrer(porteeLointaine: Boolean) {
        arreter()
        fun options(taille: Float) = FaceDetectorOptions.Builder()
            .setPerformanceMode(FaceDetectorOptions.PERFORMANCE_MODE_FAST)
            .setMinFaceSize(taille)
            .build()
        detecteur = FaceDetection.getClient(options(0.1f))
        detecteurLointain = if (porteeLointaine) FaceDetection.getClient(options(0.02f)) else null
        val taille = if (porteeLointaine) Size(1920, 1080) else Size(1280, 720)
        val futur = ProcessCameraProvider.getInstance(contexte)
        futur.addListener({
            val f = futur.get()
            fournisseur = f
            val ecran = (contexte.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager).getDisplay(Display.DEFAULT_DISPLAY)
            val analyse = ImageAnalysis.Builder()
                .setResolutionSelector(ResolutionSelector.Builder()
                    .setResolutionStrategy(ResolutionStrategy(taille, ResolutionStrategy.FALLBACK_RULE_CLOSEST_HIGHER_THEN_LOWER))
                    .build())
                .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST)
                .setTargetRotation(ecran?.rotation ?: 1)
                .build()
            analyse.setAnalyzer(executeur, ::analyser)
            try {
                f.unbindAll()
                f.bindToLifecycle(proprietaire, CameraSelector.DEFAULT_FRONT_CAMERA, analyse)
                Log.i(TAG, "Caméra démarrée, analyse demandée en ${taille.width} × ${taille.height}")
            } catch (e: Exception) {
                Log.e(TAG, "Caméra indisponible", e)
            }
        }, ContextCompat.getMainExecutor(contexte))
    }

    fun arreter() {
        fournisseur?.unbindAll()
        fournisseur = null
        detecteur?.close()
        detecteur = null
        detecteurLointain?.close()
        detecteurLointain = null
    }

    @OptIn(ExperimentalGetImage::class)
    private fun analyser(proxy: ImageProxy) {
        val d = detecteur
        val image = proxy.image
        val maintenant = SystemClock.uptimeMillis()
        if (maintenant - derniereLumiere >= 500) { derniereLumiere = maintenant; mesurerLumiere(proxy, maintenant) }
        // Environ 12 analyses par seconde : suffisant pour suivre, économe pour un téléphone branché en permanence
        if (d == null || image == null || enCours || maintenant - dernierTraitement < 80) { proxy.close(); return }
        dernierTraitement = maintenant
        enCours = true
        val rotation = proxy.imageInfo.rotationDegrees
        val (larg, haut) = if (rotation % 180 == 0) proxy.width to proxy.height else proxy.height to proxy.width
        val entree = InputImage.fromMediaImage(image, rotation)
        val debut = SystemClock.uptimeMillis()
        val principal = ContextCompat.getMainExecutor(contexte)
        fun terminer(visages: List<com.google.mlkit.vision.face.Face>, lointain: Boolean) {
            // On suit le plus grand visage, c'est-à-dire la personne la plus proche
            val r = visages.maxByOrNull { it.boundingBox.width() * it.boundingBox.height() }?.boundingBox
            dureeMoyenne = dureeMoyenne * 0.9 + (SystemClock.uptimeMillis() - debut) * 0.1
            val v = if (r == null) Visage.ABSENT else Visage.depuisCadre(r.left.toFloat(), r.top.toFloat(), r.width().toFloat(), r.height().toFloat(), larg, haut)
            principal.execute { onVisage(v); compter() }
            if (lointain && r != null) Log.d(TAG, "Visage lointain : ${r.width()} px")
        }
        d.process(entree)
            .continueWithTask(executeur) { t ->
                val proches = t.result
                val l = detecteurLointain
                if (proches.isNotEmpty() || l == null) com.google.android.gms.tasks.Tasks.forResult(proches to false)
                else l.process(entree).continueWith(executeur) { it.result to true }
            }
            .addOnSuccessListener(executeur) { (visages, lointain) -> terminer(visages, lointain) }
            .addOnFailureListener { Log.w(TAG, "Analyse échouée", it) }
            .addOnCompleteListener(executeur) { enCours = false; proxy.close() }
    }

    /** Moyenne du plan de luminance (Y), sur un point sur seize dans chaque sens : rapide et suffisant. */
    private fun mesurerLumiere(proxy: ImageProxy, t: Long) {
        try {
            val plan = proxy.planes[0]
            val b = plan.buffer
            val pas = plan.pixelStride
            var somme = 0L
            var n = 0
            var y = 0
            while (y < proxy.height) {
                var x = 0
                while (x < proxy.width) {
                    val i = y * plan.rowStride + x * pas
                    if (i < b.limit()) { somme += b.get(i).toInt() and 0xFF; n++ }
                    x += 16
                }
                y += 16
            }
            if (n > 0) onLumiere(somme / (n * 255.0), t)
        } catch (e: Exception) {
            Log.w(TAG, "Mesure de luminosité impossible", e)
        }
    }

    @Volatile var dureeMoyenne = 0.0; private set

    private fun compter() {
        images++
        val t = SystemClock.uptimeMillis()
        if (t - debutComptage >= 2000) {
            onCadence(images * 1000f / (t - debutComptage))
            Log.d(TAG, "Durée moyenne d'une analyse : %.0f ms".format(dureeMoyenne))
            images = 0; debutComptage = t
        }
    }
}
