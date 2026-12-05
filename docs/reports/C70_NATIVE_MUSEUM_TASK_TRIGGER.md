# C70 — Progression de tâche et déclencheur natif du musée

## Hypothèse et périmètre

Le nœud C68 chargé depuis `tasks.bin`, avec son état initial zéro copié
dans une scène native, permet de reproduire le passage C67 vers
`waiting` puis l'attente C66 jusqu'au tick de réveil. L'absence de nœud
doit être rejetée, jamais assimilée à cet état zéro.

Cette API effectue un replay sémantique des trois conditions C67 depuis
l'état intermédiaire `0x3ed2be7a`. Elle ne lance pas le bytecode des
descripteurs `0x32058/78/98`. L'action `waiting/main` est chargée et
interprétée par `u2_native_RunDcStateWaitReplay`, puis reprise par
`u2_native_ResumeDcScript`. Aucun branchement supplémentaire au viewer,
aucun détour et aucun changement visuel.

## Preuves et implémentation

- [C68](C68_MUSEUM_TASK_STATE.md) et son lecteur
  [Python](../scratch/c68_task_definition.py) fournissent la chaîne export
  `0x6e51b48f` → racine `0x6577a65a` → sous-nœud `0xba5c7494`.
  Le lecteur C++ vérifie chaque bit de relocalisation, taille et alignement,
  puis copie zone `0x9eb59025` et état initial `0`. Aucun pointeur du fichier
  n'est conservé. Un échec préserve la sortie.
- Le lecteur Python a été relancé sur les données : SHA-256
  `b50a0a85d74be7f90e3a13f5293f4771563ccace6978bb98d74a90c3d0838a6d`,
  nœud `0xb668`, mot d'état `0x2a790`, valeur `0`.
- La recherche suit la première correspondance, comme le lecteur C68.
  Un contrôle d'unicité ajouté initialement rejetait le fichier réel :
  le parcours de la plage déclarée rencontre aussi l'ID racine aux
  emplacements `0x858` et `0x1328`, après la paire `0x758`.
  Ce contrôle non établi a été retiré. Aucune nouvelle interprétation
  générale de cette table n'est déduite.
- Lecture statique de `ss-museum.bin` : constantes de `0x32098`
  à `0x5be48`, destination `done` = `0xb4e4034e`.
- Lecture statique de `task-defines.bin` : export `0xebee8318`,
  descripteur `0x40`, code `0x5c`. Le script lit le champ `+0x38`,
  déréférence le mot et compare à `3` (`CMP_EQ` `0x1d`).
- Désassemblage statique de `0xA5D6E0` : état `3` inactif,
  état `2` actif sans dépendances (`0xA5D705..0xA5D716`). Les autres
  chemins consultent les dépendances. Aucun code ELF n'a été exécuté.

## Résultat et validation

Le cas zéro C68 déclenche `waiting` (`0xb2bef232`) pour la racine
`0xc3430824`, suspend l'action réelle et termine avec résultat `1`
au tick `150`, après suspension au tick `149`. Les entrées de test
`1` et `2` ne déclenchent pas le chemin `0x32058`. Le cas actif explicite
`2` emprunte `0x32078`, et le cas terminé `3` sélectionne la destination
de `0x32098` sans lancer l'attente.

Validé le 2026-11-19, branche `dev-native`, base `9c92cec` :

- `git diff --check` : réussi.
- `powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1` : réussi,
  journal `scratch/c70-build-final.log`.
- `powershell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 2` :
  **911/911**, dont 831 tests de corps natifs, sortie **0**,
  journal `scratch/c70-native-final.log`. Aucune assertion échouée,
  faute guest ou crash observé. Le premier essai (902/911) est conservé
  dans `scratch/c70-native-test.log` pour expliquer la correction du lecteur.
- Tests supplémentaires : chemins NULL/vide/absent, sortie NULL, magic,
  racine/sous-nœud absents, bits de relocalisation, pointeurs débordants
  ou désalignés, compteurs, masque tronqué, mot d'état hors bornes,
  préservation atomique, tâche absente, réinitialisation, double lancement,
  horloge manquante et double reprise.
- Test hybride/SelfTest non exécuté : `run_test.ps1` lance `bb-probe.exe`,
  explicitement interdit pour C70. Ni bb-probe ni LLDB n'ont été lancés.

## Limites et prochaine expérience

Le prédicat inactif est borné au replay de l'état zéro observé ; les états
non nuls bloquent ce chemin. L'activité de l'état `1` reste indéterminée
et renvoie `nullopt`, plutôt qu'un résultat de dépendances inventé.
Le reset prouvé n'établit pas une restauration générale de sauvegarde.
`done` désigne ici la transition synchrone ; son action n'est pas rejouée.
La prochaine expérience doit établir les dépendances nécessaires et le
routage des instances avant une intégration dans la boucle de scène.

`docs/CURRENT_WORK.md` et `docs/WORK_LOG.md` sont conservés conformément
à la demande de cette itération.
