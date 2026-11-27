"""Live dashboard for the radar / distance firmware on the Arduino.

Run:     python3 server.py                     then open http://localhost:8765
Replay:  python3 server.py --replay samples/sweep.log   (no hardware needed)
"""
import argparse
import json
import queue
import re
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PORT_PATH = "/dev/ttyUSB0"
BAUD = 115200
HTTP_PORT = 8765
SILENCE_REOPEN_S = 5  # firmware prints every ~0.3 s
PAGE = (Path(__file__).parent / "index.html").read_bytes()

clients: list[queue.Queue] = []
clients_lock = threading.Lock()
state = {"connected": False}

DIST = re.compile(r"^DIST (-?[\d.]+)$")
SCAN = re.compile(r"^SCAN (\d+) (-?[\d.]+)$")


def broadcast(event: dict) -> None:
    with clients_lock:
        for q in clients:
            q.put(event)


def parse(line: str) -> dict | None:
    """'DIST 23.4' -> {'cm': 23.4}; 'SCAN 90 23.4' also adds 'angle'. -1 (no echo) -> cm None."""
    if m := SCAN.match(line):
        angle, cm = int(m.group(1)), float(m.group(2))
    elif m := DIST.match(line):
        angle, cm = None, float(m.group(1))
    else:
        return None
    # Drop lines garbled by a board reset (e.g. 'SCAN 220 17.5').
    if (angle is not None and not 15 <= angle <= 165) or cm > 450:
        return None
    return {"cm": cm if cm >= 0 else None, "angle": angle}


def handle_line(line: str) -> None:
    ev = {"type": "line", "text": line, "t": time.time()}
    if reading := parse(line):
        ev["reading"] = reading
    broadcast(ev)


def replay_loop(path: Path, speed: float) -> None:
    """Play a recorded serial log on repeat, paced like the real firmware (~0.33 s per line)."""
    lines = [l for l in path.read_text().splitlines() if l.strip()]
    state["connected"] = True
    while True:
        for line in lines:
            handle_line(line)
            time.sleep(0.33 / speed)


def serial_loop(port_path: str) -> None:
    import serial  # only needed for live mode

    # Reconnect forever: the cable on this board drops now and then.
    while True:
        try:
            with serial.Serial(port_path, BAUD, timeout=1) as s:
                state["connected"] = True
                broadcast({"type": "status", "connected": True})
                last_data = time.time()
                while True:
                    raw = s.readline()
                    if not raw:
                        # A USB re-plug can leave this handle open but dead; reopen if silent.
                        if time.time() - last_data > SILENCE_REOPEN_S:
                            raise serial.SerialException("no data, reopening")
                        continue
                    last_data = time.time()
                    line = raw.decode("utf-8", "replace").rstrip()
                    if not line:
                        continue
                    handle_line(line)
        except (serial.SerialException, OSError):
            if state["connected"]:
                state["connected"] = False
                broadcast({"type": "status", "connected": False})
            time.sleep(1)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        if self.path == "/":
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write(PAGE)
        elif self.path == "/wiring":
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write((Path(__file__).parent / "wiring.html").read_bytes())
        elif self.path == "/events":
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-cache")
            self.end_headers()
            q: queue.Queue = queue.Queue()
            with clients_lock:
                clients.append(q)
            q.put({"type": "status", "connected": state["connected"]})
            try:
                while True:
                    try:
                        ev = q.get(timeout=15)
                        self.wfile.write(f"data: {json.dumps(ev)}\n\n".encode())
                    except queue.Empty:
                        self.wfile.write(b": ping\n\n")  # keep-alive
                    self.wfile.flush()
            except (BrokenPipeError, ConnectionResetError):
                pass
            finally:
                with clients_lock:
                    clients.remove(q)
        else:
            self.send_error(404)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--serial", default=PORT_PATH, help="serial port (default %(default)s)")
    ap.add_argument("--http-port", type=int, default=HTTP_PORT)
    ap.add_argument("--replay", type=Path, help="play a recorded serial log instead of the board")
    ap.add_argument("--speed", type=float, default=1.0, help="replay speed multiplier")
    args = ap.parse_args()

    if args.replay:
        worker = threading.Thread(target=replay_loop, args=(args.replay, args.speed), daemon=True)
    else:
        worker = threading.Thread(target=serial_loop, args=(args.serial,), daemon=True)
    worker.start()
    print(f"Dashboard: http://localhost:{args.http_port}")
    ThreadingHTTPServer(("127.0.0.1", args.http_port), Handler).serve_forever()
