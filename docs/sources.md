# Evidence and references

The [test log](test-report.md) records observations from one NC5AE7.
Panel responses and visual observations take precedence over names in
other devices' drivers. The source below was consulted separately from
the read-only inspection of the unit's own U-Boot image.

## WatchGuard source

The public [T35 source archive](https://github.com/splumhoff/watchguard-T35)
also contains **board/freescale/xtm330** in its U-Boot 2011.03 patch.
Links below pin the revision used. The patch and the installed build share
a version family. An exact build match has not been established.

- [Command IDs, key masks and LED constants](https://github.com/splumhoff/watchguard-T35/blob/6aece337e14575267e49fb66b2bc1dda225700dd/patches/u-boot-2011.03.wg.patch#L12181-L12237).
  The source uses 1 for both blink and solid on, with an uncertainty comment.
  The field test resolved steady green using the second payload byte set to 0.
- [Controller notes](https://github.com/splumhoff/watchguard-T35/blob/6aece337e14575267e49fb66b2bc1dda225700dd/patches/u-boot-2011.03.wg.patch#L12488-L12494).
  The author identifies a Lanner VC2025 serial controller and a Samsung
  S6A0069 LCD controller. No physical chip markings were inspected.
- [Command dispatch and set_led](https://github.com/splumhoff/watchguard-T35/blob/6aece337e14575267e49fb66b2bc1dda225700dd/patches/u-boot-2011.03.wg.patch#L13071-L13154).
  Command 32 covers both outputs. The example uses a fixed middle byte
  of 100. Only the bench tests established the observed parameter roles.
- [Packet and CRC implementation](https://github.com/splumhoff/watchguard-T35/blob/6aece337e14575267e49fb66b2bc1dda225700dd/patches/u-boot-2011.03.wg.patch#L13797-L13940).

## Comparison only

The [Crystalfontz CFA633 datasheet](https://www.crystalfontz.com/products/document/2128/CFA633-TMC-KS_Data_Sheet_v3.0.pdf#page=33)
describes contrast and lighting commands for a different product. It
motivated the initial probes. Do not assume its command set applies to
the Lanner panel. The on-device command table excludes 0x0D, 0x0E and
0x1E while accepting 0x20.

[Back to the documentation index](../README.md#documentation)
