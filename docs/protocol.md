# Wire protocol

The C daemon sends 20 ASCII bytes with `0x07` or `0x08` for the two display
rows. All four keys use `0x80` press and release reports. The separate
Arm/Disarm indicator and yellow-green backlight share command `0x20`.

## Checking frames offline

From the repository root run `python3 tools/frames.py` to validate captured
frames and print example packets. The checker uses only the Python standard
library and never opens a serial port. Compare the [test report](test-report.md)
with the [source references](sources.md). For normal operation use the
[local API](service.md#local-front-panel-api) while the daemon owns the port.

## Transport

The tested panel returned `Lanner_09A_080717-  ` (two trailing spaces).
Linux exposed a 16550 UART on `/dev/ttyS1`. The console used `ttyS0` at
115200 baud. Check that the panel port is unused before opening it.

Keep a single descriptor open for reading and writing. Save the original
terminal settings with `stty -g`, configure raw mode, 19200 baud, 8 data
bits, no parity, one stop bit, no echo and no flow control. Restore the
saved settings on exit. The original host speed was 9600 on this unit.
OpenWrt lacked stty, so we used coreutils-stty in a temporary directory
under /tmp. No permanent package installation was required.

## Framing

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 1 | Command, reply or event type |
| 1 | 1 | Payload length N in bytes |
| 2 | N | Binary payload, including any zero bytes |
| 2 + N | 2 | CRC low byte, then high byte |

CRC-16/X-25 (CRC-16/IBM-SDLC) covers the first N + 2 bytes. Start at
`0xFFFF`, process least significant bit first with reflected polynomial
`0x8408` (normal polynomial `0x1021`), then XOR with `0xFFFF`.
The check value for ASCII `123456789` is `0x906E`.

Reads can split a frame anywhere. Buffer until N + 4 bytes are available,
check the CRC and dispatch key events separately from replies. Use bounded
timeouts. An unsupported request may produce no bytes. The sample checker
works on complete frames only.

## Observed commands

Hexadecimal bytes below. TX goes to the panel, RX comes from it.

| Purpose | TX | RX |
| --- | --- | --- |
| Ping with ASCII LCD | `00 03 4C 43 44 41 21` | `40 03 4C 43 44 63 E0` |
| Version | `01 00 9F 16` | `41 14` + 20 version bytes + CRC |
| Top row | `07 14` + 20 bytes + CRC | `47 14` + echoed text + CRC |
| Bottom row | `08 14` + 20 bytes + CRC | `48 14` + echoed text + CRC |
| Indicator and backlight | `20 03` + three bytes + CRC | `20 00 74 2C` |

For text, pad with spaces to exactly 20 **bytes**. No newline or terminating
NUL. Only ASCII was verified. The top row rejected 16- and 11-byte tests
with type `C7` and echoed data. Both 20-byte rows were visually confirmed.

```text
|  OpenWrt XTM 330   |
|   OpenWrt 25.12.5  |
```

The vertical bars mark the edges and are not transmitted.

## Key reports

Each frame is `80 01 code crc_lo crc_hi`. These codes were identified by
pressing the four arrows individually in the order shown.

| Key | Press frame | Release frame |
| --- | --- | --- |
| Up | `80 01 01 71 C2` | `80 01 11 F0 D2` |
| Down | `80 01 02 EA F0` | `80 01 12 6B E0` |
| Left | `80 01 04 DC 95` | `80 01 14 5D 85` |
| Right | `80 01 08 B0 5F` | `80 01 18 31 4F` |

Release adds bit `0x10`. Simultaneous keys and auto-repeat were not tested.

## Command 0x20

Payload values in this section are **decimal**. Each request specifies
both outputs. Keep the desired state of the other output when changing one.

| Byte | Meaning | Observations |
| --- | --- | --- |
| 0 | Indicator | 0 off, 1 green, 2 red |
| 1 | Blink interval | 0 steady green, 25 faster than 100. Time unit unknown. |
| 2 | LCD backlight | 0 off, 1 on. 50 and 100 looked identical to 1. |

| Payload | Observed effect |
| --- | --- |
| `0,100,1` | Backlight only |
| `1,100,1` | Blinking green and backlight |
| `2,100,1` | Blinking red and backlight |
| `1,25,1` | Faster green blink and backlight |
| `1,0,0` | Steady green, dark LCD |
| `2,100,0` | Red continues blinking, dark LCD |
| `0,100,0` | Both off |

The response type is **0x20**, not the usual command OR 0x40. Its CRC is
valid. The same response occurred for each setting. It does not report
the actual light levels. Physical observation distinguished the outputs.


To turn both lights off, the complete frame in hexadecimal is
**20 03 00 64 00 1E 88**. Setting only the last data byte to zero leaves
the selected indicator active. The LCD text remains readable in ambient light.
Contrast control, exact blink timing and compatibility with other panel
revisions remain open.

[Back to the documentation index](../README.md#documentation)
