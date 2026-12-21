from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT = 8081

HTML_PAGE = b"""<!DOCTYPE html>
<html>
<head>
  <title>Strata OS Test Page</title>
</head>
<body>
  <h1>Strata OS Browser Connected!</h1>
  <p>Served from host port 8081 over TCP/HTTP.</p>
  <ul>
    <li>TCP handshake working</li>
    <li>HTTP GET parsed</li>
    <li>HTML rendered in Strata OS</li>
  </ul>
</body>
</html>
"""

class StrataMockHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        body = HTML_PAGE
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, fmt, *args):
        client_ip, client_port = self.client_address
        print(f"[8081] {client_ip}:{client_port} -> {fmt % args}")

if __name__ == "__main__":
    server = ThreadingHTTPServer(("0.0.0.0", PORT), StrataMockHandler)
    print(f"Strata OS mock HTTP server listening on 0.0.0.0:{PORT}...")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down mock server.")
        server.server_close()
