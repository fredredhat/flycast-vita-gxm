# Changelog / Historique

## SH4-MEM01 · experimental

**EN** Reuse an overwritten ARM destination for a missing last-use integer source. Includes all REG04 changes. Local title ID `FGXS00401`.

**FR** Réutilisation de la destination ARM pour charger un entier manquant à sa dernière lecture. Reprend toutes les modifications de REG04. Identifiant local `FGXS00401`.

## SH4-REG04 · main

| Stage / Étape | English | Français |
|---|---|---|
| FIX01 | Correct SHLD for negative multiples of 32 and retain 16-bit multiply semantics for a multiplier of one. | Corrige SHLD pour les multiples négatifs de 32 et préserve les multiplications 16 bits par un. |
| SSA01 | Simplify expressions before dead code removal. | Simplifie les expressions avant de supprimer le code mort. |
| REG01 | Index future integer reads to guide register eviction. | Indexe les lectures futures pour choisir le registre entier à libérer. |
| REG02 | Reuse clean scalar floating-point sources at last use. | Réutilise les sources flottantes scalaires à leur dernière lecture si la mémoire est à jour. |
| REG03 | Allow a previously allocated destination when its old value can be discarded. | Accepte une destination déjà attribuée si son ancienne valeur est devenue inutile. |
| REG04 | Extend reuse to a temporary with a proven scalar overwrite. | Étend la réutilisation aux valeurs temporaires dont la réécriture scalaire est confirmée. |

## TA-OPT01

[Initial source snapshot / Première publication des sources](https://github.com/fredredhat/flycast-vita-gxm/tree/32b821f50f0b9de60b0a459e0da917253b4ae20c) · AICA-OPT02 + TA-OPT01.
