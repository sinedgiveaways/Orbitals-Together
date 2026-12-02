/* Test harness for runtime/webplay.c on Linux (tests/test_webplay_linux.py): the runtime's helpers as thin stand-ins, a synthetic
   1920x1080 picture standing for the Vulkan present thread's capture, a 440 Hz tone for the game's audio. The real webplay.c is linked. */
/* Linux test harness for runtime/webplay.c: the runtime's helpers as thin stand-ins, a synthetic picture and sound. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <math.h>
#include "rt.h"
#include "webplay.h"

char g_exedir[1024], g_exename[256]="harness", g_datadir[1024];
int g_pad2_connected, g_pad1_connected, g_verbose=1;
PadState g_pad, g_pad2;
void logf_(int lvl, const char* f, ...){ (void)lvl; va_list a; va_start(a,f); vprintf(f,a); va_end(a); fflush(stdout); }
void fatal(const char* f, ...){ va_list a; va_start(a,f); vfprintf(stderr,f,a); va_end(a); exit(2); }
u64 plat_ns(void){ static LARGE_INTEGER fq; LARGE_INTEGER c; if(!fq.QuadPart) QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&c); return (u64)((double)c.QuadPart*1e9/(double)fq.QuadPart); }
void plat_sleep_ns(i64 ns){ Sleep((DWORD)(ns/1000000)); }
void pm_init(PMutex* m){ InitializeSRWLock(&m->l); }
void pm_lock(PMutex* m){ AcquireSRWLockExclusive(&m->l); }
void pm_unlock(PMutex* m){ ReleaseSRWLockExclusive(&m->l); }
void pc_init(PCond* c){ InitializeConditionVariable(&c->c); }
void pc_signal(PCond* c){ WakeConditionVariable(&c->c); }
int pc_wait(PCond* c, PMutex* m, i64 ns){ return !SleepConditionVariableSRW(&c->c,&m->l,(DWORD)(ns/1000000),0); }
typedef struct { PThreadFn fn; void* arg; } TA;
static unsigned __stdcall tstart(void* p){ TA a=*(TA*)p; free(p); a.fn(a.arg); return 0; }
int plat_thread(PThreadFn fn, void* arg, size_t stack){ (void)stack; TA* a=malloc(sizeof *a); a->fn=fn; a->arg=arg; uintptr_t h=_beginthreadex(NULL,0,tstart,a,0,NULL); if(!h) return -1; CloseHandle((HANDLE)h); return 0; }
#define pthread_t HANDLE
#define pthread_create(t,attr,fn,arg) (*(t)=(HANDLE)_beginthreadex(NULL,0,(unsigned (__stdcall*)(void*))(fn),(arg),0,NULL))
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* what the window backend does with a notice or a copy */
void backend_notice(const char* t, int s){ printf("NOTICE(%ds): %s\n",s,t); fflush(stdout); }
void backend_copy_text(const char* t){ printf("CLIPBOARD: %s\n",t); fflush(stdout); }

/* the Vulkan present thread's capture: a 1920x1080 BGRA frame, a gradient and a white square that moves with the frame number */
static int g_frame;
int vkp_capture_next(uint32_t** px, int* w, int* h, int* bgr, uint32_t timeout_ms){
  (void)timeout_ms; plat_sleep_ns(8000000);
  int W=1920,H=1080; uint8_t* p=malloc((size_t)W*H*4); if(!p) return -1;
  int f=g_frame++; int sx=(f*20)%1700, sy=400;
  for(int y=0;y<H;y++) for(int x=0;x<W;x++){
    uint8_t* d=p+((size_t)y*W+x)*4;
    d[2]=(uint8_t)(x*255/W); d[1]=(uint8_t)(y*255/H); d[0]=40; d[3]=255;           /* B G R A */
    if(x>=sx && x<sx+200 && y>=sy && y<sy+200) d[0]=d[1]=d[2]=255;
  }
  *px=(uint32_t*)p; *w=W; *h=H; *bgr=1; return 0;
}
void vkp_info(int* w, int* h, int* mode, int* fmt){ *w=1920; *h=1080; *mode=0; *fmt=44; }

/* the game's audio at 48 kHz: the samples due by the clock (Sleep lasts about 15 ms on Windows, so a fixed count per Sleep would
   feed a third of the rate) */
static unsigned __stdcall audio_thread(void* a){ (void)a; double ph=0; u64 t0=plat_ns(), sent=0;
  for(;;){ u64 due=(plat_ns()-t0)*48/1000000;
    while(sent+240<=due){ float buf[240*2]; for(int i=0;i<240;i++){ float v=0.3f*sinf((float)ph); ph+=2*M_PI*440/48000; buf[i*2]=v; buf[i*2+1]=v; }
      if(webplay_audio_wanted()) webplay_push_audio(buf,240,2,48000); sent+=240; }
    Sleep(2); }
  return 0; }

int main(int argc, char** argv){
  snprintf(g_exedir,sizeof g_exedir,"%s",getenv("WEBPLAY_TEST_EXE")? getenv("WEBPLAY_TEST_EXE") : ".\\exe\\");   /* the folder with the fake cloudflared / libsteam_api.so, ending with a slash */
  int secs=argc>1? atoi(argv[1]) : 12;
  pthread_t t; pthread_create(&t,NULL,audio_thread,NULL);
  if(argc>2 && !strcmp(argv[2],"taken")) g_pad2_connected=1;
  webplay_start();
  if(argc>2 && !strcmp(argv[2],"restart")){ plat_sleep_ns(3000000000ull); webplay_stop(); plat_sleep_ns(500000000ull); printf("RESTART\n"); webplay_start(); }
  u64 start=plat_ns(), last=0; int seen=0;
  while(plat_ns()-start<(u64)secs*1000000000ull){
    PadState p; int on=webplay_pad(&p);
    u64 now=plat_ns();
    if(on && now-last>300000000ull){ last=now; printf("PAD: buttons=%llx lx=%d ly=%d rx=%d ry=%d\n",(unsigned long long)p.buttons,p.lx,p.ly,p.rx,p.ry); seen=1; }
    plat_sleep_ns(20000000);
  }
  printf("state=%d seen_pad=%d\n",webplay_state(),seen);
  webplay_stop();
  plat_sleep_ns(300000000);
  printf("after stop state=%d\n",webplay_state());
  return 0;
}
