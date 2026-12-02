# Steam Remote Play Together for Dimi-Sama's `dev` branch

A test port of this project's Steam Remote Play Together to
[Dimi-Sama/OrbitalsPCRecomp](https://github.com/Dimi-Sama/OrbitalsPCRecomp) (branch `dev`, AGPL-3.0). It is a patch, so
nothing in this repository changes. If the test works, the same patch is what is proposed to Dimi-Sama.

Based on `dev` at `162fe17` (Merge fix/ultrawide-menus). The patch is two commits made with `git format-patch`.

## Apply and build

```sh
git clone --branch dev https://github.com/Dimi-Sama/OrbitalsPCRecomp.git
cd OrbitalsPCRecomp
git am ../steam-remote-play-together.patch      # or: git apply ../steam-remote-play-together.patch
python tools/steamlib.py --dest games/Orbitals   # Valve's steam_api64.dll, checked by sha256
```

Then rebuild the runtime as usual (`-RebuildRuntime` in `tools\release\setup-windows.ps1`). Only the runtime changes:
`Orbitals_code.dll` does not need a recompilation.

## What it adds

- `runtime/steam_rpt.c`, `steam_rpt.h`, `steam_flat.h`: Steam's API loaded at run time, callbacks, guests, guest link.
- `gamepad_win32.c`: Steam's virtual gamepads (a guest's controller) take player 2, the host's own twins are ignored.
- `backend_win32.c`: F9 (friends list), Ctrl+F9 (guest link), messages in the window title, a guest's keyboard as player 2.
- `kernel.c`: with one controller, the game's local multiplayer opens the friends list.
- `docs/REMOTE_PLAY.md` has the set-up (`steam_appid = 1118310` in the ini, launch options `"<exe>" %command%`).

## State

- Compiles for Windows (Zig 0.15 cc, mingw headers) with no warning from these files; the whole runtime links apart from
  the two NVN symbols (`libnvn.a` was not built there).
- `steam_api64.dll` from `tools/steamlib.py`: both pinned sha256 checked, all 20 symbols the port binds are exported.
- **Not run.** Nobody has started it with a real Steam yet. The log lines to look for (`<exe>.log`): `steam: running as
  App ID ...; Remote Play Together ready`, `steam: ... joined`, `gamepads: Steam virtual gamepad id=... is a Remote Play
  guest's`, `gamepad: P2 ...`.

Not included: the browser stream for Online Play. Dimi-Sama's libvpx is a VP9 decoder only and `runtime/opus` has headers
only, so the VP8 and Opus encoders of `runtime/stream` have nothing to link against there.
