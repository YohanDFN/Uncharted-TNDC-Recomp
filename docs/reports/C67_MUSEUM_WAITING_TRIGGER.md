# C67 — Déclencheur de waiting au musée

Le lot cherche ce qui fait entrer la racine StateScript `0xc3430824`
dans `waiting` dans « Par effraction ». L'action `waiting/main` est déjà
exécutable en diagnostic dans le natif. Le critère de cette capture est
de relier le script appelant, la transition et l'action suspendue à
la même instance.

## Données et contrat ELF

La racine `0x1f88` dans `ss-museum.bin` désigne `0x167d4e25` comme
état initial. Son action `0x32038` teste le chargement de
`museum-courtyard-1` et la présence de `player` et de `flynn`.
Elle peut demander l'état `0x3ed2be7a`.

Dans cet état intermédiaire, trois actions interrogent les données de
progression `(museum, museum-courtyard-1-lower-balcony)`. Elles testent
le résultat du defun au PC 6 avant l'appel éventuel au PC 10.

| Descripteur | Defun | Condition | Destination si vraie |
| --- | --- | --- | --- |
| `0x32058` | `0x4d2bf414` | Sous-tâche inactive et non terminée | `waiting` |
| `0x32078` | `0x13e68c9f` | Sous-tâche active | `waiting` |
| `0x32098` | `0xf1360136` | Sous-tâche terminée | `done` |

Les deux identifiants de progression sont `museum` (`0x6577a65a`)
et `museum-courtyard-1-lower-balcony` (`0xba5c7494`). La table de
`tasks.bin` contient cette sous-tâche à `0xb668`. L'ELF résout les deux
IDs par `DcTaskFind` (`0x9FEB90`, recherche à `0xA572D0`), puis
`task-subnode-active?` mène à `0xA5D6E0`. Ce helper teste une valeur
d'état derrière un pointeur du nœud vivant et consulte ses dépendances
sur certains chemins. La définition sérialisée seule ne donne donc pas
l'état de progression.

L'argument de `go` est un ID d'état. Le symbole `0xc2c05f3a` résout
`DcGo` à `0xA44330`. Cette fonction appelle `0xA2ECC0` avec l'instance
et l'état de destination. Le chemin ELF écrit l'état dans
`instance+0x0c` à `0xA2F344`. `DcGo` rend le statut VM 1 après la
transition. Cette chaîne distingue un changement d'état synchrone
d'un événement reçu de l'extérieur.

## Capture du passage à waiting

L'essai 3 utilise une copie de `SAVEDATA020`, les entrées du pad et la
VM ELF, avec les détours natifs désactivés. La sonde à `0xA14626`
confirme la cible `0xA44330` avant l'appel. Elle rattache les descripteurs
aux données de scène par leurs écarts bytecode/constantes et le hash de
la racine. La sonde à `0xA2ECC0` relève le champ d'état avant l'écriture.

```text
[C67] DcGo frame=0x105d846e40 desc=0x32038 pc=18 dest=0x3ed2be7a
[C67] transition frame=0x105d846e40 owner=0x105da21b80 previous=0x167d4e25 next=0x3ed2be7a
[C67] DcGo frame=0x105d847278 desc=0x32058 pc=10 dest=0xb2bef232
[C67] transition frame=0x105d847278 owner=0x105da21b80 previous=0x3ed2be7a next=0xb2bef232
```

Le descripteur `0x32058` sélectionne le prédicat « inactive et non
terminée ». Son branchement conditionnel saute l'appel si le résultat
du defun vaut zéro. L'appel observé au PC 10 prouve le résultat non nul.

Le premier essai avait atteint le chargement du musée sans enregistrer
la transition. Dans le deuxième essai, l'installateur de sondes a
signalé `Callbacks: no thunk memory`. L'essai 3 a enregistré le chemin
avec des sondes recentrées, sans débogueur externe.

- Base du code : `47dd492`, avec instrumentation temporaire.
- ELF SHA-256 : `09546F611636DD642FCEAB51469714E1A7FFD529FA3A009525659902882BAD18`.
- Binaire instrumenté de l'essai 3 SHA-256 :
  `61241A5A7E4414AE721A7B4D9431714E8087251EA31643A702835512692C6DF2`.
- Journal local : `scratch/c67-elf-run3/runtime.log`, lignes 810 à 824.

L'essai 4 reproduit les deux appels à `DcGo` et suit la progression
jusqu'à la primitive. Le defun de `0x32058` appelle deux fois
`DcTaskFind(0x6577a65a, 0xba5c7494)`. Le contrôle d'activité reçoit le
nœud vivant `0x1032f33228`, dont l'état lu derrière `+0x38` vaut 0.
Le prédicat complet passe au PC 10, puis l'ELF démarre l'action
`0x320b8` et atteint l'attente de 0,5 s. La même frame reprend au PC 4.

La sonde distingue les rôles dans cet essai. L'instance
`0x105da1cb00` reçoit le changement d'état. L'appel ELF à
`ScriptManager::Run` pour `0x320b8` passe par la piste
`0x105da21248` sur l'instance `0x105da20c00`, qui porte également le
minuteur. Son champ `+0x0c` vaut 0. Il ne faut pas le prendre pour
l'état de la racine. Ces pointeurs valent pour cette exécution.

- Binaire instrumenté de l'essai 4 SHA-256 :
  `C649FCCE35270B62BE906F23F722CDBFAB39B9BB93AEB38E95448E22B294B4F8`.
- Journal local : `scratch/c67-elf-run4/runtime.log`, lignes 811 à 827.
- Harnais local : `scratch/c67_lean.py`, `scratch/c67_follow.py` et
  `scratch/c64_probe.py`, avec les impulsions pad de C65.

## Suite native

Le mode de C66 reste disponible. Le viewer ne charge pas de graphe
des tâches et ne possède pas l'état vivant du nœud observé. Le détour
`DcTaskFind` présent dans l'hybride retourne 0. Utiliser ce retour comme
source d'état ferait passer un nœud introuvable pour une sous-tâche
inactive. Aucun déclenchement natif n'a été ajouté dans ce lot.

La prochaine expérience consiste à charger la définition de cette
sous-tâche depuis `tasks.bin`, puis à tracer l'origine de sa valeur
de progression dans le scénario de reprise. Le futur test de
transition devra distinguer les états inactif, actif et terminé et
vérifier le routage de la racine vers l'instance de piste.

Pour retrouver la définition, l'export `0x6e51b48f` mène à la table
des tâches et à la racine `museum` à `0x1320`. Son champ `+0x30`
conduit à la sous-table contenant la paire `0xba5c7494 → 0xb668`.
Les six liens aux slots `0x40`, `0xa0`, `0x760`, `0x1350`,
`0x1b18` et `0x2fd8` portent tous un bit de relocalisation.

Les sondes ont été retirées et les exécutables reconstruits. Le build
MSYS2 et `git diff --check` passent. Natif de 6 s :
`EngineTest 895/895`, sortie 0. Hybride de 30 s : `SelfTest 886`,
`EngineTest 875/875`, délai attendu, sans faute ni nouvelle assertion.
Il ne reste aucun processus `bb-probe.exe`, natif ou LLDB.
