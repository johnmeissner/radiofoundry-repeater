<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 johnmeissner (radiofoundry-repeater) -->

# DM-32UV repeater firmware

Based on [RadioFoundry](https://github.com/radiofoundry/radiofoundry), MIT licensed. This firmware turns a Baofeng
DM-32UV into a DMR repeater as soon as it is switched on. Everything else is RadioFoundry as it is upstream.

## What it does

| | |
|---|---|
| Kind | Single frequency repeater (SFR): it hears a call on one TDMA slot and repeats it on the other slot of the same frequency, 90 ms later |
| Talk groups | All. Group and private calls are repeated whatever their ID |
| Color code | One, set in the build or on the radio. Calls on other color codes are ignored |
| Slots | Any. Each call is taken on the slot it arrives on and repeated on the other one |
| At boot | Enters the VFO in DMR with the repeater role, whatever the radio was doing before it was switched off |
| Calls at once | One. The second slot is the repeater's output |

The radio has one transmitter and one receiver sharing one antenna, so it can't receive on one frequency and
transmit on another at the same time. A two-frequency repeater needs two radios (RadioFoundry's split duplex mode,
`docs/spec/split-duplex.md`).

Users set their radios to the repeater's frequency and color code, simplex, any slot. With the default MS framing,
plain direct mode radios hear the repeat. Full behavior: [docs/spec/sfr.md, section 7](docs/spec/sfr.md#7-boot-repeater).

## Settings

| Setting | Build value | Default | Where else |
|---|---|---|---|
| Frequency (Hz) | `CONFIG_BOOT_REPEATER_HZ` | 0: the VFO's own | VFO frequency on the radio |
| Color code | `CONFIG_BOOT_REPEATER_CC` | 16: the VFO's own | VFO color code on the radio |
| Inbound slot | `CONFIG_BOOT_REPEATER_SLOT` | 0: any | |
| Outbound sync | `CONFIG_BOOT_REPEATER_FRAMING` | 1: MS | 0 auto, 2 TS1/TS2 direct mode, 3 BS |
| Hang | `CONFIG_BOOT_REPEATER_HANG` | 0: 1 s | 1 2 s, 2 4 s, 3 none |

A build value other than the default is applied at every boot. With the defaults, set the frequency and color code
in the VFO on the radio once; they are saved.

## Releases

`.github/workflows/repeater-release.yml` builds on every push to `main`, on `v*` tags and on a manual run, and
publishes a GitHub release with the image (`rfoundry-dm32-repeater-<tag>.bin`), its manifest, `SHA256SUMS` and the
license. The settings come from, in order: the manual run's inputs, the repository variables `REPEATER_FREQ_HZ`,
`REPEATER_CC`, `REPEATER_SLOT`, `REPEATER_FRAMING`, `REPEATER_HANG`, then the defaults above.

Flash the image as any RadioFoundry DM-32UV image ([installing](docs/user/02-installing.md),
[moving from stock DM-32UV firmware](docs/user/19-moving-from-stock-dm32.md)). The AMBE codec is not in the image;
the radio's own is kept.

## Building

```
make BOARD=dm32 VARIANT=repeater                                   # build/dm32-repeater/rfoundry_dm32.bin
make BOARD=dm32 VARIANT=repeater CONFIG_BOOT_REPEATER_HZ=438500000 CONFIG_BOOT_REPEATER_CC=1
tools/docker/csky-toolchain/run.sh make BOARD=dm32 VARIANT=repeater  # in the csky-elf image
```

## Licensing

RadioFoundry's `LICENSE`, `AUTHORS`, `CONTRIBUTORS` and every copyright line are kept; changes in this repository add
their own copyright line below RadioFoundry's ([FORKING.md](FORKING.md)). Transmitting is up to you and your license.
