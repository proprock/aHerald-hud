#!/usr/bin/env python3
"""Drives a Sticky running the measurement build (`idf.py -B build-measure -DAHUD_MEASURE=ON build`)
over USB and prints its `measure` lines and `shown` answers for the Clock page's drawn digits
(HUD-020): each view and orientation is asked for with a show request (HUD-019), so no one has to
press a button or turn the device. Stop aHerald first (`aherald --quit`): the port is exclusive.

Usage: measure-clock.py [PORT] [LOG]
"""
import json
import os
import sys
import threading
import time
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from importlib import import_module  # noqa: E402

draws = import_module("measure-draws")

PORT = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyACM0"
LOG = sys.argv[2] if len(sys.argv) > 2 else "measure-clock.log"

# (page, view, orientation) in turn; each step waits for its draw and refresh.
STEPS = [
    ("clock", 0, "landscape"),
    ("clock", 1, "landscape"),
    ("clock", 0, "landscape"),
    ("clock", 0, "portrait"),
    ("clock", 1, "portrait"),
    ("clock", 0, "portrait"),
    ("dashboard", 0, "portrait"),
    ("dashboard", 0, "landscape"),
]


def show(request_id, page, view, orientation):
    return draws.frame({"show": {"id": request_id, "page": page, "view": view, "orientation": orientation}})


def main():
    fd = draws.open_port(PORT)
    stop = threading.Event()
    with open(LOG, "w") as log:
        def note(text):
            line = f"{time.monotonic():.3f} {text}"
            print(line, flush=True)
            log.write(line + "\n")
            log.flush()

        def reader():
            pending = b""
            while not stop.is_set():
                pending += os.read(fd, 4096)
                while b"\n" in pending:
                    line, pending = pending.split(b"\n", 1)
                    text = line.decode(errors="replace").strip()
                    if "measure" in text or '"shown"' in text or text.startswith(("E (", "W (")):
                        note(text)

        thread = threading.Thread(target=reader, daemon=True)
        thread.start()

        time.sleep(4)  # opening the port resets the board; let it boot
        now = int(time.time())
        note("--- snapshot")
        os.write(fd, draws.frame(draws.snapshot(100, now)))
        time.sleep(6)
        for i, (page, view, orientation) in enumerate(STEPS, start=1):
            note(f"--- show {page} view {view} {orientation}")
            os.write(fd, show(i, page, view, orientation))
            time.sleep(8)
        note("--- orientation auto")
        os.write(fd, draws.frame({"show": {"id": len(STEPS) + 1, "orientation": "auto"}}))
        time.sleep(6)
        note("--- done")
        stop.set()
    os.close(fd)


if __name__ == "__main__":
    main()
