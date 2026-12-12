"""Génère oscar_esp32/appareils.h à partir du relevé Shelly (shelly_appareils.json).

Usage : python generer_appareils.py   (depuis ce dossier)
Le relevé ne contient aucun secret : la clé cloud et le mot de passe Wi-Fi se
saisissent dans la page de réglages d'OSCAR et restent dans la carte.
"""
import json
import os

ICI = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(ICI, "shelly_appareils.json")
CIBLE = os.path.join(ICI, "..", "oscar_esp32", "appareils.h")

# Capteur de référence de chaque pièce (température affichée en grand)
REFERENCES = {
    "Séjour": "H&t salon",
    "Cuisine": "H&T Cuisine",
    "Notre chambre": "H&T BT Chambre",
    "Chambre Gabin": "H&T BT Gabin",
    "Bureau": "H&T BT Bureau",
    "Sous-sol": "H&T S.sol",
    "Atelier": "H&T BT Atelier",
    "Extérieur": "Weather Station",
}
# Commandes qui demandent une confirmation à l'écran
A_CONFIRMER = {"Portail", "Porte Garage", "Chaudière"}


def genre(a):
    """Type d'appareil et façon de le commander."""
    ref, cat = a["reference"], a["categorie"]
    if cat == "gateway":
        return "PASSERELLE"
    if cat == "thermostat":
        return "RADIATEUR"
    if cat == "camera":
        return "CAMERA"
    if cat == "button":
        return "BOUTON"
    if cat == "virtual_device":
        return "ALARME"
    if cat == "light":
        return "AMPOULE"
    if ref.startswith("SAWD"):
        return "ECRAN_MURAL"
    if ref.startswith("SNPL"):
        return "PRISE"
    if ref == "SNSW-001P16EU":
        return "RELAIS_MESURE"
    if ref.startswith("SNSW"):
        return "RELAIS"
    if ref.startswith("SNSN"):
        return "FUMEE"
    if ref.startswith("SBDW"):
        return "PORTE"
    if ref.startswith("SBWS"):
        return "METEO"
    if ref.startswith("SBHT") or ref.startswith("S3SN"):
        return "THERMO"
    raise ValueError(f"Type inconnu : {a['nom']} ({ref}, {cat})")


def sur_pile(g, a):
    return g in ("THERMO", "FUMEE", "PORTE", "BOUTON", "RADIATEUR", "METEO")


def c(s):
    """Chaîne C échappée (UTF-8 conservé)."""
    return '"' + (s or "").replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    with open(SOURCE, encoding="utf-8") as f:
        d = json.load(f)
    pieces = [p for p in d["ordre_des_pages"] if p not in ("Accueil", "Alertes", "Servos")]
    lignes = []
    for a in d["appareils"]:
        g = genre(a)
        piece = a["page"]
        if piece not in pieces:
            raise ValueError(f"Pièce inconnue : {piece}")
        comp = a["canal_ou_composant"]
        composant = int(comp) if comp.isdigit() else 0
        gen = a["generation"]
        generation = int(gen) if gen.isdigit() else 0   # 0 : appareil BLU vu par le cloud
        lignes.append(
            "  {%s, %d, appareil::%s, %s, %s, %s, %d, %d, %s, %s, %s},"
            % (
                c(a["nom"]), pieces.index(piece), g, c(a["id_cloud_a_interroger"]),
                c(a["ip"]), c(a["id_cloud"]), generation, composant,
                "true" if sur_pile(g, a) else "false",
                "true" if a["nom"] in A_CONFIRMER else "false",
                "true" if REFERENCES.get(piece) == a["nom"] else "false",
            )
        )
    ids = sorted({a["id_cloud_a_interroger"] for a in d["appareils"] if genre(a) != "RADIATEUR"})
    with open(CIBLE, "w", encoding="utf-8", newline="\n") as f:
        f.write("// Généré par outils/generer_appareils.py depuis outils/shelly_appareils.json : ne pas modifier à la main.\n")
        f.write(f"// Relevé : {d['releve']}. Aucun secret ici (clé cloud et Wi-Fi dans la page de réglages).\n")
        f.write("#pragma once\n#include \"maison.h\"\n\nnamespace maison {\n\n")
        f.write(f"constexpr int NB_PIECES = {len(pieces)};\n")
        f.write("constexpr const char* PIECES[NB_PIECES] = {" + ", ".join(c(p) for p in pieces) + "};\n\n")
        f.write("// nom, pièce, type, id cloud à interroger, IP locale, id cloud propre, génération, composant,\n")
        f.write("// sur pile, commande à confirmer, capteur de référence de la pièce\n")
        f.write(f"constexpr int NB_APPAREILS = {len(lignes)};\n")
        f.write("const Appareil APPAREILS[NB_APPAREILS] = {\n" + "\n".join(lignes) + "\n};\n\n")
        f.write(f"// Identifiants cloud distincts à interroger (les radiateurs passent par leur passerelle)\n")
        f.write(f"constexpr int NB_IDS_CLOUD = {len(ids)};\n")
        f.write("constexpr const char* IDS_CLOUD[NB_IDS_CLOUD] = {\n  " + ",\n  ".join(c(i) for i in ids) + "\n};\n\n")
        f.write("}  // namespace maison\n")
    print(f"{len(lignes)} appareils, {len(pieces)} pièces, {len(ids)} identifiants cloud -> {os.path.normpath(CIBLE)}")


if __name__ == "__main__":
    main()
