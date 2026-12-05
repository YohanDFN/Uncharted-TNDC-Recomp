# C36 étape 2 — Brouillard exponentiel et tone-mapping filmique rationnel

Implémentation et capture réelles validées, sans commit. Branche `dev-native`, HEAD `6300b3bbea34363fdbf884ae73896d0caf6a952a` + changements locaux. Date de constitution des preuves UTC : 2026-11-15T10:53:05.541037+00:00.

## Hypothèse et comportement

Les équations capturées [en C36 étape 1](C36_FOG_TONEMAP_TRACE.md), appliquées aux entrées du viewer natif, remplacent son brouillard simplifié et sa courbe Hable sans modifier le mode C4 (`sun_scale <= 0`). Critères : compilation des deux SPIR-V, tests hybrides et natifs réussis, absence de diagnostic de validation Vulkan, framebuffer réel inspecté et galerie autonome décodée par navigateur. Ce port des équations ne prétend pas reproduire les entrées GPU originales.

## Implémentation et repères vérifiés

- [temple.vert](../src/u2_standalone/shaders/temple.vert) transmet `position` directement dans `worldPosition`. [temple_view_projection](../src/u2_standalone/vulkan_temple_renderer.h) écrit la troisième composante de la base caméra sur la ligne clip-w. Le shader utilise donc `dot(worldPosition-cameraPos, normalize(viewProj row w))` comme profondeur, et `worldPosition.y` comme hauteur. Les matrices orthographiques diagnostiques, sans ligne perspective, utilisent la distance radiale ; aucune division par un axe nul.
- [temple.frag](../src/u2_standalone/shaders/temple.frag) : D, H, E_distance, E_height, q, alpha et RGB suivent les constantes demandées de `0x84adaaea`. Composition `fog_rgb + linear*(1-alpha_fog)` ; suppression du plafond 0,58, du multiplicateur d'ombre et du gain de soleil dans la densité. L'activation reste `sun_scale > 0` dans la branche SH existante.
- [post.frag](../src/u2_standalone/shaders/post.frag) : courbe `(C5*x+C6)/(x*(x+C0)+C1)+C4` bornée à [0,1], avec `x=max(0,hdr*pc.params.z)`. Suppression Hable, normalisation au blanc 11,2, saturation 1,12, vignette, gain 1,10 et toe du viewer. Bloom existant conservé en amont.
- La cible et l'attachement post de [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp) sont **VK_FORMAT_R8G8B8A8_UNORM**, pas SRGB. Gamma `pow(O,1/2.2)` une seule fois dans la branche C36 ; encodage sRGB historique conservé dans la branche C4, ainsi que son Reinhard dans temple.frag. Le titre SDL se compose ensuite comme avant.
- Les inclusions `temple_frag.inc` et `post_frag.inc` sont générées par CMake dans **out/gpu/** avec `glslc --target-env=vulkan1.0 -mfmt=c`, puis embarquées dans l'exécutable ; aucun SPIR-V externe n'est chargé à l'exécution. Les binaires de contrôle [temple](../scratch/c36-temple.frag.spv) et [post](../scratch/c36-post.frag.spv) sont identiques aux mots des `.inc` réellement compilés et passent `spirv-val --target-env vulkan1.0`. SHA-256 dans [le manifeste](../scratch/c36-step2-evidence-validation.json).

## Baseline et validation

Baseline : C35 et HEAD ci-dessus ; état de départ consigné par C36 étape 1, sans modification finale de src/ ou gpu/. Référence comportementale bb-probe/ELF préservée. Aucun détour ni écriture guest ajouté.

| Vérification finale | Résultat |
|---|---|
| git diff --check | Réussi |
| [Build MSYS2](../scratch/c36-step2-build.log) | Compilation, link et déploiement réussis ; retour PowerShell 1 connu du runner malgré message de succès, sans échec CMake/Ninja |
| Exécutable natif | out/ et out/gpu/ identiques, SHA-256 `362ba0d751fb26a244f90166cdfc56fc30c365c868e4364e5caee80b28b530e2` |
| [Hybride 6 s](../scratch/c36-step2-hybrid-final-6.log) | Arrêt avant autotests ; complément requis |
| [Hybride 18 s](../scratch/c36-step2-hybrid-final-18.log) | SelfTest **886**, full-body **831**, EngineTest **834/834**, STOPPED_AFTER_TIMEOUT |
| [Natif](../scratch/c36-step2-native-final.log) | **852/852**, full-body **831**, fermeture propre, code 0 |
| [Validation Vulkan](../scratch/c36-step2-validation-modules.txt) | DLL Khronos chargée ; synchronisation demandée par environnement ; aucun Validation Error/Warning ou SYNC dans stdout/stderr |
| [SPIR-V et HTML](../scratch/c36-step2-evidence-validation.json) | Deux SPIR-V valides ; cinq PNG embarqués, décodés 1920×1080 par Edge, précédents PNG conservés |

Aucun crash, Guest fault ou nouvelle assertion dans les journaux finaux ([runtime hybride](../scratch/c36-step2-hybrid-final-runtime-18.log), [stderr natif](../scratch/c36-step2-native-final.stderr)). Aucun bb-probe résiduel après nettoyage.

**Adaptation du test C35** : le [premier passage natif](../scratch/c36-step2-native.log) donnait 851/852 : sa contribution poussière restait mesurable mais passait de 2/255 à **1/255 sur 2 950 pixels** avec la nouvelle courbe. Le [test](../src/u2_engine/u2_engine_tests.cpp) exige désormais au moins un pas UNORM et toujours plus de dix pixels positifs. Ni géométrie ni intensité des particules modifiée ; assertion de contribution non supprimée. Les autres assertions C4, ombres, bloom et matériaux restent réussies.

## Preuve visuelle réelle

[PNG C36](preuves_avancement/2026-11-15/native-menu-temple-c36-fog-tonemap.png) · [Galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c36) · [Provenance](preuves_avancement/2026-11-15/provenance.json).

Capture SDL_RenderReadPixels avant SDL_RenderPresent, rendu natif Vulkan 1920×1080, caméra initiale fixe, soleil actif et phase godrays 0. [BMP brut](../scratch/c36-step2-framebuffer.bmp) converti en PNG sans retouche ; octets BGRA décodés identiques ([contrôle](../scratch/c36-step2-pixel-validation.log)). SHA-256 PNG `bcdaf0cbdf17966f1f254040d9ec7581939a275170954b82e67b9c168d8bd0c5`. Il s'agit d'un framebuffer composé avec titre, pas d'un asset décodé.

Inspection comparée à [C35](preuves_avancement/2026-11-15/native-menu-temple-c35-particles.png) et à [la référence hybride du 11 novembre](preuves_avancement/2026-11-13/reference-titre-hybride-2026-11-11.png) : Ombres plus profondes et voile moins uniforme que C35 ; bronze, feuilles et faisceaux restent lisibles. La référence hybride conserve un cadrage et un éclairage différents ; aucune égalité pixel revendiquée. Les zones basses et les creux sont plus sombres que C35, le contraste avec les faisceaux augmente ; les hautes lumières et le logo restent lisibles. La référence hybride a des feuillages plus localement éclairés et une autre composition spatiale. Pas de réglage supplémentaire d'exposition ni de retouche pour forcer une ressemblance. La grande référence a été examinée via une réduction d'inspection séparée dans scratch, jamais utilisée comme preuve C36.

## Limites et prochaine expérience

Exposition pc.params.z et bloom du viewer conservés. Pas de readback des constantes GPU originales ; modulation fs_img1 et branche ciel du brouillard non portées. Brouillard intégré aux surfaces SH du temple, pas une passe plein écran. Ombres, matériaux et composition restent ceux du viewer ; particules statiques. Le gamma ici n'est pas une reproduction des deux passes originales 131/132 et de leurs intermédiaires. L'équation est portée selon le périmètre autorisé ; ni identité de variante runtime ni égalité pixel PS4 ne sont établies. La hauteur négative H peut rester inactive dans cette caméra : l'image seule ne valide pas toutes les branches de la loi.

Prochaine expérience : lire de façon synchronisée les constantes GPU ssbo_1/ssbo_2 du draw 131 et vérifier sa variante effective ; isoler ensuite la modulation fs_img1 du brouillard et la composition finale avant tout réglage de fidélité.

Aucun changement de gpu/, aucun sous-audit, aucun commit. `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt` et `scratch/build_unified_html.py` préservés. Le suivi précédent est archivé intégralement via rotate_current_work.py.
