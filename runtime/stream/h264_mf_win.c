// H.264 for the browser stream through the GPU's own encoder, behind Windows Media Foundation (h264_mf_win.h): the
// hardware encoder MFTs (NVENC, AMF, Quick Sync) are asynchronous, so the encoder thread drives them by their events:
// a picture goes in on METransformNeedInput, access units come out on METransformHaveOutput. ChatGPT's proposal of
// 22/12/2026 (docs/ai-memory.md: the NV12 conversion and an Annex B stream decoded by WebCodecs checked outside the game).
// mfplat.dll is loaded here at run time rather than linked: Windows N editions lack it, and the program must still start.
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>   // the Media Foundation GUIDs this file uses, defined here (selectany): no mfuuid library
#include <mfapi.h>
#include <mferror.h>
#include <mfobjects.h>
#include <mftransform.h>
#include <strmif.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "h264_mf_win.h"
#include "host.h"

// codecapi.h's GUIDs are C++-shaped in mingw-w64; their values (codecapi.h, STATIC_CODECAPI_*) and ICodecAPI's IID
static const GUID k_iid_codecapi = {0x901db4c7, 0x31ce, 0x41a2, {0x85, 0xdc, 0x8f, 0xa0, 0xbf, 0x41, 0xb8, 0xda}};
static const GUID k_low_latency = {0x9c27891a, 0xed7a, 0x40e1, {0x88, 0xe8, 0xb2, 0x27, 0x27, 0xa0, 0x24, 0xee}};
static const GUID k_rate_mode = {0x1c0608e9, 0x370c, 0x4710, {0x8a, 0x58, 0xcb, 0x61, 0x81, 0xc4, 0x24, 0x23}};
static const GUID k_mean_rate = {0xf7222374, 0x2144, 0x4815, {0xb5, 0x50, 0xa3, 0x7f, 0x8e, 0x12, 0xee, 0x52}};
static const GUID k_gop = {0x95f31b26, 0x95a4, 0x41aa, {0x93, 0x03, 0x24, 0x6a, 0x7f, 0xc6, 0xee, 0xf1}};
static const GUID k_bframes = {0x8d390aac, 0xdc5c, 0x4200, {0xb5, 0x7f, 0x81, 0x4d, 0x04, 0xba, 0xba, 0xb2}};
static const GUID k_force_key = {0x398c1b98, 0x8353, 0x475a, {0x9e, 0xf2, 0x8f, 0x26, 0x5d, 0x26, 0x03, 0x45}};
enum { RATE_CBR = 0, PROFILE_BASELINE = 66 };   // a key frame every 2 s (GOP 2 * fps)

typedef HRESULT(WINAPI *MFStartupFn)(ULONG, DWORD);
typedef HRESULT(WINAPI *MFTEnumExFn)(GUID, UINT32, const MFT_REGISTER_TYPE_INFO *, const MFT_REGISTER_TYPE_INFO *,
                                     IMFActivate ***, UINT32 *);
typedef HRESULT(WINAPI *MFCreateMediaTypeFn)(IMFMediaType **);
typedef HRESULT(WINAPI *MFCreateSampleFn)(IMFSample **);
typedef HRESULT(WINAPI *MFCreateMemoryBufferFn)(DWORD, IMFMediaBuffer **);
static struct {
    int tried, ok;
    MFTEnumExFn enum_ex;
    MFCreateMediaTypeFn media_type;
    MFCreateSampleFn sample;
    MFCreateMemoryBufferFn buffer;
} M;

// mfplat.dll and MFStartup, once (the encoder thread is the only caller).
static int mf_load(void) {
    if (M.tried) return M.ok;
    M.tried = 1;
    HMODULE m = LoadLibraryW(L"mfplat.dll");
    if (!m) return 0;
    MFStartupFn start = (MFStartupFn)(void *)GetProcAddress(m, "MFStartup");
    M.enum_ex = (MFTEnumExFn)(void *)GetProcAddress(m, "MFTEnumEx");
    M.media_type = (MFCreateMediaTypeFn)(void *)GetProcAddress(m, "MFCreateMediaType");
    M.sample = (MFCreateSampleFn)(void *)GetProcAddress(m, "MFCreateSample");
    M.buffer = (MFCreateMemoryBufferFn)(void *)GetProcAddress(m, "MFCreateMemoryBuffer");
    M.ok = start && M.enum_ex && M.media_type && M.sample && M.buffer && SUCCEEDED(start(MF_VERSION, MFSTARTUP_LITE));
    return M.ok;
}

struct H264Enc {
    IMFActivate *act;
    IMFTransform *t;
    IMFMediaEventGenerator *gen;
    ICodecAPI *api;   // NULL when the encoder has none: no rate change, no forced key frame
    int w, h, fps, need, outs, provides;
    DWORD out_size;
    LONGLONG pts;
    uint8_t *hdr;   // the output type's sequence header (SPS and PPS), put before a key frame that lacks them
    size_t hdr_n;
};

static HRESULT set_u32(ICodecAPI *api, const GUID *key, ULONG v) {
    if (!api) return E_NOINTERFACE;
    VARIANT var;
    memset(&var, 0, sizeof var);
    var.vt = VT_UI4, var.ulVal = v;
    return ICodecAPI_SetValue(api, key, &var);
}

static HRESULT set_bool(ICodecAPI *api, const GUID *key, int v) {
    if (!api) return E_NOINTERFACE;
    VARIANT var;
    memset(&var, 0, sizeof var);
    var.vt = VT_BOOL, var.boolVal = v ? VARIANT_TRUE : VARIANT_FALSE;
    return ICodecAPI_SetValue(api, key, &var);
}

static IMFMediaType *video_type(const GUID *subtype, int w, int h, int bps, int fps) {
    IMFMediaType *t = NULL;
    if (FAILED(M.media_type(&t))) return NULL;
    IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
    IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, subtype);
    IMFMediaType_SetUINT64(t, &MF_MT_FRAME_SIZE, (UINT64)w << 32 | (UINT32)h);
    IMFMediaType_SetUINT64(t, &MF_MT_FRAME_RATE, (UINT64)fps << 32 | 1);
    IMFMediaType_SetUINT64(t, &MF_MT_PIXEL_ASPECT_RATIO, (UINT64)1 << 32 | 1);
    IMFMediaType_SetUINT32(t, &MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    if (bps) {
        IMFMediaType_SetUINT32(t, &MF_MT_AVG_BITRATE, (UINT32)bps);
        IMFMediaType_SetUINT32(t, &MF_MT_MPEG2_PROFILE, PROFILE_BASELINE);
    }
    return t;
}

static void read_header(H264Enc *e) {
    IMFMediaType *t = NULL;
    free(e->hdr), e->hdr = NULL, e->hdr_n = 0;
    if (FAILED(IMFTransform_GetOutputCurrentType(e->t, 0, &t))) return;
    UINT32 n = 0;
    if (SUCCEEDED(IMFMediaType_GetBlobSize(t, &MF_MT_MPEG_SEQUENCE_HEADER, &n)) && n && (e->hdr = malloc(n)))
        if (SUCCEEDED(IMFMediaType_GetBlob(t, &MF_MT_MPEG_SEQUENCE_HEADER, e->hdr, n, &n))) e->hdr_n = n;
    IMFMediaType_Release(t);
}

// The MFT made ready for w x h: asynchronous and unlocked, rate and latency set, output then input type, streaming.
static int configure(H264Enc *e, int kbps) {
    IMFAttributes *a = NULL;
    UINT32 async = 0;
    if (FAILED(IMFTransform_GetAttributes(e->t, &a))) return 0;
    IMFAttributes_GetUINT32(a, &MF_TRANSFORM_ASYNC, &async);
    if (async) IMFAttributes_SetUINT32(a, &MF_TRANSFORM_ASYNC_UNLOCK, TRUE);
    IMFAttributes_Release(a);
    if (!async) return 0;   // the hardware encoders are; the event loop below needs it
    if (FAILED(IMFTransform_QueryInterface(e->t, &IID_IMFMediaEventGenerator, (void **)&e->gen))) return 0;
    if (FAILED(IMFTransform_QueryInterface(e->t, &k_iid_codecapi, (void **)&e->api))) e->api = NULL;
    set_bool(e->api, &k_low_latency, 1);
    set_u32(e->api, &k_rate_mode, RATE_CBR);
    set_u32(e->api, &k_mean_rate, (ULONG)kbps * 1000);
    set_u32(e->api, &k_gop, (ULONG)(2 * e->fps));
    set_u32(e->api, &k_bframes, 0);
    IMFMediaType *out = video_type(&MFVideoFormat_H264, e->w, e->h, kbps * 1000, e->fps);
    if (!out) return 0;
    HRESULT hr = IMFTransform_SetOutputType(e->t, 0, out, 0);
    IMFMediaType_Release(out);
    if (FAILED(hr)) return 0;
    IMFMediaType *in = video_type(&MFVideoFormat_NV12, e->w, e->h, 0, e->fps);
    if (!in) return 0;
    hr = IMFTransform_SetInputType(e->t, 0, in, 0);
    IMFMediaType_Release(in);
    if (FAILED(hr)) return 0;
    MFT_OUTPUT_STREAM_INFO si;
    memset(&si, 0, sizeof si);
    if (FAILED(IMFTransform_GetOutputStreamInfo(e->t, 0, &si))) return 0;
    e->provides = !!(si.dwFlags & MFT_OUTPUT_STREAM_PROVIDES_SAMPLES);
    e->out_size = si.cbSize ? si.cbSize : (DWORD)(e->w * e->h * 2);
    read_header(e);
    IMFTransform_ProcessMessage(e->t, MFT_MESSAGE_COMMAND_FLUSH, 0);
    IMFTransform_ProcessMessage(e->t, MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
    IMFTransform_ProcessMessage(e->t, MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
    return 1;
}

void h264_close(H264Enc *e) {
    if (!e) return;
    if (e->t) {
        IMFTransform_ProcessMessage(e->t, MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
        IMFTransform_ProcessMessage(e->t, MFT_MESSAGE_NOTIFY_END_STREAMING, 0);
    }
    if (e->api) ICodecAPI_Release(e->api);
    if (e->gen) IMFMediaEventGenerator_Release(e->gen);
    if (e->t) IMFTransform_Release(e->t);
    if (e->act) IMFActivate_ShutdownObject(e->act), IMFActivate_Release(e->act);
    free(e->hdr);
    free(e);
}

H264Enc *h264_open(int w, int h, int fps, int kbps, char *name, size_t cap) {
    if (cap) name[0] = 0;
    HRESULT co = CoInitializeEx(NULL, COINIT_MULTITHREADED);   // this thread's COM, kept until it ends
    (void)co;
    if (!mf_load()) {
        rt_log("stream: no Media Foundation (mfplat.dll): VP8");
        return NULL;
    }
    MFT_REGISTER_TYPE_INFO in = {MFMediaType_Video, MFVideoFormat_NV12}, out = {MFMediaType_Video, MFVideoFormat_H264};
    IMFActivate **acts = NULL;
    UINT32 n = 0;
    if (FAILED(M.enum_ex(MFT_CATEGORY_VIDEO_ENCODER, MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER, &in, &out,
                         &acts, &n)) || !n) {
        rt_log("stream: no hardware H.264 encoder on this PC: VP8");
        if (acts) CoTaskMemFree(acts);
        return NULL;
    }
    H264Enc *e = NULL;
    for (UINT32 i = 0; i < n; i++) {
        WCHAR *wname = NULL;
        UINT32 len = 0;
        char tag[128] = "?";
        if (SUCCEEDED(IMFActivate_GetAllocatedString(acts[i], &MFT_FRIENDLY_NAME_Attribute, &wname, &len)) && wname) {
            WideCharToMultiByte(CP_UTF8, 0, wname, -1, tag, (int)sizeof tag, NULL, NULL);
            CoTaskMemFree(wname);
        }
        if (!e && (e = calloc(1, sizeof *e))) {
            e->w = w, e->h = h, e->fps = fps > 0 ? fps : 30;
            if (SUCCEEDED(IMFActivate_ActivateObject(acts[i], &IID_IMFTransform, (void **)&e->t)) && configure(e, kbps)) {
                e->act = acts[i], acts[i] = NULL;
                if (cap) snprintf(name, cap, "%s", tag);
                continue;
            }
            rt_log("stream: the H.264 encoder \"%s\" could not be set up for %dx%d", tag, w, h);
            if (e->t) IMFActivate_ShutdownObject(acts[i]);
            e->act = NULL, h264_close(e), e = NULL;
        }
    }
    for (UINT32 i = 0; i < n; i++)
        if (acts[i]) IMFActivate_Release(acts[i]);
    CoTaskMemFree(acts);
    if (!e) rt_log("stream: no hardware H.264 encoder took %dx%d: VP8", w, h);
    return e;
}

static int has_sps(const uint8_t *p, size_t n) {
    for (size_t i = 0; i + 3 < n; i++)
        if (p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1 && (p[i + 3] & 0x1f) == 7) return 1;
    return 0;
}

int h264_codec_string(const uint8_t *p, size_t n, char out[16]) {
    for (size_t i = 0; i + 6 < n; i++)
        if (p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1 && (p[i + 3] & 0x1f) == 7) {
            snprintf(out, 16, "avc1.%02X%02X%02X", p[i + 4], p[i + 5], p[i + 6]);   // profile, constraints, level
            return 1;
        }
    return 0;
}

// One access unit out of the encoder (METransformHaveOutput): 1, 0 when it changed its output type instead, -1 on an
// error.
static int take_output(H264Enc *e, H264Out cb, void *user) {
    MFT_OUTPUT_DATA_BUFFER ob;
    memset(&ob, 0, sizeof ob);
    IMFSample *mine = NULL;
    if (!e->provides) {
        IMFMediaBuffer *b = NULL;
        if (FAILED(M.sample(&mine)) || FAILED(M.buffer(e->out_size, &b))) {
            if (mine) IMFSample_Release(mine);
            return -1;
        }
        IMFSample_AddBuffer(mine, b);
        IMFMediaBuffer_Release(b);
        ob.pSample = mine;
    }
    DWORD status = 0;
    HRESULT hr = IMFTransform_ProcessOutput(e->t, 0, 1, &ob, &status);
    if (ob.pEvents) IMFCollection_Release(ob.pEvents);
    if (hr == MF_E_TRANSFORM_STREAM_CHANGE) {   // a new output type to take, then the units come
        if (mine) IMFSample_Release(mine);
        IMFMediaType *t = NULL;
        if (FAILED(IMFTransform_GetOutputAvailableType(e->t, 0, 0, &t))) return -1;
        hr = IMFTransform_SetOutputType(e->t, 0, t, 0);
        IMFMediaType_Release(t);
        read_header(e);
        return SUCCEEDED(hr) ? 0 : -1;
    }
    if (FAILED(hr) || !ob.pSample) {
        if (mine) IMFSample_Release(mine);
        else if (ob.pSample) IMFSample_Release(ob.pSample);
        return hr == MF_E_TRANSFORM_NEED_MORE_INPUT ? 0 : -1;
    }
    IMFMediaBuffer *b = NULL;
    int ret = -1;
    if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(ob.pSample, &b))) {
        BYTE *p = NULL;
        DWORD len = 0;
        UINT32 key = 0;
        IMFSample_GetUINT32(ob.pSample, &MFSampleExtension_CleanPoint, &key);
        if (SUCCEEDED(IMFMediaBuffer_Lock(b, &p, NULL, &len))) {
            if (key && e->hdr_n && !has_sps(p, len)) {   // SPS and PPS first: the browser's decoder needs them
                uint8_t *both = malloc(e->hdr_n + len);
                if (both) {
                    memcpy(both, e->hdr, e->hdr_n), memcpy(both + e->hdr_n, p, len);
                    cb(user, 1, both, e->hdr_n + len);
                    free(both);
                }
            } else cb(user, !!key, p, len);
            IMFMediaBuffer_Unlock(b);
            e->outs++;
            ret = 1;
        }
        IMFMediaBuffer_Release(b);
    }
    IMFSample_Release(ob.pSample);   // the encoder's own, or mine
    return ret;
}

// One event of the encoder, without waiting: 1 handled, 0 none, -1 failed.
static int poll_event(H264Enc *e, H264Out cb, void *user) {
    IMFMediaEvent *ev = NULL;
    HRESULT hr = IMFMediaEventGenerator_GetEvent(e->gen, MF_EVENT_FLAG_NO_WAIT, &ev);
    if (hr == MF_E_NO_EVENTS_AVAILABLE) return 0;
    if (FAILED(hr) || !ev) return -1;
    MediaEventType type = MEUnknown;
    HRESULT st = S_OK;
    IMFMediaEvent_GetType(ev, &type);
    IMFMediaEvent_GetStatus(ev, &st);
    IMFMediaEvent_Release(ev);
    if (FAILED(st)) return -1;
    if (type == METransformNeedInput) e->need++;
    else if (type == METransformHaveOutput && take_output(e, cb, user) < 0) return -1;
    return 1;
}

int h264_encode(H264Enc *e, const uint8_t *nv12, int force_key, H264Out cb, void *user) {
    if (!e) return -1;
    if (force_key) set_u32(e->api, &k_force_key, 1);
    ULONGLONG t0 = GetTickCount64();
    while (!e->need) {   // the encoder asks for a picture once it has room
        int r = poll_event(e, cb, user);
        if (r < 0) return -1;
        if (!r) {
            if (GetTickCount64() - t0 > 250) {
                rt_log("stream: the H.264 encoder asked for no picture in 250 ms");
                return -1;
            }
            Sleep(1);
        }
    }
    DWORD size = (DWORD)(e->w * e->h * 3 / 2);
    IMFMediaBuffer *b = NULL;
    IMFSample *s = NULL;
    BYTE *p = NULL;
    if (FAILED(M.buffer(size, &b))) return -1;
    if (FAILED(IMFMediaBuffer_Lock(b, &p, NULL, NULL))) {
        IMFMediaBuffer_Release(b);
        return -1;
    }
    memcpy(p, nv12, size);
    IMFMediaBuffer_Unlock(b);
    IMFMediaBuffer_SetCurrentLength(b, size);
    if (FAILED(M.sample(&s))) {
        IMFMediaBuffer_Release(b);
        return -1;
    }
    IMFSample_AddBuffer(s, b);
    IMFMediaBuffer_Release(b);
    LONGLONG frame_100ns = 10000000ll / e->fps;
    IMFSample_SetSampleTime(s, e->pts * frame_100ns);
    IMFSample_SetSampleDuration(s, frame_100ns);
    e->pts++;
    HRESULT hr = IMFTransform_ProcessInput(e->t, 0, s, 0);
    IMFSample_Release(s);
    if (FAILED(hr)) return -1;
    e->need--;
    // its access unit, usually within a few ms with low latency on; a late one goes out with the next picture
    int outs = e->outs;
    t0 = GetTickCount64();
    while (e->outs == outs && GetTickCount64() - t0 < 40) {
        int r = poll_event(e, cb, user);
        if (r < 0) return -1;
        if (!r) Sleep(1);
    }
    return 0;
}

int h264_set_rate(H264Enc *e, int kbps) { return e && SUCCEEDED(set_u32(e->api, &k_mean_rate, (ULONG)kbps * 1000)) ? 0 : -1; }

void h264_nv12(const uint8_t *px, int stride, int w, int h, int rgba, uint8_t *out) {
    int ri = rgba ? 0 : 2, bi = rgba ? 2 : 0;
    uint8_t *uv = out + (size_t)w * h;
    for (int y = 0; y < h; y++) {
        const uint8_t *row = px + (size_t)y * stride;
        uint8_t *yr = out + (size_t)y * w;
        for (int x = 0; x < w; x++) {
            int r = row[x * 4 + ri], g = row[x * 4 + 1], b = row[x * 4 + bi];
            yr[x] = (uint8_t)(((66 * r + 129 * g + 25 * b + 128) >> 8) + 16);
        }
        if ((y & 1) || y + 1 >= h) continue;
        const uint8_t *r2 = row + stride;
        uint8_t *c = uv + (size_t)(y >> 1) * w;
        for (int x = 0; x + 1 < w; x += 2) {
            int r = (row[x * 4 + ri] + row[x * 4 + 4 + ri] + r2[x * 4 + ri] + r2[x * 4 + 4 + ri]) >> 2;
            int g = (row[x * 4 + 1] + row[x * 4 + 5] + r2[x * 4 + 1] + r2[x * 4 + 5]) >> 2;
            int b = (row[x * 4 + bi] + row[x * 4 + 4 + bi] + r2[x * 4 + bi] + r2[x * 4 + 4 + bi]) >> 2;
            c[x] = (uint8_t)(((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128);
            c[x + 1] = (uint8_t)(((112 * r - 94 * g - 18 * b + 128) >> 8) + 128);
        }
    }
}
