#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
// Loopback-only framing between a game socket and its private, paired sidecar.
// Ports are network-order byte pairs, token is per local process (not sent to the peer).
#define OI_HEADER 25
#define OI_MAX_PAYLOAD (65507 - OI_HEADER)
#define OI_REGISTER 1
#define OI_CLOSE 2
#define OI_DATA 3
static inline void oi_header(uint8_t *b, const uint8_t token[16], uint8_t type, uint16_t src, uint16_t dst) {
    memcpy(b, "OTI1", 4);
    memcpy(b + 4, token, 16);
    b[20] = type;
    memcpy(b + 21, &src, 2);
    memcpy(b + 23, &dst, 2);
}
static inline int oi_decode(const uint8_t *b, size_t n, const uint8_t token[16], uint8_t type, uint16_t *src,
                            uint16_t *dst) {
    if (n < OI_HEADER || n > 65507 || memcmp(b, "OTI1", 4) || memcmp(b + 4, token, 16) || b[20] != type) return 0;
    memcpy(src, b + 21, 2);
    memcpy(dst, b + 23, 2);
    return *src != 0;
}
