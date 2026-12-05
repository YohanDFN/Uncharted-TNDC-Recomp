# C27 — capture bornée des draws PS 0xecd20bdd

Date UTC : 2026-11-14T22:55:50.301997+00:00. Branche `dev-native`, HEAD observé `f1b2cbfe31b7ebc476f64a288b1b55b04fd53028` (le suivi C26 indiquait un ancien HEAD). Aucun commit effectué. Aucun changement persistant du code ni du rendu.

## Hypothèse et méthode

Hypothèse falsifiable : un draw enregistré avec ce PS permet de déterminer son VS, ses constantes et ses ressources ; le VS décompilé permet de distinguer lecture de buffers et génération procédurale des positions.

Instrumentation temporaire dans `Rasterizer::DrawRecord`, après `scheduler.Record` et avant `FrameCapture::Draw`/`ResetBindings`, condition stricte sur le hash complet `0xecd20bdd`, compteur local limité à cinq enregistrements par processus. Sortie stdout préfixée `[C27]`, flush après chaque draw. Aucun accès mémoire guest ajouté : lecture des spans `UserData()`/`FlatUserData()` bornée par leur taille ; images/samplers via descripteurs préparés si présents, sinon les accesseurs utilisés par le binder. Les deux stages portent `snapshot=1` ; `prepared=0` pour les ressources PS observées. Pas de mutation guest ni de détour.

Preuves : [patch temporaire retiré](../scratch/c27-diagnostic.patch), [trace complète, 475 lignes](../scratch/c27_ecd20bdd_trace.log), [journal diagnostic 12 s](../scratch/c27-diagnostic-runtime-12.log), [journal diagnostic 18 s](../scratch/c27-diagnostic-runtime-18.log). Les journaux préexistants ont été sauvegardés dans [c27-pre-test-last_run.log](../scratch/c27-pre-test-last_run.log).

## Observations runtime

À 12 s : zéro ligne de draw ciblé dans le journal sauvegardé. À la tentative de 18 s : exactement cinq enregistrements complets, numérotés 1 à 5. Aucun sixième enregistrement. La limite du runner décrite plus bas empêche de considérer ces durées comme une mesure précise du premier draw après lancement.

Les cinq draws ont les mêmes hashes, comptes et états :

| Champ | Valeur observée |
|---|---|
| VS / PS | `0xe1b17168` / `0xecd20bdd` |
| is_indexed / num_indices / num_instances | 1 / 6 / 1 |
| Topologie du pipeline | 4 = `TriangleList` |
| first_vertex / first_instance | 0 / 0 |
| fetch_attributes | 0 |
| Blend RT0 | enable=1 ; couleur src=1 (`One`), dst=5 (`OneMinusSrcAlpha`), fonction=0 (`Add`) |
| Champs alpha RT0 | src=1, dst=5, fonction=0 ; separate_alpha_blend non capturé |
| Depth regs | enable=1, write=0, func=3 (`LessEqual`) |
| Flat / user data VS | 68 / 16 dwords |
| Flat / user data PS | 313 / 16 dwords |

Ce sont les états pipeline/regs, pas un relevé exhaustif de l'état Vulkan effectif (autres RT, masques, stencil, depth bounds non capturés).

Images PS : descripteurs guest, identiques sur les cinq draws ; dimensions de base calculées avec les champs codés moins un, niveaux selon `NumLevels()`. Pas de décodage d'asset ni de capture framebuffer.

| Binding | Adresse | Dimensions / couches | Format AMD | Type / mip levels |
|---|---|---|---|---|
| fs_img0 | `0x11372d0000` | 2048 × 2048 / 4 ; depth_field=3 | data=2 (`Format16`), num=0 (`Unorm`) | 13 (`Color2DArray`), base=0, last=0, levels=1 |
| fs_img1 | `0x115f06c000` | 1024 × 128 / 1 ; depth_field=0 | data=35 (`FormatBc1`), num=9 (`Srgb`) | 9 (`Color2D`), base=0, last=10, levels=11 |

| Sampler | raw0 / raw1 | clamp xyz | min / mag / mip | min LOD / max LOD / bias |
|---|---|---|---|---|
| 0 | `0000000000001092` / `4000000008500000` | 2,2,2 | 1 / 1 / 2 | 0 / 0 / 0 |
| 1 | `00fff00000000400` / `4000000008f00000` | 0,0,0 | 3 / 3 / 2 | 0 / 15.9960938 / 0 |

Les numéros de sampler suivent l'ordre des ressources du stage. Le PS déjà décompilé dans [C26](../scratch/c26_ecd20bdd.glsl) combine img0/samp0 en `sampler2DArrayShadow` et img1/samp1 en `sampler2D` ; cela ne prouve pas leur propriétaire dans le pak.

### Constantes PS [38..64]

Interprétations uint/float des mêmes bits, sans attribuer de sémantique aux offsets. Toutes ces valeurs sont identiques sur les cinq draws. La trace contient aussi les 16 user data de chaque stage pour chaque draw.

| Index | Hex (draw 1) | uint (draw 1) | float (draw 1) | Valeurs distinctes / 5 draws |
|---|---|---|---|---|
| 38 | 40f65869 | 1089886313 | 7.69829226 | 1 |
| 39 | 40dc84d2 | 1088193746 | 6.89121342 | 1 |
| 40 | 40b6c5b9 | 1085719993 | 5.71163607 | 1 |
| 41 | 42b2472a | 1118979882 | 89.1389923 | 1 |
| 42 | 3f7fdf3b | 1065344827 | 0.999499977 | 1 |
| 43 | bb23d70a | 3139688202 | -0.00249999994 | 1 |
| 44 | 40200000 | 1075838976 | 2.5 | 1 |
| 45 | 40a00000 | 1084227584 | 5 | 1 |
| 46 | 41340000 | 1093926912 | 11.25 | 1 |
| 47 | 41a00000 | 1101004800 | 20 | 1 |
| 48 | 41a056a5 | 1101026981 | 20.0423069 | 1 |
| 49 | 40200000 | 1075838976 | 2.5 | 1 |
| 50 | 40bcb537 | 1086108983 | 5.89712095 | 1 |
| 51 | c22a3c69 | 3257547881 | -42.5589943 | 1 |
| 52 | 00000000 | 0 | 0 | 1 |
| 53 | 00000000 | 0 | 0 | 1 |
| 54 | 3d226473 | 1025664115 | 0.0396465771 | 1 |
| 55 | 3e65d926 | 1046862118 | 0.224461168 | 1 |
| 56 | 40b251b1 | 1085428145 | 5.5724721 | 1 |
| 57 | be4a30ca | 3192533194 | -0.197451741 | 1 |
| 58 | bc49c878 | 3158952056 | -0.0123158619 | 1 |
| 59 | 3b0e9055 | 990810197 | 0.00217535091 | 1 |
| 60 | c164af1b | 3244601115 | -14.2927504 | 1 |
| 61 | 3c32b357 | 1009955671 | 0.0109070158 | 1 |
| 62 | be27b1a5 | 3190272421 | -0.163763598 | 1 |
| 63 | 3cecf550 | 1022162256 | 0.0289255679 | 1 |
| 64 | 40e07f6d | 1088454509 | 7.0155549 | 1 |

### Constantes VS [38..64]

| Index | Hex (draw 1) | uint (draw 1) | float (draw 1) | Valeurs distinctes / 5 draws |
|---|---|---|---|---|
| 38 | bee9f674 | 3203004020 | -0.456958413 | 1 |
| 39 | 4260bb83 | 1113635715 | 56.1831169 | 1 |
| 40 | be487aca | 3192421066 | -0.195780903 | 1 |
| 41 | 3f675045 | 1063735365 | 0.903568566 | 1 |
| 42 | bec31eee | 3200458478 | -0.38109535 | 1 |
| 43 | c24bc511 | 3259745553 | -50.9424477 | 1 |
| 44 | 3ed366c0 | 1054041792 | 0.412893295 | 1 |
| 45 | 3edb5cf2 | 1054563570 | 0.428443491 | 1 |
| 46 | 3f4dc029 | 1062060073 | 0.803713381 | 1 |
| 47 | 42329cef | 1110613231 | 44.6532555 | 1 |
| 48 | 00000000 | 0 | 0 | 1 |
| 49 | 00000000 | 0 | 0 | 1 |
| 50 | 00000000 | 0 | 0 | 1 |
| 51 | 3f800000 | 1065353216 | 1 | 1 |
| 52 | bfa6d017 | 3215380503 | -1.3032254 | 1 |
| 53 | 00000000 | 0 | 0 | 1 |
| 54 | 80000000 | 2147483648 | -0 | 1 |
| 55 | 00000000 | 0 | 0 | 1 |
| 56 | 00000000 | 0 | 0 | 1 |
| 57 | 40144731 | 1075070769 | 2.31684518 | 1 |
| 58 | 00000000 | 0 | 0 | 1 |
| 59 | 00000000 | 0 | 0 | 1 |
| 60 | 00000000 | 0 | 0 | 1 |
| 61 | 00000000 | 0 | 0 | 1 |
| 62 | 3f800193 | 1065353619 | 1.00004804 | 1 |
| 63 | be75c595 | 3195389333 | -0.240011528 | 1 |
| 64 | 00000000 | 0 | 0 | 1 |

## Origine des sommets

Décompilation avec `C:/msys64/clang64/bin/spirv-cross.exe user/cache/CUSA02343/0x00000000e1b17168_0.spv --output scratch/c27_vs.glsl` : [GLSL variante 0](../scratch/c27_vs.glsl). Les variantes `_1.spv` et `_2.spv` existent également ; [variante 1](../scratch/c27_vs_variant1.glsl), [variante 2](../scratch/c27_vs_variant2.glsl), décompilées avec le même outil.

Dans les trois variantes, `uint(gl_VertexID) * 6u + (buf1_off >> 2u)` indexe trois floats de position dans `ssbo_2_3` (binding 5). Le pas est de six dwords (24 octets). Les bindings 6 et 7 fournissent également des attributs empaquetés half. Les positions sont ensuite transformées avec le flatbuf. L'absence de fetch attributes ne signifie donc pas absence de données de sommets : lecture manuelle dans des storage buffers. `gl_VertexID` est le nom GLSL produit par spirv-cross pour l'index du sommet, utilisé ici comme adresse de lecture ; aucune position purement procédurale n'est démontrée.

Limite : hash VS capturé, mais indice de variante SPIR-V non capturé. La conclusion sur les buffers est commune aux trois variantes. Les adresses, contenus des buffers et indices eux-mêmes n'ont pas été capturés ; six indices en triangles ne prouvent ni une forme géométrique précise ni le mesh propriétaire.

## Nettoyage et validations

- Build instrumenté : [log](../scratch/c27-diagnostic-build.log), compilation et liens réussis, déploiement annoncé réussi. Tests diagnostics 12 et 18 s : SelfTest 886, full-body 831, EngineTest 829/829 et `STOPPED_AFTER_TIMEOUT`.
- Restauration byte à byte du fichier original. Première tentative de build nettoyé : [log](../scratch/c27-final-build.log), `ninja: no work to do` puis erreur de copie de l'exécutable encore utilisé ; cette tentative ne valide pas le nettoyage du binaire.
- Horodatage source actualisé puis rebuild : [log de reprise](../scratch/c27-final-build-retry.log), recompilation effective de `vk_rasterizer.cpp`, archive et deux liens, déploiement annoncé réussi sans erreur de copie. Les invocations PowerShell de build ont rendu 1 malgré la fin annoncée réussie ; les étapes de compilation/liens et les hashes de déploiement ont donc été vérifiés directement.
- Build nettoyé, tests 6 s : [première tentative](../scratch/c27-final-test.log), [répétition](../scratch/c27-final-test-6-retry.log), [tentative avec SELFTEST=1 et BB_TIMEOUT=5](../scratch/c27-final-test-6-controlled.log). Tous annoncent `STOPPED_AFTER_TIMEOUT`, mais aucun ne fournit les lignes de succès SelfTest/full-body/EngineTest. Leur validation complète à 6 s reste non établie.
- Complément nettoyé 12 s : [log](../scratch/c27-final-test-12.log), timeout, lignes de tests absentes ; journal avec octets NUL, donc non retenu comme validation fonctionnelle.
- Complément nettoyé 18 s, après arrêt explicite des instances restantes, `BB_U2_SELFTEST=1`, `BB_TIMEOUT=0` : [test](../scratch/c27-final-test-18.log), [runtime](../scratch/c27-final-runtime-18.log). SelfTest **886**, full-body **831**, EngineTest **829/829**, **STOPPED_AFTER_TIMEOUT**. Zéro ligne C27, zéro octet NUL dans ce journal. Aucun crash, Guest fault ou nouvelle assertion observé dans le journal retenu.
- `git diff --check` réussi ; aucun diff de `vk_rasterizer.cpp`. Sous-module et fichiers utilisateur préexistants préservés. Aucun changement natif/viewer, donc pas de test natif ni de preuve visuelle nouvelle.

Limite runner observée : `taskkill`/`tasklist` retournent accès refusé dans cet environnement ; `run_test.ps1` peut annoncer un arrêt au timeout alors que des processus `bb-probe` survivent. Des écritures tardives et des octets NUL ont été observés lors des tentatives intermédiaires. Arrêt effectué via `Get-Process -Name bb-probe | Stop-Process -Force` avant et après la dernière validation. Les captures diagnostiques conservées 12/18 s ne contiennent aucun NUL, mais la provenance temporelle exacte des draws entre processus n'est pas établie. La borne d'instrumentation est par processus.

## Résultat et prochaine expérience

Capture diagnostique terminée : hashes, draw indexé, constantes et deux couples image/sampler obtenus ; sommets lus en buffers d'après les trois variantes VS. Instrumentation intégralement retirée. Validation fonctionnelle du build nettoyé obtenue à 18 s ; critères fonctionnels à 6 s non observés. Aucune liaison mesh/pak ou identité de volume établie.

Prochaine expérience : capturer les descripteurs et contenus bornés des buffers VS et de l'index buffer pour ce couple de shaders, avec contrôle fiable de la durée de vie du processus, puis corréler avec GEOMETRY_1. Ne pas inférer le propriétaire depuis le seul nom du shader.

Intégrité des sources restaurées, binaires déployés, trace et SPIR-V : [SHA-256](../scratch/c27-sha256.txt).
