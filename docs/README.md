# ext_SubG_device_script

A Z-Wave (ITU-T G.9959) test device for
[ext_SubG_phy_v1](https://github.com/zephyr-zwave/ext_SubG_phy_v1) without any software in it: it does
what a script says, and prints what it gets. It can transmit frames, wake-up beams and
interference, receive hopping over several channels, and measure if a channel is busy.

`./bs_device_SubG_script -s=<sim id> -d=<device number> -script=<file>`

## The script

One action per line, done in order: `<time> <command> <arguments>`. `<time>` is when it starts, in
microseconds; if the previous action is not over by then, it starts right after. Anything after a
`#` is ignored. The device disconnects at the end of the script.

| Command | Arguments | Action |
|---|---|---|
| `TX` | rate freq power bytes | Transmit a frame. The frame check sequence is appended |
| `BEAM` | rate freq power node hash duration | Transmit beam frames back to back (G.9959 clause 8.1.3.12) for up to *duration* |
| `CW` | freq power duration | Transmit something which nobody can receive |
| `RX` | duration rate:freq... | Receive all frames and beams, hopping over up to 8 channels |
| `CCA` | rate freq threshold duration | Measure if the channel is busy |

Rates are `R1`, `R2`, `R3` and `LR1` (Long Range); frequencies are in Hz, powers in dBm, durations in microseconds, and
bytes in hexadecimal. R1 is 20 kHz over the nominal frequency of its channel (G.9959 Table 7-4),
and the frequency must include it. For example:

```
10000  TX R3 869850000 0 0102030401410a0d0255aa
20000  RX 100000 R3:869850000 R2:868400000 R1:868420000
300000 BEAM R2 868400000 0 2 0xab 300000
```

What it prints: `TX done`, `RX FRAME`, `RX BEAM`, `RX BAD FCS`, `RX ERROR` (with bit errors),
`RX end`, `CCA busy` and `CCA free`.

## Building and testing

Place it in the `components` folder of a BabbleSim installation and run `make everything` there.
The tests of ext_SubG_phy_v1 are made with it.

## Attribution

Its structure and command line come from BabbleSim's
[ext_2G4_device_playback](https://github.com/BabbleSim/ext_2G4_device_playback), Copyright Oticon
A/S, licensed under Apache-2.0, as this is: see [LICENSE](LICENSE).
