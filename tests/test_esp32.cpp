// Tests sur ordinateur du pilote STS et du décodage des commandes.
// g++ -std=c++17 -I../firmware/ecran-es3c40p/oscar_esp32 test_esp32.cpp -o test && ./test
#include <cassert>
#include <cstdio>
#include <cmath>
#include "sts.h"
#include "protocole.h"
#include "shelly.h"
using namespace protocole;

int main() {
  // Trame PING du servo 1 : FF FF 01 02 01 FB (exemple de la documentation Feetech)
  uint8_t t[16]; size_t n = sts::construire(t, 1, sts::PING, nullptr, 0);
  uint8_t attendu[] = {0xFF, 0xFF, 0x01, 0x02, 0x01, 0xFB};
  assert(n == 6); for (size_t i = 0; i < n; ++i) assert(t[i] == attendu[i]);

  // Lecture de la position du servo 1 : FF FF 01 04 02 38 02 BE
  uint8_t p[2] = {56, 2}; n = sts::construire(t, 1, sts::LIRE, p, 2);
  uint8_t lire[] = {0xFF, 0xFF, 0x01, 0x04, 0x02, 0x38, 0x02, 0xBE};
  for (size_t i = 0; i < n; ++i) assert(t[i] == lire[i]);

  // Positions signées
  assert(sts::encoderPosition(2048) == 2048);
  assert(sts::encoderPosition(-10) == (10 | 0x8000));
  assert(sts::decoderPosition(10 | 0x8000) == -10);

  // Ordre de position : accélération, position poids faible d'abord, temps nul, vitesse
  uint8_t q[7]; sts::paramsPosition(q, 2048 + 512, 1000, 40);
  assert(q[0] == 40 && q[1] == 0x00 && q[2] == 0x0A && q[3] == 0 && q[4] == 0 && q[5] == 0xE8 && q[6] == 0x03);

  // Commandes
  Commande c = decoder("T 12.5 -20 60");
  assert(c.type == Type::Cible && c.a == 12.5f && c.b == -20 && c.c == 60);
  c = decoder("T 5 3"); assert(c.type == Type::Cible && c.c == 50);
  c = decoder("T 5"); assert(c.type == Type::Inconnue);
  c = decoder("M 17 300 300 Colle à bois\n");
  assert(c.type == Type::Minuteur && c.id == 17 && c.a == 300 && c.b == 300 && c.texte == "Colle à bois");
  c = decoder("K 17"); assert(c.type == Type::SupprMinuteur && c.id == 17);
  c = decoder("N Commander les vis M5"); assert(c.type == Type::Note && c.texte == "Commander les vis M5");
  c = decoder("H 1797070000"); assert(c.type == Type::Heure && std::fabs(c.a - 1797070000.0f) < 200);
  c = decoder("R"); assert(c.type == Type::Repos);
  c = decoder("Z ?"); assert(c.type == Type::Inconnue);

  // Conversion degrés → pas, avec butées
  assert(degresVersPas(0, -60, 10, 2048, 1) == 2048);
  assert(degresVersPas(90, -120, 120, 2048, 1) == 3072);
  assert(degresVersPas(90, -120, 120, 2048, -1) == 1024);
  assert(degresVersPas(45, -60, 10, 2048, 1) == degresVersPas(10, -60, 10, 2048, 1));  // butée haute
  assert(std::fabs(pasVersDegres(3072, 2048, 1) - 90) < 0.01);

  // Wi-Fi et Shelly
  c = decoder("Y Atelier Bois\tmot de passe!");
  assert(c.type == Type::Wifi && c.texte == "Atelier Bois" && c.texte2 == "mot de passe!");
  c = decoder("W 7 2 192.168.1.41 0 toggle");
  assert(c.type == Type::Shelly && c.id == 7 && c.a == 2 && c.adresse == "192.168.1.41" && c.b == 0 && c.texte2 == "toggle");
  c = decoder("W 7 2 192.168.1.41"); assert(c.type == Type::Inconnue);
  assert(shelly::requetes(1, 0, "on").ordre == "/relay/0?turn=on");
  assert(shelly::requetes(1, 1, "etat").ordre.empty() && shelly::requetes(1, 1, "etat").etat == "/relay/1");
  assert(shelly::requetes(2, 0, "off").ordre == "/rpc/Switch.Set?id=0&on=false");
  assert(shelly::requetes(2, 2, "toggle").ordre == "/rpc/Switch.Toggle?id=2");
  assert(shelly::requetes(2, 0, "etat").etat == "/rpc/Switch.GetStatus?id=0");
  assert(shelly::lireEtat(1, "{\"ison\": true, \"has_timer\":false}") == 1);
  assert(shelly::lireEtat(2, "{\"id\":0, \"source\":\"HTTP\", \"output\":false, \"apower\":0}") == 0);
  assert(shelly::lireEtat(2, "") == -1);

  puts("Tests ESP32 : tout est conforme.");
}
