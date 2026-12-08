# tools/save

| File | What it does | Usage |
|---|---|---|
| `orbsave.py` | Shows and sets the checkpoint Orbitals' AutoSave resumes at (`LastCheckpointName`, `LastMainCheckpointName`, NameProperty of the GVAS save), keeping a `.bak` of the file: a way through the game for testing without playing it | `setup\python\python.exe orbsave.py show\|set profile\save\<id>\AutoSave ["Area - Checkpoint"] [--main NAME]` (game closed) |
| `checkpoints.py` | Lists the checkpoints of the game's levels (the names a save resumes at) for the F1 menu's zone list. Apart from `tools/shaders/iostore.py` so the setup's shader key does not change | `setup\python\python.exe setup\src\tools\save\checkpoints.py romfs --exe orbitals-together.exe > checkpoints.txt` (game folder) |
