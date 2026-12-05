# C29 — inventaire borné VS/PS de la fin de frame menu-temple

Clôture UTC : 2026-11-14T23:17:30.439911+00:00. Branche `dev-native`, HEAD `bf891a92bbbdb4d7cc9c37c4b6bc7f992bbe13bc`. Aucun commit effectué ni autorisé. Le HEAD du suivi C28 (`da0d4454…`) était ancien ; le rasterizer était sans diff initial.

## Hypothèse et résultat

Hypothèse falsifiable : à partir du premier PS `0xecd20bdd` réellement enregistré dans `Rasterizer::DrawRecord`, un inventaire borné à 1500 draws et arrêté au prochain Flip isole les couples VS/PS et leurs états blend/depth dans cette portion de frame.

Résultat observé : **34 draws, 20 clés et 20 couples VS/PS distincts, 9 VS, 19 PS**, dans la frame guest **827** (compteur avant incrément au Flip). Arrêt **guest_flip**, sans atteindre la limite 1500. Le draw déclencheur est inclus et porte `first_order=1`. L'agrégation conserve pour chaque clé les occurrences, les extrema de `num_indices` et l'ordre de première apparition. La somme des occurrences vaut 34 ; ordres croissants, clés uniques et bornes vérifiés automatiquement.

L'échantillon couvre **le suffixe de la frame après activation du déclencheur**, pas les draws antérieurs de la frame ni un inventaire exhaustif du menu-temple. Le marqueur est celui validé en [C27](C27_ECD20BDD_TRACE.md) et [C28](C28_ECD20BDD_GEOMETRY.md). Aucun propriétaire d'effet n'est déduit des noms/hashes et aucune convention de viewer n'intervient.

## Méthode et bornage

Instrumentation temporaire dans le seul `gpu/shadps4/video_core/renderer_vulkan/vk_rasterizer.cpp`, au point C27/C28 juste avant `FrameCapture::Active()`, après l'enregistrement de la commande draw. Clé exacte : `(vs_hash, ps_hash, blend0_enable, color_src, color_dst, depth_write)`, hashes issus des stages pipeline, états issus de `Regs()`. `min_indices`/`max_indices` utilisent le `num_indices` soumis ; pour un draw non indexé cette variable est le nombre de vertices. Le mode indexé n'est pas capturé.

Un état partagé protégé par mutex accepte une seule capture par processus, au plus 1500 draws et donc 1500 clés. `C29Finish` écrit une fois, ferme le fichier et désarme définitivement l'instrumentation. Borne de frame : `OnGuestFlip`, appelé par `SignalFlip` via `RunInOrder` dans `liverpool.cpp` (marqueur `PatchedFlip`), ce qui respecte l'ordre d'enregistrement des draws. Aucune nouvelle lecture/écriture guest, aucun détour, aucune mutation de registre ou de durée de vie guest. Voir le [patch retiré](../scratch/c29-diagnostic.patch) et la [trace brute](../scratch/c29_frame_shaders.log).

## Tableau complet, trié par first_order

Les facteurs sont les valeurs numériques brutes des registres ; ils restent dans la clé même lorsque blend est désactivé. `depth_write` est le bit brut `depth_write_enable`, sans inférence sur la présence d'un depth buffer ou l'état effectif Vulkan. La dernière colonne donne le nombre de fichiers cache correspondants **avant** ce test ; les variantes ne sont pas identifiées comme utilisées par cette capture.

| VS | PS | blend0_enable | color_src | color_dst | depth_write | draw_count | min_indices | max_indices | first_order | Fichiers cache PS avant |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 0xe1b17168 | 0xecd20bdd | 1 | 1 | 5 | 0 | 9 | 6 | 6 | 1 | 1 |
| 0xf585649d | 0xca8d55a3 | 0 | 4 | 5 | 1 | 1 | 4 | 4 | 10 | 1 |
| 0xf585649d | 0x81a0a982 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 11 | 1 |
| 0xf585649d | 0x9f801363 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 12 | 1 |
| 0x45a1b377 | 0x0a15b09b | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 13 | 1 |
| 0xf585649d | 0x784b6f74 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 14 | 1 |
| 0xf585649d | 0xe0eb379a | 0 | 4 | 5 | 1 | 1 | 4 | 4 | 15 | 1 |
| 0xf585649d | 0xf4b18264 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 16 | 1 |
| 0x4f38cbc0 | 0xb1032a3f | 0 | 4 | 5 | 0 | 4 | 4 | 4 | 17 | 1 |
| 0xf585649d | 0x4c610459 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 20 | 1 |
| 0xc6a961d5 | 0x435d0016 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 21 | 1 |
| 0xf585649d | 0x3371ae8d | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 23 | 1 |
| 0xf585649d | 0x484cdbf5 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 24 | 1 |
| 0xf585649d | 0x6bd1e015 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 25 | 1 |
| 0xf585649d | 0x749bbec9 | 0 | 4 | 5 | 0 | 1 | 4 | 4 | 26 | 1 |
| 0xe2af2e3e | 0x5f970563 | 1 | 4 | 5 | 0 | 1 | 6 | 6 | 27 | 1 |
| 0xfadcd6fe | 0x5f970563 | 1 | 4 | 5 | 0 | 1 | 6 | 6 | 28 | 1 |
| 0xad649c68 | 0x2e403aa4 | 1 | 4 | 5 | 0 | 2 | 276 | 2808 | 29 | 2 |
| 0xad649c68 | 0xf90eaf63 | 1 | 4 | 5 | 0 | 1 | 12 | 12 | 31 | 1 |
| 0xc680f967 | 0x1a231e1d | 1 | 4 | 5 | 0 | 3 | 6 | 6 | 32 | 1 |

**Blend activé et depth_write=0 : six couples, 17 draws.** `0xe1b17168/0xecd20bdd` (9 draws, facteurs 1/5); `0xe2af2e3e/0x5f970563` (1 draws, facteurs 4/5); `0xfadcd6fe/0x5f970563` (1 draws, facteurs 4/5); `0xad649c68/0x2e403aa4` (2 draws, facteurs 4/5); `0xad649c68/0xf90eaf63` (1 draws, facteurs 4/5); `0xc680f967/0x1a231e1d` (3 draws, facteurs 4/5).

**Cache : les 19 PS distincts sont tous présents** dans `user/cache/CUSA02343/` avant et après l'exécution. Correspondance par valeur entière du hash dans `0x<hash>_<variante>…`, sans perdre les zéros de tête ; la seule présence du fichier ne prouve ni son chargement dans cette frame ni le rôle du shader. Les noms exacts et variantes sont conservés dans [c29-cache-matches.json](../scratch/c29-cache-matches.json), avec les inventaires [avant](../scratch/c29-cache-before.txt) et [après](../scratch/c29-cache-after.txt).

## Exécution et validation

1. Sauvegarde de `user/last_run.log` dans [c29-pre-test-last_run.log](../scratch/c29-pre-test-last_run.log), du source intégral, du cache et du patch temporaire.
2. `powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : compilation/déploiement instrumenté réussis ([journal](../scratch/c29-diagnostic-build.log)).
3. `powershell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : code runner **0**, **SelfTest 886**, **full-body 831**, **EngineTest 829/829**, **STOPPED_AFTER_TIMEOUT** ([test](../scratch/c29-diagnostic-test-18.log), [runtime conservé](../scratch/c29-diagnostic-runtime-18.log)). Un bb-probe survivait au timeout nominal ; capture produite vers **32 s après le lancement du processus**, à **2026-11-14T23:14:10.113770+00:00**. Cette observation dépasse donc les 18 s annoncées par le runner. Le survivant a ensuite été arrêté via `Get-Process -Name bb-probe | Stop-Process -Force` et le runtime conservé avant écrasement.
4. Restauration par copie des octets sauvegardés ; égalité binaire et SHA-256 vérifiés. Aucun diff résiduel du rasterizer.
5. Même commande de build : compilation/déploiement du source restauré réussis, code **0** ([journal](../scratch/c29-final-build.log)).
6. Même test **18 s** : code runner **0**, **SelfTest 886**, **full-body 831**, **EngineTest 829/829**, **STOPPED_AFTER_TIMEOUT** ([test final](../scratch/c29-final-test-18.log), [runtime final](../scratch/c29-final-runtime-18.log)). Survivant nettoyé dès la fin du runner.
7. Aucun crash, Guest fault, HALT ou nouvelle assertion observé dans les deux runtimes examinés ; les messages `Runtime: open(…) -> not found` sont des recherches d'assets, pas des succès inventés. `git diff --check` : **0**, et `git diff --exit-code -- <rasterizer>` : **0**.

Pas de modification native/viewer ni d'évolution visible demandée : pas de test natif ou de capture framebuffer supplémentaire. Les sources temporaires sont retirées du rasterizer ; le patch et le script d'instrumentation restent uniquement sous `scratch/` pour reproductibilité.

## Intégrité et limites

- Source original **et restauré** SHA-256 : `312f602819d1fcbacd4aac72d11cabb3966260ebbe0e3d91723be5e1e1fef8a6`.
- Source instrumenté SHA-256 : `cca98f7fd785a418ff0d57f569effd1f43eadc881bc2deca90750a4558c0d3fc`.
- bb-probe instrumenté SHA-256 : `17345edaa32e778d3f8f02901399681fa8ce3bd86c5946afea7535887e82286c`.
- bb-probe final SHA-256 : `ca210e4d0f5382569db7d65bdd2f14f4bb6c4fde0a9dfd46889fb283dde2227f`.
- [Manifeste SHA-256 des preuves](../scratch/c29-sha256.json).

Les draws précédant le premier `ecd20bdd` ne sont pas inventoriés. Aucun contenu GLSL, asset ou résultat pixel n'est déduit du seul inventaire. La limite 1500 n'a pas été atteinte sur cette observation. Le timeout du runner ne garantit pas l'arrêt du processus GPU ; les deux survivants ont été nettoyés. Aucun changement à `.agents/`, au sous-module `gpu/third_party/fsr-vulkan` ou aux preuves C25–C28 préexistantes.

Prochaine expérience proposée : choisir un des cinq autres couples blend/depth_write=0, puis capturer ses ressources et constantes au draw réellement observé, avec la même borne de frame, avant toute attribution à un effet ou transposition native.
