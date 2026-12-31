# Changelog

Each version's section is that release's notes: `tools/build/notes.py` puts it into `docs/release-template.md` (install,
updating, known issues, reporting) for the GitHub release. A section is headed `## [X.Y.Z] - YYYY-MM-DD` and has a
summary paragraph, `### Changes`, `### Tested` (what was run before publishing) and optionally `### Known issues`.
The releases of the project this one was forked from (0.1.0 to 0.1.12) are in git history, not here.

## [1.0.1] - 2026-12-31

Orbitals Together 1.0.1: the setup works with a **`.nup` used where it is**, which stopped at the shaders, and it
**compiles the game code faster**. Thanks to the player who sent us their diagnostics: they led us to the bug.

### Changes

- **A `.nup` used where it is**: with "Use it where it is", the setup stopped at the shaders with "There is no earlier
  setup in this folder". The game's largest file, over 4 GB, could not be written out of the `.nup`. It now is, and a
  setup that fails there says why. Copying the `.nup` (the default) was not affected.
- **Faster setup**: the game code is compiled by LLVM's own clang, of the same version as before, about 30 % faster on
  Windows. The package is about 40 MB larger.

### Tested

- Windows 11 (owner, 31/12/2026, a test build of these changes): the whole setup from a `.nup` used where it is, which
  failed with 1.0.0 the same day, then the game.
- Checked by tests: the writes of a file over 4 GB, and the compile on clang with the old compiler's command lines.

## [1.0.0] - 2026-12-28

Orbitals Together 1.0. Objects keep their speed when the game runs **below 30 frames a second**, and RecompLauncher no
longer takes a normal quit for a crash.

### Changes

- **Physics below 30 FPS**: the game takes one physics step per frame, capped at 33 ms, so in the heaviest scenes
  objects moved slower than they should. Unreal's sub-steps now split a long frame into steps of at most 36.5 ms, up
  to 3. At 30 frames a second and above a frame still takes one step, as on the console. `ORBITALS_PHYSICS_SUBSTEPS=0`
  leaves the game's own.
- **RecompLauncher**: quitting the game normally is no longer shown as a crash.

### Tested

- Windows (owner, 28/12/2026, a test build of these changes, with a pacing change since taken out): chapter 6 played, the sub-steps applied (the log's
  `physics:` lines), the frame rate as before. Their effect on the speed below 30 FPS was not measured.
- Checked by tests: the whole test suite, and the RecompLauncher file against its schema.

## [0.7.7] - 2026-12-28

A **Together** tab in the F1 menu: our three games, MKW Together, Orbitals Together and Mario Tennis Fever Together,
each with the link to its GitHub page.

### Changes

- **Together** (F1 > Together, the menu's last tab, named the same in every language): the title of each of our three
  games and, under it, the link to its GitHub page. A or a click opens it in the browser; the row then says whether the
  browser opened.
- The README has the same list, under **Together games**.

### Tested

- Windows (owner, 28/12/2026, test build of this code): the Together tab, each link opened in the browser.
- Checked by tests: the menu's text catalogs in every language, and the build's name check, which lets the sister
  game's title and address through.

## [0.7.6] - 2026-12-26

**Public games for the co-op over the internet**: a host ticks **Public game** and its game is listed for the players
of the same version, who join it from **Public games** with no code to copy. A password and a player name come with
it. No new setup is needed after this update.

### Changes

- **Public games** (Co-op LAN page, Internet): a host who ticks **Public game** before **Internet: Host** is listed for
  the players of the same version of Orbitals Together; they open **Public games** and press **Join**, and the game
  starts on both PCs as with codes. The list goes through Nostr's public relays, with no sign-up and no server of ours;
  it holds no address, and the invitation and the response travel as messages only the two PCs can read. The player
  who joins sees the host's IP address, as with codes. Once a second player is answered the game leaves the list. The
  invitation code still works beside it: the first answer wins.
- **Password**: the host may type a password for the game; only a player who types the same one in **Game password**
  joins. It is kept for that game only and never saved.
- **Player name**: shown in the public list and to the other player.

### Tested

- Windows (owner, 26/12/2026, test build of this code), between an i7-13700KF and RTX 4080 and an i7-4790K and RTX 2060
  SUPER on different networks: a public game with a name and a password, joined from the list, and the game started on
  both PCs.
- Checked by tests: two real helpers through a Nostr relay on this machine (a wrong password refused, the right one
  joins, another version sees nothing, the game leaves the list once paired), and the code pairing as before.

### Known issues

- Public games and their texts are in English and French only, as the rest of the co-op over the internet.

## [0.7.5] - 2026-12-24

The game's buttons show **each player's own controller**: PlayStation or Xbox icons in the game's prompts, player by
player, and a photo of their controller on the local game's controller screen. The browser stream can go up to **60
frames a second**. The setup no longer runs out of memory on PCs with little free memory. **The game code changes:
run the setup again after this update** (the launcher asks for it).

### Changes

- **Controller icons per player**: the game's own prompts (Join, Ready, actions in the level, skip a cutscene) show the
  buttons of the controller of the player each one is for: PlayStation icons for a PlayStation controller, Xbox icons
  for an Xbox one, triggers and sticks included, in split screen, with Steam Remote Play Together and with a friend in a
  browser (their gamepad's kind comes from the browser). The local game's screen and the character choice follow each
  player, also when the characters are swapped. On by default; `native_prompts = 0` in `orbitals.ini` turns it off.
- **Controller photos**: on the local game's controller screen (the two controllers on red), a player with a
  PlayStation or an Xbox controller sees a photo of it instead of the Switch drawing; a Nintendo controller or no
  controller keeps the game's drawing. It follows a controller plugged in or out. The photos' sources and licences are
  in the zip's `licenses` folder.
- **60 frames a second in the browser** (F1 > Game > **Browser stream frames per second**, 30 by default): with frame
  generation on and H.264, the frames it makes go out too. A browser that cannot keep up skips ahead instead of falling
  behind, and after a few seconds goes back to 30 frames a second by itself. Chrome and Edge keep up at 1080p; with
  Firefox, choose 720p.
- **Setup memory**: the setup starts fewer code generation jobs when the PC has little free memory, and starts again
  with half of them after a memory error, instead of failing (a friend's PC, 23/12/2026).

### Tested

- Windows (owner, 23-24/12/2026, test builds of this code), on an i7-4790K and RTX 2060 SUPER and an i7-13700KF and
  RTX 4080, with a DualSense and an Xbox controller: icons per player in split screen, with Steam Remote Play Together
  and in a browser; the local game's screen, the character choice and a character swap and back; the photos on the
  controller screen, with a controller unplugged and plugged in again; the browser stream at 60 frames a second in
  Chrome at 720p and 1080p, and in Firefox at 1080p falling back to 30 without delay.
- The setup with little free memory, on a friend's PC with an RX 7900 XT (test build of the fix, 23/12/2026).
- The Windows build and the tests pass in CI.

### Known issues

- Nintendo-labelled controllers keep the game's own icons and drawings; they were not tried.
- The halo behind a ready controller on the controller screen keeps the Pro Controller's outline.
- The skip prompt of a cutscene after a character swap was not tried.
- Online play in a browser depends on Cloudflare's quick tunnels, which were down for hours on 22 and 23/12/2026.
- LAN co-op over the internet has no relay: two players both on mobile networks, or both behind a shared address
  (CGNAT), may not connect.
- H.264 for the browser stream was tried on an NVIDIA card only; on AMD or Intel an encoder error falls back to VP8.
- Chapter 6 is slow even on fast PCs (about 18 fps on an i7-13700KF and RTX 4080).
- The GPU hang at a death in split screen on some AMD cards (#25) is not fixed yet.

## [0.7.4] - 2026-12-23

LAN co-op over the internet is paired from the launcher with **copy and paste buttons** instead of a console window,
the launcher says **what an update changes**, and the Profiles page can **restore one of the previous saves**. The game
code and the shaders do not change: no new setup is needed after this update.

### Changes

- **LAN co-op over the internet**: **Internet: Host** and **Internet: Join** open a page of the launcher. The host
  chooses **Copy the invitation** and sends it privately; the friend chooses **Paste the invitation**, then **Copy the
  response** and sends it back; the host chooses **Paste the response**. The page shows each step, asks again for a
  wrong or expired code instead of ending the session, and says when no direct connection is possible. The game then
  starts on both PCs and the launcher closes.
- **What an update changes**: when the launcher offers an update, a panel beside the menu shows the release's summary
  and its list of changes (in English, from the release notes). It shows from the next update on: the version you
  have now does not read them yet.
- **Saves** (start screen > **Profiles**): a section per profile, the one that plays next open. **Open the save
  folder** shows it in the file manager, to copy your saves to another PC. The game already keeps the three saves
  before the current one; each is listed with its date and time, with **Restore**: it replaces the current save at
  the next game start, and the current one is kept among the previous saves, so you can go back.

### Tested

- Windows (owner, 23/12/2026, test builds of this code): Internet pairing between an i7-4790K and RTX 2060 SUPER
  hosting and an i7-13700KF and RTX 4080 joining, a wrong code refused and asked again, both players playing; the
  update panel beside the menu; every profile's previous saves listed, one restored at the next start and back again.
- The Windows build passes in CI.

### Known issues

- Online play in a browser depends on Cloudflare's quick tunnels, which were down for hours on 22 and 23/12/2026.
  Steam Remote Play Together and LAN co-op over the internet do not use them.
- LAN co-op over the internet has no relay: two players both on mobile networks, or both behind a shared address
  (CGNAT), may not connect.
- H.264 for the browser stream was tried on an NVIDIA card only; on AMD or Intel an encoder error falls back to VP8.
- Chapter 6 is slow even on fast PCs (about 18 fps on an i7-13700KF and RTX 4080).
- The GPU hang at a death in split screen on some AMD cards (#25) is not fixed yet.

## [0.7.3] - 2026-12-23

**LAN co-op over the internet** (experimental): two PCs on different networks, each running its own game, with no
VPN or Steam. The browser stream is now **encoded by the graphics card** (H.264) when it can. The game code and the
shaders do not change: no new setup is needed after this update. The zip is about 40 MB larger (the Internet helper).

### Changes

- **LAN co-op over the internet** (start screen > **LAN co-op** > **Internet: Host** or **Internet: Join**): a window
  opens on each PC; the host sends the invitation it shows to their friend, the friend pastes it and sends back the
  response, and the game starts on both, as a LAN session. Send them privately (a direct message): they expire after
  15 minutes. The connection is direct between the two PCs (WebRTC, with libdatachannel), with no relay server: it can
  fail when both players are behind restrictive routers or mobile networks, and the window says so. Windows may ask to
  let `node.exe` (the helper, in the new `internet` folder) use the network: allow it. Only the other player's game
  is reached; the ordinary LAN co-op does not change. From the other assistant's work, packaged and checked here.
- **Online play in a browser**: the picture is encoded by the graphics card's own encoder (NVIDIA NVENC, AMD AMF, Intel
  Quick Sync, through Windows Media Foundation) as H.264 when the friend's browser decodes it, instead of VP8 on the
  processor. Same picture quality, less work for the processor. VP8 stays when the browser or the PC cannot, and after
  any encoder error. `stream_codec = vp8` in `orbitals.ini` keeps VP8. The page's **Stats** show the codec.

### Tested

- LAN co-op over the internet, Windows (owner, 23/12/2026, test builds of this code): host i7-13700KF and RTX 4080 on
  Ethernet, guest i7-4790K and RTX 2060 SUPER on 4G; the Deluxe add-on on both, both players playing, no error. The
  ordinary LAN co-op still works with the same build.
- Online play in a browser (owner, 22/12/2026, RTX 4080): H.264 in Firefox, Chrome and Edge, 30 frames a second from
  capture to the screen with none lost at 1080p, 720p and 480p, switched during play; the same quality as VP8.
- The Windows build passes in CI.

### Known issues

- LAN co-op over the internet has no relay yet: two players both on mobile networks, or both behind a shared address
  (CGNAT), may not connect. Not tried yet.
- H.264 was tried on an NVIDIA card only; on AMD or Intel an encoder error falls back to VP8.
- Chapter 6 is slow even on fast PCs (about 18 fps on an i7-13700KF and RTX 4080).
- On an RTX 4080 the game sometimes stops at the start, just after the logos (`upload submit failed (-4)`); starting
  again works.
- The GPU hang at a death in split screen on some AMD cards (#25) is not fixed yet.

## [0.7.2] - 2026-12-22

The browser link comes faster and says when Cloudflare is the problem, a **Copy the link** button, and the
unused handheld console mode is gone. The game code and the shaders do not change: no new setup is needed after this
update.

### Changes

- **Online play in a browser**:
  - The link comes once Cloudflare has registered the tunnel, about 5 seconds after the start, instead of the moment
    cloudflared prints an address that does not work yet. Its address is then checked in the background: when it still
    does not resolve after 60 seconds, a notice says Cloudflare has not published it (your friend would see "address
    not found") and to stop and start the stream again or try later. That was the case for hours on 22/12/2026.
  - F1 > **Game**: a **Copy the link** row under **Start** shows the link while the stream is on and copies it to the
    clipboard again (the notice that gives it lasts 20 seconds).
- F1 > **Graphics**: the **Console mode** row (docked or handheld) is gone. In handheld mode the game asked for its
  controllers over and over and never let the player in; on a PC it brought nothing. The game is always told it is
  docked, as before by default; an `operation_mode = handheld` left in `orbitals.ini` is ignored.
- The README has a **Graphics settings** section: the Screen and Graphics options checked in the game, their choices
  and when each applies.
- The log names the file a game read came from (`romfs: the game opened … (LAN session overlay)` or
  `(render scale overlay)`) instead of saying `lan:` for both, also outside a LAN session.

### Tested

- Online play in a browser, Windows, RTX 4080 (owner, 22/12/2026, test builds of this code): the tunnel registered
  4.8 s after the start, the link came at once, its address resolved 5 s later and a friend joined in 1080p. During
  Cloudflare's outage the log said the address did not resolve after 60 s. **Copy the link** copied the link.
- The Console mode row is no longer in the menu (owner, test build `ad336e2`).
- The Windows build passes in CI.

### Known issues

- Chapter 6 is slow even on fast PCs: about 18 fps on an i7-13700KF and RTX 4080. About 12 ms of each frame is the
  wait that keeps the GPU from rewriting the CPU's bytes (the fix of the streaks in 0.6.20); without it the scene
  would still miss 30 fps.
- On an RTX 4080 the game sometimes stops at the start, just after the logos, with `upload submit failed (-4)` in the
  log (twice in about ten starts on 22/12/2026); starting again works. The cause is not found yet.
- The GPU hang at a death in split screen on some AMD cards (#25) is not fixed yet.
- LAN co-op is for two PCs on the same local network only, not over the internet.

## [0.7.1] - 2026-12-22

A **3D resolution** setting for weaker graphics cards, **LAN games found on their own**, and a browser stream that keeps
up better with the connection. The game code and the shaders do not change: no new setup is needed after this update.

### Changes

- **3D resolution** (F1 > **Graphics**, read at start): **Stock** (the default, nothing changes), 100, 75, 67 or
  50 %. The game renders its 3D at that share of each view and scales it up; the HUD stays sharp. At 50 % a
  split-screen view renders at 480x540 instead of 960x1080. Done through Unreal's
  `r.SecondaryScreenPercentage.GameViewport` in the player's Switch 2 `Engine.ini`, on top of the LAN session's
  settings; `r.ScreenPercentage` has no effect in this game. It lowers the graphics card's work (about a fifth of the
  GPU time at 50 % on an RTX 2060 SUPER), not the processor's.
- **LAN co-op**: the page lists the games hosted on this network (**Games on this network**, **Join** next to each);
  **Join by IP** stays. The search uses the game's own UDP port 7777. A host of another version shows greyed out with
  its version, and Join by IP refuses it instead of failing later.
- **Online play in a browser**:
  - **Browser stream quality** (F1 > **Game**, applies at once): 480p (about 1.5 Mb/s), 720p (4.5 Mb/s, the default,
    as before) or 1080p (8 Mb/s).
  - The rate now follows the connection: it goes down when the browser's round trip rises above its resting value or
    frames are dropped, and back up when the link is clean. The page's **Stats** button and F1 show the round trip,
    the frames a second and the rate.
  - The picture is captured on a steady 30 fps cadence: before, a frame shown early after a late one was skipped, so
    the browser got about 22 frames a second for 25 shown by the game.
  - The log counts the frames at each step, from the capture to the browser's screen, every 10 seconds.
- A fix in the RomFS overlays: when two of them added the same file, the loser's entry stayed after its strings were
  freed, so a later read could use freed memory. The LAN session and the 3D resolution both add `Engine.ini`.

### Tested

- 3D resolution, Windows, RTX 4080 (owner, 22/12/2026, test builds of this code): at 50 % a Vulkan dump of split
  screen has 480x540 per view and the HUD at 1920x1080; at Stock 960x1080 per view, same place. Windows, i7-4790K and
  RTX 2060 SUPER (owner, `test-2be0ba0`): 480x540 per view at 50 %, GPU time 6.0-6.7 ms instead of 7.6-8.4 ms; the
  slow stretch of that PC (7-8 fps) does not get faster.
- LAN game search, two Windows PCs on the same network (owner, 22/12/2026): the host answered every search and the
  join worked.
- Browser stream (owner, 22/12/2026): the three qualities switched during play, the rate and stats over 4G, the frame
  counters, and captures matching the game's frames a second after the cadence change.
- The Windows build passes in CI.

### Known issues

- Online play in a browser: since the afternoon of 22/12/2026 the links of Cloudflare's quick tunnels do not resolve
  (`ERR_NAME_NOT_RESOLVED` / "address not found" in the browser), from any network; reproduced outside the game. The
  game cannot fix it; try again later.
- The GPU hang at a death in split screen on some AMD cards (#25) is not fixed yet.
- LAN co-op is for two PCs on the same local network only, not over the internet.

## [0.7.0] - 2026-12-22

**LAN co-op** between two Windows PCs on the same local network: one PC hosts from the start screen, the other joins
by its address, and each player plays on their own screen. The browser player also gets the controls that were
missing. The game code and the shaders do not change: no new setup is needed after this update.

### Changes

- **LAN co-op** (start screen > **LAN co-op**): **Host** shows this PC's private IPv4 address; on the other PC, type it
  and choose **Join by IP**, then **Local play** on both once they reach the title. The session uses UDP port 7777 and
  only private addresses. During it the controller screen asks for one local player, and neither Steam Remote Play
  Together nor online play in a browser is offered. The game keeps its own online service setting, so the Deluxe
  title logo stays.
- Online play in a browser: the touch controls get **ZL**, **ZR** and a **right stick** for the camera. **ZL/ZR** now
  also work on gamepads the browser does not map as standard (their triggers come as axes: Firefox, some DirectInput
  pads), whose right stick no longer turns the camera on its own. The page and the README name the keyboard's ZL/ZR
  (1 and 3). RecompLauncher report 216824.
- Diagnostics for the GPU hang at a death in split screen on AMD (#25): `indw:` lines name the programs that wrote an
  absurd indirect draw's arguments, and the depth bounds, stencil and culling of each pass are in frame dumps
  (`ORBITALS_DEPTH_BOUNDS`). They change nothing unless they are turned on.
- The release notes and the README no longer describe a Linux build: only Windows builds are published.

### Tested

- Windows, two PCs on the same network (owner, 22/12/2026), the CI build of this code (`0.6.20-48-g83eec2a`): three
  LAN sessions, both PCs on their own screen, the Deluxe add-on and its title logo on both, no error in the logs. Online
  play in a browser still works outside a LAN session.
- Online play in a browser (owner, 19/12/2026): touch ZL/ZR and the right stick, and a non-standard gamepad's ZL/ZR.
- The Windows build passes in CI.

### Known issues

- The GPU hang at a death in split screen on some AMD cards (#25) is not fixed yet: a particle instance count gets a
  float written into it; the investigation goes on.
- LAN co-op is for two PCs on the same local network only, not over the internet.

## [0.6.20] - 2026-12-16

Fixes for the **streaks, red and orange screens and dark patches** that came and went in chapters 2, 6, 8 and 12 (they
were absent with `memory = import`), and for the **4 fps on RTX 50 cards** (#133). **The first setup after this update
translates the shaders again** (the shader translator changed) but compiles only those whose code changed. The game
code does not build again.

### Changes

- A mirror page the CPU wrote while a merged write-back of the GPU's bytes was still to come now makes its part wait for
  that write-back (`ORBITALS_WB_MIRROR=wait`, the default; `after` is the old behaviour). Before, the page was held back,
  and the GPU's Niagara simulation read its old bytes and rewrote the CPU's particle data with garbage: the coloured
  streaks and line of chapter 8 and chapter 2, the red and orange screens. It costs about 13.6 ms a frame on an
  i7-4790K (measured); nothing visible on an RTX 4080, which keeps the 30 fps cap.
- Shader stores into a storage buffer of unknown size (an address read from a uniform block) now go back to guest
  memory, merged by bytes at the fence (`ORBITALS_WB_UNSIZED=merge`, the default; `vram` is the old behaviour). They
  stayed only in the VRAM mirror, and the next sync of a page the CPU had also written copied the whole page from guest
  memory over them. That depends on what the CPU writes in each frame, so it came and went, and it cannot happen with
  `memory = import`. Suspected cause of the dark patch in chapter 6 (not proven). It makes the completion thread
  compare more bytes; not measured on slow CPUs yet (`ORBITALS_WB_UNSIZED=ab` compares both inside one run).
- Fragment shaders the translator writes with one flag per block (branches that cannot be nested) now use one block
  index instead (`sm86/translate/flow_flags.py`). They run the same instructions, checked by the flow simulation, but
  carry one variable instead of 34 to 255 boolean values, which the RTX 50 driver (621.47) ran 11 to 48 times slower
  than an RTX 4080 did. On an RTX 5070 Ti the menu went from 22 to 30 fps and the first level from 4 to 30 fps (#133).
- A draw reads each uniform texture handle word once (`ORBITALS_HANDLE_MEMO`, on by default); the breadcrumb ring
  keeps 65,536 records when draws are marked (`ORBITALS_GPU_CRUMBS_DRAW`); measurement switches
  `ORBITALS_MIRROR_RACE` and a texture descriptor reuse count in `ORBITALS_BIND_STATS`. Links point at
  Orbitals-Together.

### Tested

- Windows, RTX 4080 (owner, 16/12/2026), the CI build of the three fixes together: one session of 9,321 frames
  (about 6 minutes) with no variable set, no streak, dark patch, wrong texture or crash seen. The chapters played in it
  are not recorded. The cause of these bugs is intermittent, so this is not a proof; a build with only the third fix
  still showed the chapter 2 streaks.
- Windows, RTX 5070 Ti (#133, 16/12/2026), the CI build of the third fix: 30 fps in the menu and in game, about 30 ms a
  frame.
- The translator tests pass, and the new block-index form runs the same instructions as the flags on 144 random flow
  graphs.
- Not run: an AMD GPU with this build (the flow form is the one AMD uses in place of the `switch (pc)`), the i7-4790K,
  Linux, the translator's census over all programs (`flow_check.py`).
- The Windows build passes in CI.

### Known issues

- Not yet confirmed on an AMD card that the white dots of 0.6.18 are gone (#25), nor that the new flow form is as fast
  there as the old one.
- The chapter 6 dark patch and the chapter 2, 8 and 12 defects may still come back; they were intermittent.
- `ORBITALS_WB_MIRROR=wait` costs about 13.6 ms a frame on an i7-4790K; `ORBITALS_WB_MIRROR=after` brings the old
  behaviour and its defects back.
- As in 0.6.19: on CPUs with 4 cores the replay's recording is the limit; loading chapters one after another from the
  F1 menu's **Level** tab can freeze the game; chapter 8 loaded from it starts without its cutscene; the sky turning
  orange in one view (`occlusion = visible` works around it); 38 shaders not translated.

## [0.6.19] - 2026-12-13

Fixes for **white dots and lines on surfaces with AMD graphics cards** and for **huge black polygons** seen once at the
gunner's seat in co-op with 0.6.18. **The first setup after this update translates and compiles all the shaders again**
(about 5 to 15 minutes on the PCs it was tried on, longer on slower ones): the shader translator changed. The game
code does not build again.

### Changes

- Fragment shaders that read a neighbouring pixel of the same 2x2 quad now do it with the quad operations instead of a
  generic subgroup shuffle (3,886 of the game's fragment shaders). AMD's Windows driver keeps the helper pixels that a
  generic shuffle may read active only for quad operations: white dots and thin white lines covered most surfaces on
  an RX 6650 XT in 0.6.18 (#25). The same was found and fixed in Liftoff (Dimi-Sama/OrbitalsPCRecomp #49, #57).
- Submits wait again until the replay has recorded them (`ORBITALS_SUBMIT_CATCHUP=rec`, the default), not for the
  GPU. 0.6.18 waited for nothing, and in a co-op session the gunner's seat drew huge black polygons in one view: the
  game rewrote storage buffers the replay had not read yet, which the copy at the submit does not cover. This keeps
  about half of 0.6.18's gain on slower CPUs (about 10 ms a frame on an i7-4790K); faster PCs still hold 30 fps.
  `ORBITALS_SUBMIT_CATCHUP=0` is the 0.6.18 behaviour.

### Tested

- Windows, RTX 4080 (owner, 13/12/2026), the CI build of these changes: setup (23 394 of 23 432 shaders, the same
  38 left), then about 14 minutes of play at 30 fps (1 % low 27.6 to 28.8 fps), no wrong texture or artefact seen, no
  stall.
- The black polygons: seen once with 0.6.18 in co-op with a browser guest; not seen in two runs at the same place with
  `rec` (about 9 minutes in all). Not a proof, the cause being intermittent.
- Not run: an AMD GPU with this build (the white dots), Linux.
- The Windows build passes in CI.

### Known issues

- Not yet confirmed on an AMD card that the white dots are gone.
- As in 0.6.18: on CPUs with 4 cores the replay's recording is the limit; loading chapters one after another from
  the F1 menu's **Level** tab can freeze the game; chapter 8 loaded from it starts without its cutscene; chapters 6,
  10 and 12 now and then show wrong textures; the sky turning orange in one view (`occlusion = visible` works around
  it); 38 shaders not translated.

## [0.6.18] - 2026-12-12

**Faster on Windows**: the game no longer waits for each submit's replay and GPU work before it goes on. On the PCs it
was measured on, an RTX 4080 now holds the console's 30 fps in the heavy scenes, and an i7-4790K with an RTX 2060 Super
gains about 20 ms a frame. Only the program changes: no setup step runs again.

### Changes

- The submits no longer wait (`ORBITALS_SUBMIT_CATCHUP` 0 by default on Windows). The uniform blocks a submission uses
  are copied when the game submits it (`ORBITALS_USNAP_AT_SUBMIT`, now on by default there), so the replay no longer
  reads the ones the game has already rewritten for the next frame: that was the cause of the coloured blocks on walls
  and ice in chapters 6 and 10 when the wait was first removed (09/12). With `ORBITALS_USNAP_AT_SUBMIT=0`, the submits
  wait until they are recorded (`rec`); `ORBITALS_SUBMIT_CATCHUP=1` brings the full wait back.
- For measurements: `ORBITALS_SUBMIT_CATCHUP=rec`, `rec-ab` and `report-ab` (with `ORBITALS_AB`).

### Tested

- Windows, owner, 12/12/2026, 3840x2160, A/B inside one run (chapters 6 and 10): about 20 ms a frame saved on an
  i7-4790K with an RTX 2060 Super, against the full wait.
- With the new default, chapters 4, 8 and 12, about 18 minutes on each PC: the RTX 4080 (i7-13700KF) at 30 fps almost
  throughout (17 to 26 fps before in the heavy scenes), the RTX 2060 Super at 17 to 27 fps (7 to 14 before); no wrong
  texture or coloured block seen, no stall, no crash.
- The Windows build passes in CI.
- Not run: an AMD GPU, Linux (unchanged there).

### Known issues

- On CPUs with 4 cores, the replay's recording (about 22 to 30 ms a frame) is now the limit.
- As in 0.6.17: loading chapters one after another from the F1 menu's **Level** tab can freeze the game; chapter 8
  loaded from it starts without its cutscene; chapters 6, 10 and 12 now and then show wrong textures (in chapter 12, a
  bright patch on the ship's ceiling in the left view); the sky turning orange and some wrong floors (`occlusion =
  visible` works around it); 38 shaders not translated.

## [0.6.17] - 2026-12-12

Fixes for **AMD graphics cards** (#25, #67): the first level no longer hangs on a black screen while it loads, and the
game no longer aborts after two minutes when it enters split screen. **The first setup after this update translates
and compiles all the shaders again** (about 15 minutes to over an hour): the shader translator changed. The game code
does not build again.

### Changes

- A shader whose jumps go through a table in its own constants by way of a uniform register (`BRXU`) is translated
  with only the table's targets as entry points, as `BRX` jumps already were. Before, every instruction became one:
  `cs 160a3a59…` had 368 and AMD's driver took over 2 minutes to build its pipeline at the split-screen entry, so the
  game's watchdog aborted (#67). It has 33 now and builds in about 0.6 s. 24 other shaders had the same shape.
- A `CALL` in a shader that fits no subroutine shape stays the jump it always was, and the subroutines that do fit
  are still copied into their calls: 503 shaders leave the `switch` form, among them `cs d5a7447d…`, which made the
  first level hang on AMD (#25).
- The largest shaders' flags are kept in one array, and the setup compiles the largest programs in a separate process
  and again without optimization when the optimizer fails, instead of stopping the setup.
- For bug reports: the log names a compute shader while its pipeline is being built, and the thread holding the
  submissions in every fence-wait line, so a freeze names what it waits for. Those lines are limited per freeze, not
  per run.

### Tested

- Windows, AMD (Samro2364, i5-10400, issue #25): the first level loads, and with the #70 build the game enters split
  screen; `cs 160a3a59…` builds in 634.9 ms instead of over 120 s.
- Windows, i7-4790K and RTX 2060 Super (owner, 12/12/2026): a full setup (23 394 of 23 432 shaders, the same 38 left
  as in 0.6.16) and 15 minutes of play from Continue without a crash or a freeze.
- The Windows build passes in CI.
- Not run: Linux.

### Known issues

- Loading chapters one after another from the F1 menu's **Level** tab can freeze the game (once, after six loads in
  a row); chapter 8 loaded from it starts without its cutscene, with no scenery in the left view.
- Frame rates stay low on CPUs and GPUs well above the console (about 12 to 25 fps on an i7-4790K with an RTX 2060
  Super, 6 to 8 fps in split screen on an i5-10400); the next work.
- As in 0.6.16: chapters 6, 10 and 12 now and then show wrong textures (in chapter 12, a bright patch on the ship's
  ceiling in the left view), the sky turning orange and some wrong floors (`occlusion = visible` works around it), 38
  shaders not translated.

## [0.6.16] - 2026-12-10

**Ultrawide** support (#38): with the new **Ultrawide FOV** switch (F1 > Screen), a 21:9 or wider window shows more of
the level on the sides instead of black bars, split-screen included. It is off by default. The game code builds again
during the setup after the update (about 10 to 15 minutes); the shaders do not.

### Changes

- **Ultrawide FOV** (F1 > Screen, or `ultrawide = 1` in `[display]`; off by default): the game keeps its vertical field
  of view and widens the horizontal one (Hor+), with its own projection code, in both views. It is a patch of five
  comparisons where the game picks the field-of-view axis (`ultrawide-yfov` in `recomp/patches-v1.txt`). The game's
  1920x1080 picture is also widened to the window's aspect (2592x1080 in a 2.4:1 window), so it fills the window
  without bars. The field of view changes as soon as the switch is turned on; the wider picture comes at the next game
  start. `ORBITALS_ASPECT` (`21:9`, `32:9` or a number) forces an aspect.
- The window size list offers the 21:9 sizes 2560x1080, 3440x1440 and 3840x1600 when the screen is large enough.
- The log gives, once per new shape, the size of the picture the game hands over and where it lands in the window.

### Tested

- Windows (10/12/2026), the CI build of the change: windowed at 3840x1600 with the switch on, the game renders
  2592x1080 and the picture fills the window with no black columns, HUD intact, for the whole session; the setting is
  loaded and applied from the F1 menu, checked in the log.
- The Windows build passes in CI.
- Not run: 32:9, a 21:9 fullscreen display, an AMD GPU (issue #25), Linux.

### Known issues

- With Ultrawide FOV on, the main menu keeps side bars: the game draws them itself inside its picture. The HUD stays
  where the game places it for 16:9.
- As in 0.6.15: chapters 6, 10 and 12 now and then show wrong textures or lose scenery in one view (in chapter 12, a
  bright patch on the ship's ceiling in the left view), chapter 8 can start without its cutscene, the sky turning
  orange and some wrong floors (`occlusion = visible` works around it), the Level tab writing the save, 38 shaders not
  translated, issue #25 on AMD.

## [0.6.15] - 2026-12-09

Fixes for wrong textures in chapters 6 and 10, a faster replay of each draw, and a **diagnostic mode** for players who
test the game: turned on in the F1 menu, it logs what a bug report needs and takes captures on F9. The shaders and the
game code do not build again. The README and its French translation, empty in 0.6.14 by mistake, are back.

### Changes

- Fragment shaders that sample a texture with an integer format (UINT/SINT) get an integer image variant, as compute
  shaders already did (#64): read as float, such a texture is undefined in Vulkan. Aimed at the coloured blocks on walls
  and ice in chapter 6.
- A texture whose mip levels the game rewrites from the CPU keeps the pages it writes while a level is being taken in:
  they counted as already taken and never reached the picture. Aimed at chapter 10's wall.
- Replay of a draw: the texel buffer views are found through an index instead of a scan, and the last uniform snapshot
  region and merged program are tried first: about 3.8 to 2.2 µs of CPU per draw in the ice cave.
- **Diagnostic mode** (F1 > Advanced > Diagnostics, or `diagnostic = 1` in `[diagnostics]`; off by default): the
  frame-time log, the flight recorder and the occlusion tests of each view every 10 s. In the game window, **F9** saves
  a screenshot, the last frames' timings and what every game thread is doing (the host function it is in, and what the
  submission side is doing); **Shift+F9** adds a dump of the next frame; **F7** or Ctrl+F9 dumps only the passes of the
  shaders in `capture_fs`, with every texture they read. Everything goes to `captures/` in the game folder, and the
  launcher's diagnostic zip takes the latest session's text files and reduced screenshots (at most 20 MB, never the
  game's textures or shaders). See `docs/diagnostic-mode.md`.
- The log names each Bink movie the game opens and closes, with how much of it was read.

### Tested

- Windows, RTX 4080 (09/12/2026), the CI builds of each change: chapters 6, 10 and 12 played without their texture
  bugs (they come and go, so this does not prove them gone); the diagnostic mode's F9, Shift+F9 and F7 captures, the
  per-view occlusion lines, the movie lines and the diagnostic zip, checked in the logs and dumps of those runs.
- The tests and the Windows build pass in CI.
- Not run: an AMD GPU (issue #25), another PC, Linux.

### Known issues

- Now and then, chapters 6, 10 and 12 show wrong textures or lose scenery in one view, and chapter 8 starts without its
  cutscene and with no scenery. The diagnostic mode is there to catch them: F9 (or Shift+F9, F7) when it happens.
- As in 0.6.14: the sky turning orange and some wrong floors (occlusion; `occlusion = visible` works around it), the
  Level tab writing the save and needing Continue from the menus, 38 shaders not translated, issue #25 on AMD.

## [0.6.14] - 2026-12-08

The setup now writes the chapter list of the F1 menu's **Level** tab (`checkpoints.txt`): in 0.6.13 nothing wrote it,
and the tab showed "No chapter list" for every player who had not run the tool by hand. The shaders and the game code
do not build again.

### Changes

- The setup's last step runs `tools/save/checkpoints.py` on your game files and writes `checkpoints.txt` in the game
  folder, once per version of the tool and of the game; the package now ships the tool. If it fails, the setup still
  ends and `setup.log` says why. The Level tab then says to press **Prepare** again.

### Tested

- Windows, RTX 4080 (08/12/2026), the CI package unpacked over a 0.6.13 install with `checkpoints.txt` removed: the
  setup ran without translating the shaders again, wrote `checkpoints.txt`, and the Level tab listed the 12 chapters.
- The setup and menu-text tests pass.
- Not run: a first install from scratch, another PC, Linux.

### Known issues

- As in 0.6.13: the sky turning orange and some wrong floors (occlusion; `occlusion = visible` works around it), the
  Level tab writing the save and needing Continue from the menus, the first chapters keeping the save's tools, 38
  shaders not translated, issue #25 on AMD to be measured.

## [0.6.13] - 2026-12-08

Most of the shaders that were a `switch` on the program counter are now structured code (2 791 of them), 4 more
shaders are translated (42 were not in 0.6.12, 38 are not now), and the F1 menu has a **Level** tab to load the start
of any chapter, for testing. **The first setup after this update translates and compiles all the shaders again** (about
15 minutes on the PC it was tried on): the shader translator changed. The game code does not build again.

### Changes

- Branches `flow.py` cannot nest (a jump from the then-part of an `if` into the middle of its else-part) are now
  written with one flag per block (`sm86/translate/flow_flags.py`): only the program's own loops are loops, in place of
  one loop around the whole program that carried every register from pass to pass. A subroutine whose return address
  is copied by `IMAD Rd, RZ, RZ, Rc` is copied into its callers too. Among the programs that change are the two that
  cost about 70 ms each time they ran on an AMD Radeon RX 6650 XT (issue #25).
- 4 more shaders: a texture handle followed through the program's branches (reaching definitions,
  `glsl/handle_flow.py`), `TXQ` of the texture type (the sample count), and a vertex shader's layer and viewport
  writes as `gl_Layer` and `gl_ViewportIndex`. 42 to 38.
- F1 menu, **Level** tab (debug): one row per chapter of the game's episode select, from `checkpoints.txt` in the
  game folder, which `tools/save/checkpoints.py` writes from your game files. In a chapter, the chosen one loads at
  once with its progress flags, tools and abilities (the game's own checkpoint load, as its debug load). From the game's
  menus, it is written into the save: choose Continue, and once the game is there it is loaded the same way. The tab
  warns that it may corrupt the save.
- `trace_refused = 1` (`ORBITALS_TRACE_REFUSED`) logs each untranslated shader a draw or dispatch uses, by its key.
- The control pipe (`ctl = orbitals`) takes `checkpoint NAME` and `zone NAME`; `tools/save/orbsave.py` shows and sets
  a save's checkpoint.

### Tested

- Offline, on the dump of all 23 432 of the game's programs: 2 791 programs' GLSL changes with the flag form, all
  compile with glslang and pass `spirv-val` for Vulkan 1.3, none is newly refused; the 2 770 in the flag form run the
  same instructions as their branch graph on 64 simulated sets of branch outcomes (`flow_sim`). The 4 newly translated
  programs compile and pass `spirv-val` too.
- Windows, RTX 4080 (08/12/2026), the CI builds: the setup translated all the shaders again; chapters loaded from the
  Level tab, in a chapter and from the menus, with their tools and abilities; no untranslated shader used
  (`trace_refused`), no error in the log, the usual frame rate once the pipelines were built.
- The 136 tests that need no compiler pass.
- Not run: an AMD GPU (whether the flag form helps issue #25 is not measured yet), another PC, Linux.

### Known issues

- The sky turns flat orange every few frames in some places (MusicHulk, the cargo ship) and some floors show wrong
  patches: the game's occlusion culling hides them, its queries reading 0 where the console's do not (`occlusion = log`
  counts them). `occlusion = visible` in `orbitals.ini` works around it, at some cost. Under study.
- The Level tab needs `checkpoints.txt` in the game folder, which this version's setup does not write: run
  `setup\python\python.exe` with `tools/save/checkpoints.py romfs --exe orbitals-together.exe > checkpoints.txt` from a
  copy of the repository, or wait for 0.6.14, whose setup writes it.
- The Level tab writes the save, and from the menus it needs Continue. For the first chapters, whose checkpoints set no
  tool, the characters keep the save's tools.
- 38 of the game's shaders are not translated; none was used in the zones tried with `trace_refused`.
- On an AMD Radeon RX 6650 XT (issue #25) the title screen ran at about 6 FPS in 0.6.12 and the memory grows: to be
  measured with this version.
- The first minutes after the setup can be slower while the pipelines of each new place are built.

## [0.6.12] - 2026-12-08

17 more of the game's shaders are translated (59 were not in 0.6.11, 42 are not now). **The first setup after this
update translates and compiles all the shaders again** (20 minutes to over an hour): the shader translator changed.
The game code does not build again.

### Changes

- The programs the setup reads from Unreal's shader libraries now get their own constants (`c[1]`) from the program's
  control section, as the programs of the older packages already did. A `BRX`'s jump table is found in them, so the
  `switch` on the program counter of 86 programs that hold one loses the labels no jump reaches (111 329 in all).
- An instruction the translator does not know is skipped when control cannot reach it. The constants follow a
  program's code and its `NOP` padding, and the decoder read them as instructions: a `FLO` with a predicate and an
  `al2p` that were data refused 3 programs.
- `ATOMG.CAS` (3 programs, also through the run-time search of the storage buffers), `SUATOM.EXCH` as
  `imageAtomicExchange` (4), `STL` and `LDL` of 8 and 16 bits (1), and `TLD.AOFFI` without a lod or a sample index (1).
  59 to 47.
- The register forms of `SUATOM` and `SUST` (`suatom_reg_`, `sust_p_reg_`) take the surface handle from Rc, where the
  translator read Rb, the data. With that, four forms the 5 programs that use them hold: an `IMAD` with a carry out
  and an `IMAD.WIDE.X`, both only with `RZ` as a factor; `F2F.F16.F32`; and a handle spilled to local memory and
  reloaded (`STL` then `LDL` at a constant address; one program spills about 5 800 slots), unless a later `STL` of the slot can
  reach the load through a loop. 47 to 42.

### Tested

- 59 to 47, offline on the dump of all 23 432 of the game's programs, program by program: 12 more translate, none that
  translated before is refused or changes reason, the 86 programs with a `BRX` differ only by removed labels and one
  folded value (`attr * w * (1 / w)` is `attr`), and all 98 programs new or changed compile with glslang and pass
  `spirv-val` for Vulkan 1.3.
- 47 to 42, the same way: 5 more translate, no other GLSL changes, and the 5 compile and pass `spirv-val`.
- Windows (07 and 08/12/2026), the CI builds of these two changes, RTX 4080: the setup translated everything again
  with 47 and then 42 refused, and the game ran the usual trip without a visible fault and without an error in the log.
- `ruff` passes, and the 110 tests that need no compiler pass.
- Not seen on screen: of the 90 programs with a `BRX` whose jump table is now found, none was in the graphics
  pipelines of that trip (954 programs); the 36 compute ones are not in the file that records them. The 5 programs of
  the second step are compute programs, and the trip may not have run them.
- Not run: another PC or GPU than the one above, a GPU without `sampleRateShading`, Linux, Proton and the Steam Deck
  (the game is Windows-only).

### Known issues

- 42 of the game's shaders are not translated (the Game files page says how many). About 4 stop on something other than
  a texture handle (2 global accesses without a storage buffer, `TXQ` of the texture type, `AST a[0x64]`, the layer
  written by a vertex shader). About 25 take their handle from a buffer or from arithmetic, which a translator cannot follow
  offline. The others hold one or two textures and floating-point values or zeros in the lanes
  between, or a uniform handle: not followed yet.
- 3 413 of the translated shaders (2 811 pixel shaders, 581 compute programs, 21 vertex shaders) are a `switch` on the
  program counter rather than structured code. For 2 776 of them `flow.py` refuses, in 95 % of the cases because a
  jump leaves the then-part of an `if` for its else-part, which ptxas's layout makes and the flags cannot express; 115
  hold a `BRX` and 522 a `CALL` or `RET` that is not copied. They run. Whether a driver compiles them slowly is not
  established (issue #25).
- A shader that loads a texture handle under a uniform guard (`@UP4 ULDC`) and samples it without one takes that
  texture also where the guard is false. Refusing it would also refuse 12 shaders that are right today, where a branch
  keeps those lanes away; `tests/test_uldc_guard.py` pins it.
- The load pause of the first minute is still about 1.35 s: Unreal's loader deserialises the packages and waits for
  the blocks the game's Oodle decompresses on three worker threads. A native decoder (ooz) for those blocks was tried
  (branch `feat/native-oodle`): 53 437 blocks identical, but the pause only 62 ms shorter, so it is not in.
- On an AMD Radeon RX 6650 XT (issue #25), two pipelines never finish building, and the game runs at about 6 FPS with
  its memory growing: one compute dispatch takes 72 ms and 16 passes of 1600x900 take 74 ms. Under study; the cause of
  the two pipelines is not known.
- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.11] - 2026-12-07

More of the game's shaders are translated (94 were not in 0.6.10, 59 are not now), and the load pause of the first
minute is shorter (about 1.6 s to about 1.35 s on the PC it was measured on). **The first setup after this update
translates and compiles all the shaders again** (20 minutes to over an hour): the shader translator changed. The game
code does not build again.

### Changes

- More texture handles kept in registers are followed: a handle sent from a general register to a uniform one and back
  under the same guard (`@!P0 R2UR`, `MOV R, UR`, `@!P0 R2UR`), a guarded `UMOV` read under a copy of its guard, and the
  lanes that hold an interpolated attribute (`IPA`, not `.CONSTANT`) where no handle is written. A uniform guard keeps
  the version of its predicate, so a later write of that predicate no longer hides what the old value proves. 94 to 76.
- Two fragment-shader instructions are translated: `PIXLD.MY_INDEX`, the sample index (`gl_SampleID`), and
  `S2R SR_THREAD_KILL`, whether the fragment is a helper or was discarded (`helperInvocationEXT()`). 76 to 59.
- A GPU without `sampleRateShading` does not build the shaders that read the sample index (the log says so once);
  the game still starts.
- The load pause of the first minute is Unreal's asynchronous package loading, which the game waits for. Two costs of
  the runtime in it are gone: each first touch of a page of the game's memory asked Windows for the page's state
  (`VirtualQuery`), and the runtime now keeps that state itself; and a crash diagnostic recorded at every call of
  `nn::os::GetTlsValue` shared one counter between all threads, and is now kept per thread.
- For people who look at slow frames: `ORBITALS_PROFILE_BUSY=1` keeps only the threads that ran in the slow-frame
  profile, `tools/analisis/pdb_publics.py` lists the game code's functions from its PDB with the setup's own Python,
  `tools/analisis/bindb.py` builds without `c++filt`, `ORBITALS_LAZY_VERIFY=1` checks the runtime's page state against
  Windows', and `tools/shaders/base_origin.py --keys` shows every writer of a handle register, the copies behind it
  and the tables of the `PLOP3`s that make its guards.

### Tested

- The handle forms (94 to 76), offline on the dump of the 94 programs refused in 0.6.10: the translator of 0.6.10 gave
  their 94 reasons exactly; 18 now translate and compile with glslang for Vulkan 1.3, and for three of them the
  texture chosen was checked by hand against the program. On Windows, the setup then refused 76 and no program that
  translated before.
- The two instructions (76 to 59), offline on the dump of all 23 432 of the game's programs, program by program: 17
  more translate, none that translated before is refused or translated differently (GLSL and binding reflection
  unchanged), and the 17 compile with glslang and pass `spirv-val` for Vulkan 1.3.
- Windows (07/12/2026), the CI builds of these changes, RTX 4080: the setup translated everything again with 59
  refused; the trip to the asteroid and the ship's repair looked right.
- The 94 programs refused in 0.6.10, replayed by the owner with this release's translator: 35 translate and pass
  `spirv-val` for Vulkan 1.3, and the other 59 stop on the reasons of the last setup log.
- The load pause, same trip, profiled the same way (`ORBITALS_CRIT`, `ORBITALS_PROFILE`): 1638.7 and 1642.4 ms before,
  1341.5 and 1353.4 ms after; the loading thread's CPU in it 1007 and 1049 ms before, 817 and 824 ms after. One run
  with `ORBITALS_LAZY_VERIFY=1` logged no disagreement between the runtime's page state and Windows'.
- `ruff` passes, and the 110 tests that need no compiler pass (`tests/test_uldc_guard.py` among them, with two cases
  expected to fail, see below).
- Not run: another PC or GPU than the one above, a GPU without `sampleRateShading`, Linux, Proton and the Steam Deck
  (the game is Windows-only).

### Known issues

- 59 of the game's shaders are not translated (the Game files page says how many): 16 stop on something other than a
  texture handle (`SUATOM.EXCH` 4, `ATOMG` 3, `FLO` with a predicate 2, global accesses without a storage buffer 2,
  five others alone); 14 read a handle register that holds only floating-point results; the other 29 build their
  handle in ways the translator does not follow yet (an immediate, an offset added to it, a guard a branch sets rather
  than a predicate).
- A shader that loads a texture handle under a uniform guard (`@UP4 ULDC`) and samples it without one takes that
  texture also where the guard is false. Refusing it would also refuse 12 shaders that are right today, where a branch
  keeps those lanes away; `tests/test_uldc_guard.py` pins it.
- The load pause of the first minute is still about 1.35 s: Unreal's loader deserialises the packages and waits for
  the blocks the game's Oodle decompresses on three worker threads.
- On an AMD Radeon RX 6650 XT (issue #25), two pipelines never finish building and the game runs at about 6 FPS with
  its memory growing; under study.
- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.10] - 2026-12-07

More of the game's shaders are translated (249 were not in 0.6.9, 94 are not now), and the start screen says how many
are not. **The first setup after this update translates and compiles all the shaders again** (20 minutes to over an
hour): the shader translator changed. The game code does not build again.

### Changes

- 55 shaders that stopped on `STS.S16`, a store of 16 bits into shared memory, now translate. A store of 8 or 16 bits
  replaces its bits in the 32-bit word that holds them with a compare-and-swap loop, so that two invocations that each
  write a half of one word keep both values. The same code serves `STS.U8`, `S8` and `U16`.
- Many more of the shaders that read their textures from Unreal's bindless handles kept in registers translate:
  - A handle copied from one register to another (`MOV`, `IMAD.MOV`), moved from a uniform register (`MOV R, UR`) or
    back into one (`R2UR`), and a guarded `UMOV`.
  - A texture chosen by guards: a register that gets one texture's handle under `P` and another's under `!P`, read by
    one texture instruction, becomes `if (p) { sample A } else { sample B }`. This only applies to instructions without
    implicit derivatives (`TLD`, `TLD4`, `TXD`, `TEX.LZ`/`.LL`); a guard written again in between refuses it.
  - A uniform handle written under a vote (`VOTEU.ANY`/`ALL`) and read by a texture instruction whose guard implies the
    vote's predicate. The implication is read from `PLOP3` truth tables (`P6 = !P1 & P5` implies `P5`).
  - The lanes no guard covers. On the console, lanes where the handle register was never written, or holds the result
    of a floating-point operation, sample with a meaningless handle; they take the known texture here. This is refused
    when a later write that may hold a handle can come back to the instruction through a loop or a subroutine.
  - Fixed on the way: a texture instruction's `Rd + 1`, `Rd2`, `Rd2 + 1` dropped from the handle tracking only when
    written, and the uniform-handle forms no longer take a coordinate register for their handle.
- A refused shader says in `spirv/failed-setup.tsv` where the handle trace stopped (for example
  `(lanes hold IADD3 [iadd3_imm__RsIR_RIR Ra=MOV mov__RR Rc=RZ])`).
- **Game files** shows how many of the game's shaders are not translated yet (the distinct programs listed in
  `spirv/failed-setup.tsv`), when there are any. The game still starts: the line is a warning.
- For people who look at the translator's refusals: `tools/shaders/base_origin.py` takes `--failed`, `--bare`, `--why`
  and a richer `--keys` (the handle's real register for a 3D or array texture, how each guard predicate was made).

### Tested

- Windows (06/12/2026), the build with the `STS` change (`0.6.9-6-g64191a3`): 62 programs stopped on `STS.S16` before;
  55 of them no longer fail (the other 7 now stop on a texture handle), none of the programs that translated before
  stopped, and the 23 184 SPIR-V files they had are identical byte for byte. The 55 new ones hold the compare-and-swap
  instruction and pass `spirv-val` for Vulkan 1.3 (checked by a reviewer).
- Windows (06-07/12/2026), the texture handle changes, one build of the CI per step, each time with the whole setup
  translating again and a short game session: `spirv/failed-setup.tsv` went 194, 162, 198, 162, 162, 135, 135, 130,
  129, 125, 100, 100, 94. The 198 was a regression of one step (a handle dropped next to a one-component texture
  result), fixed by the next. From 100 on, no program failed with a translator error (`error:`) instead of a refusal.
  The release's code is the tree of the last build tested (`0.6.9-29-g0000777`).
- In those sessions the game did not crash and the log held no Vulkan error. **Not seen:** the newly translated shaders
  were not compared with the console's picture, and no one looked for them on screen.
- Synthetic cases of the guard, loop and uniform-handle logic, run through the translator's own classes;
  `ruff` passes, and the 105 tests that need no compiler pass (`tests/test_sts_subword.py` among them).
- Not run: Linux, Proton and the Steam Deck (the game is Windows-only).

### Known issues

- A pause of about 1.6 s happens once in the first minute of play, around a scene load (seen in every session of this
  release's tests, near frames 1000 to 1800). Its cause is under study: it looks like a burst of work on the game's
  worker threads, and it is not a wait for a lock, a pipeline or a texture upload.
- 94 of the game's shaders are not translated (the Game files page says how many). 33 stop on something other than a
  texture handle (`SR_THREAD_KILL` 10, `pixld` 7, `SUATOM.EXCH` 4, `ATOMG` 3, `FLO` with a predicate 2, a global
  access without a storage buffer 2, 5 others alone); 14 read a handle register that holds only floating-point
  results, where nothing says which texture was meant; 47 build their handle in ways the translator does not follow
  yet (a uniform register it does not trace, an immediate, an offset added to a handle, an interpolated attribute).
- One assumption is new: lanes whose handle register holds a floating-point result take the known texture. On the
  console they read a meaningless descriptor, so the game cannot use what they sample; if a texture looks wrong
  somewhere, it may come from here. Please report it with the diagnostic zip.
- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.9] - 2026-12-06

Two fixes: when player 1's controller is unplugged, player 2's becomes player 1's; and the addresses that let anyone join a
game are no longer written to the log or to the diagnostic zip. Runs on 0.6.8's game files: no setup step runs again.

### Changes

- When player 1's gamepad goes away and player 2 holds one of your own, it becomes player 1's, with its vibration, button
  labels and layout; the log says so. Before, player 1 stayed on the keyboard and the gamepad in hand stayed player 2's.
  A gamepad of a Steam Remote Play Together guest stays the guest's: you are player 1.
- `logs/orbitals.log` no longer holds the browser stream's address (`https://<words>.trycloudflare.com`) nor the guest
  link of Steam Remote Play Together. Whoever has either can join the game while it runs, and players attach the log to
  public issues. The notice and the clipboard still have them; if Steam's copy fails the button says so, and pressing it
  again asks Steam for another link. **Logs of 0.6.8 and earlier hold them: stop the stream (F1 > Game > Stop) after
  sending one; each start makes a new address.**
- The diagnostic zip hides those addresses in every file (`https://<hidden>.trycloudflare.com`, `<hidden guest link>`),
  also in logs of earlier versions, and writes only these variables of the environment: `RECOMPLAUNCHER`,
  `RECOMPLAUNCHER_VERSION`, `RECOMPLAUNCHER_MODE`, `RECOMPLAUNCHER_PAD` and the `ORBITALS_*` settings (a name with SECRET,
  TOKEN, KEY, PASS, AUTH, CRED or COOKIE is left out). Before, it copied every variable whose name began with
  `RECOMPLAUNCHER`.

### Tested

- Windows (06/12/2026), the build of the CI:
  - Two gamepads, player 1's unplugged: the other one plays player 1.
  - Online play in a browser from the Local Play question, a browser joining as player 2 and leaving: the log says
    `link ready (the address is not logged...)` and neither it nor the diagnostic zip holds a `trycloudflare.com`
    address.
- The diagnostic zip on a made-up game folder with both kinds of address and the variables `RECOMPLAUNCHER_TEST_SECRET`,
  `ORBITALS_API_TOKEN` and `ORBITALS_NOTE=<an address>`: none of them comes out; `ORBITALS_FULLSCREEN` and
  `RECOMPLAUNCHER_VERSION` do. `ruff` passes.
- Not run: Steam's guest link line (nobody pressed Copy guest link), Linux, Proton and the Steam Deck (the game is
  Windows-only), `pytest` as a whole (the Python of the machine that prepared this version is older than the repository's).

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.8] - 2026-12-06

Local Play with too few controllers can now continue in a friend's browser, and the start screen makes a diagnostic zip
for problem reports. Runs on 0.6.7's game files: no setup step runs again.

### Changes

- Choosing Local Play for 2 players with fewer controllers than players asks how the other joins: local controllers,
  Steam Remote Play Together (when Steam is set up), and now **Online play in a browser**. That button starts the
  browser stream and copies its link, as the game's Online Play entry does; once the friend has joined, pick the mode
  again. It needs no Steam. Windows only: elsewhere the question keeps its two buttons. With `steam_invite` at `auto`,
  `always` or `off` nothing changes (no browser button there). The text is translated into French, Spanish, German,
  Italian and Portuguese.
- `logs/orbitals.log` starts with `sys:` lines about the PC: Windows and its build, CPU, RAM, GPU and driver, the
  settings with a value, and RecompLauncher's version and mode when it started the game. They are written once, when
  the graphics device is up.
- **Game files > Make a diagnostic zip** on the start screen makes one zip in the game folder's `diagnostic` folder
  with the logs (the last 25 MiB of each), `orbitals.ini`, `setup-state.json`, `recomplauncher.json`, the shaders the
  setup could not translate and a short `diagnostic.txt` (version, OS, CPU, RAM, free disk, which files the setup left
  and their sizes). No game files, no saves, no shaders; nothing is sent, the player attaches it to the report. The
  Windows user name in paths becomes `<user>`; other names in paths (a folder, a network share) stay. The README and
  the bug form ask for it.

### Tested

- Windows (06/12/2026), the build of the CI:
  - Local Play for 2 with one controller: the question and its browser button, the stream starting and its link,
    with no problem.
  - Game files > Make a diagnostic zip: the zip, its folder button, the zip's content (no user name in a path, the
    CPU, RAM and disk lines), and the `sys:` lines at the start of `orbitals.log` (RTX 4080, driver 616.92).
- `tests/test_ui_text.py` and `ruff` pass.
- Not run: Linux, Proton and the Steam Deck (the game is Windows-only), `pytest` as a whole (the Python of the machine
  that prepared this version is older than the repository's).

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.7] - 2026-12-05

Fixes from RecompLauncher's review of 0.6.6: a folder whose setup stopped is no longer taken for a ready one, and the
shader cache no longer trusts an empty file. **The first setup after this update translates and compiles the shaders
again** (20 minutes to over an hour): the shader translator changed, as after any translator change. The game code does
not build again.

### Changes

- The setup writes `setup-complete` in the game folder last, only when every step is done, and removes it when a step
  starts again. RecompLauncher's `recomplauncher.json` lists it in `prepare.done`, together with `orbitalgame.dll` and
  `orbitalgame.id`: before, a setup that stopped in the shader step left the last two, and a folder import took it for
  ready. `orbitals-together.exe --prepare` ends with an error when some shaders did not compile, as the file is then
  missing. Folders set up before get it at their next setup.
- `orbitalgame.id` missing with the library intact is written again, without building the game code. Before, the setup
  skipped the build and ended with the file still missing.
- The shader cache: a `.spv` that holds no SPIR-V (empty or cut) is translated and compiled again, in the same places
  where it was taken for valid, and an empty `.done` file no longer raises an error in the batch.

### Tested

- Windows (05/12/2026), the build of the CI, on a set-up folder:
  - `orbitalgame.id` deleted: `--prepare` writes it again, skips the compile, ends with `progress 1 Already built`,
    exit code 0, and `setup-complete` is there.
  - An emptied `.spv` and an emptied `.done` in `spirv/`, shader step forced: the `.spv` is back at its size (18912
    bytes), nothing in `setup.log` about the empty `.done`, exit code 0.
  - `setup-complete` is gone while the shader step runs and written again at the end.
  - `--prepare` stopped in the shader step: no `setup-complete`; run again to the end: exit code 0 and the file is back.
- `ruff` passes.
- Not run: `pytest` (the Python of the machine that prepared this version is older than the repository's), `--prepare`
  started by RecompLauncher with this build, Linux, Proton and the Steam Deck (the game is Windows-only).

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.6] - 2026-12-05

Easy Setup in [RecompLauncher](https://recomplauncher.com): the launcher can now take the player's copy, set the game up
without a window and start it. Nothing changes for players who do not use it. Runs on 0.6.5's game files: no setup
step runs again.

### Changes

- `recomplauncher.json` asks the player for their `.nup` (or a folder with `exefs` and `romfs`), checks it is the
  supported build, runs the setup without a window with a progress bar, and Play starts the game. The NVIDIA CUDA tools
  the shader step downloads are a tick the player must accept first. The display settings (window mode, V-Sync,
  upscaling, frame generation, HDR) are on the game's page in the launcher.
- `orbitals-together.exe --prepare [--source=COPY] [--accept-nvidia-license]`: the start screen's setup without its
  window, for that launcher. It prints `progress` lines, and `progress 1 Already built` when only the check and cleanup
  steps ran. A copy the setup does not take is reported as `wrong-input game <why>`. Without `--source` it builds again
  from the last setup's copy, or from the `exefs/` and `romfs/` it copied into the game folder when that copy is gone.
- `prepare.py` refuses to download NVIDIA's CUDA tools without the licence accepted when the launcher asks for it
  (`--nvidia-license ask`). The start screen's setup is unchanged.
- The setup runs `generate` again when the game library is gone but its compile key did not change and `generated/` was
  already cleaned. Before, `compile` stopped on a missing `layout.json`.
- Started from RecompLauncher's Big Picture mode, the game opens full screen unless the player chose a window mode.
- The "Get it on RecompLauncher" badge in both READMEs.

### Tested

- Windows, a set-up folder (05/12/2026), build of the CI:
  - `--prepare` ends with `progress 1 Already built`, exit code 0.
  - `--prepare --source=` an empty folder: `wrong-input game <why>` and the reason last, exit code 1.
  - `.nup` renamed and the game library deleted, `--prepare` without `--source`: `exefs` and `romfs` kept, `generate`
    and `compile` run again, exit code 0.
  - Started without arguments: the start screen and the game as before.
  - In RecompLauncher's Developer tools: no warning. Easy Setup on the set-up folder, Play and a setting change work.
- `recomplauncher.json` passes the launcher's schema with 0 errors. `ruff` passes.
- Not run: a full setup from scratch through the launcher, Big Picture mode, Linux, Proton and the Steam Deck (the game
  is Windows-only), `pytest` for this version.

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.5] - 2026-12-05

Support for [RecompLauncher](https://recomplauncher.com): the release now carries the file that launcher reads, and
the game does not update itself when the launcher starts it. Nothing changes for players who do not use it. Runs on
0.6.4's game files: no setup step runs again.

### Changes

- The Windows zip has `recomplauncher.json` next to `orbitals-together.exe`. It tells RecompLauncher:
  - which program to start: the usual start screen opens, where the game files are set up;
  - where the saves are (`profile/`), so the launcher backs them up;
  - where the logs are, so the newest one goes with a crash report, with a button that opens the folder;
  - what the PC needs: Windows 10 and Vulkan 1.3.
- Started by RecompLauncher (`RECOMPLAUNCHER=1`), the game neither checks for nor downloads updates, since the launcher
  installs each release itself. The start screen says "RecompLauncher keeps Orbitals Together up to date." where the
  update button was, and the menu hides the update-check switch. The setup that runs again after a new version is
  kept. The new text is translated into French, Spanish, German, Italian and Portuguese; the other languages show it
  in English.

### Tested

- RTX 4080 (05/12/2026), without the variable: unchanged. With `RECOMPLAUNCHER=1`: the start screen shows the line
  and no update, and the menu has no update-check switch.
- `recomplauncher.json` passes the launcher's schema with 0 errors. A stand-in package built with `release.py` has it
  next to the exe.
- Not checked in RecompLauncher's own Developer tools: they only open for a verified developer account.
- `pytest`: 126 passed, 11 skipped.

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.4] - 2026-12-04

A shutdown fix: closing Vulkan right after the start no longer risks a crash while the texture pool is still being
made. Runs on 0.6.3's game files: no setup step runs again.

### Changes

- The texture pool is still made on a background thread at the start, so the start does not wait for it. The shutdown
  now waits for that thread to finish, then frees the pool, before the memory allocator is destroyed. Before, a
  shutdown during the 10-35 ms the pool takes could destroy the allocator while the thread was still using it. Both
  shutdown paths wait: the back end's (after the textures are freed) and `vk_shutdown` alone (`--probe-vkdevice`). A
  second shutdown does nothing, and a thread that could not start leaves nothing to wait for. The log says when the
  shutdown joined the thread and whether it was still running.

### Tested

- RTX 4080, driver 616.92 (04/12/2026):
  - `--probe-vkdevice` 10 times with a 1-block pool: the thread had already finished, the pool was destroyed before
    the allocator, 0 validation errors.
  - `--probe-vkdevice` 5 times with 32 blocks: the shutdown came while the thread was still making the pool and waited
    18.6-34.7 ms for it each time, then passed with 0 validation errors.
  - The game closed 5 times right after its window opened: no crash and no VMA assertion.
- `pytest`: 126 passed, 11 skipped.

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.3] - 2026-12-04

Two rendering fixes: the depth-bounds test the game asks for is now applied, and particle data at an unaligned address
is read as the GPU last wrote it. Runs on 0.6.2's game files: no setup step runs again.

### Changes

- NVN's depth-bounds test (`SetDepthBounds`) is applied. It was logged and ignored, so fragments outside the requested
  range were drawn. It is Vulkan dynamic state, so it builds no new pipelines and keeps `pipeline-keys.bin`. GPUs
  without the `depthBounds` feature draw as before, and the log says so once.
- A uniform texel buffer whose address is off the GPU's alignment (Niagara's particle data, about every other frame)
  is now copied by the GPU at its place in the frame. Before, the CPU copied it when the frame was recorded: the copy
  missed what the GPU had written there earlier in the frame and what the VRAM mirror held, and memory that is GPU-only
  read zeros. `texel_gpu_copy = 0` in `orbitals.ini` restores the old copy. Every 300 frames with such reads, a log line
  counts them, with the copies, their bytes and the zero views.
- Views over the replay's transient copies are freed with their command buffer. Before, they could outlive the memory
  they viewed.
- `--probe-vkexec` no longer stops at exit with "Assertion failed: m_Pools.IsEmpty()" on a discrete GPU: the texture
  pool is destroyed before the memory allocator. It gains a depth-bounds part and a texel-copy part.
- `--probe-nvn` no longer crashes at start, and it now covers FenceSync. Both problems dated from 0.3.0.

### Tested

- RTX 4080, driver 616.92 (04/12/2026):
  - `--probe-nvn` passed 817 checks.
  - Every part of `--probe-vkexec` passed with 0 validation errors, including bounds [0.2, 0.3] over stored depths
    of 0.25 and 0.75, and texel reads giving the GPU's B over the CPU's A, then C after a second GPU write, on a host
    pool and on a physical one.
- In game, same machine:
  - With the GPU copy against the old CPU copy, 13,303 and 22,719 unaligned reads respectively, 0 zero views on
    either side, and 24-30 fps on both.
  - With the depth-bounds test, 7 minutes of play without a problem, at 23-30 fps.
- `pytest`: 126 passed, 11 skipped.

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.2] - 2026-12-04

The setup's shader step no longer reports the game ready when shaders are missing. Runs on 0.6.1's game files: the
start screen runs the shader step again at the first start (the shaders are translated again, the compiled ones are
kept).

### Changes

- A compiler that fails without a message, or exits without writing a module, no longer counts as a success: a
  compile is judged by its exit code and by the SPIR-V module it wrote.
- An extraction that finds no shader now fails the setup instead of ending with 0 valid shaders.
- A shader step where some programs did not compile is no longer marked done: the next start sets up again and
  compiles only those again. When the same programs fail the same way twice in a row, the step is done, so the setup
  does not run at every start.

### Tested

- Fake compilers and a faked translation (04/12/2026): a silent failure, an exit without a file, an error message and
  a real module over an older one; an empty batch with and without the setup's option; first, repeated and fixed
  compile failures: 15 of 15. The checks of 0.6.1's shader step still pass.
- `pytest`: 126 passed, 11 skipped.
- Not run in a real setup or in game before this tag.

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.1] - 2026-12-04

Fixes to 0.6.0's VRAM mirror checks and to the setup's shader step. Runs on 0.6.0's game files: the start screen runs
the shader step again at the first start (the shaders are translated again, the compiled ones are kept).

### Changes

- The VRAM mirror no longer misses a CPU write that lands during its write-backs when two written ranges share a byte,
  or when the CPU puts a byte back to its earlier value: the check compares guest memory with what the write-backs
  alone left there.
- A texture write-back over more than 64 ranges (a texture array's layers) no longer takes a CPU write between two of
  them for its own: the ranges stay apart.
- The setup no longer reports the game ready when no shader compiled: the shader step fails when no program gives
  valid SPIR-V, and a program whose compile failed is compiled again at the next setup instead of staying failed.
  0.5.0 had this too.

### Tested

- Played by the owner (04/12/2026) on the build before this tag (PR #3): no problem in the engine room with both
  players.
- The write-back checks run on a fake guest memory with the functions themselves: 22 of 22; 0.6.0's version of the
  mirror check fails 5 of them. The shader step's exit codes and its cache, with the translation faked: 10 of 10.
- `pytest`: 126 passed, 11 skipped.

### Known issues

- The rare freeze "GameThread timed out waiting for RenderThread" of 0.6.0 is still there. If it happens, wait until
  the game closes and attach `logs/orbitals.log`.

## [0.6.0] - 2026-12-04

Graphics fixes: no more stains on the asteroids, no more streaming glitches on other objects, and no more triangles
sticking out of the characters for one frame. Needs a new setup of the game files (the game code and the shaders are
translated again); the start screen runs it by itself after the update.

### Changes

- The asteroids no longer show coloured or black stains: a mip level the GPU copied keeps the GPU's texels when the
  game writes the same bytes back while streaming a new top level.
- No more streaming glitches on other textures: a GPU copy into a texture's mip chain now reaches the texture's memory,
  as on the console, before a CPU wait for that work returns. Each level's bytes are compared with those recorded at the
  copy, so a newer CPU write is kept even when two mips share a memory page.
- No more triangles stretched out of the players for one frame: a CPU write that lands while the VRAM mirror's
  write-backs are copied (the characters' bone matrices) is now told apart and uploaded. The same check covers the
  texture write-backs. 0.5.0 had this too.
- The VRAM mirror orders its uploads after the merged write-backs over the same pages.
- The CPU translation lifts the vector UDOT (ARMv8.2 dot product) instead of stopping the game there; the shader
  translation handles ULDC.U8 (a compute program stopped on it).
- Setup: an SM86 spec the decoder cannot read is built again (a damaged one stopped every shader step with a
  KeyError); the start screen reports the setup done only when it finished.
- Diagnostics: draw dumps can copy any colour target (`dump_draws_target`), write a BC texture's raw blocks and its
  smaller levels, with what last wrote each level and its memory's bytes; at an abort the thread dump adds the stuck
  threads' frames and the objects they point at; `frame_report` gained `--addr`, `--word`, `--refs` and `--freeze`;
  `--probe-vkexec` gained a mip-copy part.

### Tested

- Played by the owner (03-04/12/2026) on the builds before this tag: after a new setup, the asteroid stays clean,
  also after going back to the menu and choosing Continue; no graphics glitch left; with the last executable, no
  triangles out of the characters in the engine room with both players, at 25.7 to 29.9 fps (30 fps cap). The same
  triangles appeared with 0.5.0's executable and went away with `memory = import`.
- The 9 UDOT of the game's main lifted on the owner's dump, none left as a trap; the setup completes; ULDC.U8's
  program translates and validates.
- `pytest`: 126 passed, 11 skipped. The page checks of the write-back fix run on a fake guest memory (12 of 12).
  The new `--probe-vkexec` part needs the game files and was not run.

### Known issues

- A rare freeze, "GameThread timed out waiting for RenderThread" after about 2 minutes, is not fixed: Unreal waits on
  a shader pipeline compile that no thread runs. If it happens, wait until the game closes and attach
  `logs/orbitals.log`: it now records the stuck threads' state.

## [0.5.0] - 2026-11-29

Fixes for the mission "Fouiller le vaisseau abandonné" and a crash. Needs a new setup of the game files (the game
code and the shaders are translated again); the start screen runs it by itself after the update.

### Changes

- No more crash "no function at guest pc main+0x452f240": the function discovery no longer takes an ADR followed by a
  tail call for a jump table.
- The gunner's view no longer turns yellow with red asteroids: in compute shaders with barriers, a lane that exited
  stays out of REDUX and MATCH, as on the console (a Niagara particle count was counting them).
- No more multicolour streaks across the asteroid field: the VRAM mirror's merged write-backs no longer count as CPU
  writes, so the mirror stops uploading older bytes over the GPU's particle buffers.
- GetCurrentGraphicsScale returns 0, an index into the game's three-entry table, instead of 10.
- New option F1 > Menu > Skip the startup logos (off by default, at the next start): the boot logos' movie is replaced
  by an empty file.
- Diagnostics: draw dumps also copy each buffer as the CPU had it at recording; `ORBITALS_WB_CONFLICT=1` logs
  write-backs over bytes the CPU changed; `frame_report` gained `--miss` and `--resolution`.

### Tested

- Played by the owner (29/11/2026) on the builds before this tag: the crash at main+0x452f240 gone after a new setup;
  no yellow gunner view after a new setup; no streaks, normal explosions and 27-30 fps with the last executable.
- Skip the startup logos: checked with the same empty file given by hand as a RomFS overlay; the option itself was not
  run in game before this tag.

## [0.4.0] - 2026-11-28

Online Play in a browser: the game's Online Play streams the game to a friend's browser through a Cloudflare link,
and their gamepad, keyboard or touch controls are player 2. Steam Remote Play Together stays for Local Play. Runs on
0.3.0's prepared game files: no new setup.

### Changes

- Online Play (and F1 > Game > Online play in a browser) starts a stream through a Cloudflare quick tunnel: the link
  is copied to the clipboard; the friend opens it in Chrome, Edge or Firefox. Picture 1280x720 up to 30 fps (VP8),
  sound (Opus). `cloudflared` is downloaded at the first start and checked by sha256. Windows only.
- The friend's gamepad follows the host's Button layout: an Xbox pad's A is A.
- The Mods page and its tools are removed.
- The start screen's bug report button opens pmocer-latibro's issues, where the fixes are made.

### Tested

- Played by the owner with a friend over the browser stream, his Xbox controller as player 2 (28/11/2026), on the
  build before this tag; the build ran on 0.3.0's game files with only the executable replaced.

## [0.3.0] - 2026-11-27

First public build of Orbitals Together, published on
[sinedgiveaways/Orbitals-Together](https://github.com/sinedgiveaways/Orbitals-Together). Orbitals Deluxe Edition 1.0.5
runs from boot to its levels in split screen at 30 fps, two local controllers or a friend over Steam Remote Play
Together.

### Changes

- Start screen: the Orbitals background and mark built in, the game files line says Orbitals Deluxe Edition 1.0.5, no
  Mods entry; no console window for its Python tools.
- In-game menu (F1, or Start + Select): blue; the Hacks tab and its settings (turbo, fixed seed, freeze keys) removed.
- The game's Online Play opens Steam's Remote Play Together invite list.
- Two local controllers through Steam Input give two players.
- All 20 menu languages complete.
- Updates and bug reports go to sinedgiveaways/Orbitals-Together.

### Tested

- Played by the owner on Windows 11 (RTX 4080), locally with two controllers and with a friend over Remote Play
  Together (27/11/2026), on the builds before this tag.

## [0.1.0] - 2026-11-27

First release of Orbitals Together, the new name of `orbitals-recomp`. Orbitals runs from boot to its levels in split
screen at 30 fps, and the game's Online Play opens Steam's Remote Play Together invite list so a friend can join the
local mode for 2.

### Changes

- The program is `orbitals-together.exe` (was `orbitals-recomp.exe`), the window, the start screen, the version
  resource and the package say "Orbitals Together". `orbitals.ini`, `ORBITALS_*` and the folders are unchanged.
- The game's Online Play ("Partie en ligne") opens the Remote Play Together invite list (`nifm::HandleNetworkRequestErrorResult`).
- Fixed in game: flickering, stripes on the asteroid after a return to the menu, the blue disc and the grey lines.

### Tested

- Played with a friend over Remote Play Together (27/11/2026), build `d116ac3` before the rename.

## [0.2.0] - 2026-11-16

First Orbitals release. `orbitals-recomp` recompiles Orbitals (Nintendo Switch 2) from your own dump; it no longer
carries anything of the game the runtime was first written for.

### Changes

- Removed all MKW-specific code, settings, menu entries, and documentation ([docs/mkw-removal.md](docs/mkw-removal.md)):
  that game's version rows, patch tables and patch sets, its text tables, and the hacks and tools built on its data.
- Renamed all `MKW_*` environment variables to `ORBITALS_*`; the former names are not read. Run
  `tools/migrate_config.py --apply` once to migrate existing settings (a dry run without `--apply`). The settings file
  is `orbitals.ini`, the log `logs/orbitals.log`, the program `orbitals-recomp` / `orbitals-recomp.exe`
  ([docs/environment-variables.md](docs/environment-variables.md)).
- Removed the GameBanana mods tab, Quick Race, Skip Movies, seqwatch, `race.sh`/`live.sh`, `unlock.c` and
  `romfs_res.c` (with the Resolution and Detail distance settings): each read the first game's menus, movies, save or
  RomFS files. The Mods page shows the installed mods.
- The A/B measurement clock (`ORBITALS_AB`, `tools/run/ab.py`) now starts at the first frame displayed (previously at
  the race start). Baselines must be measured again.
- Translated READMEs removed; they will be regenerated from the current README.
- The project's repository is [sinedgiveaways/pmocer-latibro](https://github.com/sinedgiveaways/pmocer-latibro): the
  update check, the issue links and the issue forms point there. The known-errors list starts empty.
- The executable carries a version resource (Orbitals Recomp 0.2.0) and the Orbitals icon.

### Tested

- The Windows executable built on GitHub Actions (`.github/workflows/build-windows.yml`) with no former name in it:
  0 `MKW_`, `Mario Kart`, `mkw-recomp` and `adriadam10`, in UTF-8 and UTF-16.
- The Python tests (106 passed) and `tools/migrate_config.py` on a Windows runner (user environment, PowerShell
  profile, `mkw.ini`).
- `romfs_check.exe` on the Orbitals `.nup` (base v65536, update v327680, add-on).
- Not tested: a run of the game itself.

### Known issues

- Orbitals does not get far yet: its boot constants are not measured, 991 of its 1 305 SDK imports and 366 of its 731
  NVN2 procs are not covered, its shaders (in `.pak`/`.utoc`) are not extracted, and the shader translator lacks the
  Ampere image atomic with its handle in a register (instruction 394). See [docs/roadmap.md](docs/roadmap.md).
