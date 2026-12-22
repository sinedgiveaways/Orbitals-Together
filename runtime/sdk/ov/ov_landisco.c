// Finding LAN games (ov_landisco.h). Why: Join by IP meant reading the address on one PC and typing it on the other
// (owner's request, 22/12/2026); the manual join stays, and checks the host's version first.
//
// The datagrams, text, at most 256 bytes:
//   probe   "OTLAN1?" and 8 hex digits (a nonce)
//   answer  "OTLAN1!" and the same 8 digits, then lines: rt_port_version, RT_GAME_ID, the computer's name
// The host answers only in a LAN session it hosts, only to a private address of its own network (ov_lansession_accept,
// checked by ov_socket.c before), at most 32 answers a second. Nothing in an answer is secret on a LAN.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "ov_landisco.h"
#include "ov_lansession.h"
#include "platform/platform.h"

// host.h and gamelib.h pull in the CPU's headers: the two things needed from them, as declared there
#ifndef RT_GAME_ID
#define RT_GAME_ID "dev"   // -D from build.py, as gamelib.h has it
#endif
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
extern const char rt_port_version[];

#define MAGIC "OTLAN1"
#define MAGIC_LEN 6

static void computer_name(char *out, size_t cap) {
#ifdef _WIN32
    DWORD n = (DWORD)cap;
    if (!GetComputerNameA(out, &n)) snprintf(out, cap, "PC");
#else
    if (gethostname(out, cap)) snprintf(out, cap, "PC");
    out[cap - 1] = 0;
#endif
    for (char *p = out; *p; p++)
        if (*p == '\n' || *p == '\r') *p = ' ';
}

int ov_landisco_answer(intptr_t sock, const uint8_t *data, size_t len, const void *from_sockaddr_in) {
    if (len < MAGIC_LEN + 1 + 8 || memcmp(data, MAGIC "?", MAGIC_LEN + 1)) return 0;
    if (!ov_lansession_hosting()) return 1;   // a probe all the same: a joining PC lists nothing, and its game sees none
    static uint64_t window_ns;
    static int in_window;
    uint64_t now = plat_now_ns();
    if (now - window_ns > 1000000000ull) window_ns = now, in_window = 0;
    if (++in_window > 32) return 1;
    char name[64], msg[256];
    computer_name(name, sizeof name);
    int n = snprintf(msg, sizeof msg, MAGIC "!%.8s\n%s\n%s\n%s\n", (const char *)data + MAGIC_LEN + 1, rt_port_version,
                     RT_GAME_ID, name);
    if (n <= 0) return 1;
    if (n >= (int)sizeof msg) n = (int)sizeof msg - 1;
    const struct sockaddr_in *to = from_sockaddr_in;
#ifdef _WIN32
    sendto((SOCKET)sock, msg, n, 0, (const struct sockaddr *)to, sizeof *to);
#else
    sendto((int)sock, msg, (size_t)n, 0, (const struct sockaddr *)to, sizeof *to);
#endif
    static int logged;
    if (logged++ < 8) {
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &to->sin_addr, ip, sizeof ip);
        rt_log("lan: answered a search from %s", ip);
    }
    return 1;
}

#ifdef _WIN32
typedef SOCKET Sock;
#define BAD INVALID_SOCKET
#define sock_close closesocket
#else
typedef int Sock;
#define BAD (-1)
#define sock_close close
#endif

// An answer to nonce from ip, into g; 0 when it is not one.
static int parse(const char *buf, int n, const char *nonce, const char *ip, LanGame *g) {
    if (n < MAGIC_LEN + 1 + 8 + 1 || memcmp(buf, MAGIC "!", MAGIC_LEN + 1) || memcmp(buf + MAGIC_LEN + 1, nonce, 8))
        return 0;
    char text[257];
    memcpy(text, buf, (size_t)n), text[n] = 0;
    char *line[4] = {0};
    char *p = text + MAGIC_LEN + 1 + 8;
    if (*p++ != '\n') return 0;
    for (int i = 0; i < 3 && p && *p; i++) {
        line[i] = p;
        p = strchr(p, '\n');
        if (p) *p++ = 0;
    }
    if (!line[0] || !line[1] || !line[2]) return 0;
    memset(g, 0, sizeof *g);
    snprintf(g->ip, sizeof g->ip, "%s", ip);
    snprintf(g->version, sizeof g->version, "%s", line[0]);
    snprintf(g->game_id, sizeof g->game_id, "%s", line[1]);
    snprintf(g->name, sizeof g->name, "%s", line[2]);
    g->compatible = !strcmp(g->version, rt_port_version) && !strcmp(g->game_id, RT_GAME_ID);
    return 1;
}

// Probes to the addresses in to[0..nto) (network order), then answers for wait_ms. local: the address to send from.
static int search(const uint32_t *to, int nto, int broadcast, struct in_addr local, LanGame *out, int max, int wait_ms) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa)) return 0;
#endif
    int found = 0;
    Sock s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == BAD) goto done;
    int on = 1;
    if (broadcast) setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof on);
    struct sockaddr_in me = {0};
    me.sin_family = AF_INET, me.sin_addr = local, me.sin_port = 0;
    if (bind(s, (struct sockaddr *)&me, sizeof me)) goto close;
    char nonce[9], probe[MAGIC_LEN + 1 + 8];
    snprintf(nonce, sizeof nonce, "%08x", (unsigned)(plat_now_ns() ^ (uintptr_t)&me) & 0xffffffffu);
    memcpy(probe, MAGIC "?", MAGIC_LEN + 1), memcpy(probe + MAGIC_LEN + 1, nonce, 8);
    for (int i = 0; i < nto; i++) {
        struct sockaddr_in a = {0};
        a.sin_family = AF_INET, a.sin_port = htons(OV_LAN_PORT), a.sin_addr.s_addr = to[i];
        sendto(s, probe, (int)sizeof probe, 0, (struct sockaddr *)&a, sizeof a);
    }
    uint64_t end = plat_now_ns() + (uint64_t)wait_ms * 1000000ull;
    for (uint64_t now; found < max && (now = plat_now_ns()) < end;) {
        fd_set r;
        FD_ZERO(&r);
        FD_SET(s, &r);
        uint64_t left = (end - now) / 1000;
        struct timeval tv = {(long)(left / 1000000), (long)(left % 1000000)};
        if (select((int)s + 1, &r, NULL, NULL, &tv) <= 0) break;
        char buf[256];
        struct sockaddr_in from;
        socklen_t flen = sizeof from;
        int n = (int)recvfrom(s, buf, sizeof buf, 0, (struct sockaddr *)&from, &flen);
        char ip[INET_ADDRSTRLEN];
        if (n <= 0 || from.sin_family != AF_INET || !ov_lan_private(ntohl(from.sin_addr.s_addr)) ||
            from.sin_addr.s_addr == local.s_addr || !inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip))
            continue;
        int seen = 0;
        for (int i = 0; i < found; i++) seen |= !strcmp(out[i].ip, ip);
        if (!seen && parse(buf, n, nonce, ip, &out[found])) found++;
    }
close:
    sock_close(s);
done:
#ifdef _WIN32
    WSACleanup();
#endif
    return found;
}

int ov_landisco_scan(LanGame *out, int max, int wait_ms) {
    uint8_t ip[4], mask[4];
    if (max <= 0 || ov_lan_find_address(ip, mask, NULL, 1)) return 0;
    uint32_t a, m;
    memcpy(&a, ip, 4), memcpy(&m, mask, 4);
    uint32_t net = ntohl(a) & ntohl(m), hosts = ~ntohl(m);
    static uint32_t to[1026];
    int n = 0;
    to[n++] = htonl(net | hosts);   // the network's broadcast
    to[n++] = htonl(0xffffffffu);
    if (hosts <= 1023)
        for (uint32_t h = 1; h < hosts; h++)
            if ((net | h) != ntohl(a)) to[n++] = htonl(net | h);
    struct in_addr local;
    local.s_addr = a;
    return search(to, n, 1, local, out, max, wait_ms);
}

int ov_landisco_probe(const char *ip, LanGame *out, int wait_ms) {
    struct in_addr peer;
    uint8_t local[4], mask[4];
    if (inet_pton(AF_INET, ip, &peer) != 1 || ov_lan_find_address(local, mask, (const uint8_t *)&peer, 1)) return 0;
    struct in_addr me;
    memcpy(&me, local, 4);
    uint32_t to = peer.s_addr;
    return search(&to, 1, 0, me, out, 1, wait_ms);
}
