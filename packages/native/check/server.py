"""A server for check.c, on port 4431 of this computer only. Some of its answers are wrong on purpose."""
import gzip
import http.server


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *_):
        pass

    def answer(self, code, body=b"", **headers):
        self.send_response(code)
        for name, value in headers.items():
            self.send_header(name.replace("_", "-"), value)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def handle_any(self):
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        path = self.path
        if path.startswith("/echo"):
            head = f"{self.command} {path}\n" + "".join(f"{k}: {v}\n" for k, v in self.headers.items()) + "\n"
            self.answer(200, head.encode() + body, X_Test="a: b", Set_Cookie="k=v")
        elif path == "/moved":
            self.answer(302, b"x", Location="/echo?moved")
        elif path == "/404":
            self.answer(404, "nö".encode())
        elif path == "/empty":
            self.answer(204)
        elif path == "/gzip":
            self.answer(200, gzip.compress(b"unpacked"), Content_Encoding="gzip")
        elif path == "/large":
            self.answer(200, b"a" * (20 << 20))
        elif path == "/too-large":
            self.send_response(200)
            self.send_header("Content-Length", str(70 << 20))
            self.end_headers()
            try:
                for _ in range(70):
                    self.wfile.write(b"b" * (1 << 20))
            except OSError:
                self.close_connection = True
        elif path == "/hang-up":
            self.close_connection = True
            self.connection.close()
        else:
            self.answer(200, b"ok")

    do_GET = do_POST = do_PUT = do_PATCH = do_DELETE = do_HEAD = handle_any


http.server.ThreadingHTTPServer(("127.0.0.1", 4431), Handler).serve_forever()
