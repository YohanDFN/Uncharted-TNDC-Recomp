# C64 — Suspension DC00 dans Par effraction

Le test vérifie si un appel DC00 déclenché dans le jeu atteint le statut 2
et si la VM ELF réexécute ensuite la même frame au compteur suivant.

## Scénario et mesure

La sauvegarde locale `SAVEDATA020` indique « Campagne 4% Terminée -
Par effraction ». Chaque essai utilise une copie de cette sauvegarde.
Le train reste une piste pour une expérience ultérieure. Les entrées
`cross` sont envoyées par `BB_PAD_FILE` après la première lecture du pad
pour reprendre la partie. Les journaux du chapitre identifient le montage
de `SAVEDATA020` et des demandes de ressources `museum-courtyard-1`.

`BB_U2_MODULES=none` et `BB_U2_SELFTEST=0` laissent les trois fonctions
de la VM dans l'ELF d'origine et écartent les appels du harnais moteur.
Deux callbacks temporaires vérifient les octets des instructions ELF.
Le premier prend la cible indirecte dans le registre sauvegardé à
`0xA14626`, avant l'appel original à `0xA14638`. Le deuxième reçoit
la frame et la pile d'origine à `0xA14D07`, la branche du statut 2.
La sonde existante à `0xA14120` signale la reprise si la frame, le
descripteur et le compteur concordent sur le même thread.

La trace est bornée à 12 suspensions. Elle lit les arguments du registre
virtuel et de la copie passée à l'appel, puis la valeur du registre
destination. Les lectures de la frame, du descripteur, de l'instruction
et de la copie des arguments sont bornées et vérifiées. Elle ne suit pas
les mutations des objets éventuellement pointés par des arguments.

## Résultat

Essai 4, journal local `scratch/c64-elf-run4/runtime.log`, base ELF
`0x0b100000`. À partir de cette base, `0x0bb3e690` identifie `DcWait`
(`0xA3E690` dans le registre de la scène). Voici le cas complet.

```text
[C64] status=2 branch frame=0x105d8473e0
[C64] pc=3 next=4 image=0xb100000 code=0x10331d4128 target=0xbb3e690 argc=1 dst=r0 result=0x1
[C64] arg0 input=0x3f000000 after=0x3f000000
[C64] resume frame=0x105d8473e0 code=0x10331d4128 pc=4
```

Le statut 2 suspend l'exécution. La reprise entre dans la même frame
sur l'instruction suivante. La valeur retournée par le callback et
écrite dans le registre VM vaut 1. L'argument `0x3f000000` représente
`0.5` en float32 et reste inchangé dans la copie des arguments.
Un deuxième appel `DcWait` suspend avec `0x3f800000` (`1.0`).
Deux autres suspensions ont pour cible `DcWaitBoolean` (`0xA41610`).
Leur reprise individuelle n'a pas été corrélée dans cet essai.

L'essai 3, sans la sonde de cible, avait déjà observé le même couple
suspension et reprise pour le compteur `3 → 4` et les mêmes bits
d'argument. L'essai 1 avec le compteur générique `BB_GUEST_HOOKS` a
échoué à réserver la mémoire du relais avant l'exécution de la VM.
Les captures des essais 3 et 4 n'utilisent aucun débogueur externe.

- Base du code : `31ef01c`, avec instrumentation temporaire.
- SHA-256 de l'ELF : `09546F611636DD642FCEAB51469714E1A7FFD529FA3A009525659902882BAD18`.
- SHA-256 de `bb-probe.exe` instrumenté (essai 4) :
  `9BC5ED3BC322EDDE82DBE0DDDA8D48109670317829A13BB4C59B73FA0B8BFF49`.
- Harnais de reproduction local : `scratch/c64_instrument.py` et
  `scratch/c64_probe.py c64-elf-run4 90`. Les impulsions `cross` de 350 ms
  sont espacées de 3 s. La première démarre environ 19 s après la
  première lecture du fichier pad.

Les sondes ont été retirées après capture. Après restauration, le build
MSYS2 passe. Le test natif de 6 s sort avec le code 0 et
`EngineTest 891/891`. Le test hybride de 30 s atteint le délai attendu
avec `SelfTest 886` et `EngineTest 871/871`, sans faute ni assertion.
Le contrôle de fin ne trouve aucun processus `bb-probe.exe` restant.

## Limite et prochaine expérience

La trace prouve le retour du callback, le statut et le compteur de
reprise. Elle ne mesure ni la durée effective de l'attente ni les champs
d'ordonnancement modifiés. Le détour C actuel de `DcWait` retourne 1
avec le statut 0. La prochaine expérience doit relever les champs
d'échéance et l'horloge du scénario avant de porter cette attente
dans l'ordonnanceur natif.
