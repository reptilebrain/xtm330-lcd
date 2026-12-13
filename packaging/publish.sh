#!/usr/bin/env bash
# Run only from a reviewed checkout on the signing host.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
project=xtm330-lcd
repo=reptilebrain/$project
tag=${1:?Usage: publish.sh vX.Y.Z-rN /absolute/path/to/key}
key=${2:?Missing private key path}
[[ $tag =~ ^v[0-9]+\.[0-9]+\.[0-9]+-r[0-9]+$ ]]
[[ $key == /* && -f $key && -O $key && ! -L $key ]]
[[ $(realpath "$key") != "$PWD/"* && $(stat -c %a "$key") == 600 ]]
pub=hardhq-xtm330-2026.pem
file="$project-${tag#v}.apk"
sha=$(git rev-parse HEAD)
git diff --quiet HEAD --
[[ $(git rev-parse "$tag^{commit}") == "$sha" ]]
[[ $(gh api "repos/$repo/commits/$tag" --jq .sha) == "$sha" ]]
[[ $(gh api "repos/$repo/commits/main" --jq .sha) == "$sha" ]]
run=$(gh run list -R "$repo" -w ci.yml --event push --commit "$sha" \
    --json headBranch,conclusion,databaseId | jq -er --arg tag "$tag" \
    '[.[] | select(.headBranch == $tag and .conclusion == "success")][0].databaseId')
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/keys"
git show "HEAD:packaging/$pub" > "$work/keys/$pub"
openssl pkey -in "$key" -pubout | cmp - "$work/keys/$pub"
gh run download "$run" -R "$repo" -n "$project-apk" -D "$work/ci"
(cd "$work/ci" && sha256sum "$file" | cmp - "$file.sha256")

# Compare the tag artifact to a fresh build of the exact reviewed tree.
git clone -q --no-local --no-checkout . "$work/source"
git -C "$work/source" checkout -q --detach "$sha"
(cd "$work/source" && umask 022 && unset APK_SIGN_KEY SOURCE_DATE_EPOCH && ./packaging/build.sh)
apk="${XDG_CACHE_HOME:-$HOME/.cache}/xtm330-packaging/$(sed -n 's/^archive=\(.*\)\.tar\.zst$/\1/p' packaging/build.sh)/staging_dir/host/bin/apk"
cd "$work"
for dir in ci source/dist; do
    "$apk" --allow-untrusted verify "$dir/$file"
    "$apk" --allow-untrusted adbdump --format json "$dir/$file" > "$dir/meta.json"
done
cmp ci/meta.json source/dist/meta.json
jq -e --arg n "$project" --arg v "${tag#v}" '.info.name==$n and .info.version==$v' ci/meta.json >/dev/null
cp "ci/$file" "$file"
"$apk" --allow-untrusted adbsign --reset-signatures --sign-key "$key" "$file"
"$apk" --keys-dir "$work/keys" verify "$file"
"$apk" --keys-dir "$work/keys" adbdump --format json "$file" | cmp - ci/meta.json
sha256sum "$file" > "$file.sha256"
guide="https://github.com/$repo/blob/$tag/docs/packaging.md"
[[ $(gh api "repos/$repo/commits/$tag" --jq .sha) == "$sha" ]]
gh release create "$tag" "$file" "$file.sha256" "keys/$pub" \
    -R "$repo" --verify-tag --generate-notes --title "$project ${tag#v}" \
    --notes "HardHQ-signed APK for WatchGuard XTM 330 (NC5AE7), OpenWrt 25.12.5.

[Verify the public key, package and installation requirements]($guide#download-and-verify). Check the public PEM fingerprint independently. Keep the key directory isolated. Do not bypass signature verification or install over manually copied files. Reserve /dev/ttyS1 for the panel.

Signing and package tests use the host SDK. Installation of this signed revision on the router is unverified."
