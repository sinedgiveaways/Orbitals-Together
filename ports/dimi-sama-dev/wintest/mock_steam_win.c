/* A stand-in for libsteam_api.so: the 20 functions steam_flat.h binds, with a scripted guest (session 7, a keyboard) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>
#define EXPORT __declspec(dllexport)
#include "steam_flat.h"
static double now(void){ static LARGE_INTEGER fq; LARGE_INTEGER c; if(!fq.QuadPart) QueryPerformanceFrequency(&fq); QueryPerformanceCounter(&c); return (double)c.QuadPart/(double)fq.QuadPart; }
static double t0; static int sent_conn, sent_disc, link_pending, sent_link, key_phase;
static SteamSessionEvent ev7={7}; static SteamGuestInvite inv;
static void note(const char* s){ FILE* f=fopen("mock_steam.log","a"); if(f){ fprintf(f,"%s\n",s); fclose(f);} }
EXPORT int SteamInternal_SteamAPI_Init(const char* i, SteamErrMsg* e){ (void)i;(void)e; t0=now(); char b[200]; snprintf(b,sizeof b,"init SteamAppId=%s SteamGameId=%s hint1=%s hint2=%s",(getenv("SteamAppId")? getenv("SteamAppId") : "-"),(getenv("SteamGameId")? getenv("SteamGameId") : "-"),"-","-"); note(b); return 0; }
EXPORT void SteamAPI_Shutdown(void){}
EXPORT SteamPipe SteamAPI_GetHSteamPipe(void){ return 1; }
EXPORT void SteamAPI_ManualDispatch_Init(void){}
EXPORT void SteamAPI_ManualDispatch_RunFrame(SteamPipe p){ (void)p; }
EXPORT bool SteamAPI_ManualDispatch_GetNextCallback(SteamPipe p, SteamCallbackMsg* m){ (void)p; double t=now()-t0;
  memset(m,0,sizeof *m);
  if(!sent_conn && t>3.0){ sent_conn=1; m->id=STEAM_CB_SESSION_CONNECTED; m->param=(uint8_t*)&ev7; m->size=sizeof ev7; return true; }
  if(link_pending && !sent_link){ sent_link=1; snprintf(inv.url,sizeof inv.url,"https://s.team/rp/mock-guest-link"); m->id=STEAM_CB_GUEST_INVITE; m->param=(uint8_t*)&inv; m->size=sizeof inv; return true; }
  if(!sent_disc && t>8.0){ sent_disc=1; m->id=STEAM_CB_SESSION_DISCONNECTED; m->param=(uint8_t*)&ev7; m->size=sizeof ev7; return true; }
  return false; }
EXPORT void SteamAPI_ManualDispatch_FreeLastCallback(SteamPipe p){ (void)p; }
EXPORT void* SteamAPI_SteamFriends_v018(void){ return (void*)1; }
EXPORT const char* SteamAPI_ISteamFriends_GetFriendPersonaName(void* f, SteamId id){ (void)f;(void)id; return "MockFriend"; }
EXPORT void* SteamAPI_SteamRemotePlay_v004(void){ return (void*)2; }
EXPORT uint32_t SteamAPI_ISteamRemotePlay_GetSessionCount(void* rp){ (void)rp; double t=now()-t0; return (t>3.0 && t<8.0)? 1 : 0; }
EXPORT SteamSession SteamAPI_ISteamRemotePlay_GetSessionID(void* rp, int i){ (void)rp;(void)i; return 7; }
EXPORT SteamId SteamAPI_ISteamRemotePlay_GetSessionSteamID(void* rp, SteamSession s){ (void)rp;(void)s; return 1234; }
EXPORT const char* SteamAPI_ISteamRemotePlay_GetSessionClientName(void* rp, SteamSession s){ (void)rp;(void)s; return "MockDeck"; }
EXPORT bool SteamAPI_ISteamRemotePlay_ShowRemotePlayTogetherUI(void* rp){ (void)rp; note("overlay opened"); return true; }
EXPORT bool SteamAPI_ISteamRemotePlay_BSendRemotePlayTogetherInvite(void* rp, SteamId id){ (void)rp; char b[80]; snprintf(b,sizeof b,"link requested for friend %llu",(unsigned long long)id); note(b); link_pending=1; return true; }
EXPORT bool SteamAPI_ISteamRemotePlay_BEnableRemotePlayTogetherDirectInput(void* rp){ (void)rp; return true; }
EXPORT void SteamAPI_ISteamRemotePlay_DisableRemotePlayTogetherDirectInput(void* rp){ (void)rp; }
/* the guest holds D (usb 7, bit 42) from 2.0 s to 3.0 s, then W (26, bit 41) from 3.5 s, then lets go of everything; and presses Esc (41) once */
EXPORT uint32_t SteamAPI_ISteamRemotePlay_GetInput(void* rp, SteamRemoteInput* e, uint32_t max){ (void)rp; double t=now()-t0; uint32_t n=0; (void)max;
  #define KEY(ph,down,sc) if(key_phase==(ph)){ e[n].session=7; e[n].type=(down)?STEAM_RP_KEY_DOWN:STEAM_RP_KEY_UP; e[n].key.scancode=(sc); n++; key_phase++; return n; }
  if(t>4.0){ KEY(0,1,7) KEY(1,1,41) }
  if(t>5.0){ KEY(2,0,7) KEY(3,0,41) }
  if(t>5.5){ KEY(4,1,26) }
  if(t>7.0){ KEY(5,0,26) }
  return n; }
EXPORT void SteamAPI_ISteamRemotePlay_SetMouseVisibility(void* rp, SteamSession s, bool v){ (void)rp;(void)s;(void)v; note("mouse hidden for the guest"); }
