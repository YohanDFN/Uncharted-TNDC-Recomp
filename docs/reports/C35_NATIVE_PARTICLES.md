# C35 étape 2 — neuf particules et atlas dans le renderer Vulkan natif

Branche `dev-native`, HEAD `36df1e22ac04395d60732519e517609f8831c6f4` + modifications locales C35. Aucun commit créé.

## Hypothèse et critère

Les neuf quads de poussière `VS 0xe1b17168` / `PS 0xecd20bdd` de la frame 828 peuvent être soumis au renderer natif avec leurs positions, couleurs HDR et UV capturés, leur atlas BC1 décodé, une addition HDR et le test de profondeur du temple, sans écriture de profondeur. Critères : données vérifiées, contribution mesurable dans un framebuffer GPU avec caméra rapprochée, absence de régression des tests et de diagnostic de validation Vulkan. La capture de titre ne doit pas être modifiée pour rendre les particules plus visibles.

Références : [trace comportementale C35](C35_ECD20BDD_PARTICLES_TRACE.md), [analyse des neuf draws](../scratch/c35-analysis.json), [shader PS décompilé](../scratch/c26_ecd20bdd.glsl).

## Implémentation et preuves

- [Générateur reproductible](../scratch/c35_generate_native.py) : 36 sommets `pos.xyz/color.rgba/uv.xy`, 54 indices uint16, motif `0,1,2,0,2,3` rebasé par quad. Aucune taille ni couleur amplifiée ; les RGB HDR ne sont pas bornés à 1.
- [Données embarquées](../src/u2_standalone/particles_data.h) : atlas RGBA sRGB 1024×128 issu de `scratch/c28_img1_bc1.bin`, BC1 Thin1DThin, Morton 8×8 de blocs, 32 microtiles par ligne. Source SHA-256 `104f286cc332b1ff296374dc05f82c3e7260d40f15d031e0e21c90fbd54b0866`.
- Conversion RGB565 en UNORM8 par division entière, interpolation BC1 entière. Une première version par réplication de bits différait du PNG de référence de +1 sur certains canaux ; corrigée avant validation finale. Les **524 288 octets RGBA** sont maintenant identiques au PNG décodé C35 préexistant, vérifiés par un lecteur PNG indépendant sans bibliothèque externe : [validation](../scratch/c35-step2-data-validation.json), [script](../scratch/c35_validate_data.py). SHA-256 RGBA `f8e8ada457f431a80103bfb3d59041c55f187dd2f9647e6ecd8ab99bc29cdbe6`.
- [Shaders](../src/u2_standalone/shaders/particles.frag) : projection monde avec la convention Y Vulkan du temple ; atlas `VK_FORMAT_R8G8B8A8_SRGB`, linéaire clamp ; `worldPos` projeté par `lightViewProj` pour lire `g_tShadowMap`. RGB = `max(0, shadow * tex.rgb * color.rgb * color.a)`, alpha nul. Teinte multiplicative unitaire selon le périmètre demandé ; aucune nouvelle teinte capturée n’est revendiquée.
- [Renderer](../src/u2_standalone/vulkan_temple_renderer.cpp) : passe HDR avec `LOAD_OP_LOAD` après les faisceaux, avant bloom, seulement si `sun_scale > 0`. Blend One / OneMinusSrcAlpha, aucun culling, profondeur LESS activée, écriture désactivée. HDR et profondeur sont chargés ; dépendances externes pour les lectures/écritures HDR et le test de profondeur. Atlas transféré puis rendu lisible par les shaders via les barrières existantes. Pool agrandi d’un set, deux images échantillonnées et un UBO ; ressources libérées par le renderer.
- Compilation GLSL → SPIR-V embarqué par `shaders/build_particles.ps1`, appelé depuis `scratch/build_msys2.ps1`, sans modification de CMake ni de `gpu/`.

## Validation finale

| Vérification | Résultat |
|---|---|
| `git diff --check` | Réussi |
| `scratch/build_msys2.ps1` | Compilation, liens et déploiement réussis ; code PowerShell 1 déjà observé sur le runner, exécutable déployé identique au binaire construit |
| `scratch/run_test.ps1 6` | Timeout attendu ; coupure avant les autotests |
| Complément `scratch/run_test.ps1 18` | SelfTest **886**, full-body **831**, EngineTest **834/834**, `STOPPED_AFTER_TIMEOUT`, aucun crash/fault ; `bb-probe` résiduel nettoyé |
| `scratch/run_native_test.ps1` | **852/852**, full-body **831**, sortie **0**, toutes assertions réussies, aucun repli CPU |
| Vulkan | SDK 1.4.328.1, couche Khronos + synchronisation demandées par environnement ; DLL de validation observée dans le processus ; aucun `Validation Error`, `Validation Warning` ou `SYNC-` |
| Données C35 | Dimensions, comptes, valeurs finies, UV [0,1], RGB (0,16], alpha (0,1], indices et statistiques exactes de l’atlas vérifiés |
| GPU C35 | Caméra orthographique rapprochée autour de la particule 0, tranche Z excluant les plans des faisceaux à cet endroit ; référence avec caméra décalée, géométrie capturée inchangée. Gain rouge maximal **2/255**, **54 478 pixels** plus clairs dans la zone centrale |

Le premier essai natif épuisait le pool de descripteurs et échouait sur douze assertions GPU. Ce diagnostic est conservé dans [le journal initial](../scratch/c35-step2-native-descriptor-failure.log) ; il ne constitue pas la validation finale.

Journaux finaux : [build](../scratch/c35-step2-build.log), [hybride 6 s](../scratch/c35-step2-hybrid-6.log), [hybride 18 s](../scratch/c35-step2-hybrid-18.log), [runtime hybride](../scratch/c35-step2-hybrid-runtime-18.log), [natif](../scratch/c35-step2-native.log), [DLL de validation chargée](../scratch/c35-step2-validation-modules.txt).

## Capture réelle et limite visuelle

[PNG C35 1920×1080](preuves_avancement/2026-11-15/native-menu-temple-c35-particles.png), [galerie autonome C35/C34/C33/C25](preuves_avancement/2026-11-15/preuves_avancement.html#c35), [provenance et empreintes](preuves_avancement/2026-11-15/provenance.json).

Capture du framebuffer réellement composé par SDL avant présentation, depuis le build final validé ; conversion BMP→PNG sans retouche, octets BGRA décodés identiques ([vérification](../scratch/c35-step2-pixel-validation.log)). Inspection : temple, faisceaux et titre correctement composités, sans artefact nouveau.

La galerie conserve les trois images précédentes à l’identique et embarque le PNG C35 exact en base64. Le navigateur Edge a chargé et décodé les quatre images à leur résolution native 1920×1080 ([validation HTML](../scratch/c35-step2-html-validation.json)).

**Observation : cette image est identique pixel pour pixel à C34. Aucun nouveau détail de poussière n’est résolu à la caméra initiale.** Les tailles capturées sont de 0,0043 à 0,0154 unité et les alpha de 0,0004 à 0,0102. Couverture sous-pixel, quantification et masquage par le titre sont des explications possibles, non départagées par cette expérience. Le test GPU rapproché établit une contribution mesurable ; il ne prouve pas un gain visible dans la capture du titre. Neuf quads figés ne constituent pas une simulation de particules.

**Convention du viewer** : shadow map orthographique du temple, PCF 3×3, biais 0,0025, bloom et tonemapping existants. Aucune égalité pixel à pixel avec le shader/ombrage original PS4 n’est revendiquée. L’atlas décodé reste un asset, distinct de la capture du framebuffer.

## Suite et préservation

Prochaine expérience : isoler couverture raster, quantification et masquage du titre aux coordonnées projetées des neuf quads, ou poursuivre C36 brouillard/tonemapping. Tout élargissement ou animation nécessiterait une nouvelle preuve comportementale.

Aucun changement de `gpu/`, aucun sous-audit séparé, aucun commit. `.agents/`, le sous-module `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt` et `scratch/build_unified_html.py` préservés. Les changements C35 restent locaux. Le suivi est archivé puis remplacé avec `scratch/rotate_current_work.py`.
