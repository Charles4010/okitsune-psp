"""Local HTTP server: decode OGG files to s16le stereo PCM using Edge WebAudio.

Usage:
    OKITSUNE_AUDIO_ROOT=/path/to/audio python pcm_server.py [--all-se|--missing-se] [bgm/x.ogg ...]
Output: $OKITSUNE_AUDIO_ROOT/pcm/<relpath>.pcm
The server needs Edge/Chromium for WebAudio decoding; see psp/docs/DATA_PIPELINE.md.
"""
import http.server
import json
import os
import sys
import threading
import urllib.parse

AUDIO_ROOT = os.environ.get('OKITSUNE_AUDIO_ROOT', '')
if not AUDIO_ROOT:
    raise SystemExit('Set OKITSUNE_AUDIO_ROOT to the data/audio directory of your game/memstick layout')
OUT_ROOT = os.path.join(AUDIO_ROOT, 'pcm')
PORT = 8765

FILES = []           # list of 'bgm/xxx.ogg' relative paths
DONE = threading.Event()
LOG = []


PAGE = r'''<!doctype html><meta charset=utf-8><title>pcm convert</title>
<pre id=log>start</pre>
<script>
const log = (s) => { document.getElementById('log').textContent += '\n' + s; console.log(s); };
(async () => {
  log('fetching list');
  const files = await (await fetch('/list')).json();
  log('files: ' + files.length);
  for (const f of files) {
    try {
      const r = await fetch('/ogg?f=' + encodeURIComponent(f));
      if (!r.ok) { log('ERR fetch ' + f); await fetch('/err?f=' + encodeURIComponent(f) + '&m=fetch'); continue; }
      const ab = await r.arrayBuffer();
      const ctx = new OfflineAudioContext(1, 1, 44100);
      const ad = await ctx.decodeAudioData(ab);
      const n = ad.length, ch = ad.numberOfChannels;
      const L = ad.getChannelData(0), R = ch > 1 ? ad.getChannelData(1) : L;
      const buf = new Int16Array(n * 2);
      for (let i = 0; i < n; i++) {
        let l = L[i], rr = R[i];
        l = l > 1 ? 1 : l < -1 ? -1 : l;
        rr = rr > 1 ? 1 : rr < -1 ? -1 : rr;
        buf[i * 2] = Math.round(l * 32767);
        buf[i * 2 + 1] = Math.round(rr * 32767);
      }
      const pr = await fetch('/pcm?f=' + encodeURIComponent(f), { method: 'POST', body: buf.buffer });
      if (!pr.ok) { log('ERR post ' + f); await fetch('/err?f=' + encodeURIComponent(f) + '&m=post'); continue; }
      log('ok ' + f + ' ' + ad.length + ' frames ' + ad.sampleRate + 'Hz ch' + ch);
    } catch (e) {
      log('EXC ' + f + ' ' + e);
      await fetch('/err?f=' + encodeURIComponent(f) + '&m=' + encodeURIComponent(String(e)));
    }
    await new Promise(r => setTimeout(r, 50));
  }
  await fetch('/done');
  log('ALL DONE');
})();
</script>
'''


class H(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, fmt, *args):
        pass

    def _send(self, code, ctype, data):
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Connection', 'close')
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        q = urllib.parse.parse_qs(u.query)
        if u.path == '/':
            self._send(200, 'text/html; charset=utf-8', PAGE.encode('utf-8'))
        elif u.path == '/list':
            self._send(200, 'application/json', json.dumps(FILES).encode())
        elif u.path == '/ogg':
            f = q.get('f', [''])[0]
            p = os.path.join(AUDIO_ROOT, f.replace('/', os.sep))
            if not os.path.isfile(p):
                self._send(404, 'text/plain', b'no such file')
                return
            with open(p, 'rb') as fh:
                data = fh.read()
            self._send(200, 'application/octet-stream', data)
        elif u.path == '/err':
            f = q.get('f', [''])[0]
            m = q.get('m', [''])[0]
            print('ERR', f, m, flush=True)
            self._send(200, 'text/plain', b'ok')
        elif u.path == '/done':
            print('DONE received', flush=True)
            DONE.set()
            self._send(200, 'text/plain', b'ok')
        else:
            self._send(404, 'text/plain', b'?')

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        q = urllib.parse.parse_qs(u.query)
        ln = int(self.headers.get('Content-Length', '0'))
        data = self.rfile.read(ln)
        if u.path == '/pcm':
            f = q.get('f', [''])[0]
            rel = f[:-4] if f.lower().endswith('.ogg') else f
            out = os.path.join(OUT_ROOT, rel.replace('/', os.sep) + '.pcm')
            os.makedirs(os.path.dirname(out), exist_ok=True)
            with open(out, 'wb') as fh:
                fh.write(data)
            print('PCM', out, len(data), flush=True)
            self._send(200, 'text/plain', b'ok')
        else:
            self._send(404, 'text/plain', b'?')


def main():
    global FILES
    if len(sys.argv) > 1 and sys.argv[1] == '--all-se':
        d = os.path.join(AUDIO_ROOT, 'se')
        FILES = ['se/' + f for f in sorted(os.listdir(d)) if f.lower().endswith('.ogg')]
    elif len(sys.argv) > 1 and sys.argv[1] == '--missing-se':
        d = os.path.join(AUDIO_ROOT, 'se')
        outd = os.path.join(OUT_ROOT, 'se')
        FILES = []
        for f in sorted(os.listdir(d)):
            if not f.lower().endswith('.ogg'):
                continue
            pcm = os.path.join(outd, f[:-4] + '.pcm')
            if not os.path.exists(pcm) or os.path.getsize(pcm) == 0:
                FILES.append('se/' + f)
    else:
        FILES = sys.argv[1:] or ['bgm/okitsune_title.ogg', 'se/Okitune_CN.ogg']
    os.makedirs(OUT_ROOT, exist_ok=True)
    srv = http.server.ThreadingHTTPServer(('127.0.0.1', PORT), H)
    srv.daemon_threads = True
    print('serving on %d for %d files' % (PORT, len(FILES)), flush=True)
    th = threading.Thread(target=srv.serve_forever, daemon=True)
    th.start()
    DONE.wait(timeout=1800)
    print('server exit', flush=True)
    srv.shutdown()


if __name__ == '__main__':
    main()
