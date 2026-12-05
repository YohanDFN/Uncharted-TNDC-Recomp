# C39 — FXAA native après tonemap

Date UTC : 2026-11-15T11:42:03.556448+00:00. Branche `dev-native`, HEAD `cc53837f1b0ce2488434628d9043f97668bb0ef8` + modifications non commitées. Aucun commit ni sous-audit ; aucun changement dans `gpu/`.

## Hypothèse et référence

Le shader PS4 capturé [749bbec9.glsl](../scratch/c30_ps/749bbec9.glsl) filtre une image LDR avec luminance en `.w`. Reprendre son calcul FXAA Quality après le tonemap doit lisser une diagonale contrastée sans modifier exposition, bloom ni le mode C4.

Le GLSL natif conserve le corps arithmétique capturé, les gather alpha, textureLodOffset, tests de contraste, recherche directionnelle bornée et polynôme subpixel. Les seules adaptations du corps sont le sampler natif, rcpFrame, les constantes demandées et alpha final 1 ; les entrées barycentriques/SSBO PS4 sont remplacées par UV interpolées et push constants. Aucun code guest n’est exécuté. Seuils 0.166 / 0.0833 et subpix 0.75 sont les paramètres C39 demandés, pas une nouvelle mesure des constantes runtime PS4.

## Implémentation

- `post.frag` écrit `dot(ldr, vec3(0.299,0.587,0.114))` dans alpha si soleil actif ; C4 garde `base.a`.
- `tonemap_target` R8G8B8A8_UNORM est color attachment/sampled ; fin de post en SHADER_READ_ONLY_OPTIMAL, dépendance couleur→lecture fragment.
- FXAA lit cette cible avec le sampler linéaire clamp existant et écrit `r.images[0]`, fin TRANSFER_SRC_OPTIMAL avant readback/presenter. Un descripteur de plus est réservé ; ressources détruites par le renderer. Les indices existants sont conservés.
- E=`1.03694546f` (`0x3f84baa1`), filmique C36 et bloom C36/C38 inchangés. C4 fait `vec4(tex.rgb,1)` sans filtrage FXAA.
- `gpu/CMakeLists.txt` examiné en lecture seule : post.inc est généré dans out/gpu. FXAA utilise directement `shaders/fxaa_frag.inc`, comme les passes godrays/particles ; aucun changement CMake requis. Le `.inc` est compilé avec glslc, sa dépendance C++ suivie par Ninja. Régénérer ce `.inc` après modification du GLSL ; la compilation automatique du GLSL FXAA reste une limite du build actuel.

## Test fonctionnel et contrôle négatif

Une seule assertion native ajoutée dans u2_engine_tests.cpp : triangle incliné contrasté, sun_scale=1, recherche de pixels extérieurs entre 10 et 245, alpha 255 et gain >10 par rapport au fond voisin. La couverture C4 définit l’extérieur. Le fond existant est bleu sombre, pas zéro ; l’albédo du triangle est atténué à 0.7 sRGB (≈0.448 linéaire), sous le seuil bloom 0.65 pour exclure son influence.

Résultat final : **529 pixels** et **853/853**. Contrôle négatif réellement compilé avec passthrough FXAA : **0 pixel**, assertion en échec attendu, **852/853**. Le shader réel a ensuite été recompilé et le build final réexécuté. Le premier essai trop lumineux était sensible au bloom ; il a été remplacé par ce test discriminant. Les diagnostics temporaires de désactivation ne sont pas dans les sources finales.

## Validation

- `git diff --check` : OK.
- `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : compilation, lien et déploiement réussis ; invocation finale via cmd.exe code 0. Avertissements CMake de policies préexistants. [Log](../scratch/c39-build-final.log).
- `run_native_test.ps1` par PowerShell, durée par défaut 10 s : **853/853**, full-body **831**, fermeture propre code **0**. [Log](../scratch/c39-native.log).
- Validation Khronos et synchronisation activées ; DLL [observée chargée](../scratch/c39-validation-modules.txt), stderr vide ; aucun VUID, SYNC-HAZARD ou diagnostic Vulkan.
- `run_test.ps1 18` par PowerShell : **SelfTest 886**, full-body **831**, **EngineTest 834/834**, `STOPPED_AFTER_TIMEOUT`. Aucun crash/Guest fault/nouvelle assertion. Processus bb-probe résiduels nettoyés. [Log](../scratch/c39-hybrid-18.log), [runtime conservé](../scratch/c39-hybrid-runtime-18.log).
- `glslc --target-env=vulkan1.0` et `spirv-val --target-env vulkan1.0` : post et FXAA valides. Mots des `.inc` source/out identiques aux SPIR-V ; les deux modules sont présents dans l’exécutable final.

## Capture et inspection

[PNG réel C39](preuves_avancement/2026-11-15/native-menu-temple-c39-fxaa.png), [galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c39), [provenance](preuves_avancement/2026-11-15/provenance.json). Capture SDL_RenderReadPixels avant SDL_RenderPresent, framebuffer réel composé 1920×1080, menu-temple / ROOT, caméra fixe, soleil actif, phase de référence. [BMP brut](../scratch/c39-framebuffer.bmp) converti sans retouche ; octets BGRA identiques : `34f72709a7a13b7971cddcbd9809620a1d45df7d342d45a876393bec99ca35f6`. PNG SHA-256 `0c33a716a3fd35b63c8106c20462fd75b8b534bef9406203a4e40ce511e28223` ; exécutable SHA-256 `e940e0ae4783392f7245e7517f7ddaf7d44f1a51d3919b71354e5375cc0ce81d`.

Inspection des PNG C38 et C39 : composition, ombres, exposition et faisceaux conservés ; contours du décor et du feuillage légèrement adoucis. Effet discret à 1920×1080. Le titre est composé par SDL après FXAA et conserve ses contours. Comparaison visuelle avec [C38](preuves_avancement/2026-11-15/native-menu-temple-c38-exposure.png), dont le PNG est conservé inchangé. Toutes les images précédentes restent embarquées dans le HTML. Edge headless a décodé les sept PNG en 1920×1080 ; liens vérifiés et anciennes empreintes SHA-256 conservées.

## Limites et prochaine expérience

Validation sur une caméra initiale et un GPU ; aucune égalité pixel PS4 revendiquée. Seuils FXAA imposés par C39, exposition figée C38 ; extraction/pyramide bloom et matériaux restent des conventions viewer. Pas d’antialiasing temporel. Le fond de l’assertion suit la couleur de clear du viewer ; ce n’est pas une mesure PS4. Les tests existants C4 restent réussis, sans revendication de comparaison exhaustive pixel à pixel avec un exécutable antérieur.

Prochaine expérience : comparer d’autres silhouettes et contrastes avec les paramètres FXAA runtime PS4 capturés, ou étudier la modulation fs_img1 / auto-exposition dynamique, dans une itération séparée.

Préservés : `.agents/`, sous-module fsr-vulkan déjà modifié, temple-samplers-capture.txt, scratch/build_unified_html.py et travaux scratch antérieurs. Suivi archivé via rotate_current_work.py.
