#!/usr/bin/env python3
"""Sandbox main preview server (port 3000 — the port the platform preview
proxy on :81 forwards to).

Routing:
  /                     -> GullyScoreRN static web export (dist/, SPA fallback
                          to index.html for in-app routes like /Settings)
  /download/<file>      -> /home/z/my-project/download/ deliverables
  /<file>.zip|.apk|...  -> legacy root-level links (old messages linked
                          deliverables at the preview root — keep them alive
                          by also resolving bare filenames from download/)

Double-fork daemonize so it survives across tool calls.
"""
import os
import sys
import signal
import urllib.parse
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

DIST = "/home/z/my-project/GullyScoreRN/dist"
DL = "/home/z/my-project/download"
PORT = 3000
PIDFILE = "/home/z/my-project/scripts/serve_preview.pid"
LOGFILE = "/home/z/my-project/scripts/serve_preview.log"

MIME = {
    ".html": "text/html; charset=utf-8",
    ".js": "text/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".json": "application/json",
    ".png": "image/png",
    ".webp": "image/webp",
    ".jpg": "image/jpeg",
    ".ico": "image/x-icon",
    ".ttf": "font/ttf",
    ".woff": "font/woff",
    ".woff2": "font/woff2",
    ".svg": "image/svg+xml",
    ".txt": "text/plain; charset=utf-8",
    ".md": "text/plain; charset=utf-8",
    ".zip": "application/zip",
    ".apk": "application/vnd.android.package-archive",
    ".map": "application/json",
}


def daemonize():
    if os.fork() > 0:
        sys.exit(0)
    os.setsid()
    if os.fork() > 0:
        sys.exit(0)
    sys.stdout.flush()
    sys.stderr.flush()
    log = open(LOGFILE, "ab", 0)
    os.dup2(log.fileno(), 1)
    os.dup2(log.fileno(), 2)
    signal.signal(signal.SIGHUP, signal.SIG_IGN)


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        sys.stderr.write("[preview] %s - %s\n" % (self.address_string(), fmt % args))

    @staticmethod
    def _resolve(root, rel):
        """Map a URL path into root, blocking traversal. Files only."""
        rel = rel.lstrip("/")
        p = os.path.normpath(os.path.join(root, rel))
        if p == root or not p.startswith(root + os.sep):
            return None
        return p if os.path.isfile(p) else None

    def _send(self, path, download_name=None):
        try:
            size = os.path.getsize(path)
        except OSError:
            return self._404()
        ext = os.path.splitext(path)[1].lower()
        with open(path, "rb") as f:
            self.send_response(200)
            self.send_header("Content-Type", MIME.get(ext, "application/octet-stream"))
            self.send_header("Content-Length", str(size))
            self.send_header("Cache-Control", "no-store")
            if download_name:
                self.send_header(
                    "Content-Disposition", 'attachment; filename="%s"' % download_name
                )
            self.end_headers()
            while True:
                chunk = f.read(1 << 16)
                if not chunk:
                    break
                self.wfile.write(chunk)

    def _404(self):
        body = b"not found\n"
        self.send_response(404)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _route(self):
        path = urllib.parse.urlparse(self.path).path
        rel = urllib.parse.unquote(path).lstrip("/")

        # 1) /download/* deliverables
        if rel.startswith("download/"):
            p = self._resolve(DL, rel[len("download/"):])
            if p:
                return self._send(p, os.path.basename(p))
            return self._404()

        # 2) legacy root-level deliverable links (e.g. /gullyscore-sandbox-2026-11-04.zip)
        if "/" not in rel and "." in rel:
            p = self._resolve(DL, rel)
            if p:
                return self._send(p, os.path.basename(p))

        # 3) static asset from the web export
        p = self._resolve(DIST, rel)
        if p:
            return self._send(p)

        # 4) SPA fallback — in-app routes like /Settings, /Help render index.html
        if "." not in rel.rsplit("/", 1)[-1]:
            return self._send(os.path.join(DIST, "index.html"))

        return self._404()

    def do_GET(self):
        self._route()

    def do_HEAD(self):
        # minimal head support via GET routing (body suppressed by client)
        self._route()


def main():
    # stop a stale instance if any
    try:
        old = int(open(PIDFILE).read().strip())
        os.kill(old, signal.SIGKILL)
        print("killed stale server pid %d" % old)
    except Exception:
        pass
    daemonize()
    with open(PIDFILE, "w") as f:
        f.write(str(os.getpid()))
    httpd = ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
    print("preview server on :%d dist=%s" % (PORT, DIST))
    httpd.serve_forever()


if __name__ == "__main__":
    main()
