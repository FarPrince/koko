# Temporary: a file server that answers byte ranges, as the map server does
import http.server, os, re, sys
class H(http.server.BaseHTTPRequestHandler):
    def send(self, body):
        path = os.path.join(sys.argv[1], os.path.basename(self.path))
        if not os.path.isfile(path):
            self.send_response(404); self.end_headers(); return
        data = open(path, "rb").read()
        m = re.match(r"bytes=(\d+)-(\d+)", self.headers.get("Range") or "")
        if m:
            data = data[int(m[1]):int(m[2]) + 1]
        self.send_response(206 if m else 200)
        self.send_header("Content-Length", str(len(data))); self.end_headers()
        print("SERVED", self.command, self.path, self.headers.get("Range"), len(data), file=sys.stderr, flush=True)
        if body: self.wfile.write(data)
    def do_GET(self): self.send(True)
    def do_HEAD(self): self.send(False)
http.server.ThreadingHTTPServer(("127.0.0.1", 8765), H).serve_forever()
