# Orbitals Together

<a href="https://recomplauncher.com/game/orbitals-together"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
<a href="https://recompstore.com/dev/sinedgiveaways"><img alt="Verified developer on RecompStore" src="https://recompstore.com/assets/press/verified-dark.svg" height="48"></a>

[English](README.md) · **Français**

**Orbitals Deluxe Edition sur PC, à deux : côte à côte, avec Steam Remote Play Together, ou en ligne dans le navigateur d'un ami.**

Orbitals Together est une recompilation statique d'Orbitals Deluxe Edition (Nintendo Switch 2) pour Windows : le code
du jeu est recompilé pour PC à partir de **votre propre copie du jeu**, et le rendu passe par Vulkan. Il n'y a ni
émulateur, ni fichier du jeu dans ce dépôt.

- Version actuelle : **1.0.1**
- Jeu pris en charge : **Orbitals Deluxe Edition 1.0.5**
- Système : Windows 10 ou 11, 64 bits

Ce dépôt contient les builds considérés comme définitifs et le code source complet de chaque version : tout le monde
peut le forker pour l'améliorer ([voir la partie 10](#10-forker-et-améliorer-le-projet)). Le développement, les builds de test et les signalements de bugs
se font aussi ici.

---

## Sommaire

1. [Ce qu'il vous faut](#1-ce-quil-vous-faut)
2. [Télécharger le build](#2-télécharger-le-build)
3. [Installer et recompiler le jeu](#3-installer-et-recompiler-le-jeu)
4. [Fonctionnalités](#4-fonctionnalités)
5. [Jouer à deux en local](#5-jouer-à-deux-en-local)
6. [Partie locale avec un ami à distance : Steam Remote Play Together](#6-partie-locale-avec-un-ami-à-distance--steam-remote-play-together)
7. [Partie en ligne dans un navigateur](#7-partie-en-ligne-dans-un-navigateur)
8. [Réglages graphiques](#8-réglages-graphiques)
9. [En cas de problème](#9-en-cas-de-problème)
10. [Forker et améliorer le projet](#10-forker-et-améliorer-le-projet)
11. [Notes de version](#11-notes-de-version)
- [Together games](#together-games)

---

## 1. Ce qu'il vous faut

- Un PC sous **Windows 10 ou 11 (64 bits)**.
- Une **carte graphique compatible Vulkan 1.3** (NVIDIA, AMD ou Intel récente) avec ses derniers pilotes.
- Environ **30 Go d'espace libre**.
- **Votre propre copie d'Orbitals Deluxe Edition, en version 1.0.5**, extraite de votre console Switch 2 :
  - soit un fichier **`.nup`** ;
  - soit les dossiers **`exefs`** et **`romfs`**.

  Le jeu n'est pas fourni et ne le sera jamais : vous devez posséder le jeu et l'extraire vous-même.
- Une connexion Internet pendant l'installation (des outils de NVIDIA, environ 130 Mo, sont téléchargés pour traduire
  les shaders du jeu).
- Pour jouer avec un ami à distance par Steam : **Steam** installé et connecté ([voir la partie 6](#6-partie-locale-avec-un-ami-à-distance--steam-remote-play-together)). La partie en ligne
  dans un navigateur ne demande rien de plus ([voir la partie 7](#7-partie-en-ligne-dans-un-navigateur)).

## 2. Télécharger le build

1. Ouvrez la page des versions : **[Releases](https://github.com/sinedgiveaways/Orbitals-Together/releases/latest)**.
2. Téléchargez le fichier **`orbitals-together-1.0.1-windows-x64.zip`**.
3. Décompressez-le, par exemple dans `C:\Users\<vous>\Downloads\`. Le zip crée un dossier
   **`orbitals-together`**, qui sera le dossier du jeu. Évitez `C:\Program Files` : le programme écrit ses fichiers
   dans son propre dossier.

Le dossier contient `orbitals-together.exe`, ses bibliothèques, `steam_api64.dll` et un dossier `setup\` (les outils
qui recompilent le jeu). Ne déplacez rien à l'intérieur.

## 3. Installer et recompiler le jeu

La recompilation se fait **une seule fois**, sur votre PC, depuis le lanceur.

1. Lancez **`orbitals-together.exe`**. Le lanceur s'ouvre.
2. Choisissez **Fichiers du jeu**.
3. Sous **Votre copie**, indiquez où se trouve votre copie du jeu :
   - **Choisir un fichier .nup ou .nx** pour un fichier `.nup`,
   - ou **Choisir le dossier** pour le dossier qui contient `exefs` et `romfs`.
4. Pour **RomFS (23 Go)**, choisissez **Copier dans le dossier du jeu** (conseillé) ou **L'utiliser là où il est**
   (pas de copie, mais votre copie du jeu doit rester à sa place).
5. Cliquez sur **Préparer**. Le lanceur affiche chaque étape :
   1. **vérification** : la version du jeu doit être Orbitals Deluxe Edition 1.0.5 ;
   2. **copie** de `exefs` puis de `romfs` (environ 23 Go) ;
   3. **génération** du code du jeu en C ;
   4. **compilation** de ce code pour votre PC (l'étape la plus longue) ;
   5. **traduction des shaders** pour votre carte graphique ;
   6. **préchauffage** : le jeu tourne une minute tout seul pour préparer les pipelines graphiques ;
   7. **nettoyage**.

   Comptez de 20 minutes à plus d'une heure selon votre processeur. Si vous arrêtez en cours de route, la préparation
   reprend à la dernière étape terminée.
6. Quand c'est fini, le lanceur affiche en bas à gauche **« Fichiers du jeu prêts (Orbitals Deluxe Edition 1.0.5) »**.
7. Revenez à l'écran d'accueil et cliquez sur **Jouer**.

Pendant le jeu, **F1** au clavier ou **Start + Select** à la manette ouvre le menu des paramètres (écran, graphismes,
son, commandes, langue).

## 4. Fonctionnalités

### Jouer à deux
- **Écran partagé** avec deux manettes sur le même PC ([partie 5](#5-jouer-à-deux-en-local)).
- **Steam Remote Play Together** : votre ami rejoint la partie locale depuis Steam, sans avoir le jeu ([partie 6](#6-partie-locale-avec-un-ami-à-distance--steam-remote-play-together)).
- **Partie en ligne dans un navigateur** : votre ami joue depuis un simple lien, avec sa manette, son clavier ou
  l'écran tactile de son téléphone ; jusqu'à 60 images par seconde ([partie 7](#7-partie-en-ligne-dans-un-navigateur)).
- **Coop en LAN** : chaque joueur sur son PC et son écran, sur le même réseau ; les parties du réseau sont trouvées
  toutes seules ([partie 5](#5-jouer-à-deux-en-local)).
- **Coop en LAN par Internet** : la même chose entre deux PC sur des réseaux différents, sans VPN ni Steam, avec une
  invitation à copier et coller, ou depuis une liste de parties publiques ([partie 5](#5-jouer-à-deux-en-local)).

### Manettes
- **Manettes Xbox et PlayStation reconnues**, avec la disposition des boutons et les icônes du menu F1 adaptées.
- Si la manette du joueur 1 est débranchée, celle du joueur 2 prend sa place.

### Image
- **Génération d'images** (F1 > Écran) : 2x, 3x ou 4x, par exemple 60 images par seconde au lieu de 30.
- **Ultrawide** (F1 > Écran) : en 21:9 ou plus large, le jeu montre plus de décor sur les côtés au lieu de bandes
  noires, écran partagé compris.
- **Résolution 3D** (F1 > Graphismes) : de 50 à 100 %, pour les cartes graphiques moins puissantes.
- **Agrandissement AMD FSR 1**, filtrage des textures jusqu'à 16x, **HDR** quand Windows est en HDR ([partie 8](#8-réglages-graphiques)).

### Confort
- **Les 20 langues du jeu**, menus compris.
- **Mises à jour automatiques** : le launcher propose la nouvelle version et l'installe.
- **Notes de version dans le launcher** : quand une mise à jour est proposée, ce qu'elle change s'affiche à côté du
  menu.
- **Passer les logos de démarrage** (F1 > Menu).
- **Together** (F1 > Together) : nos trois jeux, chacun avec le lien vers sa page GitHub.
- **Sauvegardes** (écran de démarrage > **Profils**) : une section par profil, **Ouvrir le dossier des sauvegardes**
  pour les copier sur un autre PC, et **Restaurer** une des trois sauvegardes précédentes.
- **Installation simple dans [RecompLauncher](https://recomplauncher.com)**.

## 5. Jouer à deux en local

1. Branchez **deux manettes** (Xbox, PlayStation ou autre manette reconnue par Windows).
2. Lancez le jeu et choisissez **Partie locale**. Chaque manette est un joueur.

Le jeu se joue à 2 joueurs au maximum.

### Sur deux PC du même réseau (LAN)

Chaque joueur joue sur son propre PC, avec son écran et sa manette. Orbitals Together doit être installé sur les deux
PC ([partie 3](#3-installer-et-recompiler-le-jeu)), et les deux PC doivent être sur le même réseau local (même box).

1. Sur le premier PC (l'hôte), choisissez **Coop en LAN** sur l'écran de démarrage, puis **Héberger**. Notez
   l'adresse affichée (par exemple `192.168.1.192`).
2. Sur le second PC, choisissez **Coop en LAN**. L'hôte apparaît sous **Parties sur ce réseau** : choisissez
   **Rejoindre** à côté. S'il n'apparaît pas, tapez son adresse sous **Adresse IPv4 de l'hôte**, puis **Rejoindre par
   IP**. Les deux PC doivent avoir la même version.
3. Quand les deux PC affichent l'écran titre, choisissez **Partie locale** sur chacun.

Si Windows demande si Orbitals Together peut utiliser le réseau, autorisez-le sur les réseaux privés. Le jeu utilise
le port UDP 7777. Steam Remote Play Together et le jeu en ligne dans un navigateur ne sont pas proposés pendant une
session LAN.

**Par Internet (expérimental) :** la même coop en LAN entre deux PC sur des réseaux différents, chacun avec son propre
jeu, sans VPN ni Steam. Sur la page Coop en LAN, un joueur choisit **Internet : Héberger** et l'autre **Internet :
Rejoindre**. L'hôte choisit **Copier l'invitation** et l'envoie à son ami en privé (un message direct) ; l'ami la
copie, choisit **Coller l'invitation**, puis **Copier la réponse** et la renvoie ; l'hôte la copie et choisit **Coller
la réponse**. Le jeu démarre alors des deux côtés. Windows peut demander d'autoriser
`node.exe` (l'aide du dossier `internet`) à utiliser le réseau : acceptez. La connexion est directe : elle a marché
d'une connexion fixe vers un téléphone en 4G (mainteneur, 23/12/2026), mais elle peut échouer quand les deux joueurs
sont derrière des box restrictives ou des réseaux mobiles.

**Parties publiques :** tapez un **Pseudo**, cochez **Partie publique** (et tapez un **Mot de passe** si vous voulez),
puis choisissez **Internet : Héberger** : votre partie apparaît chez les joueurs qui ont la même version. L'autre
joueur choisit **Parties publiques**, tape le **Mot de passe de la partie** si elle en demande un, et appuie sur
**Rejoindre** : aucun code à copier. La liste passe par les relais publics de Nostr, sans inscription ; elle ne contient
aucune adresse. Le joueur qui rejoint voit l'adresse IP de l'hôte.

## 6. Partie locale avec un ami à distance : Steam Remote Play Together

Steam diffuse l'image et le son du jeu à votre ami, et sa manette (ou son clavier) devient le joueur 2. **Votre ami n'a
pas besoin du jeu**, seulement de Steam (ou de l'application Steam Link, ou d'un navigateur avec un lien invité).

Le jeu passe par un jeu Steam gratuit qui prend en charge Remote Play Together : **RetroArch** (App ID `1118310`).
Steam pense lancer RetroArch, mais c'est Orbitals Together qui démarre. Vos amis voient donc « RetroArch » dans Steam.

### Une seule fois : la configuration

1. Dans Steam, installez **RetroArch** (gratuit) depuis la boutique.
2. Dans votre bibliothèque Steam : clic droit sur **RetroArch** > **Propriétés** > **Général** > **Options de
   lancement**, puis écrivez le chemin de `orbitals-together.exe` entre guillemets, suivi de `%command%` :

   ```
   "C:\Users\<vous>\Downloads\orbitals-together\orbitals-together.exe" %command%
   ```

   Remplacez le chemin par celui de votre dossier.
3. Dans le dossier du jeu, ouvrez (ou créez) le fichier **`orbitals.ini`** avec le Bloc-notes et ajoutez :

   ```ini
   [steam]
   steam_appid = 1118310
   ```

   Le même réglage existe dans le menu : **Paramètres > Jeu > Steam Remote Play Together > ID d'application Steam**.
4. Vérifiez que **`steam_api64.dll`** est bien à côté de `orbitals-together.exe` (il est dans le zip).

### À chaque partie

1. Lancez le jeu, depuis son dossier (`orbitals-together.exe`) ou par le bouton **Jouer** de RetroArch dans Steam.
   Steam doit être ouvert, et les options de lancement de RetroArch (étape 2 de la configuration) doivent être en
   place : sans elles, la manette de votre ami n'arrive pas au jeu.
2. Dans le menu du jeu, choisissez **Partie locale** avec votre seule manette : le jeu demande comment les autres
   joueurs rejoignent ; choisissez **Steam Remote Play Together (inviter des amis)** et **invitez votre ami** dans la
   liste Steam. (Vous pouvez aussi passer par le menu F1 > Jeu > **Inviter des amis**, ou **Copier le lien invité**
   pour un ami sans Steam.)
3. Quand votre ami a rejoint et appuyé sur un bouton de sa manette, lancez une **Partie locale** à 2 joueurs : votre
   ami est le joueur 2.

**Une seule manette branchée chez vous.** Le jeu est limité à 2 joueurs : si deux manettes sont branchées sur votre
PC, il ne reste pas de place pour votre ami. Débranchez la deuxième avant de l'inviter.

## 7. Partie en ligne dans un navigateur

La **Partie en ligne** du jeu diffuse le jeu dans le navigateur de votre ami par un lien Cloudflare. **Votre ami n'a
besoin que d'un navigateur** (Chrome, Edge ou Firefox, aussi sur téléphone), ni Steam ni le jeu. Rien à configurer de
votre côté : pas de Steam, pas de port à ouvrir.

1. Dans le menu du jeu, choisissez **Partie en ligne** (ou F1 > Jeu > Partie en ligne dans un navigateur >
   **Démarrer et copier le lien**). La première fois, `cloudflared.exe` (55 Mo, le programme officiel de Cloudflare,
   vérifié) est téléchargé à côté de `orbitals-together.exe`.
2. Quelques secondes plus tard, un message dit que le lien est copié : une adresse `https://<mots>.trycloudflare.com`.
   **Envoyez-la à votre ami** (Discord, messagerie…).
3. Votre ami l'ouvre et clique sur **Sound: on**. Sa manette, son clavier (ZQSD pour bouger et A/E = L/R sur un
   clavier AZERTY, WASD et Q/E sur un QWERTY ; J/K/U/I = A/B/Y/X, 1/3 = ZL/ZR, Entrée = +) ou, sur téléphone, les commandes tactiles (deux sticks et ZL/ZR) sont le joueur 2. Un message vous
   prévient quand il est connecté.
4. Lancez une **Partie locale** à 2 joueurs.

- **Un seul ami** : avec deux manettes branchées sur votre PC, il n'y a plus de place ; débranchez la deuxième.
- 30 images par seconde, ou 60 avec **F1 > Jeu > Images par seconde du partage navigateur** quand la génération
  d'images est active (Chrome ou Edge en 1080p ; avec Firefox, choisissez le 720p). **F1 > Jeu > Qualité du partage
  navigateur** : 480p (environ 1,5 Mb/s d'envoi depuis votre PC), 720p (4,5 Mb/s, par défaut) ou 1080p (8 Mb/s, plus
  de travail pour votre processeur) ; le débit suit ensuite la connexion. Le bouton **Stats** de la page affiche le
  délai, les images par seconde et le débit.
- **Le lien est la clé** : quiconque l'a peut rejoindre tant que le stream tourne. F1 > Jeu > **Arrêter** y met fin,
  tout comme quitter le jeu.
- La manette de votre ami suit votre réglage F1 > Commandes > **Disposition des boutons** : en Automatique, une manette
  Xbox ou PlayStation suit ce qui est écrit sur ses boutons. Les invites du jeu montrent la manette de chaque joueur
  (la vôtre sur votre moitié, celle de votre ami sur la sienne).

## 8. Réglages graphiques

Ouvrez le menu avec **F1**. Chaque réglage part de ce que fait la console ; les réglages plus légers sont pour les PC
moins puissants. Les réglages « tout de suite » s'appliquent en jouant, les autres au prochain démarrage du jeu.

**Onglet Écran**

| Réglage | Choix (par défaut en premier) | Ce qu'il fait |
|---|---|---|
| Plein écran | Désactivé, Activé | Le jeu occupe tout l'écran ; F11 bascule. Tout de suite. |
| Taille de la fenêtre | 1920x1080, … | La taille de la fenêtre hors plein écran. Tout de suite. |
| Ultrawide FOV | Désactivé, Activé | Garde le champ de vision vertical du jeu : une fenêtre plus large que 16:9 montre plus sur les côtés. L'image élargie s'applique au prochain démarrage. |
| Présentation | Mailbox, VSync, Immédiate | Comment les images terminées arrivent à l'écran. Tout de suite. |
| Carte graphique | automatique (la première carte dédiée), … | La carte qui dessine le jeu, quand le PC en a plusieurs. Prochain démarrage. |
| Indicateur de performances | Désactivé, FPS, Complet | Images par seconde en haut à droite ; Complet ajoute les temps d'image, la charge du CPU, du GPU et de la mémoire et les températures. F10 fait défiler les modes. Tout de suite. |
| Génération d'images | Désactivé, Automatique, 2x, 3x, 4x | Des images créées entre celles du jeu : 2x transforme 30 fps en 60. Ajoute jusqu'à une image de retard, et les mouvements rapides peuvent baver. Absent de la console. Tout de suite. |
| Forme de l'image | Garder (bandes), Étirer | Quand la forme de la fenêtre diffère du 16:9 du jeu : bandes noires, ou image étirée. Tout de suite. |
| HDR | Automatique, Désactivé | L'image HDR du jeu quand Windows est en HDR (Paramètres > Affichage > Utiliser le HDR). Tout de suite. |

**Onglet Graphismes**

| Réglage | Choix (par défaut en premier) | Ce qu'il fait |
|---|---|---|
| Mise à l'échelle de la fenêtre | AMD FSR 1 | Comment l'image est agrandie quand la fenêtre est plus grande que l'image du jeu. Tout de suite. |
| Netteté FSR | 80 % (0 à 100) | Accentuation après FSR ; 0 la désactive. Tout de suite. |
| Qualité | Console, Haute, Très haute | Règle d'un coup le filtrage des textures : Haute 8x, Très haute 16x. |
| Filtrage des textures | Jeu, 2x, 4x, 8x, 16x | Netteté des textures vues de loin ou sous un angle rasant. « Jeu » utilise ce que demande chaque texture. Peu d'effet sur les images par seconde. Prochain démarrage. |
| Résolution 3D | Origine, 100 %, 75 %, 67 %, 50 % | La part de chaque vue à laquelle le jeu calcule sa 3D, avant de l'agrandir ; l'interface reste nette. À 50 %, une vue de l'écran partagé est calculée en 480x540 au lieu de 960x1080. Plus léger pour la carte graphique, plus flou ; n'aide pas un PC limité par son processeur. Prochain démarrage. |

## 9. En cas de problème

Ouvrez une [issue](https://github.com/sinedgiveaways/Orbitals-Together/issues) et joignez les journaux du dossier du
jeu :

- `logs\orbitals.log` (le jeu et le lanceur), qui commence par des lignes `sys:` sur votre PC et son pilote graphique ;
- `logs\setup.log` (la préparation).

Ou laissez l'écran de démarrage les rassembler : **Fichiers du jeu** > **Créer un zip de diagnostic** crée un zip avec
ces journaux, vos réglages et quelques informations sur le PC, dans le dossier `diagnostic` du dossier du jeu. Il ne
contient ni fichiers du jeu ni sauvegardes, et rien n'est envoyé : vous le joignez vous-même.

Pour un bug qui va et vient, activez F1 > Avancé > Diagnostics > **Mode diagnostic** et redémarrez : appuyez sur
**F9** quand le bug est à l'écran, et le zip de diagnostic prend aussi cette capture
([docs/diagnostic-mode.md](docs/diagnostic-mode.md)).

Dites ce que vous faisiez, et ajoutez une capture ou une vidéo si possible.

## 10. Forker et améliorer le projet

Tout le monde peut **forker** ce dépôt (bouton **Fork** en haut de la page), modifier le code et publier sa propre
version, dans le respect de la licence GPL-3.0.

- **Le code source** de la version publiée est dans ce dépôt : `runtime/` (le runtime qui remplace la console),
  `recomp/` (la recompilation du code AArch64 en C), `sm86/` (la traduction des shaders en SPIR-V), `tools/` (build,
  préparation, diagnostics), `i18n/` (les traductions du menu), `docs/` (documentation et feuille de route),
  `recomplauncher.json` (comment [RecompLauncher](https://recomplauncher.com) lance le jeu ; il est dans chaque zip publié),
  `tests/` (les tests), `pyproject.toml` et `uv.lock` (le Python des outils et ses paquets, pour `uv`),
  `LICENSE-MIT` (la notice MIT du code écrit avant le 17/11/2026), `.gitignore` et `.kiro/`
  (les consignes de Kiro, qui le renvoient aux fichiers partagés des IA).
- **Construire le build Windows dans votre fork** : onglet **Actions** > **Build Windows** > **Run workflow**. Le
  workflow compile `orbitals-together.exe` (compilation croisée depuis Linux avec llvm-mingw) et fournit le paquet
  complet en artefact. En local, sous Linux : `uv run tools/build/windeps.py`, puis
  `uv run tools/build/build.py --target windows --dist --runtime-only`, `uv run tools/build/dist.py --target windows`
  et `uv run tools/build/release.py --target windows --version 1.0.1`.
- **Avant de modifier**, lisez [AGENTS.md](AGENTS.md) et [CONTRIBUTING.md](CONTRIBUTING.md) : pas d'émulation (ni
  interpréteur CPU ni émulation GPU), **aucun fichier du jeu dans git**, licences compatibles GPL-3.0 uniquement,
  comportement de la console par défaut. [DEVELOPMENT.md](DEVELOPMENT.md) décrit l'organisation du code et
  [docs/roadmap.md](docs/roadmap.md) ce qui reste à faire.
- **Votre fork doit rester sous GPL-3.0** : gardez le fichier [LICENSE](LICENSE) et les mentions de copyright, et
  publiez le code source de ce que vous distribuez.
- **Proposer une amélioration ici** : ouvrez une pull request depuis votre fork. Les améliorations retenues sont
  testées dans un build de test avant d'être publiées dans une version définitive.

- Les assistants IA partagent [AGENTS.md](AGENTS.md) + [docs/ai-memory.md](docs/ai-memory.md) (Codex, Kiro, ChatGPT).
  Claude Code → [CLAUDE.md](CLAUDE.md) · Gemini CLI → [GEMINI.md](GEMINI.md) · Copilot → [.github/copilot-instructions.md](.github/copilot-instructions.md).

---

## 11. Notes de version

Ce que chaque version a ajouté ou corrigé, de la plus récente à la plus ancienne. Les notes complètes, avec ce qui a
été testé et les problèmes connus, sont dans [CHANGELOG.md](CHANGELOG.md) (en anglais).

- **1.0.1** (31/12/2026) : l'installation fonctionne avec un **`.nup` utilisé là où il est** (elle s'arrêtait aux
  shaders), et elle compile le code du jeu environ 30 % plus vite.
- **1.0.0** (28/12/2026) : les objets gardent leur vitesse **sous 30 images par seconde** (sous-pas de la physique), et
  RecompLauncher ne prend plus un arrêt normal pour un plantage.
- **0.7.7** (28/12/2026) : un onglet **Together** dans le menu F1, avec nos trois jeux et leurs pages GitHub.
- **0.7.6** (26/12/2026) : les **parties publiques** de la coop par Internet (rejointes depuis une liste, sans code à
  copier), avec un mot de passe et un pseudo.
- **0.7.5** (24/12/2026) : les invites du jeu montrent **la manette de chaque joueur** (icônes PlayStation ou Xbox),
  des photos des manettes sur l'écran de la partie locale, le partage navigateur jusqu'à 60 images par seconde, et le
  Set up ne manque plus de mémoire. Refaites le Set up après la mise à jour.
- **0.7.4** (23/12/2026) : la coop par Internet s'appaire avec des boutons copier et coller dans le launcher, le
  launcher montre ce que change une mise à jour, et les sauvegardes précédentes se restaurent depuis la page Profils.
- **0.7.3** (23/12/2026) : **coop en LAN par Internet** (expérimental), et le partage navigateur encodé par la carte
  graphique (H.264).
- **0.7.2** (22/12/2026) : le lien du navigateur arrive plus vite et prévient quand Cloudflare ne le publie pas, un
  bouton **Copier le lien**, et le mode portable de la console disparaît.
- **0.7.1** (22/12/2026) : réglage de **résolution 3D** pour les cartes graphiques plus faibles, les parties en
  LAN trouvées toutes seules, et un partage navigateur qui suit mieux la connexion (qualité 480p à 1080p).
- **0.7.0** (22/12/2026) : **coop en LAN** entre deux PC Windows du même réseau, depuis l'écran de démarrage. Le
  joueur navigateur a ZL/ZR et un stick caméra sur écran tactile, et ZL/ZR sur plus de manettes.
- **0.6.20** (16/12/2026) : correction des traînées, écrans rouges et orange et taches sombres qui allaient et venaient
  (chapitres 2, 6, 8, 12), et des 4 fps sur les cartes RTX 50 (30 fps sur une RTX 5070 Ti).
- **0.6.19** (13/12/2026) : correction des points et lignes blanches sur les surfaces avec les cartes AMD, et des
  grands polygones noirs vus une fois au siège du canonnier en coopération.
- **0.6.18** (12/12/2026) : **plus rapide** : le jeu n'attend plus la fin du travail GPU de chaque image pour
  continuer. Une RTX 4080 tient maintenant les 30 fps de la console dans les scènes lourdes (17 à 26 fps avant), un
  i7-4790K avec une RTX 2060 Super tourne entre 17 et 27 fps (7 à 14 avant).
- **0.6.17** (12/12/2026) : corrections pour les **cartes graphiques AMD** : le premier niveau ne reste plus bloqué
  sur un écran noir pendant son chargement, et le jeu ne s'arrête plus au bout de deux minutes en passant en écran
  partagé.
- **0.6.16** (10/12/2026) : prise en charge de l'**ultrawide**. Avec **Ultrawide FOV** activé (F1 > Écran), une fenêtre
  21:9 ou plus large montre plus du niveau sur les côtés au lieu de bandes noires, écran partagé compris. La liste des
  tailles de fenêtre propose 2560x1080, 3440x1440 et 3840x1600.
- **0.6.15** (09/12/2026) : corrections de textures fausses aux chapitres 6 et 10. Chaque draw est rejoué plus vite.
  Nouveau **mode diagnostic** (F1 > Avancé > Diagnostic) avec les captures F9, Maj+F9 et F7 pour les rapports de bug.
- **0.6.14** (08/12/2026) : l'installation écrit la liste des chapitres de l'onglet **Niveau** du menu F1.
- **0.6.13** (08/12/2026) : 2 791 shaders deviennent du code structuré et 4 de plus sont traduits. Nouvel onglet
  **Niveau** dans le menu F1, pour charger le début de n'importe quel chapitre.
- **0.6.12** (08/12/2026) : 17 shaders de plus traduits.
- **0.6.11** (07/12/2026) : 35 shaders de plus traduits. La pause de chargement de la première minute est plus courte
  (d'environ 1,6 s à 1,35 s).
- **0.6.10** (07/12/2026) : 155 shaders de plus traduits. L'écran de démarrage indique combien il en reste.
- **0.6.9** (06/12/2026) : quand la manette du joueur 1 est débranchée, celle du joueur 2 devient celle du joueur 1. Les
  adresses qui permettent de rejoindre une partie dans le navigateur ne sont plus écrites dans le log ni dans le zip de
  diagnostic.
- **0.6.8** (06/12/2026) : une partie locale avec moins de manettes que de joueurs peut continuer dans le navigateur d'un
  ami. Nouveau bouton **Fichiers du jeu > Créer un zip de diagnostic** sur l'écran de démarrage.
- **0.6.7** (05/12/2026) : un dossier dont l'installation s'est arrêtée n'est plus pris pour un dossier prêt, et un
  fichier vide du cache de shaders est reconstruit.
- **0.6.6** (05/12/2026) : installation facile dans [RecompLauncher](https://recomplauncher.com) : le launcher installe
  le jeu et le lance.
- **0.6.5** (05/12/2026) : prise en charge de RecompLauncher.
- **0.6.4** (04/12/2026) : plus de plantage quand le jeu est fermé juste après son démarrage.
- **0.6.3** (04/12/2026) : le test de profondeur bornée demandé par le jeu est appliqué, et les données des particules
  sont lues correctement.
- **0.6.2** (04/12/2026) : l'installation n'annonce plus le jeu prêt quand des shaders manquent.
- **0.6.1** (04/12/2026) : corrections du miroir VRAM et de l'étape des shaders de l'installation.
- **0.6.0** (04/12/2026) : plus de taches sur les astéroïdes, plus de défauts de chargement sur les autres textures, et
  plus de triangles qui sortent des personnages pendant une image.
- **0.5.0** (29/11/2026) : corrections pour la mission « Fouiller le vaisseau abandonné » et un plantage. La vue du
  tireur ne devient plus jaune, et le champ d'astéroïdes n'a plus de traînées multicolores. Nouvelle option pour passer
  les logos de démarrage (F1 > Menu).
- **0.4.0** (28/11/2026) : **partie en ligne dans un navigateur** : un ami joue le joueur 2 depuis son navigateur, avec
  une manette, un clavier ou l'écran tactile.
- **0.3.0** (27/11/2026) : première version publique. Orbitals Deluxe Edition 1.0.5 tourne du démarrage jusqu'à ses
  niveaux en écran partagé à 30 fps, avec deux manettes locales ou un ami par Steam Remote Play Together. Les 20 langues
  du menu.

---

## Together games

Nos trois jeux, pour jouer avec vos amis :

**MKW Together**\
https://github.com/sinedgiveaways/mkw-remote-together

**Orbitals Together**\
https://github.com/sinedgiveaways/Orbitals-Together

**Mario Tennis Fever Together**\
https://github.com/sinedgiveaways/Mario-Tennis-Fever-Together

---

## Licence

Orbitals Together est un logiciel libre sous licence **GNU GPL version 3 ou ultérieure** (voir [LICENSE](LICENSE)).
Le code source de chaque version est dans ce dépôt, au tag du même nom (par exemple `v0.6.5`) ; les versions
jusqu'à 0.5.0 sont aussi sur [sinedgiveaways/pmocer-latibro](https://github.com/sinedgiveaways/pmocer-latibro/tree/v0.5.0).

Orbitals est la propriété de ses ayants droit. Ce projet n'est ni affilié ni approuvé par eux, ni par Nintendo, Valve
ou NVIDIA. Aucune donnée du jeu n'est distribuée : vous devez posséder le jeu.
