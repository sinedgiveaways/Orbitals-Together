# Integrated local test

`guest.c` includes the actual runtime socket overrides with minimal `stubs/` for the CPU ABI, logging and mutexes; `run.cjs` pairs two actual native libdatachannel helper processes and starts each guest fixture using the same launch path as the game. With Linux native node-datachannel 0.33.7 installed in `internet/node_modules`, from repository root:

```
cc -O2 -D_WIN32 -Iinternet/tests/stubs -c runtime/sdk/ov/ov_lansession.c -o internet/tests/session.o
cc -O2 -D_GNU_SOURCE -pthread -Iinternet/tests/stubs internet/tests/guest.c internet/tests/session.o -o internet/tests/guest-runtime
node internet/tests/run.cjs
node internet/tests/run_ui.cjs
```

This selects the Windows session branch for the fixture but uses actual POSIX UDP sockets. It is not a Windows or actual game test. The test only uses loopback (no STUN). No fixture is needed on the players' PCs.

`lan_baseline.c`: compares the original and modified LAN host/join overlays and private address checks.

`run_ui.cjs`: the same pairing through the launcher's protocol (`ORBITALS_INTERNET_UI=1`, `OTUI` lines), the host first given a wrong response, which it must ask again for.
