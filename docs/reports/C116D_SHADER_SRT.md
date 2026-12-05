# C116d — Recompilation de la passe #48 avec sa table SRT

Le diagnostic C116c s’arrêtait dans `Info::RefreshFlatBuf()`. L’hypothèse était que le pont installait la table sur la mauvaise paire SGPR. Le critère était d’observer les lectures du walker, rejouer la table capturée en mémoire hôte et émettre un module SPIR-V validé, sans cache.

## Preuve

- Le [walker désassemblé](../scratch/c116d_3371ae8d_walker.txt), obtenu avec `BB_DUMP_SHADERS=1`, charge sa seule racine depuis le décalage `0x30` des registres utilisateur (`s12:s13`). Il copie 52 dwords contigus (`0x00..0xCC`) vers les dwords 16 à 67 du tableau aplati, sans indirection supplémentaire.
- [bb-probe, frame 828](../out/test-runs/hybrid-d95n9k3j/runtime.log) a capturé les 16 registres et les 208 octets du draw `f585649d/3371ae8d` à quatre indices. La lecture était bornée, alignée et contrôlée par la table des mappings et `ReadProcessMemory`. Le hook a été retiré et `vk_rasterizer.cpp` a retrouvé le SHA-256 `1840b40ee4d4cedf44c642184a207f124a47caefde4011e5c0580307a8e71d55`.
- Les six T# et les deux S# coïncident octet pour octet avec [C36](C36_FOG_TONEMAP_TRACE.md). Les métadonnées des deux V# correspondent. Le dword bas de l’adresse du V# principal diffère entre les runs. Le pont retire les adresses GPU des T#/V# et remplace `s12:s13` par l’adresse d’une copie hôte qui reste vivante pendant la compilation.

## Résultat

- [Natif opt-in](../out/test-runs/native-d5eam671/runtime.log) : 4 213 mots, 2 buffers, 6 images, 2 samplers, `cached=0`, `1216/1216`, sortie 0. `spirv-val --target-env vulkan1.2` réussit. Le [désassemblage émis](../scratch/c116d_3371ae8d_recompiled.spvasm) et [la référence bb-probe](../scratch/c116d_3371ae8d_reference.spvasm) exposent les mêmes dix bindings, `fs_img4` en 3D, une entrée `PerVertexKHR` et une sortie couleur à l’emplacement 0. Les binaires SPIR-V diffèrent. SHA-256 du module émis `dff7e0d97b3bd3630b87bc55b60ae309de9fca53e47d132d4eb5d39d3f92bf9c`.
- [Natif standard](../out/test-runs/native-4x3nuq96/runtime.log) : `1213/1213`, sortie 0. [Hybride standard](../out/test-runs/hybrid-u85cxgqu/runtime.log) : `887` SelfTest, `831` détours, `1177/1177` assertions. Build des deux cibles et `git diff --check` réussis.
- [Contrôle négatif](../out/test-runs/native-j9oiyu8y/runtime.log) : un fichier de taille invalide donne `recompiled=0`. Le runner signale l’échec d’EngineTest et le processus se ferme proprement.

Le shader émis reste dans le diagnostic. Le prochain essai doit vérifier les fonctionnalités Vulkan nécessaires, raccorder `AuxData`, les deux SSBO et les six textures aux ressources du renderer natif, puis comparer le rendu réel de la passe à bb-probe.

## Reproduction locale

Appliquer le [hook temporaire](../scratch/c116d_capture_srt.py) avec `apply`, construire `-Target Hybrid`, attendre `[C116d] capture complete bytes=208` avec `run_test.ps1 -Diagnostic`, puis retirer le hook avec `restore` et reconstruire. Le [convertisseur](../scratch/c116d_extract_srt.py) prend le `runtime.log`, le chemin du binaire de capture et, si disponible, le journal C36 pour le recoupement. Les fichiers générés restent locaux.

```powershell
$env:BB_ADR007_RECOMPILE = '1'
$env:BB_ADR007_SRT_CAPTURE = 'scratch/c116d_3371ae8d_srt.bin'
$env:BB_ADR007_SPIRV_OUTPUT = 'scratch/c116d_3371ae8d_recompiled.spv'
powershell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6 -Expect '[ADR-007] PS4 0x3371ae8d recompiled=1'
spirv-val --target-env vulkan1.2 $env:BB_ADR007_SPIRV_OUTPUT
```
