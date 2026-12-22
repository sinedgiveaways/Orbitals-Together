// Starting a LAN session asks Unreal to listen on the front end or browse directly to the host. The menu route
// after this bootstrap and the commands accepted by this build are documented by Liftoff v0.2.0 (see research.md).
#include "ov_lansession.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"

typedef struct {
    int active, host;
    uint8_t local[4], mask[4], peer[4];
} LanSession;

static LanSession session;

int ov_lan_private(uint32_t address) {
    return (address >> 24) == 10 || (address >> 20) == 0xac1 || (address >> 16) == 0xc0a8 ||
           (address >> 16) == 0xa9fe;
}

static uint32_t ipv4_value(const uint8_t ip[4]) {
    return (uint32_t)ip[0] << 24 | (uint32_t)ip[1] << 16 | (uint32_t)ip[2] << 8 | ip[3];
}

static int parse_private_ipv4(const char *text, uint8_t ip[4]) {
    while (*text == ' ' || *text == '\t') text++;
    size_t len = strspn(text, "0123456789.");
    if (strspn(text + len, " \t") != strlen(text + len) || len > 15) return 0;
    unsigned fields[4];
    int end = 0;
    if (sscanf(text, "%3u.%3u.%3u.%3u%n", &fields[0], &fields[1], &fields[2], &fields[3], &end) != 4 ||
        (size_t)end != len) return 0;
    for (int i = 0; i < 4; i++) {
        if (fields[i] > 255) return 0;
        ip[i] = (uint8_t)fields[i];
    }
    return ov_lan_private(ipv4_value(ip));
}

static void ipv4_text(const uint8_t ip[4], char out[16]) {
    snprintf(out, 16, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
}

static int select_session(const char *request, LanSession *out) {
    out->host = !strcmp(request, "host");
    if (!out->host && !parse_private_ipv4(request, out->peer)) return OV_LAN_BAD_ADDRESS;
#ifndef _WIN32
    return OV_LAN_NO_INTERFACE;
#else
    if (ov_lan_find_address(out->local, out->mask, out->host ? NULL : out->peer, 1)) return OV_LAN_NO_INTERFACE;
    if (!out->host) {
        uint32_t host_bits = ~ipv4_value(out->mask);
        uint32_t address = ipv4_value(out->peer) & host_bits;
        if (host_bits > 1 && (!address || address == host_bits)) return OV_LAN_BAD_ADDRESS;
    }
    return OV_LAN_READY;
#endif
}

int ov_lansession_candidate(const char *request, char local[16]) {
    LanSession candidate = {0};
    int result = select_session(request, &candidate);
    if (result == OV_LAN_READY) ipv4_text(candidate.local, local);
    return result;
}

int ov_lansession_start(void) {
    const char *request = getenv("ORBITALS_LAN_SESSION");
    if (!request || !*request) return 1;
    int result = select_session(request, &session);
    if (result != OV_LAN_READY) {
        rt_log("lan: %s", result == OV_LAN_BAD_ADDRESS ? "invalid private IPv4 address" : "no matching local network interface");
        return 0;
    }
    session.active = 1;
    char local[16], peer[16];
    ipv4_text(session.local, local);
    ipv4_text(session.peer, peer);
    if (session.host) rt_log("lan: hosting on %s, UDP %d", local, OV_LAN_PORT);
    else rt_log("lan: joining %s:%d from %s", peer, OV_LAN_PORT, local);
    return 1;
}

const uint8_t *ov_lansession_local(void) { return session.active ? session.local : NULL; }
const uint8_t *ov_lansession_mask(void) { return session.mask; }
int ov_lansession_hosting(void) { return session.active && session.host; }

int ov_lansession_accept(const uint8_t address[4]) {
    if (!session.active) return 1;
    if (!session.host) return !memcmp(session.peer, address, 4) || !memcmp(session.local, address, 4);
    uint32_t ip = ipv4_value(address), mask = ipv4_value(session.mask);
    return ov_lan_private(ip) && (ip & mask) == (ipv4_value(session.local) & mask);
}

char *ov_lansession_file(const char *name, const uint8_t *original, size_t size) {
    const char *old = original ? (const char *)original : "";
    if (size >= 3 && !memcmp(old, "\xef\xbb\xbf", 3)) old += 3, size -= 3;
    // Both files contain small UTF-8 settings. Limit the allocation and the size passed to snprintf's precision.
    if (size > 64 * 1024 || memchr(old, '\0', size)) return NULL;
    char local[16], peer[16], endpoint[24];
    ipv4_text(session.local, local);
    ipv4_text(session.peer, peer);
    snprintf(endpoint, sizeof endpoint, "%s:%d", peer, OV_LAN_PORT);

    size_t capacity = size + 1536;
    char *text = malloc(capacity);
    if (!text) return NULL;
    int length;
    if (!strcmp(name, OV_LAN_COMMAND)) {
        while (size && (old[size - 1] == '\r' || old[size - 1] == '\n')) size--;
        const char *url = session.host ? "/Game/Orbitals/Maps/MainMenu/P_FrontEnd?listen?bIsLanMatch=1" : endpoint;
        length = snprintf(text, capacity, "%s %.*s -port=%d -MULTIHOME=%s\n", url, (int)size, old, OV_LAN_PORT, local);
    } else {
        static const char driver_definitions[] =
            "!NetDriverDefinitions=ClearArray\n"
            "+NetDriverDefinitions=(DefName=\"GameNetDriver\",DriverClassName=\"/Script/OnlineSubsystemUtils.IpNetDriver\","
            "DriverClassNameFallback=\"/Script/OnlineSubsystemUtils.IpNetDriver\")\n"
            "+NetDriverDefinitions=(DefName=\"BeaconNetDriver\",DriverClassName=\"/Script/OnlineSubsystemUtils.IpNetDriver\","
            "DriverClassNameFallback=\"/Script/OnlineSubsystemUtils.IpNetDriver\")\n";
        length = snprintf(text, capacity,
                          "%.*s\n"
                          "[/Script/Engine.Engine]\n%s[/Script/Engine.GameEngine]\n%s"
                          "[/Script/OnlineSubsystemUtils.IpNetDriver]\n"
                          "NetConnectionClassName=/Script/OnlineSubsystemUtils.IpConnection\nMaxPortCountToTry=0\n"
                          "[SystemSettings]\nnet.IpNetDriverUseReceiveThread=0\n"
                          "[/Script/EngineSettings.GameMapsSettings]\n%sLocalMapOptions=%s\n",
                          (int)size, old, driver_definitions, driver_definitions,
                          session.host ? "" : "GameDefaultMap=\n", session.host ? "?listen?bIsLanMatch=1" : endpoint);
    }
    if (length >= 0 && (size_t)length < capacity) return text;
    free(text);
    return NULL;
}
