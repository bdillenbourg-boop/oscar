package fr.maisonsigne.oscar

import fr.maisonsigne.oscar.liaison.Protocole
import fr.maisonsigne.oscar.liaison.Protocole.Message
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class ProtocoleTest {
    @Test fun cibleAuFormatDuFirmware() {
        assertEquals("T 25.0 -12.5 60", Protocole.cible(25.0, -12.5, 60.0))
        assertEquals("T -0.1 3.3 100", Protocole.cible(-0.06, 3.26, 250.0))   // vitesse bornée à 100
        assertEquals("T 0.0 0.0 1", Protocole.cible(0.0, 0.0, 0.2))           // et au moins 1
    }

    @Test fun commandesSimples() {
        assertEquals("R", Protocole.repos())
        assertEquals("X 0", Protocole.couple(false))
        assertEquals("X 1", Protocole.couple(true))
        assertEquals("H 1797071885", Protocole.heure(1797071885))
        assertEquals("M 17 300 300 Colle à bois", Protocole.minuteur(17, 300, 300, "Colle à bois"))
        assertEquals("K 17", Protocole.supprimerMinuteur(17))
        assertEquals("N Commander des vis M5", Protocole.note("Commander des vis M5"))
        assertEquals("P", Protocole.ping())
    }

    @Test fun uneLigneSansRetourEtBornee() {
        assertEquals("N ligne une ligne deux", Protocole.note("ligne une\nligne deux"))
        assertEquals(Protocole.LONGUEUR_MAX, Protocole.note("x".repeat(500)).length)
    }

    @Test fun decodeLesMessagesDeLEsp32() {
        assertEquals(Message.EtatServos(24.8, -12.4, 12.1, 34.0, true), Protocole.decoder("S 24.8 -12.4 12.1 34 1"))
        assertEquals(Message.EtatServos(0.0, -35.0, 11.9, 40.0, false), Protocole.decoder("S 0 -35 11.9 40 0\r\n"))
        assertEquals(Message.MinuteurArrete(17), Protocole.decoder("A 17"))
        assertEquals(Message.Alerte("temperature"), Protocole.decoder("! temperature"))
        assertEquals(Message.Pong, Protocole.decoder("P"))
        assertTrue(Protocole.decoder("S 1 2") is Message.Inconnu)
        assertTrue(Protocole.decoder("A x") is Message.Inconnu)
        assertTrue(Protocole.decoder("y ok 192.168.1.30") is Message.Inconnu)
    }

    @Test fun plusieursLignesParNotification() {
        val m = Protocole.decoderTout("P\nA 3\n")
        assertEquals(listOf(Message.Pong, Message.MinuteurArrete(3)), m)
    }
}
