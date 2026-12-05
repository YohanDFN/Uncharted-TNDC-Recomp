# C66 — Première action de scène dans la boucle native

C66 vérifie si la VM autonome peut exécuter jusqu'au retour une action
StateScript réellement observée dans `bb-probe`, en recevant les ticks
de la boucle du viewer. Le cas choisi est l'attente de 0,5 s du musée.

## Rattachement à la scène

Dans l'ELF en jeu, les deux attentes de C65 ont les écarts suivants,
mesurés entre le descripteur et ses deux pointeurs. Ils donnent chacun
un appariement unique dans `ss-museum.bin` et la même base relocalisée
`0x10331a2070`.

| Attente | Écarts code et constantes | Descripteur dans le fichier | Bytecode | Constantes |
| --- | --- | ---: | ---: | ---: |
| 0,5 s | `0x29db8`, `0x29dd8` | `0x320b8` | `0x5be70` | `0x5be90` |
| 1 s | `0x13c10`, `0x13c30` | `0x23698` | `0x372a8` | `0x372c8` |

Le cas 0,5 s correspond à la racine `0xc3430824`, à l'état
`waiting` (`0xb2bef232`) et à la première action de la piste
`main` (`0x87f13bc2`). Dans le fichier mesuré, la chaîne passe par
`0x1f88 → 0x6090 → 0xc4e8 → 0x11d48 → 0x16b00 → 0x207d8 → 0x320b8`.
Le code vérifie les tags des structures, les bornes, les alignements et
la présence du bit de relocalisation avant chaque lecture de lien.
La boucle ELF à `0xA19ABA` interprète ces bits par emplacement de
8 octets. Au moment d'exécuter l'action, l'ELF lit le descripteur à
`action+8` et appelle `ScriptManager::Run` à `0xA4980A`.

Le script sélectionné charge `wait`, lit le float32 `0.5`, le copie
dans le premier registre d'argument, appelle la primitive puis retourne
son résultat. La sonde a observé le retrait du minuteur à `0.5` dans
cette exécution, avec reprise au PC 4. Les arguments supplémentaires
passés par l'appelant ELF ne sont pas nécessaires à ces
cinq instructions. Le registre d'argument utilisé est écrit par le
script avant l'appel.

Deux opcodes complètent le chemin autonome. `LOAD_F32` (`0x40`,
`0xA14A17`) lit les 32 bits bas d'un emplacement de 8 octets et
préserve les bits hauts du registre scalaire. `MOV` (`0x16`,
`0xA14220`) copie le registre complet et, dans le natif, sa catégorie
scalaire ou symbole.

## Exécution dans le viewer

`BB_NATIVE_LEVEL=museum-courtyard-1` et
`BB_NATIVE_DC_REPLAY=museum-wait` lancent ce script après le chargement
de l'aperçu existant. La continuation appartient à la boucle de cette
scène. Le tick script est calculé à partir des deltas bornés de mise à
jour du viewer, à 300 Hz. La fermeture de la scène détruit la
continuation si elle attend encore.

Le journal natif final montre une suspension au tick 0 et un seul
retour au tick 152 avec le résultat 1. Le test moteur alimente aussi
la même action avec une horloge contrôlée : elle reste suspendue au
tick 149, se termine au tick 150 et refuse une reprise supplémentaire.

L'essai de fermeture envoie `WM_CLOSE` à la fenêtre du processus dès
que le journal signale la suspension. Avant la correction du traitement
de l'événement SDL, la boucle atteignait son délai et l'action reprenait.
Avec `SDL_EVENT_WINDOW_CLOSE_REQUESTED` pris en compte pour la fenêtre
du viewer, le processus sort avec le code 0 et journalise l'annulation.
Aucune reprise n'apparaît dans cet essai.

Le mode appelle directement l'action observée. `waiting` diffère de
l'état initial de cette racine. La sélection originale de l'état et le
déclencheur d'événement restent à porter. Le mode ne modifie pas le
rendu. Le prochain lot peut établir l'événement qui entre dans
`waiting` et son rattachement à une instance de scène.

- Base : `d4be020`, avec sondes temporaires pour la capture ELF.
- ELF SHA-256 : `09546F611636DD642FCEAB51469714E1A7FFD529FA3A009525659902882BAD18`.
- Module `ss-museum.bin` SHA-256 : `8961E53403BF0C3E35A1B54C5AF779A3597C7F0C022C995BB519B1CF514008E0`.
- Binaire instrumenté SHA-256 : `A27B6216A85AB0BDAFA673FD9FDA61C692FFDAA06A593D022F6EA7F59AB0B20D`.
- Trace locale : `scratch/c66-elf-run1/runtime.log`, lignes 804 à 823.

Les sondes temporaires ont été retirées. Le build MSYS2 et
`git diff --check` passent. Natif de 6 s : `EngineTest 895/895`, sortie 0.
Hybride de 30 s : `SelfTest 886`, `EngineTest 875/875`, délai attendu,
sans faute ni nouvelle assertion. Les journaux finaux sont
`scratch/c66-native-final.log`, `scratch/c66-native-cancel.log` et
`scratch/c66-hybrid-final.log`. Le contrôle de fin ne trouve aucun
processus `bb-probe.exe`, `uncharted2-native.exe` ou LLDB.
