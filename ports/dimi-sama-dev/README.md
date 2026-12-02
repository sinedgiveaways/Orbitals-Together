# Steam Remote Play Together and the browser stream for Dimi-Sama's `dev` branch

A test port of two features of this project to [Dimi-Sama/OrbitalsPCRecomp](https://github.com/Dimi-Sama/OrbitalsPCRecomp)
(branch `dev`, AGPL-3.0). Nothing in this repository changes: the patches are what would be proposed to Dimi-Sama if the test
works. Based on `dev` at `162fe17` (Merge fix/ultrawide-menus).

| File | What it is |
|---|---|
| `steam-remote-play-together.patch` | 2 commits: Steam Remote Play Together (F9, guests' controllers and keyboards as player 2) |
| `browser-stream.patch` | 1 commit, **needs the first one** (it uses `backend_notice` and the F9 hotkey): Online Play in a browser |
| `libs/win64/` | `libvpx.a` and `libopus.a` for the stream, built by the patch's `tools/build_webplay_libs.sh` (sha256 in `SHA256SUMS`) |

## Apply and build (Windows)

```sh
git clone --branch dev https://github.com/Dimi-Sama/OrbitalsPCRecomp.git
cd OrbitalsPCRecomp
git am ../steam-remote-play-together.patch ../browser-stream.patch
python tools/steamlib.py --dest games/Orbitals          # Steam's steam_api64.dll (sha256 checked)
copy ..\libs\win64\libvpx.a runtime\vp9\win\libvpx.a    # replaces nothing in git: *.a is ignored there
copy ..\libs\win64\libopus.a runtime\opus\win\libopus.a  # (create the folder if it is missing)
echo ok> runtime\vp9\win\VP8-ENCODER                    # tells the build the libvpx has the VP8 encoder
```

Then rebuild the runtime as usual (`-RebuildRuntime` in `tools\release\setup-windows.ps1`). Only the runtime changes:
`Orbitals_code.dll` does not need a recompilation. If you already had a `runtime/vp9/win/libvpx.a` (decoder only), the one here
replaces it: it has the same VP9 decoder, and the VP8 encoder besides. Without the three stream files the runtime builds as
before and the stream says it is not built in.

## Test

**Steam** (`docs/REMOTE_PLAY.md` in the patch): `steam_appid = 1118310` in the ini, launch options `"<exe>" %command%`, F9.
Log lines: `steam: running as App ID ...; Remote Play Together ready`, `steam: ... joined`, `gamepad: P2 ...`.

**Browser** (`docs/WEBPLAY.md`): pick Online Play, or Shift+F9. The window title shows the link, which is also copied; send it to a
friend. Log lines: `stream: VP8 1280x720 ...`, `stream: link ready: https://...`, `stream: a browser joined as player 2`.
Things to measure: the host's frame rate with and without a browser connected (the capture waits for one fence per frame it
takes, 30 a second), and the picture's latency.

## What was checked, what was not

- Every file the patches touch compiles for Windows (Zig 0.15 `cc`, mingw headers) with no warning from them, and the runtime
  links except for the four symbols of the NVN layer (`libnvn.a` was not built there): `g_swr_presents`, `nxrt_nvn_presents`, and
  `vkp_capture_next`, `vkp_info`, whose signatures were read from `nvn/vk/vk_present.c`.
- Both patches apply in sequence on a fresh `dev`. Without the libs the link has exactly the two NVN symbols the unpatched tree has.
- `steam_api64.dll`: pinned sha256 checked, the 20 symbols the port binds are exported.
- libvpx 1.17.0 and libopus 1.5.2 are the upstream tarballs (sha256 pinned in the script). They carry only libc and Windows imports,
  no pthreads. libvpx has its x86 assembly (nasm) and runtime CPU detection.
- **Nothing was run**: not with a real Steam, not with a browser, not on a GPU. That includes the encoder's speed in this build.
- The Ubuntu security patches of Dimi-Sama's libvpx 1.14.0 were not re-applied to 1.17.0; check it has the fixes for
  CVE-2024-5197, CVE-2025-5283 and CVE-2026-2447 before it is shipped.
- The two `.a` files here are build outputs, committed on this test branch only so they can be tried without a Linux toolchain.
  They are not meant to stay in the repository.
