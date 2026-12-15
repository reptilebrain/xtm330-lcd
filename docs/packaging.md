# OpenWrt packaging for xtm330-lcd

Target the WatchGuard XTM 330 (NC5AE7) on OpenWrt 25.12.5.
This is a standalone APK build for a running router. A firmware image
build and an attended firmware upgrade are separate workflows.

[Component compatibility and lifecycle tests](https://github.com/reptilebrain/luci-app-xtm330/blob/main/docs/distribution.md) · [Signing review](https://github.com/reptilebrain/luci-app-xtm330/blob/main/docs/distribution.md#signing-review)

## Install from HardHQ

Use the [signed HardHQ repository](https://apk.hardhq.com/) for stable releases on
OpenWrt **25.12.5** (`mpc85xx/p2020`, `powerpc_8548`). Keep the matching
OpenWrt feeds enabled for dependencies. Do not reuse this path on another
firmware version. [OpenWrt 25.12.6 lost all seven Ethernet ports on the test unit](test-report.md#boot-and-recovery-on-2026-12-14).

Back up settings and files off-device and keep recovery access available.
[Handle manual installations first](#existing-manual-installations). Do not force overwrites.

Required packages include `libc`.
The daemon is a powerpc_8548 executable. Check that /dev/ttyS1 is free.
The W83793 driver supplies optional cooling readings.

### One-time setup for all three packages

Run as root on the router. Stop on any error. The key grants system-wide APK
trust. For temporary trust instead, use the [GitHub Releases procedure](#download-and-verify).
Before enrolling the key, confirm its SHA-256 against this guide on GitHub
independently of the download server. The following checks an existing key
and refuses to replace it if the hash differs.

```sh
(
  set -eu
  key=hardhq-xtm330-2026.pem
  hash=c7eb159208e72f317b6b1832db1618d6720f9402e71c4a45dc08dc1e9db8c6b8
  dest="/etc/apk/keys/$key"
  if [ ! -e "$dest" ]; then
    tmp=$(mktemp)
    trap 'rm -f "$tmp"' EXIT
    wget -O "$tmp" "https://apk.hardhq.com/keys/$key"
    echo "$hash  $tmp" | sha256sum -c -
    cp "$tmp" "$dest"
    chmod 644 "$dest"
  fi
  echo "$hash  $dest" | sha256sum -c -
)
```

Add the index once. If you already configured this URL in another file,
skip creating the list and run `apk update`. Resolve conflicting entries
before continuing. Leave the official feeds unchanged.

```sh
(
  set -euC
  list=/etc/apk/repositories.d/hardhq.list
  url=https://apk.hardhq.com/openwrt/25.12.5/mpc85xx/p2020/powerpc_8548/packages.adb
  mkdir -p /etc/apk/repositories.d
  if [ -e "$list" ]; then
    [ "$(cat "$list")" = "$url" ] || exit 1
  else
    echo "$url" > "$list"
  fi
  apk update
)
```

### Install and check xtm330-lcd

Confirm that `apk policy` lists the expected version from `apk.hardhq.com`.
Review all proposed changes. Stop on signature errors or unexpected changes.

```sh
apk policy xtm330-lcd
apk add --simulate xtm330-lcd
```

Run only after review. No trust bypass or force options are needed.

```sh
apk add xtm330-lcd
/etc/init.d/xtm330-lcd status
```

For later updates, run `apk update` and `apk list --upgradable`. Review the
release notes before changing packages. To disconnect the feed, remove only
the dedicated `hardhq.list` created above and refresh the indexes. This leaves
installed packages and the trusted key in place.

On 2026-12-15 one XTM 330 with all three release APKs already installed
verified index refresh, package selection, fetch, signatures and SHA-256 checks.
A combined installation simulation proposed no changes. A fresh install and an actual upgrade
from this repository remain unverified. Earlier tests below used local APKs.

## Verification status

On one XTM 330, [hardware checks](test-report.md#published-apks-on-2026-12-13) covered
0.8.0-r3 running without the other two packages and a separate reboot
with all three GitHub Release APKs installed. All 17 configuration files
matched the backup after reboot. [Supervised boot and recovery](test-report.md#boot-and-recovery-on-2026-12-14)
covered single-package startup and disabled services. Clean installation
remains untested. [Serial recovery and firmware limits](https://github.com/reptilebrain/luci-app-xtm330/blob/dd27fc3e4ca4794a76e75d7a8047af118bdfd15e/docs/serial-recovery.md) explains why we stayed on 25.12.5.

The [reinstallation test](test-report.md#direct-start-on-reinstallation) used a locally
signed 0.8.0-r3 candidate on one XTM 330. The service started without
the missing-service warning. The release APK has the same installed file
hashes and package scripts, but a different archive checksum. Use the
checksum supplied with the release. The published APK was installed in the later test above.

### Earlier signed release

The [signed upgrade from 0.8.0-r1 to 0.8.0-r2](test-report.md#signed-apk-upgrade-on-2026-12-13)
passed on one NC5AE7 with the verified HardHQ public key installed
in the default APK trust store. The temporary key directory procedure
below was tested in the SDK. It was not the method used on the router.
The combined upgrade ran without a reboot. A [separate reboot](test-report.md#signed-package-reboot-on-2026-12-13)
confirmed automatic startup and preserved all 17 configuration files
with the three signed packages installed together.

### Original migration

On 13 December 2026, one NC5AE7 running OpenWrt 25.12.5 (APK 3.0.5)
was migrated from manual copies of all three projects. The operator backed
up the configuration, program files, boot links and saved settings, verified
the archives off-device and simulated the combined transaction first.
The migration used locally verified, unsigned APKs with dependencies
already present. The three packages owned all 20 former manual program
files. All 26 installed package files matched their hashes.

The LCD service reported online. The menu and settings file was unchanged.
The restart reported an already stopped service before starting.

All three services were enabled. The router was not rebooted during migration. Removal
was simulated on the router. A clean installation, in-place APK upgrade,
actual removal, reinstall, signed feed and firmware upgrade were not
verified during that trial. The installation and removal examples below are for supervised testing only. As an alternative, use the [manual installation guide](service.md) for a fresh setup.

## Download and verify

Use GitHub Releases as an alternative for a specific version or an offline transfer.

**[Latest release](https://github.com/reptilebrain/xtm330-lcd/releases/latest)** · [Signed APK (0.8.0-r3)](https://github.com/reptilebrain/xtm330-lcd/releases/download/v0.8.0-r3/xtm330-lcd-0.8.0-r3.apk) · [SHA-256](https://github.com/reptilebrain/xtm330-lcd/releases/download/v0.8.0-r3/xtm330-lcd-0.8.0-r3.apk.sha256) · [Public key](https://github.com/reptilebrain/xtm330-lcd/releases/download/v0.8.0-r3/hardhq-xtm330-2026.pem) · [Release notes](https://github.com/reptilebrain/xtm330-lcd/releases/tag/v0.8.0-r3)

Save the APK, its SHA-256 file and the public PEM from **the same release**.
Older unsigned releases and unsigned CI artifacts cannot pass these signature checks.

Confirm the SHA-256 of the exact PEM file over a separate trusted channel
before using it. A fingerprint served alongside the download alone cannot
establish trust. The expected file hash is `c7eb159208e72f317b6b1832db1618d6720f9402e71c4a45dc08dc1e9db8c6b8`.

In a private directory on Linux with APK Tools 3, run the following in a
fresh shell. Stop on any error. The temporary directory contains only the
verified public key. No permanent trust store changes are needed.

```sh
set -eu
keys=$(mktemp -d)
cp hardhq-xtm330-2026.pem "$keys/"
echo "c7eb159208e72f317b6b1832db1618d6720f9402e71c4a45dc08dc1e9db8c6b8  $keys/hardhq-xtm330-2026.pem" | sha256sum -c -
test "$(sha256sum xtm330-lcd-0.8.0-r3.apk)" = "$(cat xtm330-lcd-0.8.0-r3.apk.sha256)"
apk --keys-dir "$keys" verify ./xtm330-lcd-0.8.0-r3.apk
```

The [original hardware test](#original-migration) covered migration on one device with LuCI 0.8.0-r2, LCD 0.8.0-r1 and fan 0.1.0-r1. For an existing manual installation, [review the migration precautions](#existing-manual-installations) before making changes. For a supervised package trial, follow the [clean-device procedure](#clean-device-trial-unverified). The manual guide above remains an alternative for a fresh setup. Keep the APK and checksum off the router for recovery.

## Build and verify

Use a clean checkout on x86-64 Linux with Git, curl, GNU coreutils,
findutils, Python 3, tar and zstd. Run from the repository root on a revision containing `packaging/build.sh`.

```sh
./packaging/build.sh
cd dist
sha256sum -c xtm330-lcd-0.8.0-r3.apk.sha256
```

The script verifies the pinned OpenWrt SDK archive before extraction,
then uses its apk-tools and fakeroot. It checks ownership, exercises
installation and removal with dependency stubs and scripts disabled in
an isolated APK database, and tests the embedded hooks with mock services.
The GitHub Actions test job uploads the APK and checksum. The checksum
detects corruption. Verify the source and build independently before
trusting an unsigned package. Never install artifacts from unreviewed PRs.

For local tests only, set `APK_SIGN_KEY` to an absolute path outside the
checkout (mode 0600). OpenSSL derives the public key for verification.
Leave this variable unset for CI and release builds. The [release procedure](../CONTRIBUTING.md#publish-an-openwrt-release)
signs a verified candidate separately. Keep the private key off GitHub.

## Clean-device trial (unverified)

Required packages include `libc`.
The daemon is a powerpc_8548 executable. Check that /dev/ttyS1 is free.
The W83793 driver supplies optional cooling readings.

Never install an APK over a manual installation. Review the [migration precautions](#existing-manual-installations) first.

If the package manager reports a non-repository package, keep a copy
off-device and use `--force-non-repository` only for the verified local APK.

Use a private temporary directory on the router. Transfer all three
files there over SSH and change into that directory. Confirm all dependencies
are already installed and keep recovery access available. In a fresh shell
run the checks below. Inspect the simulated transaction and stop on any
unexpected change. Never use `--allow-untrusted` with these releases.

```sh
set -eu
test "$(cat /tmp/sysinfo/model)" = 'WatchGuard XTM 330 (NC5AE7)'
keys=$(mktemp -d)
cp hardhq-xtm330-2026.pem "$keys/"
echo "c7eb159208e72f317b6b1832db1618d6720f9402e71c4a45dc08dc1e9db8c6b8  $keys/hardhq-xtm330-2026.pem" | sha256sum -c -
test "$(sha256sum xtm330-lcd-0.8.0-r3.apk)" = "$(cat xtm330-lcd-0.8.0-r3.apk.sha256)"
apk --keys-dir "$keys" verify ./xtm330-lcd-0.8.0-r3.apk
apk --keys-dir "$keys" --no-network add --simulate ./xtm330-lcd-0.8.0-r3.apk
```

Only after a successful review, in the same shell:

```sh
apk --keys-dir "$keys" --no-network add ./xtm330-lcd-0.8.0-r3.apk
/etc/init.d/xtm330-lcd status
```

The install hook enables and starts the service. To test a higher
package revision, use the same `apk add` command with the new filename.
The upgrade hook checks whether autostart is enabled. In the
[individual upgrade from 0.8.0-r2 to 0.8.0-r3](test-report.md#individual-signed-upgrade-on-2026-12-13),
`xtm330-lcd` restarted when running with autostart enabled.
When stopped with autostart disabled, it stayed stopped and disabled.
Stopping the service alone leaves its autostart setting unchanged.
The 14 December upgrade started the stopped service with autostart enabled.

## Existing manual installations

Back up existing files and service settings off the device first.
Check for unmanaged files at the package destinations. Do not force
overwrites. Stop and disable the manual service in a maintenance window
and move its program files out of the installation paths before adding
the APK. Keep /etc/config/xtm330-lcd in place. The installer copies defaults
only when the file is absent. Move the old daemon and init script.

If installation fails, restore the backed-up files and previous service
state before rebooting.

## Removal and reinstallation

[Hardware test on 2026-12-13](test-report.md#removal-and-reinstallation-on-2026-12-13).
The other two packages stayed installed. The operator verified the
same signed APK with the default trust store, simulated both transactions
and reinstalled offline without rebooting. Keep the verified APK and
a backup off-device before removal.

Check the planned transaction with `apk del --simulate xtm330-lcd` first.
Back up user data and stop if the transaction includes unrelated packages.
Check service status after reinstalling. In [candidate 0.8.0-r3](test-report.md#direct-start-on-reinstallation),
the install hook enables and starts the service directly. The upgrade
hook still restarts enabled services and leaves disabled services alone.

```sh
apk del xtm330-lcd
```

The service stops and switches off the backlight and indicator.
The LCD configuration and custom menu remain available for reinstall.

For **complete removal**, only after successful removal and a backup,
explicitly delete the saved configuration with `rm -f /etc/config/xtm330-lcd`.
The package adds a sysupgrade keep rule for that file while installed.

## Firmware upgrades

Save the APK and user data off-device before a firmware upgrade.
The test router did not list the HardHQ key or repository file in `sysupgrade -l`.
Save both separately and recheck trust and compatibility after a firmware change.
Custom APKs are not available from the official OpenWrt feeds.

[Back to the documentation index](../README.md#documentation)
