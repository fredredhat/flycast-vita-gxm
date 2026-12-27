# SH4 · ARM32

[English](#english) · [Français](#français)

## English

The SH4 decoder produces SHIL operations. The SSA pass in [ssa.h](../core/hw/sh4/dyna/ssa.h) numbers successive values of each register. The [allocator](../core/hw/sh4/dyna/ssa_regalloc_opt03.h) chooses host registers before [ARM emission](../core/rec-ARM/rec_arm.cpp).

REG04 can reuse a temporary scalar VFP source when the next 32 operations prove it will be overwritten before another read. Memory accesses, bank switches and delay slots stop this new optimization. Keep `GXM_SH4_OPT01_REGISTERS` enabled to suppress redundant moves between identical host registers.

On 1,024 synthetic VFP blocks, REG03 and REG04 produced identical final states. Modeled copies fell from 21,323 to 20,172 with 17,873 loads and 22,758 stores in both runs. The separate integer arithmetic suite found no mismatches in 6,550 cases.

These Linux tests simulate allocation and data movement. They do not execute generated ARM code or measure Vita FPS. See the [test plan](../ROADMAP.md).

## Français

Le décodeur SH4 produit des opérations SHIL. La passe SSA de [ssa.h](../core/hw/sh4/dyna/ssa.h) numérote les valeurs successives de chaque registre. L’[allocateur](../core/hw/sh4/dyna/ssa_regalloc_opt03.h) choisit les registres physiques avant la [génération du code ARM](../core/rec-ARM/rec_arm.cpp).

REG04 peut réutiliser une source VFP scalaire temporaire si les 32 opérations suivantes permettent de confirmer sa réécriture avant toute nouvelle lecture. Les accès mémoire, changements de banque et créneaux de retard interrompent cette nouvelle optimisation. Conserver `GXM_SH4_OPT01_REGISTERS` pour supprimer les copies entre registres physiques identiques.

Sur 1 024 blocs VFP synthétiques, REG03 et REG04 donnent les mêmes états finaux. Les copies simulées passent de 21 323 à 20 172 avec 17 873 chargements et 22 758 écritures dans les deux cas. Les 6 550 cas arithmétiques entiers n’ont révélé aucun écart.

Ces tests sous Linux simulent l’allocation et les transferts de données. Ils n’exécutent pas le code ARM généré et ne mesurent pas les FPS sur Vita. Voir le [protocole d’essai](../ROADMAP.md).
