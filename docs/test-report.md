# XTM 330 test report – 13 December 2026

## Findings

The LCD backlight is yellow-green. **The color setting controls the LED
to the left of the display.** A single command controls both lights
independently. See the [wire protocol](protocol.md) for exact frames.

| Test environment | Observed on this unit |
| --- | --- |
| Model | Rack-mounted WatchGuard XTM 330 (NC5AE7) |
| System | OpenWrt 25.12.5 r33051-f5dae5ece4, Linux 6.12.94, mpc85xx/p2020 |
| U-Boot | 2011.03, WatchGuard 334788, 20 January 2012 |
| Failsafe U-Boot | 2011.03, 7 June 2011, read from the failsafe partition |
| Panel version | `Lanner_09A_080717-` followed by two spaces |
| Connection | SSH jump host, then the local serial port on the router |

Isabel suggested trying ttyS1 at 19200 baud. We completed the investigation
without opening the chassis or restarting the router. We changed the LCD
text temporarily, saved no permanent panel settings and restored the serial
port settings after the tests.

## Panel tests in chronological order

1. **Keys.** Up, Down, Left and Right produced four press and four release
   events. All 40 bytes formed eight valid packets. We sent no bytes to
   the panel during this test.
2. **Text.** The display initially showed WatchGuard. With 20 bytes per row,
   the panel acknowledged both rows and we saw the new text. Shorter
   requests for the first row produced different replies.
3. **Initial backlight test.** Command `0x0E` with value 100 produced no
   reply or visible change. A ping succeeded immediately afterwards.
   The `0x1E` status query and empty `0x0D` and `0x0E` requests received no
   replies. We never sent a new contrast value.
4. **Command 0x20.** The XTM 330 source led us to this command. The LCD
   stayed yellow-green in all three color modes. The LED was off in the
   default mode and blinked green or red in the other modes. It kept
   blinking when we turned off only the backlight. Setting the color
   to 0 turned the LED off.
5. **Blink interval.** The green LED blinked faster at 25 than at 100.
   At 0, the LED stayed solid green with the LCD backlight off.
6. **Brightness.** We applied 1, 50, 100 and 1 for five seconds each,
   without turning the backlight off between steps. We saw no difference
   and finished with 0. We used no light meter. Use 0 and 1 in software.

## Open questions

- **Contrast.** OpenWrt exposed no separate LCD or backlight controls.
  We found no dedicated contrast command in the XTM code. Physical
  adjustment remains unverified.
- **LED.** We did not test steady red or measure the blink period or
  duty cycle. The value 100 has no confirmed time unit.
- **LCD.** We have not tested every backlight value, non-ASCII characters,
  key repeat or behavior during a reboot.

## First service trial

We ran the PowerPC binary from `/tmp`. The panel acknowledged all four
pages and the return to Home. Both sensors read 45 °C, the fan ran at
1826 RPM and PWM duty was 33%. UCI read the configuration and the
program exited cleanly on SIGTERM.

## Permanent installation and physical key test

We installed the same PowerPC binary on the XTM 330. SHA-256 checksums
for the installed binary, init script and UCI configuration matched the
build files. The service started under procd and the panel continued to
respond. The operator confirmed that all four physical arrow keys worked.
Before v0.7, Right and Down advanced one page and Left and Up went back.

We enabled startup at boot and verified the startup symlink. We did
not reboot the router to test startup.

## Related fan observations

The separate xtm330-fan-control project covers fan control. During the
LCD investigation, one W83793 reading at `/sys/bus/i2c/devices/0-002d`
showed 46 °C on temp5 and temp6, PWM1 at 84, fan1 at 1829 RPM and both
PWM2 and PWM3 at 192. All other tachometers read zero. We left fan
settings untouched during the LCD tests. Whether PWM3 drives the unused
FAN2 header remains unconfirmed.

## Hierarchical menu (0.7.0, 2026-12-13)

The serial simulator checked all menu branches, port wraparound, mixed
physical and remote input, back navigation and an accelerated idle timer.
The timer test also checked that polling leaves the deadline unchanged and
that rotation resumes with a custom two-page order.

On the XTM 330, remote arrow events through luci.xtm330.panel opened
Network, Ports and Port 6. The panel acknowledged 1000 Mbit/s full duplex.
Returning to Network and opening WAN traffic showed a sampling message
followed by live RX and TX rates. The installed binary matched the PowerPC
build and the UCI file remained byte-for-byte unchanged. These checks used
the acknowledged panel rows. They do not verify physical key travel or
optical output.

## Custom menu editor (0.8.0, 2026-12-13)

Native simulations covered navigation, custom rows, four levels and
fallback for invalid trees. The LuCI tests checked all 42 row presets
against the native parser. A separate UCI configuration in RAM on the
XTM 330 round-tripped a sample tree that the PowerPC binary accepted.

After upgrading the daemon and init script, the service was running and
enabled. The panel reported online and the existing configuration checksum
matched its backup. LuCI registered the editor and served both static files.
Browser preview tests used simulated settings. Applying a custom menu
through an authenticated session was left for the owner to test.


## Follow-up verification

The owner later saved a top-level Uptime screen through LuCI. The running
daemon and the LuCI panel RPC both reported item 7 of 7. The automatic
status page rotation remained separate. See the [APK migration trial](packaging.md#verification-status)
for the subsequent package installation. Startup at boot was enabled.
A later reboot with the unsigned LCD package confirmed startup via RPC. Physical display behavior during boot was not observed.

## Signed APK upgrade on 2026-12-13

One WatchGuard XTM 330 (NC5AE7) running OpenWrt 25.12.5 and APK 3.0.5
upgraded `xtm330-lcd` from **0.8.0-r1** to **0.8.0-r2** in a
[combined three-package transaction](https://github.com/reptilebrain/luci-app-xtm330/blob/main/docs/distribution.md#signed-upgrade).
The router rejected all three signatures before the verified HardHQ
public key was added to `/etc/apk/keys/`. Its default trust store then
accepted all three. The operator simulated the offline upgrade first.
No trust bypass or force options were used.

The daemon was running after its upgrade hook. The panel RPC reported
online with two nonempty rows and the page changed from 3 to 2 on
successive checks. The LCD configuration and menu file matched the backup.
This check did not include a visual inspection or physical key presses.

The upgrade itself did not include a reboot or removal. Clean installation
remains unverified on hardware.

## Signed package reboot on 2026-12-13

A separate normal reboot on the same XTM 330 (NC5AE7, OpenWrt 25.12.5)
confirmed automatic startup with LuCI 0.8.0-r3, LCD 0.8.0-r2 and fan
control 0.5.2-r2 installed together. The boot ID changed and SSH
returned after 42 seconds. No manual service restart was needed.

The package inventory and startup links were unchanged. All 17
configuration files, 26 package files and both APK public keys matched
their pre-reboot SHA-256 hashes.

The LCD daemon started automatically. The panel RPC reported two
nonempty rows and an online panel. The page changed from 3 to 0 with
rotation set to 10 seconds. This test did not include visual inspection
of the display or physical key presses.

## Removal and reinstallation on 2026-12-13

On one WatchGuard XTM 330 (NC5AE7) running OpenWrt 25.12.5, the operator
backed up the system, simulated each transaction and removed only
`xtm330-lcd` 0.8.0-r2. The other two packages in the signed set
(LuCI 0.8.0-r3, LCD 0.8.0-r2, fan control 0.5.2-r2) stayed installed.
The same signed APK passed default trust verification and was reinstalled
offline without force options or a trust bypass. APK warned about missing
cached indexes. The boot ID did not change.

The package files, startup links, daemon and socket disappeared.
The LCD configuration remained unchanged. LuCI reported the panel
offline, LCD and settings unavailable, and fan control available.
Both fan curves, automatic modes and mappings stayed active. PWM
remained at 84, temperatures were 43–44 °C and speed was 2,915–2,954 RPM.

The post-install hook logged a `ubus service delete` warning (`Not found`)
for `xtm330-lcd`, consistent with restart attempting to stop an absent
service. The daemon was enabled and running afterwards. LuCI detected
all components again and panel RPC confirmed page rotation.

While the package was absent, the LuCI history process kept its PID
and the latest sample advanced by 10 seconds between reads. The dashboard
and fan JavaScript files served over HTTP matched disk.

All seven port link states and speeds matched. No fan alarm appeared in
32 samples about one second apart. Shorter transients cannot be excluded.
After reinstallation the package inventory, APK world file, startup link
targets and hashes of 17 configuration files, 26 package files and both
APK public keys matched the backup. This test did not cover standalone
operation, an authenticated browser session or physical panel checks.

## Direct start on reinstallation

On 2026-12-13, after a verified backup, the operator removed `xtm330-lcd`
0.8.0-r2 and installed a locally signed 0.8.0-r3 candidate offline on one
XTM 330 running OpenWrt 25.12.5. Both transactions were simulated first.
APK accepted the signature with the existing trust store. The install hook
used `start` instead of `restart`. No missing-service warning appeared.
APK still warned about missing cached indexes.

Panel RPC reported two populated rows and the page changed from 1 to 3.
The 17 configuration files, 26 package files, two public keys, startup
links and active fan curves matched the backup. No reboot, in-place
upgrade, authenticated browser session or physical panel test was performed.
The packaged hook also propagated a simulated start failure in host tests.

## Published APKs on 2026-12-13

One WatchGuard XTM 330 (NC5AE7) on OpenWrt 25.12.5 ran LuCI 0.8.0-r4,
LCD 0.8.0-r3 and fan control 0.5.2-r2 individually on an existing system.
The operator simulated each transaction and installed the downloaded
GitHub Release APKs offline using the default trust store. No force
options or signature bypass were used. Only offline index warnings
appeared. Each single-package state retained 172 packages and all 17
configuration files. Only the two companions were absent.

With only the LCD package installed, four direct socket reads showed
the daemon online with two populated rows. The page changed from 0 to 2.
The fan controller was absent and PWM1 was set to 252 manually.

### Reboot with all three published packages

The installed APK identifiers and registered hook IDs matched the
release downloads. The boot ID changed and SSH returned after 42 seconds.
No manual service restart was needed. All 174 packages, APK world entries,
startup link targets and hashes of 26 package files, 17 configuration
files and both public keys matched the pre-reboot backup.

The LCD daemon started automatically. Panel RPC reported two populated
rows and the page changed from 1 to 3.

These checks did not cover a clean image, boot with only one component,
an authenticated browser session or physical panel interaction.

## Individual signed upgrade on 2026-12-13

On one WatchGuard XTM 330 (NC5AE7) running OpenWrt 25.12.5, the operator
backed up the system and tested `xtm330-lcd` 0.8.0-r2 to 0.8.0-r3
twice. Before each trial, only this package was downgraded to 0.8.0-r2.
Each offline transaction was simulated first. The published APKs passed
SHA-256 and signature checks with the router's default trust store.
No package removal, force option, signature bypass or reboot was needed.
APK reported only missing offline index warnings.

| State of `xtm330-lcd` before upgrade | Observed after upgrade |
| --- | --- |
| Running, autostart enabled | The process restarted with a new ID and autostart remained enabled. Panel RPC reported the LCD online. |
| Stopped, autostart disabled | Both checks found no process and autostart remained disabled. LuCI detected the installed LCD component while panel RPC reported it offline. |

The LuCI history process kept the same ID and continued collecting samples.
The operator then manually enabled and started `xtm330-lcd`.
All 17 configuration hashes matched at every checkpoint. No unrelated
package changed.

After both packages returned to normal operation, history advanced and
the panel changed pages. The 174-package inventory, APK world entries,
hook IDs, 26 package file hashes, public keys, startup links, seven port
link states and speeds, and both fan tables matched the baseline.
PWM stayed at 84 with no alarm at the sampled checkpoints.

These trials did not cover a stopped service with autostart enabled,
an authenticated browser session, physical keypad checks or an individual
fan package upgrade.

## Boot and recovery on 2026-12-14

On one WatchGuard XTM 330 (NC5AE7) with OpenWrt 25.12.5 and xtm330-lcd 0.8.0-r3,
the LCD daemon started with only the LCD package installed. A socket command opened the main menu. The LCD daemon stayed inactive when disabled at boot.

The separate signed 0.8.0-r2 to 0.8.0-r3 upgrade started the stopped LCD daemon because autostart was enabled. The companion process ID stayed unchanged.

Five supervised boots covered each package alone, history and LCD
disabled together, and fan autostart disabled separately. The 17 settings
files and two public keys matched after each boot. **A temporary cooling
script selected manual PWM1 252 when fan control was absent or disabled.**
Do not rely on an earlier hardware setting surviving a reboot.

The official 25.12.6 image lost all seven Ethernet ports during PHY setup.
After serial failsafe recovery to 25.12.5 and signed offline reinstall,
the 17 settings files, both keys and all 26 XTM package files matched
the original hashes. The panel reported online through RPC.

[Serial recovery and firmware limits](https://github.com/reptilebrain/luci-app-xtm330/blob/dd27fc3e4ca4794a76e75d7a8047af118bdfd15e/docs/serial-recovery.md) covers the separate archive permissions issue,
the 46 other package version changes and the driver fix awaiting testing.
Clean installation, interactive browser and keypad checks after recovery,
and recovery from a failed APK hook on hardware remain unverified.

## OpenWrt package updates on 2026-12-14

One WatchGuard XTM 330 (NC5AE7) stayed on OpenWrt 25.12.5
(`r33051-f5dae5ece4`). Comparing the recovered system before the first
update with the final reboot showed 54 version changes across the same
174 installed packages. The earlier count of 46 compares the inventories
immediately before and after firmware recovery. All three XTM packages
kept their versions throughout the updates.

After a verified backup and a simulation, the final transaction upgraded
only `netifd` (2026.02.26~cbb83a18-r1 to r2) and `odhcp6c`
(2026.06.20~07d324ee-r1 to 2026.06.27~10a52220-r3). After a serial-monitored
reboot, the binaries and both DHCP scripts matched the staged files.
SHA-256 checks matched the pre-transaction baseline for 20 settings,
key and APK state files and 23 files from the XTM package lists.
The earlier recovery check covered 26 XTM files.

With `xtm330-lcd` 0.8.0-r3, the LCD service started automatically.
The panel status RPC reported the display online, and the saved LCD
configuration matched its previous hash. This check did not exercise
the physical keys or visually confirm the display.

All seven Ethernet ports retained their link states. IPv4 WAN and LAN
addresses were unchanged and DNS resolution worked. WAN6 remained
pending without a global IPv6 address, as before the update. After
refreshing the configured feeds, `apk list --upgradable` returned no
entries at the time of the check. OpenWrt 25.12.6 was not retested.

[Back to the documentation index](../README.md#documentation)
