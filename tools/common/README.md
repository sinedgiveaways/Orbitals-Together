# tools/common

The files Orbitals Together shares with MKW Together, kept in the private library `sinedgiveaways/bibliotheque-commune`
(the maintainer's choice, 26/12/2026: one version, a synchronised copy in each project rather than a git submodule).

| File | What it is |
|---|---|
| `sync.py` | Copied from the library (shared itself): `--from <checkout of the library>` copies the shared files to their places here (the library's `common.json`: `runtime/ui/launcher/launcher_look`, `launcher_lastrun`, `launcher_players`, `launcher_setup`, `internet/lan_lobby.cjs` and this script) and writes `common.lock.json`; `--check` (the CI) fails when one was changed here instead of in the library. No access to the library is needed to check |
| `common.lock.json` | The library's commit the copies come from, and each copied file's SHA-256 |

A shared file is changed in the library by pull request, then copied here with `uv run tools/common/sync.py --from
../bibliotheque-commune` in a pull request of this repository. Orbitals Together's own settings for those files are in
`runtime/ui/launcher/common_config.h`.
