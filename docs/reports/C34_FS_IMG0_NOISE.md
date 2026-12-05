# C34 étape 1 — fs_img0 BC4 capturée

Validation du 2026-11-15T00:06:04.326792+00:00, branche `dev-native`, HEAD `c697012a04baa38c719c2fd77cf34284dfbb5b2b`. Aucun commit créé. Cette étape diagnostique ne modifie pas le rendu natif.

## Hypothèse et capture

Hypothèse : le mip0 de fs_img0 au premier draw du PS `0x1316fb95`, entre les flips 828 et 829, contient un bruit BC4 non uniforme ; la lecture `.y` reçoit ce bruit par le T#.

Instrumentation temporaire au hook DrawRecord : condition hash + compteur guest égal à 828, verrou et booléen one-shot, un seul draw. `OnGuestFlip()` incrémente `g_guest_frames` : 828 désigne donc l'intervalle avant son incrément à 829, selon la convention C33. La trace ne prétend pas enregistrer un second événement Flip : la sélection est faite au draw. Référence : [C33](C33_1316FB95_GODRAYS_TRACE.md).

Lecture immédiate, sans écriture guest ni pointeur conservé : bornes du sharp vérifiées ; format/dimensions/couche/mip vérifiés ; alignement 256, plage guest 40 bits sans débordement, `IsValidGpuMapping`, VMA `ClampRangeSize`, puis `ReadProcessMemory` avec longueur exacte, plafond 131072. `bounded=1 readable=1 written=131072`, `sharp_ok=1`.

Preuves : [trace T#](../scratch/c34_img0.log), [dump brut](../scratch/c34_img0.bin), [patch retiré](../scratch/c34-diagnostic.patch), [script d'instrumentation](../scratch/c34_instrument.py), [SHA source](../scratch/c34-source-sha256.json), [SHA exécutable instrumenté](../scratch/c34-instrumented-exe-sha256.txt).

Le runner 18 s a démarré vers 00:02:18 UTC ; les fichiers ont été produits à 00:02:50 UTC le 15 novembre 2026, après sa fin nominale (journal runner terminé vers 00:02:40). Le processus survivant a été conservé jusqu'à obtention du dump puis arrêté explicitement. La capture ne s'est donc pas produite dans les seules 18 secondes nominales.

## Descripteur et swizzle prouvés

```text
frame=828 draw_idx=0 ps_hash=1316fb95
fs_img0 raw=115ee380,02600000,007fc1ff,96d90324,003fe000,00000000,00000000,00000000
dst_sel_x=4 dst_sel_y=4 dst_sel_z=4 dst_sel_w=1 width=512 height=512 pitch=512 tiling=13 data_format=38 num_format=0 base_address=115ee380 address=115ee38000 base_level=0 last_level=9 layers=1 type=9
vk_format=139 mip0_size=131072 mip0_pitch=512 mip0_height=512 mip0_offset=0 guest_size=177152
dump fs_img0 bounded=1 readable=1 written=131072
sharp_ok=1
```

Les huit dwords bruts préservent le T# complet, y compris les champs non détaillés. `base_address` est la valeur encodée ; `address = base_address << 8`. Dimensions décodées : 512×512, pitch 512, GNM data 38 / num 0 = BC4 UNORM ; Vulkan 139 = BC4_UNORM_BLOCK. Mip0 : offset 0, taille 131072, pitch/hauteur 512. La ressource entière fait 177152 octets, niveaux 0 à 9 ; seul mip0 est copié.

`CompSwizzle` dans `gpu/shadps4/video_core/amdgpu/pixel_format.h` définit 4=Red et 1=One. Le T# sélectionne donc `(R,R,R,1)`. `Image::DstSelect()` dans `resource.h` et `RemapSwizzle()` conservent ce mapping pour BC4. Le [GLSL fourni](../scratch/c32_ps/1316fb95.glsl), lignes 121, 134 et 135, lit explicitement `.y` de fs_img0 : cette composante correspond au canal rouge BC4, et non à un canal vert stocké séparément. Aucun détour ajouté.

## Désentrelacement et image

[Décodeur reproductible](../scratch/c34_decode.py), [statistiques](../scratch/c34-analysis.json), [PNG niveaux de gris](../scratch/c34_img0_decoded.png). 128×128 blocs BC4 de 8 octets ; microtuiles de 8×8 blocs, 16 tuiles par ligne. Adresse bloc = `(((by//8)*16+bx//8)*64 + Morton3(bx,by))*8`, bits x puis y entrelacés. Le script vérifie que les 16384 offsets couvrent exactement le dump, sans trou ni doublon. Chaque bloc décode deux extrémités UNORM et 16 indices de 3 bits ; les deux modes d'interpolation BC4 sont traités. PNG 8 bits arrondi au plus proche (demi vers le haut), sans transformation sRGB.

- Dump : 131072 octets, 130642 non nuls.
- PNG : 512×512, 171967 octets ; 191 niveaux distincts, min 33, max 223, moyenne 125.139968872070 / 255.
- Avant quantification PNG : UNORM min 0.129411764706, max 0.874509803922, moyenne 0.490746281301, écart-type 0.127288316746.
- Écart absolu moyen entre voisins : x 2.484249, y 2.463070 niveaux / 255.

Inspection visuelle du PNG effectuée : bruit nuageux lisse, variations larges et détails fins, ni vide ni uniforme ; aucune grille de microtuiles apparente. L'aspect évoque un bruit corrélé ; il ne prouve ni algorithme de génération ni distribution théorique. C'est un **asset décodé**, pas un framebuffer ; aucune évolution visuelle du port natif et aucune galerie modifiée.

SHA-256 dump : `7ad531053ab256ace0af98c50034e322fecc48212345f62fc893818676472c6c`.

SHA-256 PNG : `a61228b8b48ca3fa0bf95d200dc209331a6f01ba83d4f5d346e2db1a044d41e2`.

SHA-256 pixels gris : `0be19cba72bb720f93fb28d0afe3037a032fcd5474b294d82f1fd04b7e97f433`.

## Restauration et validation

Source restaurée depuis sauvegarde binaire, égalité des octets vérifiée ; SHA-256 `312f602819d1fcbacd4aac72d11cabb3966260ebbe0e3d91723be5e1e1fef8a6`. Aucun recours à l'index Git ni reset. [Manifeste final](../scratch/c34-sha256.json).

- [Build instrumenté](../scratch/c34-diagnostic-build.log) et [build final](../scratch/c34-final-build.log) : compilation effective du rasterizer, liens bb-probe et natif, déploiement réussi. Les commandes PowerShell remontent 1 malgré `Build and deployment successful!`, comportement déjà documenté en C33 ; les liens, le déploiement, l'égalité des SHA compilé/déployé et les tests complètent la validation, sans présenter ce code shell comme 0.
- [Diagnostic 18 s](../scratch/c34-diagnostic-test-18.log), [runtime conservé](../scratch/c34-diagnostic-runtime-18.log) : SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT.
- [Final 6 s](../scratch/c34-final-test-6.log), [runtime](../scratch/c34-final-runtime-6.log) : STOPPED_AFTER_TIMEOUT avant autotests ; complément nécessaire.
- [Final 18 s](../scratch/c34-final-test-18.log), [runtime](../scratch/c34-final-runtime-18.log) : SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT. Aucun crash, Guest fault, Fault: ou nouvelle assertion observé ; processus bb-probe résiduels arrêtés après tests.
- `git diff --check` réussi ; `git diff --ignore-submodules --exit-code -- gpu/ src/` vide (code 0). Le sous-module préexistant reste préservé. Aucun fichier interdit modifié, aucun commit.

Limites : un seul draw, un seul mip et une seule phase ; décodage CPU non comparé octet pour octet à une décompression GPU (arrondi matériel potentiellement différent). La cohérence visuelle et les contrôles d'adressage valident cette extraction, sans démontrer le rendu final ou les niveaux suivants. Prochaine expérience : intégrer ce bruit et son swizzle au natif dans une étape distincte, puis comparer des framebuffers à caméra/phase corrélées.
