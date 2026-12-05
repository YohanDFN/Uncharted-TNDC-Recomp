# C38 étape 1 — Readback GPU synchronisé de l’exposition

Capture diagnostique achevée le 15 novembre 2026, sans commit. Branche `dev-native`, HEAD `2d9864aea9cbfcd056d6fcc6f6af8dbe49e2a2de`. Aucun changement final dans `gpu/` ou `src/` (sous-module préexistant ignoré par le contrôle demandé).

## Résultat et comparaison C36

Au **draw 131**, PS **`0x3371ae8d`**, entre les Flips **828 → 829**, **142 draws**, la valeur GPU de **`E = ssbo_2[0]` est `1.03694546`**, bits float32 **`0x3f84baa1`**. La copie CPU C36 donnait zéro. Les quatre dwords GPU du buffer secondaire sont :

| Index | Bits exacts | Float32 (9 chiffres significatifs) | CPU C36 |
|---|---|---|---|
| 0 — E | `3f84baa1` | 1.03694546 | 0 |
| 1 | `3d566278` | 0.0523400009 | 0 |
| 2 | `3d94c693` | 0.0726443753 | 0 |
| 3 | `3fc1f218` | 1.51520061 | 0 |

Pour **`ssbo_1`**, les **112 dwords / 448 octets** ont été lus depuis le buffer Vulkan effectivement résolu pour ce draw :

| Constantes | Bits GPU exacts | Float GPU | CPU C36 |
|---|---|---|---|
| C36, C37, C38 | `00000000` chacun | 0 chacun | identiques |
| C39 | `00000000` | 0 | identique |
| C40, C41, C42 | `00000000` chacun | 0 chacun | identiques |
| C76 | `00000000` | 0 | identique |
| C108 | `00000000` | 0 | identique |
| C88, drapeaux entiers | `0000000f` | interprétation entière requise | identique |
| C110 | `08542000` | 6.38340452e-34 | `00000000` |
| C111 | `00000010` | 2.24207754e-44 | `00000000` |

Les **110 autres dwords** de `ssbo_1` sont identiques bit à bit à la copie CPU C36. La nature des dwords 110/111 n’est pas établie ; leur interprétation float est seulement un affichage des bits, pas une sémantique démontrée.

La prémisse « C36..38 et C40..42 sont nuls côté CPU parce qu’écrits côté GPU » n’est donc **pas confirmée pour les constantes effectivement liées à ce draw** : le readback les trouve également nulles. L’écart CPU/GPU est en revanche démontré pour les quatre dwords de `ssbo_2`. Cela corrige la portée de l’hypothèse initiale, sans inventer de coefficients ni modifier le viewer.

Preuves : [trace GPU complète](../scratch/c38_exposure.log), [analyse structurée](../scratch/c38-analysis.json), [référence CPU et limites C36](C36_FOG_TONEMAP_TRACE.md), [trace CPU C36](../scratch/c36_fog_tonemap.log).

## Draws voisins

**Draw 132, PS `0x484cdbf5`** : buffer principal de 448 octets, les **112 dwords sont identiques bit à bit** à ceux du draw 131, y compris les zéros ciblés et C88=`0x0f`. Aucun buffer secondaire déclaré. Même adresse guest `0x1023498660`, offset Vulkan résolu différent, conservé dans la trace.

**Draw 134, PS `0x749bbec9` (FXAA)** : un buffer de **32 octets / huit dwords** ; pas de C36/C76/C108 dans ce buffer.

| Index | Bits exacts | Float32 |
|---|---|---|
| 0 | `3a088889` | 0.00052083336 (1/1920 arrondi float32) |
| 1 | `3a72b9d6` | 0.00092592591 (1/1080 arrondi float32) |
| 2 | `3f400000` | 0.75 |
| 3 | `3e29fbe7` | 0.165999994 |
| 4 | `3daa9931` | 0.0833000019 |
| 5, 6, 7 | `00000000` chacun | 0 |

## Hypothèse et méthode

Hypothèse falsifiable : le contenu GPU réellement lié au PS peut différer de sa copie guest CPU, notamment après l’auto-exposition. Critère : lecture des plages exactes, achèvement GPU avant accès host, hashes/ordres 131/132/134, fermeture 828 → 829 à 142 draws, aucune substitution de valeur.

Instrumentation temporaire dans `vk_rasterizer.cpp`, à la fin de `Rasterizer::BindBuffers` du stage Fragment. Sélection stricte `g_guest_frames == 828`, masque one-shot par hash (trois passes au maximum). Compteur de draws remis à zéro au Flip ; clôture avant l’incrément à 829. Le helper de binding des textures est sérialisé dans cette seule frame pour éviter un accès concurrent pendant le readback.

Les ressources sont celles du binding existant : `PreparedStage` présent pour les trois passes ; `buffer_infos.back().buffer` et son offset effectif, incluant l’ajustement d’alignement `adjust` lorsque le chemin `ObtainBuffer` l’utilise. Le chemin du constant ring est également couvert : aucun nouvel `ObtainBuffer` ni rechargement CPU n’est effectué par le diagnostic. Seuls les buffers non spéciaux, V# valides sans swizzle, taille positive ≤448 divisible par quatre, plage guest entièrement mappée/non tronquée et plage de descripteur suffisante sont capturés. Les bindings observés sont 0 pour le buffer index 0 et 1 pour le buffer index 1 du draw 131.

Pour chaque plage : allocation dédiée `VideoCore::Buffer(instance, 0, taille, HostCached)`, fin du rendering actif, enregistrement sur le scheduler existant d’une barrière `AllCommands/MemoryWrite → Transfer/TransferRead`, copie GPU `copyBuffer` de la plage résolue vers le staging, puis barrière `Transfer/TransferWrite → Host/HostRead`. `scheduler.Finish()` soumet et attend le tick de cette soumission ; `staging.Invalidate()` rend les écritures visibles au CPU si la mémoire n’est pas cohérente. Lecture immédiate des dwords et destruction du staging à la fin de la portée, après achèvement GPU. Au total **quatre copies, 944 octets**, quatre allocations temporaires successives, sans écriture guest ajoutée. Les 448 et 16 octets du draw 131 sont lus successivement avant ce draw, sans nouvelle commande guest entre eux.

Plages du draw 131 : `ssbo_1`, guest `0x1023498660`, buffer Vulkan `0x1c1833d0`, offset **14196864**, **448 octets** ; `ssbo_2`, guest `0x112eab0000`, buffer Vulkan `0x1c7e00d0`, offset **782958592**, **16 octets**. Les handles sont locaux à cette exécution.

[Générateur du diagnostic](../scratch/c38_instrument.py), [patch temporaire conservé](../scratch/c38-diagnostic.patch), [sauvegarde source originale](../scratch/c38-vk_rasterizer.original), [SHA-256 source/build/capture](../scratch/c38-source-sha256.json).

## Exécution et restauration

Commande de capture : `powershell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18`. Première tentative : hashes présents mais seulement **105 draws**, donc scénario de chargement rejeté ([trace](../scratch/c38-attempt1-frame828-loading.log), [runtime](../scratch/c38-attempt1-runtime.log), [runner](../scratch/c38-capture-test-18.log)). Deuxième tentative : **131/132/134, masque 7, 142 draws**, retenue ([runner](../scratch/c38-attempt2-test-18.log), [runtime final](../scratch/c38-capture-runtime-final.log)). Comme en C36, le processus bb-probe survivait au timeout du runner : attente du marqueur complet, sauvegarde des preuves puis arrêt explicite. Aucun état guest ni compteur n’a été forcé.

La première compilation du diagnostic a échoué sur l’initialisation des barrières Vulkan ; correction par initialisateurs nommés, puis compilation/link/déploiement réussis ([build final](../scratch/c38-capture-build-final.log)). Aucun lancement du diagnostic avant ce build réussi.

Restauration depuis la sauvegarde **octet pour octet** : SHA-256 original et restauré **`312f602819d1fcbacd4aac72d11cabb3966260ebbe0e3d91723be5e1e1fef8a6`**. Rebuild MSYS2 après restauration : compilation/link/déploiement réussis ([journal](../scratch/c38-restored-build.log)). Le script de build renvoie 1 malgré son marqueur final de succès, comme déjà documenté en C36 ; aucun échec Ninja/CMake dans ces deux builds finaux.

Validation du build restauré :

- [6 s](../scratch/c38-restored-test-6.log) : timeout attendu, initialisation encore en cours ; ne prouve pas à lui seul les seuils SelfTest/EngineTest.
- [Complément 18 s](../scratch/c38-restored-test-18.log) : **SelfTest 886**, **full-body 831**, **EngineTest 834/834**, timeout attendu.
- [Runtime 6 s](../scratch/c38-restored-runtime-6.log) et [runtime 18 s](../scratch/c38-restored-runtime-18.log) conservés ; aucun crash, Guest fault, nouvelle assertion, erreur device-lost/Vulkan détectés. Les ressources `not found` d’initialisation ne constituent pas une nouvelle erreur GPU.
- `git diff --check` réussi ; `git diff --ignore-submodules --exit-code -- gpu/ src/` : sortie vide, code 0. Aucun bb-probe résiduel après nettoyage.

## Limites et prochaine expérience

Observation d’une seule frame avec synchronisation intrusive, pas une mesure temporelle stable d’exposition. Les valeurs CPU C36 viennent d’une exécution antérieure ; les deux différences 110/111 ne prouvent donc pas une mutation GPU. Le readback prouve les octets des ressources liées, sans démontrer que chaque dword est consommé par la variante de shader effectivement exécutée. Aucun framebuffer ni contenu d’image n’est capturé ici ; aucune évolution visuelle native n’a été introduite.

Prochaine expérience : identifier la variante SPIR-V réellement liée au draw 131 et vérifier ses accès aux constantes nulles avant de conclure sur leur effet dans le rendu ou de modifier l’exposition native. Ni l’origine ni la sémantique des dwords secondaires 1..3 ne sont déduites de leur seule valeur.

Les préexistants `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt` et `scratch/build_unified_html.py` sont préservés. Aucun commit ni sous-audit séparé.
