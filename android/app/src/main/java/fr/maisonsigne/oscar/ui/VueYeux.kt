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
import kotlin.math.min

private const val MENTHE = 0xFF9FE1CB.toInt()

/**
 * Les yeux d'OSCAR, dessinés au-dessus du masque « lunettes ».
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
    val peinture = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = MENTHE; style = Paint.Style.FILL }
    val oeil = Path()
    val paupiere = Path()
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
            oeil(canvas, w / 2 + cote * ecart + dx, cy + dy, d, cote, yeux, o)
        }
    }
    if (r.afficherMasque) {
        drawRect(Color(0x8C9C7A3C), topLeft = androidx.compose.ui.geometry.Offset(0f, hautMasque),
            size = androidx.compose.ui.geometry.Size(w, basMasque - hautMasque))
    }
}

/** Œil = rectangle arrondi menthe, moins les paupières ; la lueur épouse la forme visible. */
private fun oeil(canvas: android.graphics.Canvas, x: Float, y: Float, d: Float, cote: Int, yeux: Yeux, o: Outils) {
    if (d <= 1f) return
    val l = d * 0.86f
    val h = d
    val fermeHaut = min(1.0, yeux.haut + yeux.clignement).toFloat()
    val fermeBas = (yeux.bas * (1 - yeux.clignement)).toFloat()
    val rayon = min(d * 0.42f, l / 2)

    o.oeil.reset()
    o.rect.set(x - l / 2, y - h / 2, x + l / 2, y + h / 2)
    o.oeil.addRoundRect(o.rect, rayon, rayon, Path.Direction.CW)

    // Paupière haute : un trapèze qui descend, incliné selon l'humeur
    val yHaut = y - h / 2 - 2 + fermeHaut * (h + 4)
    val pente = (yeux.pente * d * 0.5 * cote).toFloat()
    o.paupiere.reset()
    o.paupiere.moveTo(x - l, y - h)
    o.paupiere.lineTo(x + l, y - h)
    o.paupiere.lineTo(x + l, yHaut - pente)
    o.paupiere.lineTo(x - l, yHaut + pente)
    o.paupiere.close()
    o.oeil.op(o.paupiere, Path.Op.DIFFERENCE)

    // Paupière basse arrondie : l'œil « sourit »
    if (fermeBas > 0.01f) {
        val cyBas = y + h / 2 + h * 0.62f - fermeBas * h * 0.55f
        o.paupiere.reset()
        o.rect.set(x - l * 0.62f, cyBas - h * 0.62f, x + l * 0.62f, cyBas + h * 0.62f)
        o.paupiere.addOval(o.rect, Path.Direction.CW)
        o.oeil.op(o.paupiere, Path.Op.DIFFERENCE)
    }
    o.peinture.setShadowLayer(ceil(d * 0.25f), 0f, 0f, MENTHE)
    canvas.drawPath(o.oeil, o.peinture)
}
