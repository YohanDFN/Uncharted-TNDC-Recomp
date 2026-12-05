# C40 étape 1 — Audit complet Lumière & Ombres (Natif vs PS4 `bb-probe`)

Date : 2026-11-15 · Branche : `dev-native` (`f1df7cf`) · Sans modification du renderer natif ni de `gpu/`.

## 1. Résumé exécutif

L'audit comparatif entre le renderer Vulkan natif (`src/u2_standalone/`) et la capture réelle de la frame du menu titre PS4 dans `bb-probe` (`0x55af766b`, `scratch/c40_trace_55af766b.log`, `scratch/c31_full_frame_shaders.log`) explique pourquoi le bras de la statue et le feuillage central apparaissent plus sombres en natif que sur la référence hybride :

1. **Constantes C25 non recalibrées après C36/C38** : `temple.frag` applique encore les multiplicateurs viewer `0.48` (soleil diffus), `0.08` (fill), `0.35` (env spéculaire) et `0.08` (soleil spéculaire), calibrés à l'époque pour Reinhard + `E = 2.05`. Depuis C36 (`c36Tonemap`) et C38 (`E = 1.03694546`), ces gains compriment fortement les tons moyens et les zones partiellement ombragées.
2. **Architecture d'éclairage différente** : sur PS4, `0x55af766b` consomme des tampons écran pré-calculés (`fs_img7` en `960×540` pour ombre/SSAO, `fs_img8` et `fs_img9` en `1920×1080 RGBA16F`), plus un terme zénith/rebond `(1, 1, 1) * clamp(N.y, 0, 1)` (`fd[104..106]=(1,1,1)`, `fd[108..110]=(0,-1,0)`) et un multiplicateur spéculaire d'environnement `fd[125] = 0.5` (contre `0.35` en natif).
3. **Ombres portées** : la PS4 exécute une passe dédiée de **36 drawcalls** (`0xaab8a9a6` / `0x6ea82d46` + `0xcf5e2718` / `0x274ab3cd` alpha-test) puis produit `fs_img7` (`960×540`, `data 10 num 0`), alors que le natif utilise une unique shadow map orthographique `2048×2048` (`R = scene_radius * 1.25 ≈ 25.98 m`, biais fixe `0.0025`, PCF `3×3`).

---

## 2. Tableau comparatif PS4 vs Natif

| Composant | PS4 (`bb-probe`, frame menu titre) | Natif (`src/u2_standalone/`) | Écart identifié |
| :--- | :--- | :--- | :--- |
| **Passe Z-prepass / Opaque** | 13 draws Z-prepass (`depth_write=1`) + 13 draws couleur (`depth_write=0` : `0x55af766b` ×7, `0x56f7ad4c` ×2, `0xc215c20d`, `0x6d84e189`, `0x8bfd9667`, `0xf1ef5c58`) | 1 passe forward `hdr_target` (`R16G16B16A16_SFLOAT`) sur 33 sous-meshes | Pas de SSAO/ombre écran séparé côté natif |
| **Passe Shadow Map** | 36 draws (`0x6ea82d46` ×34 + `0x274ab3cd` alpha-test ×2) + tampon écran `fs_img7` (`960×540`) | 1 shadow map orthographique `2048×2048` (`D32_SFLOAT`), biais `0.0025`, PCF `3×3` | Pas de SSAO ni d'adoucissement écran `960×540` ; biais fixe |
| **Soleil / Direction** | `LIGHT_TABLE_1` (`sun_dir=(0.0629,-0.9827,0.1739)`) + lumière zénith `fd[108..110]=(0,-1,0)` de couleur `fd[104..106]=(1,1,1)` | `sunTint=(1.0, 0.7837, 0.5185)` × `0.48 * ndotl * mix(0.08, 1.0, shadow)` + `0.08 * fillDot` | Gain diffus `0.48` et fill `0.08` trop faibles sous `E = 1.0369` + `c36Tonemap` |
| **Irradiance SH** | `fs_img9` (`1920×1080 RGBA16F`) modulée par `fs_img7.w` et `fd[126..127]=(-0.2, 8.0)` | `evalShIrradiance(n)` (`LIGHT_TABLE_1`, `K=4` inverse-distance par sommet) × `mix(1.0, ao, 0.5)` | Pas de facteur de distance ni de modulation d'ombre/AO écran |
| **Spéculaire / Env** | `fs_img8` (`1920×1080 RGBA16F`) × `fd[125] = 0.5`, énergie globale `(0.5 + smoothness)` en sortie (`55af766b.glsl:489-501`) | `0.35 * envIrr * specTint * ao * (0.5 + smoothness)` + `0.08 * sunSpec * shadow` | `0.35` sous-évalué vs `0.5` ; `0.08` sur `sunSpec` trop faible ; `ao` appliqué en double sur le spéculaire |
| **Caméra capturée** | `fd[133..135] = (-78.3848, 26.8986, -29.629)` | Caméra `|_cam_start_1` de `menu.pak` | Cohérent avec la scène du temple |

---

## 3. Preuves recueillies (C40 étape 1)

- Décompilation SPIR-V (`scratch/c40_shaders/`) : `55af766b.glsl` (514 lignes), `6ea82d46.glsl` (50 lignes), `274ab3cd.glsl` (72 lignes), `5e0b720c.glsl` (87 lignes).
- Capture `BB_TRACE_SHADER=55af766b` (`scratch/c40_trace_55af766b.log`) sur `bb-probe` (50 s, `SelfTest 886`, `EngineTest 834/834`) :
  - Images liées à `0x55af766b` : `fs_img0/6/8/9` (`1920×1080 RGBA16F`), `fs_img1..5` (textures matériaux BC1/BC7), `fs_img7` (`960×540` `data=10 num=0`).
  - `FlatUserData` (`145` dwords) : `fd[104..107]=(1,1,1,1)`, `fd[108..111]=(0,-1,0,1)`, `fd[112..127]=(1,0,1,0,1,0,0,0.23,1,1,1e-45,1e-45,1,0.5,-0.2,8)`, `fd[133..135]=(-78.3848,26.8986,-29.629)`.
- Intégrité dépôt : `gpu/` restauré à l'identique après capture (`git status --short gpu/` ne montre que le sous-module préexistant `gpu/third_party/fsr-vulkan`).

---

## 4. Plan d'action priorisé pour la suite

1. **C40 étape 2 — Recalibrage de l'éclairage direct, zénith et spéculaire dans `temple.frag`** *(impact visuel immédiat, faible risque)* :
   - Remplacer `0.35` par `0.5` (`fd[125]`) sur le spéculaire d'environnement et séparer `ao` de `(0.5 + smoothness)` comme dans `55af766b.glsl`.
   - Ajouter la composante zénith/rebond `(1, 1, 1) * clamp(n.y, 0.0, 1.0)` (`fd[104..110]`) modulée par `shadow` et recalibrer le ratio soleil diffus / spéculaire pour `E = 1.03694546f` + `c36Tonemap` (en préservant le mode C4 `sun_scale <= 0.f`).
2. **C41 — Ombres portées & SSAO léger (`fs_img7` `960×540`)** :
   - Ajuster le frustum/biais de la shadow map (inclinaison normale `max(0.0025 * (1.0 - ndotl), 0.0005)` pour supprimer le shadow acne sans détacher les ombres) et évaluer une passe SSAO demi-résolution (`960×540`) pour retrouver le relief de contact de la statue et des lianes.
