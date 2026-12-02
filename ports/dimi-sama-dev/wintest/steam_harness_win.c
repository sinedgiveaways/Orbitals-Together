#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include "rt.h"
#include "steam_rpt.h"
#include "webplay.h"
char g_exedir[1024], g_exename[256]="harness", g_datadir[1024];
int g_pad2_connected, g_pad1_connected, g_verbose=1; PadState g_pad, g_pad2;
void logf_(int l, const char* f, ...){ (void)l; va_list a; va_start(a,f); vprintf(f,a); va_end(a); fflush(stdout); }
void fatal(const char* f, ...){ va_list a; va_start(a,f); vfprintf(stderr,f,a); va_end(a); exit(2); }
u64 plat_ns(void){ static LARGE_INTEGER fq; LARGE_INTEGER c; if(!fq.QuadPart) QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&c); return (u64)((double)c.QuadPart*1e9/(double)fq.QuadPart); }
void plat_sleep_ns(i64 ns){ Sleep((DWORD)(ns/1000000)); }
typedef struct { PThreadFn fn; void* arg; } TA;
static unsigned __stdcall tstart(void* p){ TA a=*(TA*)p; free(p); a.fn(a.arg); return 0; }
int plat_thread(PThreadFn fn, void* arg, size_t s){ (void)s; TA* a=malloc(sizeof *a); a->fn=fn; a->arg=arg; uintptr_t h=_beginthreadex(NULL,0,tstart,a,0,NULL); if(!h) return -1; CloseHandle((HANDLE)h); return 0; }
void backend_notice(const char* t, int s){ printf("NOTICE(%ds): %s\n",s,t); fflush(stdout); }
void backend_copy_text(const char* t){ printf("CLIPBOARD: %s\n",t); fflush(stdout); }
/* webplay is not built in here: its fallback branch is the one linked */
int main(int argc, char** argv){
  snprintf(g_exedir,sizeof g_exedir,"%s",getenv("WEBPLAY_TEST_EXE")? getenv("WEBPLAY_TEST_EXE") : ".\\exe\\");   /* the folder with the fake cloudflared / libsteam_api.so, ending with a slash */
  steam_rpt_ini("steam_appid", argc>1? argv[1] : "1118310");
  steam_rpt_start();
  printf("state=%d reason=[%s]\n",steam_rpt_state(),steam_rpt_reason());
  printf("env after start: SteamAppId=%s hint(SDL2 name)=%s hint(SDL3 name)=%s\n",getenv("SteamAppId"),getenv("SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD"),getenv("SDL_JOYSTICK_ALLOW_STEAM_VIRTUAL_GAMEPAD"));
  if(steam_rpt_state()!=STEAM_RPT_READY) return 0;
  u64 t0=plat_ns(); int did_mp=0, did_link=0, did_f9=0, did_direct=0; u64 lastkeys=~0ull; int lastg=-1;
  while(plat_ns()-t0<10000000000ull){
    double t=(plat_ns()-t0)/1e9;
    if(t>0.5 && !did_mp){ did_mp=1; printf("multiplayer(2,1) -> %d\n",steam_rpt_multiplayer(2,1)); printf("multiplayer(2,1) again at once -> %d\n",steam_rpt_multiplayer(2,1)); printf("multiplayer(2,2) -> %d\n",steam_rpt_multiplayer(2,2)); }
    if(t>1.5 && !did_f9){ did_f9=1; steam_rpt_hotkey(0,0); }
    if(t>4.5 && !did_link){ did_link=1; steam_rpt_hotkey(1,0); }
    /* gamepads, asked every 100 ms like the backends' scans: 10 is the host's twin of direct pad 11, 20 the host's only pad (Steam Input
       alone, no direct one), 12 appears at 4.2 s while the guest is connected, 11 is an ordinary pad */
    { static int last10=-9, last20=-9, last12=-9, last11=-9; unsigned ids[4]; int n=0; ids[n++]=10; ids[n++]=11; ids[n++]=20; if(t>4.2) ids[n++]=12; steam_rpt_pads_begin(ids,n);
      int c10=steam_rpt_pad_class(10,0x28DE,0x11FF,1); if(c10!=last10){ last10=c10; printf("t=%.1f twin 10 (direct pad present) -> %d  (0 skip, 1 use, 2 guest)\n",t,c10); }
      int c11=steam_rpt_pad_class(11,0x045E,0x028E,1); if(c11!=last11){ last11=c11; printf("t=%.1f ordinary pad 11 -> %d\n",t,c11); }
      if(t>4.2){ int c12=steam_rpt_pad_class(12,0x28DE,0x11FF,1); if(c12!=last12){ last12=c12; printf("t=%.1f new virtual pad 12 with a guest connected -> %d, is_guest=%d\n",t,c12,steam_rpt_pad_is_guest(12)); } }
      static int tab20; if(!tab20){ tab20=1; } }
    { static int last20=-9; unsigned ids[1]={20}; (void)ids; int c20=steam_rpt_pad_class(20,0x28DE,0x11FF,0); if(c20!=last20){ last20=c20; printf("t=%.1f lone virtual pad 20 (no direct pad) -> %d\n",t,c20); } }
    u64 k=steam_rpt_guest_keys(); int g=steam_rpt_guests();
    if(k!=lastkeys || g!=lastg){ lastkeys=k; lastg=g; printf("t=%.1f guests=%d guest_keyboard=%d keys=%llx\n",t,g,steam_rpt_guest_keyboard(),(unsigned long long)k); }
    plat_sleep_ns(20000000);
  }
  return 0;
}
