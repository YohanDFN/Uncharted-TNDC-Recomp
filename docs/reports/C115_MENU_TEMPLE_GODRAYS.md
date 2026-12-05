# C115 — Godrays temps réel descendant du plafond sur `menu-temple`

- **Date** : 2026-11-28
- **Branche** : `dev-native` (sur `78013b1`)
- **Portée** : correction du signe de `ray_dir` dans `u2_native_BuildGodrayQuads` (`{0, 0, -1}` → `{0, 0, +1}`) qui orientait les 24 faisceaux de `menu-temple` vers le haut au-dessus du toit depuis `C54`.

## Hypothèse falsifiable et preuve

1. Dans les 24 quads capturés sur `bb-probe` (`src/u2_standalone/godrays_data.h`, draws 84..107), **100 % des faisceaux** descendent du plafond selon le vecteur unitaire `(+0.087, -0.962, -0.258)`.
2. Dans `menu-temple-ingame10.pak`, les 10 spawners `menu-godray-barndoor` / `menu-godray-skinny-hres` portent le quaternion `q = (+0.793, +0.027, +0.035, +0.608)`.
3. Or `src/u2_engine/ndlib/render/ngen/fx_preview.cpp:191` calculait `quat_rotate(q, {0, 0, -1}) = (-0.087, +0.962, +0.258)` — l'exact opposé, projetant les 24 quads 16 m vers le ciel au-dessus du toit. Avec `{0, 0, +1}`, `quat_rotate(q, {0, 0, +1}) = (+0.087, -0.962, -0.258)` correspond au millième près aux quads PS4.
4. L'animation temps réel du bruit volumétrique 3D (`godrays.vert:22`, `fract(pc.phase.x * vec3(0, 0.075, 0))`) est déjà alimentée à chaque frame par `noise_time` dans `temple_preview.h:731-735` même en caméra statique (`C112`).

## Modifications minimales

- [`src/u2_engine/ndlib/render/ngen/fx_preview.cpp`](../src/u2_engine/ndlib/render/ngen/fx_preview.cpp) : remplacement de `quat_rotate(q, {0.f, 0.f, -1.f})` par `quat_rotate(q, {0.f, 0.f, 1.f})`.
- [`src/u2_engine/u2_engine_tests.cpp`](../src/u2_engine/u2_engine_tests.cpp) : mise à jour de l'assertion d'orientation `+90° Y` (`+Z` → `+X`) et ajout d'une assertion `C115` vérifiant sur les vrais spawners `menu-temple` que les 24 quads descendent tous selon `(+0.087, -0.962, -0.258)` (`dy/len < -0.95`).

## Validation et mesures

- `git diff --check` + `scratch/build_msys2.ps1` : **OK**.
- `scratch/run_native_test.ps1 5` : **1166/1166** assertions C++23 réussies, code de sortie **0**, exposition adaptative stabilisée à **`1.71`** (en baisse depuis le plafond `3.00` de `C113/C114`).
- `scratch/run_test.ps1 10` : **SelfTest 887**, **EngineTest 831 DC + 1144/1144**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- **Preuve visuelle réelle** : [`c115-menu-root.png`](preuves_avancement/2026-11-28/c115-menu-root.png) (`1920×1080`, galerie autonome [`preuves_avancement.html#c115-menu-root`](preuves_avancement/2026-11-28/preuves_avancement.html#c115-menu-root)). Les faisceaux diagonaux descendent du plafond à travers les rosettes et derrière `UNCHARTED 2 / AMONG THIEVES` (`bg_upper_beam` passe de `(35, 34, 20)` en `C114` à **`(67, 62, 48)`**, contre `(83, 76, 54)` sur `bb-probe`).

## Limites

- Les longueurs et intensités `skinny-hres` restent uniformes par spawner (pas de variation aléatoire par quad comme les particules `part-menu.bin` instantanées de `bb-probe`).
- Prochaine étape de la série arrière-plan : **`C116`** (animations de scène — feuilles, drapeaux de prière dans le fond & pigeons `SimpleActor`).
