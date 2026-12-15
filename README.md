# xtm330-lcd

[![CI](https://github.com/reptilebrain/xtm330-lcd/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/reptilebrain/xtm330-lcd/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/reptilebrain/xtm330-lcd)](https://github.com/reptilebrain/xtm330-lcd/releases/latest)
![Tested on OpenWrt 25.12.5](https://img.shields.io/badge/OpenWrt-25.12.5-0072bc?logo=openwrt&logoColor=white)
[![MIT License](https://img.shields.io/badge/license-MIT-238636)](LICENSE)

Use the two-line LCD and four arrow keys on a **WatchGuard XTM 330** to check OpenWrt
status directly at the rack. The service runs independently of LuCI and the fan controller.

![Virtual front panel showing two temperature readings and fan speed on the LCD](docs/images/panel.png)

*The optional LuCI front panel shows the Cooling page with sample readings.*

## Key features

- Rotate through Home, Cooling, Network and System, or browse a custom menu.
- Set the backlight timeout and control the separate Arm/Disarm indicator.
- Mirror the physical display in LuCI through a private local socket.

## Supported hardware and requirements

Tested on one XTM 330 (NC5AE7) with OpenWrt 25.12.5 and a Lanner 20×2 panel.
The PowerPC daemon uses musl, procd and UCI. Cooling readings need the W83793 driver.
Reserve **/dev/ttyS1** for the panel and leave the **/dev/ttyS0** console alone.

## Quick installation

**Recommended for OpenWrt 25.12.5** · [HardHQ APK repository](https://apk.hardhq.com/)

**Firmware warning.** On this XTM 330, OpenWrt 25.12.6 lost all seven Ethernet ports. [Boot tests and recovery to 25.12.5](docs/test-report.md#boot-and-recovery-on-2026-12-14).

Back up the router first. [Verify the key and add the repository once](docs/packaging.md#install-from-hardhq).
If you installed files manually, [review migration steps](docs/packaging.md#existing-manual-installations) before proceeding.
After setup, review the simulation.

```sh
apk add --simulate xtm330-lcd
```

If the proposed changes are expected, install the package.

```sh
apk add xtm330-lcd
```

**Alternative download from GitHub Releases**

**[Latest release](https://github.com/reptilebrain/xtm330-lcd/releases/latest)** · [Signed APK (0.8.0-r3)](https://github.com/reptilebrain/xtm330-lcd/releases/download/v0.8.0-r3/xtm330-lcd-0.8.0-r3.apk) · [SHA-256](https://github.com/reptilebrain/xtm330-lcd/releases/download/v0.8.0-r3/xtm330-lcd-0.8.0-r3.apk.sha256) · [Public key](https://github.com/reptilebrain/xtm330-lcd/releases/download/v0.8.0-r3/hardhq-xtm330-2026.pem) · [Release notes](https://github.com/reptilebrain/xtm330-lcd/releases/tag/v0.8.0-r3)

Verify the HardHQ public key and signature first. [Hardware checks](docs/test-report.md#published-apks-on-2026-12-13) covered 0.8.0-r3 running alone and a reboot with all three published packages installed. The [signed upgrade from 0.8.0-r2 to 0.8.0-r3](docs/test-report.md#individual-signed-upgrade-on-2026-12-13) preserved the autostart setting in the first two trials. Clean installation remains untested. Do not install over manual files. [Verify the download and review migration steps](docs/packaging.md#download-and-verify).

### Manual alternative

1. On x86-64 Linux, [check the prerequisites](docs/service.md#build-and-test) and run `make test`.
2. Run `./tools/build-openwrt.sh "$HOME/.cache/xtm330-lcd"` to build the PowerPC binary.
3. [Try the display and install the service](docs/service.md#temporary-test) from `build/openwrt`. Press **Right** on a status page to open the menu.

## Documentation

| Guide | What it covers |
| --- | --- |
| [OpenWrt packages](docs/packaging.md) | Verify, install, migrate or remove an APK |
| [Compatibility and distribution](https://github.com/reptilebrain/luci-app-xtm330/blob/main/docs/distribution.md) | Tested versions, lifecycle checks and signed HardHQ repository |
| [User guide](docs/user-guide.md) | Navigate, change settings and troubleshoot the panel |
| [Service guide](docs/service.md) | Build, install, configure UCI and call the local API |
| [Wire protocol](docs/protocol.md) | UART settings, frame checks, key reports and lights |
| [Hardware test report](docs/test-report.md) | Observations, firmware revisions and open questions |
| [Sources](docs/sources.md) | WatchGuard references and comparison hardware |
| [Contributing](CONTRIBUTING.md) | Run local checks and submit changes |

## Related projects

- [luci-app-xtm330](https://github.com/reptilebrain/luci-app-xtm330) displays live readings and provides optional controls in LuCI.
- [xtm330-fan-control](https://github.com/reptilebrain/xtm330-fan-control) programs the W83793 fan curve for Fan 1.

## License

[MIT](LICENSE)

<!-- tools/frames.py checks the lights-off fixture here. See docs/protocol.md for the wire format.
20 03 00 64 00 1E 88
-->
