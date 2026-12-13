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
| Connection | SSH via segfault, then the local serial port on the router |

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
Right and Down advance one page. Left and Up go back one page.

We enabled startup at boot and verified the startup symlink. We did
not reboot the router to test startup.

## Related fan observations

The separate xtm330-fan-control project covers fan control. During the
LCD investigation, one W83793 reading at `/sys/bus/i2c/devices/0-002d`
showed 46 °C on temp5 and temp6, PWM1 at 84, fan1 at 1829 RPM and both
PWM2 and PWM3 at 192. All other tachometers read zero. We left fan
settings untouched during the LCD tests. Whether PWM3 drives the unused
FAN2 header remains unconfirmed.
