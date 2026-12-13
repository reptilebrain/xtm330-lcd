#!/usr/bin/env bash
# Exercise the release transformation only with a disposable key.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
apk="${XDG_CACHE_HOME:-$HOME/.cache}/xtm330-packaging/$(sed -n 's/^archive=\(.*\)\.tar\.zst$/\1/p' packaging/build.sh)/staging_dir/host/bin/apk"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/keys" "$tmp/other"
cp packaging/hardhq-xtm330-2026.pem "$tmp/other/"
openssl genrsa -out "$tmp/test.key" 2048 2>/dev/null
openssl pkey -in "$tmp/test.key" -pubout -out "$tmp/keys/test.pem"
file="$tmp/test.apk"
cp "$1" "$file"
"$apk" --allow-untrusted adbdump --format json "$file" > "$tmp/meta"
"$apk" --allow-untrusted adbsign --reset-signatures --sign-key "$tmp/test.key" "$file"
"$apk" --keys-dir "$tmp/keys" verify "$file"
"$apk" --keys-dir "$tmp/keys" adbdump --format json "$file" | cmp - "$tmp/meta"
if "$apk" --keys-dir "$tmp/other" verify "$file"; then exit 1; fi
truncate -s -64 "$file"
if "$apk" --keys-dir "$tmp/keys" verify "$file"; then exit 1; fi
echo 'Signature check passed. Wrong key and truncated package rejected.'
