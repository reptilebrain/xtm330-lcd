# xtm330-lcd

LCD service for the **WatchGuard XTM 330 (NC5AE7)** running OpenWrt.
The C daemon drives both display rows, reads the arrow keys and controls
the backlight. Includes a procd init script, UCI settings and offline tests.
On one XTM 330 running OpenWrt 25.12.5, the installed service started
under procd and all four physical arrow keys worked. Startup at boot
was enabled but has not been tested with a reboot.

**[Build, try and install](docs/service.md)** · Right/down advance one page.
Left/up go back. Pages wrap in either direction.

| Page | Live data |
| --- | --- |
| Home | Model and OpenWrt version |
| Cooling | Two temperatures, fan RPM and PWM duty |
| Network | WAN and LAN IPv4 addresses |
| System | CPU usage, RAM usage and uptime |

Pages rotate every 10 seconds. A key press lights the display and keeps
the selected page visible for 30 seconds. The indicator defaults to off.
The service only reads fan sensors and leaves fan control to the existing driver.

**Svenska** · [Användarguide](docs/anvandarguide.md) · [Testprotokoll och slutsatser](docs/testprotokoll.md)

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
