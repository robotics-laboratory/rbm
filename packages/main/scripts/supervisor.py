#!/usr/bin/env python3

import signal
import stat
import subprocess
import sys
import time
from pathlib import Path


PORT_POLL_INTERVAL = 0.1
RESTART_DELAY = 0.5
STOP_TIMEOUT = 1.0


def port_identity(path):
    try:
        device = path.stat()
    except FileNotFoundError:
        return None

    if stat.S_ISCHR(device.st_mode):
        return device.st_dev, device.st_ino, device.st_rdev
    return None


def stop_process(process):
    if process.poll() is not None:
        return

    process.terminate()
    try:
        process.wait(timeout=STOP_TIMEOUT)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


def supervise(port, command):
    name = Path(command[0]).name
    stopping = False

    def request_shutdown(_signal, _frame):
        nonlocal stopping
        stopping = True

    signal.signal(signal.SIGINT, request_shutdown)
    signal.signal(signal.SIGTERM, request_shutdown)

    print(f"Waiting for {name} port {port}", flush=True)
    while not stopping:
        connected_port = port_identity(port)
        if connected_port is None:
            time.sleep(PORT_POLL_INTERVAL)
            continue

        print(f"Starting {name} on {port}", flush=True)
        process = subprocess.Popen(command)
        try:
            while not stopping and process.poll() is None:
                if port_identity(port) != connected_port:
                    print(f"{name} port disconnected or replaced: {port}", flush=True)
                    break
                time.sleep(PORT_POLL_INTERVAL)
            exit_code = process.poll()
        finally:
            stop_process(process)

        if not stopping and exit_code is not None:
            print(f"{name} exited with code {exit_code}; retrying", flush=True)
            time.sleep(RESTART_DELAY)


if __name__ == "__main__":
    supervise(Path(sys.argv[1]), sys.argv[2:])
