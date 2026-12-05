# C26 — Audit ciblé des volumes de menu-temple (2026-11-14)

Branche `dev-native`, HEAD `f7f0088cad50dbbde1e54ffc77096bb6d48cb419`. Aucun commit.
Hypothèse testée : un volume déjà présent dans GEOMETRY_1 serait écarté par un filtre ou envoyé dans une passe opaque du viewer.

## Résultat observé

Le lancement natif de 6 s décode 13 meshes (12383 sommets, 13680 triangles), tous avec un matériau résolu (indices 0..12). Aucun mesh volumétrique identifié dans ce snapshot. Les trous dans les suffixes Submesh sont présents dans les noms des enregistrements ; le décodeur ne les crée pas par filtrage.

Préfixe commun des noms : `menu-temple.Prototype0.`. Les matériaux ci-dessous sont les 13 matériaux effectivement référencés, sans extrapolation à d'autres ressources du pak.

| Mesh | Matériau complet (chemin, UUID, effet) | Sommets | Triangles |
|---|---|---:|---:|
| `Submesh0` | `levels/temple/walls/tmp-stone-crumpled-blend:redpaint-to-lrg-brick,f8906991-3ff7-4224-813f-2dc43d693c13,blend-color-bump-specular.fx` | 321 | 224 |
| `Submesh1` | `levels/temple/outsourced/tmp-entry-statue-bag-of-kittens:01,64f493ad-e77a-4be1-989d-c923f5a18cba,blend-color-bump-specular.fx` | 318 | 381 |
| `Submesh2` | `levels/temple/outsourced/tmp-face-gold:03,8c22f309-4adb-4a4c-afdb-b31fd22ff08c,blend-color-bump-specular.fx` | 675 | 783 |
| `Submesh4` | `levels/temple/outsourced/tmp-face-gold:swirls,834c8907-7714-4e30-9d1f-28ddafa349b9,blend-color-bump-specular.fx` | 2055 | 2929 |
| `Submesh10` | `levels/temple/outsourced/tmp-face-gold:01,658ae594-31ee-4a72-bd8f-389ed9d77fb5,blend-color-bump-specular.fx` | 453 | 515 |
| `Submesh12` | `levels/temple/outsourced/tmp-face-gold:06,2b5fa577-07e4-413c-b875-d9152d84ac77,blend-color-bump-specular.fx` | 662 | 653 |
| `Submesh14` | `levels/temple/outsourced/tmp-face-gold:02,edc64661-4fce-441d-9f6f-f1932ba08491,blend-color-bump-specular.fx` | 2348 | 2569 |
| `Submesh21` | `levels/temple/stone/tmp-stone-column-to-drk-cheaper:tmp-pillar-stone,cca5ccf1-1abf-4c4e-b766-07a40006195a,blend-color-bump-specular.fx` | 1662 | 1245 |
| `Submesh25` | `levels/temple/walls/tmp-stone-crumpled-blend-cheaper:tmp-mural-to-paint,f5017653-7620-4dea-adc0-f189de2929bb,blend-color-bump-specular.fx` | 170 | 168 |
| `Submesh26` | `levels/temple/plants/tmp-hanging-vine:default,242ee757-b93a-4795-9661-1b5aaa4c3ea5,leaf-color-bump-specular.fx` | 297 | 205 |
| `Submesh27` | `levels/temple/outsourced/tmp-face-gold:05,e91642a3-afd8-4a12-8209-eefb71d48b16,blend-color-bump-specular.fx` | 2876 | 3581 |
| `Submesh35` | `levels/temple/walls/tmp-stone-crumpled-blend-cheaper:plaster-to-yellowpaint-copy,c9d20008-4356-4ba8-9647-c6e52d5d24c1,blend-color-bump-specular.fx` | 59 | 57 |
| `Submesh36` | `levels/temple/metal/tmp-metal-gold-dish:war-metal-bronz,7b0d55e3-99a8-4d4a-bade-9c59a690f796,color-bump-specular.fx` | 487 | 370 |

11 matériaux utilisent `blend-color-bump-specular.fx`, un `leaf-color-bump-specular.fx` (Submesh26, liane), un `color-bump-specular.fx` (Submesh36, plat métallique).

## Décodage et rendu

- `geometry_preview.cpp:148..347` : count `meta+0x28`, tableau `meta+0x30`, stride 0x88 ; tous les enregistrements sont parcourus puis ajoutés. Les incompatibilités de formats/plages font échouer le décodage complet, sans supprimer discrètement un mesh. La recherche par hash résout matériau/textures ; aucun test sur un nom volumetric/shaft/ray/dust.
- `level_resources.cpp:95..161` : EFFECT_TABLE contient 3 noms d'effets, 13 entrées (offset de shader dans la page et clé opaque), et 188 noms dans `technique_names`. **Ces 188 noms ne prouvent pas 188 passes exécutables** : le tableau contient aussi des uniformes et des samplers (`g_tBlendMap`, `SunlightShadowMapSampler`, `g_tTransparencyMap`, etc.). Le snapshot ne décode ni le programme ni les états de blend, ni la correspondance entrée/matériau/technique.
- Aucun des 188 noms ne contient volum/shaft/ray/dust/additive/alpha (recherche insensible à la casse). Les correspondances blend/sun sont des paramètres de mélange de surfaces et d'ombres : inventaire intégral conservé dans [le relevé](../scratch/c26-menu-temple-inventory.txt), avec les 13 clés et offsets bruts. Une clé n'est pas assimilée à un identifiant shader GPU.
- `temple_preview.h:64..75,104..296` : les 13 meshes sont chargés, puis des SimpleActor sont ajoutés séparément. Aucun filtrage de meshes par matériau ou technique. `g_tColorMap2`, `g_tSpecMaskMap2`, `g_tBlendMap`, softness/offset/UV scale servent au mélange de deux surfaces. Le nom blend n'établit donc pas un volume additif.
- Transparence : texture Trans/Alpha préparée selon la convention de cutout du viewer ; GPU alpha < 0.5, CPU cutout lorsque la carte a été préparée. La liane n'est pas ignorée. La fidélité complète du blend PS4 des feuilles n'est pas démontrée.
- `vulkan_temple_renderer.cpp:325..326` : profondeur écrite, blend de géométrie désactivé. Le blend ONE/ONE à 476..482 appartient au bloom plein écran. Le viewer ne consulte pas EFFECT_TABLE pour sélectionner une passe de géométrie. Cela constitue une limitation générale ; aucun volume concret de ces 13 meshes n'a été prouvé envoyé à tort en opaque.

## sun_params et shader 0xecd20bdd

Le lecteur natif explicite est `u2_native_ReadLightTable`, `level_resources.cpp:306..330` : pointeur relocalisé à `meta+0x58`, vérification de plage 0x24, six floats finis à +0..+0x14, direction à +0x18..+0x20. Le snapshot conserve les six valeurs sans sémantique physique attribuée. Aucun consommateur de `sun_params` dans le rendu : uniquement lecteur, journal de package_manager et tests.

Valeurs runtime : `sun_params=(0.94223,0.334223,0.0222841,-52.1731,21.2885,-98.9614)`, direction `(0.0628958,-0.982745,0.173946)`, 874 probes, 0 lumière dynamique déclarée.

Recherche ciblée dans `u2_engine_map.json` : aucune référence explicite `sun_params`, `SunParam` ou `LIGHT_TABLE_1`. `lightenv-mgr.cpp`, fonction cartographiée `0x00D01020`, possède les chaînes `CreateLightListBasingOnLightTable` et assertions de comptes point/spot/directionnel (traps D02BCF/D02C09/D02C4A). C'est une piste de désassemblage, **pas la preuve d'une lecture de meta+0x58**. Aucun lecteur ELF original de ce champ n'a été établi par cet audit.

Le GLSL fourni [c26_ecd20bdd.glsl](../scratch/c26_ecd20bdd.glsl) montre les entrées interpolées, un sampler2DArrayShadow et un sampler2D ; le fragment seul ne décrit pas les buffers de géométrie ni l'état de blend fixé par la commande GPU. Il manque une corrélation draw original → buffers/index/transform → ressource pak ou géométrie générée → matériau/technique/texture → constantes et état de blend. L'absence de volume identifié dans GEOMETRY_1 ne prouve pas son absence du pak entier ou d'autres packages.

Décision : aucune passe additive ajoutée ; ni mesh candidat prouvé ni données/bindings suffisants. Prochaine expérience : sur le draw hybride réel 0xecd20bdd, capturer de façon bornée buffers, indices, ressources et constantes, puis remonter leur propriétaire ; suivre séparément le lecteur ELF du bloc soleil. Ne pas déduire de rôle physique des six floats par leur seule valeur.

## Preuves et validation

Instrumentation temporaire : une liste par chargement de menu-temple (13 meshes, 188 noms, 13 entrées), seulement sur snapshots déjà validés. Le chargement est répété par les tests puis par le viewer ; inventaire dédupliqué. Sources restaurées octet pour octet après capture ; [patch reproductible](../scratch/c26-diagnostic.patch) conservé hors du moteur.

- [Build diagnostic](../scratch/c26-diagnostic-build.log), [natif diagnostic 6 s](../scratch/c26-diagnostic-native.log) : EngineTest full-body 831 et 843/843, sortie 0.
- [Build après retrait](../scratch/c26-final-build.log) : réussi.
- [Hybride 30 s](../scratch/c26-final-hybrid-test.log), [journal runtime préservé](../scratch/c26-final-hybrid-runtime.log) : SelfTest 886, full-body 831, EngineTest 829/829 ; STOPPED_AFTER_TIMEOUT attendu.
- [Natif final 6 s](../scratch/c26-final-native-test.log) : full-body 831, EngineTest 843/843, sortie 0. Aucun crash, Guest fault ou nouvelle assertion observé. `git diff --check` propre.
- Aucun changement d'image ni capture visuelle nécessaire ; aucun changement persistant de code.
