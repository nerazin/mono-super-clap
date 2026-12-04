# Mono Super

Six tracks of the Elektron Monomachine in one CLAP instrument for Bitwig
(macOS, universal binary), mixed as the unit's two DSPs mix them. Each track
is a machine with everything the unit puts after it: EQ, filter with key
tracking and its envelope, DIST, the AMP envelope, SRR, the tempo-synced delay,
LEVEL, and the three LFOs, with 128 patterns of up to 64 steps.

The DSP is a fixed-point C port of Monomachine OS 1.32B, written from its
DSP56300 kernels and machines. The LFOs, knob smoothing and sequencer are a
port of its main-CPU code. Both were checked against that code running in
emulators. No firmware code is in this repository. Its tables are generated
from formulas at start-up, except the oscillators' band-limited impulse (515
words, used by SWAVE and RINGMOD), which no formula reproduces and which is
copied from the firmware (the same table Mono Ringmod, Mono SWAVE and Mono
Track ship).

The code began as [Mono Track](https://github.com/nerazin/mono-track-clap)
0.25.0, where each track is a plug-in of its own and the six-track one is
called Mono Track SUPER. Mono Super goes on from there towards the whole
instrument; Mono Track keeps its SUPER as it is. A track's editor, patterns,
data pages and values are described in Mono Track's README and are the same
here.

## Controls

- **Tracks 1-3 and 4-6 are two groups**, as the unit has two DSPs of three tracks.
- **MACHINE** (per track): GND SIN, GND NOIS, SWAVE SAW, SWAVE PULS, SWAVE ENS, FM+ STAT, FM+ PAR, FM+ DYN, and
  the FX machines THRU, REVERB, CHORUS, DYNAMIX, RINGMOD, PHASER and FLANGER. The track's SYN knobs take that
  machine's defaults; between an instrument and an effect, AMP's DEC and REL go to 64 or to 127 (an effect is held
  open). In the editor the machine's name at the top left is a button: a click lists the machines, a click on one
  takes it, Up, Down and Return work as in the LFOs' lists, and a click elsewhere or Esc closes it.
- **OUT AB, OUT CD, OUT EF** (per track): the buses the track is added to. They are the plug-in's three stereo
  outputs, A/B the main one. Every sum goes through the unit's 24-bit limiter.
- **INPUT** (per track, read by an FX machine):
  - **NEIBOR**: the track before. Tracks 1 and 4 are the first of their group and have none: they get the third
    track of their own group, two or three blocks late.
  - **INP A, INP B, INP A+B**: the plug-in's audio input.
  - **BUS AB, BUS CD, BUS EF**: that bus as it stands when the track runs. On tracks 1-3 that is the earlier tracks
    of the group; on 4-6 it is all of tracks 1-3 and the earlier ones of 4-6. A track that also goes out to the
    bus it reads replaces it: an insert.
- **ROUTING**: NORMAL; AB=MIX, all three buses summed on A/B; 6xMONO, track n alone on output n, A to F.
- **Notes** reach the track of their MIDI channel, 1 to 6.
- **AUTO TRACK CH** (OFF, 1 to 16): the unit's auto track channel. Notes on it play the track shown (the lit TRACK
  button); a note's release goes to the track that got the note. It is 1 unless set, where the unit has 9, because
  a host sends channel 1 unless told otherwise. With it at 1, track 1 is played by channel only while it is the one
  shown; set it to 9 or OFF to play track 1 on channel 1 at all times, as on the unit.
- **TRACK 1 to 6**, in the editor: the track the window shows, the lit one. It is the EDIT TRACK parameter in the
  host.

A track's parameters carry its number in the host: `3 AMP ATK`, in `TRACK 3/AMP`.

## How it behaves

- The plug-in runs the unit's 16-sample blocks at 44.1 kHz. At other rates it resamples; the latency it reports is
  exact.
- What an FX machine makes of the plug-in's input comes out one block (16 samples at 44.1 kHz) late; at other rates
  the input is not aligned to the sample.
- Knobs move as the main CPU sends them: every third block, with its slew.
- The state holds every track's parameters and patterns. States saved by any pushed version load and sound as
  saved.

## Differences from the hardware

- No POLY: on the unit POLY spreads a track over the six, which is not built yet.
- A machine change starts the track anew; what the unit resets then is not traced yet.
- The fade at a kit change is not built; there are no kits yet.
- Not built yet: SID 6581, VO-6, the arpeggiators, swing, slide, mutes, songs, kits, the MIDI sequencer and sysex.
  The four DigiPRO machines (WAVE, BBOX, DDRW, DENS) are not planned.
- The step timing is the host's transport, not the unit's clock.
- The analog stages after the DACs are not modelled.

## Accuracy

| What | Checked against | Amount | Result |
|---|---|---|---|
| Three tracks on one DSP, any machines, with NEIBOR, the inputs, bus sums, inserts, AB=MIX and 6xMONO, from random block words | each of the firmware's two kernels in a DSP56300 emulator, with its own track loop and mix | 1.2 M blocks, 211 M words | 0 differ¹ |
| The plug-in's own code: six tracks with random knobs, LFOs, notes, bends, tempo, routing and input | both kernels, joined as below | 20,000 blocks, 1.9 M words with this repository's build; 320,000 blocks with the same code in Mono Track | 0 differ¹ |
| Each track alone, and the main CPU's parts (LFOs, slew, POLY's allocator, locks, the clock routine, pattern changes, page copy, recording, a step's notes, KIT ASSIGN's VEL and KEY) | the firmware and the main OS in emulators, as listed in Mono Track's README | as there | 0 differ |
| Regression hashes (`tests/test_core.c`) | hashes from the firmware | every machine | pass |

¹ With the scratch words SRR reads after a knob drop set to 0 in the firmware too. In a group of three tracks those
words are partly another track's, so after an SRR knob drop the unit's one block of SRR output can differ.

**Not verified:**

- **Not opened in a host.** Mono Track SUPER, the same code, was tried by hand in Bitwig; this bundle was not.
- It has not been compared with a real Monomachine.
- **The link between the two DSPs.** It is read from the firmware, not run: the emulator has one DSP. As read,
  tracks 1-3 reach the outputs two blocks (32 samples) after tracks 4-6, and one block after in 6xMONO. How the
  unit times the two DSPs' parameters against each other is not known, so the real offset may be a block off.
- **RINGMOD's EXT** takes the plug-in's input one sample late; the firmware's offset comes from buffer positions the
  emulator does not fill as the unit does.
- What Mono Track's README lists as not verified for a single track holds here too.

## Build

```bash
./build_macos.sh
cp -R "build/Mono Super.clap" ~/Library/Audio/Plug-Ins/CLAP/
```

## Tests

```bash
tests/check.sh
```

runs all of them on the bundle in `build/` at once, each native, on Intel (Rosetta) and under AddressSanitizer and
UBSan, and `clap-trap` at 44.1, 48 and 96 kHz if it is installed. `gui_test` needs the window server.

- `tests/test_core.c` needs no firmware: tables and every machine's track against hashes taken from the firmware,
  and the values' formulas measured on the machines.
- `tests/super_test.c` loads Mono Super from the bundle: its parameters, which track a note's channel and a
  parameter reach, the outputs, NEIBOR, the input, MACHINE, its state and another sample rate.
- `tests/clap_test.c` and `tests/gui_test.m` are Mono Track's: they check a single track and its editor. The
  bundle lists Mono Super alone; the tests reach the single tracks through a factory of their own
  (`works.reconstruction.monosuper.tracks`), which no host asks for.

## License

GPL-3.0-only. The CLAP headers in `vendor/clap` are under their own MIT
license. Elektron and Monomachine are trademarks of Elektron Music Machines;
this project is not affiliated with them.
