#!/bin/sh
# Build with the host apk and toolchain shipped in the OpenWrt SDK.
set -eu
cd "$(dirname "$0")/.."
umask 022
archive=openwrt-sdk-25.12.5-mpc85xx-p2020_gcc-14.3.0_musl.Linux-x86_64.tar.zst
sha=ec92a31f799125c760a77e153fd2a2f3b45a144acdb1bdb4e0288cbf74066fd0
cache=${XDG_CACHE_HOME:-$HOME/.cache}/xtm330-packaging
mkdir -p "$cache" dist
sdk="$cache/${archive%.tar.zst}"
if [ ! -f "$cache/$archive" ]; then
    curl -fsSL --retry 3 "https://downloads.openwrt.org/releases/25.12.5/targets/mpc85xx/p2020/$archive" -o "$cache/$archive.part"
    mv "$cache/$archive.part" "$cache/$archive"
fi
echo "$sha  $cache/$archive" | sha256sum -c -
if [ ! -x "$sdk/staging_dir/host/bin/apk" ]; then
    tar --zstd -C "$cache" -xf "$cache/$archive"
fi
apk="$sdk/staging_dir/host/bin/apk"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
root="$tmp/root"
mkdir -p "$root/lib/apk/packages"
name=xtm330-lcd
service=xtm330-lcd
version=0.8.0-r2
arch=powerpc_8548
description="WatchGuard XTM 330 LCD and keypad service"
deps="libc"
export STAGING_DIR="$sdk/staging_dir/toolchain-powerpc_8548_gcc-14.3.0_musl"
mkdir -p "$root/usr/sbin"
"$STAGING_DIR/bin/powerpc-openwrt-linux-gcc" -std=c11 -Wall -Wextra -Werror -Os -s \
    src/xtm330-lcd.c -o "$root/usr/sbin/xtm330-lcd"
install -Dm755 files/xtm330-lcd.init "$root/etc/init.d/$service"
install -Dm644 files/xtm330-lcd.config "$root/usr/share/xtm330-lcd/default.config"
install -d "$root/lib/upgrade/keep.d"
echo '/etc/config/xtm330-lcd' > "$root/lib/upgrade/keep.d/$name"
(cd "$root" && find . -type f -printf '/%P\n' | LC_ALL=C sort) > "$tmp/files"
mv "$tmp/files" "$root/lib/apk/packages/$name.list"

epoch=${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct)}
find "$root" -exec touch -d "@$epoch" {} +
file="$name-$version.apk"
set -- "$apk" mkpkg --info "name:$name" --info "version:$version" \
    --info "description:$description" --info "arch:$arch" --info "license:MIT" \
    --info "url:https://github.com/reptilebrain/$name" --info "origin:$name" \
    --info "depends:$deps" --files "$root" --output "$tmp/$file"
for hook in packaging/hooks/*; do
    sh -n "$hook"
    set -- "$@" --script "${hook##*/}:$hook"
done
if [ -n "${APK_SIGN_KEY:-}" ]; then
    case "$APK_SIGN_KEY" in /*) ;; *) echo "Use an absolute key path" >&2; exit 1 ;; esac
    case "$(realpath "$APK_SIGN_KEY")" in "$PWD"/*) echo "Keep keys outside the checkout" >&2; exit 1 ;; esac
    test "$(stat -Lc %a "$APK_SIGN_KEY")" = 600
    mkdir "$tmp/keys"
    openssl pkey -in "$APK_SIGN_KEY" -pubout -out "$tmp/keys/build.pem"
    set -- "$@" --sign-key "$APK_SIGN_KEY"
fi
export STAGING_DIR_HOST="$sdk/staging_dir/host"
"$STAGING_DIR_HOST/bin/fakeroot" -- sh -ec 'chown -R 0:0 "$0"; exec "$@"' "$root" "$@"
if [ -n "${APK_SIGN_KEY:-}" ]; then
    "$apk" --keys-dir "$tmp/keys" verify "$tmp/$file"
else
    "$apk" --allow-untrusted verify "$tmp/$file"
fi
"$apk" --allow-untrusted adbdump --format json "$tmp/$file" > "$tmp/meta.json"
python3 packaging/test.py "$tmp/meta.json"

# Exercise the real package database in isolation. No network or service scripts.
db="$tmp/db"
mkdir "$db"
sandbox() {
    "$apk" --root "$db" --arch powerpc_8548 --allow-untrusted --no-network --no-scripts "$@"
}
for dep in $deps; do
    "$apk" mkpkg -I "name:$dep" -I version:1-r1 -I arch:noarch -o "$tmp/$dep.apk"
done
sandbox add --force-non-repository --initdb --usermode "$tmp"/*.apk
test -x "$db/etc/init.d/$service"
while IFS= read -r path; do cmp "$db$path" "$root$path"; done < "$root/lib/apk/packages/$name.list"
mkdir -p "$db/etc/config"
echo custom > "$db/etc/config/xtm330-lcd"
sandbox del "$name"
while IFS= read -r path; do test ! -e "$db$path"; done < "$root/lib/apk/packages/$name.list"
grep -qx custom "$db/etc/config/xtm330-lcd"
mv "$tmp/$file" dist/
(cd dist && sha256sum "$file" > "$file.sha256")
echo "Built dist/$file"
