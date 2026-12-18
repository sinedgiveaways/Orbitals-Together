---
inclusion: always
---

# No Linux testing

Decided by the maintainer on 16/12/2026: only Windows builds are published and Linux was never tested, so no time goes
to Linux as a target.

- Do not propose Linux runs or Linux support work, and do not list Linux under "not tested" or "to test" in
  changelogs, pull requests or the memory.
- Linux is still the CI build host: `build-windows.yml` cross-compiles the Windows build from an Arch Linux container.
  That is a build detail, not a target.
