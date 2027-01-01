"""Try a built web flasher (.build/site) on this PC before it goes live.

Run from the repository root, or double-click "Try the new flasher on this PC.cmd"
from the upload folder:

  python tools/preview_web_flasher.py [--port 8765] [--board waveshare_p4_knob] [--no-browser]

It serves .build/site at http://localhost:<port>/ on this PC only (nothing is
uploaded and no other computer can reach it) and opens the flasher with the
board selected. Chrome and Edge allow USB serial on localhost, so a board can be
installed from the preview exactly as from the live site: same pages, scripts,
manifests and firmware files. The preview reads the site and never changes it;
the install and visit counters only count on the live site. If
.build/deploy-plan.json is there, it first says whether the site is exactly the
one prepared for upload. Close the window or press Ctrl+C to stop.
"""
import argparse
import functools
import hashlib
import http.server
import json
import os
import posixpath
import socket
import sys
import webbrowser

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SITE = os.path.join(ROOT, ".build", "site")
PLAN = os.path.join(ROOT, ".build", "deploy-plan.json")
# Served types by extension, not from the Windows registry, which can call .js text/plain and stop the page's modules.
TYPES = {
    ".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".mjs": "text/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8", ".json": "application/json", ".svg": "image/svg+xml", ".png": "image/png",
    ".jpg": "image/jpeg", ".jpeg": "image/jpeg", ".webp": "image/webp", ".gif": "image/gif", ".ico": "image/x-icon",
    ".txt": "text/plain; charset=utf-8", ".md": "text/plain; charset=utf-8", ".webmanifest": "application/manifest+json",
    ".woff2": "font/woff2", ".woff": "font/woff", ".wasm": "application/wasm", ".pdf": "application/pdf",
    ".zip": "application/zip", ".bin": "application/octet-stream",
}
# The live site's one rewrite (web/_redirects): /companion answers with the front page.
REWRITES = {"/companion": "/index.html"}


def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def compare_with_plan(site, plan_path):
    """(plan version or None, differences): the site's files against the prepared upload plan."""
    if not os.path.isfile(plan_path):
        return None, []
    with open(plan_path, encoding="utf-8") as handle:
        plan = json.load(handle)
    planned = plan.get("files") or {}
    found = {}
    for folder, _, names in os.walk(site):
        for name in names:
            full = os.path.join(folder, name)
            found[os.path.relpath(full, site).replace(os.sep, "/")] = full
    differences = ["missing " + path for path in sorted(set(planned) - set(found))]
    differences += ["not in the plan " + path for path in sorted(set(found) - set(planned))]
    for path in sorted(set(planned) & set(found)):
        size, digest = planned[path]
        if os.path.getsize(found[path]) != size or sha256_file(found[path]) != digest:
            differences.append("changed " + path)
    return plan.get("version") or "?", differences


class Handler(http.server.SimpleHTTPRequestHandler):
    """Serves the site read-only, never cached, with fixed types."""

    def guess_type(self, path):
        return TYPES.get(posixpath.splitext(path)[1].lower(), "application/octet-stream")

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        super().end_headers()

    def translate_path(self, path):
        clean = path.split("?", 1)[0].split("#", 1)[0]
        return super().translate_path(REWRITES.get(clean.rstrip("/") or clean, path))

    def do_PUT(self):
        self.send_error(405)

    do_POST = do_DELETE = do_PATCH = do_PUT

    def log_request(self, code="-", size="-"):
        if str(getattr(code, "value", code)).startswith(("4", "5")):
            sys.stderr.write("  %s %s\n" % (getattr(code, "value", code), self.requestline))

    def log_message(self, format, *args):
        pass


class Server(http.server.ThreadingHTTPServer):
    """A port another preview (or program) already listens on must fail to bind, so the next port is tried. Python's
    HTTP server sets SO_REUSEADDR, which on Windows lets a second socket bind a port in use; claim it exclusively there."""
    allow_reuse_address = os.name != "nt"

    def server_bind(self):
        if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()


def serve(site, port, tries=20):
    handler = functools.partial(Handler, directory=site)
    for candidate in range(port, port + tries):
        try:
            return Server(("127.0.0.1", candidate), handler)
        except OSError:
            continue
    raise SystemExit("Ports %d to %d are all in use. Close other previews or pass --port." % (port, port + tries - 1))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--site", default=SITE, help="the built site folder (default .build/site)")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--board", default="waveshare_p4_knob", help="board to select when the page opens ('' for none)")
    parser.add_argument("--no-browser", action="store_true", help="do not open the browser")
    options = parser.parse_args(argv)
    site = os.path.abspath(options.site)
    if not os.path.isfile(os.path.join(site, "index.html")):
        raise SystemExit("No built site in %s. Unzip the whole upload folder first, or build the site." % site)
    if os.path.isfile(PLAN):
        print("Checking that this is the site prepared for upload (this can take half a minute) ...", flush=True)
    version, differences = compare_with_plan(site, PLAN)
    if version is None:
        print("No deploy plan found; serving %s as it is." % site)
    elif differences:
        print("WARNING: this is not the site prepared for upload (%d differences):" % len(differences))
        for line in differences[:20]:
            print("  " + line)
    else:
        print("This is exactly the %s site prepared for upload." % version)
    server = serve(site, options.port)
    url = "http://localhost:%d/" % server.server_address[1]
    if options.board:
        url += "?board=%s#install" % options.board
    print()
    print("The new flasher is running on this PC only: " + url)
    print("Open it in Chrome or Edge (they allow USB serial on localhost). Nothing goes live from here.")
    print("Close this window or press Ctrl+C when you are done.", flush=True)
    if not options.no_browser:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
