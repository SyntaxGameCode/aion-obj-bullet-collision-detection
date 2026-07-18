#!/usr/bin/env python3

import socket
import struct
import subprocess
import sys
import time
from pathlib import Path


def request(scene: bytes) -> bytes:
    coordinates = (1.0, 2.0, 3.0, 4.0, 5.0, 6.0)
    size = 54 + len(scene)
    return (
        struct.pack("!BHH", 0xF0, size, len(scene))
        + scene
        + struct.pack("!6d", *coordinates)
        + b"\xFF"
    )


def receive_exact(connection: socket.socket, size: int) -> bytes:
    result = b""
    while len(result) < size:
        chunk = connection.recv(size - len(result))
        if not chunk:
            raise RuntimeError("connection closed before the complete response")
        result += chunk
    return result


def receive_frame(connection: socket.socket) -> bytes:
    header = receive_exact(connection, 3)
    marker, size = struct.unpack("!BH", header)
    if marker != 0xF0 or size < 4:
        raise RuntimeError("invalid response header")
    return header + receive_exact(connection, size - 3)


def available_port() -> int:
    with socket.socket() as candidate:
        candidate.bind(("127.0.0.1", 0))
        return candidate.getsockname()[1]


def main() -> int:
    executable = Path(sys.argv[1]).resolve()
    source_root = Path(sys.argv[2]).resolve()
    port = available_port()
    process = subprocess.Popen(
        [
            str(executable),
            "--data",
            "data",
            "--bind",
            "127.0.0.1",
            "--port",
            str(port),
            "--io-timeout-ms",
            "1500",
            "--workers",
            "4",
            "--max-queued-connections",
            "8",
        ],
        cwd=source_root,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    slow_connections: list[socket.socket] = []
    try:
        for _ in range(200):
            if process.poll() is not None:
                stdout, stderr = process.communicate()
                raise RuntimeError(f"server exited early\nstdout: {stdout}\nstderr: {stderr}")
            try:
                probe = socket.create_connection(("127.0.0.1", port), timeout=0.1)
                probe.close()
                break
            except OSError:
                time.sleep(0.05)
        else:
            raise RuntimeError("server did not become ready")

        # Occupy three workers with incomplete frames. The fourth worker must
        # still serve a valid client without waiting for their I/O timeouts.
        for _ in range(3):
            connection = socket.create_connection(("127.0.0.1", port), timeout=1)
            connection.sendall(b"\xF0")
            slow_connections.append(connection)

        started = time.monotonic()
        with socket.create_connection(("127.0.0.1", port), timeout=1) as connection:
            connection.sendall(request(b"missing-scene.obj"))
            first = receive_frame(connection)
            connection.sendall(request(b"missing-scene.obj"))
            second = receive_frame(connection)

        elapsed = time.monotonic() - started
        expected = b"\xF0\x00\x05\xFD\xFF"
        if first != expected or second != expected:
            raise RuntimeError("unexpected unknown-scene response")
        if elapsed >= 1.0:
            raise RuntimeError(f"valid client waited behind slow clients for {elapsed:.3f}s")
    finally:
        for connection in slow_connections:
            connection.close()
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()

    if process.returncode != 0:
        stdout, stderr = process.communicate()
        raise RuntimeError(
            f"server did not shut down cleanly ({process.returncode})\n"
            f"stdout: {stdout}\nstderr: {stderr}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
