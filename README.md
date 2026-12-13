# xtm330-lcd

[![CI](https://github.com/reptilebrain/xtm330-lcd/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/reptilebrain/xtm330-lcd/actions/workflows/ci.yml)
[![Version 0.8.0](https://img.shields.io/badge/version-0.8.0-c8102e)](src/xtm330-lcd.c)
![Tested on OpenWrt 25.12.5](https://img.shields.io/badge/OpenWrt-25.12.5-0072bc?logo=openwrt&logoColor=white)
[![MIT License](https://img.shields.io/badge/license-MIT-238636)](LICENSE)

[Build, install and remove the OpenWrt APK](packaging/README.md)

LCD service for the **WatchGuard XTM 330 (NC5AE7)** running OpenWrt.
The C daemon drives both display rows, reads the arrow keys and controls
the backlight. Includes a procd init script, UCI settings and offline tests.
On one XTM 330 running OpenWrt 25.12.5, the installed service started
under procd and all four physical arrow keys worked. Startup at boot
was enabled but has not been tested with a reboot.

**[Build, try and install](docs/service.md)** · Press Right to open the main
menu. Up and Down browse, Right selects and Left goes back. The daemon
restores the previous status page after 30 seconds of menu inactivity.

| Page | Live data |
| --- | --- |
| Home | Model and OpenWrt version |
| Cooling | Two temperatures, fan RPM and PWM duty |
| Network | WAN and LAN IPv4 addresses |
| System | CPU usage, RAM usage and uptime |

Pages rotate every 10 seconds. A key press lights the display and keeps
the selected page visible for 30 seconds. The indicator defaults to off.
The service only reads fan sensors and leaves fan control to the existing driver.

[User guide](docs/user-guide.md) · [Hardware test report](docs/test-report.md)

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
3. Compare results with the [bench log](docs/test-report.md) and
   [source references](docs/sources.md).

The tested UART is **/dev/ttyS1, 19200 baud, 8N1**. Leave the system console
on `/dev/ttyS0` alone. Contrast control, exact blink timing and compatibility
with other panel revisions remain open.

## Custom LCD menus

Version 0.8.0 supports custom submenus and two-row screens through
**System → XTM 330 Menu** in luci-app-xtm330 0.8.0. Upgrade the daemon
and init script together. Existing installations retain the default menu
until a custom layout is applied. See the [user guide](docs/user-guide.md)
and [service configuration](docs/service.md).

## Display settings

With luci-app-xtm330 0.4.0, open **System → XTM 330 LCD** to set page
order, rotation, backlight policy and Arm/Disarm behavior. Upgrade both
the binary and init script. Keep the existing UCI file. See the
[user guide](docs/user-guide.md) for defaults and configuration examples.

## Local front panel API

The running daemon owns the serial port. A local client uses the private
`/var/run/xtm330-lcd.sock` socket (mode 0600) to query it or send one
command. Run `xtm330-lcd --panel status` as root to check the connection.

| Argument after `--panel` | Effect |
| --- | --- |
| status | Read JSON without waking the LCD |
| up, down | Previous or next status page or menu item |
| right | Open the main menu or select the highlighted item |
| left | Back one level. On a status page, wake without changing pages. |
| on, off | Wake or darken the backlight in automatic mode |
| green, red | Test the separate indicator for five seconds |
| reset | End the indicator test and restore the configured mode |

The v0.7.0 reply adds menu (current group), selection (highlighted
item) and detail (1 for an open detail screen). Outside the menu both
strings are empty. The page field retains the underlying status page.
Only arrow presses reset menu inactivity. LuCI sends the same four
navigation events as the physical keypad.

The two rows describe the last acknowledged screen. Light and LED values
reflect commands acknowledged by the panel. They cannot detect a failed
lamp. Key codes are 1 (up), 2 (down), 4 (left) and 8 (right). A zero key
means no recent input. While a key is shown, remote is 1 for a client
command and 0 for a physical button.

[luci-app-xtm330](https://github.com/reptilebrain/luci-app-xtm330) uses
this interface from version 0.3.0. Restart the service after upgrading the
binary. Run `make test` to exercise the socket with a simulated serial panel.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for local tests and the pull request workflow.
