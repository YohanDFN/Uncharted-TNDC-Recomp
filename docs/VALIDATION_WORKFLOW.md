# Validation des itérations

Consigner l'hypothèse, la preuve existante, l'événement attendu et les fichiers touchés. Lorsque la demande autorise l'exécution, une même session peut cadrer, modifier et valider. Demander un arbitrage pour une décision d'architecture, un changement de périmètre ou une opération qui exige une autorisation. Déléguer les analyses indépendantes dont le résultat est vérifiable, ou les exécutions qui nécessitent un accès indisponible dans la session. Garder un seul écrivain par espace de travail.

| Changement | Vérification de clôture |
|---|---|
| Documentation ou consignes | Vérifier le diff, le contenu et les liens. |
| Runner ou build | Vérifier un cas positif et les échecs que le script doit signaler. Exercer les points d'entrée réels affectés. |
| Diagnostic | Obtenir le marqueur ou la capture dans le scénario demandé. Vérifier le retrait de l'instrumentation si elle était temporaire. Réutiliser la baseline si les sources et le binaire de clôture sont identifiés. |
| Code hybride ou natif seul | Builder la cible touchée, lancer son test ciblé puis le runner du mode. |
| Code partagé, couplage des modes ou configuration commune | Builder les deux cibles et valider les deux scénarios concernés. |
| Évolution visible dans le natif | Capturer le framebuffer du run validé, inspecter l'effet et publier le PNG. Réutiliser une référence `bb-probe` compatible. Comparer aussi au natif précédent quand cela aide à isoler l'effet. |

Pour un nouveau détour, conserver la preuve runtime préalable, la vérification ABI et les cas limites du propriétaire. Pour un widget entier, inventorier les passes et assets nécessaires. Pour une correction locale, tester les propriétés touchées, par exemple l'ordre des passes, le blend ou la géométrie. Vérifier le décompte de soumissions quand il fait partie du comportement attendu.

## Commandes locales

Exécuter les scripts Windows avec PowerShell. `build_msys2.ps1` utilise Ninja de façon incrémentale et accepte `-Target Hybrid`, `-Target Native` ou `-Target All`. `-Configure` relance la configuration CMake. `-Deploy` actualise les exécutables utilisés par le lanceur normal sous `out/`. La validation utilise directement les binaires sous `out/gpu/`. Faire la mise en paquet séparément.

```powershell
powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1 -Target Hybrid
powershell -ExecutionPolicy Bypass -File scratch/run_test.ps1
powershell -ExecutionPolicy Bypass -File scratch/build_msys2.ps1 -Target Native
powershell -ExecutionPolicy Bypass -File scratch/run_native_test.ps1 6 -Expect 'realtime frame=' -Capture
python -m unittest discover -s tests -p test_validation_runner.py
```

- En hybride, le premier argument fixe le plafond à la place des 30 s par défaut. Le runner attend `SelfTest`, les détours exécutés et les assertions fonctionnelles d’`EngineTest`, ainsi que les marqueurs ajoutés avec `-Expect`. `-ObserveSeconds` prolonge l'observation après les marqueurs dans la limite du plafond. `-Diagnostic -Expect '…'` exige l'événement indiqué et désactive les suites de démarrage, pour un diagnostic ciblé sur la référence.
- En natif, le premier argument fixe la durée demandée au viewer. Le runner exige une sortie propre et `EngineTest`. Ajouter les marqueurs du scénario avec `-Expect`. `-Capture` écrit le BMP dans le même dossier que le journal et vérifie le marqueur de sauvegarde. Pour une fonctionnalité opt-in, définir le flag et vérifier un marqueur propre à la fonctionnalité.
- Les runners affichent le chemin du journal complet sous `out/test-runs/`, les marqueurs et le contexte de l'échec. Chaque run possède son propre journal. Les validations hybrides sont sérialisées par espace de travail, car elles réutilisent les données préparées, la configuration et les sauvegardes du lanceur.
- Un changement visuel se clôture avec le PNG inspecté, la provenance et l'index indiqués dans [AGENTS.md](../AGENTS.md). Pour une provenance avec `captures[].id/path/size/sha256`, vérifier l'ancre, le PNG embarqué et l'index via `python scratch/verify_visual_proof.py docs/preuves_avancement/AAAA-MM-JJ identifiant`. Utiliser un contrôle navigateur complet lorsque le gabarit change, ou si cette vérification ne suffit pas.

Pour un passage de relais, transmettre les chemins des preuves et les marqueurs obtenus. Refaire une exécution si le binaire, les entrées, les paramètres utiles ou le scénario ont changé, ou si le résultat disponible ne couvre pas l'hypothèse.
