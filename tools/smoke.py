"""Boot the D64 in VICE and play the first few steps through joystick port 2."""

import argparse
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager, suppress
from pathlib import Path

from link import labels, read_prg

PROGRAM = Path("build/raid-on-fort-knox-deluxe")
FIRE, DOWN = 16, 2


class Monitor:
    """VICE binary monitor protocol v2, one outstanding command at a time."""

    def __init__(self, sock, stream):
        self.socket = sock
        self.stream = stream
        self.request = 0
        self.stopped = False

    def receive(self):
        header = self.stream.read(12)
        if len(header) != 12:
            raise RuntimeError("The VICE monitor closed the connection")
        marker, version, size, kind, error, request = struct.unpack("<BBIBBI", header)
        if (marker, version) != (2, 2) or error or size > 1_000_000:
            raise RuntimeError(f"Unexpected VICE response {kind:#x}, error {error:#x}")
        data = self.stream.read(size)
        if len(data) != size:
            raise RuntimeError("Truncated VICE response")
        if kind == 0x11 and data[4]:
            self.stopped = True
        return request, data

    def command(self, code, body=b""):
        self.request += 1
        self.socket.sendall(struct.pack("<BBIIB", 2, 2, len(body), self.request, code) + body)
        while True:
            request, data = self.receive()
            if request == self.request:
                return data

    def breakpoint(self, address):
        data = self.command(0x12, struct.pack("<HHBBBB", address, address, 1, 1, 4, 0))
        return int.from_bytes(data[:4], "little")

    def clear(self, number):
        self.command(0x13, struct.pack("<I", number))

    def advance(self):
        self.stopped = False
        self.command(0xAA)
        while not self.stopped:
            self.receive()

    def read(self, address, size=1):
        # Bank 1 reads RAM under ROM without touching any I/O register.
        data = self.command(0x01, struct.pack("<BHHBH", 0, address, address + size - 1, 0, 1))
        if len(data) != size + 2:
            raise RuntimeError("Incomplete memory read")
        return data[2:]

    def joystick(self, button=0):
        self.command(0xA2, struct.pack("<HH", 1, 255 ^ button))


@contextmanager
def emulator(executable, drive):
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    with tempfile.TemporaryDirectory() as work:
        image = shutil.copyfile(PROGRAM.with_suffix(".d64"), Path(work) / "game.d64")
        options = (
            ["-drive8type", "1541", "+drive8truedrive", "-trapdevice8"]
            if drive == "virtual"
            else ["-drive8type", drive, "-drive8truedrive"]
        )
        args = [
            executable,
            "-default",
            "-pal",
            "-warp",
            "+sound",
            *options,
            "-controlport2device",
            "37",
            "+autostart-delay-random",
            "-binarymonitor",
            "-binarymonitoraddress",
            f"ip4://127.0.0.1:{port}",
            str(image),
        ]
        with Path("build/vice.log").open("w") as log:
            process = subprocess.Popen(
                args,
                stdout=log,
                stderr=subprocess.STDOUT,
                env=dict(os.environ, XDG_CONFIG_HOME=work),
            )
            try:
                connection = None
                for _ in range(150):
                    if process.poll() is not None:
                        break
                    try:
                        connection = socket.create_connection(("127.0.0.1", port), timeout=1)
                        break
                    except OSError:
                        time.sleep(0.1)
                else:
                    raise RuntimeError("Timed out connecting to VICE")
                if connection is None:
                    raise RuntimeError("VICE exited before the monitor was ready")
                with connection as sock, sock.makefile("rb") as stream:
                    sock.settimeout(120)
                    monitor = Monitor(sock, stream)
                    try:
                        yield monitor
                    finally:
                        with suppress(OSError):
                            sock.sendall(struct.pack("<BBIIB", 2, 2, 0, 0, 0xBB))
            finally:
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def play(monitor):
    symbols = labels(PROGRAM)
    render = symbols[".render_frame"]
    saved = read_prg(PROGRAM)
    offset = render - 0x0801
    monitor.joystick()
    rendering = monitor.breakpoint(render)

    def state(name, size=1):
        return int.from_bytes(monitor.read(symbols["." + name], size), "little")

    # The disk installer can pass through the same address during loading.
    for _ in range(500):
        monitor.advance()
        if (
            monitor.read(render, 8) == saved[offset : offset + 8]
            and state("title_on") == 1
            and state("fl_active") == 1
            and state("rn_mode") == 0
        ):
            break
    else:
        raise RuntimeError("No interactive title screen")

    # The bottom interrupt follows the four color splits in the title sky.
    # A late split interrupt drops them all and turns the sky black.
    monitor.clear(rendering)
    bottom = monitor.breakpoint(symbols[".irq_bot"])
    monitor.advance()
    frames = 0
    while state("title_on") == 1 and frames < 600:
        monitor.advance()
        if state("title_on") == 1 and state("tb_i") != state("tb_n"):
            raise RuntimeError(f"The title sky lost its colors after {frames} frames")
        frames += 1
    if frames < 450:
        raise RuntimeError("The title screen ended too early")
    monitor.clear(bottom)
    monitor.breakpoint(render)

    monitor.joystick(FIRE)
    for _ in range(300):
        monitor.advance()
        if state("rn_mode") == 1:
            break
    else:
        raise RuntimeError("Fire did not start a game")
    monitor.joystick()
    if state("lives") != 2 or state("nguards") != 1 or state("demo_on"):
        raise RuntimeError("Unexpected initial game state")
    start = state("pp", 2)
    if start != symbols[".shadow"] + 41:
        raise RuntimeError("The player did not start in the shaft")
    monitor.joystick(DOWN)
    for _ in range(60):
        monitor.advance()
        if state("pp", 2) == start + 22:
            print("Passed disk boot, title colors, Fire and downward movement.")
            return
    raise RuntimeError("No movement down from the shaft")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--drive", choices=("1541", "1571", "virtual"), default="1541")
    args = parser.parse_args()
    try:
        with emulator(os.environ.get("X64SC", "x64sc"), args.drive) as monitor:
            play(monitor)
    except (OSError, RuntimeError) as exc:
        sys.exit(f"{exc}. See build/vice.log")
