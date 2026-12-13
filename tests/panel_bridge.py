"""Run from the LCD repository root. Simulate panel ACKs and physical keys."""
import json
import os
import pty
from pathlib import Path
import select
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, "tools")
from frames import frame, valid

with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "panel.sock"
    alarm = Path(tmp) / "alarm"
    exe = str(Path(tmp) / "lcd")
    subprocess.run(["cc", "-DMENU_IDLE_MS=1600", "-Wall", "-Wextra", "-Werror", "-std=c11",
                    f'-DFAN_ALARM="{alarm}"', f'-DPANEL_SOCKET="{path}"', "src/xtm330-lcd.c", "-o", exe], check=True)
    master, slave = pty.openpty()
    rows = ["", ""]
    lamps = []
    errors = []

    def emulate():
        buf = bytearray()
        try:
            while proc.poll() is None:
                if not select.select([master], [], [], .1)[0]:
                    continue
                buf.extend(os.read(master, 256))
                while len(buf) >= 2 and len(buf) >= 4+buf[1]:
                    packet = bytes(buf[:4+buf[1]])
                    del buf[:len(packet)]
                    assert valid(packet)
                    cmd = packet[0]
                    data = packet[2:-2]
                    if cmd in (7, 8):
                        rows[cmd-7] = data.decode()
                    if cmd == 32:
                        lamps.append(list(data))
                    os.write(master, frame(32) if cmd == 32 else frame(cmd | 64, data))
        except Exception as e:
            errors.append(e)

    def call(action):
        result = json.loads(subprocess.check_output([exe, "--panel", action], timeout=3))
        assert result["rows"] == rows and all(len(row) == 20 for row in rows)
        assert lamps[-1] == [result["led"], result["blink"], result["light"]]
        return result

    proc = subprocess.Popen([exe, "-d", os.ttyname(slave), "-r", "0", "-g", "1"])
    thread = threading.Thread(target=emulate)
    thread.start()
    try:
        for i in range(50):
            if path.exists() and rows[1]:
                break
            time.sleep(.02)
        assert path.stat().st_mode & 0o777 == 0o600
        assert call("status")["page"] == 0
        for action, page in [("down",1),("down",2),("up",1),("up",0)]:
            s = call(action)
            assert s["page"] == page and s["remote"] == 1
        assert call("off")["light"] == 0
        os.write(master, frame(128, bytes([8])))
        time.sleep(.08)
        s = call("status")
        assert s["menu"] == "Main menu" and s["remote"] == 0 and s["light"] == 1
        assert call("up")["selection"] == "About"
        assert call("down")["selection"] == "Overview"
        for group, children in [
            ("Overview", []),
            ("Network", ["WAN", "LAN", "Ports", "WAN traffic"]),
            ("System", ["CPU & RAM", "Uptime", "Storage"]),
            ("Cooling", ["Temperatures", "Fan speed", "PWM"]),
            ("Display", ["Backlight", "Rotation", "Status LED"]),
            ("About", [])
        ]:
            assert call("status")["selection"] == group
            s = call("right")
            if children:
                for child in children:
                    assert s["menu"] == group and s["selection"] == child
                    s = call("right")
                    if child == "Ports":
                        assert call("up")["selection"] == "Port 6"
                        assert call("down")["selection"] == "Port 0"
                        s = call("right")
                        for n in range(7):
                            assert s["detail"] and s["selection"] == f"Port {n}"
                            s = call("down")
                        assert call("left")["selection"] == "Port 0"
                    else:
                        assert s["detail"]
                    assert call("left")["selection"] == child
                    s = call("down")
            else:
                assert s["detail"]
            assert call("left")["selection"] == group
            call("down")
        assert call("left")["menu"] == ""
        call("right")
        call("down")
        os.write(master, frame(128, bytes([8])))
        time.sleep(.08)
        assert call("status")["selection"] == "WAN"
        assert call("left")["selection"] == "Network"
        assert call("left")["menu"] == ""
        assert call("green")["testing"] == 1
        assert call("reset")["testing"] == 0
        assert call("red")["led"] == 2
        time.sleep(5.4)
        assert call("status")["led"] == 1
        assert subprocess.call([exe,"--panel","invalid"]) == 2
        assert not errors, errors
    finally:
        proc.terminate()
        proc.wait(timeout=4)
        thread.join(timeout=1)
        os.close(master)
        os.close(slave)
    assert not path.exists()
    assert proc.returncode == 0
    for args in [["-p","----"], ["-p","0113"], ["-p","4"], ["-m","3"], ["-b","99"]]:
        assert subprocess.call([exe, *args]) == 2

    for mode in (1, 2):
        alarm.write_text("0")
        master, slave = pty.openpty()
        rows = ["", ""]
        proc = subprocess.Popen([exe,"-d",os.ttyname(slave),"-p","3-1-","-g", "3" if mode == 2 else "2",
                                 "-b","25","-m",str(mode),"-r","1"])
        thread = threading.Thread(target=emulate)
        thread.start()
        try:
            for i in range(50):
                if path.exists() and rows[1]:
                    break
                time.sleep(.02)
            assert call("status")["page"] == 3
            assert call("down")["page"] == 1
            assert call("up")["page"] == 3
            assert call("right")["menu"] == "Main menu"
            time.sleep(1.2)
            assert call("status")["menu"] == "Main menu"
            time.sleep(.8)
            s = call("status")
            assert not s["menu"] and s["page"] == 3
            assert call("off" if mode == 1 else "on")["light"] == (mode == 1)
            assert call("red")["blink"] == 0
            assert call("reset")["blink"] == 25
            time.sleep(1.3)
            assert call("status")["page"] == 1
            if mode == 2:
                assert call("status")["led"] == 1
                alarm.write_text("1")
                time.sleep(2.4)
                assert call("status")["led"] == 2
                alarm.unlink()
                time.sleep(2.4)
                assert call("status")["led"] == 0
            assert not errors, errors
        finally:
            proc.terminate()
            proc.wait(timeout=4)
            thread.join(timeout=1)
            os.close(master)
            os.close(slave)
    custom = "0|Rack;1|Health;2|Stats;3|My screen|22|31;3|Text|=Rack 01|=Hello;0|Other|12|13"
    for bad in ["","0|Empty","0|A|2|3;1|B|2|3","1|A|2|3","0|A|2|99",
                "0|A|4|3","0|A|=123456789012345678901|2","0|A|2|3|4",
                "0|A;1|B;2|C;3|D;4|E|2|3","0|A|2|3;"*48+"0|B|2|3",
                "0|Bad\"name|2|3","0|   |2|3"]:
        assert subprocess.call([exe,"--check-menu",bad]) == 2, bad
    assert subprocess.call([exe,"--check-menu",custom]) == 0
    for spec in (custom, "0|Empty"):
        master, slave = pty.openpty()
        rows = ["",""]
        proc = subprocess.Popen([exe,"-d",os.ttyname(slave),"-M",spec,"-r","0"])
        thread = threading.Thread(target=emulate)
        thread.start()
        try:
            for i in range(50):
                if path.exists() and rows[1]:
                    break
                time.sleep(.02)
            s = call("right")
            if spec == custom:
                assert s["selection"] == "Rack"
                assert call("up")["selection"] == "Other"
                assert call("down")["selection"] == "Rack"
                for name in ("Health","Stats","My screen"):
                    assert call("right")["selection"] == name
                s = call("right")
                assert s["rows"][0].startswith("CPU ") and s["rows"][1].startswith("Alarm ")
                assert [line.rstrip() for line in call("down")["rows"]] == ["Rack 01","Hello"]
                for name in ("Text","Stats","Health","Rack"):
                    assert call("left")["selection"] == name
                assert not call("left")["menu"]
            else:
                assert s["selection"] == "Overview"
            assert not errors, errors
        finally:
            proc.terminate()
            proc.wait(timeout=4)
            thread.join(timeout=1)
            os.close(master)
            os.close(slave)
    print("Panel control socket and serial simulation passed")
