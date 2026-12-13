"""Offline XTM 330 packet examples and capture checks. No serial I/O."""

from pathlib import Path
import re


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x8408 if crc & 1 else 0)
    return crc ^ 0xFFFF


def frame(command, payload=b""):
    data = bytes([command, len(payload)]) + payload
    return data + crc16(data).to_bytes(2, "little")


def valid(data):
    return (len(data) >= 4 and len(data) == data[1] + 4
            and frame(data[0], data[2:-2]) == data)


def main():
    if crc16(b"123456789") != 0x906E:
        raise ValueError("CRC check failed")
    root = Path(__file__).resolve().parents[1]
    docs = (root / "docs/protocol.md").read_text(encoding="utf-8")
    packets = re.findall(r"`([A-F0-9]{2}(?: [A-F0-9]{2}){3,})`", docs)
    if len(packets) != 12:
        raise ValueError("Expected 12 complete frames in protocol.md")
    for packet in packets:
        if not valid(bytes.fromhex(packet)):
            raise ValueError(packet)
    for command, payload, checksum in [
        (0x41, b"Lanner_09A_080717-  ", "32 15"),
        (0x47, b"  OpenWrt XTM 330   ", "F7 8B"),
        (0x48, b"   OpenWrt 25.12.5  ", "FF 49"),
        (0xC7, b"OpenWrt XTM 330 ", "62 88"),
        (0xC7, b"    OpenWrt", "2C A2"),
    ]:
        if frame(command, payload)[-2:] != bytes.fromhex(checksum):
            raise ValueError(payload)
        if command in (0x47, 0x48):
            print("Row", command - 0x46, frame(command - 0x40, payload).hex(" "))
    off = frame(0x20, bytes([0, 100, 0]))
    if off.hex(" ").upper() not in (root / "README.md").read_text(encoding="utf-8"):
        raise ValueError("README off frame mismatch")
    if valid(off[:-1]) or valid(off[:-1] + bytes([off[-1] ^ 1])):
        raise ValueError("Truncated or corrupt packet accepted")
    print("Checks passed. Example light frames (decimal payload -> hex frame)")
    for payload in [(0, 100, 1), (1, 100, 1), (2, 100, 1), (1, 25, 1),
                    (1, 0, 0), (2, 100, 0), (0, 100, 0)]:
        print(payload, "->", frame(0x20, bytes(payload)).hex(" ").upper())


if __name__ == "__main__":
    main()
