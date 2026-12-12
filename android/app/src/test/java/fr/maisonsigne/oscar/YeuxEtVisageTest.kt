package fr.maisonsigne.oscar

import fr.maisonsigne.oscar.vision.Visage
import fr.maisonsigne.oscar.yeux.Humeur
import fr.maisonsigne.oscar.yeux.Yeux
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.random.Random

class YeuxEtVisageTest {
    @Test fun lesPaupieresRejoignentLHumeur() {
        val y = Yeux(Random(2))
        y.changerHumeur(Humeur.ENDORMI)
        var t = 0L
        repeat(200) { t += 16; y.avancer(t) }
        assertEquals(0.88, y.haut, 0.01)
        assertEquals(0.0, y.clignement, 1e-9)   // on ne cligne pas en dormant
    }

    @Test fun lesYeuxClignentDEuxMemes() {
        val y = Yeux(Random(3))
        var t = 0L
        var vu = false
        repeat(1000) { t += 16; y.avancer(t); if (y.clignement > 0.5) vu = true }
        assertTrue(vu)
    }

    @Test fun lEcouteDeGeminiDonneLAirAttentifSaufEndormi() {
        val y = Yeux()
        y.ecoute = true
        assertEquals(Humeur.ECOUTE, y.humeurVisible)
        y.changerHumeur(Humeur.ENDORMI)
        assertEquals(Humeur.ENDORMI, y.humeurVisible)
    }

    @Test fun leRegardSuitEtSInverse() {
        val y = Yeux(Random(4))
        y.regarder(0.8, 0.0)
        var t = 0L
        repeat(120) { t += 16; y.avancer(t) }
        assertEquals(0.8, y.regardX, 0.06)
        val z = Yeux(Random(4))
        z.regarder(0.8, 0.0)
        t = 0L
        repeat(120) { t += 16; z.avancer(t, inverserRegard = true) }
        assertEquals(-0.8, z.regardX, 0.06)
    }

    @Test fun cadreVersPositionNormalisee() {
        // Image 1920 × 1080, visage de 54 px (personne à 3 ou 4 m) au centre
        val v = Visage.depuisCadre(933f, 513f, 54f, 54f, 1920, 1080)
        assertEquals(0.0, v.x, 1e-3)
        assertEquals(0.0, v.y, 0.01)
        assertEquals(54.0 / 1920, v.taille, 1e-6)
        assertEquals(54, v.largeurPx)
        val gauche = Visage.depuisCadre(0f, 0f, 100f, 100f, 1000, 1000)
        assertEquals(-0.9, gauche.x, 1e-6)
        assertEquals(-0.916, gauche.y, 1e-6)
    }
}
