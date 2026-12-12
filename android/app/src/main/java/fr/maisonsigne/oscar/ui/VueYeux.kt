package fr.maisonsigne.oscar.ui

import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.withFrameMillis
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import fr.maisonsigne.oscar.reglages.Reglages
import fr.maisonsigne.oscar.yeux.Yeux
import kotlin.math.ceil
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt
import kotlin.math.sin
import kotlin.math.sqrt

// Laiton, ambre, grille, flamme orangée ou bleue (flamme de chalumeau bien réglée)
private const val LAITON_SOMBRE = 0xFF412402.toInt()
private const val LAITON = 0xFFBA7517.toInt()
private const val LAITON_CLAIR = 0xFFEF9F27.toInt()
private const val GRILLE = 0xFF878787.toInt()
private const val BASE_FLAMME = 0xFF378ADD.toInt()
private val FLAMME_EXT = intArrayOf(239, 159, 39)
private val FLAMME_INT = intArrayOf(250, 199, 117)
private val BLEUE_EXT = intArrayOf(133, 183, 235)
private val BLEUE_INT = intArrayOf(230, 241, 251)

private fun melange(a: IntArray, b: IntArray, k: Double, alpha: Int = 255): Int {
    fun c(i: Int) = (a[i] + (b[i] - a[i]) * k.coerceIn(0.0, 1.0)).roundToInt()
    return (alpha shl 24) or (c(0) shl 16) or (c(1) shl 8) or c(2)
}

/**
 * Les yeux d'OSCAR, deux lampes à acétylène à grille de protection, dessinées au-dessus du masque « lunettes ».
 * [hauteurEcran] : hauteur réelle de l'écran en pixels. Dans l'activité, c'est la hauteur du canevas ;
 * dans la fenêtre posée au-dessus de Gemini, le canevas ne couvre que le haut de l'écran.
 */
@Composable
fun VueYeux(yeux: Yeux, reglages: Reglages, modifier: Modifier = Modifier, hauteurEcran: Float? = null) {
    val temps = remember { mutableLongStateOf(0L) }
    LaunchedEffect(Unit) { while (true) withFrameMillis { temps.longValue = it } }
    val outils = remember { Outils() }
    Canvas(modifier.fillMaxSize()) {
        val t = temps.longValue
        yeux.avancer(t, reglages.inverserRegard)
        dessinerYeux(yeux, reglages, t, hauteurEcran ?: size.height, outils)
    }
}

private class Outils {
    val plein = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    val halo = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL; color = LAITON_SOMBRE }
    val trait = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE }
    val visible = Path()
    val paupiere = Path()
    val flamme = Path()
    val rect = RectF()
}

private fun DrawScope.dessinerYeux(yeux: Yeux, r: Reglages, t: Long, hauteurEcran: Float, o: Outils) {
    val w = size.width
    drawRect(Color.Black)
    val hautMasque = hauteurEcran * r.masqueHaut / 100f
    val basMasque = hauteurEcran * r.masqueBas / 100f
    val cy = hautMasque * 0.5f
    val taille = min(hautMasque * 0.56f, w * 0.17f)
    val ecart = w * 0.21f
    val dx = (yeux.regardX * w * 0.09).toFloat()
    val dy = (yeux.regardY * hautMasque * 0.14).toFloat()
    val respiration = yeux.respiration(t).toFloat()

    drawIntoCanvas { c ->
        val canvas = c.nativeCanvas
        for (cote in intArrayOf(-1, 1)) {
            val asym = if (yeux.asym && cote == 1) 0.88f else 1f
            val d = taille * yeux.echelle.toFloat() * respiration * asym
            lampe(canvas, w / 2 + cote * ecart + dx, cy + dy, d, cote, yeux, t, o)
        }
    }
    if (r.afficherMasque) {
        drawRect(Color(0x8C9C7A3C), topLeft = androidx.compose.ui.geometry.Offset(0f, hautMasque),
            size = androidx.compose.ui.geometry.Size(w, basMasque - hautMasque))
    }
}

/**
 * Une lampe : la partie visible (disque moins les paupières) est calculée une fois, sert au halo
 * ambré puis de découpe pour le réflecteur, la flamme, la grille et le cerclage.
 */
private fun lampe(canvas: android.graphics.Canvas, x: Float, y: Float, d: Float, cote: Int, yeux: Yeux, t: Long, o: Outils) {
    if (d <= 2f) return
    val R = d * 0.5f
    val fermeHaut = yeux.fermeHaut.toFloat()
    val fermeBas = yeux.fermeBas.toFloat()
    val hf = yeux.hauteurFlamme
    val eclat = (0.18 + hf * 0.22).coerceIn(0.0, 1.0).toFloat()

    // Partie visible : disque, moins la paupière haute (trapèze incliné) et la paupière basse (arrondie)
    o.visible.reset()
    o.visible.addCircle(x, y, R, Path.Direction.CW)
    val hb = R * 1.15f
    val yHaut = y - hb - 2 + fermeHaut * (2 * hb + 4)
    val pente = (yeux.pente * R * cote).toFloat()
    o.paupiere.reset()
    o.paupiere.moveTo(x - 2 * R, y - 2 * R)
    o.paupiere.lineTo(x + 2 * R, y - 2 * R)
    o.paupiere.lineTo(x + 2 * R, yHaut - pente)
    o.paupiere.lineTo(x - 2 * R, yHaut + pente)
    o.paupiere.close()
    o.visible.op(o.paupiere, Path.Op.DIFFERENCE)
    if (fermeBas > 0.01f) {
        val cyBas = y + hb + R * 1.25f - fermeBas * R * 1.1f
        o.paupiere.reset()
        o.rect.set(x - R * 1.25f, cyBas - R * 1.25f, x + R * 1.25f, cyBas + R * 1.25f)
        o.paupiere.addOval(o.rect, Path.Direction.CW)
        o.visible.op(o.paupiere, Path.Op.DIFFERENCE)
    }
    if (o.visible.isEmpty) return

    // Halo ambré (bleuté quand la flamme est bleue), qui épouse la partie visible
    val couleurHalo = if (yeux.bleu > 0.5) 0xB385B7EB.toInt() else 0xB3EF9F27.toInt()
    o.halo.setShadowLayer(ceil(d * (0.12f + eclat * 0.25f)), 0f, 0f, couleurHalo)
    canvas.drawPath(o.visible, o.halo)

    canvas.save()
    canvas.clipPath(o.visible)

    // Réflecteur éclairé par la flamme
    o.plein.color = LAITON
    o.plein.alpha = (eclat * 255).roundToInt()
    canvas.drawCircle(x, y, R * 0.9f, o.plein)
    o.plein.alpha = 255

    // Flamme, légèrement penchée vers le regard
    val h = (R * 0.75 * hf).toFloat()
    flamme(canvas, x + (yeux.regardX * R * 0.12).toFloat(), y + R * 0.35f, h, t, yeux.bleu, yeux.agitation, cote, o)

    // Grille de protection : barreaux horizontaux et montant vertical
    o.trait.color = GRILLE
    o.trait.strokeWidth = max(1.5f, R * 0.04f)
    for (j in -3..3) {
        val yy = j * R * 0.27f
        val demi = sqrt(max(0f, R * R - yy * yy))
        canvas.drawLine(x - demi, y + yy, x + demi, y + yy, o.trait)
    }
    canvas.drawLine(x, y - R, x, y + R, o.trait)

    // Cerclage en laiton (dessiné à l'intérieur du disque pour rester dans la découpe)
    o.trait.color = LAITON_CLAIR
    o.trait.strokeWidth = max(3f, R * 0.085f)
    canvas.drawCircle(x, y, R - o.trait.strokeWidth / 2, o.trait)
    canvas.restore()
}

/** Flamme vivante : enveloppe extérieure, cœur clair et petite base bleue. */
private fun flamme(canvas: android.graphics.Canvas, x: Float, y: Float, h: Float, t: Long, bleu: Double, vif: Double, cote: Int, o: Outils) {
    val w = h * 0.32f
    val fl = ((sin(t / 90.0 + cote) * 0.08 + sin(t / 53.0 + cote * 2) * 0.05) * vif).toFloat()

    o.plein.color = melange(FLAMME_EXT, BLEUE_EXT, bleu, 230)
    o.flamme.reset()
    o.flamme.moveTo(x + fl * w, y - h * (1 + fl))
    o.flamme.cubicTo(x + w * 1.3f, y - h * 0.4f, x + w, y, x, y + h * 0.12f)
    o.flamme.cubicTo(x - w, y, x - w * 1.3f, y - h * 0.4f, x + fl * w, y - h * (1 + fl))
    canvas.drawPath(o.flamme, o.plein)

    o.plein.color = melange(FLAMME_INT, BLEUE_INT, bleu)
    o.flamme.reset()
    o.flamme.moveTo(x + fl * w * 0.6f, y - h * 0.62f * (1 + fl))
    o.flamme.cubicTo(x + w * 0.7f, y - h * 0.25f, x + w * 0.5f, y, x, y + h * 0.05f)
    o.flamme.cubicTo(x - w * 0.5f, y, x - w * 0.7f, y - h * 0.25f, x + fl * w * 0.6f, y - h * 0.62f * (1 + fl))
    canvas.drawPath(o.flamme, o.plein)

    o.plein.color = BASE_FLAMME
    o.rect.set(x - w * 0.35f, y + h * 0.02f - max(1f, h * 0.08f), x + w * 0.35f, y + h * 0.02f + max(1f, h * 0.08f))
    canvas.drawOval(o.rect, o.plein)
}
