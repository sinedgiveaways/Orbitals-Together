# .kiro/steering

Rules Kiro includes in every request (`inclusion: always`).

- `shared-memory.md` — points Kiro at [AGENTS.md](../../AGENTS.md) and [docs/ai-memory.md](../../docs/ai-memory.md), the
  files every assistant shares, and repeats the rules for writing to the memory.
- `no-4790k-tests.md` — no more tests, measurements or performance work on the maintainer's i7-4790K PC (16/12/2026).
- `no-linux-tests.md` — Linux is not a target: only Windows builds are published, so no Linux tests (16/12/2026).
