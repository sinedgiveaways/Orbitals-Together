# Experimental Internet LAN mode

`game-peer.cjs` runs a two-player, explicitly selected WebRTC DataChannel session. It is started from the Orbitals launcher's pairing page (`ORBITALS_INTERNET_UI=1`: one `OTUI <what> [text]` line per step on stdout, the friend's code on stdin, a wrong code asked again, silence once the game runs; without it, the console prompts of the first version), launches the same game executable, and remains alive until the game exits. No generic proxy, VPN, signalling server of ours or video stream. Manual invitation/response exchange (DTLS fingerprint carried in the SDP) must use a trusted private channel. STUN only for direct ICE; no TURN fallback in this experimental build. Both players must use the same build. The peer learns the other peer's network addresses, as in ordinary direct P2P.

The runtime restricts the game to a fixed private virtual peer, maps only game UDP sockets registered by the child using a random local token through loopback, and keeps the existing LAN mode unchanged. The host advertises readiness only after its game registers UDP 7777. The helper is private to the game session. Ports, tokens, invitation codes are not written to game logs.

Packaging for Windows: place this script at `internet/game-peer.cjs` next to the game EXE, the verified official Node Windows x64 executable in `internet/runtime/node.exe` and the unmodified node-datachannel 0.33.7 and detect-libc dependency packages in `internet/node_modules/`, including the `@node-datachannel/win32-x64-msvc` native addon. Include their notices. The Node runtime is bundled; users do not install it. `tests/` contains the Linux local integration tests (`run.cjs`: console prompts; `run_ui.cjs`: the launcher's protocol, with a wrong code first) of the actual socket override code and helper, not a game test. The development package and source do not include game files.

**Public games** (`ORBITALS_INTERNET_PUBLIC=1`, the launcher's Public game and Public games, 26/12/2026): instead of
copying codes, a host lists its game on Nostr's public relays through `lan_lobby.cjs`, shared with MKW Together
(`sinedgiveaways/bibliotheque-commune`, copied by `tools/common/sync.py`; app `orbitals-lan`, so neither project lists
the other's games). A player of the same version (`ORBITALS_INTERNET_GAME`) sees it with its host's name
(`ORBITALS_INTERNET_NAME`) and whether it asks a password, and picks it; the invitation and the response travel as
messages only the two can read. A password (`ORBITALS_INTERNET_PASSWORD`, the host's, for the session) is never sent:
the request carries an HMAC of it over both session keys, a wrong one is refused (10 answers a minute at most). Two
players: the game leaves the list once a player is answered, and the lobby closes before the game starts. The list
holds no address; the players see each other's IP address once connected, as with codes. The launcher sets those
variables for the helper only; the game it starts gets none. Needs `@noble/curves` 1.9.7 and `@noble/hashes` 1.8.0
(MIT) in `node_modules/`.

| File | What it is |
|---|---|
| `game-peer.cjs` | The helper: codes, or the public games, then the game started as its child |
| `lan_lobby.cjs` | The public games' lobby, **shared** with MKW Together: edit it in the library |
| `tests/` | The local integration tests (`run.cjs`, `run_ui.cjs`, `run_public.cjs`: the public games through a relay on loopback); `tests/test_internet_helper.py` runs the last two |
