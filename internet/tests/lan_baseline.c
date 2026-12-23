#include "../../runtime/sdk/ov/ov_lansession.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int ov_lan_find_address(uint8_t local[4], uint8_t mask[4], const uint8_t *peer, int session) {
    (void)session;
    const uint8_t a[] = {192, 168, 7, 5}, m[] = {255, 255, 255, 0};
    if (peer && memcmp(peer, a, 3)) return -1;
    memcpy(local, a, 4);
    memcpy(mask, m, 4);
    return 0;
}
int main(void) {
    char text[16];
    assert(ov_lansession_candidate("host", text) == OV_LAN_READY);
    assert(!strcmp(text, "192.168.7.5"));
    assert(ov_lansession_candidate("192.168.7.9", text) == OV_LAN_READY);
    assert(ov_lansession_candidate("8.8.8.8", text) == OV_LAN_BAD_ADDRESS);
    assert(ov_lansession_candidate("192.168.8.9", text) == OV_LAN_NO_INTERFACE);
    assert(ov_lansession_candidate("100.64.1.2", text) == OV_LAN_BAD_ADDRESS);
    assert(ov_lansession_candidate("192.168.7.255", text) == OV_LAN_BAD_ADDRESS);
    assert(ov_lansession_start());
    assert(ov_lansession_local());
    const uint8_t foreign[] = {192, 168, 8, 2};
    assert(!ov_lansession_accept(foreign));
    char *cmd = ov_lansession_file(OV_LAN_COMMAND, (const uint8_t *)"-test", 5);
    char *ini = ov_lansession_file(OV_LAN_ENGINE, (const uint8_t *)"[Base]\nA=1\n", 11);
    assert(cmd && ini);
    puts(cmd);
    puts(ini);
    free(cmd);
    free(ini);
    return 0;
}
