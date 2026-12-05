# C65 — Échéance de DcWait

C64 a identifié une suspension réelle dans « Par effraction ». C65 vérifie
que l'attente inscrit une échéance dans la file de l'instance et que
l'ordonnanceur attend un tick admissible avant de rendre la frame à la VM.

## Référence et mesure

`DcWait` (`0xA3E690`, symbole `wait` `0x568EAB14`) lit le premier argument
en float32. Le helper `0xA46B90` soustrait l'origine de l'instance à
l'horloge sélectionnée. La VM multiplie le tick relatif par le float32
`0x3b5a740e` à `0xA3E8D7`, puis ajoute le délai à `0xA3E8E4`.
Cela correspond à une horloge de 300 ticks par seconde, échantillonnée
par l'ordonnanceur du jeu.

L'ELF incrémente le numéro de minuteur à `instance+0x52c` et enregistre
le minuteur dans le conteneur à `instance+0x50`. Le chemin d'insertion
observé stocke le float32 à `0xA45086` dans le champ `+0x18` de l'entrée
de 40 octets, puis incrémente le nombre d'entrées à `conteneur+0x280`.
Pour un minuteur de type 1, la comparaison à `0xA45567` mène au retrait
lorsque l'échéance est inférieure ou égale à l'heure courante.

Les sondes de `bb-probe` ont corrélé par frame, instance et clé de
minuteur l'insertion, le retrait et la reprise dans une copie de
`SAVEDATA020`. La VM et l'ordonnanceur étaient ceux de l'ELF. La séquence
est reproduite avec les impulsions `cross` du rapport C64, environ 19 s
après la première lecture du pad.

| Argument | Tick relatif à l'appel | Échéance stockée | Heure du retrait | Reprise |
| --- | ---: | ---: | ---: | --- |
| 0,5 s | 0 | 0,5 s (`0x3f000000`) | 0,516666651 s (155 ticks) | même frame, PC 4 |
| 1 s | 0 | 1 s (`0x3f800000`) | 1,00666666 s (302 ticks) | même frame, PC 4 |

Dans les deux cas, le numéro passe de 0 à 1 et l'insertion occupe le
premier emplacement de la file. Le retrait observe un seul minuteur
présent. Les deux appels écrivent le résultat 1 et retournent le statut 2.
Le journal donne l'heure examinée par l'ordonnanceur au retrait. Il ne
donne pas la cadence de toutes ses interrogations. La capture lit le tick
relatif produit par le helper et l'heure consommée par l'ordonnanceur.
Elle ne départage pas les branches d'horloge locale et réseau du helper.

- Base du code : `0fb72e1`, avec sondes temporaires.
- ELF SHA-256 : `09546F611636DD642FCEAB51469714E1A7FFD529FA3A009525659902882BAD18`.
- Binaire instrumenté SHA-256 : `7A21BDA6BBCBFFEFA91B74AA42EE8117F79B57626D70D3A2B43A992403EA46CB`.
- Journal local : `scratch/c65-elf-run1/runtime.log`, lignes 804 à 819.
  Harnais local : `scratch/c65_instrument.py` et `scratch/c64_probe.py`.

## Chemin natif

Le moteur autonome reconnaît le symbole dans `CALL_NATIVE` et calcule
l'échéance avec les deux opérations float32 de l'ELF. Il garde celle-ci
avec la continuation. L'appelant fournit le tick relatif du domaine de
jeu à chaque interrogation. Avant l'échéance, la continuation reste
suspendue. Au premier tick présenté qui atteint ou dépasse l'échéance,
le moteur consomme l'attente et reprend au compteur suivant.

Les tests couvrent `0,5` et `1,0`, l'égalité à l'échéance, une
interrogation tardive, une reprise unique, une horloge absente et un délai
invalide. Le périmètre autonome couvre le chemin mesuré à un argument
positif et fini. La file ELF et ses adresses restent propres au scénario
de référence. Le détour hybride existant et le viewer ne déclenchent pas
automatiquement cette primitive. La prochaine expérience peut connecter
l'horloge de scène à une véritable invocation DC00 dans le natif.

Les sondes temporaires ont été retirées. Le build MSYS2 et
`git diff --check` passent. Le natif sort avec le code 0 et
`EngineTest 894/894`. L'hybride atteint le délai prévu de 30 s avec
`SelfTest 886` et `EngineTest 874/874`, sans faute ni nouvelle assertion.
Le contrôle final trouve zéro processus `bb-probe.exe` ou `lldb.exe`.
