package fr.maisonsigne.oscar.ui

import android.content.Intent
import android.net.Uri
import android.provider.Settings
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import fr.maisonsigne.oscar.Oscar
import fr.maisonsigne.oscar.liaison.EtatLiaison
import fr.maisonsigne.oscar.liaison.Protocole
import fr.maisonsigne.oscar.reglages.Reglages
import fr.maisonsigne.oscar.service.OscarService
import fr.maisonsigne.oscar.tete.Geste
import kotlinx.coroutines.delay
import java.util.Locale

private const val NB = " "   // espace insécable avant « : ; ? ! »
private val OR = Color(0xFFC9A45C)
private val MENTHE = Color(0xFF9FE1CB)
private fun n(v: Double, dec: Int = 1) = String.format(Locale.FRANCE, "%.${dec}f", v).replace('-', '−')

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun EcranReglages(onFermer: () -> Unit) {
    val ctx = LocalContext.current
    val r by Oscar.reglages.reglages.collectAsState()
    val visage by Oscar.visage.collectAsState()
    val ips by Oscar.imagesParSeconde.collectAsState()
    val liaison by Oscar.etatLiaison.collectAsState()
    val servos by Oscar.etatServos.collectAsState()
    val alerte by Oscar.alerte.collectAsState()
    val superposition = remember { mutableStateOf(Settings.canDrawOverlays(ctx)) }
    LaunchedEffect(Unit) { while (true) { superposition.value = Settings.canDrawOverlays(ctx); delay(1000) } }
    fun m(f: (Reglages) -> Reglages) = Oscar.reglages.modifier(f)

    MaterialTheme(colorScheme = darkColorScheme(primary = MENTHE, secondary = OR)) {
        Column(Modifier.fillMaxSize().background(Color(0xFF0B0B0B)).verticalScroll(rememberScrollState()).padding(horizontal = 32.dp, vertical = 20.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text("Réglages d’OSCAR", color = OR, fontSize = 26.sp, modifier = Modifier.weight(1f))
                Button(onClick = onFermer) { Text("Fermer") }
            }

            Section("Affichage")
            Interrupteur("Gemini sous la bande, OSCAR au-dessus", r.modeGemini) { v -> m { it.copy(modeGemini = v) } }
            if (!superposition.value) {
                Text("Pour se poser au-dessus de Gemini, OSCAR a besoin de l’autorisation « Afficher par-dessus les autres applis ».", color = Color(0xFFFFB46B))
                OutlinedButton(onClick = {
                    ctx.startActivity(Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, Uri.parse("package:" + ctx.packageName)).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                }) { Text("Autoriser l’affichage par-dessus") }
            }
            Curseur("Bord haut du masque", r.masqueHaut, 40f..95f, "${r.masqueHaut.toInt()}${NB}%") { v -> m { it.copy(masqueHaut = v, masqueBas = maxOf(it.masqueBas, v)) } }
            Curseur("Bord bas du masque", r.masqueBas, r.masqueHaut..100f, "${r.masqueBas.toInt()}${NB}%") { v -> m { it.copy(masqueBas = v) } }
            Interrupteur("Montrer la bande du masque (calage)", r.afficherMasque) { v -> m { it.copy(afficherMasque = v) } }
            Interrupteur("Inverser le regard", r.inverserRegard) { v -> m { it.copy(inverserRegard = v) } }
            Interrupteur("Réagir aux bruits de l’atelier (micro)", r.reagirSons) { v -> m { it.copy(reagirSons = v) } }
            Interrupteur("Réagir à la lumière (caméra)", r.reagirLumiere) { v -> m { it.copy(reagirLumiere = v) } }

            Section("Suivi du visage")
            Interrupteur("Caméra active", r.cameraActive) { v -> m { it.copy(cameraActive = v) } }
            Interrupteur("Portée lointaine (1920${NB}×${NB}1080, mode précis)", r.porteeLointaine) { v -> m { it.copy(porteeLointaine = v) } }
            Text(
                if (visage.present) "Visage vu${NB}: ${visage.largeurPx}${NB}px de large (${n(visage.taille * 100)}${NB}% de l’image) · ${n(ips.toDouble())}${NB}analyses par seconde"
                else "Aucun visage · ${n(ips.toDouble())}${NB}analyses par seconde",
                color = Color.LightGray, fontSize = 14.sp)
            Curseur("Réactivité de la tête", r.gainSuivi, 0.3f..2f, n(r.gainSuivi.toDouble())) { v -> m { it.copy(gainSuivi = v) } }
            Curseur("Amplitude verticale du suivi", r.gainInclinaison, 0.5f..3f, "×${NB}${n(r.gainInclinaison.toDouble())}") { v -> m { it.copy(gainInclinaison = v) } }
            Curseur("Petits mouvements", r.mouvementsVie, 0f..2f, if (r.mouvementsVie < 0.05f) "aucun" else "×${NB}${n(r.mouvementsVie.toDouble())}") { v -> m { it.copy(mouvementsVie = v) } }
            Curseur("Rotation maximale du suivi", r.rotationMax, 20f..120f, "${r.rotationMax.toInt()}°") { v -> m { it.copy(rotationMax = v) } }
            Curseur("Inclinaison minimale", r.inclinaisonMin, -60f..0f, "${n(r.inclinaisonMin.toDouble(), 0)}°") { v -> m { it.copy(inclinaisonMin = v) } }
            Curseur("Inclinaison maximale", r.inclinaisonMax, -10f..40f, "${n(r.inclinaisonMax.toDouble(), 0)}°") { v -> m { it.copy(inclinaisonMax = v) } }
            Interrupteur("Inverser la rotation", r.inverserRotation) { v -> m { it.copy(inverserRotation = v) } }
            Interrupteur("Inverser l’inclinaison", r.inverserInclinaison) { v -> m { it.copy(inverserInclinaison = v) } }

            Section("Cou (ESP32)")
            Interrupteur("Simulation sans ESP32", r.simulation) { v -> m { it.copy(simulation = v) } }
            Text(when (liaison) {
                EtatLiaison.CONNECTEE -> if (r.simulation) "Tête virtuelle active" else "Connecté à l’ESP32"
                EtatLiaison.RECHERCHE -> "Recherche de l’ESP32 « OSCAR »…"
                EtatLiaison.CONNEXION -> "Connexion à l’ESP32…"
                EtatLiaison.ARRETEE -> "Liaison arrêtée (Bluetooth non autorisé ou éteint${NB}?)"
            }, color = Color.LightGray)
            servos?.let { s ->
                Text("Rotation ${n(s.rotation)}° · inclinaison ${n(s.inclinaison)}° · ${n(s.tension)}${NB}V · ${n(s.temperature, 0)}${NB}°C · couple ${if (s.couple) "actif" else "relâché"}",
                    color = Color.LightGray, fontSize = 14.sp)
            }
            alerte?.let { Text("Alerte de l’ESP32${NB}: $it", color = Color(0xFFFF7B6B)) }
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                listOf(Geste.OUI to "Oui", Geste.NON to "Non", Geste.GAUCHE to "Gauche", Geste.DROITE to "Droite",
                    Geste.HAUT to "Haut", Geste.BAS to "Bas", Geste.ETONNE to "Étonné").forEach { (g, nom) ->
                    OutlinedButton(onClick = { Oscar.geste(g) }) { Text(nom) }
                }
                OutlinedButton(onClick = { Oscar.tete.endormir() }) { Text("Repos") }
                OutlinedButton(onClick = { Oscar.tete.reveiller(Oscar.maintenant()) }) { Text("Réveil") }
                OutlinedButton(onClick = { Oscar.liaison?.envoyer(Protocole.couple(false)) }) { Text("Relâcher les servos") }
                OutlinedButton(onClick = { Oscar.liaison?.envoyer(Protocole.couple(true)) }) { Text("Remettre le couple") }
            }

            Section("Démarrage")
            Interrupteur("Lancer OSCAR au démarrage du téléphone", r.demarrageAuto) { v -> m { it.copy(demarrageAuto = v) } }
            if (r.demarrageAuto && !superposition.value)
                Text("Le lancement au démarrage demande aussi l’autorisation d’affichage par-dessus les autres applis.", color = Color(0xFFFFB46B))
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = { Gemini.ouvrir(ctx) }) { Text("Ouvrir Gemini") }
                OutlinedButton(onClick = { Oscar.reglages.reinitialiser() }) { Text("Réglages par défaut") }
                Button(onClick = {
                    OscarService.arreter(ctx)
                    (ctx as? android.app.Activity)?.finishAndRemoveTask()
                }, colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF5A2020), contentColor = Color.White)) { Text("Arrêter OSCAR") }
            }
            Spacer(Modifier.height(24.dp))
            Text("OSCAR · Outil de Suivi, de Commande et d’Aide au Rangement. Tout fonctionne dans le téléphone, sans internet${NB}; la voix est confiée à Gemini.",
                color = Color.Gray, fontSize = 12.sp)
        }
    }
}

@Composable
private fun Section(titre: String) {
    Spacer(Modifier.height(18.dp))
    Text(titre, color = OR, fontSize = 18.sp)
    Spacer(Modifier.height(4.dp))
}

@Composable
private fun Interrupteur(libelle: String, valeur: Boolean, onChange: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth().padding(vertical = 2.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(libelle, color = Color.White, modifier = Modifier.weight(1f))
        Switch(checked = valeur, onCheckedChange = onChange)
    }
}

@Composable
private fun Curseur(libelle: String, valeur: Float, bornes: ClosedFloatingPointRange<Float>, texte: String, onChange: (Float) -> Unit) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(libelle, color = Color.White, modifier = Modifier.width(260.dp))
        Slider(value = valeur.coerceIn(bornes), onValueChange = onChange, valueRange = bornes, modifier = Modifier.weight(1f))
        Text(texte, color = Color.LightGray, modifier = Modifier.width(80.dp).padding(start = 12.dp))
    }
}
