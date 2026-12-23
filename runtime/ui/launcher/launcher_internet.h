// The launcher's Internet LAN pairing (launcher_internet_win.cpp, Windows): the helper's steps for the pairing page.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

enum {
    INET_PREPARING = 1,   // the helper gathers its own addresses
    INET_WAIT_CODE,       // a code to copy (code_ready) and/or one to paste (need)
    INET_CONNECTING,      // both descriptions known: the direct path is being opened
    INET_WAIT_HOST,       // guest: connected, the host's game is not listening yet
    INET_STARTED,         // the game runs: the launcher quits
    INET_FAILED,          // error holds the helper's reason ("no-direct": no direct path between the networks)
};

typedef struct {
    int active, host, status, need, bad_code, code_ready, no_direct;
    char code[34000];   // this PC's invitation (host) or response (guest), to copy
    char error[400];
} InetView;

int inet_start(int host);   // 1 started, 0 the package's internet folder is missing, -1 it could not start
void inet_stop(void);       // the pairing ends (the game, once started, keeps its helper)
int inet_send(const char *code);   // the friend's code, pasted
void inet_state(InetView *out);

#ifdef __cplusplus
}
#endif
