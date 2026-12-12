# OSCAR V1 · matériel et câblage

## Composants principaux

| Fonction | Composant | Rôle |
| --- | --- | --- |
| Visage et cerveau | Samsung Galaxy S23 Ultra | Yeux animés, suivi du visage par la caméra frontale, voix via Gemini Live, commande des Shelly |
| Écran de contrôle | Hosyond / LCDWIKI ES3C40P | ESP32-S3R8 (8 Mo de PSRAM, 16 Mo de flash), écran IPS 4" ST7796S en 320 × 480, tactile capacitif FT6336U |
| Liaison servos | Adaptateur de servos à bus Waveshare | Convertit l'UART de l'ESP32 en bus série demi-duplex pour les servos |
| Cou | 2 servos à bus Waveshare ST3215 | Axe panoramique et axe d'inclinaison, alimentés en 12 V |
| Alimentation | Alimentation 12 V + convertisseurs USB-C | 12 V pour les servos, 5 V USB-C pour la carte écran et le téléphone |

## Ressources de la carte ES3C40P utilisées

- **Port UART** (5 V, GND, TX, RX) : vers l'adaptateur de servos.
- **Port I2C** : réservé pour un capteur ultérieur.
- **Sortie haut-parleur** (petit HP fourni) : bips et alertes.
- **BLE de l'ESP32-S3** : dialogue avec le téléphone.
- Lecteur de carte SD, LED RVB, prise batterie : non utilisés pour l'instant.

> Le brochage exact (numéros de GPIO du port UART, du tactile et de l'amplificateur) est à confirmer à partir du pack de démos officiel de l'ES3C40P (lcdwiki.com) avant d'écrire le firmware.

## Principe de fonctionnement

1. Le téléphone détecte et suit le visage, puis calcule l'orientation souhaitée de la tête.
2. Il envoie les consignes d'angle à la carte écran en BLE.
3. La carte écran transmet les positions aux deux servos ST3215 par le bus série, et affiche l'état du robot (connexion, angles, alertes).
4. L'écran tactile permet de reprendre la main : centrage, arrêt des servos, réglages.

## Points ouverts

- confirmation du brochage de l'ES3C40P ;
- protocole BLE entre l'application et la carte (format des trames d'angle) ;
- butées logicielles des deux axes, à mesurer sur la mécanique montée.
