#!/usr/bin/env python3
"""Feed the Sticky a synthetic HUD snapshot over USB, as aHerald would, for hand checks.

Speaks aHerald's HUD protocol v1 (../aHerald/docs/hud-protocol.md) and nothing more: the snapshot,
heartbeats, and the show and screenshot requests. Quit aHerald first (`aherald --quit`), since one
program at a time holds the port; start it again after (`aherald --resident &`).

    python scripts/hud-feed.py scripts/hud-feed/long-labels.json --show sessions --shot out.png
    python scripts/hud-feed.py test/fixtures/sessions-and-quota.json --hold 300

Times in the snapshot are moved to the present: in a file with `now`, every time keeps its distance
from it; in a file without `now`, a `since` or `resets` under 10^9 counts in seconds from the
present (-50 is 50 s ago, 3600 is an hour ahead). Missing `v`, `rev`, `stale_after` and
`utc_offset` are filled in. Needs pyserial (in ESP-IDF's Python: `. ~/esp/esp-idf/export.sh`).
Snapshot content is never printed.
"""

import argparse
import base64
import glob
import json
import struct
import sys
import time
import zlib

PREFIX = "AHUD1 "
HEARTBEAT_S = 20
HELLO_WAIT_S = 5
SHOW_WAIT_S = 10
SHOT_WAIT_S = 30
SNAPSHOT_LIMIT = 2048
PAGES = ("home", "dashboard", "agent", "quota", "sessions", "clock", "weather", "settings", "about")
ORIENTATIONS = ("landscape", "portrait", "auto")


def frame(record):
    """One protocol line for a record."""
    data = json.dumps(record, separators=(",", ":"), ensure_ascii=False).encode()
    return PREFIX.encode() + f"{zlib.crc32(data):08x} ".encode() + data + b"\n"


def parse(line):
    """The record of a protocol line, or None for the device's log and damaged lines."""
    text = line.decode(errors="replace").rstrip("\r\n")
    if not text.startswith(PREFIX):
        return None
    parts = text[len(PREFIX):].split(" ", 1)
    if len(parts) != 2:
        return None
    crc, body = parts
    if f"{zlib.crc32(body.encode()):08x}" != crc:
        return None
    try:
        return json.loads(body)
    except ValueError:
        return None


def present(snapshot, now=None):
    """`snapshot` with its times moved to the present and its required fields filled in."""
    now = int(time.time()) if now is None else now
    snap = json.loads(json.dumps(snapshot))
    shift = now - snap["now"] if "now" in snap else None

    def moved(value):
        if shift is not None:
            return value + shift
        return now + value if abs(value) < 10**9 else value

    for session in snap.get("sessions", []):
        if "since" in session:
            session["since"] = moved(session["since"])
    for agent in snap.get("usage", {}).values():
        for window in ("five_hour", "seven_day"):
            if isinstance(agent, dict) and "resets" in agent.get(window, {}):
                agent[window]["resets"] = moved(agent[window]["resets"])
    snap["now"] = now
    snap.setdefault("v", 1)
    snap.setdefault("rev", 1)
    snap.setdefault("stale_after", 60)
    snap.setdefault("utc_offset", time.localtime(now).tm_gmtoff // 60)
    return snap


def unrle1(data, size):
    """The raw frame from `rle1` packets; ValueError when they do not make exactly `size` bytes."""
    out = bytearray()
    i = 0
    while i < len(data):
        c = data[i]
        i += 1
        if c < 0x80:
            out += data[i:i + c + 1]
            i += c + 1
        else:
            if i >= len(data):
                raise ValueError("run without its byte")
            out += bytes([data[i]]) * (c - 0x80 + 2)
            i += 1
    if len(out) != size or i != len(data):
        raise ValueError(f"frame of {len(out)} bytes, {size} expected")
    return bytes(out)


def assemble(chunks):
    """(w, h, grey pixels row by row) from a reply's chunk records, checked as aHerald checks them."""
    first = chunks[0]
    w, h, n = first["w"], first["h"], first["n"]
    if first["enc"] != "rle1" or len(chunks) != n:
        raise ValueError("unknown encoding or chunks missing")
    for i, chunk in enumerate(chunks):
        if chunk["i"] != i or any(chunk[k] != first[k] for k in ("w", "h", "enc", "crc", "n")):
            raise ValueError("chunks out of order or disagreeing")
    stride = (w + 3) // 4
    raw = unrle1(b"".join(base64.b64decode(c["d"], validate=True) for c in chunks), h * stride)
    if f"{zlib.crc32(raw):08x}" != first["crc"]:
        raise ValueError("frame CRC fails")
    grey = bytearray()
    for y in range(h):
        row = raw[y * stride:(y + 1) * stride]
        for x in range(w):
            grey.append(((row[x // 4] >> (6 - 2 * (x % 4))) & 3) * 85)
    return w, h, bytes(grey)


def write_image(path, w, h, grey):
    """A PGM for a .pgm path, a greyscale PNG otherwise."""
    if path.endswith(".pgm"):
        with open(path, "wb") as f:
            f.write(b"P5\n%d %d\n255\n" % (w, h) + grey)
        return

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    rows = b"".join(b"\0" + grey[y * w:(y + 1) * w] for y in range(h))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


class Device:
    def __init__(self, port, verbose):
        import serial  # Only when a device is used, so the self-test runs without pyserial.

        self.serial = serial.Serial()
        self.serial.port = port
        self.serial.baudrate = 115200
        self.serial.timeout = 0.2
        self.serial.dtr = False
        self.serial.rts = False
        self.serial.open()
        self.verbose = verbose
        self.hello = None
        self.snapshot = None
        self.last_sent = 0.0

    def send(self, record):
        self.serial.write(frame(record))
        self.last_sent = time.monotonic()

    def feed(self):
        """The snapshot again, its `now` current; after a hello, as aHerald answers one."""
        self.snapshot["now"] = int(time.time())
        self.send(self.snapshot)

    def records(self, seconds):
        """Records the device sends within `seconds`, answering hellos and keeping the heartbeat."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if time.monotonic() - self.last_sent >= HEARTBEAT_S:
                self.send({"hb": int(time.time())})
            line = self.serial.readline()
            if not line:
                continue
            record = parse(line)
            if record is None:
                if self.verbose:
                    sys.stderr.write("device: " + line.decode(errors="replace"))
                continue
            if "hello" in record:
                self.hello = record["hello"]
                print(f"hello: fw {self.hello.get('fw')}, caps {self.hello.get('caps', [])}")
                self.feed()
                continue
            yield record

    def wait_hello(self):
        end = time.monotonic() + HELLO_WAIT_S
        while self.hello is None and time.monotonic() < end:
            for _ in self.records(0.3):
                pass
        if self.hello is None:
            # A device the opening did not reset: it takes the snapshot without a hello.
            print("no hello in 5 s; sending the snapshot anyway")
            self.feed()

    def needs(self, cap):
        if self.hello is not None and cap not in self.hello.get("caps", []):
            sys.exit(f"the firmware does not take '{cap}'")

    def show(self, page, view, orientation):
        self.needs("show")
        request = {"id": int(time.time()) & 0xFFFFFFFF or 1}
        if page:
            request["page"] = page
        if view is not None:
            request["view"] = view
        if orientation:
            request["orientation"] = orientation
        self.send({"show": request})
        for record in self.records(SHOW_WAIT_S):
            shown = record.get("shown")
            if isinstance(shown, dict) and shown.get("id") == request["id"]:
                print(f"shown: {shown.get('page')} view {shown.get('view')} {shown.get('orientation')}")
                return
        sys.exit("no answer to the show request in 10 s")

    def shot(self, path):
        self.needs("shot")
        shot_id = (int(time.time()) & 0xFFFFFFFF) or 1
        self.send({"shot": shot_id})
        chunks = []
        for record in self.records(SHOT_WAIT_S):
            reply = record.get("shot")
            if not isinstance(reply, dict) or reply.get("id") != shot_id:
                continue
            if "error" in reply:
                sys.exit(f"screenshot refused: {reply['error']}")
            chunks.append(reply)
            if len(chunks) == reply["n"]:
                w, h, grey = assemble(chunks)
                write_image(path, w, h, grey)
                print(f"screenshot {w} x {h} written to {path}")
                return
        sys.exit("screenshot incomplete after 30 s")


def default_port():
    ports = glob.glob("/dev/cu.usbmodem*") + glob.glob("/dev/ttyACM*")
    if len(ports) != 1:
        sys.exit(f"give --port: found {ports or 'no port'}")
    return ports[0]


def self_test(fixtures):
    """Checks the framing and the screenshot decoder against aHerald's fixtures."""
    with open(f"{fixtures}/show/request.txt", "rb") as f:
        line = f.read().splitlines()[0] + b"\n"
    assert frame(parse(line)) == line, "show request framing"
    with open(f"{fixtures}/shot/reply.txt", "rb") as f:
        chunks = [parse(line)["shot"] for line in f.read().splitlines() if parse(line)]
    w, h, grey = assemble(chunks)
    with open(f"{fixtures}/shot/frame.pgm", "rb") as f:
        pgm = f.read()
    header = f"P5\n{w} {h}\n255\n".encode()
    assert pgm.startswith(header) and pgm[len(header):] == grey, "screenshot decoding"
    snap = present({"sessions": [{"since": -50}], "usage": {"claude": {"five_hour": {"resets": 3600}}}}, 1000000000)
    assert snap["sessions"][0]["since"] == 1000000000 - 50 and snap["v"] == 1
    assert snap["usage"]["claude"]["five_hour"]["resets"] == 1000003600
    moved = present({"now": 100, "sessions": [{"since": 90}]}, 1000000000)
    assert moved["sessions"][0]["since"] == 1000000000 - 10
    print("self-test passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("snapshot", nargs="?", help="snapshot JSON file")
    parser.add_argument("--port", help="serial port (default: the only /dev/cu.usbmodem* or /dev/ttyACM*)")
    parser.add_argument("--show", metavar="PAGE", choices=PAGES + ("current",), help="page to show")
    parser.add_argument("--view", type=int, help="the page's view, 0 for the first")
    parser.add_argument("--orientation", choices=ORIENTATIONS)
    parser.add_argument("--shot", metavar="PATH", help="write the screen to PATH (.png or .pgm)")
    parser.add_argument("--hold", type=float, default=0, metavar="SECONDS",
                        help="keep feeding for this long at the end (default: leave at once)")
    parser.add_argument("--verbose", action="store_true", help="print the device's log lines")
    parser.add_argument("--self-test", metavar="FIXTURES", help="check against test/fixtures and exit")
    args = parser.parse_args()
    if args.self_test:
        self_test(args.self_test)
        return
    if not args.snapshot:
        parser.error("a snapshot file is needed")
    with open(args.snapshot, encoding="utf-8") as f:
        snapshot = present(json.load(f))
    for session in snapshot.get("sessions", []):
        for field in ("name", "folder"):
            if len(session.get(field, "")) > 40:
                sys.exit(f"a session {field} over the protocol's 40 characters")
    size = len(json.dumps(snapshot, separators=(",", ":"), ensure_ascii=False).encode())
    if size > SNAPSHOT_LIMIT:
        sys.exit(f"the snapshot is {size} bytes, over the protocol's {SNAPSHOT_LIMIT}")
    device = Device(args.port or default_port(), args.verbose)
    device.snapshot = snapshot
    device.wait_hello()
    # Let the device draw the snapshot before asking for anything.
    for _ in device.records(2):
        pass
    if args.show or args.view is not None or args.orientation:
        device.show(None if args.show == "current" else args.show, args.view, args.orientation)
    if args.shot:
        device.shot(args.shot)
    for _ in device.records(args.hold):
        pass


if __name__ == "__main__":
    main()
