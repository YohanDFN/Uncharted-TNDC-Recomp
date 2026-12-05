# Chantier C81 — Décodage natif `FOREGROUND_SECTION_2` (table squelettique des acteurs)

## Cible
Décoder le bloc `FOREGROUND_SECTION_2` présent dans les paquets personnages `actor27/ps4/*.pak` (`costume-hero-flynn-heist.pak`, `costume-hero-heist.pak`) afin d'exposer le nom du prototype squelettique, le hash de section et la table des hashes d'articulations (`uint64_t`) côté moteur natif sans exécution de code PS4.

## Hypothèse
Dans un paquet personnage relogé par `PackageMgr` (`RelocatePages`), la ressource de login `FOREGROUND_SECTION_2` contient :
- `+0x08` : offset non relogé vers la chaîne `"FOREGROUND_SECTION_2\0"` dans la page courante ;
- `+0x10` : `uint32_t count` (nombre d'articulations, borné `1..512`) ;
- `+0x14` : `uint32_t magic` (`0x12345`) ;
- `+0x20` : pointeur relogé vers le nom du prototype (`"Prototype0_..."`) ;
- `+0x28` : `uint64_t section_hash` ;
- `+0x30` : pointeur relogé vers une table contiguë de `count` hashes d'articulations (`uint64_t[count]`).

## Implémentation
1. [geometry_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.h) / [geometry_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.cpp) :
   - Ajout de `U2NativeForegroundSectionPreview` (`prototype_name`, `section_hash`, `joint_hashes`) et du lecteur borné `u2_native_ReadForegroundSectionPreviewMulti(...)`.
   - Validation du type `"FOREGROUND_SECTION_2"`, `magic == 0x12345u`, `count` (`1..512`), bornes de la chaîne prototype et des `count * 8` octets de la table ; préservation de `*out` en cas d'échec.
2. [package_manager.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.h) / [package_manager.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) :
   - Décodage automatique lors du traitement des ressources de login `FOREGROUND_SECTION_2` et exposition de `u2_cpp_PackageMgr_GetNativeForegroundSectionPreview(const char *package, U2NativeForegroundSectionPreview *out)`.
3. [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) :
   - Tests négatifs (pointeurs nuls, tampon invalide, paquet inexistant, préservation de `*out`).
   - Vérification sur `costume-hero-flynn-heist.pak` (64 joints, `"Prototype0_costume_hero_flynn_heist"`, `section_hash == 0xef94465d27e57f43`, `joint_hashes[0] == 0x6264bf2c19d64d2a`).
   - Vérification sur `costume-hero-heist.pak` (58 joints, `"Prototype0_costume_hero_heist"`, `section_hash == 0xef94465d27e57f43`).

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe` et `uncharted2-native` OK (`-Wall -Wextra -Werror`).
- `scratch/run_test.ps1 18` : `SelfTest 886`, `EngineTest 831` DC detours + `906/906` assertions C++23, `STOPPED_AFTER_TIMEOUT`.
- `scratch/run_native_test.ps1 6` : exit 0 (aucun crash ni regression visuelle).

## Limites et suite
- C81 extrait uniquement la table des hashes d'articulations de `FOREGROUND_SECTION_2` ; l'extraction des matrices de bind-pose / hiérarchie de parents et le skinning GPU/CPU des personnages restent à faire dans un chantier ultérieur.
