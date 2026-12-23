# runtime/ui/launcher

The start screen, before the game, and the setup of the game files. **Game files → Choose game folder** selects a new
or existing installation and reopens the launcher with it. Prepared files, saves, settings and caches use that folder;
the executable, setup tools and updates stay beside the launcher. Choosing a folder does not move existing files.
An unsupported path shows an error without changing the current installation. The full resolved path can contain at
most 768 UTF-8 bytes; paths ending in spaces or tabs are preserved.
On Windows it must also fit 131 UTF-16 units, leaving space for generated files below `MAX_PATH`; the error message
shows this platform-specific limit. Unsupported stored paths fall back to the launcher folder for recovery.

On Windows, **LAN co-op** opens the host and direct-IP join options for two prepared installations on the same local
network; the page also lists the hosts it finds on the network (`sdk/ov/ov_landisco.h`), another version greyed out. The address and role apply to the next game process and are not written to the installation's settings.

| File | What it is |
|---|---|
| `launcher.cpp`, `launcher.h` | Start screen before the game (a column on the left: the port's logo and the title, Play, the profile that plays, then Settings, Game files, Desktop shortcut and Quit; the game files' state at the lower left, the version at the lower right; the Game files page also says how many programs the setup could not translate, the distinct hashes of `spirv/failed-setup.tsv`) in its own window with SDL_Renderer; always in the player's build, with `--launcher` in `build/orbitals-together`. Test: `ORBITALS_LAUNCHER_SHOT=<frame>[:<page>[:<tab>]]` |
| `launcher_backdrop.cpp`, `launcher_backdrop.h` | The start screen's background: the player's `splash.png` scaled to cover, over the whole main page, else the port's logo flag drawn large and waving, in the page's dark tones (no art of the game ships) |
| `launcher_logo.cpp`, `launcher_logo.h` | The port's logo drawn with ImGui, the main page's intro (its elements fade and rise in one after the other) and the fade of a page coming in |
| `launcher_image.cpp`, `launcher_image.h` | The start screen's pictures, built into the executable from `images/`: `background` behind the start screen and `drapeau` as the mark beside the title and the icon of the start screen and game windows. A `background.png`/`.jpg` (or the older `splash.png`) or `drapeau.png`/`.jpg` beside the executable comes first. PNG and JPEG through `third_party/stb` |
| `images/` | `background.png` and `drapeau.jpg`, royalty-free pictures the owner chose (27/11/2026, the exception in AGENTS.md) |
| `launcher_look.cpp`, `launcher_look.h` | The start screen's own look: its palette (dark blue-grey, the logo's blue for the main action), its ImGui style and the colours it gives the settings rows; the in-game menu keeps `menu_look` |
| `launcher_players.cpp`, `launcher_players.h` | The Profiles page: each player's name, which one the next start plays (`ORBITALS_PLAYER`), a new one, and removing one (its folder moved to `profile/players/deleted`); the folders and names are `core/base/players.c`. Test: `ORBITALS_LAUNCHER_SHOT=<frame>:players`, `ORBITALS_LAUNCHER_PLAYER_NEW=<name>`, `ORBITALS_LAUNCHER_PLAYER_PICK=<id>` |
| `launcher_saves.cpp`, `launcher_saves.h` | The Profiles page's save section: the player's folder opened in the file manager, and the three previous saves (`save-backup`) with Restore, which writes `<profile>/save-restore` for the next game start (`sdk/fs/fs_host.c save_restore`) |
| `launcher_setup.cpp`, `launcher_setup.h` | The setup of the files page: `tools/prepare/prepare.py` in a child process (SDL_Process) with the package's Python, `--game` for the chosen installation and `--runtime` for the executable, and its progress line by line; `launcher_process` starts every Python tool of the launcher without a console window on Windows |
| `launcher_prepare.cpp` | `orbitals-together --prepare [--source=COPY] [--accept-nvidia-license]`: the same setup without a window, for RecompLauncher (`recomplauncher.json` `prepare`): `progress <0..1> <text>` lines, `progress 1 Already built`, `wrong-input game <why>` for a copy the setup refuses, the reason last on failure |
| `launcher_diag.cpp`, `launcher_diag.h` | The Game files page's diagnostic zip: `tools/prepare/diagzip.py` in the package's Python makes one zip of the logs, the settings and the machine's facts in `<game>/diagnostic/`, its last line (`done <zip>` or `error <why>`) read by a thread; the page shows the path and opens the folder. Reads only, sends nothing |
| `launcher_lastrun.cpp`, `launcher_lastrun.h` | How the last game ended (`tools/prepare/lastrun.py` against `tools/github/signatures.toml`): a known problem with its issue, one a newer release fixes, or an unknown error with the bug form |
| `launcher_update.cpp`, `launcher_update.h` | The update: at start (`ORBITALS_UPDATE_CHECK`, Menu tab), GitHub's latest published release offered on the start screen (with `ORBITALS_UPDATE_TEST` on Windows, the owner's test builds too: the key in `test-builds.key`, DPAPI-encrypted, to `update.py` on stdin); `tools/prepare/update.py` downloads it, then the new files replace the old ones (Windows: renamed to `*.old`; Linux: the AppImage) and the program starts again, which sets up again only what changed. Test: `ORBITALS_UPDATE_AS=<version> ORBITALS_LAUNCHER_UPDATE=1` |

`launcher_internet_win.cpp`, `launcher_internet.h`: the Internet LAN pairing page's helper (`internet/game-peer.cjs`), started hidden with its stdin and stdout on pipes (`ORBITALS_INTERNET_UI=1`): its `OTUI` lines give the page its steps, the friend's code goes to its stdin, and once the game runs the launcher quits.
