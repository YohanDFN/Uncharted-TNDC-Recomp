# Travail en cours (`dev-native`)

## Cible active
- **Prochain chantier : `C116`** — Affichage des **2 pigeons (`pigeon-fma`)** (`2 × 18 168 = 36 336` indices complétant nos 33 meshes pour atteindre les 35 draws opaques `#21` de `bb-probe`) + animations des **feuilles (`title-vine-d`)** et des **drapeaux de prière (`temple-cloth-banner-single`)**.
- **Backlog suivant** : [PLAN_MENU_TEMPLE_UI_BACKLOG.md](PLAN_MENU_TEMPLE_UI_BACKLOG.md) (impulsion `"Appuyer sur (X) pour commencer"`, transitions `(X)`/`(O)`, sous-menu Options, vidéo `.bsf` Naughty Dog, SFX menu et prompts clavier).

## État validé (`C115j`, sur `dev-native`)
- **Readback GPU réel PS4** ([c115j_gpu_readback.log](../scratch/c115j_gpu_readback.log), `vk_rasterizer.cpp` restauré à `1840B40EE4D4CEDF`) prouvant que les 3 tampons écran indirects PS4 (`0x11418b0000`, `0x11428b0000`, `0x11458f0000`) valent `0` en RGB partout, que le SSAO réel (`0x1149b00000`) est dans `[0.65, 0.94]`, que la statue est au soleil direct (`shadow = 1.0 / 0.71 / 0.63`) avec `sunRGB = (89.139, 69.8635, 46.2246)` et que le brouillard `#25` ajoute `+0.85, +0.88, +0.51` sur les drapeaux du fond.
- **Alignement natif** dans `temple.frag` (+ `temple_frag.inc`), `ssao.frag` (+ `ssao_frag.inc`) et `u2_engine_tests.cpp` : vrai `sunRGB` PS4 `(89.139, 69.8635, 46.2246)` sans fill zénithal synthétique, SSAO calibré `[0.60, 1.0]` appliqué directement au diffus SH, lobe spéculaire SH sans `#14` factice, fondu d'ombres `35..40 m` (`c40_trace_55af766b.log`), et réponse `pow(fogNoise, 0.7)` calibrée sur le readback `#25`.
- **Mesures RGB** : écart absolu moyen **42,4 (`C115h`) → 30,2 (`C115i`) → 27,4 (`C115j`)** sur 14 zones, **54,3 → 38,8 → 32,9** sur les 7 points d'audit. Pierre turquoise `(18,47,32)` vs `(21,40,31)`, main `(53,46,33)` vs `(58,47,33)`, reflet cuivre `(43,31,14)` vs `(36,31,18)`.
- **Validations** : build MSYS2 OK, natif **1209/1209** (sortie `0`), hybride 15 s **SelfTest 887**, **EngineTest 831 DC + 1177/1177**, `STOPPED_AFTER_TIMEOUT`.
- **Preuves visuelles** : [c115j-menu-root.png](preuves_avancement/2026-11-28/c115j-menu-root.png) · [preuves_avancement.html](preuves_avancement/2026-11-28/preuves_avancement.html#c115j-menu-root) · [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).

## Incertitudes & limites
- Légères variations locales restantes dues aux 2 cascades d'ombres natives vs 4 cascades PS4 (`2.5 / 5.0 / 11.25 / 20.0 m`) et à la pose statique des feuilles/drapeaux.

## Prochaine expérience
- Phase 1 (audit en lecture seule) de **`C116`** : localiser les 2 instances exactes de `pigeon-fma` dans `menu-temple-ingame10.pak` et les paramètres d'animation de `title-vine-d` et `temple-cloth-banner-single`.

## Travail non enregistré
- Sous-module préexistant `gpu/third_party/fsr-vulkan` (ne pas toucher ni committer).
