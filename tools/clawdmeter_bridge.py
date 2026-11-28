#!/usr/bin/env python3
"""Mirror Clawdmeter's local activity level to Pocket Clawd over USB serial.

Run only one serial client at a time. Close this bridge before using `info`.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Pocket Clawd serial port, e.g. /dev/cu.usbmodem101")
    parser.add_argument("--status", type=Path,
                        default=Path.home() / ".config/clawdmeter/app-status.json")
    args = parser.parse_args()
    flag = "-f" if sys.platform == "darwin" else "-F"
    subprocess.run(["stty", flag, args.port, "115200", "-echo"], check=True)
    fd = os.open(args.port, os.O_WRONLY | os.O_NOCTTY)
    try:
        print(f"Sending Clawdmeter activity to {args.port}; Ctrl-C to stop", flush=True)
        while True:
            level = 0
            try:
                state = json.loads(args.status.read_text())
                fresh = time.time() - int(state.get("updated_at", 0)) < 20
                if fresh:
                    level = max(0, min(3, int(state.get("activity", 0))))
            except (OSError, ValueError, TypeError, json.JSONDecodeError):
                pass
            os.write(fd, f"activity {level}\n".encode("ascii"))
            time.sleep(5)
    finally:
        os.close(fd)


if __name__ == "__main__":
    main()
