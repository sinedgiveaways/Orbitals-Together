// Finding LAN games (ov_landisco.c): the launcher's LAN page lists the hosts on this network, and the host's game answers
// on its own game socket, UDP 7777 (OV_LAN_PORT: the owner's choice, 22/12/2026, the port a player already lets
// through the firewall). A probe and its answer are short text datagrams that start with "OTLAN1", which no Unreal
// packet does; ov_socket.c answers them and keeps them from the game.
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char ip[16];          // the host's address, as typed in Join by IP
    char version[48];     // its rt_port_version
    char game_id[24];     // its RT_GAME_ID: the game code it runs
    char name[64];        // its computer's name
    int compatible;       // the same version and game code as this program
} LanGame;

// The hosts that answer within wait_ms, at most max of them: a broadcast on this PC's LAN and, for a network of at most
// 1022 addresses, one probe to each (a host whose system keeps broadcasts from a socket bound to one address still
// answers). Blocks; the launcher calls it from a thread. The count, 0 when none or no LAN interface.
int ov_landisco_scan(LanGame *out, int max, int wait_ms);
// One host by its address: 1 and *out when it answered within wait_ms, 0 when not (an older version, or not started).
int ov_landisco_probe(const char *ip, LanGame *out, int wait_ms);
// ov_socket.c, a datagram the game socket of a LAN host received: when it is a probe, the answer is sent from that
// socket to its sender and 1 is returned (the game must not see it); else 0. sock is the host socket (SOCKET or int).
int ov_landisco_answer(intptr_t sock, const uint8_t *data, size_t len, const void *from_sockaddr_in);

#ifdef __cplusplus
}
#endif
