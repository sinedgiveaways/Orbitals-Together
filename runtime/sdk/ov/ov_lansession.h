// The session launched by the Windows launcher's LAN page. The settings only live in the child process.
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OV_LAN_PORT 7777
#define OV_LAN_COMMAND "UECommandLine.txt"
#define OV_LAN_ENGINE "Orbitals/Saved/Config/Switch2/Engine.ini"

enum { OV_LAN_READY, OV_LAN_BAD_ADDRESS, OV_LAN_NO_INTERFACE };
// Request is "host" or a private IPv4 address. Returns a result above and formats the local address on success.
int ov_lansession_candidate(const char *request, char local[16]);
int ov_lansession_start(void);   // after opening the game log; false if an explicit session cannot start
const uint8_t *ov_lansession_local(void);   // NULL outside a LAN session
const uint8_t *ov_lansession_mask(void);
int ov_lansession_internet(void);
const uint8_t *ov_lansession_peer(void);
int ov_lansession_bridge(uint16_t *port, uint8_t token[16]);
int ov_lansession_hosting(void);   // 1 in a LAN session this PC hosts
int ov_lansession_accept(const uint8_t address[4]);
int ov_lan_private(uint32_t address);   // network address as a host-order number
int ov_lan_find_address(uint8_t ip[4], uint8_t mask[4], const uint8_t *peer, int session);

// Build the two read-only RomFS overlays for the active session, preserving the original text.
char *ov_lansession_file(const char *name, const uint8_t *original, size_t size);

#ifdef __cplusplus
}
#endif
