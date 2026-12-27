# SH4 · ARM32

[English](#english) · [Français](#français)

## English

The SH4 decoder produces SHIL operations. The SSA pass in [ssa.h](../core/hw/sh4/dyna/ssa.h) numbers successive values of each register. The [allocator](../core/hw/sh4/dyna/ssa_regalloc_opt03.h) chooses host registers before [ARM emission](../core/rec-ARM/rec_arm.cpp).

REG04 can reuse a temporary scalar VFP source when the next 32 operations prove it will be overwritten before another read. Memory accesses, bank switches and delay slots stop this new optimization. Keep `GXM_SH4_OPT01_REGISTERS` enabled to suppress redundant moves between identical host registers.

On 1,024 synthetic VFP blocks, REG03 and REG04 produced identical final states. Modeled copies fell from 21,323 to 20,172 with 17,873 loads and 22,758 stores in both runs. The separate integer arithmetic suite found no mismatches in 6,550 cases.

MEM01 targets MOV32, ADD, SUB, AND, OR and XOR on general-purpose registers. It loads a missing operand into the old destination slot when the destination is overwritten and the operand has no later scalar read in that SSA version. It skips delay slots and MMU operation. Both names remain mapped until the instruction finishes. No guest memory read or write is removed.

On 2,048 synthetic integer blocks with ALLOC and KEEP enabled, simulated context loads fell from 34,505 to 33,956 and stores from 28,715 to 28,598. The final states matched. The floating-point counts were unchanged.

These Linux tests simulate allocation and data movement. They do not execute generated ARM code or measure Vita FPS. See the [test plan](../ROADMAP.md).

## Français

Le décodeur SH4 produit des opérations SHIL. La passe SSA de [ssa.h](../core/hw/sh4/dyna/ssa.h) numérote les valeurs successives de chaque registre. L’[allocateur](../core/hw/sh4/dyna/ssa_regalloc_opt03.h) choisit les registres physiques avant la [génération du code ARM](../core/rec-ARM/rec_arm.cpp).

REG04 peut réutiliser une source VFP scalaire temporaire si les 32 opérations suivantes permettent de confirmer sa réécriture avant toute nouvelle lecture. Les accès mémoire, changements de banque et créneaux de retard interrompent cette nouvelle optimisation. Conserver `GXM_SH4_OPT01_REGISTERS` pour supprimer les copies entre registres physiques identiques.

Sur 1 024 blocs VFP synthétiques, REG03 et REG04 donnent les mêmes états finaux. Les copies simulées passent de 21 323 à 20 172 avec 17 873 chargements et 22 758 écritures dans les deux cas. Les 6 550 cas arithmétiques entiers n’ont révélé aucun écart.

MEM01 cible MOV32, ADD, SUB, AND, OR et XOR sur les registres généraux. Il charge un opérande manquant dans la destination si son ancienne valeur peut être écrasée et si cette version SSA de l’opérande ne sera plus lue. Il exclut les créneaux de retard et le mode MMU. Les deux noms restent associés au registre jusqu’à la fin de l’instruction. Les lectures et écritures du jeu restent intactes.

Sur 2 048 blocs entiers synthétiques avec ALLOC et KEEP actifs, les chargements simulés du contexte passent de 34 505 à 33 956 et les écritures de 28 715 à 28 598. Les états finaux concordent. Les comptes flottants restent identiques.

Ces tests sous Linux simulent l’allocation et les transferts de données. Ils n’exécutent pas le code ARM généré et ne mesurent pas les FPS sur Vita. Voir le [protocole d’essai](../ROADMAP.md).
