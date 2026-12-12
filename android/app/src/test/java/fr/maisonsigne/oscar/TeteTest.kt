package fr.maisonsigne.oscar

import fr.maisonsigne.oscar.reglages.Reglages
import fr.maisonsigne.oscar.tete.Corps
import fr.maisonsigne.oscar.tete.Geste
import fr.maisonsigne.oscar.tete.Mode
import fr.maisonsigne.oscar.tete.Tete
import fr.maisonsigne.oscar.vision.Visage
import fr.maisonsigne.oscar.yeux.Humeur
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.random.Random

class TeteTest {
    private class CorpsFactice : Corps {
        val cibles = mutableListOf<Triple<Double, Double, Double>>()
        val humeurs = mutableListOf<Humeur>()
        var repos = 0
        var regard = 0.0 to 0.0
        override fun regarder(x: Double, y: Double) { regard = x to y }
        override fun changerHumeur(h: Humeur) { humeurs += h }
        override fun cible(rotation: Double, inclinaison: Double, vitesse: Double) { cibles += Triple(rotation, inclinaison, vitesse) }
        override fun repos() { repos++ }
    }

    private var reglages = Reglages()
    private val corps = CorpsFactice()
    private val tete = Tete(corps, { reglages }, Random(1))

    @Test fun unVisageReveilleEtRendContent() {
        assertEquals(Mode.VEILLE, tete.mode)
        tete.visage(Visage(true, 0.0, 0.0, 0.05), 10_000)
        assertEquals(Mode.SUIVI, tete.mode)
        assertEquals(Humeur.CONTENT, corps.humeurs.last())
        assertTrue("visage centré : la tête ne bouge pas", corps.cibles.isEmpty())
    }

    @Test fun personneAGaucheDansLImageOscarTourneVersSaGauche() {
        tete.visage(Visage(true, -0.6, 0.0, 0.05), 10_000)
        val (r, _, v) = corps.cibles.last()
        assertTrue("rotation positive attendue, obtenu $r", r > 0)
        assertTrue(v in 5.0..100.0)
        assertTrue("les yeux regardent du même côté", corps.regard.first > 0)
    }

    @Test fun personneEnBasOscarBaisseLaTete() {
        tete.visage(Visage(true, 0.0, 0.7, 0.05), 10_000)
        assertTrue(corps.cibles.last().second < -10.0)
    }

    @Test fun lesButeesDuReglageSontRespectees() {
        reglages = Reglages(rotationMax = 30f, inclinaisonMin = -20f)
        repeat(50) { tete.visage(Visage(true, -1.0, 1.0, 0.05), 10_000L + it * 80) }
        val (r, i, _) = corps.cibles.last()
        assertEquals(30.0, r, 1e-9)
        assertEquals(-20.0, i, 1e-9)
    }

    @Test fun lesInversionsChangentLeSignEnvoye() {
        reglages = Reglages(inverserRotation = true)
        tete.visage(Visage(true, -0.6, 0.0, 0.05), 10_000)
        assertTrue(corps.cibles.last().first < 0)
    }

    @Test fun rechercheApresQuatreSecondesPuisVeilleApresUneMinute() {
        tete.visage(Visage(true, 0.0, 0.0, 0.05), 10_000)
        tete.tic(13_000); assertEquals(Mode.SUIVI, tete.mode)
        tete.tic(14_500); assertEquals(Mode.RECHERCHE, tete.mode)
        assertTrue(Humeur.CURIEUX in corps.humeurs)
        assertTrue("OSCAR jette un œil ailleurs", corps.cibles.isNotEmpty())
        var t = 14_500L
        while (t < 69_000) { t += 100; tete.tic(t) }
        assertEquals(Mode.RECHERCHE, tete.mode)
        tete.tic(70_100)
        assertEquals(Mode.VEILLE, tete.mode)
        assertEquals(Humeur.ENDORMI, corps.humeurs.last())
        assertEquals(1, corps.repos)
    }

    @Test fun gesteOuiPuisRetourAuMode() {
        tete.visage(Visage(true, 0.0, 0.0, 0.05), 10_000)
        tete.faireGeste(Geste.OUI, 10_000)
        assertEquals(Mode.GESTE, tete.mode)
        var t = 10_000L
        while (t < 11_000) { t += 50; tete.tic(t) }
        assertEquals(Mode.SUIVI, tete.mode)
        val inclinaisons = corps.cibles.map { it.second }
        assertEquals(listOf(-1.0, -17.0, -2.0, -10.0), inclinaisons)   // −10 de base, puis +9, −7, +8, 0
    }

    @Test fun pendantUnGesteLeVisageNeDeplacePasLaTete() {
        tete.faireGeste(Geste.NON, 0)
        val avant = corps.cibles.size
        tete.visage(Visage(true, -0.8, 0.0, 0.05), 10)
        assertEquals(avant, corps.cibles.size)
    }

    @Test fun lAmplitudeVerticaleAmplifieLeSuiviEnHauteur() {
        reglages = Reglages(gainInclinaison = 1f)
        tete.visage(Visage(true, 0.0, -0.5, 0.05), 10_000)
        val normal = corps.cibles.last().second
        val autre = Tete(corps, { Reglages(gainInclinaison = 2f) }, Random(1))
        autre.visage(Visage(true, 0.0, -0.5, 0.05), 10_000)
        val ample = corps.cibles.last().second
        assertTrue("personne en haut : la tête se lève ($normal)", normal > -10.0)
        assertEquals("deux fois plus de mouvement vertical", 2 * (normal + 10), ample + 10, 1e-9)
    }

    @Test fun petitsMouvementsQuandLaTeteEstImmobile() {
        var t = 10_000L
        // Visage toujours centré pendant 20 s : la tête ne suit rien, mais elle bouge un peu
        while (t < 30_000) { tete.visage(Visage(true, 0.0, 0.0, 0.05), t); tete.tic(t); t += 100 }
        assertTrue("au moins deux petits mouvements en 20 s", corps.cibles.size >= 2)
        for ((r, i, v) in corps.cibles) {
            assertTrue("rotation discrète : $r", kotlin.math.abs(r) <= Tete.VIE_ROTATION + 1e-9)
            assertTrue("inclinaison discrète : $i", kotlin.math.abs(i + 10) <= Tete.VIE_INCLINAISON + 1e-9)
            assertTrue("mouvement lent : $v", v <= 10.0)
        }
        assertEquals("le suivi n'est pas faussé", -10.0, tete.inclinaison, 1e-9)
    }

    @Test fun aucunPetitMouvementSiLAmpleurEstNulle() {
        reglages = Reglages(mouvementsVie = 0f)
        var t = 10_000L
        while (t < 30_000) { tete.visage(Visage(true, 0.0, 0.0, 0.05), t); tete.tic(t); t += 100 }
        assertTrue(corps.cibles.isEmpty())
    }

    @Test fun pasDePetitMouvementPendantQueLaTeteSuit() {
        var t = 10_000L
        var x = 0.5
        while (t < 30_000) { tete.visage(Visage(true, x, 0.0, 0.05), t); tete.tic(t); x = -x; t += 500 }
        assertTrue("toutes les cibles viennent du suivi (vitesse ≥ 25)", corps.cibles.all { it.third >= 25.0 })
    }
}
