#!/bin/sh
# Run from the repository root on x86_64 Linux.
set -eu
[ "$#" -eq 1 ] && [ -n "$1" ] || { echo "Usage: $0 TOOLCHAIN_CACHE" >&2; exit 2; }
file=openwrt-toolchain-25.12.5-mpc85xx-p2020_gcc-14.3.0_musl.Linux-x86_64.tar.zst
sha=ac34bc709626dc32bd72d2bf979119d9a04b684a596dd03d1ffc2fba2e2fa221
base=https://downloads.openwrt.org/releases/25.12.5/targets/mpc85xx/p2020
cache=$(realpath -m "$1")
mkdir -p "$cache"
(
    cd "$cache"
    if [ ! -f "$file" ]; then
        curl -fSL "$base/$file" -o "$file.part"
        mv "$file.part" "$file"
    fi
    echo "$sha  $file" | sha256sum -c -
    tar --zstd -xf "$file"
)
export STAGING_DIR="$cache/${file%.tar.zst}/toolchain-powerpc_8548_gcc-14.3.0_musl"
cc="$STAGING_DIR/bin/powerpc-openwrt-linux-gcc"
out=build/openwrt
mkdir -p "$out/usr/sbin" "$out/etc/init.d" "$out/etc/config"
"$cc" -std=c11 -Wall -Wextra -Werror -Os -s src/xtm330-lcd.c -o "$out/usr/sbin/xtm330-lcd"
install -m755 files/xtm330-lcd.init "$out/etc/init.d/xtm330-lcd"
install -m644 files/xtm330-lcd.config "$out/etc/config/xtm330-lcd"
file "$out/usr/sbin/xtm330-lcd"
