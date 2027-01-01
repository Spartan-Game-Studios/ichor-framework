"""Opens a web build in headless Chrome and waits until the app shows a text.

    python3 check.py CHROME FOLDER TEXT

Chrome's own --dump-dom is too early: it copies the page before the app has drawn.
"""
import functools
import http.server
import json
import os
import queue
import shutil
import subprocess
import sys
import tempfile
import threading
import time

chrome, folder, text = sys.argv[1:]
reports = queue.Queue()
SECONDS = 30

# The app runs in a frame of this page, which sends back what the app shows. The app draws its
# buttons and fields as HTML too, for screen readers.
PAGE = b"""<!doctype html><iframe id="app" src="/" width="460" height="700"></iframe><script>
setInterval(() => {
  const page = app.contentDocument
  fetch('/report', { method: 'POST', body: JSON.stringify({
    shown: page.querySelector('#access')?.innerHTML ?? '', error: page.querySelector('#error')?.textContent ?? '' }) })
}, 250)
</script>"""


class Handler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.path != "/check":
            return super().do_GET()
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.send_header("Content-Length", str(len(PAGE)))
        self.end_headers()
        self.wfile.write(PAGE)

    def do_POST(self):
        reports.put(json.loads(self.rfile.read(int(self.headers["Content-Length"]))))
        self.send_response(204)
        self.end_headers()


def problem():
    end, last = time.monotonic() + SECONDS, "the page did not load"
    while (left := end - time.monotonic()) > 0:
        try:
            report = reports.get(timeout=left)
        except queue.Empty:
            break
        if report["error"]:
            return f"the app says: {report['error']}"
        if text in report["shown"]:
            return None
        last = f"the app shows: {report['shown'] or 'nothing'}"
    return f"no '{text}' after {SECONDS} seconds; {last}"


server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Handler, directory=folder))
threading.Thread(target=server.serve_forever, daemon=True).start()
profile = tempfile.mkdtemp()
browser = subprocess.Popen(
    # The debugging port only keeps Chrome open; nothing connects to it.
    [chrome, "--headless", "--remote-debugging-port=0", f"--user-data-dir={profile}", "--no-first-run",
     *(["--no-sandbox"] if "CI" in os.environ else []), "--window-size=500,760",
     f"http://127.0.0.1:{server.server_port}/check"],
    stderr=subprocess.DEVNULL)
try:
    why = problem()
finally:
    browser.terminate()
    browser.wait()
    shutil.rmtree(profile, ignore_errors=True)
if why:
    sys.exit(why)
print(f"the app shows '{text}'")
