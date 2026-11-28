"""HTTP CONNECT proxy tunnel used as an ssh(1) ProxyCommand.

Some environments only permit outbound HTTPS through a local HTTP proxy, so
SSH-over-443 must be tunnelled with CONNECT.  Run from anywhere with:

    python tools/proxy_tunnel.py <host> <port>

ssh speaks its protocol on this process's stdin/stdout; the script relays
bytes to/from the TCP socket obtained via CONNECT.  On Windows select() only
works on sockets, so stdin relaying uses a dedicated thread with os.read().

Proxy address is resolved in this order:

    CONNECT_PROXY_HOST / CONNECT_PROXY_PORT   (explicit overrides)
    CONNECT_PROXY_URL                         (e.g. http://127.0.0.1:8080)
    HTTPS_PROXY / https_proxy                 (standard environment)
    HTTP_PROXY / http_proxy
    http://127.0.0.1:60315                    (fallback)
"""
import base64
import os
import socket
import sys
import threading
from urllib.parse import urlparse


def _proxy_address() -> tuple[str, int, str | None]:
    host = os.environ.get("CONNECT_PROXY_HOST")
    port = os.environ.get("CONNECT_PROXY_PORT")
    url = (
        os.environ.get("CONNECT_PROXY_URL")
        or os.environ.get("HTTPS_PROXY")
        or os.environ.get("https_proxy")
        or os.environ.get("HTTP_PROXY")
        or os.environ.get("http_proxy")
        or "http://127.0.0.1:60315"
    )
    parsed = urlparse(url if "://" in url else f"http://{url}")
    proxy_host = host or parsed.hostname or "127.0.0.1"
    proxy_port = int(port or parsed.port or 80)
    auth = None
    if parsed.username:
        credentials = f"{parsed.username}:{parsed.password or ''}"
        auth = base64.b64encode(credentials.encode("utf-8")).decode("ascii")
    return proxy_host, proxy_port, auth


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: proxy_tunnel.py <host> <port>", file=sys.stderr)
        return 2

    host, port = sys.argv[1], int(sys.argv[2])
    proxy_host, proxy_port, proxy_auth = _proxy_address()

    sock = None
    try:
        sock = socket.create_connection((proxy_host, proxy_port), timeout=20)
        sock.setblocking(True)
        headers = (
            f"CONNECT {host}:{port} HTTP/1.1\r\n"
            f"Host: {host}:{port}\r\n"
        )
        if proxy_auth:
            headers += f"Proxy-Authorization: Basic {proxy_auth}\r\n"
        sock.sendall((headers + "\r\n").encode("ascii"))

        header = bytearray()
        while b"\r\n\r\n" not in header:
            chunk = sock.recv(4096)
            if not chunk:
                raise RuntimeError("proxy closed during CONNECT handshake")
            header.extend(chunk)
        first_line = bytes(header).split(b"\r\n", 1)[0].decode("ascii", "replace")
        if " 200 " not in first_line:
            print(f"proxy CONNECT failed: {first_line}", file=sys.stderr)
            return 1

        # Relay stdin -> socket in a background thread (raw fd, no buffering).
        def stdin_to_socket() -> None:
            fd = sys.stdin.fileno()
            while True:
                try:
                    data = os.read(fd, 32768)
                except OSError:
                    break
                if not data:
                    break
                try:
                    sock.sendall(data)
                except OSError:
                    break
            try:
                sock.shutdown(socket.SHUT_WR)
            except OSError:
                pass

        threading.Thread(target=stdin_to_socket, daemon=True).start()

        # Main thread: socket -> stdout.  Any bytes trailing the CONNECT
        # response header are already part of the SSH stream.
        pending = bytes(header).split(b"\r\n\r\n", 1)[1]
        out = sys.stdout.buffer
        if pending:
            out.write(pending)
            out.flush()

        while True:
            data = sock.recv(32768)
            if not data:
                break
            out.write(data)
            out.flush()
        return 0
    except Exception as exc:  # noqa: BLE001
        print(f"tunnel error: {exc}", file=sys.stderr)
        return 1
    finally:
        if sock is not None:
            try:
                sock.close()
            except OSError:
                pass


if __name__ == "__main__":
    sys.exit(main())
