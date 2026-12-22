# runtime/stream

Online play in a browser: the game's Online Play entry (and F1 > Game > Online play in a browser) streams the picture
and the sound to a friend's browser through a Cloudflare quick tunnel, and the friend's gamepad, keyboard or touch
controls drive player 2. The friend needs only a recent browser (Chrome, Edge or Firefox: WebCodecs); the host needs
nothing set up: the first start downloads `cloudflared` next to the executable. Local Play with too few controllers
offers it too, as a button of the question that `steam/steam_rpt.c` asks, next to Steam Remote Play Together
([../steam/](../steam/README.md)). The owner's choice of 27/11/2026; how to use it:
[docs/remote-play.md](../../docs/remote-play.md#online-play-in-a-browser).

| File | What it is |
|---|---|
| `stream.h` | The interface (`webplay_*`, apart from the audio output streams' own `stream_*`): start, stop, state and link for the menu; the hand-over of frames (gfx_present.c) and samples (audren_sf.c) |
| `stream_win.c` | Windows: HTTP and WebSocket server on 127.0.0.1, `cloudflared` (pinned 2026.11.2, sha256 checked) and its `trycloudflare.com` address, VP8 (libvpx) and Opus on a thread of their own, the browser page and its input as player 2 (`input_remote_pad`). Adapted from MTF Recomp (MIT) |
| `h264_mf_win.c`, `h264_mf_win.h` | H.264 from the GPU's own encoder (NVENC, AMF, Quick Sync) behind Windows Media Foundation, for the browser stream: hardware MFT found with `MFTEnumEx`, driven by its events (asynchronous), low latency, CBR, no B-frames, baseline; NV12 conversion; `mfplat.dll` loaded at run time. Used when the page says its decoder takes H.264; VP8 otherwise and after an error (`ORBITALS_STREAM_CODEC=vp8` keeps VP8) |
| `linux_stream.c` | Linux: Online Play says the browser stream is Windows only |

How it flows:

- Online Play calls `nifm::HandleNetworkRequestErrorResult` (sdk/ov/ov_net.c): `webplay_online` starts the stream
  once per burst. When `cloudflared` prints its address, the link goes to the clipboard and a notice shows it.
- The friend opens the link: the page connects back over a WebSocket; `input_remote_attach` gives them player 2,
  or the notice says a second controller already has it.
- While the browser is connected, each present blits the swapchain image to the profile's size (`ORBITALS_STREAM_QUALITY`: 480p, 720p,
  1080p) and reads it back
  (`gfx_present.c`); `webplay_push_video` copies the newest one for the encoder thread (30 per second at most). The
  game's output stream hands its float samples over (`webplay_push_audio`). VP8 from 1.5, 4.5 or 8 Mb/s, then down a quarter when frames are dropped or the round trip grows past
  twice its resting value plus 80 ms (or 400 ms), back up after 5 calm seconds (`adapt_rate`; the socket goes to
  cloudflared on this PC, which buffers, so the round trip is what shows a slow link); a `stream: link:` log line
  every 10 s, and a `stream: frames/s:` line that follows the frames from capture to drawing (captured, overwritten
  before encoding, encoded and the time it took, dropped, received, waiting for a key frame, decoded, drawn, the
  decoder's queue), the browser's counts normalised by the time its reports covered; Opus 20 ms frames.
- Once a second the page sends its clock, last round trip and decoded frames (0x12); the host answers (type 5) with
  the clock, its rate and the size: the page's Stats and F1's numbers (`webplay_stats`).
- The address is the room's secret: anyone with it can join as player 2 while the stream runs. Stop ends it.
