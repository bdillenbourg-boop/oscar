package fr.maisonsigne.oscar

import fr.maisonsigne.oscar.sens.Sens
import fr.maisonsigne.oscar.yeux.Humeur
import fr.maisonsigne.oscar.yeux.Yeux
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.math.pow
import kotlin.random.Random

class SensTest {
    private fun rms(db: Double) = 10.0.pow(db / 20)

    @Test fun unBruitSoudainFaitSursauterPuisOscarRevientASonHumeur() {
        val y = Yeux(Random(1)); val s = Sens(y)
        y.changerHumeur(Humeur.ENDORMI)
        var t = 0L
        repeat(50) { t += 100; s.son(rms(-55.0), t); y.avancer(t) }     // atelier calme
        s.son(rms(-20.0), t + 100); y.avancer(t + 100)                     // une planche tombe
        assertEquals(Humeur.SURPRIS, y.humeurVisible)
        assertTrue(y.eclair > 0.8)
        y.avancer(t + 1600)
        assertEquals(Humeur.ENDORMI, y.humeurVisible)                     // il se rendort
    }

    @Test fun leBruitContinuAgiteLaFlammeSansSursautsRepetes() {
        val y = Yeux(Random(2)); val s = Sens(y)
        var t = 0L
        repeat(30) { t += 100; s.son(rms(-55.0), t) }
        var sursauts = 0
        repeat(200) {                                                    // la scie tourne vingt secondes
            t += 100; s.son(rms(-22.0), t); y.avancer(t)
            if (y.humeurVisible == Humeur.SURPRIS && y.eclair > 0.95) sursauts++
        }
        assertTrue(y.bruit > 0.8)
        assertTrue(sursauts <= 1)
    }

    @Test fun saProprevoixNeLeFaitPasSursauter() {
        val y = Yeux(Random(3)); val s = Sens(y)
        var t = 0L
        repeat(30) { t += 100; s.son(rms(-55.0), t) }
        y.parle = true
        s.son(rms(-15.0), t + 100); y.avancer(t + 100)
        assertTrue(y.humeurVisible != Humeur.SURPRIS)
    }

    @Test fun laLumiereQuiSAllumeEblouitEtLaPenombreAviveLaLampe() {
        val y = Yeux(Random(4)); val s = Sens(y)
        var t = 0L
        repeat(20) { t += 500; s.lumiere(0.35, t); y.avancer(t) }
        s.lumiere(0.75, t + 500); y.avancer(t + 500)
        assertTrue(y.plisse > 0.9)
        repeat(20) { t += 500; s.lumiere(0.05, t + 10_000) }
        assertTrue(y.obscurite > 0.7)
    }

    @Test fun reactionsDesactivees() {
        val y = Yeux(Random(5)); val s = Sens(y)
        s.reagirSons = false; s.reagirLumiere = false
        var t = 0L
        repeat(10) { t += 100; s.son(rms(-55.0), t) }
        s.son(rms(-10.0), t + 100); y.avancer(t + 100)
        s.lumiere(0.02, t + 200)
        assertTrue(y.humeurVisible != Humeur.SURPRIS)
        assertEquals(0.0, y.obscurite, 1e-9)
    }
}
