# C120a — Audit HDR 3 étapes (`prefog` / `postfog` / `postgodrays`) du sur-éclat `Ceiling_Godrays` et du déficit `Behind_Dagger_Mid`

## Hypothèse
Décomposer l'écart résiduel de `menu-temple` (`C118c/e`, MAE 3×3 normalisée `19,18` vs `bb-probe`) en mesurant en **HDR linéaire** aux 10 coordonnées de référence de `scratch/c115j_gpu_readback.log` trois étapes isolées :
1. **`prefog`** (après passe opaque `#21`, avant brouillard et godrays),
2. **`postfog`** (après `#24 → #29` brouillard PS4),
3. **`postgodrays`** (après `#27 → #28` godrays),
afin d'attribuer chaque écart à sa passe exacte sans hypothèse non prouvée.

## Preuves mesurées

### 1. Écarts sRGB par zone (`c118c-banners-willow.png` vs `scratch/c38-step2-reference-inspection.png`)
| Zone | `bb-probe` | Natif `C118c` | Delta `(R, G, B)` | MAE |
|---|---|---|---|---|
| `Ceiling_Left_Cornice` (`0.08..0.28, 0.00..0.22`) | `(52,2 ; 55,7 ; 50,3)` | `(79,4 ; 70,7 ; 59,9)` | `(+27,2 ; +14,9 ; +9,5)` | `22,12` |
| `Ceiling_Center_Stone` (`0.30..0.44, 0.00..0.16`) | `(72,6 ; 72,9 ; 60,0)` | `(114,1 ; 103,2 ; 83,7)` | **`(+41,5 ; +30,3 ; +23,8)`** | `31,88` |
| `Godray_MainBeam_Top` (`0.44..0.56, 0.00..0.18`) | `(88,1 ; 87,1 ; 73,8)` | `(113,9 ; 103,3 ; 84,6)` | `(+25,8 ; +16,2 ; +10,8)` | `26,03` |
| `Behind_Dagger_Mid` (`0.45..0.58, 0.42..0.62`) | `(119,0 ; 112,6 ; 76,9)` | `(78,6 ; 74,1 ; 50,3)` | **`(-40,4 ; -38,5 ; -26,6)`** | **`38,75`** |

### 2. Audit HDR linéaire 3 étapes (`out/test-runs/native-ldzvtyfa/runtime.log` vs `scratch/c115j_gpu_readback.log`)
*(Instrumentation temporaire `BB_NATIVE_AUDIT_HDR=1` retirée après capture.)*

| Point | PS4 `prefog` | Natif `prefog` | Natif `postfog` | Natif `postgodrays` | PS4 `postgodrays` | Diagnostic |
|---|---|---|---|---|---|---|
| `turquoise` `(0.08, 0.90)` | `(0.134, 0.334, 0.166)` | `(0.140, 0.359, 0.176)` | `(0.140, 0.359, 0.176)` | `(0.184, 0.400, 0.208)` | `(0.170, 0.366, 0.192)` | **Aligné (4 %)** sur `Submesh14` (`fd[50] = 6.99962`) |
| `flags` `(0.54, 0.50)` | `(0.020, 0.009, 0.001)` | `(0.020, 0.009, 0.001)` | `(0.326, 0.333, 0.178)` | `(0.539, 0.524, 0.333)` | `(0.871, 0.888, 0.511)` | `prefog` **identique à 3 décimales** ; brouillard `#24→#29` **2,1× trop faible** (`+0.305` vs `~+0.638`) |
| `godray_ceiling` `(0.41, 0.07)` | `(0.063, 0.053, 0.024)` | **`(0.123, 0.108, 0.062)`** | `(0.155, 0.143, 0.081)` | **`(1.490, 1.343, 1.044)`** | `(1.023, 0.926, 0.704)` | `prefog` **2,0× trop fort** + godrays **`+44 %` trop forts** (`+1.335` vs `~+0.927`) |
| `ceiling_rosette` `(0.42, 0.08)` | `(0.033, 0.041, 0.019)` | `(0.051, 0.062, 0.028)` | `(0.081, 0.094, 0.045)` | `(0.709, 0.654, 0.498)` | `(0.599, 0.552, 0.417)` | `prefog` **1,5×** (dont SSAO `0.88/0.65 = 1.36×`) + godrays `+17 %` |
| `wall_upper_left` `(0.03, 0.12)` | `(0.062, 0.055, 0.035)` | **`(0.446, 0.373, 0.312)`** | `(0.446, 0.373, 0.312)` | `(0.464, 0.389, 0.325)` | `(0.152, 0.135, 0.099)` | **`prefog` 7,2× trop fort** (`0` brouillard, `0` godrays significatifs) |

### 3. Ablation historique et vérification des assets
1. **Sur-éclat opaque `wall_upper_left` (`7,2×`) et `Ceiling_Center_Stone` (`2,0×`)** :
   - Entre `C115j` (`VK_CULL_MODE_NONE`), `C113b` (`VK_CULL_MODE_BACK_BIT`) et `C113c` (`+blend`), `wall_ul` reste fixe à `(45, 42, 37)` et `ceil_c` à `(86, 79, 63)`.
   - Le saut se produit exactement à **`C117a` (`+baked id=8` avec `fd[50] = 6.99962` uniforme)** : `wall_ul` passe de `(45, 42, 37)` → **`(76, 67, 59)`** (`+31`) et `ceil_c` de `(86, 79, 63)` → **`(124, 111, 82)`** (`+38`).
   - Dans `menu-temple.pak`, les sommets proches de `wall_upper_left` (`Submesh10 v=388`, `id=8 = (0.496, 0.492, 0.484, w=0)`) et `godray_ceiling` (`Submesh36 v=227`, `id=8 = (0.272, 0.295, 0.315, w=0)`) donnent `6.99962 * 0.496 * albedo(~0.13) ≈ 0.45`, alors que `fd[50] = 6.99962` n'a été capturé que sur **`Submesh14` (`draw=31`, statue)** dans `out/test-runs/hybrid-m8qqs3al/runtime.log:3209`.
   - De plus, `55af766b.glsl:139-149` multiplie `attr4.rgb` (`fd[50] * buf[3]`) par `attr3.rgb` (`0.1 * buf[4]`, `10.0 * attr3 * attr4`), qui valait `1.0` sur `Submesh14` mais n'a pas encore été capturé sur `Submesh10` / `Submesh36`.
2. **Sur-éclat godrays plafond (`+44 %` à `godray_ceiling`)** :
   - `scratch/c115d_audit_result.md` et `src/u2_standalone/godrays_data.h` prouvent que `Barndoor 1` draw 14 (quad frontal de `8,5 m` au plafond) a `attr1.a = 0,134` sur PS4 contre `0,600` dans `u2_native_BuildGodrayQuads` (**4,5× trop élevé**), et `Barndoor 2` draw 3 a `0,055` contre `0,100`.
3. **Déficit brouillard `Behind_Dagger_Mid` / `flags` (`2,1×` trop faible)** :
   - `prefog` à `flags` est exact (`0.0204` vs `0.0201`).
   - L'inventaire complet des dictionnaires `texturedict1/ps4/*.pak` confirme qu'aucune texture `512×512 R8G8B8A8Unorm` de bruit de brouillard n'existe sur disque (seul `sunflare-512-color.tga` est `512×512` fmt `91`) : la texture `0x1150fa4000` lue par `#24` (`0xe743d3d2`) est **générée au runtime** par le moteur PS4 (moyenne cubique requise `~0,41`, soit `tex.x ≈ 0,74` → `fogMod ≈ 3,46`, contre `0,489^3 = 0,117` → `fogMod = 1,70` avec `fog-trans.tga` BC4).

## Prochaines expériences ciblées (sans constante devinée)
1. **`C120b` (prioritaire — `wall_upper_left` 7,2× et `Ceiling_Center_Stone` 2,0×)** : sonde bornée dans `bb-probe` sur la passe `#21` (`menu-temple`, frame `888`) relevant `vs/ps`, `fd[50]` et `buf[4]` (`attr3`) pour les 13 sous-meshes de `menu-temple.pak` (en particulier `Submesh10`, `Submesh27`, `Submesh36` vs `Submesh14`).
2. **`C120c` (`Behind_Dagger_Mid` MAE `38,75`)** : identifier dans `eboot.elf` / `bb-probe` le générateur de la texture procédurale `512×512 R8G8B8A8Unorm` (`0x1150fa4000`) consommée par `#24` (`0xe743d3d2`) et la reproduire nativement.
3. **`C120d` (Godrays `+44 %`)** : suivre dans `eboot.elf` la loi d'atténuation d'alpha des 4 plans `barndoor` (`0,134 / 0,600` et `0,055 / 0,100`) dans `part-menu.bin`.
