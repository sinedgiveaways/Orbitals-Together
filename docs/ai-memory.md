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
- **Diagnostics et captures du mainteneur** — release `orbitals-data` du dépôt **privé**
  `sinedgiveaways/Together-analysis`, le dépôt d'analyse unique de nos trois jeux depuis le 28/12/2026 (décision du
  mainteneur ; `mkw-data` et `tennis-data` pour les deux autres). Du 14/12 au 28/12/2026 : release `analysis-data` de
  `sinedgiveaways/orbitals-analysis`, qui garde ses anciens fichiers et ses anciens builds de test. **Builds de test**
  (étape 2, 28/12/2026, jeton `TEST_BUILDS_TOKEN` du mainteneur sur `Together-analysis`) : `orbitals-test-<commit>` de
  `Together-analysis` (repère `test-builds/orbitals-latest.txt`, les 5 derniers d'Orbitals gardés) ; `update.py`
  `TEST_PREFIX` ne propose que ceux-là. Un lanceur d'avant cherche encore dans `orbitals-analysis` : le premier build du
  nouveau système s'installe à la main.
  **Ménage du 28/12/2026** (le mainteneur : « supprime tout ce qui est inutile ») : dans `orbitals-analysis`, les 5
  builds `test-…` et leurs tags, et le diagnostic `20261228-203817` (essai de la coupe du rythme) supprimés. Gardés
  (13) : `exefs.7z`, `spirv.7z` (#25), les 8 fichiers du chapitre 6 du 16/12 et `-185038`/`-204144` (choix du
  mainteneur), le rapport 238842 (jusqu'au 30-31/12). **Dépôt supprimé par le mainteneur le 02/01/2027** (« rien
  d'important dedans ») avec tout ce qu'il gardait ; 238842 abandonné (pas de réponse du joueur) ; `exefs.7z`, le
  mainteneur le redépose dans `orbitals-data` au besoin. Avant : `sinedgiveaways/tool`, fork public de Lichii,
  supprimé le 14/12 : le port l'a dépassé, Lichii n'est plus une référence. Commandes dans
  [workflow](workflow.md#exchanging-data). L'IA doit avoir ce dépôt dans les dépôts autorisés de sa connexion GitHub.
  **Règle changée le 22/12/2026 (mainteneur)** : le dépôt étant privé, la release peut recevoir les fichiers du jeu
  utiles à l'analyse (`exefs/`, dumps complets avec leurs `.png`, shaders, `bindb.sqlite`), supprimés quand plus
  aucune enquête ne s'en sert. Toujours interdits : la RomFS, les clés, les sauvegardes, git et tout dépôt public.
  Une IA qui télécharge un de ces fichiers le garde hors de l'arbre du dépôt et l'efface ensuite.

## Où on en est (16/12/2026, `main` après la 0.6.20)

À relire en premier par l'IA qui prend le relais ; mettre à jour quand un point change.

- **22/12/2026 — résolution interne Unreal : prototype d'overlay testé hors jeu (ChatGPT).**
  Le FSR existant redimensionne l'image finale ; ne pas confondre avec la résolution 3D interne. L'ancienne
  méthode MKW a été retirée (voir [audit RomFS](romfs-res-audit.md)). Hypothèse : utiliser
  `r.ScreenPercentage=N` (50, 67, 75, 100) et `r.DynamicRes.OperationMode=0` dans `[SystemSettings]`
  d'Engine.ini pour un premier essai fixe. Stock = aucun overlay graphique, et non 100 % forcé.
  Prototype C local de fusion INI : 29 assertions réussies (GCC, ASan/UBSan, fuite non vérifiée), préservation
  stock octet pour octet, profils fixes, INI absent, BOM/CRLF, sections/valeurs concurrentes, idempotence,
  paramètres invalides et composition avec la fonction exacte `ov_lansession_file` (blob
  `911b9ec451ebe6c2db5a1b20035b82bfc365bfdd`) : hôte/client, service d'origine, pilote et URLs LAN intacts.
  Pas de test Unreal, de build Windows ou de mesure de FPS, ni modification du dépôt source.
  Intégration proposée : lire `romfs_read_top` (gère les overlays mémoire) sur
  `Orbitals/Saved/Config/Switch2/Engine.ini` après les overlays LAN, mods et langue ; poser l'overlay graphique
  en dernier uniquement si option non stock. Ne pas modifier le dump, UECommandLine ou les sauvegardes.
  Premier test en jeu plus tard : vérifier rectangles/tailles des cibles 3D et temps GPU stock vs 50 % sur
  même scène, deux vues et HUD corrects. Si le jeu ignore/réécrit les CVars, aucun gain établi.
  Si confirmé, envisager mode dynamique à 33,3 ms. Le mainteneur demande de ne rien tester de son côté
  pour l'instant. Ne pas reprendre les mesures du 4790K.
  **Intégré (22/12, Kiro, branche `feat/render-scale`, demandé par le mainteneur)** : Graphisme > **Résolution 3D**
  (`ORBITALS_RENDER_SCALE`, `stock` par défaut = rien ajouté, 100/75/67/50, au démarrage). `romfs.c render_scale_init`
  ajoute `[SystemSettings] r.ScreenPercentage=N, r.DynamicRes.OperationMode=0` à `Saved/Config/Switch2/Engine.ini`
  (couche de config du joueur, le fichier ajouté que le LAN utilise déjà et que le jeu lit), par-dessus l'overlay LAN
  (`romfs_read_top`). Risque connu : les CVars d'un device profile priment sur l'INI ; d'où un second chemin dans le
  même build, `ORBITALS_RENDER_SCALE_VIA=cmdline` : `-DPCVars=` ajouté à `UECommandLine.txt`. Ligne
  `render scale: N% ...` dans le log. Test : même scène à `stock` puis 50 %, comparer image (plus floue) et fps ;
  si rien ne change, refaire avec `VIA=cmdline` ; preuve finale par un dump Shift+F9 (taille des cibles 3D). Build de
  test `test-e165137`.
  **Résultat (22/12, mainteneur, diagnostic `20261222-144421` + `captures.7z`, deux dumps Shift+F9 à 50 %)** :
  **aucun effet, par les deux chemins.** Le jeu lit bien l'`Engine.ini` ajouté (`fs entry ... -> 0`, puis ouvert) et
  la ligne de commande, mais les passes 3D avec test de profondeur gardent des viewports pleine taille :
  `vp 0,0 960x1080` et `vp 960,0 960x1080` (deux vues de l'écran partagé) dans le dump `ini` (143948) comme dans le
  dump `cmdline` (144218), cibles 1920x1080. À 50 % on attendrait 480x540 par vue. Hypothèses : le jeu ou le
  device profile Switch 2 imposent le pourcentage par code ou à plus haute priorité, ou un build Shipping ignore
  `-DPCVars`. PR #172 laissée ouverte, à ne pas fusionner (un réglage sans effet). Pistes : trouver dans `main` qui
  écrit `r.ScreenPercentage` / `r.DynamicRes.*` (`tools/analisis/q.py` sur la chaîne, sur une machine avec le jeu) ;
  sinon une mise à l'échelle côté runtime des passes 3D, bien plus lourde. Le log appelait l'ouverture de ce
  fichier « lan: game opened » même hors LAN : étiquette à corriger. [Documentation Epic sur la résolution dynamique](https://dev.epicgames.com/documentation/en-us/unreal-engine/dynamic-resolution-in-unreal-engine).
  **Cause trouvée dans `main` (22/12, Kiro, `exefs` de la release privée, build `d6efcc0a51c1c792`)** : les noms de
  CVars sont en UTF-16, absents de la table `str` de `bindb` ; on les retrouve par la table `ref` (cible
  `ADRP+ADD` = adresse de la chaîne). `r.ScreenPercentage` (`main+0x73a97c4`) est référencé par trois fonctions :
  `main+0x2f389a0` (enregistrement des CVars du `LegacyScreenPercentageDriver`), `main+0x32c9b40` (scalabilité,
  `sg.ResolutionQuality` -> `r.ScreenPercentage`) et **`main+0x410e5a0`**, réglage du jeu « Upscaler »
  (`UKeplerGameSetting_Upscaler`, entrée `FTSRUpscaler` « TSR » à quatre niveaux `TSR_Low/Medium/High/Epic`,
  vtable `main+0x8749d70` emplacement 6, appel indirect). Cette fonction `(this, idx)` fait
  `sg.AntiAliasingQuality->Set("%d" idx)` puis, si `idx < [this+0x10]`,
  `r.ScreenPercentage->Set(Printf("%g", float [this+8][idx]), GetFlags() & 0xff000000)` : elle réécrit la valeur
  **avec la priorité que la CVar a déjà**, donc elle passe par-dessus l'INI comme par-dessus `-DPCVars`. C'est
  l'explication la plus directe de « aucun effet ». Le tableau de pourcentages (TArray de float à `this+8`) n'est pas
  écrit en dur dans le constructeur `main+0x410e0b0` ; valeur réelle à lire en jeu. Correctif proposé (pas encore
  fait) : un site de patch (`recomp/patches-v1.txt`, comme `ultrawide`) sur le `bl main+0x66280` de
  `main+0x410e6c8` (le `Printf("%g")`, `d0` = pourcentage) vers une fonction hôte qui journalise `idx` et la valeur
  du jeu puis remplace `d0` par `ORBITALS_RENDER_SCALE` quand il n'est pas `stock`. Autres CVars repérées :
  `r.DynamicRes.OperationMode` lu seulement par `main+0x35cfe00`, `r.DynamicRes.Min/MaxScreenPercentage` par
  `main+0x2d3a710`, `+0x45eaaa0`, `+0x45eb990`.
  **Correctif fait (22/12, Kiro, branche `feat/render-scale`, PR #172)** : l'overlay INI/`-DPCVars` est retiré de
  `romfs.c` (prouvé sans effet). Patch set `render-scale` (`ORBITALS_PATCH_RENDER_SCALE`, actif par défaut), site
  `main+0x410e6c8` `96fd5eee` -> `adrp x16, page ; ldr x16, [x16, #0x128] ; blr x16`, fonction hôte
  `runtime/core/boot/render_scale.c` : journalise `render scale: the game's upscaler setting writes
  r.ScreenPercentage=…  (level N of [table])`, remplace `d0` si l'option n'est pas `stock`, puis appelle le `Printf` du
  jeu (x8 et les autres registres intacts). Le niveau n'est plus dans un registre au site : retrouvé en cherchant la
  valeur dans le tableau (`x20` = le réglage). Le site change le code généré : le setup régénère `orbitalgame.dll`
  après la mise à jour (`patches-*.txt` est dans la clé de l'étape). Mot d'origine vérifié par `recomp/patches.py`
  sur l'exefs. À vérifier en jeu : la ligne du log apparaît-elle (sinon le jeu n'appelle pas ce réglage et la valeur
  vient d'ailleurs), puis dump Shift+F9 à 50 % (480x540 par vue attendu).
  **Résultat (22/12, mainteneur, diagnostic `20261222-155312` + `20261222-154700.7z`, build `0.7.0-48-g2f995e1`,
  RTX 4080, `render_scale = 50`)** : le setup a régénéré le code, le log dit `render-scale on`, mais **aucune ligne
  `render scale:`** : le réglage Upscaler du jeu (`main+0x410e5a0`) n'est jamais appelé dans cette partie. Dump :
  toujours `vp 0,0 960x1080` / `vp 960,0 960x1080`. Donc personne n'écrit `r.ScreenPercentage` par ce chemin, et
  l'INI/`-DPCVars` n'avaient pas d'effet non plus : soit la valeur n'arrive pas (couche INI non lue, `-DPCVars`
  ignoré en Shipping), soit le rendu ne lit pas `r.ScreenPercentage`. L'objet CVar est en `main+0x9ca2358`
  (enregistré par `main+0x2f389a0`, défaut 0) ; `bindb` ne montre pas de lecteur hors init/destruction
  (`main+0x2f37d80`). Prochaine étape proposée : une sonde qui lit la valeur et la priorité (`GetFlags`) de
  `r.ScreenPercentage` en jeu, puis la force avec une priorité haute, pour savoir si la CVar agit.
  **Même test : partage navigateur sans client.** `stream: server on`, puis `link ready`, mais jamais `a browser
  joined` (4 tentatives). Les builds `e165137` du même PC le même jour se connectaient (1080p, 30 fps).
  `runtime/stream` est identique entre les deux builds. Le serveur ne journalise ni la page servie ni un refus
  `503 Busy` : impossible de savoir si le navigateur a atteint l'hôte. Piste Cloudflare (adresse quick tunnel non
  résolue) ou côté client, à confirmer par ce que le client voyait.

  **Revue indépendante du hook TSR (22/12, ChatGPT)** : `feat/render-scale` contient maintenant
  `runtime/core/boot/render_scale.c` (blob `31bb541b24c73b4b0f201462f474e2d36ec90b66`) et le site de patch.
  Vérifié hors jeu : parseur de patches réel, arithmétique du BL consigné vers `main+0x66280`, slot +0x128,
  BLR x16 (layout synthétique, pas de relecture indépendante de l'ExeFS) ; 36 cas du wrapper exact avec
  `Cpu` et le corps réel de `rt_call`, dispatch/mémoire simulés (ASan/UBSan) : stock conserve v0 bit
  pour bit, profils remplacent d0, x8 et autres arguments conservés, LR/PC restaurés, un seul appel original.
  Deux durcissements recommandés avant publication : les accès diagnostic LD64/LD32 à x20/table sont
  inutiles à l'écriture du pourcentage et peuvent faire tomber le jeu s'ils sont invalides (SEGV reproduit
  uniquement avec un mauvais x20 synthétique, pas un crash réel de la branche) ; les remplacer par
  `plat_mem_read` et garde d'overflow. Utiliser `strtol` avec vérification de fin de chaîne au lieu d'`atoi`,
  qui accepte `75oops`, en gardant la plage manuelle 25..100. Variante testée : 38 cas + 2 processus avec
  objet/table non lisibles, tous réussis. Diff ci-dessous, pas appliqué au dépôt. Le changement de table
  de Kiro nécessite une régénération du code du jeu ; le durcissement du wrapper seul n'ajoute pas de
  changement au générateur. Aucune preuve de réduction des viewports Unreal ni de gain FPS pour l'instant.

  **Suite (22/12, ChatGPT)** : l'émetteur réel `gen.py` / lifter / regs / flags sur un appel entouré
  d'instructions synthétiques produit les deux chemins corrects ; 52 cas exécutés pour le code d'origine
  et 52 pour la variante durcie (ASan/UBSan, Printf simulé). Mais le retour Kiro sur la branche `feat/render-scale`
  (commit `b956a9a`, diagnostic `20261222-155312`, build `2f995e1`) écarte ce site en jeu : patch actif,
  aucun appel journalisé, deux viewports toujours 960x1080. **Ne pas répéter le test du hook TSR.**
  **Piste secondaire vérifiée dans Liftoff (22/12, ChatGPT).** [Liftoff, GRAPHICS_SETTINGS.md, aeb9c5e](https://github.com/Dimi-Sama/OrbitalsPCRecomp/blob/aeb9c5effc59b723652764232f64016320d43fc0/GRAPHICS_SETTINGS.md)
  documente les mêmes échecs du primaire, de sg.ResolutionQuality et de -DPCVars, puis valide
  `r.SecondaryScreenPercentage.GameViewport` dans le même Engine.ini Switch2. En 720p ils observent
  les deux vues ~640x720 et le HUD en 1920x1080. [Génération INI](https://github.com/Dimi-Sama/OrbitalsPCRecomp/blob/aeb9c5effc59b723652764232f64016320d43fc0/launcher/graphics.py#L117-L129).
  Tester cette CVar seule, sans modifier `r.ScreenPercentage` ni `r.DynamicRes.OperationMode` ; pas de
  code copié du port tiers. Réglage `ORBITALS_RENDER_SCALE`: stock/absence = aucun overlay, 50, 67 (66.6667), 75, 100.
  Prototype sur `main` (blob romfs.c `c12264512280f53bfe1c46fcfcdcf4e5b7ccde93`) : 42 combinaisons,
  211 assertions réussies (ASan/UBSan, IO simulée, fonctions exactes overlay_init/romfs_read_top/added_init
  et générateur LAN). Stock, hôte/client, settings originaux conservés, fichiers absents/présents, INI concurrent.
  **Défaut indépendant trouvé** : dans `added_init` actuel, deux overlays ajoutant le même chemin
  libèrent le nom, le chemin et le texte du perdant, mais conservent son entrée. Lecture ultérieure de
  `romfs_read_top` : heap-use-after-free reproduit sous ASan sur la fixture exacte. Le patch compacte
  les perdants après la numérotation ; cette régression passe. Aucun crash en jeu attribué à ce défaut.
  Patch exact ci-dessous, non intégré. Utiliser le réglage de la PR #172 avec l'overlay secondaire et
  retirer le hook primaire inactif. Le test minimal sur main lit l'env directement, pas de nouveau
  changement au générateur/ABI. Attention à la DLL déjà régénérée pour le précédent build expérimental.
  **Candidat le plus solide**, mais pas de build Windows/essai Unreal dans notre environnement ;
  pas de test demandé à Sined. Validation future : mêmes passes 3D, deux vues et HUD, stock vs 50 % ;
  les allocations peuvent être alignées, vérifier aussi les rectangles actifs, temps GPU hors capture.
  **Intégré (22/12, Kiro, `feat/render-scale`, demandé par le mainteneur)** : hook TSR retiré (`render_scale.c`,
  slot +0x128, site de `patches-v1.txt` : `recomp/` et `runtime/core/boot` identiques à `main`, le setup régénère
  encore une fois la DLL). `romfs.c render_scale_init` écrit seulement
  `[SystemSettings] r.SecondaryScreenPercentage.GameViewport=50|66.6667|75|100` à la fin d'un overlay de
  `Saved/Config/Switch2/Engine.ini`, par-dessus celui du LAN ; stock = rien. Correctif `added_init` de ChatGPT repris
  (entrées perdantes retirées de `overlays[]`), nécessaire ici : LAN et résolution ajoutent tous deux ce fichier.
  Écrit dans le style du dépôt plutôt que le diff dense ci-dessous (pas de remplacement d'une clé déjà présente : la
  dernière section l'emporte). Vérifié : `clang -fsyntax-only` sans avertissement dans `romfs.c`. À tester : log
  `render scale: r.SecondaryScreenPercentage.GameViewport=50 in …`, puis dump Shift+F9 à 50 % (≈480x540 par vue
  attendu) et HUD net.
  **Résultat (22/12, mainteneur, diagnostic `20261222-165614` + `20261222-165432.7z`, build `0.7.0-53-gea08336`,
  RTX 4080, `render_scale = 50`) : ça marche.** Log `render scale: r.SecondaryScreenPercentage.GameViewport=50 in
  Orbitals/Saved/Config/Switch2/Engine.ini`, `RomFS overlay: 1 files added`. Dump Shift+F9 : passes 3D
  `vp 0,0 480x540` (2704) et `vp 480,0 480x540` (720) au lieu de 960x1080 ; passes 1920x1080 (13) gardées pour
  l'image finale. Capture : deux vues rendues, 3D plus douce, HUD net. Gain GPU pas mesuré (le log mélange menus
  et jeu : médiane `gpu avg` 6,1 ms avant, 6,4 ms ici, scènes différentes) : à mesurer avec `ORBITALS_AB` si utile.
  À regarder : bande sombre en bas de la vue droite sur la capture (décor ou bord de l'upscale, non tranché).
  **Comparaison stock (22/12, diagnostic `20261222-170254` + `20261222-170118.7z`, même endroit)** : `vp 960x1080`
  par vue en stock ; la bande sombre en bas des vues est aussi là : **décor du jeu**, pas l'option. Temps GPU en
  écran partagé, mode diagnostic actif, derniers relevés : ~14,8 ms à 50 % contre ~15,9 ms en stock, écart dans le
  bruit de deux parties. Sur RTX 4080 le jeu reste à 30 fps de toute façon : l'option sert aux cartes plus faibles.
  Garde de lecture de ChatGPT (c889932) appliquée : si `Engine.ini` existe (RomFS ou overlay LAN) mais ne se lit
  pas, rien n'est posé, pour ne pas masquer ses réglages.
  **Fusionné (22/12, PR #172, demandé par le mainteneur).** `exefs.7z` (asset 921912870 de `analysis-data`) est
  **gardé** sur la release privée pour les prochaines analyses (décision du mainteneur) ; supprimé avec `orbitals-analysis` le
  02/01/2027, le mainteneur le redépose dans `orbitals-data` au besoin.
  **Vieux PC à la demande du mainteneur (22/12, i7-4790K + RTX 2060 SUPER, `test-2be0ba0`, diagnostic
  `20261222-173010` + `capturesvieux.7z`)** : à 50 % le dump donne bien `vp 480x540` par vue. Jeu normal, déjà à
  30 fps (pacing ~75 %) : GPU 7,6–8,4 ms en stock, 6,0–6,7 ms à 50 % (~20 % de moins). Passage lourd dans les deux
  parties (7–8 fps, intervalles ~130 ms, attentes de fence 13–27 %) : GPU ~34–36 ms en stock comme à 50 % (25–34 ms) ;
  la résolution ne l'allège pas, le coût de ce passage ne dépend pas des pixels. Pas de travail de perf lancé sur ce
  PC (règle no-4790k-tests).
  **0.7.1 préparée (22/12, Kiro, branche `release/0.7.1`)** : CHANGELOG (résolution 3D, recherche LAN, qualité et
  débit du stream, cadence, compteurs, correctif `added_init`; problème connu Cloudflare), README/README.fr (version,
  zip, notes), phrase « En test : peut n'avoir aucun effet » retirée de la description de l'option (pot + fr ; les
  autres langues montrent l'anglais). Code du jeu et shaders identiques à v0.7.0 : pas de nouveau setup. PR #176
  (lien navigateur) hors de la version. Tag `v0.7.1` à poser après accord du mainteneur.
  **Publiée (22/12, demandé par le mainteneur)** : PR #179 fusionnée, tag `v0.7.1` sur `d958ea9`, run publish
  51113970826 réussi, `orbitals-together-0.7.1-windows-x64.zip` (177,6 Mo), notes posées avec `tools/build/notes.py`,
  release « latest ».
  **README : section 7 « Réglages graphiques » / « Graphics settings » (22/12, Kiro, branche `docs/readme-graphics`,
  demandé par le mainteneur)** : onglets Écran et Graphismes de F1, choix, défaut et moment d'application tirés de
  `settings_tabs.cpp`, `cfg.c` et `fr.po` ; sections suivantes renumérotées (8 à 10). Montré au mainteneur avant fusion.
  Exemple Steam Deck retiré (pas de version Steam Deck). Vérifiées par le mainteneur (22/12) : génération d'images,
  présentation VSync et Immédiate, carte graphique, indicateur de performances, forme de l'image, HDR automatique ;
  déjà vues : résolution 3D, Ultrawide FOV, plein écran, taille de fenêtre, Mailbox, FSR 80, textures Complète,
  mode TV. Restent à vérifier : Bilinéaire, filtrage des textures 2x-16x, qualité des textures Moitié/Quart, mode
  portable.
  **Mode portable ne marche pas (22/12, mainteneur, diagnostic `20261222-180905`, 0.7.1, RTX 4080)** : deux parties en
  `handheld` (`orbitals.1.log`, `orbitals.2.log`). La 1re : `vk: device fault: write invalid at 0` à l'image 24 (logos),
  puis `FATAL: vk: upload submit failed (-4)` (appareil perdu). La 2e : le jeu reçoit bien `handheld (performance
  normal)` et `player 1 handheld`, mais l'applet manettes revient en boucle (`asks for 1-2 players, 1 with a
  controller: 1 players`, ~40 fois) : le jeu ne prend pas le joueur unique sur la manette portable (id 0x20) et ne
  quitte pas cet écran. En `docked` les mêmes étapes passent. Piste : `ov_input.c` répond `selected = 0x20`; vérifier le
  `SetSupportedNpadStyleSet`/`SetSupportedNpadIdType` du jeu (non journalisés) : s'il exclut le style portable, la
  réponse est refusée. Ligne « Mode de la console » retirée du README en attendant.
  **Test des options (22/12, mainteneur, diagnostic `20261222-181555`, 0.7.1, RTX 4080, 3440x1440 plein écran)** :
  `gpu_index = 0` (la 4080), `framegen = 2`, `aniso = 16` (Qualité Très haute), textures Complète. La génération
  marche : `1789 frames made over 1800 game frames` (images 1920x1080, vecteurs 120x68). Mais en jeu le jeu tombe de
  30 à ~20 fps (`game frame every 47.6 ms`, intervalles 45–51 ms, attentes de fence 20–36 %) et le temps GPU du jeu
  passe de ~6 ms à 18–19 ms ; les parties précédentes du même diagnostic, sans ces options, restaient à 30 fps et
  5–7 ms. Coupable non isolé (génération d'images ou filtrage 16x, ou scène plus lourde) : à départager par un A/B
  dans une partie (la génération d'images s'applique tout de suite), puis filtrage Jeu contre 16x.
  **A/B (22/12, diagnostic `20261222-183116`)** : partie 1 `aniso = game`, génération auto puis 3x puis 2x puis coupée ;
  partie 2 `framegen = off`, `aniso = 16`. **Ni l'une ni l'autre n'explique la chute** : génération coupée et filtrage
  16x, le jeu tombe quand même à 16–18 fps (GPU 15–17 ms, fence 27–38 %, pacing 0) dès que la partie commence ; filtrage
  Jeu, 14–16 fps. La génération coûte du GPU (~21 ms en 2x, ~25 ms en 3x, ~17 ms coupée) sans changer les fps du jeu.
  La lenteur vient de la scène : 30 fps dans les menus, ~15–18 fps en jeu sur RTX 4080 / 13700KF, la carte graphique
  occupée la moitié de l'image et le reste en attente de fence. Scène à identifier avec le mainteneur.
  Scène : **début du chapitre 6** (mainteneur). Le 12/12 (0.6.17-24) le 4080 tenait 30 fps aux chapitres 4, 8 et 12,
  pas mesuré au chapitre 6 ; depuis, 0.6.20 a mis `WB_MIRROR=wait` et `WB_UNSIZED=merge` par défaut (+13,6 ms par
  trame mesurés sur le 4790K, « rien de visible sur 4080 » sans scène nommée). Piste : A/B `wb_mirror = ab` avec
  `ab = 30` au chapitre 6, immobile après le chargement (pas pendant), proposé au mainteneur.
  **Résultat (22/12, diagnostic `20261222-185038`, 0.7.1, RTX 4080 / 13700KF, `wb_mirror = ab`, `ab = 30`, chapitre 6)** :
  `tools/run/ab.py` : A (`after`) 43 fenêtres, 43,48 ms par image (médiane 48,20), replay 18,33 ms, GPU 11,11 ms ;
  B (`wait`, le défaut) 50 fenêtres, 55,75 ms (58,69), replay 30,26 ms, GPU 15,44 ms. **`wait` coûte +12,3 ms par
  image (+28 %)** au chapitre 6 sur le 4080 : ~18 fps au lieu de ~23. Même sans lui, pas de 30 fps : il reste ~10 ms
  au-dessus du budget (replay et autres attentes). `WB_GPU` (passe compute, branche `test/ch6-occlusion-capacity`)
  avait été écarté sur le 4790K (plus lent, une perte Vulkan) : ne pas le reprendre tel quel.
  **Arrêté pour l'instant (22/12, mainteneur)** : chapitre 6 à ~18 fps sur RTX 4080 noté comme problème connu ; ni
  réduction du coût de `wait` ni profil du reste sans nouvelle demande. Pistes gardées : n'attendre que pour les pages
  qui posent problème (~12 ms possibles), profil du chapitre 6 pour les ~10 ms restantes. Traînées non vérifiables
  pendant le test (personnage immobile) ; elles venaient des chapitres 2 et 8.
  **README publié sans les options non vérifiées (22/12, mainteneur)** : pas de Bilinéaire, pas de ligne Qualité des
  textures, Qualité limitée à Console / Haute / Très haute (Basse et Moyenne changent la qualité des textures). À
  rajouter une fois testées.
  **Mode portable retiré (22/12, décision du mainteneur : « aucune utilité à travailler dessus »)**, branche
  `feat/remove-handheld` : plus de ligne « Mode de la console » dans F1 > Graphismes, textes retirés des catalogues,
  `ov_handheld()` renvoie toujours 0 (mode TV), un `operation_mode = handheld` resté dans l'ini est ignoré avec une ligne
  de log. Raison : en portable le jeu redemandait ses manettes en boucle (diagnostic `20261222-180905`). Ne pas rouvrir
  ce chantier sans demande du mainteneur.
  Confirmé par le mainteneur sur `test-ad336e2` : l'option n'apparaît plus ; PR #181 fusionnée.
- **22/12/2026 — plantage GPU intermittent au démarrage (NVIDIA RTX 4080, 13700KF).** Diagnostic
  `20261222-190306` (`0.7.1-3-gad336e2`, mode TV) : `vk: device fault: write invalid at 0 (precision 0x1000)` puis
  `FATAL: vk: upload submit failed (-4)` (appareil perdu). **Même signature** que la 1re partie en mode portable du
  diagnostic `20261222-180905` (0.7.1) : image 23, après le lot d'envoi 91 (fini), dans une passe de rendu
  (`colour formats 97, depth format 130`, 1920x1080 en mode TV, 1600x900 en portable), la barrière d'avant finie.
  Donc pas lié au mode portable. Une écriture du GPU à l'adresse 0 (page nulle) juste après les logos
  (`skip_logos = 1`). Fréquence : 2 sur une dizaine de parties distinctes du 22/12 ; aucune dans les builds
  `e165137`, `2f995e1`, `ea08336`, `2be0ba0` (même code que 0.7.1 pour ces dernières), donc pas une régression
  prouvée. L'ini avait encore `wb_mirror = ab` et `ab = 30` (pas la cause : la 1re fois ils n'y étaient pas).
  Pistes : programmes de la fin de la liste `last 64 programs` (clés SPIR-V dans le log), adresse de stockage nulle
  dans la passe de l'image 23.

  **Vérification indépendante du code intégré ea08336 (22/12, ChatGPT)** : Kiro a repris la CVar secondaire
  et la déduplication sur `feat/render-scale`; build de test CI [51097615831](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/51097615831) réussi.
  Le bloc romfs.c exact du build (blob `d7effe4f3dd9e46f8f5c016cd7b857f138e81ce2`) passe 42 combinaisons,
  184 assertions (LAN absent/hôte/client, Engine.ini absent/existant, profils, stock et valeur invalide) et
  200 stress tests déterministes (40 overlays par essai, 1595 lectures du dernier overlay), ASan/UBSan
  sans erreur. Vérifié le dernier texte écrit ; fusion des sections par Unreal non vérifiée.
  Cas limite reproductible hors jeu : si `romfs_read_top` échoue alors que l'Engine.ini original ou un
  overlay existe, la branche peut poser un fichier avec seulement la CVar. Une garde (ci-dessous, non
  appliquée) préserve le fichier et ne pose rien dans les deux cas simulés ; les 184 assertions et le
  stress test restent verts. Pas de preuve de ce problème en jeu ni de besoin de test supplémentaire
  du mainteneur. Le build normal est prêt à être validé en jeu, résolution réelle non encore confirmée.

- **22/12/2026 — chapitre 6 RTX 4080 : import sélectif des pools (ChatGPT, nouvelle demande du mainteneur).**
  La reprise ne concerne que le 13700KF/RTX 4080, **pas** le 4790K. Le dernier A/B 43,48 ms (after) vs
  55,75 ms (wait) laisse encore ~10 ms au-delà du budget même sans wait ; ne pas promettre 30 FPS.
  Dans `vk_sync.c`, `wb_wait` attend sur le thread de replay après la préparation du prologue, jusqu'à la
  fin des callbacks de recopie CPU (pas une attente GPU par sémaphore : l'ancien semaphore signalé par le
  CPU donnait une perte RADV). Ne pas déplacer l'attente sous le queue lock. Ne pas réactiver `after`
  (artefacts chapitres 2/8) ni reprendre `WB_GPU` en l'état.
  Piste conservatrice : refuser le miroir **avant sa première utilisation** seulement pour une classe de pools
  CPU-visibles qui génère les dépendances critiques ; le chemin import existe déjà et le 4080 n'avait plus
  de traînées en import (14/12). Les autres pools conservent le miroir et ses waits. Pas de migration en jeu.
  Ne sélectionner aucune classe avant une trace réelle ; le coût PCIe peut annuler le gain.
  Prototype local (blobs `vk_mem_mirror.c` `aa087612`, `vk_mem_wback.c` `3f2d641e`, `vk_sync.c` `9192c51d`):
  `ORBITALS_WB_POOL_TRACE=1` renseigne dépendance par pool (`wbpool`), shadow (`wbshadow`), puis limite effective
  et durée d'attente par part (`wbpart`). Le fence de soumission peut se répéter pour plusieurs parts ; découper
  aux lignes wbpart, ignorer les groupes incomplets (max des dépendances != need) ou timeout. Pour chaque classe
  flags:taille, recalculer la dépendance max des autres ; si elle reste la même, aucun gain attribuable ;
  si le reste est <= done avant attente, la durée observée est une borne contrefactuelle, non une prédiction FPS.
  Filtre opt-in `ORBITALS_MIRROR_IMPORT_CLASS=<flags>:<size>` (une classe exacte, tous les pools ayant ces attributs,
  log wbimport, immuable au démarrage). Éviter les adresses seules qui varient entre lancements.
  **Tests hors jeu** : extraction des fonctions de dépendance et attente réelles, horloge/fences simulées,
  20 000 cas upload/pending, 1000 groupes, shadow et skip/succès/timeout passent original et prototype ;
  sélecteur exact, 11 entrées valides/invalides, choix stable sur 100 appels répétés de vk_mem_use/pick,
  allocation Vulkan simulée ; classement des dépendances (égalité, shadow, partiel, timeout, incomplet),
  500 fixtures aléatoires. ASan/UBSan ok (fuites non vérifiées). Patch local appliqué sur les blobs sans erreur.
  Aucun GPU/Windows, aucun nouveau FPS mesuré, code pas intégré. Pour un prochain test utile sur 4080 uniquement,
  une courte trace de chapitre 6 fixe avec le défaut wait; identifier les classes limitantes, désactiver la trace,
  tester la classe la plus prometteuse en import et contrôler scènes à traînées. Si nombreuses égalités,
  abandonner filtre, profiler callbacks et GPU/fences. Ne pas exiger de nouveau test du mainteneur maintenant.
  **Intégré pour un test (22/12, Kiro, demandé par le mainteneur, branche `test/ch6-wb-pool-trace`)** : le prototype
  ci-dessus appliqué à la main (le diff n'a pas les lignes `+++`), avec deux écarts : le second appel de
  `vk_mem_wb_mirror_upload` garde `vk_exec_recording_fence()` comme avant (pas le `fence` gardé en début de fonction),
  et `wb_wait` lit `vk_sync_fence_done()` une seule fois. Clés `WB_POOL_TRACE` et `MIRROR_IMPORT_CLASS` ajoutées à la
  liste de `cfg.c` (l'ini les accepte). Pas compilé localement (pas d'en-têtes Vulkan) : build CI. Test 1 :
  `wb_pool_trace = 1` seul, chapitre 6 immobile ~1 min, réglages normaux (sans `wb_mirror = ab`).
  **Résultat de la trace (22/12, mainteneur, diagnostic `20261222-204144`, `test-f416f7e`, RTX 4080, chapitre 6
  immobile, `wb_pool_trace = 1` seul)** : 44 764 parts, 1 038 ont attendu, 7,48 s d'attente en tout (chapitre 6 à
  54–61 ms par image). 39 472 lignes `wbpool`, aucune `wbshadow`, aucun groupe incomplet. Toutes les classes ont les
  mêmes flags `0x64` (taille seule différente) : 0x64:4194304 (18 pools) limitante sur 1 006 parts, 0x64:11534336
  (1 pool) 1 005, 0x64:524288 (5) 1 005, 0x64:2097152 (44) 984, 0x64:16777216 (1). **Quatre classes limitent presque
  chaque attente ensemble** : en retirer une seule supprime au plus 0,26 s des 7,48 s (0x64:2097152 seule limitante
  32 fois), les autres 0 à 5 ms. C'est le cas « nombreuses égalités » : **filtre par classe abandonné**, ne pas tester
  `MIRROR_IMPORT_CLASS`. Tout importer en flags 0x64 reviendrait presque à `memory = import` (69 pools tracés sur 143
  mirrorés, 421 Mio), donc le coût PCIe. Pas d'erreur dans ce log (fin normale à l'image 2344).
  Le code de trace reste sur la branche `test/ch6-wb-pool-trace` (non fusionnée). **Décision du mainteneur (22/12)** :
  il attend les tests de l'autre IA ; si elle ne trouve rien, le chantier du chapitre 6 s'arrête là.
- **Nettoyage de `orbitals-analysis` (22/12/2026, demandé par le mainteneur)** : 29 assets supprimés (956 Mo) : tous
  les diagnostics du 22/12 de 02:45 à 17:16, `20261222-183116`, `setup.7z` et les captures `captures.7z`,
  `20261222-154700.7z`, `20261222-165432.7z`, `20261222-170118.7z`, `capturesvieux.7z` (leurs résultats sont dans les
  entrées ci-dessus ; leurs identifiants n'existent plus). **Gardés** (14 fichiers, 1,16 Go) : `exefs.7z` (mainteneur),
  `spirv.7z` (#25), `20261222-180905` et `-190306` (plantage GPU au démarrage), `-185038` et `-204144` (chapitre 6,
  tests de l'autre IA), et les 8 fichiers de la tache du chapitre 6 du 16/12 (`20261216-132145.7z`,
  `20261216-142904.7z`, diagnostics `133101`, `133105`, `144039`, `202024`, `all-programs.7z`, `chapitre.7z` ; choix du
  mainteneur). Copies locales de Kiro supprimées aussi.
  Avant suppression, `20261222-163113` (build `94a8782`, PR #176) : `tunnel registered 5.0 s after start`, puis
  `the tunnel's name still does not resolve after 60 s; giving the link anyway` : le correctif du lien marche en jeu
  et la panne Cloudflare y est visible.
- **Étiquette du log corrigée (22/12, Kiro, branche `fix/overlay-log-label`)** : l'ouverture d'un overlay texte par le
  jeu s'écrivait `lan: game opened …` même hors LAN (overlay de la résolution 3D). Elle devient
  `romfs: the game opened <fichier> (<LAN session|render scale> overlay)`. Aucun outil ne lisait l'ancienne ligne.
- **Bouton « Copier le lien » (22/12, Kiro, branche `feat/stream-copy-link`, demandé par le mainteneur)** : F1 > Jeu,
  groupe du partage navigateur, sous « Démarrer » : affiche le lien tant que le partage est prêt et le recopie dans le
  presse-papiers (`webplay_link`, `plat_clipboard_set`), « Copié » ou « n'a pas fonctionné » 3 s ; grisé avec la raison
  sinon. Textes en anglais et en français (les autres langues gardent l'anglais, choix du mainteneur).
  **Cloudflare remarche (22/12 ~21:45, diagnostic `20261222-214542`, `test-95c01c5`)** : un navigateur a rejoint deux
  fois, 30 fps reçus, aller-retour 15–20 ms, 720p puis 1080p, aucune image perdue ; bouton testé par le mainteneur.
  PR #187 fusionnée. Ce build n'avait pas encore #176 (ligne `link ready` ancienne) : #176 remis à jour sur `main`
  pour un dernier essai avant fusion.
  **Essai de #176 (22/12 ~22:05, diagnostic `20261222-220442`, `test-a8a8656`)** : `tunnel registered 5.0 s after
  start`, puis `link ready, its name resolves after 41 s` ; l'ami a rejoint (1080p). Ça marche, mais le lien arrive
  ~46 s après le lancement : trop long, les joueurs ne comprendraient pas (mainteneur). **Changé** : le lien est donné
  dès l'enregistrement du tunnel (~5 s) ; la vérification du nom continue en arrière-plan, avec une ligne de log
  (`the link's name resolves after N s`) et, si le nom ne répond toujours pas après 60 s, une notice
  `UI_NOTICE_STREAM_NO_DNS` (anglais et français) qui dit de relancer le partage ou de réessayer plus tard. Les 41 s
  peuvent venir de notre propre première requête refusée et gardée par le DNS du PC (TTL négatif 60 s du SOA de
  trycloudflare.com) : non vérifié, sans effet maintenant que rien n'attend cette réponse.
  **Validé (22/12 ~22:19, mainteneur, diagnostic `20261222-221909`, `test-6533089`)** : `tunnel registered 4.8 s after
  start`, `link ready` aussitôt, `the link's name resolves after 5 s`, l'ami a rejoint en 1080p ; « c'est mieux ».
  PR #176 fusionnée.
- **0.7.2 préparée (22/12, Kiro, branche `release/0.7.2`, demandé par le mainteneur)** : #176 (lien à
  l'enregistrement, avertissement DNS), #187 (Copier le lien), #181 (mode portable retiré), #186 (étiquette du log),
  #182 (section README). Code du jeu et shaders identiques à v0.7.1 : pas de nouveau setup. Problèmes connus ajoutés :
  chapitre 6 lent sur PC rapide, plantage GPU intermittent au démarrage sur RTX 4080.
  **Publiée (22/12)** : PR #188, tag `v0.7.2` sur `2ad78bb`, run publish 51176249742 réussi, notes posées avec
  `tools/build/notes.py`, release « latest ». Prochain chantier choisi : H.264 matériel (point 5), après la 0.7.2 ;
  le point 4 (jeu par Internet sans Cloudflare : UPnP, hole punching, IPv6 ou réseau virtuel) est remis à plus tard.
- **H.264 matériel pour le partage navigateur (22/12, Kiro, branche `test/stream-h264`, demandé par le mainteneur)** :
  `runtime/stream/h264_mf_win.c` : MFT matériel trouvé par `MFTEnumEx` (catégorie encodeur vidéo, NV12 -> H.264,
  `MFT_ENUM_FLAG_HARDWARE`), asynchrone déverrouillé, piloté par ses événements (`METransformNeedInput` /
  `METransformHaveOutput`, sans attente bloquante : 250 ms au plus pour une demande d'image, 40 ms pour sa sortie),
  ICodecAPI : faible latence, CBR, GOP 60, pas de B-frames, profil baseline ; débit changé en marche par
  `AVEncCommonMeanBitRate`, image clé forcée par `AVEncVideoForceKeyFrame`. SPS/PPS de l'en-tête de séquence ajoutés à
  une image clé qui n'en a pas. `mfplat.dll` chargé à l'exécution (éditions N de Windows sans Media Foundation).
  NV12 BT.601 plage limitée. `stream_win.c` : la page dit si `VideoDecoder.isConfigSupported('avc1.42E01F')`
  (message texte `caps`) ; l'encodeur prend H.264 si oui et si un MFT s'ouvre, sinon VP8, et repasse en VP8 pour tout
  le reste du partage après une erreur. Nouveau message type 6 (codec WebCodecs, `vp8` ou `avc1.PPCCLL` lu dans le
  SPS) avant la première image ; bit 1 du type 1 = H.264 ; le panneau Stats affiche le codec. `adapt_rate` rend le
  débit voulu, l'appelant l'applique à l'un ou l'autre codec. `ORBITALS_STREAM_CODEC=vp8` garde VP8 (pas de ligne de
  menu). Vérifié : script de la page `node --check` ; build CI. Non testé en jeu ni sur AMD/Intel.
  **Premier essai (22/12 ~23:30, mainteneur, diagnostic `20261222-233222`, `test-42afae4`, RTX 4080, 1080p)** : trois
  connexions, toutes `the browser decodes H.264`, encodeur `NVIDIA H.264 Encoder MFT`, flux `avc1.42C028`
  (baseline contraint, niveau 4.0). 29,7–30,1 images/s capturées, encodées, reçues, décodées et dessinées, 0 perdue,
  file du décodeur 0 à 5. « encoded » 5,2–6,5 ms par image : temps écoulé sur le thread de l'encodeur (conversion NV12
  sur le CPU + attente de la sortie du GPU), pas du calcul CPU comme les ~5,4 ms du VP8 en 1080p. Navigateurs
  utilisés (mainteneur) : **Firefox, puis Chrome, puis Edge**, tous trois en H.264. Qualité d'image : **pareille**
  qu'en VP8. Le gain est donc le calcul retiré au CPU (l'encodage), pas l'image. Restent : un essai en 720p, et si
  possible une carte AMD ou Intel.
  **720p et 480p (22/12 ~23:50, diagnostic `20261222-235301`)** : changement de qualité en marche 1080p -> 720p ->
  480p, l'encodeur H.264 rouvert à chaque taille (`avc1.42C028`, puis `avc1.42C01F`), 30 images/s de bout en bout,
  aucune perdue, aucune erreur ; « encoded » 2,1–2,7 ms par image. **Fusionné sans essai AMD ni Intel** (personne pour
  tester, décision du mainteneur) : une erreur de leur encodeur repasse en VP8 pour le reste du partage. À vérifier
  dès qu'un joueur AMD ou Intel envoie un diagnostic (`stream: H.264 ... hardware encoder "..."` ou `failed`).

- **22/12/2026 — deux nouvelles pistes CPU, tests indépendants hors jeu (ChatGPT).** Ne pas refaire les
  mesures WB_SIMD/WB_BITS/COMP_PRIO/OQ_BATCH du 15/12, ni l'import sélectif écarté sur `test/ch6-wb-pool-trace`
  (746fa5d : 7,48 s d'attentes, quatre classes à égalité, au mieux 0,26 s éliminées par une classe).
  1. `vk_sync.c` (9192c51d) : traitement d'un préfixe FIFO de 64 callbacks prêts par acquisition de st_lock,
     sans déplacer les effets sous le verrou ni avancer done avant la fin des effets. 2 000 comparaisons
     aléatoires de l'ordre avec le code exact, fences mixtes, callbacks réentrants, trace on/off et 20 essais
     producteur/consommateur de 40 000 callbacks, ASan/UBSan OK. Sur CPU cloud (pas 13700KF), 101 paires de
     15 148 callbacks triviaux : médiane 0,459 -> 0,385 ms, gain 0,074 ms. **Écarté pour les FPS** :
     ne pas confondre avec OQ_BATCH. Aucun changement dans le runtime.
  2. `vk_usnap.c` : mémo de 64 indices de région par thread, contrôle lo/hi à chaque hit dans le tableau
     actuel, aucune mise en cache de drop_at, des descripteurs ou des octets. Les fonctions find/peek exactes
     avec stubs ont des réponses, offsets et journaux identiques sur 5 120 000 cas appariés (6 400 tables
     régénérées), tailles/alignements, trous, drops et memo off ; ASan/UBSan OK.
     Microbenchmark 60 000 lectures, 2 048 régions, 41 paires par distribution : alternance 4 régions
     0,824 -> 0,244 ms ; 12 régions locales 1,097 -> 0,548 ms ; accès à une région 0,281 -> 0,296 ms ;
     aléatoire 4,207 -> 4,234 ms. **Pas de preuve de gain en jeu**, dépend de la localité réelle, ne pas
     intégrer comme solution du chapitre 6. Pas de modification de réglage, compilation Windows ou
     lancement sur RTX 4080. Ne pas solliciter le mainteneur pour ces deux micro-optimisations.
  Le reste du budget du chapitre 6 exige une piste plus importante que des gains locaux sous la ms.
  Exploiter en priorité une capture/profil déjà existant du 13700KF/4080 ; ne pas relancer le vieux PC.
 
- **22/12/2026 — mémoire hybride par usage : premier prototype hors jeu (ChatGPT).**
  Vérification de l'historique des deux dépôts : FASTFusion seulement étudié le 15/12 (14544c6) ;
  l'import intégral sans traînées sur RTX 4080 (#127) et les copies transitoires existent séparément.
  Dans Orbitals en import, les uniformes sont **déjà** pris en snapshot (vk_usnap.c) dans une arène, préférée
  device-local par VMA ; le travail nouveau porte sur la géométrie explicitement bornée (sommets et indices),
  sans copie des SSBO modifiables ni arguments indirects. Ne pas refaire le filtre par classe de pool ni
  les modes WB_UNSIZED=merge/whole/vram (#138, cap 16 Mio ; seuls les vrais indices de stores restent à étudier).
  `vk_exec_cb.c 32c73073` bind_vertex_buffers résout une plage et peut réutiliser B.vb_valid ; `vk_exec_ops.c
  d8fad98d` op_draw_idx connaît count × 2/4 pour indices directs. Il faut refuser taille inconnue, GPU-only/sparse ou
  alias indéterminé, conserver le chemin import pour écritures, valider la plage canonique complète et la durée de
  vie jusqu'à la fence. Une copie de sommet sélectionnée doit invalider le mémo de bindings si sa version change.
  ATTENTION : le tracker actuel vk_usnap_drop suit certaines écritures (copies, clear, storage), mais
  signal_event/report_counter de vk_exec_xfer.c enregistrent des effets CPU différés sans l'appeler.
  Ne pas supposer que le tracker des uniformes est exhaustif pour toute autre plage. OP_BIND_VBUF ne couvre
  pas les bindings hérités, OP_DRAW_IDX_IND lit les comptes GPU. Prévoir recensement des auteurs complet
  ou fallback import, et enregistrement parallèle qui conserve les versions, sans faire d'inférence de propriété
  d'après les seuls flags ou la taille des pools.
  Prototype indépendant C avec payloads exacts OP_BIND_VBUF et OP_DRAW_IDX, choix de sources explicitement
  résolues, fusion des chevauchements du même backing, copie alignée sous budget, exclusion des intersections
  avec écritures connues (y compris alias) ou source en vol, refus global si auteurs incomplets ou synchronisation
  CPU non prouvée. Test ciblé : deux plages dans un même pool, seule la plage lue sans écriture est copiée ;
  un cache naïf de la plage modifiée diverge. Tests différentiels 30 000 soumissions synthétiques, 912 038 lectures
  admissibles, 405 834 redirigées, aucune incohérence (ASan/UBSan OK, fuites non mesurées). Volumes et fréquences
  purement fictifs : ne pas les convertir en FPS. Archive de travail orbitals-ch6-hybrid-feasibility.zip remise
  au mainteneur (code et harness, aucun fichier du jeu). Aucun ICD Vulkan disponible, ni build Windows ni jeu
  RTX 4080. Ne pas intégrer le modèle comme runtime ; prochaine étape si capture réelle accessible :
  recensement des plages géométriques explicitement bornées et auteurs connus, réutilisation et octets copiables.
  Si peu de plages éligibles ou coût PCIe supérieur au gain, abandonner. Aucun test demandé au mainteneur.

- **22/12/2026 — mémoire hybride : validation complémentaire des chemins réels et des versions (ChatGPT).**
  Fonctions exactes de vk_exec_xfer.c, vk_usnap.c (`1e09d5a5`), vk_usnap_take.c (`76e2b975`) et
  bind_vertex_buffers (`32c73073`) extraites, dépendances mémoire/Vulkan simulées.
  1. Confirmé hors jeu : signal_event WRITE/ADD, report_counter ordinaire, samples-passed via oq_cb
     exécutent des écritures CPU à la fence sans entrer dans U.wr. Test avec 4 fixtures d'alias artificiels
     (oq_report/segment et retour des queries simulés). Ne pas attribuer une corruption réelle à ces adresses.
  2. Autre risque **reproduit conditionnellement** : même un auteur GPU déjà enregistré par vk_usnap_drop
     peut être oublié si le take est copié à la soumission avant sa fin, puis le fence termine avant
     vk_usnap_begin. wr_prune enlève l'auteur terminé selon done courant ; usnap_take_bytes retourne encore
     les anciens octets ; vk_usnap_find accepte la plage. Ce n'est pas une occurrence observée dans le jeu.
     Ne pas étendre le mécanisme de snapshot sans un watermark de fin observé *avant* le take et un historique
     des auteurs conservé jusqu'à libération du plus ancien take actif. Verrou commun pour inscription capture,
     ajout et purge. Repli vers import si liste incomplète/overflow/capture inconnue, y compris les callbacks.
     Imports directs : coordonnées canoniques des pages hôte (adresse guest), pas simplement PoolRec* : différentes
     allocations importées peuvent recouvrir des pages hôte. Physique/virtuel et alias indéterminé exclus.
  3. Adaptation naïve de bind_vertex_buffers pour utiliser une copie géométrique : la clé actuelle B.vgen
     (pool gen) peut garder l'ancien VkBuffer quand la région snapshot tombe. Ajouter un jeton de version snapshot
     à la clé rétablit le tampon importé ; test exact de la fonction adaptée, 16 000 000 comparaisons de bindings
     simulés. Pour un vrai patch parallèle, jeton atomique, journal des hits et réenregistrement en ordre requis ;
     ne pas reprendre U.gen non atomique comme garantie de concurrence. Reuse encore à vérifier.
  Prototype d'historique testé contre référence exhaustive : 300 429 décisions sur 10 000 scénarios
  captures/écritures/fences mixtes, aucun écart ; ASan/UBSan stricts OK (fuites non testées, U.wr initialisé
  car qsort(NULL,0,...) de l'original fait un avertissement UBSan sans effet sur ces fixtures).
  Archive `orbitals-ch6-hybrid-writer-tests.zip` contient les extraits exacts, harness, modèle et garde, pas de
  runtime intégré ni de données du jeu. Sans capture de commandes réelle/GPU, on ne peut pas mesurer le nombre
  de plages effectivement promouvables ni FPS. Ne pas refaire les mêmes tests et ne pas livrer de build qui active
  la promotion tant que ces invariants ne sont pas couverts.

- **22/12/2026 — replay parallèle : journal des lectures CPU du snapshot (ChatGPT).**
  Nouveau cas trouvé dans le code **actuel**, indépendant du futur snapshot de géométrie.
  `vk_usnap.c 1e09d5a5` : find journalise les hits pour le join, peek ne les journalise pas (ubo_word,
  ubo_ptr, shader variant). `vk_exec_par.c fd1c5811` : wrong_hits ne rejoue qu'un chunk dont le journal
  recoupe une région invalidée à une position antérieure. Si le chunk tardif fait seulement un peek avant que le
  chunk antérieur découvre son écriture, wrong_hits ne le détecte pas. Exemple artificiel reproduit avec les
  fonctions exactes ; ne pas en déduire une occurrence réelle ou une cause prouvée du chapitre 6.
  Le chunk démarre avec B remis à zéro, positions en intervalles disjoints ; la garde snapshot gen du VB
  reste nécessaire quand une écriture est découverte dans le même chunk. ReUse est déjà forcé off avec mirror
  ou replay parallèle dans mode_read ; le forcer off dans un futur prototype hybride série.
  Correctif candidat local (diff ci-dessous) : journaliser les peek valides aussi, garder position maximale
  par région (c'est suffisant pour wrong_hits), petit index TLS 64 cases réinitialisé par vk_usnap_log ;
  collision = nouvel enregistrement, jamais perte d'une dépendance. Accès atomiques au jeton U.gen pour
  la future garde de version (U.hits statistique existant non modifié). Aucun changement aux écritures,
  barrières, choix de mémoire ou fallback hôte après un drop.
  Tests hors jeu : 20 000 soumissions simulées, chunks dans un ordre aléatoire et join n'envoyant que le
  préfixe prêt, 5 438 626 lectures. Original 10 186 écarts sur choix de copie et 91 757 chunks rejoués,
  corrigé 0 écart, 96 567 rejoués. Journal compact 1 254 559 entrées contre 1 417 054 avant (version
  simple find+peek 2 540 777). Test collisions 256 régions : zéro écart sur 5 438 626 lectures ;
  interleavings d'ops (ordre dans le chunk conservé) : zéro sur 5 438 161. 4 vrais threads / 80 000
  écritures enregistrées : positions min et gen monotone. ASan/UBSan stricts OK, fuites non mesurées.
  Le correctif compact s'applique et reproduit le fichier local à l'identique sur le blob cité.
  Archive `orbitals-ch6-hybrid-parallel-tests.zip` contient code et harness. **Pas de gain FPS établi** ;
  davantage de chunks sont réenregistrés dans ce modèle, correction de cohérence. Pas de compilation Windows,
  de GPU ni de capture réelle. Ne pas intégrer sans revue, ne pas refaire les tests identiques. Le fallback
  hôte si un GPU a écrit et que le snapshot est tombé reste à valider indépendamment.

  Diff compact (ne pas combiner avec la variante adjacente de l'archive) :

```diff
--- a/runtime/gfx/vk/mem/vk_usnap.c
+++ b/runtime/gfx/vk/mem/vk_usnap.c
@@ -257,7 +257,7 @@
 
 void vk_usnap_begin(const uint64_t *handles, int n, uint64_t fence) {
     if (!U.mode) U.mode = rt_knob("UBO_SNAPSHOT", "1") + 1;   // stored +1: 0 is "not read yet"
-    U.on = 0, U.fence = fence, U.gen++;
+    U.on = 0, U.fence = fence, __atomic_add_fetch(&U.gen, 1, __ATOMIC_RELEASE);
     summary(0);
     UsnapTake *take = usnap_take_pop(handles, n);   // ORBITALS_USNAP_AT_SUBMIT: the bytes as the submit found them
     if (!RT_KNOB_ON(U.mode - 1)) {
@@ -335,7 +335,7 @@
 
 void vk_usnap_end(uint64_t fence) {
     if (U.arena) vk_completion_add(fence, arena_done, U.arena), U.arena = NULL;
-    U.on = 0, U.gen++;
+    U.on = 0, __atomic_add_fetch(&U.gen, 1, __ATOMIC_RELEASE);
 }
 
 // First region whose end is above a.
@@ -349,6 +349,25 @@
     return lo;
 }
 
+// The join needs only the greatest use position of every region. A bounded
+// per-thread index coalesces repeated find/peek hits; collisions append, never
+// discard a dependency. The index is reset each time vk_usnap_log starts a chunk.
+#define UHIT_SLOTS 64
+static _Thread_local uint32_t uhit[UHIT_SLOTS];
+
+static void log_hit(int i) {
+    if (!ulog) return;
+    uint32_t pos = (uint32_t)vk_exec_op_pos();
+    uint32_t k = (uint32_t)i & (UHIT_SLOTS - 1), e = uhit[k];
+    if (e && e <= (uint32_t)ulog->nhit && ulog->hit[e - 1] == i) {
+        if (pos > (uint32_t)ulog->hpos[e - 1]) ulog->hpos[e - 1] = (int)pos;
+        return;
+    }
+    log_add(&ulog->hit, &ulog->nhit, &ulog->chit, i);
+    log_add(&ulog->hpos, &ulog->nhpos, &ulog->chpos, (int)pos);
+    uhit[k] = (uint32_t)ulog->nhit;
+}
+
 int vk_usnap_find(uint64_t addr, uint64_t n, uint64_t align, VkDescriptorBufferInfo *out) {
     if (!U.on || !n) return 0;
     // Consecutive bindings mostly fall in the region found last (2.5 % of the replay went to the search, rt-z6).
@@ -362,7 +381,7 @@
     if (off % align) return 0;
     *out = (VkDescriptorBufferInfo){U.arena->buf, off, n};
     U.hits++;
-    if (ulog) log_add(&ulog->hit, &ulog->nhit, &ulog->chit, i), log_add(&ulog->hpos, &ulog->nhpos, &ulog->chpos, (int)vk_exec_op_pos());
+    log_hit(i);
     return 1;
 }
 
@@ -380,7 +399,9 @@
     const Reg *r = &U.reg[i];
     if (__atomic_load_n(&r->drop_at, __ATOMIC_ACQUIRE) <= vk_exec_op_pos() || addr < r->lo || addr + n > r->hi) return NULL;
     uint64_t off = r->off + (addr - r->lo);
-    return off % align || !U.host_on ? NULL : U.host + off;
+    if (off % align || !U.host_on) return NULL;
+    log_hit(i);
+    return U.host + off;
 }
 
 // Chunks of one submission record on several threads (ORBITALS_REPLAY_PAR): drops go under drop_lock; vk_usnap_find reads
@@ -395,7 +416,10 @@
     (*a)[(*n)++] = v;
 }
 
-void vk_usnap_log(VkUsnapLog *l) { ulog = l; }
+void vk_usnap_log(VkUsnapLog *l) {
+    ulog = l;
+    if (l) memset(uhit, 0, sizeof uhit);
+}
 int vk_usnap_regions(void) { return U.on ? U.nreg : 0; }
 uint64_t vk_usnap_drop_at(int region) { return __atomic_load_n(&U.reg[region].drop_at, __ATOMIC_ACQUIRE); }
 
@@ -408,12 +432,12 @@
     if (U.on)
         for (int i = first_above(addr); i < U.nreg && U.reg[i].lo < addr + n; i++) {
             if (U.reg[i].drop_at == UINT64_MAX) U.drops++;
-            if (pos < U.reg[i].drop_at) __atomic_store_n(&U.reg[i].drop_at, pos, __ATOMIC_RELEASE), U.gen++, drops_here++;
+            if (pos < U.reg[i].drop_at) __atomic_store_n(&U.reg[i].drop_at, pos, __ATOMIC_RELEASE), __atomic_add_fetch(&U.gen, 1, __ATOMIC_RELEASE), drops_here++;
         }
     plat_mutex_unlock(&drop_lock);
 }
 
-uint64_t vk_usnap_gen(void) { return U.gen; }
+uint64_t vk_usnap_gen(void) { return __atomic_load_n(&U.gen, __ATOMIC_ACQUIRE); }
 
 // The arenas back on the free list (vk_exec_draw_shutdown: the device is idle, every completion ran).
 void vk_usnap_summary(void) { summary(1); }
```

- **22/12/2026 — chapitre 6, recensement géométrie potentiellement copiable (ChatGPT).**
  Après les tests d'ordre/versions, **la décision d'architecture exige une mesure réelle des plages**.
  Patch diagnostic local `ORBITALS_HYBRID_TRACE=N` (0/par défaut off, 1 toutes les soumissions,
  N 2..1024 une sur N). Le cfg_get lit directement la variable d'environnement ; aucun changement de
  binding, de copie, de fence, de politique mémoire ou de défaut. Ne pas fusionner comme optimisation.
  Hook dans bind_vertex_buffers avant le retour de mémo, op_draw_idx pour 16/32 bits directs,
  uniquement backing hôte direct et taille explicite ≤1 Mio. Les écritures recensées par vk_usnap_drop,
  signal_event, report_counter et bind_range non aligné (destination voulue, repli conservateur) sont
  exclues par recouvrement. Fin de soumission : tri/union des références et des écritures, rejet des plages
  entières qui croisent une écriture connue. Une ligne seulement, pas d'adresses/octets du jeu :
  `hybrid: fence F frame P vb ... ib ... ref_vb ... ref_ib ... skipped ... writes ... unique ... eligible_upper ... ref_eligible ... rejected ... incomplete ...`.
  frame = dernière présentation observée. La limite 65536 reads/writes par soumission rend le groupe
  incomplet et les stats d'union nulles, jamais interprétées. Déduplication exacte des intervalles,
  mais les réenregistrements de chunks peuvent doubler les références ; refs/unique n'est pas le débit GPU.
  **eligible_upper** est une borne du volume de plages explicites candidates selon les seuls auteurs observés
  de la soumission ; autres écritures, fences précédentes, alias et versions CPU empêchent de déclarer ces
  plages réellement sûres. Union ≠ allocations ou trafic PCIe exact. ReUse doit rester off pour une prise
  exhaustive ; indirects et indices 8 bits exclus. Mesure à caméra fixe sans changer le mode mémoire,
  prise courte (instrumentation coûteuse, ne pas comparer les FPS sous trace) si un futur test est autorisé.
  Tests hors jeu : 20 000 résumés d'intervalles comparés bit à bit à une référence, bornes/overflow,
  sampling off/invalide, 4 threads/4000 lectures +40 écritures. Fonctions exactes de bind_vertex_buffers
  et op_draw_idx extraites : même nombre de commandes et mêmes buffers avec trace on/off, mémo VB
  testé. ASan/UBSan stricts OK ; parseur Python rejette lignes incomplètes/incohérentes et doublons
  conflictuels, sélection d'intervalle de frames. Le patch s'applique aux 6 blobs et donne exactement
  les fichiers préparés. Pas de compilation Windows/GPU ni mesure réelle du chapitre 6. Archive
  `orbitals-ch6-hybrid-census.zip` contient patch, harness et summarize.py, remise au mainteneur.
  Ne pas répéter les simulations : sans capture ou trace réelle, le nombre de plages éligibles et bénéfice FPS
  restent inconnus. Aucun test demandé au mainteneur maintenant. SHA-256 archive
  `9b40088f43bbe2cf29b14f95ba4921b83b0429226a9146e5814998d39ab72168`.

  Diff diagnostic exact (sur main, séparé du correctif peek/log précédent) :

```diff
diff -ru a/runtime/gfx/vk/device/vk.h b/runtime/gfx/vk/device/vk.h
--- a/runtime/gfx/vk/device/vk.h	2026-12-22 21:34:35.826915848 +0100
+++ b/runtime/gfx/vk/device/vk.h	2026-12-22 21:34:35.928364665 +0100
@@ -237,6 +237,12 @@
 void vk_usnap_end(uint64_t fence);
 int vk_bind_memo_on(void);   // ORBITALS_BIND_MEMO (vk_exec_ops.c): lookups try their last answer first
 int vk_usnap_find(uint64_t addr, uint64_t n, uint64_t align, VkDescriptorBufferInfo *out);
+// Diagnostic counts only; no effects on render state. kind=0 vertex, 1 direct index.
+extern int vk_hybrid_trace_active;
+void vk_hybrid_trace_read(uint64_t addr, uint64_t n, int kind);
+void vk_hybrid_trace_write(uint64_t addr, uint64_t n);
+#define VK_HYBRID_READ(a, n, k) do { if (__atomic_load_n(&vk_hybrid_trace_active, __ATOMIC_RELAXED)) vk_hybrid_trace_read((a), (n), (k)); } while (0)
+#define VK_HYBRID_WRITE(a, n) do { if (__atomic_load_n(&vk_hybrid_trace_active, __ATOMIC_RELAXED)) vk_hybrid_trace_write((a), (n)); } while (0)
 void vk_usnap_drop(uint64_t addr, uint64_t n);   // the replay makes the GPU write [addr, addr+n) of guest memory
 uint64_t vk_usnap_gen(void);                      // changes whenever a binding may resolve differently
 const uint8_t *vk_usnap_peek(uint64_t addr, uint64_t n, uint64_t align);   // vk_usnap_find's host copy, uncounted
diff -ru a/runtime/gfx/vk/exec/vk_exec_bind.c b/runtime/gfx/vk/exec/vk_exec_bind.c
--- a/runtime/gfx/vk/exec/vk_exec_bind.c	2026-12-22 21:34:36.635443813 +0100
+++ b/runtime/gfx/vk/exec/vk_exec_bind.c	2026-12-22 21:34:36.744907689 +0100
@@ -133,6 +133,7 @@
     // A shader storing into the copy below stores into nothing the game sees: say so for the first few (since 6906362 a
     // buffer texture viewed there works, so such stores reach a real view; a freeze followed it once, logs75).
     if (written) {
+        VK_HYBRID_WRITE(addr, n);   // intended target, conservatively exclude even though this is a transient copy
         static volatile int32_t n_said;
         int32_t k = __atomic_add_fetch(&n_said, 1, __ATOMIC_RELAXED);
         if (k <= 8 || !(k & (k - 1)))
diff -ru a/runtime/gfx/vk/exec/vk_exec_cb.c b/runtime/gfx/vk/exec/vk_exec_cb.c
--- a/runtime/gfx/vk/exec/vk_exec_cb.c	2026-12-22 21:34:36.026573420 +0100
+++ b/runtime/gfx/vk/exec/vk_exec_cb.c	2026-12-22 21:34:36.116924342 +0100
@@ -324,6 +324,13 @@
         uint64_t n = r->size && r->size < sp.avail ? r->size : sp.avail;
         vb[b] = sp.buffer, vo[b] = sp.offset, vsz[b] = n, vcls[b] = sp.cls, vpool[b] = sp.pool;
     }
+    if (__atomic_load_n(&vk_hybrid_trace_active, __ATOMIC_RELAXED)) {
+        for (int b = 0; b < 16; b++) if (streams >> b & 1) {
+            const NVNbufferRange *r = &ex->vbuf[b];
+            int host = vpool[b] && (vcls[b] == VK_MCLS_HOST_CACHED || vcls[b] == VK_MCLS_HOST_UNC);
+            vk_hybrid_trace_read(r->address, host && r->size == vsz[b] ? r->size : 0, 0);
+        }
+    }
     memcpy(B.vcls, vcls, sizeof vcls), memcpy(B.vpool, vpool, sizeof vpool);
     memcpy(B.vin, ex->vbuf, sizeof B.vin);
     B.vin_used = streams;
diff -ru a/runtime/gfx/vk/exec/vk_exec_ops.c b/runtime/gfx/vk/exec/vk_exec_ops.c
--- a/runtime/gfx/vk/exec/vk_exec_ops.c	2026-12-22 21:34:36.218262685 +0100
+++ b/runtime/gfx/vk/exec/vk_exec_ops.c	2026-12-22 21:34:36.320209862 +0100
@@ -120,6 +120,10 @@
         return warn_once(W_INDEX, "index buffer %#llx is not aligned to its index size: draw skipped", (unsigned long long)d->ibuf);
     } else {
         VK_MEM_USE(sp);
+        if (__atomic_load_n(&vk_hybrid_trace_active, __ATOMIC_RELAXED)) {
+            int host = sp.pool && !sp.alloc && (sp.cls == VK_MCLS_HOST_CACHED || sp.cls == VK_MCLS_HOST_UNC);
+            vk_hybrid_trace_read(d->ibuf, host && bytes <= sp.avail ? bytes : 0, 1);
+        }
         vkCmdBindIndexBuffer(ex->cb, sp.buffer, sp.offset, d->itype == NVN_INDEX_TYPE_UNSIGNED_SHORT ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
         ex->recorded++;
         vk_mem_count(sp.cls, VK_MUSE_IB, bytes);
diff -ru a/runtime/gfx/vk/exec/vk_exec_xfer.c b/runtime/gfx/vk/exec/vk_exec_xfer.c
--- a/runtime/gfx/vk/exec/vk_exec_xfer.c	2026-12-22 21:34:36.418489093 +0100
+++ b/runtime/gfx/vk/exec/vk_exec_xfer.c	2026-12-22 21:34:36.528060592 +0100
@@ -404,6 +404,7 @@
     EventWrite *e = malloc(sizeof *e);
     if (!e) rt_fatal("vk: out of memory");
     *e = (EventWrite){p->val, p->mode, p->value};
+    VK_HYBRID_WRITE((uint64_t)(uintptr_t)p->val, sizeof *p->val);
     vk_completion_add(ex->fence, event_cb, e);
 }
 
@@ -417,6 +418,7 @@
     VkMemSpan m;
     if (!vk_mem_resolve(p->addr, sizeof(NVNcounterData), &m))
         rt_fatal("vk: counter report at %#llx is in no memory pool", (unsigned long long)p->addr);
+    VK_HYBRID_WRITE(p->addr, sizeof(NVNcounterData));
     vk_mem_count(m.cls, VK_MUSE_GPU_WRITE, sizeof(NVNcounterData));
     if (samples) oq_report(ex, p->addr);
     plat_mutex_lock(&pending_lock);   // chunks record timestamp reports on several threads (ORBITALS_REPLAY_PAR)
diff -ru a/runtime/gfx/vk/mem/vk_usnap.c b/runtime/gfx/vk/mem/vk_usnap.c
--- a/runtime/gfx/vk/mem/vk_usnap.c	2026-12-22 21:34:35.598743717 +0100
+++ b/runtime/gfx/vk/mem/vk_usnap.c	2026-12-22 21:35:28.398737661 +0100
@@ -20,6 +20,7 @@
 #include <stdlib.h>
 #include <string.h>
 
+#include "cfg.h"
 #include "host.h"
 #include "nvn_api.h"
 #include "vk.h"
@@ -255,7 +256,113 @@
                         (unsigned long long)n, (unsigned long long)diff);
 }
 
+// ORBITALS_HYBRID_TRACE=N: one diagnostic sample every N nonempty submissions.
+// No binding, copy, fence or memory policy is changed. These are bound ranges,
+// not actual GPU traffic. Known same-submission writes exclude whole candidates;
+// missed writers, earlier fences and ownership prevent interpreting the result
+// as proof of safe promotion. No guest contents or addresses leave the process.
+#define HYBRID_LIMIT 65536
+#define HYBRID_MAX_RANGE (1ull << 20)
+typedef struct { uint64_t lo, hi; } HybridRange;
+static struct {
+    HybridRange rd[HYBRID_LIMIT], wr[HYBRID_LIMIT];
+    size_t nr, nw;
+    uint64_t fence, frame, count[2], ref[2], skipped;
+    int overflow;
+} HT;
+static PlatMutex ht_lock = PLAT_MUTEX_INIT;
+int vk_hybrid_trace_active;
+static int ht_every = -1;
+static uint64_t ht_seq;
+static int ht_range_cmp(const void *p, const void *q) {
+    const HybridRange *a = p, *b = q;
+    return a->lo < b->lo ? -1 : a->lo > b->lo;
+}
+static uint64_t ht_union_add(uint64_t *end, HybridRange r) {
+    uint64_t before = *end > r.lo ? *end : r.lo;
+    if (r.hi <= before) return 0;
+    *end = r.hi;
+    return r.hi - before;
+}
+static void hybrid_trace_begin(uint64_t fence) {
+    if (ht_every < 0) {
+        const char *v = cfg_get("ORBITALS_HYBRID_TRACE");
+        char *end = NULL;
+        unsigned long n = v ? strtoul(v, &end, 10) : 0;
+        ht_every = v && end != v && !*end && n <= 1024 ? (int)n : 0;
+        if (ht_every) rt_log("vk: hybrid trace: sampling every %d submissions (bound ranges, not GPU traffic)", ht_every);
+    }
+    if (!ht_every || ht_seq++ % (uint64_t)ht_every) return;
+    HT.nr = HT.nw = 0;
+    HT.count[0] = HT.count[1] = HT.ref[0] = HT.ref[1] = HT.skipped = 0;
+    HT.overflow = 0;
+    HT.fence = fence;
+    HT.frame = __atomic_load_n(&gfx_counters.frames, __ATOMIC_RELAXED);
+    __atomic_store_n(&vk_hybrid_trace_active, 1, __ATOMIC_RELEASE);
+}
+void vk_hybrid_trace_read(uint64_t addr, uint64_t n, int kind) {
+    plat_mutex_lock(&ht_lock);
+    if (!addr || !n || n > HYBRID_MAX_RANGE || addr > UINT64_MAX - n || kind < 0 || kind > 1) HT.skipped++;
+    else if (HT.nr == HYBRID_LIMIT) HT.overflow = 1;
+    else {
+        HT.rd[HT.nr++] = (HybridRange){addr, addr + n};
+        HT.count[kind]++;
+        HT.ref[kind] += n;
+    }
+    plat_mutex_unlock(&ht_lock);
+}
+void vk_hybrid_trace_write(uint64_t addr, uint64_t n) {
+    plat_mutex_lock(&ht_lock);
+    if (n) {
+        if (!addr || addr > UINT64_MAX - n || HT.nw == HYBRID_LIMIT) HT.overflow = 1;
+        else HT.wr[HT.nw++] = (HybridRange){addr, addr + n};
+    }
+    plat_mutex_unlock(&ht_lock);
+}
+typedef struct { uint64_t unique, eligible, eligible_ref, rejected; } HybridStats;
+static HybridStats hybrid_trace_stats(void) {
+    HybridStats s = {0};
+    if (HT.overflow) return s;
+    qsort(HT.wr, HT.nw, sizeof HT.wr[0], ht_range_cmp);
+    size_t w = 0;
+    for (size_t i = 0; i < HT.nw; i++) {
+        HybridRange r = HT.wr[i];
+        if (w && r.lo <= HT.wr[w - 1].hi) {
+            if (r.hi > HT.wr[w - 1].hi) HT.wr[w - 1].hi = r.hi;
+        } else HT.wr[w++] = r;
+    }
+    qsort(HT.rd, HT.nr, sizeof HT.rd[0], ht_range_cmp);
+    uint64_t all_end = 0, good_end = 0;
+    size_t wi = 0;
+    for (size_t i = 0; i < HT.nr; i++) {
+        HybridRange r = HT.rd[i];
+        s.unique += ht_union_add(&all_end, r);
+        while (wi < w && HT.wr[wi].hi <= r.lo) wi++;
+        if (wi < w && HT.wr[wi].lo < r.hi) s.rejected++;
+        else {
+            s.eligible += ht_union_add(&good_end, r);
+            s.eligible_ref += r.hi - r.lo;
+        }
+    }
+    return s;
+}
+static void hybrid_trace_end(void) {
+    if (!__atomic_exchange_n(&vk_hybrid_trace_active, 0, __ATOMIC_ACQ_REL)) return;
+    // vk_usnap_end runs after all recording chunks have joined.
+    plat_mutex_lock(&ht_lock);
+    HybridStats s = hybrid_trace_stats();
+    rt_log("hybrid: fence %llu frame %llu vb %llu ib %llu ref_vb %llu ref_ib %llu skipped %llu writes %llu "
+           "unique %llu eligible_upper %llu ref_eligible %llu rejected %llu incomplete %d",
+           (unsigned long long)HT.fence, (unsigned long long)HT.frame, (unsigned long long)HT.count[0], (unsigned long long)HT.count[1],
+           (unsigned long long)HT.ref[0], (unsigned long long)HT.ref[1], (unsigned long long)HT.skipped,
+           (unsigned long long)HT.nw, (unsigned long long)s.unique, (unsigned long long)s.eligible,
+           (unsigned long long)s.eligible_ref, (unsigned long long)s.rejected, HT.overflow);
+    plat_mutex_unlock(&ht_lock);
+}
+
+
 void vk_usnap_begin(const uint64_t *handles, int n, uint64_t fence) {
+    hybrid_trace_begin(fence);
     if (!U.mode) U.mode = rt_knob("UBO_SNAPSHOT", "1") + 1;   // stored +1: 0 is "not read yet"
     U.on = 0, U.fence = fence, U.gen++;
     summary(0);
@@ -334,6 +441,7 @@
 }
 
 void vk_usnap_end(uint64_t fence) {
+    hybrid_trace_end();
     if (U.arena) vk_completion_add(fence, arena_done, U.arena), U.arena = NULL;
     U.on = 0, U.gen++;
 }
@@ -400,6 +508,7 @@
 uint64_t vk_usnap_drop_at(int region) { return __atomic_load_n(&U.reg[region].drop_at, __ATOMIC_ACQUIRE); }
 
 void vk_usnap_drop(uint64_t addr, uint64_t n) {
+    VK_HYBRID_WRITE(addr, n);
     if (!U.mode || !n) return;
     plat_mutex_lock(&drop_lock);
     if (U.nwr == U.cwr) U.wr = grow(U.wr, &U.cwr, sizeof *U.wr);
```

- **22/12/2026 — partage navigateur : lien donné avant que son nom existe (Kiro, branche `fix/stream-link-dns`).**
  Test du mainteneur sur `test-2f995e1` : `link ready` puis jamais `a browser joined`; le client voyait
  « Adresse introuvable » (Firefox) et `ERR_NAME_NOT_RESOLVED` (Chrome) sur `<nom>.trycloudflare.com`. Cause :
  `stream_win.c tunnel_reader` donnait le lien (presse-papiers, notice) dès que cloudflared imprimait l'adresse, avant
  `Registered tunnel connection` et avant que le nom existe dans le DNS ; un résolveur garde une réponse « nom
  inexistant » plusieurs minutes, le lien restait mort pour ce client. Correctif : l'adresse est gardée en attente ; un
  thread `stream link check` attend la ligne d'enregistrement (20 s au plus), interroge le DNS chaque seconde avec
  `DnsQuery_W(DNS_QUERY_BYPASS_CACHE)` (`-ldnsapi`), puis donne le lien (60 s au plus, sinon donné quand même avec une
  ligne de log). Logs ajoutés : `tunnel registered N s after start`, `link ready, its name resolves after N s`, les
  lignes `ERR` de cloudflared (10 au plus, sans l'adresse). Contournement côté client avant le correctif : attendre
  quelques minutes, `ipconfig /flushdns`, ou relancer le partage pour un nouveau nom.
  **Suite (22/12, 16:30, test-94a8782)** : le lien arrive plus tard (attente voulue) mais personne ne se connecte, ni
  le téléphone ni un autre PC, sur d'autres réseaux et DNS. Reproduit hors du jeu par Kiro : cloudflared 2026.11.2
  (Linux) obtient `glucose-feat-squad-spencer.trycloudflare.com` et `Registered tunnel connection ... protocol=quic`,
  mais le nom répond `NXDOMAIN` (Status 3) chez `cloudflare-dns.com` et `dns.google` plus de 2 minutes après, et
  `curl` échoue. **Panne côté Cloudflare des quick tunnels** (DNS des noms non publié), absente de
  cloudflarestatus.com à 15:31 UTC. Ni le jeu ni le réseau des joueurs. Le correctif #176 la rend visible dans le log
  (`still does not resolve after 60 s`). À retester plus tard ; si cela dure, il faudra une autre voie qu'un quick
  tunnel.

- **22/12/2026 — faisabilité encodage matériel navigateur (ChatGPT, sans test demandé au mainteneur).**
  Le `stream_win.c` actuel (blob `0ade06bc0c534b4c259f1f662842331ea4693c15`) encode toujours en VP8 logiciel, mais contient déjà
  les profils 480p/720p/1080p, débit adaptatif et statistiques RTT/FPS. Ne pas les réimplémenter.
  Piste : H.264 matériel via Media Foundation (énumération des MFT matériels, NV12, faible latence),
  VP8 en secours si pilote ou navigateur incompatible, sans toucher à Cloudflare, Opus, commandes ou LAN.
  Tests synthétiques locaux, pas de code intégré : conversion BGRA/RGBA → NV12 comparée à l'I420 actuel
  (20 cas, y compris les 3 résolutions, stride avec/sans padding, Y et UV identiques après entrelacement,
  ASan/UBSan sans erreur, détection de fuites désactivée car incompatible avec le sandbox).
  H.264 Constrained Baseline 720p30 Annex B produit par libx264 : 60/60 images décodées par FFmpeg
  après insertion/extraction de l'en-tête vidéo existant, 30/30 à partir de la seconde image IDR ; SPS/PPS
  présents sur chaque IDR de cet échantillon. Démonstration W3C dans Chrome cloud :
  `avc1.64001f @ 1280x720` décodé et rendu (MP4, pas le flux brut Orbitals).
  Pas de GPU matériel disponible, pas de Windows, téléchargement du compilateur interrompu par timeout :
  ni compilation Media Foundation ni mesure d'encodage matériel validée. Ne pas confondre ceci avec
  un gain de FPS. Les tests autonomes ont été préparés pour le mainteneur ; aucun fichier du jeu nécessaire.
  Prochaine étape : prototype MFT + négociation WebCodecs du codec, tests CI Windows, vérification
  réelle sur GPU plus tard seulement. [MFTEnumEx](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mftenumex),
  [WebCodecs AVC](https://www.w3.org/TR/webcodecs-avc-codec-registration/).

- **22/12/2026 — LAN sur Internet, test P2P natif (ChatGPT, demande mainteneur).**
  Objectif : chacun lance sa propre copie, sans vidéo, sans VPN externe/compte Steam obligatoire.
  Piste choisie [libdatachannel](https://github.com/paullouisageneau/libdatachannel) (MPL-2.0, interface C/C++),
  ICE/STUN/TURN et signalisation d'invitation à fournir. GameNetworkingSockets possible mais son service SDR
  Steam n'est pas fourni par l'édition autonome. ZeroTier libzt nécessite examen de la licence.
  **Test natif effectué**, node-datachannel 0.33.7 charge libdatachannel 0.24.6 (binding natif, pas simulation JS
  ni navigateur). Deux processus séparés, vraies sockets UDP loopback, signalisation SDP/ICE par IPC local,
  channel unordered=true/maxRetransmits=0. Cadre binaire de test magic, jeton aléatoire 16 octets, ports
  logiques 7777/29999, longueur et contenu ; destinations fixes aux deux sockets du test, aucun proxy général.
  Trois essais directs UDP réussis : création 7–12 ms locale, 11 tailles 0 à 65 507 octets en aller-retour,
  600 datagrammes par sens par session (3 600 au total) reçus sans perte, doublon ou corruption.
  200 RTT applicatifs de 256 octets par session : p50 0,456–0,616 ms, p95 0,804–2,116 ms (même ordinateur,
  pas une estimation Internet). Mauvaise source UDP et quatre cadres invalides rejetés, aucune livraison.
  Reconnexion sur une nouvelle paire testée en relançant. L'énumération des interfaces est interdite dans
  le sandbox : bindAddress=127.0.0.1 explicite, sans STUN externe pour le test direct.
  Relais TURN **local uniquement**, node-turn 0.0.6 ancien, ne pas déployer : deux allocations authentifiées,
  227 paquets/134 066 octets reçus sur les sockets relayées après ouverture. Paire initiale host/relay d'un côté,
  puis ICE a migré vers host/prflx ; 1 200 datagrammes reçus intacts, mais relais exclusif forcé non démontré
  malgré l'option relay. Pas de preuve CGNAT/NAT, pare-feux, latence réelle ni de lancement en jeu.
  Archive `orbitals-lan-internet-native-test.zip` (package-lock, peer.cjs, test.cjs, README), sans binaires
  ni dépendances embarquées, remise au mainteneur ; SHA256 979e5d9a569a615451ad0f52edf70b52fc6d228aa30a75a3c1bc562ddf09d613.
  Test reproductible sur poste de développement : npm ci, node test.cjs, node test.cjs --relay.
  **Intégration non commencée** : mode Internet explicite et distinct du LAN actuel. ov_lansession.c
  refuse 100.64/10, ov_lanaddr.c refuse interfaces /32 (Pia 2318-0007). Ne pas élargir les gardes LAN
  existantes. Présenter deux IPv4 virtuelles privées au jeu et traduire uniquement les sockets UDP de la
  session autorisée derrière ov_socket.c : bind/connect/sendto/recvfrom, sockaddr/getsockname, poll/select,
  ports, erreurs/fin de session. Garder les adresses et ports fixes au pair authentifié, pas de routage
  général. Ajouter signalisation authentifiée code aléatoire expirant, association du pair/empreinte
  WebRTC, protection contre abus, TURN maintenu et chiffré selon besoin. Vérifier deux réseaux réels
  (direct et relais forcé), reconnection, latence et coop en jeu avant release. Pas d'installation chez
  le mainteneur ni de service publié par ChatGPT.
  **Répartition (22/12, mainteneur)** : ChatGPT fait toute l'intégration du LAN par Internet ; Kiro la vérifie quand
  le mainteneur la lui donne. Kiro ne commence rien de ce chantier de lui-même. Points que Kiro regardera : build
  Windows de libdatachannel et de ses dépendances dans la CI (licences, sans binaire non vérifié), gardes du LAN actuel
  inchangées, seul le pair authentifié accepté par `ov_socket.c`, comportement sans relais (CGNAT, 4G) et message clair
  en cas d'échec, essai réel entre deux réseaux et en jeu.
  **Vérification Kiro du build LAN Internet (23/12, branche `test/lan-internet`)** : patch extrait de cette mémoire,
  SHA256 `fa2d1d21…` identique, `git apply --check` propre sur `ee7b309`, puis fusion de `main` sans conflit ; build CI
  `test-534633c` réussi sans avertissement dans les fichiers touchés (EXE reproductible, à préférer à l'EXE local
  `07946c9`). Test intégré de l'autre IA refait ici à l'identique (node-datachannel 0.33.7 Linux, `run.cjs`) :
  `Integrated loopback pass`. Relu : jeton local comparé en temps constant côté helper, seul le pair virtuel
  10.77.0.1/.2 accepté, ports enregistrés par le processus du jeu seulement, gardes LAN normales inchangées, codes
  absents du log du jeu, tampons de 64 Kio sur des piles de 256 Mio (OK). **Non vérifiable par Kiro** : lancement du
  jeu (pas de Windows, de GPU ni de données du jeu) ; l'« essai Kiro en premier » demandé est donc impossible, le
  premier essai réel revient au mainteneur. **À corriger avant une version** : (1) `internet/` (node.exe, node_modules)
  n'est pas dans le paquet : le build CI n'a pas ces fichiers, le bouton affiche alors « LAN start failed »
  (message à rendre précis) ; à télécharger au premier usage avec SHA-256 épinglés, comme cloudflared
  (node.exe officiel : `48d1892809ac34d21aed7b21b3fbf6d6a4273b34a6637215e02f2d8fcefcb38e` ; npm
  `node-datachannel@0.33.7` `sha512-rIxbsUYC…` et `@node-datachannel/win32-x64-msvc@0.33.7` `sha512-aGWqdG7t…`, MPL-2.0),
  ou empaquetés par la CI avec ces empreintes ; (2) pas de TURN : CGNAT et 4G échoueront ; (3) Windows demandera
  d'autoriser `node.exe` dans le pare-feu ; (4) codes longs à copier-coller dans une console ; (5) la ligne
  `internet/` du README est après la licence.
  **(1) fait par Kiro (23/12, même branche)** : `tools/build/dist.py internet_helper()` met `internet/` dans le paquet
  Windows : `game-peer.cjs`, `README.md`, `runtime/node.exe` (nodejs.org, sha256 `48d18928…`) et sa licence, et les
  paquets npm `node-datachannel@0.33.7`, `@node-datachannel/win32-x64-msvc@0.33.7`, `detect-libc@2.1.2` dépaquetés de
  leurs tarballs, chacun épinglé par sha256 (pris après contrôle de l'intégrité sha512 de npm). Contenu identique fichier
  par fichier à ce que `npm install --os=win32 --cpu=x64` installe. Le build de test inclut donc le dossier ; ~38 Mo de
  plus compressé (node.exe 91 Mo).
  `tools/build/release.py` met aussi `internet/` dans le zip Windows : build de test `test-95c5464`, 216 Mo au lieu de
  177. Le launcher le propose ; plus besoin du ZIP privé de l'autre IA.
  **Premier essai réel (23/12 ~02:05, mainteneur : « aucun problème »)**, `test-95c5464` sur les deux PC, diagnostics
  `20261223-020707` (hôte, 13700KF + RTX 4080 : `internet: host virtual 10.77.0.1, peer 10.77.0.2`, bind 10.77.0.1:7777)
  et `20261223-020808` (invité, 4790K + RTX 2060 SUPER : `guest virtual 10.77.0.2`) : paquets échangés dans les deux
  sens, add-on Deluxe monté des deux côtés, parties de 7 878 et 5 393 images, fin normale, aucune erreur. Fps de
  l'invité (11,8 de moyenne) : ceux du vieux PC, pas du réseau. À confirmer : deux réseaux vraiment distincts, et une
  partie LAN classique avec ce build. **Confirmé (mainteneur)** : hôte RTX 4080 en Ethernet, invité RTX 2060 SUPER en
  **4G** : la connexion directe passe sans relais dans ce cas (le côté 4G n'est pas toujours bloquant quand l'autre
  est joignable). LAN classique avec `test-95c5464` : fonctionne parfaitement.
  **Corrections Kiro (23/12, demandées par le mainteneur)** : (a) `launcher_internet_start` rend 1 démarré, 0 dossier
  `internet` absent, -1 échec de lancement ; le launcher affiche `UI_LAUNCH_INTERNET_MISSING` (« réinstallez cette
  version depuis son zip », anglais et français) au lieu de « Impossible de démarrer la session LAN » ; (b) la ligne
  `internet/` placée après la licence du README est remplacée par un paragraphe « Par Internet (expérimental) » dans
  la section LAN de README.md et README.fr.md ; (c) sans relais TURN (pas de serveur), le helper dit, quand la
  connexion directe n'ouvre pas, ce qui la bloque d'habitude et quoi essayer (l'autre héberge, un autre réseau).
  Test intégré refait : `Integrated loopback pass`.
  **Validé et fusionné (23/12, mainteneur : « tout fonctionne », `test-f8bc2ab`)** : PR fusionnée dans `main`, fonction
  marquée expérimentale. Restent : un relais TURN (demande un serveur), et l'essai d'autres réseaux (deux 4G, CGNAT).
- **0.7.3 préparée (23/12, Kiro, branche `release/0.7.3`, demandé par le mainteneur)** : #192 (LAN par Internet,
  expérimental), #190 (H.264 matériel du partage navigateur). Code du jeu et shaders identiques à v0.7.2 : pas de
  nouveau setup ; zip ~40 Mo plus gros (`internet/`).
  **Publiée (23/12)** : PR #193, tag `v0.7.3` sur `0ee67fb`, run publish 51223175680 réussi, notes posées avec
  `tools/build/notes.py`, release « latest ».
- **Page d'appairage Internet dans le launcher (23/12, Kiro, branche `feat/internet-pairing-ui`, demandé par le
  mainteneur)** : plus de console noire. « Internet : Héberger/Rejoindre » ouvre une page : l'hôte « Copier
  l'invitation » puis « Coller la réponse », l'invité « Coller l'invitation » puis « Copier la réponse » (presse-papiers,
  codes jamais affichés en entier), états « Préparation… », « Connexion à votre ami… », « En attente du jeu de votre
  ami… », message clair si pas de chemin direct. Le helper tourne caché (`CREATE_NO_WINDOW`), stdin/stdout sur des tubes,
  `ORBITALS_INTERNET_UI=1` : lignes `OTUI need|invitation|response|bad-code|status|started|error` ; un code faux est
  redemandé (10 fois) au lieu de tout arrêter ; une fois le jeu lancé, le helper se tait (stdio du jeu `ignore`) et le
  launcher quitte. Le mode console reste pour `run.cjs`. Tests : `run.cjs` et nouveau `run_ui.cjs` (mauvaise réponse
  d'abord) passent ; 15 textes en anglais et français.
  **Validé (23/12 ~11:55, mainteneur, diagnostics `20261223-115530` et `-115559`, `test-d77d14c`)** : hôte 4790K +
  RTX 2060 SUPER, invité 13700KF + RTX 4080 (rôles inversés par rapport à la veille), paquets dans les deux sens,
  Deluxe des deux côtés, fins normales. Faux code refusé puis redemandé ; page jugée claire (« rien de confus »).
  Fusionné.
- **Détail de la mise à jour dans le launcher (23/12, Kiro, branche `feat/update-notes`, demandé par le mainteneur)** :
  `update.py check` émet `notes <texte>` après `update` : le paragraphe de résumé des notes de la release, puis chaque
  changement par son titre en gras (sinon sa première phrase), `\n` littéral entre les lignes, 3 000 caractères au
  plus ; un build de test donne sa ligne unique. Le launcher le range dans `UpdateState.notes` et l'affiche sous le
  bouton « Mettre à jour » (« Ce qui change : », cadre de 7 lignes au plus qui défile). Un launcher plus ancien ignore
  la ligne. Seules les notes de la dernière version sont montrées, pas celles des versions sautées.
  `tests/test_update_notes.py` (3 cas) passe.
  **Essai du mainteneur (23/12, capture, fenêtre ~1024x600)** : le cadre s'affiche, mais dans la colonne il pousse
  le menu sur la ligne du bas (Paramètres, Fichiers du jeu, Raccourci, Quitter recouverts par « Fichiers du jeu
  prêts » et la bannière Steam). **Corrigé** : les notes vont dans un panneau à droite de la colonne, à la hauteur du
  bouton (520 px au plus, 9 lignes ou la moitié de la fenêtre, puis défilement) ; rien quand la fenêtre est trop étroite.
  La ligne d'un build de test est réduite à « Test build X, branch Y » (plus de commit ni d'URL).
  Un build de test du même commit garde le même tag et n'est pas proposé à ce build : pour voir l'offre, un commit de
  plus (celui-ci).
  **Validé (23/12, capture du mainteneur, `test-a39534d` proposant `test-37d5815`)** : panneau « Ce qui change : » à
  droite du menu, à la hauteur du bouton, menu à sa place, ligne courte du build de test. Fusionné.
- **Setup en échec par manque de mémoire (23/12, ami du mainteneur, PC AMD, 32 threads, 63,9 Go, 0.7.3)** : `setup.log`
  `w6tj1hw.7z` : étape generate, `numpy ... ArrayMemoryError: Unable to allocate 226. MiB` dans un des 32 workers de
  gen.py (33 s). 32 workers prévus (60 % de la RAM / 0,7 Go) ; Windows refuse l'allocation quand la mémoire engagée
  (RAM + fichier d'échange) est pleine, même avec de la RAM totale. Le PC du mainteneur (31,8 Go) en lance 24 sans
  souci. **Corrigé (Kiro, branche `fix/setup-generate-memory`)** : les workers de generate limités aussi à la mémoire
  libre au lancement (1 Go chacun), et `generate()` relance gen.py avec moitié moins de workers tant qu'une erreur de
  mémoire revient (jusqu'à 1). Contournement immédiat : fermer les autres programmes, ou agrandir le fichier
  d'échange de Windows (gestion automatique).
  **Suite (23/12)** : second essai en 0.7.4, les autres programmes fermés : setup réussi (32 workers de generate,
  99 s ; compile 582 s ; 23 394 / 23 432 shaders ; 31 min en tout). C'était donc la mémoire prise par les programmes
  ouverts. Le correctif reste utile pour les joueurs qui ne ferment rien.
- **AMD RX 7900 XT (RDNA 3), pilote AMD 26.10.1 (LLPC), Ryzen 9 5950X, 0.7.4, `mirror` (23/12, ami du mainteneur,
  diagnostic `hf5824h.zip`)** : deux manettes en local (écran partagé), 12 709 images (~7 min), une mort, **pas de
  blocage**, sortie normale, ~30 fps. Le blocage #25 n'a été vu que sur RX 6650 XT (RDNA 2, `memory = import`, Samro) :
  pas reproduit sur RDNA 3 en `mirror` avec une seule mort. Une mort ne suffit pas à l'écarter (le blocage de Samro
  revenait à chaque mort en écran partagé).
- **Coop par Internet avec la 0.7.4 publiée (23/12, mainteneur et son ami)** : hôte 13700KF + RTX 4080 (diagnostic
  `20261223-183139`), invité Ryzen 9 5950X + RX 7900 XT (`vjmz3r5.zip`), 21 820 et 23 828 images (~12-13 min), sorties
  normales, aucune erreur ; « strictement aucun problème » (pas de décalage, de ralentissement ni de déconnexion).
  Premier essai sur une version publiée et premier entre NVIDIA et AMD.
- **Tunnel de secours pour le partage navigateur : écarté (23/12, mainteneur)**. Pendant la 2e panne des quick tunnels
  Cloudflare, Kiro a testé sans compte : localhost.run (page directe, WebSocket OK, adresse qui tourne, débit partagé),
  srv.us (page directe, WebSocket OK, clé SSH, adresse fixe par clé), Serveo et Pinggy (page d'avertissement avant la
  nôtre ; Pinggy 60 min ; IP dans l'adresse) ; localtunnel (mot de passe = IP), bore (pas de HTTPS), ngrok/zrok/Dev
  Tunnels (compte) écartés sans test. Décision : **Cloudflare seul** ; en panne, les alternatives sont Steam Remote Play
  Together et la coop LAN par Internet. Ne pas reprendre sans demande.
- **0.7.4 préparée (23/12, Kiro, demandé par le mainteneur)** : #195 (appairage Internet dans le launcher), #196 (détail
  de la mise à jour), #197 (sauvegardes par profil). Le 60 images/s (`test/stream-60fps`) n'y est pas : il attend Cloudflare.
  **Publiée (23/12)** : tag `v0.7.4`, run publish 51376116952, notes posées avec `tools/build/notes.py`, release « latest ».
- **Décisions du mainteneur (23/12)** : pas de résolution 3D automatique, pas de relais TURN pour la coop par Internet,
  et le plantage au démarrage sur RTX 4080 est oublié (plus revu). Ne pas les reprendre sans demande.
- **Sauvegardes dans le launcher (23/12, Kiro, branche `feat/save-backups`, demandé par le mainteneur)** : page Profils,
  section « Sauvegardes de ce profil » du joueur qui jouera : « Ouvrir le dossier des sauvegardes » (`plat_open_folder`
  sur le dossier du profil, pour copier les sauvegardes sur un autre PC) et la liste des trois sauvegardes précédentes
  que le jeu garde déjà (`save-backup/<UTC>`, affichées en heure locale), chacune avec « Restaurer » et confirmation.
  Restaurer écrit seulement `<profile>/save-restore` (nom du dossier) ; au lancement suivant `fs_host.c save_restore`,
  après la récupération, copie la sauvegarde choisie en `save-tx/new`, met la sauvegarde actuelle en `old`, puis
  `new` -> `save/<uid>`, et `rotate_backup` range l'ancienne parmi les sauvegardes (on peut y revenir). Nom inconnu,
  commit en attente, copie ou déplacement impossible : rien ne change, une ligne `host save restore:` le dit. « Annuler »
  efface la demande. 8 textes en anglais et français. Non testé en jeu.
  **Premier essai (23/12, capture du mainteneur, `test-9b13d9a`)** : section et confirmation affichées ; une seule
  sauvegarde précédente listée pour le profil « test » (à vérifier : le jeu n'en garde une que quand une sauvegarde
  change vraiment, un commit identique est sauté). Demande : **plusieurs profils** -> une section repliable par profil
  (« Sauvegardes de <nom> »), celle du profil qui jouera ouverte, chacune avec son dossier et ses sauvegardes.
  **Bug trouvé par le mainteneur (captures)** : trois dossiers dans chaque `save-backup`, un seul listé. Cause : le
  rappel de `plat_fs_list` renvoyait 0, qui arrête la liste (convention : 0 = stop). Corrigé (renvoie 1). Les trois
  sauvegardes du profil « Player » datent de la même seconde (13/12 00:00:55 UTC) : l'heure est maintenant affichée
  avec les secondes, et les millisecondes du nom quand deux lignes voisines tombent sur la même seconde.
  **Validé (23/12, mainteneur, `test-29ae152`)** : les trois sauvegardes listées par profil ; restauration testée
  jusqu'au bout (restaurée au lancement, retour en arrière possible). Fusionné.
- **Partage navigateur à 60 images/s, essai (23/12, Kiro, branche `test/stream-60fps`, demandé par le mainteneur)** :
  F1 > Jeu « Images par seconde du partage navigateur » 30 (défaut) / 60 (`ORBITALS_STREAM_FPS`, à chaud). Constat :
  avec la génération d'images, les images faites étaient déjà copiées pour le flux (chaque blit fait sa copie), mais la
  cadence de 33,3 ms les refusait ; et elles arrivent par paires (blittées ensemble). Changé : `vk_backend.c` donne
  l'heure d'affichage de chaque blit (`vk_present_show_at`), `gfx_present.c` la garde par emplacement et la passe à
  `webplay_push_video(..., show_ns)` ; la cadence suit ces heures (16,7 ms en 60), une file de 2 images remplace le
  double tampon, et l'encodeur n'envoie pas une image plus tôt après la précédente que l'écart de leurs heures
  d'affichage (sinon le navigateur dessine les deux dans la même vsync). 60 seulement en H.264 (`h264_open` prend
  maintenant les fps ; GOP 2 s) ; VP8 reste à 30. Sans génération d'images rien ne change. Non testé en jeu.
  Build `test-796dfe6`. Test en attente : **nouvelle panne des quick tunnels Cloudflare le 23/12 vers 14:19** (tunnel
  enregistré, nom NXDOMAIN plus d'une minute, chez Kiro et chez le mainteneur). Deuxième panne en deux jours.

  **23/12/2026 — build autonome Windows x64 (ChatGPT)** : à la demande du mainteneur, compilation du lanceur natif PE x64 via Zig 0.15.2 et paquet portable avec Node 24.24.0 et le binding Windows 0.33.7 officiel (libdatachannel 0.24.6). SHA256 de node.exe comparé au SHASUMS256 officiel ; ZIP vérifié. Le diagnostic direct est strictement loopback, sans TURN ni STUN, et échoue à la moindre perte ou corruption. Quatre sessions du même code sous Linux (trois directement et une via le lanceur compilé Linux), 4 800 datagrammes simultanés reçus intacts, toutes les 11 tailles et les 200 RTT par session validés. Ce n'est **pas** un build du jeu : aucun changement de runtime Orbitals ni lancement Windows effectué. Archive de test portable fournie au mainteneur : `Orbitals-LAN-P2P-Test-Windows-x64.zip`, SHA256 `90be0e5324b9d29dd900992e07d15bda2cb0a75d4554948287c7e00c4403ed77`. Prochaine étape réelle : intégration native dans les sockets LAN et signalisation autorisée avant un premier EXE du jeu. Ne pas répéter le test loopback déjà validé.

- **22/12/2026 — LAN natif Windows : correctif de test validé par le mainteneur, intégration Git encore à faire.**
  Base : [`5a4e9f7`](https://github.com/sinedgiveaways/Orbitals-Together/commit/5a4e9f702216113e92b3043424718b41a6d54954)
  sur `codex/windows-lan-ip`. Le LAN connecté déclenchait encore l'applet demandant une seconde manette
  et proposait le partage navigateur. Le build local `0.6.20-lan-applet-test` limite l'applet à un joueur
  local en mode LAN explicite et ne propose pas de partage navigateur dans ce mode
  (`runtime/sdk/ov/ov_input.c`, `runtime/stream/stream_win.c`). Sined a confirmé le LAN en jeu sur
  deux PC, mais le logo Deluxe du titre avait disparu. Les deux diagnostics du 22/12 confirment
  le montage de l'add-on ; les vidéos d'introduction ne sont pas en cause selon Sined.
  Deuxième build local `0.6.20-lan-platform-test` : conserver les corrections précédentes et, dans
  `runtime/sdk/ov/ov_lansession.c`, ne plus imposer `DefaultPlatformService=Null` dans l'overlay
  Engine.ini ; conserver le choix d'origine ainsi que les URL et le pilote réseau IP du LAN.
  Six vérifications synthétiques de l'overlay, sept vérifications de l'applet et compilation Windows
  runtime-only (257 unités) réussies ; identifiant de compatibilité DLL inchangé `6403bfc6dcab72c4`.
  Remplacement de l'exécutable seul, sans Prepare. À 03:48 (heure française), Sined confirme que
  cette deuxième variante fonctionne. Pas de modification des contrôles de possession du DLC ;
  disponibilité individuelle des bonus non vérifiée. Pas de test Windows indépendant par l'IA.
  Intégrer le correctif validé sur la branche LAN après comparaison avec son état actuel ; ne pas
  confondre ce build local avec une version publiée ni répéter les tests déjà validés.
  **Intégré (22/12, Kiro)** : le patch de la section « patch complet du build LAN validé » appliqué tel quel
  (`git apply --check` puis `git apply`, sans retouche) sur `codex/windows-lan-ip` (`80fe395`), `main` fusionné
  (`83eec2a`), build Windows CI réussi (run 50958532724). Pas de nouveau test en jeu : c'est le code déjà validé.
  PR vers `main` ouverte ; à publier avec la prochaine version.
  **Build CI validé en jeu (22/12, mainteneur)** : `0.6.20-48-g83eec2a` (run 50958532724) sur deux PC, diagnostics
  `20261222-041808` (hôte, i7-13700KF + RTX 4080) et `20261222-041832` (client, i7-4790K + RTX 2060 Super) sur
  `analysis-data`. Trois sessions LAN : l'hôte écoute en UDP 7777, le client se joint en `192.168.1.x`, échanges dans
  les deux sens sans erreur ; l'add-on monté des deux côtés ; aucune ligne `FATAL`. Hors LAN, le partage navigateur
  marche toujours sur l'hôte (un navigateur joueur 2, deux sessions). Le client tourne à 12-21 fps : c'est le 4790K,
  hors sujet (règle du 16/12). « Tout fonctionne » selon le mainteneur. PR #158 fusionnée.

- **Qualité du partage navigateur (22/12, Kiro, PR à fusionner après test)** : branche `feat/stream-quality`, run CI
  50971457344. F1 > Jeu > « Qualité du partage navigateur » (`ORBITALS_STREAM_QUALITY`, 480p 854x480 1,5 Mb/s, 720p
  défaut 4,5 Mb/s, 1080p 8 Mb/s, réglage LIVE : la capture de `gfx_present.c` est refaite à la nouvelle taille après
  un `vkDeviceWaitIdle`, l'encodeur VP8 se réinitialise). Débit adaptatif (`adapt_rate`, une fois par seconde) : -25 %
  si au moins 2 images sautées par `ws_send` ou aller-retour > 400 ms, +10 % après 5 s propres, entre le tiers et le
  débit du profil. Statistiques : la page envoie chaque seconde un paquet 0x12 (horloge, dernier aller-retour, images
  décodées), l'hôte répond type 5 (horloge, débit, taille) ; bouton **Stats** de la page, chiffres à côté de Démarrer
  dans F1. Vérifié : la page se compile, l'encart Stats dans Chromium sans interface, tests i18n (21), `cfg_rows.py`,
  `docs/check.py`, build CI. Pas testé : un vrai partage (changement de profil en cours de partie, adaptation sur un
  lien lent, coût de 1080p sur un 6 cœurs). Ensuite : la détection des parties LAN, sur le port **7777** (choix du
  mainteneur) : réponse depuis le socket du jeu dans `ov_socket.c`.
  **Testé par le mainteneur (22/12, diagnostic `20261222-054222`, `0.7.0-1-ga53f041`, i7-13700KF + RTX 4080)** :
  « ça fonctionne ». 11 changements de profil en cours de partage (720p, 1080p, 480p), chacun réinitialise VP8 à la
  bonne taille et au bon débit ; aucune ligne `FATAL` ; 28-30 fps côté hôte, 1080p compris. Aucune ligne
  `stream: rate` : lien sans saturation, le débit adaptatif n'a pas été mis à l'épreuve. PR #160 fusionnée.
  Précision du mainteneur : le navigateur était un **téléphone en 4G**. La 4G a donc absorbé 8 Mb/s sans que le
  débit baisse. Limite trouvée en relisant le code : le socket de l'hôte va vers `cloudflared` en local
  (127.0.0.1), qui met en tampon ; il ne se remplit presque jamais, donc le compteur d'images sautées ne voit pas
  une 4G saturée. Seul l'aller-retour (> 400 ms) peut faire baisser le débit. Les valeurs d'aller-retour ne sont
  pas dans le log (seulement dans Stats et F1) : à journaliser si on veut le vérifier.
  **Corrigé (22/12, branche `feat/stream-rate-rtt`)** : `adapt_rate` compare l'aller-retour à sa valeur de repos (le
  plus bas vu, qui remonte de 1/32 par seconde si le réseau change, remis à 0 à chaque navigateur) : baisse de 25 %
  au-delà de 2 x repos + 80 ms ou de 400 ms, hausse seulement sous repos x 4/3 + 40 ms. Une ligne `stream: link:`
  toutes les 10 s (aller-retour, repos, fps reçues, débit, images sautées). Simulé : 4G 60-110 ms et 180-230 ms
  stables gardent 8 Mb/s ; une file qui monte de 60 à 350 ms descend à 2,7 Mb/s puis remonte.
  **Testé (22/12, mainteneur, téléphone en 4G, diagnostic `20261222-060633`, `0.7.0-7-g97d48cd`)** : « ça
  fonctionne ». 21 lignes `stream: link:` : aller-retour 41-73 ms (repos 41-52), aucune image sautée, aucune baisse
  de débit (normal : la 4G n'a pas saturé, à 1080p comme ailleurs). Observation : le navigateur décode 17-28 fps
  pour un hôte à 27 fps ; le plus bas (17-19) en 1080p. PR #162 fusionnée.
  **Précision (22/12, 10:27 UTC, ChatGPT)** : ce résultat ne localise pas le goulot. Dans `stream_win.c`
  (blob `0ade06bc0c534b4c259f1f662842331ea4693c15`), la capture la plus récente peut écraser une image
  encore en attente dans le thread encodeur, sans incrémenter `g_drops` (socket). Le JS incrémente
  `framesRx` seulement après `drawImage`, et le rapport 1 s n'est pas normalisé selon le temps réel.
  Simulation du JS : 18 images soumises/18 dessinées et 27/18 donnent toutes deux 18 dans le rapport.
  Avant de désigner VP8 ou le téléphone : compter captures acceptées/écrasées, images encodées/envoyées,
  messages reçus, soumis au décodeur puis dessinés, par temps écoulé ; temps de conversion/encodage
  et taille de file du décodeur ; réinitialiser ou identifier les fenêtres aux changements de profil
  et reconnexions. Une absence de drops socket ne prouve pas l'absence de pertes ailleurs.
  Le packaging Windows se fait sur Ubuntu ; l'étape native Media Foundation (transform logiciel
  s'il est présent sur un runner Windows) peut vérifier API/bitstream sans jeu et sans le PC du
  mainteneur ; une vraie mesure GPU reste distincte. Pour la résolution interne, le dump Vulkan
  Shift+F9 existant donne déjà viewport/scissor et dimensions des attachments (`vk_dump.c`) : comparer
  les mêmes passes 3D des deux vues entre stock et 50 %, pas seulement les allocations ou la capture
  finale. Mesurer le temps GPU hors capture. Aucune nouvelle demande de test au mainteneur.
  **Fait (22/12, Kiro, branche `feat/stream-counters`)** : une ligne `stream: frames/s:` toutes les 10 s à côté de
  `stream: link:`. Hôte : captures remises, écrasées avant l'encodeur (`webplay_push_video` voyait `g_vin_ready`
  encore à 1), encodées, temps conversion + VP8 par image, sautées au socket. Navigateur (rapport 0x12 étendu à
  25 octets, l'ancien de 13 reste lu) : messages vidéo reçus, ignorés en attente d'image clé, donnés au décodeur,
  dessinés, file du décodeur au plus haut, durée réelle des fenêtres (les taux en dépendent). Compteurs remis à 0 à
  chaque navigateur. Lecture : la première étape où le taux baisse désigne le goulot.
  **Mesuré (22/12, mainteneur, téléphone en 4G, diagnostic `20261222-135751`, `test-18bae6a`)** : 16 lignes, aucune
  perte nulle part : 0 capture écrasée, 0 image sautée, 0 en attente d'image clé, reçues = décodées = dessinées =
  encodées = capturées (à 0,5 près), file du décodeur ≤ 4. Encodage 5-6 ms par image en 1080p, 3-4 ms en 720p,
  2 ms en 480p (i7-13700KF). **Ni le téléphone ni le réseau ni l'encodeur ne limitent** : le navigateur reçoit
  exactement ce que l'hôte capture (19-30/s). Deux causes côté hôte : (1) le jeu lui-même descend à 24-28 fps de
  moyenne dans ces minutes ; (2) les captures restent 1-3/s sous les fps du jeu (22,4 contre 24,7) : la porte de
  `webplay_push_video` exige 30 ms depuis la capture précédente, donc une image présentée tôt après une image
  tardive (gigue) est refusée. Correctif proposé : une cadence (prochaine capture due toutes les 33,3 ms, recalée si
  on prend du retard) au lieu de l'écart minimal. PR #170 fusionnée.
  **Correctif fait (22/12, branche `fix/stream-capture-cadence`)** : cadence de 33,3 ms avec un quart de période
  d'avance admis, recalée si en retard. Simulé : 30 fps avec gigue ±8 ms donne 29,8 captures/s (23,2 avant),
  30 fps régulier 30, 60 fps (génération d'images) 30, 20 fps 20. À vérifier : `captured` doit suivre les fps du jeu.
  **Vérifié (22/12, mainteneur, diagnostic `20261222-141355`, `test-b68d334`, comparé au run précédent du même
  ZIP)** : par minute, avant `18bae6a` jeu 28,1 / 24,7 fps pour 24,3 / 23,3 captures/s (1,4-3,8 perdues) ; après
  `b68d334` jeu 24,3 / 24,2 pour 24,7 / 24,1 (écart nul). Toujours aucune perte après la capture. PR #171 fusionnée.
  Ce qui reste sous 30 images/s dans le navigateur, ce sont les fps du jeu lui-même dans cette scène.
- **Builds de test par le lanceur (22/12, Kiro, branche `feat/test-channel`, choix A du mainteneur)** : workflow
  `publish-test.yml` (lancé sur une branche) qui publie le paquet en release `test-<commit>` du dépôt **privé**
  `orbitals-analysis` (5 gardées), avec le secret `TEST_BUILDS_TOKEN` (jeton fin, Contents lecture/écriture sur
  `orbitals-analysis` seul). Lanceur : Réglages > Menu > **Builds de test** (`ORBITALS_UPDATE_TEST`, Windows, pas sous
  RecompLauncher) et **Clé des builds de test** prise dans le presse-papiers (vidé ensuite), chiffrée DPAPI dans
  `test-builds.key` à côté du programme (crypt32 chargé dynamiquement : `build.py` et l'id du code du jeu inchangés),
  jamais dans `orbitals.ini`, le log, l'environnement ni le diagnostic ; transmise à `update.py` par stdin. Choix
  (`pick`, testé par `tests/test_update_channel.py`) : le build de test le plus récent s'il n'est pas celui-ci ni plus
  ancien, une release finale de version supérieure, la plus récente des deux. Téléchargement d'un asset privé par
  l'API avec l'en-tête d'auth non transmis à la redirection. **Règle : l'assistant ne voit ni ne garde aucun des deux
  jetons** ; le mainteneur les crée (étapes dans `docs/workflow.md`, Builds). Le premier build avec l'option s'installe
  à la main une fois. Textes : anglais et français (les autres langues montrent l'anglais).
  **En place (22/12)** : secret `TEST_BUILDS_TOKEN` ajouté par le mainteneur, PR #163 fusionnée, premier build de
  test publié par `publish-test.yml` (run 50984428380) : release `test-9e98d65` de `orbitals-analysis`
  (`0.7.0-14-g9e98d65`, sha256 fourni par GitHub). Vérifié ici : une clé refusée (404) donne `testkey refused` et le
  canal final, sans erreur. Pas vérifiable ici : le téléchargement avec la vraie clé (le `gh` de l'assistant passe par
  une passerelle, son jeton ne vaut pas sur api.github.com). Test de bout en bout : le mainteneur installe
  `test-9e98d65` à la main, enregistre la clé, puis un build de test suivant doit être proposé au démarrage.
  **Défaut trouvé avant le test (22/12)** : le `created_at` d'une release est la date du commit de son tag ; tous les
  tags `test-` étaient sur le même vieux commit d'`orbitals-analysis`, donc tous les builds de test avaient la même
  date et le suivant n'aurait jamais été proposé. Corrigé : `update.py` compare `published_at`, et le workflow fait un
  commit `test-builds/latest.txt` dans `orbitals-analysis` avant chaque release (le `test-9e98d65` installé, qui
  compare encore `created_at`, voit ainsi le suivant). La release `test-780a91f` (mauvaise date) a été supprimée.
  Premier essai de ce commit raté (`accepts 1 arg(s), received 2`, le JSON d'un 404 découpé en arguments), corrigé
  (#166). Second build de test publié (run 50988293871) : `test-20053a2`, `created_at` 22/12 06:17, donc plus récent
  que `test-9e98d65` (16/12) aussi pour le lanceur installé. Le mainteneur a installé `test-9e98d65` et enregistré la
  clé : au prochain démarrage du lanceur, `test-20053a2` doit être proposé.
  **Validé de bout en bout (22/12, mainteneur)** : `test-20053a2` proposé au démarrage, téléchargé et installé « sans
  aucun problème ». **Pour chaque test désormais** : lancer `publish-test.yml` sur la branche (commande dans
  `docs/workflow.md`, Builds) au lieu de donner un artefact CI ; le mainteneur n'a qu'à ouvrir le lanceur.
- **Détection des parties LAN (22/12, Kiro, branche `feat/lan-discovery`)** : port **7777** (choix du mainteneur). Le
  lanceur (page Coop en LAN, un thread toutes les 2 s) envoie une sonde texte `OTLAN1?<nonce>` en broadcast et, sur un
  réseau d'au plus 1022 adresses, à chaque adresse (au cas où Windows ne remet pas les broadcasts à un socket lié à
  une adresse) ; le jeu de l'hôte, seulement s'il héberge, répond depuis **son propre socket de jeu** (`ov_socket.c`
  `socket_receive` appelle `ov_landisco_answer`, la sonde n'arrive jamais au jeu) avec version, `RT_GAME_ID` et nom du
  PC ; 32 réponses/s au plus. Compatible = même `rt_port_version` et même `RT_GAME_ID` (sinon grisé « autre
  version »). Rejoindre par IP sonde d'abord : autre version refusée, pas de réponse = rejoint comme avant. Vérifié
  ici : banc C sur la boucle locale (sonde, balayage, un paquet de jeu et un `OTLAN1` trop court passent au jeu),
  tests i18n. Pas testé : deux PC Windows (le socket de l'hôte n'existe qu'après les logos, ligne `bind ... :7777`).
  **Testé par le mainteneur (22/12, build de test `test-8cb2df4`, diagnostics `20261222-133225` hôte i7-13700KF et
  `20261222-133255` client i7-4790K)** : « ça fonctionne ». L'hôte a répondu 8 fois à la recherche du client
  (`lan: answered a search from 192.168.x.170`), le client a rejoint `192.168.x.192:7777`, aucune ligne `FATAL`.
  Les logs ne disent pas si la réponse venait du broadcast ou du balayage d'adresses. PR #169 fusionnée.
- **Version publiée** : **0.7.0** (22/12, tag `v0.7.0`) : LAN Windows (#158), commandes du navigateur (#153), diagnostics
  #134 et #137 ; pas de nouveau setup (code du jeu et shaders inchangés). Avant : 0.6.20 (16/12, tag `v0.6.20`, voir plus bas). Fusionnées sur `main` depuis (18/12, non publiées) :
  #134 (diagnostic `indw:` pour #25), #137 (diagnostic des bornes de profondeur, `ORBITALS_DEPTH_BOUNDS`, défaut
  comme la console ; CI verte sur la fusion avec `main`, pas lancé en jeu), docs (#142, #143, #146, #147). **#135
  (`OQ_LARGE`) fermée sans fusion** (18/12, mainteneur) : seul gain sur le 4790K, travail arrêté ; branche
  `perf/occlusion-capacity` gardée. PR ouverte : #150 (diagnostic `indcs:` pour #25, à fusionner ou fermer selon le résultat). La branche `test/ch6-occlusion-capacity` (essais FPS de
  l'autre IA) n'est pas à fusionner telle quelle : elle change aussi `build-windows.yml`.
- **Règle du mainteneur (18/12)** : mettre à jour ce fichier à chaque étape (build lancé, message posté, PR fusionnée
  ou fermée), pour ne rien oublier. Rappelé aussi dans `.kiro/steering/shared-memory.md`.
- **En attente d'un test, ne rien changer avant le résultat :**
  - Issue #25 (Samro2364, RX 6650 XT) : blocage GPU à la mort en écran partagé. VRAM non saturée, aucun draw seul en
    cause ; mode mémoire écarté (15/12). **16/12 : le draw indirect vs `b0bfec4affd163d9` reçoit du GPU
    `instanceCount = firstInstance = 0xffffffff` à la mort (4,3 milliards d'instances, perte du périphérique).**
    Build `indw:` (#134, run 49758431109) envoyé à Samro le 16/12 : les lignes `indw:` après `indbad:` nommeront le
    compute qui écrit ces arguments. Voir l'entrée « AMD RX 6650 XT sur 0.6.19 ».
  - **#25 AMD, run `indw:` de Samro (17/12 04:21, ZIP `20261216-232032`, build #134 `0b72463`, `memory = import`)** :
    f7652, soumission 98406, le draw `b0bfec4a` lit `ic 0x3f888887` (le flottant 1,0667) et `fi 0xffffffff` en
    `0xf25ccee04`, le CPU avait 58. Les écrivains dont la liaison couvre l'adresse dans cette soumission : le compute
    `d0af38b78d71f25d` (texel buffer `[0xf25cced00, 0xf25cd0100)`, 6 `imageStore`, le plus étroit) et les computes
    `e520a44d83a5a55a` et `41339f48ce93a680` (storage buffers `[0xf25c82e00, 0xf25cf0000)`, 31 atomiques chacun). Une
    liaison n'est pas une écriture : lequel écrit la valeur n'est pas établi. `orbitals.3.log` du même ZIP est en
    0.6.20 et meurt pareil (passe de profondeur) : la 0.6.20 ne corrige pas ce blocage. Test envoyé (commentaire
    7798159164, branche `test/skip-dispatch-25` = 0.6.20 + `feat/skip-programs-dispatches`, run 49997162739) :
    `ORBITALS_SKIP_PROGRAMS=d0af38b78d71f25d`, puis `e520a44d…,41339f48…` si le blocage persiste.
  - **#25 AMD, retour du 18/12 (`20261217-233244`, `3e6198b`, `import`)** : les deux essais où `d0af38b7` est sauté
    perdent le périphérique (`-4`). En sautant `e520a44d` et `41339f48` (les deux skips sont confirmés), le jeu
    quitte normalement après plusieurs réapparitions. Le log complet contient encore **sept `indbad:`** pour
    `b0bfec4a` entre les trames 3720 et 4355. À f3720, le CPU voit 104 et la lecture GPU après la passe voit
    `0x3f800060`. Les sept mots ont un octet faible de 31 à 96 et des bits hauts aberrants. Une trame atteint
    8,16 s. Le test ne permet pas de désigner l'écrivain. Reprendre le build de diagnostic #134 avec tous les
    dispatchs actifs et relever les quatre octets d'`instanceCount` autour des écritures candidates et avant le
    draw. #134 renseigne les liaisons qui recouvrent l'adresse, donc une comparaison des octets reste nécessaire.
    [Retour et ZIP de Samro](https://github.com/sinedgiveaways/Orbitals-Together/issues/25#issuecomment-7830318713).
    **Lecture du SPIR-V de `e520a44d` et `41339f48` (18/12, `spirv.7z`, validation Vulkan 1.3 hors jeu).** Même
    famille (69 et 40 ko). `e520a44d` ajoute 11 écritures en mémoire partagée (320 mots). Chacun a 15 buffers de
    stockage (liaisons 3 à 17, choisis selon l'adresse), un `atomicAdd(1)` sur un texel buffer R32Uint (liaison 20),
    deux `OpStore` aux liaisons 3 et 4 et deux séries de 15 `atomicAdd`. La première série ajoute un `OpPhi` dans
    les deux programmes. Pour la deuxième, `41339f48` multiplie son compteur par `popcount(subgroupBallot(true).x)`.
    `e520a44d` utilise `OpGroupNonUniformIAdd Reduce` avec une contribution nulle sur certaines voies. Le code du
    build `3e6198b` demande des sous-groupes de 32 pour ces deux modules s'ils sont ceux chargés. Le log confirme
    que le pinning compute est actif. Les modules chargés par Samro restent à vérifier.
    Les écritures directes construisent aussi des champs entiers dans les bits hauts (`<< 24` et `<< 28`), donc les
    valeurs relevées ne prouvent ni une écriture flottante ni une remise à zéro manquée. Le run en `import` ne
    met pas en jeu la fusion du miroir VRAM de #138 pour les pools importés. À f3938 (`orbitals.3.log` du même ZIP),
    `d0af38b7` est la seule liaison couvrante signalée par `indw:`. Son SPIR-V calcule un index de texel depuis une
    lecture et fait des écritures aux indices voisins, dont `index + 1`. Cette liaison ne prouve pas l'écriture
    effective du mot. Comme sept corruptions subsistent avec les deux autres dispatchs sautés, relever les valeurs
    GPU avant et après les écritures candidates, puis avant le draw, dans un seul run avec tous les dispatchs actifs.
    **Suite (18/12, Kiro)** : correction postée sur #25 (commentaire 7834651018) : le test 2 (`e520a44d` et `41339f48`
    sautés) n'est pas « zéro `indbad:` », il en a sept (f3720-f4355, `fi` toujours 0), alors que les quatre runs qui
    bloquent ont aussi `fi` corrompu (`0xffffffff`, `0x800039a3`) : le blocage va avec `fi` corrompu, corrélation sur
    5 runs seulement. Build envoyé : branche `test/skip-dispatch-25-indw` = `test/skip-dispatch-25` (0.6.20 + saut des
    dispatchs) + #134, run CI 50254197954 (Windows, réussi, pas lancé en jeu). Demandé à Samro, en `import`, avec
    `IND_READ=b0bfec4a`, `TRACE=perf`, `GPU_CRUMBS_DRAW=1` : `ORBITALS_SKIP_PROGRAMS=e520a44d83a5a55a` seul, puis
    `41339f48ce93a680` seul si le blocage persiste ; noter la mort en écran partagé, le blocage et les `indbad:`. Le
    relevé des octets d'`instanceCount` avant et après les écritures candidates n'est pas écrit (code à ajouter).
    **Essai cloud Codex du même build (18/12).** Artefact `17208675019`, ZIP vérifié et `0.6.20-8-g3c95831`
    confirmé dans l'exécutable. Sous Wine, le lancement s'arrête avant le jeu (`the game files are not set up`,
    pas d'`orbitalgame.dll` préparée). Le seul périphérique Vulkan disponible après chargement du pilote logiciel
    est llvmpipe, limité aux sous-groupes de 8. La RX 6650 XT de Samro fixe ceux du compute à 32. Aucun résultat de
    reproduction en écran partagé sur ce cloud.
    **Résultat des deux sauts séparés (19/12, Samro, ZIP `20261218-222601`, build `0.6.20-8-g3c95831`, `import`,
    commentaire 7860093954)** : `SKIP_PROGRAMS=e520a44d83a5a55a` seul (`orbitals.1.log`) et `41339f48ce93a680` seul
    (`orbitals.log`) **bloquent tous les deux** (`upload submit failed (-4)`), avec 8 `indbad:` chacun. Ni l'un ni
    l'autre n'est donc la cause ; le « pas de blocage » avec les deux sautés (run du 17/12, 4 426 trames, un seul run)
    n'est pas une preuve. Dans les deux runs, les 7 premiers `indbad:` ont `fi 0` et ne bloquent pas ; **le dernier a
    `fi` corrompu et précède le blocage** (`ic 0x4229a534 fi 0xbed24024` ; `ic 0xff000000 fi 0xff000000`). Les 8
    lignes `indw:` de chaque run ne nomment que `d0af38b78d71f25d` (texel buffer en écriture sur la plage).
    **Lecture du SPIR-V de `d0af38b7` (19/12, statique)** : c'est lui qui écrit les enregistrements de 5 mots
    (indices `5i` à `5i+4`) : mot 0 lu dans un texel buffer, mot 1 `Shl(…)` d'une valeur issue d'un `Phi` (index
    calculé, texel lu ou **relecture de l'image de stockage elle-même**), mot 2 lu dans un texel buffer, mots 3 et 4
    à 0. Cinq mots, c'est la forme d'un `VkDrawIndexedIndirectCommand` (`indexCount`, `instanceCount`, `firstIndex`,
    `baseVertex`, `firstInstance`). Et `e520a44d` comme `41339f48` font `atomicAdd(1)` sur le même type de texel buffer
    à l'indice `5i+1`, soit `instanceCount`. Lecture : `d0af38b7` initialise les arguments, les deux autres
    incrémentent `instanceCount`. Cela explique que sauter `d0af38b7` bloque plus tôt (rien ne remet les compteurs à
    zéro) et que sauter un seul des deux autres ne change rien (l'autre, ou un troisième, incrémente encore). **Non
    prouvé** : l'identité du mot 1 avec l'`instanceCount` du draw, et d'où vient la valeur aberrante. Pistes : la
    valeur initiale du mot 1 dépend d'une relecture de l'enregistrement lui-même ; un `fi` aberrant (mot 4, que
    `d0af38b7` met à 0) veut dire que l'enregistrement n'a pas été réécrit avant le draw ou l'a été après.
    **Prochain pas, du code** : relever les 5 mots de l'enregistrement du draw `b0bfec4a` avant `d0af38b7`, entre
    `d0af38b7` et les compteurs, et avant le draw (lecture GPU, comme `IND_READ`). Plus de test par saut de programme.
    **Vérifié dans les logs (19/12)** : l'adresse fautive est toujours la base du texel buffer de `d0af38b7` plus un
    multiple de 20 octets (`0xf21a31b28` = `0xf21a31b00` + 2 × 20 ; `0x…bdc` = + 11 × 20 ; `0xf2532312c` = + 15 × 20) :
    les arguments du draw sont bien ses enregistrements de 5 mots.
    **Build envoyé (19/12, Kiro)** : PR #150 (branche `diag/25-record-words`, `v0.6.20-28-g2d9e317`, run CI 50462867766,
    vérification syntaxique clang, pas lancé en jeu). Avec `ORBITALS_SHADOW_WATCH_CS=d0af38b78d71f25d`, les texel
    buffers de `d0af38b7` sont copiés avant et après chacun de ses dispatchs (indirects compris), et après tout autre
    dispatch compute qui les écrit (texel ou storage buffer) ; à chaque `indbad:`, des lignes `indcs:` donnent les
    5 mots de l'enregistrement dans chaque copie des deux dernières trames, dans l'ordre. Demandé à Samro (commentaire
    7863596917) : un run sans `SKIP_PROGRAMS`, `import`, avec `SHADOW_WATCH_CS`, `IND_READ=b0bfec4a`, `TRACE=perf`,
    `GPU_CRUMBS_DRAW=1`. Lecture attendue : la première copie où les mots deviennent absurdes nomme le dispatch
    fautif ; si même la copie juste après `d0af38b7` est propre et le draw lit du faux, l'écriture vient d'ailleurs
    (un draw, une copie, ou un ordre GPU non garanti entre les dispatchs).
    **Résultat `indcs:` (20/12, Samro, ZIP `20261219-225342`, `0.6.20-28-g2d9e317`, `import`, commentaire
    7880075369)** : un blocage, un seul `indbad:` (f5024, `0xf39871d04`). Enregistrement du draw dans les copies :
    `6 6 0 0 0` avant et après `d0af38b7` aux frames 5023 et 5024, puis **`6 ff000020 0 0 0` juste après `d0af38b7`
    au dispatch 2470** (f5024) : `d0af38b7` écrit lui-même l'`instanceCount` absurde. Les mots lus à la fin de la passe
    (`ic 0xa5eabcd4 fi 0x73ae9cd3`) viennent après le draw qui a perdu le périphérique : ne pas s'y fier.
    **SPIR-V de `d0af38b7` décompilé (spirv-cross)** : c'est le `DrawIndirectArgsGen` de Niagara. Pour chaque tâche de 5
    mots (texel buffer lié en 2/4) : `dest = t[0]`, `instanceCount = compteurs[t[1]]` (image `r32ui` liaison 6, le
    tampon des compteurs d'instances GPU ; ou une indirection liaison 3/5 si `t[4] & 1`), décalé de 1 si `t[4] & 2`,
    écrit avec `t[2]`, `t[3]`, 0, 0 dans les arguments (liaison 7) ; les invocations suivantes remettent à 0 les
    compteurs listés après les tâches. `d0af38b7` ne fait que recopier : **le compteur valait déjà `0xff000020`**.
    Correction de l'entrée du 19/12 : `e520a44d`/`41339f48` n'ajoutent pas au mot `5i+1` des arguments, ils font
    `atomicAdd` sur ce tampon des compteurs, comme toutes les simulations Niagara.
    **Le contrôle `cswatch` (déjà dans le runtime) l'a vu** : compteurs `[0xf397ea000, 0xf397ec000)`, case `0xb3` passée de
    0 à `0xff000020` entre la copie après `abb2ff6c199dd8fa` et la copie après `efffe9fb9ccaa380` (f5023), dans la même
    soumission. Écrivains compute de ce tampon dans la frame : `9e06e132` (x2), `5c2871db`, `abb2ff6c`, `efffe9fb`,
    `c7f08c8e` (x2), `4c96b100` (x2), `d0af38b7`. `efffe9fb` (simulation, 64 invocations par groupe) compte ses
    particules vivantes par un arbre de sommes en mémoire partagée puis un `imageAtomicAdd` du total (au plus 64) par
    groupe ; barrières `OpControlBarrier(Workgroup, Workgroup, 0x108)` correctes ; rien ne peut y ajouter
    `0xff000000`. Donc les bits hauts (`0xff000000`, comme `0xbf800000`, `0x3f800000`, `0xbe000000` = -1,0, 1,0, -0,125 :
    des flottants) sont entrés dans la case sans passer par un dispatch compute : écriture CPU (en `import` la mémoire
    est partagée, une écriture CPU arrive à tout moment), copie ou clear GPU (pas suivis par le ring `cswatch`), ou
    draw. Signature : un flottant écrit dans une case de compteur, puis le compte ajouté par-dessus.
    **Test suivant, sans nouveau build** (même exe, run 50462867766) : ajouter `ORBITALS_WRITE_WATCH=cs` (outil du
    26/11, `nvn2.c`) : les pages du tampon des compteurs passent en lecture seule à chaque présentation et chaque
    première écriture CPU par page et par frame donne une ligne `write watch: frame N write at ... from host rip`.
    Une ligne à la frame du basculement `cswatch` désigne le CPU (le rip donne la fonction du jeu) ; aucune ligne
    désigne une copie ou un clear GPU.
    **Envoyé à Samro le 20/12** (commentaire 7883526219) : ce test, avec `SHADOW_WATCH_CS`, `IND_READ`, `TRACE=perf`
    et `GPU_CRUMBS_DRAW` comme avant. En attente.
  - **Nettoyage de `orbitals-analysis` (16/12/2026, après la 0.6.20)** : 53 assets supprimés (3,6 Gio, toutes les
    captures et tous les diagnostics du 12 au 15/12 et les autres runs du 16/12) : leurs bugs sont corrigés et les
    entrées ci-dessous citent encore leurs identifiants, qui n'existent plus. Gardés (0,84 Gio) : `20261216-132145` et
    `20261216-142904` avec leurs diagnostics (tache du chapitre 6, avant correction), le diagnostic `20261216-202024`
    (run propre de la 0.6.20), `all-programs.7z`, `chapitre.7z`, et la branche `diagnostic-20261216-ch8-after`.
    `spirv.7z` n'était plus dans la release. Le workflow `migrate.yml` reste : l'accès GitHub de l'agent ne peut pas
    modifier les workflows ; à supprimer à la main.
  - **0.6.20 publiée le 16/12/2026** (tag `v0.6.20`, run 49905252816) : #132 `wait`, #138 `WB_UNSIZED=merge`, #139 forme
    à index de bloc, plus les mesures déjà sur `main`. Non incluses : #134 (`indw:`), #135 (`OQ_LARGE`), #137 (diag
    des bornes de profondeur). À surveiller : AMD (#25, forme à index non testée), coût de `wait` et de la fusion
    sur le 4790K, retour des défauts des chapitres 2, 6, 8 et 12.
  - **#133 corrigé par #139 (16/12 19:17, Pasty, RTX 5070 Ti, commentaire 7782738959)** : 30 fps au menu et en
    jeu (le plafond du jeu), environ 30 ms par trame, contre 22 au menu et 4 en jeu avant. Cause confirmée : la
    forme à drapeaux. Reste à vérifier : pas de régression AMD (#25).
  - **#133, cause probable et correction candidate (16/12, Kiro, non testée sur RTX 50)** : les 9 paires lentes
    (11 à 48 fois la RTX 4080) sont exactement les programmes en forme à drapeaux (`sm86/translate/flow_flags.py`) :
    34 à 255 phis booléens dans leur SPIR-V, au plus 16 dans les 58 autres paires mesurées (archive `spirv.7z` du
    14/12, `PASS_TIMING=draw` des deux cartes). Correction (branche `fix/flow-flags-index`) : les drapeaux émis comme un
    seul index de bloc `uint fcur` (un seul drapeau est vrai à la fois, donc même exécution), vérifié par `flow_sim` sur
    les deux formes ; tests et fuzz passent. `flow_check.py` sur le recensement pas lancé (pas de shaders du jeu ici).
    Il faut refaire le setup (seuls les programmes à drapeaux sont recompilés). À vérifier : menu de Pasty à plus de
    22 fps, et pas de régression AMD (#25, pour qui la forme à drapeaux avait remplacé le `switch (pc)`).
  - Issue #133 (Pasty6969, RTX 5070 Ti, pilote 621.47) : 4 fps en jeu, 24 dans le menu. Le GPU est le goulot
    (184-242 ms par trame en `mirror`, plus lent en `import`). `PASS_TIMING` : toutes les passes plein écran sont
    lentes de façon uniforme, menu compris (environ 2 ms par passe 1080p), le calcul et les copies ne coûtent
    presque rien. Hypothèse : GPU resté à basse fréquence. Demandé le 16/12 : « Performances maximales » dans le
    panneau NVIDIA et `nvidia-smi` pendant le jeu, puis l'ancien pilote. Les autres jeux Vulkan du joueur tournent
    normalement. **Fréquence écartée (16/12)** : « Performances maximales » déjà réglé, `nvidia-smi` donne 3105-3120
    MHz, P0, 87-100 % d'utilisation : le GPU travaille à plein. Types de mémoire, pool de textures (type 1),
    fonctions Vulkan et liaison GPL identiques à la RTX 4080 du mainteneur (pipelines optimisés bien remplacés).
    Écran 165 Hz. Demandé (commentaire 7779503179) : menu avec `ORBITALS_FEEDBACK=restart`, puis `ORBITALS_GPL=0`,
    puis `ORBITALS_VK_SUBGROUP_PIN=0`, et vérifier que Smooth Motion, RTX HDR et les overlays sont coupés.
    **Résultat (16/12 17:35)** : les trois essais donnent 22 fps (45 ms) au menu contre 24 avant, donc **aucun effet**
    (écartés : feedback, GPL, épinglage du subgroup). Pas d'ancien pilote (il faudrait tout réinstaller). Dans `l3.log`
    (`PASS_TIMING=1`, frame 2400) : 120 ms de GPU par trame, dont 107 ms dans 112 passes 1920x1080 (environ 0,96 ms
    chacune) et seulement 0,17 ms de calcul. Demandé ensuite : `ORBITALS_PASS_TIMING=draw` (les 40 paires de shaders
    les plus chères), à comparer au même run sur la RTX 4080 du mainteneur.
    **Trouvé (16/12, `PASS_TIMING=draw`, Pasty `l4` contre mainteneur `20261216-183852`)** : ce n'est pas uniforme.
    Quelques paires de shaders sont 30 à 70 fois plus lentes sur la 5070 Ti, et les autres vont aussi vite ou plus
    vite : `e5fe077c`/`93b54007` 74,8 ms contre 2,0 (en jeu), `3db7574f`/`d64e1b92` 29,7 contre 0,8 (menu, un seul
    draw plein écran), `3db7574f`/`e2d9a1f0` 19,4 contre 0,26, `3c4623c2`/`9442790a` 10,0 contre 0,35,
    `76e5a93b`/`675a6ab3` 5,2 contre 0,18 ; aussi `b2a46216`, `306d31e1`, `3c597925`. Total des paires : 107 ms
    contre 5. Le pilote RTX 50 compile donc mal certains shaders traduits. `93b54007` et `e2d9a1f0` sont les deux
    programmes dont la poignée de texture passe par un ULOP3 gardé (refusés jusqu'au 25/11). Hypothèses à vérifier
    sur leur GLSL : `precise` sur tous les registres, boucles `do … while (g && ++loops < LOOP_CAP)`, branches de
    choix de texture (Alternatives), `subgroupShuffle`. GLSL demandé au mainteneur (`spirv\` du jeu, release privée).
    **Validation hors jeu de #139 par Codex** : les cinq programmes du commentaire passent de la forme à drapeaux
    à l'indice, compilent avec glslc et passent `spirv-val` Vulkan 1.3. Les cinq tests `test_flow_flags.py` passent.
    La clé de `d64e1b92` correspond directement au SPIR-V de base. Les quatre autres clés mesurées sont des
    variantes à images entières créées par le runtime (`gfx_shader.c`). La validation portait sur leur SPIR-V
    de base. Mesurer d'abord `3db7574f/d64e1b92` au menu sur la 5070 Ti, à rendu identique. Vérifier ensuite une
    scène et le cas AMD #25.
    [PR #139](https://github.com/sinedgiveaways/Orbitals-Together/pull/139).
  - **Chapitre 6, tache sombre de la vue de droite, toujours là avec `WB_MIRROR=wait`** (mainteneur, RTX 4080,
    session `20261216-132145`, asset 890391858) : un quadrilatère sombre à bords droits sur la paroi de glace
    derrière la rambarde et au sol, qui apparaît ou disparaît selon l'angle de la caméra (captures 1 et 5 : tache ;
    2 et 4 : rien ; l'ombre ronde sous le joueur qui saute n'est pas en cause). Ce n'est donc pas le trou que corrige `wait` (voir plus bas pour le miroir), et pas le
    draw `f20a4a93…` (absent des dumps 1-3). Dump-1 : la scène éclairée 0xf65a00000 est propre au début des lumières
    (passe 0191), la tache est là au composite 0253 (fs `733f577246584487`). **Indice : `stats.txt` des dumps 1 et 2,
    les 10 volumes de lumière (fs `8bb6806bdab876c7`) dessinés avec le test de profondeur (GEQUAL) ont 0 fragment
    alors que leurs triangles passent le clipping ; ceux dessinés caméra dedans (test coupé) couvrent toute la vue.**
    Une lumière « caméra dehors » n'éclaire donc jamais : quand l'angle fait passer la caméra hors d'un volume, sa
    zone s'éteint. Suspect principal : le test de bornes de profondeur (`SetDepthBounds`, appliqué depuis c2495b0,
    0.6.10) ; aussi possibles : stencil, culling. #137 (sur #132) ajoute ces états à `passes.txt` et
    `ORBITALS_DEPTH_BOUNDS=0/ab`. Test demandé : `ORBITALS_DEPTH_BOUNDS=ab` + `ORBITALS_AB=5` là où la tache
    apparaît (elle doit clignoter si c'est ça), puis Maj+F9 tache visible.
    **Run du 16/12 14:05** (`20261216-140559`, assets 890550829 et vidéo 890551979) : lancé avec l'exe de #132, pas
    celui de #137 (aucune ligne `raster:`, pas de `DEPTH_BOUNDS` dans le journal, `DUMP_DRAWS=f20a4a93…` toujours
    dans l'environnement). La vidéo montre bien la tache (secondes 17 et 40-41 : zone sombre à bords droits, dont
    une diagonale, sur la paroi de glace au-dessus du joueur de droite). **L'indice des 0 fragments ne tient pas** :
    dans ces deux dumps, les 51 passes de lumière testées en profondeur ont toutes des fragments. Les bornes de
    profondeur restent à tester (`ab`), mais sans indice qui les désigne. Les bords diagonaux suivent le monde, pas
    l'écran : un volume de lumière, un cône ou la limite d'une carte d'ombre, pas des tuiles d'écran.
    **Run du 16/12 14:29** (`20261216-142904`, assets 890658030 et 891113057) : exe de #137 (lignes `raster:`
    présentes), `wait` actif, `ORBITALS_AB=5`, mais **`ORBITALS_DEPTH_BOUNDS` absent de l'environnement** et
    `DUMP_DRAWS=f20a4a93…` encore là. Le « rien ne clignote » du mainteneur ne disculpe donc pas les bornes de
    profondeur : le test `ab` n'a pas tourné. À refaire en vérifiant la ligne `sys:   ORBITALS_DEPTH_BOUNDS=ab`.
  - **Correction candidate de la tache du chapitre 6 (17/12, Kiro, non testée en jeu)** : `ORBITALS_WB_UNSIZED`
    passe de `vram` à `merge` par défaut (branche `fix/wb-unsized-merge`, sur #132). Raisonnement : le bug est absent
    en `import`, donc il vient du miroir ; `wait` ne couvre que les recopies fusionnées, or les écritures des shaders
    dans un storage buffer de taille inconnue restaient seulement en VRAM. Dès que le CPU écrit dans la même page de
    4 Kio, la synchro suivante remonte la page entière depuis la mémoire du jeu, qui n'a jamais reçu les octets du GPU,
    et les efface : intermittent selon ce que le CPU écrit. L'échec de `merge` du 17/11 (perte du périphérique) venait
    de la fusion dans un compute shader, supprimée depuis. Test : jeu normal au chapitre 6 sans variable ; si la tache
    revient, la piste est fausse. Coût à mesurer sur le 4790K avec `ORBITALS_WB_UNSIZED=ab`.
    **Premier retour (17/12, mainteneur, RTX 4080, build 49842433239)** : « aucun problème » (ni tache ni plantage,
    durée non précisée, pas de diag). Encourageant mais pas une preuve : le bug est intermittent et une session
    du 16/12 sans correction n'avait rien montré non plus. À confirmer sur plusieurs sessions et aux chapitres 2,
    8 et 12.
    **Chapitre 2, 16/12 19:58 (`20261216-195830`)** : traînées encore là, mais avec le paquet de #139 (`1a00149`,
    sur `main`) : `WB_MIRROR` à `after` et `WB_UNSIZED` à `vram` dans le journal, donc sans `wait` ni #138.
    Attendu, ne dit rien sur #138. Paquet combiné #132 + #138 + #139 : branche `test/combined-0620`, run
    49879968958 ; à tester aux chapitres 2, 6, 8 et 12.
    **Résultat (16/12 20:14, mainteneur, RTX 4080, `20261216-201421`)** : « tout est ok », aucun défaut vu. Journal :
    `0.6.19-105-gf8a0ed7`, `wait` actif, `WB_UNSIZED` fusionné, aucune variable, 9 321 trames sans erreur. Coût :
    les fusions comparent environ 4,35 Gio par ligne de résumé contre 0,51 avec `vram` (run m11), sur le thread de
    complétion ; intervalle moyen 18,2 ms (m11 : 23,7 ms, scène différente). À mesurer sur le 4790K avec
    `ORBITALS_WB_UNSIZED=ab` avant d'en juger.
  - **Un seul bug visuel, selon le mainteneur (14/12) ; absent en `memory = import`** : les traînées du chapitre 8 (vue du canonnier), le ciel
    orange par moments et la tache claire au plafond du chapitre 12 sont la même chose. Le traiter comme un seul
    problème et ne plus chercher trois causes. Indices déjà réunis : tous dans des effets ou un éclairage calculés par
    le GPU d'une frame à l'autre et intermittents ; le ciel orange disparaissait avec `ORBITALS_OCCLUSION=visible`
    (08/12) ; la tache vient d'une carte d'ombre qu'aucune passe de la frame n'écrit (10/12) ; l'éclair est un ruban
    Niagara dont le nombre d'instances (indirect, 0 ou 1) vient des computes du jeu (14/12). Piste commune à vérifier :
    une donnée écrite par le GPU (résultat d'occlusion, arguments indirects, carte gardée d'une frame) lue avec
    une frame d'écart ou pas lue du tout. Test en cours : Maj+F9 avec `ORBITALS_DUMP_DRAWS=b50455be21b1ac53` quand la
    barre orange est visible. Entrées : « 4790K : mesurer le parallélisme du replay », « chapitre 12, tache claire »,
    « 0.6.17 : pipelines propres, anneau d'occlusion ».
    **Le bug du chapitre 2 est revenu et en fait partie** (mainteneur, 14/12). Son historique est dans
    `pmocer-latibro` (archivé), `docs/roadmap.md` lignes ~984-1070, mission « Fouiller le vaisseau abandonné », 29/11 :
    (1) vue jaune = ruban Niagara dessiné avec 17-21 instances au lieu de 5, compteur écrit par **les mêmes computes
    Niagara** que l'éclair du chapitre 8 (`b39f63cc7848e8c3`, `d4f5b812a628580e`, `35b5178ef8970121`) et vu au même
    composite (fs `dc8d901c8e29b86e`, tampon `tex3802`) ; cause : REDUX/MATCH des voies sorties, corrigé dans
    `sm86/translate/glsl/thread.py` (toujours en place). (2) traînées multicolores = données de particules Niagara GPU
    abîmées ; **disparues avec `memory = import`**, cause : les recopies fusionnées du miroir VRAM que le write watch
    prenait pour des écritures CPU, corrigé par `vk_mem_host_wb_begin`/`_end` puis `_end_check` (`vk_mem_gen.c`,
    toujours en place). Les deux PC du mainteneur sont en `mirror`. Test suivant : quelques parties du chapitre 8
    (ou 2) avec `ORBITALS_MEMORY=import` ; si plus jamais de traînée, un nouveau trou dans la synchronisation du
    miroir ; puis `ORBITALS_WB_CONFLICT=1` pour le situer.
    **Résultat (14/12, mainteneur, RTX 4080)** : aucun problème avec `ORBITALS_MEMORY=import` (nombre de parties non
    précisé, pas de diagnostic envoyé). Le mode `mirror` est donc le suspect principal, comme le 29/11. Prochain run, en
    `mirror` (défaut) : `ORBITALS_WB_CONFLICT=1` et `ORBITALS_MIRROR_RACE=1` (mesures seules, ne changent rien) avec
    les deux `DUMP_DRAWS`, Maj+F9 quand la traînée est visible ; croiser les adresses `wbconf:` et les pages de la
    course avec les buffers du draw fautif (texel buffer de particules, arguments indirects à `0xfd7720000`).
    **Run du 15/12** (`20261215-021250`, diagnostic `-021504`, `mirror`, `WB_CONFLICT=1`, sans `MIRROR_RACE`) :
    défaut sous une autre forme, un aplat beige sur la moitié gauche de la vue du canonnier (x 960-1440). Il sort
    du même composite des translucides (passe 0553, fs `dc8d901c8e29b86e`), la scène lue (0xf30f90000, passe 0551)
    est propre : il est dans le tampon translucide `tex3802` (0xf45f20000), écrit par les passes 0500-0513 ; la vue
    canonnier y commence en 0507 par vs `8fceb862e0896b0a` fs `7b3dba4c53bf962f`. Le fs `b50455be…` n'était pas
    dessiné cette frame, d'où aucune image par draw. 79 lignes `wbconf:` (f1192-1965), toutes sur des buffers de
    texels écrits par des simulations Niagara GPU (`imageStore`), dont `8565c0bec0a2b25c`, déjà en cause le 29/11 ;
    le GPU l'emporte à chaque fois. Le CPU ne devrait pas écrire ces buffers : soit une recopie GPU prise pour une
    écriture CPU (le trou du 29/11 sous une autre voie), soit une vraie écriture du jeu. Pas prouvé que ce soit la
    cause de l'aplat. Prochain Maj+F9 : `ORBITALS_DUMP_DRAWS=7b3dba4c53bf962f` (le premier draw du tampon, chaque
    frame) et `ORBITALS_MIRROR_RACE=1` en plus de `WB_CONFLICT=1`.
    **Run du 15/12 suivant** (`20261215-022550`, diagnostic `-022952`, `DUMP_DRAWS=7b3dba4c53bf962f`, `WB_CONFLICT=1`,
    `MIRROR_RACE` absent du log) : écran rouge sur les deux vues (f3650). 188 images par draw : le rouge entre au
    draw 068 (passe 0571, vue canonnier), **vs `c7b43b7f3893e0b5` fs `f620a9ab984a4550`, sprites Niagara, 6 indices
    et 18 instances : exactement le draw des traînées du 29/11** (chapitre 2). Son texel buffer de particules
    (0xfe9ed3000, 3 072 flottants) est écrit dans la frame par les simulations Niagara GPU `8565c0bec0a2b25c` (passe
    0066) et `7be4efdf1fd1cd3a` (0067), les deux nommées le 29/11. La copie GPU et la guest memory de ce buffer
    diffèrent (composantes 0, 21, 35, 38, 39) ; les composantes 6, 7 (5,5e5, 1,4e5) et 11 (18) sont les mêmes dans
    les 20 draws de cette paire, propres ou non, donc constantes de l'émetteur. Une seule ligne `wbconf:` sur cette
    plage (f2400). À faire : rejouer hors ligne le VS `c7b43b7f…` sur les buffers du draw 068 (et d'un draw voisin
    propre) pour trouver l'instance qui couvre l'écran et la composante qui la rend géante ; refaire un run avec
    `ORBITALS_MIRROR_RACE=1` réellement actif.
    **Run du 15/12, build `main` 49440354637** (`20261215-025135`, `WB_CONFLICT=1`, `MIRROR_RACE=1` actif,
    `DUMP_DRAWS=7b3dba4c53bf962f`) : capture 2 (f7623), trait horizontal dans la vue canonnier. Il entre au
    **draw 054 (passe 0514) : vs `101430ed9fb995b5` fs `f795832066cde777`**, sprites Niagara indexés indirects,
    6 indices et 200 instances ; c'est la paire « 172 / 72 » des traînées du 29/11. Texel buffer de particules
    `0x10270e4800`, 12 288 flottants, 48 composantes de 256. Le même draw propre (capture 1, draw 182, buffer
    `0xfe3a11f00`, 128 par composante) a les composantes 6-8, 20, 32-33 et 40-41 à 0. Dans le draw 054 elles
    contiennent des octets sans rapport (±1e38, 1e9), dans la copie GPU comme en guest memory. Les autres
    composantes (positions 26-31 vers -7e5, couleurs, tailles) sont saines. C'est la signature du 29/11 (paires de
    composantes nulles chez les émetteurs propres, déchets chez les autres). **Ce buffer a une ligne `wbconf:` à
    f6601 : `0x10270e4800+0xc000`, 10 698 octets changés à la fois par le GPU et par le CPU, le GPU l'emporte**,
    puis 45 octets à f6603. Le bloc de log juste avant (ligne 6069) compte 280 pages miroir retenues pour une
    recopie fusionnée à venir (`ORBITALS_WB_MIRROR`, défaut « uploaded after it »), dont 51 encore en attente.
    Selon les intervalles, la course du prologue compte de 0 à 168 pages que la copie GPU a prises plus récentes
    qu'à la synchro. Hypothèse : à f6601 le jeu initialise l'émetteur (il met ces composantes à 0). La page est
    retenue (`mdef`, `vk_mem_mirror.c`), donc la simulation Niagara GPU de cette soumission lit l'ancien contenu du
    miroir, le réécrit, et la fusion garde les octets du GPU par-dessus les zéros du CPU. Les déchets passent
    ensuite de frame en frame. En `import`, le GPU lit la guest memory et voit les zéros, d'où l'absence du bug.
    Test suivant (une variable) : `ORBITALS_WB_MIRROR=wait` (la partie attend la recopie au lieu de retenir la page,
    attente de 7-14 ms par frame mesurée avec `e8c5d9b`, commentaire de `wb_mirror_wait`), mêmes réglages de diagnostic. Plus de trait ni de
    traînée et plus de grosse ligne `wbconf:` : le trou est la page retenue. Le correctif est alors à faire dans la
    retenue elle-même, sans désactiver le mode miroir.
    **Résultat (15/12, mainteneur, RTX 4080, run `20261215-040025`, diagnostic `-041248`)** : avec
    `ORBITALS_WB_MIRROR=wait`, plus de trait ni de traînée. Le jeu est resté à son plafond de 30 fps (fenêtres de 60
    frames à 33,3 ms, 27 sur 993 au-dessus de 34 ms). Il reste 1 047 lignes `wbconf:` (87 de plus de 1 000 octets) :
    les conflits eux-mêmes ne sont donc pas le défaut. Le défaut venait des parts qui lisaient la page retenue sans les
    octets du CPU. `MIRROR_RACE` n'était pas actif dans ce run. **PR #132** : `wait` devient le défaut, `after` garde
    l'ancien comportement, `ab` attend dans les blocs B. À faire avant publication : un A/B dans un run sur le
    4790K (`ORBITALS_AB=30`, `ORBITALS_WB_MIRROR=ab`, `tools/run/ab.py`), parce que `e8c5d9b` mesurait 44 contre
    33 fps sans le submit catchup. Il faut aussi un essai sur l'AMD (#25) et quelques parties des chapitres 2, 8 et 12
    pour vérifier que le ciel orange et la tache du plafond disparaissent aussi.
    **A/B sur le 4790K (15/12, run `20261215-042647`, diagnostic `-044441`, RTX 2060 Super, `replay_par = 1` à
    2 threads dans `orbitals.ini`, `ORBITALS_AB=30`, `WB_MIRROR=ab`, chapitre 6 puis 4 puis 8)** : `tools/run/ab.py`
    donne A (`after`) 73,23 ms par frame (médiane 57,92) et B (`wait`) 86,81 ms (médiane 74,47), soit **+13,57 ms
    (+18,5 %)**. Replay +6,25 ms, GPU +3,74 ms. `wait` est trop cher pour devenir le défaut : ne pas fusionner #132 tel
    quel. Il faut un correctif qui donne au GPU les octets du CPU sans attendre la recopie.
    Même run, chapitre 8 chargé par F1 depuis le chapitre 4 (`Checkpoint_ShipGraveyard_FromSettlement`, DebugLoad,
    « Fouiller le vaisseau abandonné ») : pas de cinématique, pas de décor, vaisseaux gris sans texture (captures 1 et
    2, f11455 et f11814). Rien d'anormal dans le log autour du chargement. Pas encore établi si c'est lié à
    `WB_MIRROR`, au chargement F1 de ce point de passage ou à `replay_par`.
    Réponses du mainteneur (15/12) : jamais vu avant ; avec le même exe **sans** les variables, le chapitre 8 se
    charge bien. Le défaut vient donc des réglages de test, le plus probablement de `WB_MIRROR=ab`, qui change de
    mode toutes les 30 s pendant le chargement (une page retenue en A peut être reprise en B). `ab` n'est qu'un mode de
    mesure ; ne pas l'utiliser pendant un chargement de chapitre.
    Correctif proposé à la place de `wait` : dans le prologue de la partie suivante, une petite passe compute GPU
    écrit dans le miroir, pour chaque page retenue, les octets de guest memory qui diffèrent de la base de la recopie
    en attente (G != B), seulement là où le miroir est encore à cette base (M == B, le GPU n'y a rien écrit). Le GPU
    voit ainsi les octets du CPU sans aller-retour vers le CPU, et les arguments indirects calculés par le GPU (le
    blocage du 02/12) restent intacts. Cela demande de garder le tampon de base de la recopie vivant jusqu'à la fence
    de la partie suivante. Pour une page avec plusieurs recopies en attente, on garde `wait` pour cette page seulement.
- **FPS sur le vieux PC (i7-4790K + RTX 2060 Super) : travail arrêté (mainteneur, 16/12).** Trop de temps passé pour
  des gains de 2-3 %. Ne pas relancer d'optimisation pour ce PC sans demande du mainteneur. **Étendu le 16/12 (mainteneur) :
  plus aucun test sur ce PC, ni mesure, ni A/B, ni run de validation, car les 30 fps n'y seront jamais atteints. Les
  « à mesurer sur le 4790K » plus bas sont abandonnés ; ne pas en demander de nouveaux.** Bilan : 12-13 fps au
  chapitre 6, 14-20 fps ailleurs ; plafond mesuré sans aucun dessin (`SKIP_DRAWS`) 28,6-34,2 ms par trame, donc le
  jeu seul prend déjà presque tout le budget de 33 ms. Restent en options, désactivées : `OQ_LARGE` (PR #135, gain
  seulement quand la réserve sature), `PAR_KEEP_RT` et `PAR_EARLY` (+2,6-2,8 %), `WB_GPU` (pas plus rapide que
  `wait`), `WB_BITS`, `WB_SIMD`, `WB_SPLIT`, `OQ_BATCH`, `PIPE_RECENT`, `COMP_PRIO`. Détails dans les entrées du 15
  et 16/12 plus bas.
- **Linux : pas une cible (mainteneur, 16/12).** Seuls des builds Windows sont publiés et Linux n'a jamais été testé ;
  ne pas proposer de test ni de travail Linux, ni le citer en « non testé ». Linux reste l'hôte de compilation de la CI.
- **Rapport RecompLauncher 216824 (19/12, 0.6.20, i5-9600K 6 cœurs sans HT, RTX 4060, pilote 621.24, `mirror`,
  RomFS sur `E:`)** : « pas de ZL/ZR pour le joueur navigateur » et « la version d'avant tournait à pleine vitesse ».
  *ZL/ZR navigateur* (`runtime/stream/stream_win.c`, page) : la manette les a (LT/RT = boutons 6/7 en mapping
  `standard` seulement ; une manette exposée en mapping non standard, triggers en axes, ne les envoie pas), le clavier
  aussi (touches 1 et 3, bits 256 et 512) mais l'aide de la page et `docs/remote-play.md` ne le disent pas ; **les
  commandes tactiles n'ont ni ZL ni ZR** (X, Y, A, B, L, R, -, + seulement). **Corrigé (19/12, branche
  `feat/browser-touch-zl-zr`)** : boutons tactiles ZL/ZR (bits 8 et 9) sous L et R, « 1/3 = ZL/ZR » dans l'aide de la
  page, `docs/remote-play.md` et les deux README. Pas encore testé sur un téléphone. **Manette en mapping non standard
  (gâchettes en axes, Firefox et certaines manettes DirectInput ou Linux) aussi corrigée** : un axe qui vaut moins de
  -0,5 au premier échantillon est une gâchette (repos à -1, un stick est à 0) ; les deux premiers sont ZL et ZR,
  pressés au-delà de -0,5 (un quart de course), et les sticks prennent les quatre premiers autres axes (avant, un
  trigger en axe 3 pouvait bloquer la caméra). Vérifié par un banc Node sur le code extrait de la page (pad standard,
  DualShock 4 non standard de Firefox, pad non standard sans gâchette en axe). Limite : un navigateur qui donne 0
  aux axes avant le premier mouvement fait prendre la gâchette pour un stick. **Stick droit tactile (caméra) ajouté
  (19/12)** : il manquait aussi ; un second stick à gauche des boutons A/B/X/Y (au-dessus en portrait), même code que
  le gauche. Vérifié dans Chromium sans interface à 844x390 et 390x844 : glisser le stick droit donne rx/ry (23169,
  23169 en haut à droite), le gauche lx, relâcher remet à 0 ; aucun chevauchement.
  **Testé par le mainteneur le 19/12 : tout fonctionne** (ZL/ZR tactiles, manette non standard, stick droit) ;
  PR #153 fusionnée. *Vitesse* : le log ne couvre que les logos, le menu titre et
  le menu F1 (pas de partie) ; 29,2 fps de moyenne sur 60 s pour un plafond de 30, donc pleine vitesse dans ce qu'il
  montre. La génération d'images a été activée pendant la session (F1, 4x puis 2x, présentation passée en `fifo`).
  Le disque ne joue que sur les chargements. Suspects si la partie est plus lente qu'en 0.6.19 : `WB_MIRROR=wait`
  (+13,6 ms par trame mesurés sur un 4790K) et `WB_UNSIZED=merge` (ici 48 Mio comparés par trame au menu,
  57 748 Mio sur 1 200 trames ; coût jamais mesuré sur un CPU lent). Test possible chez le joueur : un A/B dans un run
  en partie (`ORBITALS_AB=30`, `ORBITALS_WB_MIRROR=ab`, puis `ORBITALS_WB_UNSIZED=ab`).
  **Issue #156 (21/12, boxiiekick, sans doute le même joueur : `E:\orbitals-together`, i5-9600K)** : 14-16 fps et son
  en retard dans les cinématiques ; il écrit « RTX 4090 » alors que le log du rapport 216824 montre une RTX 4060
  (question posée). Son essai de l'A/B a échoué sur une erreur PowerShell : les deux lignes collées sur une seule, sans
  `;` avant `.\orbitals-together.exe`. Réponse (commentaire 7905842362) : une ligne par run avec `;`, frame
  generation coupée, envoyer `orbitals.log` et `orbitals.1.log`. En attente. Leçon : donner les commandes PowerShell
  sur une seule ligne avec `;`, prêtes à coller.
- **Autres bugs ouverts** : aucun hors #25 et #133. Polygones noirs en coop : **plus revus en 0.6.19** (mainteneur,
  16/12), considérés corrigés par le retour à `SUBMIT_CATCHUP=rec`. Ultrawide (#38) clos le 14/12 : en place
  depuis 0.6.16 (`ultrawide = 1`), confirmé en 21:9 ; la branche `feat/ultrawide-experiment` (première tentative,
  dépassée) est supprimée. Le ciel orange et la tache du chapitre 12 font partie du bug visuel ci-dessus ; les branches
  `diag/occlusion-flicker` et `diag/full-capture` servent à ce bug. Le gel après F1 > Niveau est clos (14/12).
- **Branches gardées hors de `main`** : `diag/occlusion-flicker`, `diag/full-capture`, `feat/native-oodle` (code cité par la roadmap) et
  `feat/skip-programs-dispatches` (`SKIP_PROGRAMS` pour les dispatches, jamais proposé). Les autres ont été
  supprimées le 14/12 : fusionnées, fermées sans fusion, ou écartées dans cette mémoire.
- **Données** : diagnostics et captures sur la release `analysis-data` du dépôt privé
  `sinedgiveaways/orbitals-analysis` ([workflow](workflow.md#exchanging-data)). `pmocer-latibro` est archivé (lecture seule).
  Le fork public `sinedgiveaways/tool` a été supprimé par le mainteneur (16/12, l'API répond 404).
- **Vérifications** : `uv run tools/docs/check.py` passe de nouveau (14/12). Le hook de commit
  (`tools/git/pre-commit`) n'a donc plus de raison d'être contourné.

### 22/12/2026 — patch complet du build LAN validé

Reconstruction des modifications exactes du build `0.6.20-lan-platform-test` : patch applet original conservé et suppression de l'unique override de service en ligne. Base `5a4e9f702216113e92b3043424718b41a6d54954`. Copier le diff dans un fichier `.patch`, puis vérifier `git apply --check` avant application sur cette base (vérifié hors jeu le 22/12). Si la branche a avancé, comparer les trois fichiers avant intégration. Le libellé de version de test était un override de build, sans changement du code de version ni de l'ABI.

```diff
--- a/runtime/sdk/ov/ov_input.c
+++ b/runtime/sdk/ov/ov_input.c
@@ -18,6 +18,7 @@
 #include "host.h"
 #include "input.h"
 #include "ov.h"
+#include "ov_lansession.h"
 #include "platform/platform.h"
 #include "steam_rpt.h"
 #include "ui/menu/menu.h"
@@ -207,6 +208,9 @@
     const int8_t *arg = arg_p(c, 1);
     if (!arg) rt_fatal("nn::hid::ShowControllerSupport: null arg");
     int lo = arg[0] < 1 ? 1 : arg[0], hi = arg[1] < 1 || arg[1] > INPUT_MAX_PLAYERS ? INPUT_MAX_PLAYERS : arg[1];
+    // The other LAN player is a separate Unreal process, not a local controller.
+    int lan = ov_lansession_local() != NULL;
+    if (lan) lo = hi = 1;
     uint32_t mask = input_player_mask();
     int have = 0;
     while (have < hi && (mask >> have & 1)) have++;   // players 1..have, without a gap
@@ -220,7 +224,7 @@
     // Remote Play Together (steam/steam_rpt.h): picking local multiplayer opens the Steam invite list. It does not wait
     // here for the guests: the game thread blocked in the applet would present no frame, so neither the overlay nor
     // the guests' stream would move; the player picks the mode again once the friends' controllers are in.
-    if (steam_rpt_multiplayer(lo, have)) {
+    if (!lan && steam_rpt_multiplayer(lo, have)) {
     } else if (!players) {   // the game goes back to its title without a word (#106, #160): say why on screen
         char text[256];
         snprintf(text, sizeof text, menu_text(UI_NOTICE_PADS_MISSING), lo, have);
--- a/runtime/stream/stream_win.c
+++ b/runtime/stream/stream_win.c
@@ -29,6 +29,7 @@
 #include "cfg.h"
 #include "host.h"
 #include "input.h"
+#include "ov_lansession.h"
 #include "platform/platform.h"
 #include "stream/stream.h"
 #include "ui/menu/menu.h"
@@ -793,6 +794,8 @@
 }
 
 int webplay_start(void) {
+    // LAN peers bring their own local inputs; browser player 2 belongs to split-screen.
+    if (ov_lansession_local()) return 0;
     plat_mutex_lock(&g_lock);
     int s = g_state;
     char link[256];
@@ -840,7 +843,7 @@
     webplay_start();
 }
 
-int webplay_available(void) { return 1; }
+int webplay_available(void) { return !ov_lansession_local(); }
 int webplay_state(void) { return g_state; }
 int webplay_clients(void) { return g_running && C.active ? 1 : 0; }
 
--- a/runtime/sdk/ov/ov_lansession.c
+++ b/runtime/sdk/ov/ov_lansession.c
@@ -119,7 +119,7 @@
             "+NetDriverDefinitions=(DefName=\"BeaconNetDriver\",DriverClassName=\"/Script/OnlineSubsystemUtils.IpNetDriver\","
             "DriverClassNameFallback=\"/Script/OnlineSubsystemUtils.IpNetDriver\")\n";
         length = snprintf(text, capacity,
-                          "%.*s\n[OnlineSubsystem]\nDefaultPlatformService=Null\n"
+                          "%.*s\n"
                           "[/Script/Engine.Engine]\n%s[/Script/Engine.GameEngine]\n%s"
                           "[/Script/OnlineSubsystemUtils.IpNetDriver]\n"
                           "NetConnectionClassName=/Script/OnlineSubsystemUtils.IpConnection\nMaxPortCountToTry=0\n"
```

### 22/12/2026 — durcissement proposé du hook TSR

Base : `render_scale.c` blob `31bb541b24c73b4b0f201462f474e2d36ec90b66`, branche `feat/render-scale`. Vérifier l'état actuel avant intégration.

```diff
--- a/runtime/core/boot/render_scale.c
+++ b/runtime/core/boot/render_scale.c
@@ -21,6 +21,7 @@
 
 #include "cfg.h"
 #include "host.h"
+#include "platform/platform.h"
 
 #define PRINTF_FN 0x7000066280ull   // main+0x66280: FString::Printf, result in *x8, format x0, value d0
 #define LOG_CALLS 16
@@ -42,8 +43,9 @@
 static int wanted(void) {
     const char *v = cfg_value("ORBITALS_RENDER_SCALE");
     if (!v || !strcmp(v, "stock")) return 0;
-    int p = atoi(v);
-    return p >= 25 && p <= 100 ? p : 0;
+    char *end;
+    long p = strtol(v, &end, 10);
+    return end != v && !*end && p >= 25 && p <= 100 ? (int)p : 0;
 }
 
 void render_scale_percent(Cpu *c) {
@@ -53,13 +55,20 @@
     int pct = wanted();
     if (n <= LOG_CALLS) {
         // this (x20) is the setting: its table of percentages per level, to name the level the game applied
-        uint64_t self = c->x[20], table = self ? LD64(self + 8) : 0;
-        int32_t count = self ? (int32_t)LD32(self + 0x10) : 0;
+        uint64_t self = c->x[20], table = 0;
+        int32_t count = 0;
+        if (!self || self > UINT64_MAX - 0x14 ||
+            !plat_mem_read(self + 8, &table, sizeof table) ||
+            !plat_mem_read(self + 0x10, &count, sizeof count))
+            table = 0, count = 0;
         char list[128] = "";
         int level = -1;
         size_t k = 0;
         for (int32_t i = 0; table && i < count && i < 8; i++) {
-            uint32_t bits = LD32(table + 4 * (uint64_t)i);
+            uint32_t bits;
+            uint64_t offset = 4 * (uint64_t)i;
+            if (table > UINT64_MAX - offset - sizeof bits ||
+                !plat_mem_read(table + offset, &bits, sizeof bits)) break;
             float f;
             memcpy(&f, &bits, sizeof f);
             if ((double)f == game && level < 0) level = i;
```

### 22/12/2026 — candidat résolution secondaire et déduplication RomFS

Base `main`, blob `runtime/sdk/fs/romfs.c` `c12264512280f53bfe1c46fcfcdcf4e5b7ccde93`. Prototype testé hors jeu ; vérifier la branche avant application. Le réglage est lu depuis l'environnement dans ce diff minimal, reprendre la ligne de menu existante de #172 à l'intégration sans garder son hook TSR.

```diff
--- a/runtime/sdk/fs/romfs.c
+++ b/runtime/sdk/fs/romfs.c
@@ -308,6 +308,7 @@
             free(list[kept - 1]->path);
             free(list[kept - 1]->name);
             free(list[kept - 1]->text);
+            list[kept - 1]->name = NULL;   // remove the losing entry after numbering
             list[kept - 1] = list[k];
         } else {
             list[kept++] = list[k];
@@ -321,6 +322,10 @@
         added[k] = list[k]->name;
     }
     free(list);
+    size_t live = 0;
+    for (size_t k = 0; k < noverlay; k++)
+        if (overlays[k].name) overlays[live++] = overlays[k];
+    noverlay = live;
     rt_log("RomFS overlay: %zu files added to the RomFS", nadded);
 }
 
@@ -411,6 +416,110 @@
     rt_log("lan: RomFS session overlay ready for %s", name);
 }
 
+/* Experimental pure INI overlay; no actual Unreal code included.
+   Caller skips this helper when scale==0 (stock). */
+static unsigned scale_ascii_lower(unsigned c){return c>='A'&&c<='Z'?c+('a'-'A'):c;}
+static int scale_eq(const char *p,size_t n,const char *q){
+    if(n!=strlen(q))return 0;
+    for(size_t i=0;i<n;i++)if(scale_ascii_lower((unsigned char)p[i])!=scale_ascii_lower((unsigned char)q[i]))return 0;
+    return 1;
+}
+static void scale_trim(const char **p,size_t *n){
+    while(*n&&(**p==' '||**p=='\t'))++*p,--*n;
+    while(*n&&((*p)[*n-1]==' '||(*p)[*n-1]=='\t'||(*p)[*n-1]=='\r'||(*p)[*n-1]=='\n'))--*n;
+}
+static int scale_section(const char *p,size_t n){
+    scale_trim(&p,&n);if(!n||p[0]!='[')return -1;
+    const char *q=memchr(p,']',n);if(!q)return -1;
+    if(scale_eq(p+1,(size_t)(q-p-1),"SystemSettings"))return 1;
+    if(scale_eq(p+1,(size_t)(q-p-1),"ConsoleVariables"))return 2;
+    return 0;
+}
+static int scale_target(const char *p,size_t n){
+    const char *q=memchr(p,'=',n);if(!q)return 0;size_t len=(size_t)(q-p);scale_trim(&p,&len);
+    return scale_eq(p,len,"r.SecondaryScreenPercentage.GameViewport");
+}
+static char *render_scale_ini(const uint8_t *input,size_t size,int scale){
+    if(!input&&size)return NULL;
+    if(scale!=0&&scale!=50&&scale!=67&&scale!=75&&scale!=100)return NULL;
+    if(size>65536||(size&&memchr(input,0,size)))return NULL;
+    const char *text=input?(const char*)input:"";
+    char *out=malloc(size+160);if(!out)return NULL;
+    if(scale==0){memcpy(out,text,size);out[size]=0;return out;}
+    size_t bom=size>=3&&!memcmp(text,"\xef\xbb\xbf",3)?3:0;
+    size_t last=SIZE_MAX;
+    for(size_t i=bom;i<size;){
+        size_t end=i;while(end<size&&text[end]!='\n')end++;if(end<size)end++;
+        if(scale_section(text+i,end-i)==1)last=end;
+        i=end;
+    }
+    const char *nl="\n";
+    for(size_t i=bom;i+1<size;i++)if(text[i]=='\r'&&text[i+1]=='\n'){nl="\r\n";break;}
+    const char *pct=scale==67?"66.6667":scale==50?"50":scale==75?"75":"100";
+    char settings[112];int k=snprintf(settings,sizeof settings,"r.SecondaryScreenPercentage.GameViewport=%s%s",pct,nl);
+    if(k<0||(size_t)k>=sizeof settings){free(out);return NULL;}
+    size_t used=bom;memcpy(out,text,bom);
+    int sec=0;
+    for(size_t i=bom;i<size;){
+        size_t end=i;while(end<size&&text[end]!='\n')end++;if(end<size)end++;
+        int next=scale_section(text+i,end-i);
+        if(next>=0)sec=next;
+        if(next>=0||!((sec==1||sec==2)&&scale_target(text+i,end-i))){
+            memcpy(out+used,text+i,end-i);used+=end-i;
+        }
+        if(end==last){
+            if(used&&out[used-1]!='\n'){size_t len=strlen(nl);memcpy(out+used,nl,len);used+=len;}
+            memcpy(out+used,settings,(size_t)k);used+=(size_t)k;
+        }
+        i=end;
+    }
+    if(last==SIZE_MAX){
+        if(used>bom&&out[used-1]!='\n'){size_t len=strlen(nl);memcpy(out+used,nl,len);used+=len;}
+        int n=snprintf(out+used,size+160-used,"[SystemSettings]%s%s",nl,settings);
+        if(n<0||(size_t)n>=size+160-used){free(out);return NULL;}used+=(size_t)n;
+    }
+    out[used]=0;return out;
+}
+
+
+
+// Secondary percentage is the verified direction in Liftoff's GRAPHICS_SETTINGS.md (same game).
+// Keep the primary and dynamic resolution CVars at the game's values. Stock has no overlay.
+static void render_scale_init(void) {
+    const char *v = cfg_get("ORBITALS_RENDER_SCALE");
+    int scale = !v ? 0 : !strcmp(v, "50") ? 50 : !strcmp(v, "67") ? 67 :
+                !strcmp(v, "75") ? 75 : !strcmp(v, "100") ? 100 : 0;
+    if (!scale) return;
+    const char *name = OV_LAN_ENGINE;
+    uint64_t size = 0, index = lower(name);
+    if (index >= file_count || strcmp(entry_name(entry(index)), name)) index = ADDED;
+    int prior = 0;
+    for (size_t k = 0; k < noverlay; k++)
+        if (!strcmp(overlays[k].name, name)) prior = 1;
+    uint8_t *old = romfs_read_top(name, &size);
+    if (size > 64 * 1024 || (!old && (index != ADDED || prior))) {
+        free(old);
+        rt_log("render scale: cannot read a small Engine.ini; keeping stock");
+        return;
+    }
+    char *text = render_scale_ini(old, (size_t)size, scale);
+    free(old);
+    if (!text) {
+        rt_log("render scale: invalid Engine.ini; keeping stock");
+        return;
+    }
+    char *label = strdup("render scale"), *relative = strdup(name);
+    need(label && relative, "render scale path");
+    if (noverlay == overlay_cap) {
+        overlay_cap = overlay_cap ? overlay_cap * 2 : 16;
+        overlays = realloc(overlays, overlay_cap * sizeof *overlays);
+        need(overlays != NULL, "overlay table");
+    }
+    overlays[noverlay++] = (Overlay){.index=index, .size=strlen(text), .path=label, .name=relative,
+                                    .ord=++load_seq, .text=text};
+    rt_log("render scale: secondary screen percentage %s%% in %s", scale==67?"66.6667":v,name);
+}
+
 static void overlay_init(void) {
     skip_logos_init();
     // ORBITALS_ROMFS_PATCHES (an overlay directory given by hand) goes first
@@ -435,6 +544,7 @@
         lan_overlay(OV_LAN_COMMAND);
         lan_overlay(OV_LAN_ENGINE);
     }
+    render_scale_init();
     added_init();
     if (noverlay) qsort(overlays, noverlay, sizeof *overlays, overlay_order);
     // two dirs replacing one file: the later dir wins (MODS order); the loser's strings are freed
```

### 22/12/2026 — garde de lecture pour le code secondaire intégré

Sur `ea08336`, blob `d7effe4f3dd9e46f8f5c016cd7b857f138e81ce2`. Le patch ci-dessous couvre seulement les échecs de lecture de la config existante.

```diff
--- a/runtime/sdk/fs/romfs.c
+++ b/runtime/sdk/fs/romfs.c
@@ -440,7 +440,14 @@
     const char *name = OV_LAN_ENGINE;   // Orbitals/Saved/Config/Switch2/Engine.ini, the player's config layer
     uint64_t size = 0, i = lower(name);
     if (i >= file_count || strcmp(entry_name(entry(i)), name)) i = ADDED;
+    int prior = 0;
+    for (size_t k = 0; k < noverlay; k++)
+        if (!strcmp(overlays[k].name, name)) prior = 1;
     uint8_t *old = romfs_read_top(name, &size);
+    if (!old && (i != ADDED || prior)) {
+        rt_log("render scale: cannot read existing %s; the game's own resolution", name);
+        return;
+    }
     size_t n = old ? (size_t)size : 0;
     if (n > 64 * 1024 || (old && memchr(old, 0, n))) {
         free(old);
```

### 22/12/2026 — prototype diagnostic et import sélectif (chapitre 6)

Patch local sur main, non intégré. Vérifier les blobs et lancer la compilation complète Windows avant de proposer un exécutable. Le filtre reste désactivé sans option explicite.

```diff
--- a/runtime/gfx/vk/mem/vk_mem_mirror.c
+++ b/runtime/gfx/vk/mem/vk_mem_mirror.c
@@ -1,6 +1,7 @@
 #include <stdio.h>
 #include <stdlib.h>
 #include <string.h>
+#include <errno.h>
 
 #include "cfg.h"
 #include "gfx.h"
@@ -147,6 +148,37 @@
     plat_add64(&m_refused_bytes[why], (int64_t)n);
 }
 
+// Experimental selective import: choose a whole pool class before its first mirror use.
+// No migration of a live mirror, no change to the write-back ordering of any other pool.
+static int mirror_keep_import(uint32_t flags, uint64_t size) {
+    static int checked, enabled;
+    static uint32_t wanted_flags;
+    static uint64_t wanted_size;
+    if (!checked) {
+        checked = 1;   // mirror_create runs under use_lock
+        const char *s = cfg_get("ORBITALS_MIRROR_IMPORT_CLASS");
+        if (s && *s >= '0' && *s <= '9') {
+            char *end;
+            errno = 0;
+            unsigned long long f = strtoull(s, &end, 0);
+            if (!errno && end != s && *end == ':' && f <= UINT32_MAX &&
+                end[1] >= '0' && end[1] <= '9') {
+                const char *start = end + 1;
+                errno = 0;
+                unsigned long long n = strtoull(start, &end, 0);
+                if (!errno && end != start && !*end && n && n <= RT_ADDRESS_LIMIT) {
+                    wanted_flags = (uint32_t)f;
+                    wanted_size = (uint64_t)n;
+                    enabled = 1;
+                }
+            }
+        }
+        if (s && *s && !enabled)
+            rt_log("mem: invalid ORBITALS_MIRROR_IMPORT_CLASS; expected flags:size; keeping the default");
+    }
+    return enabled && flags == wanted_flags && size == wanted_size;
+}
+
 // Replay thread: the pool's mirror on its first buffer use.
 static void mirror_create(PoolRec *r) {
     VkCtx *c = vk_ctx();
@@ -154,6 +186,11 @@
     r->mstate = MS_REFUSED;
     __atomic_add_fetch(&mirror_gen, 1, __ATOMIC_RELEASE);
     if (r->kind != POOL_IMPORT || !r->buf || !n) return;
+    if (mirror_keep_import(r->flags, r->size)) {
+        rt_log("wbimport: pool %#llx flags %#x size %llu stays imported", (unsigned long long)r->lo,
+               r->flags, (unsigned long long)r->size);
+        return;   // already MS_REFUSED; buffer choice never changes again for this pool
+    }
     plat_mutex_lock_shared(&pool_lock);
     int i = pidx_upper(&pool_index, r->lo) - 1;
     while (i >= 0 && pool_index.e[i].buf != r) i--;
@@ -388,6 +425,8 @@
     uint32_t since = r->mgen;
     uint64_t fence = vk_exec_recording_fence();
     int wait = wb_mirror_wait();
+    int trace = vk_mem_wb_pool_trace();
+    uint64_t pool_need = 0;
     if (__atomic_load_n(&nmdef, __ATOMIC_RELAXED)) {   // pages held back whose write-back has run since
         uint64_t done = vk_sync_fence_done();
         plat_mutex_lock(&mdef_lock);
@@ -436,7 +475,10 @@
                     if (nrpg == crpg) vk_mem_grow((void **)&rpg, &crpg, sizeof *rpg);
                     rpg[nrpg++] = (RacePage){r, x - lo, race_hash((const void *)(uintptr_t)x)};
                 }
-                if (wait) vk_mem_wb_mirror_upload(x, 1ull << GEN_PAGE_SHIFT, fence);   // the part waits for it
+                if (wait) {
+                    uint64_t need = vk_mem_wb_mirror_upload(x, 1ull << GEN_PAGE_SHIFT, fence);
+                    if (trace && need > pool_need) pool_need = need;
+                }
                 if (reup_diag > 0)
                     for (int i = 0; i < nwbprev; i++)
                         if (wbprev[i].r == r && wbprev[i].off < x - lo + (1ull << GEN_PAGE_SHIFT) &&
@@ -456,8 +498,15 @@
         plat_mutex_unlock(&flush_lock);
         a = a > lo ? a & ~0xfffull : lo;
         b = b < hi ? (b + 0xfff) & ~0xfffull : hi;
-        if (a < b) range_add(&pend, &npend, &cpend, r, a - lo, b - a), vk_mem_wb_mirror_upload(a, b - a, vk_exec_recording_fence());
-    }
+        if (a < b) {
+            range_add(&pend, &npend, &cpend, r, a - lo, b - a);
+            uint64_t need = vk_mem_wb_mirror_upload(a, b - a, fence);
+            if (trace && need > pool_need) pool_need = need;
+        }
+    }
+    if (pool_need)
+        rt_log("wbpool: fence %llu need %llu pool %#llx flags %#x size %llu", (unsigned long long)fence,
+               (unsigned long long)pool_need, (unsigned long long)r->lo, r->flags, (unsigned long long)r->size);
     mrep.syncs++;
     mrep.sync_t += qpc() - t0;
 }
--- a/runtime/gfx/vk/mem/vk_mem_wback.c
+++ b/runtime/gfx/vk/mem/vk_mem_wback.c
@@ -173,8 +173,19 @@
     return f && f < fence && f > vk_sync_fence_done() ? f : 0;
 }
 
-void vk_mem_wb_mirror_upload(uint64_t addr, uint64_t size, uint64_t fence) {
-    if (wb_order <= 0 || !fence || !size || addr + size > RT_ADDRESS_LIMIT || !RT_KNOB_ON(wb_order)) return;
+int vk_mem_wb_pool_trace(void) {
+    static int state = -1;
+    int on = __atomic_load_n(&state, __ATOMIC_RELAXED);
+    if (on < 0) {
+        const char *e = cfg_get("ORBITALS_WB_POOL_TRACE");
+        on = e && !strcmp(e, "1");
+        __atomic_store_n(&state, on, __ATOMIC_RELAXED);
+    }
+    return on;
+}
+
+uint64_t vk_mem_wb_mirror_upload(uint64_t addr, uint64_t size, uint64_t fence) {
+    if (wb_order <= 0 || !fence || !size || addr + size > RT_ADDRESS_LIMIT || !RT_KNOB_ON(wb_order)) return 0;
     uint64_t need = 0;
     for (uint64_t p = addr >> 12; p <= (addr + size - 1) >> 12; p++) {
         const uint64_t *s = mwb_slot(p, 0);
@@ -182,6 +193,7 @@
         if (f < fence && f > need) need = f;
     }
     if (need) wb_need_raise(need);   // already done: wb_wait counts it as a skip
+    return need;   // diagnostic only: same dependency as before
 }
 
 static void wb_order_note(uint64_t addr, uint64_t size, uint64_t fence) {
@@ -196,6 +208,8 @@
     }
     if (!need || !RT_KNOB_ON(wb_order)) return;
     wb_need_raise(need);
+    if (vk_mem_wb_pool_trace())
+        rt_log("wbshadow: fence %llu need %llu", (unsigned long long)fence, (unsigned long long)need);
 }
 
 // The last GPU write noted at each 64-byte line (lossy, direct-mapped by its start): which submission wrote a range
--- a/runtime/gfx/vk/device/vk_sync.c
+++ b/runtime/gfx/vk/device/vk_sync.c
@@ -89,19 +89,32 @@
 
 static void wb_wait(uint64_t fence) {   // sub_lock held, before the queue lock
     uint64_t need = vk_mem_wb_need_take(fence);
-    if (!need) return;
-    if (need <= vk_sync_fence_done()) {
+    int trace = vk_mem_wb_pool_trace();
+    if (!need) {
+        if (trace) rt_log("wbpart: fence %llu need 0 done %llu wait_ns 0 ok 1",
+                          (unsigned long long)fence, (unsigned long long)vk_sync_fence_done());
+        return;
+    }
+    uint64_t before = vk_sync_fence_done();
+    if (need <= before) {
         wb_skips++;
+        if (trace) rt_log("wbpart: fence %llu need %llu done %llu wait_ns 0 ok 1",
+                          (unsigned long long)fence, (unsigned long long)need, (unsigned long long)before);
         return;
     }
     uint64_t t0 = kern_now_ns();
     // Submitted already (values reach the queue in order); the cap is against a lock the completion thread's write-backs
     // would need being held here.
-    if (!vk_sync_fence_wait(need, 500000000ull))
+    int ok = vk_sync_fence_wait(need, 500000000ull);
+    if (!ok)
         rt_log("vk: ORBITALS_WB_ORDER: the write-back of %llu did not come in 500 ms; part of %llu sent without it",
                (unsigned long long)need, (unsigned long long)fence);
-    wb_ns += kern_now_ns() - t0;
+    uint64_t elapsed = kern_now_ns() - t0;
+    wb_ns += elapsed;
     wb_waits++;
+    if (trace) rt_log("wbpart: fence %llu need %llu done %llu wait_ns %llu ok %d",
+                      (unsigned long long)fence, (unsigned long long)need, (unsigned long long)before,
+                      (unsigned long long)elapsed, ok);
 }
 
 // Shared with the completion thread (st_lock).
--- a/runtime/gfx/vk/device/vk.h
+++ b/runtime/gfx/vk/device/vk.h
@@ -569,7 +569,8 @@
 uint64_t vk_sync_fence_queued(void);       // newest value with a part on the GPU queue
 uint64_t vk_mem_wb_need_take(uint64_t fence);   // ORBITALS_WB_ORDER: the earlier value whose write-back the part waits for
 void vk_mem_wb_mirror_mark(uint64_t addr, uint64_t size, uint64_t fence);   // ORBITALS_WB_ORDER, mirror: a merged write-back to come
-void vk_mem_wb_mirror_upload(uint64_t addr, uint64_t size, uint64_t fence);   // a sync uploads them: the part waits
+uint64_t vk_mem_wb_mirror_upload(uint64_t addr, uint64_t size, uint64_t fence);   // a sync uploads them: the part waits; returns dependency
+int vk_mem_wb_pool_trace(void);   // optional per-pool write-back dependency census
 uint64_t vk_mem_wb_mirror_pending(uint64_t addr, uint64_t fence);   // that page's write-back still to run, else 0
 // vk_timeline.c (ORBITALS_TRACE_TL=1, a measurement): each frame's submissions on one clock, a line every 600 frames.
 int vk_tl_on(void);
```

## Repères historiques vérifiables

### 25 novembre 2026 — crashs aléatoires, correction documentée

La [roadmap](roadmap.md), §6.7, relie plusieurs crashs dont la lecture à `0x104` à un compteur GPU
non réinitialisé. Elle documente la correction du store perdu dans le traducteur. Les gardes seuls
ne démontrent pas la résolution. Si la signature revient, vérifier la révision et la provenance des
shaders utilisés avant d’attribuer le crash au TLS. Aucune validation nouvelle sur la branche courante.

### 10 décembre 2026 — ultrawide, issue #38

- Statut : **vérifié**, issue close le 14/12/2026 : livré en 0.6.16 (bascule F1, `ultrawide = 1`), confirmé en 21:9.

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

#### Confirmation sur v0.6.18 (RX 6650 XT)

- Statut : **vérifié** sur le [diagnostic de l'issue #25](https://github.com/sinedgiveaways/Orbitals-Together/issues/25#issuecomment-7659420262).
  Windows 11, i5-10400, Radeon RX 6650 XT, Adrenalin 26.11.2, 1920×1080 docked. Le log confirme
  `SUBMIT_CATCHUP` désactivé et des copies d'uniforms à la soumission. Le jeu passe en écran partagé et se termine
  par `window closed; exiting` à la frame 6446.
- Vue unique f2460–3300 : 26–30 fps selon les fenêtres de 60 images. Écran partagé f3360–6420 : médiane 22,1 fps,
  fenêtres 18,9–25,3, environ 23,1 ms de replay et 32,7 ms de GPU en médiane. Les 429 dernières images donnent
  20,0 fps, 1 % bas 15,4, contre 7,8 fps dans la fenêtre finale du run précédent (`0.6.16-10-g902da2f`). Deux
  sessions de durée différente. Jusqu'à 6,2 Gio de mémoire résidente du jeu pendant l'écran partagé.
- Saccades distinctes : f417 à 1,46 s, dont 1,31 s pour construire un pipeline **graphique** one-shot (4 sommets,
  cible 32×32, attente de fence de 1 s récupérée). f2154 à 2,10 s, cause non établie. Les deux pics précèdent
  la transition vers l'écran partagé.
- Particules pixélisées et contour sombre à droite signalés par le joueur. La capture montre deux vues différentes
  et ne permet pas de localiser la passe fautive. Une capture Maj+F9 dans la scène suffit pour commencer l'analyse.

### 12 décembre 2026 — gel après des chargements de chapitre par F1 > Niveau

- Statut : **clos** (14/12/2026) : le mainteneur ne le reproduit plus avec le dernier build. Historique ci-dessous.
- PC du mainteneur (i7-4790K, RTX 2060 Super), build `0.6.16-11-gf49c16f`.
- Observé : 1 gel d'environ 2 min après six chargements de chapitre d'affilée (le dernier : chapitre 2), aucun
  plantage, menu F1 encore réactif. 15 min de jeu par Continuer sur `0.6.16-12-g6bdb03b` : aucun gel (0 sur 1).
- Le log du gel était vide : la limite de 20 lignes de blocage était globale et un dump Maj+F9 l'avait épuisée.
  PR #72 la rend par blocage (nouveau blocage après 5 s sans attente).
- Chapitre 8 chargé par F1 (2 fois sur 2) : pas de cutscene, vue gauche sans décor et objectif différent de la
  vue droite. Problème connu depuis 0.6.15.
- Prochain test : refaire la série de chargements F1 avec #72 et laisser le gel durer 2-3 min avant de fermer.

### 12 décembre 2026 — enseignements des ports concurrents (Liftoff, Starfall, orb-ps5)

- Statut : **lecture vérifiée, pistes non testées.** Notes de publication et code public lus : Dimi-Sama/OrbitalsPCRecomp
  v0.1.5 à v0.1.7.5, asomimlrxd/Starfall v0.1.4, Cloudiny/orb-ps5-recomp. Aucune des pistes ci-dessous n'a été
  essayée chez nous.
- **Hypothèse** — lignes blanches et points parasites sur AMD Windows (leurs #49/#57, validé chez eux par un joueur
  AMD) : un shuffle générique dans un fragment shader lit des helper invocations que le pilote AMD Windows n'active
  que pour les opérations quad. Chez nous, `FSWZADD` (`sm86/translate/glsl/thread.py`) est calculé par lane, donc
  non concerné ; `SHFL_FN` (`sm86/translate/glsl/common.py`) utilise `subgroupShuffle`. Recensement fait (corpus
  GLSL de `0.6.15` + #61, Kiro 12/12) : les **3 886** fragment shaders qui utilisent un shuffle appellent tous
  `shfl()`, le chiffre de l'entrée du 11 décembre. Prochain test : réécrire la fin de `SHFL_FN` en
  `subgroupQuadSwap*` quand la source reste dans le quad du lane, puis A/B sur AMD avec le même cache.
- **Hypothèse** — audio : après un stall du device, le ring de `audio_mixer.c` (`RING_FRAMES` 16384, environ 340 ms)
  garde le vieux son, car `output_push` jette les nouvelles frames quand il est plein ; la latence resterait toute la
  session. Non reproduit chez nous. Leur correctif (Liftoff #36) : lecture jusqu'à 5 % plus rapide (au plus +0,85
  demi-ton) jusqu'à résorption du retard.
- **Non reproduits chez nous** (aucun test ciblé) : l'abort du watchdog fenêtre minimisée (Liftoff #64), la chute de
  FPS du pistolet à eau (#51), les flashs rouges/bleus après le film d'intro (taille de la mémoire partagée du tri
  de particules).
- **Vérifié dans le code** : leur option « precise multiply-add » (#15) n'a pas d'utilité ici, le traducteur déclare
  déjà les registres `precise` (`sm86/translate/glsl/core.py`, lignes 685-689).

### 12 décembre 2026 — durcissement proposé : préwarm des pipelines compute

- Statut : **hypothèse** (proposé, non implémenté). Suite de l'entrée du 11-12 décembre (#25, #67).
- `keys_note` (`runtime/gfx/vk/pipe/vk_pipe_keys.c`) ne record que les draws : les pipelines compute ne sont ni
  sauvés dans `pipeline-cache.bin` ni préwarmés au boot, et se construisent en ligne sur le replay thread à la
  première utilisation (`vk_pipeline.c` : « Compute pipelines stay synchronous »).
- Depuis #70, le programme de l'écran partagé coûte 634,9 ms en ligne et le jeu l'absorbe ; le durcissement
  (record compute dans `KeyRec`, build sur worker au boot dans la file basse, premier dispatch attendant un pipe
  en construction au lieu de construire en ligne, sans skip) retirerait même cette frame du chemin de soumission.
  Sans urgence ; mesurer le coût au boot si fait.

### 12 décembre 2026 — FPS : coût de l'attente `ORBITALS_SUBMIT_CATCHUP`

- Statut : **reproduit** (mesure A/B dans une même partie, 0.6.17, fenêtre 3840x2160, `ORBITALS_AB=30`,
  `ORBITALS_SUBMIT_CATCHUP=ab`, `uv run tools/run/ab.py`). A = sans l'attente, B = avec (le défaut).
- i7-4790K + RTX 2060 Super : A 55,3 ms par frame (médiane 51,6), B 78,3 ms (77,0), **+23,0 ms (+41 %)**.
- i7-13700KF + RTX 4080 : A 37,6 ms (39,0), B 53,0 ms (58,7), **+15,5 ms (+41 %)**.
- Le temps de replay (~22 ms) et le GPU (12-25 ms) changent peu : l'attente sérialise le jeu, le replay et le GPU.
- Pourquoi l'attente est active (commentaire de `nvn_api_core.c`) : sans elle, blocs verts et rouges aux
  chapitres 6 et 10 (09/12/2026), le replay copiant des uniform blocks déjà réécrits par le jeu.
- Incertitude : artefacts visuels pendant les blocs A de ces deux runs non relevés. Prochain pas : garder l'attente
  seulement pour les soumissions dont le jeu relit le résultat, puis A/B et vérification visuelle aux chapitres 6/10.

#### Vérification des deux diagnostics v0.6.17 (13 h 17 et 13 h 27)

- **Reproduit dans les logs.** Autour de la bascule B→A à f2702, sans nouveau pipeline dans les fenêtres
  voisines, le temps moyen f2700→f2760 passe de 76,0 à 54,5 ms sur RTX 2060 Super et de 59,3 à 40,4 ms sur
  RTX 4080. Sur RTX 4080, le passage A→B à f4502 remonte de 39,2 à 57,8 ms. Le mode
  [`SUBMIT_CATCHUP=report`](../runtime/gfx/nvn/api/nvn_api_core.c) existe déjà pour tester l'attente des
  soumissions qui rapportent des échantillons visibles. Sa sûreté pour les uniformes reste à vérifier.
- **Pause de transition à isoler.** f1017 (2 502 ms, RTX 2060 Super) et f1510 (1 544 ms, RTX 4080) ont
  les mêmes nombres de soumissions, draws et dispatches autour du pic. Le film d'entrée est encore ouvert
  dans les deux cas, avec 41 nouvelles textures et 0 ms de construction de pipeline sur la frame du pic.
  Les compteurs de rendu expliquent une petite partie de ces pauses. Le prochain diagnostic utile est
  une trace CPU et des chargements autour de cette transition.
- **Occlusion, saturation reproduite.** Jusqu'à 269 181 draws non comptés en 10,1 s sur RTX 2060 Super et
  1 033 685 en 10 s sur RTX 4080, sans résultat indisponible après sa fence. Le
  [fallback](../runtime/gfx/vk/exec/vk_exec_xfer.c) renvoie un compte positif si le segment a perdu un
  draw et que le total serait nul. Mesurer l'effet de la capacité de l'anneau avant de lui attribuer la
  baisse de FPS. Les deux sessions se terminent à la fermeture de la fenêtre.

### 12 décembre 2026 — `SUBMIT_CATCHUP=report` ne récupère pas le coût de l'attente

- Statut : **écarté** (une mesure). RTX 4080, build `0.6.17-21-g7a1bd81` (PR #81), `ORBITALS_AB=30`,
  `ORBITALS_SUBMIT_CATCHUP=report-ab` (B = attente partout, A = seulement les soumissions avec occlusion).
- Scène légère (4 premières minutes, 30 fps) : A et B égaux (médiane 33,3 ms). Scène lourde (à partir de f8200) :
  B 53-59 ms (moyenne 54,9 sur 30 fenêtres), A **55,4 ms** (7 fenêtres, fin de partie).
- Cause probable : environ 8 % des soumissions ont des rapports d'occlusion (≈120 sur 1500), à peu près une par
  frame, et leur attente porte sur la fence de la soumission, donc sur tout le travail envoyé avant elle : une
  attente par frame suffit à sérialiser.
- Prochain pas : servir les résultats d'occlusion sans attendre toute la file (attente de la seule requête, ou
  résultats de la frame précédente comme sur console). Artefacts visuels des blocs A non relevés.

#### Vérification du diagnostic de 14 h 24

- À la bascule f9902 dans la scène lourde, les dernières et premières fenêtres à 100 % dans un mode
  (f9900 et f10020) affichent 59,0 et 56,2 ms. En excluant les fenêtres mixtes et la transition,
  de f8280 à f10320, la moyenne est de 56,0 ms en B sur 28 fenêtres et 55,4 ms en A sur 6 fenêtres.
- La pause pendant le film d'entrée se reproduit pour la troisième fois, à f1300 (1 333 ms). Les trois
  diagnostics ont la même séquence de soumissions, draws et dispatches autour du pic, 41 nouvelles
  textures et 0 ms de construction de pipeline. Plus tard, f8075 prend 1 160 ms avec 0 ms d'attente de
  fence dans le flight recorder et 0 ms de pipeline. Les causes des pauses restent à isoler côté CPU
  et chargement.
- [PR #81](https://github.com/sinedgiveaways/Orbitals-Together/pull/81) propose `rec-ab` pour séparer
  l'attente de la mise en file GPU de l'attente de la fin de son exécution. Mesurer sur un passage lourd
  stable et vérifier les chapitres 6 et 10 ainsi que les résultats d'occlusion avant de retenir ce mode.

### 12 décembre 2026 — `SUBMIT_CATCHUP=rec` : gain partiel

- Statut : **reproduit** (une mesure). i7-4790K + RTX 2060 Super, 3840x2160, build `0.6.17-22-g8934145` (PR #81),
  `ORBITALS_AB=30`, `ORBITALS_SUBMIT_CATCHUP=rec-ab` (B = attente complète, A = attente jusqu'à l'enregistrement).
  5 min au chapitre 6 puis 5 min au chapitre 10.
- `tools/run/ab.py` : A 77,7 ms par frame (médiane 71,8), B 83,0 ms (82,0) : **+5,3 ms (médiane +10,3)**, contre
  +23,0 ms pour l'attente coupée entièrement sur le même PC le matin (autre scène).
- Le replay passe de 29,5 ms (B) à 36,0 ms (A) : il tourne en même temps que le jeu sur 4 cœurs. Le GPU ne bouge pas
  (26,5 / 26,3 ms). Le reste du coût est l'enregistrement du replay, toujours attendu par le jeu.
- Incertitude : artefacts visuels des blocs A à confirmer par le mainteneur ; pas de capture F9.
- Prochain pas : sortir aussi l'enregistrement du chemin du jeu, en faisant à la soumission les copies que le replay
  fait aujourd'hui en début d'enregistrement (`ORBITALS_USNAP_AT_SUBMIT`, couverture à élargir), puis A/B contre `rec`.

### 12 décembre 2026 — attente coupée + `USNAP_AT_SUBMIT=1` : gros gain, aucun artefact vu

- Statut : **reproduit** (une mesure par mode). i7-4790K + RTX 2060 Super, 3840x2160, build `0.6.17-23-g8353bea`,
  `ORBITALS_AB=30`, 5 min chapitre 6 puis 5 min chapitre 10, 3 captures F9 par run, aucune texture fausse vue.
- Lecture : la scène change pendant les blocs (chargement, chapitre 6 lourd, chapitre 10 plus léger), donc les
  moyennes de `ab.py` par bloc sont trompeuses (A pire en moyenne, meilleur en médiane). Comparer les 3 fenêtres de
  part et d'autre de chaque bascule.
- `SUBMIT_CATCHUP=ab` + `USNAP_AT_SUBMIT=1` (A sans attente, copie des uniforms à la soumission : 2 194 régions par
  soumission prises de la copie) : -31,1 / +24,7 / -17,1 / +14,2 / -14,6 ms aux bascules, soit **environ 20 ms par
  frame** de gain moyen.
- `rec-ab` (variables du run précédent restées dans PowerShell, ce n'était pas le test du réglage par défaut) :
  -19,8 / (-14,8, bascule tombée sur un changement de scène) / -12,0 / +10,1 / -8,0 ms, environ **10-12 ms**.
- À noter : le commentaire de `nvn_api_core.c` place les blocs de couleur du 09/12 dans les blocs A d'un run
  `USNAP_AT_SUBMIT=ab`, c'est-à-dire **sans** la copie à la soumission.
- Reste à vérifier : d'autres scènes (chapitre 12, écran partagé), le RTX 4080, et le coût de la copie sur le thread du
  jeu (non mesuré à part). Les données lues par le replay hors uniforms (storage, vertex, indirect avec compteur) ne
  sont pas copiées à la soumission.

### 12 décembre 2026 — nouveau défaut sans attente : runs de confirmation (chapitres 4, 8, 12)

- Statut : **corrigé à vérifier** (visuel à confirmer par le mainteneur). Build `0.6.17-24-gfac92f6` (PR #81), sans
  variable d'attente : le log dit `submits wait for their replay and GPU work: off`. 3840x2160.
- RTX 4080 + i7-13700KF, environ 18 min : **30 fps tenus** presque partout (1 % bas 27-29), GPU 8-12 ms. Avec
  l'attente complète, ce PC tombait à 17-26 fps dans les scènes lourdes.
- RTX 2060 Super + i7-4790K, environ 18 min : 17,2 à 27,1 fps, le pire passage à 17,9 fps avec un GPU à 25 ms et
  le replay à environ 30 ms par frame (`recording 543 ms per s`) : la limite est maintenant l'enregistrement sur
  4 cœurs. Avec l'attente, ce PC descendait à 7-14 fps.
- Aucune ligne `fence wait … gave up`, aucun plantage, aucune copie à la soumission rejetée.
- Reste : l'enregistrement du replay (~22-30 ms) est la prochaine limite sur les petits CPU.

### 12 décembre 2026 — profil du replay, chapitre 6 lourd, 0.6.18 (i7-4790K)

- Statut : **reproduit** (un profil). 0.6.18, i7-4790K + RTX 2060 Super, 3840x2160, chapitre 6 presque immobile,
  8-9 fps (114 ms par frame), GPU 38 ms. `ORBITALS_PROFILE` + `ORBITALS_PROFILE_REPLAY=1`, 152 833 échantillons ;
  l'exécutable de la release garde ses symboles (`llvm-nm` sur `orbitals-together.exe`, base 0x140000000).
- Le jeu attend la fin de la frame précédente (`blocking SyncWaits` : 445 sur 600 sur « last presented ») ; le
  replay en enregistre environ 60 ms par frame (`recording 637 ms per s`), puis le GPU finit : le chemin critique est
  l'enregistrement, puis la queue GPU.
- Thread de replay : ~49 % du temps en attente de travail (`plat_cond_wait_ns` dans `replay_main`). Du temps actif :
  `prepare_draw_ex` 68 %, dont `bind_resources` 44 % (lui-même 10,5 %, `bind_range` 6,8 %, `ubo_info`/`ubo_ptr`/
  `ubo_word` ~11 %, `alloc_set` 2,6 %, pilote 2,7 %), `fragment_sampled_variant` 7,7 %, `bind_vertex_buffers` 6,7 %.
- Environ 68 000 rapports d'occlusion par seconde (~7 700 par frame à 8,8 fps) : les boîtes de test d'occlusion sont
  sans doute une grosse part des draws. `ORBITALS_REPLAY_PAR` garde en série les soumissions avec compteurs
  samples-passed (`vk_exec_par.c`), donc il ne s'applique pas à ces scènes.
- Écarté : `ORBITALS_SPLIT_US` 2000 contre 500 (une mesure, peu de soumissions dépassent 64 draws, effet non mesurable).
- Prochain pas : réduire le coût par draw de `bind_resources`, en premier pour les draws de test d'occlusion.

#### Recoupement du profil et du dernier diagnostic v0.6.18

- **Reproduit hors jeu** avec les symboles de l'exécutable Windows v0.6.18. Sur 71 243 échantillons de pile
  actifs du replay, `ubo_word` apparaît dans 2 601 échantillons sous `fragment_sampled_variant` et 2 144 sous
  `bind_resources`. Le code résout le handle de texture dans les deux étapes. Une piste à mesurer est de
  réutiliser le handle résolu pendant le même draw, avec les vérifications de ressource actuelles. Éviter
  un mémo par programme seul car les uniforms peuvent changer le handle entre deux draws.
  [Sélection de la variante](../runtime/gfx/vk/exec/vk_exec_draw.c)
  · [Écriture des descripteurs](../runtime/gfx/vk/exec/vk_exec_bind.c)
- Le diagnostic de 18 h 00 (`0.6.18-3-gf419aaa`) relève une attente de fence de 1 001 ms à f1414.
  La valeur attendue n'avait pas encore été envoyée et le verrou de soumission était tenu dans
  `split: queue submit`. La partie a repris et s'est terminée par la fermeture de la fenêtre.
  Cette trace localise l'étape à examiner lors d'une nouvelle occurrence.
### 12 décembre 2026 — les boîtes d'occlusion ne coûtent presque rien au replay

- Statut : **écarté** (hypothèse « les draws de test d'occlusion font le coût de `bind_resources` »). Build
  `0.6.18-3-gf419aaa` (PR #89), `ORBITALS_TRACE=perf,draw`, i7-4790K, chapitre 6 immobile, ~9 fps.
- `perf: prepare_draw per draw` : les draws de test d'occlusion sont **49 % des draws mais 9 % du temps** de
  `prepare_draw_ex`, environ 0,5 µs chacun (ressources 0,06 µs). Moyenne de tous les draws : 2,74 µs, donc environ
  4,9 µs pour les autres.
- Pour les autres draws (moyenne de tous ×2 environ) : textures ~1,4 µs (4 hits du mémo par draw à 0,03 µs : ce
  n'est pas la recherche), shaders ~0,9 µs (`fragment_sampled_variant`), descriptor sets et push ~0,6 µs, storage
  buffers ~0,5 µs, uniforms ~0,45 µs, vertex buffers 0,32 µs.
- `perf: replay ops` : `DRAW_IDX` 45 % du temps mur (2,79 µs × 290 599), `REPORT_COUNTER` et `RESET_COUNTER` 2,3 et
  2,0 % : la gestion de l'occlusion elle-même est bon marché.
- Prochain pas : l'étape « textures » de `bind_resources` et `fragment_sampled_variant` pour les draws ordinaires.

### 12 décembre 2026 — replay : pistes écartées et ce qui reste dans `bind_resources`

- **Écarté** `ORBITALS_DRAW_CACHE=1` (une mesure, i7-4790K, chapitre 6) : ressources 1,82 µs par draw au lieu de 1,62,
  pipeline et état 0,52 au lieu de 0,18, 8,1 fps au lieu de 8,9. `UBO_SKIP` n'y sert jamais (0 rebind).
- **Écarté** l'index des mises à jour inline (PR #92, fermée) : aucune soumission de cette scène n'en a, `upd_read`
  sort à son premier test ; le mode n'a même pas été lu dans les runs `check` et `ab`.
- **Méthode** : ce run A/B où rien ne changeait entre A et B donne +14,1 ms en moyenne et -0,01 en médiane. Dans une
  scène qui varie, ne pas conclure sur la moyenne de `ab.py`.
- Ce qui reste, d'après le profil du chapitre 6 (temps actif du replay) : `fragment_sampled_variant` 7,7 % (relit les
  handles par `ubo_word` 3,7 %, `vk_exec_sampled_numeric` 3,4 % dont 2,5 % sous le verrou des textures, son mémo de 256
  entrées ratant), `bind_range` 6,8 % (`vk_mem_use` 5,0 %), `bind_vertex_buffers` 6,7 %, `vk_usnap_peek` 4,6 %,
  `ubo_info` 4,2 % (`vk_usnap_find`). Pas de point chaud unique : des coûts de 3 à 8 % chacun.

### 13 décembre 2026 — identifiant de texture lu une fois par draw (#99) : correct, gain minime

- Statut : **vérifié**, fusionné. i7-4790K, 0.6.19 + #99, chapitre 6 immobile, ~8,5 fps, `ORBITALS_TRACE=perf,draw`.
- `ORBITALS_HANDLE_MEMO=check` : aucune différence entre la première lecture et la relecture.
- `ab` : 12,1 mots lus par draw, 7,0 repris du mémo ; préparation d'un draw 2,67 → 2,59 µs (médianes), ressources
  1,60 → 1,53 µs. Environ 1 ms par frame sur ~118 ms, invisible dans le temps de frame (bascule : 118,7 → 118,6).
- Leçon : l'estimation « 2-3 ms » comptait tout `ubo_word` du profil ; la recherche dans la copie des uniforms
  (`vk_usnap_peek`) reste nécessaire. Estimer un gain depuis le profil par la part propre de ce qui disparaît.

### 13 décembre 2026 — réutiliser le jeu de textures (idée Recompia `set_reuse`) : écarté

- Statut : **écarté** par la mesure. Compteur de #107 (`ORBITALS_BIND_STATS=1`, ligne `vk_exec: texture reuse`),
  i7-4790K, `0.6.19-8-gcec31ef`, chapitre 6, 6,7 millions de constructions de descripteurs avec textures
  (11,2 descripteurs de texture chacune). La moitié des draws ne reconstruit déjà rien (`descriptor builds skipped
  0.498`).
- Même clé de textures que la construction précédente : 33 % des constructions, mais **11 % du temps de recherche**
  (`tex_info`/`texel_view`). Même clé que la dernière construction du même pipeline : 38 %, **14 %** du temps. Clés
  égales avec d'autres descripteurs : 0 (la clé serait sûre).
- Lecture : les draws qui répètent leurs textures sont ceux où le mémo de textures répond déjà vite. Gain plafonné vers
  0,2 µs par construction, environ 0,5 ms par frame, avant le coût d'un troisième jeu de descripteurs (layouts et
  pipelines refaits, un bind de plus). Ne pas implémenter.

### 13 décembre 2026 — 4790K : mesurer le parallélisme du replay avant de toucher à l'occlusion

- Statut : **mesuré** pour la répartition, **hypothèse** pour le gain. i7-4790K + RTX 2060 Super, Windows,
  diagnostic `20261213-120206`, `0.6.19-16-ga6f7188` ([build](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49100227664)),
  mode docked, sortie 3840×2160, `SUBMIT_CATCHUP=rec`, sonde `MIRROR_RACE` active. Fenêtres lourdes : ~119 ms
  par image, replay ~60 ms, GPU ~39 ms. Sur les fenêtres stables du recensement #108, environ 335 ms/s sur 460
  (~73 %, ~40 ms par image) sont dans des soumissions sans opération samples-passed ni changement de file.
- Ce groupe n'est pas forcément éligible. `vk_exec_par.c` laisse aussi en série une soumission si un compteur est
  encore ouvert, si le découpage donne moins de deux morceaux ou si un diagnostic par draw/passe est actif.
  Premier essai : un A/B `REPLAY_PAR=ab`, `AB=30`, `REPLAY_PAR_THREADS=1`, `TRACE=perf` sans `MIRROR_RACE`
  ni dump, caméra fixe au chapitre 6. Relever `perf: replay in chunks`, temps CPU, GPU et temps de frame. Garder
  les contrôles d'occlusion. Si le GPU ralentit, examiner les coupures à l'intérieur des passes.

- Premier A/B (ZIP `orbitals-diagnostic-20261213-123747`, `0.6.19-16-ga6f7188`, `REPLAY_PAR=ab`, `AB=30`,
  `REPLAY_PAR_THREADS=1`, `TRACE=perf`, chapitre 6 immobile, 136 s). Les gros envois passent bien en morceaux :
  17 soumissions de ~5 850 draws en 14 morceaux par ligne de log, ~28 ms d'enregistrement par frame en morceaux ;
  ~206 restent en série (moins de deux morceaux) et 17 pour un reset d'occlusion. Une seule bascule dans la scène
  stable (B → A à 92 s), 6 fenêtres de chaque côté : frame 111,7 contre 114,8 ms (**-3 ms**), replay 50,8 contre
  57,1 ms (-6 ms), GPU 37,5 contre 38,0 ms. Aucun artefact signalé pour l'instant ; aucune ligne de validation.
  Une seule bascule : ne pas conclure.
- Run long (ZIP `orbitals-diagnostic-20261213-125237`, `orbitals.log`, mêmes réglages, ~3 min 30 de scène stable,
  3 bascules) : **pas de gain sur la frame**. B (morceaux) 121,3 ms, A 121,0 ms ; le replay baisse bien
  (56 contre 62 ms) et le GPU ne bouge pas (39,7). Le -3 ms du premier run venait de la scène. Lecture : avec un
  thread de plus, l'enregistrement plus court ne raccourcit pas la frame ; autre chose (le jeu ou l'attente `rec`
  ailleurs) la limite dans cette scène. Reste à essayer une fois avec les 3 threads par défaut avant d'écarter.
- **3 threads (défaut sur 8 threads logiques) : gain net.** ZIP `orbitals-diagnostic-20261213-130847`, `REPLAY_PAR=ab`,
  `AB=30`, `TRACE=perf`, chapitre 6 immobile, 3 bascules dans la scène stable. Moyennes : B 116,7 ms par frame
  (49 fenêtres), A 123,1 ms (42) : **-6,4 ms** (~5 %). Replay 49,2 contre 63,8 ms (-14,6), GPU 38,2 contre 39,7.
  Les trois bascules vont dans le même sens : -7,4, -4,9, -6,3 ms (3 fenêtres de chaque côté). Aucune ligne de
  validation ni de blocage dans le log. Artefacts visuels : à confirmer par le mainteneur.
- Prochain pas avant d'en faire le défaut : `REPLAY_PAR=1` en jeu normal (chapitres 4, 8, 12, écran partagé, coop),
  recherche d'artefacts ; puis sur AMD (Samro2364).
- `REPLAY_PAR=1` en jeu normal (ZIP `orbitals-diagnostic-20261213-131850` + `20261213-131320.7z`, chapitres 4
  puis 8, écran partagé) : le mainteneur signale des problèmes au chapitre 8. Captures F9 (f5651) et Maj+F9
  (f5866), siège du canonnier, objectif « Trouver le boîtier d'alimentation » : grandes colonnes de lumière
  verticales orange, blanches et cyan sur les deux vues, de couleur différente entre les deux captures. Ressemble aux
  traînées des sprites Niagara de novembre (roadmap, `fd6c046`, données de particules écrites par le GPU abîmées),
  mais pas prouvé que ce n'est pas l'effet normal de la scène. Test qui tranche : même endroit sans `REPLAY_PAR`.
  Ne pas en faire le défaut avant.
- **Même endroit sans `REPLAY_PAR` (13/12/2026) : l'artefact vient de `REPLAY_PAR`.** 4790K (captures
  `20261213-132749`, log sans ligne `replay in chunks`, mode `mirror`) et 13700KF + RTX 4080 (`20261213-133440`,
  jugé propre par le mainteneur) : la vue du canonnier (droite) a des colonnes verticales fines multicolores sur les
  deux PC ; c'est l'effet normal de la scène. Avec `REPLAY_PAR=1` (`131320`), des colonnes bien plus larges couvrent
  aussi la vue du pilote (gauche), absentes des deux essais sans, plus un faisceau en diagonale à droite. Hypothèse à
  vérifier : l'état d'écran partagé (viewport/scissor) ou des données de particules perdus à une coupe de chunk.
  Test qui sépare coupe et course entre threads : `REPLAY_PAR=1` + `REPLAY_PAR_THREADS=0` au même endroit.
- **`REPLAY_PAR=1` + `REPLAY_PAR_THREADS=0`, 4790K, même endroit (13/12/2026, captures `20261213-135452`) : propre.**
  Log : `replay in chunks of 384 draws on 0 threads besides the replay thread` ; en jeu 18-20 envois par fenêtre
  découpés en 3 à 6 chunks, donc les coupes ont bien lieu. Captures 1-2 (f3579, f3723) : vue du pilote sans colonnes
  larges, colonnes fines au canonnier comme sans `REPLAY_PAR` ; jugé sans problème par le mainteneur. Conclusion :
  la coupe en chunks ne perd pas d'état ; l'artefact vient d'une course entre les threads qui enregistrent les chunks
  (état partagé lu ou écrit hors de l'ordre de la frame). Prochain pas : chercher cet état dans `vk_exec_par.c` et ce
  qu'il appelle, puis A/B au même endroit avec 3 threads.
- **`THREADS=0` + `ORDER=reverse`, même endroit (13/12/2026, captures `20261213-142601`) : l'artefact revient** (faisceaux
  colorés dans tous les sens, vue du pilote comprise). Sans aucune concurrence : ce n'est pas une course entre threads
  (l'essai suivant montre que l'ordre lui-même n'y est pour rien non plus). Log : aucune goutte de snapshot uniforme dans les chunks, aucun chunk réenregistré (fix_order hors de cause) ;
  copies GPU des texel buffers non alignés, aucune copie CPU ni vue nulle. Relu sans faute trouvée : memos par thread
  (RS/B vidés par commande, TexMemo clé par générations, txm par cb), état c0 des dispatches, anneau des mises à jour
  uniformes (réensemencé par chunk), conditions, compteurs. L'inverse change aussi les envois : rien n'est envoyé avant
  la fin du chunk 0, donc un seul prologue (syncs miroir, uploads) avant tous les chunks et le GPU démarre plus tard.
  `ORBITALS_REPLAY_PAR_SEND_LATE=1` (branche `vibe/replay-par-send-late`) garde l'ordre et retarde les envois : avec
  `THREADS=0`, artefact = minutage des envois/prologue, propre = état laissé d'un chunk à l'autre.
- **`THREADS=0` + `SEND_LATE=1`, ordre normal, même endroit (13/12/2026, captures `20261213-150827`) : l'artefact
  revient** (cap-2 f1801 : larges faisceaux orange et bleus des deux côtés). Log : `replay chunks taken in order, sent
  once all are recorded`, 18-20 envois en 5 chunks par fenêtre. Seul changement mesuré : `first send` ~12 ms après le
  début des chunks, contre ~1,1 ms dans l'essai propre (o10) ; `ORDER=reverse` le retardait aussi (2,7-5 ms). Cause :
  **le minutage des envois**, pas l'ordre ni l'état d'un chunk à l'autre. Mécanisme le plus probable : la course miroir
  connue. `mirror_sync` choisit les pages CPU pendant l'enregistrement, mais la copie du prologue lit la page invitée
  quand le GPU l'exécute ; plus l'envoi est tardif, plus le jeu a pu y écrire la frame suivante. Test qui le prouve :
  `ORBITALS_MIRROR_RACE=1` avec `THREADS=0` et `SEND_LATE=ab` (`ORBITALS_AB`) : le côté retardé doit compter bien plus
  de pages `copied by the GPU with newer bytes`. Si oui, le correctif est la copie de staging CPU au moment du sync,
  déjà proposée (~5,6 MiB/frame, mode `mirror` seulement).
- **Ce test, fait (13/12/2026, diag `20261213-151951`, sans captures) : la course grandit avec le retard d'envoi.**
  Par ligne de census (~3 envois) au chapitre 8 : envois à ~14-16 ms, 60-122 pages prises par le GPU avec des octets
  plus récents qu'au sync ; à ~1,1 ms, 0-2 ; à 3-4 ms, 0-77. Le mainteneur voit toujours l'artefact, sans dire s'il
  va et vient toutes les 20 s. Reste à prouver que ces pages font les faisceaux : le mode série envoie aussi après tout
  l'enregistrement et il est propre ; son compte au même endroit manque. `SUBMIT_CATCHUP=rec` (défaut) ne bloque que
  le thread qui soumet : les autres threads du jeu écrivent pendant la fenêtre sync → copie GPU.
- **`REPLAY_PAR=ab` + `THREADS=0` + `SEND_LATE=1` + `MIRROR_RACE=1`, `AB=20` (13/12/2026, diag `20261213-153715`) :
  la course miroir n'est pas la cause.** Au même endroit, blocs série (A) : 5-21 pages en retard par ligne ; blocs
  chunks à envoi tardif (B, premier envoi 12-14 ms) : 3-44. Même ordre de grandeur, alors que la série est propre.
  Le mainteneur dit « toujours problème » sans dire si l'artefact suit les blocs (question posée). Piste suivante : ce
  qu'un chunk plus tardif met en file pendant son enregistrement (uploads de `vk_upload_flush`, copies miroir du
  prologue) part dans l'envoi des chunks précédents et s'exécute avant eux ; la série envoie une part toutes les
  64 draws et l'envoi au fil de l'eau (o10) garde à peu près cet ordre, l'envoi tardif et `ORDER=reverse` non.
- Réponse du mainteneur : dans ce run, les faisceaux étaient là **tout le temps**, plus ou moins gros, blocs série
  compris (blocs A B B A, `perf.c` `rt_ab`). Même code de rendu que o10/o9 (seul `SEND_LATE` ajouté depuis
  `a6f7188`). Hypothèse : l'artefact est un **état qui persiste** (simulation GPU de particules ou de lumière nourrie
  par sa frame précédente) ; une fois cassé dans un bloc B, il le reste dans les blocs A. Un A/B dans un seul run
  ne sépare donc pas cet artefact à l'œil. Test : `AB=90`, A (série) jusqu'à 90 s, B jusqu'à 270 s, A ensuite,
  F9 dans chaque bloc ; propre avant 90 s puis cassé après 270 s = état persistant.
- **Fait (13/12/2026, diag `20261213-155942`, captures `20261213-154415`) : les colonnes larges sont là en série
  avant tout chunk.** Blocs d'après le log : A (série) jusqu'à ~f2700, B ~f2700-8100, A ~f8100-13500. Cap-1 (f2070,
  aucun chunk encore enregistré dans le run) : colonnes verticales larges au canonnier et une large colonne orange au
  bord gauche du pilote, comme cap-3 (f6144, chunks). Le mainteneur : « cassé tout le long ». **`REPLAY_PAR` n'est
  donc pas prouvé coupable** : les écarts propre/cassé de o9, o10, o11 et o12 tiennent sans doute au moment et au
  cadrage de la scène, jugés à l'œil (les faisceaux en diagonale de o12 peuvent être les mêmes colonnes vues sous un
  autre angle). Les conclusions « course entre threads », « ordre », « minutage des envois » plus haut sont à oublier.
  Reste à savoir si ces colonnes existent sur console (effet normal de la scène ou bug de rendu hors `REPLAY_PAR`).
- Le mainteneur, comparé à la console : les **colonnes verticales sont normales** ; ce qui ne devrait pas être là, ce
  sont des **colonnes horizontales**. Dans cap-1 (série) et cap-3 : une traînée bleue en éclair venant du bord gauche
  de la vue du canonnier vers le centre, et un trait cyan horizontal à droite du centre, à mi-hauteur. Bug de rendu
  à part, présent sans `REPLAY_PAR`. Prochain pas : Maj+F9 (dump Vulkan de la frame suivante) sans aucune option,
  pendant que la traînée est visible, pour trouver la passe et le draw qui la dessinent.
- Revue de toutes les captures existantes (own7, o8 à o12, o15) : la traînée bleue en éclair est aussi dans **o10
  cap-2** (f3723, `THREADS=0`, run jugé propre), et dans o12 cap-3/4 et o15 cap-1 à 5. Elle est absente de o8 et o9,
  mais leurs captures ne tombent pas au même moment de la scène. o11 montre une traînée horizontale rose/blanche
  (cap-1, cap-2). Donc les runs « propres » ne l'étaient pas : la traînée dépend du moment, pas des options. Les dumps
  Vulkan existants (o8 3/5, o9 3/4, o10 3/4, own7 2) sont des listes de passes (`passes.txt`, `images.txt`…) prises
  à des frames sans traînée visible : aucun ne couvre une frame où elle est à l'écran. Reste possible que l'éclair soit
  un effet normal du jeu (arc électrique vers le boîtier d'alimentation) : à comparer à la console au même endroit.
- **Reproduit sur le RTX 4080** (14/12/2026, i7-13700KF, 0.6.19, aucune option de rendu ; session `20261214-115607`,
  diagnostic `20261214-120208`, sur `orbitals-analysis`). Dans **la même partie** : captures 1-3 (f3616-4091) et vidéo 1
  avec l'éclair bleu et la barre orange horizontale dans la vue du canonnier, plus des faisceaux horizontaux
  translucides dans la vue du pilote ; captures 4-6 (f5759-6615) et vidéo 2 sans rien. La vidéo 1 commence à la prise
  du siège du canonnier : les traînées sont là dès le début de la séquence, puis disparaissent plus loin. Donc **ni le
  4790K, ni `REPLAY_PAR`, ni l'ultrawide** (o15 l'avait coupé) : ça dépend de l'endroit de la séquence.
- Dumps Vulkan 2 (f3793, traînées) et 5 (f6068, propre) : la traînée est dans le tampon d'effets translucides
  (rgba16f 1920×1080, adresse `0xf47830000`), écrit par les passes 0422-0433 (12 passes, 142 draws, vues pilote
  `vp 0,0` et canonnier `vp 960,0`) puis mélangé à la scène par le composite de la passe 0439 (vs `900ff80514ccb6b0`
  fs `dc8d901c8e29b86e`). La scène seule (passe 0438) n'a pas la traînée. Les listes de programmes des deux frames sont
  identiques à un draw près (f6068 a un draw de plus, vs `8fceb862e0896b0a` fs `7b3dba4c53bf962f`). Mêmes draws,
  résultat différent : soit l'effet est normal à cet endroit et mal dessiné (données d'un ruban Niagara, comme le feu
  de la colonie du 25/11), soit il est absent sur console. Le premier draw du tampon est fs `b50455be21b1ac53`.
- Prochain test : un seul Maj+F9 au début de la séquence du canonnier, traînée visible, avec
  `ORBITALS_DUMP_DRAWS=b50455be21b1ac53` et `ORBITALS_DUMP_DRAWS_RECT=960,380,960,320` : une image après chaque draw
  du tampon d'effets sur la zone de la traînée, avec les buffer textures de chaque draw. Il nommera le draw et dira si
  son vertex shader reçoit des données aberrantes. En parallèle : une vidéo console du même moment.
- **Intermittent d'une partie à l'autre** (14/12, même PC, session `20261214-150233`) : au même début de séquence du
  canonnier, aucune traînée de toute la partie. Ce n'est donc pas seulement l'endroit. Le Maj+F9 de cette partie
  (f2316, avec `DUMP_DRAWS`) sert de référence propre : 61 images après chaque draw du tampon d'effets, les colonnes
  verticales normales sont les draws 37 à 59. Le mainteneur garde les deux variables `DUMP_DRAWS` et appuie sur Maj+F9
  la prochaine fois que la traînée apparaît ; comparer alors draw par draw avec ce dump.
- **L'éclair est nommé** (14/12, session `20261214-151317`, Maj+F9 f2005 éclair visible, `DUMP_DRAWS`) : il apparaît au
  draw 058 du tampon d'effets, vs `18d2fbf89befd2e8` fs `44e85d7bc783298b`, un ruban Niagara indexé indirect (186
  indices). Le même draw existe dans chaque frame, propre ou non. Seul change l'argument indirect : **1 instance**
  quand l'éclair est là (vue canonnier), **0** dans le dump propre `20261214-150233` et pour la vue pilote de la même
  frame. Ces arguments sont écrits par les computes Niagara du jeu (passes 0368-0371, cs `b39f63cc7848e8c3`,
  `d4f5b812a628580e`, `a96290339496f37c`, `35b5178ef8970121`) dans un buffer de texels à `0xfd7720000`. Les données
  du ruban sont saines (positions et largeurs finies) quand il est dessiné. Lecture : un effet réel du jeu, placé dans
  le décor et coupé par vue, que la simulation du jeu active dans certaines parties ; le rendu lui-même n'est pas faux.
  Reste à savoir s'il existe sur console (vidéo console au même endroit) et ce qui l'active (état du jeu côté CPU ou
  données de la simulation GPU). La barre orange horizontale n'est pas dans ce dump : à capturer à part.
- **Barre orange, localisation confirmée** (relecture des deux vidéos et du dump 2 de `20261214-115607`) : dans
  l'image f3793, la barre orange et l'éclair sont absents de la scène en 0438 et visibles après le composite 0439,
  qui lit cette scène et le tampon translucide `tex3802`. Le dump ciblé f2005 a l'éclair seul. Le draw de l'orange
  reste à isoler avec un Maj+F9 ciblé quand la barre est visible. La pause de la vidéo 1 coïncide avec l'écriture du
  dump 2 (f3794, 16,51 s). Le dernier diagnostic se termine normalement à 30 fps (1 % bas 28 fps).
- Le « gros flare rouge » au canonnier sur le 4790K sans `REPLAY_PAR` (capture 1, f1901) : halo orangé autour de
  la source lumineuse en haut de la vue droite ; pas vu sur le 13700KF, mais les captures n'y regardent pas dans la
  même direction. Pas tranché : peut être le flare normal du jeu. À revoir avec une capture du même cadrage sur les deux PC.

### 13 décembre 2026 — AMD RX 6650 XT sur 0.6.19 : points blancs corrigés, blocage GPU après une mort

- Statut : points blancs **vérifiés corrigés** (#101) ; blocage **ouvert**. Samro2364 (#25, i5-10400, RX 6650 XT,
  1080p docked) : plus de points ni de lignes blanches en écran partagé. 28-30 fps en vue seule (27-29 en 0.6.18),
  20-25 fps en écran partagé (~22 en 0.6.18).
- Blocage : `orbitals.log` du ZIP `orbitals-diagnostic-20261212-204441` (le joueur citait à tort `orbitals.2.log`,
  qui finit normalement). Frames 31457-31474, cinq soumissions de plus d'1 s chacune, puis `FATAL: vk: upload submit
  failed (-4)` (perte du périphérique). Les marques GPU tombent sur des passes différentes : passe de profondeur seule
  1920x1080 (format 130), passe à 8 cibles couleur, barrières. Juste avant : le compute `5c2871db056f53ed` construit
  pour la première fois (208 ms) et un pipeline graphique de 242 ms. Selon le joueur, juste après la mort de son
  personnage.
- Prochain pas : le reproduire avec `ORBITALS_GPU_CRUMBS_DRAW=1` (une marque par draw, avec les clés des programmes
  et les adresses des arguments indirects) pour nommer le draw qui bloque.
- Reproduit avec `ORBITALS_GPU_CRUMBS_DRAW=1` (ZIP `orbitals-diagnostic-20261212-213636`, écran partagé, mort du
  personnage, f8427-8447 puis perte du périphérique). Pas une boucle infinie : plusieurs frames de suite prennent
  chacune plus d'1 s de GPU (« device fault: No fault detected »). Les deux premiers rapports s'arrêtent au même
  endroit : la passe de profondeur 1920x1080 (format 130), 14 draws commencés et non finis, puis la barrière. Ces
  draws : vs `5f630d6b8de695b9`, `6bed727c3d90bf31`, `9412dde05518ccc6` sans fs, et un seul avec fs :
  vs `ba3783ca0ec2ed5a` + fs `aaa791c20624800c` (alpha test probable). Le 3e rapport, pris pendant la perte du
  périphérique, tombe ailleurs (draws indirects, vs `b0bfec4affd163d9` + fs `f082618a76628db3`).
- Suspect principal : fs `aaa791c20624800c`. C'est le seul fragment shader de cette passe, et #101 (shuffles quad,
  nouveaux en 0.6.19) ne touche que les fragment shaders. Non prouvé. Test : `ORBITALS_SKIP_PROGRAMS=aaa791c20624800c`
  puis mourir au même endroit ; si plus de blocage, lire sa traduction GLSL.
- **Écarté** (ZIP `orbitals-diagnostic-20261213-034142`) : avec `aaa791c20624800c` sauté (confirmé f2442), le blocage
  revient à la mort (f4242, perte du périphérique). #101 n'est donc pas mis en cause par ce test.
- Constante des trois rapports pris dans la passe de profondeur : le premier draw non fini est le premier de la passe,
  vs `5f630d6b8de695b9` sans fs (jusqu'à 61 623 sommets). Samro2364 est en `memory = import` : le GPU lit les sommets
  et les storage buffers dans la mémoire du jeu au moment où il exécute, après que `rec` a laissé repartir le jeu.
  Hypothèse : à la mort, le jeu réécrit des données de géométrie (ou des matrices lues en storage buffer) pendant que
  le GPU dessine ; des sommets aberrants donnent des triangles géants, plus d'1 s par frame de profondeur, puis la
  perte du périphérique. Même famille que les polygones noirs de la coop (passe de profondeur, données d'instance).
- Tests proposés, un par run : `ORBITALS_SUBMIT_CATCHUP=1` (attente complète, comme 0.6.17) ; si plus de blocage,
  c'est une course de timing. Sinon `ORBITALS_SKIP_PROGRAMS=5f630d6b8de695b9` pour savoir si ce draw seul suffit.
- Résultats (ZIP `orbitals-diagnostic-20261213-134214`, commentaire #25 du 13/12 18:44). Le commentaire mélange les
  fichiers ; d'après les logs eux-mêmes :
  - `orbitals.1.log`, `SUBMIT_CATCHUP=1` confirmé : blocage quand même (8 rapports de 1 s, f3776-3877, perte du
    périphérique). **Pas une course de timing entre le CPU et le GPU** : l'hypothèse « le jeu réécrit les sommets
    pendant que le GPU dessine » tombe, l'attente complète l'empêche. Les marques (sans draws) tombent toutes dans la
    passe de profondeur 1920×1080 (format 130) ou la passe couleur `97,64,44,50,44,44,44,44` qui suit.
  - `orbitals.log`, `SKIP_PROGRAMS=5f630d6b8de695b9` confirmé (f411) + `GPU_CRUMBS_DRAW=1` : blocage quand même
    (rapports de 1 s, perte du périphérique). Ce draw seul n'est pas la cause. Les marques de draw sont inutilisables :
    le GPU avait ~7 600 marques de retard et l'anneau n'en gardait que 4 096 (« no record: a later mark took its
    slot » partout). Les f13176-16838 du commentaire viennent d'`orbitals.4.log`, un run plus ancien sans saut.
  - Correction : l'anneau passe à 65 536 entrées quand `GPU_CRUMBS_DRAW` est actif (`vk_crumbs.c`). Prochain test :
    `GPU_CRUMBS_DRAW=1` seul, avec cette version, pour nommer le draw non fini.
- Résultat avec l'anneau de 65 536 (ZIP `orbitals-diagnostic-20261213-173511`, #25 du 13/12 22:40) : **l'anneau
  marche**, tous les draws sont nommés. Quatre rapports, f7080 à f7092, perte du périphérique à f7092 :
  - rapport 1 : passe de profondeur, premier non fini = premier draw (vs `5f630d6b8de695b9`, 24 120 sommets) ;
  - rapport 2 : passe couleur, premier non fini = premier draw (vs `76e5a93bdff677d1` fs `675a6ab3ce5a088b`) ;
  - rapport 3 : passe de profondeur de f7092, de nouveau le premier draw (vs `5f630d6b8de695b9`, 2 013 sommets) ;
  - rapport final : un draw indirect (vs `b0bfec4affd163d9` fs `f082618a76628db3`, au plus 1) après `ba3783…/aaa791…`.
  Aucun draw commun, `No fault detected`, et les frames avancent entre deux rapports : le GPU est **très lent
  partout**, pas bloqué dans un shader. Avec le saut de `5f630d…` sans effet, la piste d'un draw fautif tombe.
  Dans le même log : pools paresseux 1 063 → 2 548 → 4 837 MiB, images 3D 1024×1024×N qui doublent (64, 128,
  256 Mio), tas VRAM plafonné à 6 848 Mio. Hypothèse : la mémoire vidéo déborde à la mort, le pilote pagine, chaque
  soumission dépasse 1 s, Windows réinitialise le GPU (TDR). Non vérifié : ses runs n'ont pas de lignes `perf`
  (VRAM par 60 frames). Prochain test : `ORBITALS_TRACE=perf` + `GPU_CRUMBS_DRAW=1`.
- **Saturation VRAM non observée** (ZIP `orbitals-diagnostic-20261214-002410`, #25 du 14/12 05:26, `TRACE=perf`) :
  VMA 2 632 Mio constants jusqu'à la dernière mesure f6840, budget 7 379 Mio, usage pilote heap0 3 461 Mio à f6750.
  Le blocage commence à f6892, après ces mesures. En
  `import`, les pools paresseux (2 654 Mio) sont de la mémoire hôte, pas de la VRAM : ma lecture du log précédent
  était fausse. Les marques retombent dans la passe de profondeur puis la passe couleur, sur un autre draw
  (vs `d3914ea7dff7a8be`). Ce qui change avant la mort : le temps GPU monte de ~21-24 ms (f5200-6000) à 35-40 ms
  (f6100-6840), puis plus d'1 s. En `import`, le GPU lit sommets et storage buffers en mémoire hôte par le PCIe ;
  le défaut sur GPU dédié est `mirror`. Samro2364 avait testé en `auto` en 0.6.12-0.6.14, on ne sait pas pourquoi
  il est passé en `import`. Pour isoler le mode mémoire, refaire la même mort avec `ORBITALS_MEMORY=auto`, même build,
  mêmes traces (`TRACE=perf` et `GPU_CRUMBS_DRAW=1`). Confirmer `mem: mode mirror` dans le log. Un passage réussi
  appuie la piste `import`. `PASS_TIMING=1` peut ensuite mesurer les passes terminées : le code lit les timestamps
  après la fence et publie les moyennes par taille de passe toutes les 600 images, ce qui peut manquer le gel final.
- **`memory = auto` (mirror) : blocage quand même** (ZIP `orbitals-diagnostic-20261214-190928`, #25 du 15/12) : le mode
  mémoire est écarté. Même montée du temps GPU avant la mort (18,5 → 39 ms, f2220 → f3000), VRAM 3 400 / 7 379 Mio.
  Samro2364 était en `import` depuis 0.6.7 pour un ancien problème de RAM. **Point commun des trois runs avec marques
  de draw** (`-173511`, `-002410`, `-190928`) : au rapport final, le premier draw non fini est le même, vs
  `b0bfec4affd163d9` fs `f082618a76628db3`, indirect sans compteur (« at most 1 »), arguments écrits par le GPU. Son
  VS n'a ni boucle ni opération de subgroup (SPIR-V du corpus) : seul un nombre d'instances ou de sommets aberrant
  peut le rendre si long. Précédents : le 26/11, un draw d'étincelles avec `0x7f000110` instances bloquait le GPU 3 s
  (`vk_ind_read.c`) ; le 29/11, la vue jaune venait d'un nombre d'instances Niagara faux. Sur la RX 6650 XT, le pin
  de subgroup à 32 ne vaut que pour le compute (stages `0x20`) : les shaders graphiques tournent en 64. Test suivant :
  `ORBITALS_IND_READ=b0bfec4a` (+ `TRACE=perf`, `GPU_CRUMBS_DRAW=1`) : lignes `indd:` (instances CPU et GPU de ce
  draw à chaque frame) et `indbad:` au-delà d'un million.
- **Résultat (16/12, ZIP `orbitals-diagnostic-20261215-232446`, `0.6.19-21-gd458417`, `memory = import`, RX 6650 XT,
  pilote 26.11.2) : cause du blocage trouvée.** À f55271, le draw vs `b0bfec4a` (arguments à `0xf00ea8050`) a
  **`instanceCount = 0xffffffff` et `firstInstance = 0xffffffff` côté GPU**. La guest memory disait 32 instances.
  Ligne `indbad:` : les arguments ont été écrits par le GPU dans la même soumission (717411). Le GPU dessine donc
  4,3 milliards d'instances, ne finit pas, et le pilote perd le périphérique (`FATAL: vk: upload submit failed (-4)`,
  `VK_ERROR_DEVICE_LOST`). Les marques le confirment : `b0bfec4a` est entre la dernière marque finie et la dernière
  commencée. Dans les 187 frames précédentes, le GPU y écrivait des comptes sains (32, 96, 128). Les deux mots à
  `0xffffffff` en même temps ressemblent à un résultat « vide » (un minimum initialisé à ~0 que rien ne baisse, ou
  un remplissage à -1 non réécrit). Le programme compute qui écrit ces arguments n'est pas encore identifié. Prochain
  diagnostic à écrire : à l'apparition d'un `indbad:`, nommer les dispatches, copies et remplissages de la
  soumission qui écrivent l'adresse, avec la clé du programme, puis relire ce compute dans le corpus SPIR-V (atomiques
  min/max, REDUX/MATCH, voies sorties, subgroup 32 contre 64 sur AMD).

### 12-13 décembre 2026 — polygones noirs en coop avec 0.6.18 ; 0.6.19 revient à `rec`

- Statut : **corrigé à vérifier**. Une occurrence avec 0.6.18 (attente coupée par défaut), RTX 4080, coop avec un
  invité navigateur en joueur 2, siège du canonnier dans les astéroïdes : grands polygones noirs étirés, dans une vue
  puis l'autre. Dump Maj+F9 : déjà présents dans la passe de profondeur 371 (286 draws instanciés, vs
  `e44ac00c9192def0`, sans fs), dont les données d'instance viennent de storage buffers écrits par les compute des
  passes 364-370. Hypothèse : le jeu réécrit les storage buffers qu'il remplit sur le CPU pendant que le replay et le
  GPU ne les ont pas encore lus ; la copie à la soumission ne couvre que les uniforms.
- Deux runs `rec-ab` au même endroit (environ 6 et 3 min, le second avec l'invité) : rien. Pas une preuve.
- 0.6.19 (#103) remet `rec` par défaut et publie #101 (shuffles quad des fragment shaders, pour les points blancs
  AMD). Run de contrôle RTX 4080 : 30 fps, rien de vu.
- Prochain pas : copier à la soumission les storage buffers écrits par le CPU, puis repasser `SUBMIT_CATCHUP=0`.
- Correction du 13/12 (lecture du code, Kiro) : le replay ne lit pas les storage buffers sur le CPU. Un SSBO aligné est
  lié directement au pool ; seul un SSBO non aligné passe par une copie (`bind_range`, scratch). En mode `import`
  (Samro2364), le GPU lit la mémoire du jeu à l'exécution. En mode `mirror` (défaut auto sur GPU dédié, le vieux PC
  du mainteneur), `mirror_sync` choisit à l'enregistrement les pages écrites par le CPU, puis une copie GPU les lit
  dans la mémoire du jeu quand le prologue s'exécute. Dans les deux cas la fenêtre de course va jusqu'à l'exécution
  GPU, aussi avec `rec` ; sans attente, elle s'allonge. La copie « à la soumission » viserait donc les pages des
  miroirs, pas les bindings SSBO. Mesure : `ORBITALS_MIRROR_RACE=1` (#108).
- Mesure du 13/12 (#108, i7-4790K + RTX 2060 Super, mode `mirror`, `rec`, ZIP `orbitals-diagnostic-20261213-114309`) :
  - **La course existe avec `rec`.** Scène légère : 120-170 pages sur environ 3 000 synchronisées toutes les
    60 frames, réécrites par le CPU entre la synchronisation et la fence. Chapitre 6 lourd : 19 000-24 600 pages sur
    80 000-90 000 (environ 25 %, 75-96 Mio par 60 frames, soit 1,3-1,6 Mio par frame), dans presque toutes les
    soumissions.
  - Borne haute : un changement n'importe où dans la page de 4 Kio compte, et l'écriture peut venir après la copie
    GPU. La mesure ne dit pas encore si la copie a pris les nouveaux octets.
  - Deux morts d'un personnage en écran partagé sur ce PC : pas de blocage GPU (le blocage de Samro2364 est en mode
    `import`, AMD).
  - Suite : `ORBITALS_MIRROR_RACE` relit maintenant dans le prologue les octets que la copie GPU a pris (#108) ; une
    page « copied by the GPU with newer bytes » est une vraie course, « rewritten only after the copy » est sans effet.
  - Résultat (ZIP `orbitals-diagnostic-20261213-120206`, `0.6.19-16-ga6f7188`, même PC, `rec`) : **course réelle mais
    rare**. Pages copiées par le GPU avec des octets plus récents qu'à l'enregistrement : 0 à 5 toutes les 60 frames
    en régime établi, 41 à 62 lors des changements de scène, sur 2 000 à 100 000 pages vérifiées. Soit au plus
    quelques pages de 4 Kio par seconde, réparties sur 1 à 32 parts.
  - Pages réécrites après la copie seulement : 0 à 500 par 60 frames dans ce run, contre 19 000-24 000 au run
    précédent dans la même scène. Ce chiffre dépend fortement de la partie : ne pas s'en servir.
  - Incertitude : une page « en retard » peut aussi venir d'un write-back GPU d'une soumission précédente arrivé
    entre la synchronisation et la copie (octets alors corrects). Le compteur ne les distingue pas.
  - Lecture : compatible avec un artefact rare comme les polygones noirs (une occurrence). Correctif possible :
    copier ces pages sur le CPU au moment de la synchronisation (staging), puis staging → miroir. Coût estimé :
    toutes les pages écrites par le CPU, environ 1 400 par frame au chapitre 6 (5,6 Mio), sur le thread du replay.
    Ne couvre pas le mode `import` (Samro2364).
- Enregistrement en série (même run, `ORBITALS_TRACE=perf`, ~8,2 fps) : environ 360 ms par seconde. Les soumissions
  avec occlusion en font 34 % (~2 par frame, 2 790 draws chacune, ~15 ms par frame), les autres 66 % (~27 par frame,
  105 draws en moyenne, ~29 ms par frame). Aucune ne change de file. Mettre les soumissions avec occlusion en
  parallèle gagnerait au plus ~7 ms par frame avec deux threads. Les autres pourraient déjà passer par
  `ORBITALS_REPLAY_PAR`, mais elles sont petites.

#### 13 décembre 2026 — vérifier l'attribution du compteur `MIRROR_RACE`

- Statut : **vérifié dans le code**, occurrence en jeu non mesurée. Build Windows `47bc1d3`,
  [run 49056490742](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49056490742), PR #108.
  `race_cb` classe une page modifiée comme réécrite par le CPU si `page_dirty` est vrai. `page_dirty` lit la génération
  commune `gen_chunk`, que `vk_gpu_written_stamp` peut aussi avancer, puis traite un résultat WriteWatch indisponible
  comme positif. Le compteur « CPU » peut donc inclure des pages modifiées par un retour GPU.
- Pour attribuer les écritures, comparer la génération CPU (`cpu_gen_chunk`) et conserver un état inconnu pour les
  pages sans mesure fiable. Même avec l'attribution exacte, un changement entre enregistrement et fence ne dit pas
  quels octets la copie GPU a lus ni s'il concerne les SSBO de la passe 0371. Confirmer sur les plages du draw.

### 12 décembre 2026 — `ORBITALS_SYNC_LATE` (attente une frame plus tôt) : écarté

- Statut : **écarté** (une mesure). PR #97 (fermée), build `0.6.18-19-gab2c6a7`, i7-4790K + RTX 2060 Super,
  chapitre 6 puis chapitre 10, `ORBITALS_AB=30`, `ORBITALS_SYNC_LATE=ab` (idée du GPU overlap de LAS Recomp).
- Aucun gain : -0,4 à +2,2 ms sur les 3 fenêtres de part et d'autre de chaque bascule. Les attentes raccourcies
  (18 000, presque toutes avant la fin de leur frame) ne changent rien : le débit du replay et du GPU limite déjà, une
  frame d'avance de plus ne fait que remplir la file. `frame bound` n'a jamais attendu.
- Artefact : le texte de quête perd des lettres pendant tout le run (« FOUILLER LA ZONE » affiché « OUILLER LA ONE »,
  capture F9 au chapitre 10), sans doute le cache de glyphes réécrit par le jeu pendant que le GPU le lisait encore,
  puis gardé tel quel.
- Ne pas reprendre sans une copie à la soumission des données que le jeu réécrit (storage, uploads de texture), et
  seulement si le replay cesse d'être la limite.

### 12 décembre 2026 — références Recompia (`2a82421`) pour le replay et les saccades

- **Vérifié dans le code.** `resolve_once` mémorise la résolution de l'identifiant de texture et du
  sampler, avec invalidation quand la génération ou les pools changent. Leur journal de la 0.4.0
  rapporte 4,2 → 1,0 résolutions par draw sur PC. La lecture du mot uniforme précède toujours leur mémo.
  Chez nous, partager aussi cette lecture entre choix de la variante fragment et descripteur du même
  draw. Mesurer les lectures et le temps de préparation, puis comparer le rendu sur capture.
  [Résolution Recompia](https://github.com/Dittobyte/Recompia/blob/2a824216f36a09c0e7562a38e7f30883f37a192d/runtime/src/gfx/nvn/nvn_replay_textures.cpp#L43-L67)
- **Vérifié dans le code.** `compute_prewarm` enregistre le shader compute avec son layout et le place
  en tête de file au démarrage. C'est une référence pour préchauffer nos compute déjà rencontrés.
  Mesurer les pics de première utilisation et le coût au démarrage.
  [Préchauffage Recompia](https://github.com/Dittobyte/Recompia/blob/2a824216f36a09c0e7562a38e7f30883f37a192d/runtime/src/gfx/nvn/nvn_prewarm.cpp#L364-L385)
- **Hypothèse à vérifier.** Recompia documente une attente de `vkQueueSubmit2` pendant un gros import
  de mémoire hôte et importe les gros pools par fenêtres. Orbitals diffère déjà la création de certains
  pools jusqu'au premier usage. Horodater imports et soumissions au même endroit dans le log avant de
  rattacher cette piste aux pauses d'entrée ou à la fence de f1414.
  [Imports Recompia](https://github.com/Dittobyte/Recompia/blob/2a824216f36a09c0e7562a38e7f30883f37a192d/runtime/src/gfx/nvn/nvn_gpu_pool.cpp#L68-L80)
### 15 décembre 2026 — DKB low-spec (`evolis-game`, `f32d8f9`, v1.3.4) : comment ils affichent 60 fps

- Statut : **lu** (README et `JOURNAL_OPTIMISATIONS_DKB.md`). **Aucune licence** : idées seulement, rien à copier.
  Même runtime d'origine que nous (totk-pc-recomp, variables `TOTK_*`, `recomp/` identique).
- Leurs « 52-74 fps » sur Vega 7 (Ryzen 5 7530U, iGPU, mémoire unifiée, donc pas de miroir à synchroniser) sont des
  images générées : 26-30 fps réels avec `frame_gen` 2x ou 3x. Le reste vient de coupes de qualité en options :
  ombres décimées dans `walk()`, cubemap une frame sur N (`CUBEMAP_RATE`), `SMAA_BYPASS`, résolution interne auto,
  ASTC vers BC3, 720p au départ.
- Méthode reprenable : `DKB_SKIP_DRAWS=1` (aucun draw graphique) mesure le plafond CPU du jeu seul (chez eux
  14,3 ms de CPU et 10,4 ms de computes). Chez nous, la même mesure au chapitre 6 sur le 4790K dirait quelle part
  des 81-111 ms vient du jeu lui-même et quelle part du replay et du miroir. `split_draws = 0` les faisait passer de
  22,4 à 13,7 fps : les envois en petits lots laissent le GPU travailler pendant que le CPU enregistre.

### 15 décembre 2026 — Recompia 0.25.5 (`2b26041`) : miroir VRAM et résultats GPU gardés en VRAM

- Statut : **lu dans le code** (GPL-3.0, Pokopia, Switch 2, NVN2 comme nous), rien de mesuré chez nous.
  `runtime/src/gfx/nvn/nvn_gpu_pool.cpp`, `nvn_pool_residency.cpp`, `nvn_mirror_cap.h`.
- Comme nous, Recompia garde une copie VRAM des pools (« pool copies »). Elle est plafonnée à min(2 Gio, ¼ de la
  VRAM), et il n'y en a pas sous 3,5 Gio ni sur un iGPU. Sous 8 Gio, la copie est un buffer sparse lié par granules
  de 2 Mio. Selon eux, l'idée vient de pokopia-native (MIT, `vk_mem.c`). Leur #693 décrit une RTX 2060 limitée par
  le GPU à 25-76 ms par les lectures PCIe des pages chaudes. Leur réponse, la résidence : toute lecture de sommets,
  d'indices ou d'uniformes est servie par la copie, et les pages chaudes sont recopiées une fois par soumission.
- **Différence avec nous sur les écritures du GPU (`compute_out_lazy`, défaut on)** : un résultat de compute reste
  dans la copie VRAM après sa soumission. Ses pages sont marquées « plus récentes dans la copie » et protégées
  (`PAGE_NOACCESS`). Les lecteurs GPU lisent la copie. Le premier accès CPU fait une faute : le handler attend la
  soumission qui a écrit le résultat et le recopie (`out_fetch`) avant que le CPU continue. Une page que le CPU a lue
  une fois repasse en recopie à la fin de chaque soumission. L'ordre est celui de la console, sans fusion par
  octets ni page retenue. Le coût est une attente du thread du jeu au premier accès.
- Pour notre bug du miroir (pages Niagara écrites par le CPU et par le GPU), c'est une alternative à la fusion GPU
  proposée plus haut. Avant d'en tirer quoi que ce soit, mesurer combien de pages Niagara le CPU touche par frame :
  si c'est chaque frame, on retombe sur la recopie par soumission.

### 15 décembre 2026 — FASTFusion-Recomp (fork de LASRecomp) : mémoire GPU sans miroir

- Statut : **lu dans le code** (`hcc35980-ai/FASTFusion-Recomp` `df092ec`, MIT), rien de mesuré chez nous.
  C'est un autre jeu, FAST Fusion 1.4 (Switch 2, moteur maison de Shin'en, 60 fps sur la console). Les 30 fps et
  plus sur Android (Snapdragon 8 Elite, mémoire unifiée) concernent ce jeu, pas Orbitals (Unreal, Niagara GPU).
- Leur choix mémoire (`runtime/nvn/vulkan/exec.c`) : pas de miroir VRAM persistant, pas de write-watch, pas de
  recopie fusionnée. Les données que le CPU écrit pour une soumission (constantes, sommets) sont copiées à
  l'enregistrement dans un anneau transitoire de blocs de 64 Mio, en VRAM visible du CPU si la carte a le
  resizable BAR, sinon en mémoire système (environ 1 ms de GPU en plus par frame sur une 3080 Ti). La mémoire
  globale des shaders (LDG/STG) reste le tas du jeu importé tel quel (`VK_EXT_external_memory_host`), donc les
  écritures GPU tombent directement en guest memory.
- Le vieux PC du mainteneur n'a pas le resizable BAR (Z97 : tas 2 DEVICE_LOCAL|HOST_VISIBLE de 214 Mio), donc
  l'anneau y serait en mémoire système. Idée à évaluer pour Orbitals : copier à l'enregistrement les petites
  plages CPU par soumission au lieu de synchroniser des pages entières du miroir. C'est un changement
  d'architecture, à mesurer avant tout engagement.

### 12 décembre 2026 — LASRecomp v0.6.3 : résolution des textures et tests à froid

- Statut : **vérifié dans le code**, gain Orbitals à mesurer. LASRecomp v0.6.3 `36af228`, Orbitals `d237b71`.
  LASRecomp (NVN1) fournit déjà à Orbitals le modèle du thread d'enregistrement Vulkan et plusieurs briques
  (swapchain, formats, ASTC, WriteWatch). Les chemins de traduction NVN1 et SM86/NVN2 diffèrent.
- [LAS conserve les descripteurs fragment déjà résolus](https://github.com/peiikai/LASRecomp/blob/36af2283e85cbe3d91d4569f0691882db5460fc8/runtime/nvn/vulkan/exec.c#L5862-L5902)
  pour la suite du draw. Dans Orbitals, commencer par partager le handle lu par `fragment_sampled_variant` et
  `bind_resources` pour la même ressource fragment pendant le même draw. Garder la résolution de la vue finale
  et les barrières là où elles sont, puis vérifier les handles dans un replay du chapitre 6 et comparer les images
  et le temps actif du replay. Le cache de sets de LAS utilise des offsets UBO dynamiques, déjà essayés chez nous
  avec `ORBITALS_DRAW_CACHE` (régression dans cette scène).
- [LAS #993](https://github.com/peiikai/LASRecomp/pull/993) distingue cache pilote froid/chaud et préwarm applicatif
  actif/inactif. Sur leur RTX 3080 Ti, liste préparée, la bibliothèque de pipelines n'a rien gagné (2 misses,
  200 contre 205 ms à froid). Leur test change une constante de spécialisation inutilisée pour forcer un miss
  pilote, à vérifier par pilote. Pour un futur test du préwarm compute Orbitals, utiliser des caches de test isolés
  et relever par pipeline la durée de construction et l'attente du premier dispatch. Les temps de LAS ne sont
  pas des mesures d'Orbitals.
- La v0.6.3 de LAS corrige un crash lié à une vue de texture de secours évincée de son cache. Le chemin équivalent
  dans `vk_exec_view.c` crée ses vues de secours dédiées. Ce correctif LAS ne s'applique pas à ce chemin.

### 12 décembre 2026 — 0.6.17 : pipelines propres, anneau d'occlusion, capture de la tache manquée

- Statut : **vérifié** pour les pipelines ; **hypothèse** pour l'occlusion ; **capture manquée** pour la tache. Deux
  diagnostics du mainteneur (`orbitals-diagnostic-20261212-131701.zip`, i7-4790K + RTX 2060 Super ; `-132705.zip`,
  i7-13700KF + RTX 4080), 0.6.17, runs A/B de `ORBITALS_SUBMIT_CATCHUP` (entrée « coût de l'attente » ci-dessus).
- Pipelines : aucune attente en 0.6.17 (`pipe_waited 0`, `oneshot_waited 0`, préwarm 743 pipelines en 735 ms) ; la
  famille #25/#67 ne se manifeste pas sur ces deux PC.
- Occlusion : l'anneau (`OQ_N` 4096, `vk_exec_xfer.c`) sature dans les segments lourds (chiffres de l'entrée
  précédente : jusqu'à 269 181 et 1 033 685 draws non comptés en 10 s). Exemple, `131701` ligne 2241 : environ
  54 000 rapports par seconde, 97 % lus à zéro dans la vue gauche, 7 % dans la vue droite. Effet sur les FPS non
  mesuré : il faut d'abord rendre `OQ_N` réglable, puis un A/B dans une même partie.
- Les frames de 77 à 124 ms du 4790K sont celles des blocs **avec** l'attente ; le replay seul prend environ 22 ms
  (`tools/run/ab.py`). Le 4080 n'est pas à 30 fps : 17,5 à 26,5 fps selon le bloc (37,6 / 53,0 ms).
- Tache du chapitre 12 (`132705`) : le réglage était bon (`capture_fs = f20a4a9373658c9c`,
  `ORBITALS_DUMP_DRAWS=f20a4a9373658c9c`) mais aucune capture n'a été déclenchée (aucune ligne `capture:` dans le
  log). Refaire face à la tache (plafond du vaisseau, vue gauche) : F7 (ou Ctrl+F9) pour les passes du fs, une fois
  avec la tache et une fois propre.
- Les pics de 2,5 s (`131701`, f1017) et 1,5 s (`132705`, f1510) : cause non établie (voir l'entrée précédente).

### 10 décembre 2026 — chapitre 12, tache claire au plafond du vaisseau (vue gauche)

- Statut : **hypothèse**, rattachée au bug visuel unique (traînées du chapitre 8, ciel orange) selon le mainteneur
  (14/12). RTX 4080, 0.6.15, dumps Maj+F9 d'une frame boguée et d'une frame propre.
- La tache apparaît dans la passe de lumière (fs `512970f6b6995faa`) et vient du masque d'ombre projeté par fs
  `f20a4a9373658c9c` depuis une carte d'ombre d16 1024x1024. Aucune passe de la frame n'écrit cette carte, dans
  la frame boguée comme dans la propre : la différence est sans doute dans son contenu.
- Occlusion écartée (taux de lectures nulles identique aux frames propres).
- Prochain test : F7 avec `capture_fs = f20a4a9373658c9c` (ce hash seul : F7 ne garde que 2 passes) pendant la
  tache, et un F7 propre, pour comparer les deux cartes d'ombre (Maj+F9 ne copie pas les textures de profondeur).

### 12–13 décembre 2026 — rectangles et triangles dans une vue du vaisseau

- Statut : **reproduit**, première passe atteinte isolée dans le dump, cause racine à vérifier. 0.6.18, RTX 4080
  pilote 616.92, i7-13700KF, fenêtre 3840×2160, attente `SUBMIT_CATCHUP` désactivée. Session `20261212-233543`
  et diagnostic `20261213-000554`. Les cinq captures montrent un aplat ou des triangles dans l'une des deux vues,
  qui change d'une capture à l'autre. Le HUD reste lisible sur la zone atteinte.
- Dump 4, frame 45050 : le motif est déjà dans la profondeur de scène `D32FS8` (`tex699`) après la passe 0371,
  première passe qui lie cette profondeur dans le dump. Elle ne contient que des draws de profondeur avec
  le VS `e44ac00c9192def0`, sans FS. Le motif reste dans les passes 0385 et 0424 qui lisent cette profondeur.
  Dumps 2 et 5, entrées 4 des passes 0658 et 0747 : le FS ciblé `f20a4a9373658c9c` reçoit déjà le défaut dans
  `tex699`. La D16 d'ombre (entrée 6) est une autre texture. Les images F9 et les dumps ne sont pas la même frame.
- Piste à trancher : dans le dump 4, les dispatches 0367–0368 écrivent les trois SSBO consommés par le VS en 0371,
  et 0370 réécrit le premier. Vérifier leurs plages et la visibilité compute → vertex, puis les données de
  géométrie lues par les draws de profondeur. Le dump établit la chaîne de dépendance sans isoler le draw fautif.
- Performance : fin de session normale, dernière fenêtre 30 fps (1 % bas 27,2). Les pics de 8,88 / 21,17 / 9,41 s
  coïncident avec l'écriture des trois dumps Vulkan, sans worker de pipelines occupé aux avertissements de fence.
  Deux pics hors dump, f4983 à 1,30 s et f46068 à 1,16 s, restent sans cause établie.

### Repères de méthode (décembre 2026)

- Maj+F9 à 3840x2160 écrit environ 1,9 Go de PNG et gèle le jeu une trentaine de secondes : ce n'est pas un bug.
- Anneau d'occlusion plein (`OQ_N` 4096) : jusqu'à 230 000 segments non comptés en 10 s pendant une séquence à
  8 fps (12/12, i7-4790K). Piste pour les FPS, à mesurer en A/B dans une même partie (`ORBITALS_AB`).
- Issue #63 : un commentaire proposait `iex (irm …)` vers un domaine inconnu (malware). Ne jamais lancer une
  commande collée dans une issue ; le rapport de manette de ce compte n'est pas fiable.

### 15 décembre 2026 — capacité des requêtes d’occlusion sur le 4790K

- **Reproduit** sur la branche `test/ch6-occlusion-capacity`, build Windows `9ce9026` issu de #132
  (`0417289`), i7-4790K, RTX 2060 SUPER, pilote 621.01. Deux joueurs virtuels, reprise normale sur copies
  de sauvegardes, caméras fixes, sans génération d’images. Un lancement par scène avec `ORBITALS_OQ_LARGE=ab`,
  `AB=10`, `OCCLUSION=log`, `TRACE=perf`, replay parallèle à deux threads. Même allocation de 16 384
  requêtes, limite de 4 096 en A et 16 384 en B. Fenêtres complètes de 60 images hors transitions A/B.
- Chapitre 6, `PumpHulk_Entrance`, `WB_MIRROR=after`, après f2880. A (600 images) 111,36 ms soit 8,98 FPS,
  B (960) 82,84 ms soit 12,07 FPS (+34 %). Replay de 45,80 à 33,12 ms, GPU de 37,74 à 29,47 ms.
  Sur des intervalles de 10 s, plus de 300 000 dessins non comptés en A contre zéro en B. À f3601 en A,
  13 543 dessins soumis contre 10 607 à f4201 en B. Les deux vues apparaissent sur les captures.
  Pic de 207,10 ms en B. Gain local, stabilité à 30 FPS non atteinte.
- Chapitre 8, `Checkpoint_ShipGraveyard_FromSettlement`, `WB_MIRROR=wait`, après la cinématique et f3060.
  A 53,39 ms (18,73 FPS), B 52,61 ms (19,01 FPS), 540 images par mode. Aucune saturation dans ces fenêtres.
  Écart trop faible pour conclure à un gain. Ne pas comparer directement les deux chapitres pour évaluer `wait`.
- Chapitre 6, autre lancement fixe avec `OQ_LARGE=1`, `WB_MIRROR=wait`, `REPLAY_PAR_THREADS=3`,
  `REPLAY_PAR=1`, `TRACE=perf`, sans journal d’occlusion. f2881–3540, 660 images, 81,37 ms (12,29 FPS),
  pic 343,21 ms, replay 31,64 ms, GPU 29,32 ms. À f3540 le rendu attend les fences 24,15 ms par image.
  Les temps se chevauchent. À f3001 le premier gros envoi (8 046 dessins) commence à +36,9 ms.
  Prochaine mesure utile : distinguer dans ce délai l’attente du GPU, celle des callbacks de fin de
  soumission et le travail du jeu. Vérifier en déplacement et sur les dix autres chapitres avant généralisation.
- Prototype de fusion par octet sur GPU testé hors jeu sur cette RTX, aucune différence sur 4 194 292 octets
  et 12 octets de garde. Intégration, synchronisation des pages et gain en jeu restent à vérifier.

### 15 décembre 2026 — coût des recopies du miroir sur le 4790K

- **Mesuré** sur `test/ch6-occlusion-capacity`, RTX 2060 SUPER, chapitre 6 fixe en écran partagé,
  `OQ_LARGE=1`, `REPLAY_PAR=1`, `REPLAY_PAR_THREADS=3`, `WB_MIRROR=wait`, `TRACE=perf`, sans génération d’images.
  Avec `9ce9026` et `TRACE_TL=1`, sur les 600 images de la ligne f3600, le GPU travaille 31,1 ms dans une image de
  83,3 ms. Dernier envoi Vulkan à +58,7 ms, fin GPU à +80,8 ms. Sur trois lignes de 3 000 valeurs en jeu,
  `wm_done` représente 9,50 s sur 10,85 s cumulées dans les callbacks, `oq_cb` 1,23 s. Adresses résolues
  par la table COFF du même exécutable. Ces durées sont en partie masquées par le travail des autres threads.
- **Écarté comme levier de FPS** sur `b0a55d1` ([build Windows](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49526002440)).
  `WB_SIMD=ab`, `AB=6`, f2881–4380, fenêtres entières de 60 images. Scalaire 660 images à 80,20 ms (12,47 FPS),
  SSE2 600 à 80,08 ms (12,49 FPS). Sans les deux fenêtres avec capture, 80,00 et 79,67 ms. Conserver désactivé.
  Les fonctions isolées ont passé 65 536 masques de 16 octets et 10 000 cas de longueurs et décalages variables.
- **Piège de mesure** : `ctl checkpoint ColourHulk_Entrance` à f436 a écrit la sauvegarde, mais Continuer a rouvert
  la grotte, avec les deux champs revenus à `PumpHulk_Entrance`. Essai exclu du chapitre 4. Préparer sur une copie
  les deux noms avant démarrage et identifier la scène sur la capture.

### 15 décembre 2026 — deux joueurs, un point de mesure par chapitre sur le 4790K

- **Mesuré** sur la même machine. `b0a55d1`, réglages ci-dessus, `WB_SIMD=0`, sans `TRACE_TL`.
  Copies locales indépendantes, reprise par le menu avec deux manettes virtuelles. Une prise par point,
  sans déplacement volontaire. Fenêtres complètes de 60 images à partir de f3061, dernière capture vérifiée.
  Les temps GPU sont inclus dans la chronologie de l’image, ne pas les additionner au temps de rendu.
- Pour éviter de rejouer deux essais déjà disponibles, chapitre 6 issu des blocs A du comparatif SIMD
  (f3061 et suivantes) et chapitre 8 des blocs B de l'essai de capacité sur `9ce9026` avec **deux** threads.
  Les comparaisons entre chapitres sont donc indicatives. Chapitre 1 à `SettlementInterior_Intro`,
  chapitre 11 à `TogenBossFight_Part1_TogenChase`. La cinématique d'entrée du 11 à 29,71 FPS est exclue.

| Chapitre | Images | FPS | Moyenne (ms) | GPU (ms) | Pic (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 1 260 | 15,56 | 64,29 | 27,04 | 131,48 |
| 2 | 1 260 | 14,07 | 71,05 | 30,89 | 127,62 |
| 3 | 600 | 14,46 | 69,14 | 25,91 | 93,64 |
| 4 | 600 | 14,49 | 69,03 | 29,83 | 112,39 |
| 5 | 600 | 16,07 | 62,21 | 21,35 | 128,94 |
| 6 | 480 | 12,44 | 80,37 | 29,65 | 169,21 |
| 7 | 1 260 | 19,93 | 50,17 | 29,48 | 100,75 |
| 8 | 540 | 19,01 | 52,61 | 20,57 | 108,02 |
| 9 | 600 | 19,36 | 51,64 | 20,26 | 97,98 |
| 10 | 600 | 15,80 | 63,28 | 32,34 | 124,87 |
| 11 | 660 | 14,77 | 67,70 | 25,91 | 1 245,27 |
| 12 | 600 | 18,00 | 55,55 | 22,15 | 96,14 |

- Chapitre 11 en vue commune et en mouvement. À f3118, 1 245,3 ms dont 587,6 ms bloquées sur la création
  de pipelines. Cette pause est comprise dans la moyenne. Comparer à cache chaud avant d'attribuer tout
  le pic à la compilation. Les autres points sont des scènes en écran partagé, sans parcours complet.
- Aucun point ne garantit 30 FPS. Prochain profil à cibler au chapitre 6, entre la fin des attentes de la frame
  précédente et le premier envoi de plusieurs milliers de dessins. Distinguer préparation CPU, temps en file du
  replay et intervalle sans commandes côté GPU. Au chapitre 10 le GPU seul approche déjà les 33,33 ms.

### 15 décembre 2026 — synchronisation des retours GPU, branche `test/ch6-occlusion-capacity`

- i7-4790K, RTX 2060 SUPER, Windows, pilotes NVIDIA 621.01. Sur copies locales, deux joueurs, caméra fixe,
  `TRACE=perf`, `AB=8`, `OQ_LARGE=1`, `REPLAY_PAR=1`, `REPLAY_PAR_THREADS=3`, `WB_MIRROR=wait`, `WB_SIMD=0`,
  sans génération d'images. Comparaisons dans un lancement par scène, fenêtres de 60 images sans bascule.
- **Écarté pour les FPS** au chapitre 6, `b14bc60` ([build](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49588073504)).
  `OQ_BATCH=ab`, `OCCLUSION=log`, f2881–4560. A par opération 660 images à 79,77 ms (12,54 FPS),
  B par groupes de même fence 840 à 78,98 ms (12,66 FPS). Replay 31,33 → 30,11 ms, GPU 29,25 dans les
  deux modes, attente de fence du rendu 21,45 → 23,03 ms. Deux vues présentes dans les captures.
  En transition vers la grotte, une attente de 1 s a expiré et deux relevés ont compté 3 621 puis 3 594
  dessins perdus par saturation en A. Plus de saturation en régime établi. Le test C isolé des groupes
  (Vulkan simulé) a comparé 2 048 000 segments au compteur de référence. Option laissée désactivée.
- **Mesuré, gain faible** sur `81b14ff` ([build](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49590101125)).
  `OQ_BATCH=0`, `WB_SPLIT=ab`. Sous Windows/NVIDIA uniquement, B permet à une partie intermédiaire d’attendre
  sur un sémaphore de timeline signalé après les recopies CPU. La soumission finale vérifie toujours la dépendance
  côté CPU. Ne pas étendre à RADV (historique de perte de périphérique avec les liaisons sparse).
  Test local avec signaux simulés, 3 200 000 décisions, dont 194 112 attentes déportées, ordre final conservé.
  - Chapitre 8 f3061–4560, A 480 images à 50,72 ms (19,71 FPS), B 840 à 49,54 ms (20,19 FPS).
    Replay 17,36 → 15,68 ms, attente du rendu 13,19 → 14,80 ms, GPU 20,57 → 20,53 ms.
    Captures avec les deux vues et le décor. Aucun blocage relevé.
  - Chapitre 6 f2881–4560, A 660 images à 79,68 ms (12,55 FPS), B 840 à 78,18 ms (12,79 FPS).
    Replay 30,51 → 30,05 ms, attente du rendu 22,97 → 22,74 ms, GPU 29,38 ms dans les deux modes.
    Pic 150,97 → 172,70 ms. À nouveau une attente de 1 s expirée pendant le chargement, avant la mesure.
    Sortie normale des deux lancements. Les écarts ne justifient pas un changement de défaut.
- **Diagnostic reproduit** sur `e719c2b` ([build](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49592530268)).
  Chapitre 6, `SYNC_SPAN=1`, `TRACE=perf`, optimisations expérimentales de cette entrée coupées. Un intervalle
  sur dix, entre deux marqueurs de présentation. Sur 82 intervalles de f2940 à f3750, **82 avec deux attentes
  d'enregistrement de plus de 5 ms**. Médianes des temps depuis la présentation précédente, en ms :
  fin de l'attente de l'autre thread +23,68, première soumission +24,00, soumission avec occlusion +41,99
  (attente d'enregistrement 12,17), seconde grosse soumission +63,71 (15,62), présentation +84,39.
  Exemple f3001 dans la trace perf, 8 060 et 2 524 dessins. Ces intervalles incluent le coût de la trace.
  - Moyennes, durées des appels ramenées aux bornes de chaque intervalle : SyncWait 42,27 ms et attente
    après soumission 32,41 ms, dont 7,72 ms communes, soit 66,96 ms d'union dans 86,16 ms. Ce temps peut
    recouvrir du travail utile sur un autre thread. Ce n'est pas une économie possible de 66,96 ms.
  - Limite vérifiée : `FENCE_EARLY` exige `mem_early_waits()`. Sous Windows, `plat_mem_poke` renvoie 0
    dans `runtime/platform/win32_mem.c`, donc `mem_trap_init` ne permet pas de bloquer la première lecture
    d'une page encore en cours d'écriture. Ne pas supprimer la dépendance sans isoler les données.
    Étape suivante : identifier les plages réellement consommées derrière les deux grosses soumissions
    et conserver les versions des pages lues pendant qu'une commande reste en vol, y compris les buffers
    de stockage et les mises à jour de textures. Recontrôler les polygones de la vue du tireur et les glyphes.

### 2026-12-15 — Cache de pipelines récents, chapitre 6

- **Écarté comme réglage par défaut** sur `test/ch6-occlusion-capacity`, `c06c40a`
  ([build Windows](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49595919936)).
  Idée du [cache de pipelines DKB](https://github.com/evolis-game/donkey-kong-bananza-pc-lowspec/blob/f32d8f91ae6e93d26ea122f901284dafe4c53436/runtime/vk_exec_draw.c#L227).
  Variante locale de 16 entrées par thread, distincte du cache de descripteurs.
- i7-4790K, RTX 2060 SUPER, PumpHulk_Entrance fixe, sans génération, OQ_LARGE=1, WB_MIRROR=wait,
  REPLAY_PAR_THREADS=3, WB_SIMD=0, TRACE=perf, ORBITALS_PIPE_RECENT=ab, AB=8. Un lancement,
  fenêtres homogènes de 60 images après f2880, expiration de 1 s au chargement exclue.
  A 660 images à 12,42 FPS (80,51 ms), B 840 à 12,73 (78,57 ms). Replay 31,22 → 30,37 ms,
  GPU 29,83 → 29,46 ms. Environ 24,7 % de réutilisation après échec du cache précédent sur huit
  lots de compteurs publiés pendant la scène. Deux captures cohérentes. Variations entre séquences
  supérieures au gain apparent. Ne pas répéter tel quel.
- Pour la suite, confronter les [barrières de calcul DKB](https://github.com/evolis-game/donkey-kong-bananza-pc-lowspec/blob/f32d8f91ae6e93d26ea122f901284dafe4c53436/runtime/vk_exec.c#L820)
  aux dépendances de ressources des deux soumissions ci-dessus. Conserver les barrières explicites.

### 15 décembre 2026 — synchronisation CPU/GPU, chapitre 6 en écran partagé

- **Mesuré** sur i7-4790K, RTX 2060 SUPER, PumpHulk_Entrance fixe, sans génération, OQ_LARGE=1,
  WB_MIRROR=wait, WB_SIMD=0, REPLAY_PAR=1, REPLAY_PAR_THREADS=3. Nouveau calcul sur la trace
  SYNC_SPAN de `e719c2b` (82 intervalles). L'attente de l'autre thread déjà en cours à la présentation
  se termine 23,69 ms après celle-ci en médiane. Le premier envoi commence ensuite 0,285 ms plus tard
  (p10 0,110, p90 0,373). Dans les 82 intervalles, l'attente de la grosse soumission tardive dépasse
  la présentation suivante. Les sondages courts de la même fence ne comptent pas comme cette attente.
- **Mesuré** sur `c06c40a`, PASS_TIMING=1, TRACE=perf,gfx, f3001–3600. En moyenne 10 599 dessins,
  371 passes et 232 dispatches. Le profil attribue 2,05 ms aux calculs, 0,32 ms à l'opération DISPATCH
  et 0,63 ms à BARRIER. Les passes 1920×1080 regroupent 31,51 ms. Ce diagnostic force le replay
  série et ajoute des horodatages. Il ne chiffre ni le gain de supprimer une barrière ni les FPS usuels.
  Garder les dépendances. Les démarrages sans shaders ou sans second joueur sont exclus.
- **Diagnostic reproduit** sur la branche `test/ch6-occlusion-capacity`, `1a6d381`
  ([build Windows](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49644325726)).
  SYNC_SPAN=1 + TRACE_TL=1 + TRACE=perf, sans PASS_TIMING, après expiration de 1 s au chargement pendant
  une compilation de pipeline. F3001–3600, 600 images à 80,33 ms (12,45 FPS), maximum 174,93 ms.
  Le nouveau journal [tl-fence](../runtime/gfx/vk/diag/README.md) distingue le temps GPU du traitement
  avant libération. Joindre par valeur de fence aux appels SYNC_SPAN, qui sont échantillonnés.
  - Sur les 60 intervalles échantillonnés, entre le signal observé et la libération de la soumission
    avec rapports, médiane 16,72 ms. Le second gros envoi arrive pendant ce délai dans les 60 cas.
    Sa propre durée GPU active médiane atteint 26,55 ms. Il reste 22,03 ms entre présentation et libération
    de cet envoi. Ces durées se chevauchent.
  - Vérification élargie entre les marqueurs 3000 et 3600. Sélection des paires de fences f et f+2
    avec durées GPU actives ≥1 et ≥10 ms respectivement, 600 paires. C'est une inférence hors des
    appels échantillonnés. Le second envoi précède la libération du premier dans 599 cas (médiane
    8,55 ms d'avance). Le GPU le commence entre 0 et 0,5 ms après cette libération dans 422 cas.
    Médianes de travail GPU 4,17 et 26,45 ms. Les horodatages calibrés restent approximatifs.
  - **Hypothèse** à isoler avant toute modification d'ordre. Mesurer par fence les durées de wm_done,
    oq_cb, la contention de gen_lock et la valeur attendue par wb_wait. Vérifier si la première partie
    de la seconde soumission touche réellement les mêmes pages. Ne pas attribuer toute la durée à une
    seule fonction ni la compter comme gain possible. OQ_BATCH, WB_SIMD et WB_SPLIT déjà testés.

### 15 décembre 2026 — fin de soumission et recopie, chapitre 6

- **Mesuré** sur `test/ch6-occlusion-capacity`, `e49caa1` ([Windows](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49647327647)).
  i7-4790K, RTX 2060 SUPER, PumpHulk_Entrance fixe à deux, OQ_LARGE=1, WB_MIRROR=wait, WB_SIMD=0,
  REPLAY_PAR=1, REPLAY_PAR_THREADS=3, TRACE=perf, TRACE_TL=1, SYNC_SPAN=1, sans génération.
  COMP_PRIO=ab, AB=8, Windows confirme les priorités 0 et 1. Fenêtres entières dans f3121–4080,
  après la montée du volume recopié et avant la compilation locale concurrente. Le chargement comporte
  une expiration de 1 s. Fin normale à 4892 images, 0 validation, échec shader ou dessin sauté.
- **Écarté comme réglage par défaut**. Deux blocs de 420 images. Normal 12,50 FPS (80,01 ms,
  max 170,37), au-dessus 12,30 (81,30 ms, max 154,65). Les écarts ne suffisent pas à établir un gain.
  Volumes médians fusionnés 1,50 et 1,48 Mo. Pour le premier envoi à priorité normale, coût médian
  de wm_done 15,04 ms dont 12,22 de fusion, 2,36 de vérification. L'attente de gen_lock (0,90 ms)
  est déjà incluse. Environ 15 148 appels oq_cb (RVA 0xe7130 vérifiée par COFF), 1,81 ms cumulées
  en médiane. Le second envoi (fence +2) attend explicitement le premier dans wb_wait sur une partie
  intermédiaire au moins 0,5 ms dans 410/420 cas en A et 375/420 en B. Durées médianes par image
  en comptant zéro sous le seuil 6,02 et 5,35 ms. La dépendance est confirmée, le caractère nécessaire
  de chacune des pages reste à vérifier.

### 15 décembre 2026 — écriture des octets modifiés du miroir

- **Mesuré** sur `test/ch6-occlusion-capacity`, `94a80e8` ([Windows](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49649615421)).
  Configuration de l'entrée précédente, priorité normale, WB_BITS=ab et AB=8. B parcourt les bits actifs
  des vecteurs mixtes et écrit les seuls octets modifiés, sans décoder leurs longueurs de séries comme
  WB_SIMD. Chemin désactivé par défaut. Test local du code extrait avec Zig sur 65 536 masques et
  10 000 cas de longueurs et d'alignements (sentinelles, pages, comptes et comparaison de la copie privée).
- Chapitre 6, après f2940, fenêtres complètes hors bascules, 840 images par mode, A 12,62 FPS à 79,21 ms,
  B 12,72 à 78,60 ms. Les temps médians des fenêtres sont de 77,42 et 77,48 ms. Pas de preuve d'un
  gain durable de FPS. Sous-ensemble f3121–4560 à volume médian similaire (1,50 Mo par grosse soumission),
  A 420 images à 12,35 FPS, B 840 à 12,72. Pics 217,23 et 187,31 ms.
  - Effet local net sur cette scène. Médianes de fusion 11,80 → 3,99 ms et de wm_done 14,54 → 6,31 ms.
    En attente de la première grosse soumission au moins 0,5 ms dans wb_wait, 400/420 → 2/840.
    L'intervalle entre le signal observé et la libération passe de 17,56 à 9,49 ms.
  - SYNC_SPAN, 42 et 84 intervalles. Au second gros envoi, médianes de délai avant début GPU
    9,72 → 4,92 ms et de durée entre premier et dernier horodatage GPU 28,56 → 31,92 ms dont
    26,34 → 26,49 ms actives. Après le dernier envoi Vulkan il reste 23,02 → 23,64 ms jusqu'à
    la fin GPU. L'économie sur la recopie ne se retrouve pas intégralement dans le temps d'image.
  - Les deux vues sont visibles dans les captures. Expiration de 1 s pendant le chargement. Fin normale
    à 4 892 images, zéro erreur de validation, échec de shader ou dessin sauté.
- Chapitre 8, Checkpoint_ShipGraveyard_FromSettlement, même build avec TRACE=perf seul, après f3060.
  A 480 images à 19,75 FPS (50,63 ms, pic 90,47), B 840 à 19,82 FPS (50,46 ms, pic 104,59).
  Les deux vues s'affichent, sortie normale à 4 652 images, aucun dessin sauté ou échec de shader signalé.
  Les captures ponctuelles des deux chapitres ne remplacent pas un parcours complet ni une comparaison console.
- **Décision** garder WB_BITS expérimental. Ne pas répéter le test de priorité ou la même comparaison de fusion.
  Pour la suite, identifier les parties de la seconde soumission qui occupent le GPU après le dernier
  vkQueueSubmit. Corréler leurs horodatages par partie aux tailles des passes sans forcer le replay série.
  Vérifier si les commandes coûteuses peuvent être enregistrées et envoyées plus tôt à ordre GPU constant.

### 15 décembre 2026 — après le dernier envoi Vulkan, chapitre 6

- **Mesuré** sur `test/ch6-occlusion-capacity`, `ff952a0` ([Windows](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49656468561)).
  PumpHulk_Entrance à deux, i7-4790K et RTX 2060 SUPER, 1080p sans génération. OQ_LARGE=1,
  WB_MIRROR=wait, WB_BITS=1, WB_SIMD=0, REPLAY_PAR=1, REPLAY_PAR_THREADS=3, TRACE=perf, TRACE_TL=1,
  SYNC_SPAN=1, PAR_PARTS=1, PAR_FINE=ab, AB=8. Après f2940, 840 images par réglage hors bascules.
  **Écarté** comme changement par défaut. A cible 384 dessins, 78,86 ms (12,68 FPS), pic 154,59.
  B cible 192, 78,70 ms (12,71 FPS), pic 200,06. Deux vues présentes. Une expiration de 1 s au
  chargement, sortie normale à 4892 images, 0 erreur de validation, échec shader ou dessin sauté.
- Les lignes par-chunk retardent le dernier envoi. Sur les grosses soumissions tardives (>10 ms GPU)
  hors échantillon de détail, 780 A et 772 B, médianes de délai après le dernier envoi 22,66 et
  22,46 ms. De la demande initiale à la fin GPU 36,87 et 36,76 ms, dont 26,33 ms GPU dans les deux cas.
  Avec journal détaillé, 60 A et 68 B, délais après le dernier envoi 20,39 et 19,81 ms. En médiane
  seulement 0,011 ms sans intervalle GPU mesuré dans ce délai. Les horodatages encadrent des commandes
  et peuvent inclure des attentes internes au GPU.
- A, les morceaux 6 et 7 (indices depuis zéro) isolés en groupes distincts portent l'essentiel du délai.
  Le 6, isolé 40 fois, 378 dessins, 6 dispatches, 191 passes 1920×1080, médiane 9,76 ms après envoi.
  Le 7, isolé 58 fois, 286 dessins, 31 dispatches, 121 passes dont 57 à 1920×1080, 9,82 ms.
  Le tampon final seul couvre 0,42 ms. En B les 13 morceaux au lieu de 8 se regroupent à l'envoi.
- Diagnostic distinct, REPLAY_PAR_OPLOG=1950,1981. Sur les 150 derniers envois examinés,
  147 présentent deux paires de SET_RT consécutifs dans cette plage. Ne pas en déduire que les
  cibles sont identiques sans comparer les paramètres et les interruptions de passe.

### 16 décembre 2026 — test de réouverture des passes en attente

- **Compilé, pas encore mesuré en jeu** sur `test/ch6-occlusion-capacity`, `5383330`
  ([Windows](https://github.com/sinedgiveaways/Orbitals-Together/actions/runs/49659407342)).
  Le PC de test est devenu indisponible avant le lancement. Reprendre directement ce binaire,
  sans refaire PAR_FINE ni le journal OPLOG. Archive de l'exécutable seul, SHA-256
  `d16daa8893e3130cb8ed58a319cd7775907654e2e1c30ca72bd530e173078f52`.
- Chapitre 6, configuration précédente sauf PAR_FINE désactivé et PAR_KEEP_RT=ab. Comparer les
  fenêtres homogènes après f2940. Les lignes par-target donnent dans l'ordre la fence, le morceau,
  l'activation, les paires consécutives, les cibles vides, les restaurations identiques, les passes
  conservées, les fins par changement de cible, barrière explicite et autre commande.
  Si aucune passe n'est conservée, ne pas interpréter les écarts de FPS comme un effet du réglage.
  Vérifier la visibilité des écritures GPU et les deux vues avant tout changement de défaut.
  Si le gain est reproductible, le valider sur les autres chapitres sans génération d'images.

### 16/12/2026 — mesures sur le PC i7-4790K, RTX 2060 SUPER

- Branche test/ch6-occlusion-capacity, main déjà ancêtre, diagnostic indw de #134 intégré en 4a2fdda.
  Essais Windows en écran partagé 1080p sans génération. Un seul réglage ab par lancement, AB=8,
  TRACE=perf, REPLAY_PAR=1, WB_MIRROR=wait. Intervalles moyens sur fenêtres homogènes de 60 images
  après f2940 au chapitre 6 fixe (600 A, 780 B), après f3060 ailleurs (480 A, 780 B).
  Les mesures entre exécutables ne constituent pas une comparaison. Ne pas répéter les gains <2 %.
- WB_GPU=ab, OQ_LARGE=1, WB_SIMD=0, trois threads. Perte Vulkan à f3560 au chapitre 8 en 5620513,
  écriture invalide, cause exacte non démontrée. ade0de8 protège la taille et la liste du prologue
  contre les découvertes de pages en parallèle. Un parcours complet de 4532 images sans blocage
  au chapitre 8, aucune traînée visible sur 11 captures du canonnier. 48,86 → 49,26 ms.
  Chapitre 6 PumpHulk_Entrance 83,14 → 86,30 ms, 129575 pages fusionnées, 29147 replis cumulés.
  Écarté pour les FPS. Garder wait. Une page à plusieurs recopies attend encore et peut retenir la partie.
- OQ_LARGE=ab, 9ce9026, deux threads, OCCLUSION=log. [PR #135](https://github.com/sinedgiveaways/Orbitals-Together/pull/135)
  isolée sur main. Chapitre 6 en mouvement latéral alterné 65,12 → 66,03 ms, 381 dessins non comptés
  au premier relevé f3120 puis zéro. Chapitres 4 et 10 fixes 68,80 → 69,10 et 62,51 → 62,91 ms,
  aucune saturation observée en jeu. Le +34 % historique est local à la vue fixe saturée avec after.
- SKIP_DRAWS=ab, SKIP_DRAWS_FROM=3120, ade0de8, trois threads, OQ_LARGE=1, WB_SIMD=0.
  Chapitre 6 fixe 78,97 → 34,20 ms, temps hors limitation 78,97 → 28,58 ms, replay 30,89 → 8,50 ms,
  GPU 29,29 → 3,44 ms, attente de fence du rendu 23,25 → 0,17 ms. Ces temps se chevauchent.
  Le retour du rendu en A est visible. B est noir, conserve les copies, effacements, états et synchros.
  Ce contrôle ne mesure pas la logique seule et ne démontre pas 30 FPS jouables.
- PAR_KEEP_RT=ab en 5383330, chapitre 6 fixe, OQ_LARGE=1, WB_SIMD=0, WB_BITS=1, trois threads,
  SYNC_SPAN=1, TRACE_TL=1, PAR_PARTS=1. 76,31 → 74,24 ms (+2,8 % en FPS), GPU 29,10 → 26,72 ms.
  Grosses soumissions parallèles échantillonnées (47 A, 60 B), environ 249 passes conservées en B.
  Sur les paires de présentations consécutives tracées (60 A, 78 B), début GPU médian à 66,22 → 64,43 ms,
  fin GPU 22,76 → 20,57 ms après le dernier envoi. À valider visuellement et hors chapitre 6 avant tout défaut.
- PAR_EARLY=ab en 59ae2fa, mêmes réglages avec PAR_KEEP_RT=1. A envoie déjà les groupes prêts.
  B réserve le thread de replay à l’envoi dans l’ordre dès disponibilité, les trois workers enregistrent.
  76,82 → 74,84 ms (+2,6 % en FPS), médianes de fenêtres 76,40 → 74,46 ms. Pic A à f3731 de 352,2 ms.
  Sur 45 A et 60 B grosses soumissions parallèles échantillonnées, 8 morceaux en 4 → 8 groupes médians,
  envois dans l’ordre, médiane du délai moyen prêt à envoyé 1,36 → 0,40 ms. Premier envoi après début
  de soumission 5,26 → 5,54 ms. Sur les paires de présentations consécutives tracées (60 A, 78 B),
  médianes depuis la présentation précédente, soumission CPU 61,12 → 58,69 ms, début GPU 66,24 → 64,07 ms,
  queue GPU après dernier envoi 20,89 → 20,16 ms. Ne pas attribuer toute l’avance au premier envoi.
  En B l’attente précédente finit vers 20,38 ms, premier submit à 20,73 ms, reports de 36,85 à 49,14 ms,
  appel lourd à 57,90 ms. Prochaine mesure utile, décomposer le temps avant cet appel entre logique et attentes.
  Aucun de ces réglages n’est activé par défaut. Ne pas additionner les gains de lancements différents.
  Vérifier stabilité, visibilité et autres scènes avant toute promotion. Aucun test sur RTX 4080 ici.

## #255 : installation sous Wine (CachyOS), « manifest_create Unexpected » (31/12/2026, Kiro, branche `fix/wine-compile`)

- SilverSplinter (le même que MKW #73), 1.0.0 par RecompLauncher 0.95.0-beta.3, CachyOS, Ryzen 9 7900X3D, Radeon RX
  9070 XT, le zip Windows sous Wine (le diagnostic dit « Windows 10 »). L'étape compile s'arrête au premier fichier :
  `main_table.c: error: checking cache failed: manifest_create Unexpected`.
- Cause connue dans MKW Together (son #738, 21/11/2026) : sous Wine, zig.exe ne peut pas verrouiller le manifeste de
  son cache, quel que soit le dossier. MKW compile avec le clang de LLVM de la même version (22.1.8), sur la ligne
  `-cc1` que `zig cc -###` imprime avant l'erreur ; zig lld-link fait encore le lien.
- Repris de MKW (MIT, cité) : `tools/prepare/fastcc.py`, `tools/build/llvm_clang.py` (clang.exe dans `setup/clang` du
  zip Windows, ~0,1 Go de plus ; 7-Zip ajouté aux workflows, cache du téléchargement), `gamecode.py` et `spec.py`
  (DLL d'interception de nvdisasm) passent par lui ; `tests/test_fastcc.py`. Sous Windows, la compilation y gagne
  ~30 % (mesuré dans MKW). Statut : **corrigé à vérifier** par le joueur. Le jeu lui-même n'a jamais tourné sous Wine
  ici : d'autres problèmes peuvent suivre (MKW en a eu plusieurs, dont #73).
- 2e essai du joueur (31/12, artefact de la PR #256) : **la compilation passe** (`clang.exe on zig's -cc1 lines`, 833
  fichiers en 230 s, lien OK). Échec suivant à l'étape shaders : `unpack: Orbitals/Content/Paks/Orbitals-Switch2.ucas:
  cannot write`, affiché « There is no earlier setup in this folder ». **Reproduit par le mainteneur sous Windows 11
  avec la 1.0.0** (`.nup` en mode « l'utiliser là où il est ») : un bug Windows, pas Wine. Causes : `win32_fs.c`
  `plat_file_write` passait `(DWORD)n` à WriteFile, donc un fichier de 4 Gio ou plus échouait (le `.ucas` fait ~6,6
  Go) ; et `gamesource.unpack` levait le code `source` (« pas d'installation précédente »). Corrigé : `write_all` par
  morceaux de 1 Gio (aussi `plat_file_write_atomic`), code `failed`. Le mode copie lit le `.nup` en Python : pas touché.
- **Vérifié** par le mainteneur (`orbitals-test-8d22827`, Windows 11, 31/12/2026, `.nup` en place) : « test ok ».
  Sous Wine : la compilation vérifiée par le joueur ; la suite non (il n'attend plus d'aide).
- 3e retour du joueur (02/01/2027, Orbitals 1.0.1 et MKW 1.0.3) : **les deux jeux se lancent**, mais sont injouables
  (très peu d'images par seconde) sur sa RX 9070 XT (RDNA 4) ; un ami sous CachyOS avec une RTX 5070 joue aux deux sans
  problème. Hypothèse : Vulkan sur `llvmpipe` (rendu par le processeur) ou un Mesa trop ancien pour RDNA 4. Demandé
  (#255) : un diagnostic de chacun des deux, la version de Mesa et `vulkaninfo --summary`.
- **Décision du mainteneur (02/01/2027)** : ne pas fermer les issues de SilverSplinter (#255 ici, #73 de MKW) : « il va
  souvent nous répondre ». Remplace l'échéance du 02/01/2027 annoncée sur les deux issues.

## Transmettre une découverte

### Build Windows de test, coop en LAN par IP

- Branche `codex/windows-lan-ip`, base `dca64451`. Le lanceur Windows initialise le rôle et la carte réseau pour
  le processus de jeu. Le runtime génère `UECommandLine.txt` et `Engine.ini` dans le RomFS en mémoire. La copie
  1.0.5 (`d6efcc0a51c1c792`) contient bien `UECommandLine.txt` en UTF-8. Les signatures des appels UDP, dont
  les variantes de `Select`, ont été comparées aux imports de cette copie et à son SDK.
- Compilation Windows vérifiée. Le passage par Jeu en local sur les deux PC, le salon, les commandes distinctes
  et un checkpoint partagé restent à valider en jeu. Les lignes `lan:` distinguent l'ouverture des deux fichiers,
  les ports ouverts et les premiers paquets. Garder `logs/orbitals.log` de chaque PC si le test s'arrête.
- 22/12/2026, premier essai `c53cef5` sur deux PC Windows. Les deux configurations sont lues. L’hôte écoute
  sur UDP 7777. Le client ouvre sa socket à l’image 15 puis lit `0x4` dans `ntdll` avant le premier échange
  journalisé. `GetAddrInfo` écrivait `EAI_FAIL` dans `x0` avant de lire l’adresse à résoudre. Même défaut dans
  `GetNameInfo`. Les deux appels écrivent le retour après avoir lu les arguments. Refaire le test à deux sur
  le nouveau build pour valider la connexion et les commandes.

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

### 26/12/2026 — parties publiques du LAN par internet (Kiro, branche `feat/inet-public-games`, demandé par le mainteneur)

- Statut : **vérifié** par le mainteneur (build test-8aabe54, 26/12/2026) sur ses deux PC (RTX 4080 hôte « mco2vie »,
  RTX 2060 SUPER invité « sined ») : session par internet ouverte (10.77.0.1 / 10.77.0.2), port 7777, jeu lancé des
  deux côtés ; aucun mot de passe ni variable `ORBITALS_INTERNET_*` dans les logs. Diagnostics supprimés après analyse.
  Vu en passant : « RomFS overlay: LAN session loses added Engine.ini to render scale » chez l'invité (`render_scale = 50`)
  n'est pas une perte : `render_scale_init` relit le fichier de la session LAN (`romfs_read_top`) et y ajoute sa ligne ;
  seul le message, écrit pour deux fichiers sans rapport, le dit mal.
- Demande : « ce qui a du sens pour un jeu à 2 » des ajouts de MKW Together : parties publiques, mot de passe, pseudo.
  Écartés : Exclure/Bloquer/Débloquer (un seul ami : l'hôte arrête la partie), nombre de PC (toujours 2), ping
  (le lanceur se ferme au démarrage du jeu : rien pour l'afficher sans canal jeu-helper).
- `internet/lan_lobby.cjs` vient de la bibliothèque commune (app `orbitals-lan` : MKW ne voit pas ces parties).
  `game-peer.cjs` : `ORBITALS_INTERNET_PUBLIC=1` ; l'hôte annonce (nom, `locked`, `places: 2`), répond au premier
  joueur au bon mot de passe (HMAC sur les deux clés de session, 10 refus par minute au plus), retire l'annonce, ferme
  le lobby avant de lancer le jeu ; le code d'invitation reste utilisable en parallèle (le premier qui répond gagne).
  Le joueur : lignes `OTUI lobby <id> <nom hex> <locked>`, `pick <id> [mot de passe hex]` sur stdin. Réglages par
  l'environnement du helper seulement (`ORBITALS_INTERNET_PUBLIC`, `_GAME` = `rt_port_version`, `_NAME`, `_PASSWORD`),
  retirés de celui du jeu.
- Lanceur (page LAN) : Pseudo (`ORBITALS_INET_NAME`), case Partie publique et son mot de passe (jamais enregistré),
  bouton Parties publiques ; la page Internet montre la liste et Rejoindre. Textes en anglais et en français
  (comme les autres textes du LAN par internet d'Orbitals, non traduits ailleurs).
- `dist.py` ajoute `lan_lobby.cjs`, `@noble/curves` 1.9.7 et `@noble/hashes` 1.8.0 (mêmes empreintes que MKW).

### 26/12/2026 — la CI tourne sur `main` (Kiro, branche `ci/run-on-main`, demandé par le mainteneur)

- Les workflows ne se déclenchaient que pour `orbitals-port`, branche supprimée : depuis le passage à `main`, aucun test
  ni build ne tournait sur les pull requests ni sur `main`. Remplacé par `main` dans `tests.yml`, `build-windows.yml`,
  `log-analyzer.yml` (y compris la release de l'analyseur), `port_check.yml`, `romfs_check.yml`, `frame_report.yml`, et
  le texte de `port_windows.yml`. Les releases (tag `v*`) et les builds de test (à la main) ne changent pas.
- **Régression causée puis corrigée (26/12/2026)** : au premier push sur `main`, `port_check.yml` a créé sa release
  `port-check` comme release normale, qui est devenue la « latest » : le lien Releases du README et la vérification
  des mises à jour de l'écran d'accueil (`update.py`, `releases/latest`) ne menaient plus au jeu (signalé par le
  mainteneur). Corrigé : `port-check` passée en préversion, `v0.7.5` remise en latest ; les trois workflows d'outils
  créent leur release avec `--prerelease --latest=false`. Pendant ~1 h, la vérification des mises à jour a pu dire
  « no package for windows » (pas de mise à jour proposée, rien d'installé).

### 26/12/2026 — roadmap : 1.1b et 1.2 corrigés depuis longtemps (mainteneur)

- Le mainteneur : l'environnement trop sombre (roadmap 1.1b) et le crash après les logos (1.2) sont corrigés depuis
  longtemps. La roadmap le disait encore ouvert ; marqué corrigé, l'analyse gardée. Le reste de la roadmap date aussi
  de novembre : à revérifier avec le mainteneur avant de s'en servir. Ajoutés à sa section 4 depuis cette mémoire :
  30 fps sauf chapitre 6 (~18 fps, arrêté pour l'instant), Résolution 3D vérifiée (22/12). Une IA qui ne s'en
  souvient pas cherche d'abord ici (« Résolution 3D », « chapitre 6 ») avant de reposer la question.

### 26/12/2026 — bibliothèque commune avec MKW Together (Kiro, branche `feat/shared-library`)

- Statut : **vérifié** par le mainteneur (build test-c10dd62, 26/12/2026) : écran d'accueil inchangé, profil créé,
  choisi et supprimé, sauvegardes des profils toujours affichées.
- Demande du mainteneur : une bibliothèque commune aux deux lanceurs, en **copie synchronisée** (pas de sous-module).
  Dépôt privé `sinedgiveaways/bibliotheque-commune`, sous MIT (MKW Together n'accepte que du MIT) : rien du code GPL
  d'Orbitals n'y va, sauf ce que le mainteneur a écrit lui-même.
- Partagés : `runtime/ui/launcher/launcher_look`, `launcher_lastrun`, `launcher_players` et `tools/common/sync.py`.
  Version de départ : celle de MKW Together ; elle apporte ici une correction (la sélection du profil ne change que si
  sa suppression a réussi). Ce qui est propre à Orbitals : `runtime/ui/launcher/common_config.h` (`ORBITALS_`,
  `launcher_process`, `SDL_ReadProcess`, les sauvegardes de chaque profil par `launcher_saves_section`).
- Changer un fichier partagé : dans la bibliothèque, puis `uv run tools/common/sync.py --from ../bibliotheque-commune`
  ici ; `tests.yml` lance `sync.py --check` (empreintes de `tools/common/common.lock.json`, sans accès au dépôt privé).
- À noter : `tests.yml` et `build-windows.yml` ne se déclenchent que pour `orbitals-port`, pas pour `main`.
- 2e étape (branche `feat/shared-setup`) : `launcher_setup` partagé. Version fusionnée : celle de MKW (refus d'un
  `setup/` d'une autre version que le programme, `link_romfs < 0`, compteur `generation`, `setup_step_index`) plus le
  contrôle d'Orbitals (fini seulement si prepare.py a dit `done`). Pour Orbitals, rien ne change : son
  `recomplauncher.json` n'a pas de `--port` et il ne passe jamais `link_romfs < 0`. `launcher_process` passe dans
  `launcher_process.cpp`, déclaré avec `setup_error_text` par `common_config.h`.

### 23/12/2026 — build expérimental LAN Internet intégré (ChatGPT → Kiro, puis mainteneur)

- **Compilé** : véritable `orbitals-together.exe` Windows x64, `0.7.2-g07946c9`. Base exacte `ee7b309dcfa5edb6bf6d532f89d6bebf568f949a`, commit local non poussé `07946c9e8d116a1e7cdfbfd1cc37f1c234bce073`. 260 unités puis 44 après finition et localisation, liens réussis. RT_GAME_ID `6403bfc6dcab72c4` inchangé. EXE SHA256 `3d42b66cbbda7534dddd233e518f5189da20ff7bf6020c2f87f5c76884c08bc6`. ZIP `Orbitals-Together-LAN-Internet-0.7.2-g07946c9-Windows-x64.zip` SHA256 `6a7baed58e1ffb8443f3fc8849fb9ea38c089516b87b853b6b6161cdcb7fb19b`, fourni au mainteneur dans ses fichiers privés (pas une release). Il contient l'EXE, le dossier internet/ autonome, le patch exact et la notice. Patch SHA256 `fa2d1d218fc772d12aecccb7a495d904b0deecb4b18b2a51f231641983364819`.
- **Fonctionnement** : le lanceur Coop LAN propose Internet : Héberger/Rejoindre. Fenêtre de connexion privée : échange manuel de l'invitation et de la réponse (SDP/DTLS), expirant, direct WebRTC ICE/STUN seulement ; aucun TURN ni service de signalisation déployé. Le jeu hôte démarre réellement avec le mode LAN virtuel ; client lancé après inscription du port logique 7777 de l'hôte. Node 24.24.0, addon Windows node-datachannel 0.33.7 (libdatachannel 0.24.6), detect-libc empaquetés avec licences, pas d'installation. Le mode normal ne route aucune adresse Internet ; le mode explicite ne transmet que les UDP de la paire, sur des sockets loopback enregistrées par le processus de jeu avec jeton local éphémère, retiré de son environnement après import. Aucun routage générique, pas d'accès à un serveur de jeu tiers, les gardes LAN classiques restent.
- **Test intégré local** : quatre sessions de la dernière variante, 267 allers-retours exacts par session, incluant 0 octet et 65 482 octets, sockets réelles, poll/select, FIONREAD, MSG_PEEK, connect/getsockname et IP virtuelles, refus d'adresses hors pair. Fixtures compilant les véritables fonctions ov_socket.c et ov_lansession.c (branche Windows avec API POSIX sur Linux), deux processus helpers réels et ASan/UBSan sans erreur. Dernière session sur le code exact du build. Overlays LAN hôte/client identiques octet pour octet à la base. 21 tests i18n et contrôle documentation passés. **EXE Windows compilé, non lancé ici ; aucun gameplay ni réseau Internet distinct testé, pas de GPU/Windows/données du jeu disponibles.** Ne pas refaire le diagnostic autonome précédent.
- **Ordre demandé par Sined** : Kiro teste en premier le vrai jeu, puis Sined seulement après. Sur les deux PC fonctionnels 0.7.2, sauvegarder l'ancien EXE et profil de test, remplacer l'EXE et copier le dossier internet/ entier, conserver les autres DLL et fichiers. Pas de Prepare si RT_GAME_ID identique. Hôte/client choisissent le nouveau mode, échangent les deux codes uniquement en privé, le jeu démarre, puis Jeu en local sur chacun. Tester deux réseaux distincts, logo Deluxe, mouvements des deux joueurs et checkpoint, puis régression LAN classique. Codes d'invitation/jetons jamais copiés dans un log partagé. NAT restrictif/CGNAT susceptible de faire échouer la connexion directe ; TURN reste à intégrer.
- Code exact du build, patch complet ci-dessous : appliquer sur la base indiquée (`git apply --check` puis `git apply`), et reproduire `tools/build/build.py --target windows --dist --runtime-only`. Les binaires de dépendance viennent des packages officiels épinglés `node-win-x64@24.24.0`, `node-datachannel@0.33.7`, `@node-datachannel/win32-x64-msvc@0.33.7`, `detect-libc` (version indiquée dans le package) ; voir README du patch et les licences dans le ZIP. Ne pas publier comme release stable.

<details>
<summary>Patch exact du build local 07946c9</summary>

````diff
diff --git a/README.md b/README.md
index 26c636b..0fa5182 100644
--- a/README.md
+++ b/README.md
@@ -317,3 +317,5 @@ are also on [sinedgiveaways/pmocer-latibro](https://github.com/sinedgiveaways/pm
 
 Orbitals belongs to its rights holders. This project is not affiliated with or endorsed by them, nor by Nintendo,
 Valve or NVIDIA. No game data is distributed: you must own the game.
+
+`internet/`: experimental Internet LAN helper and integration tests.
diff --git a/i18n/ca.po b/i18n/ca.po
index 82fc128..859596a 100644
--- a/i18n/ca.po
+++ b/i18n/ca.po
@@ -2336,3 +2336,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/de.po b/i18n/de.po
index 6a24f92..4a16589 100644
--- a/i18n/de.po
+++ b/i18n/de.po
@@ -2342,3 +2342,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/es-419.po b/i18n/es-419.po
index cbd40a7..fc596df 100644
--- a/i18n/es-419.po
+++ b/i18n/es-419.po
@@ -2333,3 +2333,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/es.po b/i18n/es.po
index 275dff5..9d374a5 100644
--- a/i18n/es.po
+++ b/i18n/es.po
@@ -2337,3 +2337,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/eu.po b/i18n/eu.po
index fc98fbd..e9e9280 100644
--- a/i18n/eu.po
+++ b/i18n/eu.po
@@ -2344,3 +2344,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/fr.po b/i18n/fr.po
index a6ec42d..d0d2dcf 100644
--- a/i18n/fr.po
+++ b/i18n/fr.po
@@ -2375,3 +2375,24 @@ msgstr "autre version : %s"
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr "Cet hôte a Orbitals Together %s et ce PC %s : mettez les deux à la même version."
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr "LAN Internet (P2P expérimental)"
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+"Chaque joueur lance son propre jeu. Échangez l’invitation privée et la réponse dans la fenêtre de "
+"connexion. Aucun VPN ni Steam requis. Connexion directe seulement ; certains NAT peuvent empêcher "
+"la connexion."
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr "Internet : Héberger"
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr "Internet : Rejoindre"
diff --git a/i18n/gl.po b/i18n/gl.po
index 03d559a..d0d2236 100644
--- a/i18n/gl.po
+++ b/i18n/gl.po
@@ -2322,3 +2322,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/it.po b/i18n/it.po
index d5face7..55bfa0b 100644
--- a/i18n/it.po
+++ b/i18n/it.po
@@ -2343,3 +2343,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/ja.po b/i18n/ja.po
index f11d212..7d5dba9 100644
--- a/i18n/ja.po
+++ b/i18n/ja.po
@@ -2248,3 +2248,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/ko.po b/i18n/ko.po
index 245864b..9c170ee 100644
--- a/i18n/ko.po
+++ b/i18n/ko.po
@@ -2258,3 +2258,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/nl.po b/i18n/nl.po
index d5448fe..af35ecc 100644
--- a/i18n/nl.po
+++ b/i18n/nl.po
@@ -2334,3 +2334,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/orbitals.pot b/i18n/orbitals.pot
index 8c8aedd..71da0e8 100644
--- a/i18n/orbitals.pot
+++ b/i18n/orbitals.pot
@@ -2216,3 +2216,19 @@ msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid ""
 "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid "Each player runs their own game. Exchange the private invitation and response in the pairing window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/pl.po b/i18n/pl.po
index d23ce88..684a8fb 100644
--- a/i18n/pl.po
+++ b/i18n/pl.po
@@ -2325,3 +2325,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/pt-BR.po b/i18n/pt-BR.po
index 304afd5..43b8bf2 100644
--- a/i18n/pt-BR.po
+++ b/i18n/pt-BR.po
@@ -2329,3 +2329,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/pt.po b/i18n/pt.po
index 5d59fa3..f934519 100644
--- a/i18n/pt.po
+++ b/i18n/pt.po
@@ -2335,3 +2335,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/ru.po b/i18n/ru.po
index f313b76..6d3331d 100644
--- a/i18n/ru.po
+++ b/i18n/ru.po
@@ -2320,3 +2320,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/th.po b/i18n/th.po
index 1561dc9..2c60efd 100644
--- a/i18n/th.po
+++ b/i18n/th.po
@@ -2300,3 +2300,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/tr.po b/i18n/tr.po
index 49f2379..1a746cc 100644
--- a/i18n/tr.po
+++ b/i18n/tr.po
@@ -2321,3 +2321,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/uk.po b/i18n/uk.po
index bbadbb0..9363b82 100644
--- a/i18n/uk.po
+++ b/i18n/uk.po
@@ -2325,3 +2325,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/zh-Hans.po b/i18n/zh-Hans.po
index fb4ded3..de32972 100644
--- a/i18n/zh-Hans.po
+++ b/i18n/zh-Hans.po
@@ -2237,3 +2237,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/i18n/zh-Hant.po b/i18n/zh-Hant.po
index cb58032..202125f 100644
--- a/i18n/zh-Hant.po
+++ b/i18n/zh-Hant.po
@@ -2238,3 +2238,21 @@ msgstr ""
 msgctxt "UI_LAUNCH_LAN_VERSION_REFUSED"
 msgid "This host runs Orbitals Together %s and this PC %s: update both to the same version."
 msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET"
+msgid "LAN Internet (experimental P2P)"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HELP"
+msgid ""
+"Each player runs their own game. Exchange the private invitation and response in the pairing "
+"window. No VPN or Steam required. Direct connection only; restrictive NAT may fail."
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_HOST"
+msgid "Internet: Host"
+msgstr ""
+
+msgctxt "UI_LAUNCH_INTERNET_JOIN"
+msgid "Internet: Join"
+msgstr ""
diff --git a/internet/README.md b/internet/README.md
new file mode 100644
index 0000000..b3723f5
--- /dev/null
+++ b/internet/README.md
@@ -0,0 +1,7 @@
+# Experimental Internet LAN mode
+
+`game-peer.cjs` runs a two-player, explicitly selected WebRTC DataChannel session. It is started from the Orbitals launcher, launches the same game executable, and remains alive until the game exits. No generic proxy, public lobby, VPN, external signalling server or video stream. Manual invitation/response exchange (DTLS fingerprint carried in the SDP) must use a trusted private channel. STUN only for direct ICE; no TURN fallback in this experimental build. Both players must use the same build. The peer learns the other peer's network addresses, as in ordinary direct P2P.
+
+The runtime restricts the game to a fixed private virtual peer, maps only game UDP sockets registered by the child using a random local token through loopback, and keeps the existing LAN mode unchanged. The host advertises readiness only after its game registers UDP 7777. The helper is private to the game session. Ports, tokens, invitation codes are not written to game logs.
+
+Packaging for Windows: place this script at `internet/game-peer.cjs` next to the game EXE, the verified official Node Windows x64 executable in `internet/runtime/node.exe` and the unmodified node-datachannel 0.33.7 and detect-libc dependency packages in `internet/node_modules/`, including the `@node-datachannel/win32-x64-msvc` native addon. Include their notices. The Node runtime is bundled; users do not install it. `tests/` contains the Linux local integration test of the actual socket override code and helper, not a game test. The development package and source do not include game files.
diff --git a/internet/game-peer.cjs b/internet/game-peer.cjs
new file mode 100644
index 0000000..d98e10b
--- /dev/null
+++ b/internet/game-peer.cjs
@@ -0,0 +1,73 @@
+'use strict';
+// A private two-player Orbitals game session. No arbitrary network routing or public listener.
+const rtc=require('node-datachannel'), dgram=require('node:dgram'), crypto=require('node:crypto'),zlib=require('node:zlib');
+const {spawn}=require('node:child_process'), readline=require('node:readline/promises');
+const {stdin,stdout}=require('node:process');
+const MAGIC=Buffer.from('OTI1'), HEADER=25, MAX=65507-HEADER, MAX_SLOTS=64;
+const token=crypto.randomBytes(16),sock=dgram.createSocket('udp4'),ports=new Map();
+let pc,dc,game,closed=false,ready=false,hostListening=false,hostTimer;
+const role=process.argv[2],exe=process.argv[3],args=process.argv.slice(4);
+const localTest=process.env.ORBITALS_P2P_TEST_LOCAL==='1';
+function emit(type,src,dst,data=Buffer.alloc(0)) {
+ const frame=Buffer.alloc(HEADER+data.length);MAGIC.copy(frame);token.copy(frame,4);frame[20]=type;frame.writeUInt16BE(src,21);frame.writeUInt16BE(dst,23);data.copy(frame,HEADER);return frame;
+}
+function fromLocal(b,info){
+ if(info.address!=='127.0.0.1'||b.length<HEADER||b.length>65507||!b.subarray(0,4).equals(MAGIC)||!crypto.timingSafeEqual(b.subarray(4,20),token))return;
+ const op=b[20],src=b.readUInt16BE(21),dst=b.readUInt16BE(23);if(!src)return;
+ if(op===1 && b.length===HEADER && !dst){if(ports.has(src)&&ports.get(src)!==info.port)return;if(!ports.has(src)&&ports.size>=MAX_SLOTS)return;ports.set(src,info.port);if(role==='host'&&src===7777)announceHost();return;}
+ if(ports.get(src)!==info.port)return;
+ if(op===2 && b.length===HEADER&&!dst){ports.delete(src);return;}
+ if(op!==3||!dst||!ready||!dc?.isOpen()||dc.bufferedAmount()>256*1024)return;
+ const frame=Buffer.alloc(4+b.length-HEADER);frame.writeUInt16BE(src);frame.writeUInt16BE(dst,2);b.copy(frame,4,HEADER);
+ if(frame.length<=dc.maxMessageSize())try{dc.sendMessageBinary(frame);}catch(e){console.error('P2P send:',e.message);}
+}
+function announceHost(){if(role==='host'&&ready&&dc?.isOpen()&&ports.has(7777))try{dc.sendMessageBinary(Buffer.alloc(4));}catch{}}
+function fromPeer(b){
+ if(!ready||!Buffer.isBuffer(b)||b.length<4||b.length>MAX+4)return;
+ const src=b.readUInt16BE(),dst=b.readUInt16BE(2);if(role==='guest'&&b.length===4&&!src&&!dst){hostListening=true;return;}const port=ports.get(dst);
+ if(!src||!port)return; // only an already registered socket in this game process
+ sock.send(emit(3,src,dst,b.subarray(4)),port,'127.0.0.1',()=>{});
+}
+sock.on('message',fromLocal);
+function bind(){return new Promise((ok,bad)=>{sock.once('error',bad);sock.bind(0,'127.0.0.1',ok);});}
+const delay=ms=>new Promise(r=>setTimeout(r,ms));
+function waitFor(predicate,label,ms=60000){return (async()=>{const end=Date.now()+ms;while(Date.now()<end){if(predicate())return;if(closed)throw Error('session closed');await delay(50);}throw Error(label+' timeout');})();}
+function pack(obj){return zlib.deflateRawSync(Buffer.from(JSON.stringify(obj))).toString('base64url');}
+function unpack(code,want){
+ if(code.length>32768||!/^[A-Za-z0-9_-]+$/.test(code))throw Error('invalid invitation');
+ const o=JSON.parse(zlib.inflateRawSync(Buffer.from(code,'base64url'),{maxOutputLength:65536}).toString('utf8'));
+ if(o.v!==1||o.type!==want||typeof o.sdp!=='string'||o.sdp.length>60000||!/^v=0\r?\n/.test(o.sdp)||typeof o.id!=='string'||!/^[a-f0-9]{32}$/.test(o.id)||!Number.isSafeInteger(o.until)||o.until<Date.now()||o.until>Date.now()+30*60*1000)throw Error('invalid or expired invitation');
+ return o;
+}
+let sessionId,until;
+function attach(channel){if(dc&&dc!==channel){channel.close();return;}dc=channel;dc.onMessage(fromPeer);dc.onError(e=>console.error('P2P:',e));dc.onClosed(()=>{ready=false;console.log('Peer disconnected.');});}
+async function gather(){await waitFor(()=>pc.localDescription()&&pc.gatheringState()==='complete','ICE gathering');const d=pc.localDescription();return pack({v:1,type:d.type,sdp:d.sdp,id:sessionId,until});}
+async function main(){
+ if(!['host','guest'].includes(role)||!exe)throw Error('launch from Orbitals Together');
+ await bind();
+ const options={iceServers:localTest?[]:['stun:stun.l.google.com:19302'],maxMessageSize:65535,...(localTest?{bindAddress:'127.0.0.1'}:{})};
+ pc=new rtc.PeerConnection('orbitals-game',options);pc.onDataChannel(attach);
+ pc.onStateChange(s=>{console.log('P2P',s);if(s==='failed'||s==='closed')closed=true;});
+ const rl=readline.createInterface({input:stdin,output:stdout});
+ try{
+  console.log('Orbitals Together - LAN Internet experimental. Echangez les codes uniquement avec votre partenaire de confiance. / Exchange codes privately with your trusted partner only.');
+  if(role==='host'){
+   sessionId=crypto.randomBytes(16).toString('hex');until=Date.now()+15*60*1000;
+   attach(pc.createDataChannel('orbitals-game',{unordered:true,maxRetransmits:0}));
+   console.log('INVITATION:\n'+await gather());console.log('Envoyez cette invitation a votre partenaire. / Send the invitation privately.');
+   const answer=unpack((await rl.question('Collez la reponse / Paste partner response: ')).trim(),'answer');if(answer.id!==sessionId||answer.until!==until)throw Error('response belongs to another invitation');pc.setRemoteDescription(answer.sdp,answer.type);
+  }else{
+   const offer=unpack((await rl.question('Collez l invitation / Paste host invitation: ')).trim(),'offer');sessionId=offer.id;until=offer.until;pc.setRemoteDescription(offer.sdp,offer.type);
+   console.log('RESPONSE:\n'+await gather());console.log('Envoyez cette reponse a l hote. / Send this response privately to the host.');
+  }
+  await waitFor(()=>dc?.isOpen(),'P2P connection',90000);ready=true;
+  if(role==='host')hostTimer=setInterval(announceHost,500);
+  else {console.log('Connected. Waiting for the host game to listen.');await waitFor(()=>hostListening,'host game listener',300000);}
+  console.log('Connected. Starting Orbitals Together.');
+ }finally{rl.close();}
+ // The normal game executable is the child. The private token never crosses the data channel.
+ const env={...process.env,ORBITALS_LAN_SESSION:role==='host'?'internet-host':'internet-guest',ORBITALS_INTERNET_BRIDGE_PORT:String(sock.address().port),ORBITALS_INTERNET_BRIDGE_TOKEN:token.toString('hex'),ORBITALS_LAUNCHED:'1'};
+ game=spawn(exe,['--play',...args],{env,stdio:'inherit',windowsHide:false});
+ await new Promise((ok,bad)=>{game.once('error',bad);game.once('exit',(code,signal)=>{console.log('Game exited',code,signal||'');if(code!==0)process.exitCode=code||1;ok();});});
+}
+main().catch(async e=>{console.error('Internet session:',e.message);if(!localTest){const rl=readline.createInterface({input:stdin,output:stdout});try{await rl.question('Press Enter to close.');}finally{rl.close();}}process.exitCode=1;}).finally(()=>{ready=false;clearInterval(hostTimer);ports.clear();try{dc?.close();pc?.close();sock.close();}catch{};setTimeout(()=>{rtc.cleanup();process.exit(process.exitCode||0);},200);});
diff --git a/internet/tests/README.md b/internet/tests/README.md
new file mode 100644
index 0000000..0f6fd50
--- /dev/null
+++ b/internet/tests/README.md
@@ -0,0 +1,13 @@
+# Integrated local test
+
+`guest.c` includes the actual runtime socket overrides with minimal `stubs/` for the CPU ABI, logging and mutexes; `run.cjs` pairs two actual native libdatachannel helper processes and starts each guest fixture using the same launch path as the game. With Linux native node-datachannel 0.33.7 installed in `internet/node_modules`, from repository root:
+
+```
+cc -O2 -D_WIN32 -Iinternet/tests/stubs -c runtime/sdk/ov/ov_lansession.c -o internet/tests/session.o
+cc -O2 -D_GNU_SOURCE -pthread -Iinternet/tests/stubs internet/tests/guest.c internet/tests/session.o -o internet/tests/guest-runtime
+node internet/tests/run.cjs
+```
+
+This selects the Windows session branch for the fixture but uses actual POSIX UDP sockets. It is not a Windows or actual game test. The test only uses loopback (no STUN). No fixture is needed on the players' PCs.
+
+`lan_baseline.c`: compares the original and modified LAN host/join overlays and private address checks.
diff --git a/internet/tests/guest.c b/internet/tests/guest.c
new file mode 100644
index 0000000..fad215e
--- /dev/null
+++ b/internet/tests/guest.c
@@ -0,0 +1,102 @@
+// Use the actual runtime socket overrides, with only the CPU/OS logging helpers stubbed.
+#include "../../runtime/sdk/ov/ov_socket.c"
+#include <assert.h>
+int ov_lan_find_address(uint8_t ip[4], uint8_t mask[4], const uint8_t *peer, int session) {
+    (void)ip;
+    (void)mask;
+    (void)peer;
+    (void)session;
+    return -1;
+}
+int ov_landisco_answer(intptr_t sock, const uint8_t *d, size_t n, const void *a) {
+    (void)sock;
+    (void)d;
+    (void)n;
+    (void)a;
+    return 0;
+}
+static int call(void (*f)(Cpu *), uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t g) {
+    Cpu x = {{a, b, c, d, e, g}};
+    f(&x);
+    return (int)x.x[0];
+}
+#define P(x) ((uint64_t)(uintptr_t)(x))
+static void addr(uint8_t *out, const uint8_t *ip, uint16_t port) {
+    memset(out, 0, 16);
+    out[0] = 16;
+    out[1] = 2;
+    port = htons(port);
+    memcpy(out + 2, &port, 2);
+    memcpy(out + 4, ip, 4);
+}
+static int wait_fd(int fd) {
+    GPollFd r = {.fd = fd, .events = G_POLLIN};
+    int n = call(ov_poll, P(&r), 1, 5000, 0, 0, 0);
+    return n == 1 && (r.revents & G_POLLIN);
+}
+int main(void) {
+    assert(ov_lansession_start());
+    assert(ov_lansession_internet());
+    int host = ov_lansession_hosting();
+    const uint8_t *local = ov_lansession_local(), *peer = ov_lansession_peer();
+    assert(call(ov_init, 0, 0, 0, 0, 0, 0) == 0);
+    int fd = call(ov_socket, 2, 2, 17, 0, 0, 0);
+    assert(fd >= 0);
+    uint8_t a[16], b[16], payload[65507], received[65507];
+    uint32_t len = 16;
+    addr(a, local, host ? 7777 : 0);
+    assert(call(ov_bind, fd, P(a), 16, 0, 0, 0) == 0);
+    assert(call(ov_getsockname, fd, P(b), P(&len), 0, 0, 0) == 0);
+    assert(!memcmp(b + 4, local, 4));
+    assert(b[2] || b[3]);
+    if (host) assert(b[2] == 0x1e && b[3] == 0x61);
+    if (!host) {
+        const uint8_t invalid[4] = {8, 8, 8, 8}, wrongPeer[4] = {10, 77, 0, 9};
+        addr(a, invalid, 7777);
+        assert(call(ov_sendto, fd, P(payload), 1, 0, P(a), 16) == -1);
+        addr(a, wrongPeer, 7777);
+        assert(call(ov_sendto, fd, P(payload), 1, 0, P(a), 16) == -1);
+        addr(a, peer, 7777);
+        assert(call(ov_connect, fd, P(a), 16, 0, 0, 0) == 0);
+        len = 16;
+        assert(call(ov_getpeername, fd, P(b), P(&len), 0, 0, 0) == 0);
+        assert(!memcmp(a, b, 16));
+    }
+    const size_t edge[] = {0, 1, 16, 128, 512, 1024, 1200, 1400, 4096, 16384, OI_MAX_PAYLOAD};
+    for (int i = 0; i < 267; i++) {
+        size_t n = i < 256 ? (size_t)(i * 137 % 1400) + 1 : edge[i - 256];
+        for (size_t j = 0; j < n; j++)
+            payload[j] = (uint8_t)(i * 17 + j);
+        if (!host) {
+            assert(call(ov_send, fd, P(payload), n, 0, 0, 0) == (int)n);
+        }
+        if (i % 2 == 0)
+            assert(wait_fd(fd));
+        else {
+            uint64_t set[16] = {0};
+            set[fd / 64] = UINT64_C(1) << (fd % 64);
+            int64_t timeout[2] = {5, 0};
+            assert(call(ov_select, fd + 1, P(set), 0, 0, P(timeout), 0) == 1);
+            assert(set[fd / 64] & (UINT64_C(1) << (fd % 64)));
+        }
+        uint32_t count = 0;
+        assert(call(ov_ioctl, fd, 0x4004667f, P(&count), 4, 0, 0) == 0);
+        assert(count == n);
+        len = 16;
+        assert(call(ov_recvfrom, fd, P(received), sizeof received, B_MSG_PEEK, P(b), P(&len)) == (int)n);
+        assert(!memcmp(received, payload, n));
+        len = 16;
+        assert(call(ov_recvfrom, fd, P(received), sizeof received, 0, P(b), P(&len)) == (int)n);
+        assert(!memcmp(received, payload, n));
+        assert(!memcmp(b + 4, peer, 4));
+        if (host) {
+            assert(call(ov_sendto, fd, P(received), n, 0, P(b), 16) == (int)n);
+        }
+    }
+    printf("GUEST_RUNTIME_PASS %s 267 datagrams, virtual sockaddr, poll/select, FIONREAD, peek, connect\n",
+           host ? "host" : "guest");
+    fflush(stdout);
+    if (host) usleep(300000);
+    assert(call(ov_close, fd, 0, 0, 0, 0, 0) == 0);
+    return 0;
+}
diff --git a/internet/tests/lan_baseline.c b/internet/tests/lan_baseline.c
new file mode 100644
index 0000000..388257b
--- /dev/null
+++ b/internet/tests/lan_baseline.c
@@ -0,0 +1,35 @@
+#include "../../runtime/sdk/ov/ov_lansession.h"
+#include <assert.h>
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+int ov_lan_find_address(uint8_t local[4], uint8_t mask[4], const uint8_t *peer, int session) {
+    (void)session;
+    const uint8_t a[] = {192, 168, 7, 5}, m[] = {255, 255, 255, 0};
+    if (peer && memcmp(peer, a, 3)) return -1;
+    memcpy(local, a, 4);
+    memcpy(mask, m, 4);
+    return 0;
+}
+int main(void) {
+    char text[16];
+    assert(ov_lansession_candidate("host", text) == OV_LAN_READY);
+    assert(!strcmp(text, "192.168.7.5"));
+    assert(ov_lansession_candidate("192.168.7.9", text) == OV_LAN_READY);
+    assert(ov_lansession_candidate("8.8.8.8", text) == OV_LAN_BAD_ADDRESS);
+    assert(ov_lansession_candidate("192.168.8.9", text) == OV_LAN_NO_INTERFACE);
+    assert(ov_lansession_candidate("100.64.1.2", text) == OV_LAN_BAD_ADDRESS);
+    assert(ov_lansession_candidate("192.168.7.255", text) == OV_LAN_BAD_ADDRESS);
+    assert(ov_lansession_start());
+    assert(ov_lansession_local());
+    const uint8_t foreign[] = {192, 168, 8, 2};
+    assert(!ov_lansession_accept(foreign));
+    char *cmd = ov_lansession_file(OV_LAN_COMMAND, (const uint8_t *)"-test", 5);
+    char *ini = ov_lansession_file(OV_LAN_ENGINE, (const uint8_t *)"[Base]\nA=1\n", 11);
+    assert(cmd && ini);
+    puts(cmd);
+    puts(ini);
+    free(cmd);
+    free(ini);
+    return 0;
+}
diff --git a/internet/tests/run.cjs b/internet/tests/run.cjs
new file mode 100644
index 0000000..4e24865
--- /dev/null
+++ b/internet/tests/run.cjs
@@ -0,0 +1,10 @@
+'use strict';
+const {spawn}=require('node:child_process'),path=require('node:path'),assert=require('node:assert/strict');
+const script=path.resolve(__dirname,'../game-peer.cjs'),game=path.resolve(__dirname,'guest-runtime'),env={...process.env,ORBITALS_P2P_TEST_LOCAL:'1'};
+const h=spawn(process.execPath,[script,'host',game],{env,stdio:['pipe','pipe','pipe']}),g=spawn(process.execPath,[script,'guest',game],{env,stdio:['pipe','pipe','pipe']});
+let ho='',go='',he='',ge='',sentOffer=false,sentAnswer=false;
+const timeout=setTimeout(()=>{console.error('timeout',ho,go,he,ge);h.kill();g.kill();process.exit(1);},30000);
+h.stdout.on('data',d=>{ho+=d;const m=ho.match(/INVITATION:\s*\n([A-Za-z0-9_-]+)\r?\n/);if(m&&!sentOffer&&go.includes('Paste host invitation:')){sentOffer=true;g.stdin.write(m[1]+'\n');}});
+g.stdout.on('data',d=>{go+=d;const x=ho.match(/INVITATION:\s*\n([A-Za-z0-9_-]+)\r?\n/);if(x&&!sentOffer&&go.includes('Paste host invitation:')){sentOffer=true;g.stdin.write(x[1]+'\n');}const m=go.match(/RESPONSE:\s*\n([A-Za-z0-9_-]+)\r?\n/);if(m&&!sentAnswer){sentAnswer=true;h.stdin.write(m[1]+'\n');}});
+h.stderr.on('data',d=>he+=d);g.stderr.on('data',d=>ge+=d);
+Promise.all([h,g].map(p=>new Promise(r=>p.on('exit',r)))).then(codes=>{clearTimeout(timeout);console.log(ho.replace(/INVITATION:\s*\n[A-Za-z0-9_-]+/,'INVITATION: [redacted]'),go.replace(/RESPONSE:\s*\n[A-Za-z0-9_-]+/,'RESPONSE: [redacted]'),he,ge);assert.deepEqual(codes,[0,0]);assert(ho.includes('GUEST_RUNTIME_PASS host'));assert(go.includes('GUEST_RUNTIME_PASS guest'));console.log('Integrated loopback pass');}).catch(e=>{console.error(e);process.exit(1);});
diff --git a/internet/tests/stubs/README.md b/internet/tests/stubs/README.md
new file mode 100644
index 0000000..c491df9
--- /dev/null
+++ b/internet/tests/stubs/README.md
@@ -0,0 +1,3 @@
+# Test-only CPU and platform stubs
+
+`host.h`, `cfg.h`, `gfx.h` and `platform/` supply the small interfaces used by the socket override fixture.
diff --git a/internet/tests/stubs/cfg.h b/internet/tests/stubs/cfg.h
new file mode 100644
index 0000000..60bcd33
--- /dev/null
+++ b/internet/tests/stubs/cfg.h
@@ -0,0 +1,2 @@
+#pragma once
+static inline int cfg_bool(const char*x){(void)x;return 0;}
diff --git a/internet/tests/stubs/gfx.h b/internet/tests/stubs/gfx.h
new file mode 100644
index 0000000..6f70f09
--- /dev/null
+++ b/internet/tests/stubs/gfx.h
@@ -0,0 +1 @@
+#pragma once
diff --git a/internet/tests/stubs/host.h b/internet/tests/stubs/host.h
new file mode 100644
index 0000000..2a02cd5
--- /dev/null
+++ b/internet/tests/stubs/host.h
@@ -0,0 +1,15 @@
+#pragma once
+#include <stdint.h>
+#include <stdlib.h>
+#include <stdarg.h>
+#include <stdio.h>
+typedef struct {uint64_t x[8];} Cpu;
+static inline uint64_t arg_x(const Cpu*c,int i){return c->x[i];}
+static inline void*arg_p(const Cpu*c,int i){return(void*)(uintptr_t)c->x[i];}
+static inline void ret_x(Cpu*c,uint64_t v){c->x[0]=v;}
+static inline void mem_commit_range(uint64_t a,uint64_t n){(void)a;(void)n;}
+static inline void*mem_kernel_alloc(size_t n,size_t a){(void)a;return calloc(1,n);}
+static inline int kern_core_away(void){return 0;}
+static inline void kern_core_back(int*x){(void)x;}
+static inline void rt_log(const char *fmt,...){va_list a;va_start(a,fmt);vfprintf(stderr,fmt,a);fputc('\n',stderr);va_end(a);}
+#define HOST_OVERRIDE(sym,func)
diff --git a/internet/tests/stubs/platform/README.md b/internet/tests/stubs/platform/README.md
new file mode 100644
index 0000000..c445d4e
--- /dev/null
+++ b/internet/tests/stubs/platform/README.md
@@ -0,0 +1,3 @@
+# Platform stubs
+
+`platform.h` maps fixture synchronization to POSIX threads.
diff --git a/internet/tests/stubs/platform/platform.h b/internet/tests/stubs/platform/platform.h
new file mode 100644
index 0000000..e04695f
--- /dev/null
+++ b/internet/tests/stubs/platform/platform.h
@@ -0,0 +1,12 @@
+#pragma once
+#include <pthread.h>
+#include <unistd.h>
+#include <stdint.h>
+#include <stdlib.h>
+typedef pthread_mutex_t PlatMutex;
+#define PLAT_MUTEX_INIT PTHREAD_MUTEX_INITIALIZER
+static inline void plat_mutex_lock(PlatMutex*m){pthread_mutex_lock(m);}
+static inline void plat_mutex_unlock(PlatMutex*m){pthread_mutex_unlock(m);}
+static inline int32_t plat_inc32(volatile int32_t*x){return __atomic_add_fetch(x,1,__ATOMIC_SEQ_CST);}
+static inline void plat_sleep_ms(uint32_t n){usleep((useconds_t)n*1000);}
+static inline int plat_setenv(const char*n,const char*v){return (v?setenv(n,v,1):unsetenv(n))==0;}
diff --git a/runtime/gfx/nvn/host/ui_text.h b/runtime/gfx/nvn/host/ui_text.h
index 8641a81..397e883 100644
--- a/runtime/gfx/nvn/host/ui_text.h
+++ b/runtime/gfx/nvn/host/ui_text.h
@@ -174,6 +174,7 @@ typedef enum {
     UI_LAUNCH_LAN_FOUND, UI_LAUNCH_LAN_SEARCHING, UI_LAUNCH_LAN_NONE_FOUND, UI_LAUNCH_LAN_JOIN_FOUND,
     UI_LAUNCH_LAN_OTHER_VERSION,     // "%s": the host's version
     UI_LAUNCH_LAN_VERSION_REFUSED,   // "%s ... %s": the host's version, then this PC's
+    UI_LAUNCH_INTERNET, UI_LAUNCH_INTERNET_HELP, UI_LAUNCH_INTERNET_HOST, UI_LAUNCH_INTERNET_JOIN,
     UI_LAUNCH_SHADERS_MISSING,   // "%d ..." (programs the setup could not translate, under the Game files line)
     UI_LAUNCH_FILES_READY, UI_LAUNCH_FILES_MISSING, UI_LAUNCH_FILES_FOLDER, UI_LAUNCH_FILES_HELP,
     UI_LAUNCH_PICK_GAME_DIR, UI_LAUNCH_GAME_DIR_HELP, UI_LAUNCH_GAME_DIR_INVALID, UI_LAUNCH_GAME_DIR_INVALID_WIN32,
diff --git a/runtime/sdk/ov/README.md b/runtime/sdk/ov/README.md
index 9e5add0..d426036 100644
--- a/runtime/sdk/ov/README.md
+++ b/runtime/sdk/ov/README.md
@@ -17,3 +17,5 @@ Replacements of `nn::*` functions by name: system, input, audio, video, graphics
 | `ov_lansession.c`, `ov_lansession.h` | Windows Host and Join by IP. Selects a private IPv4 interface and generates the two session-only Unreal settings files served by RomFS. The launcher passes the role or peer address in `ORBITALS_LAN_SESSION`. |
 | `ov_socket.c` | `nn::socket` as main's network-down stub by default; with `ORBITALS_LAN=1`, over the host's sockets (datagrams, poll, eventfd), with the console's FreeBSD sockaddr, options and flags: the base of LAN play. Bind and SendTo take local network addresses only (private, link-local, multicast, broadcast), so LAN play cannot reach the internet. LAN tested on Linux only; on Windows it compiles, with ICMP resets off on datagram sockets and no eventfd (only gRPC, online, calls it) |
 | `ov_time2.c` | MKW's own: the `nn::time` that totk-pc-recomp does not replace (exact network clock, host time zone, instant clock correction) |
+
+`ov_internet_frame.h`: private loopback framing for the experimental Internet LAN sidecar.
diff --git a/runtime/sdk/ov/ov_internet_frame.h b/runtime/sdk/ov/ov_internet_frame.h
new file mode 100644
index 0000000..5b658f7
--- /dev/null
+++ b/runtime/sdk/ov/ov_internet_frame.h
@@ -0,0 +1,25 @@
+#pragma once
+#include <stddef.h>
+#include <stdint.h>
+#include <string.h>
+// Loopback-only framing between a game socket and its private, paired sidecar.
+// Ports are network-order byte pairs, token is per local process (not sent to the peer).
+#define OI_HEADER 25
+#define OI_MAX_PAYLOAD (65507 - OI_HEADER)
+#define OI_REGISTER 1
+#define OI_CLOSE 2
+#define OI_DATA 3
+static inline void oi_header(uint8_t *b, const uint8_t token[16], uint8_t type, uint16_t src, uint16_t dst) {
+    memcpy(b, "OTI1", 4);
+    memcpy(b + 4, token, 16);
+    b[20] = type;
+    memcpy(b + 21, &src, 2);
+    memcpy(b + 23, &dst, 2);
+}
+static inline int oi_decode(const uint8_t *b, size_t n, const uint8_t token[16], uint8_t type, uint16_t *src,
+                            uint16_t *dst) {
+    if (n < OI_HEADER || n > 65507 || memcmp(b, "OTI1", 4) || memcmp(b + 4, token, 16) || b[20] != type) return 0;
+    memcpy(src, b + 21, 2);
+    memcpy(dst, b + 23, 2);
+    return *src != 0;
+}
diff --git a/runtime/sdk/ov/ov_lansession.c b/runtime/sdk/ov/ov_lansession.c
index 0720e01..b61cf8d 100644
--- a/runtime/sdk/ov/ov_lansession.c
+++ b/runtime/sdk/ov/ov_lansession.c
@@ -7,9 +7,12 @@
 #include <string.h>
 
 #include "host.h"
+#include "platform/platform.h"
 
 typedef struct {
-    int active, host;
+    int active, host, internet;
+    uint16_t bridge_port;
+    uint8_t bridge_token[16];
     uint8_t local[4], mask[4], peer[4];
 } LanSession;
 
@@ -44,6 +47,28 @@ static void ipv4_text(const uint8_t ip[4], char out[16]) {
 }
 
 static int select_session(const char *request, LanSession *out) {
+#ifdef _WIN32
+    if (!strcmp(request, "internet-host") || !strcmp(request, "internet-guest")) {
+        out->internet = 1;
+        out->host = !strcmp(request, "internet-host");
+        const char *port = getenv("ORBITALS_INTERNET_BRIDGE_PORT"), *token = getenv("ORBITALS_INTERNET_BRIDGE_TOKEN");
+        char *end = NULL;
+        unsigned long parsed = port ? strtoul(port, &end, 10) : 0;
+        if (!port || end == port || *end || !parsed || parsed > 65535 || !token || strlen(token) != 32 ||
+            strspn(token, "0123456789abcdef") != 32)
+            return OV_LAN_BAD_ADDRESS;
+        out->bridge_port = (uint16_t)parsed;
+        for (int i = 0; i < 16; ++i) {
+            char byte[3] = {token[i * 2], token[i * 2 + 1], 0};
+            out->bridge_token[i] = (uint8_t)strtoul(byte, NULL, 16);
+        }
+        const uint8_t host[4] = {10, 77, 0, 1}, guest[4] = {10, 77, 0, 2}, mask[4] = {255, 255, 255, 0};
+        memcpy(out->local, out->host ? host : guest, 4);
+        memcpy(out->peer, out->host ? guest : host, 4);
+        memcpy(out->mask, mask, 4);
+        return OV_LAN_READY;
+    }
+#endif
     out->host = !strcmp(request, "host");
     if (!out->host && !parse_private_ipv4(request, out->peer)) return OV_LAN_BAD_ADDRESS;
 #ifndef _WIN32
@@ -75,21 +100,41 @@ int ov_lansession_start(void) {
         return 0;
     }
     session.active = 1;
+    if (session.internet) {
+        plat_setenv("ORBITALS_INTERNET_BRIDGE_TOKEN", NULL);
+        plat_setenv("ORBITALS_INTERNET_BRIDGE_PORT", NULL);
+    }
     char local[16], peer[16];
     ipv4_text(session.local, local);
     ipv4_text(session.peer, peer);
-    if (session.host) rt_log("lan: hosting on %s, UDP %d", local, OV_LAN_PORT);
+    if (session.internet)
+        rt_log("internet: %s virtual %s, peer %s", session.host ? "host" : "guest", local, peer);
+    else if (session.host)
+        rt_log("lan: hosting on %s, UDP %d", local, OV_LAN_PORT);
     else rt_log("lan: joining %s:%d from %s", peer, OV_LAN_PORT, local);
     return 1;
 }
 
 const uint8_t *ov_lansession_local(void) { return session.active ? session.local : NULL; }
 const uint8_t *ov_lansession_mask(void) { return session.mask; }
+int ov_lansession_internet(void) {
+    return session.active && session.internet;
+}
+const uint8_t *ov_lansession_peer(void) {
+    return session.active ? session.peer : NULL;
+}
+int ov_lansession_bridge(uint16_t *port, uint8_t token[16]) {
+    if (!ov_lansession_internet()) return 0;
+    *port = session.bridge_port;
+    memcpy(token, session.bridge_token, 16);
+    return 1;
+}
 int ov_lansession_hosting(void) { return session.active && session.host; }
 
 int ov_lansession_accept(const uint8_t address[4]) {
     if (!session.active) return 1;
-    if (!session.host) return !memcmp(session.peer, address, 4) || !memcmp(session.local, address, 4);
+    if (session.internet || !session.host)
+        return !memcmp(session.peer, address, 4) || !memcmp(session.local, address, 4);
     uint32_t ip = ipv4_value(address), mask = ipv4_value(session.mask);
     return ov_lan_private(ip) && (ip & mask) == (ipv4_value(session.local) & mask);
 }
diff --git a/runtime/sdk/ov/ov_lansession.h b/runtime/sdk/ov/ov_lansession.h
index bfd7b95..f8ada13 100644
--- a/runtime/sdk/ov/ov_lansession.h
+++ b/runtime/sdk/ov/ov_lansession.h
@@ -18,6 +18,9 @@ int ov_lansession_candidate(const char *request, char local[16]);
 int ov_lansession_start(void);   // after opening the game log; false if an explicit session cannot start
 const uint8_t *ov_lansession_local(void);   // NULL outside a LAN session
 const uint8_t *ov_lansession_mask(void);
+int ov_lansession_internet(void);
+const uint8_t *ov_lansession_peer(void);
+int ov_lansession_bridge(uint16_t *port, uint8_t token[16]);
 int ov_lansession_hosting(void);   // 1 in a LAN session this PC hosts
 int ov_lansession_accept(const uint8_t address[4]);
 int ov_lan_private(uint32_t address);   // network address as a host-order number
diff --git a/runtime/sdk/ov/ov_socket.c b/runtime/sdk/ov/ov_socket.c
index 1977bf0..4968624 100644
--- a/runtime/sdk/ov/ov_socket.c
+++ b/runtime/sdk/ov/ov_socket.c
@@ -62,6 +62,7 @@ typedef int HostSock;
 #include "ov.h"
 #include "ov_landisco.h"
 #include "ov_lansession.h"
+#include "ov_internet_frame.h"
 #include "platform/platform.h"
 
 // Linux errno values the game reads (its numbering on every host)
@@ -103,6 +104,7 @@ static int ev_guest(int h) { return h & 0x3f; }
 typedef struct {
     int used, nonblock, eventfd;
     HostSock s;
+    uint16_t internet_local, internet_peer; // network order, only in explicit Internet sessions
 } Slot;
 // The table is read and written under one lock: a Poll on one thread while another opens or closes a slot sees either
 // the old socket or the new one, whole. Calls use a copy of the slot, so no call holds the lock while it waits.
@@ -212,6 +214,130 @@ static void addr_out(const struct sockaddr_in *h, uint8_t *b, uint32_t *len) {
     *len = 16;
 }
 
+// Internet sessions use actual UDP loopback sockets for readiness. Only the paired game's sidecar
+// can receive frames; no guest address is ever sent to the host network in this mode.
+static int internet_endpoint(struct sockaddr_in *bridge, uint8_t token[16]) {
+    uint16_t port;
+    if (!ov_lansession_bridge(&port, token)) return 0;
+    memset(bridge, 0, sizeof *bridge);
+    bridge->sin_family = AF_INET;
+    bridge->sin_addr.s_addr = htonl(0x7f000001u);
+    bridge->sin_port = htons(port);
+    return 1;
+}
+static int internet_control(HostSock s, uint8_t op, uint16_t port) {
+    struct sockaddr_in bridge;
+    uint8_t token[16], b[OI_HEADER];
+    if (!internet_endpoint(&bridge, token)) return -1;
+    oi_header(b, token, op, port, 0);
+    int n = sendto(s, (const char *)b, sizeof b, 0, (struct sockaddr *)&bridge, sizeof bridge);
+    return n == (int)sizeof b ? 0 : -1;
+}
+static int internet_bind(int fd, uint16_t port) {
+    int r = -1;
+    plat_mutex_lock(&slots_lock);
+    if (fd < 0 || fd >= NSOCK || !slots[fd].used) {
+        fail(G_EBADF);
+        goto done;
+    }
+    Slot *sl = &slots[fd];
+    if (sl->internet_local) {
+        fail(G_EINVAL);
+        goto done;
+    }
+    if (port)
+        for (int i = 0; i < NSOCK; i++)
+            if (slots[i].used && slots[i].internet_local == port) {
+                fail(G_EADDRINUSE);
+                goto done;
+            }
+    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr = {.s_addr = htonl(0x7f000001u)}};
+    if (bind(sl->s, (struct sockaddr *)&a, sizeof a) < 0) {
+        fail(host_errno());
+        goto done;
+    }
+    if (!port) {
+        socklen_t n = sizeof a;
+        if (getsockname(sl->s, (struct sockaddr *)&a, &n) < 0) {
+            fail(host_errno());
+            goto done;
+        }
+        port = a.sin_port;
+        for (int i = 0; i < NSOCK; i++)
+            if (slots[i].used && slots[i].internet_local == port) {
+                fail(G_EADDRINUSE);
+                goto done;
+            }
+    }
+    sl->internet_local = port;
+    if (internet_control(sl->s, OI_REGISTER, port) < 0) {
+        fail(host_errno());
+        goto done;
+    }
+    r = 0;
+done:
+    plat_mutex_unlock(&slots_lock);
+    return r;
+}
+static int internet_bound(int fd, Slot *sl) {
+    if (sl->internet_local) return 0;
+    if (internet_bind(fd, 0) < 0) return -1;
+    return slot_get(fd, sl);
+}
+static int internet_send_frame(Slot *sl, uint16_t dst, const void *data, size_t n) {
+    struct sockaddr_in bridge;
+    uint8_t token[16], frame[65507];
+    if (!dst || !internet_endpoint(&bridge, token)) {
+        fail(G_ENOTCONN);
+        return -1;
+    }
+    if (n > OI_MAX_PAYLOAD) {
+        fail(G_EMSGSIZE);
+        return -1;
+    }
+    oi_header(frame, token, OI_DATA, sl->internet_local, dst);
+    if (n) memcpy(frame + OI_HEADER, data, n);
+    int sent = sendto(sl->s, (const char *)frame, (int)(n + OI_HEADER), 0, (struct sockaddr *)&bridge, sizeof bridge);
+    if (sent != (int)(n + OI_HEADER)) {
+        fail(sent < 0 ? host_errno() : G_EIO);
+        return -1;
+    }
+    return (int)n;
+}
+static int internet_recv_frame(Slot *sl, void *data, size_t cap, int flags, struct sockaddr_in *peer) {
+    struct sockaddr_in bridge, from;
+    socklen_t len = sizeof from;
+    uint8_t token[16], frame[65507];
+    uint16_t src, dst;
+    if (!internet_endpoint(&bridge, token)) {
+        fail(G_ENOTCONN);
+        return -1;
+    }
+    int n = recvfrom(sl->s, (char *)frame, sizeof frame, flags, (struct sockaddr *)&from, &len);
+    if (n < 0) {
+        fail(host_errno());
+        return -1;
+    }
+    if (from.sin_family != AF_INET || from.sin_addr.s_addr != bridge.sin_addr.s_addr ||
+        from.sin_port != bridge.sin_port || !oi_decode(frame, (size_t)n, token, OI_DATA, &src, &dst) ||
+        dst != sl->internet_local || (sl->internet_peer && src != sl->internet_peer)) {
+        if (flags & MSG_PEEK) recvfrom(sl->s, (char *)frame, sizeof frame, 0, NULL, NULL);
+        fail(G_EAGAIN);
+        return -1;
+    }
+    size_t bytes = (size_t)n - OI_HEADER;
+    if (bytes > cap) {
+        fail(G_EMSGSIZE);
+        return -1;
+    }
+    if (bytes) memcpy(data, frame + OI_HEADER, bytes);
+    memset(peer, 0, sizeof *peer);
+    peer->sin_family = AF_INET;
+    peer->sin_port = src;
+    memcpy(&peer->sin_addr, ov_lansession_peer(), 4);
+    return (int)bytes;
+}
+
 // LAN only: Bind and SendTo take only addresses that never leave a local network, so LAN play cannot reach any server
 // on the internet (Nintendo's or another), whatever the game asks: any (bind), loopback, the private ranges of RFC 1918,
 // shared address space (RFC 6598, the virtual LANs of Tailscale and the like), link-local, multicast and broadcast. The
@@ -322,15 +448,18 @@ static void ov_socket(Cpu *c) {
 static void ov_close(Cpu *c) {
     int fd = (int)arg_x(c, 0), open = 0;
     HostSock s = HOST_BAD;
+    uint16_t internet_local = 0;
     LAN_OR_DOWN(c);
     plat_mutex_lock(&slots_lock);   // freed before the host socket closes: no new call can take it meanwhile
-    if (fd >= 0 && fd < NSOCK && slots[fd].used) s = slots[fd].s, slots[fd].used = 0, open = 1;
+    if (fd >= 0 && fd < NSOCK && slots[fd].used)
+        s = slots[fd].s, internet_local = slots[fd].internet_local, slots[fd].used = 0, open = 1;
     plat_mutex_unlock(&slots_lock);
     if (!open) {
         fail(G_EBADF);
         ret_x(c, (uint64_t)-1);
         return;
     }
+    if (internet_local) internet_control(s, OI_CLOSE, internet_local);
     host_close(s);
     ret_x(c, 0);
 }
@@ -355,8 +484,9 @@ static void ov_bind(Cpu *c) {
         if (local && !a.sin_addr.s_addr) memcpy(&a.sin_addr, local, 4);
         if (local && memcmp(&a.sin_addr, local, 4)) fail(G_EADDRNOTAVAIL);
         else {
-            r = bind(sl.s, (struct sockaddr *)&a, sizeof a);
-            if (r < 0) fail(host_errno());
+            r = ov_lansession_internet() ? internet_bind((int)arg_x(c, 0), a.sin_port)
+                                         : bind(sl.s, (struct sockaddr *)&a, sizeof a);
+            if (r < 0 && !ov_lansession_internet()) fail(host_errno());
         }
         lan_trace("bind", (int)arg_x(c, 0), &a, r);
     }
@@ -370,7 +500,21 @@ static void ov_connect(Cpu *c) {
     LAN_OR_DOWN(c);
     if (!slot_get((int)arg_x(c, 0), &sl) && !addr_in(arg_p(c, 1), (uint32_t)arg_x(c, 2), &a) &&
         !lan_check(&a, "Connect")) {
-        if (!ov_lansession_accept((const uint8_t *)&a.sin_addr)) fail(G_ENETUNREACH);
+        if (ov_lansession_internet()) {
+            int fd = (int)arg_x(c, 0);
+            if (!a.sin_port || memcmp(&a.sin_addr, ov_lansession_peer(), 4))
+                fail(G_ENETUNREACH);
+            else if (!internet_bound(fd, &sl)) {
+                plat_mutex_lock(&slots_lock);
+                if (slots[fd].used && slots[fd].s == sl.s) {
+                    slots[fd].internet_peer = a.sin_port;
+                    r = 0;
+                } else
+                    fail(G_EBADF);
+                plat_mutex_unlock(&slots_lock);
+            }
+        } else if (!ov_lansession_accept((const uint8_t *)&a.sin_addr))
+            fail(G_ENETUNREACH);
         else {
             r = connect(sl.s, (struct sockaddr *)&a, sizeof a);
             if (r < 0) fail(host_errno());
@@ -387,6 +531,20 @@ static void ov_sockname(Cpu *c, int peer) {
     int r = -1;
     LAN_OR_DOWN(c);
     if (!slot_get((int)arg_x(c, 0), &sl)) {
+        if (ov_lansession_internet()) {
+            memset(&a, 0, sizeof a);
+            a.sin_family = AF_INET;
+            a.sin_port = peer ? sl.internet_peer : sl.internet_local;
+            if (peer && !a.sin_port)
+                fail(G_ENOTCONN);
+            else {
+                memcpy(&a.sin_addr, peer ? ov_lansession_peer() : ov_lansession_local(), 4);
+                r = 0;
+            }
+            if (!r) addr_out(&a, arg_p(c, 1), arg_p(c, 2));
+            ret_x(c, (uint64_t)(int64_t)r);
+            return;
+        }
         if (peer) r = getpeername(sl.s, (struct sockaddr *)&a, &len);
         else r = getsockname(sl.s, (struct sockaddr *)&a, &len);
         if (r < 0) fail(host_errno());
@@ -416,7 +574,8 @@ static void ov_ioctl(Cpu *c) {
             r = ioctl(sl.s, FIONREAD, &count);
 #endif
             if (r < 0) fail(host_errno());
-            else *value = (uint32_t)count;
+            else
+                *value = ov_lansession_internet() && count >= OI_HEADER ? (uint32_t)count - OI_HEADER : (uint32_t)count;
         }
     } else fail(G_EINVAL);
     ret_x(c, (uint64_t)(int64_t)r);
@@ -541,6 +700,20 @@ static void socket_receive(Cpu *c, int with_address) {
     socklen_t alen = sizeof a;
     mem_commit_range(arg_x(c, 1), arg_x(c, 2));
     memset(&a, 0, sizeof a);
+    if (ov_lansession_internet()) {
+        int flags = hf;
+#ifndef _WIN32
+        flags |= MSG_DONTWAIT;
+#endif
+        int n = internet_recv_frame(&sl, arg_p(c, 1), (size_t)arg_x(c, 2), flags, &a);
+        if (n >= 0) {
+            static volatile int32_t internet_received;
+            if (plat_inc32(&internet_received) <= 4) lan_trace("internet received from", (int)arg_x(c, 0), &a, n);
+            if (with_address) addr_out(&a, arg_p(c, 4), arg_p(c, 5));
+        }
+        ret_x(c, (uint64_t)(int64_t)n);
+        return;
+    }
 #ifdef _WIN32
     int n = recvfrom(sl.s, arg_p(c, 1), (int)arg_x(c, 2), hf, (struct sockaddr *)&a, &alen);
 #else
@@ -590,6 +763,26 @@ static void socket_send(Cpu *c, int with_address) {
         }
         to = &a;
     }
+    if (ov_lansession_internet()) {
+        int fd = (int)arg_x(c, 0), n = -1;
+        if (to && memcmp(&to->sin_addr, ov_lansession_peer(), 4))
+            fail(G_ENETUNREACH);
+        else if (arg_x(c, 2) > OI_MAX_PAYLOAD)
+            fail(G_EMSGSIZE);
+        else if (!internet_bound(fd, &sl)) {
+            mem_commit_range(arg_x(c, 1), arg_x(c, 2));
+            uint16_t port = to ? to->sin_port : sl.internet_peer;
+            n = internet_send_frame(&sl, port, arg_p(c, 1), (size_t)arg_x(c, 2));
+            static volatile int32_t internet_sent;
+            if (plat_inc32(&internet_sent) <= 4) {
+                struct sockaddr_in target = {.sin_family = AF_INET, .sin_port = port};
+                memcpy(&target.sin_addr, ov_lansession_peer(), 4);
+                lan_trace("internet sent to", fd, &target, n);
+            }
+        }
+        ret_x(c, (uint64_t)(int64_t)n);
+        return;
+    }
     // ponytail: a datagram send does not wait on a LAN, so MSG_DONTWAIT changes nothing here
     mem_commit_range(arg_x(c, 1), arg_x(c, 2));
     int64_t n = to ? sendto(sl.s, arg_p(c, 1), (int)arg_x(c, 2), hf, (struct sockaddr *)to, sizeof a)
diff --git a/runtime/ui/launcher/README.md b/runtime/ui/launcher/README.md
index c7bd6a3..6045c24 100644
--- a/runtime/ui/launcher/README.md
+++ b/runtime/ui/launcher/README.md
@@ -25,3 +25,5 @@ network; the page also lists the hosts it finds on the network (`sdk/ov/ov_landi
 | `launcher_diag.cpp`, `launcher_diag.h` | The Game files page's diagnostic zip: `tools/prepare/diagzip.py` in the package's Python makes one zip of the logs, the settings and the machine's facts in `<game>/diagnostic/`, its last line (`done <zip>` or `error <why>`) read by a thread; the page shows the path and opens the folder. Reads only, sends nothing |
 | `launcher_lastrun.cpp`, `launcher_lastrun.h` | How the last game ended (`tools/prepare/lastrun.py` against `tools/github/signatures.toml`): a known problem with its issue, one a newer release fixes, or an unknown error with the bug form |
 | `launcher_update.cpp`, `launcher_update.h` | The update: at start (`ORBITALS_UPDATE_CHECK`, Menu tab), GitHub's latest published release offered on the start screen (with `ORBITALS_UPDATE_TEST` on Windows, the owner's test builds too: the key in `test-builds.key`, DPAPI-encrypted, to `update.py` on stdin); `tools/prepare/update.py` downloads it, then the new files replace the old ones (Windows: renamed to `*.old`; Linux: the AppImage) and the program starts again, which sets up again only what changed. Test: `ORBITALS_UPDATE_AS=<version> ORBITALS_LAUNCHER_UPDATE=1` |
+
+`launcher_internet_win.cpp`: starts the private Internet LAN pairing helper.
diff --git a/runtime/ui/launcher/launcher.cpp b/runtime/ui/launcher/launcher.cpp
index 18d94f5..45a2ae5 100644
--- a/runtime/ui/launcher/launcher.cpp
+++ b/runtime/ui/launcher/launcher.cpp
@@ -62,6 +62,7 @@ void app_icon_set(SDL_Window *w);   // build/obj/rt/app_icon.c, drawn by tools/b
 enum Page { PAGE_MAIN, PAGE_SETTINGS, PAGE_FILES, PAGE_PLAYERS, PAGE_LAN };
 #ifdef _WIN32
 static void lan_scan(bool on);   // the LAN page's search, below
+extern "C" int launcher_internet_start(int host);
 #endif
 
 static struct {
@@ -578,6 +579,23 @@ static void page_lan(float w, float h) {
     if (L.lan_error != UI_TEXT_COUNT) ImGui::TextColored(col4(LOOK_BAD), "%s", menu_text(L.lan_error));
     if (L.lan_refused[0]) ImGui::TextColored(col4(LOOK_BAD), "%s", L.lan_refused);
 
+    ImGui::Spacing();
+    ImGui::SeparatorText(menu_text(UI_LAUNCH_INTERNET));
+    ImGui::TextWrapped("%s", menu_text(UI_LAUNCH_INTERNET_HELP));
+    if (ImGui::Button(menu_text(UI_LAUNCH_INTERNET_HOST), ImVec2(0, item_height()))) {
+        if (launcher_internet_start(1))
+            L.result = LAUNCHER_QUIT;
+        else
+            L.lan_error = UI_LAUNCH_LAN_START_FAILED;
+    }
+    ImGui::SameLine();
+    if (ImGui::Button(menu_text(UI_LAUNCH_INTERNET_JOIN), ImVec2(0, item_height()))) {
+        if (launcher_internet_start(0))
+            L.result = LAUNCHER_QUIT;
+        else
+            L.lan_error = UI_LAUNCH_LAN_START_FAILED;
+    }
+
     // the hosts the search found: Join on one sets its address and joins (Join by IP stays above, for a network where
     // the search gets no answer)
     ImGui::Spacing();
@@ -608,7 +626,7 @@ static void page_lan(float w, float h) {
     }
     bool back = panel_back_row() || (!ImGui::GetIO().WantTextInput && back_pressed());
     ImGui::End();
-    if (back || L.page != PAGE_LAN || L.result == LAUNCHER_PLAY) lan_scan(false);
+    if (back || L.page != PAGE_LAN || L.result >= 0) lan_scan(false);
     if (back) go_main();
 }
 #endif
diff --git a/runtime/ui/launcher/launcher_internet_win.cpp b/runtime/ui/launcher/launcher_internet_win.cpp
new file mode 100644
index 0000000..3760c2d
--- /dev/null
+++ b/runtime/ui/launcher/launcher_internet_win.cpp
@@ -0,0 +1,56 @@
+// Starts the paired-game helper in a new console. No external program installation or shell command.
+#include <windows.h>
+#include <shellapi.h>
+#include <string>
+static std::wstring quote(const std::wstring &s) {
+    std::wstring out = L"\"";
+    unsigned slashes = 0;
+    for (wchar_t c : s) {
+        if (c == L'\\') {
+            ++slashes;
+            continue;
+        }
+        if (c == L'\"') {
+            out.append(slashes * 2 + 1, L'\\');
+            out += c;
+        } else {
+            out.append(slashes, L'\\');
+            out += c;
+        }
+        slashes = 0;
+    }
+    out.append(slashes * 2, L'\\');
+    out += L'\"';
+    return out;
+}
+extern "C" int launcher_internet_start(int host) {
+    wchar_t path[32768];
+    DWORD n = GetModuleFileNameW(NULL, path, 32768);
+    if (!n || n >= 32768) return 0;
+    std::wstring game(path, n), dir = game.substr(0, game.find_last_of(L"\\/")),
+                                node = dir + L"\\internet\\runtime\\node.exe",
+                                script = dir + L"\\internet\\game-peer.cjs";
+    if (GetFileAttributesW(node.c_str()) == INVALID_FILE_ATTRIBUTES ||
+        GetFileAttributesW(script.c_str()) == INVALID_FILE_ATTRIBUTES)
+        return 0;
+    std::wstring cmd = quote(node) + L" " + quote(script) + L" " + (host ? L"host" : L"guest") + L" " + quote(game);
+    int argc = 0;
+    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
+    if (argv) {
+        for (int i = 1; i + 1 < argc; i++)
+            if (!wcscmp(argv[i], L"--profile") || !wcscmp(argv[i], L"--exefs") || !wcscmp(argv[i], L"--romfs") ||
+                !wcscmp(argv[i], L"--nup")) {
+                cmd += L" " + quote(argv[i]);
+                cmd += L" " + quote(argv[++i]);
+            }
+        LocalFree(argv);
+    }
+    STARTUPINFOW si = {};
+    si.cb = sizeof si;
+    PROCESS_INFORMATION pi = {};
+    if (!CreateProcessW(node.c_str(), cmd.data(), NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, dir.c_str(), &si, &pi))
+        return 0;
+    CloseHandle(pi.hThread);
+    CloseHandle(pi.hProcess);
+    return 1;
+}
````

</details>


### 23/12/2026 — FSR temporel : fondations testées côté ChatGPT, pas encore prêt pour un essai du mainteneur

- Demande Sined : seul FSR temporel/DLSS reste à examiner (benchmark déjà présent, inversion des écrans et sortie audio rejetées). Faire les tests côté IA puis **un seul essai en jeu** de Sined quand le vrai build sera prêt. Base `5d77a1d1bfe98ca5756b35185b89e709176cef49` (0.7.3), référence Liftoff `aeb9c5e`. Liftoff AGPL : réimplémentation indépendante, API AMD SDK MIT, ne pas copier son renderer.
- **Vérifié dans le code** : FSR1 actuel agit sur l'image finale, pas sur les vues 3D. Liftoff intercepte ses deux passes d'agrandissement et reconstruit le mouvement caméra (pas d'authentiques vecteurs de déplacement des objets). Identifiants de son census public 1.0.5 : VS `1375871dacf06957`, FS1 `2f85c99f9ad2ed4d`, FS2 `4c0eb1fff8a74f4e` ; cinq lignes de pipelines associant ces FS au même VS. **Attention aux clés** : Liftoff SHA256 préfixe 8 octets de control[0:0x48] (4 octets à +0x30 mis à zéro) + code brut de longueur control+0x44 ; notre clé SHA256 de 0xd8 octets de control + code tronqué est différente. Fonction indépendante avec lecture protégée, 12 000 fixtures comparées à la fonction de référence publique : résultat identique, invalides rejetés. Aucun vrai shader du jeu lu, correspondance d'exécution non prouvée.
- **Test Vulkan réel sur CPU (Mesa llvmpipe 25.0.7 / LLVM 19, pas GPU matériel)** : ICD officiel Debian extrait localement ; Compute de préparation mouvement/depth indépendant, glslang + spirv-val Vulkan 1.3, D32 atlas partagé, sortie R32F/RG16F séparée par vue. 64 images × 2 vues × 187 pixels = 23 936 pixels comparés, écart maximal 0,001952 pixel, pas d'erreur ni mélange des yeux. 45 000 comparaisons de points en perspective (erreur max 0,000102), 30 000 limites de recadrage, 20 000 plans valides et 180 000 invalides/stale/alias/mauvaise vue rejetés. Pas de vrai mouvement d'objet ni capture en jeu.
- **SDK officiel AMD** 2.4 (7539ae8) : headers MIT, DLL signées Windows téléchargées en scratch (pas redistribuées) SHA256 loader `38a56a01fb3565c0757d9f5c1e4e69de4b65e5f2e5769b323b200dc1f142bab9`, provider `4a7e895af6e0b615d40a84d59eb8c2b1054ad91cdd0c739567940270d51bdab7` vérifiés. Exports FFX et versions 3.1.6/4.1.2 présentes. Wrapper indépendant compilé COFF Windows x64, 20 005 appels mock API, 4 contextes correctement créés/détruits, historique par œil, choix strict 3.1, reset et fences sous ASan/UBSan. **Pas de vrai dispatch FSR AMD** : Wine 10.0 avorte à la création de son prefix avant exécution (free invalid pointer, deux essais). Ne pas répéter le même Wine. Tests sur GPU logiciel du shader d'entrée seulement.
- **Compilé runtime Windows, 262 étapes** : `ORBITALS_TEMPORAL_TRACE=1` identifie les deux passes à partir de la clé alternative, mémorise par serial/programme/thread, observe seulement source déjà liée, cible/viewport et UBO candidats. Pas de changement de rendu, OFF par défaut ; c'est un diagnostic non livré au mainteneur, **pas FSR**. ID 6403bfc6dcab72c4, SHA256 EXE `80007e42aed306de25296e160399c9c6ef7d272be286c32c11619660d72db7d3`. Patch exact ci-dessous, SHA256 `b9bafefd1b95ed6cb8251f29ce019f8e645e9ea7b52e24472c4acdb2abd93cc4`. Archive de fondations source/tests `orbitals-temporal-foundation.zip`, SHA256 `80e33f5ae77c78870ae6216baf0b7eafc5bb8ce1c4003a0b64e30105d3844640` conservée côté assistant, aucune donnée du jeu ni DLL propriétaire.
- Suite : implémenter FSR 3.1 seul et opt-in. Identifier le véritable UBO caméra 6048 (offsets Liftoff +0/+448/+944 à vérifier), lecture depuis host snapshot alignée (`vk_usnap_host_wanted` avant `vk_usnap_begin`, pas lecture de mémoire live), préserver ordonnancement sérialisé pour le pilote expérimental seulement. Associer premier/second draw via identité/génération et frame, jamais conserver pointeur VkTexImage au-delà de sa durée de vie. Deux contextes/images séparées pour gauche/droite, profondeur/couleur au bon recadrage, vérifier formats et jitter seulement sur géométrie, reset aux cuts/tailles. Conserver les deux draws stock tant que la replacement n'a pas réussi ; fallback intact et FSR1 existant. Ne pas activer en HDR, animation de split ou caméra absente sans validation. FSR ne doit pas être présenté comme gain CPU chapitre 6. DLSS plus tard. Pas de demande d'essai à Sined tant que ce n'est pas le vrai build intégrant le fournisseur.

<details>
<summary>Patch de repérage compilé (diagnostic seul, non livré)</summary>

```diff
diff --git a/runtime/gfx/vk/exec/README.md b/runtime/gfx/vk/exec/README.md
index 195ee63..7c8fbc0 100644
--- a/runtime/gfx/vk/exec/README.md
+++ b/runtime/gfx/vk/exec/README.md
@@ -22,3 +22,5 @@ and dispatches, descriptors, and their parallel recording.
 | `vk_exec_par.c` | `ORBITALS_REPLAY_PAR`: a submit recorded in chunks on several threads after a light walk that tracks the state (`ORBITALS_REPLAY_WALK` measures it) |
 | `vk_mesh_cs.c` | Task/mesh as compute without mesh shaders: VRAM buffers per submit, compaction pipeline and whether a draw takes that path (`ORBITALS_MESH_COMPUTE`) |
 | `vk_ind_read.c` | Diagnostics `ORBITALS_IND_READ` (indirect arguments the GPU used, copied at the end of each pass; with a VS list, `indw:` lines name the dispatches, draws, copies and clears that wrote absurd arguments) and `ORBITALS_IND_BARRIER` (their barriers without copies) |
+
+`vk_temporal_probe.c`, `vk_temporal_probe.h`, `vk_temporal_refid.c`, `vk_temporal_refid.h`: opt-in trace of known 1.0.5 upscale pass candidates, without replacing draws.
diff --git a/runtime/gfx/vk/exec/vk_exec_draw.c b/runtime/gfx/vk/exec/vk_exec_draw.c
index 7db6516..768f43d 100644
--- a/runtime/gfx/vk/exec/vk_exec_draw.c
+++ b/runtime/gfx/vk/exec/vk_exec_draw.c
@@ -26,6 +26,7 @@
 #include "tex.h"
 #include "vk.h"
 #include "vk_draw_internal.h"
+#include "vk_temporal_probe.h"
 #include "vk_exec.h"
 #include "vk_reuse.h"
 #include "platform/platform.h"
@@ -753,6 +754,7 @@ static int prepare_draw_in(VkExec *ex, int prim, int32_t count, int restart, int
     repeat_stats(ex, info);
     PD_MARK(PD_STATE);
     bind_resources(ex, info);
+    if (!mesh && vk_temporal_probe_enabled()) vk_temporal_probe_draw(ex, vs, fs);
     PD_MARK(PD_RES);
     if (fbl & ex->fb_dirty) feedback_barrier(ex);
     feedback_written(ex, &s);
diff --git a/runtime/gfx/vk/exec/vk_temporal_probe.c b/runtime/gfx/vk/exec/vk_temporal_probe.c
new file mode 100644
index 0000000..78b538f
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_probe.c
@@ -0,0 +1,94 @@
+// Opt-in identification of the two known Orbitals 1.0.5 enlargement passes. This traces a candidate, not an upscaler.
+#include "vk_temporal_probe.h"
+#include "vk_temporal_refid.h"
+#include "vk_draw_internal.h"
+#include "cfg.h"
+#include "host.h"
+#include "platform/platform.h"
+#include <string.h>
+#include <stdlib.h>
+#define MEMO_N 1024
+static _Thread_local struct {
+    uint64_t serial;
+    int pass;
+} memo[MEMO_N];
+static volatile int32_t log_count;
+int vk_temporal_probe_enabled(void) {
+    static int enabled = -1;
+    int v = __atomic_load_n(&enabled, __ATOMIC_ACQUIRE);
+    if (v < 0) {
+        const char *e = cfg_get("ORBITALS_TEMPORAL_TRACE");
+        v = e && !strcmp(e, "1");
+        __atomic_store_n(&enabled, v, __ATOMIC_RELEASE);
+    }
+    return v;
+}
+static int guarded_read(void *ctx, uintptr_t address, void *dst, size_t bytes) {
+    (void)ctx;
+    return plat_mem_read((uint64_t)address, dst, bytes);
+}
+static uint64_t stage_ref(const prog_t *p, int stage) {
+    const uint8_t *ctl, *code;
+    uint32_t len;
+    uint64_t id = 0;
+    if (!find_stage(p, stage, &ctl, &code, &len))
+        return 0;
+    temporal_reference_id(guarded_read, rt_sha256, NULL, (uintptr_t)ctl, (uintptr_t)code, &id);
+    return id;
+}
+static int pass_id(const prog_t *p) {
+    uint64_t serial = p->serial;
+    unsigned at = (unsigned)((serial * 0x9E3779B97F4A7C15ull) >> (64 - 10));
+    if (serial && memo[at].serial == serial)
+        return memo[at].pass;
+    // Cheap vertex filter: the published pipeline census uses the same fullscreen vertex program for both stages.
+    uint64_t vs = stage_ref(p, NVN_STAGE_VS), fs = vs == UINT64_C(0x1375871dacf06957) ? stage_ref(p, NVN_STAGE_FS) : 0;
+    int pass = temporal_reference_pass(vs, fs);
+    if (serial) {
+        memo[at].serial = serial;
+        memo[at].pass = pass;
+    }
+    return pass;
+}
+void vk_temporal_probe_draw(VkExec *ex, const GfxShader *vs, const GfxShader *fs) {
+    if (!vs || !fs || !ex->prog)
+        return;
+    int pass = pass_id(ex->prog);
+    if (!pass || plat_inc32(&log_count) > 256)
+        return;
+    const uint8_t *id = gfx_shader_input_id(fs);
+    const GfxShaderRes *res;
+    int count = gfx_shader_resources(fs, GFX_RES_TEX, &res);
+    uint32_t sw = 0, sh = 0, fmt = 0, samples = 0;
+    int slot = -1;
+    if (count == 1 && res[0].count == 1 && !res[0].separate && res[0].type == 3) {
+        uint64_t h = image_res_handle(ex, NVN_STAGE_FS, res, 0, 0);
+        if (h)
+            slot = (int)(h & 0xfffff);
+        if (slot >= 0) {
+            vk_texture_lock();
+            // Observe only a texture already checked by the real descriptor binding, never force a new upload just to
+            // trace.
+            if (vk_texture_checked(slot, vk_texture_epoch())) {
+                const VkTexImage *img = vk_texture_by_id_locked(slot, NULL, NULL);
+                if (img) {
+                    sw = img->width;
+                    sh = img->height;
+                    fmt = (uint32_t)img->format;
+                    samples = img->samples;
+                }
+            }
+            vk_texture_unlock();
+        }
+    }
+    unsigned candidates = 0;
+    for (int u = 0; u < 18; u++)
+        if (ex->ubo[NVN_STAGE_VS][u].size == 6048 && ex->ubo[NVN_STAGE_VS][u].addr)
+            candidates++;
+    rt_log("temporal: stage %d f%llu fence %llu key %02x%02x%02x%02x%02x%02x%02x%02x texture-slot %d tex-count %d "
+           "source %ux%u fmt %u samples %u target %ux%u fmt %u vp %.0f %.0f %.0f %.0f depth %ux%u camera-ubo %u",
+           pass, (unsigned long long)vk_exec_presented, (unsigned long long)ex->fence, id[0], id[1], id[2], id[3],
+           id[4], id[5], id[6], id[7], slot, count, sw, sh, fmt, samples, ex->color[0].width, ex->color[0].height,
+           (unsigned)ex->color[0].format, ex->vp[0][0], ex->vp[0][1], ex->vp[0][2], ex->vp[0][3], ex->depth.width,
+           ex->depth.height, candidates);
+}
diff --git a/runtime/gfx/vk/exec/vk_temporal_probe.h b/runtime/gfx/vk/exec/vk_temporal_probe.h
new file mode 100644
index 0000000..5b9859a
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_probe.h
@@ -0,0 +1,5 @@
+#pragma once
+#include "vk_exec.h"
+// Only records metadata; never replaces a draw, invokes the vendor upscaler, or changes the default replay mode.
+int vk_temporal_probe_enabled(void);
+void vk_temporal_probe_draw(VkExec *ex, const GfxShader *vs, const GfxShader *fs);
diff --git a/runtime/gfx/vk/exec/vk_temporal_refid.c b/runtime/gfx/vk/exec/vk_temporal_refid.c
new file mode 100644
index 0000000..e78eef5
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_refid.c
@@ -0,0 +1,49 @@
+#include "vk_temporal_refid.h"
+#include <stdlib.h>
+#include <string.h>
+#define CONTROL_PREFIX 0x48u
+#define CODE_LIMIT (1u << 24)
+static uint32_t le32(const uint8_t *p) {
+    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
+}
+int temporal_reference_id(TemporalRead read, TemporalHash hash, void *ctx, uintptr_t control, uintptr_t code,
+                          uint64_t *id) {
+    if (!id)
+        return 0;
+    *id = 0;
+    if (!read || !hash || !control || !code || control > UINTPTR_MAX - CONTROL_PREFIX)
+        return 0;
+    uint8_t header[CONTROL_PREFIX], digest[32];
+    if (!read(ctx, control, header, sizeof header))
+        return 0;
+    // Orbitals' NVN2 control marker; fail closed for other control layouts.
+    if (le32(header) != 0x98761234u || le32(header + 4) != 0xc9u)
+        return 0;
+    uint32_t bytes = le32(header + 0x44);
+    if (!bytes || bytes >= CODE_LIMIT || code > UINTPTR_MAX - bytes)
+        return 0;
+    // The alternate census key omits allocator/control-length bookkeeping at +0x30 and retains raw code padding.
+    memset(header + 0x30, 0, 4);
+    uint8_t *joined = malloc(sizeof header + bytes);
+    if (!joined)
+        return 0;
+    memcpy(joined, header, sizeof header);
+    if (!read(ctx, code, joined + sizeof header, bytes)) {
+        free(joined);
+        return 0;
+    }
+    hash(joined, sizeof header + bytes, digest);
+    free(joined);
+    for (int i = 0; i < 8; i++)
+        *id = (*id << 8) | digest[i];
+    return 1;
+}
+int temporal_reference_pass(uint64_t vertex, uint64_t fragment) {
+    if (vertex != UINT64_C(0x1375871dacf06957))
+        return 0;
+    if (fragment == UINT64_C(0x2f85c99f9ad2ed4d))
+        return 1;
+    if (fragment == UINT64_C(0x4c0eb1fff8a74f4e))
+        return 2;
+    return 0;
+}
diff --git a/runtime/gfx/vk/exec/vk_temporal_refid.h b/runtime/gfx/vk/exec/vk_temporal_refid.h
new file mode 100644
index 0000000..3ac51b8
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_refid.h
@@ -0,0 +1,11 @@
+#pragma once
+#include <stddef.h>
+#include <stdint.h>
+// Compatibility identifiers for the published Liftoff 1.0.5 pipeline census.
+// This is an independent identity calculation, not Orbitals Together's prepared shader cache key.
+// A caller must supply complete, safely readable spans and must not infer the raw key from a trimmed key.
+typedef int (*TemporalRead)(void *ctx, uintptr_t address, void *dst, size_t bytes);
+typedef void (*TemporalHash)(const void *bytes, size_t size, uint8_t digest[32]);
+int temporal_reference_id(TemporalRead read, TemporalHash hash, void *ctx, uintptr_t control, uintptr_t code,
+                          uint64_t *id);
+int temporal_reference_pass(uint64_t vertex, uint64_t fragment);
```

</details>


## 23/12/2026 — FSR 3.1 intégré expérimentalement, premier essai Windows unique (teupu)

**État : build compilé et livré en privé, PAS validé en jeu/GPU.** Base exacte `5d77a1d1bfe98ca5756b35185b89e709176cef49` (0.7.3), RT_GAME_ID `6403bfc6dcab72c4`, EXE SHA256 `8392593da93b6e4def7158bfaa467ab378e5b41ddfc4c14029029d22be77089d`. ZIP `Orbitals-FSR31-test-Windows-x64.zip` SHA256 `c697eee547511b0cc449b413cd87369a87ec6a393ad8c76e945ee9308801996a`. Le code source n'a pas été poussé sur main ; appliquer le diff complet ci-dessous uniquement sur la base indiquée, pas en plus de la trace précédente.

- `ORBITALS_TEMPORAL_FSR=1` (désactivé par défaut), deux contextes officiels FSR 3.1 via DLL AMD intégrales vérifiées et séparées, deux historiques. Pas de DLSS ni de génération d'images. Les shaders du jeu ne sont pas redistribués. SDK officiel `7539ae8`, licence redist jointe au ZIP. Jitter et reconstruction des vecteurs de déplacement **caméra uniquement**, pas de vélocités des objets. Correspondance exacte passée par les IDs de la census 1.0.5, pas encore observée sur vraie capture Orbitals. Copie privée RGBA16F, matching stage 1→2, dispatch, remplacement de la moitié de l'image avant HUD uniquement si tous les guards passent. En cas de refus, l'image stock n'est pas écrasée ; le jitter géométrique peut toutefois rester dans l'image de la frame. Mode test sérialisé par prudence, aucun gain FPS affirmé.
- Tests hors jeu : 23 936 pixels depth/motion Vulkan logiciel ; **1 179 648 pixels** sur les fonctions exactes d'adaptateur (copie/crop/blit) avec fournisseur GPU **simulé** : 8 cas, 7 remplacements, 9 appels, erreurs/lien périmé/scissor/caméra/fence refusés et stock préservé. 20 005 appels API mock testés sur le wrapper runtime exact, 4 contextes. Clang Windows x64 lié sans erreur ; pas d'exécution Windows (Wine indisponible), pas de dispatch AMD réel / RTX2080/4080, pas de test gameplay. Patch reverse-check réussi ; seuls espaces de fin dans les en-têtes MIT upstream non changés.
- Sined a demandé un seul test : extraire ZIP à côté du jeu préparé 0.7.3 (EXE normal intact), lancer `Test-FSR31.cmd` (50% interne, SDR, FG off, replay async off), 30 s de gameplay à deux vues, puis nouveau `logs/orbitals.log`. Chercher `temporal: FSR3.1 view 0` et `view 1` pour confirmer activation ; sinon stock / motif de rejet, ne pas annoncer un succès. Aucun Prepare. Ne pas demander une série de tests intermédiaires. Le ZIP privé contient également le correctif intégral et le harnais Vulkan logiciel C.

<details><summary>Patch exact du build FSR 3.1 — base 5d77a1d</summary>

```diff
diff --git a/runtime/gfx/vk/device/vk_device.c b/runtime/gfx/vk/device/vk_device.c
index b913bbd..ee12828 100644
--- a/runtime/gfx/vk/device/vk_device.c
+++ b/runtime/gfx/vk/device/vk_device.c
@@ -12,6 +12,7 @@
 #include "cfg.h"
 #include "host.h"
 #include "vk.h"
+#include "vk_temporal.h"
 #include "vk_defaults.h"
 #include "platform/platform.h"
 
@@ -518,7 +519,7 @@ static long g_errors_total;     // outlives the device so the probe can print it
 static void destroy_all(void) {
     gfx_window_release_vk();
     if (g_vk.device) vkDeviceWaitIdle(g_vk.device);
-    if (g_vk.device) vk_astc_release(), vk_crumbs_release();
+    if (g_vk.device) vk_temporal_release(&g_vk), vk_astc_release(), vk_crumbs_release();
     if (g_vk.timeline) vkDestroySemaphore(g_vk.device, g_vk.timeline, NULL);
     vk_headroom_stop();
     if (g_vk.vma) vk_tex_pool_stop();   // its thread joined and its pool gone (vk_shutdown without vk_mem_shutdown)
diff --git a/runtime/gfx/vk/exec/README.md b/runtime/gfx/vk/exec/README.md
index 195ee63..e0e2b13 100644
--- a/runtime/gfx/vk/exec/README.md
+++ b/runtime/gfx/vk/exec/README.md
@@ -22,3 +22,9 @@ and dispatches, descriptors, and their parallel recording.
 | `vk_exec_par.c` | `ORBITALS_REPLAY_PAR`: a submit recorded in chunks on several threads after a light walk that tracks the state (`ORBITALS_REPLAY_WALK` measures it) |
 | `vk_mesh_cs.c` | Task/mesh as compute without mesh shaders: VRAM buffers per submit, compaction pipeline and whether a draw takes that path (`ORBITALS_MESH_COMPUTE`) |
 | `vk_ind_read.c` | Diagnostics `ORBITALS_IND_READ` (indirect arguments the GPU used, copied at the end of each pass; with a VS list, `indw:` lines name the dispatches, draws, copies and clears that wrote absurd arguments) and `ORBITALS_IND_BARRIER` (their barriers without copies) |
+
+`vk_temporal_probe.c`, `vk_temporal_probe.h`, `vk_temporal_refid.c`, `vk_temporal_refid.h`: opt-in trace of known 1.0.5 upscale pass candidates, without replacing draws.
+
+`vk_temporal_win.c`, `vk_temporal.h`, `vk_temporal_math.c`, `vk_temporal_math.h`,
+`vk_temporal_bridge_win.c`, `vk_temporal_bridge.h`, `vk_temporal_motion_spv.h`, `ffx_vendor/`:
+experimental Windows FSR 3.1 integration, off by default, using separate histories per split-screen view.
diff --git a/runtime/gfx/vk/exec/ffx_vendor/LICENSE b/runtime/gfx/vk/exec/ffx_vendor/LICENSE
new file mode 100644
index 0000000..fd6310b
--- /dev/null
+++ b/runtime/gfx/vk/exec/ffx_vendor/LICENSE
@@ -0,0 +1,22 @@
+// This file is part of the FidelityFX SDK.
+//
+// Copyright (C) 2026 Advanced Micro Devices, Inc.
+// 
+// Permission is hereby granted, free of charge, to any person obtaining a copy
+// of this software and associated documentation files(the "Software"), to deal
+// in the Software without restriction, including without limitation the rights
+// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
+// copies of the Software, and to permit persons to whom the Software is
+// furnished to do so, subject to the following conditions :
+//
+// The above copyright notice and this permission notice shall be included in
+// all copies or substantial portions of the Software.
+//
+// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
+// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
+// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
+// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
+// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
+// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
+// THE SOFTWARE.
+
diff --git a/runtime/gfx/vk/exec/ffx_vendor/api/include/ffx_api.h b/runtime/gfx/vk/exec/ffx_vendor/api/include/ffx_api.h
new file mode 100644
index 0000000..d351c16
--- /dev/null
+++ b/runtime/gfx/vk/exec/ffx_vendor/api/include/ffx_api.h
@@ -0,0 +1,213 @@
+// This file is part of the FidelityFX SDK.
+//
+// Copyright (C) 2026 Advanced Micro Devices, Inc.
+// 
+// Permission is hereby granted, free of charge, to any person obtaining a copy
+// of this software and associated documentation files(the "Software"), to deal
+// in the Software without restriction, including without limitation the rights
+// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
+// copies of the Software, and to permit persons to whom the Software is
+// furnished to do so, subject to the following conditions :
+//
+// The above copyright notice and this permission notice shall be included in
+// all copies or substantial portions of the Software.
+//
+// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
+// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
+// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
+// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
+// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
+// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
+// THE SOFTWARE.
+
+#pragma once
+
+#if defined(__cplusplus)
+extern "C" {
+#endif  // #if defined(__cplusplus)
+
+#define FFX_API_ENTRY __declspec(dllexport)
+
+#include <stdint.h>
+
+enum FfxApiReturnCodes
+{
+    FFX_API_RETURN_OK                     = 0, ///< The oparation was successful.
+    FFX_API_RETURN_ERROR                  = 1, ///< An error occurred that is not further specified.
+    FFX_API_RETURN_ERROR_UNKNOWN_DESCTYPE = 2, ///< The structure type given was not recognized for the function or context with which it was used. This is likely a programming error.
+    FFX_API_RETURN_ERROR_RUNTIME_ERROR    = 3, ///< The underlying runtime (e.g. D3D12, Vulkan) or effect returned an error code.
+    FFX_API_RETURN_NO_PROVIDER            = 4, ///< No provider was found for the given structure type. This is likely a programming error.
+    FFX_API_RETURN_ERROR_MEMORY           = 5, ///< A memory allocation failed.
+    FFX_API_RETURN_ERROR_PARAMETER        = 6, ///< A parameter was invalid, e.g. a null pointer, empty resource or out-of-bounds enum value.
+    FFX_API_RETURN_PROVIDER_NO_SUPPORT_NEW_DESCTYPE = 7, ///< The structure type given is new and not supported in the old provider. This is likely fixed with driver upgrade or effect DLL upgrade.
+};
+
+typedef void* ffxContext;
+typedef uint32_t ffxReturnCode_t;
+
+#define FFX_API_EFFECT_MASK         0x00ff0000u
+#define FFX_API_BACKEND_MASK        0xff000000u
+#define FFX_API_EFFECT_ID_GENERAL   0x00000000u
+
+// Base Descriptor types
+typedef uint64_t ffxStructType_t;
+typedef struct ffxApiHeader
+{
+    ffxStructType_t      type;  ///< The structure type. Must always be set to the corresponding value for any structure (found nearby with a similar name).
+    struct ffxApiHeader* pNext; ///< Pointer to next structure, used for optional parameters and extensions. Can be null.
+} ffxApiHeader;
+
+typedef ffxApiHeader ffxCreateContextDescHeader;
+typedef ffxApiHeader ffxConfigureDescHeader;
+typedef ffxApiHeader ffxQueryDescHeader;
+typedef ffxApiHeader ffxDispatchDescHeader;
+
+// Extensions for global debug
+#define FFX_API_CONFIGURE_GLOBALDEBUG_LEVEL_SILENCE  0x0000000u
+#define FFX_API_CONFIGURE_GLOBALDEBUG_LEVEL_ERRORS   0x0000001u
+#define FFX_API_CONFIGURE_GLOBALDEBUG_LEVEL_WARNINGS 0x0000002u
+#define FFX_API_CONFIGURE_GLOBALDEBUG_LEVEL_VERBOSE  0xfffffffu
+
+enum FfxApiMsgType
+{
+    FFX_API_MESSAGE_TYPE_ERROR   = 0,
+    FFX_API_MESSAGE_TYPE_WARNING = 1,
+    FFX_API_MESSAGE_TYPE_COUNT
+};
+
+typedef void (*ffxApiMessage)(uint32_t type, const wchar_t* message);
+
+#define FFX_API_CONFIGURE_DESC_TYPE_GLOBALDEBUG 7u
+struct ffxConfigureDescGlobalDebug
+{
+    ffxConfigureDescHeader header;
+    uint64_t               effectId;
+    ffxApiMessage          fpMessage;  ///< A pointer to a function that can receive messages from the runtime. May be null.
+    uint32_t               debugLevel;
+};
+
+#define FFX_API_QUERY_DESC_TYPE_GET_VERSIONS 4u
+struct ffxQueryDescGetVersions
+{
+    ffxQueryDescHeader header;
+    uint64_t createDescType;    ///< Create description for the effect whose versions should be enumerated.
+    void* device;               ///< For DX12: pointer to ID3D12Device. For VK, pointer to VkDeviceContext.
+    uint64_t *outputCount;      ///< Input capacity of id and name arrays. Output number of returned versions. If initially zero, output is number of available versions.
+    uint64_t *versionIds;       ///< Output array of version ids to be used as version overrides. If null, only names and count are returned.
+    const char** versionNames;  ///< Output array of version names for display. If null, only ids and count are returned. If both this and versionIds are null, only count is returned.
+};
+
+#define FFX_API_DESC_TYPE_OVERRIDE_VERSION 5u
+struct ffxOverrideVersion
+{
+    ffxApiHeader header;
+    uint64_t versionId;  ///< Id of version to use. Must be a value returned from a query in ffxQueryDescGetVersions.versionIds array.
+};
+
+#define FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION 6u
+struct ffxQueryGetProviderVersion
+{
+    ffxQueryDescHeader header;
+    uint64_t versionId;      ///< Id of provider being used for queried context. 0 if invalid.
+    const char* versionName; ///< Version name for display. If nullptr, the query was invalid.
+};
+
+// Memory allocation function. Must return a valid pointer to at least size bytes of memory aligned to hold any type.
+// May return null to indicate failure. Standard library malloc fulfills this requirement.
+typedef void* (*ffxAlloc)(void* pUserData, uint64_t size);
+
+// Memory deallocation function. May be called with null pointer as second argument.
+typedef void (*ffxDealloc)(void* pUserData, void* pMem);
+
+typedef struct ffxAllocationCallbacks
+{
+    void* pUserData;
+    ffxAlloc alloc;
+    ffxDealloc dealloc;
+} ffxAllocationCallbacks;
+
+// Creates a FFX object context.
+// Depending on the desc structures provided to this function, the context will be created with the desired version and attributes.
+// Non-zero return indicates error code.
+// Pointers passed in desc must remain live until ffxDestroyContext is called on the context.
+// MemCb may be null; the system allocator (malloc/free) will be used in this case.
+FFX_API_ENTRY ffxReturnCode_t ffxCreateContext(ffxContext* context, ffxCreateContextDescHeader* desc, const ffxAllocationCallbacks* memCb);
+typedef ffxReturnCode_t (*PfnFfxCreateContext)(ffxContext* context, ffxCreateContextDescHeader* desc, const ffxAllocationCallbacks* memCb);
+
+// Destroys an FFX object context.
+// Non-zero return indicates error code.
+// MemCb must be compatible with the callbacks passed into ffxCreateContext.
+FFX_API_ENTRY ffxReturnCode_t ffxDestroyContext(ffxContext* context, const ffxAllocationCallbacks* memCb);
+typedef ffxReturnCode_t (*PfnFfxDestroyContext)(ffxContext* context, const ffxAllocationCallbacks* memCb);
+
+// Configures the provided FFX object context.
+// If context is null, configure operates on any global state.
+// Non-zero return indicates error code.
+FFX_API_ENTRY ffxReturnCode_t ffxConfigure(ffxContext* context, const ffxConfigureDescHeader* desc);
+typedef ffxReturnCode_t (*PfnFfxConfigure)(ffxContext* context, const ffxConfigureDescHeader* desc);
+
+// Queries the provided FFX object context.
+// If context is null, query operates on any global state.
+// Non-zero return indicates error code.
+FFX_API_ENTRY ffxReturnCode_t ffxQuery(ffxContext* context, ffxQueryDescHeader* desc);
+typedef ffxReturnCode_t (*PfnFfxQuery)(ffxContext* context, ffxQueryDescHeader* desc);
+
+// Dispatches work on the given FFX object context defined by the dispatch descriptor.
+// Non-zero return indicates error code.
+FFX_API_ENTRY ffxReturnCode_t ffxDispatch(ffxContext* context, const ffxDispatchDescHeader* desc);
+typedef ffxReturnCode_t (*PfnFfxDispatch)(ffxContext* context, const ffxDispatchDescHeader* desc);
+
+// FFX_API_EFFECT_IDs
+#define FFX_API_EFFECT_ID_UPSCALE                       	0x00010000u
+#define FFX_API_EFFECT_ID_FRAMEGENERATION               	0x00020000u
+#define FFX_API_EFFECT_ID_FRAMEGENERATIONSWAPCHAIN      	0x00030000u
+// Need to keep this ID around for the deprecated VK frame gen swapchain 
+#define FFX_API_EFFECT_ID_FRAMEGENERATIONSWAPCHAIN_VK       0x00040000u
+#define FFX_API_EFFECT_ID_DENOISER                      	0x00050000u
+#define FFX_API_EFFECT_ID_RADIANCECACHE                   	0x00060000u
+#define FFX_API_EFFECT_COUNT                                6u
+
+#define FFX_API_MAKE_EFFECT_SUB_ID(effectId, subversion) ((effectId & FFX_API_EFFECT_MASK) | (subversion & ~FFX_API_EFFECT_MASK))
+
+// FFX_APID_BACKEND_IDs
+#define FFX_API_BACKEND_ID_DX12               0x00000000u
+#define FFX_API_BACKEND_ID_VK                 0x01000000u  // For new effects going forward, please use this backend ID for vulkan specifics
+#define FFX_API_BACKEND_ID_XBOX               0x02000000u  
+
+#define FFX_API_MAKE_BACKEND_SUB_ID(backendId, subversion) ((backendId & FFX_API_BACKEND_MASK) | (subversion & ~FFX_API_BACKEND_MASK))
+
+// Combiner for BACKEND-specific EFFECT sub-Ids
+#define FFX_API_MAKE_BACKEND_EFFECT_SUB_ID(backendId, effectId, subversion) ((subversion & ~FFX_API_EFFECT_MASK) | (effectId & FFX_API_EFFECT_MASK) | (backendId & FFX_API_BACKEND_MASK) | (subversion & ~(FFX_API_BACKEND_MASK | FFX_API_EFFECT_MASK)))
+
+// Pragma macros for controlling warnings so that deprecations take affect externally but can be suppressed internally.
+// This is so we can maintain the API/ABI until we are ready to make the breaking change.
+// These are sadly compiler specific.
+#if defined(_MSC_VER) && !defined(__clang__) && !defined(__GNUC__) && !defined(__INTEL_COMPILER)
+#define FFX_PRAGMA_WARNING_PUSH warning( push )
+#define FFX_PRAGMA_WARNING_POP warning( pop )
+#define FFX_PRAGMA_WARNING_DISABLE_DEPRECATIONS warning( disable: 4996 )
+#define FFX_PRAGMA_WARNING_WARN_DEPRECATIONS warning( default: 4996 )
+#elif defined(__clang__) || defined(__GNUC__)
+#define FFX_PRAGMA_WARNING_PUSH GCC diagnostic push
+#define FFX_PRAGMA_WARNING_POP GCC diagnostic pop
+#define FFX_PRAGMA_WARNING_DISABLE_DEPRECATIONS GCC diagnostic ignored "-Wdeprecated"
+#define FFX_PRAGMA_WARNING_WARN_DEPRECATIONS GCC diagnostic warning "-Wdeprecated"
+#else
+#define FFX_PRAGMA_WARNING_PUSH 
+#define FFX_PRAGMA_WARNING_POP 
+#define FFX_PRAGMA_WARNING_DISABLE_DEPRECATIONS 
+#endif
+
+#define FFX_DEPRECATION(message) [[deprecated(message)]]
+
+#define FFX_API_CONFIGURE_DESC_TYPE_GLOBALDEBUG1 0x0000001u
+struct FFX_DEPRECATION("Use ffxConfigureDescGlobalDebug instead of ffxConfigureDescGlobalDebug1.") ffxConfigureDescGlobalDebug1
+{
+    ffxConfigureDescHeader header;
+    ffxApiMessage          fpMessage;
+    uint32_t               debugLevel;
+};
+
+#if defined(__cplusplus)
+}
+#endif  // #if defined(__cplusplus)
diff --git a/runtime/gfx/vk/exec/ffx_vendor/api/include/ffx_api_types.h b/runtime/gfx/vk/exec/ffx_vendor/api/include/ffx_api_types.h
new file mode 100644
index 0000000..380c4c0
--- /dev/null
+++ b/runtime/gfx/vk/exec/ffx_vendor/api/include/ffx_api_types.h
@@ -0,0 +1,257 @@
+// This file is part of the FidelityFX SDK.
+//
+// Copyright (C) 2026 Advanced Micro Devices, Inc.
+// 
+// Permission is hereby granted, free of charge, to any person obtaining a copy
+// of this software and associated documentation files(the "Software"), to deal
+// in the Software without restriction, including without limitation the rights
+// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
+// copies of the Software, and to permit persons to whom the Software is
+// furnished to do so, subject to the following conditions :
+//
+// The above copyright notice and this permission notice shall be included in
+// all copies or substantial portions of the Software.
+//
+// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
+// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
+// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
+// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
+// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
+// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
+// THE SOFTWARE.
+
+#pragma once
+
+#include <stdint.h>
+#include <stdbool.h>
+
+/// An enumeration of surface formats. Needs to match enum FfxApiSurfaceFormat
+enum FfxApiSurfaceFormat
+{
+    FFX_API_SURFACE_FORMAT_UNKNOWN,                     ///< Unknown format
+    FFX_API_SURFACE_FORMAT_R32G32B32A32_TYPELESS,       ///< 32 bit per channel, 4 channel typeless format
+    FFX_API_SURFACE_FORMAT_R32G32B32A32_UINT,           ///< 32 bit per channel, 4 channel uint format
+    FFX_API_SURFACE_FORMAT_R32G32B32A32_FLOAT,          ///< 32 bit per channel, 4 channel float format
+    FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT,          ///< 16 bit per channel, 4 channel float format
+    FFX_API_SURFACE_FORMAT_R32G32B32_FLOAT,             ///< 32 bit per channel, 3 channel float format
+    FFX_API_SURFACE_FORMAT_R32G32_FLOAT,                ///< 32 bit per channel, 2 channel float format
+    FFX_API_SURFACE_FORMAT_R8_UINT,                     ///< 8 bit per channel, 1 channel float format
+    FFX_API_SURFACE_FORMAT_R32_UINT,                    ///< 32 bit per channel, 1 channel float format
+    FFX_API_SURFACE_FORMAT_R8G8B8A8_TYPELESS,           ///<  8 bit per channel, 4 channel typeless format
+    FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM,              ///<  8 bit per channel, 4 channel unsigned normalized format
+    FFX_API_SURFACE_FORMAT_R8G8B8A8_SNORM,              ///<  8 bit per channel, 4 channel signed normalized format
+    FFX_API_SURFACE_FORMAT_R8G8B8A8_SRGB,               ///<  8 bit per channel, 4 channel srgb normalized
+    FFX_API_SURFACE_FORMAT_B8G8R8A8_TYPELESS,           ///<  8 bit per channel, 4 channel typeless format
+    FFX_API_SURFACE_FORMAT_B8G8R8A8_UNORM,              ///<  8 bit per channel, 4 channel unsigned normalized format
+    FFX_API_SURFACE_FORMAT_B8G8R8A8_SRGB,               ///<  8 bit per channel, 4 channel srgb normalized
+    FFX_API_SURFACE_FORMAT_R11G11B10_FLOAT,             ///< 32 bit 3 channel float format
+    FFX_API_SURFACE_FORMAT_R10G10B10A2_UNORM,           ///< 10 bit per 3 channel, 2 bit for 1 channel normalized format
+    FFX_API_SURFACE_FORMAT_R16G16_FLOAT,                ///< 16 bit per channel, 2 channel float format
+    FFX_API_SURFACE_FORMAT_R16G16_UINT,                 ///< 16 bit per channel, 2 channel unsigned int format
+    FFX_API_SURFACE_FORMAT_R16G16_SINT,                 ///< 16 bit per channel, 2 channel signed int format
+    FFX_API_SURFACE_FORMAT_R16_FLOAT,                   ///< 16 bit per channel, 1 channel float format
+    FFX_API_SURFACE_FORMAT_R16_UINT,                    ///< 16 bit per channel, 1 channel unsigned int format
+    FFX_API_SURFACE_FORMAT_R16_UNORM,                   ///< 16 bit per channel, 1 channel unsigned normalized format
+    FFX_API_SURFACE_FORMAT_R16_SNORM,                   ///< 16 bit per channel, 1 channel signed normalized format
+    FFX_API_SURFACE_FORMAT_R8_UNORM,                    ///<  8 bit per channel, 1 channel unsigned normalized format
+    FFX_API_SURFACE_FORMAT_R8G8_UNORM,                  ///<  8 bit per channel, 2 channel unsigned normalized format
+    FFX_API_SURFACE_FORMAT_R8G8_UINT,                   ///<  8 bit per channel, 2 channel unsigned integer format
+    FFX_API_SURFACE_FORMAT_R32_FLOAT,                   ///< 32 bit per channel, 1 channel float format
+    FFX_API_SURFACE_FORMAT_R9G9B9E5_SHAREDEXP,          ///<  9 bit per channel, 5 bit exponent format
+
+    FFX_API_SURFACE_FORMAT_R16G16B16A16_TYPELESS,       ///< 16 bit per channel, 4 channel typeless format
+    FFX_API_SURFACE_FORMAT_R32G32_TYPELESS,             ///< 32 bit per channel, 2 channel typeless format
+    FFX_API_SURFACE_FORMAT_R10G10B10A2_TYPELESS,        ///< 10 bit per 3 channel, 2 bit for 1 channel typeless format
+    FFX_API_SURFACE_FORMAT_R16G16_TYPELESS,             ///< 16 bit per channel, 2 channel typless format
+    FFX_API_SURFACE_FORMAT_R16_TYPELESS,                ///< 16 bit per channel, 1 channel typeless format
+    FFX_API_SURFACE_FORMAT_R8_TYPELESS,                 ///<  8 bit per channel, 1 channel typeless format
+    FFX_API_SURFACE_FORMAT_R8G8_TYPELESS,               ///<  8 bit per channel, 2 channel typeless format
+    FFX_API_SURFACE_FORMAT_R32_TYPELESS,                ///< 32 bit per channel, 1 channel typeless format
+    FFX_API_SURFACE_FORMAT_R32G32_UINT,                 ///< 32 bit per channel, 2 channel uint format
+    
+    FFX_API_SURFACE_FORMAT_R8_SNORM,                    ///<  8 bit per channel, 1 channel signed normalized format
+};
+
+/// An enumeration of resource usage.
+enum FfxApiResourceUsage
+{
+    FFX_API_RESOURCE_USAGE_READ_ONLY = 0,                   ///< No usage flags indicate a resource is read only.
+    FFX_API_RESOURCE_USAGE_RENDERTARGET = (1<<0),           ///< Indicates a resource will be used as render target.
+    FFX_API_RESOURCE_USAGE_UAV = (1<<1),                    ///< Indicates a resource will be used as UAV.
+    FFX_API_RESOURCE_USAGE_DEPTHTARGET = (1<<2),            ///< Indicates a resource will be used as depth target.
+    FFX_API_RESOURCE_USAGE_INDIRECT = (1<<3),               ///< Indicates a resource will be used as indirect argument buffer
+    FFX_API_RESOURCE_USAGE_ARRAYVIEW = (1<<4),              ///< Indicates a resource that will generate array views. Works on 2D and cubemap textures
+    FFX_API_RESOURCE_USAGE_STENCILTARGET = (1<<5),          ///< Indicates a resource will be used as stencil target.
+
+    FFX_API_RESOURCE_USAGE_DCC_RENDERTARGET = (1<<15),      ///< Indicates a resource that should specify optimal render target memory access flags (for console use)
+};
+
+
+/// An enumeration of resource states.
+enum FfxApiResourceState
+{
+    FFX_API_RESOURCE_STATE_COMMON               = (1 << 0),
+    FFX_API_RESOURCE_STATE_UNORDERED_ACCESS     = (1 << 1), ///< Indicates a resource is in the state to be used as UAV.
+    FFX_API_RESOURCE_STATE_COMPUTE_READ         = (1 << 2), ///< Indicates a resource is in the state to be read by compute shaders.
+    FFX_API_RESOURCE_STATE_PIXEL_READ           = (1 << 3), ///< Indicates a resource is in the state to be read by pixel shaders.
+    FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ   = (FFX_API_RESOURCE_STATE_PIXEL_READ | FFX_API_RESOURCE_STATE_COMPUTE_READ), ///< Indicates a resource is in the state to be read by pixel or compute shaders.
+    FFX_API_RESOURCE_STATE_COPY_SRC             = (1 << 4), ///< Indicates a resource is in the state to be used as source in a copy command.
+    FFX_API_RESOURCE_STATE_COPY_DEST            = (1 << 5), ///< Indicates a resource is in the state to be used as destination in a copy command.
+    FFX_API_RESOURCE_STATE_GENERIC_READ         = (FFX_API_RESOURCE_STATE_COPY_SRC | FFX_API_RESOURCE_STATE_COMPUTE_READ),  ///< Indicates a resource is in generic (slow) read state.
+    FFX_API_RESOURCE_STATE_INDIRECT_ARGUMENT    = (1 << 6), ///< Indicates a resource is in the state to be used as an indirect command argument
+    FFX_API_RESOURCE_STATE_PRESENT              = (1 << 7), ///< Indicates a resource is in the state to be used to present to the swap chain
+    FFX_API_RESOURCE_STATE_RENDER_TARGET        = (1 << 8), ///< Indicates a resource is in the state to be used as render target
+    FFX_API_RESOURCE_STATE_DEPTH_ATTACHMENT     = (1 << 9), ///< Indicates a resource is in the state to be used as depth attachment
+};
+
+/// An enumeration of surface dimensions.
+enum FfxApiResourceDimension
+{
+    FFX_API_RESOURCE_DIMENSION_TEXTURE_1D,              ///< A resource with a single dimension.
+    FFX_API_RESOURCE_DIMENSION_TEXTURE_2D,              ///< A resource with two dimensions.
+};
+
+/// An enumeration of resource flags.
+enum FfxApiResourceFlags
+{
+    FFX_API_RESOURCE_FLAGS_NONE             = 0,            ///< No flags.
+    FFX_API_RESOURCE_FLAGS_ALIASABLE        = (1 << 0),     ///< A bit indicating a resource does not need to persist across frames.
+    FFX_API_RESOURCE_FLAGS_UNDEFINED        = (1 << 1),     ///< Special case flag used internally when importing resources that require additional setup
+};
+
+// An enumeration for different resource types
+enum FfxApiResourceType
+{
+    FFX_API_RESOURCE_TYPE_BUFFER,                       ///< The resource is a buffer.
+    FFX_API_RESOURCE_TYPE_TEXTURE1D,                    ///< The resource is a 1-dimensional texture.
+    FFX_API_RESOURCE_TYPE_TEXTURE2D,                    ///< The resource is a 2-dimensional texture.
+    FFX_API_RESOURCE_TYPE_TEXTURE_CUBE,                 ///< The resource is a cube map.
+    FFX_API_RESOURCE_TYPE_TEXTURE3D,                    ///< The resource is a 3-dimensional texture.
+};
+
+enum FfxApiBackbufferTransferFunction
+{
+    FFX_API_BACKBUFFER_TRANSFER_FUNCTION_SRGB,
+    FFX_API_BACKBUFFER_TRANSFER_FUNCTION_PQ,
+    FFX_API_BACKBUFFER_TRANSFER_FUNCTION_SCRGB
+};
+
+/// A structure encapsulating a 2-dimensional point, using 32bit unsigned integers.
+struct FfxApiDimensions2D
+{
+    uint32_t width;  ///< The width of a 2-dimensional range.
+    uint32_t height; ///< The height of a 2-dimensional range.
+};
+
+/// A structure encapsulating a 2-dimensional set of floating point coordinates.
+struct FfxApiFloatCoords2D
+{
+    float x; ///< The x coordinate of a 2-dimensional point.
+    float y; ///< The y coordinate of a 2-dimensional point.
+};
+
+/// A structure encapsulating a 3-dimensional set of floating point coordinates.
+struct FfxApiFloatCoords3D
+{
+    float x;  ///< The x coordinate of a 3-dimensional point.
+    float y;  ///< The y coordinate of a 3-dimensional point.
+    float z;  ///< The z coordinate of a 3-dimensional point.
+};
+
+/// A structure encapsulating a 2-dimensional rect.
+struct FfxApiRect2D
+{
+    int32_t left;
+    int32_t top;
+    int32_t width;
+    int32_t height;
+};
+
+/// A structure describing a resource.
+///
+/// @ingroup SDKTypes
+struct FfxApiResourceDescription
+{
+    uint32_t     type;      ///< The type of the resource.
+    uint32_t     format;    ///< The surface format.
+    union {
+        uint32_t width;     ///< The width of the texture resource.
+        uint32_t size;      ///< The size of the buffer resource.
+    };
+
+    union {
+        uint32_t height;    ///< The height of the texture resource.
+        uint32_t stride;    ///< The stride of the buffer resource.
+    };
+
+    union {
+        uint32_t depth;     ///< The depth of the texture resource.
+        uint32_t alignment; ///< The alignment of the buffer resource.
+    };
+
+    uint32_t     mipCount;  ///< Number of mips (or 0 for full mipchain).
+    uint32_t     flags;     ///< A set of resource flags.
+    uint32_t     usage;     ///< Resource usage flags.
+};
+
+#define FFX_RESOURCE_NAME_SIZE 64
+
+struct FfxApiResource
+{
+    void* resource;
+    struct FfxApiResourceDescription description;
+    uint32_t state;
+};
+
+//struct definition matches FfxApiEffectMemoryUsage
+typedef struct FfxApiEffectMemoryUsage
+{
+    uint64_t totalUsageInBytes;
+    uint64_t aliasableUsageInBytes;
+} FfxApiEffectMemoryUsage;
+
+/// A structure describing a constant buffer allocation.
+///
+/// @ingroup SDKTypes
+typedef struct FfxApiConstantBufferAllocation
+{
+    struct FfxApiResource resource;  ///< The resource representing the constant buffer resource.
+    uint64_t       handle;    ///< The binding handle for the constant buffer
+
+} FfxApiConstantBufferAllocation;
+
+/// A function definition for a constant buffer allocation callback
+/// Used to provide a constant buffer allocator to the calling backend
+///
+/// @param [in] data                       The constant buffer data.
+/// @param [in] dataSize                   The size of the constant buffer data.
+///
+/// @ingroup SDKTypes
+typedef FfxApiConstantBufferAllocation(*FfxApiConstantBufferAllocator)(void* data, const uint64_t dataSize);
+
+/// A 4-component floating point vector
+typedef struct FfxApiFloat4
+{
+    float x;
+    float y;
+    float z;
+    float w;
+} FfxApiFloat4;
+
+/// A 4x4 matrix in row-major layout with row-vector convention.
+/// This is the canonical format expected by FFX APIs.
+/// 
+/// Memory layout: rows[row_index][column_index]
+/// Mathematical convention: v * M (row vector multiplied by matrix)
+typedef struct FfxApiMatrix4x4
+{
+    FfxApiFloat4 rows[4];  ///< Four rows of the matrix. Access as rows[row].x, rows[row].y etc.
+} FfxApiMatrix4x4;
+
+/// An inclusive floating-point interval [min, max].
+/// Valid instances must satisfy min <= max.
+typedef struct FfxApiFloatBounds
+{
+    float min; ///< Lower bound of the interval.
+    float max; ///< Upper bound of the interval.
+} FfxApiFloatBounds;
diff --git a/runtime/gfx/vk/exec/ffx_vendor/api/include/vk/ffx_api_vk.h b/runtime/gfx/vk/exec/ffx_vendor/api/include/vk/ffx_api_vk.h
new file mode 100644
index 0000000..1bbe1d9
--- /dev/null
+++ b/runtime/gfx/vk/exec/ffx_vendor/api/include/vk/ffx_api_vk.h
@@ -0,0 +1,308 @@
+// This file is part of the FidelityFX SDK.
+//
+// Copyright (C) 2026 Advanced Micro Devices, Inc.
+// 
+// Permission is hereby granted, free of charge, to any person obtaining a copy
+// of this software and associated documentation files(the "Software"), to deal
+// in the Software without restriction, including without limitation the rights
+// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
+// copies of the Software, and to permit persons to whom the Software is
+// furnished to do so, subject to the following conditions :
+//
+// The above copyright notice and this permission notice shall be included in
+// all copies or substantial portions of the Software.
+//
+// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
+// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
+// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
+// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
+// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
+// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
+// THE SOFTWARE.
+
+#pragma once
+#include "../ffx_api.h"
+#include "../ffx_api_types.h"
+#include <vulkan/vulkan.h>
+
+/// FFX specific callback type when submitting a command buffer to a queue.
+typedef VkResult(*PFN_vkQueueSubmitFFXAPI)(uint32_t submitCount, const VkSubmitInfo* pSubmits, VkFence fence);
+
+/// Helper stucture
+struct VkQueueInfoFFXAPI
+{
+    VkQueue                 queue;        ///< the vulkan queue
+    uint32_t                familyIndex;  ///< the queue family index, that will be used to perform queue family ownership transfer
+    PFN_vkQueueSubmitFFXAPI submitFunc;   ///< an optional submit function in case there might be some concurrent submissions
+};
+
+// We need to keep this one alive because of VK verison of FSR3.1.4
+// Deprecated version of the VK backend create context descriptor, please use the non-deprecated version below.
+#define FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK_DEPRECATED 0x0000003u
+struct ffxCreateBackendVKDesc_DEPRECATED
+{
+    ffxCreateContextDescHeader header;
+    VkDevice                   vkDevice;          ///< the logical device used by the program.
+    VkPhysicalDevice           vkPhysicalDevice;  ///< the physical device used by the program.
+    PFN_vkGetDeviceProcAddr    vkDeviceProcAddr;  ///< function pointer to get device procedure addresses
+};
+
+/// Convenience structure to hold all VK-related device information.
+typedef struct VkDeviceContext {
+    VkDevice                vkDevice;           ///< The Vulkan device
+    VkPhysicalDevice        vkPhysicalDevice;   ///< The Vulkan physical device
+    PFN_vkGetDeviceProcAddr vkDeviceProcAddr;   ///< The device's function address table
+} VkDeviceContext;
+
+#define FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK FFX_API_MAKE_BACKEND_SUB_ID(FFX_API_BACKEND_ID_VK, 0x03)
+struct ffxCreateBackendVKDesc
+{
+    ffxCreateContextDescHeader header;
+    VkDeviceContext            deviceContext;     ///< the VK device information used by the program.
+};
+
+/// Resource allocation callback function. (TODO)
+typedef ffxReturnCode_t(*PfnFfxResourceAllocatorFunc)(uint32_t effectId/*,
+    D3D12_RESOURCE_STATES            initialState,
+    const D3D12_HEAP_PROPERTIES* pHeapProps,
+    const D3D12_RESOURCE_DESC* pD3DDesc,
+    const FfxApiResourceDescription* pFfxDesc,
+    const D3D12_CLEAR_VALUE* pOptimizedClear,
+    ID3D12Resource** ppD3DResource*/);
+
+/// Resource destruction callback function. (TODO)
+typedef ffxReturnCode_t(*PfnFfxResourceDeallocatorFunc)(uint32_t effectId/*, ID3D12Resource* pResource*/);
+
+#define FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK_ALLOCATION_CALLBACKS FFX_API_MAKE_BACKEND_SUB_ID(FFX_API_BACKEND_ID_VK, 0x04)
+struct ffxCreateBackendVKAllocationCallbacksDesc
+{
+	ffxCreateContextDescHeader    header;
+    PfnFfxResourceAllocatorFunc   pfnFfxResourceAllocator;        ///< Resource allocation function (can be null)      <------- NOT IMPL YET, SEE DX12/XBOX IMPL
+    PfnFfxResourceDeallocatorFunc pfnFfxResourceDeallocator;      ///< Resource deallocation function (can be null)     <------- NOT IMPL YET, SEE DX12/XBOX IMPL
+    FfxApiConstantBufferAllocator pfnFfxConstantBufferAllocator;  ///< Constant buffer allocation function (can be null)
+};
+
+#if defined(__cplusplus)
+
+static inline uint32_t ffxApiGetSurfaceFormatVK(VkFormat fmt)
+{
+    switch (fmt)
+    {
+    case VK_FORMAT_R32G32B32A32_SFLOAT:
+        return FFX_API_SURFACE_FORMAT_R32G32B32A32_FLOAT;
+    case VK_FORMAT_R32G32B32_SFLOAT:
+        return FFX_API_SURFACE_FORMAT_R32G32B32_FLOAT;
+    case VK_FORMAT_R32G32B32A32_UINT:
+        return FFX_API_SURFACE_FORMAT_R32G32B32A32_UINT;
+    case VK_FORMAT_R16G16B16A16_SFLOAT:
+        return FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT;
+    case VK_FORMAT_R32G32_SFLOAT:
+        return FFX_API_SURFACE_FORMAT_R32G32_FLOAT;
+    case VK_FORMAT_R32_UINT:
+    case VK_FORMAT_D24_UNORM_S8_UINT:
+    case VK_FORMAT_X8_D24_UNORM_PACK32:
+        return FFX_API_SURFACE_FORMAT_R32_UINT;
+    case VK_FORMAT_R8G8B8A8_UNORM:
+        return FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM;
+    case VK_FORMAT_R8G8B8A8_SNORM:
+        return FFX_API_SURFACE_FORMAT_R8G8B8A8_SNORM;
+    case VK_FORMAT_R8G8B8A8_SRGB:
+        return FFX_API_SURFACE_FORMAT_R8G8B8A8_SRGB;
+    case VK_FORMAT_B8G8R8A8_UNORM:
+        return FFX_API_SURFACE_FORMAT_B8G8R8A8_UNORM;
+    case VK_FORMAT_B8G8R8A8_SRGB:
+        return FFX_API_SURFACE_FORMAT_B8G8R8A8_SRGB;
+    case VK_FORMAT_B10G11R11_UFLOAT_PACK32:
+        return FFX_API_SURFACE_FORMAT_R11G11B10_FLOAT;
+    case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
+        return FFX_API_SURFACE_FORMAT_R10G10B10A2_UNORM;
+    case VK_FORMAT_R16G16_SFLOAT:
+        return FFX_API_SURFACE_FORMAT_R16G16_FLOAT;
+    case VK_FORMAT_R16G16_UINT:
+        return FFX_API_SURFACE_FORMAT_R16G16_UINT;
+    case VK_FORMAT_R16G16_SINT:
+        return FFX_API_SURFACE_FORMAT_R16G16_SINT;
+    case VK_FORMAT_R16_SFLOAT:
+        return FFX_API_SURFACE_FORMAT_R16_FLOAT;
+    case VK_FORMAT_R16_UINT:
+        return FFX_API_SURFACE_FORMAT_R16_UINT;
+    case VK_FORMAT_R16_UNORM:
+    case VK_FORMAT_D16_UNORM:
+    case VK_FORMAT_D16_UNORM_S8_UINT:
+        return FFX_API_SURFACE_FORMAT_R16_UNORM;
+    case VK_FORMAT_R16_SNORM:
+        return FFX_API_SURFACE_FORMAT_R16_SNORM;
+    case VK_FORMAT_R8_UNORM:
+        return FFX_API_SURFACE_FORMAT_R8_UNORM;
+    case VK_FORMAT_R8_SNORM:
+        return FFX_API_SURFACE_FORMAT_R8_SNORM;
+    case VK_FORMAT_R8_UINT:
+    case VK_FORMAT_S8_UINT:
+        return FFX_API_SURFACE_FORMAT_R8_UINT;
+    case VK_FORMAT_R8G8_UNORM:
+        return FFX_API_SURFACE_FORMAT_R8G8_UNORM;
+    case VK_FORMAT_R8G8_UINT:
+        return FFX_API_SURFACE_FORMAT_R8G8_UINT;
+    case VK_FORMAT_R32_SFLOAT:
+    case VK_FORMAT_D32_SFLOAT:
+    case VK_FORMAT_D32_SFLOAT_S8_UINT:
+        return FFX_API_SURFACE_FORMAT_R32_FLOAT;
+    case VK_FORMAT_E5B9G9R9_UFLOAT_PACK32:
+        return FFX_API_SURFACE_FORMAT_R9G9B9E5_SHAREDEXP;
+    case VK_FORMAT_UNDEFINED:
+        return FFX_API_SURFACE_FORMAT_UNKNOWN;
+
+    default:
+        // NOTE: we do not support typeless formats here
+        //FFX_ASSERT_MESSAGE(false, "Format not yet supported");
+        return FFX_API_SURFACE_FORMAT_UNKNOWN;
+    }
+}
+
+static inline uint32_t ffxApiGetSurfaceFormatToGamma(uint32_t fmt)
+{
+    switch (fmt)
+    {
+    case (FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM):
+        return FFX_API_SURFACE_FORMAT_R8G8B8A8_SRGB;
+    case (FFX_API_SURFACE_FORMAT_B8G8R8A8_UNORM):
+        return FFX_API_SURFACE_FORMAT_B8G8R8A8_SRGB;
+    default:
+        return fmt;
+    }
+}
+
+static inline bool ffxApiIsDepthFormat(VkFormat fmt)
+{
+    switch (fmt)
+    {
+    case VK_FORMAT_D16_UNORM:
+    case VK_FORMAT_X8_D24_UNORM_PACK32:
+    case VK_FORMAT_D32_SFLOAT:
+    case VK_FORMAT_D16_UNORM_S8_UINT:
+    case VK_FORMAT_D24_UNORM_S8_UINT:
+    case VK_FORMAT_D32_SFLOAT_S8_UINT:
+        return true;
+
+    default:
+        return false;
+    }
+}
+
+static inline bool ffxApiIsStencilFormat(VkFormat fmt)
+{
+    switch (fmt)
+    {
+    case VK_FORMAT_S8_UINT:
+    case VK_FORMAT_D16_UNORM_S8_UINT:
+    case VK_FORMAT_D24_UNORM_S8_UINT:
+    case VK_FORMAT_D32_SFLOAT_S8_UINT:
+        return true;
+
+    default:
+        return false;
+    }
+}
+
+static inline FfxApiResourceDescription ffxApiGetBufferResourceDescriptionVK(const VkBuffer           buffer,
+    const VkBufferCreateInfo createInfo,
+    uint32_t                 additionalUsages)
+{
+    FfxApiResourceDescription resourceDescription = {};
+
+    // This is valid
+    if (buffer == VK_NULL_HANDLE)
+        return resourceDescription;
+
+    resourceDescription.flags = FFX_API_RESOURCE_FLAGS_NONE;
+    resourceDescription.usage = additionalUsages;
+    resourceDescription.size = (uint32_t)createInfo.size;
+    resourceDescription.stride = 0;
+    resourceDescription.format = FFX_API_SURFACE_FORMAT_UNKNOWN;
+
+    if ((createInfo.usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) != 0)
+        resourceDescription.usage |= FFX_API_RESOURCE_USAGE_UAV;
+    if ((createInfo.usage & VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT) != 0)
+        resourceDescription.usage |= FFX_API_RESOURCE_USAGE_INDIRECT;
+
+    // What should we initialize this to?? No case for this yet
+    resourceDescription.depth = 0;
+    resourceDescription.mipCount = 0;
+
+    // Set the type
+    resourceDescription.type = FFX_API_RESOURCE_TYPE_BUFFER;
+
+    return resourceDescription;
+}
+
+static inline FfxApiResourceDescription ffxApiGetImageResourceDescriptionVK(const VkImage image, const VkImageCreateInfo createInfo, uint32_t additionalUsages)
+{
+    FfxApiResourceDescription resourceDescription = {};
+
+    // This is valid
+    if (image == VK_NULL_HANDLE)
+        return resourceDescription;
+
+    // Set flags properly for resource registration
+    resourceDescription.flags = FFX_API_RESOURCE_FLAGS_NONE;
+    resourceDescription.usage = FFX_API_RESOURCE_USAGE_READ_ONLY;
+
+    // Check for depth stencil use
+    if (ffxApiIsDepthFormat(createInfo.format))
+        resourceDescription.usage |= FFX_API_RESOURCE_USAGE_DEPTHTARGET;
+    if (ffxApiIsStencilFormat(createInfo.format))
+        resourceDescription.usage |= FFX_API_RESOURCE_USAGE_STENCILTARGET;
+
+    // Unordered access use
+    if ((createInfo.usage & VK_IMAGE_USAGE_STORAGE_BIT) != 0)
+        resourceDescription.usage |= FFX_API_RESOURCE_USAGE_UAV;
+
+    // Resource-specific supplemental use flags
+    resourceDescription.usage |= additionalUsages;
+
+    resourceDescription.width = createInfo.extent.width;
+    resourceDescription.height = createInfo.extent.height;
+    resourceDescription.mipCount = createInfo.mipLevels;
+    resourceDescription.format = ffxApiGetSurfaceFormatVK(createInfo.format);
+
+    // if the mutable flag is present, assume that the real format is sRGB
+    if ((createInfo.flags & VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT) != 0)
+        resourceDescription.format = ffxApiGetSurfaceFormatToGamma(resourceDescription.format);
+
+    switch (createInfo.imageType)
+    {
+    case VK_IMAGE_TYPE_1D:
+        resourceDescription.type = FFX_API_RESOURCE_TYPE_TEXTURE1D;
+        break;
+    case VK_IMAGE_TYPE_2D:
+        resourceDescription.depth = createInfo.arrayLayers;
+        if ((additionalUsages & FFX_API_RESOURCE_USAGE_ARRAYVIEW) != 0)
+            resourceDescription.type = FFX_API_RESOURCE_TYPE_TEXTURE2D;
+        else if ((createInfo.flags & VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT) != 0)
+            resourceDescription.type = FFX_API_RESOURCE_TYPE_TEXTURE_CUBE;
+        else
+            resourceDescription.type = FFX_API_RESOURCE_TYPE_TEXTURE2D;
+        break;
+    case VK_IMAGE_TYPE_3D:
+        resourceDescription.depth = createInfo.extent.depth;
+        resourceDescription.type = FFX_API_RESOURCE_TYPE_TEXTURE3D;
+        break;
+    default:
+        //FFX_ASSERT_MESSAGE(false, "FFXInterface: VK: Unsupported texture dimension requested. Please implement.");
+        break;
+    }
+
+    return resourceDescription;
+}
+
+static inline FfxApiResource ffxApiGetResourceVK(void* vkResource, FfxApiResourceDescription ffxResDescription, uint32_t state)
+{
+    FfxApiResource resource = {};
+    resource.resource = vkResource;
+    resource.state = state;
+    resource.description = ffxResDescription;
+
+    return resource;
+}
+
+#endif
diff --git a/runtime/gfx/vk/exec/ffx_vendor/upscalers/include/ffx_upscale.h b/runtime/gfx/vk/exec/ffx_vendor/upscalers/include/ffx_upscale.h
new file mode 100644
index 0000000..9d4a3e5
--- /dev/null
+++ b/runtime/gfx/vk/exec/ffx_vendor/upscalers/include/ffx_upscale.h
@@ -0,0 +1,230 @@
+// This file is part of the FidelityFX SDK.
+//
+// Copyright (C) 2026 Advanced Micro Devices, Inc.
+//
+// Permission is hereby granted, free of charge, to any person obtaining a copy
+// of this software and associated documentation files(the "Software"), to deal
+// in the Software without restriction, including without limitation the rights
+// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
+// copies of the Software, and to permit persons to whom the Software is
+// furnished to do so, subject to the following conditions :
+//
+// The above copyright notice and this permission notice shall be included in
+// all copies or substantial portions of the Software.
+//
+// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
+// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
+// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
+// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
+// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
+// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
+// THE SOFTWARE.
+
+#pragma once
+#include "../../api/include/ffx_api.h"
+#include "../../api/include/ffx_api_types.h"
+
+#ifdef __cplusplus
+extern "C" {
+#endif
+
+#define FFX_UPSCALER_VERSION_MAJOR 4
+#define FFX_UPSCALER_VERSION_MINOR 1
+#define FFX_UPSCALER_VERSION_PATCH 2
+
+#define FFX_UPSCALER_MAKE_VERSION(major, minor, patch) (((major) << 22) | ((minor) << 12) | (patch))
+#define FFX_UPSCALER_VERSION                           FFX_UPSCALER_MAKE_VERSION(FFX_UPSCALER_VERSION_MAJOR, FFX_UPSCALER_VERSION_MINOR, FFX_UPSCALER_VERSION_PATCH)
+
+enum FfxApiUpscaleQualityMode
+{
+    FFX_UPSCALE_QUALITY_MODE_NATIVEAA          = 0,  ///< Perform upscaling with a per-dimension upscaling ratio of 1.0x.
+    FFX_UPSCALE_QUALITY_MODE_QUALITY           = 1,  ///< Perform upscaling with a per-dimension upscaling ratio of 1.5x.
+    FFX_UPSCALE_QUALITY_MODE_BALANCED          = 2,  ///< Perform upscaling with a per-dimension upscaling ratio of 1.7x.
+    FFX_UPSCALE_QUALITY_MODE_PERFORMANCE       = 3,  ///< Perform upscaling with a per-dimension upscaling ratio of 2.0x.
+    FFX_UPSCALE_QUALITY_MODE_ULTRA_PERFORMANCE = 4   ///< Perform upscaling with a per-dimension upscaling ratio of 3.0x.
+};
+
+enum FfxApiCreateContextUpscaleFlags
+{
+    FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE                 = (1 << 0),  ///< A bit indicating if the input color data provided is using a high-dynamic range.
+    FFX_UPSCALE_ENABLE_DISPLAY_RESOLUTION_MOTION_VECTORS  = (1 << 1),  ///< A bit indicating if the motion vectors are rendered at display resolution.
+    FFX_UPSCALE_ENABLE_MOTION_VECTORS_JITTER_CANCELLATION = (1 << 2),  ///< A bit indicating that the motion vectors have the jittering pattern applied to them.
+    FFX_UPSCALE_ENABLE_DEPTH_INVERTED                     = (1 << 3),  ///< A bit indicating that the input depth buffer data provided is inverted [1..0].
+    FFX_UPSCALE_ENABLE_DEPTH_INFINITE                     = (1 << 4),  ///< A bit indicating that the input depth buffer data provided is using an infinite far plane.
+    FFX_UPSCALE_ENABLE_AUTO_EXPOSURE                      = (1 << 5),  ///< A bit indicating if automatic exposure should be applied to input color data.
+    FFX_UPSCALE_ENABLE_DYNAMIC_RESOLUTION                 = (1 << 6),  ///< A bit indicating that the application uses dynamic resolution scaling.
+    FFX_UPSCALE_ENABLE_DEBUG_CHECKING                     = (1 << 7),  ///< A bit indicating that the runtime should check some API values and report issues.
+    FFX_UPSCALE_ENABLE_NON_LINEAR_COLORSPACE              = (1 << 8),  ///< A bit indicating that the color resource contains perceptual (gamma corrected) colors
+    FFX_UPSCALE_ENABLE_DEBUG_VISUALIZATION                = (1 << 9),  ///< A bit indicating if debug visualization is allowed. (memory consumption could increase)
+};
+
+enum FfxApiDispatchFsrUpscaleFlags
+{
+    FFX_UPSCALE_FLAG_DRAW_DEBUG_VIEW       = (1 << 0),  ///< A bit indicating that the output resource will contain debug views with relevant information.
+    FFX_UPSCALE_FLAG_NON_LINEAR_COLOR_SRGB = (1 << 1),  ///< A bit indicating that the input color resource contains perceptual sRGB colors
+    FFX_UPSCALE_FLAG_NON_LINEAR_COLOR_PQ   = (1 << 2),  ///< A bit indicating that the input color resource contains perceptual PQ colors
+};
+
+enum FfxApiDispatchUpscaleAutoreactiveFlags
+{
+    FFX_UPSCALE_AUTOREACTIVEFLAGS_APPLY_TONEMAP        = (1 << 0),  ///< Apply tonemapping function prior to calculating reactivity.
+    FFX_UPSCALE_AUTOREACTIVEFLAGS_APPLY_INVERSETONEMAP = (1 << 1),  ///< Apply inverse tonemapping function prior to calculating reactivity.
+    FFX_UPSCALE_AUTOREACTIVEFLAGS_APPLY_THRESHOLD      = (1 << 2),  ///< Compare to a threshold value and only record reactivity above the threshold.
+    FFX_UPSCALE_AUTOREACTIVEFLAGS_USE_COMPONENTS_MAX   = (1 << 3),  ///< When enabled use the max. component value, otherwise use the length to calculate reactivity.
+};
+
+#define FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x00)
+struct ffxCreateContextDescUpscale
+{
+    ffxCreateContextDescHeader header;          ///< Header descriptor, use type FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE.
+    uint32_t                   flags;           ///< Zero or a combination of values from FfxApiCreateContextUpscaleFlags.
+    struct FfxApiDimensions2D  maxRenderSize;   ///< The maximum size that rendering will be performed at.
+    struct FfxApiDimensions2D  maxUpscaleSize;  ///< The size of the presentation resolution targeted by the upscaling process.
+    ffxApiMessage              fpMessage;       ///< A pointer to a function that can receive messages from the runtime. May be null.
+};
+
+#define FFX_API_DISPATCH_DESC_TYPE_UPSCALE FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x01)
+struct ffxDispatchDescUpscale
+{
+    ffxDispatchDescHeader      header;                      ///< Header descriptor, use type FFX_API_DISPATCH_DESC_TYPE_UPSCALE.
+    void*                      commandList;                 ///< Command list to record upscaling rendering commands into.
+    struct FfxApiResource      color;                       ///< Color buffer for the current frame (at render resolution).
+    struct FfxApiResource      depth;                       ///< 32bit depth values for the current frame (at render resolution).
+    struct FfxApiResource      motionVectors;               ///< 2-dimensional motion vectors (at render resolution if <c><i>FFX_FSR_ENABLE_DISPLAY_RESOLUTION_MOTION_VECTORS</i></c> is not set).
+    struct FfxApiResource      exposure;                    ///< Optional resource containing a 1x1 exposure value.
+    struct FfxApiResource      reactive;                    ///< Optional resource containing alpha value of reactive objects in the scene.
+    struct FfxApiResource      transparencyAndComposition;  ///< Optional resource containing alpha value of special objects in the scene.
+    struct FfxApiResource      output;                      ///< Output color buffer for the current frame (at presentation resolution).
+    struct FfxApiFloatCoords2D jitterOffset;                ///< The subpixel jitter offset applied to the camera.
+    struct FfxApiFloatCoords2D motionVectorScale;           ///< The scale factor to convert motion vectors to pixel space. Internally: pixelSpaceMV = motionVector * motionVectorScale. Set to renderSize if motion vectors are in UV space [0,1], or to (1.0, 1.0) if motion vectors are already in pixel space. When using display-resolution motion vectors, set to displaySize.
+    struct FfxApiDimensions2D  renderSize;                  ///< The resolution that was used for rendering the input resources.
+    struct FfxApiDimensions2D  upscaleSize;                 ///< The resolution that the upscaler will upscale to (optional, assumed maxUpscaleSize otherwise).
+    bool                       enableSharpening;            ///< Enable an additional sharpening pass.
+    float                      sharpness;                   ///< The sharpness value between 0 and 1, where 0 is no additional sharpness and 1 is maximum additional sharpness.
+    float                      frameTimeDelta;              ///< The time elapsed since the last frame (expressed in milliseconds).
+    float                      preExposure;                 ///< The pre exposure value (must be > 0.0f)
+    bool                       reset;                       ///< A boolean value which when set to true, indicates the camera has moved discontinuously.
+    float                      cameraNear;                  ///< The distance to the near plane of the camera.
+    float                      cameraFar;                   ///< The distance to the far plane of the camera.
+    float                      cameraFovAngleVertical;      ///< The camera angle field of view in the vertical direction (expressed in radians).
+    float                      viewSpaceToMetersFactor;     ///< The scale factor to convert view space units to meters
+    uint32_t                   flags;                       ///< Zero or a combination of values from FfxApiDispatchFsrUpscaleFlags.
+};
+
+#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GETUPSCALERATIOFROMQUALITYMODE FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x02)
+struct ffxQueryDescUpscaleGetUpscaleRatioFromQualityMode
+{
+    ffxQueryDescHeader header;            ///< Header descriptor, use type FFX_API_QUERY_DESC_TYPE_UPSCALE_GETUPSCALERATIOFROMQUALITYMODE.
+    uint32_t           qualityMode;       ///< The desired quality mode for FSR upscaling.
+    float*             pOutUpscaleRatio;  ///< A pointer to a <c>float</c> which will hold the upscaling the per-dimension upscaling ratio.
+};
+
+#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GETRENDERRESOLUTIONFROMQUALITYMODE FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x03)
+struct ffxQueryDescUpscaleGetRenderResolutionFromQualityMode
+{
+    ffxQueryDescHeader header;            ///< Header descriptor, use type FFX_API_QUERY_DESC_TYPE_UPSCALE_GETRENDERRESOLUTIONFROMQUALITYMODE.
+    uint32_t           displayWidth;      ///< The target display resolution width.
+    uint32_t           displayHeight;     ///< The target display resolution height.
+    uint32_t           qualityMode;       ///< The desired quality mode for FSR upscaling.
+    uint32_t*          pOutRenderWidth;   ///< A pointer to a <c>uint32_t</c> which will hold the calculated render resolution width.
+    uint32_t*          pOutRenderHeight;  ///< A pointer to a <c>uint32_t</c> which will hold the calculated render resolution height.
+};
+
+#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTERPHASECOUNT FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x04)
+struct ffxQueryDescUpscaleGetJitterPhaseCount
+{
+    ffxQueryDescHeader header;          ///< Header descriptor, use type FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTERPHASECOUNT.
+    uint32_t           renderWidth;     ///< The render resolution width.
+    uint32_t           displayWidth;    ///< The output resolution width.
+    int32_t*           pOutPhaseCount;  ///< A pointer to a <c>int32_t</c> which will hold the jitter phase count for the scaling factor between <c><i>renderWidth</i></c> and <c><i>displayWidth</i></c>.
+};
+
+#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTEROFFSET FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x05)
+struct ffxQueryDescUpscaleGetJitterOffset
+{
+    ffxQueryDescHeader header;      ///< Header descriptor, use type FFX_API_QUERY_DESC_TYPE_UPSCALE_GETJITTEROFFSET.
+    int32_t            index;       ///< The index within the jitter sequence.
+    int32_t            phaseCount;  ///< The length of jitter phase. See <c><i>ffxQueryDescFsrGetJitterPhaseCount</i></c>.
+    float*             pOutX;       ///< A pointer to a <c>float</c> which will contain the subpixel jitter offset for the x dimension.
+    float*             pOutY;       ///< A pointer to a <c>float</c> which will contain the subpixel jitter offset for the y dimension.
+};
+
+#define FFX_API_DISPATCH_DESC_TYPE_UPSCALE_GENERATEREACTIVEMASK FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x06)
+struct ffxDispatchDescUpscaleGenerateReactiveMask
+{
+    ffxDispatchDescHeader     header;           ///< Header descriptor, use type FFX_API_DISPATCH_DESC_TYPE_UPSCALE_GENERATEREACTIVEMASK.
+    void*                     commandList;      ///< The <c><i>FfxCommandList</i></c> to record FSRUPSCALE rendering commands into.
+    struct FfxApiResource     colorOpaqueOnly;  ///< A <c><i>FfxApiResource</i></c> containing the opaque only color buffer for the current frame (at render resolution).
+    struct FfxApiResource     colorPreUpscale;  ///< A <c><i>FfxApiResource</i></c> containing the opaque+translucent color buffer for the current frame (at render resolution).
+    struct FfxApiResource     outReactive;      ///< A <c><i>FfxApiResource</i></c> containing the surface to generate the reactive mask into.
+    struct FfxApiDimensions2D renderSize;       ///< The resolution that was used for rendering the input resources.
+    float                     scale;            ///< A value to scale the output
+    float                     cutoffThreshold;  ///< A threshold value to generate a binary reactive mask
+    float                     binaryValue;      ///< A value to set for the binary reactive mask
+    uint32_t                  flags;            ///< Flags to determine how to generate the reactive mask
+};
+
+#define FFX_API_CONFIGURE_DESC_TYPE_UPSCALE_KEYVALUE FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x07)
+struct ffxConfigureDescUpscaleKeyValue
+{
+    ffxConfigureDescHeader header;  ///< Header descriptor, use type FFX_API_CONFIGURE_DESC_TYPE_UPSCALE_KEYVALUE.
+    uint64_t               key;     ///< Configuration key, member of the FfxApiConfigureUpscaleKey enumeration.
+    uint64_t               u64;     ///< Integer value or enum value to set.
+    void*                  ptr;     ///< Pointer to set or pointer to value to set.
+};
+
+enum FfxApiConfigureUpscaleKey
+{
+    FFX_API_CONFIGURE_UPSCALE_KEY_FVELOCITYFACTOR              = 0,  ///< Override constant buffer fVelocityFactor. The float value is casted from void * ptr. Value of 0.0f can improve temporal stability of bright pixels. Default value is 1.0f. Value is clamped to [0.0f, 1.0f].
+    FFX_API_CONFIGURE_UPSCALE_KEY_FREACTIVENESSSCALE           = 1,  ///< Override constant buffer fReactivenessScale. The float value is casted from void * ptr. Meant for development purpose to test if writing a larger value to reactive mask, reduces ghosting. Default value is 1.0f. Value is clamped to [0.0f, +infinity].
+    FFX_API_CONFIGURE_UPSCALE_KEY_FSHADINGCHANGESCALE          = 2,  ///< Override fShadingChangeScale. Increasing this scales fsr3.1 computed shading change value at read to have higher reactiveness. Default value is 1.0f. Value is clamped to [0.0f, +infinity].
+    FFX_API_CONFIGURE_UPSCALE_KEY_FACCUMULATIONADDEDPERFRAME   = 3,  ///< Override constant buffer fAccumulationAddedPerFrame. Corresponds to amount of accumulation added per frame at pixel coordinate where disocclusion occured or when reactive mask value is > 0.0f. Decreasing this and drawing the ghosting object (IE no mv) to reactive mask with value close to 1.0f can decrease temporal ghosting. Decreasing this value could result in more thin feature pixels flickering. Default value is 0.333. Value is clamped to [0.0f, 1.0f].
+    FFX_API_CONFIGURE_UPSCALE_KEY_FMINDISOCCLUSIONACCUMULATION = 4,  ///< Override constant buffer fMinDisocclusionAccumulation. Increasing this value may reduce white pixel temporal flickering around swaying thin objects that are disoccluding one another often. Too high value may increase ghosting. A sufficiently negative value means for pixel coordinate at frame N that is disoccluded, add fAccumulationAddedPerFrame starting at frame N+2. Default value is -0.333. Value is clamped to [-1.0f, 1.0f].
+};
+
+#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GPU_MEMORY_USAGE FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x08)
+struct ffxQueryDescUpscaleGetGPUMemoryUsage
+{
+    ffxQueryDescHeader              header;                 ///< Header descriptor, use type FFX_API_QUERY_DESC_TYPE_UPSCALE_GPU_MEMORY_USAGE.
+    struct FfxApiEffectMemoryUsage* gpuMemoryUsageUpscaler; ///< Output values by Query() call.
+};
+
+#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GPU_MEMORY_USAGE_V2 FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x09)
+struct ffxQueryDescUpscaleGetGPUMemoryUsageV2
+{
+    ffxQueryDescHeader              header;                  ///< Header descriptor, use type FFX_API_QUERY_DESC_TYPE_UPSCALE_GPU_MEMORY_USAGE_V2.
+    void*                           device;                  ///< For DX12: pointer to ID3D12Device. For VK, pointer to VkDeviceContext. App needs to fill out before Query() call.
+    struct FfxApiDimensions2D       maxRenderSize;           ///< App needs to fill out before Query() call.
+    struct FfxApiDimensions2D       maxUpscaleSize;          ///< App needs to fill out before Query() call.
+    uint32_t                        flags;                   ///< Zero or a combination of values from FfxApiCreateContextUpscaleFlags. App needs to fill out before Query() call.
+    struct FfxApiEffectMemoryUsage* gpuMemoryUsageUpscaler;  ///< Output values by Query() call.
+};
+
+enum FfxApiQueryResourceIdentifiers
+{
+    FFX_API_QUERY_RESOURCE_INPUT_COLOR                   = (1 << 0),  ///< Color buffer for the current frame (at render resolution).
+    FFX_API_QUERY_RESOURCE_INPUT_DEPTH                   = (1 << 1),  ///< 32bit depth values for the current frame (at render resolution).
+    FFX_API_QUERY_RESOURCE_INPUT_MV                      = (1 << 2),  ///< 2-dimensional motion vectors (at render resolution if FFX_FSR_ENABLE_DISPLAY_RESOLUTION_MOTION_VECTORS is not set).
+    FFX_API_QUERY_RESOURCE_INPUT_EXPOSURE                = (1 << 3),  ///< A 1x1 texture containing exposure value or the FFX_UPSCALE_ENABLE_AUTO_EXPOSURE set at context creation.
+    FFX_API_QUERY_RESOURCE_INPUT_REACTIVEMASK            = (1 << 4),  ///< An R8 UNORM texture at render resolution that controls the influence of pixel history on upscaling result.
+    FFX_API_QUERY_RESOURCE_INPUT_TRANSPARENCYCOMPOSITION = (1 << 5),  ///< An R8 UNORM texture at render resolution that controls the blending of color in the upscaling result.
+};
+
+#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GET_RESOURCE_REQUIREMENTS FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x0a)
+struct ffxQueryDescUpscaleGetResourceRequirements
+{
+    ffxQueryDescHeader header;              ///< Header descriptor, use type FFX_API_QUERY_DESC_TYPE_UPSCALE_GET_RESOURCE_REQUIREMENTS.
+    uint64_t           required_resources;  ///< resources 64b bitfield, that given current context state, are required for effect correctness.
+    uint64_t           optional_resources;  ///< resources 64b bitfield, that given current context state, will be consumed if provided, but are optional.
+};
+
+#define FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION FFX_API_MAKE_EFFECT_SUB_ID(FFX_API_EFFECT_ID_UPSCALE, 0x0b)
+struct ffxCreateContextDescUpscaleVersion
+{
+    ffxCreateContextDescHeader header;   ///< Header descriptor, use type FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION.
+    uint32_t                   version;  ///< The version of the API the application was built against. This must be set to FFX_UPSCALER_VERSION.
+};
+
+#ifdef __cplusplus
+}
+#endif
diff --git a/runtime/gfx/vk/exec/vk_exec.c b/runtime/gfx/vk/exec/vk_exec.c
index 69161df..c0e8949 100644
--- a/runtime/gfx/vk/exec/vk_exec.c
+++ b/runtime/gfx/vk/exec/vk_exec.c
@@ -29,6 +29,7 @@
 #include "platform/platform.h"
 
 #include "vk_exec_internal.h"
+#include "vk_temporal.h"
 #include "vk_rec_diff.h"
 #include "vk_reuse.h"
 // Task/mesh draws (VK_EXT_mesh_shader): drawn by default since mesh1 (01/11/2026: 40 s of race without a hang; with
@@ -278,6 +279,7 @@ void vk_exec_pass_end(VkExec *ex) {
     if (ex->depth.image) vk_texture_gpu_written(ex->depth.tex), tfr_note(&ex->depth, stamp);
     if (DC.pending && ex->depth.image == DC.img)   // the pass wrote those layers: not cleared ahead any more
         DC.pending &= ~(((ex->depth.layers >= 32 ? 0u : 1u << ex->depth.layers) - 1u) << ex->depth.base_layer);
+    if (vk_temporal_active()) vk_temporal_depth_end(ex);
 }
 
 VkCommandBuffer vk_exec_inline_begin(int *reopen) {
@@ -755,6 +757,7 @@ int vk_exec_record(VkCommandBuffer cb, const uint64_t *handles, int n, uint64_t
     nqs = 0, qs_cur = 0;   // queue states live within one submission (queue_switch)
     uint64_t b0 = op_timing > 0 ? plat_cycles() : 0;
     if (n && rec_diff_on > 0) rec_diff_begin();
+    if (n) vk_temporal_begin();
     if (n) ru_submission(ex);
     if (n) vk_mem_mirror_begin(), vk_usnap_begin(handles, n, fence);
     if (pt_on < 0) pt_on = vk_pt_on();
@@ -762,7 +765,7 @@ int vk_exec_record(VkCommandBuffer cb, const uint64_t *handles, int n, uint64_t
     if (op_timing > 0) op_tsc[OPX_BEGIN] += plat_cycles() - b0, op_cnt[OPX_BEGIN]++;
     for (int i = 0; i < n; i++)
         if (!handles[i]) rt_fatal("vk: command handle %d of a submission is null", i);
-    if (n && vk_exec_par(ex, handles, n, op_timing > 0 || pt_on > 0)) part_start = ex->recorded;   // chunks submitted
+    if (n && !vk_temporal_active() && vk_exec_par(ex, handles, n, op_timing > 0 || pt_on > 0)) part_start = ex->recorded;   // chunks submitted
     else {
         uint64_t sk0 = n && (rt_trace & RT_TRACE_PERF) ? kern_now_ns() : 0, skd = vk_exec_frame.draws_seen;
         sk_flags = 0;
diff --git a/runtime/gfx/vk/exec/vk_exec_cb.c b/runtime/gfx/vk/exec/vk_exec_cb.c
index 32c7307..b749ea5 100644
--- a/runtime/gfx/vk/exec/vk_exec_cb.c
+++ b/runtime/gfx/vk/exec/vk_exec_cb.c
@@ -16,6 +16,7 @@
 #include "tex.h"
 #include "vk.h"
 #include "vk_draw_internal.h"
+#include "vk_temporal.h"
 #include "vk_exec.h"
 #include "platform/platform.h"
 
@@ -258,6 +259,7 @@ void record_fixed(VkExec *ex) {
         if (w < 1) w = 1;
         if (h < 1) h = 1;
         VkViewport v = {x, y + h, w, -h, ex->depth_range[0], ex->depth_range[1]};   // the y flip: negative height
+        if (vk_temporal_active()) vk_temporal_viewport(&v);
         vkCmdSetViewportWithCount(cb, 1, &v);
         ex->recorded++;
     }
diff --git a/runtime/gfx/vk/exec/vk_exec_draw.c b/runtime/gfx/vk/exec/vk_exec_draw.c
index 7db6516..3e92324 100644
--- a/runtime/gfx/vk/exec/vk_exec_draw.c
+++ b/runtime/gfx/vk/exec/vk_exec_draw.c
@@ -26,6 +26,8 @@
 #include "tex.h"
 #include "vk.h"
 #include "vk_draw_internal.h"
+#include "vk_temporal_probe.h"
+#include "vk_temporal.h"
 #include "vk_exec.h"
 #include "vk_reuse.h"
 #include "platform/platform.h"
@@ -749,10 +751,13 @@ static int prepare_draw_in(VkExec *ex, int prim, int32_t count, int restart, int
         ex->recorded++;
         B.st = s, B.st_valid = 1;
     }
+    if (vk_temporal_active()) vk_temporal_before_draw(ex, vs, fs, mesh);
     record_fixed(ex);
     repeat_stats(ex, info);
     PD_MARK(PD_STATE);
     bind_resources(ex, info);
+    if (vk_temporal_active()) vk_temporal_capture_binding(ex, fs);
+    if (!mesh && vk_temporal_probe_enabled()) vk_temporal_probe_draw(ex, vs, fs);
     PD_MARK(PD_RES);
     if (fbl & ex->fb_dirty) feedback_barrier(ex);
     feedback_written(ex, &s);
diff --git a/runtime/gfx/vk/exec/vk_exec_ops.c b/runtime/gfx/vk/exec/vk_exec_ops.c
index d8fad98..69ec659 100644
--- a/runtime/gfx/vk/exec/vk_exec_ops.c
+++ b/runtime/gfx/vk/exec/vk_exec_ops.c
@@ -14,6 +14,7 @@
 #include "tex.h"
 #include "vk.h"
 #include "vk_draw_internal.h"
+#include "vk_temporal.h"
 #include "vk_exec.h"
 #include "vk_reuse.h"
 #include "platform/platform.h"
@@ -58,6 +59,7 @@ static void op_draw(VkExec *ex, const p_draw *d) {
     }
     ex->recorded++;
     if (vk_dump_armed) vk_dump_draw_args("draw", n, inst, first, 0, 0, 0, 0), vk_dump_draw_after(ex);
+    if (vk_temporal_active()) vk_temporal_after_draw(ex);
 }
 
 // DrawMeshTasks(first, count): count task (or mesh) workgroups. NVN's first has no Vulkan counterpart; the game's
@@ -130,6 +132,7 @@ static void op_draw_idx(VkExec *ex, const p_draw_idx *d) {
     ex->recorded++;
     if (vk_dump_armed)
         vk_dump_draw_args("idx", d->count, d->instances, d->base_vertex, d->ibuf, isize[d->itype], 0, 0), vk_dump_draw_after(ex);
+    if (vk_temporal_active()) vk_temporal_after_draw(ex);
 }
 
 static int lost_on_draw(void) {   // ORBITALS_SHADOW_LOST read once
diff --git a/runtime/gfx/vk/exec/vk_exec_reuse.c b/runtime/gfx/vk/exec/vk_exec_reuse.c
index c7c539c..f8b4eaf 100644
--- a/runtime/gfx/vk/exec/vk_exec_reuse.c
+++ b/runtime/gfx/vk/exec/vk_exec_reuse.c
@@ -30,6 +30,7 @@
 #include "platform/platform.h"
 #include "vk.h"
 #include "vk_draw_internal.h"
+#include "vk_temporal.h"
 #include "vk_rec_reuse.h"
 #include "vk_reuse.h"
 
@@ -119,6 +120,7 @@ static uint64_t hbytes(uint64_t h, const void *v, size_t n) {
 static void ru_store_end(VkExec *ex, RuCap *c, int ok);
 
 static int mode_read(void) {
+    if (vk_temporal_active()) return ru_on = 0;
     if (ru_on >= 0) return ru_on;
     const char *v = cfg_get("ORBITALS_REUSE");
     ru_on = !v ? 0 : !strcmp(v, "check") ? 2 : !strcmp(v, "ab") ? 3 : !strcmp(v, "store") ? 4 : atoi(v) ? 1 : 0;
diff --git a/runtime/gfx/vk/exec/vk_temporal.h b/runtime/gfx/vk/exec/vk_temporal.h
new file mode 100644
index 0000000..0caabf5
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal.h
@@ -0,0 +1,29 @@
+#pragma once
+#include "vk_exec.h"
+#ifdef _WIN32
+int vk_temporal_active(void);
+void vk_temporal_begin(void);
+void vk_temporal_before_draw(VkExec *ex, const GfxShader *vs, const GfxShader *fs, int mesh);
+void vk_temporal_viewport(VkViewport *vp);
+void vk_temporal_capture_binding(VkExec *ex, const GfxShader *fs);
+void vk_temporal_after_draw(VkExec *ex);
+void vk_temporal_depth_end(VkExec *ex);
+void vk_temporal_release(VkCtx *c);
+#else
+static inline int vk_temporal_active(void) { return 0; }
+static inline void vk_temporal_begin(void) {}
+static inline void vk_temporal_before_draw(VkExec *e, const GfxShader *v, const GfxShader *f, int m) {
+    (void)e;
+    (void)v;
+    (void)f;
+    (void)m;
+}
+static inline void vk_temporal_viewport(VkViewport *v) { (void)v; }
+static inline void vk_temporal_capture_binding(VkExec *e, const GfxShader *f) {
+    (void)e;
+    (void)f;
+}
+static inline void vk_temporal_after_draw(VkExec *e) { (void)e; }
+static inline void vk_temporal_depth_end(VkExec *e) { (void)e; }
+static inline void vk_temporal_release(VkCtx *c) { (void)c; }
+#endif
diff --git a/runtime/gfx/vk/exec/vk_temporal_bridge.h b/runtime/gfx/vk/exec/vk_temporal_bridge.h
new file mode 100644
index 0000000..7fda71e
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_bridge.h
@@ -0,0 +1,47 @@
+#pragma once
+#include <stdbool.h>
+#include <stddef.h>
+#include <wchar.h>
+#include <vulkan/vulkan.h>
+#include "ffx_vendor/api/include/ffx_api.h"
+#include "ffx_vendor/upscalers/include/ffx_upscale.h"
+#include "ffx_vendor/api/include/vk/ffx_api_vk.h"
+// Experimental independent wrapper around AMD's official FFX API. No swapchain proxy or vendor frame generation.
+typedef struct {
+    PfnFfxQuery query;
+    PfnFfxCreateContext create;
+    PfnFfxDispatch dispatch;
+    PfnFfxDestroyContext destroy;
+} FsrApi;
+typedef struct {
+    uint32_t width, height;
+    VkImage image;
+    VkFormat format;
+    VkImageLayout layout;
+} FsrImage;
+typedef struct {
+    ffxContext ctx;
+    uint32_t sw, sh, dw, dh;
+    uint64_t last_frame, last_fence;
+    bool have_history, disabled, infinite_depth;
+} FsrEye;
+typedef struct {
+    FsrApi api;
+    VkDeviceContext vk;
+    uint64_t provider;
+    FsrEye eye[2];
+} FsrBridge;
+typedef struct {
+    VkCommandBuffer cb;
+    FsrImage color, depth, motion, output;
+    uint64_t frame, fence, completed;
+    float jitter[2], dt_ms, near_plane, far_plane, fov_y, unit_meters;
+    bool reset, infinite_depth;
+} FsrInputs;
+enum { FSR_FALLBACK = 0, FSR_RECORDED = 1, FSR_WAIT = 2 };
+int fsr_bridge_init(FsrBridge *s, FsrApi api, VkDeviceContext vk);
+int fsr_bridge_record(FsrBridge *s, unsigned eye, const FsrInputs *in);
+int fsr_bridge_destroy(FsrBridge *s, uint64_t completed);
+#ifdef _WIN32
+int fsr_bridge_load_windows(const wchar_t *absolute_dll, FsrApi *api, void **module);
+#endif
diff --git a/runtime/gfx/vk/exec/vk_temporal_bridge_win.c b/runtime/gfx/vk/exec/vk_temporal_bridge_win.c
new file mode 100644
index 0000000..8668c78
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_bridge_win.c
@@ -0,0 +1,211 @@
+#include "vk_temporal_bridge.h"
+#include <math.h>
+#include <stdint.h>
+#include <string.h>
+#ifdef _WIN32
+#include <windows.h>
+#endif
+static int fsr31(const char *n) {
+    if (!n)
+        return 0;
+    if (!strncmp(n, "FSR ", 4))
+        n += 4;
+    return !strncmp(n, "3.1.", 4) && n[4] >= '0' && n[4] <= '9';
+}
+int fsr_bridge_init(FsrBridge *s, FsrApi api, VkDeviceContext vk) {
+    if (!s || !api.query || !api.create || !api.dispatch || !api.destroy || !vk.vkDevice || !vk.vkPhysicalDevice ||
+        !vk.vkDeviceProcAddr)
+        return 0;
+    memset(s, 0, sizeof *s);
+    uint64_t n = 0, ids[64];
+    const char *names[64];
+    struct ffxQueryDescGetVersions q = {0};
+    q.header.type = FFX_API_QUERY_DESC_TYPE_GET_VERSIONS;
+    q.createDescType = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
+    q.device = &vk;
+    q.outputCount = &n;
+    if (api.query(NULL, &q.header) != FFX_API_RETURN_OK || !n || n > 64)
+        return 0;
+    uint64_t cap = n;
+    q.versionIds = ids;
+    q.versionNames = names;
+    if (api.query(NULL, &q.header) != FFX_API_RETURN_OK || !n || n > cap)
+        return 0;
+    for (uint64_t j = 0; j < n; j++)
+        if (ids[j] && fsr31(names[j])) {
+            s->provider = ids[j];
+            break;
+        }
+    if (!s->provider)
+        return 0;
+    s->api = api;
+    s->vk = vk;
+    return 1;
+}
+static int create(FsrBridge *s, FsrEye *e, const FsrInputs *in) {
+    struct ffxCreateBackendVKDesc backend = {0};
+    backend.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK;
+    backend.deviceContext = s->vk;
+    struct ffxCreateContextDescUpscaleVersion api = {0};
+    api.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION;
+    api.header.pNext = &backend.header;
+    api.version = FFX_UPSCALER_VERSION;
+    struct ffxOverrideVersion provider = {0};
+    provider.header.type = FFX_API_DESC_TYPE_OVERRIDE_VERSION;
+    provider.header.pNext = &api.header;
+    provider.versionId = s->provider;
+    struct ffxCreateContextDescUpscale desc = {0};
+    desc.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
+    desc.header.pNext = &provider.header;
+    desc.flags = FFX_UPSCALE_ENABLE_DEPTH_INVERTED | FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;
+    if (in->infinite_depth)
+        desc.flags |= FFX_UPSCALE_ENABLE_DEPTH_INFINITE;
+    desc.maxRenderSize = (struct FfxApiDimensions2D){in->color.width, in->color.height};
+    desc.maxUpscaleSize = (struct FfxApiDimensions2D){in->output.width, in->output.height};
+    if (s->api.create(&e->ctx, &desc.header, NULL) != FFX_API_RETURN_OK || !e->ctx)
+        return 0;
+    struct ffxQueryGetProviderVersion version = {0};
+    version.header.type = FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION;
+    if (s->api.query(&e->ctx, &version.header) != FFX_API_RETURN_OK || version.versionId != s->provider ||
+        !fsr31(version.versionName)) {
+        s->api.destroy(&e->ctx, NULL);
+        e->ctx = NULL;
+        return 0;
+    }
+    e->sw = in->color.width;
+    e->sh = in->color.height;
+    e->dw = in->output.width;
+    e->dh = in->output.height;
+    e->have_history = false;
+    e->infinite_depth = in->infinite_depth;
+    return 1;
+}
+static int valid_image(FsrImage v, uint32_t w, uint32_t h, VkFormat format, VkImageLayout layout) {
+    return v.image && w && h && w <= 8192 && h <= 8192 && v.width == w && v.height == h && v.format == format &&
+           v.layout == layout;
+}
+static int valid(const FsrInputs *in) {
+    if (!in || !in->cb || !in->frame || !in->fence || in->completed >= in->fence)
+        return 0;
+    uint32_t w = in->color.width, h = in->color.height, dw = in->output.width, dh = in->output.height;
+    if (dw < w || dh < h ||
+        !valid_image(in->color, w, h, VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) ||
+        !valid_image(in->depth, w, h, VK_FORMAT_R32_SFLOAT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) ||
+        !valid_image(in->motion, w, h, VK_FORMAT_R16G16_SFLOAT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) ||
+        !valid_image(in->output, dw, dh, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_LAYOUT_GENERAL))
+        return 0;
+    VkImage a[4] = {in->color.image, in->depth.image, in->motion.image, in->output.image};
+    for (int i = 0; i < 4; i++)
+        for (int j = 0; j < i; j++)
+            if (a[i] == a[j])
+                return 0;
+    return isfinite(in->jitter[0]) && isfinite(in->jitter[1]) && fabsf(in->jitter[0]) <= 0.5f &&
+           fabsf(in->jitter[1]) <= 0.5f && isfinite(in->dt_ms) && in->dt_ms > 0 && in->dt_ms <= 200 &&
+           isfinite(in->near_plane) && in->near_plane > 0 && isfinite(in->far_plane) &&
+           in->far_plane > in->near_plane && isfinite(in->fov_y) && in->fov_y > 0 && in->fov_y < 3.141593f &&
+           isfinite(in->unit_meters) && in->unit_meters > 0;
+}
+static struct FfxApiResource resource(FsrImage im, uint32_t format, bool output) {
+    struct FfxApiResource r = {0};
+    r.resource = (void *)(uintptr_t)im.image;
+    r.description.type = FFX_API_RESOURCE_TYPE_TEXTURE2D;
+    r.description.format = format;
+    r.description.width = im.width;
+    r.description.height = im.height;
+    r.description.depth = 1;
+    r.description.mipCount = 1;
+    r.description.flags = FFX_API_RESOURCE_FLAGS_NONE;
+    r.description.usage = output ? FFX_API_RESOURCE_USAGE_UAV : FFX_API_RESOURCE_USAGE_READ_ONLY;
+    r.state = output ? FFX_API_RESOURCE_STATE_UNORDERED_ACCESS : FFX_API_RESOURCE_STATE_COMPUTE_READ;
+    return r;
+}
+int fsr_bridge_record(FsrBridge *s, unsigned eye, const FsrInputs *in) {
+    if (!s || eye > 1 || !s->provider || !valid(in))
+        return FSR_FALLBACK;
+    FsrEye *e = &s->eye[eye];
+    if (e->disabled || (e->last_frame && in->frame <= e->last_frame) || (e->last_fence && in->fence <= e->last_fence))
+        return FSR_FALLBACK;
+    bool different = e->sw != in->color.width || e->sh != in->color.height || e->dw != in->output.width ||
+                     e->dh != in->output.height || e->infinite_depth != in->infinite_depth;
+    if (e->ctx && different) {
+        if (in->completed < e->last_fence)
+            return FSR_WAIT;
+        if (s->api.destroy(&e->ctx, NULL) != FFX_API_RETURN_OK) {
+            e->disabled = true;
+            return FSR_FALLBACK;
+        }
+        e->ctx = NULL;
+        e->have_history = false;
+    }
+    if (!e->ctx && !create(s, e, in)) {
+        e->disabled = true;
+        return FSR_FALLBACK;
+    }
+    struct ffxDispatchDescUpscale d = {0};
+    d.header.type = FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
+    d.commandList = (void *)in->cb;
+    d.color = resource(in->color, FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT, false);
+    d.depth = resource(in->depth, FFX_API_SURFACE_FORMAT_R32_FLOAT, false);
+    d.motionVectors = resource(in->motion, FFX_API_SURFACE_FORMAT_R16G16_FLOAT, false);
+    d.output = resource(in->output, FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM, true);
+    d.jitterOffset = (struct FfxApiFloatCoords2D){in->jitter[0], in->jitter[1]};
+    d.motionVectorScale = (struct FfxApiFloatCoords2D){1, 1};
+    d.renderSize = (struct FfxApiDimensions2D){in->color.width, in->color.height};
+    d.upscaleSize = (struct FfxApiDimensions2D){in->output.width, in->output.height};
+    d.frameTimeDelta = in->dt_ms;
+    d.preExposure = 1;
+    d.cameraNear = in->near_plane;
+    d.cameraFar = in->far_plane;
+    d.cameraFovAngleVertical = in->fov_y;
+    d.viewSpaceToMetersFactor = in->unit_meters;
+    d.reset = in->reset || !e->have_history || in->frame - e->last_frame != 1;
+    // The provider may record commands even on error: retain context until this fence is complete; never use its output
+    // on failure.
+    e->last_fence = in->fence;
+    e->last_frame = in->frame;
+    if (s->api.dispatch(&e->ctx, &d.header) != FFX_API_RETURN_OK) {
+        e->disabled = true;
+        e->have_history = false;
+        return FSR_FALLBACK;
+    }
+    e->have_history = true;
+    return FSR_RECORDED;
+}
+int fsr_bridge_destroy(FsrBridge *s, uint64_t completed) {
+    if (!s)
+        return 0;
+    for (unsigned i = 0; i < 2; i++)
+        if (s->eye[i].ctx && completed < s->eye[i].last_fence)
+            return 0;
+    for (unsigned i = 0; i < 2; i++)
+        if (s->eye[i].ctx) {
+            if (s->api.destroy(&s->eye[i].ctx, NULL) != FFX_API_RETURN_OK)
+                return 0;
+            s->eye[i].ctx = NULL;
+        }
+    memset(s, 0, sizeof *s);
+    return 1;
+}
+#ifdef _WIN32
+int fsr_bridge_load_windows(const wchar_t *absolute_dll, FsrApi *api, void **module) {
+    if (!absolute_dll || !api || !module ||
+        !(absolute_dll[0] && absolute_dll[1] == L':' && (absolute_dll[2] == L'\\' || absolute_dll[2] == L'/')))
+        return 0;
+    *module = NULL;
+    memset(api, 0, sizeof *api);
+    HMODULE h = LoadLibraryExW(absolute_dll, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
+    if (!h)
+        return 0;
+    api->query = (PfnFfxQuery)GetProcAddress(h, "ffxQuery");
+    api->create = (PfnFfxCreateContext)GetProcAddress(h, "ffxCreateContext");
+    api->dispatch = (PfnFfxDispatch)GetProcAddress(h, "ffxDispatch");
+    api->destroy = (PfnFfxDestroyContext)GetProcAddress(h, "ffxDestroyContext");
+    if (!api->query || !api->create || !api->dispatch || !api->destroy) {
+        FreeLibrary(h);
+        memset(api, 0, sizeof *api);
+        return 0;
+    }
+    *module = h;
+    return 1;
+}
+#endif
diff --git a/runtime/gfx/vk/exec/vk_temporal_math.c b/runtime/gfx/vk/exec/vk_temporal_math.c
new file mode 100644
index 0000000..5cd3a94
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_math.c
@@ -0,0 +1,132 @@
+#include "vk_temporal_math.h"
+#include <math.h>
+#include <string.h>
+#include <float.h>
+static void identity(float m[16]) {
+    memset(m, 0, 16 * sizeof(float));
+    for (int i = 0; i < 4; i++)
+        m[i * 5] = 1;
+}
+static int finite_camera(const TemporalCamera *c) {
+    if (!c || !c->frame || !isfinite(c->projection_y) || c->projection_y <= 0)
+        return 0;
+    for (int i = 0; i < 16; i++)
+        if (!isfinite(c->matrix[i]))
+            return 0;
+    for (int i = 0; i < 3; i++)
+        if (!isfinite(c->origin[i]))
+            return 0;
+    return 1;
+}
+static int invert(const float m[16], double out[16]) {
+    // Scaled partial pivoting: detect singular/ill-conditioned matrices instead of injecting NaNs into GPU history.
+    double a[4][8], scale[4];
+    for (int i = 0; i < 4; i++) {
+        scale[i] = 0;
+        for (int j = 0; j < 4; j++) {
+            a[i][j] = m[4 * i + j];
+            scale[i] = fmax(scale[i], fabs(a[i][j]));
+            a[i][j + 4] = (i == j);
+        }
+        if (scale[i] == 0)
+            return 0;
+    }
+    for (int col = 0; col < 4; col++) {
+        int pivot = col;
+        double best = 0;
+        for (int r = col; r < 4; r++) {
+            double k = fabs(a[r][col]) / scale[r];
+            if (k > best) {
+                best = k;
+                pivot = r;
+            }
+        }
+        if (!isfinite(best) || best < 1e-10)
+            return 0;
+        if (pivot != col) {
+            for (int j = 0; j < 8; j++) {
+                double x = a[col][j];
+                a[col][j] = a[pivot][j];
+                a[pivot][j] = x;
+            }
+            double z = scale[col];
+            scale[col] = scale[pivot];
+            scale[pivot] = z;
+        }
+        double div = a[col][col];
+        for (int j = 0; j < 8; j++)
+            a[col][j] /= div;
+        for (int r = 0; r < 4; r++)
+            if (r != col) {
+                double q = a[r][col];
+                for (int j = 0; j < 8; j++)
+                    a[r][j] -= q * a[col][j];
+            }
+    }
+    for (int i = 0; i < 4; i++)
+        for (int j = 0; j < 4; j++) {
+            out[i * 4 + j] = a[i][j + 4];
+            if (!isfinite(out[i * 4 + j]))
+                return 0;
+        }
+    return 1;
+}
+int temporal_reproject(const TemporalCamera *cur, const TemporalCamera *prev, float out[16]) {
+    if (!out)
+        return 0;
+    identity(out);
+    if (!finite_camera(cur) || !finite_camera(prev) || cur->frame <= prev->frame || cur->frame - prev->frame != 1)
+        return 0;
+    double move[3], dist2 = 0;
+    for (int i = 0; i < 3; i++) {
+        move[i] = (double)cur->origin[i] - prev->origin[i];
+        dist2 += move[i] * move[i];
+    }
+    if (!isfinite(dist2) || dist2 > 1000.0 * 1000.0)
+        return 0;
+    double dot = 0, aa = 0, bb = 0;
+    for (int i = 0; i < 3; i++) {
+        double a = cur->matrix[4 * i + 3], b = prev->matrix[4 * i + 3];
+        dot += a * b;
+        aa += a * a;
+        bb += b * b;
+    }
+    if (aa > 1e-12 && bb > 1e-12 && dot / sqrt(aa * bb) < 0.9)
+        return 0;
+    double inv[16], translated[16];
+    if (!invert(cur->matrix, inv))
+        return 0;
+    // In row-vector convention, translation adds last-column weights into the first three columns.
+    for (int i = 0; i < 4; i++) {
+        for (int j = 0; j < 3; j++)
+            translated[4 * i + j] = inv[4 * i + j] + inv[4 * i + 3] * move[j];
+        translated[4 * i + 3] = inv[4 * i + 3];
+    }
+    float tmp[16];
+    for (int i = 0; i < 4; i++)
+        for (int j = 0; j < 4; j++) {
+            double x = 0;
+            for (int k = 0; k < 4; k++)
+                x += translated[4 * i + k] * prev->matrix[4 * k + j];
+            if (!isfinite(x) || fabs(x) > FLT_MAX)
+                return 0;
+            tmp[4 * i + j] = (float)x;
+        }
+    memcpy(out, tmp, sizeof tmp);
+    return 1;
+}
+static uint32_t round_ratio(uint32_t a, uint32_t b, uint32_t d) { return (uint32_t)(((uint64_t)a * b + d / 2) / d); }
+int temporal_source_rect(uint32_t dw, uint32_t dh, TemporalRect v, uint32_t sw, uint32_t sh, TemporalRect *s) {
+    if (!s)
+        return 0;
+    *s = (TemporalRect){0};
+    if (!dw || !dh || !sw || !sh || dw > 8192 || dh > 8192 || sw > dw || sh > dh || !v.w || !v.h || v.x > dw ||
+        v.y > dh || v.w > dw - v.x || v.h > dh - v.y)
+        return 0;
+    uint32_t x0 = round_ratio(v.x, sw, dw), x1 = round_ratio(v.x + v.w, sw, dw), y0 = round_ratio(v.y, sh, dh),
+             y1 = round_ratio(v.y + v.h, sh, dh);
+    if (x1 <= x0 || y1 <= y0 || x1 > sw || y1 > sh)
+        return 0;
+    *s = (TemporalRect){x0, y0, x1 - x0, y1 - y0};
+    return 1;
+}
diff --git a/runtime/gfx/vk/exec/vk_temporal_math.h b/runtime/gfx/vk/exec/vk_temporal_math.h
new file mode 100644
index 0000000..543f16e
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_math.h
@@ -0,0 +1,18 @@
+#pragma once
+#include <stdint.h>
+#include <stdbool.h>
+typedef struct {
+    float matrix[16];
+    float origin[3];
+    float projection_y;
+    uint64_t frame;
+} TemporalCamera;
+// Unreal row-vector view matrices, translated world coordinates. Memory order is the GPU shader's transposed column
+// matrix.
+int temporal_reproject(const TemporalCamera *current, const TemporalCamera *previous, float out[16]);
+// One pixel rectangle in an atlas. No resource identities or addresses are stored here.
+typedef struct {
+    uint32_t x, y, w, h;
+} TemporalRect;
+int temporal_source_rect(uint32_t output_w, uint32_t output_h, TemporalRect view, uint32_t source_w, uint32_t source_h,
+                         TemporalRect *source);
diff --git a/runtime/gfx/vk/exec/vk_temporal_motion_spv.h b/runtime/gfx/vk/exec/vk_temporal_motion_spv.h
new file mode 100644
index 0000000..2ef6e29
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_motion_spv.h
@@ -0,0 +1,151 @@
+// Generated from runtime/shaders/temporal_motion.comp, Vulkan 1.3.
+#pragma once
+#include <stdint.h>
+static const uint32_t temporal_motion_spv[] = {
+    0x07230203u, 0x00010600u, 0x0008000bu, 0x000000c7u, 0x00000000u, 0x00020011u, 0x00000001u, 0x00020011u,
+    0x00000031u, 0x0006000bu, 0x00000001u, 0x4c534c47u, 0x6474732eu, 0x3035342eu, 0x00000000u, 0x0003000eu,
+    0x00000000u, 0x00000001u, 0x000a000fu, 0x00000005u, 0x00000004u, 0x6e69616du, 0x00000000u, 0x00000023u,
+    0x0000002du, 0x0000003bu, 0x000000b5u, 0x000000beu, 0x00060010u, 0x00000004u, 0x00000011u, 0x00000008u,
+    0x00000008u, 0x00000001u, 0x00030003u, 0x00000002u, 0x000001c2u, 0x000b0004u, 0x455f4c47u, 0x735f5458u,
+    0x6c706d61u, 0x656c7265u, 0x745f7373u, 0x75747865u, 0x665f6572u, 0x74636e75u, 0x736e6f69u, 0x00000000u,
+    0x00040005u, 0x00000004u, 0x6e69616du, 0x00000000u, 0x00060005u, 0x0000000cu, 0x696e6966u, 0x28326574u,
+    0x3b326676u, 0x00000000u, 0x00030005u, 0x0000000bu, 0x00000076u, 0x00030005u, 0x0000001fu, 0x00000071u,
+    0x00080005u, 0x00000023u, 0x475f6c67u, 0x61626f6cu, 0x766e496cu, 0x7461636fu, 0x496e6f69u, 0x00000044u,
+    0x00040005u, 0x0000002bu, 0x61726150u, 0x0000736du, 0x00070006u, 0x0000002bu, 0x00000000u, 0x72706572u,
+    0x63656a6fu, 0x6e6f6974u, 0x00000000u, 0x00050006u, 0x0000002bu, 0x00000001u, 0x6769726fu, 0x00006e69u,
+    0x00050006u, 0x0000002bu, 0x00000002u, 0x657a6973u, 0x00000000u, 0x00050006u, 0x0000002bu, 0x00000003u,
+    0x7474696au, 0x00007265u, 0x00030005u, 0x0000002du, 0x00000075u, 0x00030005u, 0x00000038u, 0x0000007au,
+    0x00040005u, 0x0000003bu, 0x616c7461u, 0x00000073u, 0x00040005u, 0x00000047u, 0x696c6176u, 0x00000064u,
+    0x00040005u, 0x0000004fu, 0x746c6564u, 0x00000061u, 0x00060005u, 0x00000054u, 0x706d6173u, 0x635f656cu,
+    0x65746e65u, 0x00000072u, 0x00050005u, 0x0000005fu, 0x6d726f6eu, 0x7a696c61u, 0x00006465u, 0x00030005u,
+    0x00000066u, 0x00646c6fu, 0x00050005u, 0x0000008cu, 0x6a6f7270u, 0x65746365u, 0x00000064u, 0x00030005u,
+    0x000000a0u, 0x00000064u, 0x00040005u, 0x000000a4u, 0x61726170u, 0x0000006du, 0x00050005u, 0x000000b5u,
+    0x74706564u, 0x69765f68u, 0x00007765u, 0x00050005u, 0x000000beu, 0x69746f6du, 0x765f6e6fu, 0x00776569u,
+    0x00040047u, 0x00000023u, 0x0000000bu, 0x0000001cu, 0x00030047u, 0x0000002bu, 0x00000002u, 0x00040048u,
+    0x0000002bu, 0x00000000u, 0x00000005u, 0x00050048u, 0x0000002bu, 0x00000000u, 0x00000007u, 0x00000010u,
+    0x00050048u, 0x0000002bu, 0x00000000u, 0x00000023u, 0x00000000u, 0x00050048u, 0x0000002bu, 0x00000001u,
+    0x00000023u, 0x00000040u, 0x00050048u, 0x0000002bu, 0x00000002u, 0x00000023u, 0x00000048u, 0x00050048u,
+    0x0000002bu, 0x00000003u, 0x00000023u, 0x00000050u, 0x00040047u, 0x0000003bu, 0x00000021u, 0x00000000u,
+    0x00040047u, 0x0000003bu, 0x00000022u, 0x00000000u, 0x00030047u, 0x000000b5u, 0x00000019u, 0x00040047u,
+    0x000000b5u, 0x00000021u, 0x00000001u, 0x00040047u, 0x000000b5u, 0x00000022u, 0x00000000u, 0x00030047u,
+    0x000000beu, 0x00000019u, 0x00040047u, 0x000000beu, 0x00000021u, 0x00000002u, 0x00040047u, 0x000000beu,
+    0x00000022u, 0x00000000u, 0x00020013u, 0x00000002u, 0x00030021u, 0x00000003u, 0x00000002u, 0x00030016u,
+    0x00000006u, 0x00000020u, 0x00040017u, 0x00000007u, 0x00000006u, 0x00000002u, 0x00040020u, 0x00000008u,
+    0x00000007u, 0x00000007u, 0x00020014u, 0x00000009u, 0x00040021u, 0x0000000au, 0x00000009u, 0x00000008u,
+    0x00040017u, 0x0000000fu, 0x00000009u, 0x00000002u, 0x00040015u, 0x0000001cu, 0x00000020u, 0x00000001u,
+    0x00040017u, 0x0000001du, 0x0000001cu, 0x00000002u, 0x00040020u, 0x0000001eu, 0x00000007u, 0x0000001du,
+    0x00040015u, 0x00000020u, 0x00000020u, 0x00000000u, 0x00040017u, 0x00000021u, 0x00000020u, 0x00000003u,
+    0x00040020u, 0x00000022u, 0x00000001u, 0x00000021u, 0x0004003bu, 0x00000022u, 0x00000023u, 0x00000001u,
+    0x00040017u, 0x00000024u, 0x00000020u, 0x00000002u, 0x00040017u, 0x00000029u, 0x00000006u, 0x00000004u,
+    0x00040018u, 0x0000002au, 0x00000029u, 0x00000004u, 0x0006001eu, 0x0000002bu, 0x0000002au, 0x0000001du,
+    0x0000001du, 0x00000007u, 0x00040020u, 0x0000002cu, 0x00000009u, 0x0000002bu, 0x0004003bu, 0x0000002cu,
+    0x0000002du, 0x00000009u, 0x0004002bu, 0x0000001cu, 0x0000002eu, 0x00000002u, 0x00040020u, 0x0000002fu,
+    0x00000009u, 0x0000001du, 0x00040020u, 0x00000037u, 0x00000007u, 0x00000006u, 0x00090019u, 0x00000039u,
+    0x00000006u, 0x00000001u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000001u, 0x00000000u, 0x00040020u,
+    0x0000003au, 0x00000000u, 0x00000039u, 0x0004003bu, 0x0000003au, 0x0000003bu, 0x00000000u, 0x0004002bu,
+    0x0000001cu, 0x0000003du, 0x00000001u, 0x0004002bu, 0x0000001cu, 0x00000042u, 0x00000000u, 0x0004002bu,
+    0x00000020u, 0x00000044u, 0x00000000u, 0x00040020u, 0x00000046u, 0x00000007u, 0x00000009u, 0x0004002bu,
+    0x00000006u, 0x00000049u, 0x00000000u, 0x0004002bu, 0x00000006u, 0x0000004cu, 0x3f800000u, 0x0005002cu,
+    0x00000007u, 0x00000050u, 0x00000049u, 0x00000049u, 0x0004002bu, 0x00000006u, 0x00000057u, 0x3f000000u,
+    0x0005002cu, 0x00000007u, 0x00000058u, 0x00000057u, 0x00000057u, 0x0004002bu, 0x0000001cu, 0x0000005au,
+    0x00000003u, 0x00040020u, 0x0000005bu, 0x00000009u, 0x00000007u, 0x00040020u, 0x00000065u, 0x00000007u,
+    0x00000029u, 0x00040020u, 0x00000067u, 0x00000009u, 0x0000002au, 0x0004002bu, 0x00000006u, 0x0000006cu,
+    0x40000000u, 0x0004002bu, 0x00000020u, 0x0000006fu, 0x00000001u, 0x0004002bu, 0x00000020u, 0x00000077u,
+    0x00000003u, 0x0004002bu, 0x00000006u, 0x0000007au, 0x358637bdu, 0x0004002bu, 0x00000006u, 0x000000abu,
+    0x47000000u, 0x0005002cu, 0x00000007u, 0x000000acu, 0x000000abu, 0x000000abu, 0x00090019u, 0x000000b3u,
+    0x00000006u, 0x00000001u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000002u, 0x00000003u, 0x00040020u,
+    0x000000b4u, 0x00000000u, 0x000000b3u, 0x0004003bu, 0x000000b4u, 0x000000b5u, 0x00000000u, 0x00090019u,
+    0x000000bcu, 0x00000006u, 0x00000001u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000002u, 0x00000007u,
+    0x00040020u, 0x000000bdu, 0x00000000u, 0x000000bcu, 0x0004003bu, 0x000000bdu, 0x000000beu, 0x00000000u,
+    0x0004002bu, 0x00000020u, 0x000000c5u, 0x00000008u, 0x0006002cu, 0x00000021u, 0x000000c6u, 0x000000c5u,
+    0x000000c5u, 0x0000006fu, 0x00050036u, 0x00000002u, 0x00000004u, 0x00000000u, 0x00000003u, 0x000200f8u,
+    0x00000005u, 0x0004003bu, 0x0000001eu, 0x0000001fu, 0x00000007u, 0x0004003bu, 0x00000037u, 0x00000038u,
+    0x00000007u, 0x0004003bu, 0x00000046u, 0x00000047u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x0000004fu,
+    0x00000007u, 0x0004003bu, 0x00000008u, 0x00000054u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x0000005fu,
+    0x00000007u, 0x0004003bu, 0x00000065u, 0x00000066u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x0000008cu,
+    0x00000007u, 0x0004003bu, 0x00000008u, 0x000000a0u, 0x00000007u, 0x0004003bu, 0x00000008u, 0x000000a4u,
+    0x00000007u, 0x0004003du, 0x00000021u, 0x00000025u, 0x00000023u, 0x0007004fu, 0x00000024u, 0x00000026u,
+    0x00000025u, 0x00000025u, 0x00000000u, 0x00000001u, 0x0004007cu, 0x0000001du, 0x00000027u, 0x00000026u,
+    0x0003003eu, 0x0000001fu, 0x00000027u, 0x0004003du, 0x0000001du, 0x00000028u, 0x0000001fu, 0x00050041u,
+    0x0000002fu, 0x00000030u, 0x0000002du, 0x0000002eu, 0x0004003du, 0x0000001du, 0x00000031u, 0x00000030u,
+    0x000500afu, 0x0000000fu, 0x00000032u, 0x00000028u, 0x00000031u, 0x0004009au, 0x00000009u, 0x00000033u,
+    0x00000032u, 0x000300f7u, 0x00000035u, 0x00000000u, 0x000400fau, 0x00000033u, 0x00000034u, 0x00000035u,
+    0x000200f8u, 0x00000034u, 0x000100fdu, 0x000200f8u, 0x00000035u, 0x0004003du, 0x00000039u, 0x0000003cu,
+    0x0000003bu, 0x00050041u, 0x0000002fu, 0x0000003eu, 0x0000002du, 0x0000003du, 0x0004003du, 0x0000001du,
+    0x0000003fu, 0x0000003eu, 0x0004003du, 0x0000001du, 0x00000040u, 0x0000001fu, 0x00050080u, 0x0000001du,
+    0x00000041u, 0x0000003fu, 0x00000040u, 0x0007005fu, 0x00000029u, 0x00000043u, 0x0000003cu, 0x00000041u,
+    0x00000002u, 0x00000042u, 0x00050051u, 0x00000006u, 0x00000045u, 0x00000043u, 0x00000000u, 0x0003003eu,
+    0x00000038u, 0x00000045u, 0x0004003du, 0x00000006u, 0x00000048u, 0x00000038u, 0x000500bau, 0x00000009u,
+    0x0000004au, 0x00000048u, 0x00000049u, 0x0004003du, 0x00000006u, 0x0000004bu, 0x00000038u, 0x000500bcu,
+    0x00000009u, 0x0000004du, 0x0000004bu, 0x0000004cu, 0x000500a7u, 0x00000009u, 0x0000004eu, 0x0000004au,
+    0x0000004du, 0x0003003eu, 0x00000047u, 0x0000004eu, 0x0003003eu, 0x0000004fu, 0x00000050u, 0x0004003du,
+    0x00000009u, 0x00000051u, 0x00000047u, 0x000300f7u, 0x00000053u, 0x00000000u, 0x000400fau, 0x00000051u,
+    0x00000052u, 0x00000053u, 0x000200f8u, 0x00000052u, 0x0004003du, 0x0000001du, 0x00000055u, 0x0000001fu,
+    0x0004006fu, 0x00000007u, 0x00000056u, 0x00000055u, 0x00050081u, 0x00000007u, 0x00000059u, 0x00000056u,
+    0x00000058u, 0x00050041u, 0x0000005bu, 0x0000005cu, 0x0000002du, 0x0000005au, 0x0004003du, 0x00000007u,
+    0x0000005du, 0x0000005cu, 0x00050083u, 0x00000007u, 0x0000005eu, 0x00000059u, 0x0000005du, 0x0003003eu,
+    0x00000054u, 0x0000005eu, 0x0004003du, 0x00000007u, 0x00000060u, 0x00000054u, 0x00050041u, 0x0000002fu,
+    0x00000061u, 0x0000002du, 0x0000002eu, 0x0004003du, 0x0000001du, 0x00000062u, 0x00000061u, 0x0004006fu,
+    0x00000007u, 0x00000063u, 0x00000062u, 0x00050088u, 0x00000007u, 0x00000064u, 0x00000060u, 0x00000063u,
+    0x0003003eu, 0x0000005fu, 0x00000064u, 0x00050041u, 0x00000067u, 0x00000068u, 0x0000002du, 0x00000042u,
+    0x0004003du, 0x0000002au, 0x00000069u, 0x00000068u, 0x00050041u, 0x00000037u, 0x0000006au, 0x0000005fu,
+    0x00000044u, 0x0004003du, 0x00000006u, 0x0000006bu, 0x0000006au, 0x00050085u, 0x00000006u, 0x0000006du,
+    0x0000006bu, 0x0000006cu, 0x00050083u, 0x00000006u, 0x0000006eu, 0x0000006du, 0x0000004cu, 0x00050041u,
+    0x00000037u, 0x00000070u, 0x0000005fu, 0x0000006fu, 0x0004003du, 0x00000006u, 0x00000071u, 0x00000070u,
+    0x00050085u, 0x00000006u, 0x00000072u, 0x00000071u, 0x0000006cu, 0x00050083u, 0x00000006u, 0x00000073u,
+    0x0000004cu, 0x00000072u, 0x0004003du, 0x00000006u, 0x00000074u, 0x00000038u, 0x00070050u, 0x00000029u,
+    0x00000075u, 0x0000006eu, 0x00000073u, 0x00000074u, 0x0000004cu, 0x00050091u, 0x00000029u, 0x00000076u,
+    0x00000069u, 0x00000075u, 0x0003003eu, 0x00000066u, 0x00000076u, 0x00050041u, 0x00000037u, 0x00000078u,
+    0x00000066u, 0x00000077u, 0x0004003du, 0x00000006u, 0x00000079u, 0x00000078u, 0x000500bau, 0x00000009u,
+    0x0000007bu, 0x00000079u, 0x0000007au, 0x000300f7u, 0x0000007du, 0x00000000u, 0x000400fau, 0x0000007bu,
+    0x0000007cu, 0x0000007du, 0x000200f8u, 0x0000007cu, 0x00050041u, 0x00000037u, 0x0000007eu, 0x00000066u,
+    0x00000077u, 0x0004003du, 0x00000006u, 0x0000007fu, 0x0000007eu, 0x0004009cu, 0x00000009u, 0x00000080u,
+    0x0000007fu, 0x000400a8u, 0x00000009u, 0x00000081u, 0x00000080u, 0x000200f9u, 0x0000007du, 0x000200f8u,
+    0x0000007du, 0x000700f5u, 0x00000009u, 0x00000082u, 0x0000007bu, 0x00000052u, 0x00000081u, 0x0000007cu,
+    0x000300f7u, 0x00000084u, 0x00000000u, 0x000400fau, 0x00000082u, 0x00000083u, 0x00000084u, 0x000200f8u,
+    0x00000083u, 0x00050041u, 0x00000037u, 0x00000085u, 0x00000066u, 0x00000077u, 0x0004003du, 0x00000006u,
+    0x00000086u, 0x00000085u, 0x0004009du, 0x00000009u, 0x00000087u, 0x00000086u, 0x000400a8u, 0x00000009u,
+    0x00000088u, 0x00000087u, 0x000200f9u, 0x00000084u, 0x000200f8u, 0x00000084u, 0x000700f5u, 0x00000009u,
+    0x00000089u, 0x00000082u, 0x0000007du, 0x00000088u, 0x00000083u, 0x000300f7u, 0x0000008bu, 0x00000000u,
+    0x000400fau, 0x00000089u, 0x0000008au, 0x0000008bu, 0x000200f8u, 0x0000008au, 0x00050041u, 0x00000037u,
+    0x0000008du, 0x00000066u, 0x00000044u, 0x0004003du, 0x00000006u, 0x0000008eu, 0x0000008du, 0x00050041u,
+    0x00000037u, 0x0000008fu, 0x00000066u, 0x00000077u, 0x0004003du, 0x00000006u, 0x00000090u, 0x0000008fu,
+    0x00050088u, 0x00000006u, 0x00000091u, 0x0000008eu, 0x00000090u, 0x00050085u, 0x00000006u, 0x00000092u,
+    0x00000091u, 0x00000057u, 0x00050081u, 0x00000006u, 0x00000093u, 0x00000092u, 0x00000057u, 0x00050041u,
+    0x00000037u, 0x00000094u, 0x00000066u, 0x0000006fu, 0x0004003du, 0x00000006u, 0x00000095u, 0x00000094u,
+    0x00050041u, 0x00000037u, 0x00000096u, 0x00000066u, 0x00000077u, 0x0004003du, 0x00000006u, 0x00000097u,
+    0x00000096u, 0x00050088u, 0x00000006u, 0x00000098u, 0x00000095u, 0x00000097u, 0x00050085u, 0x00000006u,
+    0x00000099u, 0x00000098u, 0x00000057u, 0x00050083u, 0x00000006u, 0x0000009au, 0x00000057u, 0x00000099u,
+    0x00050050u, 0x00000007u, 0x0000009bu, 0x00000093u, 0x0000009au, 0x00050041u, 0x0000002fu, 0x0000009cu,
+    0x0000002du, 0x0000002eu, 0x0004003du, 0x0000001du, 0x0000009du, 0x0000009cu, 0x0004006fu, 0x00000007u,
+    0x0000009eu, 0x0000009du, 0x00050085u, 0x00000007u, 0x0000009fu, 0x0000009bu, 0x0000009eu, 0x0003003eu,
+    0x0000008cu, 0x0000009fu, 0x0004003du, 0x00000007u, 0x000000a1u, 0x0000008cu, 0x0004003du, 0x00000007u,
+    0x000000a2u, 0x00000054u, 0x00050083u, 0x00000007u, 0x000000a3u, 0x000000a1u, 0x000000a2u, 0x0003003eu,
+    0x000000a0u, 0x000000a3u, 0x0004003du, 0x00000007u, 0x000000a5u, 0x000000a0u, 0x0003003eu, 0x000000a4u,
+    0x000000a5u, 0x00050039u, 0x00000009u, 0x000000a6u, 0x0000000cu, 0x000000a4u, 0x000300f7u, 0x000000a8u,
+    0x00000000u, 0x000400fau, 0x000000a6u, 0x000000a7u, 0x000000a8u, 0x000200f8u, 0x000000a7u, 0x0004003du,
+    0x00000007u, 0x000000a9u, 0x000000a0u, 0x0006000cu, 0x00000007u, 0x000000aau, 0x00000001u, 0x00000004u,
+    0x000000a9u, 0x000500bcu, 0x0000000fu, 0x000000adu, 0x000000aau, 0x000000acu, 0x0004009bu, 0x00000009u,
+    0x000000aeu, 0x000000adu, 0x000200f9u, 0x000000a8u, 0x000200f8u, 0x000000a8u, 0x000700f5u, 0x00000009u,
+    0x000000afu, 0x000000a6u, 0x0000008au, 0x000000aeu, 0x000000a7u, 0x000300f7u, 0x000000b1u, 0x00000000u,
+    0x000400fau, 0x000000afu, 0x000000b0u, 0x000000b1u, 0x000200f8u, 0x000000b0u, 0x0004003du, 0x00000007u,
+    0x000000b2u, 0x000000a0u, 0x0003003eu, 0x0000004fu, 0x000000b2u, 0x000200f9u, 0x000000b1u, 0x000200f8u,
+    0x000000b1u, 0x000200f9u, 0x0000008bu, 0x000200f8u, 0x0000008bu, 0x000200f9u, 0x00000053u, 0x000200f8u,
+    0x00000053u, 0x0004003du, 0x000000b3u, 0x000000b6u, 0x000000b5u, 0x0004003du, 0x0000001du, 0x000000b7u,
+    0x0000001fu, 0x0004003du, 0x00000009u, 0x000000b8u, 0x00000047u, 0x0004003du, 0x00000006u, 0x000000b9u,
+    0x00000038u, 0x000600a9u, 0x00000006u, 0x000000bau, 0x000000b8u, 0x000000b9u, 0x00000049u, 0x00070050u,
+    0x00000029u, 0x000000bbu, 0x000000bau, 0x000000bau, 0x000000bau, 0x000000bau, 0x00040063u, 0x000000b6u,
+    0x000000b7u, 0x000000bbu, 0x0004003du, 0x000000bcu, 0x000000bfu, 0x000000beu, 0x0004003du, 0x0000001du,
+    0x000000c0u, 0x0000001fu, 0x0004003du, 0x00000007u, 0x000000c1u, 0x0000004fu, 0x00050051u, 0x00000006u,
+    0x000000c2u, 0x000000c1u, 0x00000000u, 0x00050051u, 0x00000006u, 0x000000c3u, 0x000000c1u, 0x00000001u,
+    0x00070050u, 0x00000029u, 0x000000c4u, 0x000000c2u, 0x000000c3u, 0x00000049u, 0x00000049u, 0x00040063u,
+    0x000000bfu, 0x000000c0u, 0x000000c4u, 0x000100fdu, 0x00010038u, 0x00050036u, 0x00000009u, 0x0000000cu,
+    0x00000000u, 0x0000000au, 0x00030037u, 0x00000008u, 0x0000000bu, 0x000200f8u, 0x0000000du, 0x0004003du,
+    0x00000007u, 0x0000000eu, 0x0000000bu, 0x0004009cu, 0x0000000fu, 0x00000010u, 0x0000000eu, 0x0004009au,
+    0x00000009u, 0x00000011u, 0x00000010u, 0x000400a8u, 0x00000009u, 0x00000012u, 0x00000011u, 0x000300f7u,
+    0x00000014u, 0x00000000u, 0x000400fau, 0x00000012u, 0x00000013u, 0x00000014u, 0x000200f8u, 0x00000013u,
+    0x0004003du, 0x00000007u, 0x00000015u, 0x0000000bu, 0x0004009du, 0x0000000fu, 0x00000016u, 0x00000015u,
+    0x0004009au, 0x00000009u, 0x00000017u, 0x00000016u, 0x000400a8u, 0x00000009u, 0x00000018u, 0x00000017u,
+    0x000200f9u, 0x00000014u, 0x000200f8u, 0x00000014u, 0x000700f5u, 0x00000009u, 0x00000019u, 0x00000012u,
+    0x0000000du, 0x00000018u, 0x00000013u, 0x000200feu, 0x00000019u, 0x00010038u,
+};
diff --git a/runtime/gfx/vk/exec/vk_temporal_probe.c b/runtime/gfx/vk/exec/vk_temporal_probe.c
new file mode 100644
index 0000000..03e2405
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_probe.c
@@ -0,0 +1,94 @@
+// Opt-in identification of the two known Orbitals 1.0.5 enlargement passes. This traces a candidate, not an upscaler.
+#include "vk_temporal_probe.h"
+#include "vk_temporal_refid.h"
+#include "vk_draw_internal.h"
+#include "cfg.h"
+#include "host.h"
+#include "platform/platform.h"
+#include <string.h>
+#include <stdlib.h>
+#define MEMO_N 1024
+static _Thread_local struct {
+    uint64_t serial;
+    int pass;
+} memo[MEMO_N];
+static volatile int32_t log_count;
+int vk_temporal_probe_enabled(void) {
+    static int enabled = -1;
+    int v = __atomic_load_n(&enabled, __ATOMIC_ACQUIRE);
+    if (v < 0) {
+        const char *e = cfg_get("ORBITALS_TEMPORAL_TRACE");
+        v = e && !strcmp(e, "1");
+        __atomic_store_n(&enabled, v, __ATOMIC_RELEASE);
+    }
+    return v;
+}
+static int guarded_read(void *ctx, uintptr_t address, void *dst, size_t bytes) {
+    (void)ctx;
+    return plat_mem_read((uint64_t)address, dst, bytes);
+}
+static uint64_t stage_ref(const prog_t *p, int stage) {
+    const uint8_t *ctl, *code;
+    uint32_t len;
+    uint64_t id = 0;
+    if (!find_stage(p, stage, &ctl, &code, &len))
+        return 0;
+    temporal_reference_id(guarded_read, rt_sha256, NULL, (uintptr_t)ctl, (uintptr_t)code, &id);
+    return id;
+}
+int vk_temporal_pass_id(const prog_t *p) {
+    uint64_t serial = p->serial;
+    unsigned at = (unsigned)((serial * 0x9E3779B97F4A7C15ull) >> (64 - 10));
+    if (serial && memo[at].serial == serial)
+        return memo[at].pass;
+    // Cheap vertex filter: the published pipeline census uses the same fullscreen vertex program for both stages.
+    uint64_t vs = stage_ref(p, NVN_STAGE_VS), fs = vs == UINT64_C(0x1375871dacf06957) ? stage_ref(p, NVN_STAGE_FS) : 0;
+    int pass = temporal_reference_pass(vs, fs);
+    if (serial) {
+        memo[at].serial = serial;
+        memo[at].pass = pass;
+    }
+    return pass;
+}
+void vk_temporal_probe_draw(VkExec *ex, const GfxShader *vs, const GfxShader *fs) {
+    if (!vs || !fs || !ex->prog)
+        return;
+    int pass = vk_temporal_pass_id(ex->prog);
+    if (!pass || plat_inc32(&log_count) > 256)
+        return;
+    const uint8_t *id = gfx_shader_input_id(fs);
+    const GfxShaderRes *res;
+    int count = gfx_shader_resources(fs, GFX_RES_TEX, &res);
+    uint32_t sw = 0, sh = 0, fmt = 0, samples = 0;
+    int slot = -1;
+    if (count == 1 && res[0].count == 1 && !res[0].separate && res[0].type == 3) {
+        uint64_t h = image_res_handle(ex, NVN_STAGE_FS, res, 0, 0);
+        if (h)
+            slot = (int)(h & 0xfffff);
+        if (slot >= 0) {
+            vk_texture_lock();
+            // Observe only a texture already checked by the real descriptor binding, never force a new upload just to
+            // trace.
+            if (vk_texture_checked(slot, vk_texture_epoch())) {
+                const VkTexImage *img = vk_texture_by_id_locked(slot, NULL, NULL);
+                if (img) {
+                    sw = img->width;
+                    sh = img->height;
+                    fmt = (uint32_t)img->format;
+                    samples = img->samples;
+                }
+            }
+            vk_texture_unlock();
+        }
+    }
+    unsigned candidates = 0;
+    for (int u = 0; u < 18; u++)
+        if (ex->ubo[NVN_STAGE_VS][u].size == 6048 && ex->ubo[NVN_STAGE_VS][u].addr)
+            candidates++;
+    rt_log("temporal: stage %d f%llu fence %llu key %02x%02x%02x%02x%02x%02x%02x%02x texture-slot %d tex-count %d "
+           "source %ux%u fmt %u samples %u target %ux%u fmt %u vp %.0f %.0f %.0f %.0f depth %ux%u camera-ubo %u",
+           pass, (unsigned long long)vk_exec_presented, (unsigned long long)ex->fence, id[0], id[1], id[2], id[3],
+           id[4], id[5], id[6], id[7], slot, count, sw, sh, fmt, samples, ex->color[0].width, ex->color[0].height,
+           (unsigned)ex->color[0].format, ex->vp[0][0], ex->vp[0][1], ex->vp[0][2], ex->vp[0][3], ex->depth.width,
+           ex->depth.height, candidates);
+}
diff --git a/runtime/gfx/vk/exec/vk_temporal_probe.h b/runtime/gfx/vk/exec/vk_temporal_probe.h
new file mode 100644
index 0000000..6061101
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_probe.h
@@ -0,0 +1,6 @@
+#pragma once
+#include "vk_exec.h"
+// Only records metadata; never replaces a draw, invokes the vendor upscaler, or changes the default replay mode.
+int vk_temporal_probe_enabled(void);
+int vk_temporal_pass_id(const prog_t *p);
+void vk_temporal_probe_draw(VkExec *ex, const GfxShader *vs, const GfxShader *fs);
diff --git a/runtime/gfx/vk/exec/vk_temporal_refid.c b/runtime/gfx/vk/exec/vk_temporal_refid.c
new file mode 100644
index 0000000..e78eef5
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_refid.c
@@ -0,0 +1,49 @@
+#include "vk_temporal_refid.h"
+#include <stdlib.h>
+#include <string.h>
+#define CONTROL_PREFIX 0x48u
+#define CODE_LIMIT (1u << 24)
+static uint32_t le32(const uint8_t *p) {
+    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
+}
+int temporal_reference_id(TemporalRead read, TemporalHash hash, void *ctx, uintptr_t control, uintptr_t code,
+                          uint64_t *id) {
+    if (!id)
+        return 0;
+    *id = 0;
+    if (!read || !hash || !control || !code || control > UINTPTR_MAX - CONTROL_PREFIX)
+        return 0;
+    uint8_t header[CONTROL_PREFIX], digest[32];
+    if (!read(ctx, control, header, sizeof header))
+        return 0;
+    // Orbitals' NVN2 control marker; fail closed for other control layouts.
+    if (le32(header) != 0x98761234u || le32(header + 4) != 0xc9u)
+        return 0;
+    uint32_t bytes = le32(header + 0x44);
+    if (!bytes || bytes >= CODE_LIMIT || code > UINTPTR_MAX - bytes)
+        return 0;
+    // The alternate census key omits allocator/control-length bookkeeping at +0x30 and retains raw code padding.
+    memset(header + 0x30, 0, 4);
+    uint8_t *joined = malloc(sizeof header + bytes);
+    if (!joined)
+        return 0;
+    memcpy(joined, header, sizeof header);
+    if (!read(ctx, code, joined + sizeof header, bytes)) {
+        free(joined);
+        return 0;
+    }
+    hash(joined, sizeof header + bytes, digest);
+    free(joined);
+    for (int i = 0; i < 8; i++)
+        *id = (*id << 8) | digest[i];
+    return 1;
+}
+int temporal_reference_pass(uint64_t vertex, uint64_t fragment) {
+    if (vertex != UINT64_C(0x1375871dacf06957))
+        return 0;
+    if (fragment == UINT64_C(0x2f85c99f9ad2ed4d))
+        return 1;
+    if (fragment == UINT64_C(0x4c0eb1fff8a74f4e))
+        return 2;
+    return 0;
+}
diff --git a/runtime/gfx/vk/exec/vk_temporal_refid.h b/runtime/gfx/vk/exec/vk_temporal_refid.h
new file mode 100644
index 0000000..3ac51b8
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_refid.h
@@ -0,0 +1,11 @@
+#pragma once
+#include <stddef.h>
+#include <stdint.h>
+// Compatibility identifiers for the published Liftoff 1.0.5 pipeline census.
+// This is an independent identity calculation, not Orbitals Together's prepared shader cache key.
+// A caller must supply complete, safely readable spans and must not infer the raw key from a trimmed key.
+typedef int (*TemporalRead)(void *ctx, uintptr_t address, void *dst, size_t bytes);
+typedef void (*TemporalHash)(const void *bytes, size_t size, uint8_t digest[32]);
+int temporal_reference_id(TemporalRead read, TemporalHash hash, void *ctx, uintptr_t control, uintptr_t code,
+                          uint64_t *id);
+int temporal_reference_pass(uint64_t vertex, uint64_t fragment);
diff --git a/runtime/gfx/vk/exec/vk_temporal_win.c b/runtime/gfx/vk/exec/vk_temporal_win.c
new file mode 100644
index 0000000..23dff2f
--- /dev/null
+++ b/runtime/gfx/vk/exec/vk_temporal_win.c
@@ -0,0 +1,723 @@
+// Experimental FSR 3.1 (serial replay only). Original draws always run. Private GPU resources are used for every vendor
+// dispatch; only a successful dispatch is blitted over its verified view before the game's HUD. No default-path change.
+#include "vk_temporal.h"
+#include "vk_temporal_bridge.h"
+#include "vk_temporal_math.h"
+#include "vk_temporal_probe.h"
+#include "vk_temporal_motion_spv.h"
+#include "vk_draw_internal.h"
+#include "cfg.h"
+#include "host.h"
+#include "platform/platform.h"
+#include <windows.h>
+#include <stdio.h>
+#include <stdlib.h>
+#include <string.h>
+#include <math.h>
+
+typedef struct {
+    VkImage image;
+    VmaAllocation alloc;
+    VkImageView view;
+    VkImageLayout layout;
+    VkFormat fmt;
+    uint32_t w, h;
+    uint64_t fence;
+} Ti;
+typedef struct {
+    TemporalCamera cur, prev;
+    float near_plane, far_plane, fov, jitter[2];
+    int infinite, valid, bad;
+    uint64_t pass;
+    VkImage depth_image;
+    TemporalRect viewport;
+    int captures;
+    uint64_t captured_frame, depth_fence, last_render_ns;
+    Ti depth, motion, color, out;
+} Eye;
+typedef struct {
+    Ti atlas;
+    VkImage intermediate;
+    uint64_t addr, frame, seq;
+    uint32_t iw, ih;
+    VkFormat ifmt;
+    int valid;
+} First;
+typedef struct {
+    int pass;
+    VkTexImage source;
+    int good;
+    uint64_t epoch, token;
+    int slot;
+} Pending;
+static struct {
+    int state;
+    void *dll;
+    FsrBridge bridge;
+    VkDescriptorSetLayout dsl;
+    VkPipelineLayout layout;
+    VkPipeline compute;
+    PFN_vkCmdPushDescriptorSetKHR push;
+    Eye eye[2];
+    First first[2];
+    Pending pending;
+    uint64_t frame, seq, success[2];
+    float j[2];
+    unsigned log_count;
+} T;
+static void say(const char *s) {
+    if (T.log_count++ < 48)
+        rt_log("temporal: %s", s);
+}
+static int hdr_on(void) {
+    uint16_t peak, white;
+    return gfx_hdr_output(&peak, &white);
+}
+static uint64_t frame_now(void) { return __atomic_load_n(&gfx_counters.frames, __ATOMIC_RELAXED) + 1; }
+int vk_temporal_active(void) { return T.state == 1; }
+static int checksummed(const char *path, const char *expected) {
+    uint64_t n;
+    uint8_t *data = plat_file_read(path, &n), digest[32];
+    if (!data || !n || n > 64u * 1024u * 1024u) {
+        free(data);
+        return 0;
+    }
+    rt_sha256(data, n, digest);
+    free(data);
+    static const char hex[] = "0123456789abcdef";
+    char actual[65];
+    for (int i = 0; i < 32; i++)
+        actual[2 * i] = hex[digest[i] >> 4], actual[2 * i + 1] = hex[digest[i] & 15];
+    actual[64] = 0;
+    return !strcmp(actual, expected);
+}
+static int supported(VkCtx *c, VkFormat format, VkFormatFeatureFlags flags) {
+    VkFormatProperties p;
+    vkGetPhysicalDeviceFormatProperties(c->phys, format, &p);
+    return (p.optimalTilingFeatures & flags) == flags;
+}
+static int init_pipeline(VkCtx *c) {
+    T.push = (PFN_vkCmdPushDescriptorSetKHR)vkGetDeviceProcAddr(c->device, "vkCmdPushDescriptorSetKHR");
+    if (!T.push)
+        return 0;
+    VkDescriptorSetLayoutBinding b[3];
+    for (int i = 0; i < 3; i++)
+        b[i] = (VkDescriptorSetLayoutBinding){(uint32_t)i,
+                                              i ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
+                                              1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
+    VkDescriptorSetLayoutCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
+                                          .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
+                                          .bindingCount = 3,
+                                          .pBindings = b};
+    VkPushConstantRange pc = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 88};
+    VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
+                                     .setLayoutCount = 1,
+                                     .pSetLayouts = &T.dsl,
+                                     .pushConstantRangeCount = 1,
+                                     .pPushConstantRanges = &pc};
+    if (vkCreateDescriptorSetLayout(c->device, &di, NULL, &T.dsl) != VK_SUCCESS ||
+        vkCreatePipelineLayout(c->device, &li, NULL, &T.layout) != VK_SUCCESS)
+        return 0;
+    VkShaderModule m;
+    VkShaderModuleCreateInfo mi = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
+                                   .codeSize = sizeof temporal_motion_spv,
+                                   .pCode = temporal_motion_spv};
+    if (vkCreateShaderModule(c->device, &mi, NULL, &m) != VK_SUCCESS)
+        return 0;
+    VkComputePipelineCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
+                                      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
+                                                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
+                                                .module = m,
+                                                .pName = "main"},
+                                      .layout = T.layout};
+    VkResult r = vkCreateComputePipelines(c->device, VK_NULL_HANDLE, 1, &ci, NULL, &T.compute);
+    vkDestroyShaderModule(c->device, m, NULL);
+    return r == VK_SUCCESS;
+}
+void vk_temporal_begin(void) {
+    if (T.state == 0) {
+        const char *v = cfg_get("ORBITALS_TEMPORAL_FSR");
+        T.state = -1;
+        if (!v || strcmp(v, "1"))
+            return;
+        VkCtx *c = vk_ctx();
+        if (!c || hdr_on()) {
+            say("FSR 3.1 needs SDR Vulkan");
+            return;
+        }
+        if (!supported(c, VK_FORMAT_R32_SFLOAT,
+                       VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) ||
+            !supported(c, VK_FORMAT_R16G16_SFLOAT,
+                       VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) ||
+            !supported(c, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) ||
+            !supported(c, VK_FORMAT_R8G8B8A8_UNORM,
+                       VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT | VK_FORMAT_FEATURE_BLIT_SRC_BIT)) {
+            say("FSR 3.1 required image formats unavailable");
+            return;
+        }
+        char dir[2048], loader[2300], provider[2300];
+        if (!plat_exe_path(dir, sizeof dir))
+            return;
+        char *slash = plat_last_sep(dir);
+        if (!slash)
+            return;
+        *slash = 0;
+        snprintf(loader, sizeof loader, "%s/fsr3/amd_fidelityfx_loader_vk.dll", dir);
+        snprintf(provider, sizeof provider, "%s/fsr3/amd_fidelityfx_upscaler_vk.dll", dir);
+        if (!checksummed(loader, "38a56a01fb3565c0757d9f5c1e4e69de4b65e5f2e5769b323b200dc1f142bab9") ||
+            !checksummed(provider, "4a7e895af6e0b615d40a84d59eb8c2b1054ad91cdd0c739567940270d51bdab7")) {
+            say("optional signed FSR DLLs absent or checksum mismatch; stock image kept");
+            return;
+        }
+        wchar_t wide[2300];
+        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, loader, -1, wide, 2300))
+            return;
+        for (wchar_t *p = wide; *p; p++)
+            if (*p == L'/')
+                *p = L'\\';
+        FsrApi api;
+        VkDeviceContext dc = {c->device, c->phys, vkGetDeviceProcAddr};
+        if (!fsr_bridge_load_windows(wide, &api, &T.dll) || !fsr_bridge_init(&T.bridge, api, dc) || !init_pipeline(c)) {
+            say("FSR 3.1 provider or motion pipeline unavailable; stock image kept");
+            return;
+        }
+        T.state = 1;
+        rt_log("temporal: FSR 3.1 experimental; serial recording, no frame-generation changes, provider checked");
+    }
+    if (T.state != 1)
+        return;
+    vk_usnap_host_wanted = 1;
+    uint64_t f = frame_now();
+    if (T.frame != f) {
+        T.frame = f;
+        for (int e = 0; e < 2; e++) {
+            T.eye[e].bad = 0;
+            T.eye[e].captures = 0;
+            T.first[e].valid = 0;
+        }
+        T.pending = (Pending){0};
+    }
+}
+static void jset(VkExec *ex, float x, float y) {
+    if (T.j[0] != x || T.j[1] != y) {
+        T.j[0] = x;
+        T.j[1] = y;
+        ex->dirty |= VK_EXEC_DIRTY_VIEWPORT;
+    }
+}
+void vk_temporal_viewport(VkViewport *v) {
+    if (T.state == 1) {
+        v->x += T.j[0];
+        v->y += T.j[1];
+    }
+}
+static float halton(uint64_t f, unsigned b) {
+    double s = 1.0, r = 0;
+    unsigned i = (unsigned)(f % 32) + 1;
+    while (i) {
+        s /= b;
+        r += (i % b) * s;
+        i /= b;
+    }
+    return (float)(r - .5);
+}
+static int rect_of(VkExec *ex, TemporalRect *r) {
+    if (!ex->has_vp)
+        return 0;
+    for (int i = 0; i < 4; i++) {
+        float v = ex->vp[0][i];
+        if (!isfinite(v) || v < 0 || v > 8192 || fabsf(v - roundf(v)) > .01f)
+            return 0;
+    }
+    *r = (TemporalRect){(uint32_t)roundf(ex->vp[0][0]), (uint32_t)roundf(ex->vp[0][1]), (uint32_t)roundf(ex->vp[0][2]),
+                        (uint32_t)roundf(ex->vp[0][3])};
+    return r->w && r->h;
+}
+static int depth_eye(VkExec *ex, TemporalRect *r) {
+    if (!ex->depth.image || !ex->depth.img || !ex->depth.tex || ex->depth.level || ex->depth.base_layer ||
+        ex->depth.layers != 1 || ex->depth.samples != 1 || ex->depth.is3d ||
+        !(ex->depth.aspect & VK_IMAGE_ASPECT_DEPTH_BIT) || !rect_of(ex, r) || r->y || r->w < 128 || r->h < 128 ||
+        r->w > ex->depth.width / 2 || r->h > ex->depth.height || r->x > ex->depth.width - r->w ||
+        (r->x != 0 && r->x != r->w))
+        return -1;
+    // First version targets the console's ordinary 16:9 horizontal split, excluding shadow maps and split animations.
+    if (abs((int)r->w * 9 - (int)r->h * 8) > 16)
+        return -1;
+    return r->x != 0;
+}
+static int read_camera(VkExec *ex, const GfxShader *vs, TemporalCamera *cam, float *zn, float *zf, float *fov,
+                       int *infinite) {
+    const GfxShaderRes *res;
+    int n = gfx_shader_resources(vs, GFX_RES_UBO, &res);
+    uint64_t align = vk_ctx()->props.limits.minUniformBufferOffsetAlignment;
+    if (!align)
+        align = 1;
+    for (int k = 0; k < n; k++) {
+        int s = res[k].slot - 3;
+        if (s < 0 || s >= 18)
+            continue;
+        const p_bind_buf *b = &ex->ubo[NVN_STAGE_VS][s];
+        if (!b->addr || b->size != 6048 || b->addr > UINT64_MAX - 6048)
+            continue;
+        const uint8_t *data = vk_usnap_peek(b->addr, 6048, align);
+        if (!data)
+            continue;
+        float proj[16];
+        memcpy(cam->matrix, data, 64);
+        memcpy(proj, data + 448, 64);
+        memcpy(cam->origin, data + 944, 12);
+        cam->projection_y = fabsf(proj[5]);
+        cam->frame = T.frame;
+        int ok = isfinite(cam->projection_y) && cam->projection_y > .1f && cam->projection_y < 20 &&
+                 isfinite(proj[10]) && isfinite(proj[14]) && fabsf(proj[11] - 1) < .01f && fabsf(proj[15]) < .01f &&
+                 proj[10] <= 0 && proj[14] > 0;
+        for (int i = 0; i < 16; i++)
+            if (!isfinite(cam->matrix[i]))
+                ok = 0;
+        for (int i = 0; i < 3; i++)
+            if (!isfinite(cam->origin[i]))
+                ok = 0;
+        if (!ok)
+            continue;
+        *zn = proj[14] / (1 - proj[10]);
+        *infinite = fabsf(proj[10]) < 1e-8f;
+        *zf = *infinite ? 1e10f : -proj[14] / proj[10];
+        *fov = 2 * atanf(1 / cam->projection_y);
+        if (!isfinite(*zn) || !isfinite(*zf) || *zn <= 0 || *zf <= *zn)
+            continue;
+        return 1;
+    }
+    return 0;
+}
+void vk_temporal_before_draw(VkExec *ex, const GfxShader *vs, const GfxShader *fs, int mesh) {
+    if (T.state != 1)
+        return;
+    T.seq++;
+    T.pending = (Pending){0};
+    if (mesh || !vs || !fs || hdr_on() || vk_dump_armed) {
+        jset(ex, 0, 0);
+        return;
+    }
+    TemporalRect r;
+    int e = ex->pipe.ds.dt ? depth_eye(ex, &r) : -1;
+    if (e >= 0 && !T.bridge.eye[e].disabled) {
+        Eye *x = &T.eye[e];
+        TemporalCamera c;
+        float zn, zf, fov;
+        int infinite;
+        if (read_camera(ex, vs, &c, &zn, &zf, &fov, &infinite)) {
+            if (x->cur.frame != T.frame) {
+                x->prev = x->cur;
+                x->cur = c;
+                x->valid = 1;
+                x->bad = 0;
+                x->viewport = r;
+                x->depth_image = ex->depth.image;
+                x->near_plane = zn;
+                x->far_plane = zf;
+                x->fov = fov;
+                x->infinite = infinite;
+                x->jitter[0] = halton(T.frame, 2);
+                x->jitter[1] = halton(T.frame, 3);
+            } else if (memcmp(x->cur.matrix, c.matrix, sizeof c.matrix) ||
+                       memcmp(x->cur.origin, c.origin, sizeof c.origin) || memcmp(&x->viewport, &r, sizeof r) ||
+                       x->depth_image != ex->depth.image)
+                x->bad = 1;
+        }
+        if (x->valid && !x->bad && x->cur.frame == T.frame && x->depth_image == ex->depth.image &&
+            !memcmp(&x->viewport, &r, sizeof r)) {
+            x->pass = ex->pass_serial;
+            jset(ex, x->jitter[0], x->jitter[1]);
+            return;
+        }
+    }
+    jset(ex, 0, 0);
+    if ((!ex->depth.image || !ex->pipe.ds.dt) && ex->pass_ncolor == 1 && ex->color[0].image)
+        T.pending.pass = vk_temporal_pass_id(ex->prog);
+}
+static void barrier(VkCommandBuffer cb, VkImage image, VkImageAspectFlags aspect, VkImageLayout old, VkImageLayout new,
+                    VkPipelineStageFlags2 dst, VkAccessFlags2 access) {
+    VkImageMemoryBarrier2 b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
+                               .srcStageMask = old == VK_IMAGE_LAYOUT_UNDEFINED ? VK_PIPELINE_STAGE_2_NONE
+                                                                                : VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
+                               .srcAccessMask = old == VK_IMAGE_LAYOUT_UNDEFINED
+                                                    ? 0
+                                                    : VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
+                               .dstStageMask = dst,
+                               .dstAccessMask = access,
+                               .oldLayout = old,
+                               .newLayout = new,
+                               .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
+                               .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
+                               .image = image,
+                               .subresourceRange = {aspect, 0, 1, 0, 1}};
+    VkDependencyInfo di = {
+        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &b};
+    vkCmdPipelineBarrier2(cb, &di);
+}
+static void transition(VkCommandBuffer cb, Ti *i, VkImageLayout next, VkPipelineStageFlags2 stage,
+                       VkAccessFlags2 access) {
+    barrier(cb, i->image, VK_IMAGE_ASPECT_COLOR_BIT, i->layout, next, stage, access);
+    i->layout = next;
+}
+static void destroy_img(VkCtx *c, Ti *i) {
+    if (i->view)
+        vkDestroyImageView(c->device, i->view, NULL);
+    if (i->image)
+        vmaDestroyImage(c->vma, i->image, i->alloc);
+    memset(i, 0, sizeof *i);
+}
+static int ensure(Ti *i, uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags use) {
+    if (!w || !h || w > 4096 || h > 2160)
+        return 0;
+    if (i->image && i->w == w && i->h == h && i->fmt == fmt)
+        return 1;
+    if (i->fence > vk_sync_fence_done())
+        return 0;
+    VkCtx *c = vk_ctx();
+    destroy_img(c, i);
+    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
+                            .imageType = VK_IMAGE_TYPE_2D,
+                            .format = fmt,
+                            .extent = {w, h, 1},
+                            .mipLevels = 1,
+                            .arrayLayers = 1,
+                            .samples = VK_SAMPLE_COUNT_1_BIT,
+                            .tiling = VK_IMAGE_TILING_OPTIMAL,
+                            .usage = use,
+                            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
+                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
+    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
+    if (vmaCreateImage(c->vma, &ci, &ai, &i->image, &i->alloc, NULL) != VK_SUCCESS) {
+        memset(i, 0, sizeof *i);
+        return 0;
+    }
+    i->w = w;
+    i->h = h;
+    i->fmt = fmt;
+    i->layout = VK_IMAGE_LAYOUT_UNDEFINED;
+    if (use & (VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT)) {
+        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
+                                    .image = i->image,
+                                    .viewType = VK_IMAGE_VIEW_TYPE_2D,
+                                    .format = fmt,
+                                    .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
+        if (vkCreateImageView(c->device, &vi, NULL, &i->view) != VK_SUCCESS) {
+            destroy_img(c, i);
+            return 0;
+        }
+    }
+    return 1;
+}
+static void free_view(void *arg) {
+    VkImageView v = (VkImageView)(uintptr_t)arg;
+    vkDestroyImageView(vk_ctx()->device, v, NULL);
+}
+void vk_temporal_depth_end(VkExec *ex) {
+    if (T.state != 1 || hdr_on() || vk_dump_armed || !ex->depth.image || !ex->depth.img || (ex->fbl_mask & 0x100))
+        return;
+    for (int e = 0; e < 2; e++) {
+        Eye *x = &T.eye[e];
+        if (T.bridge.eye[e].disabled || !x->valid || x->bad || x->cur.frame != T.frame || x->pass != ex->pass_serial ||
+            x->depth_image != ex->depth.image || x->captures >= 2)
+            continue;
+        if (T.bridge.eye[e].last_fence > vk_sync_fence_done())
+            continue;
+        if (!(ex->depth.img->usage & VK_IMAGE_USAGE_SAMPLED_BIT) ||
+            !supported(vk_ctx(), ex->depth.format, VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))
+            continue;
+        uint32_t w = x->viewport.w, h = x->viewport.h;
+        if (!ensure(&x->depth, w, h, VK_FORMAT_R32_SFLOAT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT) ||
+            !ensure(&x->motion, w, h, VK_FORMAT_R16G16_SFLOAT, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT))
+            continue;
+        VkImageView v;
+        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
+                                    .image = ex->depth.image,
+                                    .viewType = VK_IMAGE_VIEW_TYPE_2D,
+                                    .format = ex->depth.format,
+                                    .subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}};
+        if (vkCreateImageView(vk_ctx()->device, &vi, NULL, &v) != VK_SUCCESS)
+            continue;
+        vk_completion_add(ex->fence, free_view, (void *)(uintptr_t)v);
+        VkCommandBuffer cb = ex->cb;
+        barrier(cb, ex->depth.image, ex->depth.img->aspect, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
+                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
+        transition(cb, &x->depth, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
+                   VK_ACCESS_2_SHADER_WRITE_BIT);
+        transition(cb, &x->motion, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
+                   VK_ACCESS_2_SHADER_WRITE_BIT);
+        VkDescriptorImageInfo ii[3] = {{.imageView = v, .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
+                                       {.imageView = x->depth.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL},
+                                       {.imageView = x->motion.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL}};
+        VkWriteDescriptorSet wr[3];
+        for (int i = 0; i < 3; i++)
+            wr[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
+                                           .dstBinding = (uint32_t)i,
+                                           .descriptorCount = 1,
+                                           .descriptorType =
+                                               i ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
+                                           .pImageInfo = &ii[i]};
+        struct {
+            float m[16];
+            int32_t origin[2], extent[2];
+            float jitter[2];
+        } push = {0};
+        temporal_reproject(&x->cur, &x->prev, push.m);
+        push.origin[0] = x->viewport.x;
+        push.origin[1] = x->viewport.y;
+        push.extent[0] = w;
+        push.extent[1] = h;
+        memcpy(push.jitter, x->jitter, 8);
+        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, T.compute);
+        rec_push(T.push, cb, VK_PIPELINE_BIND_POINT_COMPUTE, T.layout, 0, 3, wr);
+        vkCmdPushConstants(cb, T.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof push, &push);
+        vkCmdDispatch(cb, (w + 7) / 8, (h + 7) / 8, 1);
+        transition(cb, &x->depth, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
+                   VK_ACCESS_2_SHADER_READ_BIT);
+        transition(cb, &x->motion, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
+                   VK_ACCESS_2_SHADER_READ_BIT);
+        barrier(cb, ex->depth.image, ex->depth.img->aspect, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
+                VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
+        if (!x->captured_frame)
+            rt_log("temporal: camera snapshot eye %d %ux%u depth fmt %u FOV %.3f", e, w, h, (unsigned)ex->depth.format,
+                   (double)x->fov);
+        x->captures++;
+        x->captured_frame = T.frame;
+        x->depth_fence = x->depth.fence = x->motion.fence = ex->fence;
+        ex->recorded++;
+        vk_exec_draw_forget();
+        ex->dirty |= VK_EXEC_DIRTY_ALL;
+    }
+}
+void vk_temporal_capture_binding(VkExec *ex, const GfxShader *fs) {
+    if (T.state != 1 || !T.pending.pass || !fs)
+        return;
+    const GfxShaderRes *r;
+    int n = gfx_shader_resources(fs, GFX_RES_TEX, &r);
+    if (n != 1 || r[0].count != 1 || r[0].separate || r[0].type != 3)
+        return;
+    uint64_t h = image_res_handle(ex, NVN_STAGE_FS, r, 0, 0);
+    if (!h)
+        return;
+    int slot = (int)(h & 0xfffff);
+    vk_texture_lock();
+    view_t v;
+    int hv = 0;
+    uint64_t token = vk_texture_slot_token(slot);
+    const VkTexImage *im = vk_texture_checked(slot, vk_texture_epoch()) ? vk_texture_by_id_locked(slot, &v, &hv) : NULL;
+    const uint8_t *sw = im ? ((hv && v.set_swizzle) ? v.swz : im->swz) : NULL;
+    if (im && token && !im->alpha_one && !im->chan[0] &&
+        sw[0] == NVN_TEXTURE_SWIZZLE_R && sw[1] == NVN_TEXTURE_SWIZZLE_G &&
+        sw[2] == NVN_TEXTURE_SWIZZLE_B && sw[3] == NVN_TEXTURE_SWIZZLE_A && im->type == VK_IMAGE_TYPE_2D && im->samples == 1 && im->layers == 1 && !im->drop &&
+        (im->aspect == VK_IMAGE_ASPECT_COLOR_BIT) &&
+        (!hv || (!v.base_level && !v.min_layer &&
+                 (!v.set_swizzle || (v.swz[0] == NVN_TEXTURE_SWIZZLE_R && v.swz[1] == NVN_TEXTURE_SWIZZLE_G &&
+                                     v.swz[2] == NVN_TEXTURE_SWIZZLE_B && v.swz[3] == NVN_TEXTURE_SWIZZLE_A)) &&
+                 (!v.set_layers || v.nlayers == 1)))) {
+        T.pending.source = *im;
+        T.pending.slot = slot;
+        T.pending.token = token;
+        T.pending.good = 1;
+    }
+    vk_texture_unlock();
+}
+static void image_copy(VkCommandBuffer cb, VkImage s, VkImage d, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
+    VkImageCopy c = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
+                     .srcOffset = {(int32_t)x, (int32_t)y, 0},
+                     .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
+                     .extent = {w, h, 1}};
+    vkCmdCopyImage(cb, s, VK_IMAGE_LAYOUT_GENERAL, d, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
+}
+static int target_ok(const VkExecTarget *t) {
+    return t->image && t->img && t->tex && t->samples == 1 && t->layers == 1 && !t->level && !t->base_layer &&
+           !t->is3d && !t->blocks && t->aspect == VK_IMAGE_ASPECT_COLOR_BIT;
+}
+static void first_pass(VkExec *ex) {
+    VkTexImage s = T.pending.source;
+    VkExecTarget dst = ex->color[0];
+    if (!target_ok(&dst) || s.image == dst.image || s.format != VK_FORMAT_R16G16B16A16_SFLOAT ||
+        !(s.usage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) || s.width < 256 || s.height < 128 || s.width > 4096 ||
+        s.height > 2160 || ex->fbl_mask)
+        return;
+    First *p = NULL;
+    for (int k = 0; k < 2; k++)
+        if (T.first[k].valid && T.first[k].intermediate == dst.image) {
+            say("ambiguous enlargement intermediate, stock kept");
+            T.first[k].valid = 0;
+            return;
+        }
+    for (int k = 0; k < 2; k++)
+        if (!T.first[k].valid) {
+            p = &T.first[k];
+            break;
+        }
+    if (!p || !ensure(&p->atlas, s.width, s.height, s.format,
+                      VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT))
+        return;
+    uint64_t dst_addr = dst.img->addr;
+    int reopen = 0;
+    VkCommandBuffer cb = vk_exec_inline_begin(&reopen);
+    if (!cb)
+        return;
+    barrier(cb, s.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
+            VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
+    transition(cb, &p->atlas, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
+               VK_ACCESS_2_TRANSFER_WRITE_BIT);
+    image_copy(cb, s.image, p->atlas.image, 0, 0, s.width, s.height);
+    transition(cb, &p->atlas, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
+    p->atlas.fence = ex->fence;
+    p->intermediate = dst.image;
+    p->addr = dst_addr;
+    p->iw = dst.width;
+    p->ih = dst.height;
+    p->ifmt = dst.format;
+    p->frame = T.frame;
+    p->seq = T.seq;
+    p->valid = 1;
+    vk_exec_inline_end(reopen);
+}
+static void second_pass(VkExec *ex) {
+    VkTexImage input = T.pending.source;
+    VkExecTarget dst = ex->color[0];
+    First *p = NULL;
+    for (int k = 0; k < 2; k++) {
+        First *r = &T.first[k];
+        if (r->valid && r->frame == T.frame && r->seq < T.seq && r->intermediate == input.image &&
+            r->addr == input.addr && r->iw == input.width && r->ih == input.height && r->ifmt == input.format) {
+            if (p) {
+                p->valid = r->valid = 0;
+                return;
+            }
+            p = r;
+        }
+    }
+    if (!p) {
+        say("no matching first enlargement; stock kept");
+        return;
+    }
+    p->valid = 0;
+    TemporalRect view, crop;
+    if (!target_ok(&dst) || ex->fbl_mask ||
+        (dst.format != VK_FORMAT_R8G8B8A8_UNORM && dst.format != VK_FORMAT_B8G8R8A8_UNORM) ||
+        dst.img->format != dst.format || !(dst.img->usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT) ||
+        !supported(vk_ctx(), dst.format, VK_FORMAT_FEATURE_BLIT_DST_BIT) || !rect_of(ex, &view) || view.y ||
+        view.h != dst.height || view.w * 2 != dst.width || (view.x && view.x != view.w) ||
+        !temporal_source_rect(dst.width, dst.height, view, p->atlas.w, p->atlas.h, &crop)) {
+        say("unsupported output view or format; stock kept");
+        return;
+    }
+    VkRect2D sc = vk_exec_scissor(ex);
+    if (sc.offset.x > (int32_t)view.x || sc.offset.y > (int32_t)view.y ||
+        (int64_t)sc.offset.x + sc.extent.width < (int64_t)view.x + view.w ||
+        (int64_t)sc.offset.y + sc.extent.height < (int64_t)view.y + view.h) {
+        say("partial scissor; stock kept");
+        return;
+    }
+    int e = view.x != 0;
+    Eye *x = &T.eye[e];
+    if (T.bridge.eye[e].disabled || x->bad || x->captured_frame != T.frame || x->cur.frame != T.frame || x->viewport.w != crop.w ||
+        x->viewport.h != crop.h || crop.w < 128 || crop.h < 128 || T.bridge.eye[e].last_fence > vk_sync_fence_done()) {
+        say("no current matching depth/camera or previous FSR fence pending; stock kept");
+        return;
+    }
+    if (!ensure(&x->color, crop.w, crop.h, VK_FORMAT_R16G16B16A16_SFLOAT,
+                VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT) ||
+        !ensure(&x->out, view.w, view.h, VK_FORMAT_R8G8B8A8_UNORM,
+                VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT))
+        return;
+    int reopen = 0;
+    VkCommandBuffer cb = vk_exec_inline_begin(&reopen);
+    if (!cb)
+        return;
+    transition(cb, &x->color, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
+               VK_ACCESS_2_TRANSFER_WRITE_BIT);
+    image_copy(cb, p->atlas.image, x->color.image, crop.x, crop.y, crop.w, crop.h);
+    transition(cb, &x->color, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
+               VK_ACCESS_2_SHADER_READ_BIT);
+    transition(cb, &x->out, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
+               VK_ACCESS_2_SHADER_WRITE_BIT);
+    uint64_t now = plat_now_ns();
+    float dt = x->last_render_ns ? (float)((now - x->last_render_ns) / 1e6) : 33.333f;
+    bool reset = dt <= 0 || dt > 200;
+    if (reset)
+        dt = 33.333f;
+    float m[16];
+    if (!temporal_reproject(&x->cur, &x->prev, m))
+        reset = true;
+#define INPUT(i) (FsrImage){(i).w, (i).h, (i).image, (i).fmt, (i).layout}
+    FsrInputs in = {.cb = cb,
+                    .color = INPUT(x->color),
+                    .depth = INPUT(x->depth),
+                    .motion = INPUT(x->motion),
+                    .output = INPUT(x->out),
+                    .frame = T.frame,
+                    .fence = ex->fence,
+                    .completed = vk_sync_fence_done(),
+                    .jitter = {x->jitter[0], x->jitter[1]},
+                    .dt_ms = dt,
+                    .near_plane = x->near_plane,
+                    .far_plane = x->far_plane,
+                    .fov_y = x->fov,
+                    .unit_meters = .01f,
+                    .reset = reset,
+                    .infinite_depth = x->infinite != 0};
+#undef INPUT
+    rec_drain(); /* Vendor calls vkCmd* directly; all queued wrapper commands must be recorded first. */
+    int result = fsr_bridge_record(&T.bridge, (unsigned)e, &in);
+    x->color.fence = x->out.fence = x->depth.fence = x->motion.fence = p->atlas.fence = ex->fence;
+    if (result == FSR_RECORDED) {
+        transition(cb, &x->out, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
+                   VK_ACCESS_2_TRANSFER_READ_BIT);
+        barrier(cb, dst.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
+                VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
+        VkImageBlit bl = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
+                          .srcOffsets = {{0, 0, 0}, {(int32_t)view.w, (int32_t)view.h, 1}},
+                          .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
+                          .dstOffsets = {{(int32_t)view.x, (int32_t)view.y, 0},
+                                         {(int32_t)(view.x + view.w), (int32_t)(view.y + view.h), 1}}};
+        vkCmdBlitImage(cb, x->out.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst.image, VK_IMAGE_LAYOUT_GENERAL, 1,
+                       &bl, VK_FILTER_NEAREST);
+        barrier(cb, dst.image, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
+                VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
+        vk_texture_gpu_written(dst.tex);
+        x->last_render_ns = now;
+        if (++T.success[e] <= 4 || !(T.success[e] % 300))
+            rt_log("temporal: FSR3.1 view %d %ux%u -> %ux%u, frame %llu, count %llu, reset %d", e, crop.w, crop.h,
+                   view.w, view.h, (unsigned long long)T.frame, (unsigned long long)T.success[e], reset);
+    } else
+        say("FSR provider did not produce output; original view kept");
+    vk_exec_draw_forget();
+    ex->dirty |= VK_EXEC_DIRTY_ALL;
+    vk_exec_inline_end(reopen);
+}
+void vk_temporal_after_draw(VkExec *ex) {
+    if (T.state != 1 || !T.pending.good)
+        return;
+    if (T.pending.token != vk_texture_slot_token(T.pending.slot))
+        return;
+    if (T.pending.pass == 1)
+        first_pass(ex);
+    else if (T.pending.pass == 2)
+        second_pass(ex);
+    T.pending = (Pending){0};
+}
+void vk_temporal_release(VkCtx *c) {
+    if (!c || !c->device)
+        return;
+    if (T.dll && fsr_bridge_destroy(&T.bridge, UINT64_MAX))
+        FreeLibrary(T.dll);
+    for (int i = 0; i < 2; i++) {
+        destroy_img(c, &T.eye[i].depth);
+        destroy_img(c, &T.eye[i].motion);
+        destroy_img(c, &T.eye[i].color);
+        destroy_img(c, &T.eye[i].out);
+        destroy_img(c, &T.first[i].atlas);
+    }
+    if (T.compute)
+        vkDestroyPipeline(c->device, T.compute, NULL);
+    if (T.layout)
+        vkDestroyPipelineLayout(c->device, T.layout, NULL);
+    if (T.dsl)
+        vkDestroyDescriptorSetLayout(c->device, T.dsl, NULL);
+    memset(&T, 0, sizeof T);
+}
diff --git a/runtime/shaders/README.md b/runtime/shaders/README.md
index 77b847c..65c2e1d 100644
--- a/runtime/shaders/README.md
+++ b/runtime/shaders/README.md
@@ -11,3 +11,5 @@ texel instead of 4), a BC1 encoder (`bc1_encode.comp`: half a byte per texel, fo
 totk-pc-recomp, MIT), and `probe_texel_read.comp` (`--probe-vkexec`'s texel copy part: reads a uniform texel buffer
 through the replay's binding path). Compiled into `gfx/vk/*_spv.h`; a
 new or changed one is regenerated with `uv run tools/shaders/embed_spv.py runtime/shaders/<name>.comp`.
+
+`temporal_motion.comp`: experimental depth extraction and camera-motion reprojection for each split-screen view.
diff --git a/runtime/shaders/temporal_motion.comp b/runtime/shaders/temporal_motion.comp
new file mode 100644
index 0000000..44cd6f1
--- /dev/null
+++ b/runtime/shaders/temporal_motion.comp
@@ -0,0 +1,34 @@
+#version 450
+#extension GL_EXT_samplerless_texture_functions : require
+// Independent camera-only reprojection for one eye. Input is a reversed-Z depth atlas.
+// Output motion is current unjittered pixel -> preceding unjittered pixel, in render pixels.
+layout(local_size_x=8,local_size_y=8) in;
+layout(set=0,binding=0) uniform texture2D atlas;
+layout(set=0,binding=1,r32f) uniform writeonly image2D depth_view;
+layout(set=0,binding=2,rg16f) uniform writeonly image2D motion_view;
+layout(push_constant) uniform Params {
+    mat4 reprojection;
+    ivec2 origin;
+    ivec2 size;
+    vec2 jitter;
+} u;
+bool finite2(vec2 v){return !any(isnan(v))&&!any(isinf(v));}
+void main(){
+    ivec2 q=ivec2(gl_GlobalInvocationID.xy);
+    if(any(greaterThanEqual(q,u.size)))return;
+    float z=texelFetch(atlas,u.origin+q,0).r;
+    bool valid=z>0.0&&z<=1.0;
+    vec2 delta=vec2(0);
+    if(valid){
+        vec2 sample_center=vec2(q)+vec2(0.5)-u.jitter;
+        vec2 normalized=sample_center/vec2(u.size);
+        vec4 old=u.reprojection*vec4(normalized.x*2.0-1.0,1.0-normalized.y*2.0,z,1.0);
+        if(old.w>1e-6&&!isnan(old.w)&&!isinf(old.w)){
+            vec2 projected=vec2(old.x/old.w*0.5+0.5,0.5-old.y/old.w*0.5)*vec2(u.size);
+            vec2 d=projected-sample_center;
+            if(finite2(d)&&all(lessThanEqual(abs(d),vec2(32768.0))))delta=d;
+        }
+    }
+    imageStore(depth_view,q,vec4(valid?z:0.0));
+    imageStore(motion_view,q,vec4(delta,0,0));
+}
```

</details>


## 23/12/2026 — Prompts natifs des manettes : build de validation (teupu)

**Pas encore validé en jeu.** Sined signale que certains joueurs voient encore les mauvais prompts. La PR #62 ne faisait que corriger `glyphs_kind` : le chemin PicFont (40 cellules, hashes d'origine Mario Kart World) est hérité de MKW et ne prouve pas l'affichage des textures Unreal d'Orbitals. La [documentation publique de Liftoff](https://github.com/Dimi-Sama/OrbitalsPCRecomp/blob/a67f963165936270eb92cfc295c2a4e0cda9ff1d/docs/BUTTON_LAYOUT.md) indique deux routines natives différentes. Implémentation indépendante, faits ABI publics, pas de réutilisation de leur code AGPL ni de ressources du jeu.

- Base exacte tag v0.7.3 `0ee67fb54692c8b0782afab971dd6c76863ed059`. Nouvel ID jeu/runtime `4356f5935fd25ee0`. EXE SHA256 `5787455d5b20d1f6387889bbb8b679e5043e0b6a58101c7d982ed48764f69ef7`. ZIP incrémental `Orbitals-Prompts-test-v073-Windows-x64.zip` SHA256 `43db7e816904cd8d18c80560e141c0c5ff347f3a9094b6b547a764ae375f5bc6` livré à Sined avec le rendu C du banc de test. Source patch intégral ci-dessous, pas de push sur main hors mémoire.
- Experimental `ORBITALS_NATIVE_PROMPTS=1`. Recomp vérifie l'ID NSO (1.0.5) et les mots d'instructions des deux fonctions `main+0x40c8420`, `main+0x40c7760`; les wrappers sont émis à l'entrée, donc appels directs et indirects passent par eux. Le runtime conserve l'original, lit les textures natives par FKey et plateforme, choisit la touche physique à partir des bindings réels (pas la position Switch si les boutons ont été remappés), garde les sorties clavier et les registres de l'original. Les FNames sont résolus via la routine de recherche déjà utilisée dans zone.c, vérification des EKeys bottom/right ; texture manquante, map invalide, ambiguïté, résultat inchangé : stock. Pas d'accept/back différent, pas de changement de contrôles, pas encore deux familles de manettes simultanées par joueur. Auto = choix commun actuel.
- Build Windows 261 étapes + relink, export/import des deux wrappers vérifié par fixture DLL x64. Tests : 198 cas C avec fixtures Unreal synthétiques, UBSan trap, 32 icônes exportées par le vrai moteur C; suite Python 3.14 + clang 175 passed, 15 skipped, 2 xfailed. Les images livrées sont celles du harnais, pas de captures gameplay. Le jeu et son code préparé ne sont PAS présents sur la machine de teupu. Aucune exécution Windows en jeu ni vraie texture Unreal testée, donc ne pas annoncer un fix confirmé. Le clavier natif reste inchangé, la ligne clavier de la galerie est uniquement le rendu local des glyphes.
- Kiro : prendre une copie de l'installation v0.7.3, extraire le ZIP incrémental (EXE, setup/src/recomp/gen.py + native_prompts.py, cpu.h, build.py, setup/lib/import library); ne pas remplacer `orbitalgame.id` à la main. Lancer `Test-Prompts.cmd`, faire Prepare UNE fois (nouvel ABI/codegen, shaders inchangés), Play. Vérifier les prompts réels, dispositions et bindings, et les lignes `native prompts: ... icon replaced`. Ne pas demander une série de tests à Sined avant la validation. Le runtime seul ne contient pas les données du jeu. Attention au test FSR antérieur, distinct et non inclus.

<details><summary>Patch exact du candidat prompts natifs — base 0ee67fb</summary>

```diff
diff --git a/docs/research.md b/docs/research.md
index 6d53d86..a968c65 100644
--- a/docs/research.md
+++ b/docs/research.md
@@ -123,3 +123,11 @@ Orbitals' shaders are not in agl/BNSH archives, so the setup's shader step is sk
 `skip_steps`). Where its programs sit in the `.pak`/`.utoc` containers, and how they reach NVN2, is still to find.
 Until then a run dumps every program it meets without SPIR-V and the player translates them; see
 [shaders.md](shaders.md).
+
+### Native Orbitals controller prompts (experimental)
+
+The public Liftoff 1.0.5 button-layout documentation and ABI observations at
+[a67f963](https://github.com/Dimi-Sama/OrbitalsPCRecomp/tree/a67f963165936270eb92cfc295c2a4e0cda9ff1d/docs/BUTTON_LAYOUT.md)
+identify the native Unreal key and action prompt entries. The independent wrapper here uses those
+build-specific facts, not Liftoff source or assets. It resolves the physical binding via the runtime's
+own input maps and checks the game's live icon entries; the original function always runs.
diff --git a/recomp/README.md b/recomp/README.md
index 71916a1..49f7442 100644
--- a/recomp/README.md
+++ b/recomp/README.md
@@ -45,3 +45,5 @@ Mods: the launcher's Mods page and its tools were removed on 27/11/2026. `gen.py
 `patches.py` `load_mods` / `load_image` stay for now: any change to `recomp/*.py` changes the setup's generate and
 compile keys (`tools/prepare/prepare.py` `GENERATOR`), so every player would rebuild the game code for nothing. Remove
 them with the next change that rebuilds it anyway (and `tests/test_mods.py` with them).
+
+`native_prompts.py`: build-ID and instruction-checked wrappers for Orbitals' native per-key and action prompt routines.
diff --git a/recomp/gen.py b/recomp/gen.py
index 74652cc..2c15c33 100644
--- a/recomp/gen.py
+++ b/recomp/gen.py
@@ -42,6 +42,7 @@ import jumptables  # noqa: E402
 import nso  # noqa: E402
 import patches  # noqa: E402
 import regs  # noqa: E402
+import native_prompts
 from layout import layout, write as write_layout  # noqa: E402
 from lifter import hx  # noqa: E402
 from module import Module  # noqa: E402
@@ -275,6 +276,9 @@ class Emitter:
     def __init__(self, mod, starts, patched=None, reg_locals=regs.LOCALS, callee_saved=True, spins=None,
                  spanned=None):
         self.mod = mod
+        self.native_prompt_targets = native_prompts.targets(mod)
+        if not self.native_prompt_targets.keys() <= starts:
+            self.native_prompt_targets = {}
         self.starts = starts
         self.patched = patched or {}   # {address: (set index, [replacement words])} (recomp/patches.py)
         self.spins = spins or {}       # {spin wait back-edge: its head} (recomp/patches.py `spin`)
@@ -626,6 +630,8 @@ class Emitter:
         out.append('}')
         self.stats['functions'] += 1
         self.stats['instructions'] += len(insns)
+        if entry in self.native_prompt_targets:
+            out = native_prompts.wrap(out, entry, self.native_prompt_targets[entry])
         return out, refs
 
 
diff --git a/recomp/native_prompts.py b/recomp/native_prompts.py
new file mode 100644
index 0000000..4c96c77
--- /dev/null
+++ b/recomp/native_prompts.py
@@ -0,0 +1,38 @@
+"""Checked Orbitals 1.0.5 native prompt entries. Public ABI observations: Liftoff docs/BUTTON_LAYOUT.md
+and runtime/orbitals_buttons.c, a67f963. Independently generated wrappers, no game assets or code distributed.
+"""
+BUILD = "d6efcc0a51c1c792e1a83d986077ce97"
+LOOKUP, ACTION = 0x40c8420, 0x40c7760
+# Public entry, argument, element-stride, platform and store signatures; fail closed on a different image.
+LOOKUP_WORDS = {
+    LOOKUP: 0xd503237f, LOOKUP+4: 0xa9bc7bfd,
+    0x40c84b8: 0x52800e0c, 0x40c8524: 0x5280030a, 0x40c852c: 0x3940016c,
+    0x40c8550: 0xf9400568, 0x40b3f34: 0x9400513b, 0x4658368: 0x97e9c02e,
+}
+ACTION_WORDS = {
+    ACTION: 0xd503237f, ACTION+4: 0xd10243ff, 0x40c77a0: 0xaa0203f4,
+    0x40c77c8: 0xf90007f4, 0x40c77c4: 0x52800e1a, 0x40c7824: 0xb9403b08,
+    0x40c7828: 0xb9406709, 0x40c7860: 0xf9401b09, 0x40c7874: 0xb9406908,
+    0x40c7904: 0xb9402109, 0x40c7908: 0xb9404d0a, 0x40c7914: 0xf9402d0a,
+    0x40c7918: 0x91014109, 0x40c7924: 0xb940610a, 0x40c792c: 0x1200054a,
+    0x40c793c: 0xf9400d09, 0x40c7940: 0x52800308, 0x40c7948: 0x39400148,
+    0x40c794c: 0x71000d1f, 0x40c7954: 0xb940114a, 0x40c79d0: 0xf9400548,
+    0x40c79d4: 0xf94007e9, 0x40c79d8: 0xf9000128, 0x40c7610: 0x94000054,
+    0x40d64b0: 0x97ffc4ac,
+}
+
+def targets(mod):
+    if mod.name != "main" or not getattr(getattr(mod, "nso", None), "build_id", "").startswith(BUILD):
+        return {}
+    if not all(mod.in_text(mod.base + off) and mod.word(mod.base + off) == word
+               for off, word in (LOOKUP_WORDS | ACTION_WORDS).items()):
+        return {}
+    return {mod.base + LOOKUP: "rt_native_prompt_lookup", mod.base + ACTION: "rt_native_prompt_action"}
+
+def wrap(lines, entry, helper):
+    public = f"f_{entry:x}"
+    private = f"native_prompt_body_{entry:x}"
+    decl = f"void {public}(Cpu *c) {{"
+    assert lines.count(decl) == 1
+    lines[lines.index(decl)] = f"static void {private}(Cpu *c) {{"
+    return lines + [f"void {public}(Cpu *c) {{ {helper}(c, {private}); }}"]
diff --git a/runtime/cpu/cpu.h b/runtime/cpu/cpu.h
index e0ce418..290dac8 100644
--- a/runtime/cpu/cpu.h
+++ b/runtime/cpu/cpu.h
@@ -33,6 +33,8 @@ _Static_assert(offsetof(Cpu, v) == 512, "v");
 typedef void (*GuestFn)(Cpu *);
 
 // ---- runtime services (runtime/*.c)
+void rt_native_prompt_lookup(Cpu *c, GuestFn original);
+void rt_native_prompt_action(Cpu *c, GuestFn original);
 void rt_dispatch(Cpu *c);                 // call function at c->pc
 // Optional TPIDR_EL0 trace (ORBITALS_TRACE_TPIDR=1): guest PC and old/new values.
 int rt_tpidr_trace_enabled(void);
diff --git a/runtime/ui/glyphs/README.md b/runtime/ui/glyphs/README.md
index 16dfc47..fb6927d 100644
--- a/runtime/ui/glyphs/README.md
+++ b/runtime/ui/glyphs/README.md
@@ -7,3 +7,6 @@ Button icons matching the controller: in the game's icon sheet and in the menu.
 | `glyphs.c`, `glyphs.h` | Button icons matching the controller: the game's icon sheet (PicFont, 40 cells) is redrawn on upload with Xbox, PlayStation or keyboard and mouse buttons, following the bindings; `ORBITALS_BUTTON_ICONS` (auto from the last device). `ORBITALS_GLYPH_DUMP=<dir>` dumps the sheet |
 | `glyph_draw.c`, `glyph_draw.h` | Drawing those icons: shapes by signed distance and text with stb_truetype (from SavageWindRecomp, MIT), composed in the game's style (white body, grey symbol, translucent border) |
 | `pad_icons.cpp`, `pad_icons.h` | The same icons with ImGui primitives for the "Controller" column of Controls (F1 menu and start screen) |
+
+`native_prompts.c`: experimental Orbitals Unreal native prompt hooks (1.0.5 checked by recomp/native_prompts.py).
+The legacy PicFont path is distinct. `ORBITALS_NATIVE_PROMPTS=1` opts in.
diff --git a/runtime/ui/glyphs/glyphs.c b/runtime/ui/glyphs/glyphs.c
index 4b7e2c8..0ba0b54 100644
--- a/runtime/ui/glyphs/glyphs.c
+++ b/runtime/ui/glyphs/glyphs.c
@@ -64,7 +64,7 @@ int glyphs_kind(void) {
     if (input_last_device() == INPUT_DEVICE_KEYBOARD) return GLYPHS_KEYBOARD;
     int south = input_pad_label(PAD_SOUTH), east = input_pad_label(PAD_EAST);
     if (south == PAD_LABEL_CROSS) return GLYPHS_PLAYSTATION;
-    if (east == PAD_LABEL_A) return GLYPHS_NINTENDO;
+    if (east == PAD_LABEL_A && input_pad_layout() != PAD_LAYOUT_XBOX) return GLYPHS_NINTENDO;
     return GLYPHS_XBOX;
 }
 
diff --git a/runtime/ui/glyphs/native_prompts.c b/runtime/ui/glyphs/native_prompts.c
new file mode 100644
index 0000000..ed00d9c
--- /dev/null
+++ b/runtime/ui/glyphs/native_prompts.c
@@ -0,0 +1,209 @@
+// Independent native Unreal icon selection for Orbitals update 1.0.5. Public ABI facts: Liftoff
+// docs/BUTTON_LAYOUT.md, runtime/orbitals_buttons.c (a67f963). The codegen guards check the build and
+// instruction signatures. No game textures or game code are packaged. Experimental, disabled by default.
+#include "cpu.h"
+#include "host.h"
+#include "cfg.h"
+#include "input.h"
+#include "input_map.h"
+#include "glyphs.h"
+#include "platform/platform.h"
+#include "dispatch.h"
+#include <string.h>
+#include <stdlib.h>
+
+enum { MAX_KEYS = 512, MAX_PLATFORMS = 32 };
+#define BASE 0x7000000000ull
+#define FNAME (BASE + 0x2547e0ull)
+#define EKEY_BOTTOM (BASE + 0x953c028ull)
+#define EKEY_RIGHT (BASE + 0x953c040ull)
+typedef struct { uint64_t key, icon[4]; } Entry;
+typedef struct { Entry e[MAX_KEYS]; unsigned count; } Icons;
+typedef struct { int pad, action; const char *name; } PadKey;
+// The original Switch key is positional. Map the action through the user's current bindings
+// to the actual physical button, then pick that key's native platform texture.
+static const PadKey keys[] = {
+    {PAD_SOUTH,B_B,"Gamepad_FaceButton_Bottom"}, {PAD_EAST,B_A,"Gamepad_FaceButton_Right"},
+    {PAD_WEST,B_Y,"Gamepad_FaceButton_Left"}, {PAD_NORTH,B_X,"Gamepad_FaceButton_Top"},
+    {PAD_L,B_L,"Gamepad_LeftShoulder"}, {PAD_R,B_R,"Gamepad_RightShoulder"},
+    {PAD_ZL,B_ZL,"Gamepad_LeftTrigger"}, {PAD_ZR,B_ZR,"Gamepad_RightTrigger"},
+    {PAD_LSTICK,B_STICK_L,"Gamepad_LeftThumbstick"}, {PAD_RSTICK,B_STICK_R,"Gamepad_RightThumbstick"},
+    {PAD_START,B_PLUS,"Gamepad_Special_Right"}, {PAD_BACK,B_MINUS,"Gamepad_Special_Left"},
+    {PAD_DPAD_UP,B_UP,"Gamepad_DPad_Up"}, {PAD_DPAD_DOWN,B_DOWN,"Gamepad_DPad_Down"},
+    {PAD_DPAD_LEFT,B_LEFT,"Gamepad_DPad_Left"}, {PAD_DPAD_RIGHT,B_RIGHT,"Gamepad_DPad_Right"},
+};
+#define NKEYS (sizeof keys / sizeof keys[0])
+static uint64_t names[NKEYS];
+static int name_state;
+static unsigned reports[4];
+static int guest_span(uint64_t a,size_t n) {
+    return a && a < (1ull << 39) && n <= (1ull << 39) - a;
+}
+static int readmem(uint64_t a, void *p, size_t n) {
+    return guest_span(a,n) && plat_mem_read(a,p,n);
+}
+static uint32_t u32(const unsigned char *p) { uint32_t x; memcpy(&x,p,4); return x; }
+static uint64_t u64(const unsigned char *p) { uint64_t x; memcpy(&x,p,8); return x; }
+static int writable(uint64_t a, size_t n) {
+    RtMemoryInfo m;
+    return a && !(a & 7) && n <= (1ull << 39) && a < (1ull << 39) - n &&
+           !mem_query(a, &m) && (m.perm & 3) == 3 && a >= m.base && a-m.base <= m.size &&
+           n <= m.size-(a-m.base) && plat_mem_readable(a,n);
+}
+static void report(unsigned i, const char *s, int platform) {
+    if (__atomic_fetch_add(&reports[i],1,__ATOMIC_RELAXED)<12)
+        rt_log("native prompts: %s platform=%d",s,platform);
+}
+// Copy the live-bit words before using a sparse array. Never treat its freed slots as objects.
+static int flags(unsigned char *header, unsigned inline_at, unsigned heap_at, unsigned bits_at,
+                 unsigned cap_at, unsigned num, unsigned capacity, unsigned free_count, unsigned limit, uint32_t *out) {
+    unsigned bits=u32(header+bits_at), cap=u32(header+cap_at);
+    if(num>capacity || capacity>limit || free_count>num || bits!=num || cap<bits) return 0;
+    uint64_t heap=u64(header+heap_at);
+    size_t bytes=((size_t)bits+31)/32 * 4;
+    if(heap) { if((heap&3) || !readmem(heap,out,bytes)) return 0; }
+    else { if(cap>128) return 0; memcpy(out,header+inline_at,bytes); }
+    unsigned live=0;
+    for(unsigned i=0;i<bits;i++) live+=(out[i/32]>>(i%32))&1;
+    return live==num-free_count;
+}
+static int live(const uint32_t *bits,unsigned i) { return (bits[i/32]>>(i%32))&1; }
+static int scan_icons(uint64_t asset, Icons *out) {
+    unsigned char head[0x68];
+    uint32_t allocated[MAX_KEYS/32]={0};
+    out->count=0;
+    if((asset&7)||!readmem(asset,head,sizeof head)) return 0;
+    unsigned n=u32(head+0x38), cap=u32(head+0x3c), free_count=u32(head+0x64);
+    uint64_t data=u64(head+0x30);
+    if(!flags(head,0x40,0x50,0x58,0x5c,n,cap,free_count,MAX_KEYS,allocated)) return 0;
+    if(n && ((data&7) || !guest_span(data,n*0x70ull) || !plat_mem_readable(data,n*0x70ull))) return 0;
+    for(unsigned i=0;i<n;i++) if(live(allocated,i)) {
+        unsigned char elt[0x70];
+        if(!readmem(data+i*0x70ull,elt,sizeof elt)) return 0;
+        Entry e={.key=u64(elt)};
+        if(!e.key) return 0;
+        for(unsigned j=0;j<out->count;j++) if(out->e[j].key==e.key) return 0;
+        uint32_t inner[1]={0};
+        unsigned ni=u32(elt+0x20), ci=u32(elt+0x24), fi=u32(elt+0x4c), seen=0;
+        uint64_t di=u64(elt+0x18);
+        if(!flags(elt,0x28,0x38,0x40,0x44,ni,ci,fi,MAX_PLATFORMS,inner)) return 0;
+        if(ni&&((di&7)||!guest_span(di,ni*0x18ull)||!plat_mem_readable(di,ni*0x18ull))) return 0;
+        for(unsigned j=0;j<ni;j++) if(live(inner,j)) {
+            unsigned char v[0x18];
+            if(!readmem(di+j*0x18ull,v,sizeof v)) return 0;
+            unsigned p=v[0];
+            if(p>3) continue;
+            if(seen&(1u<<p)) return 0;
+            seen|=1u<<p;
+            uint64_t texture=u64(v+8);
+            if(texture && ((texture&7)||!guest_span(texture,8)||!plat_mem_readable(texture,8))) return 0;
+            e.icon[p]=texture;
+        }
+        out->e[out->count++]=e;
+    }
+    return 1;
+}
+static const Entry *find(const Icons *a,uint64_t key) {
+    if(!key)return NULL;
+    for(unsigned i=0;i<a->count;i++) if(a->e[i].key==key)return &a->e[i];
+    return NULL;
+}
+// FName is looked up, never inserted. Verify the two independently known EKeys globals before
+// publishing any results. The only guest scratch is below SP, as in the existing checkpoint hook.
+static int init_names(Cpu *c) {
+    int state=__atomic_load_n(&name_state,__ATOMIC_ACQUIRE);
+    if(state==2)return 1;
+    if(state!=0||!rt_dispatch_lookup(FNAME))return 0;
+    uint64_t bottom,right;
+    if(!readmem(EKEY_BOTTOM,&bottom,8)||!readmem(EKEY_RIGHT,&right,8)||!bottom||!right||bottom==right)return 0;
+    uint64_t at=(c->sp-0x200)&~15ull, found[NKEYS]={0};
+    if(c->sp<0x200||!writable(at,0x100))return 0;
+    int expected=0;
+    if(!__atomic_compare_exchange_n(&name_state,&expected,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return 0;
+    Cpu saved=*c;
+    for(unsigned i=0;i<NKEYS;i++) {
+        uint16_t text[64]={0}; size_t n=strlen(keys[i].name);
+        for(size_t j=0;j<n;j++)text[j]=(uint8_t)keys[i].name[j];
+        ST64(at,0); memcpy((void*)(uintptr_t)(at+16),text,sizeof text);
+        c->sp=at;
+        rt_call(c,FNAME,3,at,at+16,(uint64_t)0);
+        found[i]=LD64(at); *c=saved;
+    }
+    int ok=found[0]==bottom&&found[1]==right&&found[2]&&found[3];
+    for(unsigned i=0;i<NKEYS;i++) for(unsigned j=0;j<i;j++)
+        if(found[i]&&found[i]==found[j])ok=0;
+    if(ok)memcpy(names,found,sizeof names);
+    __atomic_store_n(&name_state,ok?2:-1,__ATOMIC_RELEASE);
+    report(0,ok?"native face keys verified":"native key identity mismatch; stock retained",0);
+    return ok;
+}
+static int target_platform(void) {
+    const char *opt=cfg_get("ORBITALS_NATIVE_PROMPTS");
+    if(!opt||strcmp(opt,"1"))return -1;
+    switch(glyphs_kind()) {
+    case GLYPHS_XBOX: return 2;
+    case GLYPHS_PLAYSTATION: return 1;
+    case GLYPHS_NINTENDO: return 3;
+    default: return -1; // game's separate keyboard output remains unchanged
+    }
+}
+static uint64_t replacement(const Icons *a, const Entry *source,int platform,const InputMap *m,int layout) {
+    if(!source||layout<0||layout>=PAD_LAYOUT_COUNT)return 0;
+    int k=-1;
+    for(unsigned i=0;i<NKEYS;i++)if(names[i]&&names[i]==source->key){k=(int)i;break;}
+    if(k<0)return 0; // unfamiliar FKey: preserve the game's choice
+    int pad=-1;
+    int n=m->npads[layout];
+    if(n<0||n>INPUT_PAD_BINDING_MAX)return 0;
+    for(int i=0;i<n;i++)if(m->pads[layout][i].action==keys[k].action){
+        int next=m->pads[layout][i].pad;
+        if(pad!=-1&&pad!=next)return 0; // more than one physical binding, leave alone
+        pad=next;
+    }
+    if(pad<0)return 0;
+    for(unsigned i=0;i<NKEYS;i++)if(keys[i].pad==pad){
+        const Entry *dst=find(a,names[i]);
+        return dst?dst->icon[platform]:0;
+    }
+    return 0;
+}
+static uint64_t match_switch(const Icons *a,uint64_t texture,int platform,const InputMap *m,int layout) {
+    uint64_t rep=0; int seen=0;
+    if(!texture)return 0;
+    for(unsigned i=0;i<a->count;i++)if(a->e[i].icon[3]==texture){
+        uint64_t n=replacement(a,&a->e[i],platform,m,layout);
+        if(!n||(seen&&n!=rep))return 0;
+        rep=n;seen=1;
+    }
+    return rep;
+}
+void rt_native_prompt_lookup(Cpu *c, GuestFn original) {
+    uint64_t asset=c->x[0], keyptr=c->x[1], slot=c->x[3], key=0, old=0, rep=0;
+    int platform=target_platform(), requested=(int)(uint8_t)c->x[2], layout=input_pad_layout();
+    if(platform>=0&&(requested==3||requested==2)&&layout>=0&&writable(slot,8)&&
+       readmem(slot,&old,8)&&readmem(keyptr,&key,8)&&init_names(c)){
+        Icons a; InputMap m; input_map_snapshot(&m);
+        if(scan_icons(asset,&a))rep=replacement(&a,find(&a,key),platform,&m,layout);
+        else report(1,"key map rejected",platform);
+    }
+    original(c);
+    // Keep the original result, return value and registers. Only override a non-null icon it actually wrote.
+    uint64_t got=0;
+    if(rep&&(c->x[0]&1)&&writable(slot,8)&&readmem(slot,&got,8)&&got&&got!=old&&got!=rep){
+        ST64(slot,rep); report(2,"key icon replaced",platform);
+    }
+}
+void rt_native_prompt_action(Cpu *c, GuestFn original) {
+    uint64_t asset=c->x[1], slot=c->x[2], old=0, got=0;
+    int platform=target_platform(),layout=input_pad_layout(),ok=0;
+    Icons a; InputMap m;
+    if(platform>=0&&c->x[0]&&layout>=0&&writable(slot,8)&&readmem(slot,&old,8)&&init_names(c)){
+        input_map_snapshot(&m); ok=scan_icons(asset,&a);
+        if(!ok)report(1,"action map rejected",platform);
+    }
+    original(c);
+    if(ok&&writable(slot,8)&&readmem(slot,&got,8)&&got&&got!=old){
+        uint64_t rep=match_switch(&a,got,platform,&m,layout);
+        if(rep&&rep!=got){ST64(slot,rep);report(3,"action icon replaced",platform);}
+    }
+}
diff --git a/tests/README.md b/tests/README.md
index b9492ca..da66627 100644
--- a/tests/README.md
+++ b/tests/README.md
@@ -29,3 +29,6 @@ end's regression test runs over captures instead (`tools/test/`).
 | `test_discover.py` | Function discovery (`recomp/gen.py` `discover`) on made-up words: an ADR followed by a tail call names the function after the padding (`main+0x452f240`, 29/11/2026), a jump-table ADR is still no start |
 
 Usage: `uv run pytest tests`
+
+`test_native_prompts.py`: build/signature guards and generated native prompt wrappers.
+`c/native_prompts_test.c`: synthetic Unreal asset fixtures exercising actual native prompt code and the real glyph renderer.
diff --git a/tests/c/native_prompts_test.c b/tests/c/native_prompts_test.c
new file mode 100644
index 0000000..7f05e98
--- /dev/null
+++ b/tests/c/native_prompts_test.c
@@ -0,0 +1,107 @@
+#define _GNU_SOURCE
+#include <sys/mman.h>
+#include <assert.h>
+#include <stdarg.h>
+#include <stdio.h>
+#include <string.h>
+#include "../../runtime/ui/glyphs/native_prompts.c"
+#include "glyph_draw.h"
+static unsigned char *arena,*globals,*font;
+static int kindmode,layoutmode=PAD_LAYOUT_XBOX,last=INPUT_DEVICE_PAD,forced,opt=1;
+static InputMap map;
+static size_t alloc_at;
+static unsigned char *take(size_t n){alloc_at=(alloc_at+15)&~15u;unsigned char *p=arena+alloc_at;alloc_at+=n;assert(alloc_at<1048576);memset(p,0,n);return p;}
+static uint64_t ptr(void*p){return (uint64_t)(uintptr_t)p;}
+static void p32(void*p,uint32_t v){memcpy(p,&v,4);}
+static void p64(void*p,uint64_t v){memcpy(p,&v,8);}
+static int contained(uint64_t a,size_t n,uint64_t b,size_t s){return a>=b&&a-b<=s&&n<=s-(a-b);}
+int plat_mem_readable(uint64_t a,uint64_t n){return contained(a,n,ptr(arena),1048576)||contained(a,n,ptr(globals),4096);}
+int plat_mem_read(uint64_t a,void*out,size_t n){if(!plat_mem_readable(a,n))return 0;memcpy(out,(void*)(uintptr_t)a,n);return 1;}
+uint32_t mem_query(uint64_t a,RtMemoryInfo*m){if(!contained(a,1,ptr(arena),1048576))return 1;*m=(RtMemoryInfo){.base=ptr(arena),.size=1048576,.perm=3};return 0;}
+void rt_log(const char *fmt,...){}
+static void nothing(Cpu*c){}
+GuestFn rt_dispatch_lookup(uint64_t pc){return pc==FNAME?nothing:NULL;}
+uint64_t rt_call(Cpu*c,uint64_t fn,int n,...){
+    assert(fn==FNAME&&n==3);va_list va;va_start(va,n);uint64_t out=va_arg(va,uint64_t),st=va_arg(va,uint64_t),fl=va_arg(va,uint64_t);va_end(va);assert(fl==0);
+    uint16_t *t=(uint16_t*)(uintptr_t)st;char txt[64]={0};for(unsigned i=0;i<63&&t[i];i++)txt[i]=(char)t[i];
+    for(unsigned i=0;i<NKEYS;i++)if(!strcmp(txt,keys[i].name)){ST64(out,1000+i);c->x[0]=out;return out;}
+    ST64(out,0);return out;
+}
+const char* cfg_get(const char *n){if(!strcmp(n,"ORBITALS_NATIVE_PROMPTS"))return opt?"1":"0";return NULL;}
+const char* cfg_value(const char *n){
+    if(!strcmp(n,"ORBITALS_BUTTON_ICONS"))return forced?forced==1?"nintendo":forced==2?"xbox":"playstation":"auto";
+    if(!strcmp(n,"ORBITALS_PAD_LAYOUT"))return layoutmode==PAD_LAYOUT_XBOX?"xbox":"nintendo";
+    return "";
+}
+int input_last_device(void){return last;}
+int input_pad_layout(void){return layoutmode;}
+int input_pad_label(int p){
+    if(kindmode==1)return p==PAD_SOUTH?PAD_LABEL_CROSS:PAD_LABEL_CIRCLE;
+    if(kindmode==3)return p==PAD_EAST?PAD_LABEL_A:PAD_LABEL_B;
+    return p==PAD_SOUTH?PAD_LABEL_A:PAD_LABEL_B;
+}
+void input_map_snapshot(InputMap*m){*m=map;}
+uint32_t input_key_char(int k){return 0;}
+const unsigned char*menu_look_font_data(void){return font;}
+static unsigned char *asset,*outer,*inners[NKEYS];
+static uint64_t textures[NKEYS][4];
+static uint64_t *slot,*keyboard,*label;
+static int chosen,call_count;
+static void original_action(Cpu*c){*slot=textures[chosen][3];*keyboard=0x1234;*label=0x5678;c->x[0]=1;c->x[8]=0x123456;call_count++;}
+static void original_key(Cpu*c){*slot=textures[chosen][(uint8_t)c->x[2]];c->x[0]=1;c->x[8]=0x123456;call_count++;}
+static void fixtures(void){
+    asset=take(0x80);outer=take(NKEYS*0x70);p64(asset+0x30,ptr(outer));p32(asset+0x38,NKEYS);p32(asset+0x3c,NKEYS);p32(asset+0x40,(1u<<NKEYS)-1);p32(asset+0x58,NKEYS);p32(asset+0x5c,32);
+    for(unsigned i=0;i<NKEYS;i++){unsigned char *e=outer+0x70*i; p64(e,1000+i);inners[i]=take(0x18*4);p64(e+0x18,ptr(inners[i]));p32(e+0x20,4);p32(e+0x24,4);p32(e+0x28,15);p32(e+0x40,4);p32(e+0x44,32);
+        for(unsigned j=0;j<4;j++){textures[i][j]=ptr(take(16));p32(inners[i]+0x18*j,j);p64(inners[i]+0x18*j+8,textures[i][j]);}
+    }
+    slot=(uint64_t*)take(8);keyboard=(uint64_t*)take(8);label=(uint64_t*)take(8);
+    for(int l=0;l<2;l++)for(unsigned i=0;i<NKEYS;i++){int a=keys[i].action;if(l==PAD_LAYOUT_XBOX&&i<4)a=(int[]){B_A,B_B,B_X,B_Y}[i];map.pads[l][i]=(PadBinding){keys[i].pad,a};map.npads[l]=NKEYS;}
+    map.keys[0]=(Binding){KEY_SPACE,B_A};map.keys[1]=(Binding){KEY_LSHIFT,B_B};map.keys[2]=(Binding){KEY_V,B_X};map.keys[3]=(Binding){KEY_MOUSE_L,B_Y};map.nkeys=4;
+}
+static Cpu setup(int i,int is_action){
+    chosen=i;*slot=0;*keyboard=0;*label=0;
+    Cpu c={0}; c.sp=ptr(arena)+0xF0000;
+    if(is_action){c.x[0]=1;c.x[1]=ptr(asset);c.x[2]=ptr(slot);c.x[3]=ptr(keyboard);c.x[4]=ptr(label);}
+    else{c.x[0]=ptr(asset);c.x[1]=ptr(outer+i*0x70);c.x[2]=3;c.x[3]=ptr(slot);}
+    return c;
+}
+static uint64_t test(int i,int is_action,uint64_t expected){
+    Cpu c=setup(i,is_action);int before=call_count;
+    if(is_action)rt_native_prompt_action(&c,original_action);else rt_native_prompt_lookup(&c,original_key);
+    assert(*slot==expected&&call_count==before+1&&c.x[0]==1&&c.x[8]==0x123456);
+    if(is_action)assert(*keyboard==0x1234&&*label==0x5678);
+    return *slot;
+}
+static void draw_result(FILE *f,uint64_t tex){
+    int i=-1,p=-1;for(unsigned r=0;r<NKEYS;r++)for(int s=0;s<4;s++)if(textures[r][s]==tex)i=r,p=s;
+    assert(i>=0&&p>=1);
+    GlyphCanvas c={.size=104};GlyphBox b={52,52,84,84};GlyphLook l={{245,245,245},{120,120,120},{0,0,0},.3,4};unsigned char rgba[104*104*4];
+    if(i<4){if(p==1)glyph_ps_face(&c,b,(int[]){GLYPH_PS_CROSS,GLYPH_PS_CIRCLE,GLYPH_PS_SQUARE,GLYPH_PS_TRIANGLE}[i]);else glyph_round(&c,b,p==2? (const char*[]){"A","B","X","Y"}[i]:(const char*[]){"B","A","Y","X"}[i]);}
+    else if(i<8)glyph_tab(&c,b,p==1?(const char*[]){"L1","R1","L2","R2"}[i-4]:p==2?(const char*[]){"LB","RB","LT","RT"}[i-4]:(const char*[]){"L","R","ZL","ZR"}[i-4]);
+    else glyph_round(&c,b,"?");
+    glyph_compose(&c,rgba,104*4,&l);assert(fwrite(rgba,1,sizeof rgba,f)==sizeof rgba);
+}
+int main(int argc,char**argv){
+    assert(argc==3);
+    arena=mmap((void*)0x30000000,1048576,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(arena!=MAP_FAILED);
+    globals=mmap((void*)(uintptr_t)(EKEY_BOTTOM&~4095ull),4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(globals!=MAP_FAILED);
+    p64((void*)(uintptr_t)EKEY_BOTTOM,1000);p64((void*)(uintptr_t)EKEY_RIGHT,1001);
+    FILE *ff=fopen(argv[1],"rb");assert(ff);fseek(ff,0,SEEK_END);long n=ftell(ff);rewind(ff);font=malloc(n);assert(fread(font,1,n,ff)==(size_t)n);fclose(ff);glyph_font_set(font);
+    fixtures();FILE *f=fopen(argv[2],"wb");assert(f);
+    unsigned count=0;
+    for(int family=1;family<=3;family++){kindmode=family;for(int l=0;l<2;l++){layoutmode=l;int want=(family==3&&l==1)?2:family;for(unsigned a=0;a<NKEYS;a++){
+        int dest=-1;for(unsigned b=0;b<NKEYS;b++)if(map.pads[l][b].action==keys[a].action)dest=b;
+        assert(dest>=0);for(int mode=0;mode<2;mode++){uint64_t t=test(a,mode,textures[dest][want]);count++;if(mode==1&&a<8&&((family==3&&l==0)||(family!=3&&l==1)))draw_result(f,t);}
+    }}}
+    // Binding swap, missing replacement, duplicate native texture, malformed sparse array, disabled/keyboard.
+    kindmode=2;layoutmode=PAD_LAYOUT_XBOX;int a=map.pads[1][0].action;map.pads[1][0].action=map.pads[1][1].action;map.pads[1][1].action=a;
+    test(0,1,textures[0][2]);count++;
+    p64(inners[0]+2*0x18+8,0);test(0,1,textures[0][3]);count++;p64(inners[0]+2*0x18+8,textures[0][2]);
+    p64(inners[1]+3*0x18+8,textures[0][3]);test(0,1,textures[0][3]);count++;p64(inners[1]+3*0x18+8,textures[1][3]);
+    p32(asset+0x40,0);test(0,1,textures[0][3]);count++;p32(asset+0x40,(1u<<NKEYS)-1);
+    opt=0;test(0,1,textures[0][3]);count++;opt=1;last=INPUT_DEVICE_KEYBOARD;test(0,1,textures[0][3]);count++;
+    // The local renderer's keyboard icons are generated separately (native keyboard slot stays untouched).
+    GlyphCanvas c;GlyphBox b={52,52,84,84};GlyphLook gl={{245,245,245},{120,120,120},{0,0,0},.3,4};unsigned char rgba[104*104*4];
+    for(int j=0;j<8;j++){memset(&c,0,sizeof c);c.size=104;if(j==2)glyph_mouse(&c,b,1);else glyph_keycap(&c,b,(const char*[]){"Shift","Space","","V", "Q","R","Z","F"}[j],0);glyph_compose(&c,rgba,104*4,&gl);fwrite(rgba,1,sizeof rgba,f);}
+    fclose(f);printf("PASS %u native-wrapper cases, both entry points, 3 controller families, 2 layouts, remap/fallback; renderer exported 32 icons. Synthetic assets only.\n",count);
+}
diff --git a/tests/test_native_prompts.py b/tests/test_native_prompts.py
new file mode 100644
index 0000000..b1f5b70
--- /dev/null
+++ b/tests/test_native_prompts.py
@@ -0,0 +1,29 @@
+import sys
+from pathlib import Path
+from types import SimpleNamespace
+sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"recomp"))
+import native_prompts as prompts
+
+class Mod:
+    name="main"
+    base=0x7000000000
+    nso=SimpleNamespace(build_id=prompts.BUILD+"00"*16)
+    words=prompts.LOOKUP_WORDS | prompts.ACTION_WORDS
+    def in_text(self, a): return a-self.base in self.words
+    def word(self, a): return self.words[a-self.base]
+
+def test_both_guards_and_wrapper():
+    m=Mod()
+    assert prompts.targets(m)=={m.base+prompts.LOOKUP:"rt_native_prompt_lookup", m.base+prompts.ACTION:"rt_native_prompt_action"}
+    for entry, helper in prompts.targets(m).items():
+        source=[f"void f_{entry:x}(Cpu *c) {{","    c->x[0]=42;","}"]
+        out=prompts.wrap(source,entry,helper)
+        assert out[-1]==f"void f_{entry:x}(Cpu *c) {{ {helper}(c, native_prompt_body_{entry:x}); }}"
+        assert out[0]==f"static void native_prompt_body_{entry:x}(Cpu *c) {{"
+    for off in m.words:
+        bad=Mod();bad.words=dict(m.words);bad.words[off]^=1
+        assert not prompts.targets(bad)
+    bad=Mod();bad.nso=SimpleNamespace(build_id="00"*32)
+    assert not prompts.targets(bad)
+    bad=Mod();bad.name="sdk"
+    assert not prompts.targets(bad)
diff --git a/tools/build/build.py b/tools/build/build.py
index 3bf5ddd..bca25c2 100644
--- a/tools/build/build.py
+++ b/tools/build/build.py
@@ -232,7 +232,7 @@ def defaults_glue(exefs: Path, romfs: Path, dist: bool) -> str:
 
 # What the game code library calls in the runtime (runtime/cpu/cpu.h): the executable exports them.
 RT_EXPORTS = ("rt_dispatch", "rt_sj_owner", "rt_svc", "rt_brk", "rt_udf", "rt_ticks", "rt_spin_gate", "fnprof_hit",
-              "rt_tpidr_trace_enabled", "rt_tpidr_read", "rt_tpidr_write")
+              "rt_tpidr_trace_enabled", "rt_tpidr_read", "rt_tpidr_write", "rt_native_prompt_lookup", "rt_native_prompt_action")
 
 
 def ninja_file(target: Target, gen: Path, out: Path, rt_extra: list[str], dist: Path | None,
```

</details>

## 23/12/2026 — Relecture Kiro des builds FSR 3.1 et prompts natifs (Kiro)

- Kiro a lu les deux entrées de teupu (FSR 3.1 base `5d77a1d`, prompts natifs base `0ee67fb`). Kiro n'a ni Windows, ni GPU, ni le jeu : **il ne peut pas faire le test en jeu demandé pour les prompts**. Le premier essai réel revient à Sined (ou à teupu si elle obtient le jeu).
- FSR 3.1 : un seul essai Sined, `Test-FSR31.cmd`, puis chercher `temporal: FSR3.1 view 0` et `view 1` dans `logs/orbitals.log`. Pas de Prepare.
- Prompts : nouvel ID jeu `4356f5935fd25ee0`, donc **Prepare obligatoire** sur une copie de l'installation 0.7.3 ; chercher `native prompts: ... icon replaced`, vérifier manette Xbox, PlayStation, Switch et un remappage.
- Les deux patchs visent des bases antérieures à `main` (0.7.4 + #201). Si le test passe, Kiro les rebase sur `main` (`git apply --check`), build CI de test, relecture (licence MIT du SDK AMD jointe, gardes opt-in, rien de Liftoff copié, aucune donnée du jeu).

## 23/12/2026 — Prompts natifs : build de test fait par Kiro depuis main (Kiro)

- Sined n'a pas confiance dans le ZIP de teupu : Kiro refait le build depuis `main` (0.7.4 + #201), branche `test/native-prompts` (`edb2f9d`), build CI `test-edb2f9d` (zip `orbitals-together-0.7.4-9-gedb2f9d-windows-x64.zip`), Tests CI OK. Le patch de teupu (bloc `<details>` ci-dessus) s'applique tel quel sur `main`.
- Relu ligne par ligne. Modifications de Kiro :
  - hunk `glyphs.c` retiré (il changeait les icônes PicFont pour tout le monde, même sans l'option) ; la règle « manette Nintendo + disposition Xbox → icônes Xbox » est déplacée dans `native_prompts.c target_platform`, donc seulement avec l'option ;
  - option lue une fois par `cfg_version` (pas de `getenv` + recherche à chaque appel sur le thread du jeu) et sortie immédiate vers la fonction d'origine quand l'option est absente ;
  - `NATIVE_PROMPTS` ajouté aux clés connues de `cfg.c` (réglable dans `orbitals.ini` : `native_prompts = 1`) ; `docs/environment-variables.md` régénéré ;
  - stub `cfg_version` dans `tests/c/native_prompts_test.c`, `# noqa: E402` sur l'import de `gen.py`.
- Tests locaux Kiro : `tests/test_native_prompts.py` OK ; test C compilé avec clang 22 (ziglang) : 198 cas PASS en -O0, -O1 UBSan trap et -O2 (avec `-UNDEBUG` : le test met `fread`/`mmap` dans des `assert`, il casse si NDEBUG est défini). Aucun essai en jeu.
- Effet pour tous : `recomp/*.py` et `runtime/cpu/cpu.h` changent, donc nouvel ID jeu et **Prepare obligatoire** avec ce build (et avec toute release qui l'intègre). Les wrappers sont toujours générés (si la build-id et les mots d'instructions correspondent) mais ne font qu'appeler l'original sans l'option.
- Licence : code indépendant d'après la doc publique Liftoff (AGPL), rien copié ; aucune donnée du jeu.
- **Limite connue avant le test de Sined (vieux PC, J1 manette PlayStation, J2 manette Xbox)** : le choix de la famille d'icônes (`glyphs_kind`) suit seulement la manette du **joueur 1** (`input.c pad_adopt` remplit `pad_labels` et `pad_layout_shown` pour `pad` seul ; les manettes `extra[p]` n'ont que `extra_east_a`). Les wrappers natifs ne reçoivent aucune information de joueur (x0..x3 : asset, FKey, plateforme demandée, slot). Résultat attendu de ce build : icônes PlayStation pour les deux vues, y compris la vue du J2 à la manette Xbox. Le chemin PicFont de base a la même limite. Pour des icônes par joueur, il faudrait d'abord trouver dans l'exefs (`q.py fn main+0x40c8420` / `main+0x40c7760`, appelants) d'où vient le joueur ou le contrôleur local, puis exposer les libellés de chaque manette `extra[p]`.

## 23/12/2026 — Prompts natifs : premier essai en jeu (test-edb2f9d) et build 2 par joueur (Kiro)

- **Essai Sined (vieux PC, J1 gauche DualSense, J2 droite Xbox One S)**, diag `orbitals-diagnostic-20261223-204911.zip`, captures `20261223-204328.7z` (release privée) : `native face keys verified`, puis `action icon replaced platform=1` (plafond de 12 lignes atteint). Croix, rond, carré PlayStation affichés (écran titre, Partie locale, sélection, cinématique, en jeu) **pour les deux vues**, comme prévu (choix global sur la manette du J1). **ZL/ZR restent Switch** (« ZL TIRER », « ZR ARROSER »). Aucun plantage. La manette Xbox n'est arrivée qu'à la ligne 2720 du log, après les premiers prompts.
- **Analyse exefs (bindb local, rien poussé)** :
  - action `main+0x40c7760` : les deux appelants (`0x40c7610` dans `0x40c7580`, `0x40d64b0`) passent en **x6 le joueur propriétaire du widget** (vtable +0x320 = GetOwningPlayer), transmis à `0x40cd940` → `0x40c9700` (touches liées à l'action **pour ce joueur**). Le jeu écrit ensuite la texture plateforme 3 (Switch) en dur pour les touches manette.
  - `GetPlayerControllerID` natif `main+0x31f5610` (trouvé via la table UFunction : nom `0x77918cf`, exec `0x2dbd5b0`) : `Player` (ULocalPlayer) à **PC+0x348**, `ControllerId` à **LP+0x100**.
  - lookup par touche `main+0x40c8420` : appelant widget `0x4658140` (x19 = widget, plateforme = `0x4c4f0` qui renvoie 3 en dur, ou 2 sans joueur), appelant Blueprint `0x40b3f34` sans joueur.
- **Build 2 (branche `test/native-prompts`)** :
  - `input.c/h` : `input_player_pad_family(player)` (famille des libellés de chaque manette, posée à l'ouverture, remise à 0 à la déconnexion/promotion) ;
  - `native_prompts.c` : joueur = ControllerId du propriétaire (action : x6 ; lookup : seulement si LR = `0x465836c`, on rappelle le vfunc +0x320 du widget x19 via `rt_call`) ; J2 avec manette propre et `button_icons = auto` → sa famille et sa disposition (`input_pad_layout_pick`) ; sinon icônes du J1 ;
  - gâchettes : alias `Gamepad_LeftTriggerAxis` / `Gamepad_RightTriggerAxis` (hypothèse : Enhanced Input lie les gâchettes en axes ; non prouvé), remplacement = première entrée du bouton physique qui a une texture pour la plateforme, `match_switch` ignore les clés inconnues au lieu d'abandonner ;
  - logs : `action icon replaced|kept ... player=N key=...`, `key icon replaced|kept` (24 lignes max par type), pour voir la raison si ZL/ZR restent Switch ;
  - gardes `recomp/native_prompts.py` étendues aux mots des appelants (x6, x19, vtable +0x320) et de `GetPlayerControllerID` (+0x348, +0x100) ; vérifiées sur le vrai `main` 1.0.5 (les deux cibles restent émises).
- Tests : C 259 cas PASS (-O0, -O1 UBSan trap, -O2 `-UNDEBUG`), dont J2 Xbox pendant que J1 PlayStation ; pytest `test_native_prompts.py`, `docs/check.py`, `cfg_rows.py` OK. Non vérifié : que le ControllerId du J2 vaut 1 dans le vrai jeu (le log le dira : `player=2`).

## 23/12/2026 — Prompts natifs : essai du build 2 (test-170fc8e) raté pour le J2, build 3 (Kiro)

- **Essai Sined** (`orbitals-diagnostic-20261223-214421.zip`, captures `20261223-214043.7z`) : les deux manettes branchées dès le départ (DualSense J1, Xbox One S « for player 2 »). Icônes PlayStation **encore des deux côtés**. Le log ne dit que `player=0`, c'est-à-dire joueur inconnu (le log affiche player+1) : la lecture du joueur a échoué à chaque fois. Aussi des `action icon kept ... key=?` : la texture Switch ne correspondait à aucune touche connue. Pas de capture avec ZL/ZR cette fois.
- **Cause** : le slot de vtable +0x320 du widget est **GetOwningLocalPlayer**, pas GetOwningPlayer (thunks Blueprint `main+0x26cbbb0` → +0x320, `main+0x26cbc40` → +0x318). x6 est donc déjà le **ULocalPlayer** : il fallait lire `ControllerId` à x6+0x100, pas passer par PC+0x348. Le build 2 lisait des données sans rapport avec le joueur (lectures protégées, aucun plantage).
- **Build 3** (`d6edf64`, build `test-d6edf64`, Tests CI OK) : `player_of` lit ControllerId à `lp+0x100` et logge une fois chaque nouveau local player (`native prompts: local player 0x... ControllerId N`). Garde `0x26cbbd8` ajoutée à la place de `0x31f5610`. Axes de stick (`Gamepad_Left2D/LeftX/LeftY`, idem Right) : la texture de la même touche pour la plateforme, sans passer par les bindings. Quand la touche est inconnue, le log donne son FName : `unknown key FName 0x...`.
- Tests : C 343 cas PASS (-O0, -O1 UBSan trap, -O2 `-UNDEBUG`), gardes OK sur le vrai `main`, pytest et docs OK.

## 23/12/2026 — Prompts natifs : essai du build 3 (test-d6edf64) (Kiro)

- **Essai Sined** (`orbitals-diagnostic-20261223-231949.zip`, captures `20261223-231459.7z`). La manette Xbox est encore arrivée tard (ligne 1876, après l'écran titre).
- **En jeu : bon.** Le J1 (DualSense) a ses icônes PlayStation (rond, carré, R2 ARROSER) et le J2 (Xbox) les siennes (B pour passer, X, RT LANCER LE GRAPPIN, LT TIRER). **Les gâchettes sont bonnes des deux côtés.** Log : `local player 0x8000a2e60 ControllerId 0`, puis `0x8001acb80 ControllerId 1` (ligne 6161, après la sélection des personnages). Le J2 a des lignes `action icon kept platform=2 player=2 key=...` alors que ses icônes Xbox sont bien affichées : cause non cherchée (peut-être déjà écrites par un autre chemin).
- **Menus : pas bon.** Dans « Partie locale » et la sélection des personnages, le panneau du J2 montre la croix PlayStation. Le log explique pourquoi : seul le local player 0 (J1) existe jusqu'à la ligne 6161, donc tous les widgets de ces écrans appartiennent au J1. Pour corriger, il faudrait trouver dans ces widgets l'index de l'emplacement (J1/J2) et le relier à la manette de ce joueur. Ce travail de rétro-ingénierie n'est pas fait.
- **Dessins des manettes** (Partie locale) : toujours Manette Pro / Joy-Con Switch. Sined a montré une photo d'écran avec une DualSense dessinée à la place (source inconnue). Liftoff a abandonné son essai sur ces dessins. Il n'y a pas de dessin PlayStation/Xbox connu dans la version Switch, et AGENTS.md interdit d'ajouter des images du jeu. Seule voie possible : des dessins originaux faits par le runtime (comme `glyph_draw.c`), à décider avec Sined.

## 23/12/2026 — Prompts natifs : build 4, diagnostic des menus et autres modes de jeu (Kiro)

- Sined choisit l'option A (icônes du J2 dans « Partie locale » et la sélection des personnages) et demande que ça marche aussi en LAN, en LAN par Internet, en Steam Remote Play Together et en ligne par navigateur.
- **Par mode** (raisonnement, non testé en jeu) :
  - LAN et LAN par Internet : chaque PC a un seul joueur local (ControllerId 0) et sa propre manette, donc le chemin du J1 suffit ;
  - Steam Remote Play Together : la manette d'un invité est une manette virtuelle SDL dans `extra[p]`, donc `input_player_pad_family` la lit comme une manette locale (libellés SDL, issus du type que donne Steam) ; un invité au clavier n'a pas de famille, donc icônes du J1 ;
  - navigateur : la page envoie maintenant le type de manette (d'après `gp.id` : 054c/playstation/dualsense/dualshock donne 2, 057e/nintendo/pro controller/joy-con donne 3, sinon 1) dans les bits 16-17 du champ boutons du paquet 0x11. `stream_win.c apply_input` le passe à `input_remote_pad_family` (nouveau, `input.c/h`), remis à 0 au départ du joueur. Une page restée en cache envoie 0, donc icônes du J1. Le JS de la page passe `node --check`.
- Build `test-ad1dc99` (`ad1dc99`, Tests CI OK). **Menus : diagnostic d'abord.** Le joueur propriétaire ne suffit pas (tout appartient au J1). L'action wrapper logge une fois par widget la chaîne de ses outers (UObjectBase : classe +0x10, nom +0x18, outer +0x20, confirmé par `IsA` `main+0x3e5fd0`), avec les noms donnés par le `FName::ToString` du jeu (`main+0x257070`, via le thunk `Conv_NameToString` `main+0x2eeaf50`, puis `FMemory::Free` `main+0xbf040`). Le widget se lit à l'entrée : x19 si LR = `0x40c7614`, `[x21+0xf0]` si LR = `0x40d64b4`. Mots vérifiés **au runtime** (pas dans `recomp/`), donc **pas de nouveau Set up**. Ligne : `native prompts: widget player=N platform=P: nom (classe) < nom (classe) < ...`, au plus 48 widgets.
- Suite : avec ces noms, associer le panneau du J2 au joueur 2 dans le build 5.

## 24/12/2026 — Diag « test 60 fps » : c'était la 0.7.4, Cloudflare remarche (Kiro)

- Diag `orbitals-diagnostic-20261224-001356.zip` (RTX 4080, i7-13700KF) : `Version: 0.7.4` (release stable), aucune option `STREAM_FPS` dans les réglages, flux à **30 fps** du début à la fin. Ce n'était donc pas le build 60 fps (`test-796dfe6`, base 0.7.3).
- Ce que le diag montre quand même : **Cloudflare marche** (tunnel en 4.9 s, nom résolu en 4 s). Le navigateur a rejoint plusieurs fois, en H.264 matériel NVIDIA, 720p à 4500 kb/s puis 1080p à 8000 kb/s, aller-retour de 9 à 32 ms, 0 image perdue ; en 1080p, 1.3 à 2.5 images/s écrasées avant l'encodage.
- `test/stream-60fps` est mis à jour avec `main` (merge sans conflit, aucun changement de `runtime/cpu`, `recomp`, `gamelib.h` ou `build.py` par rapport à main, donc **pas de Set up**). Nouveau build de test `test-e7bcbc5`. Test à faire : F1 > Jeu > images par seconde du flux = 60, H.264, le joueur au navigateur regarde Stats (fps dans le navigateur ≈ 60), et le log `frames/s: host 60 captured ... encoded`.


## 24/12/2026 — Illustrations de manettes dans « Partie locale » : prototype indépendant (teupu)

**Décision de Sined :** valider d'abord le build de Kiro en cours, puis proposer ce changement séparément. Ne pas modifier le build courant ni demander un essai supplémentaire pour les dessins avant son accord. L'objectif est automatique, **par joueur** : DualSense à gauche et Xbox à droite, l'inverse, deux manettes du même type, ou retour au dessin original pour Nintendo/famille inconnue. Suivre la manette effectivement attribuée au slot à la connexion, réattribution et déconnexion, pas une option globale ni le dernier périphérique du J1.

- Exemple montré par Sined : [commentaire Reddit de ChezThomas](https://www.reddit.com/r/onejailbreak/comments/1ych8aq/comment/19tqaq8swy345/) (vidéo WIP de 5 s, capture fournie par Sined : menu Partie locale avec illustration DualSense). La capture montre le résultat visuel, pas le mécanisme de sélection.
- Source retrouvée : [Cloudiny/orb-ps5-recomp, documentation native PlayStation UI](https://github.com/Cloudiny/orb-ps5-recomp/blob/15c21bc53aa5061c1c081616c9362a902d91afd5/docs/native-playstation-ui.md), [recette](https://github.com/Cloudiny/orb-ps5-recomp/blob/15c21bc53aa5061c1c081616c9362a902d91afd5/builder/assets/native_playstation_ui/recipe.json). Le port PS5 remplace **statiquement** les textures par une DualSense ; cette méthode seule ne répond pas à la demande de Sined.
- Quatre ressources lobby distinctes sous `Orbitals/Content/Orbitals/UI/textures/` : `T_UI_LobbyScreen_ControllerNS2Pro_L_Flipbook.uasset`, `T_UI_LobbyScreen_ControllerNS2Pro_R_Flipbook.uasset`, `T_UI_LobbyScreen_ControllerNS2_L_Flipbook.uasset`, `T_UI_LobbyScreen_ControllerNS2_R_Flipbook.uasset`. Chacune : atlas 1024 × 512 BGRA8, deux frames côte à côte, offset du payload legacy 136, taille uexp 2 097 312 octets, block height 16 dans la recette PS5. Recette vérifiée par son auteur pour dump v327680 et retoc UE5_6 ; ne pas supposer ces empreintes valables pour toute version. IMPORTANT : les noms L/R suggèrent des slots séparés, mais aucune preuve de ce sens en jeu pour l'instant ; vérifier la correspondance, ne pas l'utiliser comme axiome.
- Prototype original livré à Sined en privé : `Orbitals-Lobby-Artwork-prototype.zip`, SHA-256 `2e74a9150ad8c745355433dea51eae1837802a1a9bb4a3266897cdaf37718718`. Il contient `art/dualsense.svg`, `art/xbox.svg`, leurs PNG RGBA 1024 × 512 (deux poses sur deux frames de 512 × 512, transparentes), `artwork.py` reproductible (Inkscape/Pillow), `lobby_art.c/h`, `test_lobby_art.c`, `test_atlas.py`, les quatre empreintes source dans `recipe.json`, README d'intégration. Illustrations originales (SVG, générées avec assistance IA, GPL-3.0-or-later), aucun pixel ou asset du jeu dans le ZIP. Les maquettes montrées à Sined (PS/Xbox puis Xbox/PS dans le style Partie locale) lui plaisent ; **ce ne sont pas des captures en jeu**. ZIP et aperçus sont disponibles dans sa conversation privée, à transmettre à Kiro au moment choisi.
- Sélecteur C testé avec la déclaration réelle de `input.h` de `test/native-prompts` à `ad1dc994130fe306995124877ce0edb5a11d2322` :

```c
// SPDX-License-Identifier: GPL-3.0-or-later
// lobby_art.h
enum LobbyArt { LOBBY_ART_ORIGINAL, LOBBY_ART_XBOX, LOBBY_ART_DUALSENSE };
enum LobbyArt lobby_art_for_slot(int slot);
// lobby_art.c (inclut lobby_art.h et input.h)
enum LobbyArt lobby_art_for_slot(int slot) {
    if (slot < 0 || slot >= INPUT_MAX_PLAYERS) return LOBBY_ART_ORIGINAL;
    switch (input_player_pad_family(slot)) {
    case PAD_FAMILY_PLAYSTATION: return LOBBY_ART_DUALSENSE;
    case PAD_FAMILY_XBOX: return LOBBY_ART_XBOX;
    default: return LOBBY_ART_ORIGINAL;
    }
}
```

- Tests off-game : 152 assertions réussies en C (-O2 avec warnings fatals et -O1 UBSan trap) : les 25 couples de familles incluant aucune/Nintendo/inconnue, inversion, déconnexion et indices invalides. Atlases contrôlés RGBA 1024 × 512, deux frames isolées, transparence, pas de pixels hors de leur moitié. Cela ne valide que le sélecteur et les dessins, **pas** le binding graphique Unreal ni le hotplug réel. Aucun patch de runtime intégré, aucun EXE ou test gameplay produit.
- Intégration proposée une fois le build actuel de Kiro validé :
  1. Inspecter `WBP_FrontEnd_Lobby` et les widgets/ressources enfants : identifier l'index réel du slot J1/J2 (comme le diagnostic des prompts du build 4). Ne pas partir du seul `GetOwningLocalPlayer` puisqu'avant le jeu le J2 n'a pas d'ULocalPlayer propre. Vérifier si les textures L/R sont effectivement les slots, ou des variantes d'orientation/animation.
  2. Cibler uniquement ces images. Préférer une sélection de brush/texture par widget avec textures originales précréées. Si et seulement si l'identité de chacune des quatre ressources et son slot sont confirmés, possibilité d'un hook de texture upload/bind dans le runtime Vulkan avec cache par famille. Ne jamais remplacer globalement la même texture partagée ni se fier à la seule taille 1024 × 512. Préserver le dessin original pour tout cas non reconnu ; gardes exactes de version/identité, aucun fichier RomFS modifié, aucune donnée du jeu distribuée.
  3. Appeler `lobby_art_for_slot(slot)` selon l'attribution réelle des manettes ; réactualiser seulement si celle-ci change, conserver les UV des 2 frames, le glow/matériau et le rendu existants. Pas de modification des prompts en jeu, du schéma des réglages ni des autres modes dans ce patch. Option expérimentale tant que non validée.
  4. Vérifier en vrai menu les deux permutations, deux familles identiques, réattribution/déconnexion, fallback Nintendo et absence de régression des prompts. Ne pas imposer de nouveaux essais à Sined avant une solution prête ; respecter sa décision de séparer cette évolution du build de Kiro actuel.

## 24/12/2026 — Prompts natifs : essai du build 4 (test-ad1dc99), noms des panneaux, build 5 (Kiro)

- **Essai Sined** (`orbitals-diagnostic-20261224-003632.zip`) : en jeu, ça marche bien **en local, en Steam Remote Play Together** (manette de l'invité « Xbox Series X Controller for player 2 (a Remote Play guest's) ») **et en ligne par navigateur** (`input: remote player 2 holds an Xbox-style gamepad`, puis `local player ... ControllerId 1`). « Partie locale » et le choix des personnages : toujours les icônes du J1.
- **Chaînes d'outers loggées** (nom (classe), de l'icône vers le haut) :
  - Partie locale : `JoinInputIcon (WBP_OrbInputIcon_C) < WidgetTree < PlayerReadyWidget1|PlayerReadyWidget2 (WBP_FrontEnd_Lobby_Ready_C) < WidgetTree < WBP_FrontEnd_Lobby_C` ;
  - Choix des personnages : `OrbInputIcon < WidgetTree < MakiReady|OmuraReady (WBP_FrontEnd_CharacterSelect_Ready_C) < WidgetTree < WBP_FrontEnd_CharacterSelect_C` ;
  - Passer la cinématique synchronisée : `PromptInputIcon < WidgetTree < MakiPrompt|OmuraPrompt (WBP_SyncedSkipActionPrompt_C) < WidgetTree < SyncedSkipCutsceneButtons < ... WBP_BinkMediaOverlay_C` ;
  - tous ces widgets ont `player=1`. En jeu, `WBP_InteractionWidget_C` (outer : la GameInstance) et `WBP_InputPrompt_C` sous `WBP_DefaultHUDLayout_Player_C` ont bien `player=2` pour le J2.
- **Build 5** (runtime seul, **pas de Set up**) : `init_names` résout aussi les FNames `PlayerReadyWidget1/2`, `MakiReady/OmuraReady` et `MakiPrompt/OmuraPrompt` (FName du jeu en mode Find ; un nom en double est ignoré). Quand le widget appartient au J1, `panel_player` lit outer → outer → FName (+0x18, 8 octets) et, si c'est un de ces panneaux, prend son joueur. Log : `native prompts: menu panel of player N`. **Hypothèse** : Maki = J1, Omura = J2 (au départ du choix des personnages). Si les joueurs échangent les personnages, ces panneaux montrent les icônes de l'autre joueur. Pour lire le vrai choix, il faudrait le lire dans l'état des joueurs (`PlayerCharacterSelection`, réflexion UE), travail non fait.
- Sined dit que l'autre IA a laissé des pistes dans la mémoire partagée : **rien trouvé** dans `docs/ai-memory.md` sur `main` (dernier commit #209), ni sur les autres branches, ni dans la release privée. À redemander.
- Tests : C 350 cas PASS (dont les 6 panneaux et un panneau inconnu), `docs/check.py` OK.

## 24/12/2026 — Essai 60 fps (test-e7bcbc5) resté à 30, build combiné prompts + 60 fps (Kiro)

- Diag `orbitals-diagnostic-20261224-005441.zip` (`Version: 0.7.4-25-ge7bcbc5`, le bon build) et capture du navigateur : le flux est resté à **30 fps** (`H.264 1920x1080 30 fps at 8000 kb/s`). `STREAM_FPS` n'est ni dans `orbitals.ini` ni dans les réglages loggés : l'option n'a pas été mise à 60 (le passage à 60 rouvre l'encodeur et logge `... 60 fps ...`). Sur la capture, l'overlay du jeu affiche 22/46 fps (génération d'images 2x), donc à 60 le flux plafonnerait à environ 46 images/s sur cette scène.
- Lien Cloudflare en 4.7 s, nom résolu en 1 s, aller-retour de 9 à 29 ms, 0 image perdue.
- Lu dans la mémoire : l'entrée de teupu sur les dessins de manettes par joueur (prototype hors build). Sined a décidé de l'intégrer **après** la validation des prompts, donc rien de cela dans ce build.
- Sined demande un seul build pour les deux tests : branche `test/prompts-and-60fps` = `test/native-prompts` (build 5) + `test/stream-60fps` + `main`. Le code du jeu est le même que celui des builds prompts, donc pas de Set up sur la copie déjà préparée pour les prompts (`d6edf64` ou plus récent). Seuls conflits : la mémoire et `docs/environment-variables.md`, régénéré. JS de la page OK (`node --check`), `docs/check.py`, `cfg_rows.py`, `test_ui_text.py`, `test_native_prompts.py` OK.

## 24/12/2026 — Essai du build combiné (test-e79e390) et build 6 (Kiro)

- **Prompts, vieux PC** (`orbitals-diagnostic-20261224-021932.zip`, captures `20261224-021423.7z`) : mieux. « Partie locale » donne enfin ⓧ au J1 et Ⓐ au J2 (`menu panel of player 2`). Le choix des personnages est bon tant que Maki = J1. **Quand les personnages sont échangés** (capture 6 : « JOUEUR 2 » sur Maki), les icônes ne suivent pas, comme l'hypothèse de nom le laissait prévoir.
- **60 fps, RTX 4080** (`orbitals-diagnostic-20261224-022646.zip`) : marche, mais le navigateur reçoit 30 à 60 fps selon la scène. Log : `H.264 1920x1080 60 fps`, **58-60 captures/s mais 13-26 écrasées** dans la file à 2 places, **34-44 encodées/s** (5.3 ms chacune). Le goulot n'est donc pas l'encodeur. Cause probable : l'attente de cadence (écart des `show_ns`, accepté jusqu'à 50 ms) retenait l'encodeur pendant que les paires d'images arrivaient.
- **Analyse exefs (réflexion UE)** :
  - `AOrbFrontEndPlayerState` (StaticClass `main+0x4451c40`, global `0x9d11730`) : `PlayerCharacterSelection` à +0x368 (params `main+0x88720f0`), `bCharacterSelectReadyState` à +0x4a0 ;
  - `AOrbBasePlayerController` (StaticClass `main+0x440ad90`, global `0x9d0e570`) : `MainCharacterEnum` à +0x7c0 (params `main+0x8816748`) ;
  - `AController::PlayerState` à +0x2b0 (params `main+0x83da4f0`), `UPlayer::PlayerController` à +0x30 (params `main+0x84f1df8`) ;
  - enums `EPlayerCharacter` / `EOrbitalsPlayerCharacter` : None 0, Maki 1, Omura 2 ;
  - FPropertyParams du jeu : nom +0, RepNotify +8, flags +16, flags de génération +24, ObjectFlags +28 (0x45), ArrayDim u16 +48, **Offset u16 +50** ;
  - noms de classe : chaînes UTF-16 dans le GetPrivateStaticClass (adrp+add) qu'on retrouve par les FClassParams.
- **Build 6** (runtime seul, pas de Set up) :
  - `p1_character` : LP du J1 (x6) → PC (+0x30, vérifié par PC+0x348 == LP) → PlayerState (+0x2b0) ; s'il est `OrbFrontEndPlayerState` (IsA comme `main+0x3e5fd0`), lire `PlayerCharacterSelection`, sinon `MainCharacterEnum` du PC s'il est `OrbBasePlayerController`. Les panneaux Maki*/Omura* reviennent à J1 si c'est son personnage, sinon au J2 ; si le personnage est inconnu, on garde Maki = J1. Les offsets sont vérifiés au runtime **dans les tables de réflexion elles-mêmes** (u16 +50) et dans les mots des getters. Log : `native prompts: player 1 plays Maki|Omura` ;
  - 60 fps : l'attente de cadence est plafonnée à une période 60 Hz, et supprimée quand une autre image attend déjà. Nouveau compteur dans `frames/s` : `(… ms each, N paced)`.
- Tests : C 358 cas PASS (dont l'échange des personnages, sur des tables et classes fabriquées), `docs/check.py` OK. `stream_win.c` n'a pas compilé en local (en-têtes opus et vpx absents), seulement en CI.

## 24/12/2026 — Essai du build 6 (test-7472999) : 30 s de retard à 60 fps, personnages toujours faux ; build 7 (Kiro)

- Diag `orbitals-diagnostic-20261224-030424.zip` (RTX 4080 ; J1 manette Xbox Series X, J2 au navigateur `holds a PlayStation gamepad`).
- **60 fps** : le correctif de cadence marche côté hôte (60 captures, 0 écrasée, 60 encodées, `~34 paced`/s). Au premier passage du navigateur, 60 reçues, décodées et affichées. Au dernier, le navigateur reçoit et décode 57-60 images/s mais **n'en affiche que 46-51**, et sa file de décodage monte à **108, 192 puis 278 images** : d'où les ~30 s de retard que voit Sined. La file n'était bornée nulle part.
- **Choix des personnages** : aucune ligne `player 1 plays` ni `character data not found`. `p1_character` a donc échoué en route sans rien logguer. Le panneau d'Omura reste au J2 par défaut.
- **Build 7** (`test-3e82f6c`, Tests CI OK ; runtime seul, pas de Set up) :
  - page : si `vdec.decodeQueueSize > 20` (les essais sains montaient jusqu'à 15), les images intermédiaires sont sautées jusqu'à l'image clé suivante, demandée tout de suite (`kf`, au plus toutes les 500 ms). Au 3e décrochage, la page envoie `{"type":"slow"}` et l'hôte repasse ce navigateur à 30 fps (`C.slow`, remis à 0 à chaque connexion ; log `stream: the browser's decoder falls behind at 60 frames a second: 30 for this browser`). Le retard reste donc borné à environ 1/3 s. JS vérifié avec `node --check` ;
  - personnages : `p1_character` logge la raison d'un échec, une fois par raison (`player 1's character unknown: ... (adresses)`), essaie aussi le 2e global de classe (`0x9d11728`, getter `main+0x4453d70`, mots vérifiés), et retrouve le contrôleur parmi les mots du local player comme le pointeur dont le Player (+0x348) est ce local player, si +0x30 n'est pas le bon (log `the local player's controller is at +0x...`).
- Tests : C 358 PASS, `docs/check.py` OK.

## 24/12/2026 — Essai du build 7 (test-3e82f6c) (Kiro)

- Diag `orbitals-diagnostic-20261224-033114.zip` (RTX 4080 ; J1 Xbox Series X, J2 au navigateur avec une manette PlayStation, `STREAM_FPS = 60`, 1080p).
- **60 fps** : la file bornée a marché comme prévu. Au début, 48 images reçues/s, dont 13.2 sautées en attente d'une image clé, 35 décodées, file jusqu'à 21. Puis `the browser's decoder falls behind at 60 frames a second: 30 for this browser`, et ensuite 30/30/30 avec une file à 0, **sans retard**. Le navigateur de l'ami ne suit pas le 1080p à 60 (déjà 46-51 affichées/s au build 6). À essayer : `stream_quality = 720p` avec `stream_fps = 60`, sans nouveau build.
- **Choix des personnages** : la chaîne du build 7 marche jusqu'au PlayerState (`OrbFrontEndPlayerState` reconnu, contrôleur trouvé à +0x30). Mais à l'entrée de l'écran, `PlayerCharacterSelection` (+0x368) vaut **0** (`no character chosen`) : rien n'est encore choisi, d'où le défaut Maki = J1, qui est juste à l'entrée. **Vrai blocage** : les icônes des panneaux `MakiReady`/`OmuraReady` ne sont demandées qu'à l'entrée de l'écran. Le log n'a plus aucun appel du wrapper d'action pendant l'échange des personnages, jusqu'au jeu. Le jeu ne redemande pas l'icône quand les joueurs échangent, ce qui est normal sur Switch où les deux icônes sont identiques, et le wrapper ne peut rien y changer. Pour suivre l'échange, il faudrait forcer le rafraîchissement des icônes de ces panneaux sur le thread du jeu (pistes : la fonction `SetupInputIcons`, le délégué `OnInputIconUpdated`), un travail plus risqué. En partie, la PS n'est plus front-end et le PC n'est pas reconnu `OrbBasePlayerController` (`the controller is no Orbitals one`), donc les invites de cinématique gardent aussi le défaut par nom.
- Tout le reste des prompts est validé par Sined : en jeu en local, en Steam Remote Play Together, au navigateur, et dans « Partie locale ».

## 24/12/2026 — 60 fps : Chrome suit, Firefox ne suit pas le 1080p (Kiro)

- Diag `orbitals-diagnostic-20261224-034318.zip` (build 7 `test-3e82f6c`, RTX 4080). Test de Sined :
  - **Chrome 720p60** : 52-60 images/s reçues, décodées et affichées, file à 0, aller-retour de 8 à 10 ms ;
  - **Chrome 1080p60** (changement de qualité en direct) : 51-55 images/s, file à 0-2, aucun problème ;
  - **Firefox 1080p60** : 54 reçues, 11.5 sautées en attente d'une image clé, 42 décodées, file jusqu'à 21, puis `falls behind ... 30 for this browser`, et ensuite 30/30/30 sans retard.
- Conclusion : c'est **le décodeur H.264 de Firefox** qui ne suit pas le 1080p à 60. Le retour automatique à 30 fps fait son travail, sans retard. Le 60 fps du build 7 est validé côté hôte et dans Chrome. À noter dans les notes de version : avec Firefox, préférer le 720p ou garder 30 fps. Le 720p60 dans Firefox n'est pas testé.

## 24/12/2026 — Passation à Kiro pour l’échange de personnages et les photos (Codex)

Le build Windows local part de `3e82f6c` (`test/prompts-and-60fps`) et conserve l’identifiant du code du jeu
`4356f5935fd25ee0`. Les diagnostics `030424` et `033114` montrent qu’après l’échange, le libellé sous Maki passe à
Joueur 2 tandis que son bouton « Prêt ? » garde le A Xbox de J1. Le premier calcul native prompts arrive quand
`PlayerCharacterSelection` vaut encore `0`. Au moment de l’échange, il faut actualiser le bouton que le widget a déjà mis en cache.

### Lire les cartes que le menu affiche

Les adresses suivantes ont été vérifiées sur l’ExeFS Orbitals 1.0.5 (`d6efcc0a51c1c792`).

| Dans le jeu | Rôle |
|---|---|
| Écran `UOrbFrontEndCharacterSelectScreen` +`0x818`/`0x820` | `PlayerOneSelectionCard` / `PlayerTwoSelectionCard`, les cartes de J1 et J2. `main+0x4639f20` les associe aux états joueurs. Paramètres de réflexion `main+0x88690e0` / `0x8869120`. |
| Carte +`0x378`/`0x388` | État visuel / personnage. `main+0x463d860` écrit le personnage (`1` Maki, `2` Omura) et l’état. Le build traite les états `1` et `3` comme affichés. L’état `2` est écrit par `main+0x463c7c0` lors d’une désélection. |
| Écran +`0x7f8`/`0x800` | Panneaux natives `MakiReady` / `OmuraReady`. Paramètres de réflexion `main+0x8868fe0` / `0x8869020`. |
| `main+0x463bf00` | Callback du délégué de changement. À `main+0x463a098`, le jeu prend son adresse pour l’abonner au délégué du PlayerState (+`0x410`). Le callback appelle la mise à jour des cartes avant de revenir. |
| `main+0x40c7580` | Setter du widget `OrbInputIcon`. Appeler avec `x0 = widget`, `x1 = action` lue dans `widget+0x398`. Le setter repasse par les prompts natifs et recrée le brush effectif. |

- Dans `runtime/core/boot/boot.c` et `version.c/h`, garder les deux points d’entrée de cycle de vie, `main+0x4639770`
  et `main+0x463a580`, vérifiés dans les slots `+0x530` et `+0x540` de la vtable `main+0x88697a8`. Avant l’activation,
  établir l’identité de l’écran et l’ordre initial. Après l’activation, lire les cartes une fois pour couvrir l’initialisation
  qui appelle le callback directement. À la désactivation, vider les références du seul écran qui se ferme.
- Enregistrer aussi le callback avant `hostfn_seal()` après contrôle des mots à l’abonnement et en tête des fonctions,
  des accès des cartes et du setter, et des offsets de propriété (`u16` à `FPropertyParams+50`). `rt_register_guest_hook`
  dans `runtime/cpu/dispatch.c` et `runtime/core/base/host.h` garde le `GuestFn` recompilé original et vide uniquement la
  case dense de cette entrée avant de sceller la table. Le chemin lent retrouve le wrapper dans le registre host. Les appels
  indirects passent par le wrapper. Il appelle l’original, puis relit les cartes sur le thread du jeu. Si l’entrée recompilée
  manque, le hook est ignoré avec un log. Cette approche réutilise le DLL préparé.
- Dans `runtime/ui/glyphs/native_prompts.c` et `glyphs.h`, publier en atomique le joueur à gauche (`0` pour J1, `1` pour J2).
  Le portrait de Maki est à gauche. Si la carte de J1 affiche Omura, J2 est donc à gauche. Si seule la carte de J2 est
  valide, déduire le côté depuis celle-ci. Deux cartes vides ou deux cartes indiquant momentanément le même personnage
  conservent le dernier ordre cohérent. Utiliser cet ordre pour `MakiReady` et `OmuraReady`, en gardant la résolution déjà
  utilisée par les prompts du lobby, de la cinématique et du jeu.
- Au premier calcul natif, retenir l’`OrbInputIcon` de chacun des deux panneaux en vérifiant la chaîne
  `icône → WidgetTree → panneau → WidgetTree → écran` et l’égalité du panneau avec le membre correspondant de l’écran.
  Quand l’ordre change, le publier **avant** de repasser dans le setter des deux icônes déjà créées. Revérifier leur
  appartenance à l’écran, les flags de destruction et la lisibilité de l’action. Encadrer `rt_call` par une sauvegarde et
  une restauration de `Cpu`. Après fermeture ou reconstruction, ignorer une référence périmée. Le log attendu est
  `character select: Maki=J2 Omura=J1 (2 ready prompts refreshed)` puis l’inverse au retour.

### Photos utilisées dans le build

| DualSense | Xbox One |
|---|---|
| ![Photo de la DualSense](../runtime/ui/glyphs/pad-dualsense.png) | ![Photo de la manette Xbox One](../runtime/ui/glyphs/pad-xbox.png) |

Les deux PNG 340 × 316 RGBA incluent la transparence, le contour crème et l’ombre. Conserver les crédits et licences dans
les archives distribuées. [Crédits des photos](../runtime/ui/glyphs/controller-photos.txt)

Dans `runtime/ui/glyphs/pad_icons.cpp/h`, embarquer ces deux PNG par `#embed`, les décoder avec le stb_image existant et
les copier dans deux rectangles de l’atlas ImGui avant son upload Vulkan. Rafraîchir leurs UV avec l’atlas. Dans
`runtime/ui/menu/menu.cpp/h`, créer les entrées de l’atlas à la première ouverture du choix des personnages et dessiner
chaque photo selon `input_player_pad_family` du joueur associé au portrait. Utiliser l’ordre atomique partagé avec les
boutons. Le rendu ne déréférence aucun objet Unreal. Le build dessine uniquement pendant cet écran et masque les photos
quand F1 est ouvert. Ajouter `controller-photos.txt` aux entrées de licences de `tools/build/release.py`.

### Vérification pour la reprise

- En local, compiler le runtime Windows x64, puis vérifier que `orbitalgame.id` contient `4356f5935fd25ee0`.

  ```sh
  uv run tools/build/build.py --target windows --dist --runtime-only
  uv run pytest -q tests/test_native_prompts.py tests/test_ui_text.py
  ```

- Étendre `tests/c/native_prompts_test.c` avec deux cartes, deux panneaux et deux icônes synthétiques. Simuler les deux
  permutations, un état transitoire conflictuel et une référence de panneau périmée. Vérifier les deux textures après
  chaque échange, l’ordre lu par les photos, le nombre de rafraîchissements et la restauration des registres.
  Le build local a passé ces contrôles en `-O2` et avec UBSan trap, plus les 358 cas existants et 22 tests Python.
- Le démarrage sous Wine avec le vrai ExeFS confirme `character select: selection-change hook enabled`. Le scénario
  à rendu nul s’arrête à l’interface d’engagement. Il reste à observer l’échange dans le vrai menu sur Windows en un
  seul essai, en gardant `native_prompts = 1`, puis en échangeant Maki et Omura et en revenant à l’ordre initial.
  À chaque fois, le bouton « Prêt ? » et la photo doivent tous deux suivre le libellé « Joueur 1 » ou « Joueur 2 ».

## 24/12/2026 — Build 8 : échange de personnages d'après le plan de Codex, icônes natives par défaut (Kiro)

- Décisions de Sined : (1) faire le suivi de l'échange de personnages ; (2) les photos de manettes vont sur l'écran « Partie locale » (fond rouge, les deux manettes), **pas** sur le choix des personnages ; (3) icônes natives **activées par défaut**, 60 fps **désactivé par défaut**.
- Vérifié dans l'exefs avant d'écrire : paramètres de réflexion `MakiReady` +0x7f8, `OmuraReady` +0x800, `PlayerOneSelectionCard` +0x818, `PlayerTwoSelectionCard` +0x820 ; slots +0x530/+0x540 de la vtable `main+0x88697a8` = `main+0x4639770`/`main+0x463a580` ; `adr x2, main+0x463bf00` à `main+0x463a098`. Carte : `strb` du personnage à +0x388 (`main+0x463df98`) et de l'état à +0x378 (1 si Maki, sinon 3 ; `main+0x463c7c0` écrit 2). Le callback `main+0x463bf00` reçoit x0 = écran, x1 = PlayerState, puis lit le PC (vfunc +0x318) et son PlayerState (+0x2b0, IsA `OrbFrontEndPlayerState`) : confirme +0x2b0. L'init appelle aussi le callback **en direct** (`bl` à `main+0x463a060`), donc sans passer par le hook.
- **Build 8** (runtime seul, **pas de Set up** : rien dans `runtime/cpu/*.h` ni `recomp/`) :
  - `rt_register_guest_hook(addr, hook, &original)` : déclaré dans `core/base/host.h` (pas dans `cpu/dispatch.h`, pour garder l'ID du jeu), défini dans `cpu/dispatch.c`. Avant le scellement de la table, la case de la fonction est vidée et le hook mis dans le registre host ; seuls les appels indirects passent par lui ;
  - `native_prompts_boot()` (appelé dans `boot.c` avant `hostfn_seal`) vérifie 13 mots et offsets dans l'image chargée, puis accroche `main+0x463bf00`. Sinon, log `character screen not recognised` ;
  - `panel_player` : pour `MakiReady`/`OmuraReady`, retrouve l'écran (panneau < WidgetTree < écran, vérifié par écran+0x7f8/0x800 == panneau), lit les deux cartes et publie `maki_player` (log `character select: Maki=Jx Omura=Jy`). Une carte vide, ou les deux sur le même personnage, garde l'ordre précédent. Retient aussi les deux icônes « Prêt ? ». `MakiPrompt`/`OmuraPrompt` (cinématique) utilisent le dernier ordre publié, sinon `p1_character`, sinon le nom ;
  - le hook appelle d'abord l'original, puis, si l'ordre change, rappelle le setter du jeu `main+0x40c7580(icône, [icône+0x398])` pour les deux icônes, en vérifiant la chaîne icône → panneau → écran et les ObjectFlags (0x18000), avec sauvegarde et restauration de `Cpu`. Log `(... N ready prompts refreshed)` ;
  - `ORBITALS_NATIVE_PROMPTS` actif sauf `0`, ligne de réglage `{"NATIVE_PROMPTS","1","0|1",LIVE}` (section input). `STREAM_FPS` reste à 30 par défaut.
- Tests : C 370 cas PASS (ordre par les cartes, dans les deux sens ; état transitoire ; carte vide ; invites de cinématique), pytest (126 passés, hors tests de dossier/setup qui demandent un compilateur récent), `cfg_rows.py`, `docs/check.py`. Le rafraîchissement par `rt_call` n'est pas couvert par le test C (le stub ne sait pas appeler le setter) ; il reste à voir en jeu.
- Pas encore fait : les photos sur « Partie locale ». Codex donne les quatre textures du lobby (`T_UI_LobbyScreen_ControllerNS2Pro_L/R_Flipbook`, `..._NS2_L/R_...`, 1024 × 512, 2 frames). Il faut d'abord identifier ces textures à l'exécution, par un diagnostic.

## 24/12/2026 — Essai du build 8 (test-b6dd5d0) : rien sur l'échange ; build 9 diagnostic (Kiro)

- Diag `orbitals-diagnostic-20261224-042602.zip` (vieux PC, DualSense J1 et Xbox J2 via Steam Input). **Aucune ligne `character select`**, ni `not recognised`. Les panneaux sont restés à l'ordre par défaut (`menu panel of player 2`), et `p1_character` voyait encore `no character chosen` à l'entrée. Sur succès, le build 8 ne loggait ni l'accroche ni l'appel du hook : on ne sait donc pas si le callback est passé par le hook, ni ce que valaient les cartes.
- Vu dans l'exefs : l'écran parcourt ses PlayerStates. Pour chacun, il appelle le callback **en direct** (`bl main+0x463bf00` à `0x463a060`), puis abonne `0x463bf00` au délégué PS+0x410 et `main+0x463c190` au délégué PS+0x460 (adr à `0x463a0cc`). `0x463c190` lit le personnage (`main+0x4591330(PS)`) et touche +0x800 (OmuraReady).
- **Build 9** (runtime seul) : accroche aussi `main+0x463c190` (mots vérifiés), logge `dispatch: guest function 0x... hooked` et `native prompts: character screen recognised: its two callbacks hooked`. Logge les 16 premiers appels des callbacks et les 4 premières demandes d'icône « Prêt ? », avec l'état et le personnage des deux cartes (`native prompts: selection changed|ready changed|Maki's Ready icon asked: screen ..., card 1 state S character C, card 2 ...`).

## 24/12/2026 — Essai du build 9 (test-6dea0a8) et build 10 : les thunks UFunction (Kiro)

- Diag (vieux PC) : `character screen recognised: its two callbacks hooked`, `dispatch: guest function 0x700463bf00 hooked` et `0x700463c190 hooked`. Pendant l'échange, **aucun appel des deux hooks**. À l'entrée de l'écran, les icônes « Prêt ? » sont demandées avec les deux cartes en état 2 et personnage 0 (vides).
- Cause trouvée dans l'exefs : `main+0x463bf00` est aussi appelé **en direct** par `main+0x444cc10`, le thunk UFunction **`execUpdateCharacterSelection`** (entrée de table native `0x8868dd0`, nom `UpdateCharacterSelection`). Le délégué est donc dynamique : ProcessEvent appelle le thunk par pointeur, et le thunk fait `bl 0x463bf00`. Même chose pour `main+0x463c190`, via le thunk **`execOnPlayerReadyUp`** `main+0x444c810` (`bl` à `0x444c8d4`). `0x463bf00` appelle `0x463c9a0` (bl à `0x463c10c`), qui appelle le mise-à-jour des cartes `main+0x463d860`.
- **Build 10** (`test-b2f35f5`) : accroche aussi les deux thunks (x0 = l'écran ; mots vérifiés au boot). Log `native prompts: UpdateCharacterSelection|OnPlayerReadyUp: screen ..., card 1 state ... character ...` (32 lignes au plus), puis `character select: ... (N ready prompts refreshed)` si l'ordre change.

## 24/12/2026 — Build 10 (test-b2f35f5) : l'échange de personnages est suivi (Kiro)

- Diag `orbitals-diagnostic-20261224-050621.zip` (vieux PC, DualSense J1, Xbox J2), captures 1 à 4 : **marche**. Les thunks sont appelés à chaque mouvement de curseur (`UpdateCharacterSelection`) et à chaque « prêt » (`OnPlayerReadyUp`), avec les cartes à jour. Log : `character select: Maki=J2 Omura=J1 (2 ready prompts refreshed)` à l'échange, puis `Maki=J1 Omura=J2 (2 ready prompts refreshed)` au retour. Capture 4 (J2 sur Maki, J1 sur Omura) : Ⓐ Xbox sous Maki, ⓧ PlayStation sous Omura.
- Séquence des cartes vue : vide (2/0) → J1 pose Maki (1/1) → J2 pose Omura (3/2) → les deux se lèvent (2/x) → J2 sur Maki (1/1), etc. Une carte en état 2 est ignorée, comme prévu.
- Reste non vérifié : « Maintenir pour passer » en cinématique après un échange (le dernier ordre publié devrait servir). À faire ensuite : les photos de manettes sur « Partie locale », puis la PR de la 0.7.5 (icônes natives actives par défaut, 60 fps désactivé par défaut).

## 24/12/2026 — Photos des manettes sur « Partie locale » : build 11 diagnostic (Kiro)

- Sined : faire les photos **avant** la PR de la 0.7.5, « pour avoir un build parfait ».
- Ce qu'on sait : Codex donne, d'après la recette du port PS5, quatre textures du lobby (`T_UI_LobbyScreen_ControllerNS2Pro_L/R_Flipbook`, `T_UI_LobbyScreen_ControllerNS2_L/R_Flipbook`), 1024 × 512, deux frames côte à côte, BGRA8 sur PS5. Sur Switch 2, on ne sait pas encore quels uploads ce sont, ni leur format. Le runtime voit chaque texture au moment de son upload Vulkan (`vk_tex_upload.c upload`, le crochet de `glyphs_apply` pour les formats non compressés).
- **Build 11** (`test-7d029e0`, Tests CI OK, runtime seul) : `runtime/ui/glyphs/lobby_art.c` `lobby_art_seen()`, appelé au niveau 0 de chaque texture non compressée. Pour chaque texture de 1024 × 512 ou 512 × 1024, log unique `lobby art: WxH texture 0x... format 0x.., level 0 hash ...`. Avec `ORBITALS_DIAGNOSTIC`, les RGBA8/BGRA8 sont enregistrées en PNG (`lobby-art-<adresse>-<hash>.png`, au plus 24) dans le dossier de captures du run (`diag_session_path()`, nouveau dans `core/diag/capture.c/h`). Rien n'est modifié à l'écran. Les textures compressées (ASTC/BC) ne passent pas par ce crochet : si les quatre n'apparaissent pas, c'est qu'elles sont compressées.

## 24/12/2026 — Essai du build 11 (test-7d029e0) : textures du lobby trouvées (Kiro)

- Diag `orbitals-diagnostic-20261224-053033.zip` (vieux PC). Sur « Partie locale », 4 textures **1024 × 512 au format 0x9c (BGRA8 sRGB, non compressé)** sont envoyées à l'apparition de l'écran (lignes 1846-1882) : `0xf4be20000` hash `1ef7edd3aaa10b95`, `0xf4e420000` hash `1e971881be1605f7`, `0xf4e820000` hash `5b60893df9656036`, `0xf4d020000` hash `2d16fb231310922f`. Aussi une 512 × 1024 `0xf4e620000` (`491f341292de4be1`), et plus tard une autre 1024 × 512 `0xf4bc20000` (`5e19b1f389aad482`, ligne 3680, après la capture 1). Les adresses changent d'un lancement à l'autre ; les hashes non.
- Captures : avant que J2 rejoigne, J1 a la Manette Pro de face (sans halo) et J2 les Joy-Con dans leur grip. Quand un joueur est prêt, sa manette passe **de biais** avec un halo (rose pour J1, bleu pour J2). Les deux frames de l'atlas sont donc probablement la pose de face et la pose de biais ; le halo vient sans doute d'un matériau à part.
- Les PNG enregistrés ne sont pas dans le diag (l'outil ne prend que les captures F9). Demandé à Sined : le dossier `captures/20261224-052848` en 7z, pour savoir quel hash correspond à quelle image (Pro/Joy-Con, gauche/droite).
- Le format non compressé permet de remplacer les texels au même endroit que la feuille d'icônes (`vk_tex_upload.c`, crochet `glyphs_apply`), avec un nouvel upload quand la manette d'un joueur change (comme `vk_glyphs_redo`).

## 24/12/2026 — Photos des manettes sur « Partie locale » : build 12 (Kiro)

- PNG du build 11 reçus (`20261224-052848.7z`). Les six textures 1024 × 512 / 512 × 1024 du lobby :
  - `1ef7edd3aaa10b95` = Manette Pro, côté gauche (J1) : de face, et de biais (+7.8° d'après les moments de l'alpha) ;
  - `5e19b1f389aad482` = Manette Pro, côté droit (J2, envoyée quand le J2 rejoint avec une manette) : de face, et de biais (-9.5°) ;
  - `1e971881be1605f7` = Joy-Con dans leur grip, côté droit (J2 avant de rejoindre). Son contour donne -40.6°, donc on garde -9.5° ;
  - `2d16fb231310922f` = effets (cercles, éclairs) ; `5b60893df9656036` = traînées ; `491f341292de4be1` (512 × 1024) = 8 silhouettes blanches (le halo de la manette prête, qui garde la forme de la Manette Pro) ;
  - le grip Joy-Con gauche n'a pas été vu sur PC.
- **Build 12** (`test-43393e4`, Tests CI OK, runtime seul) : `lobby_art.c` `lobby_art_apply()`, au même crochet que `glyphs_apply` (BGRA8/BGRA8 sRGB 1024 × 512, reconnue par le hash FNV-1a de son niveau 0). Pour le joueur du côté, si `input_player_pad_family` donne PlayStation ou Xbox, chaque frame de 512 est redessinée : photo (`pad-dualsense.png`, `pad-xbox.png`, intégrées par `#embed`, décodées par le stb_image de `launcher_image.cpp`) ajustée à la boîte des texels opaques du dessin, tournée dans la 2e frame. Sinon, dessin d'origine. `vk_tex_upload.c` garde les adresses reconnues, et `vk_glyphs_due/redo` les renvoie quand `lobby_art_generation()` change (familles J1/J2, réglage). Coupé avec `ORBITALS_NATIVE_PROMPTS=0`. `controller-photos.txt` est copié dans `licenses/` des deux releases (`tools/build/release.py`). Le diagnostic du build 11 (dump PNG, `diag_session_path`) est retiré.
- Vérifié hors jeu : un harnais local (pas dans git, il lit les textures du jeu) applique `lobby_art_apply` aux PNG de Sined. Les hashes correspondent, et le rendu des 3 textures × 2 photos est bon (photos de même taille et à la même place que les dessins). Non vérifié : en jeu, le renvoi au branchement d'une manette, le halo.

## 24/12/2026 — Build 12 (test-43393e4) validé, PR #224 (Kiro)

- Sined : « fonctionne bien » (`orbitals-diagnostic-20261224-054902.zip`, captures `20261224-054638.7z`). Partie locale : DualSense à gauche (J1), Xbox à droite (J2), y compris en pose « prêt » avec le halo rose ou bleu. Le J2 débranché redonne la Manette Pro d'origine (`keeps the game's drawing`), et au rebranchement l'Xbox revient, sans relancer le jeu.
- PR #224 `test/prompts-and-60fps` → `main` : icônes natives activées par défaut, photos du lobby, 60 fps du navigateur optionnel. **Les joueurs devront refaire Set up** (nouvel ID du jeu). Ensuite, la 0.7.5 selon la procédure habituelle (CHANGELOG, READMEs avec la note Firefox → 720p, tag, notes).

## 24/12/2026 — Release 0.7.5 publiée (Kiro)

- PR #224 fusionnée (icônes natives par joueur activées par défaut, photos du lobby, 60 fps du navigateur optionnel), puis PR #226 (CHANGELOG `## [0.7.5] - 2026-12-24`, README.md et README.fr.md : version, nom du zip, ligne 60 fps avec la note Firefox → 720p, phrase sur les icônes de chaque joueur, notes de version). Tag `v0.7.5` sur `1b2c8b0`, `publish.yml` réussi (run 51513289382), notes générées par `tools/build/notes.py` et mises dans la release : https://github.com/sinedgiveaways/Orbitals-Together/releases/tag/v0.7.5 (`orbitals-together-0.7.5-windows-x64.zip`).
- Contient aussi le correctif mémoire du Set up (#201, `23eb22f`), absent de la 0.7.4. **Set up obligatoire** pour tous (nouvel ID du jeu).
- Problèmes connus listés : manettes Nintendo non essayées, halo à la forme de la Manette Pro, invite de cinématique après un échange non essayée, plus ceux de la 0.7.4.

## 24/12/2026 — README : partie 4 « Fonctionnalités » (Kiro)

- Texte de la liste validé par Sined (sans les icônes par joueur, sans les photos, sans le diagnostic, sans « expérimental » pour la coop par Internet). Ajouté en partie 4 de `README.fr.md` et, traduit, en `## 4. Features` de `README.md`. Les parties suivantes passent de 4-10 à 5-11, avec le sommaire, les ancres et les renvois (« partie 5/6 » devient 6/7 ; le renvoi « partie 8 » vers « Forker », déjà faux, devient 10). Les noms de menus ont été vérifiés dans `fr.po` et `orbitals.pot` (Écran, Graphismes, Menu, Profils, « Ouvrir le dossier des sauvegardes », « Restaurer », « Passer les logos de démarrage »).

## 24/12/2026 — Firefox en 720p à 60 fps : marche (Kiro)

- Sined a testé : Firefox suit le flux en 720p à 60 fps. La note de la 0.7.5 (« avec Firefox, choisissez le 720p ») est donc confirmée. Seul le 1080p60 fait repasser Firefox à 30.

## 24/12/2026 — Écartés par Sined : valider en bas et halo (Kiro)

- **Rejeté** (Sined, « on oublie ») : le bouton du bas pour valider sans déplacer le saut, en disposition Xbox (l'option `button_accept_bottom` de Liftoff, citée dans le comparatif Reddit), et l'adaptation du halo de la manette prête à la forme des photos. Ne pas les reproposer.
- Reste ouvert : à vérifier en jouant (« Maintenir pour passer » après un échange de personnages, manette Nintendo, H.264 sur AMD/Intel) ; en attente (#25 chez Samro, chapitre 6 arrêté, FSR 3.1 de teupu jamais testé) ; ménage des branches de test fusionnées, avec l'accord de Sined.

## 24/12/2026 — Ménage des deux dépôts (Kiro, demandé par Sined)

- **Orbitals-Together** : 89 branches distantes déjà fusionnées dans `main` supprimées (`test/native-prompts`, `test/stream-60fps`, `test/prompts-and-60fps`, `release/*`, les `docs/memory-*`, `fix/*`, `feat/*`…). Rien n'est perdu : leurs commits sont dans `main`. **Gardées** (11 branches non fusionnées, avec du travail unique) : `diag/25-record-words` (PR #150 ouverte), `diag/full-capture`, `diag/occlusion-flicker`, `docs/ch8-after-20261216`, `feat/native-oodle`, `feat/skip-programs-dispatches`, `perf/occlusion-capacity`, `test/ch6-occlusion-capacity`, `test/ch6-wb-pool-trace`, `test/skip-dispatch-25`, `test/skip-dispatch-25-indw`.
- **orbitals-analysis** : les 5 releases de test (`test-b6dd5d0`, `test-b2f35f5`, `test-7d029e0`, `test-6dea0a8`, `test-43393e4`) et leurs tags supprimés, tout étant dans la 0.7.5. Dans `analysis-data`, 39 fichiers supprimés (381 Mo) : tous les diagnostics et captures du 22/12 au soir au 24/12 (prompts, 60 fps, photos du lobby ; résultats dans les entrées ci-dessus) et `20261222-180905`/`-190306` (plantage GPU au démarrage, abandonné). **Gardés** (12 fichiers) : `exefs.7z` (mainteneur), `spirv.7z` (#25), `20261222-185038` et `-204144` (chapitre 6, tests de l'autre IA), les 8 fichiers de la tache du chapitre 6 du 16/12 (choix du mainteneur).
- Copies locales de Kiro (exefs extrait, bindb, diags, captures, textures du lobby) supprimées. Pour refaire une analyse de l'exefs : retélécharger `exefs.7z` et relancer `tools/analisis/bindb.py`.

## 26/12/2026 — Release 0.7.6 publiée (Kiro)

- PR #240 fusionnée (CHANGELOG `## [0.7.6] - 2026-12-26`, README.md et README.fr.md : version, nom du zip, ligne des fonctionnalités, paragraphe « Parties publiques » en partie 5, historique). Notes relues et validées par Sined. Tag `v0.7.6` sur `803d7f8`, `publish.yml` réussi (run 51978623838), notes générées par `tools/build/notes.py` et mises dans la release : https://github.com/sinedgiveaways/Orbitals-Together/releases/tag/v0.7.6 (`orbitals-together-0.7.6-windows-x64.zip`, 217,4 Mo, SHA-256 `e99b3c08f84235dd0821255f71e9660ec01b86335b97cb1a58f008035edef38a`). Le zip contient `internet/lan_lobby.cjs` et `node_modules/@noble`.
- Contenu : parties publiques de la coop par Internet (#239), avec mot de passe et pseudo. Pas de Set up à refaire.
- Rappel : `publish.yml` publie directement la release avec le texte « See the README. » ; il faut ensuite poser les notes (`notes.py`, `PATCH releases/<id>` avec `body`). Le build Windows de `main` a échoué une fois sur « Data limit exceeded » (passager), relancé avec succès.

## 26/12/2026 — Points ouverts mis à jour (Kiro, d'après Sined)

- **« Maintenir pour passer » après un échange de personnages** : vérifié par Sined, c'est bon. Ne plus le lister.
- **PR #150** (`diag/25-record-words`, diagnostic pour #25) : on attend toujours, la garder ouverte.
- **H.264 sur AMD/Intel : toujours pas vérifié.** Les diagnostics de l'ami de Sined (Ryzen 9 5950X + RX 7900 XT, 23/12 : `hf5824h.zip` écran partagé, `vjmz3r5.zip` invité de la coop par Internet) ne pouvaient pas répondre : l'encodeur H.264 ne s'ouvre que chez le PC qui **partage dans le navigateur**, quand un navigateur qui décode le H.264 se connecte (`runtime/stream/stream_win.c`, ligne `stream: H.264 ... hardware encoder "..."`, ou VP8 si `h264_open` échoue). Pour répondre : l'ami (AMD) partage dans le navigateur, Sined rejoint avec Chrome ou Firefox quelques minutes, puis diagnostic de l'ami. Intel : personne pour tester.
- **Ménage** : branches distantes déjà fusionnées supprimées (MKW 51, Orbitals 10) ; restent les branches non fusionnées.
- **Badge RecompLauncher** des README : pointe vers la page du jeu (`recomplauncher.com/game/orbitals-together`). MKW : README anglais en `README.md`, français en `README.fr.md` (#56).

## 28/12/2026 — Onglet « Together » et section README « Together games » (Kiro, décision du mainteneur, branche `feat/together-tab`)

- Décision du mainteneur du 28/12/2026, appliquée dans Orbitals comme dans Mario Tennis Fever Together (`tab_together`, commits `b3e0085` / `f99ce3c`), après la première release publique de Tennis (v1.0.0).
- **F1 > Together**, dernier onglet (`TAB_TOGETHER` après `TAB_LEVEL` dans `runtime/ui/menu/settings_tabs.h` : les numéros existants ne bougent pas, le hook `ORBITALS_MENU_TEST` le photographie en dernier). Menu en jeu seulement, comme Niveau : l'écran de démarrage s'arrête avant `TAB_LEVEL`. Une phrase d'intro, puis pour chaque jeu (MKW Together, Orbitals Together, Mario Tennis Fever Together) son titre en titre de groupe (`opt_group_text`, nouveau) et une ligne avec son lien GitHub ; A ou un clic l'ouvre (`plat_open_url`, nouveau : ShellExecuteW « open » sur un thread comme `plat_open_folder` sous Windows, `xdg-open` sous Linux, liens http(s) seulement) et la ligne affiche « Ouvert » ou « Le navigateur ne s'est pas ouvert » 3 s. Le nom de l'onglet est « Together » dans toutes les langues ; textes `UI_MENU_TAB_TOGETHER`, `UI_MENU_TOGETHER_*` traduits dans les 20 `.po`.
- Limite connue : comme le dossier des logs, l'ouverture part sur un thread (pas de blocage du rendu) ; « ne s'est pas ouvert » couvre un lien refusé ou un thread non créé, pas un refus du shell après coup.
- **README.md / README.fr.md** : section `## Together games` juste avant la licence, ajoutée au sommaire, même texte que Tennis.
- Non testé en jeu ni compilé en build complet ici ; à vérifier : F1 > Together, A sur chaque lien ouvre la bonne page.
- `tools/build/check_names.py` faisait échouer le build Windows : l'exe contient « MKW Together » et l'adresse
  `mkw-remote-together`. Choix du mainteneur (option 1, 28/12/2026) : ces deux textes exacts (`SISTER`) sont sautés,
  en UTF-8 et UTF-16 ; toute autre trace des anciens noms bloque toujours (`tests/test_check_names.py`).
- **Vérifié** par le mainteneur (`test-95a4636`, 28/12/2026 : « c'est bon aucun problème ») : onglet Together et
  liens.
- **0.7.7** (28/12/2026, demandée par le mainteneur : « publier un nouveau build avec les changements du menu F1 ») :
  CHANGELOG `## [0.7.7] - 2026-12-28`, README (version, zip, historique), tag `v0.7.7`, `publish.yml`, notes par
  `tools/build/notes.py`.

## 28/12/2026 — Idées de Liftoff 0.2.2-beta.3 à .7 et de Revolvers (Kiro, branche `feat/pace-physics-manifest`)

- Lecture (sous-agents, rien copié) : Liftoff (AGPL, idées seulement) et Revolvers. **Revolvers : `LICENSE-ADDITIONS`
  réserve tous les droits sur ce qui suit l'import de base (bbee8a74) et refuse son usage par une IA** : idées
  seulement, comme NX2navi ; on s'est arrêté aux messages et aux petits diffs de 5f0d098d.
- Faits ici (« ok go » du mainteneur) :
  - **Délai d'affichage après un à-coup : essayé puis retiré.** `pace()` avançait le créneau d'au plus période/32
    quand 8 images de suite avaient attendu plus de 3 ms (idée de Liftoff edb42a3f6). Essai du mainteneur
    (`test-d77b595`, chapitre 6, RTX 4080, génération d'images 2x, `TRACE=present`, diagnostic
    `orbitals-diagnostic-20261228-203817.zip`) : pas d'attente qui reste. L'attente du créneau repasse sous 3 ms toutes
    les ~17 images. La coupe faisait alterner 8 intervalles de 33,36 ms et 9 de 32,25 ms (rythme inégal) et montait la
    cadence à **30,5 FPS au lieu de 30** : le jeu, freiné normalement par l'acquisition des images, suivait les créneaux
    avancés, et l'horloge du jeu compte les présentations. Les ~20 ms de `waited` du fil de présentation viennent de la
    génération d'images (l'image du jeu montrée après l'image générée), pas d'un retard. Retiré du code ; à ne pas
    reprendre sans une mesure d'attente qui reste vraiment après un à-coup.
  - **Physique sous 30 FPS** : `romfs.c engine_ini_init` (ex-`render_scale_init`) ajoute à `Saved/Config/Switch2/
    Engine.ini` `[/Script/Engine.PhysicsSettings] bSubstepping=True, MaxSubstepDeltaTime=0.0365, MaxSubsteps=3`
    (`ORBITALS_PHYSICS_SUBSTEPS`, 1 par défaut ; à 30 FPS et plus, un seul pas comme sur la console). Idée de Liftoff
    49d02e2de. Non vérifié : que le jeu lise cette section.
  - **RecompLauncher** : `exit_codes` `{"0": "ok"}` dans `recomplauncher.json` (pas `looks` ni `mods` : aucun cas du
    guide ne s'applique, pas de dossier de mods par défaut).
- Pistes gardées : #244 (RX 580) — le traducteur suppose des warps de 32 et Polaris ne fait que 64 (`vk_caps.c` 96-99,
    `common.py` 28-39, `thread.py` 51-52/172/210) : attendre le log du joueur ; occlusion avec une image de retard
    (Liftoff : rien gagné sous Windows) ; barrières de mémoire partagée (store après load, atomics, 32 forcé) et
    `REQUIRE_FULL_SUBGROUPS` ; workers Wwise si un joueur signale du son haché.
- Sans objet chez nous : #106/#107 (index des pools), #111/#112 (Windows sans shadow), #117/#118 (pas d'anneau
  head/tail), #85 (adresses hautes), #86 (pas de contrôle des title ID).
- **1.0.0** (28/12/2026, le mainteneur : « on va passer de la version 0.7.7 à la version 1.0.0 ») : CHANGELOG
  `## [1.0.0] - 2026-12-28` (sous-pas de la physique, `exit_codes`), README (version, zip, historique), tag `v1.0.0`,
  `publish.yml`, notes par `tools/build/notes.py`.

## Version 1.0.1 (31/12/2026, Kiro, branche `release/1.0.1`)

- Demande du mainteneur. Contenu : la PR #256 (écriture des fichiers de 4 Gio ou plus, message de l'échec
  d'extraction, compilation par le clang de LLVM, aussi sous Wine). La PR #254 (vagues de 64, #244) n'en fait pas
  partie : on attend le joueur de la RX 580. Le zip grossit d'environ 40 Mo (217 → 258 Mo).
