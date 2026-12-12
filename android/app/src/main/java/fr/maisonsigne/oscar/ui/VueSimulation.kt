package fr.maisonsigne.oscar.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import fr.maisonsigne.oscar.Oscar
import fr.maisonsigne.oscar.liaison.LiaisonSimulee
import kotlin.math.cos
import kotlin.math.sin

private val OR = Color(0xFFC9A45C)
private val MENTHE = Color(0xFF9FE1CB)

/** Tête virtuelle (vue de dessus et de côté) et journal des commandes, comme l'application web. */
@Composable
fun VueSimulation(sim: LiaisonSimulee, modifier: Modifier = Modifier) {
    val tete by sim.tete.collectAsState()
    val journal by Oscar.journal.collectAsState()
    Row(modifier.background(Color(0xCC111111), RoundedCornerShape(12.dp)).padding(10.dp)) {
        Column {
            Text("Simulation", color = OR, fontSize = 12.sp)
            Canvas(Modifier.size(80.dp)) {
                // Vue de dessus : rotation (positive = vers la gauche d'OSCAR, donc à droite pour qui le regarde)
                val c = Offset(size.width / 2, size.height / 2)
                drawCircle(Color.DarkGray, size.minDimension / 2.2f, c, style = Stroke(2f))
                val a = Math.toRadians(-90.0 - tete.rotation)
                val r = size.minDimension / 2.4f
                drawLine(MENTHE, c, Offset(c.x + (r * cos(a)).toFloat(), c.y + (r * sin(a)).toFloat()), 6f)
            }
            Text("Rotation ${"%.0f".format(tete.rotation)}°", color = Color.LightGray, fontSize = 11.sp)
        }
        Spacer(Modifier.width(8.dp))
        Column {
            Text(" ", fontSize = 12.sp)
            Canvas(Modifier.size(80.dp)) {
                // Vue de côté : inclinaison (positive = tête levée)
                val c = Offset(size.width * 0.3f, size.height / 2)
                val a = Math.toRadians(-tete.inclinaison)
                val r = size.width * 0.6f
                drawLine(Color.DarkGray, c, Offset(c.x + r, c.y), 2f)
                drawLine(MENTHE, c, Offset(c.x + (r * cos(a)).toFloat(), c.y + (r * sin(a)).toFloat()), 6f)
            }
            Text("Inclinaison ${"%.0f".format(tete.inclinaison)}°", color = Color.LightGray, fontSize = 11.sp)
        }
        Spacer(Modifier.width(12.dp))
        Column(Modifier.width(220.dp)) {
            Text("Commandes", color = OR, fontSize = 12.sp)
            journal.forEach { Text(it, color = Color.LightGray, fontSize = 11.sp, fontFamily = FontFamily.Monospace, maxLines = 1) }
        }
    }
}
