package fr.maisonsigne.oscar.liaison

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.Build
import android.os.ParcelUuid
import android.util.Log
import java.util.UUID

/**
 * Client Bluetooth basse consommation vers l'ESP32 « OSCAR ».
 * Recherche l'appareil par son service (ou son nom), se connecte, s'abonne aux notifications,
 * et se reconnecte tout seul après une coupure.
 * Les autorisations Bluetooth sont demandées par l'activité avant le démarrage.
 */
@SuppressLint("MissingPermission")
class LiaisonBle(private val contexte: Context) : Liaison() {
    private val TAG = "OSCAR-BLE"
    private val service = UUID.fromString(Protocole.UUID_SERVICE)
    private val uuidCommande = UUID.fromString(Protocole.UUID_COMMANDE)
    private val uuidEtat = UUID.fromString(Protocole.UUID_ETAT)
    private val cccd = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

    private val adaptateur get() = (contexte.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager).adapter
    private var gatt: BluetoothGatt? = null
    private var carCommande: BluetoothGattCharacteristic? = null
    private var actif = false
    private var essais = 0
    private var enRecherche = false

    override fun demarrer() {
        if (actif) return
        actif = true
        essais = 0
        rechercher()
    }

    override fun arreter() {
        actif = false
        fil.removeCallbacksAndMessages(null)
        arreterRecherche()
        gatt?.close(); gatt = null
        connexionPerdue(EtatLiaison.ARRETEE)
    }

    private fun rechercher() {
        if (!actif) return
        val a = adaptateur
        if (a == null || !a.isEnabled) { Log.w(TAG, "Bluetooth éteint"); replanifier(); return }
        val scanner = a.bluetoothLeScanner ?: run { replanifier(); return }
        _etat.value = EtatLiaison.RECHERCHE
        val filtres = listOf(
            ScanFilter.Builder().setServiceUuid(ParcelUuid(service)).build(),
            ScanFilter.Builder().setDeviceName(Protocole.NOM_BLE).build(),
        )
        val reglage = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
        try {
            scanner.startScan(filtres, reglage, recherche)
            enRecherche = true
        } catch (e: Exception) { Log.w(TAG, "Recherche impossible", e); replanifier(); return }
        // Pas trouvé en 12 s : on arrête et on recommence un peu plus tard (économie d'énergie)
        fil.postDelayed({ if (enRecherche) { arreterRecherche(); replanifier() } }, 12_000)
    }

    private fun arreterRecherche() {
        if (!enRecherche) return
        enRecherche = false
        try { adaptateur?.bluetoothLeScanner?.stopScan(recherche) } catch (_: Exception) { }
    }

    private fun replanifier() {
        if (!actif) return
        essais++
        val attente = minOf(1000L * essais, 10_000L)
        fil.postDelayed({ rechercher() }, attente)
    }

    private val recherche = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            fil.post {
                if (!enRecherche) return@post
                arreterRecherche()
                Log.i(TAG, "ESP32 trouvé : ${result.device.address}")
                connecter(result.device)
            }
        }
        override fun onScanFailed(errorCode: Int) {
            Log.w(TAG, "Échec de la recherche ($errorCode)")
            fil.post { enRecherche = false; replanifier() }
        }
    }

    private fun connecter(appareil: BluetoothDevice) {
        _etat.value = EtatLiaison.CONNEXION
        gatt?.close()
        gatt = appareil.connectGatt(contexte, false, rappels, BluetoothDevice.TRANSPORT_LE)
    }

    private val rappels = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            fil.post {
                if (newState == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                    Log.i(TAG, "Connecté")
                    g.requestConnectionPriority(BluetoothGatt.CONNECTION_PRIORITY_HIGH)
                    if (!g.requestMtu(185)) g.discoverServices()
                } else {
                    Log.i(TAG, "Déconnecté (statut $status)")
                    carCommande = null
                    g.close(); if (gatt === g) gatt = null
                    connexionPerdue(if (actif) EtatLiaison.RECHERCHE else EtatLiaison.ARRETEE)
                    replanifier()
                }
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            fil.post { g.discoverServices() }
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            fil.post {
                val s = g.getService(service)
                val cmd = s?.getCharacteristic(uuidCommande)
                val et = s?.getCharacteristic(uuidEtat)
                if (cmd == null || et == null) { Log.w(TAG, "Service OSCAR absent"); g.disconnect(); return@post }
                carCommande = cmd
                g.setCharacteristicNotification(et, true)
                val d = et.getDescriptor(cccd)
                if (d == null) { essais = 0; connexionEtablie(); return@post }
                ecrireDescripteur(g, d, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
            }
        }

        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            fil.post { essais = 0; connexionEtablie() }
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            fil.post { ecritureTerminee() }
        }

        @Deprecated("Android 12 et avant")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            @Suppress("DEPRECATION") val v = c.value ?: return
            val texte = String(v, Charsets.UTF_8)
            fil.post { recevoir(texte) }
        }

        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray) {
            val texte = String(value, Charsets.UTF_8)
            fil.post { recevoir(texte) }
        }
    }

    @Suppress("DEPRECATION")
    private fun ecrireDescripteur(g: BluetoothGatt, d: BluetoothGattDescriptor, valeur: ByteArray) {
        if (Build.VERSION.SDK_INT >= 33) g.writeDescriptor(d, valeur)
        else { d.value = valeur; g.writeDescriptor(d) }
    }

    @Suppress("DEPRECATION")
    override fun ecrire(ligne: String, sansReponse: Boolean) {
        val g = gatt; val c = carCommande
        if (g == null || c == null) { ecritureEnCours = false; return }
        val octets = ligne.toByteArray(Charsets.UTF_8)
        val type = if (sansReponse) BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE else BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
        val ok = if (Build.VERSION.SDK_INT >= 33) {
            g.writeCharacteristic(c, octets, type) == BluetoothGatt.GATT_SUCCESS
        } else {
            c.writeType = type; c.value = octets; g.writeCharacteristic(c)
        }
        // Écriture refusée (pile occupée) : on réessaie un peu plus tard
        if (!ok) fil.postDelayed({ ecritureTerminee() }, 30)
    }
}
