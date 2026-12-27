# Flycast Vita GXM · SH4-MEM01

[Read in English](README.md) · [Crédits](CREDITS.md) · [SH4](docs/SH4.md#français) · [Changelog](CHANGELOG.md) · [Roadmap](ROADMAP.md)

**Version expérimentale pour PlayStation Vita, distribuée sous forme de code source.** Ce portage utilise l’API graphique native GXM pour afficher les jeux Dreamcast. Ce dépôt ne distribue aucun VPK précompilé, BIOS ou jeu.

**Branche `experimental` · SH4-MEM01 · `FGXS00401`**

MEM01 reprend REG04 et cherche à limiter les rechargements de registres entiers quand les cinq registres ARM disponibles sont occupés. Le traitement des accès mémoire du jeu reste inchangé.

La branche [main](https://github.com/fredredhat/flycast-vita-gxm/tree/main) contient REG04. La branche [experimental](https://github.com/fredredhat/flycast-vita-gxm/tree/experimental) contient MEM01. Les deux conservent le rendu GXM, le format 4:3, le son stéréo et le compteur FPS. Les sondes DIAG04 sont absentes. Les performances sur Vita restent à mesurer.

Portage GXM par **MR-XYZ**, avec l’aide de ChatGPT d’OpenAI. Voir les [crédits](CREDITS.md) et la [licence](LICENSE).

## Compiler sous Fedora ou une autre distribution Linux

Installez Python 3, Git, CMake, Ninja, [VitaSDK](https://vitasdk.org/) et les dépendances Vita du portage. Définissez VITASDK selon votre installation. À la racine du dépôt, exécutez

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
bash build-vita.sh
```

Le script reprend les options ON/OFF de la compilation de TA-OPT01. Certaines bibliothèques externes et certains chemins peuvent nécessiter une configuration locale. La compilation depuis un dépôt vierge reste à valider. La cible locale est `build-vita-sh4-mem01/GXM41SH4MEM01.vpk`.

## Tests graphiques

Vérifiez l’éclairage, les transparences et les polygones manquants. Pour isoler une régression, changez une seule option à la fois, par exemple `bash build-vita.sh -DGXM_TA_OPT01_NEON=OFF`. Les trois autres options TA se terminent par `DECODE`, `MEMORY` et `INDEX`.

Dans chaque signalement, indiquez la région du jeu, la scène exacte, la révision Git, les options de compilation et la fréquence du problème. L’éclairage dans Resident Evil 3 fait partie des points à examiner. Merci de ne joindre aucun jeu, BIOS ou renseignement personnel.
