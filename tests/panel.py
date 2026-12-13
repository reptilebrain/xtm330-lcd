"""Linux pseudo-terminal integration test. No physical panel needed."""
import os
from pathlib import Path
import pty
import select
import subprocess
import sys
import termios
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from frames import frame, valid

master, slave = pty.openpty()
saved = termios.tcgetattr(slave)
args = ["./xtm330-lcd", "-d", os.ttyname(slave), "-r", "0", "-t", "2", "-g", "1"]
buf = bytearray()


def packet(wait=3):
    deadline = time.monotonic() + wait
    while len(buf) < 2 or len(buf) < buf[1] + 4:
        assert select.select([master], [], [], max(0, deadline-time.monotonic()))[0], buf
        buf.extend(os.read(master, 128))
    b = bytes(buf[:buf[1]+4])
    del buf[:len(b)]
    assert valid(b), b
    return b


def reply(cmd, expected=b"", wait=3):
    b = packet(wait)
    assert b[0] == cmd and expected in b[2:-2], b
    if cmd in (7, 8):
        assert b[1] == 20
    ans = frame(32) if cmd == 32 else frame(cmd | 64, b[2:-2])
    os.write(master, ans[:1])
    time.sleep(.01)
    os.write(master, ans[1:])


def press(k):
    b = frame(128, bytes([k]))
    os.write(master, b[:2])
    time.sleep(.02)
    os.write(master, b[2:] + frame(128, bytes([k+16])))


p = subprocess.Popen(args)
try:
    assert packet() == frame(0, b"LCD")  # lost ping reply must trigger a retry
    reply(0, b"LCD")
    reply(32, bytes([1, 0, 1]))
    reply(7, b"WatchGuard")
    reply(8, b"OpenWrt")
    assert subprocess.run(args, stderr=subprocess.PIPE, timeout=2).returncode == 1
    reply(32, bytes([1, 0, 0]))
    os.write(master, bytes.fromhex("80 01 04 dc 94"))  # corrupt CRC
    press(8)
    reply(32, bytes([1, 0, 1]))
    reply(7, b"Main menu")
    reply(8, b"> Overview")
    press(2)
    reply(7, b"2/6")
    reply(8, b"> Network")
    press(8)
    reply(7, b"Network")
    reply(8, b"> WAN")
    press(4)
    reply(7, b"Main menu")
    reply(8, b"> Network")
    press(4)
    reply(7, b"WatchGuard")
    reply(8, b"OpenWrt")
    press(1)
    reply(7, b"CPU")
    reply(8, b"Up")
    p.terminate()
    reply(32, bytes(3))
    assert p.wait(timeout=2) == 0
    assert termios.tcgetattr(slave) == saved
finally:
    if p.poll() is None:
        p.kill()
        p.wait()
    os.close(master)
    os.close(slave)
print("Panel simulation passed")
