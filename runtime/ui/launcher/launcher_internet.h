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

enum { INET_GAMES = 16, INET_NAME = 65 };

typedef struct {
    char id[17];
    char name[INET_NAME];   // its host's name, "" none (UTF-8)
    int locked;             // its host asks a password
} InetGame;

typedef struct {
    int active, host, status, need, bad_code, code_ready, no_direct;
    char code[34000];   // this PC's invitation (host) or response (guest), to copy
    char error[400];
    // public games (game-peer.cjs, lan_lobby.cjs): a host's list status, the name of the player it answered; a
    // player's list, its request waiting, the last reason one did not go ("wrong-password", "that-game-is-full"...)
    int pub, pub_on, asking;
    char asked[INET_NAME];
    int ngames;
    InetGame games[INET_GAMES];
    char lobby_error[64];
} InetView;

// 1 started, 0 the package's internet folder is missing, -1 it could not start. pub: a host's public game, or a
// player's list of them; name: this player's (UTF-8, "" none); password: a public host's, for this session ("" none).
int inet_start(int host, int pub, const char *name, const char *password);
int inet_pick(int i, const char *password);   // a player: ask public game i to join ("" when it asks none)
void inet_stop(void);       // the pairing ends (the game, once started, keeps its helper)
int inet_send(const char *code);   // the friend's code, pasted
void inet_state(InetView *out);

#ifdef __cplusplus
}
#endif
