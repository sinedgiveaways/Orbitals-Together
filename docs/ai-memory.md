# Orbitals Together — mémoire partagée

Lire ce fichier avec [AGENTS.md](../AGENTS.md). Pour une IA sans découverte automatique, ouvrir le dépôt
sur la branche voulue et lui donner cette consigne :

> Lis AGENTS.md et docs/ai-memory.md à la racine du dépôt. Vérifie la révision et les sources utiles.
> Résume en français ce qui est établi pour ma demande. Après vérification, consigne toute découverte durable.

## Reprendre un diagnostic

- **Crash ou blocage** — [roadmap](roadmap.md), sections 6.2 à 6.8, et [méthode de test](workflow.md).
  Comparer la signature, la phase du jeu, la version de l’exécutable et celle de la DLL. Pour un crash
  intermittent, indiquer le nombre d’échecs sur le nombre de lancements comparables.
- **Rendu et Vulkan** — [shaders](shaders.md) et [runtime](../runtime/README.md).
  Distinguer traduction, chargement des shaders et rendu final. Relever GPU, pilote, scène et réglages.
  Pour un écran noir, préciser si le son continue et si le menu était visible.
- **Jeu à distance** — [état de Steam Remote Play](steam-remote-play-status.md).
  Identifier le mode utilisé. Pour le partage navigateur, tester séparément la connexion, la vidéo,
  la réception des entrées tactiles ou manette et leur attribution au joueur sur l’hôte.
- **Build et régressions** — [développement](../DEVELOPMENT.md). Comparer le dernier succès et le premier
  échec avec le même scénario. Associer chaque résultat à un commit ou tag et à la plateforme testée.

## Repères historiques vérifiables

### 25 novembre 2026 — crashs aléatoires, correction documentée

La [roadmap](roadmap.md), §6.7, relie plusieurs crashs dont la lecture à `0x104` à un compteur GPU
non réinitialisé. Elle documente la correction du store perdu dans le traducteur. Les gardes seuls
ne démontrent pas la résolution. Si la signature revient, vérifier la révision et la provenance des
shaders utilisés avant d’attribuer le crash au TLS. Aucune validation nouvelle sur la branche courante.

### 10 décembre 2026 — ultrawide, issue #38

La [roadmap](roadmap.md), §6.9.1–2, écarte les onze premières candidates et décrit la famille de projection
ainsi que le patch proposé. Avant de reprendre cette recherche, vérifier le patch réellement appliqué
et comparer le cadrage de la même scène en 16:9 et au format cible.

## Transmettre une découverte

Garder ici un résumé court et un lien vers la preuve ou la documentation détaillée. Ajouter une entrée
par résultat utile. Si deux sessions divergent, conserver les versions et les conditions des deux tests.
Marquer une conclusion dépassée avec un renvoi vers la nouvelle. Ne jamais déposer de données du jeu,
captures, dumps, logs bruts, secrets, liens de session ou identifiants personnels.

### Modèle à copier

- Date, sujet, branche et commit testé, environnement pertinent.
- Statut parmi signalé, hypothèse, reproduit, corrigé à vérifier, vérifié ou écarté.
- Scénario, résultat attendu, observation et fréquence.
- Changement ou essai infructueux, commande ou test effectué, résultat et référence.
- Incertitude restante et prochain test qui permettrait de trancher.
