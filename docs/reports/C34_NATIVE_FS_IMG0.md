# C34 étape 2 — fs_img0 native et phase VS[36]

Validation du 15 novembre 2026, branche `dev-native`, HEAD `b29d6de6dc2b6fa8e2b59f512523b21b4753c581` + modifications de travail. Aucun commit créé, aucune modification dans `gpu/`, aucun sous-audit ni sous-agent. Les exclusions utilisateur sont préservées.

## Hypothèse et référence

Hypothèse falsifiable : remplacer le bruit procédural par le mip0 capturé de fs_img0, avec les six lectures triplanaires du PS `1316fb95`, conserve une contribution lumineuse visible et occultée par la profondeur ; faire varier VS[36] modifie le framebuffer réel. La référence comportementale reste bb-probe et son ELF original.

Baseline : [C33 natif](C33_NATIVE_GODRAYS.md) et [C34 extraction](C34_FS_IMG0_NOISE.md), shaders [PS](../scratch/c32_ps/1316fb95.glsl) / [VS](../scratch/c32_ps/20e80630.glsl). Avant changement, le shader natif utilisait un bruit procédural périodique et une phase constante. Les preuves existantes de disposition et de swizzle sont réutilisées sans instrumentation GPU supplémentaire.

## Données et rendu

[Générateur reproductible](../scratch/c34_generate_noise.py), [données embarquées](../src/u2_standalone/godrays_noise_data.h). Le script exige le SHA-256 brut `7ad531053ab256ace0af98c50034e322fecc48212345f62fc893818676472c6c`, vérifie la bijection des offsets Morton XY dans les microtuiles 8×8 blocs Thin1DThin et décode les deux modes BC4 UNORM. Quantification R8 au plus proche, demi vers le haut ; aucune transformation sRGB. Le tableau occupe 262144 octets en mémoire (texte source environ 1 Mo), sans duplication RGBA ni décompression au runtime.

SHA-256 des pixels R8 : `0be19cba72bb720f93fb28d0afe3037a032fcd5474b294d82f1fd04b7e97f433`, identique au décodage de l'étape 1. Min/max **33/223**, moyenne **125.139968872070**, somme **32804692**, 262144 pixels non nuls. Test dédié dans `u2_engine_tests.cpp` : dimensions, non-nullité et statistiques exactes ; seconde assertion pour phase de référence et progression de deux secondes.

Le renderer crée une image **512×512 VK_FORMAT_R8_UNORM**, vérifie le support du filtrage linéaire, charge les pixels par staging avec transitions transfert→lecture shader, puis lie l'image au binding 2 des godrays. Le sampler existant fournit **REPEAT + LINEAR** ; un seul mip est exposé. Ressources possédées par le renderer et libérées avec la session ; aucun pointeur guest ni code PS4 exécuté. Pool et layout des descripteurs étendus au troisième sampler.

Le vertex shader produit attr3 = `0.5*0.35*abs(d)` et attr4 = `0.35*position + fract(VS[36]*(0,0.075,0))`. Les poids sont la direction caméra normalisée en valeur absolue, selon C33 ; ils correspondent à attr5. Le fragment shader pose `hi=attr4+attr3`, `lo=0.5+attr4-attr3` et lit chaque paire **xz, yz, xy**. Avec les sommes de paires nommées xz/yz/xy, le champ est exactement regroupé comme le PS : `(abs(d).z*xy + abs(d).y*xz)*0.5 + (abs(d).x*yz)*0.5`. La lecture `.r` du R8 correspond à `.y` du shader original sous le T# capturé `(R,R,R,1)` ; aucune composante verte inexistante n'est utilisée.

Push constant partagé VS/FS porté à **96 octets** (matrice, poids/soleil, vec4 phase). API `render` et `render_to_image` : paramètre final optionnel `time=0`, secondes écoulées depuis la phase capturée ; VS[36] = `12.5066671f + time`. Temps non fini rejeté avant soumission. Par défaut, capture et viewer gardent la phase de référence. Pour animer en temps réel : `$env:BB_NATIVE_GODRAYS_ANIMATE='1'` avant `scratch/run_native_test.ps1`. Le viewer fournit alors le temps monotone écoulé et continue de rendre même à caméra fixe. Ce choix d'origine temporelle est une convention du viewer, pas une nouvelle capture de constantes PS4.

Les deux SPIR-V `.inc` sont régénérés par `src/u2_standalone/shaders/build_godrays.ps1` (`glslc`, Vulkan 1.0). Matériaux, profondeur douce, atténuation, mélange HDR et post-traitement existants conservés.

## Validation

- `git diff --check` réussi.
- [Build MSYS2](../scratch/c34-step2-build.log) : compilation C++, liens des deux exécutables et déploiement réussis. Le processus PowerShell remonte **1**, comportement du runner déjà observé en C33/C34 étape 1 ; ce code n'est pas présenté comme 0. Les marqueurs de compilation/liens/déploiement et l'égalité SHA-256 du natif compilé/déployé complètent les tests. Exécutable : `bea81b1006b6e166765b3632673f71e57d4f85a6b04da074b79bac7b318a1cfc`.
- [Hybride 6 s](../scratch/c34-step2-hybrid-6.log), [runtime](../scratch/c34-step2-hybrid-runtime-6.log) : timeout avant autotests. [Complément 18 s](../scratch/c34-step2-hybrid-18.log), [runtime](../scratch/c34-step2-hybrid-runtime-18.log) : **SelfTest 886**, **full-body 831**, **EngineTest 831/831**, **STOPPED_AFTER_TIMEOUT**. Les deux assertions C34 communes expliquent 831 au lieu de 829. Aucun crash, Guest fault ou nouvelle assertion en échec. Journaux préservés et bb-probe résiduel arrêté.
- [Natif, commande sans argument](../scratch/c34-step2-native.log) : **848/848**, full-body **831**, sortie **0**, frame GPU 1 **2.28 ms**, capture réelle obtenue. Les deux assertions GPU supplémentaires comparent les framebuffers à time=0 et time=2 puis vérifient le rejet d'un temps infini. Les assertions C33 de contribution avec soleil et d'occlusion par écran opaque restent réussies.
- [Animation viewer, 3 s](../scratch/c34-step2-native-animation.log) : **848/848**, sortie **0**, frames observées 1, 48, 95 à caméra fixe, sans capture remplaçant la référence.
- Deux exécutions natives avec `VK_LAYER_PATH=C:/VulkanSDK/1.4.328.1/Bin`, `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` et `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT`. Aucun `Validation Error`, `Validation Warning` ou `SYNC-` dans les journaux, aucun fallback CPU observé.

## Preuve visuelle réelle

[PNG C34](preuves_avancement/2026-11-15/native-menu-temple-c34-img0.png), [galerie autonome](preuves_avancement/2026-11-15/preuves_avancement.html#c34), [provenance multiple](preuves_avancement/2026-11-15/provenance.json), [index](PREUVES_AVANCEMENT.md).

Le chemin existant `BB_NATIVE_CAPTURE` capture via `SDL_RenderReadPixels` après temple/titre et avant présentation. [BMP original](../scratch/c34-step2-framebuffer.bmp), [conversion reproductible](../scratch/c34_encode_framebuffer.ps1), [contrôle pixels](../scratch/c34-step2-pixel-validation.log). Conversion System.Drawing sans retouche ; SHA-256 des octets BGRA décodés identique avant/après : `e937f80697c6189bc51239fd4d1523a7bb6d1a6474fd293b3f7b1a1c7ec939d1`.

Inspection visuelle du PNG effectuée : faisceaux de plafond larges et fins, modulation lumineuse nuageuse, titre lisible, temple et végétation correctement composités. Il s'agit du framebuffer réel du build validé, pas du PNG de l'asset décodé. Comparaison C33/C25 qualitative : les instants de capture du titre ne sont pas synchronisés.

La galerie conserve les images C33 et C25 embarquées strictement identiques, et ajoute C34 en base64. [Vérification HTML](../scratch/c34-step2-html-validation.json) : trois PNG valides ; décodage C34 égal octet pour octet au fichier inspecté ; deux images antérieures inchangées. Vérification structurelle et binaire des images embarquées effectuée, sans revendiquer une inspection navigateur supplémentaire. La provenance conserve la capture et les métadonnées C33 dans `captures`, et expose C34 dans `capture` et `captures`.

## Limites et prochaine expérience

Seul mip0 a été capturé : pas de chaîne de mips originale. Le R8 quantifie l'interpolation BC4 avec une erreur maximale d'un demi niveau sur 255 ; une décompression GPU BC4 peut arrondir différemment. Le sampler natif demandé REPEAT/LINEAR et l'origine temporelle sont explicites ; tous les états sampler originaux ne sont pas démontrés ici. Matériaux, brouillard, bloom et tonemap restent ceux du viewer. Aucune équivalence pixel à pixel avec bb-probe n'est prétendue.

Prochaine expérience : comparaison native/hybride sous caméra et phase corrélées, puis récupération des mips et des états sampler manquants si les écarts observés la justifient. Une hypothèse unique est traitée ici : échantillonner le bruit capturé avec sa phase, sans changer les autres modèles de rendu.

Le suivi précédent est archivé intégralement dans `WORK_LOG.md` par `rotate_current_work.py`. Aucun commit, aucun changement dans `gpu/` ni dans les fichiers exclus.
