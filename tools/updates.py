"""A server for trying the updater in the emulator: python tools/updates.py FOLDER [fault]. In a test build "set local 1" looks here.

Serves the folder on 127.0.0.1:8123. Faults: cut (the line breaks every 5 MB), nocut (it breaks and will not go on from the middle),
bad (one byte is wrong), short (the file ends early), long, gone (404), slow, whole (slow, and it hands out no parts), hang (nothing comes any more after 3 MB), forged (a changed note).
"""
import http.server
import os
import re
import sys
import time

ROOT, FAULT = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else ''


class H(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def do_GET(self):
        path = os.path.join(ROOT, os.path.basename(self.path))
        note = path.endswith('.txt')
        if not os.path.exists(path) or (FAULT == 'gone' and not note):
            return self.send_error(404)
        d = open(path, 'rb').read()
        if note and FAULT == 'forged':
            d = d.replace(b'example.com', b'example.org', 1)
        m = re.match(r'bytes=(\d+)-(\d*)', self.headers.get('Range', ''))
        part = bool(m) and FAULT not in ('nocut', 'whole')
        at = int(m[1]) if part else 0
        if not note:
            if FAULT == 'bad':
                d = d[:9000000] + bytes([d[9000000] ^ 1]) + d[9000001:]
            if FAULT == 'short':
                d = d[:-1000]
            if FAULT == 'long':
                d += b'x' * 1000
        end = min(int(m[2]) + 1, len(d)) if part and m[2] else len(d)
        self.send_response(206 if part else 200)
        self.send_header('Content-Length', str(end - at))
        if part:
            self.send_header('Content-Range', 'bytes %d-%d/%d' % (at, end - 1, len(d)))
        self.end_headers()
        d = d[at:end]
        try:
            for k in range(0, len(d), 65536):
                self.wfile.write(d[k:k + 65536])
                if note:
                    continue
                if FAULT in ('cut', 'nocut') and k > 5000000:
                    if FAULT == 'cut' or not H.once:
                        H.once = True
                        self.wfile.flush(); self.connection.shutdown(2)
                        return
                if FAULT in ('slow', 'whole'):
                    time.sleep(.05)
                if FAULT == 'hang' and k > 3000000:
                    time.sleep(600)
        except OSError:
            pass

    once = False

    def log_message(self, f, *a):
        print(f % a, self.headers.get('Range', '') if self.headers else '', flush=True)


http.server.ThreadingHTTPServer(('127.0.0.1', 8123), H).serve_forever()
