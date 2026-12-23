# Changelog

This fork's versions. Before them: [MorrisKraken/ravefm2](https://github.com/MorrisKraken/ravefm2/releases) v2.0.

## v2.1.0-beta.1 (23 December 2026)

Tested on the PC and in the fm1-emu emulator, not yet on a real FM-1.

### Fixed
- SYNC: MIDI takes the clock's tempo and stays on its beat. v2.0 never took the tempo.
- Start, Stop and Continue: a quick Stop and Start no longer ends stopped, Continue goes on from where it stopped, PLAY on
  the FM-1 joins a clock already running.
- A note from outside held while another track is chosen no longer hangs.
- Washed-out colours on the newer FM-1s (flash 0xB36014): M-VAVE's own panel settings (from JIANT and h1).
- Saving while playing fades the sound instead of cutting it. An overloaded block fades too.
- A kick's knobs glide while it rings, no steps in the sound.
- No pop at power-on (from JIANT).

### Added
- GLO > CLOCK > NOTES IN: SEL, OFF (the clock only), CH1-6.
- SYNC and NOTES IN kept at power-on from the last project saved.
- The build runs on JieLi's Linux toolchain. Tests of the MIDI clock and of the notes' routing.

### Faster
- EDIT > DIST on a kick: the knob's value every 32 ms with six tracks playing (it was 80).
- The screen's bus at 20 MHz (it was 12). If your screen shows noise, please open an issue.

### Projects
- v2.0's projects load here, and this version's load in v2.0 (NOTES IN is ignored there).
