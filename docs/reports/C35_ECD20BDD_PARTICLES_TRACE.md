# C35 étape 1 — trace complète des 9 particules PS 0xecd20bdd

Branche `dev-native`, HEAD `d8b89ef`. Aucun commit dans cette capture.

## Hypothèse et résultat

Hypothèse falsifiable : dans la frame menu-temple `Flip 828 → 829`, le couple `VS 0xe1b17168` / `PS 0xecd20bdd` (ordres `109..117`) expose exactement **9 quads** (6 indices uint16 chacun `0,1,2,0,2,3`, 4 sommets par draw) dont les positions, couleurs HDR `half4` et cellules UV de l'atlas `1024×128` sont extractibles sans écriture guest.

Confirmé : les 9 draws (`draw_idx 0..8`, ordres `109..117`) sont enregistrés dans [c35_particles.log](../scratch/c35_particles.log) et analysés dans [c35-analysis.json](../scratch/c35-analysis.json).

## Géométrie et attributs des 9 quads

| Draw / ordre | Cellule UV `[u0, u1]` | Taille (unités monde) | Couleur HDR (`half4`) | Position sommet 0 |
|---|---|---:|---|---|
| 0 / 109 | `[0.5, 0.625]` | `0.0078 × 0.0079` | `(12.96875, 12.96875, 12.96875, 0.002123)` | `-71.8273, 35.7237, -18.1481` |
| 1 / 110 | `[0.75, 0.875]` | `0.0129 × 0.0129` | `(14.859375, 14.859375, 14.859375, 0.001798)` | `-76.1677, 34.2483, -19.0648` |
| 2 / 111 | `[0.875, 1.0]` | `0.0098 × 0.0098` | `(15.015625, 15.015625, 15.015625, 0.001495)` | `-77.2529, 34.7107, -16.8914` |
| 3 / 112 | `[0.75, 0.875]` | `0.0086 × 0.0086` | `(14.71875, 14.71875, 14.71875, 0.007072)` | `-73.3120, 33.7124, -19.2377` |
| 4 / 113 | `[0.125, 0.25]` | `0.0123 × 0.0123` | `(9.4609375, 9.4609375, 9.4609375, 0.010193)` | `-75.8361, 32.4769, -18.0570` |
| 5 / 114 | `[0.125, 0.25]` | `0.0115 × 0.0115` | `(9.3125, 9.3125, 9.3125, 0.002337)` | `-72.9854, 31.5793, -16.5791` |
| 6 / 115 | `[0.625, 0.75]` | `0.0082 × 0.0082` | `(11.84375, 11.84375, 10.53125, 0.001844)` | `-76.1974, 32.9135, -24.5437` |
| 7 / 116 | `[0.125, 0.25]` | `0.0043 × 0.0043` | `(8.1796875, 8.1796875, 7.2734375, 0.000404)` | `-77.4841, 31.3081, -25.4325` |
| 8 / 117 | `[0.375, 0.5]` | `0.0154 × 0.0154` | `(10.4921875, 10.4921875, 9.328125, 0.000804)` | `-77.0909, 30.8890, -23.8734` |

- Les 9 quads se situent tous dans le volume du puits de lumière (`X [-77.48, -71.83]`, `Y [30.89, 35.72]`, `Z [-25.43, -16.58]`), avec des tailles très fines (`0.0043` à `0.0154` unités) et des couleurs HDR élevées modulées par un alpha très faible (`0.0004` à `0.0102`).
- Atlas `fs_img1` (`1024×128` BC1, `Thin1DThin`, 8 cellules) décodé dans [c35_img1_decoded.png](../scratch/c35_img1_decoded.png) à partir de [c28_img1_bc1.bin](../scratch/c28_img1_bc1.bin).

## Restauration et validation

- `gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp` restauré octet pour octet (`git diff --ignore-submodules --exit-code -- gpu/ src/` vide).
- Suite à un redémarrage PC survenu pendant la validation finale de Codex, `bb-probe.exe` a été relinké (`scratch/build_msys2.ps1`) puis validé par `scratch/run_test.ps1 18` : **SelfTest 886**, **full-body 831**, **EngineTest 831/831**, `STOPPED_AFTER_TIMEOUT`, aucun crash ni fault.

## Limites et suite

- Ces 9 quads sont de très petites particules de poussière (sub-centimétriques) et ne couvrent qu'une seule frame figée (`Flip 828 → 829`).
- Prochaine expérience : décider entre intégrer ces 9 particules dans `vulkan_temple_renderer.cpp` (C35 étape 2) ou passer directement au brouillard de hauteur / tone-mapping PS4 (`0x84adaaea`, C36) dont l'impact visuel est global.
