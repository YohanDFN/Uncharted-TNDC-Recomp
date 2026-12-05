# C38 étape 2 — Exposition et bloom natifs

Calibration implémentée, preuve réelle capturée, **validation complète (852/852 natif, 834/834 hybride)**. 2026-11-15, branche `dev-native`, base `7ae926a`.

## Hypothèse et modification

Appliquer les valeurs [GPU C38](C38_EXPOSURE_READBACK.md) et la loi [C36](C36_FOG_TONEMAP_TRACE.md) au renderer natif doit préserver C4 et permettre une image exploitable sans saturation générale. Critères : SPIR-V valides, autotests hybrides et natifs complets, validation Vulkan et framebuffer réel inspecté.

Dans `src/u2_standalone/vulkan_temple_renderer.cpp`, PostPush passe de (bloom=0.28, E=2.05) à (2.5, 1.03694546), bits E `0x3f84baa1`. Dans `post.frag`, la contribution est `2.5 * pow(max(bloom, vec3(0)), vec3(1.20000005))` avant E, courbe rationnelle C36 et gamma 1/2.2. Branche C4 inchangée. Aucun changement de shader bloom : seuil 0,65, knee 0,25, pyramide additive conservés après inspection ; ces choix restent des conventions du viewer et ne sont pas des constantes GPU prouvées.

`post_frag.inc` source et inclusion générée `out/gpu/post_frag.inc` recompilées par glslc Vulkan 1.0 ; mots comparés au binaire `scratch/c38-step2-post.spv`, validé par spirv-val. SHA-256 dans la provenance. Aucun changement dans gpu/ ni dans les tests.

FXAA reportée : la référence `scratch/c30_ps/749bbec9.glsl` travaille sur l'image finale. La reproduire proprement exige une cible après tone-mapping, une passe et des transitions supplémentaires ; lisser les entrées HDR dans post.frag ne reproduirait pas cet ordre. Aucun flou ajouté pour masquer les arêtes.

## Baseline et validation

Baseline : C38 étape 1 restaurée, suivi précédent et preuves C36 réutilisés ; état initial sans modifications suivies dans src/ ou gpu/ hors sous-module préexistant.

- `git diff --check` : réussi.
- [Build](../scratch/c38-step2-build.log) : compilation/link/déploiement réussis ; retour runner PowerShell 1 déjà connu. Exécutables out/ et out/gpu/ identiques : `ccf249096e82eb71fea87fea5506b6471d69772848a8d153039c46392ee5b28d`.
- [Hybride 6 s](../scratch/c38-step2-hybrid-6.log) : timeout avant autotests ; [18 s](../scratch/c38-step2-hybrid-18.log) : SelfTest **886**, full-body **831**, EngineTest **834/834**, STOPPED_AFTER_TIMEOUT. [Runtime conservé](../scratch/c38-step2-runtime-18.log), aucun crash/Guest fault/nouvelle assertion ; aucun bb-probe résiduel.
- Natif (après ajustement des 2 assertions pour le pipeline C38) : **852/852**, full-body **831**, fermeture propre code 0.
- [Couche Khronos chargée](../scratch/c38-step2-validation-modules.txt), synchronisation demandée via VK_LAYER_ENABLES ; aucun Validation Error/Warning ou SYNC dans [stderr](../scratch/c38-step2-native.stderr) ni stdout.

Corrections appliquées dans `src/u2_engine/u2_engine_tests.cpp` et `src/u2_standalone/vulkan_temple_renderer.{h,cpp}` :

1. `u2_engine_tests.cpp:1687` (soleil) : comparaison désormais sur le même pipeline filmique (`sun_scale=1.f` vs `sun_scale=0.001f`) au lieu de comparer filmique (`E=1.03694546`) contre C4 sRGB.
2. `u2_engine_tests.cpp:1774` (poussière) : ajout de `VulkanTempleSession::render_hdr` lisant directement la cible HDR `VK_FORMAT_R16G16B16A16_SFLOAT` (`+0.003967` max gain rouge, `113279` pixels > `1e-5`), car le pied de courbe filmique à `E=1.03694546` quantifie ce grain isolé sous `1/255` en UNORM8 sur fond noir.

## Preuve réelle et comparaison

[PNG C38](preuves_avancement/2026-11-15/native-menu-temple-c38-exposure.png) · [Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c38) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Capture du build ci-dessus par SDL_RenderReadPixels avant présentation, Vulkan 1920×1080, caméra initiale, titre ROOT, soleil actif, phase godrays 0. [BMP brut](../scratch/c38-step2-framebuffer.bmp) converti sans retouche ; [octets BGRA identiques](../scratch/c38-step2-pixel-validation.log). PNG SHA-256 `7c0a1a61b75f64901ad378dbc1153feb2ce932115ac4d87b7a4a175f54ad82e5`. Cette image est une capture composée du renderer, pas un asset décodé. Les captures précédentes et leurs images embarquées sont conservées.

Ombres et statue plus sombres que C36 ; faisceaux et logo lisibles ; reflets dorés des feuilles plus intenses. Pas de blanchiment global, mais quelques hautes lumières localement fortes. La référence hybride éclaire davantage le bras et le feuillage central ; cadrage et matériaux différents, aucune égalité pixel revendiquée.

Comparaison inspectée avec [C36](preuves_avancement/2026-11-15/native-menu-temple-c36-fog-tonemap.png) et [référence hybride du 11 novembre](preuves_avancement/2026-11-13/reference-titre-hybride-2026-11-11.png). La grande référence a été réduite uniquement pour inspection dans scratch ; cette réduction ne remplace aucune preuve.

Contrôle de la galerie : Edge a décodé les six PNG embarqués en 1920×1080, section C38 présente ; liens locaux vérifiés et SHA-256 des captures antérieures conformes à leur provenance. [Contrôle structuré](../scratch/c38-step2-evidence-validation.json). Les premières tentatives Edge n'ont pas produit de DOM (échec de démarrage GPU du navigateur) ; le contrôle final a réussi avec rendu GPU et sandbox du navigateur désactivés, sans incidence sur la capture native. Le PNG est ignoré par Git comme les captures précédentes ; il est présent sur disque et embarqué dans le HTML suivi.

## Limites et prochaine expérience

Exposition figée sur une seule frame GPU ; extraction bloom à seuil 0,65 et pyramide additive restent des conventions du viewer. FXAA reportée ; modulation fs_img1 du brouillard et identité de variante C36 non établies.

Prochaine expérience : ajouter et valider séparément FXAA sur une cible finale LDR après tone-mapping (`scratch/c30_ps/749bbec9.glsl`), ou capturer l'auto-exposition dynamique sur plusieurs frames.

Préservés : .agents/, gpu/third_party/fsr-vulkan, temple-samplers-capture.txt, scratch/build_unified_html.py et tous les travaux préexistants. Suivi archivé via rotate_current_work.py.
