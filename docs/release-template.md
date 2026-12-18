{summary}

## Changes

{changes}

## Tested before publishing

{tested}

## Install

- Windows 10/11 x64: unpack the zip into a folder and run `orbitals-together.exe`.
- A Vulkan 1.3 GPU and about 30 GB free. Open **Game files**, point it at your own dump of Orbitals
  with its update (one `.nup` file, or its `exefs/` and `romfs/`) and press **Prepare**. Nothing of the game ships here: the setup builds it on your
  machine and downloads NVIDIA's `nvdisasm` and `ptxas` (pinned by sha256; 126 MB) to
  describe the shader encoding.

## Updating

From 0.1.5 on, the start screen offers a newer release (**Update to vX**) and installs it: it downloads it, checks it,
replaces the program and sets up again only what changed. From an older version, once by hand: unpack the new zip over the same folder; then press **Prepare** again (the steps already done are
skipped).

## Known issues

{known}

## Reporting a problem

Open an issue with the bug form and attach the logs: `logs/orbitals.log` (the game and the start screen) and
`logs/setup.log` (the setup's tools), next to `orbitals-together.exe`.
