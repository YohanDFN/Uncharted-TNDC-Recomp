# Plan de Restauration Globale des Assets & Compatibilité Modding

Ce document formalise le plan en 5 phases pour lire, extraire et restaurer l’ensemble des assets originaux d’*Uncharted 2* (`CUSA02343/u2data/`) dans des formats standards lisibles sous Windows et exploitables pour le modding.

---

## Formats cibles (Windows & Modding)

| Type d’asset | Format cible | Usage |
|---|---|---|
| **Modèles 3D, squelettes, animations & niveaux** | **glTF 2.0 (`.glb` / `.gltf`)** | Ouverture native dans Blender, Visionneuse 3D Windows, moteurs modernes ; préserve maillages, UV, matériaux, `JOINT_HIERARCHY`, poids LBS et pistes `ANIM`. |
| **Textures** | **PNG** + **DDS** | **PNG** pour aperçu/édition directe Windows/GIMP/Photoshop ; **DDS** pour conservation sans perte des blocs compressés (BC1/BC3/BC4/BC5/BC7). |
| **Scènes, manifest, caméras, lumières, spawners** | **JSON** | Représentation structurée éditable de `pak22_ps4.txt`, `CAMERA_TABLE_1`, `LIGHT_TABLE_1`, `SPAWNER_GROUP`, `EFFECT_TABLE`, `LEVEL_OFFSET_1`. |
| **Menus, textes & polices** | **JSON / CSV** + **PNG / `.fnt`** | Édition UTF-8 de `menu.bin`, `*.common`, `text1/` et des atlas de polices (`main_00.tga`, `symbol3_00.tga`). |
| **Audio & Vidéo** | **WAV** · **MP4** | Décodage de `sound1/` (`.xvag`/`.vag`/`.bnk`/`.sbf`) et `movie1/` (`.bsf`). |

---

## Phase 1 — Lecture globale des `.pak` et du manifest (`pak22_ps4.txt`)
1. **Parseur de manifest (`pak22_ps4.txt`)** :
   - Extraire `level-name`, `level-id`, `package` (avec résolution `-ingame` → `-ingame10.pak`), `cache`, `actor`, `package-ts` et `sound-bank`.
2. **Support des `.pak` à 1 page (`page_count >= 1`)** dans `package_manager.cpp` :
   - Lever la restriction `page_count >= 2` qui ignorait **66 %** des `pak22/ps4` (515/780) et **92,4 %** des `actor27/ps4` (1 187/1 285).
   - Ajuster les limites de pages/taille selon l’audit réel de tous les `.pak`.
3. **Audit global automatisé** :
   - Inventorier les types de ressources (`GEOMETRY_1`, `TEXTURE_TABLE`, `ANIM`, etc.) et tous les formats de textures présents dans les 2 073 `.pak`.

## Phase 2 — Extracteur de Textures complet (PNG + DDS)
1. Ajouter dans `texture_preview.cpp` le dé-swizzle GCN et le décodage des formats manquants révélés par l’audit de Phase 1 (ex. BC7, BC3, BC6H).
2. Exporter chaque image avec son chemin d’origine (`source_path`) en **PNG** et **DDS**, avec upgrade automatique haute résolution via `texturedict1/ps4/*.pak`.

## Phase 3 — Extracteur 3D & Animations (glTF 2.0 `.glb`)
1. **Acteurs (`actor27/ps4/*.pak`)** : export `.glb` complet (`GEOMETRY_1` + `JOINT_HIERARCHY` + poids LBS + textures liées), support `ANIM` multi-frames (`frame_count > 1`), et assemblage corps + tête (`head-*`).
2. **Niveaux (`pak22/ps4/*.pak`)** : export `.glb` du décor + `SimpleActor` + `start_chars` aux positions `LEVEL_OFFSET_1`, accompagné d’un `.json` (`CAMERA_TABLE_1`, `LIGHT_TABLE_1`, `COLLISION_DATA_HAVOK_BG`).

## Phase 4 — Audio, Vidéo, Textes & Données DC
1. Export JSON UTF-8 des textes/menus (`menu.bin`, `*.common`, `text1/`) et PNG des polices/LUTs (`lut0/`, `bpdata1` cubemaps).
2. Décodage/extraction audio (`sound1/` → WAV) et vidéo (`movie1/` → MP4).
3. Export JSON des tables DC (`dc1/`, `dc2/`).

## Phase 5 — Boucle Modding (Override dans le port PC)
1. Ajouter un dossier `mods/` prioritaire dans `runtime_file.c` / `package_manager.cpp`.
2. Permettre le chargement direct d’assets moddés (**PNG/DDS**, **JSON**, puis **`.glb`**) sans reconstruction des archives `.psarc`.
