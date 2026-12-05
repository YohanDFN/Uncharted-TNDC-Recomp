# Journal cumulatif des suivis

Chaque remplacement de CURRENT_WORK ajoute son contenu intégral, daté en UTC
et identifié par SHA-256. Ne pas réécrire les entrées historiques.
Consulter par recherche ciblée. Le premier CURRENT_WORK est versionné ;
la première rotation en conservera automatiquement le contenu ici.


---

## 2026-11-12T21:59:40.142326+00:00

SHA-256: `5de0da14dc36f62294bc95d1d309ee3ea48b8b0c61b61b40d7a2486dadf7d040`

# Travail courant

- Cible : Uncharted 2, branche dev-native ; code validé abfe63c.
- Natif : 60 images, 44 premiers mips BC1 décodés ; 100 références de matériaux associées, dont 59 avec pixels.
- Validation du code : natif 456/456, hybride 462/462, six secondes sans crash.
- Preuves : [matériaux/images](NATIVE_MATERIAL_IMAGE_BINDINGS.md), [chargement](NATIVE_TEXTURE_TABLE_LOADING.md).
- Capture sampler : hybride 45 secondes, 462/462, STOPPED_AFTER_TIMEOUT. Deux samplers présents avec la signature des colonnes ; shader préparé f1ef5c58, 10 images, 2 samplers.
- Trace non commitée : preuves_avancement/2026-11-12/temple-samplers-capture.txt. Raw0 : 00fff00000000400 / 00fff00000000200 ; raw1 commun : 4000000008f00000.
- Champs backend : Wrap XYZ, AnisoLinear min/mag, mip Linear ; anisotropie différente. Co-présence prouvée, association à l'instruction précise encore ouverte.
- Instrumentation retirée, rebuild propre réussi ; test après retrait et rapport sampler à terminer. Logs : user/diag_temple_sampler_*.
- Prochaine expérience : identifier l'utilisation des samplers dans le shader, puis interpolation UV et échantillonnage testés avant application au viewer.
- Préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/, scratch/diag_baseline_3d5dded/.
- Travail actuel : instructions compactes et archivage du suivi ; aucun changement de comportement du jeu.

<!-- End of archived handoff -->


---

## 2026-11-12T22:21:26.765953+00:00

SHA-256: `ef9880df48be36cc7a4276baacd9a7bcf7946ca0bc531a8c99d30bcdf1bfbdbd`

# Travail courant

- Cible : Uncharted 2, branche dev-native ; code validé abfe63c.
- Natif : 60 images, 44 premiers mips BC1 décodés ; 100 références de matériaux associées, dont 59 avec pixels.
- Validation du code : natif 456/456, hybride 462/462, six secondes sans crash.
- Preuves : [matériaux/images](NATIVE_MATERIAL_IMAGE_BINDINGS.md), [chargement](NATIVE_TEXTURE_TABLE_LOADING.md).
- Capture sampler : hybride 45 secondes, 462/462, STOPPED_AFTER_TIMEOUT. Deux samplers présents avec la signature des colonnes ; shader préparé f1ef5c58, 10 images, 2 samplers.
- Trace non commitée : preuves_avancement/2026-11-12/temple-samplers-capture.txt. Raw0 : 00fff00000000400 / 00fff00000000200 ; raw1 commun : 4000000008f00000.
- Champs backend : Wrap XYZ, AnisoLinear min/mag, mip Linear ; anisotropie différente. Co-présence prouvée, association à l'instruction précise encore ouverte.
- Instrumentation retirée, rebuild propre réussi ; test après retrait et rapport sampler à terminer. Logs : user/diag_temple_sampler_*.
- Prochaine expérience : identifier l'utilisation des samplers dans le shader, puis interpolation UV et échantillonnage testés avant application au viewer.
- Préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/, scratch/diag_baseline_3d5dded/.
- Travail actuel : instructions compactes et archivage du suivi ; aucun changement de comportement du jeu.

- Suivi : archivage testé (deux rotations, conservation exacte CRLF/LF, SHA-256, échec d'archive, entrée vide et verrou concurrent). Instructions optimisées appliquées.

<!-- End of archived handoff -->


---

## 2026-11-12T22:29:35.684934+00:00

SHA-256: `cc92eb64db9284ed6f99c0fd35f12f53e34c06b87a575c913b3b70e75e3bc3a9`

# Travail courant

- Cible : Uncharted 2, branche dev-native ; première carte de couleur appliquée au viewer natif. Base 338d654, build natif SHA-256 fb162bb13dc1f7f16f4208c61b43853b860cfe0fe1b2f48d532efe5e4e0bddde.
- État validé : sous-mesh 21 (matériau colonnes), carte BC1 64×64 réelle, UV corrigés en perspective, répétition et bilinéaire ; éclairage de prévisualisation en espace linéaire. Les autres meshes gardent leurs couleurs.
- Preuves originales : image comparée sur 5120 octets, UV sur 6648 octets ; shaders actifs f1ef5c58 / 50411a0b, carte primaire image1 / sampler0. Aucun diagnostic GPU conservé dans le code.
- Tests : build et déploiement réussis, natif 469/469 et sortie 0 après 6 s ; hybride 30 s, SelfTest 886, full-body 831, moteur 475/475, STOPPED_AFTER_TIMEOUT, sans crash ni nouvelle assertion.
- Rapport : [échantillonnage et limites](NATIVE_TEMPLE_COLOR_SAMPLING.md). [Capture réelle](preuves_avancement/2026-11-12/06-temple-pierre-texturee.png), galerie autonome et provenance mises à jour. Capture inspectée ; contrôle d'affichage HTML arrêté à la demande de l'utilisateur.
- Limites : premier mip seulement ; pas de LOD, anisotropie, mélange de cartes, matériau ou éclairage original. Packages Resolved, logins encore en attente. Zéro code PS4 exécuté en natif.
- Prochaine expérience : vérifier pixels résidents et trajet UV/carte/sampler du grand visage ; appliquer sa carte primaire si décodable, sinon établir le format manquant avant de le porter.
- Préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/, scratch/diag_baseline_3d5dded/, trace antérieure temple-samplers-capture.txt non commitée.
- Journaux : user/diag_columns_final_{build,native,hybrid}.log, user/diag_columns_probe3.log ; captures brutes et cache shader conservés. Tentatives intermédiaires interrompues consignées dans le rapport.

<!-- End of archived handoff -->


---

## 2026-11-12T22:32:36.094032+00:00

SHA-256: `2104e3a36482324974c675ea73081b676f833bebc451a1f4921b0414df349bae`

# Travail courant

- Cible : Uncharted 2, branche dev-native ; première carte de couleur appliquée au viewer natif. Base 338d654, build natif SHA-256 fb162bb13dc1f7f16f4208c61b43853b860cfe0fe1b2f48d532efe5e4e0bddde.
- État validé : sous-mesh 21 (matériau colonnes), carte BC1 64×64 réelle, UV corrigés en perspective, répétition et bilinéaire ; éclairage de prévisualisation en espace linéaire. Les autres meshes gardent leurs couleurs.
- Preuves originales : image comparée sur 5120 octets, UV sur 6648 octets ; shaders actifs f1ef5c58 / 50411a0b, carte primaire image1 / sampler0. Aucun diagnostic GPU conservé dans le code.
- Tests : build et déploiement réussis, natif 469/469 et sortie 0 après 6 s ; hybride 30 s, SelfTest 886, full-body 831, moteur 475/475, STOPPED_AFTER_TIMEOUT, sans crash ni nouvelle assertion.
- Rapport : [échantillonnage et limites](NATIVE_TEMPLE_COLOR_SAMPLING.md). [Capture réelle](preuves_avancement/2026-11-12/06-temple-pierre-texturee.png), galerie autonome et provenance mises à jour. Capture inspectée ; contrôle d'affichage HTML arrêté à la demande de l'utilisateur.
- Limites : premier mip seulement ; pas de LOD, anisotropie, mélange de cartes, matériau ou éclairage original. Packages Resolved, logins encore en attente. Zéro code PS4 exécuté en natif.
- Direction planifiée : [attribution automatique par famille de matériaux](UNCHARTED_NATIVE_PLAN.md#attribution-automatique-materiaux), sans sélection manuelle des meshes ; jalon documentaire, pas encore implémenté.
- Prochaine expérience : inventorier les variantes du temple et les pixels disponibles, puis vérifier le trajet UV/carte/sampler du grand visage pour établir une famille réutilisable. Traiter les mips détaillés séparément de l'attribution.
- Préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/, scratch/diag_baseline_3d5dded/, trace antérieure temple-samplers-capture.txt non commitée.
- Journaux : user/diag_columns_final_{build,native,hybrid}.log, user/diag_columns_probe3.log ; captures brutes et cache shader conservés. Tentatives intermédiaires interrompues consignées dans le rapport.

<!-- End of archived handoff -->


---

## 2026-11-12T22:49:09.943451+00:00

SHA-256: `f3fdf52e58bc43dfec424f91d62fadeac379fafb568ab181d1abb3b85b15c225`

# Travail courant

- Cible : Uncharted 2, branche dev-native ; première carte de couleur appliquée au viewer natif. Base 338d654, build natif SHA-256 fb162bb13dc1f7f16f4208c61b43853b860cfe0fe1b2f48d532efe5e4e0bddde.
- État validé : sous-mesh 21 (matériau colonnes), carte BC1 64×64 réelle, UV corrigés en perspective, répétition et bilinéaire ; éclairage de prévisualisation en espace linéaire. Les autres meshes gardent leurs couleurs.
- Preuves originales : image comparée sur 5120 octets, UV sur 6648 octets ; shaders actifs f1ef5c58 / 50411a0b, carte primaire image1 / sampler0. Aucun diagnostic GPU conservé dans le code.
- Tests : build et déploiement réussis, natif 469/469 et sortie 0 après 6 s ; hybride 30 s, SelfTest 886, full-body 831, moteur 475/475, STOPPED_AFTER_TIMEOUT, sans crash ni nouvelle assertion.
- Rapport : [échantillonnage et limites](NATIVE_TEMPLE_COLOR_SAMPLING.md). [Capture réelle](preuves_avancement/2026-11-12/06-temple-pierre-texturee.png), galerie autonome et provenance mises à jour. Capture inspectée ; contrôle d'affichage HTML arrêté à la demande de l'utilisateur.
- Limites : premier mip seulement ; pas de LOD, anisotropie, mélange de cartes, matériau ou éclairage original. Packages Resolved, logins encore en attente. Zéro code PS4 exécuté en natif.
- Direction planifiée : [stratégie globale par chaînes fonctionnelles réutilisables](UNCHARTED_NATIVE_PLAN.md#strategie-globale-port-natif), contrats vérifiés, familles et bilan de couverture. Première chaîne : package → ressources → scène statique → matériaux → rendu ; attribution automatique des matériaux incluse. Stratégie documentaire, pas encore implémentée.
- Prochaine expérience : inventorier les dépendances et contrats manquants de cette chaîne sur menu-temple, puis identifier un second décor disponible et son scénario original. Les variantes du temple et le trajet UV/carte/sampler du grand visage alimentent la généralisation des matériaux ; les mips détaillés restent un axe distinct.
- Préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/, scratch/diag_baseline_3d5dded/, trace antérieure temple-samplers-capture.txt non commitée.
- Journaux : user/diag_columns_final_{build,native,hybrid}.log, user/diag_columns_probe3.log ; captures brutes et cache shader conservés. Tentatives intermédiaires interrompues consignées dans le rapport.

<!-- End of archived handoff -->


---

## 2026-11-12T23:11:07.214099+00:00

SHA-256: `48c2d265e18e20d1c99878a32d74e6c3dd1b6d4c2137ce9e1ba0f3d515fe6762`

# Travail courant

- Cible : Uncharted 2, branche dev-native ; itérations unitaires demandées, généralisation reportée. Carte de pierre 1024×1024 appliquée au sous-mesh 21. Base 30aff7a, SHA-256 natif 0ab848d5656ffb75a9c51de0e517d5448ccbeebafa8e7ac08f25b5ad67d00a50.
- État validé : ressource cooked exacte du matériau colonnes retrouvée dans chunk-21-tstrm, lecture d'une page et de sa seule chaîne BC1 ; UV et éclairage du viewer conservés. Le snapshot résident reste en 64×64 et les autres meshes gardent leurs couleurs.
- Preuves : chaîne 701440 octets identique à l'image GPU originale 1024×1024 Thin1DThin, SHA-256 b13de58bb674b994997db6f48f2ede2afa2075ba81b1058be40c0af40f96d0d8 ; mip4 de 2048 octets identique au premier mip résident 64×64.
- Tests : build et déploiement réussis ; natif 484/484, full-body 831, sortie 0 après 6 s ; hybride 30 s, SelfTest 886, full-body 831, 490/490, STOPPED_AFTER_TIMEOUT, sans crash, Guest fault ou nouvelle assertion. Original avant modification : 45 s, 475/475.
- Rapport : [carte détaillée et limites](NATIVE_TEMPLE_DETAILED_COLOR.md). [Capture réelle](preuves_avancement/2026-11-12/07-temple-pierre-1024.png) inspectée, galerie et provenance mises à jour. Aucun contrôle d'affichage HTML.
- Limites : chargement ponctuel du viewer, pas de politique de streaming, LOD ou anisotropie ; premier mip en bilinéaire, matériau original incomplet, aperçu statique CPU. Packages Resolved et logins encore en attente. Aucun nouveau détour, aucun code PS4 exécuté en natif.
- Prochaine expérience unitaire : vérifier la carte de couleur du grand visage, ses pixels disponibles et le trajet UV/sampler original ; l'appliquer à ce mesh seulement après preuve.
- Stratégies globales et familles de matériaux conservées dans le plan pour plus tard ; elles ne sont pas déclarées implémentées.
- Préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/, scratch/diag_baseline_3d5dded/, trace antérieure temple-samplers-capture.txt non commitée.
- Journaux : user/diag_column_mips_build_validated.log, user/diag_column_mips_native_final.log, user/diag_column_mips_hybrid_final.log, user/diag_column_mips_original.log. Deux assertions initiales réfutent l'égalité entre nom de table relatif et nom cooked complet ; correction et test dédiés conservés dans le rapport.

<!-- End of archived handoff -->


---

## 2026-11-14T10:17:08.068618+00:00

SHA-256: `8e20c3e8543d8cb11a6abc5b7166f90f0c7319ba472db104dad6d40146e98e08`

# Travail courant

- Cible : Uncharted 2, branche dev-native ; itérations unitaires. Premier écran-titre visuel sur le temple, base ad88d7b ; SHA-256 natif 40c35ed58507b4de52e4bf8eb7a6add1d616578bc686f5fca50d4711ea194b22.
- État validé : logo original 2048×512 couleur BC1 + masque BC4 depuis menu.pak, invitation française et mentions relevées, affichage statique. Pierre 1024×1024 conservée ; autres meshes encore en couleurs de prévisualisation.
- Preuves : deux chaînes de 702464 octets identiques aux images GPU originales Thin1DThin. Référence visuelle hybride conservée du 11 novembre ; nouvelles tentatives de recapture originale noires/inexploitables, non utilisées comme preuve d'image.
- Tests : build/déploiement réussis ; natif 493/493, full-body 831, sortie 0 après 6 s ; hybride 30 s, SelfTest 886, full-body 831, 499/499, STOPPED_AFTER_TIMEOUT, sans crash, Guest fault ou nouvelle assertion. F1 masque/réaffiche le titre, testé 12 s et sortie 0.
- Rapport : [écran-titre et limites](NATIVE_TITLE_SCREEN_PREVIEW.md). [Capture native réelle](preuves_avancement/2026-11-13/01-ecran-titre-natif.png), inspectée ; galerie autonome et provenance enregistrées sans contrôle d'affichage HTML.
- Limites : police SDL et disposition provisoires, logo affiché avec inversion verticale de prévisualisation. Invitation statique : aucune transition/menu jouable. Pas de nouveau détour, de code PS4 exécuté en natif ou de promotion des packages à Ready.
- Prochaine expérience : relever dans bb-probe l'écran après X, ses contrôles et textes ; afficher cette liste vérifiée avant de porter la transition et les actions une à une. Ne pas réutiliser la liste manuelle du prototype comme preuve.
- Stratégies globales et familles conservées dans le plan pour plus tard ; streaming, LOD, éclairage et matériaux originaux restent incomplets.
- Préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/, scratch/diag_baseline_3d5dded/, trace antérieure temple-samplers-capture.txt non commitée.
- Journaux : user/diag_title_validated_{build,native,hybrid}.log, user/diag_title_toggle_native.log, user/diag_menu_title_original.log. Premier rejet dû au budget VRAM du lecteur résident ; correction ciblée sans élargir son budget. Diagnostics temporaires retirés.

<!-- End of archived handoff -->


---

## 2026-11-14T11:24:49.937339+00:00

SHA-256: `aacf035f930809491b8249621b25ac88622e5eba7e193d10a8568c39aedb27a6`

# Travail courant

- Cible : Uncharted 2, branche `dev-native` ; itérations unitaires. Vérification binaire et intégration de la police réelle du menu (`main.fnt`), base `bdda25c` ; SHA-256 `out/uncharted2-native.exe` : `03baee316902ef316fabce183341ed75a9f4063f0bc8208129d0f95eb0dd7b24`.
- État validé : `main.fnt` (`Adelon-Serial DB`, **183** glyphes, **592** paires de crénage, atlas `main_00.tga` 256×128 BGRA32 packé B/G/R/A) rend l'invitation française, les mentions UTF-8 (`™`, `©`) et la barre d'état dans `title_preview.h` sur le décor temple + logo original 2048×512.
- Preuves : `GameInitInternal` (`0x003F68C0`) remplit `g_apFonts` (`0x0144E640`) avec `main.fnt` en slot 1 (`0x003F6D0C`) ; `MenuDrawer` (`0x005BC2D4`) résout `fontIndex = -1` à `1` via `0x01450D18` / `0x00CDC2A0` / `0x005BC516` / `0x00CC9AF0` (codes ≤ 14 sur `symbol3.fnt` via `0x005DBF18`). `game3.fnt` (`0x003FE000`) n'appartient qu'à la commande debug inutilisée `reloadfont` (`0x003F57D7`) et `game3_00.tga` est absent.
- Tests : `git diff --check` et build MSYS2 (`-Wall -Wextra -Werror`) réussis. Natif 6 s : **501/501**, full-body **831**, sortie **0** ; F1 (`hidden`/`visible`), sortie **0** ; hybride (`user/last_run.log`) : SelfTest **886**, full-body **831**, **507/507**, 889 détours, 0 crash ni Guest fault jusqu'à fermeture manuelle au-delà de 30 s.
- Rapport : [écran-titre et preuves `main.fnt`](NATIVE_TITLE_SCREEN_PREVIEW.md). [Capture native réelle](preuves_avancement/2026-11-13/title-screen-main-font-capture.png) (1920×1080, SHA-256 `d307c00b...`), inspectée ; [galerie HTML autonome](preuves_avancement/2026-11-13/preuves_avancement.html) (3 PNG vérifiés par script) et provenance à jour.
- Limites : disposition, tailles de ligne (`42/32/18`), bouton croix géométrique (`symbol3.fnt` non porté), ombre de texte, inversion verticale du logo et atténuation du décor restent des conventions du viewer. Invitation statique sans transition ni pipeline UI original.
- Prochaine expérience : relever dans `bb-probe` l'écran après l'appui sur X, ses contrôles et ses textes ; afficher cette liste vérifiée avant de porter la transition et les actions une à une.
- Préserver : sous-module `gpu/third_party/fsr-vulkan` modifié, `.agents/`, `scratch/diag_baseline_3d5dded/`, trace antérieure `temple-samplers-capture.txt` non commitée.

<!-- End of archived handoff -->


---

## 2026-11-14T11:54:46.453573+00:00

SHA-256: `9d90748c43ed7d18bae723bc0df5426b02de82e01446d68a323d79661d24262a`

# État courant

- **Branche** : `dev-native` (sur `deda6fc` + aperçu post-X `menu.bin` + `3.common`).
- **Cible** : Menu d'écran-titre et transition post-X natifs en C++23 sans exécution de code PS4.
- **État validé** :
  - `menu_preview.{h,cpp}` décode `dc1/ps4/menu.bin` et `core.psarc:text1/ps4/3.common` (entrée 46, `0x410000`, `87 097` octets non compressés `[0, 21561]`) en streaming borné (`PAGE_ROOT_MAIN` `0x37656388`, `PAGE_PROFILE` `0x82D5C00B` `DÉMARRER` 7 contrôles avec séparateur + `Continuer / Jouer` `16/0`, `PAGE_NEWPROFILE` `0x11FEFB39` 4 contrôles).
  - `title_preview.h` affiche les deux listes vérifiées sur le décor du temple avec `main.fnt` (`F1` bascule `hidden`/`visible`).
  - Natif `scratch/run_native_test.ps1 6` (`552/552` dont Étape 19, sortie `0`), capture 1920×1080 `docs/preuves_avancement/2026-11-13/02-menu-apres-x-verifie.png` inspectée et embarquée dans `preuves_avancement.html` (4/4 PNG vérifiés), hybride `bb-probe` (`user/last_run.log` : SelfTest `886`, full-body `831`, `558/558`, `77 824` copies scalaires GPU, sortie propre sur fermeture manuelle après 30 s).
- **Preuves** : `docs/NATIVE_TITLE_SCREEN_PREVIEW.md`, `docs/PREUVES_AVANCEMENT.md`, `docs/preuves_avancement/2026-11-13/{provenance.json,preuves_avancement.html,02-menu-apres-x-verifie.png}`.
- **Incertitude** : évaluation dynamique en live de l'état profil/sauvegarde (`0x005CB78D`–`0x005CB851`) et datasource `16/0` (`0x005ACAB0`) pour basculer entre `"Jouer"` et `"Continuer"`.
- **Prochaine expérience** : câbler la transition interactive `X` / `Entrée` depuis `PAGE_ROOT_MAIN` vers la page active (`PAGE_PROFILE` ou `PAGE_NEWPROFILE`), sélection au curseur et retour `O` / `Échap`.
- **Travail non enregistré** : aucun fichier de l'itération en attente après commit ; éléments environnementaux préservés (`.agents/`, sous-module `gpu/third_party/fsr-vulkan`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-14T12:32:45.640617+00:00

SHA-256: `a1928b4b24f2b95b5817e752bbf876fed61c92a1e8343104c1019286148888c8`

# État courant

- **Branche** : `dev-native` (sur `01ddd0a` + machine à états interactive `MenuHost`).
- **Cible** : Menu principal natif dynamique conforme à `MenuHost` (`0x005CB990`) en C++23 sans exécution de code PS4.
- **État validé** :
  - `menu_preview.{h,cpp}` décode `target_page_name` (`+0x48`) / `target_page_id` (`+0x50`) dans `dc1/ps4/menu.bin`, charge `PAGE_INGAME_OPTIONS` (`0xB793B4B2`), `PAGE_BONUSES` (`0x22D667C0`), `PAGE_CHAPTERS` (`0xBE2C8B4B`) et `PAGE_MULTIMEDALS` (`0xACE1A9D5`), lit l'état profil/campagne hôte dans `SAVEDATA02P/USR-DATA` et `SAVEDATA020/USR-DATA` (`0xCD..0xD6` inclus), et exécute `U2NativeMenuStateMachine` (pile de pages, curseur par page, saut des séparateurs et `type != 2`, report explicite des actions gameplay et feuilles non portées).
  - `title_preview.h` / `engine_context.h` ouvrent sur `PAGE_ROOT_MAIN` (`0x37656388`) avec navigation clavier (`Haut`/`Bas`/`W`/`S`, `Entrée`/`X`/`Espace` lorsque visible, `Retour arrière`/`Échap` si `depth > 1`, bascule `F1`) et souris, plus capture différée `BB_NATIVE_CAPTURE` (`>= 1800 ms`).
  - Natif `scratch/run_native_test.ps1 6` (`606/606` dont Étape 20, sortie `0`) ; séquence interactive automatisée Win32 + capture live `docs/preuves_avancement/2026-11-13/03-menu-interactif-pile-pages.png` (1920×1080, inspectée visuellement et embarquée 5/5 dans `preuves_avancement.html`, sortie `0`) ; hybride `scratch/run_test.ps1 6` (`bb-probe.exe`, `user/last_run.log` : SelfTest `886`, full-body `831`, `612/612`, zéro crash ni Guest fault jusqu'à `STOPPED_AFTER_TIMEOUT`).
- **Preuves** : `docs/NATIVE_TITLE_SCREEN_PREVIEW.md`, `docs/PREUVES_AVANCEMENT.md`, `docs/preuves_avancement/2026-11-13/{provenance.json,preuves_avancement.html,03-menu-interactif-pile-pages.png}`.
- **Incertitude** : chargement effectif des niveaux/sauvegardes depuis les boutons gameplay différés (`Nouvelle partie`, `Continuer / Jouer`, `Charger partie`, `Commencer chapitre`) et persistance/UI des sous-pages d'options (`PAGE_CONTROLS`, `PAGE_VIDEO`, `PAGE_AUDIO`) et des listes dynamiques (`LIST_MEDALS`).
- **Prochaine expérience** : relier soit les sous-pages d'options (`PAGE_INGAME_OPTIONS`), soit l'action différée `Continuer / Jouer` au pipeline de chargement de niveau natif.
- **Travail non enregistré** : éléments environnementaux préservés uniquement (`.agents/`, sous-module `gpu/third_party/fsr-vulkan`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-14T13:38:25.165533+00:00

SHA-256: `f7c0e0ff931329f29bc00e087d77599ff09fb8beb3c2961e0624cf0c981d12b8`

# État courant

- **Branche** : `dev-native` (sur `23bba9a` + Chantier A : habillage fidèle `MenuDrawer` et icônes `symbol3.fnt`).
- **Cible** : Habillage fidèle du menu principal natif (`MenuDrawer` + `symbol3.fnt`) sans exécution de code PS4.
- **État validé** :
  - `font_preview.{h,cpp}` décode `u2data/data/fonts/ps4/symbol3.fnt` (`packed=0`, 32 glyphes RGBA32 512×512 origine bas-gauche `tga[17]=0x08`) et substitue les balises `|ENTER|`, `|X|`, `|C|`, `|BACK|`, `|S|`, `|T|` (`Font::DrawText` `0x00CCB270–0x00CCB450`).
  - `menu_preview.{h,cpp}` décode `subtitle_string_name`/`id` (`+0x20/+0x28`, `MENU_LEGAL_COPYRIGHT` `0xC313D6F2`), `page_flags` (`+0x34`, bit `0x1` masquant les invites sur `PAGE_ROOT_MAIN`), et `layout_x`/`layout_y` (`+0x40/+0x44`).
  - `src/u2_standalone/{bitmap_font_preview,title_preview,engine_context}.h` rend `PAGE_ROOT_MAIN` épuré (logo + `"Appuyer sur [Croix bleue] pour commencer"` + mention légale enveloppée, sans boîte ni barre) et les sous-pages flottantes avec sélection dorée et invites `|X| SÉLECTIONNER` / `|C| RETOUR` en bas à droite (`BB_NATIVE_CAPTURE_PAGE=ROOT|PROFILE`).
  - Natif `scratch/run_native_test.ps1 6` (**643/643** dont Étape 21, code `0`), hybride `scratch/run_test.ps1 6` (`SelfTest 886`, `full-body 831`, `EngineTest 649/649`, `STOPPED_AFTER_TIMEOUT`), captures réelles `04-menu-fidele-ecran-titre-symbol3.png` et `05-menu-fidele-page-profil-symbol3.png` (1920×1080) inspectées et embarquées 7/7 dans `preuves_avancement.html`.
- **Preuves** : `docs/NATIVE_TITLE_SCREEN_PREVIEW.md`, `docs/PREUVES_AVANCEMENT.md`, `docs/preuves_avancement/2026-11-13/{provenance.json,preuves_avancement.html,04-menu-fidele-ecran-titre-symbol3.png,05-menu-fidele-page-profil-symbol3.png}`.
- **Incertitude** : placement pixel par pixel des textes/ombres sur SDL, pipeline shaders/foliage/éclairage du temple 3D, persistance des sous-pages d'options (`PAGE_CONTROLS`, `PAGE_VIDEO`, `PAGE_AUDIO`) et chargement de niveau depuis les actions différées (`Continuer / Jouer`, `Nouvelle partie`, `Charger partie`, `Commencer chapitre`).
- **Prochaine expérience** : porter les contrôles/valeurs d'options (`PAGE_INGAME_OPTIONS`) ou relier l'action différée `Continuer / Jouer` au chargement de niveau natif.
- **Travail non enregistré** : éléments environnementaux préservés uniquement (`.agents/`, sous-module `gpu/third_party/fsr-vulkan`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-14T13:40:11.454186+00:00

SHA-256: `326dd78531942512c217e0324b6e127e97d70d367c9efe0686bffe1eb4c46bfb`

# Suivi courant

- **Cible actuelle** : Chantier A2 validé — géométrie 2D `1280×720` de `MenuPage` (`u2_native_ComputeMenuPageLayout`), masquage du logo hors `PAGE_ROOT_MAIN`, panneau centré `MenuDrawer::DrawBox` et invites `|X|` / `|C|` ancrées sous le panneau.
- **État validé** :
  - `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}`, `src/u2_standalone/title_preview.h` et `src/u2_engine/u2_engine_tests.cpp` compilés via `scratch/build_msys2.ps1` (`out/uncharted2-native.exe` SHA-256 `fb1f6feb...`).
  - `scratch/run_native_test.ps1 6` : **650/650** assertions `EngineTest` passées, sortie `0`.
  - Captures visuelles réelles inspectées (`docs/preuves_avancement/2026-11-14/native-menu-root.png` et `native-menu-profile.png`), galerie HTML autonome et `provenance.json` générés, `docs/PREUVES_AVANCEMENT.md` mis à jour.
- **Preuves clés** :
  - `MenuHost::Draw` (`0x005D130D–0x005D1370`) : repère virtuel `1280×720`.
  - `MenuDrawer::BuildIcon` (`0x005BC6B6`) & `MenuPage::DrawSinglePage` (`0x005A611E`) : logo `1024×256` en `(128, 25)` uniquement sur `PAGE_ROOT_MAIN` (`0x37656388`), sauté sur `PAGE_PROFILE` et sous-pages.
  - `MenuPage::ComputeLayout` (`0x005A2670`), `MenuDrawer::DrawBox` (`0x005B8710`) & `MenuPage::DrawPrompts` (`0x005A50F2`).
- **Incertitude / Limite** :
  - `scratch/run_test.ps1 6` (`bb-probe.exe`) a échoué au boot sur `error 487` lors de la réservation Windows de la plage PS4 `0x1000000000` (ASLR Windows, non lié aux changements `menu_preview`).
  - Les couleurs/opacités exactes du panneau `DrawBox`, des ombres et des sous-pages dynamiques non portées restent des approximations du viewer.
- **Prochaine expérience** :
  - Étape suivante du menu fidèle ou rendu temple (`textures/matériaux`/`shaders` ou `U2NativeMenu` transitions/animations).
- **Travail non enregistré** :
  - `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan` (à préserver, ne jamais committer).

<!-- End of archived handoff -->


---

## 2026-11-14T14:00:46.829105+00:00

SHA-256: `2b3af862141179ce288833811a7507cc42cf1116114c7329c4804a3fa905b2fe`

# Suivi courant

- **Cible actuelle** : Chantier A2 validé (natif + hybride `bb-probe.exe`) — géométrie 2D `1280×720` de `MenuPage` (`u2_native_ComputeMenuPageLayout`), masquage du logo hors `PAGE_ROOT_MAIN`, panneau centré `MenuDrawer::DrawBox` et invites `|X|` / `|C|` ancrées sous le panneau.
- **État validé** :
  - `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}`, `src/u2_standalone/title_preview.h` et `src/u2_engine/u2_engine_tests.cpp` compilés via `scratch/build_msys2.ps1` (`out/uncharted2-native.exe` SHA-256 `fb1f6feb...`).
  - Natif `scratch/run_native_test.ps1 6` : **650/650** assertions `EngineTest` passées, sortie `0`.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : SelfTest **886**, full-body **831**, EngineTest **656/656**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
  - Captures visuelles réelles inspectées (`docs/preuves_avancement/2026-11-14/native-menu-root.png` et `native-menu-profile.png`), galerie HTML autonome et `provenance.json` générés, `docs/PREUVES_AVANCEMENT.md` mis à jour.
- **Preuves clés** :
  - `MenuHost::Draw` (`0x005D130D–0x005D1370`) : repère virtuel `1280×720`.
  - `MenuDrawer::BuildIcon` (`0x005BC6B6`) & `MenuPage::DrawSinglePage` (`0x005A611E`) : logo `1024×256` en `(128, 25)` uniquement sur `PAGE_ROOT_MAIN` (`0x37656388`), sauté sur `PAGE_PROFILE` et sous-pages.
  - `MenuPage::ComputeLayout` (`0x005A2670`), `MenuDrawer::DrawBox` (`0x005B8710`) & `MenuPage::DrawPrompts` (`0x005A50F2`).
- **Incertitude / Limite** :
  - Les couleurs/opacités exactes du panneau `DrawBox`, des ombres et des sous-pages dynamiques non portées restent des approximations du viewer.
- **Prochaine expérience** :
  - Étape suivante du menu fidèle ou rendu temple (`textures/matériaux`/`shaders` ou `U2NativeMenu` transitions/animations).
- **Travail non enregistré** :
  - `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan` (à préserver, ne jamais committer).

<!-- End of archived handoff -->


---

## 2026-11-14T14:12:18.155259+00:00

SHA-256: `91d8969b0ab24a7c272bd4016d85e19e09fdfc828d0a5618cbf90007750e28c0`

# Suivi courant

- **Cible actuelle** : Chantier A3 validé (natif + hybride `bb-probe.exe`) — constantes exactes `MenuDrawer::DrawBox` (`SDL_RenderGeometry` noir pur avec fondus `24.0f`/`40.0f` et alpha `0.65f`), titre blanc pur `1.25×`, copyright `0.65×` ancré à `642.0f` et ombres `3.0f`/`4.0f` alpha `1.0f`.
- **État validé** :
  - `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}`, `src/u2_standalone/title_preview.h` et `src/u2_engine/u2_engine_tests.cpp` compilés (`out/uncharted2-native.exe` SHA-256 `a0533eb5...`).
  - Natif `scratch/run_native_test.ps1 6` : **653/653** assertions `EngineTest` passées, sortie `0`.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : SelfTest **886**, full-body **831**, EngineTest **659/659**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.
  - Captures visuelles réelles inspectées (`native-menu-root-a3.png` et `native-menu-profile-a3.png`), galerie HTML autonome et `provenance.json` mis à jour.
- **Preuves clés** :
  - `MenuDrawer::DrawBox` (`0x005B8710`, `0x00E61D18–0x00E61D54`) : noir pur `(0,0,0)` avec fondus `24.0f` / `40.0f`, alpha `0.65f`, sans bordure rectangle.
  - `MenuPage::Draw` (`0x005A4B3F`, `0x005A4250`) : titre blanc `1.25×` (`0x8736FC45`), copyright `0.65×` ancré à `642.0f`.
  - `0x0059DA46` / `0x0057A9B7` : ombres `3.0f` / `4.0f`, alpha `1.0f`.
- **Incertitude / Limite** :
  - Les sous-pages dynamiques non portées (`PAGE_CONTROLS`, `LIST_MEDALS`, etc.) et la palette exacte par entrée de `menu.bin` (`MenuStyle`) restent à étendre si besoin.
- **Prochaine expérience** :
  - Prochaine étape au choix : rendu du temple (matériaux/shaders) ou transitions animées/sous-pages dynamiques du menu.
- **Travail non enregistré** :
  - `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan` (à préserver, ne jamais committer).

<!-- End of archived handoff -->


---

## 2026-11-14T14:33:59.792979+00:00

SHA-256: `ac112f4694698eb60243f071a3da83647df6a89a8f3307c38bba8f5939127f71`

# Etat du travail courant

- **Cible active** : Menu titre natif et rendu du temple (`dev-native`) — **Chantier A4 terminé** (`MenuStyle`, palette `0x005796B0`, courbes d'easing `0x005C3C00` et transitions fluides `0.2s`).
- **Etat valide** :
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK (`bb-probe.exe` et `uncharted2-native.exe`).
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : **667/667** assertions C++23 (`EngineTest`), code de sortie **0**.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 6` (`bb-probe.exe`) : SelfTest **886**, full-body **831**, EngineTest **673/673**, `STOPPED_AFTER_TIMEOUT`, aucun crash ni Guest fault.
  - Preuves visuelles `BB_NATIVE_CAPTURE` (`ROOT` & `PROFILE`) inspectées et archivées dans [preuves_avancement.html](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-14/preuves_avancement.html) et [PREUVES_AVANCEMENT.md](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/PREUVES_AVANCEMENT.md).
- **Incertitude / limite** :
  - Les polices d'interface et la mise en page du menu utilisent encore le rendu SDL 2D (`title_preview.h`) plutôt que le pipeline de rendu 3D/UI complet ; les sous-menus dynamiques (`PAGE_CONTROLS`, listes dynamiques) et le chargement de niveau après sélection restent différés.
- **Prochaine experience** :
  - Poursuivre le port natif sur le rendu du temple (`menu-temple` : shaders/samplers/textures complètes) ou sur le câblage d'une action différée (options / chapitres) selon la priorité utilisateur.
- **Travail non enregistre** :
  - Fichiers non suivis préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`.

<!-- End of archived handoff -->


---

## 2026-11-14T14:53:49.079109+00:00

SHA-256: `b66bc3ebf0fd2e04c195ba50b57eb3624c46a188099d5d6e41658dcfbbc26b46`

# Suivi courant — Port PC Uncharted 2

- **Branche active** : `dev-native`
- **Dernier jalon validé** : Chantier A5 — Décodage de `general/menu/edge-shadow.tga` + `edge-shadow-alpha.tga` (`menu.pak` `TEXTURE_TABLE`) et rendu des passes 2 et 3 de `MenuDrawer::DrawBox` (`0x005B8E43`, `0x005B8FD0`, teinte `0xF1AF1CF1`, UV `0.0140625f`) dans `src/u2_standalone/title_preview.h`.
- **État validé** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **668/668**, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `EngineTest` full-body **831**, assertions C++23 **674/674**, `STOPPED_AFTER_TIMEOUT`.
  - Preuve visuelle `docs/preuves_avancement/2026-11-14/native-menu-profile-a5.png` (SHA-256 `0fd97bbb...`) inspectée et archivée dans `docs/preuves_avancement/2026-11-14/preuves_avancement.html` (ordre croissant A2→A5), `provenance.json` et `docs/PREUVES_AVANCEMENT.md`.
- **Incertitude / limite restante** :
  - L'éclairage et les matériaux complets de la scène 3D `menu-temple` restent partiels (preview CPU depth + colonne texturée) ; les interactions détaillées des sous-pages (ex. sélection de chapitre, options) restent à câbler.
- **Prochaine expérience** :
  - Poursuivre l'habillage et la navigation des sous-pages du menu natif (`PAGE_PROFILE` → sous-menus) ou enrichir le rendu `menu-temple` selon la priorité utilisateur.
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T15:02:18.903596+00:00

SHA-256: `169e464eba7406792b787e5592f36aee58063ad42fb21e48b63eacf5558d1241`

# Suivi courant — Port PC Uncharted 2

- **Branche active** : `dev-native`
- **Dernier jalon validé** : Chantier B1 — Décodage complet des 110 pages de `menu.bin`, navigation vers les sous-pages (`PAGE_GAMEPLAY`, `PAGE_CONTROLS`, `PAGE_VIDEO`, `PAGE_AUDIO`, `Bonus`, etc.), contrôles `type=0/3/5/6` (en-têtes, toggles, sliders, combos) pilotés au clavier (`Gauche`/`Droite`) et défilement vertical sur 10 lignes dans `DrawBox`.
- **État validé** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **672/672**, code de sortie **0**.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `EngineTest` full-body **831**, assertions C++23 **678/678**, `STOPPED_AFTER_TIMEOUT`.
  - Preuve visuelle `docs/preuves_avancement/2026-11-14/native-menu-controls-b1.png` (SHA-256 `6beb0ccd...`) inspectée et archivée dans `docs/preuves_avancement/2026-11-14/preuves_avancement.html` (ordre croissant A2→B1), `provenance.json` et `docs/PREUVES_AVANCEMENT.md`.
- **Incertitude / limite restante** :
  - Les valeurs d'options (`type=3/5/6`) sont maintenues en mémoire hôte pour la session de preview (pas encore persistées dans la sauvegarde ni appliquées au mixer audio/rendu 3D), et `Continuer / Jouer` reste différé.
- **Prochaine expérience** :
  - Chantier B2 (persistance/application réelle des options et branchement de `Continuer / Jouer` vers le pipeline de chargement de niveau natif) ou enrichissement 3D `menu-temple`.
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T15:13:06.707536+00:00

SHA-256: `763c8dde80cb4994d5c6d599140018fc39f9f9ce59d74dc540a571cfe2d5c48b`

# Suivi courant — Port PC Uncharted 2

- **Branche active** : `dev-native`
- **Dernier jalon validé** : Chantier C1 — Généralisation de la résolution `g_tColorMap` et de la mise à niveau `chunk-21-tstrm` à tous les sous-maillages BC1 de `menu-temple` dans `src/u2_standalone/temple_preview.h` (**12/13** maillages texturés, **11** mis à niveau jusqu'à `1024×1024`).
- **État validé** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **672/672**, code de sortie **0**, `textured meshes=12 depth-passing-samples=5514708`.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `EngineTest` full-body **831**, assertions C++23 **678/678**, `STOPPED_AFTER_TIMEOUT`.
  - Preuve visuelle `docs/preuves_avancement/2026-11-14/native-menu-temple-c1.png` (SHA-256 `72653247...`) inspectée et archivée dans `docs/preuves_avancement/2026-11-14/preuves_avancement.html` (ordre croissant A2→C1), `provenance.json` et `docs/PREUVES_AVANCEMENT.md`.
- **Incertitude / limite restante** :
  - Le 13e maillage (bannières verticales sur la droite) utilise une texture non BC1 (`compressed-only`) non décodée par `u2_native_DecodeThinBc1Preview`, et l'éclairage reste un Gouraud de prévisualisation sans normal maps ni post-traitement.
- **Prochaine expérience** :
  - Décoder le format de texture du dernier maillage de `menu-temple` (bannières, ex. BC3/alpha) ou passer au Chantier B2 (persistance/actions `Continuer / Jouer` du menu).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T15:25:17.177013+00:00

SHA-256: `b402733a1e85d038694f18b44b23582b29009269d7b7aba42c30221f208160e8`

# Suivi courant — Port PC Uncharted 2

- **Branche active** : `dev-native`
- **Dernier jalon validé** : Chantier C2 — Décodage `ThinBGRA8` (`87` / `91`) dans `texture_preview.{h,cpp}` et `package_manager.cpp`, composition du canal `-trans.` sur l'alpha de `g_tColorMap` et découpe alpha-cutout (`alpha < 128`) dans `preview_depth.h` / `temple_preview.h` (**13/13** maillages `menu-temple` texturés, dont les lianes `Submesh26`).
- **État validé** :
  - Natif `scratch/run_native_test.ps1 6` : `EngineTest` **673/673**, code de sortie **0**, `textured meshes=13 depth-passing-samples=5803707`.
  - Hybride `scratch/run_test.ps1 6` (`bb-probe.exe`) : `SelfTest` **886**, `EngineTest` full-body **831**, assertions C++23 **679/679**, `STOPPED_AFTER_TIMEOUT`.
  - Preuve visuelle `docs/preuves_avancement/2026-11-14/native-menu-temple-c2.png` (SHA-256 `ae7edc6e...`) inspectée et archivée dans `docs/preuves_avancement/2026-11-14/preuves_avancement.html` (ordre croissant A2→C2), `provenance.json` et `docs/PREUVES_AVANCEMENT.md`.
- **Incertitude / limite restante** :
  - Le rendu 3D `menu-temple` reste un aperçu CPU statique (pas de normal maps, lightmaps, ombres portées ni caméra animée/post-traitement), et les actions `Continuer / Jouer` / persistance des options du menu restent différées.
- **Prochaine expérience** :
  - Chantier C3 (éclairage/lightmaps/normal maps ou rendu GPU Vulkan de `menu-temple`) ou Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T15:25:57.794188+00:00

SHA-256: `96fd9230f276a6abc0e62b1815b778935f662806b58ef8c36821e2fd8820531f`

# Suivi courant ? Port PC Uncharted 2

- Cible/branche : Chantier C3, normal maps BC5 menu-temple ; dev-native.
- ?tat valid? : build natif incr?mental MSYS2, EngineTest 679/679 ; run_native_test.ps1 6, sortie 0. 58/60 images d?cod?es, 228352 pixels ; 13 normal maps mises ? niveau depuis chunk-21-tstrm. Hybride non relanc? (p?rim?tre demand?).
- Preuves : [rapport](NATIVE_TEMPLE_NORMALS.md), [galerie](preuves_avancement/2026-11-14/preuves_avancement.html), [journal](preuves_avancement/2026-11-14/validation-c3-native.txt), PNG et provenance associ?s. Capture r?elle inspect?e, image embarqu?e v?rifi?e.
- Limite : lumi?re de viewer, CPU statique, pas de lightmaps ni ombres port?es. UVs d?g?n?r?s : repli Gouraud.
- Prochaine exp?rience : prouver les donn?es d'?clairage originales avant leur reproduction.
- Travail ? pr?server : changements C3 et preuves de cette it?ration ; fichiers locaux pr?existants, .agents/ et sous-module gpu/third_party/fsr-vulkan inchang?s par cette t?che. Aucun code PS4 ex?cut?.

<!-- End of archived handoff -->


---

## 2026-11-14T15:26:19.781060+00:00

SHA-256: `c91890210fb1f0e6e4fbb30af96ab566f5dc746550e3a108a05dbd0e53e2bf1a`

# Suivi courant — Port PC Uncharted 2

- Cible/branche : Chantier C3, normal maps BC5 menu-temple ; dev-native.
- État validé : build natif incrémental MSYS2, EngineTest 679/679 ; run_native_test.ps1 6, sortie 0. 58/60 images décodées, 228352 pixels ; 13 normal maps mises à niveau depuis chunk-21-tstrm. Hybride non relancé (périmètre demandé).
- Preuves : [rapport](NATIVE_TEMPLE_NORMALS.md), [galerie](preuves_avancement/2026-11-14/preuves_avancement.html), [journal](preuves_avancement/2026-11-14/validation-c3-native.txt), PNG et provenance associés. Capture réelle inspectée, image embarquée vérifiée.
- Limite : lumière de viewer, CPU statique, pas de lightmaps ni ombres portées. UVs dégénérés : repli Gouraud.
- Prochaine expérience : prouver les données d'éclairage originales avant leur reproduction.
- Travail à préserver : changements C3 et preuves de cette it?ration ; fichiers locaux préexistants, .agents/ et sous-module gpu/third_party/fsr-vulkan inchangés par cette tâche. Aucun code PS4 exécuté.

<!-- End of archived handoff -->


---

## 2026-11-14T15:48:41.455058+00:00

SHA-256: `7ca3f1bc5f92fe30557353fa622f648a6c677fce6187314a1e08025615429206`

# Suivi courant — Port PC Uncharted 2

- Cible/branche : Chantier C3, normal maps BC5 menu-temple ; dev-native.
- État validé : build MSYS2 complet (`bb-probe.exe` + `uncharted2-native.exe`), `run_native_test.ps1 6` (sortie 0, EngineTest 679/679), `run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, SelfTest 886, full-body 831, EngineTest 685/685). 58/60 images décodées, 228352 pixels ; 13 normal maps mises à niveau depuis chunk-21-tstrm.
- Preuves : [rapport](NATIVE_TEMPLE_NORMALS.md), [galerie](preuves_avancement/2026-11-14/preuves_avancement.html), [journal](preuves_avancement/2026-11-14/validation-c3-native.txt), PNG et provenance associés. Capture réelle inspectée, image embarquée vérifiée.
- Limite : lumière de viewer, CPU statique, pas de lightmaps ni ombres portées. UVs dégénérés : repli Gouraud.
- Prochaine expérience : prouver les données d'éclairage originales avant leur reproduction.
- Travail à préserver : fichiers locaux préexistants, `.agents/` et sous-module `gpu/third_party/fsr-vulkan` inchangés par cette tâche. Aucun code PS4 exécuté.

<!-- End of archived handoff -->


---

## 2026-11-14T16:14:09.278581+00:00

SHA-256: `babe72867d02a25538133981cda1acfb9c2cde2aad07328bcac1da2caf606bc7`

# Suivi courant — Port PC Uncharted 2

- **Cible & branche** : `dev-native` — Chantier C4 (`LIGHT_TABLE_1` : décodage des `874` light probes SH L2 de `menu-temple` et éclairage par pixel avec normal maps BC5).
- **État validé** :
  - Décodeur `u2_native_ReadLightTable` dans [level_resources.{h,cpp}](src/u2_engine/game/loading/level_resources.h) et [package_manager.{h,cpp}](src/u2_engine/ndlib/io/package_manager.cpp) (`LIGHT_TABLE_1 decoded=1 probes=874 dynamic=0`).
  - Éclairage SH L2 par pixel (`K=4` probes les plus proches en distance inverse, normales BC5, tone-mapping Reinhard) dans [temple_preview.h](src/u2_standalone/temple_preview.h) et [preview_depth.h](src/u2_standalone/preview_depth.h).
  - Build MSYS2 complet (`bb-probe.exe` + `uncharted2-native.exe`), `run_native_test.ps1 6` (sortie `0`, `EngineTest` `703/703`), `run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, `SelfTest` `886`, full-body `831`, `EngineTest` `709/709`).
- **Preuves** :
  - Capture réelle `ROOT` (`1920×1080`) [native-menu-temple-c4.png](preuves_avancement/2026-11-14/native-menu-temple-c4.png) (SHA-256 `8d7557e0...`) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html) (ordre croissant A2→C4), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Le rendu 3D `menu-temple` reste une rastérisation CPU statique avec tone-mapping Reinhard de viewer (pas de lightmaps, ombres portées, caméra animée ni rendu GPU Vulkan / shaders PS4).
- **Prochaine expérience** :
  - Chantier C5 (migration du rendu `menu-temple` vers le pipeline GPU Vulkan pour le temps réel) ou Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T16:31:10.994232+00:00

SHA-256: `5345db15e41e6d8a341711742235a37333433e34505966ccf2d6a06a0b891935`

# Suivi courant — Port PC Uncharted 2

- **Cible & branche** : `dev-native` — Chantier C5 (rendu GPU Vulkan offscreen de `menu-temple` avec shaders SPIR-V embarqués et repli CPU).
- **État validé** :
  - Shaders SPIR-V ([temple.vert](src/u2_standalone/shaders/temple.vert), [temple.frag](src/u2_standalone/shaders/temple.frag)) et renderer Vulkan offscreen ([vulkan_temple_renderer.{h,cpp}](src/u2_standalone/vulkan_temple_renderer.h), [temple_preview.h](src/u2_standalone/temple_preview.h)) intégrés dans [gpu/CMakeLists.txt](gpu/CMakeLists.txt).
  - Rendu GPU actif sur `NVIDIA GeForce RTX 4080 SUPER` (`rendered meshes=13 gpu-ms=3.78`, `cache-ms=411`), avec repli CPU vérifié (`BB_NATIVE_CPU_PREVIEW=1`).
  - Build MSYS2 complet (`bb-probe.exe` + `uncharted2-native.exe`), `run_native_test.ps1 6` (sortie `0`, `EngineTest` `723/723`), `run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`).
- **Preuves** :
  - Capture réelle `ROOT` (`1920×1080`) [native-menu-temple-c5.png](preuves_avancement/2026-11-14/native-menu-temple-c5.png) (SHA-256 `162b862e...`) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html) (ordre croissant A2→C5), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Rendu Vulkan encore statique (une passe au démarrage avec readback vers `SDL_Texture` ; pas de boucle temps réel/caméra animée ni mipmaps complets).
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif) ou Chantier C6 (boucle Vulkan temps réel / caméra libre ou animée sur `menu-temple`).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T16:45:56.597276+00:00

SHA-256: `26c08e84d402aa61d27c3c40ed8388ebe1fa41523ffce9769bf7abb818c03547`

# Suivi courant — Port PC Uncharted 2

- **Cible & branche** : `dev-native` — Chantier C6 (boucle Vulkan temps réel & caméra animée sur `menu-temple`).
- **État validé** :
  - `VulkanTempleSession` RAII persistante dans [vulkan_temple_renderer.{h,cpp}](src/u2_standalone/vulkan_temple_renderer.h) et mise à jour streaming avec caméra animée dans [temple_preview.h](src/u2_standalone/temple_preview.h).
  - Temps réel vérifié sur `NVIDIA GeForce RTX 4080 SUPER` (`realtime frame=1..111`, `gpu-ms=0.58..0.60` en régime établi), mode statique (`BB_NATIVE_STATIC_CAMERA=1`) identique pixel pour pixel à C5, et repli CPU vérifié (`BB_NATIVE_CPU_PREVIEW=1` + échec init Vulkan).
  - Build MSYS2 complet (`bb-probe.exe` + `uncharted2-native.exe`), `run_native_test.ps1 6` (sortie `0`, `EngineTest` `734/734`), `run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`).
- **Preuves** :
  - Capture réelle `ROOT` (`1920×1080`) [native-menu-temple-c6.png](preuves_avancement/2026-11-14/native-menu-temple-c6.png) (SHA-256 `8b8e2066...`) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html) (ordre croissant A2→C6), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Mouvement de caméra régi par une respiration sinusoïdale de viewer (pas encore de trajectoire animée originale de `menu-temple`, de mipmaps complets, ni de présentation Vulkan directe sans readback).
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif) ou Chantier D1 (`EFFECT_TABLE` / `COLLISION_DATA_HAVOK_BG` dans `menu-temple.pak`).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T17:03:18.859805+00:00

SHA-256: `e101f35d058df9db769d32d0f79c34c3050d151b206b60550882d7e3f62f141e`

# Suivi courant — Port PC Uncharted 2

- **Cible & branche** : `dev-native` — Chantier D1 (`EFFECT_TABLE` dans `menu-temple.pak`).
- **État validé** :
  - Décodeur `u2_native_ReadEffectTable` dans [level_resources.{h,cpp}](src/u2_engine/game/loading/level_resources.h) et intégration dans [package_manager.{h,cpp}](src/u2_engine/ndlib/io/package_manager.h) (`EFFECT_TABLE decoded=1 fx=3 techniques=188 entries=13` : `blend-color-bump-specular.fx`, `leaf-color-bump-specular.fx`, `color-bump-specular.fx`).
  - Build MSYS2 complet (`bb-probe.exe` + `uncharted2-native.exe`), `run_native_test.ps1 6` (sortie `0`, `EngineTest` `751/751`), `run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, `SelfTest` `886`, full-body `831`, `EngineTest` `752/752`).
- **Preuves** :
  - `user/last_run.log`, journaux `scratch/d1-native.log`, et assertions dans [u2_engine_tests.cpp](src/u2_engine/u2_engine_tests.cpp).
- **Incertitude / limite restante** :
  - `COLLISION_DATA_HAVOK_BG` (`login[9]`) reste `(pending)`, et les shaders PS4 pointés par `entries` ne sont pas encore traduits en SPIR-V (le renderer Vulkan utilise toujours les shaders du viewer).
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif) ou Chantier D2 (`COLLISION_DATA_HAVOK_BG`).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T17:15:04.073800+00:00

SHA-256: `5900fdfe9303fe27c8751850f3f121f740c305f731d935b7efaa837e804368d4`

# Suivi courant — Port PC Uncharted 2

- **Cible & branche** : `dev-native` — Chantier C7 (décodage des mipmaps réels `mip_count` et filtrage trilinéaire Vulkan sur `menu-temple`).
- **État validé** :
  - `u2_native_DecodeTextureMipChain` dans [texture_preview.{h,cpp}](src/u2_engine/ndlib/render/ngen/texture_preview.h) et [package_manager.cpp](src/u2_engine/ndlib/io/package_manager.cpp) décodant toute la chaîne `0 .. mip_count - 1`.
  - Upload des **273 niveaux de mipmaps** dans [vulkan_temple_renderer.{h,cpp}](src/u2_standalone/vulkan_temple_renderer.h) et [temple_preview.h](src/u2_standalone/temple_preview.h) avec `VK_SAMPLER_MIPMAP_MODE_LINEAR` (`gpu-ms=0.71..0.83`), repli CPU validé (`BB_NATIVE_CPU_PREVIEW=1`).
  - Build MSYS2 complet (`bb-probe.exe` + `uncharted2-native.exe`), `run_native_test.ps1 6` (sortie `0`, `EngineTest` `764/764`), `run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, `SelfTest` `886`, full-body `831`, `EngineTest` `765/765`).
- **Preuves** :
  - Capture réelle `ROOT` (`1920×1080`) [native-menu-temple-c7.png](preuves_avancement/2026-11-14/native-menu-temple-c7.png) (SHA-256 `a4024701...`) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html), la galerie unifiée [preuves_avancement.html](preuves_avancement/preuves_avancement.html), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Rendu Vulkan via readback CPU vers `SDL_Texture` avec shaders du viewer (pas encore de shaders PS4 traduits ni de swapchain Vulkan directe).
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif) ou Chantier D2 (`COLLISION_DATA_HAVOK_BG` dans `menu-temple.pak`).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/diag_baseline_3d5dded/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T17:27:36.854332+00:00

SHA-256: `7d7f8d59282093d22cec396bdf9169ade5f20c84c700d6f491088000b7438cca`

# Suivi courant — Port PC Uncharted 2

- **Cible active** : Chantier C8 terminé — Présentation Vulkan directe zéro-readback (`SDL_Renderer("vulkan")` + `SDL_CreateTextureWithProperties`) pour `menu-temple`.
- **État validé** :
  - `engine_context.h` initialise en priorité `SDL_CreateRenderer(m_window, "vulkan")` (hors `BB_NATIVE_CPU_PREVIEW=1`), avec repli automatique sur `nullptr`.
  - `VulkanTempleSession` (`vulkan_temple_renderer.{h,cpp}`) accepte un `VulkanExternalDevice` non-possédant et expose `render_to_image(...)` laissant le `VkImage` en `VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL` sans readback CPU.
  - `temple_preview.h` importe le `VkImage` via `SDL_CreateTextureWithProperties` (`SDL_PROP_TEXTURE_CREATE_VULKAN_TEXTURE_NUMBER`), détruit `m_solid_texture` avant `m_vulkan_session`, et conserve le repli readback/CPU.
  - Validation build MSYS2 (`-Wall -Wextra -Werror`) : natif `scratch/run_native_test.ps1 6` (`Presenter: vulkan`, `zero-readback direct texture active`, `realtime frame=1 gpu-ms=3.37`, **767/767** assertions, sortie `0`) ; hybride `scratch/run_test.ps1 6` (`SelfTest` **886**, `full-body` **831**, `EngineTest` **765/765**, `STOPPED_AFTER_TIMEOUT`).
  - Preuve visuelle [native-menu-temple-c8.png](preuves_avancement/2026-11-14/native-menu-temple-c8.png) (SHA-256 `a4024701...`, identique bit-à-bit au C7) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html), la galerie unifiée [preuves_avancement.html](preuves_avancement/preuves_avancement.html), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Shaders SPIR-V du viewer et tone-mapping Reinhard (pas encore de shaders PS4 traduits ni de swapchain Vulkan 100% native hors `SDL_Renderer`).
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif) ou Chantier D2 (`COLLISION_DATA_HAVOK_BG` dans `menu-temple.pak`).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T17:49:05.169814+00:00

SHA-256: `6e617e1cfd592d075d9434b0b2b5f6cfefbc76803e9a6f385aef30e69b6ae269`

# Suivi courant — Port PC Uncharted 2

- **Cible active** : Chantier D2 terminé — Décodage natif de `COLLISION_DATA_HAVOK_BG` (`login[9]`) dans `menu-temple.pak`.
- **État validé** :
  - [level_resources.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/game/loading/level_resources.h) & [level_resources.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/game/loading/level_resources.cpp) : ajout de `U2NativeHavokBackgroundCollision` et `u2_native_ReadHavokBackgroundCollision` avec validation stricte des bornes et des pointeurs relogés (`version >= 2`, `payload` à `metadata+0x20`, tableaux `+0x08`, `+0x10`, `+0x28` et sous-tableaux).
  - [package_manager.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.h) & [package_manager.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) : décodage effectif sur `menu-temple.pak` (`decoded=1 version=3 instances=3 shapes=596 static_compound_flags=12 mode_flag=0 flag_34=0 metadata_bytes=3936`, sous-compteurs `140 / 216 / 240`).
  - [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : assertions fonctionnelles ajoutées et vérifiées (**780/780** en natif, **778/778** en hybride).
  - Validation build MSYS2 (`-Wall -Wextra -Werror`) : natif `scratch/run_native_test.ps1 6` (sortie `0`), hybride `scratch/run_test.ps1 6` (`SelfTest` **886**, `full-body` **831**, `EngineTest` **778/778**, `STOPPED_AFTER_TIMEOUT`).
- **Incertitude / limite restante** :
  - Snapshot de métadonnées/compteurs uniquement (pas encore de construction d'un monde physique PC / BVH ni de login moteur complet).
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T18:10:10.861489+00:00

SHA-256: `efa948450218658e50b595fb04071d6f93f2b7720915af9142f48aef02d6f6c1`

# Suivi courant — Port PC Uncharted 2

- **Cible active** : Chantier C9 terminé — Upgrade dictionnaire 2048 & lianes/feuillages haute résolution sur `menu-temple`.
- **État validé** :
  - [texture_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/texture_preview.cpp) : `u2_native_FindDictionaryTextureDescriptor` étendu jusqu'à `2048` px et supportant le layout linéaire BGRA8 (`format == 87`, flags `0x01000000`) des cartes de transparence des lianes ; les 13/13 sous-maillages de `menu-temple` sont désormais `(dictionary-upgraded)` (`Submesh14` `2048x2048`, `Submesh26` `2048x1024`, `283` mipmaps uploadés).
  - [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : assertions ajoutées pour la chaîne `2048x1024` BGRA8 sRGB/linéaire et les bornes.
  - Validation build MSYS2 (`-Wall -Wextra -Werror`) : natif `scratch/run_native_test.ps1 6` (`Presenter: vulkan`, `zero-readback direct texture active`, `Vulkan trilinear mipmaps uploaded=283`, **788/788** assertions, sortie `0`) ; hybride `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`).
  - Preuve visuelle [native-menu-temple-c9.png](preuves_avancement/2026-11-14/native-menu-temple-c9.png) (SHA-256 `723d65ff...`) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html), la galerie unifiée [preuves_avancement.html](preuves_avancement/preuves_avancement.html), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Shaders SPIR-V du viewer et tone-mapping Reinhard ; les grandes feuilles du premier plan droit et les drapeaux du fond relèvent d'autres ressources de scène non encore chargées.
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T18:24:24.145398+00:00

SHA-256: `8f80d9fda169351c5559eec74a19cf002b22bed651a41b559639043181c2aa7b`

# Suivi courant — Port PC Uncharted 2

- **Cible active** : Chantier C10 terminé — Chargement & rendu des grandes feuilles (`title-vine-d.pak`) et des drapeaux tibétains (`temple-cloth-banner-single.pak`) via les placements `SimpleActor` de `menu-temple-ingame10.pak`.
- **État validé** :
  - [geometry_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.h), [geometry_preview.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/render/ngen/geometry_preview.cpp), [package_manager.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.h), [package_manager.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) & [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) : décodage et rendu des **9 placements** réels (`20` instances de maillages d'acteurs, portant la scène Vulkan zéro-readback à **33 maillages**, `46 925` sommets, `59 480` triangles, **715 niveaux de mipmaps**).
  - [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : assertions fonctionnelles ajoutées et vérifiées (**805/805** en natif, **803/803** en hybride).
  - Validation build MSYS2 (`-Wall -Wextra -Werror`) : natif `scratch/run_native_test.ps1 6` (`Presenter: vulkan`, `zero-readback direct texture active`, sortie `0`) ; hybride `scratch/run_test.ps1 6` (`SelfTest` **886**, `full-body` **831**, `EngineTest` **803/803**, `STOPPED_AFTER_TIMEOUT`).
  - Preuve visuelle [native-menu-temple-c10.png](preuves_avancement/2026-11-14/native-menu-temple-c10.png) (SHA-256 `c97ed0e6...`) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html), la galerie unifiée [preuves_avancement.html](preuves_avancement/preuves_avancement.html), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Pose statique sans animation squelettique ni simulation du tissu ; shaders SPIR-V du viewer et tone-mapping Reinhard (zones sombres sur certaines feuilles liées à l'éclairage/normales double-face du viewer).
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T18:35:55.008736+00:00

SHA-256: `44d96f0dd1ed881ce7a70d77fc2d7dc6854ef73f64b350a00fdd6f0a4aa98bbd`

# Suivi courant — Port PC Uncharted 2

- **Cible active** : Chantier C11 terminé — Retournement de normale double-face (`!gl_FrontFacing`) sur les feuillages & bannières `SimpleActor` de `menu-temple`.
- **État validé** :
  - [temple.frag](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/shaders/temple.frag), [vulkan_temple_renderer.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.h), [vulkan_temple_renderer.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/vulkan_temple_renderer.cpp) & [temple_preview.h](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) : pilotage par `pc.flags.z` du retournement de la normale complète sur `!gl_FrontFacing` pour `title-vine-d` et `temple-cloth-banner-single`, SPIR-V régénéré et validé (`spirv-val`), réduisant les pixels noirs mesurés sur les feuilles de `189 476` à `186 544`.
  - [u2_engine_tests.cpp](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/u2_engine_tests.cpp) : assertions fonctionnelles ajoutées et vérifiées (**811/811** en natif, **806/806** en hybride).
  - Validation build MSYS2 (`-Wall -Wextra -Werror`) : natif `scratch/run_native_test.ps1 6` (`Presenter: vulkan`, `zero-readback direct texture active`, sortie `0`) ; hybride `scratch/run_test.ps1 6` (`SelfTest` **886**, `full-body` **831**, `EngineTest` **806/806**, `STOPPED_AFTER_TIMEOUT`).
  - Preuve visuelle [native-menu-temple-c11.png](preuves_avancement/2026-11-14/native-menu-temple-c11.png) (SHA-256 `afc622af...`) inspectée et archivée dans [preuves_avancement.html](preuves_avancement/2026-11-14/preuves_avancement.html), la galerie unifiée [preuves_avancement.html](preuves_avancement/preuves_avancement.html), [provenance.json](preuves_avancement/2026-11-14/provenance.json) et [PREUVES_AVANCEMENT.md](PREUVES_AVANCEMENT.md).
- **Incertitude / limite restante** :
  - Amélioration partielle : les irradiances SH L2 négatives écrêtées à zéro laissent encore des faces avant sombres sur certaines feuilles tant que le modèle d'éclairage/translucidité original n'est pas décodé.
- **Prochaine expérience** :
  - Chantier B2 (persistance des options et branchement de `Continuer / Jouer` vers le chargement de niveau natif).
- **Travail non enregistré** :
  - Aucun (hors fichiers locaux préservés : `.agents/`, `scratch/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, sous-module `gpu/third_party/fsr-vulkan`).

<!-- End of archived handoff -->


---

## 2026-11-14T18:54:21.449289+00:00

SHA-256: `beb3e35f79b03af23f5a68d7dd3c6ceca132250e55f8f8d371735c2fe1d0fcde`

# CURRENT_WORK

- **Cible** : Chantier C12 clôturé (base SH L2 de convolution diffuse `eboot.elf` sur `menu-temple`) ; prochain chantier à définir (translucidité des feuillages `menu-temple` ou suite du rendu/gameplay).
- **État validé** (`dev-native`, après C12) :
  - `preview_depth.h` et `shaders/temple.frag` utilisent la base SH L2 de convolution d'irradiance diffuse récupérée dans `eboot.elf` (`D03C56..D03CFF`, constantes `E5B6A0..E5B6F0`).
  - Suppression des artefacts de feuilles noires sur le feuillage au premier plan (`native-menu-temple-c12.png`).
  - `scratch/build_msys2.ps1` : `Build and deployment successful!`.
  - `scratch/run_native_test.ps1 6` (`BB_NATIVE_CAPTURE_PAGE=ROOT`) : `Presenter: vulkan`, `session meshes=33`, `Vulkan trilinear mipmaps uploaded=715`, `realtime frame=1 gpu-ms=2.59`, `Code de sortie: 0`.
  - `scratch/run_test.ps1 6` (`bb-probe.exe`, exécuté seul) : `SelfTest 886`, `full-body 831`, `EngineTest 809/809` (815/815 côté natif), `STOPPED_AFTER_TIMEOUT`.
- **Preuves** :
  - `docs/preuves_avancement/2026-11-14/native-menu-temple-c12.png` (SHA-256 `af53d00f514e68d47ba5c795c18db74de439fdf5a6a2d319994097d047b73ea4`) intégrée dans `2026-11-14/preuves_avancement.html`, la galerie unifiée (33 captures) et `docs/PREUVES_AVANCEMENT.md`.
- **Incertitude / limite** :
  - La translucidité / diffusion sous-surfacique des feuilles reste non décodée (certaines feuilles rétroéclairées apparaissent jaune crème clair).
- **Prochaine expérience** :
  - Choisir le prochain chantier (ex. décodage du shader/paramètres de translucidité des feuillages dans `eboot.elf`, ou rendu/UI/gameplay suivant).
- **Travail non enregistré** :
  - Fichiers temporaires/non suivis dans `scratch/`, `.agents/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, et sous-module `gpu/third_party/fsr-vulkan` (à préserver).

<!-- End of archived handoff -->


---

## 2026-11-14T19:22:20.918798+00:00

SHA-256: `e1ffb20a3fd69103dca1aab6b2aab9989201b582d0369c74e2177fdee09f208d`

# CURRENT_WORK

- **Cible / branche** : C13, translucidité des feuillages, `dev-native` ; étape d'audit et conservation des paramètres validée, rendu C13 incomplet. Baseline C12 `b8825b7`.
- **Dernier état validé** : snapshots `material_parameters` possédés (1 à 4 float32 finis, bornes/alignements/budgets/publication atomique), 13 assertions ajoutées. Build MSYS2 retour 0 ; natif 6 s `828/828`, Vulkan, sortie 0 ; puis hybride seul 30 s SelfTest 886, full-body 831, `822/822`, `STOPPED_AFTER_TIMEOUT`. Aucun crash, Guest fault ou nouvelle assertion. `git diff --check` propre.
- **Preuves** : [rapport C13](NATIVE_FOLIAGE_TRANSLUCENCY.md), [audit PAK](preuves_avancement/2026-11-14/c13-material-audit.json), [ELF](preuves_avancement/2026-11-14/c13-elf-evidence.txt), [GCN High et réflexion](preuves_avancement/2026-11-14/c13-shader-evidence.txt), [tests](preuves_avancement/2026-11-14/c13-validation.txt). Logs complets `scratch/c13-{build,native,hybrid,hybrid-runtime}.log`.
- **Observation** : `title-vine-d` utilise `color-bump-specular.fx`, sans override trans ; leaf `menu-temple` utilise `leaf-color-bump-specular.fx`, trans `(0.75,0.75,0.75,1)`. ELF C33AE0/C25240/C253FD prouve la table/copie des paramètres. GCN leaf High page0+62150 utilise buffer matériel+32 et un terme directionnel modulé par albedo/propriétés.
- **Incertitude précise** : source runtime du bloc `g_leGameLightDatabase` (96 octets) et bindings des normales/éclairage diffus/AO écran pas encore établis pour le viewer. Ne pas remplacer par `E(-N)` ni par la lumière conventionnelle. Cause des feuilles crème C12 non démontrée. Shaders CPU/GLSL/SPIR-V inchangés ; aucune nouvelle évolution visuelle revendiquée.
- **Prochaine expérience** : observer le draw High réel, capturer de façon bornée ses entrées pixel, son bloc lumineux et ses ressources écran, puis relier leurs producteurs à la scène avant d'implémenter la transmission.
- **Travail à préserver** : `.agents/`, sous-module `gpu/third_party/fsr-vulkan` déjà modifié, tous les anciens temporaires scratch et `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`. Diagnostics C13 supplémentaires non suivis conservés sous scratch ; aucun fichier étranger à inclure au commit.

- **Commit** : non créé ; git add refuse .git/index.lock (Permission denied). Modifications validées conservées sans staging.

<!-- End of archived handoff -->


---

## 2026-11-14T19:33:24.089660+00:00

SHA-256: `6ce8c0a46562813f3432a108c7a4b78b700d6b5f7aa6c921707cfc5bc537c4e2`

# Travail en cours — Chantier C13 (Partie 2) terminé

## État validé
- **Branche** : `dev-native` (sur `d3a82fe`).
- **Chantier C13 — Partie 2** :
  - Capture live `bb-probe.exe` Passe #21 (`g_leGameLightDatabase` `ldb=(89.14 69.86 46.22 1 | 0.06432 -1 0.1766 0)`).
  - Décodage de `has_sun_direction` / `sun_direction[3]` depuis `LIGHT_TABLE_1` (`meta+0x58 + 0x18`) dans `src/u2_engine/game/loading/level_resources.{h,cpp}`.
  - Translucidité arrière-face (`!gl_FrontFacing`) des feuillages dans `vulkan_temple_renderer.h`, `temple_preview.h` et `shaders/temple.frag` pilotée par `g_cTranslucencyColor_fTranslucencyScale` (`pc.flags.w`).
  - Tests unitaires dans `src/u2_engine/u2_engine_tests.cpp` (`menu-temple` + test synthétique `sun_page[192]` et rejet `NaN`).
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **831/831**, `realtime frame=1 gpu-ms=9.15`, capture `native-menu-temple-c13.png` (SHA-256 `FB2647533127022CD966C17363BAC72834115EE37A47DB692D9F0E305554320C`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- La chromaticité solaire utilise la valeur mesurée dans la passe #21 de `bb-probe.exe` et un facteur scalaire de translucidité (teinte RGB complète et termes hémisphériques ciel/sol simplifiés).

## Prochaine expérience
- Choisir le prochain chantier de rendu natif (`C14` : teinte RGB complète / spéculaire / ombres ou autre élément de parité visuelle `menu-temple`).

<!-- End of archived handoff -->


---

## 2026-11-14T19:41:53.298136+00:00

SHA-256: `2ad53fcdb3484ff6a4a18d6362897f1b901b7f242a2b8fdf0282094632169f7c`

# Travail en cours — Chantier C14 terminé

## État validé
- **Branche** : `dev-native` (sur `1a258c7`).
- **Chantier C14** :
  - Passage de `worldPosition` (`temple.vert`) et `cameraPos` (`camera.translated_position` + `sun_scale`) dans les push constants Vulkan (`128` octets, `vulkan_temple_renderer.{h,cpp}`, `temple_preview.h`).
  - Ajout de la composante solaire directionnelle (`0.45 * sunTint * NdotL`) et du spéculaire Blinn-Phong (`0.28 * sunTint * pow(NdotH, 32)`) dans `shaders/temple.frag` avec `LIGHT_TABLE_1` `sun_direction` et la chromaticité solaire chaude de la passe #21.
  - Test unitaire ajouté dans `src/u2_engine/u2_engine_tests.cpp` (`sun_scale=1.f`), tout en préservant les tests SH L2 existants (`sun_scale=0.f`).
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **832/832**, `realtime frame=1 gpu-ms=4.71`, capture `native-menu-temple-c14.png` (SHA-256 `5F3133B248604410287BB18CF5248B62188C3D9DD3F2DAE6E04ED496C21BE690`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Pondération uniforme du soleil/spéculaire sans masquage par `g_tSpecMaskMap` (`-property.tga`) ni ombre portée directionnelle.

## Prochaine expérience
- Choisir le prochain chantier de rendu natif (`C15` : brume atmosphérique / god rays, masquage `g_tSpecMaskMap`, ou `SimpleActor` manquants comme les pigeons).

<!-- End of archived handoff -->


---

## 2026-11-14T19:47:23.738719+00:00

SHA-256: `ff4d846e57940a0d06d20f701b478b6e319da3bcf3121ae0d6496e16a01b4574`

# Travail en cours — Chantier C15 terminé

## État validé
- **Branche** : `dev-native` (sur `ae0f977`).
- **Chantier C15** :
  - Décodage et upgrade dictionnaire de `g_tSpecMaskMap` (`-property.tga`) dans `src/u2_standalone/temple_preview.h` et liaison au `binding=2` Vulkan (`vulkan_temple_renderer.{h,cpp}`, `1078` niveaux de mipmaps uploadés).
  - Mapping des canaux prouvé par le désassemblage GCN (`R=Metallic`, `G=Smoothness`, `B=AO`) appliqué dans `src/u2_standalone/shaders/temple.frag`.
  - Test unitaire ajouté dans `src/u2_engine/u2_engine_tests.cpp` (`g_tSpecMaskMap` sur pic spéculaire).
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **833/833**, `Vulkan trilinear mipmaps uploaded=1078`, `realtime frame=1 gpu-ms=4.46`, capture `native-menu-temple-c15.png` (SHA-256 `5F851B2BD38A852C69F8C32A736B5A668AE027F2D16C51CD8244FCDE8D2F019A`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Pondération viewer Blinn-Phong + AO sur `g_tSpecMaskMap` sans ombre portée directionnelle ni seconde couche `g_tSpecMaskMap2`.

## Prochaine expérience
- Choisir le prochain chantier (`C16` : brume atmosphérique / god rays & bloom, ou `SimpleActor` manquants comme les pigeons).

<!-- End of archived handoff -->


---

## 2026-11-14T19:54:08.949692+00:00

SHA-256: `16e68fbabb37bcfb742af1cc36b097418fab39cceb2ff99dae093d63818c000a`

# Travail en cours — Chantier C16 terminé

## État validé
- **Branche** : `dev-native` (sur `3fdb29e`).
- **Chantier C16** :
  - Ajout dans `src/u2_standalone/shaders/temple.frag` (actif lorsque `pc.cameraPos.w > 0.0`) d'une brume atmosphérique vert-dorée en profondeur et de faisceaux lumineux volumétriques à 8 pas alignés sur `LIGHT_TABLE_1` `sun_direction`.
  - Test unitaire ajouté dans `src/u2_engine/u2_engine_tests.cpp`.
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **834/834**, `realtime frame=1 gpu-ms=6.05`, capture `native-menu-temple-c16.png` (SHA-256 `D150A8BB7E1B3E0232F1DC8397B13414A8FA47570AAEFD337F458FE1C2CD4151`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Faisceaux volumétriques analytiques et brume de profondeur côté viewer sans décodage des billboards `fx-menu-godray-*` ni post-traitement bloom complet.

## Prochaine expérience
- Choisir le prochain chantier (`C17` : acteurs manquants `SimpleActor` / pigeons, ombres portées directionnelles, ou suite UI / audio).

<!-- End of archived handoff -->


---

## 2026-11-14T20:02:13.040506+00:00

SHA-256: `9d2d5c0fd3a275a8b07010e67b148815f3764bdedb868136ba1a70d991a841ab`

# Travail en cours — Chantier C17 terminé

## État validé
- **Branche** : `dev-native` (sur `e89c3bb`).
- **Chantier C17** :
  - Passe d'ombre directionnelle Vulkan `2048×2048` (`shadow.vert`, `shadow.frag`, `vulkan_temple_renderer.cpp`) + UBO `lightViewProj` (`binding=4`) aligné sur `LIGHT_TABLE_1` `sun_direction`.
  - Filtrage PCF 3×3 dans `temple.frag` (`binding=3` `g_tShadowMap`) modulant diffus solaire, spéculaire et translucidité.
  - Test unitaire d'occlusion ajouté dans `src/u2_engine/u2_engine_tests.cpp`.
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **835/835**, `realtime frame=1 gpu-ms=3.39`, capture `native-menu-temple-c17.png` (SHA-256 `C5D879C857B50B90964224AE39FA1990EF90C07F2DA7B1D68303F40CC8928815`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Cascade orthographique unique `2048×2048` sans cascades CSM ni occlusion des faisceaux volumétriques par la shadow map.

## Prochaine expérience
- Choisir le prochain chantier (`C18` : acteurs manquants `SimpleActor` / pigeons, post-traitement bloom/tonemapping filmique, ou suite UI / audio).

<!-- End of archived handoff -->


---

## 2026-11-14T20:12:20.576973+00:00

SHA-256: `5ff726afa4d63411c298dd366d084467eca17d0e8c2a6786088d885790d18e4d`

# Travail en cours — Chantier C18 terminé

## État validé
- **Branche** : `dev-native` (sur `893095d`).
- **Chantier C18** :
  - `shadowUbo` (`binding=4`, `lightViewProj`) exposé au fragment shader (`VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT` dans `vulkan_temple_renderer.cpp`).
  - Ray-marching volumétrique à 16 pas avec dither *Interleaved Gradient Noise* sur `gl_FragCoord.xy` dans `temple.frag`, échantillonnant `g_tShadowMap` à chaque pas avec phase Mie vers l'avant et atténuation exponentielle.
  - Test unitaire d'occlusion volumétrique ajouté dans `src/u2_engine/u2_engine_tests.cpp`.
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **836/836**, `realtime frame=1 gpu-ms=2.95` (capture `native-menu-temple-c18.png`, SHA-256 `56B59BCD4D85FDC505D7DE95B1BF75FF3D9792A2C8EE50CBB98CBF85AAD25DB6`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Ray-marching fragment pleine résolution sur shadow map unique `2048×2048` sans passe volumétrique demi-résolution ni post-traitement HDR bloom + tone mapping filmique.

## Prochaine expérience
- Choisir le prochain chantier (`C19` : post-traitement HDR bloom + tone mapping filmique, acteurs animés `SimpleActor` / pigeons, ou audio `LibAtrac9` + SDL3).

<!-- End of archived handoff -->


---

## 2026-11-14T20:23:23.742719+00:00

SHA-256: `3fe8808fe748e82d699bceabcc50f82e7dc02e414b9840a0fbd7548b68015da4`

# Travail en cours — Chantier C19 terminé

## État validé
- **Branche** : `dev-native` (sur `2240bc6`).
- **Chantier C19** :
  - Passe 3D migrée vers une cible HDR `VK_FORMAT_R16G16B16A16_SFLOAT` dans `vulkan_temple_renderer.cpp` (`temple.frag` émet du linéaire HDR quand `sun_scale > 0`).
  - Bloom multi-niveaux dual-filter (`960×540`, `480×270`, `240×135`) via `post.vert` et `bloom.frag` (bright-pass soft-knee `0.65`, tente 9-tap, upsample additif).
  - Tone mapping filmique Uncharted 2 Hable (`exposure=2.05`, `bloom_intensity=0.28`) + encodage sRGB dans `post.frag`.
  - Test unitaire de halo HDR ajouté dans `src/u2_engine/u2_engine_tests.cpp`.
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **837/837**, `realtime frame=1 gpu-ms=2.24` (capture `native-menu-temple-c19.png`, SHA-256 `45283DF54D447F22B597F0AB6AD5BB3700238A335CB0F3FE02192B2F0E39E7EE`) / `2.28` (post-fix), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Exposition statique (`2.05`) et seuil bloom fixe (`0.65`) sans adaptation automatique par histogramme de luminance.

## Prochaine expérience
- Choisir le prochain chantier (`C20` : acteurs animés `SimpleActor` / pigeons + caméra vivante dans `menu-temple`, ou audio `LibAtrac9` + SDL3).

<!-- End of archived handoff -->


---

## 2026-11-14T21:01:39.801772+00:00

SHA-256: `0899b1c1f777af0b64a6092495593dde29b572d06ec10b813e3b3e909e7e0b58`

# Travail en cours — Chantier C20 terminé

## État validé
- **Branche** : `dev-native` (sur `d35e613`).
- **Chantier C20** :
  - Évaluateur SH L2 (`evalShIrradiance`) ajouté dans `temple.frag` pour la réflexion spéculaire d'environnement IBL (Fresnel Schlick + `smoothness`/`metallic`/`ao`) même dans les zones ombragées.
  - Rebond indirect dans l'ombre (`mix(0.28, 1.0, shadow)`) et lumière d'appoint avant-gauche du temple (`fillDot`) actifs lorsque `sun_scale > 0`.
  - Test unitaire IBL en ombre ajouté dans `src/u2_engine/u2_engine_tests.cpp`.
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **838/838**, `realtime frame=1 gpu-ms=2.52` (capture `native-menu-temple-c20.png`, SHA-256 `371FEA489AFC54841F2EAE237BA8FDE32B4CDD2E2AFC0B11B42EA945EF61514D`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Les incrustations turquoise/corail et la clé dorée sur le haut du bras restent encore atténuées par rapport à la référence (`blend-color-bump-specular.fx` couches secondaires / paramètres de teinte et lumières locales à décoder).

## Prochaine expérience
- Choisir le prochain chantier (`C21` : décodage des couches secondaires `blend-color-bump-specular.fx` / joyaux de la statue, acteurs animés `SimpleActor` / pigeons, ou audio `LibAtrac9` + SDL3).

<!-- End of archived handoff -->


---

## 2026-11-14T21:27:21.826444+00:00

SHA-256: `6a3c9a73656b49741f6f95d8a376a7c5d78b7360cf341c799e84c1f2ea4dbfee`

# Travail en cours — Chantier C21 terminé

## État validé
- **Branche** : `dev-native` (sur `2b2c06c`).
- **Chantier C21** :
  - Décodage et upgrade dictionnaire (`chunk-21-tstrm`) de `g_tColorMap2`, `g_tSpecMaskMap2`, `g_tBlendMap`, `g_fBlendSoftness_fBlendOffset` et `g_fBlendUvScale` dans `src/u2_standalone/temple_preview.h` et `src/u2_standalone/vulkan_temple_renderer.h`.
  - Liaison des 3 samplers secondaires (`binding=5..7`) et d'un UBO `BlendUniform` (`binding=8`) dans `src/u2_standalone/vulkan_temple_renderer.cpp` + mélange couche 1 / couche 2 dans `src/u2_standalone/shaders/temple.frag`.
  - La statue retrouve son bronze doré et ses joyaux turquoise/corail ainsi que les fresques rouges murales ; test unitaire de mélange multi-couches ajouté dans `src/u2_engine/u2_engine_tests.cpp`.
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **839/839**, `realtime frame=1 gpu-ms=4.70` (capture `native-menu-temple-c21.png`, SHA-256 `722B40E2C2611C38B5326230B77733B2B3EA704F8D45F95012F345A269F61F45`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Acteurs animés `SimpleActor` (pigeons) et lumières locales ponctuelles/spot du niveau non encore décodés.

## Prochaine expérience
- Choisir le prochain chantier (`C22` : acteurs animés `SimpleActor` / pigeons, lumières locales du niveau, ou audio `LibAtrac9` + SDL3).

<!-- End of archived handoff -->


---

## 2026-11-14T21:49:00.020517+00:00

SHA-256: `c704ea5625ed61b2a08706bad2259ad7d35bf53f8dc01c9c7b2242e817481f08`

# Travail en cours — Chantier C22 terminé

## État validé
- **Branche** : `dev-native` (sur `c350018`).
- **Chantier C22** :
  - Décompilation `spirv-cross` des shaders PS4 réels de `menu-temple` (`0x000000006d84e189` matériau `blend-color-bump-specular.fx`, `0x00000000ecd20bdd` rayons volumétriques, `0x000000003371ae8d` post-process).
  - Traduction des formules PBR exactes dans `src/u2_standalone/shaders/temple.frag` : diffus `(1.0 - 0.9 * metallic) * (1.0 - 0.5 * fresnel5 * smoothness)`, spéculaire `mix(0.85 * sqrt(smoothness) * fresnel5 + 0.15, 5.0 * albedo, metallic)`, Blinn-Phong normalisé `1024 * smoothness²` (`0.0397887 * shininess + 0.3183096`), énergie `ao * (0.5 + smoothness)`, et canal `.g` pour `g_tBlendMap`.
  - Ajout de la saturation luma (`0.2125, 0.7154, 0.0721`, `1.12`) et d'une vignette douce dans `src/u2_standalone/shaders/post.frag`.
- **Validation** :
  - `scratch/run_native_test.ps1 6` : `EngineTest` **839/839**, `realtime frame=1 gpu-ms=5.75` (capture `native-menu-temple-c22.png`), sortie **0**.
  - `scratch/run_test.ps1 6` (`bb-probe.exe` seul) : `SelfTest` **886**, `full-body` **831**, `EngineTest` **825/825**, `STOPPED_AFTER_TIMEOUT` sans crash ni Guest fault.

## Limites connues
- Acteurs animés `SimpleActor` (pigeons sur la statue) et LUT 3D de color grading (`sampler3D`) non encore décodés en natif.

## Prochaine expérience
- Choisir le prochain chantier (`C23` : pigeons `SimpleActor` sur la statue, LUT 3D / lumières locales, ou audio `LibAtrac9` + SDL3).

<!-- End of archived handoff -->


---

## 2026-11-14T22:02:08.100852+00:00

SHA-256: `c4c0b8e94df09c02056d377ebbb44470fc6f92364361376481c53db587e25905`

# Travail en cours — Chantier C23 terminé

- Branche : dev-native ; base f9722564c056463816981b57df12173545df641e, modifications C23 validées.
- Cible : recherche LUT dans bin/core, contraste sombre menu-temple.
- Résultat : index PSARC sans LUT de niveau ; dix LUT photo-mode dans core. Pipeline C++ conservé ; seuls temple.frag/post.frag modifiés côté rendu (rebond/fill, fog ombré, pied filmique/vignette).
- Validation : build réussi ; natif 6 s, EngineTest 839/839, sortie 0 ; hybride 30 s, SelfTest 886, full-body 831, EngineTest 825/825, STOPPED_AFTER_TIMEOUT. Aucun crash/Guest fault observé. Diff vérifié.
- Preuves : [rapport](NATIVE_TEMPLE_C23_CONTRAST.md), [galerie C23](preuves_avancement/2026-11-14/preuves_avancement.html#c23), [index PSARC](preuves_avancement/2026-11-14/c23-psarc-index.json).
- Limite : convention du viewer ; index seuls, contenu PAK imbriqué non inspecté. Titre présent malgré ROOT demandé. Bronze/turquoise préservés visuellement.
- Prochaine expérience éventuelle : prouver une référence de grading et son format dans les données de niveau avant sampler3D.
- À préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/ et fichiers non suivis préexistants (temple-samplers-capture.txt, build_unified_html.py, codex_c23.txt). Journaux C23 et copie du last_run précédent dans scratch/. Ne pas les inclure au commit ciblé, hormis le script reproductible c23_psarc_index.py.

<!-- End of archived handoff -->


---

## 2026-11-14T22:18:22.814123+00:00

SHA-256: `c63c9559d28024eb65f1ed752ce504a3ed5fcf6184dc9cc565dae91a1a7a24b5`

# Travail en cours — Chantier C24 terminé

- Branche : dev-native ; base d4a120c, modifications C24 validées.
- Cible : renforcement des faisceaux volumétriques et de l'exposition/pied sombre HDR sur `menu-temple`.
- Résultat : `temple.frag` (ray-marching 24 pas, Mie, atténuation `0.022`, gain `0.48`, `pathScale <= 1.45`) et `post.frag` (`exposure * 1.10`, dark toe `0.70..1.0` sous `sun_scale > 0`).
- Validation : `git diff --check` OK ; build MSYS2 OK ; natif 6 s (`EngineTest` 831 full-body + 839/839, `gpu-ms=7.43`, sortie 0) ; hybride 6 s (`SelfTest` 886, `full-body` 831, `EngineTest` 825/825, `STOPPED_AFTER_TIMEOUT`). Aucun crash ni Guest fault.
- Preuves : `docs/preuves_avancement/2026-11-14/native-menu-temple-c24.png` (SHA-256 `56223064c84056249400248e281fd55f793cc70269e2f09c272b909f218614ba`), [galerie C24](preuves_avancement/2026-11-14/preuves_avancement.html#c24), [provenance](preuves_avancement/2026-11-14/provenance.json).
- Limite : convention du viewer ; comparé à `reference-titre-hybride-2026-11-11.png`, les rayons directionnels descendant du plafond et le contraste global restent nettement plus doux que sur la référence hybride.
- Prochaine expérience éventuelle : ajuster la géométrie/direction des rayons du plafond et la source lumineuse principale en natif pour se rapprocher de la référence hybride, ou poursuivre les chantiers natifs.
- À préserver : sous-module `gpu/third_party/fsr-vulkan` modifié, `.agents/` et fichiers non suivis préexistants (`temple-samplers-capture.txt`, `build_unified_html.py`).

<!-- End of archived handoff -->


---

## 2026-11-14T22:28:03.419825+00:00

SHA-256: `ae025cb6acba1330ae23bea459b5f85bbafe7b5cdd3523562af631d9c66aa66f`

# Travail en cours — C25 etape 1

- Branche : dev-native ; aucun commit demande pour C25.
- Cible : decodage natif des six sun_params de LIGHT_TABLE_1 et diagnostic scene_radius.
- Etat valide : build MSYS2 ; natif 6 s (843/843, sortie 0) ; hybride 30 s (SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT). Aucun crash, Guest fault ou echec d'assertion observe ; git diff --check OK.
- Preuves et observations : [rapport C25](NATIVE_TEMPLE_LIGHTING.md), scratch/c25-native-test.log, scratch/c25-hybrid-test.log, scratch/c25-hybrid-runtime.log. Scene temple : centre (-82.1105,28.5196,-22.023), rayon 20.7806.
- Limite : semantique des six floats inconnue ; aucun changement visuel ni shader modifie.
- Prochaine experience : examiner les lecteurs ELF utiles avant toute interpretation des parametres et du rayon dans le rendu.
- Travail non enregistre : C25 (lecteur, structure, tests, logs et suivi). Preserver le sous-module gpu/third_party/fsr-vulkan modifie, .agents/ et les fichiers non suivis preexistants ; scratch/codex_c25.txt appartient a l'utilisateur. Journal precedent conserve dans scratch/c25-pre-test-last_run.log.
<!-- End of archived handoff -->


---

## 2026-11-14T22:43:26.954396+00:00

SHA-256: `ff7c0ec25be69d42d4343115059c7b09bd573570fbad7bb523e463be0e685408`

# Travail en cours — Chantier C25 terminé

- Branche : dev-native ; base 1b271fe (C25 étape 1), modifications C25 étape 2 validées.
- Cible : diagnostic `LIGHT_TABLE_1`/`scene_radius` et ajustement ombres/ray-marching `temple.frag` sur `menu-temple`.
- Résultat : `temple.frag` (`mix(0.08, 1.0, shadow)`, `0.08 * fillDot`, `heightMask` `0.30..1.0`, atténuation `0.018`, gain `0.62`, Mie `2.10`). Preuve que `scene_radius=20.7806` (<24) et `sun_dir.y=-0.9827` est bloqué par le toit du temple dans la shadow map orthographique.
- Validation : build MSYS2 OK ; natif 6 s (`EngineTest` 831 full-body + 843/843, `gpu-ms=2.73`, sortie 0) ; hybride 6 s (`SelfTest` 886, `full-body` 831, `EngineTest` 829/829, `STOPPED_AFTER_TIMEOUT`). Aucun crash ni Guest fault ; `git diff --check` OK.
- Preuves : `docs/preuves_avancement/2026-11-14/native-menu-temple-c25.png` (SHA-256 `1b4650151a05e2aa65e1fe1e95da8bdab6bc34e8382cdebc97de59abfcf519df`), [galerie C25](preuves_avancement/2026-11-14/preuves_avancement.html#c25), [provenance](preuves_avancement/2026-11-14/provenance.json).
- Limite : les god rays directionnels du plafond nécessitent la passe volumétrique dédiée (`0xecd20bdd`) ou le décodage des paramètres de volume/lumières dans le moteur, pas la seule shadow map orthographique du soleil.
- Prochaine expérience éventuelle : décoder `SimpleActor` (pigeons), tracer `meta+0x58` (`sun_params`) / `0xecd20bdd`, ou avancer hors écran titre (`PAGE_ROOT_MAIN` / moteur `Dc*`).
- À préserver : sous-module `gpu/third_party/fsr-vulkan` modifié, `.agents/` et fichiers non suivis préexistants (`temple-samplers-capture.txt`, `build_unified_html.py`).

<!-- End of archived handoff -->


---

## 2026-11-14T22:55:50.646695+00:00

SHA-256: `9e1c6644f2732a9c63c08887a47a812636f99630828fce9585733dec1279bf8b`

# Travail en cours — C26 terminé (audit)

- Branche : dev-native ; HEAD f7f0088cad50dbbde1e54ffc77096bb6d48cb419. Aucun commit autorisé/effectué.
- Cible : volumes 0xecd20bdd dans GEOMETRY_1/EFFECT_TABLE de menu-temple et lecteur sun_params.
- Résultat : 13 meshes et matériaux référencés (11 blend surface, 1 leaf, 1 color), aucun volume identifié ni filtre par nom. 3 effets/13 entrées/188 noms de techniques et paramètres ; liaison shader/draw non décodée. Aucun changement persistant du code ou du rendu.
- Dernière validation : build MSYS2 restauré OK ; hybride 30 s SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT ; natif 6 s full-body 831 et EngineTest 843/843, sortie 0 ; aucun crash/Guest fault/nouvelle assertion observé ; diff --check OK.
- Preuves : [rapport C26](C26_MENU_TEMPLE_VOLUMES_AUDIT.md), [inventaire complet](../scratch/c26-menu-temple-inventory.txt), journaux scratch/c26-*.log et patch diagnostic scratch/c26-diagnostic.patch.
- Limite : aucune corrélation volume/pak pour 0xecd20bdd ; six sun_params lus/logués/testés mais sémantique et lecteur ELF original inconnus. D01020/lightenv-mgr.cpp reste une piste, pas une preuve.
- Prochaine expérience : capturer un draw hybride 0xecd20bdd (buffers/index, textures, constantes, état de blend), remonter son propriétaire ; suivre séparément le lecteur ELF du soleil.
- à préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/ et tous les fichiers non suivis préexistants ; shader scratch/c26_ecd20bdd.glsl, scratch/codex_c26.txt. Documentation C26 et preuves non committées. Rendu C25 inchangé.

<!-- End of archived handoff -->


---

## 2026-11-14T23:08:50.103095+00:00

SHA-256: `00eb1e6a5c6003ef9281d98d1e031f773e8e57be145fdaa2a67f391250189e3d`

# Travail en cours — C27 capture terminée

- Branche : dev-native ; HEAD observé f1b2cbfe31b7ebc476f64a288b1b55b04fd53028. Aucun commit autorisé/effectué.
- Cible : capture bornée PS 0xecd20bdd dans bb-probe ; instrumentation temporaire intégralement retirée, source restaurée byte à byte et recompilée.
- Résultat : cinq draws, VS 0xe1b17168, indexés, 6 indices/1 instance, TriangleList, blend One/OneMinusSrcAlpha/Add, depth LessEqual sans écriture. Flatbuf VS/PS et user data capturés, deux images et samplers. Les trois variantes VS lisent les positions en storage buffers via gl_VertexID.
- Validation finale : build nettoyé recompilé/déployé ; hybride 18 s SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT, aucun crash/Guest fault/nouvelle assertion observé ; diff --check OK. À 6 s : timeout observé mais lignes de tests absentes, validation fonctionnelle à cette durée non établie. Aucun changement natif/viewer.
- Preuves : [rapport C27](C27_ECD20BDD_TRACE.md), [trace](../scratch/c27_ecd20bdd_trace.log), [VS](../scratch/c27_vs.glsl), journaux scratch/c27-*.log, [intégrité](../scratch/c27-sha256.txt).
- Limites : taskkill du runner refusé, processus survivants arrêtés via PowerShell ; durée exacte du premier draw non établie. Aucun contenu de buffers/index ni propriétaire mesh/pak identifié ; variante VS exacte inconnue. Voir rapport pour tentatives intermédiaires et retour PowerShell de build.
- Prochaine expérience : buffers VS/index bornés pour ce couple de shaders, contrôle fiable du processus, corrélation GEOMETRY_1.
- À préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/ et tous les fichiers non suivis préexistants ; preuves C25/C26 et C27. Aucun changement persistant dans gpu/. CURRENT_WORK C26 intégralement archivé par rotate_current_work.py.

<!-- End of archived handoff -->


---

## 2026-11-14T23:17:30.659347+00:00

SHA-256: `8a4882d645c01b904da61c9f3bf9b37291138c9edf27a32877cf000a90578b67`

# Travail en cours — C28 capture terminée

- Branche : dev-native ; HEAD da0d4454a2b6485fad7172a3dea9c95bd2be1336. Aucun commit autorisé/effectué.
- Cible : cinq draws PS 0xecd20bdd, géométrie et fs_img1 capturés ; instrumentation temporaire retirée, source restaurée byte à byte et recompilée.
- Résultat : cinq quads, indices uint16 0,1,2,0,2,3 ; vingt couples distincts (draw, index), quatre sommets par draw, positions float3, couleurs half4 et UV half2 lisibles ; VS flat[32..51] capturés. fs_img1 : 65 536 octets BC1 bruts, tiling 13.
- Correction prouvée : V# dans FlatUserData[16..27] via ressources VS guest 0..2, et non les registres UserData[0..11].
- Validation finale : build nettoyé compilé/déployé ; hybride 18 s SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT ; aucun crash/Guest fault/nouvelle assertion observé ; diff --check OK. Aucun changement natif/viewer.
- Preuves : [rapport C28](C28_ECD20BDD_GEOMETRY.md), [capture](../scratch/c28_quads.log), [BC1 brut](../scratch/c28_img1_bc1.bin), [intégrité](../scratch/c28-sha256.json), journaux scratch/c28-*.log.
- Limites : runner laisse survivre bb-probe ; capture constatée environ 46 s après lancement, hors des 18 s nominales, survivants nettoyés via PowerShell. Texture non désentrelacée/décodée, propriétaire mesh/pak et GEOMETRY_1 non établis.
- Prochaine expérience : résoudre le tiling BC1 et corréler les cellules UV de largeur 1/8 avec les assets candidats.
- À préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/ et fichiers non suivis préexistants ; preuves C25–C28. Aucun changement persistant dans gpu/. CURRENT_WORK C27 archivé intégralement par rotate_current_work.py.

<!-- End of archived handoff -->


---

## 2026-11-14T23:28:29.840828+00:00

SHA-256: `95e0d205dd9b8521fde530ec6cf25cc7f3c8fe130ec0bb3310bad9bb0985ab6d`

# Travail en cours — C29 inventaire terminé

- Branche : dev-native ; HEAD bf891a92bbbdb4d7cc9c37c4b6bc7f992bbe13bc. Aucun commit autorisé/effectué.
- Cible : inventaire borné depuis le premier PS 0xecd20bdd jusqu'au Flip suivant (max 1500 draws), dans bb-probe.
- Résultat : frame guest 827, 34 draws, 20 couples VS/PS (9 VS, 19 PS) ; six couples blend0_enable=1/depth_write=0, 17 draws. Tous les PS étaient déjà dans le cache. Source rasterizer restauré octet pour octet puis recompilé.
- Validation finale : build/déploiement réussis ; hybride 18 s, SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT ; aucun crash/Guest fault/nouvelle assertion observé ; git diff --check OK. Aucun changement natif/viewer.
- Preuves : [rapport C29](C29_MENU_FRAME_SHADERS.md), [inventaire](../scratch/c29_frame_shaders.log), [cache](../scratch/c29-cache-matches.json), [intégrité](../scratch/c29-sha256.json), journaux scratch/c29-*.log. [C28](C28_ECD20BDD_GEOMETRY.md) reste disponible pour la géométrie/BC1.
- Limites : capture du suffixe de frame, déclencheur inclus ; draws précédents absents. Runner 18 s laissant survivre bb-probe : capture vers 32 s après lancement ; survivants instrumenté et final nettoyés via PowerShell. Rôle des shaders non établi.
- Prochaine expérience : capturer ressources/constantes d'un autre couple blend activé/depth_write=0 avant attribution à un effet.
- À préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/ et fichiers non suivis préexistants, preuves C25–C29. Aucun changement persistant dans gpu/. Suivi C28 archivé intégralement via rotate_current_work.py avant remplacement.

<!-- End of archived handoff -->


---

## 2026-11-14T23:39:42.997339+00:00

SHA-256: `9c445488783584b4dc83481b31c6c27e2f2379ab7c53d3d582510d63d863c062`

# Travail en cours — C31 inventaire complet terminé

- Branche : dev-native ; HEAD f428c7f2d67f2923f1a6a3a7cfb2d15aee64ce68. Aucun commit autorisé/effectué.
- Cible : inventaire menu-temple complet Flip → Flip après la première observation du PS 0xecd20bdd dans bb-probe.
- Dernier état validé : Flip 828 → 829, 142 draws, 41 clés ; aucun appel indirect, plafond 4000 non atteint. Premier shader cible à l’ordre 109 ; 3 couples blend0_enable=1/depth_write=0 apparaissent avant lui. Rasterizer restauré octet pour octet et effectivement recompilé.
- Tests : builds diagnostic/final et hybride 18 s ; SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT ; aucun crash/Guest fault/nouvelle assertion détecté ; git diff --check OK. Survivants bb-probe nettoyés. Aucun changement natif/viewer.
- Preuves : [rapport C31](C31_FULL_FRAME_SHADERS.md), [inventaire](../scratch/c31_full_frame_shaders.log), [intégrité](../scratch/c31-sha256.json), journaux scratch/c31-*.log. [C29](C29_MENU_FRAME_SHADERS.md) : suffixe de frame seulement.
- Limites : une frame ; agrégats sans trace individuelle ; rôles visuels non établis. Capture obtenue sur le processus survivant au runner 18 s.
- Prochaine expérience : ressources/constantes d’un couple blend/profondeur avant 0xecd20bdd, sans attribution d’effet préalable.
- À préserver : sous-module gpu/third_party/fsr-vulkan modifié, .agents/ et fichiers non suivis préexistants, preuves C25–C31. Aucun changement persistant dans gpu/. Suivi précédent à archiver intégralement par rotate_current_work.py.

<!-- End of archived handoff -->


---

## 2026-11-14T23:55:05.714711+00:00

SHA-256: `ae756741aab8a70c0fd35b5ce7290d1a77b7260091cd8aa0c9f48eba9de6b54e`

# Travail en cours — C33 étape 1 terminée

- Branche : dev-native ; HEAD 98aa945a4560810b3702189dcfbd338d8b091a10. Aucun commit effectué ou autorisé.
- Cible : 24 draws god rays VS 0x20e80630 / PS 0x1316fb95 dans bb-probe, Flip 828 → 829.
- Dernier état validé : draws 84..107, 96 sommets, 144 indices ; constantes VS [36..85] et PS [42..59] identiques entre draws ; trois T# capturés. fs_img1 mip0 BC1 sRGB 128×128 : 8192 octets bruts tuilés, 6538 non nuls. Capture après le timeout nominal du runner 18 s ; survivant nettoyé.
- Preuves : [rapport C33](C33_1316FB95_GODRAYS_TRACE.md), [trace](../scratch/c33_godrays.log), [dump](../scratch/c33_img1.bin), [analyse](../scratch/c33-analysis.json), [intégrité](../scratch/c33-sha256.json), journaux scratch/c33-*.log.
- Tests : builds diagnostic/final réussis ; final 6 s trop court pour les autotests, complément 18 s : SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT ; aucun crash/fault/assertion détecté. Source restaurée octet pour octet depuis sauvegarde (git checkout refusé : index.lock inaccessible), rebuild effectué, diff gpu/src vide hors sous-module préexistant ; diff --check OK.
- Incertitude : contenu visuel de la texture non décodé ; nombre de faisceaux logiques/propriétaire PAK non établis. 24 quads distincts avec huit grands et seize étroits ; pas de matrice variant par instance.
- Prochaine expérience : désentrelacer/décoder fs_img1 selon tiling 13, puis corréler les assets et préparer la reproduction des quads ; aucune évolution visuelle native à cette étape.
- À préserver : gpu/third_party/fsr-vulkan modifié, .agents/, temple-samplers-capture.txt, scratch/build_unified_html.py et tous les fichiers préexistants. Aucun changement persistant dans gpu/ ou src/. Preuves C33 non commitées dans docs/ et scratch/.

<!-- End of archived handoff -->


---

## 2026-11-15T00:06:15.307921+00:00

SHA-256: `ea0ff3e35c836b715bcba4cd7be8974127ad68066d6600242ccf2272cd633ad1`

# Travail en cours — C33 étape 2 validée

- Cible/branche : renderer Vulkan natif, 24 quads VS 0x20e80630 / PS 0x1316fb95 ; dev-native, HEAD observé 49d944e137435992eef1c40ae1e28076eaf2b8b7 + changements non commités. Aucun commit créé.
- État validé : 96 sommets / 144 indices capturés, masque BC1 Thin1DThin décodé en sRGB 128×128, passe additive HDR avant bloom avec soft-depth. Ancien shaftAccum retiré, brouillard conservé. Faisceaux du plafond visibles dans le framebuffer réel inspecté.
- Preuves : [rapport étape 2](C33_NATIVE_GODRAYS.md), [galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c33), [provenance](preuves_avancement/2026-11-15/provenance.json), [trace étape 1](C33_1316FB95_GODRAYS_TRACE.md). Logs scratch/c33-step2-*-final*.log. Build natif SHA-256 16437f0f597eae6d54560f505ab1ba84c86c28c3bd69788364965b4d7e9a7020.
- Tests : diff --check et build MSYS2 réussis ; natif full-body 831, 844/844 assertions, sortie 0, Vulkan réel, aucune erreur/alerte de validation avec couche Khronos et synchronisation demandée. Hybride 6 s avant autotests ; complément 18 s : SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT sans crash/fault ; résidu nettoyé.
- Limites : fs_img0 BC4 non capturée, remplacée par bruit procédural triplanaire doux ; phase de la capture figée ; conventions viewer conservées. Galerie : PNG C33 et C25 embarqués et vérifiés octet pour octet ; tentative Edge headless sans fichier produit, aucune inspection navigateur revendiquée.
- Prochaine expérience : capture bornée de fs_img0, preuve du swizzle puis remplacement du bruit ; comparaison avec hybride à caméra/phase corrélées.
- Travail non enregistré à préserver : renderer/données/shaders godrays et temple.frag dans src/u2_standalone/, tests C33 src/u2_engine/u2_engine_tests.cpp, scratch/build_msys2.ps1 et générateurs C33, rapport/galerie/index et journaux de cette étape. Aucun changement source dans gpu/.
- Préexistants préservés : gpu/third_party/fsr-vulkan modifié, .agents/, docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt, scratch/build_unified_html.py et autres scratch préexistants. Ne pas committer.

<!-- End of archived handoff -->


---

## 2026-11-15T00:15:36.669199+00:00

SHA-256: `43640340da8844353f2c6d9456f65d7bee00a3ef0cda1b9687ee77312ca6de47`

# Travail en cours — C34 étape 1 validée

- Cible/branche : capture fs_img0 PS 0x1316fb95, draw 0, frame 828 (Flip 828 → 829) ; dev-native, HEAD c697012a04baa38c719c2fd77cf34284dfbb5b2b. Aucun commit créé.
- État validé : mip0 brut BC4 UNORM 512×512 Thin1DThin, 131072 octets ; T# complet capturé, dst_sel=(R,R,R,1), lecture shader .y prouvée. PNG inspecté : bruit nuageux non uniforme, min/max 33/223, moyenne 125,13997.
- Preuves : [rapport C34](C34_FS_IMG0_NOISE.md), [trace](../scratch/c34_img0.log), [dump](../scratch/c34_img0.bin), [asset décodé](../scratch/c34_img0_decoded.png), [SHA](../scratch/c34-sha256.json). C33 natif reste décrit dans [C33_NATIVE_GODRAYS.md](C33_NATIVE_GODRAYS.md).
- Tests : instrumentation retirée, rasterizer restauré octet pour octet ; rebuild final effectué, succès des liens/déploiement (code PowerShell 1 documenté). Final 6 s avant autotests puis 18 s : SelfTest 886, full-body 831, EngineTest 829/829, STOPPED_AFTER_TIMEOUT, aucun crash/fault/nouvelle assertion ; bb-probe nettoyé. Diff --check OK ; diff gpu/ src/ hors sous-module vide.
- Limites : asset décodé, aucun nouveau framebuffer ni changement du rendu natif ; seul mip0 capturé. Capture obtenue après les 18 s nominales du runner, processus survivant arrêté ensuite.
- Prochaine expérience : intégrer le bruit BC4 capturé et le swizzle au natif, puis comparer des framebuffers à caméra/phase corrélées (étape séparée).
- Travail non enregistré : rapport C34 et artefacts scratch/c34*, archivage du suivi ; conserver les preuves C25–C33. Ancien suivi C33 intégral archivé dans WORK_LOG.md par rotation.
- Préexistants à préserver : gpu/third_party/fsr-vulkan modifié, .agents/, docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt, scratch/build_unified_html.py et autres scratch. Aucun commit demandé/autorisé pour cette étape.

<!-- End of archived handoff -->


---

## 2026-11-15T00:41:08.748713+00:00

SHA-256: `943b87f8365a74c834b5103984a80345fbc52dd86e79e79533eba5d3b98210f3`

# Travail en cours — C34 étape 2 validée

- Cible/branche : fs_img0 native et phase VS[36] ; dev-native, HEAD b29d6de6dc2b6fa8e2b59f512523b21b4753c581 + modifications non commitées. Aucun commit créé.
- État validé : vraie texture BC4 capturée désentrelacée vers R8 512×512, sampler REPEAT/LINEAR, six lectures triplanaires ; référence 12.5066671 et animation optionnelle BB_NATIVE_GODRAYS_ANIMATE=1.
- Preuves : [rapport](C34_NATIVE_FS_IMG0.md), [PNG réel](preuves_avancement/2026-11-15/native-menu-temple-c34-img0.png), [galerie C34/C33/C25](preuves_avancement/2026-11-15/preuves_avancement.html#c34), [provenance](preuves_avancement/2026-11-15/provenance.json). Pixels BMP/PNG décodés identiques et PNG inspecté ; images antérieures conservées.
- Tests : diff --check OK ; build/liens/déploiement réussis (PowerShell 1 connu, SHA natif compilé/déployé égal) ; hybride 6 s avant autotests puis 18 s SelfTest 886, full-body 831, EngineTest 831/831, timeout attendu ; natif 848/848, sortie 0, aucune erreur de validation Vulkan ; animation viewer jusqu'à frame 95, sortie 0. Logs scratch/c34-step2-*.
- Limites : mip0 seul, quantification R8 et états sampler originaux incomplets ; matériaux/brouillard/post-traitement du viewer. Pas d'égalité pixel à pixel avec l'hybride.
- Prochaine expérience : comparer des framebuffers natif/hybride à caméra/phase corrélées ; récupérer mips/samplers si nécessaire selon les écarts observés.
- Travail à préserver : sources/shaders/SPIR-V C34, godrays_noise_data.h, tests, rapport et preuves, scripts scratch/c34_generate_noise.py et c34_step2_evidence.py. Journal cumulatif archivé par rotation.
- Exclusions préservées : .agents/, gpu/third_party/fsr-vulkan modifié, docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt, scratch/build_unified_html.py ; aucun changement dans gpu/, aucun sous-audit.

<!-- End of archived handoff -->


---

## 2026-11-15T00:57:57.969433+00:00

SHA-256: `d17362a37d2e033087016c94954f37f23c5fbc4c7321f91f68c2d8218c281f3d`

# Travail en cours — C35 étape 1 terminée

- Cible/branche : capture complète des 9 quads de particules `VS 0xe1b17168` / `PS 0xecd20bdd` dans `bb-probe.exe` (`Flip 828 → 829`, ordres `109..117`) ; `dev-native` (`d8b89ef`).
- État validé : 9 draws, 36 sommets, 54 indices capturés (`X [-77.48, -71.83]`, `Y [30.89, 35.72]`, `Z [-25.43, -16.58]`, tailles `0.0043..0.0154`, couleurs HDR `8.18..15.02`, alpha `0.0004..0.0102`) ; atlas `1024×128` BC1 décodé dans `scratch/c35_img1_decoded.png`.
- Preuves : [rapport C35 étape 1](C35_ECD20BDD_PARTICLES_TRACE.md), [trace](../scratch/c35_particles.log), [analyse](../scratch/c35-analysis.json), [atlas décodé](../scratch/c35_img1_decoded.png).
- Tests : `vk_rasterizer.cpp` restauré octet pour octet (`git diff --ignore-submodules --exit-code -- gpu/ src/` vide) ; `bb-probe.exe` relinké après crash PC et validé sur `run_test.ps1 18` : **SelfTest 886**, **full-body 831**, **EngineTest 831/831**, `STOPPED_AFTER_TIMEOUT` sans crash/fault.
- Limites : 9 particules très fines sur une seule frame ; aucun changement visuel natif à cette étape.
- Prochaine expérience : soit intégrer ces 9 particules dans `vulkan_temple_renderer.cpp` (C35 étape 2), soit passer au brouillard de hauteur/distance `0x84adaaea` + tone-mapping PS4 (C36).
- Préexistants préservés : `gpu/third_party/fsr-vulkan`, `.agents/`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-15T10:44:50.139383+00:00

SHA-256: `dff09d81d7f6c515ddc5bbfbd9d190f03ad8719b0394c19961ada1988342cfd5`

# Travail en cours — C35 étape 2 validée, sans commit

- Cible/branche : neuf particules VS `0xe1b17168` / PS `0xecd20bdd` et atlas 1024×128 dans le renderer Vulkan natif ; `dev-native`, HEAD `36df1e22ac04395d60732519e517609f8831c6f4` + modifications locales C35.
- État validé : 9 quads / 36 sommets / 54 indices capturés, atlas BC1 Thin1DThin Morton 8×8 → RGBA sRGB identique au PNG C35 de référence ; pipeline additif après faisceaux, avant bloom, ombre et profondeur sans écriture. Build/déploiement réussis (code PowerShell 1 du runner existant, binaires identiques) ; natif **852/852**, sortie 0 ; hybride 6 s puis 18 s : SelfTest **886**, full-body **831**, EngineTest **834/834**, timeout attendu, aucun crash/fault. Validation Vulkan + synchronisation activées, DLL observée chargée, aucun diagnostic ; aucun bb-probe résiduel.
- Preuves : [rapport C35 natif](C35_NATIVE_PARTICLES.md), [galerie autonome C35/C34/C33/C25](preuves_avancement/2026-11-15/preuves_avancement.html#c35), [provenance](preuves_avancement/2026-11-15/provenance.json), [test natif](../scratch/c35-step2-native.log), [test hybride](../scratch/c35-step2-hybrid-18.log).
- Observation/limite : capture réelle de titre **identique pixel pour pixel à C34** ; aucune poussière supplémentaire résolue à la caméra initiale. Caméra GPU rapprochée : gain rouge maximal 2/255 sur 54 478 pixels, géométrie inchangée. Quads figés de frame 828 ; ombre PCF, bloom et tonemap restent des conventions du viewer. Causes possibles de l’absence de différence en titre : couverture sous-pixel, quantification, masquage ; non départagées.
- Prochaine expérience : isoler ces causes aux coordonnées projetées des neuf quads, ou poursuivre C36 brouillard/tonemapping. Ne pas amplifier les tailles/intensités sans nouvelle preuve.
- Travail non enregistré : données, shaders/SPIR-V, renderer, assertions, hook build, générateur et validations C35, rapport, galerie/provenance/index et suivi. **Aucun commit demandé ni créé. Aucun changement dans gpu/.**
- Préexistants préservés : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py` et autres fichiers scratch antérieurs. Aucun sous-audit séparé.

<!-- End of archived handoff -->


---

## 2026-11-15T10:55:02.629595+00:00

SHA-256: `3ab37ac90f9b84d42b7a935cac5d7ac3787dde4cc2a37bee526b18750216aeb5`

# Travail en cours — C36 étape 1 capturée, sans commit

- Cible/branche : constantes guest et T# brouillard/tone-mapping, `dev-native`, HEAD `9b47ed928cf97ab70e88d1bd6db4bdac9bf3ea97`.
- État validé : frame 828 → 829, 142 draws ; PS 84adaaea draw 82 (288 octets), 3371ae8d draw 131 et 484cdbf5 draw 132 (448 octets chacun), toutes constantes principales `readable=1`. LUT 3D 32³ déclarée au draw 131 mais C76=0 ; images 1/2 du draw 132 trop grandes pour dump <=256 Kio.
- Preuves : [rapport C36](C36_FOG_TONEMAP_TRACE.md), [trace brute](../scratch/c36_fog_tonemap.log), [contrôles/SHA-256](../scratch/c36-validation.json), [tests finaux 18 s](../scratch/c36-final-test-18.log). Références visuelles natives inchangées : [C35](C35_NATIVE_PARTICLES.md), [galerie C35/C34/C33/C25](preuves_avancement/2026-11-15/preuves_avancement.html#c35).
- Restauration : vk_rasterizer.cpp identique octet pour octet à la sauvegarde, rebuild restauré et déploiement vérifiés ; `git diff --ignore-submodules --exit-code -- gpu/ src/` vide, `git diff --check` réussi. Test 6 s limité à l'initialisation ; complément 18 s : SelfTest 886, full-body 831, EngineTest 834/834, timeout attendu, aucun crash/fault observé. Aucun bb-probe résiduel.
- Incertitude : lectures mémoire guest CPU, pas readback GPU ; exposition secondaire et gains couleur nuls dans la copie guest, variante SPIR-V runtime non tracée. Ne pas substituer des coefficients supposés. La frame 828 peut précéder le chargement du temple ; tentatives 39/106 draws conservées séparément, capture finale exactement conforme à C31.
- Prochaine expérience : vérifier variante pipeline et contenu GPU effectif ssbo_1/ssbo_2 draw 131 avant port du tone-mapping ; préserver les équations et valeurs brouillard capturées.
- Travail non enregistré : rapport C36, suivi/journal et preuves/scripts scratch C36 ; aucune instrumentation finale dans gpu/ ou src/. Aucun commit, aucun sous-audit. Préexistants préservés : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py` et autres scratch antérieurs.

<!-- End of archived handoff -->


---

## 2026-11-15T11:10:04.021802+00:00

SHA-256: `6b33f520a17aad78356eec325a889f2082a2083a43807b0a2200ba8af061ac11`

# Travail en cours — C36 étape 2 validée, sans commit

- Cible/branche : brouillard exponentiel hauteur/profondeur et courbe filmique rationnelle C36, `dev-native`, HEAD `6300b3bbea34363fdbf884ae73896d0caf6a952a`.
- État validé : temple.frag et post.frag modifiés ; SPIR-V CMake reconstruits et validés, gamma unique vers UNORM ; mode C4 préservé. Build/link/déploiement réussis (retour 1 connu du script), natif 852/852 sortie 0, hybride 18 s SelfTest 886/full-body 831/EngineTest 834/834, timeout attendu ; aucun crash/fault ni diagnostic Vulkan. Aucun bb-probe résiduel.
- Preuves : [rapport C36 natif](C36_NATIVE_FOG_TONEMAP.md), [capture réelle et galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c36), [provenance](preuves_avancement/2026-11-15/provenance.json), [contrôles](../scratch/c36-step2-evidence-validation.json). C35 et captures antérieures conservées ; cinq images décodées par Edge.
- Observation : ombres plus profondes et voile moins uniforme que C35. Pas d'égalité pixel avec la référence hybride. Assertion poussière C35 adaptée à un pas UNORM mesurable (1/255, 2 950 pixels) au lieu du seuil 2 propre à l'ancien tonemap.
- Incertitude : exposition/bloom du viewer conservés, contenu GPU original et variante effective non lus ; modulation fs_img1, branche ciel et composition finale originales non portées. Brouillard intégré aux surfaces SH.
- Prochaine expérience : readback synchronisé ssbo_1/ssbo_2 draw 131 et vérification variante avant fidélité d'exposition ; isoler fs_img1 brouillard.
- Travail non enregistré à préserver : deux shaders, assertion C35, rapport C36 natif, galerie/PNG/provenance/index, suivi/journal et scripts/logs scratch C36 étape 2. Aucun commit ni sous-audit. Aucun changement gpu/. Préexistants préservés : `.agents/`, sous-module fsr-vulkan, temple-samplers-capture.txt, scratch/build_unified_html.py et scratch antérieurs.

<!-- End of archived handoff -->


---

## 2026-11-15T11:17:46.269033+00:00

SHA-256: `dbc169d8f71157ad0685f5f9537e05e3cee50d5cd99d6c7b780ed772cdb45329`

# Travail en cours — C38 étape 1 validée, sans commit

- Cible/branche : readback GPU synchronisé one-shot des constantes d’exposition au draw 131, Flip 828 → 829 ; `dev-native`, HEAD `2d9864aea9cbfcd056d6fcc6f6af8dbe49e2a2de`.
- Dernier état validé : capture avec draws 131/132/134, PS attendus, 142 draws, masque 7. E GPU = `1.03694546` (`3f84baa1`), les quatre dwords ssbo_2 diffèrent de la copie CPU C36. C36..C42, C76 et C108 restent nuls dans ssbo_1 GPU. Draw 132 identique sur 112 dwords ; FXAA : huit dwords lus.
- Preuves : [rapport C38](C38_EXPOSURE_READBACK.md), [trace GPU](../scratch/c38_exposure.log), [SHA-256](../scratch/c38-source-sha256.json), [validation finale](../scratch/c38-validation.json). Référence CPU : [C36](C36_FOG_TONEMAP_TRACE.md). État visuel natif antérieur : [rapport C36 natif](C36_NATIVE_FOG_TONEMAP.md), [galerie](preuves_avancement/2026-11-15/preuves_avancement.html#c36), sans changement visuel C38.
- Restauration : vk_rasterizer.cpp remis octet pour octet depuis sauvegarde, rebuild réussi. Tests restaurés 6 s puis 18 s, timeout attendu ; complément 18 s : SelfTest 886, full-body 831, EngineTest 834/834, aucun crash/fault/nouvelle assertion. Diff gpu/src vide en ignorant les sous-modules ; aucun bb-probe résiduel.
- Incertitude : la prémisse d’une écriture GPU des coefficients C36..38/C40..42 n’est pas confirmée dans le buffer lié. Variante SPIR-V effective et consommation de ces zéros à vérifier. Dwords 110/111 différents de C36, sémantique non établie ; captures issues d’exécutions distinctes. E est une observation ponctuelle, pas un réglage natif universel.
- Prochaine expérience : identifier la variante réellement liée au draw 131 et ses accès aux constantes avant toute modification du viewer ; fs_img1 brouillard reste à isoler.
- Travail non enregistré à préserver : rapport C38, suivi/journal et preuves/scripts/logs scratch C38 ; aucun diagnostic dans gpu/src, aucun commit ni sous-audit. Préexistants : `.agents/`, sous-module fsr-vulkan modifié, temple-samplers-capture.txt, scratch/build_unified_html.py et tous les scratch antérieurs, laissés intacts. Le suivi C36 antérieur est archivé intégralement par rotate_current_work.py.

<!-- End of archived handoff -->


---

## 2026-11-15T11:43:17.598217+00:00

SHA-256: `f4771b866104a42993e17c862522db5a8cb475aacf40a7384c4067ce7ad13158`

# Travail en cours — C38 étape 2 validé (852/852 natif, 834/834 hybride)

- Cible/branche : exposition GPU et bloom du renderer natif, `dev-native`.
- État : E=`1.03694546f` (`0x3f84baa1`), bloom `2.5 * pow(max(bloom, 0), 1.20000005)`, C4 inchangé ; SPIR-V recompilé/validé. Build réussi, hybride 18 s SelfTest **886**, full-body **831**, EngineTest **834/834**, `STOPPED_AFTER_TIMEOUT`. Natif **852/852** (après comparaison soleil intra-pipeline filmique et lecture HDR `render_hdr` pour la poussière C35 `+0.003967` sur `113279` px), fermeture code 0, aucun diagnostic Vulkan.
- Preuves : [rapport](C38_NATIVE_EXPOSURE_BLOOM.md), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c38), [galerie unifiée](preuves_avancement/preuves_avancement.html), [provenance](preuves_avancement/2026-11-15/provenance.json). Baseline : [readback C38](C38_EXPOSURE_READBACK.md), [C36 natif](C36_NATIVE_FOG_TONEMAP.md).
- Incertitude : E figée sur une frame GPU ; extraction bloom (seuil 0.65) et pyramide additive restent des conventions viewer ; FXAA reportée.
- Prochaine expérience : passe FXAA finale post-tonemap (`scratch/c30_ps/749bbec9.glsl`) ou modulation `fs_img1` / auto-exposition dynamique.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-15T12:01:55.854852+00:00

SHA-256: `023c731c1d88212065e3f1d48374a2ebcd62f757aa8073f88caca598d5cb661b`

# Travail en cours — C39 validé, sans commit

- Cible/branche : FXAA finale post-tonemap dans le renderer Vulkan natif, `dev-native`.
- Dernier état validé : build/déploiement réussis ; SPIR-V post/FXAA valides et présents dans l’exécutable. Natif **853/853**, full-body **831**, diagonale **529 pixels lissés** (contrôle sans FXAA : **0**, échec attendu), fermeture 0. Khronos chargé, synchronisation activée, aucun diagnostic Vulkan. Hybride 18 s : SelfTest **886**, EngineTest **834/834**, timeout attendu ; aucun bb-probe résiduel.
- Preuves : [rapport C39](C39_NATIVE_FXAA.md), [galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c39), [provenance](preuves_avancement/2026-11-15/provenance.json). PNG réel inspecté face à C38 ; BMP→PNG sans retouche, pixels identiques ; sept PNG décodés dans Edge. E=`1.03694546f` (`0x3f84baa1`), filmique/bloom C36/C38 et C4 préservés.
- Incertitude : validation sur caméra initiale/un GPU ; paramètres FXAA demandés, pas de nouvelle mesure runtime PS4. Exposition figée et conventions bloom inchangées. FXAA `.inc` inclus directement : régénération glslc manuelle après modification GLSL.
- Prochaine expérience : autres silhouettes/contrastes face aux paramètres FXAA PS4 capturés, ou modulation fs_img1 / exposition dynamique.
- Travail non enregistré à préserver : code/shaders/tests C39, rapport, PNG/galerie/provenance/index, suivi/journal, preuves et scripts scratch C39 ; aucun commit. Préexistants `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py` et scratch antérieurs intacts ; aucun changement dans gpu/.

<!-- End of archived handoff -->


---

## 2026-11-15T12:13:07.301566+00:00

SHA-256: `92f4d26dee6c998693a2f15796d67fe8f64ac9f8aee79371ec23d59642e3f34b`

# Travail en cours — C40 étape 1 (Audit Lumière & Ombres terminé)

- Cible/branche : audit lumière directe, SH, spéculaire et ombres (natif vs PS4 `bb-probe`), `dev-native` (`f1df7cf`).
- État : audit terminé sans modification de `src/` ni de `gpu/` (`gpu/` restauré à l'identique). Shaders PS4 décompilés (`scratch/c40_shaders/`) et constantes réelles capturées via `BB_TRACE_SHADER=55af766b` (`scratch/c40_trace_55af766b.log`, `bb-probe` 50 s : SelfTest **886**, EngineTest **834/834**).
- Preuves : [rapport d'audit C40](C40_LIGHTING_SHADOWS_AUDIT.md).
- Constats clés : `temple.frag` conserve les gains C25 (`0.48`, `0.08`, `0.35`) calibrés avant C36/C38 (`E=1.03694546`), omet la lumière zénith PS4 `fd[104..110]` (`(1,1,1)` sur `clamp(N.y,0,1)`) et utilise `0.35` au lieu de `fd[125]=0.5` pour l'env spéculaire ; la PS4 utilise en plus un tampon ombre/SSAO `960×540` (`fs_img7`).
- Prochaine expérience : **C40 étape 2** — appliquer `fd[125]=0.5`, le terme zénith `fd[104..110]` et recalibrer le soleil diffus/spéculaire dans `temple.frag` (en préservant C4), recompiler SPIR-V, valider 853/853 + 834/834 et capturer la preuve visuelle.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-15T12:25:25.487925+00:00

SHA-256: `cab8677a3a65a05b1c5ddd05abee1a1142544ddf2f7ebf7be6fb2e352a1d47c7`

# Travail en cours — C40 étape 2 validée (Lumière, zénith, spéculaire & shadow bias)

- Cible/branche : recalibrage éclairage & ombres natif (`temple.frag`), `dev-native`.
- État : C40 étape 2 implémentée, validée et capturée : env spéculaire `fd[125]=0.5`, énergie `(0.5+smoothness)` sans doubler `ao`, terme zénith `0.28*max(n.y,0)`, soleil recalibré `0.85`/`0.18` sous `E=1.0369`, biais shadow map proportionnel à la pente (mode C4 `sun_scale<=0` intact). Natif **853/853** (0), hybride 18 s **SelfTest 886**, **EngineTest 834/834**.
- Preuves : [rapport d'audit C40](C40_LIGHTING_SHADOWS_AUDIT.md), [capture réelle C40](preuves_avancement/2026-11-15/native-menu-temple-c40-lighting.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c40), [galerie unifiée](preuves_avancement/preuves_avancement.html) (53 paires).
- Limites : rendu forward sans tampon SSAO/ombre écran `960×540` (`fs_img7`) ; gains soleil recalibrés pour `E=1.0369`.
- Prochaine expérience : **C41** — passe SSAO demi-résolution (`960×540` comme `fs_img7`) pour le relief de contact, ou **animation temps réel** du menu titre (poussière/lianes/caméra).
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-15T12:44:37.662970+00:00

SHA-256: `6b9f8f16e39fb195b8ff153007f6128942357c772c036a5c684eafe756d0b583`

# Travail en cours — C41 validé (SSAO demi-résolution 960×540 + flou bilatéral 3×3)

- Cible/branche : occlusion ambiante de contact (`vulkan_temple_renderer.cpp`, `ssao.frag`, `ssao_blur.frag`, `temple.frag`), `dev-native`.
- État : C41 implémenté, validé et capturé : Z-prepass 1920×1080 (`shadow_vertex_spv` aligné Y avec `temple.vert` + `shadow_fragment_spv` alpha-test `a < 0.5`), SSAO demi-résolution `960×540` `R8_UNORM` (16 échantillons Vogel, rayon 0,75 m), flou bilatéral `3×3` vers `g_tSsao` (`binding=9`, actif pour `sun_scale > 0`, mode C4 `sun_scale <= 0` intact). Natif **853/853** (1.94 ms GPU, sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.
- Preuves : [capture réelle C41](preuves_avancement/2026-11-15/native-menu-temple-c41-ssao.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c41), [galerie unifiée](preuves_avancement/preuves_avancement.html) (54 paires), [provenance](preuves_avancement/2026-11-15/provenance.json).
- Limites : paramètres SSAO inspirés de `fs_img7` (`960×540`) sur une caméra initiale et un GPU ; aucune égalité pixel PS4 revendiquée ; pas encore d'animation temps réel du menu titre.
- Prochaine expérience : **animation temps réel** du menu titre (poussière/lianes/caméra) ou nouvel audit/passe dédiée.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-15T12:49:53.462262+00:00

SHA-256: `f06ecad360987793f27f33b1fd266788f87cc8578143f6374d819d722620956e`

# Travail en cours — C42 validé (IBL cubemap `bpdata1` + parallaxe `ReflectionProxy`)

- Cible/branche : reflets IBL par cubemap (`vulkan_temple_renderer.cpp`, `temple.frag`), `dev-native`.
- État : C42 implémenté, validé et capturé : chargement de `bpdata1/menu-temple.json` et de `u2data/cubemap/war-temple-1-entrance-sunny/interior_01.dds` (128×128×6 `B8G8R8A8_UNORM` RGBM, 7 mipmaps, `Intensity=0.25`) avec correction de parallaxe `ReflectionProxy` (`binding=10` `g_tEnvCube`, `binding=11` `EnvCubeUniform`). Natif **853/853** (1.94 ms GPU, sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.
- Preuves : [capture réelle C42](preuves_avancement/2026-11-15/native-menu-temple-c42-cubemap.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c42), [galerie unifiée](preuves_avancement/preuves_avancement.html) (55 paires), [provenance](preuves_avancement/2026-11-15/provenance.json).
- Limites : échelle RGBM `8.0` et mix IBL/SH `0.75` (conventions viewer), validés sur une caméra initiale et un GPU ; aucune égalité pixel PS4 revendiquée.
- Prochaine expérience : **animation temps réel** du menu titre (poussière/godrays/lianes/caméra) ou **interactivité du menu** (`PAGE_ROOT_MAIN` -> menus principaux).
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-15T12:58:33.579329+00:00

SHA-256: `c74c54515dc5741f55cf9e746b1e628942d29aa5329be69f209134709fa2e6db`

# Travail en cours — C43 validé (Animation temps réel du menu titre)

- Cible/branche : boucle temps réel du menu titre (`temple_preview.h`, `vulkan_temple_renderer.cpp`, `temple.vert`, `shadow.vert`, `particles.vert`), `dev-native`.
- État : C43 implémenté, validé et capturé : animation temps réel active par défaut après la frame 1 (`424` frames en 10 s, ~2.2 ms GPU/frame) : caméra `temple_animated_camera_view_projection` avec suivi `anim_eye`, phase `fs_img0` des godrays, dérive des particules de poussière (80 o push constants) et balancement synchronisé des lianes translucides (`temple.vert` + `shadow.vert`). Opt-out via `BB_NATIVE_STATIC_CAMERA=1` / `BB_NATIVE_STATIC_SCENE=1`. Natif **853/853** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.
- Preuves : [capture réelle C43](preuves_avancement/2026-11-15/native-menu-temple-c43-realtime.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c43), [galerie unifiée](preuves_avancement/preuves_avancement.html) (56 paires), [provenance](preuves_avancement/2026-11-15/provenance.json).
- Limites : amplitudes de caméra, vent et poussière restent des conventions viewer ; pas encore d'interactivité du menu titre (`PAGE_ROOT_MAIN`).
- Prochaine expérience : **interactivité du menu titre** (`Appuyer sur X` -> menus principaux) ou **chargement d'un premier niveau jouable** hors `menu.pak`.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-15T13:07:51.613873+00:00

SHA-256: `fc56ccc6e553d7a50874f8916204e782caea72492e2e17458a2606ce374fd011`

# Travail en cours — C44 validé (Interactivité du menu titre + Manette SDL3)

- Cible/branche : interactivité du menu titre et support manette SDL3 (`src/u2_standalone/engine_context.h`), `dev-native`.
- État : C44 implémenté, validé et capturé : initialisation non bloquante de `SDL_INIT_GAMEPAD`, gestion hot-plug (`SDL_EVENT_GAMEPAD_ADDED`/`REMOVED`), D-Pad, stick gauche avec zone morte 16000 et hystérésis directionnelle, boutons Sud (Croix/Sélectionner) et Est (Rond/Retour) en complément clavier/souris, et journalisation de `status_note` sur les actions finales. Navigation interactive vérifiée (`PAGE_ROOT_MAIN` -> `PAGE_PROFILE` -> `PAGE_CHAPTERS`). Natif **853/853** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 834/834**.
- Preuves : [capture réelle C44](preuves_avancement/2026-11-15/native-menu-temple-c44-menu.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c44), [galerie unifiée](preuves_avancement/preuves_avancement.html), [provenance](preuves_avancement/2026-11-15/provenance.json).
- Limites : les actions finales de campagne (`Continuer`, `Nouvelle partie`) journalisent leur `status_note` sans encore charger un niveau jouable hors `menu.pak`.
- Prochaine expérience : **chargement d'un premier niveau jouable** hors `menu.pak` (ex. `train-ride` ou `nepal-village` via `PackageMgr`).
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-16T21:35:27.611943+00:00

SHA-256: `6f83d9172eb450e6282e3c1d6c67a8dfbf3d74acae734997b0c53e8111b34a80`

# Travail en cours — C45 validé (Décodage lentille `CAMERA_TABLE_1`)

- Cible/branche : décodage des paramètres de lentille `CAMERA_TABLE_1` (`src/u2_engine/game/loading/level_resources.h`, `level_resources.cpp`, `u2_engine_tests.cpp`), `dev-native`.
- État : C45 implémenté et validé : décodage de `fov_x`, `fov_y`, `near_plane`, `far_plane` (`+0x2C..+0x38` de `CAMERA_TABLE_1`, avec vérification `std::isfinite`) dans `U2NativeCameraDefinition` (`menu-temple.pak` : `1.11808574f`, `1.11808574f`, `0.01f`, `10000.0f`). Audit confirmé : aucune piste d'animation caméra dans `menu-temple.pak`, pas de couleur RGB solaire dans `LIGHT_TABLE_1::sun_params`, `bpdata1/menu-temple.json` déjà exploité en C42. Natif **854/854** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 835/835**.
- Preuves : [level_resources.h](../src/u2_engine/game/loading/level_resources.h), [level_resources.cpp](../src/u2_engine/game/loading/level_resources.cpp), [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp), [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md).
- Limites : le viewer `temple_preview.h` conserve par défaut le cadrage capturé (`1.303225398f`, `near=0.24`, `far=5000`) de `RenderCamera` ; la dette technique de rendu/niveaux reste suivie dans `docs/DETTE_TECHNIQUE.md`.
- Prochaine expérience : **chargement d'un premier niveau jouable hors `menu.pak`** via `PackageMgr` + renderer Vulkan (ou suppression des captures statiques `godrays_data.h` / `particles_data.h`).
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-16T21:43:19.657517+00:00

SHA-256: `5a1a20c67dc3fdb2c57c710f0f9d27ecd8e3c3bf334df4d8bf405d968482a5e2`

# Travail en cours — C46 validé (Textures d'effets décodées depuis `chunk-21-tstrm-1.pak`)

- Cible/branche : décodage natif BC4 (`format == 80`) et chargement des textures d'effets depuis `chunk-21-tstrm-1.pak` (`texture_preview.cpp`, `vulkan_temple_renderer.cpp`, `u2_engine_tests.cpp`), `dev-native`.
- État : C46 implémenté, validé et capturé : `snow-fall-03-mask.tga` (1024×128, 11 mips), `lightshaft-color.tga` (128×128, 8 mips) et `fog-trans.tga` (`fs_img0`, 512×512 BC4, 10 mips) chargés directement depuis `chunk-21-tstrm-1.pak` avec leurs chaînes de mipmaps complètes ; `godrays_noise_data.h` et les tableaux de pixels statiques ne sont plus utilisés au rendu. Natif **855/855** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 836/836**.
- Preuves : [capture réelle C46](preuves_avancement/2026-11-15/native-menu-temple-c46-pak-effects.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c46), [galerie unifiée](preuves_avancement/preuves_avancement.html), [provenance](preuves_avancement/2026-11-15/provenance.json), [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md).
- Limites : les 24 quads de godrays et 9 quads de poussière restent issus de la géométrie capturée frame 828.
- Prochaine expérience : **chargement d'un premier niveau jouable hors `menu.pak`** via `PackageMgr` + renderer Vulkan (ou audio du menu).
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`.

<!-- End of archived handoff -->


---

## 2026-11-16T22:00:39.258841+00:00

SHA-256: `0cfad8e391631cee9960da65318cfa468c47cbb3279d60414c4072286f3a36ac`

# Travail en cours — C46bis validé (Suppression des tableaux de pixels capturés)

- Cible/branche : suppression des données pixels statiques mortes (`src/u2_standalone/godrays_noise_data.h` supprimé, `mask_rgba` et `atlas_rgba` retirés de `godrays_data.h` et `particles_data.h`, `u2_engine_tests.cpp`), `dev-native`.
- État : nettoyage validé : ~26 600 lignes de pixels statiques embarqués retirées du dépôt ; seules les géométries capturées (24 quads godrays, 9 quads particules) subsistent en attendant un générateur d'effets natif. Natif **852/852** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 833/833**.
- Preuves : [godrays_data.h](../src/u2_standalone/godrays_data.h), [particles_data.h](../src/u2_standalone/particles_data.h), [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md).
- Limites : les 24 quads de godrays et 9 quads de poussière restent issus de la géométrie capturée frame 828.
- Prochaine expérience : **dé-spécialiser `temple_preview.h` / `vulkan_temple_renderer.cpp`** pour charger un premier niveau jouable hors `menu.pak` (ou audio du menu).
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T17:25:29.810084+00:00

SHA-256: `86cb2164429747b8762fe0cc73ff3d85e1cdf00c3269147bc9fc61b425a3142f`

# Travail en cours — C47 Étape 1 validée (`PackageMgr` & `GEOMETRY_1` multi-pages sur `con-1-start.pak`)

- Cible/branche : support multi-pages (`2..64` pages) dans `package_manager.cpp` et `geometry_preview.h/.cpp` (`u2_native_ReadGeometryPreviewMulti`), `dev-native`.
- État : C47 Étape 1 implémentée et validée : relocalisation multi-pages (`src = r0 >> 16`, `dst = r0 & 0x7FFF`), `InspectVramExtent` multi-pages, `u2_cpp_PackageMgr_CheckPage` compatible avec les flags pool 16 bits hauts (`con-1-start.pak` : 10 pages, 15 338 fixups, 75 meshes / 81 299 sommets / 102 939 triangles, 35 images, `CAMERA_TABLE_1` + `COLLISION_DATA_HAVOK_BG` + `LIGHT_TABLE_1` décodés). Natif **855/855** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 836/836**.
- Preuves : [package_manager.cpp](../src/u2_engine/ndlib/io/package_manager.cpp), [geometry_preview.cpp](../src/u2_engine/ndlib/render/ngen/geometry_preview.cpp), [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp).
- Limites : le viewer Vulkan (`temple_preview.h`, `vulkan_temple_renderer.cpp`) reste encore câblé sur `"menu-temple"`.
- Prochaine expérience : **C47 Étape 2** — paramétrer `temple_preview.h` / `vulkan_temple_renderer.cpp` par nom de package et afficher `con-1-start` en Vulkan avec capture réelle.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T17:37:23.808546+00:00

SHA-256: `7bdf9c351ce53aedcb030c1cf57e7863640992d92ad777ace5b5e0407feabaf1`

# Travail en cours — C47 validé (Premier niveau jouable `con-1-start.pak` en Vulkan)

- Cible/branche : dé-spécialisation de `temple_preview.h`, `vulkan_temple_renderer.h/.cpp` et `engine_context.h` (`BB_NATIVE_LEVEL=con-1-start`), `dev-native`.
- État : C47 implémenté, validé et capturé : `con-1-start.pak` (10 pages, 75 meshes, 81 299 sommets, 102 939 triangles, 1 029 sondes SH, 1 867 mipmaps dont `1024×1024` via `chunk-21/22/23-tstrm` & `common-tstrm`, cubemap `bpdata1/con-1-start.json`) rendu en Vulkan à ~2,4 ms/frame sans les effets statiques de `menu-temple`. Natif **855/855** (sortie 0, 0 erreur Vulkan) ; hybride 18 s **SelfTest 886**, **EngineTest 836/836**.
- Preuves : [capture réelle C47](preuves_avancement/2026-11-15/native-con1-start-c47.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c47), [galerie unifiée](preuves_avancement/preuves_avancement.html), [provenance](preuves_avancement/2026-11-15/provenance.json), [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md).
- Limites : viewer statique uniquement (orientation auto vers `scene_center` depuis `_cam_start_1` quand le frustum initial est vide ; pas encore de caméra libre/gameplay, streaming multi-zones, entités ou audio).
- Prochaine expérience : **contrôle caméra libre / transition depuis le menu** (`Continuer` -> `con-1-start`) ou **audio du menu titre (`SDL3 Audio`)**.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T17:46:28.853231+00:00

SHA-256: `a6a85794f7d756833ff17c6b7b6bbf9902b39a0564de4ec25c2ae163df4e82a8`

# Travail en cours — C48 validé (Généralisation des acteurs `*-ingame10.pak`)

- Cible/branche : résorption de dette technique dans [package_manager.h](../src/u2_engine/ndlib/io/package_manager.h), [package_manager.cpp](../src/u2_engine/ndlib/io/package_manager.cpp), [temple_preview.h](../src/u2_standalone/temple_preview.h) et [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp), `dev-native`.
- État : C48 implémenté et validé : `u2_native_LoadLevelActorsPreview(package_name, out)` résout `<package>-ingame10.pak` (`SPAWNER_GROUP` + `LEVEL_OFFSET_1` optionnel) et les modèles `actor27/ps4/<asset>.pak` sans flags ni noms d'assets codés en dur (`con-1-start` = `0` `SimpleActor`, `con-2-mid` = `15` `convoy-rock`, `menu-temple` = `23` dont `14` `pigeon-fma`, avec `u2_native_LoadTitleActorsPreview` préservant les 9 placements titre). Natif `menu-temple` **859/859** (`con-1-start` sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 840/840**.
- Preuves : [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md), tests unitaires dans [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp).
- Limites : ne couvre pas encore les `SimpleActor` avec parent (`+0x60 != 0`), les `skinned meshes`/animations squelettiques, ni le décompactage de `page0` pour les `.pak` de niveaux multi-pages comme `con-2-mid.pak` (`page0=rejected`).
- Prochaine expérience : **transition Menu → Niveau (`Continuer` → `con-1-start`) + caméra libre**, **audio du menu (`SDL3 Audio`)**, ou **extraction godrays/particules depuis `.pak`**.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T17:57:39.898341+00:00

SHA-256: `734ab19996bda8aeb4bc7677f0fef11b8fe7a295e0a2efe275ab85b8090571fb`

# Travail en cours — C49 validé (Déblocage des `.pak` multi-pages `entry+8` en natif)

- Cible/branche : correction du masque de type de page `(read_le32(entry + 8) & 0xFFu) == 0` dans [package_manager.cpp](../src/u2_engine/ndlib/io/package_manager.cpp) (`resolve_package_file`, `InspectVramExtent`, `CheckPage`) et tests dans [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp), `dev-native`.
- État : C49 implémenté et validé : les `.pak` multi-pages à octet `+9` non nul (auparavant rejetés par `& 0xFFFFu`) sont désormais vérifiés, relocalisés et décodés (`con-2-mid.pak` 14 pages / 78 meshes, `gompa-entrance.pak` 6 pages / 142 meshes, `dig-01-approach.pak` 33 pages / 419 meshes). Natif **861/861** (`con-2-mid`, `dig-01-approach`, `gompa-entrance` sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 842/842**.
- Preuves : [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md), tests unitaires dans [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp).
- Limites : `temple_preview.h` exige encore une caméra `_cam_start_1` dans `CAMERA_TABLE_1`, ce qui empêche le rendu Vulkan direct des zones intermédiaires sans caméra de départ (`con-2-mid`, `dig-01-approach`, `gompa-entrance`).
- Prochaine expérience : **caméra de secours sur `scene_center` + caméra libre** (pour afficher immédiatement `con-2-mid`, `dig-01-approach`, `gompa-entrance` et explorer `con-1-start`), **transition Menu → Niveau**, ou **audio du menu (`SDL3 Audio`)**.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T18:12:09.568830+00:00

SHA-256: `8e0aa3485859364b5fb497daba8c94b5081c171ba713a3446e5aa9cb0118d548`

# Travail en cours — C50 validé (Caméra de secours `scene_center` + caméra libre)

- Cible/branche : caméra de secours `fallback-scene-center`, normalisation des normales nulles de feuillage avant upload GPU et caméra libre interactive (`F2` + `WASD`/flèches/`E`/`C` + souris) dans [temple_preview.h](../src/u2_standalone/temple_preview.h) et [engine_context.h](../src/u2_standalone/engine_context.h), `dev-native`.
- État : C50 implémenté, validé et capturé : `con-2-mid.pak` (14 pages, 93 meshes dont 15 `convoy-rock`, 147 053 triangles, 2 888 mipmaps, 4,30–4,98 ms GPU/frame) et `dig-01-approach.pak` (33 pages, 464 meshes dont 40 acteurs, 746 825 triangles, 23 746 mipmaps) rendus en Vulkan natif. Natif **861/861** (`con-2-mid`, `dig-01-approach`, `menu-temple` sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 842/842**.
- Preuves : [capture réelle C50](preuves_avancement/2026-11-15/native-con2-mid-c50.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c50), [galerie unifiée](preuves_avancement/preuves_avancement.html), [provenance](preuves_avancement/2026-11-15/provenance.json), [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md).
- Limites : caméra de secours et caméra libre sont des conventions viewer ; pas encore de transition in-app depuis le menu titre (`Continuer`/`Chapitres`), de streaming multi-zones, d'animation squelettique ou d'audio.
- Prochaine expérience : **transition Menu → Niveau (`Continuer` → `con-1-start` / `Chapitres`)**, **audio du menu (`SDL3 Audio`)**, ou **extraction godrays/particules depuis `.pak`**.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T18:24:02.571123+00:00

SHA-256: `3ce16d8d9a99264cdc0ac654f851f17f60b717e80126ea1f1d321d4f144310dc`

# Travail en cours — C51 validé (Godrays & particules générés depuis `SPAWNER_GROUP`)

- Cible/branche : `u2_native_LoadLevelFxSpawners` dans [package_manager.h](../src/u2_engine/ndlib/io/package_manager.h) / [package_manager.cpp](../src/u2_engine/ndlib/io/package_manager.cpp), génération des quads FX depuis `.pak` dans [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp), tests dans [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp), `dev-native`.
- État : C51 implémenté, validé et capturé : les `21` spawners FX de `menu-temple-ingame10.pak` (`2` `menu-godray-barndoor`, `8` `menu-godray-skinny-hres`, `11` `menu-light-dust`) génèrent les `24` quads de godrays et `22` quads de particules directement en Vulkan (`86` spawners FX également décodés sur `con-1-start`). Natif **864/864** (sortie 0, `1.93–2.09 ms` GPU/frame) ; hybride 18 s **SelfTest 886**, **EngineTest 845/845**.
- Preuves : [capture réelle C51](preuves_avancement/2026-11-15/native-menu-temple-c51-pak-fx.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c51), [galerie unifiée](preuves_avancement/preuves_avancement.html), [provenance](preuves_avancement/2026-11-15/provenance.json), [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md).
- Limites : les dimensions internes de `barndoor`/`skinny-hres` restent calibrées sur le menu (non lues depuis `effect1/*.bin` dans les `.psarc`), et `godrays_data.h` / `particles_data.h` restent en fallback si aucun spawner n'est trouvé.
- Prochaine expérience : **transition Menu → Niveau (`Continuer` → `con-1-start` / `Chapitres`)** ou **audio du menu (`SDL3 Audio`)**.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T18:32:18.645190+00:00

SHA-256: `f4410da59622aa014250504dc8e0177a46f042c575ec4f4edcbe457e5cfdd12d`

# Travail en cours — C52 validé (Auto-exposition HDR adaptative multi-frame)

- Cible/branche : auto-exposition adaptative multi-frame dans [vulkan_temple_renderer.h](../src/u2_standalone/vulkan_temple_renderer.h), [vulkan_temple_renderer.cpp](../src/u2_standalone/vulkan_temple_renderer.cpp), [temple_preview.h](../src/u2_standalone/temple_preview.h) et [u2_engine_tests.cpp](../src/u2_engine/u2_engine_tests.cpp), `dev-native`.
- État : C52 implémenté, validé et capturé : downsampling HDR `1920×1080 → 120×68 → 16×16 RGBA16F` + luminance log-moyenne (`temple_compute_adaptive_exposure`, `kTargetKey=0.194`, opt-out `BB_NATIVE_FIXED_EXPOSURE=1`). Convergence vérifiée sur `menu-temple` (`1.041–1.049`) et adaptation sur `con-1-start` (`1.128 → 1.450`). Natif **865/865** (sortie 0) ; hybride 18 s **SelfTest 886**, **EngineTest 845/845**.
- Preuves : [capture réelle C52](preuves_avancement/2026-11-15/native-con1-start-c52-autoexp.png), [galerie 2026-11-15](preuves_avancement/2026-11-15/preuves_avancement.html#c52), [galerie unifiée](preuves_avancement/preuves_avancement.html), [provenance](preuves_avancement/2026-11-15/provenance.json), [DETTE_TECHNIQUE.md](DETTE_TECHNIQUE.md).
- Limites : adaptation temporelle côté viewer (pas encore l'histogramme compute PS4) ; sur les scènes sans skybox (`con-1-start`), le fond noir influence la moyenne log-luma.
- Prochaine expérience : **transition Menu → Niveau (`Continuer` → `con-1-start` / `Chapitres`)**, **brouillard modulé par `fog-trans.tga` (`temple.frag`)**, **filtrage PCF ombres**, ou **audio (`SDL3 Audio`)**.
- Travail non enregistré à préserver : `.agents/`, `gpu/third_party/fsr-vulkan`, `temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md`.

<!-- End of archived handoff -->


---

## 2026-11-17T18:52:06.229581+00:00

SHA-256: `22e7eb6ef7b0b46a6cc0f713d24b47104647ad17294f0cb8705538a1628b3fe2`

# Travail en cours

- **Cible active** : `C53` clos — centralisation du layout des lignes menu, du scroll, du split 62%/38% et du style d'en-tête dans `menu_preview.h/.cpp` (`u2_native_ComputeMenuPageRows`, `u2_native_MenuStyleHeaderColor()`).
- **État validé** :
  - Audit `eboot.elf` (`0x00E33D80`, `0x00E61C0C`, `0x00E32FE0`) : la couleur d'en-tête `{209, 177, 138, 210}` provient de `u2_native_MenuStyleSelectedColor()` (`0x00E32FE0`) à alpha `210/255`.
  - Refactorisation `src/u2_engine/ndlib/render/ngen/menu_preview.h`, `menu_preview.cpp`, `src/u2_standalone/title_preview.h` et tests `src/u2_engine/u2_engine_tests.cpp`.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 866/866` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 846/846` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : Prochain chantier de dette technique (post-traitement / brouillard / SSAO / éclairage ou fit texte UI).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T18:58:33.758306+00:00

SHA-256: `6889672523c150097b24499153b3fc86e1321d1bea58f91fd1636bb94c9a90ac`

# Travail en cours

- **Cible active** : `C54` clos — générateurs FX natifs (`fx_preview.h/.cpp`) et orientation 3D réelle des godrays depuis `sp.orientation`.
- **État validé** :
  - Audit archives (`core.psarc`, `bin.psarc`, `data.psarc`, `menu-temple-ingame10.pak`, `anim-menu.pak`) : `effect1/menu-*.bin` absent des archives (seul `kraz-truck-wz-explode.bin` présent) ; `SPAWNER_GROUP` contient toutes les propriétés non nulles des spawners FX ; `ray_dir` codé en dur dans `vulkan_temple_renderer.cpp` correspondait à `-az` de `sp.orientation` mais rendait les faces latérales des barndoors coplanaires avec `az`.
  - Création de `src/u2_engine/ndlib/render/ngen/fx_preview.h/.cpp` (`u2_native_BuildGodrayQuads`, `u2_native_BuildDustParticleQuads`), branchement dans `vulkan_temple_renderer.cpp`, 4 assertions ajoutées dans `u2_engine_tests.cpp`.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 870/870` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 850/850` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
  - Capture framebuffer réel : `docs/preuves_avancement/2026-11-15/native-menu-temple-c54-fx.png` inspectée et embarquée dans `preuves_avancement.html#c54`, `provenance.json` et `docs/PREUVES_AVANCEMENT.md`.
- **Prochaine étape** : Prochain chantier de dette technique (brouillard `fs_img1`, fit métrique/hitboxes UI ou sous-systèmes manquants).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T19:06:27.348338+00:00

SHA-256: `1e1bd1a68f36e2baddf28d44c42fe878193dcae8782abe861bbbde6c66f2f578`

# Travail en cours

- **Cible active** : `C55` clos — extraction des helpers matériaux natifs (`material_preview.h/.cpp`) et suppression de la convention viewer `mesh_index >= background_meshes` pour `double_sided`.
- **État validé** :
  - Création de `src/u2_engine/ndlib/render/ngen/material_preview.h/.cpp` (`u2_native_ApplyAlphaCutoutToTexture`, `u2_native_MaterialIsDoubleSided`, `u2_native_ExtractMaterialScalars`).
  - Refactorisation de `src/u2_standalone/temple_preview.h` et ajout de 4 assertions dans `src/u2_engine/u2_engine_tests.cpp`.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 874/874` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 854/854` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : Prochain chantier de dette technique (brouillard `fs_img1`, fit métrique/hitboxes UI ou sous-systèmes manquants).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T19:19:59.484586+00:00

SHA-256: `42fda8c4998d3b18cd5c5859b57ce17edc8e0051b1e5da52b312642145fde69c`

# Travail en cours

- **Cible active** : `C56` clos — modulation volumétrique du brouillard par raymarch 10 pas dans `g_tShadowMap` (`temple.vert` / `temple.frag`, d'après `5e0b720c.glsl` / `e743d3d2.glsl` → `0x84adaaea` `fs_img1`).
- **État validé** :
  - Audit `scratch/c40_shaders/5e0b720c.glsl` (draw 80) et `e743d3d2.glsl` (draw 81) : `fs_img1` (`480×270 RGBA16F`) du brouillard `0x84adaaea` (draw 82) provient d'un raymarch 10 pas le long du rayon de vue dans la shadow map.
  - Intégration dans `temple.vert` (`camShadowCoord`) et `temple.frag` (`fogMod = mix(0.35, 1.0, rayLit * 0.1)`), recompilation SPIR-V `temple_vert.inc` / `temple_frag.inc`.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 874/874` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 854/854` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
  - Capture framebuffer réel : `docs/preuves_avancement/2026-11-15/native-menu-temple-c56-fog-mod.png` inspectée (`1,89–2,35 ms` GPU/frame) et embarquée dans `preuves_avancement.html#c56`, `provenance.json` et `docs/PREUVES_AVANCEMENT.md`.
- **Prochaine étape** : Prochain chantier de dette technique (UI menu fit/hitboxes ou transition in-app Menu → Niveau).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T19:24:40.548476+00:00

SHA-256: `5e604785f1c425895de4dc589e51632c82123fe146083aeea7a83d073cf458ef`

# Travail en cours

- **Cible active** : `C57` clos — audit et déblocage de la VM `dc` C native (`ExecuteScriptCode`, `EvalEx`, `ScriptManager::Run` dans `src/runtime_u2_script.c`).
- **État validé** :
  - Audit : `runtime_u2_script.c` contient déjà `detour_ExecuteScriptCode`, `detour_EvalEx` et `detour_ScriptManager_Run` derrière `BB_U2_NATIVE_VM`, `BB_U2_NATIVE_EVALEX`, `BB_U2_NATIVE_RUN`.
  - Isolation de la régression : `BB_U2_NATIVE_VM=1` seul bootait normalement, mais `BB_U2_NATIVE_EVALEX=1` bloquait à `UserService initialized`.
  - Cause racine prouvée par désassemblage de `0x00A15430` (`eboot.elf`) : dans `detour_EvalEx`, `if (dst >= 40) dst = 0;` s'exécutait avant `switch (op)` et corrompait l'octet bas des cibles de saut `JMP`/`JZ`/`JNZ` (`target_idx & 0xFF >= 40`).
  - Correctif (`raw_dst` préservé pour `0x2D`/`0x2E`/`0x2F`) : `bb-probe` 18 s avec `ExecuteScriptCode=NATIVE_C, EvalEx=NATIVE_C, Run=NATIVE_C` atteint `MovieDecodeThread`, `SaveWorker`, `SAVEDATA020` et `effect1` sans crash (`SelfTest 886`, `EngineTest 854/854`, `STOPPED_AFTER_TIMEOUT`).
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 874/874` (831 full-body), exit 0.
- **Prochaine étape** : `C58` — brancher l'exécution des scripts `dc1/ps4/menu.bin` en mode standalone `uncharted2-native` (sans `GUEST_ELF`).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T19:31:49.112129+00:00

SHA-256: `2b0d2e862c4c5314be9d0f686f9be4eba29b14cc8b942da941f0c351d0e62a5b`

# Travail en cours

- **Cible active** : `C58` clos — VM `dc` C native (`ExecuteScriptCode=NATIVE_C, EvalEx=NATIVE_C, Run=NATIVE_C`) activée par défaut dans `runtime_u2_script.c` + tests unitaires `detour_EvalEx` dans `u2_engine_tests.cpp`.
- **État validé** :
  - `src/runtime_u2_script.c` : activation par défaut de `ExecuteScriptCode`, `EvalEx` et `ScriptManager::Run` en `NATIVE_C` (opt-out via `BB_U2_NATIVE_VM=0`, `BB_U2_NATIVE_EVALEX=0`, `BB_U2_NATIVE_RUN=0`).
  - `src/u2_engine/u2_engine_tests.cpp` : 2 assertions unitaires `detour_EvalEx` (pointeurs nuls/vides, arguments, arithmétique et `JNZ` vers `target_idx=42 >= 40`).
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 876/876` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 856/856` (831 full-body), `ExecuteScriptCode=NATIVE_C, EvalEx=NATIVE_C, Run=NATIVE_C`, `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : `C59` — exécution autonome de `dc1/ps4/menu.bin` dans `uncharted2-native.exe` (ou transition in-app Menu → Niveau).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T19:39:48.440004+00:00

SHA-256: `d314029214a19c728c4310ab40334f37dfb4fcec50ccdd918ed752acde291fa6`

# Travail en cours

- **Cible active** : `C59` clos — chargeur `DC00` (`dc_script_loader.h/.cpp`) et première exécution autonome d'un vrai script compilé (`0x0F2FB293` de `dc1/ps4/script-funcs.bin` → `16384`) en mode standalone sans `bb-probe`.
- **État validé** :
  - Audit `dc1/ps4/*.bin` : `menu.bin` est purement déclaratif (pages/contrôles) ; les `ScriptCode` compilés résident dans `script-funcs.bin` (`42` entrées), `script-user-funcs.bin` et `anim-defuns.bin`.
  - Création de `src/u2_engine/ndlib/script/dc_script_loader.h/.cpp` (`u2_native_LoadDcScriptPack`, `u2_native_ParseDcScriptPack`, `u2_native_FindDcScript`, `u2_native_EvalDcScript`).
  - `src/u2_engine/u2_engine_tests.cpp` : 4 assertions sur les entrées invalides, `script-funcs.bin` (`42` entrées), `anim-defuns.bin` et l'exécution de `0x0F2FB293` → `16384`.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 880/880` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 860/860` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : `C60` — table de symboles/fonctions `dc*` pour `LOAD_SYM`/`CALL_NATIVE` en standalone, ou transition in-app Menu → Niveau.
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T19:44:34.287309+00:00

SHA-256: `a1d842678ef49ab68960bf6cf13327fc4091a85de2d69cbb3d41f985dcf9fb5b`

# Travail en cours

- **Cible active** : `C60` clos — annuaire autonome `sym_hash → détour C` (`dc_symbol_registry.h/.cpp`) branché dans `LOAD_SYM` (`runtime_u2_script.c`) pour exécuter `LOAD_SYM` + `CALL_NATIVE` en standalone sans code PS4.
- **État validé** :
  - Audit `0x00A15E70` (`eboot.elf`) et `tools/u2_map/u2_guest_hooks.h` (`833` entrées `sym_hash ↔ guest_offset`).
  - Création de `src/u2_engine/ndlib/script/dc_symbol_registry.h/.cpp` (`u2_native_RegisterDcDetour`, `u2_native_LookupDcSymbol`, `u2_native_GetDcSymbolCount`), alimenté dans `runtime_u2_install_detours` et consulté en priorité par `LOAD_SYM` (`0x15`) dans `detour_EvalEx`.
  - `src/u2_engine/u2_engine_tests.cpp` : 2 assertions vérifiant `> 700` symboles enregistrés et l'exécution standalone complète `LOAD_SYM(0x0B26368F = DcAngleMod) + CALL_NATIVE(4.0f)` sans code PS4.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 882/882` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 862/862` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : `C61` — chaîner `CALL_DEFUN` (`0x1B`) sur `U2NativeDcScriptPack` en standalone, ou transition in-app Menu → Niveau.
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T19:49:25.132712+00:00

SHA-256: `ce33626880eae4ed4fd19b931576c1c1b67c9aa5c3bc69e853b23b897a68e2d2`

# Travail en cours

- **Cible active** : `C61` clos — chaînage inter-scripts `CALL_DEFUN` (`0x1B`) sur `U2NativeDcScriptPack` en standalone (`u2_native_RegisterDcScriptPack`, `u2_native_LookupDcScriptCode`).
- **État validé** :
  - `src/u2_engine/ndlib/script/dc_symbol_registry.h/.cpp` : ajout de `u2_native_RegisterDcScriptCode` / `u2_native_LookupDcScriptCode`.
  - `src/u2_engine/ndlib/script/dc_script_loader.h/.cpp` : ajout de `u2_native_RegisterDcScriptPack` enregistrant les `ScriptCode` d'un pack `DC00`.
  - `src/runtime_u2_script.c` : `LOAD_SYM` (`0x15`) dans `detour_EvalEx` résout aussi `u2_native_LookupDcScriptCode(sym_id)` pour alimenter `CALL_DEFUN` (`0x1B`).
  - `src/u2_engine/u2_engine_tests.cpp` : 2 assertions vérifiant l'enregistrement des 42 `ScriptCode` de `script-funcs.bin` et l'appel `LOAD_SYM + CALL_DEFUN` vers `0x0F2FB293` (`16384 + 8 = 16392`) en standalone.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 884/884` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 864/864` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : Transition in-app Menu → Niveau (`engine_context.h` / `temple_preview.h`) ou fit métrique/hitboxes UI (`menu_preview.h/.cpp`).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T20:19:35.595936+00:00

SHA-256: `cfe53fbed8c83df11b61d109dd504b24f4a7a66b4d69835f149dfcf8078e2f73`

# Travail en cours

- **Cible active** : `C62` clos — chargement et enregistrement automatiques des 3 packs `DC00` (`156` `ScriptCode` + `832` symboles C) au boot de `uncharted2-native.exe`.
- **État validé** :
  - `src/u2_engine/ndlib/script/dc_script_loader.h/.cpp` : ajout de `u2_native_LoadDefaultDcScriptPacks` (`script-funcs.bin` = 42, `script-user-funcs.bin` = 74, `anim-defuns.bin` = 40).
  - `src/u2_standalone/engine_context.h` : appel au boot dans `EngineContext::initialize()`, log `[U2 Native Script] Loaded 3 DC00 packs (156 ScriptCode entries, 832 native C symbols)`.
  - `src/u2_engine/u2_engine_tests.cpp` : assertion vérifiant `156` entrées sur `3` packs et `0x8D198494` (`anim-defuns.bin`).
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 885/885` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 865/865` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : Transition in-app Menu → Niveau (`engine_context.h` / `temple_preview.h`) ou fit métrique/hitboxes UI (`menu_preview.h/.cpp`).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-17T20:36:22.513452+00:00

SHA-256: `39ba230d2f6939323c3bf5e90cf51f52a9f6b04aaca07cb8b5b6592221861af5`

# Travail en cours

- **Cible et branche** : C63, suspension et reprise de scripts DC00 sur `dev-native`.
- **État validé** : reprise imbriquée par l'API publique après destruction du pack source, résultat 42. L'entrée réelle `0x0F2FB293` retourne 16384. Le chemin hybride de `LOAD_SYM` résout les slots comme l'ELF.
- **Tests** : build MSYS2 réussi, natif 6 s `EngineTest 891/891` sortie 0, hybride 30 s `SelfTest 886` et `EngineTest 871/871` au délai attendu sans faute.
- **Preuves** : [rapport C63](C63_DC00_SUSPENSION.md) et journaux locaux `scratch/c63-*.log`.
- **Limite** : six opcodes pris en charge par l'API autonome. Aucune suspension gameplay observée pendant le démarrage ELF.
- **Prochaine expérience** : capturer dans `bb-probe` un événement gameplay réel qui suspend, puis comparer reprise et mutations avant tout branchement natif. Traiter la transition Menu → Niveau dans un lot distinct.
- **Travail local à préserver** : sous-module `gpu/third_party/fsr-vulkan`, `.agents/`, présentation, captures et diagnostics existants dans `docs/preuves_avancement/` et `scratch/`, hors commit.

<!-- End of archived handoff -->


---

## 2026-11-17T20:47:39.104942+00:00

SHA-256: `92957d43ec25449b043c2b9ee5fcb24233b4e1f892ed86a4e52a43df694f2403`

# Travail en cours

- **Cible et branche** : C64, trace DC00 de référence dans `bb-probe` sur `dev-native`.
- **État validé** : dans « Par effraction », l'appel ELF `DcWait(0.5)` retourne 1, passe au statut 2 et reprend la même frame au compteur 4 après l'appel au compteur 3. L'argument ne change pas dans la copie transmise. C63 reste la preuve de reprise via l'API hôte.
- **Preuves** : [rapport C64](C64_DC00_TRACE_MUSEE.md), journaux locaux `scratch/c64-elf-run3/runtime.log` et `scratch/c64-elf-run4/runtime.log`. Les sondes temporaires ont été retirées.
- **Limite** : durée effective et mutations de l'ordonnanceur non mesurées. Le détour C actuel de `DcWait` retourne le statut 0.
- **Prochaine expérience** : mesurer l'horloge et les écritures de l'ELF autour de `DcWait`, puis comparer une attente native de durée connue. Garder Menu → Niveau dans un lot distinct. Utiliser les sondes de `bb-probe` sans LLDB et vérifier la fermeture du processus après chaque essai.
- **Travail local à préserver** : sous-module `gpu/third_party/fsr-vulkan`, `.agents/`, présentation, captures et diagnostics dans `docs/preuves_avancement/` et `scratch/`, hors commit.

<!-- End of archived handoff -->


---

## 2026-11-17T21:02:38.182404+00:00

SHA-256: `11119d3a2b63ff89f869ab703d912d9da4f5fb4fc97c3e2bec18a2e34f1b83bd`

# Travail en cours

- **Cible et branche** : C65, attente DC00 `DcWait` sur `dev-native`.
- **État validé** : l'ELF programme 0,5 et 1 s et retire les minuteurs aux ticks relatifs 155 et 302. Les deux frames reprennent au PC suivant. L'API native retient leur équivalent avec un tick de jeu à 300 Hz fourni par l'appelant.
- **Preuves** : [rapport C65](C65_DC00_WAIT.md), trace `scratch/c65-elf-run1/runtime.log` et assertions de l'API publique.
- **Limite** : le viewer n'alimente pas encore cette horloge et ne déclenche aucun script de scène par ce chemin. Les branches d'horloge locale et réseau de l'ELF restent à départager si un scénario l'exige.
- **Prochaine expérience** : connecter à cette API un tick de scène et une invocation DC00 prouvée dans le natif. Traiter Menu → Niveau dans un lot distinct. Fermer `bb-probe.exe` après chaque essai, sans LLDB.
- **Travail local à préserver** : sous-module `gpu/third_party/fsr-vulkan`, `.agents/`, présentation, captures et diagnostics dans `docs/preuves_avancement/` et `scratch/`, hors commit.

<!-- End of archived handoff -->


---

## 2026-11-17T21:34:08.944620+00:00

SHA-256: `18e589bb196e3db4e383a652dc9ac370bdd9ee82b8f7561848ee2c0962030595`

# Travail en cours

- **Cible et branche** : C66, lecture et exécution d'une action StateScript de scène sur `dev-native`.
- **État validé** : l'action `waiting/main` du musée est rattachée à la racine `0xc3430824` avec une chaîne de liens DC00 vérifiée. Le mode natif `museum-wait` exécute la vraie action avec le tick du viewer, en sus des tests à horloge pilotée.
- **Preuves** : [rapport C66](C66_DC00_SCENE_REPLAY.md), trace ELF `scratch/c66-elf-run1/runtime.log` et essais natifs dans `scratch/c66-native-*.log`.
- **Limite** : l'action est choisie explicitement dans le mode de diagnostic. L'événement qui fait entrer la scène dans `waiting` n'est pas encore porté.
- **Prochaine expérience** : mesurer le déclencheur et le changement d'état qui précèdent `waiting`, puis les relier à l'instance de scène. Garder Menu → Niveau dans un lot distinct. Fermer `bb-probe.exe` après chaque essai et utiliser les sondes intégrées sans LLDB.
- **Travail local à préserver** : sous-module `gpu/third_party/fsr-vulkan`, `.agents/`, présentation, captures et diagnostics dans `docs/preuves_avancement/` et `scratch/`, hors commit.

<!-- End of archived handoff -->


---

## 2026-11-17T22:10:28.946099+00:00

SHA-256: `2e0b25205642abe4cc68f8ef88a620724d2d5e16f797d679279ada4105ca51c8`

# Travail en cours

- **Cible et branche** : C67, déclencheur de l'état `waiting` sur `dev-native`.
- **État validé** : dans « Par effraction », la racine `0xc3430824` passe de `0x167d4e25` à `0x3ed2be7a`, puis l'action `0x32058` appelle `DcGo(waiting)` après le test « sous-tâche inactive et non terminée ». L'instance qui porte la piste et le minuteur est distincte de celle qui reçoit le changement d'état.
- **Preuves** : [rapport C67](C67_MUSEUM_WAITING_TRIGGER.md) et traces locales `scratch/c67-elf-run3/runtime.log`, `scratch/c67-elf-run4/runtime.log`.
- **Blocage précis** : le natif n'a pas encore de source pour la progression de `museum-courtyard-1-lower-balcony`. Le mode diagnostic C66 reste utilisable.
- **Prochaine expérience** : lire sa définition depuis `tasks.bin`, puis établir comment le jeu initialise ou restaure sa progression avant de brancher le changement d'état. Garder Menu → Niveau dans un lot distinct. Fermer `bb-probe.exe` après chaque essai, sans LLDB.
- **Travail local à préserver** : sous-module `gpu/third_party/fsr-vulkan`, `.agents/`, présentation, captures et diagnostics dans `docs/preuves_avancement/` et `scratch/`, hors commit.

<!-- End of archived handoff -->


---

## 2026-11-17T23:17:51.715537+00:00

SHA-256: `763715f3de98edde4774ed7c118f397ad39d27dcad535dabbb788d9543909cd6`

# Travail en cours

- **Cible et branche** : C68, origine de la progression de la sous-tâche du musée sur `dev-native`.
- **État validé** : `tasks.bin` relie `museum-courtyard-1-lower-balcony` à un mot d'état initial 0. Sur « Par effraction », `0xA57F40` appelle le même reset au démarrage et à la reprise. Le prédicat de C67 lit ensuite 0 sur ce nœud.
- **Preuves** : [rapport C68](C68_MUSEUM_TASK_STATE.md), lecteur local `scratch/c68_task_definition.py`, traces `scratch/c68-elf-run1/runtime.log` et `scratch/c68-elf-run2/runtime.log`.
- **Limite** : preuve limitée au nœud et à la sauvegarde mesurés. Pas de modèle natif général de restauration ni de chemin d'activation des prérequis.
- **Prochaine expérience** : charger ce nœud dans le natif, lui donner un état de progression possédé par la scène et tester le déclencheur C67 jusqu'à l'action C66. Fermer `bb-probe.exe` après chaque essai, utiliser les sondes intégrées sans LLDB.
- **Travail local à préserver** : sous-module `gpu/third_party/fsr-vulkan`, `.agents/`, présentation, captures et diagnostics dans `docs/preuves_avancement/` et `scratch/`, hors commit.

<!-- End of archived handoff -->


---

## 2026-11-19T17:16:58.474643+00:00

SHA-256: `9172a5a4ba74fa5ed7285bdceb02e42422b6b3cebcf20bb5d3cbb03694f9162b`

# Travail en cours

- **Cible active** : `C69` clos — décodage des paramètres d'émetteurs godrays depuis `dc2/part-module/part-menu.bin` (`u2_native_LoadMenuFxParamsFromPartModule` dans `fx_preview.h/.cpp`) et branchement dans `vulkan_temple_renderer.cpp`.
- **État validé** :
  - Découverte que `dc2/part-module/part-menu.bin` (`DC00` `0x44433030`) contient les émetteurs réels `menu-godray-barndoor` (`8.5 × 15..17 × ±1.2`, teinte `{1.0, 0.897, 0.721}`), `menu-godray-skinny-hres` (`{1.0, 0.8973, 0.721}` après courbe fade `0x30`) et `menu-light-dust`.
  - Implémentation de `u2_native_ParseMenuFxParamsFromPartModule` / `u2_native_LoadMenuFxParamsFromPartModule` dans `fx_preview.h/.cpp` et branchement dans `vulkan_temple_renderer.cpp`.
  - `src/u2_engine/u2_engine_tests.cpp` : 2 assertions sur les entrées invalides et le décodage de `dc2/part-module/part-menu.bin`.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` : `EngineTest PASSED: 897/897` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 877/877` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Prochaine étape** : Charger le nœud `tasks.bin` du musée (`museum-courtyard-1-lower-balcony`) côté natif avec état de progression et tester le déclencheur C67 jusqu'à l'action C66 (`waiting/main`).
- **Travail non enregistré** : `.agents/`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`, `scratch/build_unified_html.py`, `PRESENTATION_IA_AGENTIQUE.md` (à préserver, hors commit).

<!-- End of archived handoff -->


---

## 2026-11-19T17:24:25.361338+00:00

SHA-256: `8d7878140d36aeb139d79b170d2b3536e44c5f051fc3280e44c993ac7dadbe28`

# Travail en cours

- **Cible et branche** : `C70` clos — progression de tâche `tasks.bin` (`museum` → `museum-courtyard-1-lower-balcony`) et chaînage natif C67 → C66 (`waiting/main`) sur `dev-native`.
- **État validé** :
  - `src/u2_engine/ndlib/script/dc_script_loader.h/.cpp` : `U2NativeDcTaskSubnode`, `U2NativeDcMuseumTaskScene`, `u2_native_ParseDcTaskSubnode`, `u2_native_LoadDcTaskSubnode`, `u2_native_InitDcMuseumTaskScene`, `u2_native_EvaluateDcMuseumTaskPredicate`, `u2_native_RunDcMuseumTaskTrigger`.
  - `src/u2_engine/u2_engine_tests.cpp` : tests fonctionnels et cas limites C70 (état `0` → `waiting` `0xb2bef232`, suspension/reprise au tick `150`, états `1` / `2` / `3`, erreurs et bornes).
  - `PowerShell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : OK.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6` : `EngineTest PASSED: 911/911` (831 full-body), exit 0.
  - `PowerShell -ExecutionPolicy Bypass -File scratch/run_test.ps1 18` : `SelfTest PASSED: 886`, `EngineTest PASSED: 891/891` (831 full-body), `STOPPED_AFTER_TIMEOUT`.
- **Preuves** : [rapport C70](C70_NATIVE_MUSEUM_TASK_TRIGGER.md).
- **Limite** : dépendances d'activité de l'état `1` non portées (renvoie `std::nullopt`) ; replay sémantique C67 limité à `museum` / `0xba5c7494`.
- **Prochaine expérience** : établir les dépendances d'activité des nœuds `tasks.bin` et le routage des instances avant intégration dans la boucle de scène, ou poursuivre la résorption de la dette technique (`docs/DETTE_TECHNIQUE.md`).
- **Travail local à préserver** : sous-module `gpu/third_party/fsr-vulkan`, `.agents/`, présentation, captures et diagnostics dans `docs/preuves_avancement/` et `scratch/`, hors commit.

<!-- End of archived handoff -->


---

## 2026-11-19T17:31:40.887508+00:00

SHA-256: `406c8fd4bf0d89a377371f1659ec85c4295785acaae0ffa955d88cac3a61ca8b`

# Suivi courant

## Cible active
- Chantier C71 terminé : lecture bornée des arêtes de dépendance `tasks.bin` et évaluation de `task-subnode-active?` (`0xA5D6E0`) pour `museum-courtyard-1-lower-balcony` (`0xba5c7494`).

## État validé
- `dev-native` : C69 (`9c92cec`), C70 (`9474c7b`), C71 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `915/915` assertions passées.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `895/895`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C71_MUSEUM_TASK_DEPENDENCIES.md` : désassemblage `0xA5D6E0`, arête `0x85c8ddc7 -> 0xba5c7494` dans `dc1/ps4/tasks.bin`, bornes et tests.

## Incertitudes / Limites
- Groupes spéciaux `0x9cab8bc3` / `0xb02f292d` (`0xa5e5f0`) non implémentés (`std::nullopt`).
- Porte initiale niveau/joueur/Flynn avant `0x3ed2be7a` non reconstruite.

## Prochaine expérience
- Au choix : traiter un sous-nœud utilisant les groupes spéciaux `0xa5e5f0`, ou remonter la porte initiale niveau/joueur/Flynn avant `0x3ed2be7a` dans `museum`.

## Travail non enregistré
- Aucun après commit C71.

<!-- End of archived handoff -->


---

## 2026-11-19T20:46:35.775896+00:00

SHA-256: `0343e1930678e038ea0f4fb68d47651473b6215dab03bf17d7b37b5f9095d380`

# Suivi courant

## Cible active
- Chantier C72 terminé : traversée inter-racines `tasks.bin` (`0xA5E5F0`) pour `0x9cab8bc3` / `0xb02f292d` dans `task-subnode-active?`.

## État validé
- `dev-native` : C70 (`9474c7b`), C71 (`61b6bf9`), C72 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `915/915` assertions passées.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `895/895`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C72_INTER_ROOT_TASK_TRAVERSAL.md` : désassemblage `0xA5E5F0` / `0xA5F780`, traversée `root + 0x40`, bornes et tests.

## Incertitudes / Limites
- Porte initiale niveau/joueur/Flynn avant `0x3ed2be7a` dans `museum` non reconstruite.

## Prochaine expérience
- Remonter la porte initiale niveau/joueur/Flynn avant `0x3ed2be7a` dans `museum`, ou passer à la boucle Menu → Niveau en natif (`DETTE_TECHNIQUE.md`).

## Travail non enregistré
- Aucun après commit C72.

<!-- End of archived handoff -->


---

## 2026-11-19T20:51:52.906508+00:00

SHA-256: `2318a464bc0e7d0dd6864125eb4477fd88dcfcf27291713cae8a3b1d572134ed`

# Suivi courant

## Cible active
- Chantier C73 terminé : porte initiale `0x167d4e25` (`0x32038`) de `ss-museum.bin` reliée en natif jusqu'à `0x3ed2be7a`, `waiting` (`0xb2bef232`) et `waiting/main`.

## État validé
- `dev-native` : C71 (`61b6bf9`), C72 (`7e014fb`), C73 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `920/920` assertions passées.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `900/900`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C73_MUSEUM_INITIAL_GATE.md` : bytecode/constantes `0x32038` (`ss-museum.bin`), symboles ELF `0x4553458F`/`0xA93D2926`, et chaîne complète testée.

## Incertitudes / Limites
- `spawned_zones` / `spawned_objects` restent pilotés par l'état de scène sans couplage au streaming/spawner temps réel du viewer.

## Prochaine expérience
- Au choix : brancher la boucle Menu → Niveau en natif (`DETTE_TECHNIQUE.md`), ou ajouter un backend `SDL3 Audio` pour le menu, ou traiter un autre sous-système rendu (`e743d3d2` / skinned meshes).

## Travail non enregistré
- Aucun après commit C73.

<!-- End of archived handoff -->


---

## 2026-11-19T20:55:22.578596+00:00

SHA-256: `d99474342363c48e1246c5196b5267f0ef69403eb17828d9ec7394ba352c6bbf`

# Suivi courant

## Cible active
- Chantier C74 terminé : transition Menu → Niveau (`menu-temple` → `con-1-start`) branchée dans `uncharted2-native` (clavier, manette, souris et preset `PLAY`).

## État validé
- `dev-native` : C72 (`7e014fb`), C73 (`a0b732e`), C74 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `920/920` assertions passées.
- Test transition live (`BB_NATIVE_CAPTURE_PAGE=PLAY`, 4s) : `menu-temple` → `con-1-start` (75 meshes Vulkan, sortie `0`).
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `900/900`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C74_MENU_TO_LEVEL_TRANSITION.md` : détails `target_level`, bascule Vulkan et validation.

## Incertitudes / Limites
- `Continuer`, `Nouvelle partie` et `Commencer chapitre` pointent tous vers `con-1-start` ; `Charger une partie` reste différé sans `/savedata0`.

## Prochaine expérience
- Au choix : audio du menu (`SDL3 Audio`), sélection multi-niveaux par chapitre + retour menu (`Escape`/`Backspace`), ou rendu (`e743d3d2` / skinned meshes).

## Travail non enregistré
- Aucun après commit C74.

<!-- End of archived handoff -->


---

## 2026-11-19T20:58:57.991278+00:00

SHA-256: `4c657067f21febfdd19192267652a90b4182ee6425aa1cb148f496ed7b0d6772`

# Suivi courant

## Cible active
- Chantier C75 terminé : sélection multi-niveaux dans `PAGE_CHAPTERS` (5 niveaux) et retour au menu `menu-temple` (`F3` / `Backspace`).

## État validé
- `dev-native` : C73 (`a0b732e`), C74 (`9706bbf`), C75 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `922/922` assertions passées.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `902/902`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C75_MULTI_CHAPTER_AND_MENU_RETURN.md` : combo chapitre `PAGE_CHAPTERS`, retour `F3`/`Backspace` et validation.

## Incertitudes / Limites
- `Charger une partie` (`0xF7A5B490`) reste différé sans désérialisation `/savedata0`.

## Prochaine expérience
- Au choix : audio du menu (`SDL3 Audio`), passe brouillard/ciel dédiée (`e743d3d2` + `0x84adaaea`), ou skinned meshes / animation squelettique.

## Travail non enregistré
- Aucun après commit C75.

<!-- End of archived handoff -->


---

## 2026-11-19T21:05:50.024612+00:00

SHA-256: `28721907245c75d877fdcb924c1c2d7fbd5ac91d901df39474c8e08a475b2f6a`

# Suivi courant

## Cible active
- Chantier C76 terminé : couplage de `museum-courtyard-1` dans `engine_context.h` à `U2NativeDcMuseumTaskScene` (`0x167d4e25 -> 0x3ed2be7a -> waiting/main`).

## État validé
- `dev-native` : C74 (`9706bbf`), C75 (`284d620`), C76 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `922/922` assertions passées.
- Test live `museum-courtyard-1` + `museum-wait` (3s) : 565 meshes Vulkan, `resumed at tick=157 result=1`, sortie `0`.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `902/902`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C76_MUSEUM_SCENE_COUPLING.md` : couplage `init_museum_scene_if_needed()` et logs de validation.

## Incertitudes / Limites
- `player` et `flynn` ne sont pas encore instanciés comme entités dynamiques dans le viewer ; `spawned_objects` n'est injecté qu'en mode `BB_NATIVE_DC_REPLAY=museum-wait`.

## Prochaine expérience
- Au choix : audio du menu (`SDL3 Audio`), passe brouillard/ciel dédiée (`e743d3d2` + `0x84adaaea`), ou skinned meshes / animation squelettique.

## Travail non enregistré
- Aucun après commit C76.

<!-- End of archived handoff -->


---

## 2026-11-19T21:18:47.011573+00:00

SHA-256: `73645b37f8abf6228e5d69845e3157b26233678e0f004194276e03aaa9b02640`

# Suivi courant

## Cible active
- Chantier C77 terminé : résolution `actor27/ps4/` dans `PackageMgr` et décodage 3 pages / 17 skinned meshes de `costume-hero-flynn-heist.pak`.

## État validé
- `dev-native` : C75 (`284d620`), C76 (`1901cf6`), C77 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `923/923` assertions passées.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `903/903`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C77_ACTOR27_SKINNED_MESH_LOADING.md` : logs `PackageMgr` 3 pages (`0xAA7321C8`) et 17 meshes décodés.

## Incertitudes / Limites
- Skinned meshes décodés en bind-pose uniquement (poids/os et animation squelettique non portés).

## Prochaine expérience
- Au choix : audio du menu (`SDL3 Audio`), lecture `/savedata0` (`Charger partie`), ou placement d'acteurs personnages / skinning squelettique.

## Travail non enregistré
- Aucun après commit C77.

<!-- End of archived handoff -->


---

## 2026-11-19T21:24:35.433415+00:00

SHA-256: `3e59daea3ce562adabe2427e0889ddf67d4d710933ba5829314787cec984ddbd`

# Suivi courant

## Cible active
- Chantier C78 terminé : instanciation de Drake (`costume-hero-heist`) et Flynn (`costume-hero-flynn-heist`) dans `museum-courtyard-1` + transition automatique `0x167d4e25 -> 0x3ed2be7a`.

## État validé
- `dev-native` : C76 (`1901cf6`), C77 (`6e59f3a`), preuves (`d07c105`), C78 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `924/924` assertions passées.
- Test live `museum-courtyard-1` + `museum-wait` (3s) : 598 meshes Vulkan (dont 33 Drake+Flynn), `player=1 flynn=1`, `state=0x3ed2be7a`, `resumed at tick=154 result=1`, sortie `0`.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `904/904`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C78_MUSEUM_START_CHARACTERS.md` : spawners `continue-*-start-1`, 598 meshes Vulkan et transition DC automatique.

## Incertitudes / Limites
- Personnages placés en bind-pose sans animation squelettique ni contrôle joueur temps réel.

## Prochaine expérience
- Au choix : audio du menu (`SDL3 Audio`), lecture `/savedata0` (`Charger une partie`), ou animation squelettique / passe brouillard `e743d3d2`.

## Travail non enregistré
- Aucun après commit C78.

<!-- End of archived handoff -->


---

## 2026-11-19T21:41:49.581673+00:00

SHA-256: `50be518f398af9e7306eed5df30147bed9fa3afe3b4acc786f2e58344e5446eb`

# Suivi courant

## Cible active
- Chantier C79 terminé : décodage borné du flux d'indices de skinning `0x2204000C` (`uint8x4`) dans `GEOMETRY_1` (`costume-hero-flynn-heist.pak`).

## État validé
- `dev-native` : C77 (`6e59f3a`), preuves (`d07c105`), C78 (`4b4aade`), C79 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `924/924` assertions passées.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `904/904`, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- `docs/C79_SKINNING_STREAM_DECODE.md` : attribut `0x2204000C`, `FOREGROUND_SECTION_2` et validation.

## Incertitudes / Limites
- Poids de skinning, hiérarchie `FOREGROUND_SECTION_2` et pistes `anim-*.pak` non encore évalués sur GPU.

## Prochaine expérience
- Au choix : audio du menu (`SDL3 Audio`), lecture `/savedata0` (`Charger une partie`), ou passe brouillard/ciel `e743d3d2`.

## Travail non enregistré
- Aucun après commit C79.

<!-- End of archived handoff -->


---

## 2026-11-19T21:47:45.308471+00:00

SHA-256: `b5f36c5a7c127238f30ea0cc8680ac40fc17a8be04c739871f1946dcf8d29887`

# Suivi courant

## Cible active
- Chantier C80 terminé : branche ciel `d >= 1.0` du PS `0x84adaaea` dans `post.frag` / `vulkan_temple_renderer.cpp` avec preuves visuelles (`con-1-start` et `museum-courtyard-1`).

## État validé
- `dev-native` : C78 (`4b4aade`), C79 (`355b8ca`), C80 prêt pour commit.
- Build MSYS2 (`scratch/build_msys2.ps1`) : OK.
- Test natif (`scratch/run_native_test.ps1 6`) : code `0`, `EngineTest` `924/924` assertions passées.
- Test hybride (`scratch/run_test.ps1 18`) : `SelfTest` `886`, `EngineTest` `904/904`, `STOPPED_AFTER_TIMEOUT`.
- Preuves visuelles : `docs/preuves_avancement/2026-11-19/preuves_avancement.html` (4 captures embarquées), `provenance.json`, `docs/PREUVES_AVANCEMENT.md`.

## Preuves
- `docs/C80_SKY_FOG_BRANCH.md` et `docs/preuves_avancement/2026-11-19/c80-con1-sky.png` / `c80-museum-sky.png`.

## Incertitudes / Limites
- Paramètres de ciel issus de la capture `0x84adaaea` sans variation dynamique par niveau.

## Prochaine expérience
- Au choix : audio du menu (`SDL3 Audio`) ou lecture `/savedata0` (`Charger une partie`).

## Travail non enregistré
- Aucun après commit C80.

<!-- End of archived handoff -->


---

## 2026-11-19T21:58:59.813915+00:00

SHA-256: `8a5c41f86f1fa8acc3d1bd12c02ba02c65eae682e4adc89c0ba42250dd2c9518`

# État actuel du port PC Uncharted 2

## Cible active
- Branche : `dev-native`
- Dernier chantier terminé : **C81 — Décodage natif `FOREGROUND_SECTION_2` (table squelettique des acteurs)**.
- Prochain chantier suggéré : décoder les matrices de bind-pose / hiérarchie squelettique (`Skeleton` / `JOINT` bind matrices) associées aux hashes de `FOREGROUND_SECTION_2` pour préparer le skinning des personnages (`actor27/ps4/*.pak`), ou continuer l'intégration des personnages dans la scène native.

## État validé (C81)
- `u2_native_ReadForegroundSectionPreviewMulti` (`src/u2_engine/ndlib/render/ngen/geometry_preview.h/.cpp`) décode `FOREGROUND_SECTION_2` avec vérification stricte du type, du magic `0x12345`, de `count` (`1..512`), du nom de prototype et de la table `uint64_t[count]`.
- `u2_cpp_PackageMgr_GetNativeForegroundSectionPreview` (`src/u2_engine/ndlib/io/package_manager.h/.cpp`) expose un snapshot propriétaire thread-safe.
- `costume-hero-flynn-heist.pak` (64 joints, `Prototype0_costume_hero_flynn_heist`) et `costume-hero-heist.pak` (58 joints, `Prototype0_costume_hero_heist`) validés dans `u2_engine_tests.cpp`.
- Tests : `scratch/build_msys2.ps1` OK, `scratch/run_native_test.ps1 6` exit 0, `scratch/run_test.ps1 18` `SelfTest 886` + `EngineTest 906/906` + `STOPPED_AFTER_TIMEOUT`.
- Rapport : [docs/C81_FOREGROUND_SECTION_SKELETON.md](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/C81_FOREGROUND_SECTION_SKELETON.md).

<!-- End of archived handoff -->


---

## 2026-11-19T22:10:49.030344+00:00

SHA-256: `c9c34586d31924be155ce8fffe3042049b939204519425f75f06922931069630`

# État actuel du port PC Uncharted 2

## Cible active
- Branche : `dev-native`
- Dernier chantier terminé : **C82 — Décodage natif `JOINT_HIERARCHY` (noms, hashes, bind-poses locaux et matrices inverse bind-pose)**.
- Prochain chantier suggéré : afficher/placer les personnages décodés (`costume-hero-heist`, `costume-hero-flynn-heist`, etc.) avec leurs maillages et textures dans le viewer Vulkan (`uncharted2-native.exe`), ou décoder le rendu UI/texte du menu titre (`PAGE_ROOT_MAIN` avec `main.fnt`/`symbol3.fnt`).

## État validé (C82)
- `u2_native_ReadJointHierarchyPreviewMulti` (`src/u2_engine/ndlib/render/ngen/geometry_preview.h/.cpp`) décode `JOINT_HIERARCHY` (`magic == 0x12345`, blob `0x41480106`, noms + hashes + `local_scale/rotation/translation` + `inv_bind_rows[3][4]`).
- `u2_cpp_PackageMgr_GetNativeJointHierarchyPreview` (`src/u2_engine/ndlib/io/package_manager.h/.cpp`) expose un snapshot propriétaire thread-safe.
- `actor27/ps4/proto.pak` (230 joints, 204 animés, `0xef94465du`) et `actor27/ps4/yak.pak` (22 joints, `0xfb76752bu`) validés dans `u2_engine_tests.cpp`.
- Tests : `scratch/build_msys2.ps1` OK, `scratch/run_native_test.ps1 6` exit 0, `scratch/run_test.ps1 18` `SelfTest 886` + `EngineTest 909/909` + `STOPPED_AFTER_TIMEOUT`.
- Rapport : [docs/C82_JOINT_HIERARCHY_BIND_POSE.md](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/C82_JOINT_HIERARCHY_BIND_POSE.md).

<!-- End of archived handoff -->


---

## 2026-11-20T20:46:54.431429+00:00

SHA-256: `d6b857175301b4f241eecb9ac8b34c6d31cdc46e161a92baae1221cb6b9910aa`

# État actuel du port PC Uncharted 2

## Cible active
- Branche : `dev-native`
- Dernier chantier terminé : **C83 — Portage C++23 de `SplineTracker::GetCurrentRealDistance_m` (`0x00A23EC0`)**.
- Prochain chantier suggéré : rendre les personnages décodés (`costume-hero-heist`, etc.) ou l'overlay UI du menu titre (`PAGE_ROOT_MAIN`) dans le viewer Vulkan, ou poursuivre le portage moteur (`SplineTracker::GetCurrentPoint` `0x00A24140`).

## État validé (C83)
- `u2_cpp_SplineTracker_GetCurrentRealDistance_m` (`src/u2_engine/ndlib/anim/spline.h/.cpp`) enregistré à `0x00A23EC0` dans `s_hybrid_engine_detours` (`src/u2_engine/u2_engine_registry.cpp`).
- 4 assertions ELF trampoline ajoutées dans `src/u2_engine/u2_engine_tests.cpp` (`nullptr`, `wrap=0`, bornage non bouclé, modulo bouclé positif/négatif).
- Tests : `scratch/build_msys2.ps1` OK, `scratch/run_native_test.ps1 6` exit 0 (`81` détours engine), `scratch/run_test.ps1 18` `SelfTest 887` + `EngineTest 913/913` + `STOPPED_AFTER_TIMEOUT`.
- Rapport : [docs/C83_SPLINE_TRACKER_REAL_DISTANCE.md](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/C83_SPLINE_TRACKER_REAL_DISTANCE.md).

<!-- End of archived handoff -->


---

## 2026-11-20T21:14:39.193310+00:00

SHA-256: `114688469d049e4314d2b95d043761b9839585d5d6ab922847c8aa89da8b7d04`

# État actuel du port PC Uncharted 2

## Cible active
- Branche : `dev-native`
- Dernier chantier terminé : **C84 — Suppression des conventions viewer du menu (`menudrawer.cpp` / `menuhost.cpp`) + preuves visuelles**.
- Prochain chantier suggéré : rendre les personnages décodés (`costume-hero-heist`, etc.) avec skinning (`JOINT_HIERARCHY` C82 + `skin_indices` C79), ou remplacer les conventions viewer de matériaux/blend dans `TempleMaterial` (`EFFECT_TABLE` / `GEOMETRY_1`), ou porter `CatmullRomSpline::GetControlPoint` (`0x004685C0`) + `SplineTracker::GetCurrentPoint` (`0x00A24140`).

## État validé (C84)
- `menu_preview.h/.cpp` et `title_preview.h` alignés sur les règles ELF (`0x005A2695..0x005A6647`, `0x005BC3F2..0x005BC5A2`, `0x005A506E..0x005A53C8`).
- Tests : `scratch/build_msys2.ps1` OK, `scratch/run_native_test.ps1 6` exit `0` (`943/943`), `scratch/run_test.ps1 18` `SelfTest 887` + `EngineTest 923/923` + `STOPPED_AFTER_TIMEOUT`.
- Preuve visuelle réelle : [c84-menu-root.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/c84-menu-root.png) (`PAGE_ROOT_MAIN` 1920×1080).
- Rapport : [docs/C84_MENU_NATIVE_LAYOUT_OVERLAY.md](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/C84_MENU_NATIVE_LAYOUT_OVERLAY.md).

<!-- End of archived handoff -->


---

## 2026-11-20T21:57:23.476226+00:00

SHA-256: `960557913c29159ebd24a3b381fc41e27a8d8ee3b5450f772057a9607239c797`

# État actuel du port PC Uncharted 2

## Cible active
- Branche : `dev-native`
- Dernier chantier terminé : **C85 — Layout `PAGE_PROFILE` (après appui sur X) & pulsation `PAGE_ROOT_MAIN`**.
- Prochain chantier suggéré : rendre les personnages décodés (`costume-hero-heist`, etc.) avec skinning (`JOINT_HIERARCHY` C82 + `skin_indices` C79), ou remplacer les conventions viewer de matériaux/blend dans `TempleMaterial` (`EFFECT_TABLE` / `GEOMETRY_1`), ou porter `CatmullRomSpline::GetControlPoint` (`0x004685C0`) + `SplineTracker::GetCurrentPoint` (`0x00A24140`).

## État validé (C85)
- `PAGE_PROFILE` conserve le logo `UNCHARTED 2`, affiche `DÉMARRER` à gauche sans chevauchement, le bandeau horizontal pleine largeur et les prompts `(X) SÉLECTIONNER` / `(O) RETOUR`.
- `PAGE_ROOT_MAIN` anime `"Appuyer sur (X) pour commencer"` via `u2_native_EvalMenuPulseAlpha` (`0x005BE33C`).
- Tests : `scratch/build_msys2.ps1` OK, `scratch/run_native_test.ps1 6` exit `0`, `scratch/run_test.ps1 18` `SelfTest 887` + `EngineTest 939/939` + `STOPPED_AFTER_TIMEOUT`.
- Preuve visuelle réelle : [c85-menu-after-x.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/c85-menu-after-x.png).
- Rapport : [docs/C85_MENU_POST_START_LAYOUT_PULSE.md](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/C85_MENU_POST_START_LAYOUT_PULSE.md).

<!-- End of archived handoff -->


---

## 2026-11-20T22:12:46.073200+00:00

SHA-256: `7371459b791ded121cc70374b2d4e831fa19514c9b8e0ffbd093fa9d222fe832`

# État actuel du port PC Uncharted 2

## Cible active
- Branche : `dev-native`
- Dernier chantier terminé : **C86 — Passes exactes `DrawBox` (`0x005B8710`) dans le menu natif**.
- Prochain chantier suggéré : passer aux chantiers ingame/moteur avec notre protocole complet (`bb-probe` trace / audit complet ELF -> portage complet) : déplacement + collisions `COLLISION_DATA_HAVOK_BG`, skinning + lecture `ANIM`, audio SDL natif ou exécution de scripts `DC` sur niveau chargé.

## État validé (C86)
- `title_preview.h` reproduit les passes exactes de `DrawBox` (`0x005B8CD3`/`0x005B8DCE`, `0x005B9B03`/`0x005B9BF6`, `0x005BB677`/`0x005BB7F3`).
- Tests : `scratch/build_msys2.ps1` OK, `scratch/run_native_test.ps1 6` exit `0`, `scratch/run_test.ps1 18` `SelfTest 887` + `EngineTest 939/939` + `STOPPED_AFTER_TIMEOUT`.
- Preuve visuelle réelle : [c86-menu-drawbox.png](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/preuves_avancement/2026-11-20/c86-menu-drawbox.png).
- Rapport : [docs/C86_DRAWBOX_ELF_PASSES.md](file:///c:/Users/Yohan/Desktop/uncharted_pc-0.3.3/docs/C86_DRAWBOX_ELF_PASSES.md).

<!-- End of archived handoff -->


---

## 2026-11-20T22:29:50.790325+00:00

SHA-256: `64ef8b6122cdfb959517fc5404016dba3bc778e7b026dc41525671a780ebbf35`

# CURRENT_WORK

## Cible active
Chantier **C87 terminé** : décodage des indices parents (`0x41480106` opcode `0x0328`) et cinématique world-bind (`u2_native_ComputeJointWorldBindMatrices`).
Prochaine étape : **C88** — évaluation de pose animée / skinning des personnages `proto.pak` et `yak.pak`.

## État validé
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `950/950` assertions OK (dont C87 `yak.pak` 22/22 et `proto.pak` 0..200 `M_world * M_inv_bind == I` < `1e-4f`), `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C87_JOINT_HIERARCHY_PARENTS_KINEMATICS.md](docs/C87_JOINT_HIERARCHY_PARENTS_KINEMATICS.md)
- `src/u2_engine/ndlib/render/ngen/geometry_preview.h` / `.cpp`
- `src/u2_engine/u2_engine_tests.cpp`

## Incertitude / Limites
- `proto.pak` joints `201..203` et `204..229` (SRT big-endian sans `0x0328`) ne sont pas couverts par l'identité `M_world * M_inv_bind == I`.

## Prochaine expérience
- Auditer le décodage des palettes de skinning / animation clips (`yak.pak` / `proto.pak`) pour préparer C88.

## Travail non enregistré
- Aucun (changements C87 prêts à être commités atomiquement sur `dev-native`).

<!-- End of archived handoff -->


---

## 2026-11-20T22:50:10.720270+00:00

SHA-256: `cd8a0d302d9e3aa3df44d079899f69a25484d1a6d684fb844281140f8045afee`

# CURRENT_WORK

## Cible active
Chantier **C88 terminé** : décodage du bloc skinning `MeshDesc + 0x60` (`yak.pak`) et évaluation CPU LBS (`u2_native_ComputeSkinMatrices`, `u2_native_SkinPositionsLBS`).
Prochaine étape : **C89** — décodage d'un clip `ANIM` (`0x41430104`, ex. `idle` de `yak.pak`) et évaluation de pose animée.

## État validé
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `979/979` assertions OK (dont C88 `yak.pak` 4 submeshes / 2 930 sommets + invariance bind pose `< 1e-4f`, et C77/C79/C81 `costume-hero-flynn-heist.pak`), `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C88_SKINNING_BIND_EVALUATION.md](docs/C88_SKINNING_BIND_EVALUATION.md)
- `src/u2_engine/ndlib/render/ngen/geometry_preview.h` / `.cpp`
- `src/u2_engine/u2_engine_tests.cpp`

## Incertitude / Limites
- Les clips `ANIM` (`0x41430104`) ne sont pas encore décodés ; le remapping palette de `costume-hero-flynn-heist.pak` (stream `0x0C` vs `MeshDesc + 0x60`) reste à relier pour un skinning unifié.

## Prochaine expérience
- Auditer le format du blob `ANIM` (`0x41430104`) dans `yak.pak` (`0x2B60`) et `proto.pak` (`0x39130`) pour préparer C89.

## Travail non enregistré
- Aucun (changements C88 prêts à être commités atomiquement sur `dev-native`).

<!-- End of archived handoff -->


---

## 2026-11-20T22:59:28.389687+00:00

SHA-256: `96b07027896de50b5596897509f7fea9351413c7174b234a4c93896d6cb947e0`

# CURRENT_WORK

## Cible active
Chantier **C89 terminé** : décodeur `ANIM` (`0x41430104`, `0x0316`/`0x0318`) et évaluation de pose animée (`yak.pak` `idle`).
Prochaine étape : **C90** — résolution exacte `FOREGROUND_SECTION_2` (`22 * u32` vs `64 * u64`) et déblocage du skinning `costume-hero-flynn-heist.pak` (mapping `0x0C` / `MeshDesc + 0x60`).

## État validé
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `981/981` assertions OK (dont C89 `yak.pak` `idle`), `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C89_ANIM_CLIP_POSE_EVALUATION.md](docs/C89_ANIM_CLIP_POSE_EVALUATION.md)
- `src/u2_engine/ndlib/render/ngen/geometry_preview.h` / `.cpp`
- `src/u2_engine/ndlib/io/package_manager.h` / `.cpp`
- `src/u2_engine/u2_engine_tests.cpp`

## Incertitude / Limites
- `costume-hero-flynn-heist.pak` a `skin_indices` stream `0x0C` sans `skin_weights` associés ni palette de remapping vers les 230 joints de `proto.pak`.

## Prochaine expérience
- Auditer `FOREGROUND_SECTION_2` (`yak.pak` vs `costume-hero-flynn-heist.pak`) et l'attribut `skin_weights` / remapping de `costume-hero-flynn-heist.pak` pour C90.

## Travail non enregistré
- Aucun (changements C89 prêts à être commités et poussés sur `dev-native`).

<!-- End of archived handoff -->


---

## 2026-11-20T23:03:36.438946+00:00

SHA-256: `e5c1a5fc89806f91cb9d5053755e9c44beabb3e458f0d456a34498f85406ee8a`

# CURRENT_WORK

## Cible active
Chantier **C90 terminé** : skinning unifié (`global_skin_indices` + `skin_weights`) validé sur les 17 maillages (20 368 sommets) de `costume-hero-flynn-heist.pak` et sur `yak.pak`.
Prochaine étape : **C91** — rendu natif Vulkan du personnage skinné `yak.pak` en pose `idle` (avec textures réelles décodées) + preuve visuelle PNG/HTML autonome.

## État validé
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `982/982` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C90_FLYNN_UNIFIED_SKINNING.md](docs/C90_FLYNN_UNIFIED_SKINNING.md)
- `src/u2_engine/ndlib/render/ngen/geometry_preview.h` / `.cpp`
- `src/u2_engine/u2_engine_tests.cpp`

## Incertitude / Limites
- `git push` vers `Uncharted-TNDC-Recomp/dev-native` est bloqué par des fichiers `preuves_avancement.html` > 100 MB déjà présents dans l'historique antérieur (GH001).

## Prochaine expérience
- Ajouter un mode de rendu natif/capture `--preview-yak` (ou helper Vulkan) affichant le yak skinné en pose `idle` texturée, capturer le framebuffer réel PNG et mettre à jour `docs/preuves_avancement/2026-11-20/` (C91).

## Travail non enregistré
- Aucun (changements C90 prêts à être commités sur `dev-native`).

<!-- End of archived handoff -->


---

## 2026-11-20T23:11:33.954508+00:00

SHA-256: `bd4061b2303f678d846831272c91707f95b569e782edaed9747441c9952db57b`

# CURRENT_WORK

## Cible active
Chantier **C91 terminé** : rendu natif Vulkan du personnage skinné `yak.pak` en pose `idle` avec preuve visuelle PNG/HTML autonome (`c91-yak-idle.png`).
Prochaine étape : **C92** — décodage des canaux dynamiques multi-frames `ANIM` (`0x060b` / `0x041b` / `0x041c` ou pose `walk^idle`) dans `proto.pak` et rendu posé de `costume-hero-flynn-heist.pak`.

## État validé
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` (menu-temple) & `BB_NATIVE_LEVEL=yak` capture : exit `0`.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `1002/1002` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C91_YAK_SKINNED_IDLE_RENDER.md](docs/C91_YAK_SKINNED_IDLE_RENDER.md)
- [c91-yak-idle.png](docs/preuves_avancement/2026-11-20/c91-yak-idle.png)

## Incertitude / Limites
- Le sous-maillage corps de `yak.pak` (`Submesh1`) utilise une texture non décodée (`compressed-only=8`) ; `costume-hero-flynn-heist.pak` reste à poser/animer via `proto.pak`.

## Prochaine expérience
- Auditer et décoder `proto.pak` `ANIM` (`walk^idle` / pose `0x0316`+`0x0318` / `proto_jh`) et afficher `costume-hero-flynn-heist.pak` posé dans le viewer natif Vulkan (C92).

## Travail non enregistré
- Aucun (changements C91 prêts à être commités sur `dev-native`).

<!-- End of archived handoff -->


---

## 2026-11-20T23:15:38.519849+00:00

SHA-256: `1197e06d2d4cfef699de29d1c7d2bb881890f1585684fdb7e4236af954217146`

# CURRENT_WORK

## Cible active
Chantier **C92 terminé** : skinning des normales (`u2_native_SkinMeshLBS`), support des masques de canaux `ANIM` et garde `frame_count == 1 && dynamic_off == 0`.
Prochaine étape : **C93** — déblocage des textures `compressed-only` (`BC2`/`BC3`/dictionnaire) sur `yak.pak` (`Submesh1` corps du yak) + preuve visuelle PNG/HTML autonome.

## État validé
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` : exit `0`, fermeture propre.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `982/982` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C92_NORMAL_SKINNING_STATIC_ANIM_GUARD.md](docs/C92_NORMAL_SKINNING_STATIC_ANIM_GUARD.md)
- `src/u2_engine/ndlib/render/ngen/geometry_preview.h` / `.cpp`
- `src/u2_standalone/temple_preview.h`
- `src/u2_engine/u2_engine_tests.cpp`

## Incertitude / Limites
- `yak.pak` `Submesh1` (corps du yak) est actuellement uni bleu clair car sa texture fait partie des 8 textures `compressed-only` dans `yak.pak`.

## Prochaine expérience
- Auditer les 8 textures `compressed-only` de `yak.pak` (`TEXTURE_TABLE`) dans `texture_preview.cpp` pour décoder la texture corps du yak (C93) et capturer `c93-yak-textured.png`.

## Travail non enregistré
- Aucun (changements C92 prêts à être commités sur `dev-native`).

<!-- End of archived handoff -->


---

## 2026-11-20T23:25:07.137909+00:00

SHA-256: `321ac64594f16d0cf6114db3c482baa491e027d2e4efb69b4ab3c9c6cb936500`

# CURRENT_WORK

## Cible active
Chantier **C93 terminé** (fin de la série C89–C93) : décodage BC4 résident (`19/19` textures sur `yak.pak`), liaison `g_tNdFetchFurColorMap` et rendu Vulkan 4/4 sous-maillages texturés (`c93-yak-textured.png`).
Prochaine étape : **C94** — décodeur des canaux dynamiques multi-frames `ANIM` (`0x041b` / `0x041c`) sur `proto.pak` pour animer `costume-hero-flynn-heist.pak`.

## État validé
- `git diff --check` : OK.
- `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` (menu-temple) & `BB_NATIVE_LEVEL=yak` capture (`c93-yak-textured.png`) : exit `0`.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `983/983` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C93_YAK_FUR_COLOR_AND_BC4_DECODE.md](docs/C93_YAK_FUR_COLOR_AND_BC4_DECODE.md)
- [c93-yak-textured.png](docs/preuves_avancement/2026-11-20/c93-yak-textured.png)

## Incertitude / Limites
- `git push` vers `Uncharted-TNDC-Recomp/dev-native` est bloqué par des blobs `preuves_avancement.html` > 100 MB déjà présents dans l'historique antérieur (GH001).

## Prochaine expérience
- Auditer les opcodes dynamiques `0x041b` / `0x041c` dans `proto.pak` (`walk^idle`) pour animer les personnages humains multi-frames (C94).

## Travail non enregistré
- Aucun (changements C93 prêts à être commités sur `dev-native`).

<!-- End of archived handoff -->


---

## 2026-11-20T23:29:35.705809+00:00

SHA-256: `6959721476b16e481e50816728950342fe8aca70dc10a11c548f86de71540ea5`

# CURRENT_WORK

## Cible active
Chantier **C94 terminé** : décodeur `ANIM` multi-chunks statiques validé sur `proto.pak` (`204` joints animés).
Prochaine étape : **C95** — rendu posé et preuve visuelle Vulkan de `costume-hero-flynn-heist.pak` avec un clip `proto.pak` (`frame_count == 1`), en gérant proprement les joints `201..229`.

## État validé
- `git diff --check` & `scratch/build_msys2.ps1` : OK.
- `scratch/run_native_test.ps1 6` : exit `0`, `1004/1004` assertions OK.
- `scratch/run_test.ps1 18` : `SelfTest` 887 OK, `EngineTest` 831 détours DC + `984/984` assertions OK, `STOPPED_AFTER_TIMEOUT`.

## Preuves
- [C94_MULTI_CHUNK_ANIM_DECODER.md](docs/C94_MULTI_CHUNK_ANIM_DECODER.md)
- `src/u2_engine/ndlib/render/ngen/geometry_preview.cpp`
- `src/u2_engine/u2_engine_tests.cpp`

## Prochaine expérience
- Capturer et inspecter `costume-hero-flynn-heist.pak` posé via `proto.pak` `ANIM` (`c95-flynn-posed.png`) dans `docs/preuves_avancement/2026-11-21/`.

<!-- End of archived handoff -->


---

## 2026-11-20T23:33:10.060457+00:00

SHA-256: `8a7033b56b1a45c9922aa7ed77d612b167914d91b4b8804afbb20a6f324c71a4`

# Suivi courant

## Cible active
- **C96** : Évaluation animée multi-frames `ANIM` (`0x41430104`, `frame_count > 1`) et sélection d'animation (`BB_NATIVE_ANIM`) dans `TemplePreview` + assertions `u2_engine_tests.cpp`.

## État validé (C95)
- `costume-hero-flynn-heist.pak` skinné en pose `ANIM 'idle'` de `proto.pak` (`17/17` sous-maillages, `20 368` sommets, `28 500` triangles), garde `skin_mats[201..] = I` et cadrage `cam_radius = max(1.5f, raw_radius * 1.25f)`.
- Capture validée : `docs/preuves_avancement/2026-11-21/c95-flynn-posed.png`.
- Natif (`menu-temple`) exit `0` ; Hybride 18s `SelfTest 887 OK`, `EngineTest 831 DC + 984/984 OK`.

## Prochaine expérience
- Implémenter l'évaluation par frame / interpolation `ANIM` pour clips multi-frames et ajouter les assertions dans `u2_engine_tests.cpp`.

<!-- End of archived handoff -->


---

## 2026-11-20T23:36:16.251327+00:00

SHA-256: `cbad216d4e59d6f3651243f1c89662c01195619a801585fc4fd41b770f5932b9`

# Suivi courant

## Cible active
- **C97** : Nathan Drake (`costume-hero-heist.pak`) — décodage, skinning `proto.pak`, assertions `u2_engine_tests.cpp` et rendu posé Vulkan (`c97-drake-posed.png`).

## État validé (C96)
- `u2_native_EvaluateAnimPoseBlended` (SRT + NLERP plus court chemin) implémenté et validé dans `u2_engine_tests.cpp` (`bind -> idle` sur `proto.pak` à `alpha = 0.0, 0.5, 1.0`).
- `BB_NATIVE_ANIM` et `BB_NATIVE_ANIM_BLEND` pris en charge dans `temple_preview.h`.

## Prochaine expérience
- Vérifier `costume-hero-heist.pak` (Nathan Drake) dans `u2_engine_tests.cpp` et capturer `c97-drake-posed.png`.

<!-- End of archived handoff -->


---

## 2026-11-20T23:40:03.798913+00:00

SHA-256: `1eab1c132d1c98efefb90ebc78a6db9d1689577762aa331ccb83c70e75a22309`

# Suivi courant

## Cible active
- **C98** : Skinning des `start_chars` (Drake & Flynn) dans la scène réelle `museum-courtyard-1` (`temple_preview.h`) via `proto.pak` `ANIM 'idle'` + preuve visuelle `c98-museum-posed-chars.png`.

## État validé (C97)
- `costume-hero-heist.pak` (Nathan Drake) : `16/16` sous-maillages skinnés (`19 893` sommets, `28 055` triangles), capture `docs/preuves_avancement/2026-11-21/c97-drake-posed.png` validée.

## Prochaine expérience
- Appliquer `u2_native_SkinMeshLBS` sur `start_chars` dans `temple_preview.h` lors du chargement des personnages de niveau (`museum-courtyard-1`).

<!-- End of archived handoff -->


---

## 2026-11-21T11:04:40.117139+00:00

SHA-256: `1b9b9de7dbc4f89a07040a08084de3df6423a29d1e764269ee5ed6b394790764`

# Suivi courant

## État validé (C94–C98)
- **C94** (`906dc4e`) : Décodage `ANIM` statique multi-chunk (`chunk_count <= 4`) dans `u2_native_ReadAnimPreviewMulti` (`proto.pak` `idle`, 204 joints).
- **C95** (`becee9c`) : Rendu posé de `costume-hero-flynn-heist.pak` (`ANIM 'idle'` `proto.pak`, garde `skin_mats[201..] = I`, cadrage `cam_radius = max(1.5, raw_radius*1.25)`), preuve `c95-flynn-posed.png`.
- **C96** (`6870c69`) : Interpolation de poses `u2_native_EvaluateAnimPoseBlended` (SRT + NLERP plus court chemin) et sélection `BB_NATIVE_ANIM` / `BB_NATIVE_ANIM_BLEND`.
- **C97** (`73229aa`) : Validation et capture posée de Nathan Drake (`costume-hero-heist.pak`, `16/16` meshes, `19 893` sommets, `28 055` triangles), preuve `c97-drake-posed.png`.
- **C98** : Skinning des `start_chars` (Drake + Flynn, `33/33` meshes) dans `u2_native_LoadLevelStartCharacters` avant placement monde (`museum-courtyard-1`), preuve `c98-museum-posed-chars.png`.

## Prochaine expérience
- Décoder les clips `ANIM` dynamiques multi-frames (`frame_count > 1`) et charger les `.pak` de tête (`head-*`) pour compléter Drake et Flynn.

<!-- End of archived handoff -->


---

## 2026-11-21T11:12:24.023226+00:00

SHA-256: `46769379c546c29a4a05f93c55c7686a9bdcdb1f226539a6acd3b027364280d5`

# Suivi courant

## État validé (Phase 1 — Extraction & Restauration Globale)
- Plan documenté dans `docs/ASSET_RESTORATION_PLAN.md` et audit global dans `docs/PHASE1_GLOBAL_ASSET_AUDIT.md`.
- Parseur de manifest `pak22_ps4.txt` implémenté (`u2_native_ReadPakManifest`, `u2_native_LoadPakManifest`, résolution `-ingame` -> `-ingame10`) dans `package_manager.cpp` et validé dans `u2_engine_tests.cpp` (`446` niveaux, `con-1-start-ingame`, `convoy-rock`).
- Audit structurel confirmé sur `2 065 / 2 065` `.pak` (`pak22/ps4` + `actor27/ps4`, `1,61 Gio` VRAM) : `100 %` non compressés (`kind == 0`), `2..43` pages, `<= 2 Mio/page`.

## Prochaine expérience (Phase 2)
- Ajouter un extracteur/auditeur C++ (relocalisant les pages) pour lister tous les `TEXTURE_TABLE` `(format, flags, layout_tag)` et exporter les textures en **PNG + DDS**.

<!-- End of archived handoff -->


---

## 2026-11-21T11:25:30.008591+00:00

SHA-256: `58794f0b1d8eb0c9a3325e0d1b82db192c9629b94a067419241c89bccbb074ea`

# Suivi courant

## État validé (Pré-requis Phase 2 terminé)
- Lecteur *stateless* `u2_native_InspectPakStateless` + CLI `--audit-paks` validés sur **`2 065 / 2 065` `.pak` (`failed=0`, `68 810` textures)** et croisement manifest↔disque (`pak22/ps4` & `actor27/ps4`).
- Aucun BC7/BC6H : les 68 810 textures sont uniquement en **BC1 (`71/72`)**, **BC3 (`77/78`)**, **BC4 (`80`)**, **BC5 (`83`)** et **BGRA8 (`87/91`)**.
- Natif `1009/1009` (`run_native_test.ps1 6` exit `0`) ; Hybride 18s `SelfTest 887 OK`, `EngineTest 831 DC + 989/989 OK`.

## Prochaine expérience (Phase 2)
- Ajouter le décodage **BC3 (`77/78`)** + `layout_tag=3` + `layers=2` et implémenter l’export **PNG + DDS** des textures.

<!-- End of archived handoff -->


---

## 2026-11-21T13:46:51.946711+00:00

SHA-256: `c7742d389791e2898f26415afb1199b3c103155f8648afc5adc784da873050c3`

# Suivi courant

## État validé (Phase 2 — Extracteur de Textures PNG + DDS)
- Module dédié créé dans `src/u2_asset_export/` (`texture_exporter.h` / `texture_exporter.cpp`), sortie par défaut dans `extracted_assets/textures/` (ajouté à `.gitignore`).
- Décodage **BC3 (`77/78`)**, `BC4 0x010F0000` et dé-swizzle linéaire `u2_native_UnswizzleThinToLinear` ajoutés dans `texture_preview.cpp`.
- Option CLI `--export-textures [dossier]` ajoutée dans `src/u2_standalone/main.cpp`.

## Prochaine expérience (Phase 3)
- Ajouter l'extracteur 3D **glTF 2.0 (`.glb`)** dans `src/u2_asset_export/` (`GEOMETRY_1` + `JOINT_HIERARCHY` + poids LBS + textures PNG liées) et décoder les `ANIM` multi-frames.

<!-- End of archived handoff -->


---

## 2026-11-21T14:02:48.403000+00:00

SHA-256: `f580a64d780b61a3baf18fc01fa5fe39958f8a5d0e46c30b76df90f311e7d7b4`

# Suivi courant

## État validé (Phase 2+ — Textures `layout_tag=3` & `layers=2` extraites)
- `u2_native_DecodeResidentTextureForExport` ajouté dans `texture_preview.{h,cpp}` et `--export-missing-textures` dans `texture_exporter.{h,cpp}` / `main.cpp`.
- Extraction des textures manquantes exécutée : **`742` nouveaux PNG + `742` nouveaux DDS** écrits dans `extracted_assets/textures/` (`skipped = 0`, total cumulé **`66 146` PNG + `66 146` DDS**).
- Validation : `git diff --check` OK ; `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`1011/1011`) ; `run_test.ps1 18` `SelfTest 887 OK`, `EngineTest 831 DC + 991/991 OK`, `STOPPED_AFTER_TIMEOUT`.
- Limite : `menu.pak` (`129,6 Mo` VRAM) n’est pas encore extrait via `export_pak_stateless_missing` (`RelocatePages` / `pending=60`).

## Prochaine expérience (Phase 3)
- Implémenter l’export 3D **glTF 2.0 (`.glb`)** dans `src/u2_asset_export/` (`GEOMETRY_1` + `JOINT_HIERARCHY` + poids LBS + textures PNG).

<!-- End of archived handoff -->


---

## 2026-11-21T14:21:13.800004+00:00

SHA-256: `e2810ab2bbf8d0d0b9d2b76236f152deed181e75eb29d5d587cc2f72a244ad40`

# Suivi courant

## État validé (Phase 3 — Extracteur 3D glTF 2.0 `.glb` + `.json`)
- Module `src/u2_asset_export/gltf_exporter.{h,cpp}` + option CLI `--export-glb [dossier]` implémentés et validés.
- Vérification complète Phase 2 : `66 319` PNG (`0` invalide) + `66 319` DDS (`0` invalide) dans `extracted_assets/textures/` (`109 487,9 Mio`).
- Vérification complète Phase 3 : **`1 435` `.glb` (`GLB_BAD=0`) + `333` `.json` (`JSON_BAD=0`)** dans `extracted_assets/models/` (`2 407,8 Mio`), dont `102/102` trésors `u2t-*`, `56 100` maillages, `919` squelettes, `425` animations.
- Validation : `git diff --check` OK ; `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`1012/1012`) ; `run_test.ps1 18` `SelfTest 887 OK`, `EngineTest 831 DC + 992/992 OK`.

## Prochaine expérience (Phase 4)
- Décoder/exporter les assets audio (`sound1/` → WAV), vidéo (`movie1/` → MP4) et tables binaires (`dc1/`, `dc2/`, `menu.bin`, `*.common` → JSON).

<!-- End of archived handoff -->


---

## 2026-11-21T14:46:25.947462+00:00

SHA-256: `3dc1728e77dfbcc424a00246e453e78b775069b1ea48f11f955c922e8e5e1365`

# Suivi en cours

## Cible active
- Phase 4 de [docs/ASSET_RESTORATION_PLAN.md](ASSET_RESTORATION_PLAN.md) : extraction complète hors-`.pak` (audio `.xvag`/`.vag` -> `.wav`, vidéos `.bsf` -> `.mp4`, textes/menus/polices -> `.json`/`.png`, tables `dc1`/`dc2` `00CD` -> `.json`).

## État validé
- `--export-phase4` validé sur `CUSA02343` (`extracted_assets/`) :
  - `text_json=67`, `font_png=2`, `dc_json=182`, `xvag_wav=755`, `vag_wav=10`, `audio_fail=4` (les 4 `.xvag` `codec=6` non-ATRAC9), `mp4=48`, `mp4_fail=0`.
  - Vérification d'intégrité sur `extracted_assets/` : `wav=755 bad=0`, `mp4=48 bad=0`, `text_json=67`, `png=2 bad_png=0`, `dc_json=182`, `bad_json=0`.
- `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `EngineTest` (`1013/1013`), `git diff --check` validés.

## Incertitude / Limite
- `4` fichiers `.xvag` utilisent `codec=6` (PS-ADPCM/HEVAG stéréo, hors `LibAtrac9`) et restent non décodés en `.wav`.

## Prochaine expérience
- Décider si les `4` `.xvag` `codec=6` nécessitent un décodeur PS-ADPCM stéréo dédié ou passer à la suite du port natif.

<!-- End of archived handoff -->


---

## 2026-11-21T14:51:03.374132+00:00

SHA-256: `2bfad4cc3a235b3f12ac10240a07a82f766f4405069e4308f5c0586c485216cb`

# Suivi en cours

## Cible active
- **C99 — Boucle principale & `JobSystem` multi-thread configurable** dans [job_system.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/job_system.h) / [job_system.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/job_system.cpp) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h).

## État validé
- Architecture fidèle à la PS4 par défaut (`CpuProfile::Ps4Baseline` -> `6` workers `NdJobWorkerThread` + `2` workers I/O `SceFiosIO`/`Zlib`, avec `AllocStack` TLS par worker sous ABI SysV).
- Extension configurable pour PC multi-cœurs : profils `--cpu-profile ps4|balanced|max` (`BB_NATIVE_CPU_PROFILE`), `--job-workers <N>` (`BB_NATIVE_JOB_WORKERS`), `max_workers` (64 par défaut).
- Testé sur machine 28 threads : `ps4-baseline` résout `6`+`2`, `pc-balanced` résout `26`+`4` (`HEADLESS_EXIT=0`).
- `EngineTest` : `1019/1019` assertions (`+6` assertions `C99 JobSystem`), `SelfTest` `887`, `run_native_test.ps1 6` exit `0`, `run_test.ps1 6` `STOPPED_AFTER_TIMEOUT`.

## Incertitude / Limite
- `JobSystem` est démarré et pompé (`pump_main_thread`) dans `EngineContext`, mais les tâches lourdes de la boucle (streaming `.pak` I/O, `ANIM` 60 Hz, `ProcessMgr`) ne lui sont pas encore dispatchées.

## Prochaine expérience
- Dispatcher le chargement asynchrone (streaming `.pak` / audio `.xvag`) ou le skinning/`ANIM` 60 Hz sur `JobSystem::parallel_for` / `JobLane::IoStreaming`.

<!-- End of archived handoff -->


---

## 2026-11-21T14:58:44.339784+00:00

SHA-256: `83947209360669a160ea46bcef83f9f708a51b679080bd7f62168ebf8e94ae72`

# Suivi en cours

## Cible active
- **C100 — Chargement asynchrone des niveaux sur `JobLane::IoStreaming`** dans [temple_preview.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h).

## État validé
- `TemplePreview::load()` découpé sans duplication en `prepare_level()` (pur CPU/I/O : `.pak`, géométrie, `ANIM`/skinning, acteurs, textures/mipmaps) et `commit_prepared_level()` (upload Vulkan/SDL sur thread principal).
- `EngineContext::request_level_async()` déporte `prepare_level()` sur `JobLane::IoStreaming` et poste `commit_prepared_level()` sur `pump_main_thread()`, utilisé lors des transitions menu -> niveau et retour `menu-temple`.
- `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, `SelfTest 887`, `EngineTest 831` / `999/999`), `git diff --check` validés.

## Incertitude / Limite
- `commit_prepared_level()` (création session Vulkan + upload des mipmaps GPU) reste synchrone sur le thread principal lors de l'arrivée du callback.
- Les animations `ANIM` 60 Hz et le streaming audio `.xvag` ne sont pas encore dispatchés dans la boucle temps réel.

## Prochaine expérience
- C101 : Évaluation `ANIM` 60 Hz + skinning parallèle via `JobSystem::parallel_for`, ou streaming audio `.xvag` (`LibAtrac9` sur `JobLane::IoStreaming` -> SDL3/WASAPI).

<!-- End of archived handoff -->


---

## 2026-11-21T15:16:58.937573+00:00

SHA-256: `c3b44acef7a587173412cc112c654203439d8500eb68563b5ab9dd5ddafb31c7`

# Suivi en cours

## Cible active
- **C101 — Suivi réel du login `.pak` & boucle `ProcessMgr` continue** dans [package_manager.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp), [process_system.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/game/script/process_system.cpp) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h).

## État validé
- `PackageMgr` suit chaque entrée de catalogue (`login_states`) lors du décodage (`LEVEL_INFO_1`, `LEVEL_OFFSET_1`, `EFFECT_TABLE`, `LIGHT_TABLE_1`, `COLLISION_DATA_HAVOK_BG`, `CAMERA_TABLE_1`, `GEOMETRY_1`, `FOREGROUND_SECTION_2`, `JOINT_HIERARCHY`, `ANIM`, `TEXTURE_TABLE`) et expose `u2_cpp_PackageMgr_GetLoginStatus()`.
- `u2_cpp_ProcessMgr_StepScriptUpdates(mgr, dt)` parcourt les process script enregistrés dans `0x0115F1A0` à chaque frame dans `EngineContext::run_loop()`.
- Validation : `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, `SelfTest 887`, `EngineTest 831` / `1003/1003`), `git diff --check`.

## Incertitude / Limite
- `u2_cpp_ProcessMgr_StepScriptUpdates` recense et cadence les process enregistrés sans encore exécuter automatiquement leurs callbacks `ScriptCode` individuels hors `museum-wait`.
- Les types `LEVEL_PATS_1`, `DEBUG_INFO_1`, `SOUND_BANK_TABLE` restent non loggés côté natif.

## Prochaine expérience
- C102 : Streaming audio temps réel (`.xvag` `LibAtrac9` sur `JobLane::IoStreaming` -> SDL3/WASAPI) ou animation `ANIM` 60 Hz via `JobSystem::parallel_for`.

<!-- End of archived handoff -->


---

## 2026-11-21T15:25:07.785679+00:00

SHA-256: `ab1f1e687d8120a8d15d45ffb7f57ab03fc702c244316b968a111c1c59da96aa`

# Suivi en cours

## Cible active
- **C102 — Login complet catalogue `.pak` (`SOUND_BANK_TABLE` / `LEVEL_PATS_1` / `DEBUG_INFO_1` / `PACKAGE_ITEM_LOOKUP` / `ARTGROUP_DATA`) & reprise `ScriptCode` dans `ProcessMgr_StepScriptUpdates`** dans [level_resources.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/game/loading/level_resources.cpp), [package_manager.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/io/package_manager.cpp) et [process_system.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/game/script/process_system.cpp).

## État validé
- `u2_native_VerifyCatalogMetadataItem()` valide et enregistre `SOUND_BANK_TABLE`, `LEVEL_PATS_1`, `DEBUG_INFO_1`, `PACKAGE_ITEM_LOOKUP` et `ARTGROUP_DATA` (`menu-temple` atteint `10/10` entrées loggées).
- `u2_cpp_ProcessMgr_RegisterDcExecution()` + `u2_cpp_ProcessMgr_StepScriptUpdates()` reprennent automatiquement les exécutions `U2NativeDcExecution` suspendues à 300 Hz ticks et les retirent à la complétion.
- Validation : `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, `SelfTest 887`, `EngineTest 831` / `1004/1004`), `git diff --check`.

## Incertitude / Limite
- `u2_native_VerifyCatalogMetadataItem()` valide le type/nom catalogue de `SOUND_BANK_TABLE`/`LEVEL_PATS_1`/`DEBUG_INFO_1` sans encore instancier leurs structures internes complètes.

## Prochaine expérience
- C103 : Streaming audio temps réel (`.xvag` `LibAtrac9` sur `JobLane::IoStreaming` -> SDL3/WASAPI) ou animation `ANIM` 60 Hz via `JobSystem::parallel_for`.

<!-- End of archived handoff -->


---

## 2026-11-23T20:51:51.012045+00:00

SHA-256: `32a9ddcbf9c8a69fbfa30146cd1a30971b669797bbe9645628670a94c2141181`

# Suivi en cours

## Cible active
- **C103 — Lecteur vidéo `.bsf` natif in-engine (FFmpeg H.264 -> RGBA32 SDL3/Vulkan)** dans [bsf_decoder.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/video/bsf_decoder.h), [bsf_decoder.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/video/bsf_decoder.cpp) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h).

## État validé
- `u2::engine::BsfVideoDecoder` ouvre et décode les flux H.264 Annex-B bruts `.bsf` (résolution `/app0/...` via `runtime_file_translate`) vers RGBA32 via `libavformat`/`libavcodec`/`libswscale`.
- `EngineContext` supporte `BB_NATIVE_MOVIE=<nom.bsf>` et la touche `F4` (`intro-cliffhanger.bsf` 1920x1080 @ 60 fps lu plein écran, `ESC`/`Space`/`Return` pour passer).
- Validation : `scratch/build_msys2.ps1`, `BB_NATIVE_MOVIE=intro-cliffhanger.bsf --timeout 3` (`MOVIE_EXIT=0`, `EngineTest 1027/1027`), `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`, `SelfTest 887`, `EngineTest 831` / `1007/1007`), `git diff --check`.

## Incertitude / Limite
- `BsfVideoDecoder` décode uniquement la piste vidéo H.264 (les `.bsf` n'ont pas de piste audio intégrée ; l'audio synchronisé `.xvag` reste à brancher).

## Prochaine expérience
- C104 : Streaming audio temps réel (`LibAtrac9` sur `JobLane::IoStreaming` -> SDL3/WASAPI) ou animation `ANIM` 60 Hz via `JobSystem::parallel_for`.

<!-- End of archived handoff -->


---

## 2026-11-23T20:59:54.574760+00:00

SHA-256: `3ee3e8f664981f194ead89135fdf50db98833e0ba8eeccdda18c235ff3850e2f`

# Suivi en cours

## Cible active
- **C104 — Alignement `App::Init` : `AudioFile_Initialize`, `SaveWorker` asynchrone & streaming audio `.xvag` temps réel (LibAtrac9 -> SDL3 Audio)** dans [xvag_stream.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/audio/xvag_stream.h), [xvag_stream.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/audio/xvag_stream.cpp) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h).

## État validé
- `u2::engine::XvagStreamDecoder` décode les `.xvag` ATRAC9 en streaming PCM16 (`read_pcm`, `rewind`, boucle).
- `EngineContext::initialize()` aligne le démarrage sur `App::Init` : appelle `u2_cpp_AudioFile_Initialize`, lance `SaveWorker` sur `JobLane::IoStreaming` (`[U2 Native SaveWorker] ready profile=1 campaign=1`), et démarre le streaming audio SDL3 sur `088_Uncharted2_TitleCard.xvag` (`48000 Hz, 4 ch`, touche `M` pour mute/unmute).
- Validation : `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`), `git diff --check`.

## Incertitude / Limite
- La musique du menu joue en boucle sans encore changer automatiquement selon le niveau chargé ni mixer plusieurs pistes/SFX simultanés (`AudioFile` / `snd_stream`).

## Prochaine expérience
- C105 : Animation temps réel `ANIM` 60 Hz + skinning parallèle via `JobSystem::parallel_for`, ou changement dynamique de piste musicale/ambiance lors des transitions de niveau.

<!-- End of archived handoff -->


---

## 2026-11-23T21:06:04.482063+00:00

SHA-256: `7675a4ed137386953547a0e15f3f71d18a539ab5e60e6a15e4074f903932b8a0`

# Suivi en cours

## Cible active
- **C105 — Bascule musicale & audio cinématique dynamique par niveau (`.xvag`)** dans [xvag_stream.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/audio/xvag_stream.h), [xvag_stream.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/audio/xvag_stream.cpp) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h).

## État validé
- `u2_native_ResolveLevelMusicPath()` associe chaque niveau (`menu-temple` -> `088_Uncharted2_TitleCard.xvag`, `con-1-start`/`con-2-mid` -> `079_TrainRun.xvag`, `museum-courtyard-1` -> `078_Stealth.xvag`, `gompa-entrance` -> `064_LongGompa.xvag`, `dig-01-approach` -> `082_DigSiteCombat.xvag`, autres -> `086_TempleExplore.xvag`).
- `u2_native_ResolveMovieAudioPath()` associe `intro-cliffhanger.bsf` à `/app0/u2data/build/main/sound1/streams/cliffhanger-audio-v1-18fr.xvag` et restaure la musique du niveau à l'arrêt de la cinématique.
- Validation : `scratch/build_msys2.ps1`, `EngineTest 1032/1032` (0 échec), `BB_NATIVE_CAPTURE_PAGE=PLAY` (`079_TrainRun.xvag` + `con-1-start`), `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`), `git diff --check`.

## Incertitude / Limite
- Seule la cinématique `intro-cliffhanger.bsf` a un mapping audio explicite pour l'instant ; pas encore de mixeur multi-canaux ni de fondu enchaîné entre pistes.

## Prochaine expérience
- C106 : Animation temps réel `ANIM` 60 Hz + skinning parallèle via `JobSystem::parallel_for` ou Phase 5 Modding (`mods/`).

<!-- End of archived handoff -->


---

## 2026-11-23T21:15:58.938955+00:00

SHA-256: `e3119f988c2b156ef51aba9ee1e1a645aed4f57c8759b0c582764689a793d2a9`

# Suivi en cours

## Cible active
- **C106 — Ergonomie Menu ↔ Niveau & contrôle manette en jeu** dans [temple_preview.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/temple_preview.h) et [engine_context.h](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_standalone/engine_context.h).

## État validé
- Retour propre au menu principal (`menu-temple`) sur `ESC` / `Start` depuis un niveau chargé (ou réaffichage du menu sur `menu-temple`), au lieu de fermer l'application.
- Activation automatique de la caméra libre (`set_free_camera(true)`) lors du chargement asynchrone d'un chapitre depuis le menu.
- Contrôle complet de la caméra libre à la manette (`LEFTX`/`LEFTY` déplacement, `RIGHTX`/`RIGHTY` rotation, `LB`/`RB` vertical, `L3`/`Croix` sprint, `Triangle`/`Y` toggle caméra libre).
- Validation : `scratch/build_msys2.ps1`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`), `git diff --check`.

## Incertitude / Limite
- La caméra reste une caméra libre viewer sans collision Havok ni contrôle d'un personnage jouable (Nathan Drake).

## Prochaine expérience
- C107 : Animation temps réel `ANIM` 60 Hz + skinning parallèle via `JobSystem::parallel_for` ou Phase 5 Modding (`mods/`).

<!-- End of archived handoff -->


---

## 2026-11-23T21:18:16.998166+00:00

SHA-256: `04a40a077359068dde40ebb37fba00d8a53322a14f2b46d155d55dae19e3a554`

# Suivi en cours

## Cible active
- **C106b — Correctif décodage audio `.xvag` via FFmpeg `AV_CODEC_ID_ATRAC9` + `libswresample` stéréo** dans [xvag_stream.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/audio/xvag_stream.cpp).

## État validé
- Cause trouvée du silence sur `088_Uncharted2_TitleCard.xvag` (1m42s), `079_TrainRun.xvag` et `078_Stealth.xvag` : `LibAtrac9` s'arrêtait après `1024 frames` (0.02 s de silence) sur des blocs `0x01` internes, et la sortie 4 canaux n'était pas downmixée pour les périphériques stéréo Windows.
- `XvagStreamDecoder` utilise désormais `libavformat` (AVIO mémoire sur le `RIFF` interne) + `libavcodec` (`AV_CODEC_ID_ATRAC9`) + `libswresample` (downmix stéréo PCM16 48 kHz).
- Validation : `scratch/build_msys2.ps1`, `EngineTest 1032/1032` (`max_amp > 100` et `>= 100 000` samples vérifiés sur `088_Uncharted2_TitleCard.xvag`), `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`), `git diff --check`.

## Incertitude / Limite
- L'exporteur Phase 4 (`media_text_exporter.cpp`) utilise encore `LibAtrac9` et non FFmpeg pour `088_Uncharted2_TitleCard.xvag` / `079_TrainRun.xvag` / `078_Stealth.xvag`.

## Prochaine expérience
- C107 : Animation temps réel `ANIM` 60 Hz + skinning parallèle via `JobSystem::parallel_for` ou SFX menu (`menu.bnk`/`menu.sbf`).

<!-- End of archived handoff -->


---

## 2026-11-23T21:38:49.191268+00:00

SHA-256: `e8fa94af15c3869f66fee89d3e1ad4a2c1ec7bcfa309ed6a9cf9dbbaafeca03f`

# Suivi en cours

## Cible active
- **C106c — Piste menu principale `534_NatesTheme_U3.xvag` (Nate's Theme)** dans [xvag_stream.cpp](file:///C:/Users/Yohan/Desktop/uncharted_pc-0.3.3/src/u2_engine/ndlib/audio/xvag_stream.cpp).

## État validé
- Remplacement de `088_Uncharted2_TitleCard.xvag` par `534_NatesTheme_U3.xvag` pour `menu-temple` (et cas par défaut) dans `u2_native_ResolveLevelMusicPath()`.
- Validation : `scratch/build_msys2.ps1`, `EngineTest 1032/1032`, `scratch/run_native_test.ps1 6` (exit `0`), `scratch/run_test.ps1 6` (`STOPPED_AFTER_TIMEOUT`), `git diff --check`.

## Incertitude / Limite
- `menu.bnk`/`menu.sbf` (SFX UI du menu) restent à décoder si souhaité.

## Prochaine expérience
- C107 : Animation temps réel `ANIM` 60 Hz + skinning parallèle via `JobSystem::parallel_for` ou SFX menu (`menu.bnk`/`menu.sbf`).

<!-- End of archived handoff -->


---

## 2026-11-23T22:54:07.108632+00:00

SHA-256: `2f1df96a5d05574dfa191dfc980fbdfb6e349bd27d7001b7818aad348902396c`

# Cible active (C107 — UI menu.bin complète & MenuHost/MenuDrawer câblés)

## État validé
- Sous-pages `menu.bin` câblées dans `U2NativeMenuStateMachine` (`src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}`) :
  - `PAGE_NEWGAME` (`0x85BFFFF6u`) sur `BUTTON_NEWGAME` (`0xB861A261u`) avec sélection des 6 difficultés (`Explorateur`..`Brutal`) ciblant `con-1-start`.
  - `PAGE_PAUSE_GAME` (`0xF05CD578u`) via `enter_pause_menu()` / `is_pause_menu()`, câblant `BUTTON_OPTIONS`, `BUTTON_BONUSES_IN_GAME` (`0x22D667C0u`), `BUTTON_SAVEGAME`, `BUTTON_LOADGAME` (`0xF7A5B490u`), `BUTTON_GAMEROOT_RESTART`, `BUTTON_GAMEROOT_QUIT`, ainsi que `BUTTON_MULTIMEDALS` (`0xACE1A9D5u`).
- `MenuDrawer::DrawQuad` (`0x005B5C10`) et `MenuHost::SetMode` (`0x005C7BB0`) câblés dans `src/u2_engine/game/menu/main_menu.{h,cpp}` (`MenuDrawerState` avec `BeginFrame` / `GetQuadCount` / `GetQuads`) et synchronisés à chaque frame dans `TitlePreview::draw()` et `EngineContext` (`0 = Hidden`, `1 = Main Menu`, `2 = InGame Pause`, `3 = Loading Popup`, `ESC`/`Start` en niveau ouvre `PAGE_PAUSE_GAME`).
- Validation : `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit 0 ; `run_test.ps1 6` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831`, `1025/1025` assertions C++23 OK.

## Limite / Prochaine étape
- Les sous-pages spécialisées de `PAGE_PAUSE_GAME` (`Sauvegarder` / `Charger partie`) s'appuient sur le `SaveWorker` hôte et relancent `con-1-start` (pas encore de sélecteur de slot multi-sauvegardes).
- Prochaine étape : intégrer le rendu texte/layout natif dans `MenuDrawer` ou poursuivre l'affichage HUD en jeu.

<!-- End of archived handoff -->


---

## 2026-11-24T18:38:45.231460+00:00

SHA-256: `4040ff83d6eecb9ca3e081f918c5bfb7d991643a01fb86eac5a936d419f2713b`

# Cible active (C108 — Layout `PAGE_PROFILE` 2 colonnes, titre conditionnel `datasource 34` & `DrawBox` 3 sous-cadres)

## État validé
- Décodage étendu de `menu.bin` dans `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}` : espacement inter-colonnes (`+0x40`), `datasource 34` conditionnel du titre (`+0x44`, `+0x48`), colonne/groupe signé (`+0x58` : `[0, 0, -1, 0, 0, 1, 1]` sur `PAGE_PROFILE`) et hauteur de séparateur (`+0x60`, défaut `20` unités via `0x0057C880`).
- Placement multi-colonnes `PlaceControls` (`0x005A2670` / `0x005A2110`) et passes `DrawBox` (`0x005B8710`) portés dans `menu_preview.{h,cpp}` et `src/u2_standalone/title_preview.h` : `Continuer` + `Chapitres` au-dessus du séparateur de 20 unités, grille 2 colonnes `Nouvelle partie | Options` et `Charger partie | Bonus` (écart 40 unités), suppression conditionnelle de `DÉMARRER` quand une sauvegarde campagne est active (`datasource 34`), remplissage horizontal brun-bronze (`0xDD1ABA30` / `0x18848035`), bandes `menu-edge` `0x73B75F68` et 3 sous-cadres intérieurs (`102..cx-22`, `cx+2..right-2`, `right+22..1156` via `0x005BFC0D` / `0xB9F73E49`), plus navigation horizontale `move_cursor_column`.
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`831` DC + `1079/1079` assertions C++23, capture `docs/preuves_avancement/2026-11-23/c108-menu-profile.png`) ; `run_test.ps1 6` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1059/1059` assertions C++23). Rapport : `docs/C108_MENU_COLUMNS_DRAWBOX.md`.

## Limite / Prochaine expérience
- La miniature/drawable de sauvegarde dans le cadre gauche (`0x005AE480`), le libellé secondaire de chapitre à côté de `Continuer` (`0x005ACB60`) et le basculement dynamique des prompts clavier `[SPACE]` / `[C]` vs `symbol3.fnt` restent à porter.
- Prochaine expérience (`C109`) : auditer et porter `BpMenuDataSource` sauvegarde (`0x005ACB60` badge de chapitre + `0x005AE480` vignette du cadre gauche) ainsi que l'affichage dynamique des prompts clavier/manette.

<!-- End of archived handoff -->


---

## 2026-11-25T21:25:39.909659+00:00

SHA-256: `12cbd42b4b245abf2f645d0379d9f1d375aa7a1ffb491fb7dd01fb38814ee5fd`

# Cible active (C109 — `BpMenuDataSource` sauvegarde : Polaroid chapitre & ruban `Par effraction` sur `PAGE_PROFILE`)

## État validé
- Déchiffrement authentifié C++23 de `SAVEDATA020/USR-DATA` (`0xEA82` Blowfish-ECB LE32 + HMAC-SHA1 + CRC32 → propriété `0xE498E69A = 0x2FF8A153`) et parcours inverse de `dc1/ps4/tasks.bin` + `3.common` portés dans `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}` (`museum-steam` → `museum-start` → `"Par effraction "`, `count = 2` → `drawable_type = 0x2B`, `chapter_atlas_index = 1`).
- Chargement borné d'une cellule `1024×512` (`256 Kio` BC1) de `shot-chapters.tga` (`2048×8192`) et du cadre `shot-frame.tga` + `shot-frame-alpha.tga` depuis `menu.pak` (`package_manager.{h,cpp}`, `texture_preview.{h,cpp}`), réservation latérale `PlaceControls` (`0x005A30CD..0x005A325F` élargissant le sous-cadre gauche), rendu du Polaroid 2:1 et du ruban hexagonal noir ombré `kind 12` (`0x005BEBE2` / `0x0057AF60`) à côté de `Continuer` dans `src/u2_standalone/title_preview.h`.
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`831` DC + `1134/1134` assertions C++23, capture `docs/preuves_avancement/2026-11-24/c109-menu-profile.png`) ; `run_test.ps1 12` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1114/1114` assertions C++23). Rapport : `docs/C109_SAVEDATA_CHAPTER_BADGE_THUMBNAIL.md`.

## Limite / Prochaine expérience
- Les prompts touches utilisent `symbol3.fnt` sans basculement dynamique vers `[SPACE]` / `[C]` lorsque le dernier périphérique utilisé est le clavier/souris, et `menu-temple` utilise encore un uber-shader unique `temple.frag`.
- Prochaine expérience (`C110`) : porter le basculement dynamique des prompts Clavier/Souris (`[SPACE]` / `[C]`) vs Manette (`symbol3.fnt`), ou spécialiser les shaders matériaux PS4 de `menu-temple` (`0x55af766b`, `0x6d84e189`, `0xf1ef5c58`).

<!-- End of archived handoff -->


---

## 2026-11-25T22:07:15.619332+00:00

SHA-256: `47578957b4b74f9bff18f88615c38d8d65cbc4325f686ac0d19da458312a79cf`

# Cible active (C110 — `MenuDrawer::DrawBox` 13/13 familles, textures `hud.pak` & alignement `MenuButtonControl` sur `PAGE_PROFILE`)

## État validé
- Portage intégral C++23 des 13/13 familles de `MenuDrawer::DrawBox` (`0x005B8710..0x005BB800`) et de l'enveloppe trapézoïdale horizontale `0x005B7140` dans `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}` et `src/u2_standalone/title_preview.h` (`param+0x28 = page_fade` stabilisé à `1.0f`, ombre portée 8 quads `0x005B7F60`, biseau intérieur `0x005B78C0`, 6 styles `GetTextStyleById` additionnels).
- Chargement borné depuis `hud.pak` (`package_manager.{h,cpp}`, `texture_preview.{h,cpp}`) des paires `paper-grime` (`512×512` RGBA32 : `white-color.tga` `2×2` BC1 + `paper-grime.tga` `512×512` BC4) et `paint-strip-thin` (`2048×32` RGBA32 : `B717F35770429F23.ndb` + `232645102E2E3AF6.ndb` BC1) avec adressage `SDL_TEXTURE_ADDRESS_WRAP`, padding exact `B = panel + (0,-10,0,+20)` et `C = Q + (-25,-10,+50,+20)` pour les 3 sous-cadres, et alignement horizontal `MenuButtonControl` (`0x0057D999`, `(subtype >> 1) & 1` : gauche sur `PAGE_PROFILE`, centré sur `PAGE_ROOT_MAIN` / `PAGE_NEWPROFILE`).
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`831` DC + `1148/1148` assertions C++23, capture `docs/preuves_avancement/2026-11-25/c110-menu-profile.png`) ; `run_test.ps1 12` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1128/1128` assertions C++23). Rapport : `docs/C110_COMPLETE_DRAWBOX_HUD_CARDS.md`.

## Limite / Prochaine expérience
- `anim_phase` (`param+0x24`) reste fixé à `0.0f` à l'état stabilisé, les prompts touches utilisent `symbol3.fnt` sans basculement dynamique vers `[SPACE]` / `[C]` au clavier/souris, et `menu-temple` utilise encore un uber-shader unique `temple.frag`.
- Prochaine expérience (`C111`) : porter le basculement dynamique des prompts Clavier/Souris (`[SPACE]` / `[C]`) vs Manette (`symbol3.fnt`), ou spécialiser les shaders matériaux PS4 de `menu-temple` (`0x55af766b`, `0x6d84e189`, `0xf1ef5c58`).

<!-- End of archived handoff -->


---

## 2026-11-27T22:59:02.332566+00:00

SHA-256: `7f765b025600a4ccefb8165fa2a330780e5e5de3f33fdd42ac08c3d86374c9be`

# Cible active (C111 — Cadrage du logo `UNCHARTED 2`, placement des prompts, couleurs `GetTextStyleById` & ombres verticales)

## État validé
- Portage C++23 dans `src/u2_engine/ndlib/render/ngen/menu_preview.{h,cpp}` et `src/u2_standalone/title_preview.h` : `logo_rect = {128.0f, 80.0f, 1024.0f, 256.0f}` (`0x005BE953` `+80.0f`), `prompts_rect` ancré sur `page_box_rect` (`B`) et non `panel_rect` (`0x005A50E0..0x005A514F`, `prompts_y = B.bottom + 15 = 611` en 720p sur `PAGE_PROFILE`), styles `GetSelectedStyle` (`0x0057ACB0` → `0x6DA14938` blanc pur `{1,1,1,1}`, ombre `3.0f`) et `GetUnselectedStyle` (`0x0057AD30` → `0x0CFEEAFC` bronze ambré `{0.6560, 0.4621, 0.2752, 0.7451}`, ombre `0.0f`), styles `MenuLabelControl` (`0x0057C150`) et titres de pages (`0x8736FC45` / `0x63DF88E4`).
- Modèle d'ombre de texte purement vertical `MenuDrawer::DrawMeasuredDrawable` (`0x005B580E..0x005B585E`) : interpolation `0.0f -> 3.0f` selon `focus` (`Cosine`), omission sous `0.001f` (zéro ombre sur les lignes non sélectionnées), `dx = 0.0f`, `dy = float(int(d + 0.5f))` et alpha `<= 50 %` avec `dark_mul`.
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`831` DC + `1157/1157` assertions C++23, captures `docs/preuves_avancement/2026-11-25/c111-menu-{root,profile}.png` confrontées à `reference-titre-hybride-2026-11-11.png`) ; `run_test.ps1 12` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1137/1137` assertions C++23). Rapport : `docs/C111_MENU_TYPOGRAPHY_LOGO_PROMPTS.md`.

## Limite / Prochaine expérience
- Le paramètre SDF GPU du shader police PS4 (`0.0f` ombre vs `0.85f` glyphe) ne s'applique pas aux plans bitmap RGBA2D SDL, `anim_phase` reste fixé à `0.0f` à l'état stabilisé, et les prompts touches restent sur `symbol3.fnt`.
- Prochaine expérience (`C112`) : porter le basculement dynamique des prompts Clavier/Souris (`[SPACE]` / `[C]`) vs Manette (`symbol3.fnt`), ou spécialiser les shaders matériaux PS4 de `menu-temple` (`0x55af766b`, `0x6d84e189`, `0xf1ef5c58`).

<!-- End of archived handoff -->


---

## 2026-11-28T08:58:02.050550+00:00

SHA-256: `e2d80432bbacf79d2f7bfbe6c210b1124ec7522892e0db93730174fd3c4711cd`

# Cible active (Préparation `C112..C116` — Arrière-plan 3D `menu-temple` après clôture `C111`)

## État validé (`9162244` sur `dev-native`)
- `C111` validé et committé : logo `UNCHARTED 2` à `y = 80` (`0x005BE953`), prompts ancrés sur `page_box_rect` (`B`), styles `GetTextStyleById` (`0x6DA14938` blanc pur / `0x0CFEEAFC` bronze ambré / `MenuLabelControl` / titres) et ombres purement verticales `<= 50 %` (`0x005B580E`). Validation : natif `1157/1157` (exit `0`), hybride `SelfTest 887` + `831` DC + `1137/1137` (`STOPPED_AFTER_TIMEOUT`). Preuves : `docs/preuves_avancement/2026-11-25/c111-menu-{root,profile}.png`.

## Plan prioritaire (`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)
- **Série 1 — Arrière-plan 3D `menu-temple` (5 chantiers à traiter intégralement avant la suite)** :
  1. `C112` : Caméra `menu-temple` (position/orientation/FOV de départ exacts vs `bb-probe` + caméra statique par défaut).
  2. `C113` : Ombres statiques / directionnelles sur la statue, la dague phurba et les feuilles.
  3. `C114` : Brouillard de fond (`menu-temple`).
  4. `C115` : Godrays temps réel venant du plafond et leur animation (`VS 0x20e80630` / `PS 0x1316fb95` / `0xecd20bdd`).
  5. `C116` : Animations de scène — feuilles, drapeaux de prière dans le fond et pigeons (`SimpleActor`).
- **Série 2 — Backlog UI / Menu / Boot conservé** : copyright sur 3 lignes, respiration `"Appuyer sur (X)"`, animations de transition entrée/retour, agencement des menus d'options, vidéo d'intro Naughty Dog, SFX du menu (+ prompts clavier `[SPACE]`/`[C]`).
- **Prochaine expérience (`C112`, Phase 1 à cadrer)** : auditer la caméra réelle de `menu-temple` (`CAMERA_TABLE_1`, matrice `RenderCamera` `bb-probe`, suppression de la respiration synthétique par défaut dans `temple_preview.h`).

<!-- End of archived handoff -->


---

## 2026-11-28T09:16:10.522504+00:00

SHA-256: `6701617b187f8ce9b09019bbc13322a1d10e6b1902630a8329f9d7d64f40e924`

# Cible active (C112 validé — Caméra `menu-temple` statique ; suite `C113..C116`)

## État validé
- `C112` validé : caméra `menu-temple` verrouillée en mode statique par défaut (`temple_resolve_static_camera = true` sauf `BB_NATIVE_STATIC_CAMERA=0`) sur la pose exacte `CAMERA_TABLE_1 |_cam_start_1` (`(-78.384804, 26.898600, -29.629000)`) et projection `RenderCamera` (`zoom = 1.303225398`, `near = 0.24`, `far = 5000`), correspondant à `bb-probe` (`c27-vs-constants-table.md`) à `2.7e-5 m` et alignant statue/dague/encensoir/plafond/lianes au pixel près sur `reference-titre-hybride-2026-11-11.png`.
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 6` exit `0` (`831` DC + `1159/1159` assertions C++23, capture `docs/preuves_avancement/2026-11-28/c112-menu-root.png`) ; `run_test.ps1 12` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1139/1139` assertions C++23). Rapport : `docs/C112_MENU_TEMPLE_STATIC_CAMERA.md`.

## Limite / Prochaine expérience (`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)
- Reste de la série prioritaire `menu-temple` avant de reprendre le backlog UI/Boot : `C113` (ombres statiques/directionnelles statue, dague et feuilles), `C114` (brouillard de fond), `C115` (godrays temps réel du plafond et animation), `C116` (animations feuilles, drapeaux de prière et pigeons).
- Prochaine expérience (`C113`) : cadrage Phase 1 sur les ombres statiques/directionnelles sur la statue, la dague phurba et les feuilles dans `menu-temple`.

<!-- End of archived handoff -->


---

## 2026-11-28T09:40:02.561649+00:00

SHA-256: `fe39083e712476118c6c9018c20dfa37d36b134ee67aa70c3528a47aba3497fd`

# Cible active (C112b validé — Caméra `menu-temple` `menu-camera-1` statique ; suite `C113..C116`)

## État validé
- `C112b` validé : lecteur générique `u2_native_LoadLevelSpawnerCamera` (`package_manager.{h,cpp}`) décodant le spawner caméra actif `menu-camera-1` (`0x738BF818`, `(-78.266701, 26.894699, -29.700500)`, quaternion `(-0.220124, 0.228867, 0.053213, 0.946749)`, propriété FOV `0x6FBD6D25 = 75.0°`) depuis `menu-temple-ingame10.pak` `SPAWNER_GROUP`, branché dans `temple_preview.h` avec repli sur `CAMERA_TABLE_1 |_cam_start_1` et verrouillage statique par défaut (`C112`). Corrige l'écart résiduel de `13,8 cm` / `+0,81°` de `|_cam_start_1` et aligne la statue, la dague phurba, la main basse, le plafond et les lianes au pixel près sur `reference-titre-hybride-2026-11-11.png` (`≤ 3×10⁻⁷` vs `diag_projection_final.bin`).
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 5` exit `0` (`831` DC + `1161/1161` assertions C++23, capture `docs/preuves_avancement/2026-11-28/c112b-menu-root.png`) ; `run_test.ps1 10` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1141/1141` assertions C++23). Rapport : `docs/C112_MENU_TEMPLE_STATIC_CAMERA.md`.

## Limite / Prochaine expérience (`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)
- Reste de la série prioritaire `menu-temple` avant de reprendre le backlog UI/Boot : `C113` (ombres statiques/directionnelles statue, dague et feuilles), `C114` (brouillard de fond), `C115` (godrays temps réel du plafond et animation), `C116` (animations feuilles, drapeaux de prière et pigeons).
- Prochaine expérience (`C113`) : cadrage Phase 1 sur les ombres statiques/directionnelles sur la statue, la dague phurba et les feuilles dans `menu-temple`.

<!-- End of archived handoff -->


---

## 2026-11-28T09:53:28.086126+00:00

SHA-256: `2b75a28a2efd9061f4f84f18fb393fbe3e13b9c6cec34ac987f7246f6e432f6f`

# Cible active (C112b/C112c validés — Caméra `menu-camera-1` & cadrage `PAGE_ROOT_MAIN` ; suite `C113..C116`)

## État validé
- `C112b` (`7979e45`) + `C112c` validés : spawner caméra actif `menu-camera-1` (`0x738BF818`, FOV `75°`) chargé depuis `menu-temple-ingame10.pak` avec repli `CAMERA_TABLE_1 |_cam_start_1`, + 3 correctifs ELF sur `PAGE_ROOT_MAIN` : `PlaceControls` `480/610` (`0x005A2E65`, alignant `"Appuyer sur (X) pour commencer"` sur la pointe de la dague), icône `symbol3.fnt` à `1.0×` du texte (`0x00CCC438`), et bloc légal (`0x005A4272`, `bottom = 640`, `step = copyright_height`, alpha `0.65`, ombre `2.0`, espaces préservés).
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 5` exit `0` (`831` DC + `1162/1162` assertions C++23, capture `docs/preuves_avancement/2026-11-28/c112c-menu-root.png`) ; `run_test.ps1 10` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1142/1142` assertions C++23). Rapport : `docs/C112_MENU_TEMPLE_STATIC_CAMERA.md`.

## Limite / Prochaine expérience (`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)
- Le retour à la ligne sur 3 lignes du copyright (`~4 %` d'avance horizontale `main.fnt`) reste noté dans le backlog UI (sans constante inventée).
- Reste de la série prioritaire `menu-temple` avant le backlog UI/Boot : `C113` (ombres statiques/directionnelles statue, dague et feuilles), `C114` (brouillard de fond), `C115` (godrays temps réel du plafond et animation), `C116` (animations feuilles, drapeaux de prière et pigeons).
- Prochaine expérience (`C113`) : cadrage Phase 1 sur les ombres statiques/directionnelles sur la statue, la dague phurba et les feuilles dans `menu-temple`.

<!-- End of archived handoff -->


---

## 2026-11-28T10:19:26.472728+00:00

SHA-256: `328487c04fc99f22fb987be9477f4728e1ca8de2ede161221e7fd5aece731887`

# Cible active (C112/b/c/d validés — Caméra `menu-camera-1` & cadrage complet `PAGE_ROOT_MAIN` ; suite `C113..C116`)

## État validé
- `C112` (`fd5c926`) + `C112b` (`7979e45`) + `C112c` (`22c6d32`) + `C112d` validés : caméra active `menu-camera-1` (`0x738BF818`, FOV `75°`) en mode statique par défaut (repli `CAMERA_TABLE_1 |_cam_start_1`), ancre `PlaceControls 480/610` (`0x005A2E65`), icône `symbol3.fnt` `1.0×` (`0x00CCC438`), style copyright ELF (`0x005A4272`) et `Font::Load` `xadvance + 1` (`0x00CC22C4`) produisant les **3 lignes** exactes du texte légal (`"rights reserved."`) et l'alignement au pixel près de la statue, de la dague et du texte sur `reference-titre-hybride-2026-11-11.png`.
- Validation & preuves : `build_msys2.ps1` OK ; `run_native_test.ps1 5` exit `0` (`831` DC + `1163/1163` assertions C++23, capture `docs/preuves_avancement/2026-11-28/c112d-menu-root.png`) ; `run_test.ps1 10` `STOPPED_AFTER_TIMEOUT`, `SelfTest PASSED: 887`, `EngineTest PASSED: 831` (`1143/1143` assertions C++23). Rapport : `docs/C112_MENU_TEMPLE_STATIC_CAMERA.md`.

## Limite / Prochaine expérience (`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)
- Reste de la série prioritaire `menu-temple` avant le backlog UI/Boot : `C113` (ombres statiques/directionnelles statue, dague et feuilles), `C114` (brouillard de fond), `C115` (godrays temps réel du plafond et animation), `C116` (animations feuilles, drapeaux de prière et pigeons).
- Prochaine expérience (`C113`) : cadrage Phase 1 sur les ombres statiques/directionnelles sur la statue, la dague phurba et les feuilles dans `menu-temple`.

<!-- End of archived handoff -->


---

## 2026-11-28T10:36:59.508792+00:00

SHA-256: `b29675b199edf0fc8e02501186c6a3a3272bce764cae2d40d48e87a95c245680`

# Suivi courant

## Cible active
- **Série prioritaire arrière-plan `menu-temple` (5 chantiers avant le backlog UI/menu dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)** :
  - `C112` + `C112b` + `C112c` + `C112d` (**FAIT**) : caméra statique exacte `menu-camera-1`, alignement `PAGE_ROOT_MAIN` (`PlaceControls 480/610`, `(X)` `1.0×`, texte légal exact sur 3 lignes).
  - `C113` (**FAIT**) : ombres statiques rapprochées (`g_tShadowMapNear`) et occlusion PS4 `0x55af766b` (`ao` & `occ³`) sur la statue, la dague phurba et les feuilles.
  - **`C114` (PROCHAINE ÉTAPE)** : brouillard de fond sur `menu-temple`.
  - `C115` : godrays temps réel venant du plafond & animation.
  - `C116` : animations de scène — feuilles, drapeaux de prière dans le fond & pigeons (`SimpleActor`).

## État validé (`dev-native`, `C113`)
- Cascade d'ombres rapprochée `g_tShadowMapNear` (`2048×2048`, `R_near = 5,5 m`, `D_near = 18 m`) + modulation `0x55af766b` (`ao` & `occ³` sur spéculaire IBL/soleil, suppression des planchers d'ombre diffus/feuilles) dans `src/u2_standalone/shaders/temple.{vert,frag}`, `temple_{vert,frag}.inc` et `src/u2_standalone/vulkan_temple_renderer.cpp`.
- Validation native (`scratch/run_native_test.ps1 5`) : **1164/1164** assertions C++23 réussies, code de sortie **0**.
- Validation hybride (`scratch/run_test.ps1 10`) : **SelfTest 887**, **EngineTest 831 DC + 1143/1143**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c113-menu-root.png` et `preuves_avancement.html#c113-menu-root`. Rapport : `docs/C113_MENU_TEMPLE_STATIC_SHADOWS.md`.

## Preuves et incertitudes
- Observation `C113` : l'auto-exposition adaptative `C52` converge vers son plafond `~2.85–3.00` sur `menu-temple` avec les ombres plus profondes (vs `E = 1.03694546` capturé dans `bb-probe`).
- Backlog UI/menu conservé dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md` (à reprendre après `C114..C116`).

## Prochaine expérience (`C114` — Phase 1 audit)
- Auditer le brouillard de fond de `menu-temple` dans `temple.frag` (formule `C36 PS 0x84adaaea` + `C56` shadow-raymarch) face aux constantes et rendus capturés de `bb-probe` (`reference-titre-hybride-2026-11-11.png`), et proposer un plan minimal avant toute modification.

## Travail non enregistré
- Aucun après le commit atomique `C113` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T10:47:10.785990+00:00

SHA-256: `bdfdd6d26e3a290e6729c94b920cdcdda1f0218387c79ce3c298e277d3c17e89`

# Suivi courant

## Cible active
- **Série prioritaire arrière-plan `menu-temple` (5 chantiers avant le backlog UI/menu dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)** :
  - `C112` + `C112b` + `C112c` + `C112d` (**FAIT**) : caméra statique exacte `menu-camera-1`, alignement `PAGE_ROOT_MAIN` (`PlaceControls 480/610`, `(X)` `1.0×`, texte légal exact sur 3 lignes).
  - `C113` (**FAIT**, `093f31a`) : ombres statiques rapprochées (`g_tShadowMapNear`) et occlusion PS4 `0x55af766b` (`ao` & `occ³`).
  - `C114` (**FAIT**) : brouillard de fond volumétrique PS4 `0xe743d3d2` (`V0[43] = 6.0`, triplanaire `m = 6·noise + 1`) → `0x84adaaea`.
  - **`C115` (PROCHAINE ÉTAPE)** : godrays temps réel venant du plafond & animation (`PS 0x1316fb95` / `VS 0x20e80630`, 24 quads `960×540` + composite `0xb4fa3a82`).
  - `C116` : animations de scène — feuilles, drapeaux de prière dans le fond & pigeons (`SimpleActor`).

## État validé (`dev-native`, `C114`)
- Capture diagnostique bornée de `PS 0xe743d3d2` (`scratch/c114_e743d3d2.log`, `vk_rasterizer.cpp` restauré `1840B40EE4D4CEDF`) et portage du raymarch triplanaire 10 pas + bruit surface (`m = 6.0 * noise + 1.0`, `g_tFogNoise` `binding 13`) dans `src/u2_standalone/shaders/temple.frag`, `temple_frag.inc` et `src/u2_standalone/vulkan_temple_renderer.cpp`.
- Validation native (`scratch/run_native_test.ps1 5`) : **1165/1165** assertions C++23 réussies, code de sortie **0**.
- Validation hybride (`scratch/run_test.ps1 10`) : **SelfTest 887**, **EngineTest 831 DC + 1143/1143**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c114-menu-root.png` (`(118,122,79)` vs `(117,117,79)` sur `bb-probe` au centre/drapeaux) et `preuves_avancement.html#c114-menu-root`. Rapport : `docs/C114_MENU_TEMPLE_BACKGROUND_FOG.md`.

## Preuves et incertitudes
- `scratch/frame_1795861706.txt` (68 passes `menu-temple` capturées via `FrameCapture`) documente déjà les passes `#27` (`0x20e80630`/`0x1316fb95`, 24 draws godrays `960×540`), `#28` (`0xb4fa3a82`, composite) et `#29` (`0xe1b17168`/`0xecd20bdd`, 11 draws / 703 quads particules).
- Auto-exposition adaptative `C52` (`exposure ≈ 2.85–3.00` vs `1.03694546` dans `bb-probe`) à réévaluer après `C115`.
- Backlog UI/menu conservé dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md` (à reprendre après `C115..C116`).

## Prochaine expérience (`C115` — Phase 1 audit)
- Auditer pourquoi les 24 quads godrays (`C34` / `C54` dans `vulkan_temple_renderer.cpp` et `godrays.{vert,frag}`) restent peu visibles dans `c114-menu-root.png` comparé aux faisceaux lumineux descendants du plafond dans `reference-titre-hybride-2026-11-11.png` (`PS 0x1316fb95`), et proposer un plan minimal avant toute modification.

## Travail non enregistré
- Aucun après le commit atomique `C114` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T11:00:23.153429+00:00

SHA-256: `35b4a50f3bc1c3d05ac5ad78b90b2cd7d7655263c44f8b76270eb29699681b61`

# Suivi courant

## Cible active
- **Série prioritaire arrière-plan `menu-temple` (5 chantiers avant le backlog UI/menu dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)** :
  - `C112` + `C112b` + `C112c` + `C112d` (**FAIT**) : caméra statique exacte `menu-camera-1`, alignement `PAGE_ROOT_MAIN` (`PlaceControls 480/610`, `(X)` `1.0×`, texte légal exact sur 3 lignes).
  - `C113` (**FAIT**, `093f31a`) : ombres statiques rapprochées (`g_tShadowMapNear`) et occlusion PS4 `0x55af766b` (`ao` & `occ³`).
  - `C114` (**FAIT**, `78013b1`) : brouillard de fond volumétrique PS4 `0xe743d3d2` (`V0[43] = 6.0`, triplanaire `m = 6·noise + 1`) → `0x84adaaea`.
  - `C115` (**FAIT**) : godrays temps réel descendant du plafond (`fx_preview.cpp` `ray_dir = +Z`, bruit volumétrique animé).
  - **`C116` (PROCHAINE ÉTAPE)** : animations de scène — feuilles, drapeaux de prière dans le fond & pigeons (`SimpleActor`).

## État validé (`dev-native`, `C115`)
- Correction de `ray_dir = quat_rotate(q, {0, 0, 1})` dans `src/u2_engine/ndlib/render/ngen/fx_preview.cpp` et assertions `C115` dans `src/u2_engine/u2_engine_tests.cpp`.
- Validation native (`scratch/run_native_test.ps1 5`) : **1166/1166** assertions C++23 réussies, code de sortie **0**, exposition adaptative stabilisée à `1.71`.
- Validation hybride (`scratch/run_test.ps1 10`) : **SelfTest 887**, **EngineTest 831 DC + 1144/1144**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115-menu-root.png` et `preuves_avancement.html#c115-menu-root`. Rapport : `docs/C115_MENU_TEMPLE_GODRAYS.md`.

## Preuves et incertitudes
- `bb-probe` charge `anim-menu.pak`, `pigeon-fma.pak`, `temple-cloth-banner-single.pak` et `title-vine-d.pak` sur `menu-temple` (`user/last_run.log`).
- Backlog UI/menu conservé dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md` (à reprendre après `C116`).

## Prochaine expérience (`C116` — Phase 1 audit)
- Auditer les spawners `SimpleActor` de `menu-temple-ingame10.pak` (`pigeon-fma`, `temple-cloth-banner-single`, `title-vine-d`) et les clips `ANIM` dans `anim-menu.pak` / `menu-temple` pour proposer un plan minimal d'animation temps réel (feuilles, drapeaux de prière, pigeons) avant toute modification.

## Travail non enregistré
- Aucun après le commit atomique `C115` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T11:17:37.986469+00:00

SHA-256: `aaa6c1c64fc68a6df3b94c007fcf5f3faa8b3ef688d1b5573b7887d63fd2637c`

# Suivi courant

## Cible active
- **Série prioritaire arrière-plan `menu-temple` (avant le backlog UI/menu dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)** :
  - `C112..C112d` (**FAIT**), `C113` (**FAIT**, `093f31a`), `C114` (**FAIT**, `78013b1`), `C115` (**FAIT**, `c978f37`).
  - `C115b` (**FAIT**) : Profondeur de champ PS4 `480×270` (`0x4c610459` / `0x435d0016` / `0xb1032a3f` → `0x3371ae8d`) + Bloom cubique B-spline 4 taps.
  - **`C115c` (PROCHAINE ÉTAPE)** : Éclairage & translucidité PS4 (`8bfd9667.glsl`) sur drapeaux/lianes du fond et correction des pics jaune-blanc sur les feuilles au premier plan.
  - `C115d` : Intensité des godrays en bas du faisceau (`part-menu.bin`) + particules de poussière (`menu-light-dust`).
  - `C115e` : Calibration exposition (`E ≈ 1.03694546`) & éclairage indirect (SH) du fond.
  - `C116` : Animations de scène — feuilles, drapeaux de prière & pigeons (`SimpleActor`).

## État validé (`dev-native`, `C115b`)
- Ajout de `src/u2_standalone/shaders/dof.frag` (`shaders/dof_frag.inc`), extension de `post.frag` (`post_frag.inc`) avec DoF `0x3371ae8d` + bloom cubique B-spline 4 taps, et câblage Vulkan `dof_a`/`dof_b` (`480×270 RGBA16F`) dans `vulkan_temple_renderer.cpp`.
- Validation native (`scratch/run_native_test.ps1 5`) : **1167/1167** assertions C++23 réussies, code de sortie **0**.
- Validation hybride (`scratch/run_test.ps1 10`) : **SelfTest 887**, **EngineTest 831 DC + 1144/1144**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115b-menu-root.png` et `preuves_avancement.html#c115b-menu-root`. Rapport : `docs/C115B_MENU_TEMPLE_DOF_CUBIC_BLOOM.md`.

## Prochaine expérience (`C115c` — Phase 1 audit)
- Auditer les feuilles saturées jaune-blanc sur la droite de `menu-temple` (`title-vine-d` / `menu-temple` submeshes) et l'éclairage des drapeaux/lianes du fond face à `8bfd9667.glsl` (`_810 * (1 + backFace * transColor * transScale)`), et proposer un plan minimal avant toute modification.

## Travail non enregistré
- Aucun après le commit atomique `C115b` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T19:48:36.050819+00:00

SHA-256: `b981fc2e38e7f3c9aca2cfbb4807765552fd72dff15b27526552d7fdd03a3af8`

# Suivi courant

## Cible active
- **Série prioritaire arrière-plan `menu-temple` (avant le backlog UI/menu dans `docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`)** :
  - `C112..C112d` (**FAIT**), `C113` (**FAIT**, `093f31a`), `C114` (**FAIT**, `78013b1`), `C115` (**FAIT**, `c978f37`), `C115b` (**FAIT**, `4d69a83`).
  - `C115c` (**FAIT**) : Translucidité RGB PS4 `8bfd9667.glsl` (`D * (1 + backFace * C * T)`, `BlendUniform` 32 octets).
  - **`C115d` (PROCHAINE ÉTAPE)** : Intensité des godrays en bas du faisceau (`part-menu.bin`) + particules de poussière (`menu-light-dust`, 11 spawners vs 703 quads `bb-probe`).
  - `C115e` : Calibration exposition (`E ≈ 1.03694546`) & éclairage indirect (SH) du fond (+ réévaluation des pics spéculaires `title-vine-d`).
  - `C116` : Animations de scène — feuilles, drapeaux de prière & pigeons (`SimpleActor`).

## État validé (`dev-native`, `C115c`)
- Extraction `translucency_rgb` (`C * T`) avec rejet des valeurs négatives/NaN (`material_preview.{h,cpp}`), propagation (`temple_preview.h`, `vulkan_temple_renderer.{h,cpp}`, `BlendUniform` 32 octets) et transmission solaire `D * (1 + b * C * T)` (`temple.frag` + SPIR-V synchronisés).
- Validation native (`scratch/run_native_test.ps1 5`) : **1182/1182** assertions C++23 réussies, code de sortie **0**.
- Validation hybride (`scratch/run_test.ps1 10`) : **SelfTest 887**, **EngineTest 831 DC + 1157/1157**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115c-menu-root.png` et `preuves_avancement.html#c115c-menu-root`. Rapport : `docs/C115C_MENU_TEMPLE_TRANSLUCENCY_RGB.md`.

## Prochaine expérience (`C115d` — Phase 1 audit)
- Auditer `part-menu.bin` (`menu-godray-skinny-hres`, `menu-godray-barndoor`, `menu-light-dust`) et `fx_preview.cpp` face aux 24 quads godrays (`godrays_data.h`, `attr1.a` jusqu'à `1.25`) et aux 703 quads particules (`frame_1795861706.txt` passe `#29`) de `bb-probe`, puis proposer un plan minimal avant toute modification.

## Travail non enregistré
- Aucun après le commit atomique `C115c` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T20:08:02.192934+00:00

SHA-256: `c74b965e9279d8caaeecbe2fb9e744500beee7314a27adc517bdd27370866060`

# Travail en cours (`dev-native`)

## Cible active
- Fidélité visuelle de l'arrière-plan 3D `menu-temple` avant reprise du backlog UI ([`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`](PLAN_MENU_TEMPLE_UI_BACKLOG.md)).
- Ordre : `C112..C115d` terminés → **`C115e`** (calibration exposition `E ≈ 1.0369` vs `1.23`, éclairage indirect SH fond & pics spéculaires `title-vine-d`) → **`C116`** (animations feuilles, drapeaux de prière & pigeons `SimpleActor`) → backlog UI/menus.

## État validé (`C115d` validé)
- Audit (`scratch/c115d_audit_result.md`) et implémentation via Codex (`gpt-6.2-sol`) dans `fx_preview.{h,cpp}`, `godrays.frag` (`shaders/godrays_frag.inc`) et `u2_engine_tests.cpp` :
  - `menu-godray-barndoor` : décodage atomique des 4 décalages signés `(0,-1.2), (-1.2,0), (0,+1.2), (+1.2,0)` et bornes `[15, 17]` depuis `part-menu.bin` ; construction de 4 plans larges (`8.5 × scale`) croisés au lieu de la boîte `8.5 × 2.4`.
  - `menu-godray-skinny-hres` : décodage des bornes `[9, 12]` (`top = 0.0`, `bottom = 10.5`) au lieu de `[-2.0, +8.8]`, permettant aux faisceaux de descendre derrière la dague.
  - `godrays.frag` : ajout du clamp `max(vec3(0.0), ...)` (`1316fb95.glsl:175-177`).
- Validation native (`scratch/run_native_test.ps1 5`) : **1192/1192** assertions C++23 (sortie `0`), auto-exposition adaptative abaissée de `1.71` à `1.23`.
- Validation hybride (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1167/1167**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115d-menu-root.png` et `preuves_avancement.html#c115d-menu-root`. Rapport : `docs/C115D_MENU_TEMPLE_GODRAY_GEOMETRY.md`.

## Incertitudes / limites connues
- Tirage par quad (`attr1.a` jusqu'à `1.247`), passe demi-résolution `#27`/`#28` (`b4fa3a82`) et loi d'émission/vitesse de `menu-light-dust` (`paper-emitter1`, 703 quads en `#29`) restent à prouver côté ELF.
- Écart d'exposition (`1.23` vs `1.0369` sur `bb-probe`), éclairage indirect SH du fond et pics spéculaires sur `title-vine-d` à auditer en `C115e`.

## Prochaine expérience (`C115e` — Phase 1 audit)
- Auditer l'exposition adaptative (`C52`), l'éclairage indirect SH du fond `menu-temple` et les pics spéculaires sur `title-vine-d` face à `bb-probe` (`E = 1.03694546`), puis proposer un plan minimal avant toute modification.

## Travail non enregistré
- Aucun après le commit atomique `C115d` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T20:32:49.102405+00:00

SHA-256: `3a5d661bb34f135b744fef91773205e06934f4c59ccd6a4b8018750faafb7267`

# Travail en cours (`dev-native`)

## Cible active
- Fidélité visuelle de l'arrière-plan 3D `menu-temple` avant reprise du backlog UI ([`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`](PLAN_MENU_TEMPLE_UI_BACKLOG.md)).
- Ordre : `C112..C115e` terminés → **`C116`** (animations feuilles `title-vine-d`, drapeaux de prière `temple-cloth-banner-single` & pigeons `pigeon-fma` / `SimpleActor`) → backlog UI/menus.

## État validé (`C115e` validé)
- Audit (`scratch/c115e_audit_result.md`), capture bornée `#40 04f81a8f` (`scratch/c115e_04f81a8f_menu.log`, `vk_rasterizer.cpp` restauré à l'octet près `1840B40EE4D4CEDF`) et implémentation via Codex (`gpt-6.2-sol`) :
  - `vulkan_temple_renderer.{h,cpp}` : portage des branches manuelle (`0x80000000`) et EV adaptative de `#40 04f81a8f` ; `menu-temple` applique l'EV manuel capturé `0.0523400009` (`E = 1.03694546`, identique à `C38`).
  - `post.frag` (+ `post_frag.inc`) : composition prémultipliée exacte du ciel `sky_rgb + col * (1.0 - alpha)`.
  - `temple.frag` (+ `temple_frag.inc`) : lobe spéculaire solaire pondéré par `ndotl` et suppression du plancher `8.0` (`max(1e-4, 1024*S²)`) conformément à `0xa3abc74e`.
- Validation native (`scratch/run_native_test.ps1 5`) : **1200/1200** assertions C++23 (sortie `0`), exposition `1.0369`.
- Validation hybride (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1174/1174**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115e-menu-root.png` et `preuves_avancement.html#c115e-menu-root`. Rapport : `docs/C115E_MENU_TEMPLE_EXPOSURE_SPECULAR.md`.

## Incertitudes / limites connues
- `title-vine-d` reste en pose statique (feuilles éclairées à droite), et les animations des drapeaux de prière et des pigeons ne sont pas encore jouées dans le natif (objet de `C116`).

## Prochaine expérience (`C116` — Phase 1 audit)
- Auditer les pistes d'animation réelles de `menu-temple` (`anim-menu.pak` / `menu-temple-ingame10.pak`, `title-vine-d`, `temple-cloth-banner-single`, `pigeon-fma`, `SimpleActor`) et le pipeline de skinning/animation natif (`C91..C98`) pour proposer un plan minimal `C116`.

## Travail non enregistré
- Aucun après le commit atomique `C115e` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T20:47:07.284823+00:00

SHA-256: `f8f7b6577739d3d2cfb3c62af256a0afcf7f6276add29ff01b0e23aa338f0306`

# Travail en cours (`dev-native`)

## Cible active
- Fidélité visuelle de l'arrière-plan 3D `menu-temple` avant reprise du backlog UI ([`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`](PLAN_MENU_TEMPLE_UI_BACKLOG.md)).
- Ordre : `C112..C115f` terminés → **`C116`** (animations feuilles `title-vine-d`, drapeaux de prière `temple-cloth-banner-single` & pigeons `pigeon-fma` / `SimpleActor`) → backlog UI/menus.

## État validé (`C115f` validé)
- Capture stabilisée `#48 0x3371ae8d` (`scratch/c115f_3371ae8d.log`, `vk_rasterizer.cpp` restauré `1840B40EE4D4CEDF`) confirmant `C[76] = 0` (LUT 3D inactive) et `C[35..42]` neutres ; audit (`scratch/c115f_audit_result.md`) et implémentation via Codex (`gpt-6.2-sol`) :
  - `post.frag` (+ `post_frag.inc`) : transfert `#48 → #51` (`round(pow(col, 1/2.2)*255)/255` → `pow(2.2)` → `srgbEncode`) avec luma perceptuelle sRGB préservée pour FXAA 3.11 Quality (`0.0833/0.166`).
  - `temple.frag` (+ `temple_frag.inc`) : raymarch brouillard `#24` sur rayon `toFrag / z` (`forward = 1`).
  - `godrays.frag`, `godrays_resolve.frag` (+ `.inc`) et `vulkan_temple_renderer.cpp` : accumulation godrays `#27` en `960×540` (`godrays_half`) + recomposition additive guidée par la profondeur `#28 0xb4fa3a82`.
- Validation native (`scratch/run_native_test.ps1 5`) : **1205/1205** assertions C++23 (sortie `0`), exposition `1.0369`.
- Validation hybride (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1177/1177**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115f-menu-root.png` et `preuves_avancement.html#c115f-menu-root`. Rapport : `docs/C115F_MENU_TEMPLE_SRGB_FOG_GODRAYS_RESOLVE.md`.

## Incertitudes / limites connues
- `title-vine-d`, les drapeaux de prière et les pigeons sont encore en pose statique dans le natif (objet de `C116`).

## Prochaine expérience (`C116` — Phase 1 audit)
- Auditer les pistes d'animation réelles de `menu-temple` (`anim-menu.pak` / `menu-temple-ingame10.pak`, `title-vine-d`, `temple-cloth-banner-single`, `pigeon-fma`, `SimpleActor`) et le pipeline de skinning/animation natif (`C91..C98`) pour proposer un plan minimal `C116`.

## Travail non enregistré
- Aucun après le commit atomique `C115f` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T21:11:39.669924+00:00

SHA-256: `344bbf9abc374996e26bb05173bc92ecd2f94c95722fe9408885cd6e60a0d91b`

# Travail en cours (`dev-native`)

## Cible active
- Fidélité visuelle de l'arrière-plan 3D `menu-temple` avant reprise du backlog UI ([`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`](PLAN_MENU_TEMPLE_UI_BACKLOG.md)).
- Ordre : `C112..C115g` terminés → **`C116`** (animations feuilles `title-vine-d`, drapeaux de prière `temple-cloth-banner-single` & pigeons `pigeon-fma` / `SimpleActor`) → backlog UI/menus.

## État validé (`C115g` validé)
- Audit 14 zones (`C115f` vs `bb-probe`) + implémentation via Codex (`gpt-6.2-sol`) :
  - `temple.frag` (+ `temple_frag.inc`) : combinaison `shadow = min(nearShadow, farShadow)` des deux cascades d'ombres, recalibrage éclairage sous `E = 1.0369` (`directSun 1.65`, `zenith 0.85`, `SSAO SH 0.45`, spéculaire solaire `0.22`).
  - `vulkan_temple_renderer.cpp` : intensité cubemap IBL `menu-temple` relevée de `0.25` à `0.85`, seuil bloom relevé de `0.65` à `1.15`.
- Impact visuel mesuré : `8_statue_forehead` `(55,86,65)` → `(122,156,122)` (vs `(134,165,147)` `bb-probe`), `1_ceiling_rosette_L` `(154,145,125)` → `(98,90,74)` (vs `(73,74,60)`), `14_fg_leaf_bright` `(201,165,76)` → `(141,103,40)`.
- Validation native (`scratch/run_native_test.ps1 5`) : **1206/1206** assertions C++23 (sortie `0`), exposition `1.0369`.
- Validation hybride (`scratch/run_test.ps1 15`) : **SelfTest 887**, **EngineTest 831 DC + 1177/1177**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115g-menu-root.png` et `preuves_avancement.html#c115g-menu-root`. Rapport : `docs/C115G_MENU_TEMPLE_LIGHTING_SHADOWS_BLOOM.md`.

## Incertitudes / limites connues
- Les lianes suspendues du fond (`(39,39,22)` vs `(110,95,58)`) dépendent de la passe d'éclairage différé `#14 CS 43b8ee5e` (`fs_img6/8/9`) non encore portée en natif.
- `title-vine-d`, les drapeaux de prière et les pigeons sont encore statiques/absents (objet de `C116`).

## Prochaine expérience (`C116` — Phase 1 audit)
- Auditer les pistes d'animation réelles de `menu-temple` (`anim-menu.pak` / `menu-temple-ingame10.pak`, `title-vine-d`, `temple-cloth-banner-single`, `pigeon-fma`, `SimpleActor`) et le pipeline de skinning/animation natif (`C91..C98`) pour proposer un plan minimal `C116`.

## Travail non enregistré
- Aucun après le commit atomique `C115g` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T21:48:35.180891+00:00

SHA-256: `52aff176488dfe5da53632b69711f817ecd9582f5dbc8021793c3a47143bcf43`

# Travail en cours (`dev-native`)

## Cible active
- Fidélité visuelle de l'arrière-plan 3D `menu-temple` avant reprise du backlog UI ([`docs/PLAN_MENU_TEMPLE_UI_BACKLOG.md`](PLAN_MENU_TEMPLE_UI_BACKLOG.md)).
- Ordre : `C112..C115h` terminés → **`C116`** (les 2 pigeons `pigeon-fma` + animations feuilles `title-vine-d` & drapeaux de prière `temple-cloth-banner-single`) → backlog UI/menus.

## État validé (`C115h` validé)
- Audit (`scratch/c115h_audit_result.md`) + trace `BB_TRACE_SHADER=8bfd9667` prouvant : 0 lumière dynamique cachée (`#14 43b8ee5e` = volumes de réflexion), 0 décor manquant (33 meshes natifs + 2 pigeons `pigeon-fma` = 214 776 indices exacts des 35 draws opaques `#8/#21`), et que `prop.b` (`ao`) dans `55af766b`/`8bfd9667`/`a3abc74e` module uniquement le spéculaire, jamais le diffus SH (`_990 = _981 * SSAO`).
- Modification dans `temple.frag` (+ `temple_frag.inc`) : retrait de `ao *` sur `totalLight` (conservé sur `specular`). Mur haut gauche `(20,18,15)` → `(26,24,20)` (vs `(24,31,27)` `bb-probe`), front statue `(124,159,125)` (vs `(134,165,147)`).
- Validation native (`scratch/run_native_test.ps1 5`) : **1206/1206** assertions C++23 (sortie `0`), exposition `1.0369`.
- Validation hybride (`scratch/run_test.ps1 35`, `bb-probe.exe` inchangé) : **SelfTest 887**, **EngineTest 831 DC + 1177/1177**, `STOPPED_AFTER_TIMEOUT`, zéro crash ou Guest fault.
- Preuve visuelle réelle : `docs/preuves_avancement/2026-11-28/c115h-menu-root.png` et `preuves_avancement.html#c115h-menu-root`.

## Prochaine expérience (`C116` — Phase 1 audit)
- Auditer le chargement et l'animation des **2 pigeons `pigeon-fma`** (`2 × 18 168 = 36 336` indices dans `#21`/`#37`), de **`title-vine-d`** et des **drapeaux de prière `temple-cloth-banner-single`** (`anim-menu.pak` / `menu-temple-ingame10.pak`, pipeline skinning/animation `C91..C98`).

## Travail non enregistré
- Aucun après le commit atomique `C115h` (hormis les fichiers étrangers non suivis `.agents/`, `scratch/`, `PRESENTATION_IA_AGENTIQUE.md`, `gpu/third_party/fsr-vulkan`, `docs/preuves_avancement/2026-11-12/temple-samplers-capture.txt`).

<!-- End of archived handoff -->


---

## 2026-11-28T22:16:35.911711+00:00

SHA-256: `d77364297c8c3ce41b74e0051445a769967bd3b89a2c0f7b90e30dc76c66210c`

# Travail en cours (`dev-native`)

## Cible et état validé

- C115i sur `8bd022e` ajuste les réflexions RGBM et leur occlusion cubique, le soleil (SSAO, fondu 15–20 m, gain spéculaire 0,5), le test Z des godrays avec profondeur min 2×2 et le bloom à LOD 2 (120×67).
- SPIR-V, build MSYS2 et validation native 5 s **1209/1209**, sortie 0. Hybride 30 s **SelfTest 887** et **EngineTest 831 DC + 1177/1177**, arrêt au délai.
- Écart RGB absolu moyen par canal sur le framebuffer `PAGE_ROOT_MAIN` **42,4 → 30,2** sur 14 zones et **54,3 → 38,8** sur les sept points d’audit. [Mesures](../scratch/c115i_result.md) · [Galerie autonome](preuves_avancement/2026-11-28/preuves_avancement.html#c115i-menu-root).

## Incertitudes et expérience suivante

- Le front de la statue reste trop sombre, un point du mur et le faisceau sont trop clairs. Le natif emploie deux cascades d’ombre et le test synthétique confirme l’occlusion par la cascade globale. Leur couverture pixel par pixel reste à confronter aux quatre cascades PS4. Comparer les masques et les contributions HDR séparées sur le front et le plafond avant un nouveau réglage de lumière.
- C116 reste la prochaine itération d’animation pour les deux pigeons, les feuilles et les drapeaux. [Backlog](PLAN_MENU_TEMPLE_UI_BACKLOG.md).

## Travail non enregistré

- Diff C115i validé laissé dans l’arbre de travail selon la demande. Préserver le sous-module `gpu/third_party/fsr-vulkan` et les fichiers préexistants non suivis.

<!-- End of archived handoff -->
