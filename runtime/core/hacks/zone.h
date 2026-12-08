// Testing: a zone of the game loaded straight away (zone.c).
#pragma once
#include "cpu.h"

#ifdef __cplusplus
extern "C" {
#endif

int zone_request(const char *name);   // any thread: the checkpoint "Area - Name" to load; 0 for an empty or long name
extern volatile int32_t zone_hot;     // a zone waits (cpu/hostfn.c tests it at each host call)
void zone_hostcall(Cpu *c, const char *fn);
void zone_present(void);   // the game's present: watches for the game after a chapter was chosen in the menus   // hostfn_entry while zone_hot: loads it from the GameThread's next polling call

#ifdef __cplusplus
}
#endif
