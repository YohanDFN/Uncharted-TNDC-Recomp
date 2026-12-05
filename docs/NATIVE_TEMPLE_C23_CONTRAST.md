# C23 — LUT et contraste du menu-temple

Date : 2026-11-14. Branche : dev-native. Base réelle : f9722564c056463816981b57df12173545df641e ; C22 sert de comparaison visuelle car il est le dernier état des mêmes shaders.

## Observation des archives

`scratch/c23_psarc_index.py` lit les en-têtes, TOC et seulement l'entrée des noms de fichiers de `bin.psarc` et `core.psarc`, sans extraction des assets. Les tailles, limites et le nombre de noms sont vérifiés.

- bin : 641 entrées, dont l'index (29 763 octets de noms). Shader `bin/shaders/bytecode/Cs_BlendLut.cxo`, DDS sous `boot1/`, aucun chemin menu/temple ni LUT de niveau.
- core : 90 entrées, dont l'index (2 585 octets de noms). Dix PNG `lut0/ps4/photo-mode/lut-photomode-filter-01.PNG` à `-10.PNG` ; DDS sous `vtex1/ps4/photo-mode-frames/`, aucun chemin menu/temple.

[Résultats complets](preuves_avancement/2026-11-14/c23-psarc-index.json). Cette recherche ne démontre pas l'absence de données de grading imbriquées dans les PAK ; elle ne justifie aucun sampler3D de niveau. Pipeline C++ conservé.

## Hypothèse et modification

Hypothèse falsifiable : réduire le rebond et le fill du viewer, puis le voile dans l'ombre et le pied de courbe filmique, assombrit les recoins et le mur du fond tout en gardant visibles le bronze et les joyaux turquoise. Critère : capture réelle plus sombre dans ces zones, reflets encore lisibles, tests SH sans soleil préservés.

`temple.frag` : plancher directionnel dans l'ombre 0,28 → 0,16 ; fill 0,22 → 0,12. Facteur du brouillard multiplié par `mix(0.35,1.0,shadow)`. Les termes spéculaires restent identiques.

`post.frag` : vignette 0,24 → 0,38 ; après Hable, gain commun aux canaux de 0,78 à 1 selon la luminance (smoothstep 0 à 0,35). Ce gain préserve les rapports RGB ; les hautes lumières dépassant ce seuil ne subissent pas ce pied de courbe. Toutes les modifications sont dans les branches soleil positif. La branche `sun_scale == 0` reste identique.

Ces paramètres sont une convention du viewer, pas des valeurs prouvées du moteur PS4.

## Validation et résultat

- `git diff --check` : aucune erreur d'espacement.
- `powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : compilation des deux shaders et exécutable, déploiement réussi. Avertissements CMake préexistants. Une répétition a rencontré un verrou transitoire sur bb-probe.exe ; après disparition du processus, dernière répétition sans erreur, aucun travail de compilation restant. SHA-256 des exécutables compilés/déployés identiques. Un essai direct sans Bypass a été refusé par la politique PowerShell et n'a pas exécuté le build.
- `scratch/run_native_test.ps1 6` via PowerShell : full-body 831, EngineTest 839/839, sortie 0, fermeture propre, frame 1 à 5,39 ms GPU. Assertions Vulkan SH sans soleil existantes réussies.
- `scratch/run_test.ps1 30` via PowerShell : SelfTest 886, full-body 831, EngineTest 825/825, `STOPPED_AFTER_TIMEOUT`. Aucun crash, Guest fault ni nouvelle assertion observé.
- [Journaux](preuves_avancement/2026-11-14/c23-native.txt), [hybride](preuves_avancement/2026-11-14/c23-hybrid-console.txt), [compilation initiale](preuves_avancement/2026-11-14/c23-build.txt).

[Capture réelle C23 et galerie autonome](preuves_avancement/2026-11-14/preuves_avancement.html#c23), [provenance et hashes](preuves_avancement/2026-11-14/provenance.json). PNG converti sans retouche depuis SDL_RenderReadPixels/SDL_SaveBMP. Inspection visuelle C22/C23 : mur du fond et recoins plus sombres, voile réduit, reflets du bronze et joyaux turquoise encore visibles. PNG embarqué dans le HTML vérifié octet pour octet. Aucun test d'affichage navigateur automatisé effectué.

Limites : exposition fixe, éclairage et brouillard du viewer ; l'overlay du titre est présent dans les deux captures malgré `BB_NATIVE_CAPTURE_PAGE=ROOT`. Aucun asset de LUT 3D menu-temple démontré. Aucun code PS4 exécuté par le natif. Aucun changement dans `.agents/` ni `gpu/third_party/fsr-vulkan`.

Prochaine expérience éventuelle : rechercher une référence de grading dans les données du niveau et prouver son format avant tout ajout de sampler3D. Le chantier borné de contraste est terminé.
