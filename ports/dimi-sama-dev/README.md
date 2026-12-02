# Steam Remote Play Together and the browser stream for Dimi-Sama's `dev` branch

A test port of two features of this project to [Dimi-Sama/OrbitalsPCRecomp](https://github.com/Dimi-Sama/OrbitalsPCRecomp)
(branch `dev`, AGPL-3.0), for **Windows and Linux**. Nothing in this repository changes: the patches are what would be proposed to
Dimi-Sama if the test works. Based on `dev` at `162fe17` (Merge fix/ultrawide-menus).

| File | What it is |
|---|---|
| `steam-remote-play-together.patch` | 2 commits: Steam Remote Play Together (F9, guests' controllers and keyboards as player 2), Windows |
| `browser-stream.patch` | 1 commit, needs the first: Online Play in a browser, Windows |
| `linux.patch` | 1 commit, needs both: the same two features on the X11 backend, a Linux target for the library scripts, and `tests/test_webplay_linux.py` |
| `libs/win64/`, `libs/linux-x86_64/` | `libvpx.a` and `libopus.a` for the stream, built by the patch's `tools/build_webplay_libs.sh` (sha256 in each `SHA256SUMS`) |

Apply in that order: `git am ../steam-remote-play-together.patch ../browser-stream.patch ../linux.patch`.

## Windows

```sh
git clone --branch dev https://github.com/Dimi-Sama/OrbitalsPCRecomp.git
cd OrbitalsPCRecomp
git am ../steam-remote-play-together.patch ../browser-stream.patch ../linux.patch
python tools/steamlib.py --dest games/Orbitals          # Steam's steam_api64.dll (sha256 checked)
copy ..\libs\win64\libvpx.a runtime\vp9\win\libvpx.a    # *.a is ignored by git there; replaces a decoder-only libvpx.a
copy ..\libs\win64\libopus.a runtime\opus\win\libopus.a  # (create the folder if it is missing)
echo ok> runtime\vp9\win\VP8-ENCODER                    # tells the build the libvpx has the VP8 encoder
```

Then rebuild the runtime as usual (`-RebuildRuntime` in `tools\release\setup-windows.ps1`). Only the runtime changes: `Orbitals_code.dll`
does not need a recompilation.

## Linux

```sh
git am ../steam-remote-play-together.patch ../browser-stream.patch ../linux.patch
python3 tools/steamlib.py --target linux --dest games/Orbitals     # Steam's libsteam_api.so (sha256 checked)
mkdir -p runtime/vp9/lin runtime/opus/lin
cp ../libs/linux-x86_64/libvpx.a runtime/vp9/lin/ && cp ../libs/linux-x86_64/libopus.a runtime/opus/lin/
echo ok > runtime/vp9/lin/VP8-ENCODER
```

Then rebuild the runtime as usual (`python switchrecomp.py --build-runtime`, or `tools/steamdeck/cross/build.py runtime` for the glibc
2.34 build). The Linux libraries were built on glibc 2.34 and use only libc and libm. The stream also needs the NVN layer
(`python tools/build_nvn.py --linux`, the Vulkan renderer) and `curl` on the PATH for the first start. Steam from Valve or the distribution,
not the Flatpak or Snap one.

Without the three stream files the runtime builds as before and the stream says it is not built in; without `steam_appid` set,
Steam Remote Play Together does nothing.

## Test

**Steam** (`docs/REMOTE_PLAY.md` in the patch): `steam_appid = 1118310` in the ini, launch options `"<exe>" %command%`, F9.
Log lines: `steam: running as App ID ...; Remote Play Together ready`, `steam: ... joined`, `gamepad: P2 ...` (Windows) or
`controllers: player 2: ...` (Linux).

**Browser** (`docs/WEBPLAY.md`): pick Online Play, or Shift+F9. The window title shows the link, which is also copied; send it to a
friend. Log lines: `stream: VP8 1280x720 ...`, `stream: link ready: https://...`, `stream: a browser joined as player 2`.
Things to measure: the host's frame rate with and without a browser connected (the capture waits for one fence per frame it
takes, 30 a second), and the picture's latency.

## What was checked, what was not

- Every file the patches touch compiles for Windows (Zig 0.15 `cc`, mingw headers) and Linux (gcc 11, glibc 2.34) with no warning from
  them. Both runtimes link, except for symbols that were not available where they were built: the NVN layer's (`g_swr_presents`,
  `nxrt_nvn_presents`, `vkp_capture_next`, `vkp_info`, whose signatures were read from `nvn/vk/vk_present.c`) and, on Linux, GLX's.
- Both patch series apply in sequence on a fresh `dev`.
- **On Linux the shared code was run**, by `tests/test_webplay_linux.py` (in `linux.patch`; it needs PyAV, and skips without it):
  - `webplay.c` with a fake `cloudflared`, a synthetic 1920x1080 picture and a 440 Hz tone: the page, the WebSocket handshake, VP8 that
    decodes with libav to the right 1280x720 picture (the gradient, a moving square), Opus that decodes to 440 Hz, the browser's
    buttons and sticks arriving as player 2, a second browser refused (503), "player 2 is taken", stop and restart, and the download's
    refusals (curl missing, a damaged file). About 30 frames and 850 kb/s for the synthetic picture.
  - `steam_rpt.c` against a stand-in `libsteam_api.so` that plays a guest (joins, holds D then W, a guest link, leaves): the keys as the
    keyboard's bits, the invite list opened once per burst, the gamepad sorting (a host twin ignored, a lone host pad used, a pad that
    appears with a guest connected is the guest's), and the failure messages.
  - Valve's real `libsteam_api.so` (sha256 checked, all 20 bound symbols exported) loads and fails the way it should without a Steam
    client: "Steam did not start App ID ...".
  - `cloudflared`'s SHA-256, written in C for this port, matches `sha256sum` on 14 sizes and the pinned value of the real Linux release.
- libvpx 1.17.0 and libopus 1.5.2 are the upstream tarballs (sha256 pinned in the script). They carry only libc and Windows or libc
  imports, no pthreads. libvpx has its x86 assembly (nasm) and runtime CPU detection.
- **Not run**: a real Steam session, a browser, a real Cloudflare tunnel, a GPU (the Vulkan capture and the encoder's speed), and the
  window code of both backends (title messages, clipboard, the Linux gamepad scan with SDL2). The X11 clipboard and title code was only
  compiled: there was no X server.
- The Ubuntu security patches of Dimi-Sama's libvpx 1.14.0 were not re-applied to 1.17.0; check it has the fixes for
  CVE-2024-5197, CVE-2025-5283 and CVE-2026-2447 before it is shipped.
- The `.a` files here are build outputs, committed on this test branch only so they can be tried without a toolchain. They are not
  meant to stay in the repository.
