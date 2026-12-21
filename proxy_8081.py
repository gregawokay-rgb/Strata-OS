from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse
import urllib.request
import urllib.error

LISTEN_PORT = 8081
DEFAULT_TARGET_HOST = "127.0.0.1"
DEFAULT_TARGET_PORT = 80


def build_target_url(raw_path: str, host_header: str | None) -> str:
    # If the browser sends a full URL like "http://example.com/foo", use it directly
    if raw_path.startswith("http://") or raw_path.startswith("https://"):
        return raw_path

    # Normalize leading slash
    if not raw_path.startswith("/"):
        raw_path = "/" + raw_path

    # If Host header specifies a hostname/IP (not 10.0.2.2 or localhost), forward to it on port 80
    target_host = DEFAULT_TARGET_HOST
    target_port = DEFAULT_TARGET_PORT
    if host_header:
        hostname = host_header.split(":")[0].strip()
        if hostname and hostname not in ("10.0.2.2", "localhost", "127.0.0.1", "0.0.0.0"):
            target_host = hostname

    if target_port == 80:
        return f"http://{target_host}{raw_path}"
    return f"http://{target_host}:{target_port}{raw_path}"


class Port80RelayHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        host_header = self.headers.get("Host")
        target_url = build_target_url(self.path, host_header)

        try:
            req = urllib.request.Request(
                target_url,
                headers={"User-Agent": "Strata-OS-Browser/1.0"},
                method="GET",
            )
            with urllib.request.urlopen(req, timeout=8) as resp:
                body = resp.read()
                status = resp.status
                content_type = resp.headers.get("Content-Type", "text/html; charset=utf-8")

        except urllib.error.HTTPError as e:
            body = e.read() or f"HTTP {e.code} {e.reason}".encode("utf-8")
            status = e.code
            content_type = e.headers.get("Content-Type", "text/html; charset=utf-8")

        except Exception as e:
            msg = f"<h1>Proxy Error (Port 80)</h1><p>Target: {target_url}</p><pre>{e}</pre>"
            body = msg.encode("utf-8")
            status = 502
            content_type = "text/html; charset=utf-8"

        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, fmt, *args):
        client_ip, client_port = self.client_address
        print(f"[8081->80] {client_ip}:{client_port} -> {fmt % args}")


if __name__ == "__main__":
    server = ThreadingHTTPServer(("0.0.0.0", LISTEN_PORT), Port80RelayHandler)
    print(f"Strata OS port-80 relay listening on 0.0.0.0:{LISTEN_PORT}...")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopping relay server.")
        server.server_close()
