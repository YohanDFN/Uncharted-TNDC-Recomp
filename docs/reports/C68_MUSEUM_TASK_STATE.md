# C68 — Origine de l'état de la sous-tâche du musée

L'hypothèse à tester est que la sous-tâche
`museum-courtyard-1-lower-balcony` reste à son état initial au moment
où « Par effraction » entre dans `waiting`. L'alternative testée est
une écriture de progression propre à la reprise de cette sous-tâche.

## Définition sérialisée

Le lecteur de diagnostic suit le tableau d'exports de `tasks.bin`,
l'export `0x6e51b48f`, la racine `museum` (`0x6577a65a`), puis le
sous-nœud `0xba5c7494`. Chaque lien est vérifié par son bit de
relocalisation, ses bornes et son alignement. La table contient 496
racines et `museum` 34 sous-nœuds.

| Élément | Valeur mesurée dans le fichier |
| --- | --- |
| Racine `museum` | `0x1320` |
| Sous-nœud `museum-courtyard-1-lower-balcony` | `0xb668` |
| Identifiant de zone à `nœud+0x28` | `0x9eb59025`, `museum-courtyard-1` |
| Lien relocalisable à `nœud+0x38` | `0x2a790` |
| Mot d'état initial à `0x2a790` | `0` |

Le SHA-256 de `tasks.bin` est
`b50a0a85d74be7f90e3a13f5293f4771563ccace6978bb98d74a90c3d0838a6d`.
Le lecteur local est `scratch/c68_task_definition.py`.

## Sondes et premier essai

Les sondes intégrées vérifient les signatures ELF avant d'observer
les écritures immédiates `0xA5A3F6`, `0xA5AD1E`, `0xA5C354` et
`0xA5EAD4` (valeurs 0, 1, 2 et 3). Elles filtrent le sous-nœud par
son ID et son ID de zone. Le pointeur de destination doit correspondre
au lien vivant à `+0x38`. Une sonde à `0xA5D6E0` lit le mot d'état
consulté par `task-subnode-active?`.

Un démarrage avec une copie de `SAVEDATA020` donne le nœud
`0x1032f33228` et son mot d'état à `0x1032f52350`. Leur différence
est `0x1f128`, exactement l'écart `0x2a790 - 0xb668` dans
`tasks.bin`. La première écriture observée est `0 → 0` à
`0xA5A3F6`, avant le menu. Le même site remet le mot à 0 après les
entrées de reprise et avant le chargement de la cour. Après montage
de la sauvegarde pour le scénario, le prédicat lit encore 0.

Les sondes de pré et post-relocalisation à `0xA19A00` et
`0xA19B05` ont été installées sans produire d'échantillon pour ce
module. La preuve de correspondance vient des liens sérialisés,
de l'écart runtime et des accès observés. Les sondes d'écriture
ne couvrent pas une écriture indirecte à une adresse inconnue.

## Origine des deux remises à zéro

Le deuxième essai relève aussi l'adresse de retour de la fonction de
remise à zéro (`[rbp+8]` dans la pile ELF). Les deux écritures ont le
même appelant. Le retour `0xA57F45` correspond au `call 0xA5A270`
à `0xA57F40` dans la routine `0xA57DC0`.

| Moment dans l'essai 2 | Observation |
| --- | --- |
| Avant le menu, lignes 147–148 | Appelant `0xA57F45`, écriture `0 → 0` |
| Après la sélection de reprise, lignes 633–634 | Même appelant, même écriture et même mot d'état |
| Après montage de la sauvegarde pour jouer, lignes 799–806 | Le contrôle d'activité lit `0` |

Pour cette sous-tâche et cette sauvegarde, l'état consommé par le
prédicat C67 est l'état zéro produit par la remise à zéro commune au
démarrage et à la reprise. Aucune des écritures instrumentées vers
1, 2 ou 3 n'a été observée pour ce nœud avant le contrôle. D'autres
nœuds peuvent suivre des chemins différents. La routine de reprise
peut traiter des prérequis après le reset. Ce lot ne déduit aucune
règle générale de restauration à partir de cette seule sous-tâche.

- Base du code : `bb8b2f0`, avec sondes temporaires.
- ELF SHA-256 : `09546F611636DD642FCEAB51469714E1A7FFD529FA3A009525659902882BAD18`.
- Binaire instrumenté de l'essai 2 SHA-256 :
  `619CF13CDB28C993DF7498036F7615521E1B850FC45E990D47DA41DAF0D7CA13`.
- Journaux locaux : `scratch/c68-elf-run1/runtime.log` et
  `scratch/c68-elf-run2/runtime.log`. Harnais :
  `scratch/c68_instrument.py`, `scratch/c68_caller.py` et
  `scratch/c64_probe.py` avec les impulsions pad de C67.

## Suite native

La prochaine itération peut porter la lecture native de ce nœud et
un état possédé par la scène, alimenté par une initialisation de
tâche prouvée. Le test doit distinguer un nœud dont l'état a été
initialisé à 0 d'un nœud absent, puis raccorder le prédicat de C67 à
l'action de C66. Les autres états et la reconstruction générale des
prérequis restent à mesurer.

Les sondes temporaires ont été retirées et les exécutables reconstruits.
Le build MSYS2 et `git diff --check` passent. Le natif sort avec le
code 0 et `EngineTest 895/895`. L'hybride atteint le délai attendu de
30 s avec `SelfTest 886` et `EngineTest 875/875`, sans faute ni nouvelle
assertion. Aucun processus `bb-probe.exe`, natif ou LLDB ne reste ouvert.
