# RAVE FM 2

An early hardcore groovebox firmware for the M-VAVE FM-1.

- 6 tracks: kick, break, 909, bass, lead, stab/hoover (any track can take any machine)
- 108 hardcore kick presets (gabber, frenchcore, uptempo, doom...) with their own pitch, shape, distortion and envelope
- Sliced breakbeats, played in time
- A 909 kit, every piece on its own row
- Rave leads, hoovers, screeches and stabs
- 4 patterns, a song mode, melodies up to 128 steps, live recording (REC)
- Sidechain on every track, pumped by the kick
- Live FX on the keys (hold FX): riser (six sounds to mix), drops, rolls, filters, kill bass, snare bar, mutes, tape stop
- Projects saved with a name, colour themes, key lights, an animated character on every page

## This fork

A fork of **[MorrisKraken/ravefm2](https://github.com/MorrisKraken/ravefm2)** v2.0, made to play in time with other
machines (a Donner B1 leads it here) and to look right on the newer FM-1s. The sound, the screens and the idea are Maxime's;
the fork repairs and speeds up. What changed, version by version: [CHANGELOG.md](CHANGELOG.md).

**Tested** with the host tests and in the [fm1-emu](https://github.com/joakimeriksson/fm1-emu) emulator (its strict, timed
mode, with the newer flash chip). **Not yet confirmed on a real FM-1**, the update itself included: keep a backup of your
projects and a way back (M-VAVE's V15).

### What was fixed

| | v2.0 | here |
|---|---|---|
| **MIDI clock** (GLO > CLOCK > SYNC: MIDI) | the tempo is never taken: it waits for 24 pulses and keeps 8 | every kick within 0.6 ms of the beat for 30 s, at 120, 133 and 174 BPM |
| **Start, Stop, Continue** | a Stop and a Start close together end stopped; Continue starts over | Start restarts, Continue goes on from where it stopped, PLAY on the FM-1 joins a running clock |
| **Notes from outside** | always play the selected track | **NOTES IN**: SEL (as before), OFF (the clock only), CH1-6 (a channel a track) |
| **Colours on the newer FM-1s** (flash 0xB36014) | the panel at its defaults: reported washed out | M-VAVE's own panel settings |
| **EDIT > DIST lagging** (six tracks playing) | the knob's value redrawn every 80 ms | every 32 ms |
| **Clicks** | saving cuts the sound; a kick's knobs move in steps | saving fades it; the knobs glide |
| **A long note's tail** | cut dead at about -66 dB | fades out by itself, with less rounding noise (the master's DRIVE and distortion off) |

**Added:** OTT, a two-band upward and downward compressor, on every track (FX > EXTRA).

SYNC and NOTES IN are kept at power-on from the last project saved.

### Where it comes from

Taken from other projects (all open, GPL-3.0 or compatible):

- **The panel's settings**: [JIANT](https://github.com/juanjiant-bit/JIANT) V10.9.56 (`firmware/src/lcd.c`). The values were
  measured by Jake Handy for [h1](https://github.com/jakehandy/h1).
- **OTT**: the law of JIANT V10.8.73's (branch `feature/v10.9.30-drumx`, `firmware/src/fx.c`), by Juan Ignacio Antonucci,
  after JIANT BYTE's; written again here for this engine (`firmware/rfm/engine/tb_ott.c`).
- **No pop at power-on, no click at a restart**: JIANT V10.8.19 (`firmware/hal/fm1_audio.h`).

Ideas from other projects, the code written here:

- **The tempo changes only when it is really off** (moving it at each pulse is heard as crackles):
  [Felucca #345](https://github.com/hugelton/Felucca/issues/345), fixed there in 1.8.5.
- **A clock-only input**: [SLOOP](https://github.com/isod89/sloop-fm1)'s IN = CLOCK. A channel a track:
  [issue #5](https://github.com/MorrisKraken/ravefm2/issues/5) by Climas-music, who also described the sync trouble.
- **Cleaner tails**: [SLOOP 2.8.4](https://github.com/isod89/sloop-fm1/releases/tag/v2.8.4) rounds its mix finer; here the
  tail was cut besides.
- **A faster bus to the screen**: JIANT's EAR runs ~20 MHz (as here), h1 and
  [fm1-base](https://github.com/charlesvestal/fm1-base) more.

Made here:

- the clock follower (tempo and place, the arrival's jitter filtered out; whole beats skipped after a TAPE STOP) and the
  clock's bytes handled as they arrive, not after a screen is drawn;
- NOTES IN; a note's end goes to the track that began it;
- the kick's drawing worked out a little at a time (v2.0 plays the whole kick again, unheard, at each detent of a knob);
- the kick's knobs gliding, the fade around a save, an overloaded block faded instead of cut;
- HOME's pictures packed without loss, to make room;
- the build on JieLi's Linux toolchain, and tests of the clock, the notes' way in, the tails and OTT.

Planned, in this order: [the sound over USB-C](https://github.com/vlladoff/ravefm2/issues/4) (as
[Snivo-Online/ravefm2](https://github.com/Snivo-Online/ravefm2) has it), [samples from a USB
stick](https://github.com/vlladoff/ravefm2/issues/1), [a break generator](https://github.com/vlladoff/ravefm2/issues/3).

## Manual

Everything RAVE FM 2 does, with screenshots: **[docs/MANUAL.md](docs/MANUAL.md)** (also as a PDF:
[docs/RAVE-FM-2-Manual.pdf](docs/RAVE-FM-2-Manual.pdf)).

## Install

Take the `.fwsc` from [this fork's latest release](https://github.com/vlladoff/ravefm2/releases) and install it like any FM-1 firmware (the update loader is in the
package). Going back to M-VAVE's V15 or another firmware works the same way.

## Build

Windows, with JieLi's toolchain in `C:\JL\pi32`: double-click `COMPILER-RAVEFM2.bat`
(it runs `python tools\build_ravefm.py`, the result is `build\ravefm\RAVEFM2.fwsc`, the log `resultat-ravefm2.txt`).
The package's three JieLi SDK files are downloaded, or taken from M-VAVE's `FM-1_015.fwsc` with `--v15`.

PC simulator and tests: `sh tools/host/build.sh`, `python3 tools/host/tests/run_tests.py`.

On macOS or Linux: `tools/get_toolchain.sh`, then in an x86-64 Linux (Docker will do)
`JIELI_TOOLCHAIN=~/.jieli/toolchain python3 tools/build_ravefm.py`. The untouched v2.0 built this way is byte for byte its
released package.

## Licence

GPL-3.0-only (see `LICENSE` and `LICENSING.md`). RAVE FM 2 is built on the open FM-1 platform of Felucca
(Leo Kuroshita, Hügelton Instruments) and JIANT FM (Juan Jiant); their notices and the other parts' licences are
listed in `LICENSING.md`.
