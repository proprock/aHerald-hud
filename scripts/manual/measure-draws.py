#!/usr/bin/env python3
"""Drives a Sticky running the measurement build (`idf.py -DAHUD_MEASURE=ON build`) over USB and
prints its `measure` lines (HUD-008). Stop aHerald first (`aherald --quit`): the port is exclusive.

Sends, in turn: a snapshot; heartbeats; the same snapshot again; snapshots that change one minute
label; a burst of changing snapshots 200 ms apart. Usage: measure-draws.py [PORT] [LOG]
"""
import json
import os
import sys
import termios
import threading
import time
import zlib

PORT = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
LOG = sys.argv[2] if len(sys.argv) > 2 else "measure.log"


def open_port(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0  # iflag
    attrs[1] = 0  # oflag
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0  # lflag
    attrs[4] = attrs[5] = termios.B115200
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 1
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    return fd


def frame(record):
    text = json.dumps(record, separators=(",", ":"))
    return f"AHUD1 {zlib.crc32(text.encode()):08x} {text}\n".encode()


def snapshot(rev, now, since_offset=50):
    return {
        "v": 1, "rev": rev, "now": now, "stale_after": 60,
        "sessions": [
            {"id": "a1b2c3d4", "harness": "claude", "label": "measure", "state": "working",
             "since": now - since_offset},
            {"id": "e5f6a7b8", "harness": "codex", "state": "done", "since": now - 600},
        ],
        "usage": {"claude": {"five_hour": {"used": 23, "resets": now + 8000}}},
    }


def main():
    fd = open_port(PORT)
    stop = threading.Event()
    with open(LOG, "w") as log:
        def reader():
            pending = b""
            while not stop.is_set():
                pending += os.read(fd, 4096)
                while b"\n" in pending:
                    line, pending = pending.split(b"\n", 1)
                    text = line.decode(errors="replace").strip()
                    if "measure" in text or text.startswith(("E (", "W (")) or "hello" in text:
                        stamp = f"{time.monotonic():.3f} {text}"
                        print(stamp, flush=True)
                        log.write(stamp + "\n")
                        log.flush()

        thread = threading.Thread(target=reader, daemon=True)
        thread.start()

        def phase(name):
            line = f"{time.monotonic():.3f} --- {name}"
            print(line, flush=True)
            log.write(line + "\n")
            log.flush()

        time.sleep(4)  # opening the port resets the board; let it boot
        now = int(time.time())
        rev = 100
        phase("first snapshot")
        os.write(fd, frame(snapshot(rev, now)))
        time.sleep(5)
        phase("heartbeats, 1 s apart")
        for i in range(10):
            os.write(fd, frame({"hb": now + 5 + i}))
            time.sleep(1)
        phase("the same snapshot again, 1 s apart")
        for i in range(10):
            os.write(fd, frame(snapshot(rev, now)))
            time.sleep(1)
        phase("snapshots changing a minute label, 4 s apart")
        for i in range(6):
            rev += 1
            os.write(fd, frame(snapshot(rev, now, 50 + 60 * (i + 1))))
            time.sleep(4)
        phase("burst of changing snapshots, 200 ms apart")
        for i in range(6):
            rev += 1
            os.write(fd, frame(snapshot(rev, now, 600 + 60 * i)))
            time.sleep(0.2)
        time.sleep(10)
        phase("done")
        stop.set()
    os.close(fd)


if __name__ == "__main__":
    main()
