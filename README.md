# Orbitals Together

<a href="https://recomplauncher.com/game/orbitals-together"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>
<a href="https://recompstore.com/dev/sinedgiveaways"><img alt="Verified developer on RecompStore" src="https://recompstore.com/assets/press/verified-dark.svg" height="48"></a>

**English** · [Français](README.fr.md)

**Orbitals Deluxe Edition on PC, for two players: side by side, with Steam Remote Play Together, or online in a friend's browser.**

Orbitals Together is a static recompilation of Orbitals Deluxe Edition (Nintendo Switch 2) for Windows: the game's
code is recompiled for the PC from **your own copy of the game**, and it renders through Vulkan. There is no emulator
and no game file in this repository.

- Current version: **1.0.1**
- Supported game: **Orbitals Deluxe Edition 1.0.5**
- System: Windows 10 or 11, 64-bit

This repository holds the builds considered final and the full source code of each version: anyone can fork it to
make it better ([see part 10](#10-fork-and-improve-the-project)). Development, test builds and bug reports happen here too.

---

## Contents

1. [What you need](#1-what-you-need)
2. [Download the build](#2-download-the-build)
3. [Install and recompile the game](#3-install-and-recompile-the-game)
4. [Features](#4-features)
5. [Play two players locally](#5-play-two-players-locally)
6. [Local play with a remote friend: Steam Remote Play Together](#6-local-play-with-a-remote-friend-steam-remote-play-together)
7. [Online play in a browser](#7-online-play-in-a-browser)
8. [Graphics settings](#8-graphics-settings)
9. [If something goes wrong](#9-if-something-goes-wrong)
10. [Fork and improve the project](#10-fork-and-improve-the-project)
11. [Patch notes](#11-patch-notes)
- [Together games](#together-games)

---

## 1. What you need

- A PC running **Windows 10 or 11 (64-bit)**.
- A **Vulkan 1.3 graphics card** (recent NVIDIA, AMD or Intel) with up-to-date drivers.
- About **30 GB of free space**.
- **Your own copy of Orbitals Deluxe Edition, version 1.0.5**, dumped from your Switch 2:
  - either a **`.nup`** file;
  - or the **`exefs`** and **`romfs`** folders.

  The game is not included and never will be: you must own it and dump it yourself.
- An internet connection during the setup (NVIDIA tools, about 130 MB, are downloaded to translate the game's
  shaders).
- To play with a remote friend through Steam: **Steam** installed and signed in ([see part 6](#6-local-play-with-a-remote-friend-steam-remote-play-together)). Online play in a
  browser needs nothing more ([see part 7](#7-online-play-in-a-browser)).

## 2. Download the build

1. Open the releases page: **[Releases](https://github.com/sinedgiveaways/Orbitals-Together/releases/latest)**.
2. Download **`orbitals-together-1.0.1-windows-x64.zip`**.
3. Unzip it, for example into `C:\Users\<you>\Downloads\`. The zip creates an **`orbitals-together`** folder, which
   becomes the game folder. Avoid `C:\Program Files`: the program writes its files into its own folder.

The folder holds `orbitals-together.exe`, its libraries, `steam_api64.dll` and a `setup\` folder (the tools that
recompile the game). Do not move anything inside it.

## 3. Install and recompile the game

The recompilation happens **once**, on your PC, from the launcher.

1. Run **`orbitals-together.exe`**. The launcher opens.
2. Choose **Game files**.
3. Under **Your copy**, tell it where your copy of the game is:
   - **Choose .nup or .nx file** for a `.nup` file,
   - or **Choose folder** for the folder that holds `exefs` and `romfs`.
4. For **RomFS (23 GB)**, choose **Copy into the game folder** (recommended) or **Use it where it is** (no copy, but
   your copy of the game must stay where it is).
5. Click **Set up**. The launcher shows each step:
   1. **check**: the game must be Orbitals Deluxe Edition 1.0.5;
   2. **copy** of `exefs`, then `romfs` (about 23 GB);
   3. **generate** the game's code as C;
   4. **compile** that code for your PC (the longest step);
   5. **translate the shaders** for your graphics card;
   6. **warm-up**: the game runs on its own for a minute to prepare the graphics pipelines;
   7. **cleanup**.

   Expect 20 minutes to over an hour depending on your processor. If you stop halfway, the setup resumes from the
   last finished step.
6. When it is done, the launcher shows **"Game files ready (Orbitals Deluxe Edition 1.0.5)"** at the lower left.
7. Go back to the start screen and click **Play**.

In game, **F1** on the keyboard or **Start + Select** on a controller opens the settings menu (screen, graphics,
sound, controls, language).

## 4. Features

### Playing together
- **Split screen** with two controllers on the same PC ([part 5](#5-play-two-players-locally)).
- **Steam Remote Play Together**: your friend joins the local game from Steam, without owning the game ([part 6](#6-local-play-with-a-remote-friend-steam-remote-play-together)).
- **Online play in a browser**: your friend plays from a plain link, with their gamepad, keyboard or phone's touch
  screen; up to 60 frames a second ([part 7](#7-online-play-in-a-browser)).
- **LAN co-op**: each player on their own PC and screen, on the same network; games on the network are found on their
  own ([part 5](#5-play-two-players-locally)).
- **LAN co-op over the internet**: the same between two PCs on different networks, without a VPN or Steam, with an
  invitation to copy and paste, or from a list of public games ([part 5](#5-play-two-players-locally)).

### Controllers
- **Xbox and PlayStation controllers recognised**, with the button layout and the F1 menu's icons to match.
- When player 1's controller is unplugged, player 2's takes its place.

### Picture
- **Frame generation** (F1 > Screen): 2x, 3x or 4x, for example 60 frames a second instead of 30.
- **Ultrawide** (F1 > Screen): at 21:9 or wider the game shows more of the level on the sides instead of black bars,
  split screen included.
- **3D resolution** (F1 > Graphics): 50 to 100 %, for less powerful graphics cards.
- **AMD FSR 1 upscaling**, texture filtering up to 16x, **HDR** when Windows is in HDR ([part 8](#8-graphics-settings)).

### Comfort
- **All 20 of the game's languages**, menus included.
- **Automatic updates**: the launcher offers the new version and installs it.
- **Patch notes in the launcher**: when an update is offered, what it changes shows beside the menu.
- **Skip the startup logos** (F1 > Menu).
- **Together** (F1 > Together): our three games, each with the link to its GitHub page.
- **Saves** (start screen > **Profiles**): a section per profile, **Open the save folder** to copy them to another
  PC, and **Restore** one of the three previous saves.
- **Easy setup in [RecompLauncher](https://recomplauncher.com)**.

## 5. Play two players locally

1. Plug in **two controllers** (Xbox, PlayStation or any controller Windows recognizes).
2. Start the game and choose **Local play**. Each controller is one player.

The game is for 2 players at most.

### On two PCs on the same network (LAN)

Each player plays on their own PC, with their own screen and controller. Both PCs need Orbitals Together set up
([part 3](#3-install-and-recompile-the-game)) and must be on the same local network (same router).

1. On the first PC (the host), choose **LAN co-op** on the start screen, then **Host**. Note the address it shows
   (for example `192.168.1.192`).
2. On the second PC, choose **LAN co-op**. The host appears under **Games on this network**: choose **Join** next to
   it. If it does not appear, type its address under **Host IPv4 address**, then **Join by IP**. Both PCs need the
   same version.
3. When both PCs reach the title screen, choose **Local play** on each one.

If Windows asks whether Orbitals Together may use the network, allow it on private networks. The game uses UDP port
7777. Steam Remote Play Together and online play in a browser are not offered during a LAN session.

**Over the internet (experimental):** the same LAN co-op between two PCs on different networks, each running its own
game, with no VPN or Steam. On the LAN co-op page, one player chooses **Internet: Host** and the other **Internet:
Join**. The host chooses **Copy the invitation** and sends it to their friend privately (a direct message); the friend
copies it, chooses **Paste the invitation**, then **Copy the response** and sends it back; the host copies it and
chooses **Paste the response**. The game then starts on both. Windows may ask to let `node.exe` (the helper in the
`internet` folder) use the network: allow it. The connection is direct: it worked from a home connection to a 4G
phone (owner, 23/12/2026), but it can fail when both players are behind restrictive routers or mobile networks.

**Public games:** type a **Player name**, tick **Public game** (and type a **Password** if you want one), then choose
**Internet: Host**: your game is listed for the players of the same version. The other player chooses **Public
games**, types the **Game password** if the game asks one, and presses **Join**: no code to copy. The list goes
through Nostr's public relays, with no sign-up; it holds no address. The player who joins sees the host's IP address.

## 6. Local play with a remote friend: Steam Remote Play Together

Steam streams the game's picture and sound to your friend, and their controller (or keyboard) becomes player 2.
**Your friend does not need the game**, only Steam (or the Steam Link app, or a browser with a guest link).

The game goes through a free Steam game that supports Remote Play Together: **RetroArch** (App ID `1118310`). Steam
thinks it starts RetroArch, but Orbitals Together starts instead. Your friends therefore see "RetroArch" in Steam.

### Once: the setup

1. In Steam, install **RetroArch** (free) from the store.
2. In your Steam library: right-click **RetroArch** > **Properties** > **General** > **Launch options**, then type the
   path of `orbitals-together.exe` in quotes, followed by `%command%`:

   ```
   "C:\Users\<you>\Downloads\orbitals-together\orbitals-together.exe" %command%
   ```

   Replace the path with your own folder's.
3. In the game folder, open (or create) **`orbitals.ini`** with Notepad and add:

   ```ini
   [steam]
   steam_appid = 1118310
   ```

   The same setting is in the menu: **Settings > Game > Steam Remote Play Together > Steam App ID**.
4. Check that **`steam_api64.dll`** is next to `orbitals-together.exe` (it is in the zip).

### Each time you play

1. Start the game, from its folder (`orbitals-together.exe`) or with RetroArch's **Play** button in Steam. Steam
   must be running, and RetroArch's launch options (step 2 of the setup) must be in place: without them, your friend's
   controller does not reach the game.
2. In the game's menu, choose **Local play** with your single controller: the game asks how the other players join;
   pick **Steam Remote Play Together (invite friends)** and **invite your friend** from Steam's list. (You can also use
   the F1 menu > Game > **Invite friends**, or **Copy guest link** for a friend without Steam.)
3. Once your friend has joined and pressed a button on their controller, start a **Local play** game for 2 players:
   your friend is player 2.

**One controller plugged in on your side.** The game is limited to 2 players: with two controllers plugged into your
PC, there is no room left for your friend. Unplug the second one before inviting them.

## 7. Online play in a browser

The game's **Online play** streams the game to your friend's browser through a Cloudflare link. **Your friend needs
only a browser** (Chrome, Edge or Firefox; also on a phone), not Steam nor the game. Nothing to set up on your side:
no Steam, no port to open.

1. In the game's menu, choose **Online play** (or F1 > Game > Online play in a browser > **Start and copy the link**).
   The first time, `cloudflared.exe` (55 MB, Cloudflare's own program, checked) is downloaded next to
   `orbitals-together.exe`.
2. A few seconds later a message says the link is copied: an address `https://<words>.trycloudflare.com`. **Send it
   to your friend** (Discord, chat...).
3. Your friend opens it and presses **Sound: on**. Their gamepad, their keyboard (WASD to move, J/K/U/I = A/B/Y/X,
   Q/E = L/R, 1/3 = ZL/ZR, Enter = +) or, on a phone, the touch controls (two sticks and ZL/ZR) are player 2. A message tells you when they are in.
4. Start a **Local play** game for 2 players.

- **One friend**: with two controllers plugged into your PC there is no free player; unplug the second one.
- Picture at 30 frames a second, or 60 with **F1 > Game > Browser stream frames per second** when frame generation is
  on (Chrome or Edge at 1080p; with Firefox, choose 720p). **F1 > Game > Browser stream quality**: 480p (about 1.5
  Mb/s of upload from your PC), 720p (4.5 Mb/s, the default) or 1080p (8 Mb/s, more work for your processor); the rate
  then follows the connection. The page's **Stats** button shows the delay, the frames a second and the rate.
- **The link is the key**: anyone who has it can join while the stream runs. F1 > Game > **Stop** ends it, and so
  does quitting the game.
- Your friend's gamepad follows your F1 > Controls > **Button layout**: in Automatic, an Xbox or PlayStation pad goes
  by its labels. The game's prompts show each player's own controller (yours on your half, your friend's on theirs).

## 8. Graphics settings

Open the menu with **F1**. Every setting starts at what the console does; the lighter ones are for weaker PCs.
"At once" settings apply while you play, the others at the next game start.

**Screen tab**

| Setting | Choices (default first) | What it does |
|---|---|---|
| Fullscreen | Off, On | The game fills the screen; F11 toggles it. At once. |
| Window size | 1920x1080, … | The window's size when not fullscreen. At once. |
| Ultrawide FOV | Off, On | Keeps the game's vertical field of view, so a window wider than 16:9 shows more on the sides. The wider picture applies at the next start. |
| Presentation | Mailbox, VSync, Immediate | How finished frames reach the screen. At once. |
| Graphics card | automatic (the first dedicated card), … | The card that draws the game, when the PC has several. Next start. |
| Performance overlay | Off, FPS, Full | Frame rate in the top right corner; Full adds frame times, CPU, GPU and memory load and temperatures. F10 cycles the modes. At once. |
| Frame generation | Off, Automatic, 2x, 3x, 4x | Frames made between the game's own: 2x turns 30 fps into 60. Adds up to one frame of delay, and fast motion can smear. Not on the console. At once. |
| Picture shape | Keep (bars), Stretch | When the window's shape differs from the game's 16:9: black bars, or stretched. At once. |
| HDR | Automatic, Off | The game's own HDR picture when Windows is in HDR (Settings > Display > Use HDR). At once. |

**Graphics tab**

| Setting | Choices (default first) | What it does |
|---|---|---|
| Scaling to the window | AMD FSR 1 | How the picture is enlarged when the window is bigger than the game's picture. At once. |
| FSR sharpness | 80 % (0 to 100) | Sharpening after FSR; 0 turns it off. At once. |
| Quality | Console, High, Very high | Sets texture filtering at once: High 8x, Very high 16x. |
| Texture filtering | Game, 2x, 4x, 8x, 16x | Sharpness of textures seen far away or at a low angle. Game uses what each texture asks for. Small effect on the frame rate. Next start. |
| 3D resolution | Stock, 100 %, 75 %, 67 %, 50 % | The share of each view the game renders its 3D at, then scales up; the HUD stays sharp. At 50 % a split-screen view renders at 480x540 instead of 960x1080. Lighter for the graphics card, blurrier; it does not help a PC held back by its processor. Next start. |

## 9. If something goes wrong

Open an [issue](https://github.com/sinedgiveaways/Orbitals-Together/issues) and attach the logs from the game folder:

- `logs\orbitals.log` (the game and the launcher), which starts with `sys:` lines about your PC and its graphics driver;
- `logs\setup.log` (the setup).

Or let the start screen gather them: **Game files** > **Make a diagnostic zip** makes one zip with these logs, your
settings and a few facts about the PC, in the `diagnostic` folder of the game folder. It has no game files and no saves,
and nothing is sent: you attach it yourself.

Say what you were doing, and add a screenshot or a video if you can.

For a bug that comes and goes, turn on F1 > Advanced > Diagnostics > **Diagnostic mode** and restart: press **F9** when
the bug is on screen, and the diagnostic zip takes that capture too ([docs/diagnostic-mode.md](docs/diagnostic-mode.md)).

## 10. Fork and improve the project

Anyone can **fork** this repository (the **Fork** button at the top of the page), change the code and publish their
own version, under the terms of the GPL-3.0.

- **The source code** of the published version is in this repository: `runtime/` (the runtime that replaces the
  console), `recomp/` (the recompilation of the AArch64 code to C), `sm86/` (the shader translation to SPIR-V),
  `tools/` (build, setup, diagnostics), `i18n/` (the menu's translations), `docs/` (documentation and roadmap),
  `recomplauncher.json` (how [RecompLauncher](https://recomplauncher.com) starts the game; every release zip has it),
  `tests/` (the tests), `pyproject.toml` and `uv.lock` (the tools' Python and its packages, for `uv`),
  `LICENSE-MIT` (the MIT notice of the code written before 17/11/2026), `.gitignore`, and `.kiro/`
  (Kiro's steering, which points it at the shared AI files).
- **Build the Windows package in your fork**: **Actions** tab > **Build Windows** > **Run workflow**. The workflow
  compiles `orbitals-together.exe` (cross-compiled from Linux with llvm-mingw) and gives the full package as an
  artifact. Locally, on Linux: `uv run tools/build/windeps.py`, then
  `uv run tools/build/build.py --target windows --dist --runtime-only`, `uv run tools/build/dist.py --target windows`
  and `uv run tools/build/release.py --target windows --version 1.0.1`.
- **Before changing anything**, read [AGENTS.md](AGENTS.md) and [CONTRIBUTING.md](CONTRIBUTING.md): no emulation (no
  CPU interpreter, no GPU emulation), **no game file in git**, GPL-3.0-compatible licenses only, the console's
  behaviour by default. [DEVELOPMENT.md](DEVELOPMENT.md) describes how the code is organized and
  [docs/roadmap.md](docs/roadmap.md) what is left to do.
- **Your fork must stay under the GPL-3.0**: keep the [LICENSE](LICENSE) file and the copyright notices, and publish
  the source code of what you distribute.
- **Suggest an improvement here**: open a pull request from your fork. Accepted improvements are tested in a test
  build before they ship in a final version.

- AI assistants share [AGENTS.md](AGENTS.md) + [docs/ai-memory.md](docs/ai-memory.md) (Codex, Kiro, ChatGPT).
  Claude Code → [CLAUDE.md](CLAUDE.md) · Gemini CLI → [GEMINI.md](GEMINI.md) · Copilot → [.github/copilot-instructions.md](.github/copilot-instructions.md).

---

## 11. Patch notes

What each version added or fixed, newest first. The full notes, with what was tested and the known issues, are in
[CHANGELOG.md](CHANGELOG.md).

- **1.0.1** (31/12/2026): the setup works with a **`.nup` used where it is** (it stopped at the shaders), and it
  compiles the game code about 30 % faster.
- **1.0.0** (28/12/2026): objects keep their speed **below 30 frames a second** (physics sub-steps), and RecompLauncher no
  longer takes a normal quit for a crash.
- **0.7.7** (28/12/2026): a **Together** tab in the F1 menu, with our three games and their GitHub pages.
- **0.7.6** (26/12/2026): **public games** for the co-op over the internet (joined from a list, no code to copy), with
  a password and a player name.
- **0.7.5** (24/12/2026): the game's prompts show **each player's controller** (PlayStation or Xbox icons), photos
  of the controllers on the local game's screen, the browser stream up to 60 frames a second, and the setup no longer
  runs out of memory. Run the setup again after updating.
- **0.7.4** (23/12/2026): Internet co-op paired with copy and paste buttons in the launcher, the launcher shows what
  an update changes, and previous saves can be restored from the Profiles page.
- **0.7.3** (23/12/2026): **LAN co-op over the internet** (experimental), and the browser stream encoded by the
  graphics card (H.264).
- **0.7.2** (22/12/2026): the browser link comes faster and warns when Cloudflare does not publish it, a **Copy the
  link** button, and the handheld console mode is gone.
- **0.7.1** (22/12/2026): a **3D resolution** setting for weaker graphics cards, LAN games found on their own,
  and a browser stream that follows the connection better (480p to 1080p quality).
- **0.7.0** (22/12/2026): **LAN co-op** between two Windows PCs on the same network, from the start screen. The
  browser player gets ZL/ZR and a camera stick on touch screens, and ZL/ZR on more gamepads.
- **0.6.20** (16/12/2026): fix for the streaks, red and orange screens and dark patches that came and went (chapters 2,
  6, 8, 12), and for 4 fps on RTX 50 cards (30 fps on an RTX 5070 Ti).
- **0.6.19** (13/12/2026): fix for white dots and lines on surfaces with AMD graphics cards, and for huge black
  polygons seen once at the gunner's seat in co-op.
- **0.6.18** (12/12/2026): **faster**: the game no longer waits for each frame's GPU work before it goes on.
  An RTX 4080 now holds the console's 30 fps in the heavy scenes (17 to 26 fps before), an i7-4790K with an RTX 2060
  Super runs 17 to 27 fps (7 to 14 before).
- **0.6.17** (12/12/2026): fixes for **AMD graphics cards**: the first level no longer hangs on a black screen while
  it loads, and the game no longer stops after two minutes when it enters split screen.
- **0.6.16** (10/12/2026): **Ultrawide** support. With **Ultrawide FOV** on (F1 > Screen), a 21:9 or wider window shows
  more of the level on the sides instead of black bars, split screen included. The window size list offers 2560x1080,
  3440x1440 and 3840x1600.
- **0.6.15** (09/12/2026): fixes for wrong textures in chapters 6 and 10. Each draw is replayed faster. New
  **diagnostic mode** (F1 > Advanced > Diagnostics) with F9, Shift+F9 and F7 captures for bug reports.
- **0.6.14** (08/12/2026): the setup writes the chapter list of the F1 menu's **Level** tab.
- **0.6.13** (08/12/2026): 2 791 shaders become structured code and 4 more are translated. New **Level** tab in the F1
  menu, to load the start of any chapter.
- **0.6.12** (08/12/2026): 17 more shaders translated.
- **0.6.11** (07/12/2026): 35 more shaders translated. The load pause of the first minute is shorter (about 1.6 s down
  to 1.35 s).
- **0.6.10** (07/12/2026): 155 more shaders translated. The start screen shows how many are left.
- **0.6.9** (06/12/2026): when player 1's controller is unplugged, player 2's becomes player 1's. The addresses that let
  someone join a browser game are no longer written to the log or the diagnostic zip.
- **0.6.8** (06/12/2026): Local Play with fewer controllers than players can continue in a friend's browser. New
  **Game files > Make a diagnostic zip** on the start screen.
- **0.6.7** (05/12/2026): a folder whose setup stopped is no longer taken for a ready one, and an empty shader cache file
  is rebuilt.
- **0.6.6** (05/12/2026): Easy Setup in [RecompLauncher](https://recomplauncher.com): the launcher sets the game up and
  starts it.
- **0.6.5** (05/12/2026): RecompLauncher support.
- **0.6.4** (04/12/2026): no more crash when the game is closed right after it starts.
- **0.6.3** (04/12/2026): the depth-bounds test the game asks for is applied, and particle data is read correctly.
- **0.6.2** (04/12/2026): the setup no longer reports the game ready when shaders are missing.
- **0.6.1** (04/12/2026): fixes to the VRAM mirror and to the setup's shader step.
- **0.6.0** (04/12/2026): no more stains on the asteroids, no more streaming glitches on other textures, and no more
  triangles sticking out of the characters for one frame.
- **0.5.0** (29/11/2026): fixes for the mission "Fouiller le vaisseau abandonné" and a crash. The gunner's view no longer
  turns yellow, and the asteroid field no longer shows multicolour streaks. New option to skip the startup logos (F1 >
  Menu).
- **0.4.0** (28/11/2026): **Online Play in a browser**: a friend plays player 2 from their browser, with a gamepad, a
  keyboard or touch controls.
- **0.3.0** (27/11/2026): first public build. Orbitals Deluxe Edition 1.0.5 runs from boot to its levels in split screen
  at 30 fps, with two local controllers or a friend over Steam Remote Play Together. All 20 menu languages.

---

## Together games

Our three games, to play with your friends:

**MKW Together**\
https://github.com/sinedgiveaways/mkw-remote-together

**Orbitals Together**\
https://github.com/sinedgiveaways/Orbitals-Together

**Mario Tennis Fever Together**\
https://github.com/sinedgiveaways/Mario-Tennis-Fever-Together

---

## License

Orbitals Together is free software under the **GNU GPL version 3 or later** (see [LICENSE](LICENSE)). The source
code of each version is in this repository, at the tag of the same name (for example `v0.6.5`); versions up to 0.5.0
are also on [sinedgiveaways/pmocer-latibro](https://github.com/sinedgiveaways/pmocer-latibro/tree/v0.5.0).

Orbitals belongs to its rights holders. This project is not affiliated with or endorsed by them, nor by Nintendo,
Valve or NVIDIA. No game data is distributed: you must own the game.

