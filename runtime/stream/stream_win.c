// Online play in a browser (stream.h), Windows: an HTTP + WebSocket server on 127.0.0.1, published through a
// Cloudflare quick tunnel (cloudflared, https://<random>.trycloudflare.com: the random address is the room's secret),
// the game's picture as VP8 (libvpx) and its sound as Opus, both decoded by the browser's WebCodecs, and the browser's
// gamepad, keyboard or touch controls as player 2 (input_remote_pad).
//
// Adapted from MTF Recomp's runtime/stream_host.c (https://github.com/rafael-fj/mtf-recompiled @ b5ff778, MIT,
// Copyright (c) 2026 Kayo Chiaradia and the MTF Recomp contributors): the WebSocket handshake (SHA-1, Base64), the
// frame format, the browser page and its input packet, the VP8 and Opus settings and the cloudflared start-up. Kept
// here: Cloudflare only (the owner's choice, 27/11/2026: no Local Host, no WebRTC), one browser (the game has 2 players), and the conversion and encoding on a thread of their own instead of the
// present thread (AGENTS.md: nothing serial that can run elsewhere). VP8 only until 22/12/2026; since then H.264 from the
// GPU's own encoder (h264_mf_win.c) when the browser decodes it and the PC has one (ORBITALS_STREAM_CODEC=vp8 keeps VP8),
// VP8 otherwise and after any encoder error.
//
// cloudflared is not shipped: the first start downloads Cloudflare's release pinned below (Apache-2.0) next to the
// executable and checks its SHA-256; one already there is used as it is.
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <windns.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <opus/opus.h>
#include <vpx/vp8cx.h>
#include <vpx/vpx_encoder.h>

#include "cfg.h"
#include "h264_mf_win.h"
#include "host.h"
#include "input.h"
#include "ov_lansession.h"
#include "platform/platform.h"
#include "stream/stream.h"
#include "ui/menu/menu.h"
#include "ui_text.h"

// cloudflared 2026.11.2 (GitHub release of 23/11/2026), its sha256 from the release's asset digest
#define CF_URL "https://github.com/cloudflare/cloudflared/releases/download/2026.11.2/cloudflared-windows-amd64.exe"
#define CF_SHA256 "555b46c85582461d189cac30d14ad05480d612613801be9f110b8ce08c5b2113"

// ORBITALS_STREAM_QUALITY (F1 > Game): the picture size and its starting rate; 720p at 4.5 Mb/s is MTF's "Balanced"
// preset, the only one before 0.7.1. The rate then follows the link (adapt_rate): down a quarter when frames had to be
// dropped or the browser's round trip grows well past its resting value, back up a tenth after 5 calm seconds, never
// below a third.
typedef struct { const char *name; int w, h, kbps; } StreamProfile;
static const StreamProfile k_profiles[] = {{"480p", 854, 480, 1500}, {"720p", 1280, 720, 4500}, {"1080p", 1920, 1080, 8000}};
static const StreamProfile *profile(void) {
    const char *v = cfg_value("ORBITALS_STREAM_QUALITY");
    for (size_t i = 0; i < sizeof k_profiles / sizeof *k_profiles; i++)
        if (!strcmp(v, k_profiles[i].name)) return &k_profiles[i];
    return &k_profiles[1];
}
// 30 frames a second at most, the game's own rate, kept as a cadence: the next capture is due VIDEO_PERIOD_NS after the
// last one's due time, and a frame up to a quarter period early passes. The rule before 0.7.1, 30 ms since the last
// capture, refused a frame presented soon after a late one: 22.4 captures a second for 24.7 frames (22/12/2026).
#define VIDEO_PERIOD_NS 33333333ull
// ORBITALS_STREAM_FPS=60 (F1 > Game, 30 by default): the frames frame generation makes (vk_framegen.c) go out too, 60 a
// second, with H.264 only (VP8 would double the processor's encoding). They are blitted with the game's frame and reach
// webplay_push_video together, so the cadence follows each picture's display time (show_ns, vk_present_show_at) and
// the encoder thread sends a frame no sooner after the one before than their display times are apart: a burst of two
// would be drawn in one vsync in the browser. Without frame generation on, nothing changes: the game makes 30.
static volatile int g_fps_now = 30;   // the cadence in use: 60 only with ORBITALS_STREAM_FPS=60 and H.264 running
static int stream_fps_wanted(void) { return !strcmp(cfg_value("ORBITALS_STREAM_FPS"), "60") ? 60 : 30; }
#define OPUS_FRAME 960            // 20 ms at 48 kHz
#define AUDIO_RING (48000 * 2)    // one second of stereo samples

static PlatMutex g_lock = PLAT_MUTEX_INIT;       // state, link, client
static PlatMutex g_send_lock = PLAT_MUTEX_INIT;  // writes to the client's socket
static volatile int g_state = WEBPLAY_OFF;
static char g_link[256], g_reason[200];
static int g_announce;   // copy the link and say so once it is known

static SOCKET g_listen = INVALID_SOCKET;
static int g_port;
static volatile int g_running;
static volatile int g_gen;   // the start a tunnel's output belongs to: an old reader that ends says nothing

static struct {
    SOCKET sock;
    int active, player, need_kf;
    volatile int h264;   // the browser said it decodes H.264 (its "caps" message)
    volatile int gen;    // one more each time a browser joins: the encoder starts again for it
    volatile int slow;   // the page said its decoder falls behind at 60 a second ("slow"): 30 for this browser
    uint64_t last_input_ns;
} C = {INVALID_SOCKET};

static HANDLE g_cf_proc, g_cf_job, g_cf_pipe;

// the link's state: frames ws_send dropped, the browser's last round trip and decoded frames a second (its 0x12
// packet), the rate the encoder uses now; read by the menu through webplay_stats
static volatile int g_drops, g_rtt_ms, g_fps_rx, g_kbps_now;
static int g_rtt_base;   // adapt_rate's resting round trip, 0 again for each browser
// Where frames go, counted at each step since the last "stream: link:" line (read and reset there): no dropped frame at
// the socket did not mean none were lost (ChatGPT's review of 22/12/2026: a capture overwrites one the encoder has not
// taken, and the page counted drawn frames over a window it did not time). Host: captures handed over (cap), of them
// overwritten before the encoder took them (over), frames encoded (enc) and the time conversion and VP8 took (enc_us).
// Browser (its 0x12 report): video messages received (rx), skipped while waiting for a key frame (kfwait), given to
// the decoder (dec), drawn (drawn), the decoder's longest queue (queue) and the time its windows covered (ms).
static volatile int s_cap, s_over, s_enc, s_enc_us, s_paced;   // s_paced: frames the 60 fps cadence held back
static volatile int s_rx, s_kfwait, s_dec, s_drawn, s_queue, s_ms;
static int g_rate_logged;   // adapt_rate's log lines so far
static int take(volatile int *x) { return __atomic_exchange_n(x, 0, __ATOMIC_RELAXED); }
static void add(volatile int *x, int v) { __atomic_fetch_add(x, v, __ATOMIC_RELAXED); }

// encoder input, handed over by the present and audio threads
static PlatEvent g_wake;
static int g_wake_init;
static PlatMutex g_in_lock = PLAT_MUTEX_INIT;
// The pictures handed over, oldest first (two: a game frame and the one frame generation made before it), and the
// encoder's own copy. g_in_lock.
typedef struct { uint8_t *px; int w, h, stride, rgba; uint64_t show; } VIn;
static VIn g_vq[2];
static int g_vq_n;
static uint8_t *g_vwork;
static size_t g_vcap;
static uint64_t g_vid_due_ns;   // when the next capture is due, on the display clock (webplay_push_video)
static float g_aring[AUDIO_RING];
static uint64_t g_awr, g_ard;

static void set_state(int s, const char *why) {
    plat_mutex_lock(&g_lock);
    g_state = s;
    snprintf(g_reason, sizeof g_reason, "%s", why ? why : "");
    plat_mutex_unlock(&g_lock);
}

static void notice_text(UiTextId id, const char *arg, int secs) {
    char text[512];
    if (arg) snprintf(text, sizeof text, menu_text(id), arg);
    else snprintf(text, sizeof text, "%s", menu_text(id));
    menu_notice(text, secs);
}

static void fail(const char *why) {
    rt_log("stream: %s", why);
    set_state(WEBPLAY_FAILED, why);
    notice_text(UI_NOTICE_STREAM_FAILED, why, 12);
}

// ---- SHA-1 and Base64 for the WebSocket handshake (RFC 6455), from MTF Recomp

static uint32_t rol32(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }

static void sha1_digest(const uint8_t *data, size_t len, uint8_t out[20]) {
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    size_t padded = ((len + 8) / 64 + 1) * 64;
    uint8_t *buf = calloc(1, padded);
    if (!buf) return;
    memcpy(buf, data, len);
    buf[len] = 0x80;
    uint64_t bits = (uint64_t)len * 8;
    for (int i = 0; i < 8; i++) buf[padded - 1 - i] = (uint8_t)(bits >> (i * 8));
    for (size_t off = 0; off < padded; off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++)
            w[i] = ((uint32_t)buf[off + i * 4] << 24) | ((uint32_t)buf[off + i * 4 + 1] << 16) |
                   ((uint32_t)buf[off + i * 4 + 2] << 8) | buf[off + i * 4 + 3];
        for (int i = 16; i < 80; i++) w[i] = rol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) f = (b & c) | (~b & d), k = 0x5A827999u;
            else if (i < 40) f = b ^ c ^ d, k = 0x6ED9EBA1u;
            else if (i < 60) f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDCu;
            else f = b ^ c ^ d, k = 0xCA62C1D6u;
            uint32_t t = rol32(a, 5) + f + e + k + w[i];
            e = d, d = c, c = rol32(b, 30), b = a, a = t;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    }
    free(buf);
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 4; j++) out[i * 4 + j] = (uint8_t)(h[i] >> (24 - 8 * j));
}

static void base64_encode(const uint8_t *in, size_t len, char *out) {
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t j = 0;
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = ((uint32_t)in[i] << 16) | (i + 1 < len ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < len ? in[i + 2] : 0);
        out[j++] = tbl[(v >> 18) & 63];
        out[j++] = tbl[(v >> 12) & 63];
        out[j++] = i + 1 < len ? tbl[(v >> 6) & 63] : '=';
        out[j++] = i + 2 < len ? tbl[v & 63] : '=';
    }
    out[j] = 0;
}

// ---- WebSocket frames

static int send_all(SOCKET s, const uint8_t *buf, size_t len) {
    for (size_t sent = 0; sent < len;) {
        int r = send(s, (const char *)buf + sent, (int)(len - sent), 0);
        if (r <= 0) return -1;
        sent += (size_t)r;
    }
    return 0;
}

static size_t ws_header(uint8_t hdr[10], uint8_t opcode, size_t len) {
    hdr[0] = (uint8_t)(0x80 | (opcode & 0x0f));
    if (len < 126) { hdr[1] = (uint8_t)len; return 2; }
    if (len < 65536) { hdr[1] = 126, hdr[2] = (uint8_t)(len >> 8), hdr[3] = (uint8_t)len; return 4; }
    hdr[1] = 127;
    for (int i = 0; i < 8; i++) hdr[2 + i] = (uint8_t)((uint64_t)len >> ((7 - i) * 8));
    return 10;
}

// A frame to the browser. A video delta frame is dropped when the socket cannot take it at once (a slow link): the
// next frame is then a key frame, so the picture catches up instead of falling behind.
static void ws_send(uint8_t opcode, const uint8_t *payload, size_t len, int droppable) {
    uint8_t hdr[10];
    size_t hlen = ws_header(hdr, opcode, len);
    plat_mutex_lock(&g_send_lock);
    SOCKET s = C.sock;
    if (C.active && s != INVALID_SOCKET) {
        fd_set w;
        struct timeval tv = {0, 0};
        FD_ZERO(&w);
        FD_SET(s, &w);
        if (droppable && select(0, NULL, &w, NULL, &tv) <= 0) C.need_kf = 1, g_drops++;
        else if (send_all(s, hdr, hlen) < 0 || (len && send_all(s, payload, len) < 0)) C.active = 0;
    }
    plat_mutex_unlock(&g_send_lock);
}

// ---- the page the friend opens (MTF Recomp's, VP8 and the WebSocket only)
static const char k_page[] =
"<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no'>"
"<title>Orbitals Together</title><style>"
"*{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,sans-serif;-webkit-tap-highlight-color:transparent;user-select:none}"
"body{background:#0b0e14;color:#e6edf3;display:flex;flex-direction:column;height:100vh;height:100dvh;overflow:hidden;touch-action:none}"
"#bar{display:flex;flex-wrap:wrap;align-items:center;gap:8px;padding:6px 12px;background:#131924;border-bottom:1px solid #263042;font-size:13px}"
"#bar button{background:#2563eb;color:#fff;border:0;border-radius:6px;padding:6px 10px;cursor:pointer;font-weight:600;font-size:12px}"
"#bar button.sec{background:#334155}#stat{margin-left:auto;color:#94a3b8;font-size:12px}"
"#stage{flex:1;min-height:0;display:flex;align-items:center;justify-content:center;background:#000;position:relative;overflow:hidden}"
"canvas{width:100%;height:100%;object-fit:contain;background:#000}"
"#stats{position:absolute;top:10px;right:12px;background:rgba(0,0,0,.65);padding:5px 9px;border-radius:6px;font:12px ui-monospace,monospace;color:#cbd5e1;pointer-events:none;display:none}"
"#hint{position:absolute;bottom:10px;left:12px;background:rgba(0,0,0,.65);padding:6px 10px;border-radius:6px;font-size:12px;color:#cbd5e1;pointer-events:none}"
"#touchUI{position:absolute;inset:0;pointer-events:none;display:none}"
".tstk{position:absolute;left:22px;bottom:22px;width:136px;height:136px;border-radius:50%;background:rgba(255,255,255,.10);border:2px solid rgba(255,255,255,.28);pointer-events:auto;touch-action:none}"
".tknob{position:absolute;left:50%;top:50%;width:54px;height:54px;margin:-27px 0 0 -27px;border-radius:50%;background:rgba(255,255,255,.45);border:2px solid rgba(255,255,255,.8);pointer-events:none}"
"#tBtns{position:absolute;right:20px;bottom:20px;width:152px;height:152px;pointer-events:none}"
".tb{position:absolute;width:50px;height:50px;border-radius:50%;background:rgba(30,41,59,.68);border:2px solid rgba(255,255,255,.42);color:#fff;font-weight:700;font-size:16px;display:flex;align-items:center;justify-content:center;pointer-events:auto;touch-action:none}"
".tb.on,.tsys.on{background:rgba(59,130,246,.85);border-color:#fff}"
"#tbY{left:51px;top:0}#tbX{left:0;top:51px}#tbB{right:0;top:51px}#tbA{left:51px;bottom:0}"
".tsys{position:absolute;top:14px;height:34px;min-width:48px;padding:0 12px;border-radius:17px;background:rgba(30,41,59,.65);border:1.5px solid rgba(255,255,255,.35);color:#fff;font-weight:700;font-size:14px;display:flex;align-items:center;justify-content:center;pointer-events:auto;touch-action:none}"
"#tStickR{left:auto;right:190px}@media (max-aspect-ratio:1/1){#tStickR{right:28px;bottom:196px}}"
"#tbL{left:22px}#tbR{right:22px}#tbZL{left:22px;top:58px}#tbZR{right:22px;top:58px}#tbMin{left:50%;transform:translateX(-58px)}#tbPlus{left:50%;transform:translateX(10px)}"
"</style></head><body>"
"<div id='bar'><strong>Orbitals Together</strong>"
"<button id='btnConn'>Reconnect</button><button id='btnAudio' class='sec'>Sound: off</button>"
"<button id='btnTouch' class='sec'>Touch controls</button><button id='btnFs' class='sec'>Full screen</button>"
"<button id='btnStats' class='sec'>Stats</button>"
"<span id='stat'>Connecting...</span></div>"
"<div id='stage'><canvas id='cv' width='1280' height='720'></canvas><div id='stats'></div>"
"<div id='hint'>Gamepad (automatic) or keyboard: WASD stick, arrows camera, J/K/U/I = A/B/Y/X, Q/E = L/R, 1/3 = ZL/ZR, Enter = +, Backspace = -</div>"
"<div id='touchUI'><div id='tStick' class='tstk'><div class='tknob'></div></div>"
"<div id='tStickR' class='tstk'><div class='tknob'></div></div><div id='tBtns'>"
"<div id='tbX' class='tb' data-bit='2'>X</div><div id='tbY' class='tb' data-bit='3'>Y</div>"
"<div id='tbA' class='tb' data-bit='0'>A</div><div id='tbB' class='tb' data-bit='1'>B</div></div>"
"<div id='tbL' class='tsys' data-bit='6'>L</div><div id='tbR' class='tsys' data-bit='7'>R</div>"
"<div id='tbZL' class='tsys' data-bit='8'>ZL</div><div id='tbZR' class='tsys' data-bit='9'>ZR</div>"
"<div id='tbMin' class='tsys' data-bit='11'>-</div><div id='tbPlus' class='tsys' data-bit='10'>+</div></div></div>"
"<script>"
"const statEl=document.getElementById('stat'),cv=document.getElementById('cv'),ctx=cv.getContext('2d',{alpha:false,desynchronized:true});"
"let ws=null,vdec=null,adec=null,actx=null,audioOn=false,nextPlay=0,needKf=true,hostLayout=0,vcodec='vp8',lagN=0,kfAsk=0;const keys={};"
"const XB=[0,1,2,3,10,11,4,5,6,7,9,8,14,12,15,13],NIN=[1,0,3,2,10,11,4,5,6,7,9,8,14,12,15,13];"
"function padMap(gp){return hostLayout===1||(hostLayout===0&&/057e|nintendo|pro controller|joy-con/i.test(gp.id))?NIN:XB;}"
// A pad the browser does not map as "standard" (Firefox, some DirectInput and Linux pads) gives its triggers as axes,
// not as buttons 6 and 7: no ZL/ZR, and the right stick read from axes 2-3 could be a trigger stuck at -1 (report
// 216824, 19/12/2026). A trigger axis rests at -1 and a stick axis at 0: the first sample of each axis says which, the
// first two resting low are ZL and ZR, and the sticks are the first four others.
"const rest={};addEventListener('gamepaddisconnected',e=>{delete rest[e.gamepad.index];});"
"function trigAxes(gp){if(gp.mapping==='standard')return null;const r=rest[gp.index]||(rest[gp.index]=gp.axes.slice());"
"const t=[];for(let i=0;i<r.length&&t.length<2;i++)if(r[i]<-0.5)t.push(i);return t;}"
"addEventListener('keydown',e=>{keys[e.code]=1;if(['Space','ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(e.code))e.preventDefault();});"
"addEventListener('keyup',e=>{keys[e.code]=0;});"
"document.getElementById('btnFs').onclick=()=>{const st=document.getElementById('stage');"
"if(!document.fullscreenElement)(st.requestFullscreen||st.webkitRequestFullscreen).call(st);else document.exitFullscreen();};"
"document.getElementById('btnAudio').onclick=async()=>{if(!actx)actx=new AudioContext({sampleRate:48000,latencyHint:'interactive'});"
"if(actx.state==='suspended')await actx.resume();audioOn=!audioOn;"
"document.getElementById('btnAudio').textContent='Sound: '+(audioOn?'on':'off');nextPlay=0;};"
// the video decoder for the codec the host names (type 6: "vp8", or "avc1..." as an Annex B stream); a key frame first
"function makeVdec(c){if(vdec)try{vdec.close()}catch(_){}needKf=true;vcodec=c;"
"vdec=new VideoDecoder({output:f=>{const w=f.displayWidth,h=f.displayHeight;if(cv.width!==w||cv.height!==h){cv.width=w;cv.height=h;}"
"ctx.drawImage(f,0,0,w,h);f.close();framesRx++;},error:e=>{console.error(e);setTimeout(()=>{makeVdec(vcodec);if(ws&&ws.readyState===1)ws.send('{\"type\":\"kf\"}');},50);}});"
"vdec.configure(c==='vp8'?{codec:c,optimizeForLatency:true}:{codec:c,optimizeForLatency:true,avc:{format:'annexb'}});}"
"function initDecoders(){makeVdec('vp8');"
"if(adec)try{adec.close()}catch(_){}"
"if('AudioDecoder'in window){adec=new AudioDecoder({output:ad=>{if(!audioOn||!actx){ad.close();return;}"
"const ch=ad.numberOfChannels,n=ad.numberOfFrames,buf=actx.createBuffer(ch,n,ad.sampleRate);"
"for(let c=0;c<ch;c++){const t=new Float32Array(n);ad.copyTo(t,{planeIndex:c,format:'f32-planar'});buf.copyToChannel(t,c);}"
"ad.close();const src=actx.createBufferSource();src.buffer=buf;src.connect(actx.destination);const now=actx.currentTime;"
"if(nextPlay<now||nextPlay>now+0.12)nextPlay=now+0.015;src.start(nextPlay);nextPlay+=buf.duration;},error:e=>console.error(e)});"
"adec.configure({codec:'opus',sampleRate:48000,numberOfChannels:2});}}"
"function onMedia(ab){const u=new Uint8Array(ab),dv=new DataView(ab),t=u[0];"
"if(t===1){const kf=(u[1]&1)===1,ts=dv.getUint32(6,true)*1000;if(!vdec||vdec.state!=='configured')return;"
// a decoder behind by more than 20 frames, a third of a second at 60 (healthy runs peaked at 15; a browser that decodes 60 a second at 1080p slower than they come: Sined's
// 24/12 run, its queue grew to 278 frames, half a minute late) skips to the next key frame, asked for at once; the
// third time the host goes back to 30 a second for this browser ("slow")
"cRx++;if(!kf&&vdec.decodeQueueSize>20){if(!needKf){needKf=true;lagN++;const n=performance.now();"
"if(n-kfAsk>500&&ws&&ws.readyState===1){kfAsk=n;ws.send('{\"type\":\"kf\"}');}"
"if(lagN===3&&ws&&ws.readyState===1)ws.send('{\"type\":\"slow\"}');}cKf++;return;}"
"if(needKf&&!kf){cKf++;return;}needKf=false;vdec.decode(new EncodedVideoChunk({type:kf?'key':'delta',timestamp:ts,data:u.subarray(10)}));"
"cDec++;if(vdec.decodeQueueSize>cQ)cQ=vdec.decodeQueueSize;}"
"else if(t===2&&adec&&adec.state==='configured'&&audioOn){adec.decode(new EncodedAudioChunk({type:'key',timestamp:dv.getUint32(4,true)*1000,data:u.subarray(8)}));}"
"else if(t===5){lastRtt=Math.max(1,Math.round(performance.now()-dv.getFloat64(1,true)));"
"statsEl.textContent=lastRtt+' ms \u00b7 '+fpsRx+' fps \u00b7 '+(dv.getUint32(9,true)/1000).toFixed(1)+' Mb/s \u00b7 '+dv.getUint16(15,true)+'p \u00b7 '+(vcodec==='vp8'?'VP8':'H.264');}"
"else if(t===6){makeVdec(new TextDecoder().decode(u.subarray(3,3+u[2])));}"
"else if(t===3){hostLayout=u[2];statEl.textContent='Connected as player '+(u[1]+1);}"
"else if(t===4){statEl.textContent='The game has no free player: the host must unplug their second controller';}}"
"function connect(){if(ws){ws.close();ws=null;}lagN=0;"
"if(!('VideoDecoder'in window)){statEl.textContent='This browser cannot decode the stream: use Chrome, Edge or Firefox';return;}"
"initDecoders();const cur=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/ws');"
"ws=cur;ws.binaryType='arraybuffer';ws.onopen=()=>{statEl.textContent='Connected, waiting for the picture...';"
// what this browser decodes: the host sends H.264 from the GPU when it can, VP8 otherwise
"VideoDecoder.isConfigSupported({codec:'avc1.42E01F',optimizeForLatency:true}).then(r=>!!r.supported,()=>false)"
".then(h=>{if(ws===cur&&cur.readyState===1)cur.send(JSON.stringify({type:'caps',h264:h?1:0}));});};"
"ws.onclose=e=>{if(ws!==cur)return;statEl.textContent='Disconnected, reconnecting...';setTimeout(()=>{if(ws===cur)connect();},1500);};"
"ws.onmessage=ev=>{if(typeof ev.data!=='string')onMedia(ev.data);};}"
"document.getElementById('btnConn').onclick=connect;"
"let tBits=0,tTap=0,tTicks=0;const tS=[[0,0],[0,0]];"
"const touchEl=document.getElementById('touchUI'),hintEl=document.getElementById('hint'),btnT=document.getElementById('btnTouch');"
"const coarse=matchMedia('(pointer:coarse)').matches;let showTouch=coarse;"
"function syncTouch(){touchEl.style.display=showTouch?'block':'none';hintEl.style.display=coarse?'none':'block';btnT.textContent='Touch controls: '+(showTouch?'on':'off');}"
"btnT.onclick=()=>{showTouch=!showTouch;syncTouch();};syncTouch();addEventListener('contextmenu',e=>e.preventDefault());"
"addEventListener('gamepadconnected',()=>{if(showTouch){showTouch=false;syncTouch();}});"
// the two touch sticks: the left one moves (left stick), the right one turns the camera (right stick)
"['tStick','tStickR'].forEach((id,k)=>{const el=document.getElementById(id),knob=el.firstChild;let pid=null;"
"const upd=(cx,cy)=>{const r=el.getBoundingClientRect(),mx=r.left+r.width/2,my=r.top+r.height/2,rad=r.width*0.42;"
"let dx=cx-mx,dy=cy-my,d=Math.hypot(dx,dy);if(d>rad){dx=dx*rad/d;dy=dy*rad/d;}knob.style.transform='translate('+dx+'px,'+dy+'px)';"
"tS[k][0]=(dx/rad*32767)|0;tS[k][1]=(-dy/rad*32767)|0;};"
"el.addEventListener('pointerdown',e=>{e.preventDefault();pid=e.pointerId;el.setPointerCapture(e.pointerId);upd(e.clientX,e.clientY);});"
"el.addEventListener('pointermove',e=>{if(e.pointerId===pid)upd(e.clientX,e.clientY);});"
"const end=e=>{if(e.pointerId===pid){pid=null;tS[k][0]=tS[k][1]=0;knob.style.transform='';}};"
"el.addEventListener('pointerup',end);el.addEventListener('pointercancel',end);});"
"document.querySelectorAll('#touchUI [data-bit]').forEach(el=>{const bit=1<<(+el.dataset.bit),ids=new Set();"
"el.addEventListener('pointerdown',e=>{e.preventDefault();ids.add(e.pointerId);el.setPointerCapture(e.pointerId);tBits|=bit;tTap|=bit;tTicks=3;el.classList.add('on');});"
"const up=e=>{if(ids.delete(e.pointerId)&&!ids.size){tBits&=~bit;el.classList.remove('on');}};"
"el.addEventListener('pointerup',up);el.addEventListener('pointercancel',up);});"
"function readInput(){let b=tBits|tTap,lx=tS[0][0],ly=tS[0][1],rx=tS[1][0],ry=tS[1][1];if(tTicks>0&&--tTicks===0)tTap=0;"
"if(keys.KeyJ)b|=1;if(keys.KeyK)b|=2;if(keys.KeyI)b|=4;if(keys.KeyU)b|=8;if(keys.KeyQ)b|=64;if(keys.KeyE)b|=128;"
"if(keys.Digit1)b|=256;if(keys.Digit3)b|=512;if(keys.Enter)b|=1024;if(keys.Backspace)b|=2048;"
"if(keys.KeyA)lx=-32767;if(keys.KeyD)lx=32767;if(keys.KeyW)ly=32767;if(keys.KeyS)ly=-32767;"
"if(keys.ArrowLeft)rx=-32767;if(keys.ArrowRight)rx=32767;if(keys.ArrowUp)ry=32767;if(keys.ArrowDown)ry=-32767;"
"for(const gp of(navigator.getGamepads?navigator.getGamepads():[])){if(!gp)continue;"
"const map=padMap(gp),tr=trigAxes(gp),ax=tr?[...gp.axes.keys()].filter(i=>!tr.includes(i)):[0,1,2,3];"
"for(let i=0;i<map.length;i++)if(gp.buttons[map[i]]&&gp.buttons[map[i]].pressed)b|=1<<i;"
// bits 16-17: the kind of gamepad from its name, for the game's own button prompts (input_remote_pad_family)
"b|=(/054c|playstation|dualsense|dualshock/i.test(gp.id)?2:/057e|nintendo|pro controller|joy-con/i.test(gp.id)?3:1)<<16;"
"if(tr){if(tr.length>0&&gp.axes[tr[0]]>-0.5)b|=256;if(tr.length>1&&gp.axes[tr[1]]>-0.5)b|=512;}"
"if(ax.length>=2&&ax[1]<gp.axes.length){const x=gp.axes[ax[0]],y=-gp.axes[ax[1]];if(Math.abs(x)>0.08)lx=(x*32767)|0;if(Math.abs(y)>0.08)ly=(y*32767)|0;}"
"if(ax.length>=4&&ax[3]<gp.axes.length){const x=gp.axes[ax[2]],y=-gp.axes[ax[3]];if(Math.abs(x)>0.08)rx=(x*32767)|0;if(Math.abs(y)>0.08)ry=(y*32767)|0;}break;}"
"return[b,lx,ly,rx,ry];}"
// once a second: frames decoded, and the link report the host answers (its round trip, rate and size on the page)
"let framesRx=0,fpsRx=0,lastRtt=0,cRx=0,cKf=0,cDec=0,cQ=0,cT=performance.now();const statsEl=document.getElementById('stats');"
"document.getElementById('btnStats').onclick=()=>{statsEl.style.display=statsEl.style.display==='block'?'none':'block';};"
// the window's counts go with it, and its length (a timer does not fire every 1000 ms exactly), then start again
"setInterval(()=>{const now=performance.now(),ms=Math.min(65535,Math.round(now-cT)),c=[cRx,cKf,cDec,framesRx,cQ,ms];cT=now;"
"fpsRx=Math.round(framesRx*1000/Math.max(ms,1));framesRx=cRx=cKf=cDec=cQ=0;if(!ws||ws.readyState!==1)return;"
"const buf=new ArrayBuffer(25),dv=new DataView(buf);dv.setUint8(0,0x12);dv.setFloat64(1,now,true);"
"dv.setUint16(9,Math.min(lastRtt,65535),true);dv.setUint16(11,fpsRx,true);c.forEach((v,i)=>dv.setUint16(13+2*i,Math.min(v,65535),true));ws.send(buf);},1000);"
"setInterval(()=>{if(!ws||ws.readyState!==1)return;const[b,lx,ly,rx,ry]=readInput(),buf=new ArrayBuffer(13),dv=new DataView(buf);"
"dv.setUint8(0,0x11);dv.setUint32(1,b>>>0,true);dv.setInt16(5,lx,true);dv.setInt16(7,ly,true);dv.setInt16(9,rx,true);dv.setInt16(11,ry,true);ws.send(buf);},8);"
"setInterval(()=>{if(ws&&ws.readyState===1)ws.send('{\"type\":\"ping\"}');},25000);connect();"
"</script></body></html>";

// ---- the browser's connection

static int recv_exact(SOCKET s, uint8_t *buf, size_t len) {
    for (size_t got = 0; got < len;) {
        int r = recv(s, (char *)buf + got, (int)(len - got), 0);
        if (r <= 0) return -1;
        got += (size_t)r;
    }
    return 0;
}

// The browser's 13-byte packet: 0x11, the buttons in nn::hid's order (input_map.h B_A..B_DOWN) with the kind of gamepad
// in bits 16-17 (PAD_FAMILY_*; 0 before 0.7.5 and without one), then the two sticks.
static void apply_input(const uint8_t *buf, size_t len) {
    if (len < 13 || buf[0] != 0x11) return;
    uint32_t b;
    int16_t v[4];
    memcpy(&b, buf + 1, 4);
    memcpy(v, buf + 5, 8);
    plat_mutex_lock(&g_lock);
    int p = C.player;
    C.last_input_ns = plat_now_ns();
    plat_mutex_unlock(&g_lock);
    input_remote_pad(p, b & 0xffffu, v[0], v[1], v[2], v[3]);
    input_remote_pad_family(p, (int)(b >> 16 & 3));
}

// The browser's link report, once a second: 0x12, its clock (ms, f64), its last round trip (ms) and the frames it drew a
// second; from 0.7.1 (25 bytes) also, over that window, the video messages received, skipped waiting for a key frame,
// given to the decoder and drawn, the decoder's longest queue and the window's length (ms), all u16. Answered at once
// with type 5: that clock back (the round trip), the rate and the size.
static void link_report(const uint8_t *buf, size_t len) {
    if (len < 13) return;
    uint16_t rtt, fps;
    memcpy(&rtt, buf + 9, 2), memcpy(&fps, buf + 11, 2);
    g_rtt_ms = rtt, g_fps_rx = fps;
    if (len >= 25) {
        uint16_t v[6];
        memcpy(v, buf + 13, sizeof v);
        add(&s_rx, v[0]), add(&s_kfwait, v[1]), add(&s_dec, v[2]), add(&s_drawn, v[3]), add(&s_ms, v[5]);
        if (v[4] > s_queue) s_queue = v[4];
    }
    const StreamProfile *pr = profile();
    uint8_t out[17];
    uint32_t kbps = (uint32_t)g_kbps_now;
    uint16_t w = (uint16_t)pr->w, h = (uint16_t)pr->h;
    out[0] = 5;
    memcpy(out + 1, buf + 1, 8), memcpy(out + 9, &kbps, 4), memcpy(out + 13, &w, 2), memcpy(out + 15, &h, 2);
    ws_send(0x2, out, sizeof out, 0);
}

static void client_main(void *arg) {
    (void)arg;
    SOCKET s = C.sock;
    // the host's layout (F1 > Controls > Button layout): 1 Nintendo, 2 Xbox, 0 automatic (the page reads the pad's
    // name: Nintendo's controllers by position, every other one by label, as input.c does for local pads)
    const char *lay = cfg_value("ORBITALS_PAD_LAYOUT");
    uint8_t hello[3] = {3, (uint8_t)C.player, (uint8_t)(!strcmp(lay, "nintendo") ? 1 : !strcmp(lay, "xbox") ? 2 : 0)};
    ws_send(0x2, hello, sizeof hello, 0);
    uint8_t *buf = malloc(8192);
    while (buf && g_running && C.active) {
        uint8_t h[2], mask[4] = {0};
        if (recv_exact(s, h, 2) < 0) break;
        uint8_t op = h[0] & 0x0f;
        uint64_t len = h[1] & 0x7f;
        if (len == 126) {
            uint8_t e[2];
            if (recv_exact(s, e, 2) < 0) break;
            len = (uint64_t)e[0] << 8 | e[1];
        } else if (len == 127) {
            uint8_t e[8];
            if (recv_exact(s, e, 8) < 0) break;
            len = 0;
            for (int i = 0; i < 8; i++) len = len << 8 | e[i];
        }
        if ((h[1] & 0x80) && recv_exact(s, mask, 4) < 0) break;
        if (len >= 8192 || (len && recv_exact(s, buf, (size_t)len) < 0)) break;
        for (uint64_t i = 0; i < len; i++) buf[i] ^= mask[i & 3];
        buf[len] = 0;
        if (op == 0x8) break;
        if (op == 0x9) { ws_send(0xA, buf, (size_t)len, 0); continue; }
        if (op == 0x1) {
            if (strstr((const char *)buf, "\"kf\"")) C.need_kf = 1;
            if (strstr((const char *)buf, "\"slow\"") && !C.slow) {
                C.slow = 1;
                rt_log("stream: the browser's decoder falls behind at 60 frames a second: 30 for this browser");
            }
            if (strstr((const char *)buf, "\"caps\"")) {   // what the page's VideoDecoder takes
                C.h264 = strstr((const char *)buf, "\"h264\":1") != NULL;
                rt_log("stream: the browser %s H.264", C.h264 ? "decodes" : "does not decode");
            }
            continue;
        }
        if ((op == 0x2 || op == 0x0) && len && buf[0] == 0x12) link_report(buf, (size_t)len);
        else if (op == 0x2 || op == 0x0) apply_input(buf, (size_t)len);
    }
    free(buf);
    plat_mutex_lock(&g_send_lock);
    closesocket(C.sock);
    C.sock = INVALID_SOCKET;
    C.active = 0;
    plat_mutex_unlock(&g_send_lock);
    input_remote_detach(C.player);
    rt_log("stream: the browser of player %d left", C.player + 1);
    notice_text(UI_NOTICE_STREAM_LEFT, NULL, 5);
}

static const char *find_ci(const char *hay, const char *needle) {
    for (size_t n = strlen(needle); *hay; hay++)
        if (!_strnicmp(hay, needle, n)) return hay;
    return NULL;
}

static void reply(SOCKET s, const char *status, const char *type, const char *body, size_t len) {
    char hdr[256];
    int n = snprintf(hdr, sizeof hdr, "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\n"
                     "Connection: close\r\n\r\n", status, type, len);
    send_all(s, (const uint8_t *)hdr, (size_t)n);
    if (len) send_all(s, (const uint8_t *)body, len);
    closesocket(s);
}

static void handle_conn(SOCKET s) {
    DWORD to = 2000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&to, sizeof to);
    char req[4096];
    int total = 0;
    while (total < (int)sizeof req - 1) {
        int n = recv(s, req + total, (int)sizeof req - 1 - total, 0);
        if (n <= 0) break;
        req[total += n] = 0;
        if (strstr(req, "\r\n\r\n")) break;
    }
    if (total <= 0) { closesocket(s); return; }
    if (!find_ci(req, "Upgrade: websocket")) {
        reply(s, "200 OK", "text/html; charset=utf-8", k_page, sizeof k_page - 1);
        return;
    }
    const char *k = find_ci(req, "Sec-WebSocket-Key:");
    if (!k) { closesocket(s); return; }
    k += 18;
    while (*k == ' ' || *k == '\t') k++;
    char key[128];
    size_t ki = 0;
    while (k[ki] && k[ki] != '\r' && k[ki] != '\n' && ki < 64) key[ki] = k[ki], ki++;
    snprintf(key + ki, sizeof key - ki, "%s", "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
    uint8_t digest[20];
    char accept[64];
    sha1_digest((const uint8_t *)key, strlen(key), digest);
    base64_encode(digest, 20, accept);
    to = 0;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&to, sizeof to);
    to = 1500;
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&to, sizeof to);
    int one = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    if (C.active) { reply(s, "503 Busy", "text/plain", "A friend is already connected", 29); return; }
    char resp[256];
    int rl = snprintf(resp, sizeof resp, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                      "Sec-WebSocket-Accept: %s\r\n\r\n", accept);
    send_all(s, (const uint8_t *)resp, (size_t)rl);
    int p = input_remote_attach();   // player 2, unless a second controller already is
    if (p < 0) {
        uint8_t full[2] = {4, 0};
        uint8_t hdr[10];
        size_t hl = ws_header(hdr, 0x2, sizeof full);
        send_all(s, hdr, hl);
        send_all(s, full, sizeof full);
        closesocket(s);
        rt_log("stream: a browser connected, but the game has no free player (a second controller is plugged in)");
        notice_text(UI_NOTICE_STREAM_FULL, NULL, 8);
        return;
    }
    plat_mutex_lock(&g_send_lock);
    C.sock = s, C.active = 1, C.player = p, C.need_kf = 1, C.h264 = 0, C.slow = 0, C.gen++, C.last_input_ns = plat_now_ns();
    g_rtt_ms = g_fps_rx = g_rtt_base = 0;
    s_cap = s_over = s_enc = s_enc_us = s_paced = s_rx = s_kfwait = s_dec = s_drawn = s_queue = s_ms = 0;
    plat_mutex_unlock(&g_send_lock);
    rt_log("stream: a browser joined as player %d", p + 1);
    notice_text(UI_NOTICE_STREAM_JOINED, NULL, 6);
    if (!plat_thread_spawn(client_main, NULL, "stream client", 0)) {
        closesocket(s);
        C.active = 0;
        input_remote_detach(p);
    }
}

static void server_main(void *arg) {
    (void)arg;
    while (g_running) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(g_listen, &fds);
        struct timeval tv = {0, 100000};
        if (select(0, &fds, NULL, NULL, &tv) > 0) {
            SOCKET c = accept(g_listen, NULL, NULL);
            if (c != INVALID_SOCKET) handle_conn(c);
        }
    }
}

// ---- the encoder: the newest picture as VP8, the sound as 20 ms Opus frames

static void to_i420(const uint8_t *px, int stride, int w, int h, int rgba, vpx_image_t *img) {
    int ri = rgba ? 0 : 2, bi = rgba ? 2 : 0;
    uint8_t *Y = img->planes[VPX_PLANE_Y], *U = img->planes[VPX_PLANE_U], *V = img->planes[VPX_PLANE_V];
    for (int y = 0; y < h; y++) {
        const uint8_t *row = px + (size_t)y * stride;
        uint8_t *yr = Y + (size_t)y * img->stride[VPX_PLANE_Y];
        for (int x = 0; x < w; x++) {   // BT.601 full range, as MTF Recomp's
            int r = row[x * 4 + ri], g = row[x * 4 + 1], b = row[x * 4 + bi];
            yr[x] = (uint8_t)((77 * r + 150 * g + 29 * b + 128) >> 8);
        }
        if ((y & 1) || y + 1 >= h) continue;
        const uint8_t *r2 = row + stride;
        uint8_t *ur = U + (size_t)(y >> 1) * img->stride[VPX_PLANE_U], *vr = V + (size_t)(y >> 1) * img->stride[VPX_PLANE_V];
        for (int x = 0; x + 1 < w; x += 2) {
            int r = (row[x * 4 + ri] + row[x * 4 + 4 + ri] + r2[x * 4 + ri] + r2[x * 4 + 4 + ri]) >> 2;
            int g = (row[x * 4 + 1] + row[x * 4 + 5] + r2[x * 4 + 1] + r2[x * 4 + 5]) >> 2;
            int b = (row[x * 4 + bi] + row[x * 4 + 4 + bi] + r2[x * 4 + bi] + r2[x * 4 + 4 + bi]) >> 2;
            int u = ((-43 * r - 85 * g + 128 * b + 128) >> 8) + 128, v = ((128 * r - 107 * g - 21 * b + 128) >> 8) + 128;
            ur[x >> 1] = (uint8_t)(u < 0 ? 0 : u > 255 ? 255 : u);
            vr[x >> 1] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
    }
}

// Type 6: the codec the next pictures come in, as WebCodecs names it ("vp8", "avc1.42E01F"): the page sets its decoder up
// again and waits for a key frame.
static void send_codec(const char *codec) {
    uint8_t msg[40];
    size_t n = strlen(codec);
    if (n > sizeof msg - 3) return;
    msg[0] = 6, msg[1] = (uint8_t)(codec[0] == 'a'), msg[2] = (uint8_t)n;
    memcpy(msg + 3, codec, n);
    ws_send(0x2, msg, 3 + n, 0);
}

static void send_video(int kf, int w, int h, const uint8_t *data, size_t sz, int h264) {
    uint8_t *msg = malloc(10 + sz);
    if (!msg) return;
    uint16_t ww = (uint16_t)w, hh = (uint16_t)h;
    uint32_t ts = (uint32_t)(plat_now_ns() / 1000000ull);
    msg[0] = 1, msg[1] = (uint8_t)((kf ? 1 : 0) | (h264 ? 2 : 0));   // bit 1: H.264, else VP8
    memcpy(msg + 2, &ww, 2), memcpy(msg + 4, &hh, 2), memcpy(msg + 6, &ts, 4), memcpy(msg + 10, data, sz);
    ws_send(0x2, msg, 10 + sz, !kf);
    free(msg);
}

// Once a second: the rate the link takes (see StreamProfile). cfg is the encoder's, changed in place.
// Frames dropped at the socket hardly ever show a slow link: the socket goes to cloudflared on this PC, which buffers
// (the owner's 1080p over 4G on 22/12/2026 dropped none). A filling buffer shows as a round trip that grows, so the
// round trip is compared with its resting value (the lowest seen, drifting up slowly when the network changes):
// down when it passes twice that plus 80 ms, or 400 ms; up only near rest. Every 10 s a "stream: link:" line.
// cur: the encoder's rate now; returns the one it should take (the caller sets it, either codec).
static int adapt_rate(int cur, int target) {
    static uint64_t next_ns;
    static int last_drops, clean, tick, tick_drops;
    int base = g_rtt_base;
    uint64_t now = plat_now_ns();
    if (now < next_ns) return cur;
    next_ns = now + 1000000000ull;
    int drops = g_drops - last_drops, rtt = g_rtt_ms, want = cur;
    last_drops = g_drops;
    if (rtt > 0) base = g_rtt_base = !base || rtt < base ? rtt : base + (rtt - base + 31) / 32;
    int late = rtt > 0 && (rtt > 400 || rtt > 2 * base + 80), calm = rtt > 0 && rtt < base + base / 3 + 40;
    if (drops >= 2 || late) want = cur * 3 / 4, clean = 0;
    else if (!drops && calm && ++clean >= 5) want = cur + cur / 10 + 50, clean = 0;
    else if (!calm) clean = 0;
    if (want < target / 3) want = target / 3;
    if (want > target) want = target;
    tick_drops += drops;
    if (++tick >= 10) {
        static uint64_t since_ns;
        double secs = since_ns ? (now - since_ns) / 1e9 : 10, bsecs = s_ms / 1000.0;
        since_ns = now;
        int cap = take(&s_cap), over = take(&s_over), enc = take(&s_enc), enc_us = take(&s_enc_us), paced = take(&s_paced);
        int rx = take(&s_rx), kfw = take(&s_kfwait), dec = take(&s_dec), drawn = take(&s_drawn), q = take(&s_queue);
        take(&s_ms);
        if (secs <= 0) secs = 10;
        if (bsecs <= 0) bsecs = secs;
        rt_log("stream: link: round trip %d ms (rest %d), %d fps in the browser, %d kb/s, %d frames dropped in 10 s", rtt,
               base, g_fps_rx, want, tick_drops);
        // a second each: captured -> encoded -> (dropped at the socket) -> received -> decoded -> drawn: where the ones
        // that do not arrive go
        rt_log("stream: frames/s: host %.1f captured (%.1f overwritten), %.1f encoded (%.1f ms each, %.1f paced), %.1f "
               "dropped; browser %.1f received, %.1f waiting for a key frame, %.1f decoded, %.1f drawn, decoder queue up to %d",
               cap / secs, over / secs, enc / secs, enc ? enc_us / 1000.0 / enc : 0.0, paced / secs, tick_drops / secs,
               rx / bsecs, kfw / bsecs, dec / bsecs, drawn / bsecs, q);
        tick = tick_drops = 0;
    }
    if (want != cur && g_rate_logged++ < 40)
        rt_log("stream: rate %d -> %d kb/s (%d frames dropped, round trip %d ms, rest %d)", cur, want, drops, rtt, base);
    return want;
}

// H.264 access units from h264_encode: the codec line before the first key frame, nothing before it.
typedef struct { int w, h, announce; } H264Send;
static void h264_send(void *user, int key, const uint8_t *data, size_t size) {
    H264Send *hs = user;
    if (hs->announce) {
        if (!key) return;
        char codec[16];
        if (!h264_codec_string(data, size, codec)) snprintf(codec, sizeof codec, "avc1.42E01F");
        send_codec(codec);
        rt_log("stream: H.264 to the browser as %s", codec);
        hs->announce = 0;
    }
    send_video(key, hs->w, hs->h, data, size, 1);
}

static void encoder_main(void *arg) {
    (void)arg;
    vpx_codec_ctx_t vpx;
    vpx_codec_enc_cfg_t cfg;
    vpx_image_t img;
    int vpx_ok = 0, vw = 0, vh = 0, target = 0;
    uint64_t pts = 0;
    // the codec in use (1 VP8, 2 H.264, 0 none yet); H.264 off for the rest of the stream after a failure
    int codec = 0, h264_off = 0, client = -1;
    const char *want_codec = cfg_get("ORBITALS_STREAM_CODEC");   // "vp8" keeps VP8; unset or "auto": H.264 when it can
    if (want_codec && !strcmp(want_codec, "vp8")) h264_off = 1;
    H264Enc *h264 = NULL;
    H264Send hs = {0, 0, 0};
    uint8_t *nv12 = NULL;
    size_t nv12_cap = 0;
    int err = 0;
    OpusEncoder *opus = opus_encoder_create(48000, 2, OPUS_APPLICATION_RESTRICTED_LOWDELAY, &err);
    if (err != OPUS_OK) opus = NULL, rt_log("stream: no Opus encoder (%d): the stream has no sound", err);
    float frame[OPUS_FRAME * 2];
    while (g_running) {
        plat_event_wait_ns(&g_wake, 10000000ull);
        // sound: every whole 20 ms the ring holds
        for (;;) {
            plat_mutex_lock(&g_in_lock);
            int have = g_awr - g_ard >= OPUS_FRAME * 2;
            if (have)
                for (int i = 0; i < OPUS_FRAME * 2; i++) frame[i] = g_aring[(g_ard + i) % AUDIO_RING];
            if (have) g_ard += OPUS_FRAME * 2;
            plat_mutex_unlock(&g_in_lock);
            if (!have) break;
            if (!opus || !C.active) continue;
            uint8_t out[1500];
            int n = opus_encode_float(opus, frame, OPUS_FRAME, out + 8, (opus_int32)sizeof out - 8);
            if (n <= 0) continue;
            uint16_t r100 = 480;
            uint32_t ts = (uint32_t)(plat_now_ns() / 1000000ull);
            out[0] = 2, out[3] = 2;
            memcpy(out + 1, &r100, 2), memcpy(out + 4, &ts, 4);
            ws_send(0x2, out, (size_t)n + 8, 0);
        }
        // picture: the oldest one handed over
        plat_mutex_lock(&g_in_lock);
        int ready = g_vq_n > 0, w = 0, h = 0, stride = 0, rgba = 0;
        uint64_t show = 0;
        if (ready) {
            VIn v = g_vq[0];
            if (g_vq_n == 2) g_vq[0] = g_vq[1];
            g_vq_n--;
            g_vq[g_vq_n].px = g_vwork;   // the encoder's old copy becomes the freed slot's buffer
            g_vwork = v.px, w = v.w, h = v.h, stride = v.stride, rgba = v.rgba, show = v.show;
        }
        int more = g_vq_n > 0;
        plat_mutex_unlock(&g_in_lock);
        if (more) plat_event_set(&g_wake);   // the next one right after this one
        if (!ready || !C.active) continue;
        // spaced as shown: no sooner after the last frame sent than their display times are apart (60 a second), at most
        // one 60 Hz period, and not at all with another frame already waiting. Sined's 24/12 run on an RTX 4080 waited
        // up to 50 ms: 58-60 frames captured a second, 13-26 of them overwritten while the encoder waited, 34-44 encoded
        // (5.3 ms each).
        static uint64_t last_show, last_sent;
        uint64_t now_ns = plat_now_ns(), gap = show > last_show ? show - last_show : 0;
        if (gap > VIDEO_PERIOD_NS / 2) gap = VIDEO_PERIOD_NS / 2;
        if (g_fps_now == 60 && last_show && !more && last_sent + gap > now_ns) {
            plat_wait_ns(last_sent + gap - now_ns);
            add(&s_paced, 1);
        }
        last_show = show, last_sent = plat_now_ns();
        int want = !h264_off && C.h264 ? 2 : 1;
        int fps = want == 2 && !C.slow ? stream_fps_wanted() : 30;
        // a new browser (its page starts on VP8 and must hear the codec), a new size, a browser that decodes H.264, or
        // a failed encoder
        if (codec != want || vw != w || vh != h || client != C.gen || (codec == 2 && fps != g_fps_now)) {
            client = C.gen;
            if (vpx_ok) vpx_codec_destroy(&vpx), vpx_img_free(&img), vpx_ok = 0;
            h264_close(h264), h264 = NULL;
            codec = 0, vw = w, vh = h, target = profile()->kbps;
            if (want == 2) {
                char name[128];
                if ((h264 = h264_open(w, h, fps, target, name, sizeof name))) {
                    codec = 2, hs = (H264Send){w, h, 1};
                    g_kbps_now = target;
                    g_fps_now = fps;
                    C.need_kf = 1;
                    rt_log("stream: H.264 %dx%d %d fps at %d kb/s, hardware encoder \"%s\" (ORBITALS_STREAM_QUALITY=%s)", w,
                           h, fps, target, name, profile()->name);
                } else h264_off = 1;
            }
            if (!codec && vpx_codec_enc_config_default(vpx_codec_vp8_cx(), &cfg, 0) == VPX_CODEC_OK) {
                cfg.g_w = (unsigned)w, cfg.g_h = (unsigned)h;
                cfg.g_timebase.num = 1, cfg.g_timebase.den = 30;
                cfg.rc_target_bitrate = (unsigned)target;
                cfg.rc_min_quantizer = 4, cfg.rc_max_quantizer = 48;
                cfg.rc_end_usage = VPX_CBR;
                cfg.rc_buf_sz = 120, cfg.rc_buf_initial_sz = 60, cfg.rc_buf_optimal_sz = 60;
                cfg.g_lag_in_frames = 0;
                cfg.g_error_resilient = VPX_ERROR_RESILIENT_DEFAULT;
                cfg.kf_mode = VPX_KF_AUTO, cfg.kf_max_dist = 60;
                cfg.g_threads = 4;
                if (vpx_codec_enc_init(&vpx, vpx_codec_vp8_cx(), &cfg, 0) == VPX_CODEC_OK) {
                    if (vpx_img_alloc(&img, VPX_IMG_FMT_I420, (unsigned)w, (unsigned)h, 1)) {
                        vpx_codec_control(&vpx, VP8E_SET_CPUUSED, -8);
                        vpx_ok = 1, codec = 1, pts = 0;
                        g_fps_now = 30;
                        g_kbps_now = target;
                        C.need_kf = 1;
                        send_codec("vp8");
                        rt_log("stream: VP8 %dx%d at %d kb/s (ORBITALS_STREAM_QUALITY=%s)", w, h, target, profile()->name);
                    } else vpx_codec_destroy(&vpx);
                }
            }
            if (!codec) continue;
        }
        int cur = g_kbps_now, rate = adapt_rate(cur, target);
        if (rate != cur) {
            int ok = 0;
            if (codec == 2) ok = !h264_set_rate(h264, rate);
            else {
                cfg.rc_target_bitrate = (unsigned)rate;
                ok = vpx_codec_enc_config_set(&vpx, &cfg) == VPX_CODEC_OK;
                if (!ok) cfg.rc_target_bitrate = (unsigned)cur;
            }
            if (ok) g_kbps_now = rate;
        }
        uint64_t t0 = plat_now_ns();
        int kf = C.need_kf;
        C.need_kf = 0;
        if (codec == 2) {
            size_t need = (size_t)w * h * 3 / 2;
            if (nv12_cap < need) {
                uint8_t *b = realloc(nv12, need);
                if (!b) continue;
                nv12 = b, nv12_cap = need;
            }
            h264_nv12(g_vwork, stride, w, h, rgba, nv12);
            if (h264_encode(h264, nv12, kf, h264_send, &hs) < 0) {
                rt_log("stream: the H.264 encoder failed: VP8 for the rest of this stream");
                h264_off = 1, codec = 0;   // the next picture opens VP8
                continue;
            }
            add(&s_enc, 1), add(&s_enc_us, (int)((plat_now_ns() - t0) / 1000));
            continue;
        }
        to_i420(g_vwork, stride, w, h, rgba, &img);
        int flags = kf ? VPX_EFLAG_FORCE_KF : 0;
        if (vpx_codec_encode(&vpx, &img, (vpx_codec_pts_t)pts++, 1, flags, VPX_DL_REALTIME) != VPX_CODEC_OK) continue;
        add(&s_enc, 1), add(&s_enc_us, (int)((plat_now_ns() - t0) / 1000));
        vpx_codec_iter_t it = NULL;
        const vpx_codec_cx_pkt_t *pkt;
        while ((pkt = vpx_codec_get_cx_data(&vpx, &it)))
            if (pkt->kind == VPX_CODEC_CX_FRAME_PKT)
                send_video(!!(pkt->data.frame.flags & VPX_FRAME_IS_KEY), w, h, pkt->data.frame.buf, pkt->data.frame.sz, 0);
    }
    if (vpx_ok) vpx_codec_destroy(&vpx), vpx_img_free(&img);
    h264_close(h264);
    free(nv12);
    if (opus) opus_encoder_destroy(opus);
}

int webplay_video_wanted(int *w, int *h) {
    if (!g_running || !C.active) return 0;
    const StreamProfile *pr = profile();
    *w = pr->w, *h = pr->h;
    return 1;
}

int webplay_stats(int *rtt_ms, int *fps, int *kbps) {
    *rtt_ms = g_rtt_ms, *fps = g_fps_rx, *kbps = g_kbps_now;
    return g_running && C.active && g_rtt_ms > 0;
}

void webplay_push_video(const uint8_t *px, int w, int h, int stride, int rgba, uint64_t show_ns) {
    if (!g_running || !C.active || !px || w <= 0 || h <= 0) return;
    uint64_t now = show_ns ? show_ns : plat_now_ns(), period = g_fps_now == 60 ? VIDEO_PERIOD_NS / 2 : VIDEO_PERIOD_NS;
    if (now + period / 4 < g_vid_due_ns) return;
    g_vid_due_ns += period;
    if (g_vid_due_ns + period < now || g_vid_due_ns > now + 4 * period)
        g_vid_due_ns = now;   // behind (a slower game, a pause) or another clock: no burst after it
    size_t need = (size_t)stride * h;
    plat_mutex_lock(&g_in_lock);
    if (g_vcap < need) {
        uint8_t *a = realloc(g_vq[0].px, need), *b = a ? realloc(g_vq[1].px, need) : NULL, *c = b ? realloc(g_vwork, need) : NULL;
        if (a) g_vq[0].px = a;
        if (b) g_vq[1].px = b;
        if (c) g_vwork = c, g_vcap = need;
    }
    if (g_vcap >= need) {
        add(&s_cap, 1);
        if (g_vq_n == 2) {   // the encoder has not taken the oldest: it is lost, the newer moves up
            add(&s_over, 1);
            uint8_t *t = g_vq[0].px;
            g_vq[0] = g_vq[1], g_vq[1].px = t, g_vq_n = 1;
        }
        VIn *v = &g_vq[g_vq_n++];
        memcpy(v->px, px, need);
        v->w = w, v->h = h, v->stride = stride, v->rgba = rgba, v->show = show_ns;
    }
    plat_mutex_unlock(&g_in_lock);
    plat_event_set(&g_wake);
}

int webplay_audio_wanted(void) { return g_running && C.active; }

void webplay_push_audio(const float *pcm, uint32_t frames, int channels, int rate) {
    if (!g_running || !C.active || !pcm || channels < 1 || rate != 48000) return;
    plat_mutex_lock(&g_in_lock);
    if (g_awr - g_ard + (uint64_t)frames * 2 > AUDIO_RING) g_ard = g_awr;   // the encoder fell behind: start over
    for (uint32_t i = 0; i < frames; i++) {
        float l = pcm[(size_t)i * channels], r = channels > 1 ? pcm[(size_t)i * channels + 1] : l;
        g_aring[g_awr++ % AUDIO_RING] = l;
        g_aring[g_awr++ % AUDIO_RING] = r;
    }
    plat_mutex_unlock(&g_in_lock);
}

// ---- cloudflared: found or downloaded next to the executable, started, its https address read from its output

static int to_wide(const char *s, wchar_t *w, int cap) { return MultiByteToWideChar(CP_UTF8, 0, s, -1, w, cap) > 0; }

static int exe_dir(char *out, size_t cap) {
    if (!plat_exe_path(out, cap)) return 0;
    char *cut = plat_last_sep(out);
    if (cut) *cut = 0;
    return 1;
}

static int sha256_file(const wchar_t *path, char hex[65]) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hh = NULL;
    int ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0 &&
             BCryptCreateHash(alg, &hh, NULL, 0, NULL, 0, 0) == 0;
    static uint8_t buf[1 << 16];
    DWORD n;
    while (ok && ReadFile(f, buf, sizeof buf, &n, NULL) && n) ok = BCryptHashData(hh, buf, n, 0) == 0;
    uint8_t d[32];
    ok = ok && BCryptFinishHash(hh, d, 32, 0) == 0;
    if (hh) BCryptDestroyHash(hh);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(f);
    for (int i = 0; ok && i < 32; i++) snprintf(hex + i * 2, 3, "%02x", d[i]);
    return ok;
}

// curl.exe ships with Windows 10 (1803) and 11; a hidden child with no console window.
static int run_hidden(wchar_t *cmd, DWORD wait_ms, DWORD *code) {
    STARTUPINFOW si = {sizeof si};
    si.dwFlags = STARTF_USESHOWWINDOW, si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {0};
    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return 0;
    WaitForSingleObject(pi.hProcess, wait_ms);
    GetExitCodeProcess(pi.hProcess, code);
    CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    return 1;
}

static int ensure_cloudflared(wchar_t *exe, size_t cap) {
    char dir[1024];
    wchar_t wdir[1024], tmp[1100], cmd[2600];
    if (!exe_dir(dir, sizeof dir) || !to_wide(dir, wdir, 1024)) { fail("the program's folder is unknown"); return 0; }
    _snwprintf(exe, cap, L"%ls\\cloudflared.exe", wdir);
    exe[cap - 1] = 0;
    if (GetFileAttributesW(exe) != INVALID_FILE_ATTRIBUTES) return 1;
    rt_log("stream: downloading cloudflared (%s)", CF_URL);
    _snwprintf(tmp, 1100, L"%ls\\cloudflared.exe.part", wdir);
    tmp[1099] = 0;
    DeleteFileW(tmp);
    _snwprintf(cmd, 2600, L"curl.exe -fsSL --retry 2 -o \"%ls\" \"" CF_URL "\"", tmp);
    cmd[2599] = 0;
    DWORD code = 1;
    if (!run_hidden(cmd, 300000, &code) || code) {
        DeleteFileW(tmp);
        fail(code == 1 ? "curl.exe is missing" : "cloudflared could not be downloaded (no internet?)");
        return 0;
    }
    char hex[65] = "";
    if (!sha256_file(tmp, hex) || strcmp(hex, CF_SHA256)) {
        DeleteFileW(tmp);
        rt_log("stream: cloudflared came with sha256 %s, not %s: refused", hex, CF_SHA256);
        fail("cloudflared came damaged: try again");
        return 0;
    }
    if (!MoveFileExW(tmp, exe, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp);
        fail("cloudflared could not be saved next to the program");
        return 0;
    }
    rt_log("stream: cloudflared 2026.11.2 saved next to the program (sha256 checked)");
    return 1;
}

// The link goes to the player (clipboard, notice, menu) once Cloudflare has registered the tunnel, not when cloudflared
// prints the address before it. Then its name is checked in the background: on 22/12/2026 Cloudflare's quick tunnels
// registered but their names never resolved for hours (ERR_NAME_NOT_RESOLVED in every browser, from any network,
// reproduced outside the game), and nothing on the host said so. Waiting for the name before giving the link (first
// version of this fix) held it back 41 s once Cloudflare worked again (owner, 22/12/2026: players would not understand),
// so the link comes at once and a notice says when the name still does not resolve after LINK_CHECK_S.
static void announce_link(int gen, const char *link) {
    plat_mutex_lock(&g_lock);
    if (gen != g_gen || !g_running || g_link[0]) { plat_mutex_unlock(&g_lock); return; }
    snprintf(g_link, sizeof g_link, "%s", link);
    g_state = WEBPLAY_READY;
    g_reason[0] = 0;
    int announce = g_announce;
    plat_mutex_unlock(&g_lock);
    // Not the address: it is the room's secret (whoever has it can take the free seat), and the log is what players
    // attach to public issues. The notice and the clipboard have it.
    rt_log("stream: link ready (the address is not logged: it is the room's secret)");
    if (announce) {
        plat_clipboard_set(link);
        notice_text(UI_NOTICE_STREAM_LINK, link, 20);
    }
}

typedef struct { int gen; char link[256]; } LinkCheck;

#define LINK_WAIT_REG_S 20   // cloudflared prints "Registered tunnel connection" a second or two after the address
#define LINK_CHECK_S 60      // a working quick tunnel's name resolved within 41 s of its registration (22/12/2026)
static volatile int g_cf_registered;   // the g_gen whose tunnel cloudflared registered

// Waits for the registration (LINK_WAIT_REG_S at most: another cloudflared wording), gives the link, then asks the DNS
// server for its name once a second, past this PC's cache (DNS_QUERY_BYPASS_CACHE), for LINK_CHECK_S: a log line either
// way, and a notice when it never resolves.
static void link_check_main(void *arg) {
    LinkCheck *lc = arg;
    wchar_t host[256];
    const char *h = strstr(lc->link, "://");
    h = h ? h + 3 : lc->link;
    size_t k = 0;
    for (; h[k] && h[k] != '/' && k < 255; k++) host[k] = (wchar_t)(unsigned char)h[k];
    host[k] = 0;
    for (int w = 0; w < LINK_WAIT_REG_S * 4 && g_cf_registered != lc->gen && g_running && lc->gen == g_gen; w++) Sleep(250);
    announce_link(lc->gen, lc->link);
    int secs = 0;
    for (; secs < LINK_CHECK_S && g_running && lc->gen == g_gen; secs++) {
        PDNS_RECORD rec = NULL;
        DNS_STATUS st = DnsQuery_W(host, DNS_TYPE_A, DNS_QUERY_BYPASS_CACHE | DNS_QUERY_NO_HOSTS_FILE, NULL, &rec, NULL);
        if (rec) DnsRecordListFree(rec, DnsFreeRecordList);
        if (st == 0) break;
        Sleep(1000);
    }
    if (g_running && lc->gen == g_gen) {
        if (secs < LINK_CHECK_S) rt_log("stream: the link's name resolves after %d s", secs);
        else {
            rt_log("stream: the link's name still does not resolve after %d s: Cloudflare has not published it", secs);
            notice_text(UI_NOTICE_STREAM_NO_DNS, NULL, 12);
        }
    }
    free(lc);
}

static void tunnel_reader(void *arg) {
    int gen = (int)(intptr_t)arg;
    char buf[512], line[1024], pending[256] = "";
    size_t li = 0;
    DWORD n;
    int registered = 0, errors = 0;
    uint64_t t0 = plat_now_ns();
    while (g_running && ReadFile(g_cf_pipe, buf, sizeof buf, &n, NULL) && n) {
        for (DWORD i = 0; i < n; i++) {
            if (buf[i] != '\n' && buf[i] != '\r' && li < sizeof line - 1) { line[li++] = buf[i]; continue; }
            line[li] = 0, li = 0;
            const char *u = strstr(line, "https://"), *e = u ? strstr(u, ".trycloudflare.com") : NULL;
            if (e && e - u <= 200) {
                if (pending[0]) continue;
                snprintf(pending, sizeof pending, "%.*s", (int)(e + 18 - u), u);
                LinkCheck *lc = malloc(sizeof *lc);
                if (lc) lc->gen = gen, snprintf(lc->link, sizeof lc->link, "%s", pending);
                if (!lc || !plat_thread_spawn(link_check_main, lc, "stream link check", 0)) free(lc), announce_link(gen, pending);
                continue;
            }
            // cloudflared's own errors (no address in them), so a link that never works says why
            if (strstr(line, " ERR ") && errors < 10) errors++, rt_log("stream: cloudflared: %.300s", line);
            if (registered || !strstr(line, "Registered tunnel connection")) continue;
            registered = 1;
            g_cf_registered = gen;
            rt_log("stream: tunnel registered %.1f s after start", (double)(plat_now_ns() - t0) / 1e9);
        }
    }
    if (g_running && gen == g_gen) fail("the Cloudflare tunnel stopped");
}

static int start_tunnel(const wchar_t *cf) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE r = NULL, w = NULL;
    if (!CreatePipe(&r, &w, &sa, 0)) return 0;
    SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0);
    // a job that kills cloudflared with the game, however the game ends
    g_cf_job = CreateJobObjectW(NULL, NULL);
    if (g_cf_job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION j = {0};
        j.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(g_cf_job, JobObjectExtendedLimitInformation, &j, sizeof j);
    }
    wchar_t cmd[1400];
    _snwprintf(cmd, 1400, L"\"%ls\" tunnel --no-autoupdate --url http://127.0.0.1:%d", cf, g_port);
    cmd[1399] = 0;
    STARTUPINFOW si = {sizeof si};
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW, si.wShowWindow = SW_HIDE;
    si.hStdOutput = si.hStdError = w;
    PROCESS_INFORMATION pi = {0};
    BOOL ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    CloseHandle(w);
    if (!ok) {
        CloseHandle(r);
        return 0;
    }
    if (g_cf_job) AssignProcessToJobObject(g_cf_job, pi.hProcess);
    CloseHandle(pi.hThread);
    g_cf_proc = pi.hProcess, g_cf_pipe = r;
    return plat_thread_spawn(tunnel_reader, (void *)(intptr_t)g_gen, "stream tunnel", 0);
}

static int open_server(void) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa)) return 0;
    SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == INVALID_SOCKET) return 0;
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   // only cloudflared reaches it
    a.sin_port = 0;                               // any free port: cloudflared is told which
    int len = sizeof a;
    if (bind(ls, (struct sockaddr *)&a, sizeof a) || getsockname(ls, (struct sockaddr *)&a, &len) || listen(ls, 8)) {
        closesocket(ls);
        return 0;
    }
    g_port = ntohs(a.sin_port);
    g_listen = ls;
    return 1;
}

static void start_main(void *arg) {
    (void)arg;
    wchar_t cf[1100];
    if (!ensure_cloudflared(cf, 1100)) return;
    if (!open_server()) { fail("no local port for the stream"); return; }
    g_running = 1;
    if (!plat_thread_spawn(server_main, NULL, "stream server", 0) ||
        !plat_thread_spawn(encoder_main, NULL, "stream encoder", 0) || !start_tunnel(cf)) {
        g_running = 0;
        fail("cloudflared could not be started");
        return;
    }
    rt_log("stream: server on 127.0.0.1:%d, waiting for the Cloudflare link", g_port);
}

int webplay_start(void) {
    // LAN peers bring their own local inputs; browser player 2 belongs to split-screen.
    if (ov_lansession_local()) return 0;
    plat_mutex_lock(&g_lock);
    int s = g_state;
    char link[256];
    snprintf(link, sizeof link, "%s", g_link);
    if (s == WEBPLAY_STARTING) { plat_mutex_unlock(&g_lock); return 1; }
    if (s == WEBPLAY_READY) {
        plat_mutex_unlock(&g_lock);
        plat_clipboard_set(link);
        notice_text(UI_NOTICE_STREAM_LINK, link, 20);
        return 1;
    }
    g_state = WEBPLAY_STARTING, g_reason[0] = 0, g_link[0] = 0, g_announce = 1, g_gen++;
    if (!g_wake_init) plat_event_init(&g_wake, 0, 0), g_wake_init = 1;
    plat_mutex_unlock(&g_lock);
    notice_text(UI_NOTICE_STREAM_STARTING, NULL, 8);
    if (!plat_thread_spawn(start_main, NULL, "stream start", 0)) { fail("no thread for the stream"); return 0; }
    return 1;
}

void webplay_stop(void) {
    if (g_state == WEBPLAY_OFF) return;
    g_running = 0;
    if (g_listen != INVALID_SOCKET) closesocket(g_listen), g_listen = INVALID_SOCKET;
    plat_mutex_lock(&g_send_lock);
    if (C.sock != INVALID_SOCKET) closesocket(C.sock), C.sock = INVALID_SOCKET;   // client_main ends and frees player 2
    plat_mutex_unlock(&g_send_lock);
    if (g_cf_proc) TerminateProcess(g_cf_proc, 0), CloseHandle(g_cf_proc), g_cf_proc = NULL;
    if (g_cf_job) CloseHandle(g_cf_job), g_cf_job = NULL;
    if (g_cf_pipe) CloseHandle(g_cf_pipe), g_cf_pipe = NULL;
    if (g_wake_init) plat_event_set(&g_wake);
    set_state(WEBPLAY_OFF, NULL);
    plat_mutex_lock(&g_lock);
    g_link[0] = 0;
    plat_mutex_unlock(&g_lock);
    rt_log("stream: stopped");
}

// One start, or one copy of the link, per burst of online calls: the game makes several in a row.
void webplay_online(const char *what) {
    static volatile int32_t last_s;
    int32_t now_s = (int32_t)(plat_now_ns() / 1000000000ull), was = plat_cas32(&last_s, 0, 0);
    if (was && now_s - was < 10) return;
    plat_xchg32(&last_s, now_s ? now_s : 1);
    rt_log("stream: the game asked for online play (%s): the browser stream", what);
    webplay_start();
}

int webplay_available(void) { return !ov_lansession_local(); }
int webplay_state(void) { return g_state; }
int webplay_clients(void) { return g_running && C.active ? 1 : 0; }

void webplay_link(char *out, size_t cap) {
    plat_mutex_lock(&g_lock);
    snprintf(out, cap, "%s", g_link);
    plat_mutex_unlock(&g_lock);
}

const char *webplay_reason(void) { return g_reason; }
