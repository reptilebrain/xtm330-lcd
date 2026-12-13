# xtm330-lcd for OpenWrt

Target the WatchGuard XTM 330 (NC5AE7) on OpenWrt 25.12.5.
This is a standalone APK build for a running router. A firmware image
build and an attended firmware upgrade are separate workflows.

## Build and verify

Use a clean checkout on x86-64 Linux with Git, curl, GNU coreutils,
findutils, Python 3, tar and zstd. Run from the repository root.

```sh
./packaging/build.sh
cd dist
sha256sum -c xtm330-lcd-0.8.0-r1.apk.sha256
```

The script verifies the pinned OpenWrt SDK archive before extraction,
then uses its apk-tools and fakeroot. It checks ownership, exercises
installation and removal with dependency stubs and scripts disabled in
an isolated APK database, and tests the embedded hooks with mock services.
The GitHub Actions test job uploads the APK and checksum. The checksum
detects corruption. Verify the source and build independently before
trusting an unsigned package. Never install artifacts from unreviewed PRs.

For signed builds set `APK_SIGN_KEY` to an absolute path to a private APK
signing key outside the checkout. Install the matching trusted public key
on the router separately. CI builds are unsigned.

## Install on a clean device

Required packages: `libc`.
The daemon is a powerpc_8548 executable. Check that /dev/ttyS1 is free.
The W83793 driver supplies optional cooling readings.

If the package manager reports a non-repository package, keep a copy
off-device and use --force-non-repository only for the verified local APK.

Transfer the APK and checksum to /tmp on the router over SSH. Check
the device model, then run these commands on the router for a locally
built, verified unsigned package. Omit --allow-untrusted for trusted
signed builds.

```sh
cd /tmp
test "$(cat /tmp/sysinfo/model)" = 'WatchGuard XTM 330 (NC5AE7)' &&
    sha256sum -c xtm330-lcd-0.8.0-r1.apk.sha256 &&
    apk add --allow-untrusted ./xtm330-lcd-0.8.0-r1.apk
/etc/init.d/xtm330-lcd status
```

The initial install enables and starts the service. Install a higher
package revision with the same apk add command and the new filename.
Upgrades preserve the boot enable flag and restart enabled services.


## Existing manual installations

Back up existing files and service settings off the device first.
Check for unmanaged files at the package destinations. Do not force
overwrites. Stop and disable the manual service in a maintenance window
and move its program files out of the installation paths before adding
the APK. Keep /etc/config/xtm330-lcd in place. The installer copies defaults
only when the file is absent. Move the old daemon and init script.
If installation fails, restore the backed-up files and previous service
state before rebooting.

## Remove

```sh
apk del xtm330-lcd
```

The service stops and switches off the backlight and indicator.
The LCD configuration and custom menu remain available for reinstall.

For **complete removal**, only after successful removal and a backup,
explicitly delete the saved configuration with `rm -f /etc/config/xtm330-lcd`.
The package adds a sysupgrade keep rule for that file while installed.

Save the APK and user data off-device before a firmware upgrade.
Custom APKs are not available from the official OpenWrt feeds.
