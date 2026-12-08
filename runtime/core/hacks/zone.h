// Testing: a zone of the game loaded straight away (zone.c).
#pragma once
#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

int zone_request(const char *name);   // any thread: the checkpoint "Area - Name" to load; 0 for an empty or long name
void zone_poll(Cpu *c);               // the game's input poll (sdk/ov/ov_input.c): loads a requested zone on the game thread

#ifdef __cplusplus
}
#endif
