# C117a — Éclairage baké par sommet du menu temple

L’hypothèse est que le flux d’instance `id=8` réduit la sur-luminosité des creux de la statue relevée en C113. Les critères locaux sont la concordance avec les valeurs de `buf[3]` et l’absence de contribution SH sur un triangle éclairé uniquement par ce flux. La comparaison de la scène réelle avec `bb-probe` reste à faire. [Audit C113](C113_MENU_TEMPLE_STATIC_SHADOWS.md#localisation-exacte-de-buf3-dans-la-table-dinstances-geometry_1-menu-templepak)

## Décodage et rendu

- Le décodeur suit `GEOMETRY_1` jusqu’aux `SubmeshInstance` et associe chaque enregistrement par son nom exact. Les pointeurs relogés sont bornés dans la page de métadonnées et contrôlés pour leur alignement. Il accepte un descripteur unique `0x0a080008` de stride 8 et de taille égale à huit octets par sommet. Le flux facultatif reste absent si l’association est ambiguë ou si le contenu est manquant, non fini ou entièrement nul.
- Les **13 sous-meshes** de `menu-temple.pak` fournissent un flux valide, soit 12 383 valeurs `float4`. Pour `Submesh14`, les 2 348 tuples ont au moins une composante non nulle. Les premiers tuples correspondent à la signature capturée, `(13, 13, 7, 0) / 512` et `(31, 38, 40, 0) / 512`. Le tuple d’index 501 vaut `(1/512, 0, 0, 1)`.
- Vulkan transporte le `float4` et le flag de présence dans les composantes W libres des attributs SH. Le test existant de `maxVertexInputAttributes` couvre toujours 13 attributs et `sizeof(TempleVertex)` reste vérifié à 192 octets. Les deux copies suivies de chaque `.inc` sont identiques à celle produite par CMake avec `glslc`.
- Le shader applique `6.99962 * baked.rgb * clamp(dot(mappedNormal, vertexNormal), 0, 1)²` et supprime la contribution spéculaire SH sur ce chemin. Le GLSL de référence multiplie le diffus baké par `fs_img7.w` (`_698` dans `55af766b.glsl`, voir `_990/_998/_1000`). Le natif conserve sa modulation SSAO dans le rendu temps réel et son chemin SH diffus et spéculaire pour les meshes sans ce flux. La composante W de chaque tuple est transportée. Son application à l’ombre solaire lointaine reste hors de cette itération. [Audit C40](C40_LIGHTING_SHADOWS_AUDIT.md)

## Validation locale sur `4435ef9` avec C117a

- Build MSYS2 `-Target Native` avec `-Wall -Wextra -Werror` et `git diff --check` réussis.
- Runner natif standard de 6 s, **1 217/1 217 assertions**, premier marqueur `realtime frame=1` et sortie 0. Le test HDR compare deux triangles en contre-jour avec une sonde SH active. Il vérifie que le triangle dont le RGB baké vaut zéro reste sombre et que celui dont le RGB est positif respecte la plage attendue du signal, SSAO comprise. [Journal natif](../out/test-runs/native-947td4fm/runtime.log)

## Validation de clôture

Lancer les deux modes sous Khronos depuis la racine du dépôt. Le second run exige le marqueur du chemin opt-in.

```powershell
& scratch/build_msys2.ps1 -Target Native
$env:VK_INSTANCE_LAYERS = 'VK_LAYER_KHRONOS_validation'
Remove-Item Env:BB_ADR007_TONEMAP -ErrorAction SilentlyContinue
& scratch/run_native_test.ps1 6 -Expect 'realtime frame=' -Capture
$env:BB_ADR007_TONEMAP = '1'
& scratch/run_native_test.ps1 6 -Expect @('realtime frame=', 'ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered') -Capture
git diff --check
```

Vérifier l’activation de la couche, les verdicts et l’absence de VUID dans les journaux. Inspecter le framebuffer 1920 × 1080 et comparer les creux de la statue à la capture `bb-probe` au même cadrage. Publier la capture, la provenance et la galerie depuis la session principale. [Guide de validation](VALIDATION_WORKFLOW.md)
