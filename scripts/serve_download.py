#!/usr/bin/env python3
"""Daemonized static file server for download/ on 0.0.0.0:3000.
Serves the sandbox snapshot zip over the platform preview proxy (port 81 -> 3000).
Double-fork daemonize so it survives across tool calls.
"""
import os, sys, signal
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler

SERVE_DIR = "/home/z/my-project/download"
PORT = 3000
PIDFILE = "/home/z/my-project/scripts/serve_download.pid"

def daemonize():
    if os.fork() > 0:
        sys.exit(0)
    os.setsid()
    if os.fork() > 0:
        sys.exit(0)
    sys.stdout.flush(); sys.stderr.flush()
    log = open("/home/z/my-project/scripts/serve_download.log", "ab", 0)
    os.dup2(log.fileno(), 1)
    os.dup2(log.fileno(), 2)
    signal.signal(signal.SIGHUP, signal.SIG_IGN)

class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *a, **kw):
        super().__init__(*a, directory=SERVE_DIR, **kw)
    def end_headers(self):
        # let the platform proxy cache nothing; force download-friendly headers
        self.send_header("Cache-Control", "no-store")
        super().end_headers()
    def log_message(self, fmt, *args):
        sys.stderr.write("[srv] %s - %s\n" % (self.address_string(), fmt % args))

def main():
    daemonize()
    with open(PIDFILE, "w") as f:
        f.write(str(os.getpid()))
    os.chdir(SERVE_DIR)
    httpd = ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
    httpd.serve_forever()

if __name__ == "__main__":
    main()
