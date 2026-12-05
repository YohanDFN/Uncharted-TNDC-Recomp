# C31 — Inventaire complet d’une frame menu-temple

Date UTC : 2026-11-14T23:28:29.606482+00:00. Branche `dev-native`, HEAD `f428c7f2d67f2923f1a6a3a7cfb2d15aee64ce68`. Aucun commit créé.

## Hypothèse et méthode

Après la première observation du PS `0xecd20bdd`, le Flip suivant délimite le début d’une frame menu-temple dont tous les draws peuvent être inventoriés jusqu’au prochain Flip. Critère : `start=guest_flip`, `stop=guest_flip`, compteurs de frame consécutifs et plafond de 4000 non atteint.

Instrumentation temporaire dans `vk_rasterizer.cpp`, reprenant le point d’accroche `DrawRecord` et `OnGuestFlip` de C29. Une machine d’état attend le shader, puis le Flip de départ, puis agrège les draws jusqu’au Flip de fin sous mutex. Clé : `(vs_hash, ps_hash, blend0_enable, color_src, color_dst, depth_write)`. `first_order` commence à 1 ; indices = `regs.num_indices` comme en C29, même pour un draw non indexé. Un compteur supplémentaire à l’entrée de `DrawIndirectRecord` vérifie les appels indirects pendant cette fenêtre : **0**. Aucun accès guest ajouté, aucune modification du rendu demandée.

## Observation

Premier déclencheur : frame guest **827**. Capture : Flip **828 → 829**, **142 draws**, **41 clés**, **21 VS**, **39 PS** distincts. Arrêt `guest_flip`, plafond non atteint. Premier PS `0xecd20bdd` dans la frame enregistrée : ordre **109**, donc **108 draws** le précèdent.

Journal brut : [c31_full_frame_shaders.log](../scratch/c31_full_frame_shaders.log). Les compteurs guest correspondent à `g_guest_frames` ; le hook Flip précède son incrément, d’où le `+1` des bornes enregistrées.

### Couples blend activé / profondeur non écrite avant le shader cible

Les lignes ci-dessous ont `blend0_enable=1`, `depth_write=0` et une première apparition avant l’ordre 109. Les comptes/min/max restent les agrégats de la frame entière ; ils ne constituent pas une trace individuelle des draws.

| VS | PS | blend0_enable | color_src | color_dst | depth_write | draw_count | min_indices | max_indices | first_order |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0xf585649d | 0x84adaaea | 1 | 1 | 5 | 0 | 1 | 4 | 4 | 82 |
| 0x20e80630 | 0x1316fb95 | 1 | 1 | 1 | 0 | 24 | 6 | 6 | 84 |
| 0xf585649d | 0xb4fa3a82 | 1 | 1 | 5 | 0 | 1 | 4 | 4 | 108 |

### Inventaire entier, ordonné par première apparition

| VS | PS | blend0_enable | color_src | color_dst | depth_write | draw_count | min_indices | max_indices | first_order |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0x4f38cbc0 | 0xb1032a3f | 0 | 4 | 5 | 0 | 11 | 4 | 4 | 1 |
| 0x29667e38 | 0x8ecacdce | 0 | 1 | 1 | 1 | 3 | 171 | 672 | 8 |
| 0x77e58fb9 | 0x6bad08fd | 0 | 1 | 1 | 1 | 8 | 1143 | 10743 | 9 |
| 0x4dd98c91 | 0x48748b48 | 0 | 1 | 1 | 1 | 1 | 1110 | 1110 | 14 |
| 0x1a28c5a5 | 0xaf7b11bd | 0 | 1 | 1 | 1 | 1 | 615 | 615 | 20 |
| 0xf585649d | 0x68d3a820 | 0 | 4 | 5 | 0 | 5 | 4 | 4 | 21 |
| 0xa7fbc2a8 | 0x68d3a820 | 0 | 4 | 5 | 1 | 4 | 18 | 18 | 22 |
| 0xaab8a9a6 | 0x6ea82d46 | 0 | 1 | 1 | 1 | 34 | 171 | 10743 | 23 |
| 0xcf5e2718 | 0x274ab3cd | 0 | 1 | 1 | 1 | 2 | 615 | 615 | 51 |
| 0xf585649d | 0xf614041e | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 66 |
| 0x38a25ba5 | 0xc215c20d | 0 | 1 | 1 | 0 | 1 | 1110 | 1110 | 67 |
| 0xfaf6726b | 0x56f7ad4c | 0 | 1 | 1 | 0 | 2 | 171 | 504 | 68 |
| 0x50411a0b | 0x55af766b | 0 | 1 | 1 | 0 | 7 | 1143 | 10743 | 69 |
| 0xfaf6726b | 0x6d84e189 | 0 | 1 | 1 | 0 | 1 | 672 | 672 | 73 |
| 0x61c3eb5b | 0x8bfd9667 | 0 | 1 | 1 | 0 | 1 | 615 | 615 | 74 |
| 0x50411a0b | 0xf1ef5c58 | 0 | 1 | 1 | 0 | 1 | 3735 | 3735 | 79 |
| 0xf585649d | 0x5e0b720c | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 80 |
| 0xf585649d | 0xe743d3d2 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 81 |
| 0xf585649d | 0x84adaaea | 1 | 1 | 5 | 0 | 1 | 4 | 4 | 82 |
| 0xf585649d | 0x7d6cd44f | 0 | 4 | 5 | 1 | 1 | 4 | 4 | 83 |
| 0x20e80630 | 0x1316fb95 | 1 | 1 | 1 | 0 | 24 | 6 | 6 | 84 |
| 0xf585649d | 0xb4fa3a82 | 1 | 1 | 5 | 0 | 1 | 4 | 4 | 108 |
| 0xe1b17168 | 0xecd20bdd | 1 | 1 | 5 | 0 | 9 | 6 | 6 | 109 |
| 0xf585649d | 0xca8d55a3 | 0 | 4 | 5 | 1 | 1 | 4 | 4 | 118 |
| 0xf585649d | 0x81a0a982 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 119 |
| 0xf585649d | 0x9f801363 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 120 |
| 0x45a1b377 | 0x0a15b09b | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 121 |
| 0xf585649d | 0x784b6f74 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 122 |
| 0xf585649d | 0xe0eb379a | 0 | 4 | 5 | 1 | 1 | 4 | 4 | 123 |
| 0xf585649d | 0xf4b18264 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 124 |
| 0xf585649d | 0x4c610459 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 128 |
| 0xc6a961d5 | 0x435d0016 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 129 |
| 0xf585649d | 0x3371ae8d | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 131 |
| 0xf585649d | 0x484cdbf5 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 132 |
| 0xf585649d | 0x6bd1e015 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 133 |
| 0xf585649d | 0x749bbec9 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 134 |
| 0xe2af2e3e | 0x5f970563 | 1 | 4 | 5 | 0 | 1 | 6 | 6 | 135 |
| 0xfadcd6fe | 0x5f970563 | 1 | 4 | 5 | 0 | 1 | 6 | 6 | 136 |
| 0xad649c68 | 0x2e403aa4 | 1 | 4 | 5 | 0 | 2 | 276 | 2808 | 137 |
| 0xad649c68 | 0xf90eaf63 | 1 | 4 | 5 | 0 | 1 | 12 | 12 | 139 |
| 0xc680f967 | 0x1a231e1d | 1 | 4 | 5 | 0 | 3 | 6 | 6 | 140 |

## Restauration et validation

- Source restauré octet pour octet depuis la sauvegarde ; comparaison binaire et SHA-256 : `312f602819d1fcbacd4aac72d11cabb3966260ebbe0e3d91723be5e1e1fef8a6`. Aucun diff persistant du rasterizer.
- Builds diagnostic et final : compilation effective de `vk_rasterizer.cpp.obj`, lien et déploiement réussis. Lors de la première restauration, la copie conservait une date ancienne et Ninja indiquait `no work to do` ([journal](../scratch/c31-final-build-noop.log)). La date du source a ensuite été actualisée sans changer ses octets et le build final a réellement recompilé le fichier.
- Les invocations PowerShell de build ont retourné le code **1** malgré les étapes de compilation/lien et `Build and deployment successful!` ; les journaux contiennent un `NativeCommandError` associé à l’avertissement CMake CMP0167, ainsi que des avertissements de politiques/dépréciation. Le succès des étapes est établi par leur sortie et l’exécutable revalidé ; aucun code de sortie zéro du wrapper n’est revendiqué.
- `scratch/run_test.ps1 18`, diagnostic et final : **SelfTest 886**, **full-body 831**, **EngineTest 829/829**, **STOPPED_AFTER_TIMEOUT**. Aucun crash, Guest fault ou nouvelle assertion détecté dans les journaux conservés.
- Le runner peut laisser survivre `bb-probe` après son timeout. Le diagnostic a attendu de façon bornée l’écriture du journal complet après le retour du runner ; les survivants ont été arrêtés avant restauration et après le test final. La capture n’est donc pas présentée comme acquise nécessairement dans les 18 secondes du runner.
- `git diff --check` réussi. Aucun changement natif/viewer ; pas de validation visuelle requise. `.agents/`, les fichiers préexistants et `gpu/third_party/fsr-vulkan` préservés. Aucun commit.

Journaux : [build diagnostic](../scratch/c31-diagnostic-build.log), [test diagnostic](../scratch/c31-diagnostic-test-18.log), [runtime diagnostic](../scratch/c31-diagnostic-runtime-18.log), [build final](../scratch/c31-final-build.log), [test final](../scratch/c31-final-test-18.log), [runtime final](../scratch/c31-final-runtime-18.log). [Manifeste SHA-256](../scratch/c31-sha256.json), [patch temporaire](../scratch/c31-diagnostic.patch), [script](../scratch/c31_instrument.py).

Une première capture sans compteur indirect est conservée dans `scratch/c31-first-frame.log` et ses journaux `c31-first-*.log` ; le présent rapport décrit la capture finale avec contrôle indirect.

## Limites et prochaine expérience

Inventaire d’une seule frame au niveau des draws enregistrés par le rasterizer, pas des commandes ignorées avant émission, des dispatchs compute ou des passes internes Vulkan. Les agrégats ne conservent pas chaque ordre individuel et ne prouvent pas le rôle visuel des shaders. Les facteurs de blend sont les valeurs numériques brutes des registres ; aucune attribution d’effet ni convention viewer ajoutée. La frontière Flip est complète, contrairement au suffixe C29 ; aucune équivalence de contenu entre ces deux frames n’est supposée.

Prochaine expérience : capturer de manière bornée ressources et constantes d’un des couples blend/profondeur apparaissant avant `0xecd20bdd`, puis confronter le shader et les données runtime avant de lui attribuer un rôle.
