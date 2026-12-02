# The browser side of tests/test_webplay_linux.py: starts ./harness, connects like the page does (HTTP, WebSocket, the 13-byte input packet),
# decodes the VP8 and Opus it receives with PyAV and checks the picture, the tone, the input, a second browser and the stop.
import socket, base64, os, struct, subprocess, time, re, sys, hashlib
import numpy as np, av

def read_exact(s, n):
    b = b''
    while len(b) < n:
        c = s.recv(n - len(b))
        if not c: raise EOFError
        b += c
    return b

def ws_recv(s):
    h = read_exact(s, 2); op = h[0] & 15; ln = h[1] & 127
    if ln == 126: ln = struct.unpack('>H', read_exact(s, 2))[0]
    elif ln == 127: ln = struct.unpack('>Q', read_exact(s, 8))[0]
    return op, read_exact(s, ln)

def ws_send(s, payload, op=2):
    mask = os.urandom(4); ln = len(payload)
    hdr = bytes([0x80 | op])
    if ln < 126: hdr += bytes([0x80 | ln])
    elif ln < 65536: hdr += bytes([0x80 | 126]) + struct.pack('>H', ln)
    else: hdr += bytes([0x80 | 127]) + struct.pack('>Q', ln)
    s.sendall(hdr + mask + bytes(b ^ mask[i & 3] for i, b in enumerate(payload)))

def connect(port):
    s = socket.create_connection(('127.0.0.1', port), timeout=5)
    key = base64.b64encode(os.urandom(16)).decode()
    s.sendall(f'GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n'.encode())
    resp = b''
    while b'\r\n\r\n' not in resp: resp += s.recv(1)
    want = base64.b64encode(hashlib.sha1((key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest()).decode()
    return s, resp.decode(), want

ok = True
def check(name, cond, detail=''):
    global ok
    print(('PASS ' if cond else 'FAIL ') + name + (' -- ' + str(detail) if detail else ''))
    ok &= bool(cond)

log = open('harness.log', 'w')
print('harness:', os.name)
exe = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'harness.exe' if os.name == 'nt' else 'harness')
p = subprocess.Popen([exe, '14'], stdout=log, stderr=subprocess.STDOUT)
port = None
for _ in range(100):
    time.sleep(0.1)
    m = re.search(r'server on 127.0.0.1:(\d+)', open('harness.log').read())
    if m: port = int(m.group(1)); break
check('server started and published a port', port, port)
txt = open('harness.log').read()
time.sleep(0.5); txt = open('harness.log').read()
check('cloudflared link read from its output', 'link ready: https://fake-test-words.trycloudflare.com' in txt)
check('link copied to the clipboard', 'CLIPBOARD: https://fake-test-words.trycloudflare.com' in txt)

s = socket.create_connection(('127.0.0.1', port), timeout=5)
s.sendall(b'GET / HTTP/1.1\r\nHost: x\r\n\r\n'); page = s.recv(65536)
for _ in range(20):
    try:
        more = s.recv(65536)
        if not more: break
        page += more
    except Exception: break
check('page served', b'200 OK' in page and b'VideoDecoder' in page and b'Orbitals PC Recomp' in page, len(page))

ws, resp, want = connect(port)
check('websocket handshake', '101' in resp.split('\r\n')[0] and want in resp)
ws.settimeout(5)
vid, aud, hello = [], [], None
vctx = av.CodecContext.create('vp8', 'r')
frames = []
t0 = time.time(); sent_input = False; last_in = 0
while time.time() - t0 < 7:
    now = time.time()
    if now - t0 > 2 and now - last_in > 0.008:
        last_in = now
        pkt = struct.pack('<BIhhhh', 0x11, 0x0001 | 0x0400 | 0x2000, 20000, -15000, 0, 32000)
        ws_send(ws, pkt); sent_input = True
    try:
        op, d = ws_recv(ws)
    except socket.timeout:
        continue
    if op != 2: continue
    if d[0] == 3: hello = d
    elif d[0] == 1:
        kf = d[1] & 1; w, h = struct.unpack('<HH', d[2:6])
        vid.append((kf, w, h, len(d) - 10))
        try:
            for f in vctx.decode(av.Packet(d[10:])): frames.append((time.time() - t0, f.to_ndarray(format='rgb24')))
        except Exception as e:
            if len(frames) == 0 and len(vid) > 3: print('decode error', e)
    elif d[0] == 2: aud.append(d)
check('hello message (player 2, layout automatic)', hello is not None and list(hello[:3]) == [3, 1, 0], hello)
check('first video frame is a key frame at 1280x720', vid and vid[0][0] == 1 and vid[0][1:3] == (1280, 720), vid[:1])
check('video rate near 30 fps', 25 * 7 * 0.6 < len(vid) < 40 * 7, f'{len(vid)} frames in 7 s')
kbps = sum(v[3] for v in vid) * 8 / 7 / 1000
print(f'     video: {len(vid)} frames, {kbps:.0f} kb/s, key frames {sum(v[0] for v in vid)}')
check('frames decode with libav', len(frames) > 20, len(frames))
if frames:
    arr = frames[len(frames) // 2][1]
    check('decoded size is 1280x720', arr.shape == (720, 1280, 3), arr.shape)
    r, g, b = [int(x) for x in arr[600, 320]]
    check('gradient colours survive scaling and VP8', abs(r - 64) < 14 and abs(g - 212) < 14 and abs(b - 40) < 22, (r, g, b))
    # the moving white square: x in the source = (f*20)%1700, so in the picture 2/3 of that; find it in two frames far apart
    def square_x(a):
        row = a[330].astype(int).sum(axis=1)
        xs = np.where(row > 700)[0]
        return int(xs.min()) if len(xs) else -1
    k = len(frames) // 3
    xa, xb = square_x(frames[k][1]), square_x(frames[k + 6][1])   # 6 frames apart: the square moves 20 px a frame in the source, 13 in the picture (it wraps every 85)
    check('the white square is found and it moves', xa >= 0 and xb >= 0 and xa != xb, (xa, xb))
check('audio packets arrive (about 50 a second)', 200 < len(aud) < 500, len(aud))
actx = av.CodecContext.create('libopus', 'r'); actx.sample_rate = 48000; actx.layout = 'stereo'
pcm = []
for d in aud[:150]:
    try:
        for f in actx.decode(av.Packet(d[8:])): pcm.append(f.to_ndarray())
    except Exception as e:
        print('opus decode error', e); break
if pcm:
    x = np.concatenate(pcm, axis=1)[0].astype(np.float32)[::2]   # packed stereo: L R L R, take the left channel
    if x.size > 20000:
        x = x[:48000]
        sp = np.abs(np.fft.rfft(x * np.hanning(len(x)))); fr = np.fft.rfftfreq(len(x), 1 / 48000)
        peak = fr[int(np.argmax(sp))]
        check('opus decodes to the 440 Hz tone', abs(peak - 440) < 15, f'{peak:.0f} Hz')
    else: check('opus decoded enough samples', False, x.size)
else: check('opus decoded', False)
time.sleep(0.4)
# a second browser while the first is connected
try:
    s2, resp2, _ = connect(port); check('a second browser is refused with 503', '503' in resp2.split('\r\n')[0], resp2.split('\r\n')[0])
except Exception as e:
    check('a second browser is refused with 503', False, e)
ws.close()
time.sleep(1.5)
p.wait(timeout=30)
txt = open('harness.log').read()
m = re.findall(r'PAD: buttons=(\w+) lx=(-?\d+) ly=(-?\d+) rx=(-?\d+) ry=(-?\d+)', txt)
print('     pad lines:', m[:3])
good = [x for x in m if x[0] == 'ffffffffffffffff' or int(x[0], 16) & 0x2401 == 0x2401]
check('the browser input reaches webplay_pad (A, +, d-pad left; sticks)', any((int(b, 16) & 0x2401) == 0x2401 and int(lx) == 20000 and int(ly) == -15000 and int(ry) == 32000 for b, lx, ly, rx, ry in m), m[-1:] )
check('stick-as-button bits: left stick right (18) and right stick up (21) set, down (19) not set at -15000', any((int(b, 16) >> 18) & 1 and not (int(b, 16) >> 19) & 1 and (int(b, 16) >> 21) & 1 for b, *_ in m))
check('the browser leaving is logged', 'the browser left' in txt)
check('stop is clean', 'after stop state=0' in txt, txt.strip().splitlines()[-2:])
print('ALL PASS' if ok else 'SOME FAILED')
sys.exit(0 if ok else 1)
