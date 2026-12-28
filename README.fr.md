# Flycast Vita GXM — Émulateur Dreamcast pour PS Vita

[English](README.md) · **Français** · [Recompilateur SH-4](docs/SH4.md#français) · [Historique](CHANGELOG.md) · [Feuille de route](ROADMAP.md)

**Flycast Vita GXM** est un portage expérimental de l’émulateur Sega Dreamcast [Flycast](https://github.com/flyinghead/flycast) sur PlayStation Vita. Il utilise l’API graphique native **GXM** de la PS Vita et recompile les instructions du processeur Dreamcast **SH-4** en code **ARMv7**.

Le dépôt contient le **code source uniquement**. Aucun VPK précompilé, BIOS ou jeu n’est fourni.

## Quelle branche choisir ?

| Branche | Version | Usage |
| --- | --- | --- |
| [main](https://github.com/fredredhat/flycast-vita-gxm/tree/main) | SH4-REG04 | Point de départ pour compiler et tester le rendu sur Vita |
| [experimental](https://github.com/fredredhat/flycast-vita-gxm/tree/experimental) | SH4-MEM01 | Essais sur les accès mémoire du recompilateur SH-4 |

Les deux branches proposent le rendu GXM au format 4:3, le son stéréo et un compteur d’images par seconde (FPS). Les sondes DIAG04 sont absentes. Les performances de ces versions sur Vita restent à mesurer.

Depuis TA-OPT01, REG04 intègre des corrections arithmétiques et des optimisations SSA. Le recompilateur ARM32 peut réutiliser un registre flottant dès sa dernière lecture. L’identifiant Vita de REG04 est `FGXS00204`.

Portage GXM par **MR-XYZ**, avec l’aide de ChatGPT d’OpenAI. Voir les [crédits](CREDITS.md) et la [licence](LICENSE).

## Compiler sous Fedora ou une autre distribution Linux

Installez Python 3, Git, CMake, Ninja, [VitaSDK](https://vitasdk.org/) et les dépendances Vita du portage. Définissez VITASDK selon votre installation. À la racine du dépôt, exécutez

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
bash build-vita.sh
```

Le script reprend les options ON/OFF de la compilation de TA-OPT01. Certaines bibliothèques externes et certains chemins peuvent nécessiter une configuration locale. La compilation depuis un dépôt vierge reste à valider. La cible locale est `build-vita-sh4-reg04/GXM41SH4REG04.vpk`.

## Tests graphiques

Vérifiez l’éclairage, les transparences et les polygones manquants. Pour isoler une régression, changez une seule option à la fois, par exemple `bash build-vita.sh -DGXM_TA_OPT01_NEON=OFF`. Les trois autres options TA se terminent par `DECODE`, `MEMORY` et `INDEX`.

Dans chaque signalement, indiquez la région du jeu, la scène exacte, la révision Git, les options de compilation et la fréquence du problème. L’éclairage dans Resident Evil 3 fait partie des points à examiner. Merci de ne joindre aucun jeu, BIOS ou renseignement personnel.
