# Flycast Vita GXM · TA-OPT01

[Read in English](README.md) · [Crédits](CREDITS.md)

**Version expérimentale pour PlayStation Vita, distribuée sous forme de code source.** Ce portage utilise l’API graphique native GXM pour afficher les jeux Dreamcast. Ce dépôt ne distribue aucun VPK précompilé, BIOS ou jeu.

TA-OPT01 reprend AICA-OPT02 et modifie la façon dont le parseur du Tile Accelerator (TA) décode les sommets et construit les bandes de triangles dans `core/hw/pvr/ta_vtx.cpp`. Le traitement audio expérimental d’ARCH-OPT03 est absent de cette version.

## Compiler sous Linux

Installez Python 3, Git, CMake, Ninja, [VitaSDK](https://vitasdk.org/) et les dépendances Vita du portage. Définissez VITASDK selon votre installation. À la racine du dépôt, exécutez

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
bash build-ta-opt01.sh
```

Le script reprend les options ON/OFF de la compilation de TA-OPT01. Certaines bibliothèques externes et certains chemins peuvent nécessiter une configuration locale. La compilation depuis un dépôt vierge reste à valider. La cible locale est `build-vita-ta-opt01/GXM41TAOPT01.vpk`.

## Tests graphiques

Vérifiez l’éclairage, les transparences et les polygones manquants. Pour isoler une régression, changez une seule option à la fois, par exemple `bash build-ta-opt01.sh -DGXM_TA_OPT01_NEON=OFF`. Les trois autres options TA se terminent par `DECODE`, `MEMORY` et `INDEX`.

Dans chaque signalement, indiquez la région du jeu, la scène exacte, la révision Git, les options de compilation et la fréquence du problème. L’éclairage dans Resident Evil 3 fait partie des points à examiner. Merci de ne joindre aucun jeu, BIOS ou renseignement personnel.
