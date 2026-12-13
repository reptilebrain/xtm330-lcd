# XTM 330 LCD user guide

## Navigate the LCD

Select **Status → XTM330** in LuCI or use the four keys on the appliance.
Both operate the same menu. A key press also wakes the LCD in automatic
backlight mode. The menu itself is read-only.

| Key | Status pages | Menu |
| --- | --- | --- |
| Up / Down | Previous / next enabled page | Previous / next item, wrapping at either end |
| Left | Wake without changing pages | Return one level and keep the selection |
| Right | Open Main menu | Open the highlighted item |

After 30 seconds without an arrow press the previous status page returns.
Rotation resumes after its configured interval. Manual mode stays on that
page. Polling, LED tests and remote backlight commands do not count as
navigation. Backlight timeout and menu timeout are independent.

| Main menu | Available screens |
| --- | --- |
| Overview | Both temperatures and Fan 1 RPM |
| Network | WAN and LAN IPv4 addresses, Ports 0–6, WAN traffic |
| System | CPU and RAM usage, uptime, used and total overlay storage in MiB |
| Cooling | Temperatures, fan speed and alarm, PWM1 duty |
| Display | Configured backlight, rotation and status LED policies |
| About | Appliance model and LCD service version |

For example, press Right, Down, Right, Down, Down, Right to open Ports.
Press Up to wrap to Port 6, then Right for its negotiated speed and duplex.
Up and Down move directly between adjacent detail screens. When a sibling
has children, the menu highlights that group for selection instead.

WAN traffic reports RX and TX in decimal kbit/s based on byte counter
differences over approximately two seconds. The first reading shows
Sampling. Missing counters show Unavailable. Port numbers correspond to
Linux port0 through port6. Changing the rotation order or hiding a status
page leaves the menu intact. Edit persistent settings in **System → XTM 330 LCD**.

## Build a custom screen

Custom menus require xtm330-lcd 0.8.0 and luci-app-xtm330 0.8.0.
Upgrade the daemon and init script together. The built-in menu remains
active until you apply a custom layout.

In **System → XTM 330 Menu**, click **+ Screen** and name it **Load and fan**.
Choose **CPU usage** for the first row and **Fan 1 RPM** for the second.
Move the screen to the top of the main menu. Try the arrows in **Preview**
to check the layout with sample data. This leaves the real display alone.

Choose **Save & Apply**. Once the service restarts, press Right twice from
a status page to open the new first screen with live readings. Left returns
to the menu. The automatic status rotation is independent of your menu.
To remove all customizations to the menu, choose **Restore defaults** and
then **Save & Apply**.

## Display pages

| Page | Readings |
| --- | --- |
| 1. Home | Model and installed OpenWrt version |
| 2. Cooling | Temperatures from temp5 and temp6, fan RPM and PWM1 duty cycle |
| 3. Network | WAN and LAN IPv4 addresses. Two dashes indicate a missing address. |
| 4. System | CPU and memory usage, plus uptime in days and hours, minutes and seconds |

The fan percentage is the PWM1 control value divided by 255 and expressed
as a percentage. Use the RPM reading to check actual speed. The LCD
service reads the sensors without changing the fan curve or network settings.

With the defaults, pages rotate every 10 seconds. A key press lights
the display and keeps the selected page visible for 30 seconds.

## Backlight and status LED

The LCD has a yellow-green backlight. The separate LED to its left is
off by default. You can set it to steady green while the service runs.
The LED does not indicate internet connectivity.

Manual tests also confirmed red and green blinking. Automatic mode follows the Fan 1 alarm.
Green means clear, red means active and off means unavailable. See the [test report](test-report.md) for the hardware
tests and their results.

## Settings

With luci-app-xtm330 0.4.0, open **System → XTM 330 LCD**. Preview
changes locally with sample data, then select **Save & Apply** to update
the physical panel. Upgrade both the daemon and init script while keeping
your existing configuration.

For command-line setup, run these commands on the OpenWrt router. Check your current settings
with `uci show xtm330-lcd` before making changes. The configuration
file is `/etc/config/xtm330-lcd`.

| Option | Default | Effect |
| --- | --- | --- |
| backlight_timeout | 30 | Seconds before the light turns off. 0 keeps it on. |
| rotate_interval | 10 | Seconds between pages. 0 selects manual navigation. |
| light_mode | 0 | 0 automatic, 1 always on, 2 always off |
| led_mode | legacy green_led | 0 off, 1 green, 2 red, 3 automatic |
| led_blink | 0 | 0 steady, 25 fast, 100 slow |
| page1 to page4 | 0, 1, 2, 3 | Home, Cooling, Network, System. Use a dash to skip a slot. |
| wan_device | port0 | Linux device name for WAN |
| lan_device | br-lan | Linux device name for LAN |

Both timers accept 0 to 86400 seconds. In automatic backlight mode with rotation enabled, the
longer of the two timers determines the pause after a key press.

### Select manual navigation and a steady green LED

```sh
uci set xtm330-lcd.main.rotate_interval='0'
uci set xtm330-lcd.main.led_mode='1'
uci commit xtm330-lcd
/etc/init.d/xtm330-lcd restart
```

### Restore the defaults for these two options

```sh
uci set xtm330-lcd.main.rotate_interval='10'
uci set xtm330-lcd.main.led_mode='0'
uci commit xtm330-lcd
/etc/init.d/xtm330-lcd restart
```

## Troubleshooting

Check service status, startup settings and logs on the router.

```sh
/etc/init.d/xtm330-lcd status
/etc/init.d/xtm330-lcd enabled && echo "Startup enabled"
logread -e xtm330-lcd
```

- **The page stays the same.** Check that `rotate_interval` is above 0
  and wait for the pause after the last key press to expire. The last
  text can remain visible after the service stops.
- **The arrows do not respond.** Verify that the service is running and
  no other program is using `/dev/ttyS1`. Stop the service before manual
  serial tests. The system console uses `/dev/ttyS0`.
- **An IP address is wrong or missing.** Compare `ip -4 addr` with
  `wan_device` and `lan_device`. Use the Linux device names.
- **Temp unavailable or Fan unavailable.** Check for the sensor files
  under `/sys/bus/i2c/devices/0-002d/`.

[Build and installation](service.md) · [Wire protocol](protocol.md) · [Sources](sources.md)

[Back to the documentation index](../README.md#documentation)
