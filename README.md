# xtm330-lcd

Serial front-panel protocol for the **WatchGuard XTM 330 (NC5AE7)** running
OpenWrt. Tested on one unit on 2026-12-13. This project contains field notes
and an offline packet checker. It installs nothing on the router.

**Svenska** · [Testprotokoll och slutsatser](docs/testprotokoll.md)

## What works

| Function | Interface |
| --- | --- |
| Two rows of 20 characters | Send 20 ASCII bytes with `0x07` or `0x08` |
| Four arrow keys | Listen for `0x80` press and release reports |
| Yellow-green LCD backlight | Third data byte of `0x20`, use 0 or 1 |
| Separate indicator left of the LCD | First byte selects off, green or red. Second byte controls blinking. |

**To turn both lights off**, send the complete frame `20 03 00 64 00 1E 88`.
Setting only the last data byte to zero leaves the selected indicator active.
The LCD text remains readable with ambient light.

## Start here

1. Read the [wire protocol and annotated examples](docs/protocol.md).
2. Run `python3 tools/frames.py` on a workstation to validate captured frames
   and print example packets. Only the Python standard library is required.
   The checker never opens a serial port.
3. Compare results with the [bench log](docs/testprotokoll.md) and
   [source references](docs/sources.md).

The tested UART is **/dev/ttyS1, 19200 baud, 8N1**. Leave the system console
on `/dev/ttyS0` alone. Contrast control, exact blink timing and compatibility
with other panel revisions remain open.
