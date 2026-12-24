// H.264 through a hardware Media Foundation encoder (Windows), for the browser stream (stream_win.c). NVENC, AMF or
// Quick Sync behind Windows's own interface: no SDK of a GPU vendor, and mfplat.dll is loaded at run time (Windows N
// editions have no Media Foundation: the stream then stays VP8).
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct H264Enc H264Enc;
typedef void (*H264Out)(void *user, int key, const uint8_t *data, size_t size);   // one access unit, Annex B

// A hardware encoder for w x h at fps and kbps, low latency, no B-frames, constrained baseline; NULL (logged) when
// there is none. name gets the encoder's name for the log.
H264Enc *h264_open(int w, int h, int fps, int kbps, char *name, size_t cap);
// One NV12 picture (w * h luma then w * h / 2 interleaved chroma). The access units that come out go to out. 0, or -1
// when the encoder failed (the caller goes back to VP8).
int h264_encode(H264Enc *e, const uint8_t *nv12, int force_key, H264Out out, void *user);
int h264_set_rate(H264Enc *e, int kbps);   // 0 when the encoder took it
void h264_close(H264Enc *e);

// BGRA or RGBA (rgba) to NV12, BT.601 limited range (H.264's default colours, as a decoder shows them without a VUI).
void h264_nv12(const uint8_t *px, int stride, int w, int h, int rgba, uint8_t *out);
// WebCodecs' codec string ("avc1.PPCCLL") from the SPS of an Annex B access unit; 0 when it has none.
int h264_codec_string(const uint8_t *au, size_t size, char out[16]);
