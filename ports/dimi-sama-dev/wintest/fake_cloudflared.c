/* stand-in for cloudflared.exe: prints the quick tunnel line like the real one, then stays up until killed */
#include <stdio.h>
#include <windows.h>
int main(void){ printf("2026-12-02 INF Requesting new quick Tunnel on trycloudflare.com...\n"); printf("2026-12-02 INF |  https://fake-test-words.trycloudflare.com  |\n"); fflush(stdout); Sleep(600000); return 0; }
