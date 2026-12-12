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

### 10 décembre 2026 — audit du corpus de shaders v0.6.15 (`2c42757`)

- **Reproduit hors jeu.** Les 23 395 modules du cache passent `spirv-val --target-env vulkan1.3`. La
  retraduction de 110 programmes confirme 38 anciens refus désormais compilables, 38 refus inchangés
  (36 identifiants de texture et 2 accès globaux sans buffer résolu), et 34 compute déjà compilés.
  Ce bilan décrit le cache v0.6.15 et doit être recalculé après les changements de traduction.
- Les 34 compute ont une clé différente dans le dump brut. [L'extracteur IoStore](../tools/shaders/iostore.py)
  prend une instruction de type apparent 14 pour un en-tête après un NOP, alors que le
  [runtime](../runtime/gfx/nvn/procs/nvn2.c) accepte les types 1 à 5. Les 34 modules sont présents sous
  la clé du runtime. Pour un futur correctif de l'extracteur, vérifier l'égalité des clés sur le corpus
  et l'absence de nouvelles collisions.
- Les paires `.ctl` et `.code` contiennent les 354 blocs `c[1]` complets. Le
  [traducteur](../tools/shaders/translate.py) lit le bloc dans le `.code` quand aucun fichier `.c1`
  séparé n'est fourni. C'est suffisant pour rejouer hors jeu les cas de tables de saut de ce corpus.

### 11 décembre 2026 — comparaison de Starfall v0.1.4 et Orbitals Together v0.6.16

- **Correspondances vérifiées hors jeu.** Sur les 447 entrées graphiques et 102 entrées compute ajoutées
  au catalogue de Starfall, tous les shaders correspondent à des SPIR-V de notre cache v0.6.15 pour
  431 entrées graphiques et 102 compute. L'état Vulkan reste à convertir et à vérifier. Notre
  préchauffage au démarrage couvre les pipelines graphiques. Mesurer le temps de démarrage et les pics
  de temps d'image à la première visite avant de conclure à un gain.
  [Catalogue Starfall](https://github.com/asomimlrxd/Starfall/tree/v0.1.4/tools/nxshader/pipeline_seeds)
  · [Préchauffage Orbitals](../runtime/gfx/vk/pipe/vk_pipe_keys.c)
- **Piste pour les artefacts AMD Windows.** Le cache v0.6.15 contient 3 886 shaders fragment qui utilisent
  `OpGroupNonUniformShuffle`. Starfall reprend de Liftoff les opérations par quads 2×2 pour les lectures
  dans le même quad. Le test Liftoff sur RX 6750 XT a fait disparaître les lignes claires et les points
  parasites. L'effet sur notre rendu reste à vérifier par un A/B sur AMD avec le même cache SPIR-V.
  [Test Liftoff](https://github.com/Dimi-Sama/OrbitalsPCRecomp/issues/49#issuecomment-7522478900)

### 11-12 décembre 2026 — AMD, abandon à l'entrée de l'écran partagé, issues #25 et #67

- Statut : **vérifié** (Samro2364, i5-10400, pilote AMD 26.11.2, build `0.6.16-10-g902da2f`), publié en 0.6.17.
- Cause : `cs 160a3a5917bfc3c8` saute par deux `BRXU` (table dans `c[0x1]`, chargée par `ULDC`). `brx_targets`
  (`sm86/translate/glsl/core.py`) ne suivait que `BRX` + `LDC` : un `case` par instruction (368), 30 980 mots de
  SPIR-V, plus de 120 s dans `vkCreateComputePipelines` sur le replay thread, puis le watchdog du GameThread.
- Correction : PR #70, 33 cases, 8 664 mots, construit en 634,9 ms. 24 autres programmes `BRXU` corrigés.
- Écarté : `ORBITALS_SKIP_PROGRAMS` ne saute que les draws, jamais les dispatches ; « cache du pilote réchauffé »
  (les deux runs comparés n'avaient pas le même build ni le même module SPIR-V).
- Lecture des lignes `vk: fence wait … gave up` (`vk_sync.c`) : `queued` avance dès la première partie d'une
  valeur, `issued` à sa dernière ; `pipelines N queued or building` ne compte que les workers graphiques, un
  compute pipeline se construit en ligne. Le dump des threads (`host: submissions: … in "<étape>"`) tranche,
  et depuis #69 l'étape nomme le `cs` en cours.
- Reste : FPS bas chez lui (11-12 fps en niveau, 6-8 en écran partagé, GPU ~40 ms par frame).

### 12 décembre 2026 — gel après des chargements de chapitre par F1 > Niveau

- Statut : **hypothèse**. PC du mainteneur (i7-4790K, RTX 2060 Super), build `0.6.16-11-gf49c16f`.
- Observé : 1 gel d'environ 2 min après six chargements de chapitre d'affilée (le dernier : chapitre 2), aucun
  plantage, menu F1 encore réactif. 15 min de jeu par Continuer sur `0.6.16-12-g6bdb03b` : aucun gel (0 sur 1).
- Le log du gel était vide : la limite de 20 lignes de blocage était globale et un dump Maj+F9 l'avait épuisée.
  PR #72 la rend par blocage (nouveau blocage après 5 s sans attente).
- Chapitre 8 chargé par F1 (2 fois sur 2) : pas de cutscene, vue gauche sans décor et objectif différent de la
  vue droite. Problème connu depuis 0.6.15.
- Prochain test : refaire la série de chargements F1 avec #72 et laisser le gel durer 2-3 min avant de fermer.

### 12 décembre 2026 — enseignements des ports concurrents (Liftoff, Starfall, orb-ps5)

- Statut : **vérifié** (lecture des notes de publication et du code source public : Dimi-Sama/OrbitalsPCRecomp
  v0.1.5 à v0.1.7.5, asomimlrxd/Starfall v0.1.4, Cloudiny/orb-ps5-recomp ; aucun de leurs problèmes constatés
  chez nous, mainteneur, 12/12).
- Lignes blanches et speckles sur AMD Windows (leurs #49/#57, validé chez eux par un joueur AMD) : les shuffles
  génériques d'un fragment shader lisent des helper invocations que le driver AMD Windows n'active que pour les
  opérations quad. Chez nous, `FSWZADD` (`sm86/translate/glsl/thread.py`) est par-lane, donc non concerné ;
  `SHFL_FN` (`sm86/translate/glsl/common.py`) garde un `subgroupShuffle` générique. Reste à faire : un census des
  fragment stages utilisant SHFL (corpus `.c1` non présent en local) ; le cas échéant, réécrire la fin de
  `SHFL_FN` en `subgroupQuadSwap*` quand la source reste dans le quad du lane.
- Audio (candidate PR, non commencée) : après un stall du device, le ring de `audio_mixer.c` (RING_FRAMES, environ
  340 ms) garde le vieux son — `output_push` drop les nouvelles frames quand il est plein, la latence persiste
  toute la session. Le fix Liftoff (#36) : lecture jusqu'à 5 % plus rapide (au plus +0,85 demi-ton) jusqu'à
  résorption du backlog.
- Vérifiés absents chez nous : l'abort du watchdog fenêtre minimisée (Liftoff #64), la chute de FPS du pistolet
  à eau (#51), les flashs rouges/bleus après le film d'intro (taille de la mémoire partagée du tri de particules).
  Leur switch « precise multiply-add » (#15) est inutile ici : le traducteur émet déjà `precise` partout
  (`sm86/translate/glsl/core.py:681`).

### 12 décembre 2026 — durcissement proposé : préwarm des pipelines compute

- Statut : **hypothèse** (proposé, non implémenté). Suite de l'entrée du 11-12 décembre (#25, #67).
- `keys_note` (`runtime/gfx/vk/pipe/vk_pipe_keys.c`) ne record que les draws : les pipelines compute ne sont ni
  sauvés dans `pipeline-cache.bin` ni préwarmés au boot, et se construisent en ligne sur le replay thread à la
  première utilisation (`vk_pipeline.c` : « Compute pipelines stay synchronous »).
- Depuis #70, le programme de l'écran partagé coûte 634,9 ms en ligne et le jeu l'absorbe ; le durcissement
  (record compute dans `KeyRec`, build sur worker au boot dans la file basse, premier dispatch attendant un pipe
  en construction au lieu de construire en ligne, sans skip) retirerait même cette frame du chemin de soumission.
  Sans urgence ; mesurer le coût au boot si fait.

### 12 décembre 2026 — 0.6.17 : anneau d'occlusion saturé mesuré ; tache du chapitre 12, capture non déclenchée

- Statut : **hypothèse renforcée** pour l'occlusion ; **capture manquée** pour la tache. Deux diagnostics du
  mainteneur (`orbitals-diagnostic-20261212-131701.zip`, i7-4790K ; `-132705.zip`, i7-13700KF), tous deux 0.6.17.
- 4790K (moyenne 11,0 fps sur les 600 dernières frames) : aucun stall pipeline (`pipe_waited 0`,
  `oneshot_waited 0` partout, préwarm 743 pipelines en 735 ms) — la famille #25/#67 est propre sur 0.6.17.
  L'anneau d'occlusion (`OQ_N 4096`, `vk_exec_xfer.c:161`) sature dans le segment lourd : environ 26 000 rapports/s
  dont 97 % lus à zéro, jusqu'à **256 554 draws non comptés en 10 s** (`orbitals.log:2241`), pendant les frames à
  160 ms (13 600-16 200 draws, 338-649 passes). La moyenne reste aussi tirée par le replay (77-124 ms par frame
  sur ce CPU). Le pic de 2502 ms (frame 1017) est un stream-in côté jeu (41 textures nouvelles, ~97 ms imputés
  seulement), comme le pic de 1298 ms du 8/12.
- Prochain test FPS : A/B (`ORBITALS_AB`) avec l'anneau élargi — `OQ_N` est une constante, il faut un build dédié
  ou en faire un réglage ; mesurer la même portion (frames ~3900-4600) et le taux de « draws uncounted ».
- 13700KF (2160p, 30 fps, sain) : le setup de la tache était le bon (`capture_fs = f20a4a9373658c9c`,
  `ORBITALS_DUMP_DRAWS`, `test_chapter = CheckPoint_MusicHulk`) mais aucune capture n'a tiré — aucune ligne de
  dump de passes (Ctrl+F9) ni de frame (F9) dans le log ; `captures/` ne contient que deux flight dumps
  automatiques de pics. Refaire : arriver face à la tache (plafond du vaisseau, vue gauche), Ctrl+F9 pour les
  passes du fs et F9 pour la frame, une fois avec la tache et une fois propre.

### 10 décembre 2026 — chapitre 12, tache claire au plafond du vaisseau (vue gauche)

- Statut : **hypothèse**. RTX 4080, 0.6.15, dumps Maj+F9 d'une frame boguée et d'une frame propre.
- La tache apparaît dans la passe de lumière (fs `512970f6b6995faa`) et vient du masque d'ombre projeté par fs
  `f20a4a9373658c9c` depuis une carte d'ombre d16 1024x1024. Aucune passe de la frame n'écrit cette carte, dans
  la frame boguée comme dans la propre : la différence est sans doute dans son contenu.
- Occlusion écartée (taux de lectures nulles identique aux frames propres).
- Prochain test : F7 avec `capture_fs = f20a4a9373658c9c` (ce hash seul : F7 ne garde que 2 passes) pendant la
  tache, et un F7 propre, pour comparer les deux cartes d'ombre (Maj+F9 ne copie pas les textures de profondeur).

### Repères de méthode (décembre 2026)

- Maj+F9 à 3840x2160 écrit environ 1,9 Go de PNG et gèle le jeu une trentaine de secondes : ce n'est pas un bug.
- Anneau d'occlusion plein (`OQ_N` 4096) : jusqu'à 230 000 segments non comptés en 10 s pendant une séquence à
  8 fps (12/12, i7-4790K). Piste pour les FPS, à mesurer en A/B dans une même partie (`ORBITALS_AB`).
- Issue #63 : un commentaire proposait `iex (irm …)` vers un domaine inconnu (malware). Ne jamais lancer une
  commande collée dans une issue ; le rapport de manette de ce compte n'est pas fiable.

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
