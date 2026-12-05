# C33 étape 2 — quads volumétriques natifs

Date locale : 15 novembre 2026 (captures et clôture le 14 novembre UTC). Branche `dev-native`, HEAD observé `49d944e137435992eef1c40ae1e28076eaf2b8b7`, modifications de cette étape non commitées. Aucun commit créé.

## Hypothèse et résultat

Hypothèse : les 24 quads capturés au couple VS `0x20e80630` / PS `0x1316fb95`, déjà en monde temple, rendent des faisceaux au plafond lorsqu'ils sont projetés par la caméra native, atténués par la profondeur scène puis additionnés au HDR avant bloom.

Confirmé par le framebuffer réel 1920×1080 inspecté : faisceaux larges et étroits visibles entre le plafond et les objets du temple, derrière le titre. [Galerie autonome et comparaison C25](preuves_avancement/2026-11-15/preuves_avancement.html#c33), [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c33-quads.png), [provenance et SHA-256](preuves_avancement/2026-11-15/provenance.json).

Les données restent fondées sur la [trace C33 étape 1](C33_1316FB95_GODRAYS_TRACE.md), [l'analyse structurée](../scratch/c33-analysis.json) et le [mip BC1 capturé](../scratch/c33_img1.bin). Aucun code PS4 n'est exécuté par le renderer natif.

## Implémentation

- [Générateur reproductible](../scratch/c33_generate_native.py) : vérifie taille/SHA du dump, conserve les 96 positions/UV/attr1 et génère 144 indices uint16. Décode les 32×32 blocs BC1 avec Morton XY dans les microtiles 8×8 Thin1DThin, puis RGB565 et palette BC1 ; RGBA8 sRGB 128×128 embarqué dans `src/u2_standalone/godrays_data.h`.
- `godrays.vert` projette les positions monde, conserve UV, attr1 et clip.w ; même inversion Y que `temple.vert`. La ligne w de la matrice donne la direction caméra pour les poids triplanaires ; la ligne z sert uniquement aux vues orthographiques des tests.
- `godrays.frag` lit le masque sRGB en linéaire et la profondeur D32 de la scène. Reconstruction `(-near*far/(far-near))/(z-far/(far-near))`, near=0.24, far=5000. Transition douce `(sceneW-clipW)/(2*0.5)`, clamp [0,1]. Reprise des constantes PS [50..53,56..59], dont exp2 pour le produit distance/hauteur et exp pour le terme de hauteur inférieur, conformément au GLSL fourni.
- L'image BC4 `fs_img0` manque : convention explicite du viewer, bruit procédural périodique doux, échantillonné sur les trois plans et les deux offsets attr4±attr3, pondérés par abs(direction caméra). Phase figée de la capture : `fract(12.5066671*0.075)`. Aucune texture externe inventée.
- `godrays_pass` : HDR LOAD/STORE, blend One/One, cull NONE, sans attachment profondeur et sans écriture profondeur ; profondeur scène lue par le PS. Dessin de 144 indices seulement si `sun_scale>0`. Transitions D32 attachment→shader-read→attachment, dépendances HDR avant la passe et vers bloom.
- Suppression du raymarch `shaftAccum` uniquement ; brouillard atmosphérique et conventions d'exposition/tonemap conservés.
- Les nouveaux SPIR-V `.inc` sont produits avec le même `glslc --target-env=vulkan1.0 -mfmt=c` que les shaders existants. [Script dédié](../src/u2_standalone/shaders/build_godrays.ps1) appelé par `scratch/build_msys2.ps1`, avec échec propagé et mise à jour seulement si contenu différent. `gpu/CMakeLists.txt` est consulté sans modification ; un appel Ninja direct utilise les `.inc` déjà générés, un changement GLSL demande le script de build.

## Validation et corrections

- `git diff --check` : réussi.
- [Build final MSYS2](../scratch/c33-step2-build-final.log) : compilation shaders/C++, liens `bb-probe` et `uncharted2-native`, déploiement réussis. SHA exécutable compilé et déployé identique : `16437f0f597eae6d54560f505ab1ba84c86c28c3bd69788364965b4d7e9a7020`.
- [Hybride 6 s demandé](../scratch/c33-step2-hybrid-final-6.log) : STOPPED_AFTER_TIMEOUT, avant les autotests. [Complément justifié 18 s](../scratch/c33-step2-hybrid-final-18.log), [runtime conservé](../scratch/c33-step2-hybrid-final-runtime-18.log) : SelfTest **886**, full-body **831**, EngineTest **829/829**, STOPPED_AFTER_TIMEOUT. Aucun crash, Guest fault ou nouvelle assertion ; processus résiduels arrêtés après conservation du journal.
- [Natif final 10 s](../scratch/c33-step2-native-final.log) via `run_native_test.ps1` sans argument : full-body **831**, assertions **844/844**, sortie **0**, vrai chemin Vulkan, première frame GPU **2.27 ms**. Pas de fallback CPU. Deux assertions C33 vérifient une contribution visible sous la caméra capturée avec soleil actif et l'occlusion des quads derrière un écran opaque proche. Le test de l'ancien raymarch via shadow map est remplacé ; le test atmosphérique reste en place.
- Même exécution avec `VK_LAYER_PATH=C:/VulkanSDK/1.4.328.1/Bin`, `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation`, `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` : **aucune erreur ni avertissement de validation, aucun diagnostic SYNC** dans le journal final.
- Le premier essai a révélé des incompatibilités de framebuffer entre passes bloom clear/add (VUID 00904) : chaque passe dispose désormais de ses framebuffers compatibles. L'import SDL demandait TRANSFER_DST absent de l'image finale (VUID 02662) : usage ajouté. Ces corrections sont limitées au renderer natif. L'essai initial conservé sous `scratch/c33-step2-native.log` n'est pas présenté comme validation réussie.

## Preuve visuelle et limites

Capture par le chemin existant `BB_NATIVE_CAPTURE` : `SDL_RenderReadPixels` après le rendu temple/titre, avant `SDL_RenderPresent`. [BMP original](../scratch/c33-step2-framebuffer-final.bmp), PNG encodé sans retouche et égalité des octets RGBA décodés vérifiée. Inspection du PNG final : faisceaux de plafond nettement visibles, orientés avec les quads et composités derrière le titre. Le PNG C25 antérieur est conservé et embarqué dans la nouvelle galerie pour comparaison qualitative ; les instants de capture diffèrent.

Vérification du HTML autonome : les deux `data:image/png;base64` se décodent exactement vers le PNG C33 et le PNG C25 inchangé. Une tentative supplémentaire de capture du HTML avec Edge headless n'a pas produit de fichier ; la vérification d'intégrité des images embarquées et l'inspection du PNG réel sont réalisées, sans prétendre à une inspection navigateur réussie.

Ce résultat reproduit la géométrie et le masque capturés, pas tout le pipeline original. Le bruit BC4 remplacé, la phase fixe, les matériaux, le brouillard et le post-traitement du viewer empêchent une égalité pixel à pixel avec bb-probe. L'identité du propriétaire PAK et le nombre d'émetteurs logiques ne sont pas établis.

Prochaine expérience : récupérer `fs_img0` BC4 par une capture bornée autorisée, valider son swizzle et son échantillonnage pour remplacer le bruit procédural ; comparer ensuite au framebuffer hybride sous caméra/phase corrélées.

Aucune écriture dans `gpu/`, aucun sous-audit, aucun commit. `.agents/`, le sous-module FSR modifié et les deux fichiers expressément protégés sont préservés. Le suivi antérieur est archivé intégralement par `rotate_current_work.py` avant remplacement.
