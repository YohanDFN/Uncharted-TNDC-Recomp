# C36 étape 1 — Constantes brouillard et tone-mapping, Flip 828 → 829

Capture diagnostique achevée, sans commit ni modification finale du code. Branche `dev-native`, HEAD `9b47ed928cf97ab70e88d1bd6db4bdac9bf3ea97`. Date UTC : 2026-11-15T10:44:34.734460+00:00.

## Hypothèse, scénario et résultat

Hypothèse falsifiable : la frame menu-temple de référence C31 permet de lire les V# PS non spéciaux et les T# des trois passes sans écriture guest. Critère : hashes attendus, ordres **82 / 131 / 132**, intervalle guest **828 → 829**, **142 draws**, une capture au plus par hash, lectures constantes `readable=1`.

Confirmé dans [la trace brute](../scratch/c36_fog_tonemap.log) : VS `f585649d` pour les trois draws, quatre indices par draw, masque final `7`, arrêt `guest_flip`. Buffer principal brouillard : **288 octets / 72 dwords** ; buffer principal tone-mapping, identique aux draws 131/132 : **448 octets / 112 dwords** ; buffer secondaire draw 131 : **16 octets**. Aucun dépassement du plafond de 1024 octets.

La frame 828 n'est pas à elle seule un identifiant de contenu reproductible : les premières tentatives s'arrêtent pendant l'initialisation ou rencontrent 39 puis 106 draws, sans brouillard. Elles restent conservées dans [tentative 4](../scratch/c36-attempt4-frame828-loading.log) et [tentative 5](../scratch/c36-attempt5-frame828-loading.log), et ne servent pas de constantes menu-temple. La dernière tentative retrouve exactement les ordres C31 ; aucun compteur, état guest ou chargement n'a été forcé.

Commande de capture : `powershell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18`. Comme C31/C34, `bb-probe` a survécu au timeout du runner ; il a été laissé fonctionner jusqu'au marqueur de fin complet, puis arrêté explicitement. [Runner final](../scratch/c36-final-capture-test-18.log), [runtime au timeout](../scratch/c36-final-capture-runtime-timeout.log), [runtime sauvegardé après capture](../scratch/c36-final-capture-runtime.log). Une tentative intermédiaire de 60 s est documentée séparément ; ce n'est pas la capture finale.

## Méthode et association des bindings

[Générateur temporaire](../scratch/c36_instrument.py), [patch conservé](../scratch/c36-diagnostic.patch). Hook `DrawRecord`, mutex partagé avec `OnGuestFlip`, sélection `g_guest_frames == 828` et masque one-shot des trois hashes ; compteur d'ordre remis à zéro au Flip, clôture avant l'incrément 828 → 829. Aucun détour, aucune exécution PS4 ajoutée.

Le GLSL expose `ssbo_1` au binding Vulkan 0 pour les trois PS. Il s'agit du **buffer PS index 0**, `special=0` ; `ssbo_2` au binding 1 est le buffer index 1 du PS `3371ae8d`. Le nom `ssbo_1` ne désigne pas l'index 1 du tableau runtime : `DefineBuffers` incrémente `binding.buffer` avant `DefineBuffer`, qui nomme l'objet avec ce compteur incrémenté. Les offsets `buf*_dword_off` du GLSL compensent l'alignement du binding Vulkan (`adjust` dans `BindStageResources`) : les indices ci-dessous partent directement du début guest du V#, sans rajouter cet offset une seconde fois.

Les sharp fetches sont vérifiés (localisation connue, indices dans `FlatUserData` quand le masque impose un chargement). Les draws 131/132 utilisent les buffer sharps de `PreparedStage`, comme le binding réel ; draw 82 utilise le `GetSharp` non préparé. V# : taille calculée en 64 bits, type valide, swizzle refusé, lecture dwords alignée sur 4. Lecture mémoire : adresse non nulle, plage 40 bits sans débordement, `IsValidGpuMapping`, `ClampRangeSize == taille` (VMAs non réservées, `runtime_memory_clamp`), puis `ReadProcessMemory` avec compte exact. Images conditionnelles : alignement 256, plafond 256 Kio, une couche et base mip 0. La lecture copie immédiatement dans un buffer local ; aucun pointeur guest n'est conservé après le hook.

**Nature de la preuve** : octets de mémoire guest accessibles au CPU lors du draw, descripteurs et équations du SPIR-V décompilé. Aucune lecture GPU synchronisée des buffers/images Vulkan n'a été ajoutée. `readable=1` prouve la lecture guest, pas l'identité du contenu CPU avec un buffer ayant été écrit par le GPU, ni un résultat pixel final. Aucune convention du viewer n'est introduite.

## Brouillard — PS 0x84adaaea, draw 82

[GLSL de référence](../scratch/c32_ps/84adaaea.glsl). Posons `F[i] = uintBitsToFloat(V0[i])`, `uv=(u,v)` interpolé par les mêmes `fma` barycentriques que le GLSL, `d=texture(fs_img0,fs_samp0,uv).x`, `m=texture(fs_img1,fs_samp1,uv).x`. Les décimales suivantes désignent les float32 dont les bits exacts sont tabulés plus bas. Les équations compactes décrivent l'algèbre ; conserver l'ordre des opérations `precise` du GLSL pour une reproduction bit à bit.

Reconstruction distance et hauteur :

```text
x = F[0]*(2*u-1) - F[0]*F[70]        F[0]=-0.767326951 ; F[70]=0
y = F[1]*(1-2*v) - F[1]*F[71]        F[1]= 0.431621432 ; F[71]=0
a = F[8]*x                           F[8]=1.49011612e-08
b = F[9]*y                           F[9]=0.903568566

si d < 1 :
  z = F[3] / (d-F[2])                = -0.240011528 / (d-1.00004804)
  h = z*((F[10]+a)+b)+F[11]          F[10]=0.428443521 ; F[11]=26.8985996
  D = max(0,0.0467682704*z-0.467682242)
      * max(0,0.0829342827*h-0.661322117)
  H = max(0,-0.772576571*h-83.5462952)
  E_distance = 1-(0.200000003*exp2(-D*D)+0.800000012)
  E_hauteur  = 1-(0.200000003*exp2(-1.44269502162933349609375*H*H)+0.800000012)
  q = max(E_hauteur,max(0,E_distance))
  rgb = max(0, ((2.5999999,2.75,1.5)*m)*q)     composante par composante
  alpha = clamp(max(0,q),0,1)
```

Les paramètres de « densité » sont ici des pentes/compositions distinctes : `F20=0.0467682704`, `F22=0.0829342827`, `F26=-0.772576571`, biais `F21=-0.467682242`, `F23=-0.661322117`, `F27=-83.5462952`, poids exponentiels `F40=F42=0.200000003`, biais `F41=F43=0.800000012`. Ce shader n'est pas une simple loi `exp(-densité*distance)`. La couleur HDR est `(2.5999999,2.75,1.5)`, modulée par le canal rouge de fs_img1 puis prémultipliée par q. Aucun seuil ou offset monde supplémentaire n'est deviné.

Branche fond/ciel `d >= 1` (et branche `!(d<1)` selon les règles de comparaison du GLSL) :

```text
h1000 = F[11] + (F[10]*1000 + (b*1000+a*1000))
R = max(0,F[48]*1000+F[49])           = max(0,0.00800748263*1000 + (-0))
S = clamp(F[50]*h1000+F[51],0,1)      = clamp(-0.000546448107*h1000+1,0,1)
P = 1.618000030517578125 - 1/(0.617999970912933349609375+S)
T = 1-(0.899999976*exp2(-R*R)+0.100000024)
Q = F[44]+P*T                        F[44]=0
rgb = max(0, (F[28:31]*F[44])*m + F[56:59]*P*T)
    = max(0, (0.329409987,0.309799999,0.247060001)*P*T)
alpha = clamp(max(0,Q),0,1)
```

L'expression compacte `F44+P*T` provient de `1 + (F44 - (1 + (P*(1-T) - P)))` ; le GLSL conserve cet ordre, avec arrondis intermédiaires. Idem pour les regroupements des multiplications RGB.

Blend capturé : activé, source **One=1**, destination **OneMinusSrcAlpha=5**, Add=0 ; alpha mêmes facteurs, écriture profondeur désactivée. La composition attendue du framebuffer cible est donc `Csrc + Cdst*(1-alpha_src)` ; c'est distinct de la seule sortie du PS.

| Dwords | Valeurs float32 (9 chiffres significatifs) | Bits hexadécimaux exacts |
|---|---|---|
| 0–3 | -0.767326951, 0.431621432, 1.00004804, -0.240011528 | `bf446f8a, 3edcfd7c, 3f800193, be75c595` |
| 4–7 | 0.889488041, -0.195780888, 0.412893295, -78.3848038 | `3f63b57d, be487ac9, 3ed366c0, c29cc505` |
| 8–11 | 1.49011612e-08, 0.903568566, 0.428443521, 26.8985996 | `32800000, 3f675045, 3edb5cf3, 41d73055` |
| 12–15 | -0.456958473, -0.38109538, 0.803713441, -29.6289997 | `bee9f676, bec31eef, 3f4dc02a, c1ed0831` |
| 16–19 | -78.3848038, 26.8985996, -29.6289997, 1 | `c29cc505, 41d73055, c1ed0831, 3f800000` |
| 20–23 | 0.0467682704, -0.467682242, 0.0829342827, -0.661322117 | `3d3f9016, beef740c, 3da9d973, bf294c68` |
| 24–27 | 40, 0, -0.772576571, -83.5462952 | `42200000, 00000000, bf45c794, c2a717b4` |
| 28–31 | 2.5999999, 2.75, 1.5, 6 | `40266666, 40300000, 3fc00000, 40c00000` |
| 32–35 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |
| 36–39 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |
| 40–43 | 0.200000003, 0.800000012, 0.200000003, 0.800000012 | `3e4ccccd, 3f4ccccd, 3e4ccccd, 3f4ccccd` |
| 44–47 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |
| 48–51 | 0.00800748263, -0, -0.000546448107, 1 | `3c0331d1, 80000000, ba0f3f83, 3f800000` |
| 52–55 | 0.899999976, 0.100000024, 0, 0 | `3f666666, 3dccccd0, 00000000, 00000000` |
| 56–59 | 0.329409987, 0.309799999, 0.247060001, 1 | `3ea8a86d, 3e9e9e1b, 3e7cfd4c, 3f800000` |
| 60–63 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |
| 64–67 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |
| 68–71 | 1, 1, 0, 0 | `3f800000, 3f800000, 00000000, 00000000` |

## Tone-mapping / grading — PS 0x3371ae8d, draw 131

[GLSL décompilé pour C36](../scratch/c30_ps/3371ae8d.glsl), obtenu du SPIR-V `_0.spv` existant par `spirv-cross --vulkan-semantics`. Ce GLSL manquait avant cette étape. `C[i]` désigne le float32 du buffer index 0, `flags` le **dword entier** `V0[88]=0x0000000f`. Ne pas interpréter ses bits comme la valeur float `2.1019477e-44` pour les tests de drapeaux.

Séquence exacte des opérations algébriques, avec valeurs capturées :

1. `A=texture(fs_img0,fs_samp0,uv).rgb`. Bit 2 (`flags & 2`) actif : `B=texture(fs_img1,fs_samp1,uv)` ; `t=texture(fs_img2,fs_samp0,uv).r`. Bit 128 inactif : `r=1/max(0.00999999977648258209228515625,B.a)` puis `A=A*(1-t*B.a*r)+B.rgb*t*r`. La branche bit 128, non prise, utilise `A + min(1,10*t)*(B.rgb-A)`.
2. Bit 1 actif : ajout bloom filtré cubique, explicité ci-dessous : `A += C23*exp2(C27*log2(abs(C25*bloom+C26)))`, avec **C23=2.5, C25=1, C26=0, C27=1.20000005**. Aucune substitution par un bloom du viewer.
3. Bit 4 actif : `A=max(0,E*A)`, où `E=uintBitsToFloat(ssbo_2[0])`. **Backing guest capturé E=0, bits 0x00000000**, les quatre dwords du buffer secondaire étant nuls. Ce buffer n'est pas remplacé par une exposition supposée égale à 1 ; son éventuelle version GPU doit être lue séparément avant d'affirmer une exposition effective à l'écran.
4. Luminance `L=(0.2125000059604644775390625*A.r + 0.7153999805450439453125*A.g) + 0.07209999859333038330078125*A.b`. Désaturation `A=A+C35*(L-A)` ; **C35=0**, donc identité algébrique pour valeurs finies.
5. Bit 4 actif : pour chaque canal `x=C[36+k]*A[k]+C[40+k]` ; `O[k]=clamp((C5*x+C6)/(x*(x+C0)+C1)+C4,0,1)`. Paramètres : **C0=0.909429967, C1=4.13531399, C4=1.01335371, C5=-0.858017385, C6=-4.19053602** ; **C36..38=(0,0,0), C40..42=(0,0,0)** dans la copie guest. Les parenthèses exactes et les réciproques plutôt que divisions figurent dans le GLSL.
6. Gamma : `G=exp2(0.454545438289642333984375*log2(abs(clamp(max(0,O),0,1))))` par canal.
7. Grading LUT uniquement si **C76 > 0.5**. Valeur capturée **C76=0**, branche non prise. Formule conditionnelle exacte : `G=texture(fs_img4,fs_samp1,C77*clamp(max(0,G),0,1)+C78).rgb` ; **C77=0.96875=31/32**, **C78=0.015625=0.5/32**. Ce sont les coordonnées aux centres des texels d'une LUT 32³ ; contenu de LUT non extrait.
8. Overlay uniquement si **C108 > 0**. Valeur capturée **C108=0**, branche non prise. Sinon `G += C108*(texture(fs_img5,fs_samp0,uv).rgb-G)`.
9. Sortie `(G,0)`, blend désactivé, écriture profondeur désactivée.

Bloom cubique (forme compacte équivalente pour valeurs finies ; constantes/arrondis exacts dans le GLSL) :

```text
Pour p = u*C21-0.5 ou v*C22-0.5, f=fract(p), n=p-f :
  w0=(1-f)^3/6
  w1=(3*f^3-6*f^2+4)/6
  w2=(-3*f^3+3*f^2+3*f+1)/6
  w3=f^3/6
  g0=w0+w1 ; g1=w2+w3
  h0=(n-0.5+w1/g0)/dimension
  h1=(n+1.5+w3/g1)/dimension
  a=g0/(g0+g1)
dimensions = (C21,C22) = (120,67)
Iij = textureLod(fs_img3,fs_samp1,(hx_i,hy_j),2).rgb
bloom = mix(mix(I11,I01,ax),mix(I10,I00,ax),ay)
```

Le GLSL utilise `0.16666667163372039794921875` et `0.666666686534881591796875`, dont certains termes sont calculés par `fma`. Le tableau complet ci-dessous fixe tous les paramètres ; les formules mathématiques compactes ne promettent pas les mêmes arrondis après réassociation.

## Composition finale — PS 0x484cdbf5, draw 132

[GLSL de référence](../scratch/c30_ps/484cdbf5.glsl). Même contenu de `ssbo_1` **bit à bit** qu'au draw 131 (112 dwords comparés), même `flags=0x0f`, donc bit 8 actif :

```text
D = texture(fs_img0,fs_samp0,uv)
uv'.x = (C90*D.r)*1.5 + u          C90=0.00052083336 (float32 de 1/1920)
uv'.y = (C91*D.g)*1.5 + v          C91=0.00092592591 (float32 de 1/1080)
A = texture(fs_img1,fs_samp0,uv')
B = texture(fs_img2,fs_samp0,uv')
R = A.rgb*B.a+B.rgb
out.rgb = exp2(2.2000000476837158203125*log2(abs(R)))
out.a = 0
```

Si le bit 8 était inactif, `R=texture(fs_img1,fs_samp0,uv').rgb`. Ce shader n'applique pas lui-même une LUT 1D/2D ni une courbe rationnelle de tone-mapping : il effectue distorsion UV, composition avec alpha et puissance 2,2. Blend désactivé, écriture profondeur désactivée. La puissance 2,2 suit le gamma d'environ 1/2,2 du draw 131, mais les textures intermédiaires et la composition interdisent de supprimer ces étapes sans preuve.

### Constantes communes complètes, draws 131 et 132

| Dwords | Valeurs float32 (9 chiffres significatifs) | Bits hexadécimaux exacts |
|---|---|---|
| 0–3 | 0.909429967, 4.13531399, 0, 0 | `3f68d067, 4084547e, 00000000, 00000000` |
| 4–7 | 1.01335371, -0.858017385, -4.19053602, 0 | `3f81b593, bf5ba707, c08618df, 00000000` |
| 8–11 | 0, 1, 0, 1.04829693 | `00000000, 3f800000, 00000000, 3f862e98` |
| 12–15 | 0.150000006, 0.104829691, 0.375, 0.0104829688 | `3e19999a, 3dd6b0f3, 3ec00000, 3c2bc0c2` |
| 16–19 | 0.300000012, 0.164938495, 0, 0 | `3e99999a, 3e28e5a3, 00000000, 00000000` |
| 20–23 | 0, 120, 67, 2.5 | `00000000, 42f00000, 42860000, 40200000` |
| 24–27 | 0, 1, 0, 1.20000005 | `00000000, 3f800000, 00000000, 3f99999a` |
| 28–31 | 1, 0, 1, 0 | `3f800000, 00000000, 3f800000, 00000000` |
| 32–35 | 0, 0.5, 0, 0 | `00000000, 3f000000, 00000000, 00000000` |
| 36–39 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |
| 40–43 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |
| 44–47 | 1, 0, 1, 0 | `3f800000, 00000000, 3f800000, 00000000` |
| 48–51 | 0, 0, 0, 1 | `00000000, 00000000, 00000000, 3f800000` |
| 52–55 | 1, 0, 1, 0 | `3f800000, 00000000, 3f800000, 00000000` |
| 56–59 | -0, -0, 1, 0 | `80000000, 80000000, 3f800000, 00000000` |
| 60–63 | 0, 0, 1, 0 | `00000000, 00000000, 3f800000, 00000000` |
| 64–67 | -0.5, -0.5, 0, 0 | `bf000000, bf000000, 00000000, 00000000` |
| 68–71 | 6.21087513e-12, -0.00092592591, 0, 0 | `2cda8697, ba72b9d6, 00000000, 00000000` |
| 72–75 | 0.00499999989, 30, 0, 1 | `3ba3d70a, 41f00000, 00000000, 3f800000` |
| 76–79 | 0, 0.96875, 0.015625, 0 | `00000000, 3f780000, 3c800000, 00000000` |
| 80–83 | 9.090909, 5.11363602, 0.562383533, 0.60165 | `4111745d, 40a3a2e8, 3f0ff85e, 3f1a05bc` |
| 84–87 | 0.0700000003, 0, 0, 1 | `3d8f5c29, 00000000, 00000000, 3f800000` |
| 88–91 | 2.1019477e-44, 0, 0.00052083336, 0.00092592591 | `0000000f, 00000000, 3a088889, 3a72b9d6` |
| 92–95 | 0, 0, 1.00004804, -0.240011528 | `00000000, 00000000, 3f800193, be75c595` |
| 96–99 | -0.47668764, 0.0500000007, 0, 0 | `bef41067, 3d4ccccd, 00000000, 00000000` |
| 100–103 | 1.95337522, -0.5, 0, 0 | `3ffa0833, bf000000, 00000000, 00000000` |
| 104–107 | 1, 0.550000012, 0, 0 | `3f800000, 3f0ccccd, 00000000, 00000000` |
| 108–111 | 0, 0, 0, 0 | `00000000, 00000000, 00000000, 00000000` |

## Descripteurs T# capturés

`format/num` sont les champs numériques bruts AMD ; `vk` est le format dérivé par `ImageInfo`. Les raw T# (8 dwords), pitch, hauteur physique, mip0 offset/taille et samplers sont tous dans la trace brute. Adresses ci-dessous : adresses guest, pas des handles Vulkan. Tous base mip 0, une couche ; mip0 offset 0. Les noms de tiling sont tirés des enums du dépôt ; aucune linéarisation devinée.

| PS / draw | T# | Dimensions logiques | Adresse guest | format/num → vk | Tiling | Dernier mip | Taille guest (octets) |
|---|---|---|---|---|---|---|---:|
| 84adaaea / 82 | 0 | 1920×1080 | `0x1132438000` | 4/7 → 100 | 0 | 0 | 9437184 |
| 84adaaea / 82 | 1 | 480×270 | `0x114c910000` | 12/7 → 97 | 14 | 0 | 1310720 |
| 3371ae8d / 131 | 0 | 1920×1080 | `0x1135ab0000` | 12/7 → 97 | 14 | 0 | 16711680 |
| 3371ae8d / 131 | 1 | 480×270 | `0x114e520000` | 12/7 → 97 | 14 | 0 | 1310720 |
| 3371ae8d / 131 | 2 | 1920×1080 | `0x114e660000` | 1/0 → 9 | 14 | 0 | 2359296 |
| 3371ae8d / 131 | 3 | 480×270 | `0x114d650000` | 12/7 → 97 | 14 | 6 | 2790912 |
| 3371ae8d / 131 | 4 | 32×32×32 | `0x1150d10000` | 10/0 → 37 | 19 | 0 | 131072 |
| 3371ae8d / 131 | 5 | 1920×1080 | `0x1136ad8000` | 10/0 → 37 | 14 | 0 | 8355840 |
| 484cdbf5 / 132 | 0 | 480×270 | `0x114aed0000` | 12/7 → 97 | 14 | 0 | 1310720 |
| 484cdbf5 / 132 | 1 | 1920×1080 | `0x1136ad8000` | 10/0 → 37 | 14 | 0 | 8355840 |
| 484cdbf5 / 132 | 2 | 960×540 | `0x114d2c0000` | 10/0 → 37 | 14 | 0 | 2359296 |

La LUT est donc **fs_img4 du draw 131**, 32×32×32, RGBA8 UNORM, 131072 octets, tiling brut 19 ; ses métadonnées sont présentes même si la branche est désactivée. Les textures fs_img1/fs_img2 du draw 132 font **8355840 / 2359296 octets**, toutes deux au-delà de **262144 octets** : `bounded=0 readable=0 written=0`. Aucune lecture/dump n'a été tentée et aucun fichier `c36_484cdbf5_img1.bin` / `img2.bin` n'est créé. `readable=0` ici signifie « non testé car hors borne », pas une VMA déclarée illisible. Aucun asset extrait n'est présenté comme un framebuffer.

Samplers : les trois axes clamp `ClampLastTexel` (2), coordonnées normalisées, pas d'anisotropie. `fs_samp0` brouillard/tone : Point XY (`04000000` au dword 2) ; `fs_samp1` : Bilinear XY (`08500000`). Draw 132 `fs_samp0` est également Bilinear. Les raw complets sont conservés dans la trace ; cette étape ne capture pas les pixels réellement filtrés.

## Restauration et validation

- Fichier `vk_rasterizer.cpp` restauré **octet pour octet** depuis la sauvegarde antérieure à l'instrumentation ; SHA-256 source et sauvegarde **312f602819d1fcbacd4aac72d11cabb3966260ebbe0e3d91723be5e1e1fef8a6**.
- [Build instrumenté](../scratch/c36-diagnostic-build.log) puis [rebuild restauré](../scratch/c36-final-build.log) : compilation/link/déploiement réussis. Le script PowerShell remonte le code 1 déjà connu malgré le message de succès ; les étapes Ninja aboutissent et les binaires déployés sont comparés par SHA-256.
- Après restauration : [test 6 s](../scratch/c36-final-test-6.log), timeout pendant l'initialisation Vulkan, compteurs pas encore émis ; [complément 18 s](../scratch/c36-final-test-18.log) : **SelfTest 886**, **full-body 831**, **EngineTest 834/834**, `STOPPED_AFTER_TIMEOUT`. [Runtime 6 s](../scratch/c36-final-runtime-6.log), [runtime 18 s](../scratch/c36-final-runtime-18.log). Aucun crash, Guest fault ou nouvelle assertion observé dans ces journaux. Les warnings de formats Vulkan et les `open -> not found` restent à distinguer d'un crash.
- `git diff --check` et `git diff --ignore-submodules --exit-code -- gpu/ src/` réussis ; aucun processus `bb-probe` restant après nettoyage. Aucun code natif/viewer final modifié, donc pas de nouvelle évolution d'image ni de galerie à modifier.
- [Manifeste des SHA-256 et contrôles](../scratch/c36-validation.json) ; exécutable instrumenté `ccf0b7ae...14701ae2`, exécutable restauré `82971d79...dc2b5b0`, identique dans `out/gpu/` et `out/`.
- `.agents/`, sous-module `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt` et `scratch/build_unified_html.py` préservés. Aucun sous-audit, aucun commit.

## Limites et prochaine expérience

L'objectif de capture des constantes guest et des descripteurs des trois draws est atteint. Les équations sont celles des SPIR-V `_0` du cache, avec drapeaux et valeurs guest numériques ; cette étape ne journalise ni bytecode de la variante pipeline effectivement liée ni résultats GPU. Un écart éventuel de variante, les écritures GPU dans les ressources et la synchronisation CPU/GPU doivent être exclus avant d'affirmer une égalité pixel à pixel. En particulier, les zéros du buffer secondaire d'exposition et des gains couleur ne sont pas remplacés par des valeurs arbitraires ; ils justifient une **lecture GPU synchronisée** ciblée si l'étape suivante vise la reproduction du tone-mapping effectif.

Prochaine expérience : vérifier variante et contenu GPU effectif de `ssbo_1/ssbo_2` au draw 131, puis décider du port des équations et du brouillard capturé. La LUT 32³ est déclarée mais non active dans la copie capturée ; pas de dump requis pour les grosses textures du draw 132. Les lectures CPU ne suffisent pas pour figer une exposition GPU ou reproduire les rendus intermédiaires. Conserver la référence bb-probe/ELF et les précédentes captures C33–C35.
