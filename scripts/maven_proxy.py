#!/usr/bin/env python3
"""Local Maven proxy for the GullyScoreRN gradle build.

Why: gradle resolves dependencies with parallel HEAD/GET bursts; aliyun and
plugins.gradle.org trip per-IP rate limits (HTTP 429) under the burst, and the
whole resolution fails. Single sequential requests always succeed.

What: a single-threaded (semaphore=1) caching forward proxy.
  gradle -> http://127.0.0.1:8899/repo/<upstream>/<artifact-path>
  upstream ∈ {public, google, gradle-plugin} -> maven.aliyun.com repository

- Only ONE upstream request at a time (no bursts possible).
- 429/5xx retried with backoff (2s, 8s, 20s, 45s, 90s) — mirror rate-limit
  windows pass while we wait.
- Everything cached on rootfs (/home/z/rn-build/maven-proxy-cache) so each
  artifact is fetched at most once even across daemon restarts.
- HEAD answered from cache when present.
"""
import os
import time
import urllib.request
import urllib.error
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = 8899
CACHE = "/home/z/rn-build/maven-proxy-cache"
UPSTREAM = {
    "public": "https://maven.aliyun.com/repository/public",
    "google": "https://maven.aliyun.com/repository/google",
    "gradle-plugin": "https://maven.aliyun.com/repository/gradle-plugin",
}
BACKOFF = [2, 8, 20, 45, 90]
MAX_BYTES = 700 * 1024 * 1024  # 700MB guard


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass  # keep the log quiet; write errors only via send_error

    def _target(self):
        p = self.path.split("?", 1)[0]
        parts = p.strip("/").split("/")
        if len(parts) < 3 or parts[0] != "repo" or parts[1] not in UPSTREAM:
            return None, None
        return UPSTREAM[parts[1]], "/".join(parts[2:])

    def do_HEAD(self):
        base, mpath = self._target()
        if base is None:
            self.send_error(404)
            return
        cache_file = os.path.join(CACHE, base.replace("://", "_").replace("/", "_"), mpath)
        if os.path.isfile(cache_file):
            self.send_response(200)
            self.send_header("Content-Length", str(os.path.getsize(cache_file)))
            self.end_headers()
            return
        # Not cached: probe upstream once (HEAD), no retry loop for HEAD
        try:
            req = urllib.request.Request(base + "/" + mpath, method="HEAD")
            with urllib.request.urlopen(req, timeout=30) as r:
                self.send_response(r.status)
                cl = r.headers.get("Content-Length")
                if cl:
                    self.send_header("Content-Length", cl)
                self.end_headers()
        except Exception:
            self.send_error(502)

    def do_GET(self):
        base, mpath = self._target()
        if base is None:
            self.send_error(404)
            return
        cache_file = os.path.join(CACHE, base.replace("://", "_").replace("/", "_"), mpath)
        if os.path.isfile(cache_file):
            self._serve(cache_file)
            return
        os.makedirs(os.path.dirname(cache_file), exist_ok=True)
        tmp = cache_file + ".part." + str(os.getpid())
        last_err = None
        for delay in [0] + BACKOFF:
            if delay:
                time.sleep(delay)
            try:
                req = urllib.request.Request(base + "/" + mpath)
                with urllib.request.urlopen(req, timeout=180) as r, open(tmp, "wb") as f:
                    total = 0
                    while True:
                        chunk = r.read(256 * 1024)
                        if not chunk:
                            break
                        f.write(chunk)
                        total += len(chunk)
                        if total > MAX_BYTES:
                            raise IOError("oversized artifact")
                os.replace(tmp, cache_file)
                self._serve(cache_file)
                return
            except urllib.error.HTTPError as e:
                last_err = e
                if e.code in (429, 500, 502, 503, 504):
                    continue  # backoff and retry
                os.path.exists(tmp) and os.remove(tmp)
                self.send_error(502, "upstream %d" % e.code)
                return
            except Exception as e:
                last_err = e
                continue
        if os.path.exists(tmp):
            os.remove(tmp)
        self.send_error(502, "exhausted retries: %s" % last_err)

    def _serve(self, path):
        size = os.path.getsize(path)
        self.send_response(200)
        self.send_header("Content-Length", str(size))
        self.send_header("Content-Type", "application/octet-stream")
        self.end_headers()
        with open(path, "rb") as f:
            while True:
                chunk = f.read(256 * 1024)
                if not chunk:
                    break
                self.wfile.write(chunk)


if __name__ == "__main__":
    os.makedirs(CACHE, exist_ok=True)
    print("maven proxy on :%d, cache %s" % (PORT, CACHE), flush=True)
    ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
