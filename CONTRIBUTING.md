# Contributing to xtm330-lcd

## Local checks

On Linux, use a C11 compiler, Make and Python 3 from the repository root.

```sh
sh -n files/xtm330-lcd.init
sh -n tools/build-openwrt.sh
make -B test
```

The native tests use a simulated panel. See [the service guide](docs/service.md)
for the separate OpenWrt build and installation steps. Report which tests
ran on hardware and which ran in simulation.

For changes to menu encoding or row IDs, run
`node tests/menu.js ../xtm330-lcd/xtm330-lcd` from the sibling
luci-app-xtm330 checkout using Node.js 22. Link the companion PR.
Document changes to the panel API, defaults and upgrade behavior.

## Pull request workflow

1. Start from an up-to-date main branch with `git switch main` and
   `git pull --ff-only origin main`.
2. Create a focused branch, for example `git switch -c fix/menu-navigation`.
3. Add a regression test for behavior changes. Update English documentation
   and run the local checks. Review the staged diff with `git diff --cached --check`.
4. Commit, push with `git push -u origin HEAD` and open a PR against main.
   Link related issues and describe any upgrade or rollback steps.
5. Review the diff and wait for CI to pass before merging through GitHub.
   After merging, switch back to main and pull with `--ff-only`.

Use PRs for all changes, including documentation. CI runs on PRs and
updates to main. It has read-only repository access and never deploys.
Remove credentials, addresses and identifying details from examples and logs.

## Publish an OpenWrt release

Update `version` in `packaging/build.sh`. Use a new package version for each release. For example, package
`1.2.3-r1` requires tag `v1.2.3-r1`. Review the version change in a PR and wait
for CI on the merged commit. From a clean checkout, replace the example
tag with the exact package version before running these commands.

```sh
git switch main
git pull --ff-only origin main
tag=v1.2.3-r1
git tag -a "$tag" -m "Release $tag" origin/main
git push origin "refs/tags/$tag"
```

Push one new tag at a time. CI has read-only access. It tests a disposable
signature and produces an unsigned candidate. A tag alone does not publish.
After the tag run succeeds, use a reviewed checkout at the tagged main tip
on the signing host with Bash, GitHub CLI, jq, OpenSSL and the build tools.
Keep the unencrypted RSA private key in a private directory outside the
checkout, owned by the signer with mode 0600. Keep an encrypted offline
backup. Never upload this key or provide it to CI.

```sh
./packaging/publish.sh "$tag" /absolute/path/to/signing.key
```

The publisher downloads the successful tag build, compares its metadata
(including file hashes and hooks) with a clean build, signs a copy and
requires verification with the committed public key. It publishes the APK,
its final checksum and the public PEM. Recheck all three downloads using the
[installation guide](docs/packaging.md#download-and-verify). Update pinned
examples for each new revision and communicate the fingerprint separately.

If a run fails, inspect the logs and check for a draft or published release
before retrying. Never move a published tag or replace its assets. For a
version mismatch, correct the package version or push a new matching tag.
