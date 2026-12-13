# Running xtm330-lcd

## Build and test

On x86_64 Linux, use make, a C compiler, Python 3, curl, coreutils,
file, tar and zstd. From the repository root run

```sh
make test
./tools/build-openwrt.sh "$HOME/.cache/xtm330-lcd"
```

The native executable at the repository root is for the Linux simulation.
The build script verifies the pinned SHA-256 of the OpenWrt 25.12.5
mpc85xx/p2020 toolchain and stages the router files in **build/openwrt**.
The PowerPC executable needs only the target musl libc. It handles termios
directly. No Python or stty package is needed on OpenWrt.

## Temporary test

Use the router's SSH destination in place of ROUTER. Check the model,
ensure ttyS1 is free and stop any previous display service first.
Transfer only the target executable for a foreground trial.

```sh
ssh ROUTER 'cat /tmp/sysinfo/model; ls -l /proc/[0-9]*/fd/* 2>/dev/null | grep ttyS1 || true'
ssh ROUTER 'cat > /tmp/xtm330-lcd-test && chmod 755 /tmp/xtm330-lcd-test' < build/openwrt/usr/sbin/xtm330-lcd
ssh -t ROUTER '/tmp/xtm330-lcd-test -v -r 4 -t 15'
```

Press Ctrl-C to stop. The daemon sends both lights off, restores the
saved serial settings and leaves the last text on the LCD. Verbose mode
prints acknowledged rows including IP addresses. It is off by default.

## First installation

The following example assumes no existing installation. Inspect existing
files before upgrades and preserve local UCI settings. Run on the build host.

```sh
cd build/openwrt
ssh ROUTER 'cat > /usr/sbin/xtm330-lcd && chmod 755 /usr/sbin/xtm330-lcd' < usr/sbin/xtm330-lcd
ssh ROUTER 'cat > /etc/init.d/xtm330-lcd && chmod 755 /etc/init.d/xtm330-lcd' < etc/init.d/xtm330-lcd
ssh ROUTER 'test -e /etc/config/xtm330-lcd || cat > /etc/config/xtm330-lcd' < etc/config/xtm330-lcd
ssh ROUTER '/etc/init.d/xtm330-lcd start'
ssh ROUTER '/etc/init.d/xtm330-lcd status; logread -e xtm330-lcd'
```

After testing the display and keys, use `/etc/init.d/xtm330-lcd enable`
on the router for startup at boot. To undo, run
`/etc/init.d/xtm330-lcd disable` and `/etc/init.d/xtm330-lcd stop`.
This is a manual installation. Recheck the binary after firmware upgrades.

## Custom menu format

Upgrade both the binary and init script while the service is stopped.
Preserve /etc/config/xtm330-lcd. The init script passes the optional
`main.menu_tree` string as one argument to `-M`. A missing or empty option
selects the built-in menu. Invalid custom trees fall back to that menu
without rewriting UCI.

Records appear in depth-first order, separated by semicolons. Use
`depth|name` for a submenu and `depth|name|row1|row2` for a screen.
Depth starts at 0 and ends at 3. Only submenus may have children, and
each must have at least one. Allow 1–48 records, at most 3072 bytes.
Names allow 1–13 characters for submenus and 1–18 for screens.
Use printable ASCII excluding double quotes, backslashes, semicolons
and vertical bars. Prefix literal rows with `=` followed by up to 20
characters. Numeric row IDs select built-in data, for example 22 for
CPU usage and 30 for Fan 1 RPM.

Validate a two-screen submenu without opening the serial device or
changing settings. Exit code 0 means valid and 2 means invalid.

```sh
xtm330-lcd --check-menu '0|Health;1|Load and fan|22|30;1|Location|=Rack A|=Shelf 4'
```

## Settings

Edit section `main` in `/etc/config/xtm330-lcd` and restart the service.

| UCI option | Flag | Default | Behavior |
| --- | --- | --- | --- |
| backlight_timeout | -t | 30 | Seconds since launch or last press. 0 keeps the light on. |
| rotate_interval | -r | 10 | Seconds per page. 0 selects manual navigation. |
| light_mode | -m | 0 | 0 timed, 1 locked on, 2 locked off |
| led_mode | -g | legacy green_led | 0 off, 1 green, 2 red, 3 automatic Fan 1 alarm |
| led_blink | -b | 0 | 0 steady, 25 fast, 100 slow |
| page1 through page4 | -p | 0123 | Concatenated page IDs. A dash skips a slot. |
| wan_device | -w | port0 | Linux device name for WAN IPv4 |
| lan_device | -l | br-lan | Linux device name for LAN IPv4 |

Page IDs are 0 Home, 1 Cooling, 2 Network and 3 System. Use one to
four distinct IDs. For example, 31-- cycles between System and Cooling.
The daemon rejects repeated pages and empty selections.
Automatic LED mode samples fan1_alarm every two seconds. Zero gives
green, one gives red and missing or invalid data leaves the LED off.
The panel API reports mode (backlight policy) and blink (active hardware
interval). An LED test temporarily overrides the color and blink pattern.

Both timers accept 0 to 86400 seconds. In timed mode, manual navigation pauses rotation for
the longer of the two timers. Presses take effect immediately, releases are
ignored. The LCD continues to update when dark.

The daemon samples roughly every two seconds and skips unchanged rows.
Temperature and fan values come from the W83793 at I2C 0-002d.
PWM is expressed as a percentage of 255. CPU uses consecutive /proc/stat
samples and treats iowait as idle. RAM uses MemAvailable. Missing IPv4
addresses show as two dashes. Display text uses ASCII.

The service takes an advisory lock, verifies a ping before changing the
display and retries an unanswered command once. A failed exchange exits
the daemon. The init script requests bounded procd restarts. Other serial
tools may ignore the lock, so stop the service before manual tests.
