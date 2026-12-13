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
