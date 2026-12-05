# C116j — Chaîne gamma et luma PS4 pour le FXAA natif

Base `d747540` sur `dev-native`. En mode `BB_ADR007_TONEMAP=1`, l'hypothèse est que les programmes extraits de `bin.psarc` et recompilés par `bbgpu` peuvent exécuter la chaîne #48 → #51 → #52 à 1920×1080 et alimenter le FXAA du viewer en RGB sRGB et luma en alpha. Le marqueur `ADR-007 PS4 #48 -> #51 -> #52 -> FXAA rendered` suit la fin de la soumission Vulkan. La chaîne se replie sur `post.frag` si un prérequis manque.

## Interfaces prouvées

| Passe | Interface Vulkan set 0 | Source des descripteurs GCN | Cible |
| --- | --- | --- | --- |
| #51 `0x484cdbf5`, 264 octets | 0 SSBO, 1 champ de distorsion, 2 sortie #48, 3 flou de mouvement, 4 sampler | T# sortie #48 direct `s[0:7]`, S# direct `s[8:11]`, SRT via `s[12:13]`. Les lectures SMRD aux dwords 0, 8 et 16 chargent respectivement T# flou de mouvement, T# distorsion et V# constantes. | `R8G8B8A8_SRGB` |
| #52 `0x6bd1e015`, 96 octets | 0 sortie #51, 1 sampler | T# direct `s[0:7]`, S# direct `s[8:11]`. | `R8G8B8A8_UNORM` |

Les deux programmes utilisent l'export compressé `ABGR_FP16` et le paramètre interpolé 0 avec `PerVertexKHR` et `BaryCoordKHR`. Les registres d'interpolation perspective au centre valent `0x0002` dans le bloc `Shdr`. Dans le bloc push de 128 octets, #51 lit les 8 bits bas de `buf_offsets0.x` pour l'offset du SSBO. Le buffer natif commence à l'offset zéro. #52 ne lit aucun champ du bloc push.

La structure de la SRT #51 vient du GCN extrait. Les métadonnées T#/S#/V# viennent de la trace [C36, draw 132](C36_FOG_TONEMAP_TRACE.md#composition-finale--ps-0x484cdbf5-draw-132), avec les adresses supprimées. Les GLSL [#51](../scratch/c30_ps/484cdbf5.glsl) et [#52](../scratch/c30_ps/6bd1e015.glsl) définissent les formules. #51 élève le RGB en valeur absolue à la puissance 2,2 et écrit un alpha nul. La cible sRGB encode le résultat. #52 conserve le RGB échantillonné et calcule `0,299 × R + 0,587 × G + 0,114 × B` dans l'alpha. La [capture du graphe](../scratch/frame_1795861706.txt#L1391) identifie le FXAA PS4 en #53 (`0x749bbec9`).

## Conventions du viewer

Le viewer fournit un champ de distorsion nul et garde le masque `0x08` de C88 désactivé, ce qui neutralise le flou de mouvement alimenté par les passes #49 et #50 sur PS4. Le viewer expose à #52 les octets encodés par #51 via une vue UNORM de la même image. La capture PS4 montre une lecture sRGB en #52 suivie d'une cible sRGB en #53. Le viewer calcule la luma sur les octets encodés afin de conserver le contrat du FXAA natif, qui écrit directement dans une cible UNORM.

Chaque cible de la chaîne finit en `SHADER_READ_ONLY_OPTIMAL` avec une dépendance des écritures couleur vers les lectures fragment. La chaîne conserve la capture SRT requise par #48 depuis C116i. La validation Khronos et la capture visuelle sont confiées à la session principale.

## Validation

- Build Native avec `-Wall -Wextra -Werror` et `git diff --check` réussis.
- Natif opt-in, 1216/1216 assertions et sortie 0. Les deux nouvelles assertions vérifient l'extraction, la version SPIR-V 1.5 et les descripteurs. Le journal confirme la chaîne rendue sur le TEMPLE et la texture SDL directe. [Journal opt-in](../out/test-runs/native-lgbaavu1/runtime.log)
- Avec un chemin SRT #48 absent, 1216/1216 assertions et sortie 0. Le journal confirme le repli vers `post.frag` et le rendu temps réel. [Journal de repli](../out/test-runs/native-xkuewr_7/runtime.log)
