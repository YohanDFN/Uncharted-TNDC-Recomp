# C63 — Suspension et reprise DC00

L'hypothèse est qu'une exécution autonome peut reprendre au prochain opcode
après le statut 2 si elle possède la pile complète et les octets du pack jusqu'à
la fin de l'exécution. Le test discriminant détruit le pack source entre deux
appels publics et vérifie le retour du sous-script jusqu'à la frame racine.

## Référence ELF

- `Run` (`0xA14F20`) range le descripteur du script dans la frame à `+0x08`.
  Il rend à son appelant la frame retournée par `ExecuteScriptCode`.
- `ExecuteScriptCode` avance le compteur avant l'exécution de l'opcode.
  Après un appel natif, `0xA14718` dirige le statut 2 vers `0xA14D07`,
  qui remet le résultat de sortie à zéro et retourne la frame courante.
  Le statut 1 dirige la VM vers le déroulage de la pile à `0xA14D54`.
- `LOAD_SYM` (`0xA14366`) lit les 32 bits bas d'un slot de constantes de
  8 octets, appelle la recherche ELF à `0xA15300` et lit la valeur du slot
  retourné. Le symbole absent emprunte la branche ELF vers `0x9F37B0`.
- L'entrée réelle `0x0F2FB293` de `script-funcs.bin` contient
  `0c 00 00 40 00 00 00 00` à `0x880`. L'immédiat 16 bits vaut 16384
  et l'instruction suivante retourne le registre 0.

## Exécution hôte

L'objet d'exécution possède le pack reparsé, ses frames et les associations
explicites entre symboles et callbacks hôte. L'API distingue refus,
suspension, fin et abandon. Elle conserve la frame courante et ses appelants
pendant la suspension. La fin et l'abandon libèrent cet état.

Le périmètre couvre `RET`, `LOAD_IMM16`, `LOAD_SYM`, `CALL_DEFUN`,
`CALL_NATIVE` et `ADD_IMM`. La résolution des sous-scripts reste locale au
pack. Les bornes de lecture suivent la fin du pack et les offsets suivants
connus. La pile et le nombre d'instructions par reprise sont bornés.
Les tests couvrent l'entrée réelle, deux suspensions imbriquées dans un
sous-script, la destruction du pack source, le refus d'écraser une
continuation, le symbole absent, la liaison absente, le statut d'abandon
et l'épuisement des frames.

La validation de l'hybride a aussi exposé une faute à l'appel indirect
de `CALL_NATIVE` lors du démarrage de `DCLoader`. La VM C traitait la
constante de `LOAD_SYM` comme un pointeur direct. Le chemin hybride
utilise désormais la recherche de slot observée dans l'ELF et vérifie
l'alignement et la région des deux lectures.

## Validation du 17 novembre 2026

- `git diff --check` et `scratch/build_msys2.ps1` réussis.
- Natif, `scratch/run_native_test.ps1 6` : `EngineTest 891/891`, dont
  831 détours testés en sandbox, trois packs au démarrage et sortie 0.
- Hybride, `scratch/run_test.ps1 30` : `SelfTest 886`,
  `EngineTest 871/871`, délai attendu, sans faute ni nouvelle assertion.
  Avant correction, le même test avait journalisé une faute en
  `runtime_u2_vm_execute` malgré `STOPPED_AFTER_TIMEOUT`.
- Journaux locaux conservés dans `scratch/c63-*.log`, dont
  `c63-hybrid-runtime.log` avant correction, `c63-hybrid-final-runtime.log`
  après correction et `c63-elf-runtime.log` pour la référence ELF.

## Limites et prochaine expérience

L'entrée réelle est lancée par le test moteur. Le démarrage de 30 secondes
avec les trois détours VM désactivés a tracé quatre appels `EvalEx`.
Cette trace ne relie aucun appel à l'entrée testée et n'établit aucune
suspension en jeu. La prochaine expérience est d'atteindre un événement
d'attente d'hélicoptère dans `bb-probe`, puis de relever le symbole, les
arguments, le statut et les mutations jusqu'à la reprise. Les motifs
`0xCD5F5D97` dans `ss-warzone.bin` et `0x83064E7E` dans
`ss-train.bin` et `ss-warzone.bin` servent de pistes pour la capture.
