# Plan des chantiers — Arrière-plan 3D `menu-temple` (`C112..C116`) & Backlog UI / Boot

Date : 2026-11-27  
Base validée : commit `9162244` sur `dev-native` (`C111` — logo, prompts, couleurs `GetTextStyleById` et ombres verticales validés ; `1157/1157` natif, `SelfTest 887` + `831` DC + `1137/1137` hybride).  
Référence comportementale visuelle : [reference-titre-hybride-2026-11-11.png](preuves_avancement/2026-11-13/reference-titre-hybride-2026-11-11.png) (`bb-probe.exe`, ELF PS4 original).

---

## 1. Série prioritaire : Arrière-plan 3D `menu-temple` (5 chantiers obligatoires avant de passer à la suite)

Chaque point fait l'objet d'un chantier dédié (protocole `iteration-codex` en 2 temps : cadrage + preuves binaires/assets en Phase 1, puis implémentation + tests + confrontation visuelle côte-à-côte `bb-probe` vs natif en Phase 2). L'ordre ci-dessous est recommandé pour stabiliser d'abord la géométrie écran, mais reste flexible.

| Chantier | Cible | État actuel constaté | Périmètre d'audit & d'implémentation prévu |
| :--- | :--- | :--- | :--- |
| **C112** *(validé)* | **Caméra `menu-temple` (position de départ exacte + mode statique)** | Validé : `temple_resolve_static_camera` = `true` par défaut (`CAMERA_TABLE_1 |_cam_start_1` identique à `bb-probe` `c27-vs-constants-table.md` à `2.7e-5 m`), cadrage statue/dague/encensoir/plafond aligné au pixel près (`docs/C112_MENU_TEMPLE_STATIC_CAMERA.md`). | Terminé (`docs/preuves_avancement/2026-11-28/c112-menu-root.png`). |
| **C113** | **Ombres statiques / éclairage directionnel (statue, dague phurba, feuilles)** | La statue et les feuilles sont trop uniformément éclairées en natif face au clair-obscur prononcé de `reference-titre-hybride-2026-11-11.png` (`temple.frag` utilise un uber-shader avec rebond/fill conventionnel). | Auditer la shadow map / lightmap / AO / paramètres `LIGHT_TABLE_1` et shaders PS4 (`0x55af766b`, `0x6d84e189`, `0xf1ef5c58`) de `menu-temple` ; corriger les ombres portées et l'auto-ombrage sur la statue, la dague et les feuillages (y compris transparence/cutout dans la passe d'ombre). |
| **C114** | **Brouillard de fond (`menu-temple`)** | L'arrière-plan du temple manque de la profondeur atmosphérique vert-doré présente sur `reference-titre-hybride-2026-11-11.png` (paramètres `C36`/`C56` encore partiels ou masqués par l'exposition/tonemap). | Extraire les paramètres réels de fog/haze (`fog` distance/hauteur/couleur/densité dans les constantes GPU `bb-probe` ou `menu-temple.pak`) et les intégrer fidèlement dans le pipeline HDR Vulkan (`temple.frag` / `post.frag`). |
| **C115** | **Godrays temps réel venant du plafond & animation** | Les 24 quads `C33`/`C34` (`VS 0x20e80630` / `PS 0x1316fb95`, `fs_img0` 512×512) sont présents mais peu visibles / sous-dosés par rapport aux faisceaux lumineux nets et animés descendant du plafond sur `bb-probe`. | Déterminer la chaîne exacte (`0xecd20bdd` / `0x1316fb95`, blend mode, intensité HDR avant bloom, profondeur douce, vitesse et défilement UV temps réel de `fs_img0`) via capture/audit `bb-probe`, puis porter le rendu et l'animation temps réel dans `vulkan_temple_renderer.cpp`. |
| **C116** | **Animations de scène : feuilles, drapeaux de prière & pigeons** | Les feuilles (`title-vine-*`) et bannières (`temple-cloth-banner-*`) sont statiques, et les pigeons (`SimpleActor` posés sur le front/diadème et la main basse de la statue sur `reference-titre-hybride-2026-11-11.png`) ne sont pas encore instanciés ni animés. | Auditer les paramètres de vent vertex (`leaf-color-bump-specular.fx` et tissu des drapeaux) dans `menu-temple.pak`/shaders PS4, puis décoder, placer et animer les acteurs `SimpleActor` (pigeons + boucles d'animation) dans `temple_preview.h` / `vulkan_temple_renderer.cpp`. |

---

## 2. Backlog UI / Menu / Boot (conservé en mémoire pour la suite)

À traiter après achèvement complet de la série `menu-temple` (`C112..C116`) :

1. **Message légal / copyright en bas de `PAGE_ROOT_MAIN`** : retour à la ligne sur **3 lignes** comme sur `reference-titre-hybride-2026-11-11.png` (`"All"` en fin de ligne 2, `"rights reserved."` centré sur la ligne 3) au lieu de 2 lignes actuellement.
2. **Respiration / pulsation de `"Appuyer sur (X) pour commencer"`** : recaler exactement la courbe, la période et l'amplitude d'alpha (`0x005BE33C` / `MenuPage::Draw` sur `PAGE_ROOT_MAIN`) sur le comportement observé dans `bb-probe`.
3. **Animations de transition sur `(X)` (entrée) et `(O)` (retour)** : porter la séquence exacte de `MenuHost::DrawTransition` (`0x005A6660`), l'ouverture/fermeture de l'enveloppe trapézoïdale `0x005B7140` (`param+0x28 = page_fade`, `shift = -1000 * (1 - a)^2`), et `anim_phase`.
4. **Agencement des menus d'options** : auditer et corriger les écarts de mise en page des sous-menus (`PAGE_INGAME_OPTIONS`, `PAGE_GAMEPLAY`, `PAGE_CONTROLS`, `PAGE_DISPLAY`, `PAGE_AUDIO` : alignements, colonnes valeur/curseur, titres et défilement).
5. **Vidéo d'intro Naughty Dog au démarrage** : enchaîner la lecture du `.bsf` d'intro (décodeur `C103 BsfVideoDecoder` + audio `XVAG` déjà portés) avant l'affichage de `PAGE_ROOT_MAIN`.
6. **Effets sonores (SFX) du menu** : décoder et déclencher les SFX de navigation, sélection et retour (`MenuHost` / banque audio du menu), plus le basculement dynamique des prompts clavier (`[SPACE]` / `[C]`) vs manette (`symbol3.fnt`).
