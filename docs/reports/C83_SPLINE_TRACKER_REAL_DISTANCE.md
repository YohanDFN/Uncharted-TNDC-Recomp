# Chantier C83 — Portage C++23 de `SplineTracker::GetCurrentRealDistance_m` (`0x00A23EC0`)

## Cible
Porter `SplineTracker::GetCurrentRealDistance_m(bool wrap)` (`0x00A23EC0`, `src/game/spline-tracker.cpp`) en C++23 natif et l'enregistrer dans `s_hybrid_engine_detours` afin d'éliminer la dépendance restante au code PS4 sur le chemin `SplineTracker::FinalizeDistance` / `VehicleSplineTracker::GetCurrentRealDistance_m`.

## Preuve et comportement original (`0x00A23EC0`)
Le désassemblage de `0x00A23EC0` (`eboot.elf`) établit :
1. `dist = *(float*)(self + 0x40) + *(float*)(self + 0x44)` (`m_virtualDistance + m_offset`).
2. Si `(wrap & 0xFF) == 0`, retourne `dist` sans borne ni modulo.
3. Sinon, récupère le `CatmullRomSpline` via `SplineTracker::GetSpline` (`0x00A24040`) :
   - si la spline est bouclée (`IsLooped() != 0`), calcule `r = fmod(dist, total_len)` et ajoute `total_len` si `r < 0.0f` ;
   - sinon, borne `dist` dans `[0.0f, total_len]`.

## Implémentation
1. [spline.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/anim/spline.h) / [spline.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/anim/spline.cpp) :
   - Ajout de `u2_cpp_SplineTracker_GetCurrentRealDistance_m(void *self, uint32_t wrap)` en C++23 pur (`std::fmod`).
2. [u2_engine_registry.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_registry.cpp) :
   - Enregistrement de `SplineTracker_GetCurrentRealDistance_m` (`0x00A23EC0`) dans `s_hybrid_engine_detours` (56 détours engine hybrides, 81 en natif).
3. [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) :
   - Restauration du détour `0x00A23EC0` après le test mock historique et ajout de 4 assertions via trampoline ELF (`nullptr`, `wrap=0`, bornage non bouclé `< 0` et `> total_len`, modulo positif et négatif en mode bouclé).

## Validation
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : build `bb-probe` et `uncharted2-native` OK (`-Wall -Wextra -Werror`).
- `scratch/run_native_test.ps1 6` : exit 0 (`81` détours engine, 918 détours totaux).
- `scratch/run_test.ps1 18` : `SelfTest 887`, `EngineTest 831` DC detours + `913/913` assertions C++23, `56` détours engine (`893` totaux), `STOPPED_AFTER_TIMEOUT`.

## Limites et suite
- Les 832 fonctions `Dc*` réelles de la base sont déjà hookées ; la suite côté moteur C++ porte sur les méthodes restantes de `CatmullRomSpline` / `SplineTracker` (`GetControlPoint` `0x004685C0`, `GetCurrentPoint` `0x00A24140`) ou le rendu des personnages/UI dans le viewer Vulkan.
