---
inclusion: always
---

# No more tests on the i7-4790K

Decided by the maintainer on 16/12/2026: the i7-4790K + RTX 2060 Super PC will never reach 30 fps, so nothing is
tested or measured on it any more.

- Do not propose runs, A/B measurements (`ORBITALS_AB`) or validation on that PC, and do not list it under "to test".
- Do not start performance work whose only goal is that machine.
- Old "measure on the 4790K" notes in [docs/ai-memory.md](../../docs/ai-memory.md) are dropped.
- The cost of a change on that PC is no longer a reason to block it. Still say so in the changelog's known issues if a
  past measurement exists.
- Other machines (RTX 4080, RTX 5070 Ti, AMD cards) stay valid test targets.
