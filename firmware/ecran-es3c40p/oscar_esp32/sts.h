// ─────────────────────────────────────────────────────────────────────────────
//  Pilote minimal des servos Feetech STS (ST3215) sur bus série demi-duplex.
//  Trame : FF FF ID LONGUEUR INSTRUCTION PARAMÈTRES… SOMME
//  Les mots de 16 bits sont envoyés poids faible d'abord (série STS).
//  Le module ne dépend que d'un objet « Stream », ce qui permet de le tester
//  sur ordinateur (voir tests/test_sts.cpp).
// ─────────────────────────────────────────────────────────────────────────────
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace sts {

// Instructions
constexpr uint8_t PING = 0x01, LIRE = 0x02, ECRIRE = 0x03, ECRITURE_SYNCHRO = 0x83;
// Registres de la table mémoire STS
constexpr uint8_t REG_ID = 5, REG_VERROU = 55, REG_COUPLE = 40, REG_ACCEL = 41, REG_POSITION_CIBLE = 42,
                  REG_POSITION = 56, REG_TENSION = 62, REG_TEMPERATURE = 63,
                  REG_EN_MOUVEMENT = 66;

// Somme de contrôle : complément à un de la somme de ID, longueur, instruction et paramètres.
inline uint8_t somme(const uint8_t* trame, size_t n) {
  uint16_t s = 0;
  for (size_t i = 2; i < n; ++i) s += trame[i];  // on saute FF FF
  return (uint8_t)(~s);
}

// Construit une trame dans « sortie » ; renvoie sa longueur totale.
inline size_t construire(uint8_t* sortie, uint8_t id, uint8_t instruction,
                         const uint8_t* params, uint8_t nParams) {
  sortie[0] = 0xFF; sortie[1] = 0xFF; sortie[2] = id;
  sortie[3] = nParams + 2; sortie[4] = instruction;
  for (uint8_t i = 0; i < nParams; ++i) sortie[5 + i] = params[i];
  size_t n = 5 + nParams;
  sortie[n] = somme(sortie, n);
  return n + 1;
}

// Position signée → 16 bits STS (bit 15 = signe).
inline uint16_t encoderPosition(int32_t p) {
  return p < 0 ? (uint16_t)((-p) | 0x8000) : (uint16_t)p;
}
inline int32_t decoderPosition(uint16_t v) {
  return (v & 0x8000) ? -(int32_t)(v & 0x7FFF) : (int32_t)v;
}

// Paramètres d'un ordre de position : accélération, position, temps (0), vitesse.
inline void paramsPosition(uint8_t* p7, int32_t position, uint16_t vitesse, uint8_t accel) {
  uint16_t pos = encoderPosition(position);
  p7[0] = accel;
  p7[1] = pos & 0xFF;  p7[2] = pos >> 8;
  p7[3] = 0;           p7[4] = 0;              // temps : non utilisé
  p7[5] = vitesse & 0xFF; p7[6] = vitesse >> 8;
}

#ifdef ARDUINO
#include <Arduino.h>

class Bus {
 public:
  void begin(Stream& s, bool echo) { port_ = &s; echo_ = echo; }

  bool ping(uint8_t id) {
    uint8_t t[8]; size_t n = construire(t, id, PING, nullptr, 0);
    envoyer(t, n);
    uint8_t r[1]; return recevoir(id, r, 0);
  }

  void couple(uint8_t id, bool actif) {
    uint8_t p[2] = {REG_COUPLE, (uint8_t)(actif ? 1 : 0)};
    uint8_t t[16]; envoyer(t, construire(t, id, ECRIRE, p, 2));
    uint8_t r[1]; recevoir(id, r, 0);
  }

  // Ordre de position pour deux servos en une seule trame (écriture synchronisée).
  void positions2(uint8_t idA, int32_t posA, uint8_t idB, int32_t posB,
                  uint16_t vitesse, uint8_t accel) {
    uint8_t p[2 + 2 * 8];
    p[0] = REG_ACCEL; p[1] = 7;
    p[2] = idA; paramsPosition(&p[3], posA, vitesse, accel);
    p[10] = idB; paramsPosition(&p[11], posB, vitesse, accel);
    uint8_t t[32]; envoyer(t, construire(t, 0xFE, ECRITURE_SYNCHRO, p, sizeof p));
    // pas de réponse à une écriture synchronisée
  }

  // Écriture d'un octet avec accusé de réception
  bool ecrireOctet(uint8_t id, uint8_t reg, uint8_t valeur) {
    uint8_t p[2] = {reg, valeur};
    uint8_t t[16]; envoyer(t, construire(t, id, ECRIRE, p, 2));
    uint8_t r[1]; return recevoir(id, r, 0);
  }

  // Change l'identifiant d'un servo (mémoire permanente : on déverrouille, écrit, reverrouille)
  bool changerId(uint8_t ancien, uint8_t nouveau) {
    if (!ecrireOctet(ancien, REG_VERROU, 0)) return false;
    ecrireOctet(ancien, REG_ID, nouveau);
    delay(20);
    return ecrireOctet(nouveau, REG_VERROU, 1);
  }

  // Recentrage : la position actuelle devient 2048, le milieu de la course du servo.
  // Le servo enregistre le décalage dans sa mémoire permanente (EEPROM).
  bool recentrer(uint8_t id) {
    if (!ecrireOctet(id, REG_VERROU, 0)) return false;
    bool ok = ecrireOctet(id, REG_COUPLE, 128);
    delay(50);
    ecrireOctet(id, REG_VERROU, 1);
    return ok;
  }

  bool lireOctet(uint8_t id, uint8_t reg, uint8_t& v) { return lire(id, reg, &v, 1); }

  bool lirePosition(uint8_t id, int32_t& pos) {
    uint8_t d[2]; if (!lire(id, REG_POSITION, d, 2)) return false;
    pos = decoderPosition(d[0] | (d[1] << 8)); return true;
  }
  bool lireTensionTemp(uint8_t id, float& volts, int& degres) {
    uint8_t d[2]; if (!lire(id, REG_TENSION, d, 2)) return false;
    volts = d[0] / 10.0f; degres = d[1]; return true;
  }

 private:
  Stream* port_ = nullptr;
  bool echo_ = false;

  void envoyer(const uint8_t* t, size_t n) {
    while (port_->available()) port_->read();  // on vide l'entrée
    port_->write(t, n);
    port_->flush();
    if (echo_) {  // on jette l'écho de notre propre trame
      uint32_t t0 = millis(); size_t lus = 0;
      while (lus < n && millis() - t0 < 5) if (port_->available()) { port_->read(); ++lus; }
    }
  }

  bool lire(uint8_t id, uint8_t reg, uint8_t* donnees, uint8_t n) {
    uint8_t p[2] = {reg, n};
    uint8_t t[16]; envoyer(t, construire(t, id, LIRE, p, 2));
    return recevoir(id, donnees, n);
  }

  // Attend la réponse FF FF ID LONG ERREUR DONNÉES… SOMME
  bool recevoir(uint8_t id, uint8_t* donnees, uint8_t n) {
    uint8_t r[32]; size_t lus = 0, attendu = 6 + n;
    uint32_t t0 = millis();
    while (millis() - t0 < 10 && lus < attendu) {
      if (!port_->available()) continue;
      uint8_t c = port_->read();
      if (lus < 2 && c != 0xFF) { lus = 0; continue; }  // recherche de l'en-tête
      if (lus == 2 && c == 0xFF) continue;               // FF supplémentaire toléré
      r[lus++] = c;
    }
    if (lus < attendu || r[2] != id || r[3] != n + 2) return false;
    if (r[attendu - 1] != somme(r, attendu - 1)) return false;
    for (uint8_t i = 0; i < n; ++i) donnees[i] = r[5 + i];
    return true;
  }
};
#endif

}  // namespace sts
