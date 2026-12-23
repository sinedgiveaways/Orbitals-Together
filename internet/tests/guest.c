// Use the actual runtime socket overrides, with only the CPU/OS logging helpers stubbed.
#include "../../runtime/sdk/ov/ov_socket.c"
#include <assert.h>
int ov_lan_find_address(uint8_t ip[4], uint8_t mask[4], const uint8_t *peer, int session) {
    (void)ip;
    (void)mask;
    (void)peer;
    (void)session;
    return -1;
}
int ov_landisco_answer(intptr_t sock, const uint8_t *d, size_t n, const void *a) {
    (void)sock;
    (void)d;
    (void)n;
    (void)a;
    return 0;
}
static int call(void (*f)(Cpu *), uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t g) {
    Cpu x = {{a, b, c, d, e, g}};
    f(&x);
    return (int)x.x[0];
}
#define P(x) ((uint64_t)(uintptr_t)(x))
static void addr(uint8_t *out, const uint8_t *ip, uint16_t port) {
    memset(out, 0, 16);
    out[0] = 16;
    out[1] = 2;
    port = htons(port);
    memcpy(out + 2, &port, 2);
    memcpy(out + 4, ip, 4);
}
static int wait_fd(int fd) {
    GPollFd r = {.fd = fd, .events = G_POLLIN};
    int n = call(ov_poll, P(&r), 1, 5000, 0, 0, 0);
    return n == 1 && (r.revents & G_POLLIN);
}
int main(void) {
    assert(ov_lansession_start());
    assert(ov_lansession_internet());
    int host = ov_lansession_hosting();
    const uint8_t *local = ov_lansession_local(), *peer = ov_lansession_peer();
    assert(call(ov_init, 0, 0, 0, 0, 0, 0) == 0);
    int fd = call(ov_socket, 2, 2, 17, 0, 0, 0);
    assert(fd >= 0);
    uint8_t a[16], b[16], payload[65507], received[65507];
    uint32_t len = 16;
    addr(a, local, host ? 7777 : 0);
    assert(call(ov_bind, fd, P(a), 16, 0, 0, 0) == 0);
    assert(call(ov_getsockname, fd, P(b), P(&len), 0, 0, 0) == 0);
    assert(!memcmp(b + 4, local, 4));
    assert(b[2] || b[3]);
    if (host) assert(b[2] == 0x1e && b[3] == 0x61);
    if (!host) {
        const uint8_t invalid[4] = {8, 8, 8, 8}, wrongPeer[4] = {10, 77, 0, 9};
        addr(a, invalid, 7777);
        assert(call(ov_sendto, fd, P(payload), 1, 0, P(a), 16) == -1);
        addr(a, wrongPeer, 7777);
        assert(call(ov_sendto, fd, P(payload), 1, 0, P(a), 16) == -1);
        addr(a, peer, 7777);
        assert(call(ov_connect, fd, P(a), 16, 0, 0, 0) == 0);
        len = 16;
        assert(call(ov_getpeername, fd, P(b), P(&len), 0, 0, 0) == 0);
        assert(!memcmp(a, b, 16));
    }
    const size_t edge[] = {0, 1, 16, 128, 512, 1024, 1200, 1400, 4096, 16384, OI_MAX_PAYLOAD};
    for (int i = 0; i < 267; i++) {
        size_t n = i < 256 ? (size_t)(i * 137 % 1400) + 1 : edge[i - 256];
        for (size_t j = 0; j < n; j++)
            payload[j] = (uint8_t)(i * 17 + j);
        if (!host) {
            assert(call(ov_send, fd, P(payload), n, 0, 0, 0) == (int)n);
        }
        if (i % 2 == 0)
            assert(wait_fd(fd));
        else {
            uint64_t set[16] = {0};
            set[fd / 64] = UINT64_C(1) << (fd % 64);
            int64_t timeout[2] = {5, 0};
            assert(call(ov_select, fd + 1, P(set), 0, 0, P(timeout), 0) == 1);
            assert(set[fd / 64] & (UINT64_C(1) << (fd % 64)));
        }
        uint32_t count = 0;
        assert(call(ov_ioctl, fd, 0x4004667f, P(&count), 4, 0, 0) == 0);
        assert(count == n);
        len = 16;
        assert(call(ov_recvfrom, fd, P(received), sizeof received, B_MSG_PEEK, P(b), P(&len)) == (int)n);
        assert(!memcmp(received, payload, n));
        len = 16;
        assert(call(ov_recvfrom, fd, P(received), sizeof received, 0, P(b), P(&len)) == (int)n);
        assert(!memcmp(received, payload, n));
        assert(!memcmp(b + 4, peer, 4));
        if (host) {
            assert(call(ov_sendto, fd, P(received), n, 0, P(b), 16) == (int)n);
        }
    }
    printf("GUEST_RUNTIME_PASS %s 267 datagrams, virtual sockaddr, poll/select, FIONREAD, peek, connect\n",
           host ? "host" : "guest");
    fflush(stdout);
    if (host) usleep(300000);
    assert(call(ov_close, fd, 0, 0, 0, 0, 0) == 0);
    return 0;
}
