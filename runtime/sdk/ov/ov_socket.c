// nn::socket for MKW: the console's BSD sockets over the host's, so the game's own network library (Pia, linked in
// main: nn::pia::lan for LAN play, nn::pia::local over ldn) can reach other machines. Orbitals also uses the BSD
// connection and address-query calls, with Unreal's IPv4 datagrams in the Windows launcher's direct-IP mode.
//
// What differs between the console and the host, and what each side uses:
// - sockaddr: the console's is FreeBSD's (sin_len, then a one-byte family); the host's has a two-byte family.
// - Option levels and names, message flags and the type's creation flags are FreeBSD's (SOL_SOCKET 0xffff, SO_BROADCAST
//   0x20, MSG_DONTWAIT 0x80, SOCK_NONBLOCK as 2 << 28). Values from Ryujinx (MIT) @ 4d5a19d,
//   src/Ryujinx.HLE/HOS/Services/Sockets/Bsd/Types: BsdSocketOption.cs, BsdSocketFlags.cs, BsdSocketCreationFlags.cs,
//   EventFdFlags.cs, BsdSockAddr.cs, PollEventTypeMask.cs.
// - errno is Linux's: the game compares GetLastErrno with 11 for EAGAIN (main+0x14c562c) and Ryujinx answers with its
//   LinuxError; on Linux the host's errno goes through as is, on Windows WSA errors are mapped to it.
// - poll events are the same bits on both (POLLIN 1, POLLOUT 4, POLLERR 8, POLLHUP 0x10, POLLNVAL 0x20).
//
// Guest descriptors are indexes into a table of host sockets: Windows' SOCKET does not fit an int, and the game gets the
// small numbers a console gives. A call that can wait (Poll with a timeout, RecvFrom on a blocking socket) gives its
// virtual core up meanwhile (kern_core_away), as audio and NVN waits do, so a waiting network thread holds no core.
//
// ORBITALS_LAN on, LAN only: Bind and sends refuse addresses outside local networks (lan_only). The direct-IP mode
// resolves numeric addresses locally and limits datagrams to the selected home network.
// ORBITALS_LAN off (the default) keeps main's stub, a console whose network is down: every socket call -1, errno ENETDOWN,
// IsInitialized 1, no WSAStartup, so the online menu takes its no-connection path as before (issue #63).
//
// eventfd exists only on Linux; Windows answers ENOSYS. In main only gRPC's wakeup_fd_eventfd.cc (main+0x10208c0, the
// online services) calls EventFd*, after its availability check (main+0x1020a30); Pia never does.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <iphlpapi.h>
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
typedef SOCKET HostSock;
#define HOST_BAD INVALID_SOCKET
#define host_close closesocket
#define host_poll WSAPoll
#else
#include <errno.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int HostSock;
#define HOST_BAD (-1)
#define host_close close
#define host_poll poll
#endif

#include "cfg.h"
#include "host.h"
#include "ov.h"
#include "ov_landisco.h"
#include "ov_lansession.h"
#include "ov_internet_frame.h"
#include "platform/platform.h"

// Linux errno values the game reads (its numbering on every host)
enum { G_EINTR = 4, G_EIO = 5, G_EBADF = 9, G_EAGAIN = 11, G_EACCES = 13, G_EINVAL = 22, G_EMFILE = 24,
       G_ENOSYS = 38, G_ENOTSOCK = 88, G_EMSGSIZE = 90, G_ENOPROTOOPT = 92, G_EAFNOSUPPORT = 97,
       G_EADDRINUSE = 98, G_EADDRNOTAVAIL = 99, G_ENETUNREACH = 101, G_ECONNRESET = 104, G_ENOBUFS = 105,
       G_ENOTCONN = 107, G_ETIMEDOUT = 110, G_EHOSTUNREACH = 113 };

// FreeBSD values of the console's side
#define B_SOL_SOCKET 0xffff
#define B_AF_INET 2
#define B_SOCK_NONBLOCK (2u << 28)
#define B_SOCK_FLAGS (0xfu << 28)
#define B_MSG_OOB 0x1
#define B_MSG_PEEK 0x2
#define B_MSG_DONTROUTE 0x4
#define B_MSG_WAITALL 0x40
#define B_MSG_DONTWAIT 0x80
#define B_EFD_SEMAPHORE 1
#define B_EFD_NONBLOCK 4
// poll events: the console's and Linux's bits; WSAPoll's differ (POLLIN is 0x300 there)
enum { G_POLLIN = 1, G_POLLPRI = 2, G_POLLOUT = 4, G_POLLERR = 8, G_POLLHUP = 0x10, G_POLLNVAL = 0x20 };
#ifdef _WIN32
static short ev_host(int g) {
    return (short)((g & G_POLLIN ? POLLRDNORM : 0) | (g & G_POLLPRI ? POLLRDBAND : 0) | (g & G_POLLOUT ? POLLWRNORM : 0));
}
static int ev_guest(int h) {
    return (h & POLLRDNORM ? G_POLLIN : 0) | (h & (POLLRDBAND | POLLPRI) ? G_POLLPRI : 0) |
           (h & POLLWRNORM ? G_POLLOUT : 0) | (h & POLLERR ? G_POLLERR : 0) | (h & POLLHUP ? G_POLLHUP : 0) |
           (h & POLLNVAL ? G_POLLNVAL : 0);
}
#else
static short ev_host(int g) { return (short)(g & 0x3f); }
static int ev_guest(int h) { return h & 0x3f; }
#endif

#define NSOCK 64   // ponytail: fixed table; Pia opens a handful, raise it if ORBITALS_LOG shows "no free socket"

typedef struct {
    int used, nonblock, eventfd;
    HostSock s;
    uint16_t internet_local, internet_peer; // network order, only in explicit Internet sessions
} Slot;
// The table is read and written under one lock: a Poll on one thread while another opens or closes a slot sees either
// the old socket or the new one, whole. Calls use a copy of the slot, so no call holds the lock while it waits.
static Slot slots[NSOCK];
static PlatMutex slots_lock = PLAT_MUTEX_INIT;
static int ready;
static _Thread_local int last_errno;   // per host thread: each guest thread is one (kernel.c)

static void fail(int e) { last_errno = e; }

#define B_ENETDOWN 50   // what main's stub answered: the console's BSD errno for a network that is down
int ov_lan(void) { return ov_lansession_local() || cfg_bool("ORBITALS_LAN"); }
// ORBITALS_LAN off: the call fails as main's stub did
#define LAN_OR_DOWN(c)                                                                                                \
    do {                                                                                                               \
        if (!ov_lan()) {                                                                                               \
            ret_x(c, (uint64_t)-1);                                                                                    \
            return;                                                                                                    \
        }                                                                                                              \
    } while (0)

#ifdef _WIN32
static int host_errno(void) {
    switch (WSAGetLastError()) {
    case WSAEWOULDBLOCK: return G_EAGAIN;
    case WSAEINTR: return G_EINTR;
    case WSAEBADF: case WSAENOTSOCK: return G_ENOTSOCK;
    case WSAEACCES: return G_EACCES;
    case WSAEINVAL: return G_EINVAL;
    case WSAEMFILE: return G_EMFILE;
    case WSAEMSGSIZE: return G_EMSGSIZE;
    case WSAENOPROTOOPT: return G_ENOPROTOOPT;
    case WSAEAFNOSUPPORT: return G_EAFNOSUPPORT;
    case WSAEADDRINUSE: return G_EADDRINUSE;
    case WSAEADDRNOTAVAIL: return G_EADDRNOTAVAIL;
    case WSAENETUNREACH: return G_ENETUNREACH;
    case WSAECONNRESET: return G_ECONNRESET;
    case WSAENOBUFS: return G_ENOBUFS;
    case WSAENOTCONN: return G_ENOTCONN;
    case WSAETIMEDOUT: return G_ETIMEDOUT;
    case WSAEHOSTUNREACH: return G_EHOSTUNREACH;
    default: return G_EIO;
    }
}
#else
static int host_errno(void) { return errno; }
#endif

// A copy of slot fd into *out; 0, or -1 with EBADF when fd is not open
static int slot_get(int fd, Slot *out) {
    int ok = 0;
    plat_mutex_lock(&slots_lock);
    if (fd >= 0 && fd < NSOCK && slots[fd].used) *out = slots[fd], ok = 1;
    plat_mutex_unlock(&slots_lock);
    return ok ? 0 : (fail(G_EBADF), -1);
}

static int slot_new(HostSock s, int eventfd, int nonblock) {
    int fd = -1;
    plat_mutex_lock(&slots_lock);
    for (int i = 0; i < NSOCK && fd < 0; i++)
        if (!slots[i].used) slots[i] = (Slot){.used = 1, .nonblock = nonblock, .eventfd = eventfd, .s = s}, fd = i;
    plat_mutex_unlock(&slots_lock);
    if (fd < 0) rt_log("socket: no free socket (%d in use)", NSOCK);
    return fd;
}

static int set_nonblock(HostSock s, int enabled) {
#ifdef _WIN32
    u_long on = enabled != 0;
    return ioctlsocket(s, FIONBIO, &on);
#else
    int flags = fcntl(s, F_GETFL);
    return flags < 0 ? -1 : fcntl(s, F_SETFL, enabled ? flags | O_NONBLOCK : flags & ~O_NONBLOCK);
#endif
}

static int socket_set_nonblocking(int fd, int nonblock) {
    int result = -1;
    plat_mutex_lock(&slots_lock);
    if (fd < 0 || fd >= NSOCK || !slots[fd].used || slots[fd].eventfd) fail(G_EBADF);
    else {
        result = set_nonblock(slots[fd].s, nonblock);
        if (result < 0) fail(host_errno());
        else slots[fd].nonblock = nonblock;
    }
    plat_mutex_unlock(&slots_lock);
    return result;
}

// FreeBSD sockaddr_in (len, family, port, addr, zero[8]) <-> the host's; only IPv4 (all main asks for)
static int addr_in(const uint8_t *b, uint32_t len, struct sockaddr_in *h) {
    if (!b || len < 8 || b[1] != B_AF_INET) return fail(G_EAFNOSUPPORT), -1;
    memset(h, 0, sizeof *h);
    h->sin_family = AF_INET;
    memcpy(&h->sin_port, b + 2, 2);
    memcpy(&h->sin_addr, b + 4, 4);
    return 0;
}

static void addr_out(const struct sockaddr_in *h, uint8_t *b, uint32_t *len) {
    if (!b || !len) return;
    uint8_t g[16] = {16, B_AF_INET};
    memcpy(g + 2, &h->sin_port, 2);
    memcpy(g + 4, &h->sin_addr, 4);
    memcpy(b, g, *len < 16 ? *len : 16);
    *len = 16;
}

// Internet sessions use actual UDP loopback sockets for readiness. Only the paired game's sidecar
// can receive frames; no guest address is ever sent to the host network in this mode.
static int internet_endpoint(struct sockaddr_in *bridge, uint8_t token[16]) {
    uint16_t port;
    if (!ov_lansession_bridge(&port, token)) return 0;
    memset(bridge, 0, sizeof *bridge);
    bridge->sin_family = AF_INET;
    bridge->sin_addr.s_addr = htonl(0x7f000001u);
    bridge->sin_port = htons(port);
    return 1;
}
static int internet_control(HostSock s, uint8_t op, uint16_t port) {
    struct sockaddr_in bridge;
    uint8_t token[16], b[OI_HEADER];
    if (!internet_endpoint(&bridge, token)) return -1;
    oi_header(b, token, op, port, 0);
    int n = sendto(s, (const char *)b, sizeof b, 0, (struct sockaddr *)&bridge, sizeof bridge);
    return n == (int)sizeof b ? 0 : -1;
}
static int internet_bind(int fd, uint16_t port) {
    int r = -1;
    plat_mutex_lock(&slots_lock);
    if (fd < 0 || fd >= NSOCK || !slots[fd].used) {
        fail(G_EBADF);
        goto done;
    }
    Slot *sl = &slots[fd];
    if (sl->internet_local) {
        fail(G_EINVAL);
        goto done;
    }
    if (port)
        for (int i = 0; i < NSOCK; i++)
            if (slots[i].used && slots[i].internet_local == port) {
                fail(G_EADDRINUSE);
                goto done;
            }
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr = {.s_addr = htonl(0x7f000001u)}};
    if (bind(sl->s, (struct sockaddr *)&a, sizeof a) < 0) {
        fail(host_errno());
        goto done;
    }
    if (!port) {
        socklen_t n = sizeof a;
        if (getsockname(sl->s, (struct sockaddr *)&a, &n) < 0) {
            fail(host_errno());
            goto done;
        }
        port = a.sin_port;
        for (int i = 0; i < NSOCK; i++)
            if (slots[i].used && slots[i].internet_local == port) {
                fail(G_EADDRINUSE);
                goto done;
            }
    }
    sl->internet_local = port;
    if (internet_control(sl->s, OI_REGISTER, port) < 0) {
        fail(host_errno());
        goto done;
    }
    r = 0;
done:
    plat_mutex_unlock(&slots_lock);
    return r;
}
static int internet_bound(int fd, Slot *sl) {
    if (sl->internet_local) return 0;
    if (internet_bind(fd, 0) < 0) return -1;
    return slot_get(fd, sl);
}
static int internet_send_frame(Slot *sl, uint16_t dst, const void *data, size_t n) {
    struct sockaddr_in bridge;
    uint8_t token[16], frame[65507];
    if (!dst || !internet_endpoint(&bridge, token)) {
        fail(G_ENOTCONN);
        return -1;
    }
    if (n > OI_MAX_PAYLOAD) {
        fail(G_EMSGSIZE);
        return -1;
    }
    oi_header(frame, token, OI_DATA, sl->internet_local, dst);
    if (n) memcpy(frame + OI_HEADER, data, n);
    int sent = sendto(sl->s, (const char *)frame, (int)(n + OI_HEADER), 0, (struct sockaddr *)&bridge, sizeof bridge);
    if (sent != (int)(n + OI_HEADER)) {
        fail(sent < 0 ? host_errno() : G_EIO);
        return -1;
    }
    return (int)n;
}
static int internet_recv_frame(Slot *sl, void *data, size_t cap, int flags, struct sockaddr_in *peer) {
    struct sockaddr_in bridge, from;
    socklen_t len = sizeof from;
    uint8_t token[16], frame[65507];
    uint16_t src, dst;
    if (!internet_endpoint(&bridge, token)) {
        fail(G_ENOTCONN);
        return -1;
    }
    int n = recvfrom(sl->s, (char *)frame, sizeof frame, flags, (struct sockaddr *)&from, &len);
    if (n < 0) {
        fail(host_errno());
        return -1;
    }
    if (from.sin_family != AF_INET || from.sin_addr.s_addr != bridge.sin_addr.s_addr ||
        from.sin_port != bridge.sin_port || !oi_decode(frame, (size_t)n, token, OI_DATA, &src, &dst) ||
        dst != sl->internet_local || (sl->internet_peer && src != sl->internet_peer)) {
        if (flags & MSG_PEEK) recvfrom(sl->s, (char *)frame, sizeof frame, 0, NULL, NULL);
        fail(G_EAGAIN);
        return -1;
    }
    size_t bytes = (size_t)n - OI_HEADER;
    if (bytes > cap) {
        fail(G_EMSGSIZE);
        return -1;
    }
    if (bytes) memcpy(data, frame + OI_HEADER, bytes);
    memset(peer, 0, sizeof *peer);
    peer->sin_family = AF_INET;
    peer->sin_port = src;
    memcpy(&peer->sin_addr, ov_lansession_peer(), 4);
    return (int)bytes;
}

// LAN only: Bind and SendTo take only addresses that never leave a local network, so LAN play cannot reach any server
// on the internet (Nintendo's or another), whatever the game asks: any (bind), loopback, the private ranges of RFC 1918,
// shared address space (RFC 6598, the virtual LANs of Tailscale and the like), link-local, multicast and broadcast. The
// game's online services stay off in any case (GetAddrInfo resolves nothing, nifm reports no internet).
int ov_lan_only(uint32_t h) {   // h: the IPv4 address in host order
    return h == 0 || (h >> 24) == 127 || (h >> 24) == 10 || (h >> 20) == 0xac1 || (h >> 16) == 0xc0a8 ||
           (h >> 22) == (100u << 2 | 1) || (h >> 16) == 0xa9fe || (h >> 28) == 0xe || h == 0xffffffffu;
}
static int lan_only(struct in_addr a) { return ov_lan_only(ntohl(a.s_addr)); }

// 0, or -1 with ENETUNREACH (logged, a few times) for an address outside a local network
static int lan_check(const struct sockaddr_in *a, const char *call) {
    if (lan_only(a->sin_addr)) return 0;
    static volatile int32_t n;
    if (plat_inc32(&n) <= 8) {
        char t[INET_ADDRSTRLEN] = "?";
        inet_ntop(AF_INET, &a->sin_addr, t, sizeof t);
        rt_log("socket: %s to %s refused: LAN play reaches only local network addresses", call, t);
    }
    return fail(G_ENETUNREACH), -1;
}

static void lan_trace(const char *action, int fd, const struct sockaddr_in *address, int result) {
    if (!ov_lansession_local()) return;
    char ip[INET_ADDRSTRLEN] = "?";
    inet_ntop(AF_INET, &address->sin_addr, ip, sizeof ip);
    rt_log("lan: %s socket %d %s:%u result %d errno %d", action, fd, ip, ntohs(address->sin_port), result,
           result < 0 ? last_errno : 0);
}

static int msg_flags(int f, int *dontwait) {
    int h = 0;
    if (f & B_MSG_OOB) h |= MSG_OOB;
    if (f & B_MSG_PEEK) h |= MSG_PEEK;
    if (f & B_MSG_DONTROUTE) h |= MSG_DONTROUTE;
    if (f & B_MSG_WAITALL) h |= MSG_WAITALL;
    *dontwait = (f & B_MSG_DONTWAIT) != 0;   // Windows has no MSG_DONTWAIT: done with a poll below on every host
    return h;
}

// ---- lifetime
// Result internal::Initialize(int concurrency)
static void ov_init(Cpu *c) {
    if (!ov_lan()) {   // main's stub: "succeeds" (the first game ignored the result)
        ret_x(c, 0);
        return;
    }
#ifdef _WIN32
    WSADATA wsa;
    if (!ready && WSAStartup(MAKEWORD(2, 2), &wsa)) {
        ret_x(c, 1);
        return;
    }
#endif
    ready = 1;
    ret_x(c, 0);
}
static void ov_finalize(Cpu *c) { ret_x(c, 0); }   // sockets stay open until Close, as the game closes them first
static void ov_is_initialized(Cpu *c) { ret_x(c, ov_lan() ? ready : 1); }
static void ov_nothing(Cpu *c) { (void)c; }
static void ov_last_errno(Cpu *c) { ret_x(c, ov_lan() ? (uint32_t)last_errno : B_ENETDOWN); }

// ---- sockets
// int Socket(int family, int type, int protocol)
static void ov_socket(Cpu *c) {
    int family = (int)arg_x(c, 0), protocol = (int)arg_x(c, 2);
    uint32_t type = (uint32_t)arg_x(c, 1);
    LAN_OR_DOWN(c);
    if (family != B_AF_INET) {
        fail(G_EAFNOSUPPORT);
        ret_x(c, (uint64_t)-1);
        return;
    }
    if (ov_lansession_local() && (type & ~B_SOCK_FLAGS) != SOCK_DGRAM) {
        fail(G_EAFNOSUPPORT);
        ret_x(c, (uint64_t)-1);
        return;
    }
    HostSock s = socket(AF_INET, (int)(type & ~B_SOCK_FLAGS), protocol);
    if (s == HOST_BAD) {
        fail(host_errno());
        ret_x(c, (uint64_t)-1);
        return;
    }
#ifdef _WIN32
    // Windows hands a datagram socket's ICMP port unreachable to its next recvfrom as WSAECONNRESET even when it is not
    // connected; Linux reports those only on connected sockets, and Pia never connects. Off, as Linux behaves
    // (SIO_UDP_CONNRESET, Microsoft's KB263823).
    if ((type & ~B_SOCK_FLAGS) == SOCK_DGRAM) {
        BOOL off = FALSE;
        DWORD n;
        WSAIoctl(s, SIO_UDP_CONNRESET, &off, sizeof off, NULL, 0, &n, NULL, NULL);
    }
#endif
    int nonblock = (type & B_SOCK_NONBLOCK) != 0;
    if (nonblock && set_nonblock(s, 1) < 0) {
        fail(host_errno());
        host_close(s);
        ret_x(c, (uint64_t)-1);
        return;
    }
    int fd = slot_new(s, 0, nonblock);
    if (fd < 0) host_close(s), fail(G_EMFILE);
    ret_x(c, (uint64_t)(int64_t)fd);
}

// int Close(int fd)
static void ov_close(Cpu *c) {
    int fd = (int)arg_x(c, 0), open = 0;
    HostSock s = HOST_BAD;
    uint16_t internet_local = 0;
    LAN_OR_DOWN(c);
    plat_mutex_lock(&slots_lock);   // freed before the host socket closes: no new call can take it meanwhile
    if (fd >= 0 && fd < NSOCK && slots[fd].used)
        s = slots[fd].s, internet_local = slots[fd].internet_local, slots[fd].used = 0, open = 1;
    plat_mutex_unlock(&slots_lock);
    if (!open) {
        fail(G_EBADF);
        ret_x(c, (uint64_t)-1);
        return;
    }
    if (internet_local) internet_control(s, OI_CLOSE, internet_local);
    host_close(s);
    ret_x(c, 0);
}

// int Shutdown(int fd, int how): SHUT_RD/WR/RDWR are 0/1/2 everywhere
static void ov_shutdown(Cpu *c) {
    Slot sl;
    LAN_OR_DOWN(c);
    int ok = !slot_get((int)arg_x(c, 0), &sl), r = ok ? shutdown(sl.s, (int)arg_x(c, 1)) : -1;
    if (ok && r < 0) fail(host_errno());
    ret_x(c, (uint64_t)(int64_t)r);
}

// int Bind(int fd, const sockaddr *addr, socklen_t len)
static void ov_bind(Cpu *c) {
    Slot sl;
    struct sockaddr_in a;
    int r = -1;
    LAN_OR_DOWN(c);
    if (!slot_get((int)arg_x(c, 0), &sl) && !addr_in(arg_p(c, 1), (uint32_t)arg_x(c, 2), &a) && !lan_check(&a, "Bind")) {
        const uint8_t *local = ov_lansession_local();
        if (local && !a.sin_addr.s_addr) memcpy(&a.sin_addr, local, 4);
        if (local && memcmp(&a.sin_addr, local, 4)) fail(G_EADDRNOTAVAIL);
        else {
            r = ov_lansession_internet() ? internet_bind((int)arg_x(c, 0), a.sin_port)
                                         : bind(sl.s, (struct sockaddr *)&a, sizeof a);
            if (r < 0 && !ov_lansession_internet()) fail(host_errno());
        }
        lan_trace("bind", (int)arg_x(c, 0), &a, r);
    }
    ret_x(c, (uint64_t)(int64_t)r);
}

static void ov_connect(Cpu *c) {
    Slot sl;
    struct sockaddr_in a;
    int r = -1;
    LAN_OR_DOWN(c);
    if (!slot_get((int)arg_x(c, 0), &sl) && !addr_in(arg_p(c, 1), (uint32_t)arg_x(c, 2), &a) &&
        !lan_check(&a, "Connect")) {
        if (ov_lansession_internet()) {
            int fd = (int)arg_x(c, 0);
            if (!a.sin_port || memcmp(&a.sin_addr, ov_lansession_peer(), 4))
                fail(G_ENETUNREACH);
            else if (!internet_bound(fd, &sl)) {
                plat_mutex_lock(&slots_lock);
                if (slots[fd].used && slots[fd].s == sl.s) {
                    slots[fd].internet_peer = a.sin_port;
                    r = 0;
                } else
                    fail(G_EBADF);
                plat_mutex_unlock(&slots_lock);
            }
        } else if (!ov_lansession_accept((const uint8_t *)&a.sin_addr))
            fail(G_ENETUNREACH);
        else {
            r = connect(sl.s, (struct sockaddr *)&a, sizeof a);
            if (r < 0) fail(host_errno());
        }
        lan_trace("connect", (int)arg_x(c, 0), &a, r);
    }
    ret_x(c, (uint64_t)(int64_t)r);
}

static void ov_sockname(Cpu *c, int peer) {
    Slot sl;
    struct sockaddr_in a;
    socklen_t len = sizeof a;
    int r = -1;
    LAN_OR_DOWN(c);
    if (!slot_get((int)arg_x(c, 0), &sl)) {
        if (ov_lansession_internet()) {
            memset(&a, 0, sizeof a);
            a.sin_family = AF_INET;
            a.sin_port = peer ? sl.internet_peer : sl.internet_local;
            if (peer && !a.sin_port)
                fail(G_ENOTCONN);
            else {
                memcpy(&a.sin_addr, peer ? ov_lansession_peer() : ov_lansession_local(), 4);
                r = 0;
            }
            if (!r) addr_out(&a, arg_p(c, 1), arg_p(c, 2));
            ret_x(c, (uint64_t)(int64_t)r);
            return;
        }
        if (peer) r = getpeername(sl.s, (struct sockaddr *)&a, &len);
        else r = getsockname(sl.s, (struct sockaddr *)&a, &len);
        if (r < 0) fail(host_errno());
        else addr_out(&a, arg_p(c, 1), arg_p(c, 2));
    }
    ret_x(c, (uint64_t)(int64_t)r);
}

static void ov_getsockname(Cpu *c) { ov_sockname(c, 0); }
static void ov_getpeername(Cpu *c) { ov_sockname(c, 1); }

static void ov_ioctl(Cpu *c) {
    LAN_OR_DOWN(c);
    uint32_t *value = arg_p(c, 2);
    int r = -1;
    // FreeBSD FIONBIO is _IOW('f', 126, int). The host command number differs on Windows.
    if (arg_x(c, 1) == 0x8004667e && value && arg_x(c, 3) == sizeof *value)
        r = socket_set_nonblocking((int)arg_x(c, 0), *value != 0);
    else if (arg_x(c, 1) == 0x4004667f && value && arg_x(c, 3) == sizeof *value) {
        Slot sl;
        if (!slot_get((int)arg_x(c, 0), &sl)) {
#ifdef _WIN32
            u_long count;
            r = ioctlsocket(sl.s, FIONREAD, &count);
#else
            int count;
            r = ioctl(sl.s, FIONREAD, &count);
#endif
            if (r < 0) fail(host_errno());
            else
                *value = ov_lansession_internet() && count >= OI_HEADER ? (uint32_t)count - OI_HEADER : (uint32_t)count;
        }
    } else fail(G_EINVAL);
    ret_x(c, (uint64_t)(int64_t)r);
}

static void ov_fcntl(Cpu *c) {
    LAN_OR_DOWN(c);
    int fd = (int)arg_x(c, 0), r = -1;
    Slot sl;
    switch (arg_x(c, 1)) {
    case 3: if (!slot_get(fd, &sl)) r = sl.nonblock ? 4 : 0; break;   // F_GETFL, O_NONBLOCK
    case 4: r = socket_set_nonblocking(fd, (arg_x(c, 2) & 4) != 0); break;
    default: fail(G_EINVAL);
    }
    ret_x(c, (uint64_t)(int64_t)r);
}

static int socket_option(int level, int opt, int *hl) {
    if (level == B_SOL_SOCKET) {
        *hl = SOL_SOCKET;
        switch (opt) {
        case 0x4: return SO_REUSEADDR;
#ifdef SO_REUSEPORT
        case 0x200: return SO_REUSEPORT;
#else
        case 0x200: return SO_REUSEADDR;
#endif
        case 0x8: return SO_KEEPALIVE;
        case 0x20: return SO_BROADCAST;
        case 0x80: return SO_LINGER;
        case 0x1001: return SO_SNDBUF;
        case 0x1002: return SO_RCVBUF;
        case 0x1007: return SO_ERROR;
        case 0x1008: return SO_TYPE;
        }
    } else if (level == IPPROTO_IP) {
        *hl = IPPROTO_IP;
        switch (opt) {
        case 3: return IP_TOS;
        case 4: return IP_TTL;
        case 9: return IP_MULTICAST_IF;
        case 10: return IP_MULTICAST_TTL;
        case 11: return IP_MULTICAST_LOOP;
        case 12: return IP_ADD_MEMBERSHIP;
        case 13: return IP_DROP_MEMBERSHIP;
        }
    }
    return -1;
}

// int SetSockOpt(int fd, int level, int option, const void *value, socklen_t len)
static void ov_setsockopt(Cpu *c) {
    Slot sl;
    LAN_OR_DOWN(c);
    int level = (int)arg_x(c, 1), opt = (int)arg_x(c, 2), hl;
    int ho = socket_option(level, opt, &hl);
    const void *v = arg_p(c, 3);
    uint32_t len = (uint32_t)arg_x(c, 4);
    if (slot_get((int)arg_x(c, 0), &sl)) {
        ret_x(c, (uint64_t)-1);
        return;
    }
    if (level == B_SOL_SOCKET && opt == 0x800) { ret_x(c, 0); return; }   // SO_NOSIGPIPE, UDP only
    if (ho < 0) {
        // ponytail: an option with no host equivalent is accepted and logged, so Pia's setup goes on; map it when the
        // log names one that matters
        rt_log("socket: SetSockOpt level %#x option %#x (%u bytes) not mapped, accepted", level, opt, len);
        ret_x(c, 0);
        return;
    }
    mem_commit_range((uint64_t)(uintptr_t)v, len);   // the kernel reads these buffers (Windows' lazy commit, memory.c)
    int r = setsockopt(sl.s, hl, ho, v, (socklen_t)len);
    if (r < 0) fail(host_errno());
    ret_x(c, (uint64_t)(int64_t)r);
}

static void ov_getsockopt(Cpu *c) {
    Slot sl;
    LAN_OR_DOWN(c);
    int hl, ho = socket_option((int)arg_x(c, 1), (int)arg_x(c, 2), &hl);
    void *v = arg_p(c, 3);
    uint32_t *len = arg_p(c, 4);
    int r = -1;
    if (!slot_get((int)arg_x(c, 0), &sl)) {
        if (ho < 0) fail(G_ENOPROTOOPT);
        else if (!v || !len || *len > INT32_MAX) fail(G_EINVAL);
        else {
            socklen_t host_len = (socklen_t)*len;
            mem_commit_range((uint64_t)(uintptr_t)v, *len);
            r = getsockopt(sl.s, hl, ho, v, &host_len);
            if (r < 0) fail(host_errno());
            else *len = (uint32_t)host_len;
        }
    }
    ret_x(c, (uint64_t)(int64_t)r);
}

// Waits up to ms (-1: forever) for fd to be readable, giving the virtual core up meanwhile; 1 readable, 0 timeout
static int wait_readable(HostSock s, int ms) {
    struct pollfd p = {.fd = s, .events = POLLIN};
    int away = ms ? kern_core_away() : 0;
    int r = host_poll(&p, 1, ms);
    kern_core_back(&away);
    return r > 0;
}

// Recv and RecvFrom use the same path so both check the selected network before returning a datagram.
static void socket_receive(Cpu *c, int with_address) {
    Slot sl;
    LAN_OR_DOWN(c);
    if (slot_get((int)arg_x(c, 0), &sl)) {
        ret_x(c, (uint64_t)-1);
        return;
    }
    int dontwait, hf = msg_flags((int)arg_x(c, 3), &dontwait);
    if (!wait_readable(sl.s, dontwait || sl.nonblock ? 0 : -1)) {
        fail(G_EAGAIN);
        ret_x(c, (uint64_t)-1);
        return;
    }
    struct sockaddr_in a;
    socklen_t alen = sizeof a;
    mem_commit_range(arg_x(c, 1), arg_x(c, 2));
    memset(&a, 0, sizeof a);
    if (ov_lansession_internet()) {
        int flags = hf;
#ifndef _WIN32
        flags |= MSG_DONTWAIT;
#endif
        int n = internet_recv_frame(&sl, arg_p(c, 1), (size_t)arg_x(c, 2), flags, &a);
        if (n >= 0) {
            static volatile int32_t internet_received;
            if (plat_inc32(&internet_received) <= 4) lan_trace("internet received from", (int)arg_x(c, 0), &a, n);
            if (with_address) addr_out(&a, arg_p(c, 4), arg_p(c, 5));
        }
        ret_x(c, (uint64_t)(int64_t)n);
        return;
    }
#ifdef _WIN32
    int n = recvfrom(sl.s, arg_p(c, 1), (int)arg_x(c, 2), hf, (struct sockaddr *)&a, &alen);
#else
    ssize_t n = recvfrom(sl.s, arg_p(c, 1), (size_t)arg_x(c, 2), hf | MSG_DONTWAIT, (struct sockaddr *)&a, &alen);
#endif
    if (n < 0) fail(host_errno());
    else if ((a.sin_family == AF_INET && !ov_lansession_accept((const uint8_t *)&a.sin_addr)) ||
             (ov_lansession_local() && a.sin_family == AF_INET &&
              ov_landisco_answer((intptr_t)sl.s, arg_p(c, 1), (size_t)n, &a))) {   // a LAN search, answered here
        if (hf & MSG_PEEK) {
            char discard;
            recvfrom(sl.s, &discard, 1, 0, NULL, NULL);
        }
        fail(G_EAGAIN);
        n = -1;
    } else {
        static volatile int32_t received;
        if (ov_lansession_local() && plat_inc32(&received) <= 4) lan_trace("received from", (int)arg_x(c, 0), &a, (int)n);
        if (with_address) addr_out(&a, arg_p(c, 4), arg_p(c, 5));
    }
    ret_x(c, (uint64_t)(int64_t)n);
}

static void ov_recvfrom(Cpu *c) { socket_receive(c, 1); }
static void ov_recv(Cpu *c) { socket_receive(c, 0); }

// Send and SendTo share the same flags and memory checks. Send uses the peer previously checked by Connect.
static void socket_send(Cpu *c, int with_address) {
    Slot sl;
    LAN_OR_DOWN(c);
    if (slot_get((int)arg_x(c, 0), &sl)) {
        ret_x(c, (uint64_t)-1);
        return;
    }
    int dontwait, hf = msg_flags((int)arg_x(c, 3), &dontwait);
    struct sockaddr_in a, *to = NULL;
    if (with_address && arg_p(c, 4)) {
        if (addr_in(arg_p(c, 4), (uint32_t)arg_x(c, 5), &a) || lan_check(&a, "SendTo")) {
            ret_x(c, (uint64_t)-1);
            return;
        }
        uint32_t ip = ntohl(a.sin_addr.s_addr);
        if (ip != UINT32_MAX && (ip >> 28) != 0xe && !ov_lansession_accept((const uint8_t *)&a.sin_addr)) {
            fail(G_ENETUNREACH);
            ret_x(c, (uint64_t)-1);
            return;
        }
        to = &a;
    }
    if (ov_lansession_internet()) {
        int fd = (int)arg_x(c, 0), n = -1;
        if (to && memcmp(&to->sin_addr, ov_lansession_peer(), 4))
            fail(G_ENETUNREACH);
        else if (arg_x(c, 2) > OI_MAX_PAYLOAD)
            fail(G_EMSGSIZE);
        else if (!internet_bound(fd, &sl)) {
            mem_commit_range(arg_x(c, 1), arg_x(c, 2));
            uint16_t port = to ? to->sin_port : sl.internet_peer;
            n = internet_send_frame(&sl, port, arg_p(c, 1), (size_t)arg_x(c, 2));
            static volatile int32_t internet_sent;
            if (plat_inc32(&internet_sent) <= 4) {
                struct sockaddr_in target = {.sin_family = AF_INET, .sin_port = port};
                memcpy(&target.sin_addr, ov_lansession_peer(), 4);
                lan_trace("internet sent to", fd, &target, n);
            }
        }
        ret_x(c, (uint64_t)(int64_t)n);
        return;
    }
    // ponytail: a datagram send does not wait on a LAN, so MSG_DONTWAIT changes nothing here
    mem_commit_range(arg_x(c, 1), arg_x(c, 2));
    int64_t n = to ? sendto(sl.s, arg_p(c, 1), (int)arg_x(c, 2), hf, (struct sockaddr *)to, sizeof a)
                   : send(sl.s, arg_p(c, 1), (int)arg_x(c, 2), hf);
    if (n < 0) fail(host_errno());
    static volatile int32_t sent;
    if (to && ov_lansession_local() && plat_inc32(&sent) <= 4) lan_trace("sent to", (int)arg_x(c, 0), to, (int)n);
    ret_x(c, (uint64_t)n);
}

static void ov_sendto(Cpu *c) { socket_send(c, 1); }
static void ov_send(Cpu *c) { socket_send(c, 0); }

// Select's Switch fd_set is a 1024-bit array, not the Windows array of SOCKET handles. Poll the host slots instead.
static void ov_select(Cpu *c) {
    LAN_OR_DOWN(c);
    int n = (int)arg_x(c, 0);
    int64_t *timeout = arg_p(c, 4);
    if (n < 0 || n > 1024 || (timeout && (timeout[0] < 0 || timeout[1] < 0 || timeout[1] >= 1000000))) {
        fail(G_EINVAL);
        ret_x(c, (uint64_t)-1);
        return;
    }
    uint64_t *sets[3] = {arg_p(c, 1), arg_p(c, 2), arg_p(c, 3)};
    const int events[3] = {G_POLLIN, G_POLLOUT, G_POLLPRI};
    struct pollfd host[NSOCK];
    uint8_t ids[NSOCK];
    unsigned count = 0;
    for (int fd = 0; fd < n; fd++) {
        int flags = 0;
        for (int i = 0; i < 3; i++)
            if (sets[i] && (sets[i][fd / 64] & (UINT64_C(1) << (fd % 64)))) flags |= events[i];
        if (!flags) continue;
        Slot sl;
        if (slot_get(fd, &sl)) { ret_x(c, (uint64_t)-1); return; }
        ids[count] = (uint8_t)fd;
        host[count++] = (struct pollfd){.fd = sl.s, .events = ev_host(flags)};
    }
    int ms = -1;
    if (timeout) {
        int64_t value = timeout[0] > INT32_MAX / 1000 ? INT32_MAX : timeout[0] * 1000 + (timeout[1] + 999) / 1000;
        ms = value > INT32_MAX ? INT32_MAX : (int)value;
    }
    int away = ms ? kern_core_away() : 0;
    int ready;
    if (count) ready = host_poll(host, count, ms);
    else if (ms < 0) { fail(G_EINVAL); ready = -1; }
    else { if (ms) plat_sleep_ms((uint32_t)ms); ready = 0; }
    if (ready < 0 && count) fail(host_errno());
    kern_core_back(&away);
    if (ready < 0) { ret_x(c, (uint64_t)-1); return; }
    uint64_t output[3] = {0};
    int total = 0;
    for (unsigned j = 0; j < count; j++) {
        int in = ev_guest(host[j].revents), requested = ev_guest(host[j].events);
        if (in & G_POLLNVAL) { fail(G_EBADF); ret_x(c, (uint64_t)-1); return; }
        if (in & (G_POLLERR | G_POLLHUP)) in |= G_POLLIN | G_POLLOUT;
        for (int i = 0; i < 3; i++) {
            if (in & requested & events[i]) {
                output[i] |= UINT64_C(1) << ids[j];
                total++;
            }
        }
    }
    for (int i = 0; i < 3; i++) {
        if (!sets[i]) continue;
        memset(sets[i], 0, 128);
        sets[i][0] = output[i];
    }
    ret_x(c, (uint64_t)total);
}

// int Poll(pollfd *fds, nfds_t n, int timeout_ms): the console's pollfd is {int fd; short events, revents}
typedef struct {
    int32_t fd;
    int16_t events, revents;
} GPollFd;

static void ov_poll(Cpu *c) {
    GPollFd *g = arg_p(c, 0);
    uint64_t n = arg_x(c, 1);
    int ms = (int)arg_x(c, 2);
    struct pollfd h[NSOCK];
    LAN_OR_DOWN(c);
    if (n > NSOCK) {
        fail(G_EINVAL);
        ret_x(c, (uint64_t)-1);
        return;
    }
    int nvalid = 0;
    plat_mutex_lock(&slots_lock);
    for (uint64_t i = 0; i < n; i++) {
        int fd = g[i].fd;
        g[i].revents = 0;
        h[i].fd = HOST_BAD, h[i].events = 0, h[i].revents = 0;
        if (fd < 0) continue;   // ignored, as poll(2) does
        if (fd >= NSOCK || !slots[fd].used) {
            g[i].revents = G_POLLNVAL;
            continue;
        }
        h[i].fd = slots[fd].s, h[i].events = ev_host(g[i].events);
        nvalid++;
    }
    plat_mutex_unlock(&slots_lock);
    int invalid = 0;
    for (uint64_t i = 0; i < n; i++) invalid += g[i].revents != 0;
    int r = 0;
    if (!nvalid && !invalid && ms) {   // nothing to watch: poll(2) still sleeps its timeout
        int away = kern_core_away();
        if (ms > 0) plat_sleep_ms((uint32_t)ms);
        else rt_log("socket: Poll with no descriptors and no timeout");
        kern_core_back(&away);
    }
    if (nvalid) {
        int away = (ms && !invalid) ? kern_core_away() : 0;
        r = host_poll(h, (unsigned)n, invalid ? 0 : ms);
        kern_core_back(&away);
        if (r < 0) {
            fail(host_errno());
            ret_x(c, (uint64_t)-1);
            return;
        }
        for (uint64_t i = 0; i < n; i++)
            if (h[i].fd != HOST_BAD) g[i].revents = (int16_t)ev_guest(h[i].revents);
    }
    r = 0;
    for (uint64_t i = 0; i < n; i++) r += g[i].revents != 0;
    ret_x(c, (uint64_t)(int64_t)r);
}

// ---- eventfd: Linux's own, with the console's flags (semaphore 1, nonblocking 4)
// int EventFd(uint64_t initval, EventFdFlags flags)
static void ov_eventfd(Cpu *c) {
    LAN_OR_DOWN(c);
#ifdef _WIN32
    // ponytail: no eventfd on Windows; only gRPC (online) calls it, see the top. A loopback socket pair if Pia ever does
    fail(G_ENOSYS);
    ret_x(c, (uint64_t)-1);
#else
    uint32_t f = (uint32_t)arg_x(c, 1);
    int e = eventfd((unsigned)arg_x(c, 0), (f & B_EFD_SEMAPHORE ? EFD_SEMAPHORE : 0) | EFD_CLOEXEC);
    int nonblock = (f & B_EFD_NONBLOCK) != 0;
    if (e >= 0 && nonblock) set_nonblock(e, 1);
    int fd = e < 0 ? -1 : slot_new(e, 1, nonblock);
    if (e < 0) fail(errno);
    else if (fd < 0) close(e), fail(G_EMFILE);
    ret_x(c, (uint64_t)(int64_t)fd);
#endif
}

// int EventFdRead(int fd, uint64_t *value) / int EventFdWrite(int fd, uint64_t value)
static void ov_eventfd_read(Cpu *c) {
    Slot sl;
    LAN_OR_DOWN(c);
    int ok = !slot_get((int)arg_x(c, 0), &sl), r = -1;
#ifndef _WIN32
    if (ok && (sl.nonblock || wait_readable(sl.s, -1))) {
        r = read(sl.s, arg_p(c, 1), 8) == 8 ? 0 : -1;
        if (r < 0) fail(errno);
    }
#else
    if (ok) fail(G_ENOSYS);
#endif
    ret_x(c, (uint64_t)(int64_t)r);
}
static void ov_eventfd_write(Cpu *c) {
    Slot sl;
    LAN_OR_DOWN(c);
    int ok = !slot_get((int)arg_x(c, 0), &sl), r = -1;
#ifndef _WIN32
    uint64_t v = arg_x(c, 1);
    if (ok) {
        r = write(sl.s, &v, 8) == 8 ? 0 : -1;
        if (r < 0) fail(errno);
    }
#else
    if (ok) fail(G_ENOSYS);
#endif
    ret_x(c, (uint64_t)(int64_t)r);
}

// ---- names: Unreal can look up an address it already has. A direct-IP session needs no DNS.
typedef struct {
    uint32_t flags, family, type, protocol, length, padding;
    void *first, *second, *next;   // nn::socket::AddrInfo swaps the address and canonical-name fields
    uint8_t address[16];
} NumericAddrInfo;

static NumericAddrInfo *numeric_results;
static uint32_t numeric_used;

enum { B_EAI_FAIL = 4 };

// x0 holds the first input until the lookup completes. Writing EAI_FAIL there early makes the host read 0x4.
static int socket_addrinfo(const Cpu *c, int native_layout) {
    void **out = arg_p(c, 3);
    if (out) *out = NULL;
    if (!out || !ov_lansession_local()) return B_EAI_FAIL;
    const char *name = arg_p(c, 0), *service = arg_p(c, 1);
    const NumericAddrInfo *hints = arg_p(c, 2);
    struct sockaddr_in a = {.sin_family = AF_INET};
    if (name && (inet_pton(AF_INET, name, &a.sin_addr) != 1 || !lan_only(a.sin_addr))) return B_EAI_FAIL;
    if (service) {
        char *end;
        unsigned long port = strtoul(service, &end, 10);
        if (end == service || *end || port > UINT16_MAX) return B_EAI_FAIL;
        a.sin_port = htons((uint16_t)port);
    }
    if (hints && ((hints->family && hints->family != B_AF_INET) || (hints->type && hints->type != SOCK_DGRAM) ||
                  (hints->protocol && hints->protocol != IPPROTO_UDP))) return B_EAI_FAIL;
    int result = B_EAI_FAIL;
    plat_mutex_lock(&slots_lock);
    if (!numeric_results) numeric_results = mem_kernel_alloc(32 * sizeof *numeric_results, 8);
    if (numeric_results && numeric_used != UINT32_MAX) {
        unsigned index = (unsigned)__builtin_ctz(~numeric_used);
        numeric_used |= UINT32_C(1) << index;
        NumericAddrInfo *info = &numeric_results[index];
        *info = (NumericAddrInfo){.family = B_AF_INET, .type = SOCK_DGRAM, .protocol = IPPROTO_UDP, .length = 16};
        addr_out(&a, info->address, &info->length);
        if (native_layout) info->first = info->address;
        else info->second = info->address;
        *out = info;
        result = 0;
    }
    plat_mutex_unlock(&slots_lock);
    return result;
}

static void ov_getaddrinfo(Cpu *c) { ret_x(c, (uint64_t)socket_addrinfo(c, 0)); }
static void ov_getaddrinfo_nn(Cpu *c) { ret_x(c, (uint64_t)socket_addrinfo(c, 1)); }

static void ov_freeaddrinfo(Cpu *c) {
    uintptr_t address = (uintptr_t)arg_p(c, 0);
    if (!address || !ov_lansession_local()) return;
    plat_mutex_lock(&slots_lock);
    uintptr_t offset = address - (uintptr_t)numeric_results;
    if (numeric_results && offset < 32 * sizeof *numeric_results && offset % sizeof *numeric_results == 0)
        numeric_used &= ~(UINT32_C(1) << (offset / sizeof *numeric_results));
    plat_mutex_unlock(&slots_lock);
}

static int socket_nameinfo(const Cpu *c) {
    struct sockaddr_in a;
    if (!ov_lan() || addr_in(arg_p(c, 0), (uint32_t)arg_x(c, 1), &a) || !lan_only(a.sin_addr)) return B_EAI_FAIL;
    char *host = arg_p(c, 2), *service = arg_p(c, 4);
    uint32_t host_len = (uint32_t)arg_x(c, 3), service_len = (uint32_t)arg_x(c, 5);
    if (host && !inet_ntop(AF_INET, &a.sin_addr, host, host_len)) return B_EAI_FAIL;
    if (service) {
        int n = snprintf(service, service_len, "%u", ntohs(a.sin_port));
        if (n < 0 || (uint32_t)n >= service_len) return B_EAI_FAIL;
    }
    return 0;
}

static void ov_getnameinfo(Cpu *c) { ret_x(c, (uint64_t)socket_nameinfo(c)); }

HOST_OVERRIDE("_ZN2nn6socket8internal10InitializeEi", ov_init);
// The forms with a memory pool (Orbitals calls detail::Initialize(pool, size, alloc size, concurrency) from
// main+0x3764e48): the SDK's code opens bsd:u over IPC; the host's sockets keep their own memory
HOST_OVERRIDE("_ZN2nn6socket10InitializeEPvmmi", ov_init);
HOST_OVERRIDE("_ZN2nn6socket10InitializeERKNS0_6ConfigE", ov_init);
HOST_OVERRIDE("_ZN2nn6socket6detail10InitializeEPvmmi", ov_init);
HOST_OVERRIDE("_ZN2nn6socket6detail10InitializeERKNS0_6ConfigE", ov_init);
HOST_OVERRIDE("_ZN2nn6socket8FinalizeEv", ov_finalize);
HOST_OVERRIDE("_ZN2nn6socket13IsInitializedEv", ov_is_initialized);
HOST_OVERRIDE("_ZN2nn6socket12SetAllocatorEPNS_14MemoryResourceE", ov_nothing);
HOST_OVERRIDE("_ZN2nn6socket12GetLastErrnoEv", ov_last_errno);
HOST_OVERRIDE("_ZN2nn6socket12GetLastErrorEv", ov_last_errno);   // nn::socket::Errno: the same numbers
HOST_OVERRIDE("_ZN2nn6socket6SocketEiii", ov_socket);
HOST_OVERRIDE("_ZN2nn6socket6SocketENS0_6FamilyENS0_4TypeENS0_8ProtocolE", ov_socket);
HOST_OVERRIDE("_ZN2nn6socket5CloseEi", ov_close);
HOST_OVERRIDE("_ZN2nn6socket8ShutdownEii", ov_shutdown);
HOST_OVERRIDE("_ZN2nn6socket4BindEiPK8sockaddrj", ov_bind);
HOST_OVERRIDE("_ZN2nn6socket4BindEiPKNS0_8SockAddrEj", ov_bind);
HOST_OVERRIDE("_ZN2nn6socket7ConnectEiPK8sockaddrj", ov_connect);
HOST_OVERRIDE("_ZN2nn6socket7ConnectEiPKNS0_8SockAddrEj", ov_connect);
HOST_OVERRIDE("_ZN2nn6socket11GetSockNameEiP8sockaddrPj", ov_getsockname);
HOST_OVERRIDE("_ZN2nn6socket11GetPeerNameEiP8sockaddrPj", ov_getpeername);
HOST_OVERRIDE("_ZN2nn6socket5IoctlEijPvm", ov_ioctl);
HOST_OVERRIDE("_ZN2nn6socket5FcntlEiiz", ov_fcntl);
HOST_OVERRIDE("_ZN2nn6socket5FcntlEiNS0_12FcntlCommandEz", ov_fcntl);
HOST_OVERRIDE("_ZN2nn6socket10SetSockOptEiiiPKvj", ov_setsockopt);
HOST_OVERRIDE("_ZN2nn6socket10SetSockOptEiNS0_5LevelENS0_6OptionEPKvj", ov_setsockopt);
HOST_OVERRIDE("_ZN2nn6socket10GetSockOptEiiiPvPj", ov_getsockopt);
HOST_OVERRIDE("_ZN2nn6socket10GetSockOptEiNS0_5LevelENS0_6OptionEPvPj", ov_getsockopt);
HOST_OVERRIDE("_ZN2nn6socket8RecvFromEiPvmiP8sockaddrPj", ov_recvfrom);
HOST_OVERRIDE("_ZN2nn6socket8RecvFromEiPvmNS0_7MsgFlagEPNS0_8SockAddrEPj", ov_recvfrom);
HOST_OVERRIDE("_ZN2nn6socket4RecvEiPvmi", ov_recv);
HOST_OVERRIDE("_ZN2nn6socket4RecvEiPvmNS0_7MsgFlagE", ov_recv);
HOST_OVERRIDE("_ZN2nn6socket6SendToEiPKvmiPK8sockaddrj", ov_sendto);
HOST_OVERRIDE("_ZN2nn6socket6SendToEiPKvmNS0_7MsgFlagEPKNS0_8SockAddrEj", ov_sendto);
HOST_OVERRIDE("_ZN2nn6socket4SendEiPKvmi", ov_send);
HOST_OVERRIDE("_ZN2nn6socket4SendEiPKvmNS0_7MsgFlagE", ov_send);
HOST_OVERRIDE("_ZN2nn6socket4PollEP6pollfdmi", ov_poll);
HOST_OVERRIDE("_ZN2nn6socket4PollEPNS0_6PollFdEmi", ov_poll);
HOST_OVERRIDE("_ZN2nn6socket6SelectEiP6fd_setS2_S2_P7timeval", ov_select);
HOST_OVERRIDE("_ZN2nn6socket6SelectEiPNS0_5FdSetES2_S2_PNS0_7TimeValE", ov_select);
HOST_OVERRIDE("_ZN2nn6socket7EventFdEmNS0_12EventFdFlagsE", ov_eventfd);
HOST_OVERRIDE("_ZN2nn6socket11EventFdReadEiPm", ov_eventfd_read);
HOST_OVERRIDE("_ZN2nn6socket12EventFdWriteEim", ov_eventfd_write);
HOST_OVERRIDE("_ZN2nn6socket11GetAddrInfoEPKcS2_PK8addrinfoPPS3_", ov_getaddrinfo);
HOST_OVERRIDE("_ZN2nn6socket11GetAddrInfoEPKcS2_PKNS0_8AddrInfoEPPS3_", ov_getaddrinfo_nn);
HOST_OVERRIDE("_ZN2nn6socket12FreeAddrInfoEP8addrinfo", ov_freeaddrinfo);
HOST_OVERRIDE("_ZN2nn6socket12FreeAddrInfoEPNS0_8AddrInfoE", ov_freeaddrinfo);
HOST_OVERRIDE("_ZN2nn6socket11GetNameInfoEPK8sockaddrjPcjS4_ji", ov_getnameinfo);
