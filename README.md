# Mono Super

![Mono Super with six track level sliders above the stereo meters and three LFO destinations](docs/screenshot.png)

Six tracks of the Elektron Monomachine in one CLAP instrument for Bitwig
(macOS, universal binary), mixed as the unit's two DSPs mix them. Each track
is a machine with everything the unit puts after it: EQ, filter with key
tracking and its envelope, DIST, the AMP envelope, SRR, the tempo-synced delay,
LEVEL, and the three LFOs, with 128 patterns of up to 64 steps.

The DSP is a fixed-point C port of Monomachine OS 1.32B, written from its
DSP56300 kernels and machines. The LFOs, knob smoothing and sequencer are a
port of its main-CPU code. Both were checked against that code running in
emulators. No firmware code is in this repository. Its tables are generated
from formulas at start-up, except these, which are data no formula makes and
are copied from the unit (the same as in Mono Extra):

- the oscillators' band-limited impulse (515 words, used by SWAVE and
  RINGMOD), as in Mono Track, Mono SWAVE and Mono Ringmod;
- SID's combined waveform, the one its WAVE calls MIX (4096 bytes,
  `source/cores/mono_sid_mix.h`);
- DPRO WAVE's waveform memory and BBOX's 24 drum samples (71,520 words,
  `source/cores/mono_dpro_rom.h`);
- the factory Digibank, the 64 waveforms DDRW and DENS play (131,072 words,
  `source/cores/mono_dpro_bank.h`);
- the interpolator DDRW and DENS read their waves through (81 words of its
  kernel and five that say how its steps were rounded: `dp_kern`, `dp_step`
  in `source/cores/mono_dpro.h`).

The code began as [Mono Track](https://github.com/nerazin/mono-track-clap)
0.25.0, where each track is a plug-in of its own and the six-track one is
called Mono Track SUPER. Mono Super goes on from there towards the whole
instrument; Mono Track keeps its SUPER as it is. Mono Track's README describes the original editor, patterns and
data pages. See [Precise values](#precise-values) for the readouts added here.

## Controls

- **Tracks 1-3 and 4-6 are two groups**, as the unit has two DSPs of three tracks.
- **MACHINE** (per track): GND SIN, GND NOIS, SWAVE SAW, SWAVE PULS, SWAVE ENS, FM+ STAT, FM+ PAR, FM+ DYN, VO-6,
  SID 6581, DPRO WAVE, DPRO BBOX, DPRO DDRW, DPRO DENS, GND GND (since 0.15.0, below), and
  the FX machines THRU, REVERB, CHORUS, DYNAMIX, RINGMOD, PHASER and FLANGER. Click the machine name at the top
  left to open the list. Use Up and Down to highlight a machine. Esc or a click outside closes the list.
  - **Click a name or press Enter** to reset SYN, AMP, FILT, EFX and all three LFOs. For an effect, AMP DEC
    and REL both reset to 64.
  - **Click RESET SYN or press Shift+Enter** to load the selected machine's eight SYN defaults, including
    hidden knobs. AMP, FILT, EFX and all three LFOs keep their settings and sounding locks. Shift+Return
    works too. You can also hold down the mouse on the machine name and release on a RESET SYN button.
  - Both actions work on the current machine too. They leave LEVEL, KIT ASSIGN and the patterns intact,
    including stored step locks. Only sounding locks on the reset pages are cleared. An effect with no
    input assigned starts on NEIBOR. Switching between effects keeps the input. Leaving FX clears it.
  - Each edit in this list is one state change in hosts with CLAP undo. Undo restores the previous machine
    and settings together. To automate machine changes, use the host's **MACHINE** parameter directly.
    A new value there resets all seven pages using Super's host defaults. Repeating the same value does nothing.
- **OUT AB, OUT CD, OUT EF** (per track): the buses the track is added to. They are the plug-in's three stereo
  outputs, A/B the main one. Every sum goes through the unit's 24-bit limiter.
- **INPUT** (per track, read by an FX machine):
  - **NEIBOR**: the track before. Track 4 hears track 3, which the other DSP sends with its buses, as late as
    those reach the outputs (32 samples after track 4 reaches track 5); before 0.14.1 it heard nothing. Track 1 is the
    first of its DSP and gets that DSP's third track, track 3, two or three blocks late. Nothing hears track 6.
  - **INP A, INP B, INP A+B**: the plug-in's audio input.
  - **BUS AB, BUS CD, BUS EF**: that bus as it stands when the track runs. On tracks 1-3 that is the earlier tracks
    of the group; on 4-6 it is all of tracks 1-3 and the earlier ones of 4-6. A track that also goes out to the
    bus it reads replaces it: an insert.
- **ROUTING**: NORMAL; AB=MIX, all three buses summed on A/B; 6xMONO, track n alone on output n, A to F.
- **Notes** reach the track of their MIDI channel, 1 to 6. A note-on from outside ends the notes the track's own
  sequencer still holds, as on the unit. A track keeps the keys held in the order pressed, as the unit does: the
  newest sounds, and when it is let go the one under it sounds on, at its pitch, **with no new trig**.
- **PORTAMENTO** (per track; the unit's KIT > TRIG): **ALWAYS**, every note glides by the AMP page's PORT;
  **ONLY LEGATO**, a note played alone does not glide and a note played over a held one does. The unit does this
  by sending PORT as 0 from a note played alone until its next knob slew (9 ms at most) and letting it come back
  from there, a quarter of the way each slew: PORT is back at nine tenths after about 50 ms, so a note played over
  another sooner than that glides faster than the knob says.
- **LEGATO AMP, LEGATO FILT, LEGATO LFO** (per track, ON unless set; the unit's LEGATO TRIG MODES): whether a note
  played over a held one trigs the AMP envelope, the filter envelope and the LFOs. A note played alone trigs all
  three. They act on notes from outside and on the sequencer's alike (a sequencer's note over a key held from
  outside is such a note).
- **TRIG POS** (per track: OFF, 1 to 6): the track's notes, from outside and from its sequencer, also play the
  track named, and on along the chain if that track has a TRIG POS too. A track that names itself names none.
- **MULTI TRIG CH** (OFF, 1 to 16; 7 unless set, as the unit): notes on it play several tracks at once, by
  **MULTI MODE**:
  - **ALL TRK**: all six. These notes also run **MULTI ENV**, one more envelope over the level of all six tracks:
    **MULTI ENV ATK, DEC, SUS, REL**. A note on the channel starts its attack, the last one let go its release;
    REL 127 holds. It is fully open until the first such note, and notes on other channels leave it alone.
  - **SPLIT KEY**: keys below **SPLIT KEY** play the tracks before **SPLIT TRACK**, the others that track and
    those after it. MULTI ENV does not move.
- **PATTERN BANK, PATTERN NUMBER, PATTERN CHANGE**: the pattern all six tracks play, A01 to H16: the unit has one
  pattern for its six tracks, with one length, one speed and one playhead. A change waits for the pattern's end;
  with CHANGE at NOW it happens at once. BANK and NUMBER can be modulated.
  - Each track's own `n PATTERN BANK`, `n PATTERN NUMBER` and `n PATTERN CHANGE` are then the same three by
    another name: moving one, in the host or in a track's editor (its pattern grid), moves SUPER's and the other
    tracks'.
  - A pattern's length and speed (the editor's SCALE row) are the same on all six: changing them on one track
    changes them on the others. Until one is changed they are track 1's.
- **PATTERNS**: **ALL TRACKS**, as above; **PER TRACK**, each track plays the pattern its own parameters name, with
  its own length and speed, and SUPER's three do nothing. A project saved by 0.5.0 or earlier opens at PER TRACK,
  as it played.
- **TRANSPOSE** (the unit's TRANSPOSE window). These are settings of the pattern, as on the unit: the parameters
  show those of the pattern playing and change with it, and moving one changes that pattern.
  - **PATTERN TRANSPOSE** (-64 to +63 semitones): moves the notes of every track.
  - **n TRANSPOSE**: moves track n's notes.
  - **n SCALE**: `---`, the sum of both; **FIX**, only the track's own (for a track of drums, which a transposed
    pattern should leave alone); **MAJ** and **MIN**, the sum, and a note that then lies off the major or minor
    scale of **n KEY** plays a semitone lower.
  - They move the notes a track plays, from the sequencer and from outside alike, and a step's pitch that comes
    with no trig; a note moved out of the MIDI range is not played. TRIG POS passes a note on as it came, and each track it reaches transposes it its own way.
  - A change waits until the track has no key held, so a held note is let go as the note it began as.
- **SWING** (50% to 80%; the pattern's, as TRANSPOSE's settings are): the steps in a track's swing track run
  later by that much of the way to the next step: at 80%, 0.6 of a step. Fresh patterns start with swing on
  every second step through step 32. Pages 3 and 4 take their swing from pages 1 and 2 when you extend the pattern.
- **Slide** (the unit's slide track): a parameter locked on a step of a track's slide track moves from there to
  the value it is next locked to, a step each MIDI clock, and arrives when that step does. What moves is the knob's
  target, which the sound follows as it follows a knob. Use **SLIDE SWING** under LANES to edit both tracks
  above the pads. Their steps are saved with the pattern.
- **The arpeggiators**, one a track, their settings the pattern's (the parameters show the pattern playing's):
  - **n ARP MODE**: OFF; **KEY**, the keys held, a key let go leaves the cycle, the last one stops it; **SID**, a
    chord goes on playing after its keys are let go, until a new key (one key alone does not arpeggiate); **ADD**,
    keys add to the cycle until all are let go.
  - **n ARP SPD** (1 to 96): MIDI clocks a step; 6 is a 16th.
  - **n ARP PLAY**: TRUE (the order played), UP, DOWN, CYCLE (up and down), RND.
  - **n ARP RNGE** (1 to 9 octaves) and **n ARP OJMP** (how many steps before the chord's end the octave moves on).
  - **n ARP TRIG AMP, FILT, LFO**: whether each note trigs them. With all three on a note is a note-off and a
    note-on; with one off the pitch moves and the trigs that are on are set. A cycle's first note trigs all.
  - **n ARP LEN** sets the length of the rhythm and offset track, 1 to 16 steps in Normal and up to 64 in
    [Extended Ranges](#extended-ranges-experimental). Edit the rests and semitone offsets in **ARP**.
    They are stored with the pattern.
  - A pattern change silences a cycle that is playing: the new pattern's arpeggiator is taken at the next note,
    and the old one rests until then. So does the unit.
  - The sequencer's notes go into the arpeggiator as keys do. Its notes are transposed as any (TRANSPOSE).
  - Its clock is the host's while that plays, and runs on at the host's tempo while it is stopped, as the unit's
    does.
- **The joystick** (the unit's KIT > ASSIGN, tabs JOY R/L and JOY U/D). From MIDI the stick is the pitch bend
  (right and left), controller 1, the mod wheel (up), and controller 2, breath (down). Each of the four
  directions has two rows, **n JOY R 1 PAGE, DEST, ADD** and so on: the page and the parameter it moves (DEST 1 to 8,
  the knob's place on the page; on PTCH the range, as BEND) and by how much at the stick's end.
  - **n JOY MIRR R/L, U/D**: on, the second direction of the pair (left, down) takes the first one's rows with ADD
    the other way; off, it has its own.
  - As a new kit has them: right and left bend the pitch a whole tone each way (MIRR on); up closes the filter's
    WDTH, down raises its BASE.
  - A track's **BEND** is JOY R's first DEST by another name.
  - On a track's own channel the stick moves that track; on MULTI TRIG's channel all six; on AUTO TRACK's the track
    shown; in POLY the poly track's channel moves every voice.
- **MUTE** (per track): the unit's mute. MIDI controller 3 on a track's channel sets it, as on the unit (0 opens
  the track, any other value mutes it). A muted track's sequencer plays no step and sets no lock, and MULTI TRIG
  passes it by. Muting ends the notes its sequencer holds; if it holds none, the AMP envelope is released, a key
  held from outside too. Notes on the track's own channel still play it. TRIG POS does not pass the sequencer's
  notes on to a muted track.
- **POLY**: the track shown plays with six voices, which take the six tracks' places on the two DSPs (the first
  note the sixth). The other tracks and their sequencers stand still, and notes on their channels play nothing.
  Changing the selected track in POLY or switching POLY on or off releases every held note.
- **AUTO TRACK CH** (OFF, 1 to 16): the unit's auto track channel. Notes on it play the track shown (the bright cell
  of the band); a note's release goes to the track that got the note. It is 1 unless set, where the unit has 9, because
  a host sends channel 1 unless told otherwise. With it at 1, track 1 is played by channel only while it is the one
  shown; set it to 9 or OFF to play track 1 on channel 1 at all times, as on the unit. (The unit asks for a track's
  own channel first, so there the two never meet.)
- **TRIGS / SLIDE SWING**, in the editor, under LANES: what the lanes over the pads are. At TRIGS they are the
  AMP, FILT and LFO trigs, as in Mono Track. At SLIDE SWING the first is the track's **slide track** and the second
  its **swing track**. On every lane, as in FL Studio's step sequencer (since 0.22.0): a click switches a cell, and a
  drag gives every cell it crosses on that lane the state the click gave it; a right-click clears a cell and a right
  drag clears every cell it crosses. A drag stays on the lane it started on, and a press, with its drag, is one undo
  step. Ctrl-click is a left click here. **SWING** beside them is the pattern's swing amount.
- **The pattern grid's CPY and PST** take the whole pattern at PATTERNS = ALL TRACKS: all six tracks' steps and
  locks, their swing and slide tracks and arpeggiators, TRANSPOSE's settings, the swing amount and the pattern's
  kit, as the unit's PATTERN COPY does. At PER TRACK they take the track shown's alone, as in Mono Track.
  **CLR** beside them (since 0.23.0) is the unit's CLEAR PATTERN for the pattern under the frame: at ALL TRACKS all six
  tracks and the pattern's own settings, as a cleared pattern of the unit's, its kit kept; at PER TRACK the track shown's
  part alone.

The host lists separate **Normal** and **Extended** groups. For example,
`3 AMP ATK` belongs to `Normal/TRACK 3/AMP` and `3 Extended AMP ATK` to
`Extended/TRACK 3/AMP`. Each mode has 798 parameter IDs, including hidden ones.

### The editor (since 0.16.0)

Everything above is on the editor; nothing is left to the host's parameter list alone. The window shows one track's
pages, as before, and under the pads **the six tracks' band**:

- **A track's cell**: its number, its machine's icon and name. A click on it brings that track's editor (the EDIT
  TRACK parameter); the cell of the track shown has a bright frame. **A right-click** opens the unit's SUPER COPY for
  that track (since 0.23.0), in the pattern playing, which is the one shown. Ctrl-click still brings the track's
  editor.
  - **Copy Track / Paste Track / Clear Track**: its steps with their notes, locks, slide and swing tracks, the
    track's TRANSPOSE and its arpeggiator with its rhythm track, and its machine with its pages, KIT ASSIGN's rows
    and KIT > TRIG's settings. A clear takes the steps and leaves the machine.
  - **Copy Melody / Paste Melody / Clear Locks**: a paste clears the track's locks first, then takes the trigs and
    notes alone. Clear Locks is the unit's CLEAR LOCKS: the locks, the slide and swing tracks, the transpose and the
    arpeggiator; the trigs and notes stay.
  - **Copy Machine / Paste Machine / Clear Machine**: the machine, its pages, KIT ASSIGN's rows and KIT > TRIG's
    settings; a clear is GND SIN at a new kit's values. The steps stay.
  - A paste names the track it was copied from; each paste and clear is one undo step. The unit's own UNDO (the
    same key again) is the host's undo here. Outputs, input and LEVEL are not copied (as in Mono Extra).
  - **MUTE**, amber while the track's sequencer is muted.
  - **OUT AB, CD, EF**: the buses the track is on.
  - **ARP**: bright while the track's arpeggiator is on; a click opens that track's ARP window.
  - **IN**: an FX machine's input, a list (NEIBOR, INP A, INP B, INP A+B, BUS AB, CD, EF). A machine that makes its
    own sound has none.
  - **LV** controls the same final output level as **TRK LV** in the upper right. Mix all six tracks
    without changing the track you're editing, even with a setup window open. The AMP VOL knob and
    its locks stay where you left them. In POLY, the selected track's level applies to all six voices.
    - Drag left or right, or scroll. Hold **Shift** for fine adjustment.
    - Double-click the slider to reset to 127. Double-click the number to type a level or a value in dB,
      such as `-12 dB`.
    - The white handle shows the stored level. Violet shows host modulation. The number shows the
      resulting level and switches to the value you're setting while you drag.
  - **The meter**: the track's level after LEVEL, left over right, over 54 dB; amber from 6 dB under full scale,
    red at it.
- **The unit's own cell**, right of them: **ROUTING**, **PATTERNS** (ALL TRACKS / PER TRACK), **POLY** and **AUTO
  CH**.

**POLY in the track band.** Turn on **POLY** at the right. The track with the white frame supplies the sound
for all six voices. Its number and machine appear at the left of the shared row. **MUTE** controls its
sequencer and **ARP** opens its arpeggiator. **OUT**, **IN** (FX only) and **LV** apply to all six voices.
The precise dB value appears beside LV. Double-click either readout to type a level, or the slider to reset.

Each voice shows its held note after TRANSPOSE in blue. The first note goes to voice 6. **HELD** counts
the occupied voices, up to six. When the note ends, the name clears and the stereo meter continues to
show the release. A dim header still shows the machine stored on that track. Click the header to make it
the source. Turn POLY off to see each track's own controls again. The shared row uses the selected
track's existing automation lanes and leaves the other tracks' settings in place.

Windows open over the LFO page, as VEL's and KEY's do, and close by their cross, by Esc or by a click outside:

- **JOY** (under ASSIGN, beside VEL and KEY): the stick's four ways, each with two rows of PAGE, DEST and ADD, and
  MIRR R/L and MIRR U/D in the window's bar. With MIRR on, JOY L takes JOY R's rows (JOY D takes JOY U's) and its
  own are still. A DEST reads as the parameter it is.
- **ARP** shows MODE, PLAY, SPD, RNGE, OJMP, LEN and the three trig switches for the selected track.
  The **rhythm and offset track** shows 16 steps at a time. Steps past LEN are dim.
  - The blue column and **STEP** counter follow the arpeggiator, including rests. A rest has a hollow
    square. In Extended Ranges the blue dot marks the page playing. The white tab stays on the page
    you chose. Hover over a step to see its number and offset or REST.
  - Click a square below the graph to switch a step off or bring it back at zero.
    Click in the graph to set an offset, drag across steps to draw, or double-click to reset to zero.
    A quick drag fills in the steps it crosses. The graph marks two octaves each way.
    Drag past the edge to reach −64 or +63 semitones.
  - Scroll over a step to move by one semitone per wheel notch. A trackpad takes eight points of travel
    per semitone and ignores momentum after lift-off. Scrolling leaves rests alone.
  - Double-click the number below a square to type a whole number from −64 to +63, such as `+7` or
    `-12 st`. Return or Tab applies it. Esc cancels. Entering a value on a rest turns that step on.
  - Each drag or continuous scroll is one undo step. Offsets and rests belong to the pattern and
    have no automation lanes.
- **TRANSPOSE**: each track's transpose, SCALE and KEY, and the pattern's.
- **TRIG**: the six tracks' TRIG POS, PORTAMENTO and the three LEGATO switches (the unit's KIT > TRIG).
- **MULTI TRIG**: MULTI ENV's ATK, DEC, SUS and REL, the split's key and track, the channel and the mode.

JOY and ARP stay open when you select another track and show its settings.
Click a list to open it or a switch to toggle it. Drag a dial or a numeric box
up and down, or scroll over it, to change the value. Hold **Shift** for fine
adjustments. All dials take the same movement to cover their range. In particular,
PAGE, DEST and ADD respond the same way in JOY, VEL and KEY.

**Type a setup value.** Double-click either line below a dial in JOY,
ARP, TRANSPOSE or MULTI TRIG, or double-click the SWING or track TRANSPOSE number.
Type the displayed value or a compatible unit. Examples include `C#4` for SPLIT KEY,
`-24.1 dB` for MULTI ENV SUS, `1/8T` for ARP SPD, `-1 oct` for TRANSPOSE and
`67%` for SWING. For JOY, type a page such as `AMP` and a destination on that
page such as `VOL`. DEST also accepts a position from 1 to 8.

- **Return** or **Tab** accepts the edit. Invalid text stays selected so you can correct it.
  **Esc** cancels. Clicking elsewhere accepts valid text and discards invalid text.
- **Double-click the dial** to reset it. For SWING and track TRANSPOSE, the
  number highlights when you point at it. Double-click the number to type or
  double-click the empty space on either side to reset.
- Each change sends one gesture to the host for undo and automation in the active range.
  These setup controls take no step locks or host modulation.

**Keep trigs selected with Space.** With KEYBOARD CAPTURE on, hold one or more trig keys (`1–8` or `Q W E R T Y U I`),
tap **Space**, then release the keys. A dashed ring marks each selected pad. Use the arrows to transpose the
group or turn a knob to set parameter locks. **Esc** clears the selection. Right-click a pad to add or remove it.

If your keyboard misses some combinations, add one trig at a time. Hold `6`, tap Space and let go, then repeat
with `7` and `8`. Each press adds to the selection. **Space goes to the DAW whenever no trig key is down**,
even with pads still selected. Modified Space shortcuts also pass through.

**New trigs remember the pitch you set with the arrows.** Hold a trig and press Up or Down to move it a semitone,
or Left or Right to move it an octave. Tap another pad to place a trig at that pitch. If you edit several trigs
together, the last one in pattern order sets the pitch. Each track starts at C4 and remembers its own pitch until
you use the arrows again or play a MIDI note on that track. This setting lasts for the life of the plug-in instance.

**HALF on the LFO tabs.** With INTL off, the ramp keeps its full outline, including the
drop to zero at the midpoint. In HALF the dot stops at the tip, at the top for RMP and
the bottom for IRMP. In ONE the dot continues along the zero line.

**INTL on the LFO tabs.** Choose the TRI wave and TRIG mode. Set MULT to 4X, SPD to 64 and DPTH to 36.
With INTL at 0 the dot follows the wave. Turn INTL up and the waveform itself scrolls
left. The line falls to zero wherever INTL cuts the modulation. Play a note at INTL 6
for about two cuts per cycle, then at 12 for about four.

The graph previews one cycle using the current speed and INTL timer, including locks,
retriggers and host modulation. A stopped wave or HOLD shows one second of pulses at
the current or sampled level. If more than five pulses would fit, the graph zooms in
to show five. To keep fast motion legible, the wave starts at a fixed phase from 4 Hz
and the cuts line up with an opening edge above 12 Hz.
In POLY, HOLD draws each voice's pulses separately. The newest voice is brightest.
The graphs update while the host processes audio.

**LFO destinations.** Each tab names its destination. For example, `LFO1 SPD` above LFO3 means
that LFO3 controls the speed of LFO1. Click the caption to select its source tab. Hover over the
caption or tab to see the depth and highlight the target. An underline points to a target on
another LFO tab. Dragging from the small circle still assigns the LFO.

The pink numbers below a dial identify all the LFOs assigned to it with nonzero depth.
Hover over the dial or its numbers to see their depths together. A dim caption means zero depth. A line through a
caption marks an unused synth slot or a MIDI destination, which Super cannot drive. `PTCH`
shows the pitch range.

**Read the dial from the inside out.** The needle stays at the kit value during playback.
Amber ends at the playing lock, violet at the value after host modulation. The outer pink arc
starts where the LFOs take over. Its moving dot shows the result of all three LFOs on that
control, with the instrument's limits applied after each addition. When the LFOs cancel, the
dot returns to the start of the arc. The number under the dial stays readable as the dot moves.

For example, set FILT BASE to 24, lock a trig to 58 and add 24 with a Bitwig modulator.
While that lock plays, the amber dot marks 58 and the violet dot marks 82. Route all three
LFOs to BASE to see one pink arc starting at 82 and three numbers below the dial.
In POLY the display follows the newest voice. A closed LFO gate contributes no movement.

The captions follow playing locks and changes to PAGE, DEST and DPTH from other LFOs.
Holding or latching trigs shows the assignments being edited. Each field uses the first held
lock for that field, or the kit value if none of those steps locks it. The live arc hides
when the lock being edited differs from the one playing on that dial.

**Switching tracks keeps the current SCALE page.** If you're on page 2 of 4 on track 2, switching to track 1
keeps steps 17–32 on the pads. In **PER TRACK**, a pattern too short for that page opens on page 1. Super
remembers your place for the next track that has that page, unless you choose another page first.
Each new editor window starts on page 1.

**Extending a pattern.** Increase **LEN** or click a page past the end in **SCALE**. With **PATTERNS** set to
**ALL TRACKS**, each of the six tracks copies its own steps into new 16-step pages. Pages 2 and 3 copy page 1.
Page 4 copies page 2. Trigs, pitches, chords, parameter locks, swing and slide go with the steps.
Super checks each track separately and keeps any page that already has a trig or a lock. A NOTE OFF alone
allows the copy and stays in place. Shortening a pattern keeps the steps beyond the new end. One undo reverses
the whole length edit. In **PER TRACK**, only the selected track changes.

**Every list works as a menu does**: a click opens it and a click on a line picks, or the press is held, dragged to
a line and let go there; let go elsewhere, nothing is picked. The machine's name does so since 0.17.0; the boxes'
lists (IN, ROUTING, AUTO CH, an arpeggiator's MODE and PLAY, TRIG POS, SCALE, KEY and the rest) and the LFOs' TRIG
and WAVE (whose list a double-click on the value opens: hold its second press) since 0.17.1. A box of a list is no
longer dragged to change it; a scroll still turns it.

**KIT** shows the number of the kit being played. Click it for kit memory, SysEx files and user waveforms.
The size menu at the top left has the same commands.

### The kit memory, patterns and SysEx

The parameters are the kit being played, as the unit's current kit is. Beside them the plug-in keeps the unit's
memory of 128 kits, each in the unit's own 698 bytes, so a kit dumped from a Monomachine goes in and comes out
byte for byte. A pattern dumped from the unit becomes the six tracks' pattern of its number.

**Pattern dump versions 2–6** work in files and over MIDI. Since 0.30.0 Super converts older dumps on
import, including the chord lists, arpeggiator settings and scale keys on the synth and MIDI tracks.
Exports and replies to pattern requests always use version 6 (OS 1.3x).

- **In the editor**, KIT's menu (and the size sign's, top left):
  - **Import SysEx…** reads a `.syx` file. Every kit dump in it goes to its place in the memory, every pattern
    dump into the six tracks' pattern of its number, every DigiPRO waveform's dump into its place of the 64 (since
    0.24.0, below). A file with one kit loads that kit too: it becomes the kit being played. With several, the kit
    being played is loaded again if its place was among them.
  - **Export Kit as SysEx…** saves the kit being played at its place in the memory and writes its dump to a file.
  - **Export Pattern as SysEx…** writes the dump of the pattern the editor shows.
  - **Export Bulk SysEx…** writes one `.syx` file. Choose **All Kits and Patterns** for all 128 kits
    and 128 patterns. For a range, choose **Kits** (1–128), **Patterns with Kits** or **Patterns Only**
    (A01–H16). Both endpoints are included. For example, A16 to B03 exports four patterns.
    **Patterns with Kits** includes each referenced kit once. A pattern with no link uses the playing kit.
    Kits go first in slot order, then patterns in bank and number order.
    - If the playing kit is included, Super saves it to its slot first, in one undo step.
    - **Empty slots are included.** Importing the file replaces the matching slots at the destination.
      Export user DigiPRO waveforms separately.
  - **Load Kit…** and **Save Kit As…** ask for a number, 1 to 128: a kit of the memory becomes the one being
    played (nothing happens if nothing was put there), or the kit being played is saved there. **Clear Kit…**
    (since 0.23.0) empties a kit of the memory, as the unit's CLEAR KIT does; the kit being played stays as it is.
  - **Export User Waveforms as SysEx…** and **Erase User Waveforms…** (since 0.24.0): below; both are off while
    there is none.
- **From MIDI** (where the host passes SysEx to a plug-in; the answers go out on the plug-in's MIDI Out), the
  unit's own messages: a kit's dump (ID `52`) goes into the memory at its number and is not played until loaded,
  as on the unit; **load kit** (`58`) puts a kit of the memory into the parameters; **save kit** (`59`) puts the
  parameters into the memory; a **kit request** (`53`) is answered with the dump of the memory's kit (a new kit
  where nothing was put). A **pattern's dump** (`67`) is taken at its number, a **pattern request** (`68`) is
  answered with the pattern as it is now, and **load pattern** (`57`) sets PATTERN BANK and NUMBER. A **DigiPRO
  waveform's dump** (`5d`) is taken into its place and a **waveform request** (`5e`) is answered for a place that holds
  a user's waveform (none for the factory's, as on the unit).
- **What a pattern's dump holds**: for each track its AMP, FILT and LFO trigs, NOTE OFF and trigless steps, pitches,
  chord notes, the parameter locks of its seven pages, its swing track, its slide track and its arpeggiator with
  the rhythm track. The dump also holds the pattern's length and speed, TRANSPOSE settings, swing amount and
  kit. The plug-in keeps the MIDI tracks as received and sends them back out with the pattern.
- **A pattern's kit.** On the unit every pattern names a kit, which is loaded when the pattern begins. Here a
  pattern names a kit only if its dump was received: when such a pattern begins, and its kit is in the memory and
  is not the one being played, that kit is loaded. As on the unit, what was changed in the kit being played and
  not saved is gone then. Patterns made in the plug-in name no kit and leave the kit alone. In a dump such a
  pattern names the kit being played (the unit's pattern always names one), and names it from then on if that
  dump is taken again.
- **What a kit holds**: each track's machine, its seven data pages, level, key tracking, outputs and input, all of
  KIT ASSIGN (the joystick's rows with MIRR, VEL, KEY), PORTAMENTO and the LEGATO trigs, TRIG POS, MULTI MODE with
  the split, and MULTI ENV. What Mono Super has no parameter for (the kit's name, the MIDI tracks' page, TIMING)
  stays as it came and goes back out with the kit: saving writes only what a parameter says otherwise.
- Every machine of the unit loads as itself (since 0.15.0; before, GND GND, SID 6581 and the four DigiPRO ones
  loaded as a GND SIN at level 0). A kit naming a machine number the unit does not have loads that track empty.
- The channels, ROUTING, POLY, the mutes and everything of the patterns are not the kit's, on the unit or here.

### Extended Ranges (experimental)

Click **DEFAULT SIZE** or **SIZE …%** at the top left, beside the version number.
Choose **Extended Ranges (experimental)** in the menu with **Import SysEx…**.
It starts off and applies to all six tracks in this instance. Precise Values
shows the new units. You can type a physical value such as `-50%` on DFB.

**Lower your monitoring level before opening a 0.28.0 patch with positive
chorus feedback.** The wet signal can be much louder in 0.28.1 and later, especially
near +99%. Delay feedback can still exceed unity and DYNAMIX can add 48 dB.

Starting with **0.29.0**, Normal and Extended remember their own settings.
The **first switch** matches the current sound as closely as the new ranges
allow. For instance, CHORUS FB at **−50.0%** starts at **−50.0%** in Extended.
Set it to **+70%** there, switch off and Normal recalls **−50.0%**. Switch
on again and Extended recalls **+70%**. You can undo the switch as one edit.

- **Knobs and locks.** Each mode keeps its own six machines, knob positions,
  mixer, assignments, pattern selection, speed, swing amount, transpose and
  arpeggiator settings. A step can have a different lock in each mode, or a
  lock in just one. Adding or removing a lock changes only the selected mode.
  A held lock follows the destination pattern when you switch during playback.
- **Automation.** Both groups are always available to the host. A change to
  an inactive lane updates that mode in the background. It leaves the sound
  playing and its locks alone. The editor and remote controls address the
  selected mode. Live modulation stays on its own lane and is never written
  into the saved knob value. An automation value received before the first
  switch takes precedence over the initial conversion.
- **Shared pattern data.** Notes, trigs, chords, pattern lengths, slide and
  swing masks, and arpeggiator rhythm and offset steps are shared. So are
  saved kit slots, pattern-to-kit links and user waveforms. Loading a stored
  kit applies its knob positions to the selected mode.

When opening an older Extended project, the first switch to Normal rounds
locks and stepped values to the nearest available stop. For example, positive
chorus FB starts at about −0.8% and ½× or ¼× speed starts at ¾×. The
original Extended values remain available when you switch back.

#### Shared controls

| Page | Extended behavior |
| --- | --- |
| EFX delay | DFB goes from −99% to +198.44%. Position 64 is off and 96 is unity. Negative feedback flips successive repeats. Both sides of DSND reach full send. DBAS ranges from off to about 18 kHz. |
| EFX time | DTIM reaches two whole notes. The longer divisions include dotted and triplet times. Long echoes use a lower sample rate and lose some high frequencies. |
| EFX tone | SRR reaches 250 Hz. EQF runs from about 15 Hz to 20 kHz and EQG cuts to about −60 dB. |
| AMP and FILT | The shortest ATK takes one 16-sample block, about 0.36 ms. AMP DEC and REL, FILT DEC and MULTI ENV falls reach about 1.5 ms. Long settings retain their hold positions. AMP HOLD reaches eight whole notes. |
| Mixer | AMP VOL and TRK LV reach unity. PAN is balanced at 64. |
| KEY | Click HPF or LPF to enable tracking, then drag vertically on its percentage for −100% to +200%. Click again to disable it. With HPF tracking off, FILT BASE at zero bypasses the high-pass resonator. |

#### Effects

| Machine | Extended behavior |
| --- | --- |
| FX CHORUS | FB ± spans −99% to +99% with zero at 64. DEL reaches 50 ms, SPD 16 Hz and WID 180°. |
| FX FLANGER and PHASER | WID spans −180° to +180° with either channel leading. FLANGER DEL reaches about 45 ms. |
| FX REVERB | DEC spans 50 ms to 20 s at positions 0–126. Position 127 freezes the six delay lines. Turn DEC down to resume. HP goes from off to about 18 kHz. GATE reaches 8 s at 126 and stays open at 127. |
| FX DYNAMIX | ATK and RMS span 0.05–200 ms. REL reaches 2 s and THRS reaches 0 dB. GAIN runs from −24 to +48 dB with unity at 64. |
| FX RINGMOD | WAVE reaches a pure square at the top. |

CHORUS, FLANGER, PHASER, DYNAMIX and REVERB reach wet only at maximum MIX.
On CHORUS, a newly assigned machine starts at zero feedback. Double-click FB ±
to reset it. With full Extended Ranges, the first wet tap now has the same
level for positive and negative feedback of equal magnitude. Positive
feedback preserves polarity. The output after sample-rate conversion is
bounded at full scale in this mode. Strong feedback can still clip.

#### Synthesis

TUNE spans one octave each way on machines that have it. The signed sweep
rates below reverse direction below 64 and stop at 64.

| Machine | Extended behavior |
| --- | --- |
| GND NOIS | ST reaches full separation with STON on. RED reaches pure red noise. |
| SWAVE SAW and PULS | The outer unison voices reach ±100 cents. SAW SUBX reaches a fully octave-down sub. PULS PWAD runs at ±16 Hz. |
| SWAVE ENS and DPRO DENS | PCH2–4 reach ±24 semitones, retaining OFF and the pure intervals. CHRL reaches fully wet and CHRW removes all crossfeed at maximum. |
| SID 6581 | Internal MFRQ spans about 8 Hz to 8 kHz. PW covers 0–100% duty at rest and PWAD runs at ±16 Hz. |
| DPRO WAVE | WP covers the full window. WPM runs at ±8 Hz. Internal SFRQ is off at 0, then 1–500 Hz. SID and WAVE retain the previous-track pitch source. |
| DPRO BBOX | STRT reaches the last playable pair of samples in each drum. PTCH spans ±36 semitones. RTIM runs from 2 s down to about 2 ms. |
| DPRO DDRW | BR1 and BR2 reach two bits, then a one-bit sign quantizer at 127. TIME reaches about eight whole notes. WID reaches ±100 cents at center MIX. |
| VO-6 | VOC1 spans about 100–1,200 Hz and VOC2 about 300–4,000 Hz. CLEN adds up to 2 s. CVOL can mute a consonant that responds to it. |
| FM+ STAT and PAR | The listed ratios gain 5, 6, 7, 8, 10, 12 and 16. STAT 1FIN spans 0.5–2×. TONE goes down to about 2 Hz. |
| FM+ DYN | 1FRQ reaches 4× and 2FRQ reaches 8×. 1FEN has symmetric positive and negative offsets. 1VEN can fall faster. |
| FM+ envelopes and feedback | STAT 1FB and DYN 2FB span about ±3.12 radians. Operator envelope falls reach about 3 ms. High operator rates are limited just below half the internal sample rate. |

#### Modulation and timing

* **LFO 1–3** gain slow fractional speeds and dotted and triplet divisions.
  INTL can take up to about eight whole notes for a full on/off cycle.
  DPTH runs from full reverse at 1 through zero at 64 to full forward at 127.
  Position 0 stays off for unused LFOs in existing kits.
* **VEL, KEY and JOY** have twice the sensitivity on non-pitch assignments.
  Pitch assignments retain their musical ranges. Click **BEND ▾** to set
  the first right and left joystick rows to pitch, including three, five or
  six semitones. Those three presets use the seven-semitone destination
  with ADD of ±27, ±45 or ±54. The slider still edits the destination.
* **ARP** has up to 384 MIDI clocks per step. LEN offers 1–12, 16, 24, 32
  or 64 steps. The four tabs above the offset lane select pages of 16.
  Click a cell to toggle a rest and drag in the lane to draw offsets.
* **SCALE** adds ½× and ¼×. **SWING** runs from 20% to 80% in two-point steps.
  Position 15 gives straight timing. Below 50%, selected steps sound early,
  including on a loop. The first step after a start, seek or pattern change
  plays on time if its early trigger would have preceded the change.

#### Projects and SysEx

**Use Super 0.29.0 or later to reopen a project or preset with both modes.**
Super writes state version 17 once you switch ranges or send a value to the
inactive mode. It saves both sets of controls and locks, the selected mode
and the assignment of the original host parameter IDs. Older projects keep
their existing automation on the mode that was selected when saved. When
a host explicitly loads a preset, the current song keeps its lane assignment.

Without a second set of settings, Super can still write versions 13 and 14
for Normal and 16 for full Extended or retained extended data. A 0.27.0
project saved with the switch on opens with **bipolar chorus only** and its
original gain law. Switching off and on upgrades it to the full ranges while
preserving its bipolar FB position. Projects from before 0.27.0 open in Normal.

Kit and pattern SysEx carry the hardware knob numbers and the first 16
arpeggiator steps. They omit the other mode, the switch and tracking percentages. A ½× or ¼×
pattern exports as 1×. Save a Super project or preset to recall the complete
sound. The experimental mappings are original to Super.

### Precise values

The knob keeps its original number. The second line shows what the setting
does. For example, on SID 6581, PW at 32 reads **25.0%**, PWAD at 64 reads
**1.35 Hz** and MFRQ at its centre reads **523 Hz**. The host shows the same
detail in parentheses. **Hide Precise Values** in the size menu hides these
readouts across instances. A host that supports text entry can still use
units such as `25%`, `523 Hz`, `-12 st`, `4 hits` or `10 bits`.

| Control | How to read it |
| --- | --- |
| SID 6581 | PW is the positive part of the pulse cycle before the PWAD sweep. It falls to zero at 64 and rises again. Typing a percentage keeps the current half of the sweep where possible. MFRQ is the internal modulation rate. PRCH takes pitch from the preceding track. |
| VO-6 | VOC1 and VOC2 are the vowel's target formant frequencies. VOIC shows the noise share. CLEN is the extra time the selected consonant uses, CVOL its gain. A control the consonant ignores reads **unused**. |
| DPRO WAVE | WP locates the window between two waves. WPM gives the rate of its sweep. SFRQ gives the internal sync rate rounded to whole processing blocks. |
| DPRO BBOX | PTCH is relative to 64. STRT is the fraction of the sample skipped, up to 49.6% before rounding. RTRG counts the first hit too, with **loop** at 127. RTIM is the gap between hits. |
| DPRO DDRW | MIX shows the share of WAV2. WID gives the two pitch offsets in cents, widest in the middle of MIX. TIME is the fade on changing waves, rounded to blocks at the current tempo. BR1 and BR2 show the effective bit depth inside each voice. |
| GND NOIS | TUNE changes the pitch used by key tracking and the next track's PRCH. The noise source itself has no fundamental pitch. |
| AMP PAN | The dB value is the difference between the two channel gains. At the nominal centre the right channel is about 0.1 dB louder. |

ARP SPD shows one step and LEN shows a full pass through the rhythm track.
MULTI ENV shows attack time, decay and release time to −60 dB from full
level, and sustain gain. Decay stops at sustain. A pitch assignment's ADD
shows its reach at full input. SPLIT KEY uses C4 for MIDI note 60.

Each of the six track strips shows its LEVEL gain beside the stereo meter.
The dB readout follows host modulation and shows the value being edited
during a drag. Double-click the number to type a level in dB. You can also
type units by double-clicking a value on the SYN page.

Switches, wave names, intervals and ratios keep their existing labels.
HPQ and LPQ stay in knob steps because the resonance depends on the
moving cutoff. LFO DPTH and assignment ADD stay in steps for destinations
other than pitch. Their effect depends on the target and its current value.

### SID 6581, the DigiPRO machines, GND GND

Added in 0.15.0 from Mono Extra, whose cores they are, file for file.

- **GND GND** makes no sound and has no knobs of its own.
- **SID 6581** runs twelve times oversampled: triangle, saw, pulse (PW, with PWAD's sweep), the chip's combined
  waveform or noise, with ring modulation and sync by MFRQ's oscillator or by the pitch of the track before (MSRC
  at PRCH).
- **DPRO WAVE** plays one of 32 waveforms; WP slides its window on into the next one and WPM sweeps it; SYNC
  restarts it at SFRQ or at the pitch of the track before.
- **DPRO BBOX** plays one of 24 drum samples, picked by the note, with STRT, a pitch of its own (PTCH and the
  pitch's modulation; it ignores PORT and TUNE) and RTRG's retriggers.
- **DPRO DDRW** has two voices on Digibank waves, WAV1 and WAV2, detuned by WID and mixed by MIX; a newly picked
  wave fades in over TIME, and BR1 and BR2 reduce the bit depth of each voice.
- **DPRO DENS** has four voices of one Digibank wave at PCH2-4's intervals, with ENS's chorus.

The knobs that are lists on the unit (SID's WAVE, MOD and MSRC, WAVE's WAVE and SYNC, the Digibank's waves by
name) read as those entries; typed, an entry's name sets it.

**The user's DigiPRO waveforms** (since 0.24.0, as Mono Extra's since its 0.12.0). The unit keeps 64 places of DigiPRO
waveforms; a dump made by Elektron's C6 or another unit puts a waveform into one, and DDRW and DENS then play it in place
of the factory's wave there. Its dump holds the wave and its nine band-limited copies, all 2044 words the DSPs read, so
the plug-in computes nothing: it plays the words as they came, as the unit does. The knobs that pick a wave read the
waveform's own four letters (USER when it has none). The waveforms are saved with the project and are part of the host's
undo (an import and an erase are one step each). **Export User Waveforms as SysEx…** writes all of them to one file, as
the dumps that came in, byte for byte. **Erase User Waveforms…**, after a question, gives up all of them for the
factory's (the unit's ERASE ALL). There is no DIGIPRO MGR: no single erase, no renaming, no moving to another place. A project with a user waveform uses at least state version 14, which requires
0.24.0 or later. See [Extended Ranges](#projects-and-sysex) for newer formats.

### VO-6

The unit's voice machine: a pulse and noise through four formants, with a consonant in front of the vowel at each
trig. Its SYN knobs:

- **VOC1, VOC2**: the first and second formant, which between them make the vowel.
- **V-SW**: ON from 64 up, the vowel sounds after the consonant; OFF, it is cut short, for words that end on a
  consonant. With no consonant the vowel sounds either way.
- **VOIC**: from a voice (the pulse) to a whisper (noise).
- **CONS**: the consonant, one of `-` (none), B, D, F, G, H, J, K, L, M, N, P, R, RR, S, SJ, T, TJ, TH, V, Z. The
  knob's value is shown as its name, and a name can be typed.
- **CLEN, CVOL**: the consonant's length and volume, for those that have them.
- **TUNE**.

A trig starts the consonant; while it sounds, the formants and the pitch stay where the last vowel left them. The
machine follows the track's AMP envelope: once that has fallen away, the vowel does too.

## How it behaves

- **Input timing (0.18.4).** Audio, MIDI, automation and the sequencer share
  the 44.1 kHz engine clock. The plug-in saves each block's control settings
  while the input converter gathers the audio. After initialization, the
  first regular control update covers samples 16–31, then updates come every
  48 samples. A note or edit arriving by the last sample of an update block
  affects that block. Older projects can sound different on sharp attacks
  and filter sweeps.
- **Host delay compensation.** The CLAP report covers both converters when
  needed, a 16-sample input block and the two-block transfer from tracks 1–3
  to the stereo outputs. The report is 48, 140 and 280 host samples at 44.1,
  48 and 96 kHz respectively. It stays fixed when machines or routing change.
  Filter phase and effect tails belong to the sound. With equal processing,
  tracks 4–6 reach the stereo buses 32 engine samples earlier than tracks 1–3.
  In 6xMONO the difference is 16. The transfer from track 3 to track 4 via
  NEIBOR still takes two blocks.
- The state holds every track's parameters and patterns, and the kit memory. States from earlier versions
  load with their original settings. Before 0.12.0 the state had no kits in memory. Before 0.13.0 no pattern
  named a kit.

## Differences from the hardware

- **A new machine starts at once.** The unit starts it, and takes the new knob values, at the track's next
  note-on: its DSP looks at the machine only when a note trigs. Here the trig goes out by itself at the next
  frame (48 samples), so an effect needs no note.
- **An effect starts with an open envelope.** Super's host parameter defaults for FX are DEC and REL 127.
  The editor's ordinary assignment uses the unit's 64 for both. RESET SYN leaves both values as they were.
- **A machine change can depend on what played earlier.** Since 0.31.0 Super carries the previous
  machine's working values and the right filter's history across a change. Some switches can still
  sound different from the unit. See [Accuracy](#accuracy).
- **A loaded kit's values move at once**, through the knobs' slew (about 50 ms). The unit holds each track's back
  until that track's next note, so there a sounding note ends with the old kit's values.
- **MULTI ENV is one for the six tracks.** In the unit's kit every track has its own four values, and the DSPs use
  track 1's (for tracks 1-3) and track 4's (for 4-6). A kit is loaded with track 1's, and a MULTI ENV moved here is
  saved to all six. A kit whose track 4 has other values plays tracks 4-6 with track 1's here.
- **A kit with MULTI MODE at SEQ START or SEQ TRNSP** plays as ALL TRK (those two are not built); it goes back out
  as it came unless MULTI MODE is moved. **A TRIG POS aimed at a MIDI track** loads as OFF.
- **SysEx** covers kits, patterns and user DigiPRO waveforms. Super does not read or write songs or global
  settings. A dump goes to its own number. There is no option to receive it at a different slot.
- **A pattern's kit is loaded a moment after the pattern begins**, not on its first step: the kit memory is the
  main thread's, so the load waits for the host's next callback. (The unit, in turn, holds each track's new values
  back until its next note.) A kit loaded by hand does not become the playing pattern's kit; on the unit it does.
- **A pattern's dump has 62 lock slots for all six tracks**, as the unit's pattern has. Here each track can lock
  all 56 parameters; of more than 62 locked parameters in a pattern the last (by track, page, parameter) are left
  out of its dump. The dump's length and speed are track 1's (at PATTERNS = ALL TRACKS all six have the same).
- **A row of JOY R or JOY U edited with its MIRR on and the stick off centre** leaves the direction across with the
  stick's value until the stick next crosses to that side, so the two rows cancel each other meanwhile. The unit
  does this (its setter hands the first direction's value to the second), and so does the plug-in.
- **TRANSPOSE at PER TRACK** is that of track 1's pattern for all six; SWING is each track's own pattern's.
- **SUPER COPY acts on the pattern playing** of the track whose cell was right-clicked, as the unit's does. It is
  chosen from a menu rather than by holding a key, and the unit's UNDO is the host's.
- **No arpeggiator for the MIDI tracks** (there are none yet). In POLY the arpeggiators work since 0.14.4.
- **An arpeggiator's first note on track 1 or 4 opens MULTI ENV**, as on the unit: the OS writes its "first note"
  mark where the DSP of tracks 1-3 or 4-6 reads MULTI ENV's command.
- **With more than 32 keys in an arpeggiator** the unit writes into the next track's list; here the 33rd is not
  taken.
- **A slide on an LFO page** reaches the LFO up to 8 frames (9 ms) early: the unit hands an LFO page's knobs to its
  LFOs only at each knob slew, the plug-in at each frame.
- **Swing follows the host's clock to the sample**, as the unit's own clock does; the unit on an external MIDI
  clock rounds it to clocks.
- **The song's transposes** (a song row's, which the unit adds) are not built: there are no songs yet.
- **One pattern for all six** uses six sequencers running from the same clock. In **ALL TRACKS**, extending the
  pattern and using the pattern grid's CPY and PST affect all six tracks.
- **AUTO TRACK's note 127 can lose its note-off**, as on the unit: the OS keeps where that note came from in a byte
  that track 1's list of held keys also writes, so after a key played alone on track 1 (note 32 or higher) the
  note-off of a G9 held on the AUTO TRACK channel goes nowhere, until that note is played again. (With a note
  below 32 there the OS does something else, which is not ported: the note-off then arrives as usual.)
- **With a LEGATO trig off, two keys pressed in the same 48 samples can lose the first one's trig.** The unit
  writes a trig it does not give as "none", which takes back one still waiting for the next frame; so does the
  plug-in. A host that sends a chord's notes at one instant meets this more often than hands on a keyboard do.
- **POLY's switch empties every track's list of held keys.** The unit clears only their counts, which leaves a
  key held through the switch dead for one press.
- **From 0.4.0 a key let go no longer retrigs the key under it** (it did, as in Mono Track, up to 0.3.0). A
  project saved before sounds different where it relied on that.
- **MULTI TRIG's SEQ START and SEQ TRNSP, and MULTI MAP, are not built.** On the unit their notes start, restart
  and stop its sequencer, at a step and with a loop of their choosing. The plug-in's sequencers are placed by the
  host's transport and have no transport of their own to start. The DSP's part of them is in: the second pitch
  glide, to the transpose those modes send, at MULTI ENV's PORT speed. Nothing sends that transpose yet.
- Not built yet: songs, the MIDI sequencer, and SysEx for songs and the global settings.
- **The user's DigiPRO waveforms** have no DIGIPRO MGR (see above), and no real user waveform or C6 file was at hand
  to try.
- **A SID or WAVE on track 1** follows track 6's pitch and on track 4 track 3's (PRCH), which the main CPU fetches
  from the other DSP. That is modelled a block late; the OS's own timing of it was read, not traced.
- **A machine assigned while the track runs starts at once** here, and an FX track passes sound from the start; on
  the unit (and in Mono Extra) a machine starts at its track's next note. GND GND on a track that has had no
  other machine is the kernel's power-on state; after another machine the filter and the delay's echoes ring out under it.
- The step timing is the host's transport, not the unit's clock.
- The analog stages after the DACs are not modelled.

## Accuracy

| What | Checked against | Amount | Result |
|---|---|---|---|
| Three tracks on one DSP, any machines, with NEIBOR, the inputs, bus sums, inserts, AB=MIX and 6xMONO, from random block words | each of the firmware's two kernels in a DSP56300 emulator, with its own track loop and mix | 1.2 M blocks, 211 M words | 0 differ¹ |
| The second pitch glide (the sequencer's transpose, block word 34, at the speed of word 28), in the same three-track runs with both words at random | the same | 12 runs, 300,000 blocks | 0 differ¹ |
| MULTI ENV: its level and stage, and the three tracks under it, with its four knobs and commands at random | the same | 800,000 blocks, 142 M words | 0 differ¹ |
| The plug-in's own code: six tracks with random knobs, LFOs, notes on the tracks' and MULTI TRIG's channels, MULTI ENV, TRIG POS, bends, tempo, routing and input | both kernels, joined as below | 12 runs, 240,000 blocks, 23 M words | 11 matched¹ and one had the delay difference fixed in 0.30.2² |
| The same in POLY: one instrument's six voices on the six tracks | the same | 6 runs, 120,000 blocks, 11.5 M words | 0 differ¹ |
| The same (not POLY) since 0.14.1, with the first DSP's aux buffer (track 3) passed to the second as the unit's DMA does, on runs with an effect on track 4 (the rows above ran before, without it) | the same | 10 runs, 278,000 blocks, 26.7 M words | 9 matched¹ and one had the same delay difference² |
| The same handler with the tracks' own note-on and release running, tracks muted and opened through the OS's setter, TRANSPOSE's settings changing at random, steps' pitches sent alone, and the arpeggiators (their settings through the OS's setter, keys and the sequencer's notes into their lists, their clock at random): the messages, each arpeggiator's whole state and RND's words, the lists of held keys, the trig each track is left with, the mute states, what moves each track's notes | the main OS's handler, voice routines, mute setter and transpose routines | 16 runs, 240,000 events | 0 differ (a few events set aside: the unported case of AUTO TRACK's note 127 above) |
| Where a note goes: every note-on and release the handler hands to the tracks, in order, and its counts and marks, with notes from MIDI and from the sequencer, MULTI MODE, the split, TRIG POS and the track shown changing at random | the main OS's note handler, TRIG POS setter and MULTI TRIG routines in a 68020 emulator | 180,000 events, 277,000 note-ons and releases | 0 differ |
| A track's held keys and KIT > TRIG: what each note-on and release writes (trigs, pitch, velocity, KIT ASSIGN's KEY and VEL), the lists and PORTAMENTO's flag, on six tracks at random, notes 0 and 127 among them | the main OS's own note-on, release and setters in a 68020 emulator | 12 runs, 180,000 events | 0 differ |
| PORTAMENTO's flag through the frames: every word of the track's block, with locks on PORT and LFOs and KIT ASSIGN rows aimed at it | the main OS's frame code (its two lines that clear PORT, the undo, the adding, the slew) | 8 runs, 400,000 frames | 0 differ |
| KIT ASSIGN's twelve rows with the stick moving, rows of all six sources edited and MIRR switched: every word of the track's block | the main OS's stick routines, row and MIRR setters, and its frame code | 8 runs, 400,000 frames | 0 differ |
| Swing: when each track's step runs, with the amount, six swing masks, tempo, speed and length at random | the main OS's clock routine on its own timer | 30 runs of 70 steps on six tracks | 0 differ (to a clock's rounding) |
| Slide: what the lock routine sets up for each locked parameter of a step (the increment, the start, the clocks), with slide and swing tracks, amount, length and speed at random, and the clock routine's stepping of it | the main OS's lock routine, and the clock routine's slide loop run in place | 12 runs, 48,000 steps, 54,740 slides set up, 1.34 M clock steps | 0 differ |
| A kit's SysEx dump: random kit memory (runs, bytes of 0x80 and more, plain kits) packed, framed and summed, then unpacked | the main OS's own sender, and its receiver taking the plug-in's message | 12 runs, 4,800 kits each way | 0 differ |
| What a kit means: each track's machine, the 56 knobs, level, routing word (outputs, key tracking, input), KIT > TRIG, TRIG POS, MULTI MODE and the split, MULTI ENV, the KIT ASSIGN rows and MIRR, after a load; and again after parameters were moved at random, saved and dumped | the main OS loading the same kit (its kit load and each track's reload), then loading the plug-in's dump | 12 runs, 57,600 track loads each way | 0 differ |
| A pattern's SysEx dump in: random patterns (trigs, pitches, chords, locks with the MIDI page's among them, swing and slide tracks, arpeggiators, TRANSPOSE, length, speed, kit) written into the OS's pattern memory in the layout its lock, step, clock and note routines read, with random bytes in the MIDI tracks' part; taken, compared field by field, asked back, and given to the OS again | the main OS's own pattern sender and receiver | 12 runs, 1,800 patterns | 0 differ; the bytes asked back are the OS's |
| A pattern's dump out, from patterns set in the plug-in (some with more than 62 locked parameters), and a pattern never touched | the OS's receiver, its memory against the same pattern written over a pattern its own clear made, and its own lock slot routine finding every locked parameter's values | 12 runs, 1,800 patterns | 0 differ |
| All 484 ordered machine pairs, including 22 same-machine selections, with and without a note at the switch, at default and randomized SYN settings | both kernels of OS 1.32B | 8 runs, 31,104 blocks, 5,536,512 words | 0 differ |
| The same pairs in continuous playback with randomized SYN settings and 12 or 48 blocks per machine | both kernels | 8 runs, 77,760 blocks, 13,841,280 words | 0 differ |
| CLAP MACHINE automation in Normal, all 462 changes on each track, with and without a note | both kernels with Super's assignment timing and FX envelope | 8 runs, 44,336 changes | Exact at 12, 24 and 1,377 blocks per machine (262,628,352 output words). Both runs at 270 blocks differed. |
| Random machine changes through CLAP, with the same timing and envelope | the same | 6 runs, 480 changes, 4,608,000 output words | 5 runs matched. See below. |
| Each track alone, and the main CPU's parts (LFOs, slew, POLY's allocator, locks, the clock routine, pattern changes, page copy, recording, a step's notes, KIT ASSIGN's VEL and KEY) | the firmware and the main OS in emulators, as listed in Mono Track's README | as there | 0 differ |
| VO-6: the whole track from random block words, with trigs, every consonant, CLEN and V-SW moving, dense and sparse | the firmware in the emulator | 800,000 blocks, 25.6 M samples | 0 differ¹ |
| VO-6's tables as the formulas build them: the four formant gain curves and the level follower's logarithm | the firmware's tables | 6,528 entries | 0 differ |
| VO-6 as a single track of the plug-in's own code, with random knobs, LFOs, notes, bends, tempo | the firmware through the host model | 240,000 blocks, 7.7 M samples | 0 differ¹ |
| VO-6 among the six tracks, and two VO-6 tracks on one DSP | both kernels | 120,000 and 160,000 blocks | One six-track run had the delay difference² on another track. All six matched¹ on 0.30.2 |
| SID, WAVE, BBOX, DDRW, DENS and GND GND, each as a single track of the plug-in's own code, with random knobs, LFOs, notes, bends, tempo (0.15.0) | the firmware through the host model | 95,000 blocks each (GND GND 30,000) | 0 differ |
| The six tracks with those machines among them, SID and WAVE following the track before; GND GND among them | both kernels | 196,000 and 84,000 blocks | 0 differ |
| A user's DigiPRO waveform's dump, taken and sent again (0.24.0): random words and names, one dump in six damaged | the OS's receiver 0x245366 and sender 0x246a94 in a 68020 emulator | 1,600 dumps | 0 differ |
| DDRW and DENS on user waveforms (the cores are Mono Extra's, byte for byte, checked there with any words in half of the places) | the firmware in the emulator | 150,000 blocks, in Mono Extra | 0 differ |
| Long DTIM and a tempo drop on all six tracks in Normal (0.30.2 and 0.31.0), with SRR at zero and the DSP working buffers untouched | both kernels | 10 runs per version, 60,000 blocks, 5,760,000 output words | 0 differ |
| Regression hashes (`tests/test_core.c`) | hashes from the firmware | every machine, all 484 ordered pairs with and without a note, four delay glides and two whole tracks during tempo drops | pass |

¹ With the scratch words SRR reads after a knob drop set to 0 in the firmware too. In a group of three tracks those
words are partly another track's, so after an SRR knob drop the unit's one block of SRR output can differ.

² **Long delays during tempo drops.** On OS 1.32B a nearly full delay line can wrap so that the read head
is only a few samples ahead of the write head. As the line slows, the DSP can read part of the block it is
still writing. Since 0.30.2 Super follows the order of those writes, including the first word left by the
interpolator. Both saved cases now match, as do the two six-track runs that exposed them (50,000 blocks,
4,800,000 output words¹). **A sudden tempo drop can produce sustained loud noise
even with DSND at 64 and silent input.** At DTIM 87 going from 222 to 100 BPM with DFB at zero, the delay
output still peaked at −2.3 dBFS in the sixth second in both the core and the emulator. Keep monitoring
levels low when testing abrupt tempo drops with long delays.

At still lower rates a write can reach working memory from the filter, SRR or the ENS/DENS chorus.
Super uses this track's data and the shared right filter buffer. Some temporary values from other
stages remain outside the model, so extreme tempo drops can still differ.
In a separate set of 23 randomized six-track runs¹, 20 matched. Three differences also occurred on
0.30.1 and began at the same blocks with the delay disabled. Their cause remains open.

**Machine changes on running tracks.** The unit reuses memory between machines. An oscillator can inherit
a step from a previous effect, and a delay line can still hold samples from an earlier machine. Super now
keeps those values until a machine overwrites them. While a mono machine plays, the right channel's two
smoothing filters and DC blockers keep running on the buffer shared by three tracks. This matters when
the track goes stereo again. The PHASER → SIN and SIN → THRU replays that failed on 0.30.2 now match
all 712,000 words.

The change tests kept SRR at zero and left the DSP working buffers intact. The first pair tests ran
three tracks together for 12 blocks before and 12 after each selection. The continuous tests kept
the track histories between pairs. The CLAP tests used Super's immediate
machine change and open FX envelope on both sides of the comparison. The unit normally waits for a
note. The audio checks used Normal mode. Extended Ranges has no hardware reference.

**Remaining differences.** An old sample can become an index into a new machine's coefficient table.
An index outside the table can point at another curve, unrelated RAM or even an instruction. Super
uses the native curves, sample data and live effect buffers of all three tracks on that DSP. It
reads zero for unmapped locations. It contains no firmware program. The randomized run that differed
first diverged on WAVE → PULS, with 13,830 differing output words. Both runs with 270 blocks per
machine first differed on RINGMOD → SAW. In each case the index reached program memory. A difference
can persist through later switches. As a separate diagnostic, redirecting just those reads to zero
in the emulator made all three runs match. The table above reports the original comparisons.

**Not verified:**

- **Not opened in a host.** Mono Track SUPER, the same code, was tried by hand in Bitwig; this bundle was not.
- **A dump from a real unit.** The dumps the kit and pattern code was checked with were made by the unit's own
  senders running in the emulator, from memory written at random; no file from a Monomachine was at hand.
- **What a pattern's bytes mean** rests on the checks made when each part was built (the lock and step routines,
  the clock routine, the note handler with TRANSPOSE and the arpeggiators): the pattern check writes the OS's
  memory the way those wrote it. That a pattern's kit is loaded when it begins is read from the OS (its pattern
  select and clock routine), and tested in the plug-in only.
- **Whether Bitwig passes SysEx to the plug-in.** The editor can also read and write files.
  The tests use temporary files and stand-ins for the macOS open and save panels.
- **The unit's MULTI ENV window.** Whether it writes one track's four values or all six tracks' is not traced;
  saving here writes all six.
- It has not been compared with a real Monomachine.
- **The link between the two DSPs.** It is read from the firmware, not run: the lab's kernel harness has one DSP. As
  read, tracks 1-3 reach the outputs two blocks (32 samples) after tracks 4-6, and one block after in 6xMONO. How the
  unit times the two DSPs' parameters against each other is not known, so the real offset may be a block off. One
  thing was read wrong until 0.14.1: beside its three buses the first DSP also sends its aux buffer, track 3's output,
  which the second takes as track 4's NEIBOR input; earlier versions left track 4's NEIBOR silent. The fix is
  Mono Extra 0.2.1's, checked there on the whole emulated unit (both DSPs, by key scripts): every pair of tracks hears or
  not as on the unit, from the same sample relative to the others. Here it was checked by the two-kernel run above
  with that buffer passed between the kernels, and by the tests.
- **MULTI ENV's timing against the notes.** Its command reaches the DSPs in the frame after the note, as the
  notes' own trigs do; which of the two the unit sends first within a frame was not traced.
- **POLY across the two DSPs** was run with the six voices on the tracks from the start. Turning POLY on or off
  while it sounds is a machine change on five tracks (above).
- **Which channels move the stick** is read from the OS (the bend's and the controllers' handlers), not run; AUTO
  TRACK's channel moving the track shown is the plug-in's, as for notes.
- **A pattern change with the arpeggiators on.** The settings are taken as the unit's pattern select has them
  taken (at the next note into the list, the cycle silent meanwhile); run against the OS with one pattern only.
- **The arpeggiators' clock against the sequencer's steps** within a MIDI clock is as the unit's clock routine
  orders them (steps first); not run against it.
- **KIT > TRIG in POLY.** As the OS is written, a voice takes PORTAMENTO and the LEGATO trigs of the track whose
  place it plays on, not the poly track's. Built so; whether the unit copies the settings at POLY's switch was not
  traced.
- **One pattern for all six** is tested in the plug-in only (the parameters, a track's own moved, the lengths,
  older states); the clock routine itself was checked on one track.
- **A muted track's sequencer.** That its steps and locks are skipped is read from the OS (two early returns)
  and tested in the plug-in, not run against the OS. The song's own mutes are not built.
- **RINGMOD's EXT** takes the plug-in's input one sample late; the firmware's offset comes from buffer positions the
  emulator does not fill as the unit does.
- What Mono Track's README lists as not verified for a single track holds here too.

0.14.2 fixes a fault found with Mono Extra under the sanitizers: in POLY an arpeggiator's note above the last key
(127) wrote past a table; such a note is now dropped, as outside POLY.

0.14.3: an LFO's PAGE or MULT set to the value it has no longer makes the host read every parameter's text again (a drag
on them did at each move; in Mono Extra that stalled Bitwig's editor). Not opened in a host.

0.14.5: a step's chord plays the track's arpeggiator out of POLY too. The sequencer sent a step's chord notes only
in POLY; the unit sends them also to a track whose arpeggiator the pattern has on (its step routine 0x234062), so a
chord entered on a step is what the arpeggiator plays. Found with Mono Extra, whose MIDI out was compared with the
emulated unit's: the same notes in the same order. Not opened in a host.

0.15.0: SID 6581, DPRO WAVE, BBOX, DDRW and DENS and GND GND, the machines Mono Extra had and Mono Super lacked, with
their tables (above). A kit's track with one of them loads as that machine. Their cores are Mono Extra's, where each
was compared alone with the firmware; here the tracks were (the table below). The editor's list has 22 machines, each
with an icon. Not opened in a host.

0.15.1: four fixes Mono Extra had, each found there against the emulated unit. While a key from outside is held on a
track, its sequencer sends none of its steps' notes and trigs (the unit's clock routine). A pattern's dump carries the
count of its lock slots (+0x556), which the unit's own lock routines count by: without it a pattern sent to a unit could
lose locks at its next edit there. An arpeggiator's OJMP goes to 15 (it has four bits; a dump's value above 7 was cut).
A page filled from a lower one as a pattern grows takes the track's swing and slide steps with it. The pattern dumps
were compared with the main OS again (900 patterns, 0 differ). The page fill got its own test in 0.18.1.
Not opened in a host.

0.16.0: the editor has everything. Under the pads, the six tracks' band: each track's machine, MUTE, outputs,
input and level meter, a click bringing its editor, and the unit's ROUTING, PATTERNS, POLY and AUTO CH. Five new
windows: JOY, ARP, TRANSPOSE, TRIG and MULTI TRIG. KIT with the memory's menu, the pattern's SWING beside the lanes.
The TRIGS button no longer lies over SCALE's name (a test counts such overlaps now). The editor is 552 points tall
at its design size (432 before): a window saved at a width keeps the width. Checked off screen by the tests, and
the six tracks' sound against the firmware again (the meters read the mix, they change nothing); not opened in a
host: the look in Bitwig, the meters' cost while drawing and real key presses are untried.

0.17.0: ARP's window has the arpeggiator's rhythm and offset track, the last of the unit's settings that had no
place on the editor: steps switched by their cells, offsets drawn in a lane. The machines' list can be used in one
press: held, dragged to a machine and let go. Tested off screen (the steps through the pattern's dump, the undo
steps, the list's press); how the arpeggiator plays an offset was checked against the OS before (0.11.0), not again;
not opened in a host.

0.17.1: the other lists work by one press too, as the machines' does: the boxes' lists and the LFOs' TRIG and WAVE.
Tested off screen; not opened in a host.

In 0.17.2, arrow edits set the pitch for new trigs. Offscreen editor tests cover repeated edits, several held
steps, switching tracks and playing a new MIDI note. This change has not been tested in Bitwig or compared
with the hardware's editor.

Versions 0.18.0 and 0.18.1 offered KEEP PARAMS in the machine list. In 0.18.2, RESET SYN replaces it.

In 0.18.1, extending a linked pattern fills new pages on all six tracks. Offscreen tests cover the page buttons,
LEN drags, existing trigs and locks, swing, slide, undo grouping and PER TRACK. A separate comparison with
Mono Extra 0.20.3 covered all 23,814 combinations of starting length, ending length and selected track twice,
once with random swing steps and once with edits to the first bar of the default swing pattern. The six tracks
matched byte for byte in every case. The audio comparison with the firmware found no differences in 240,000
blocks. The editor change has not been tested in Bitwig or against the hardware.

In 0.18.2, both machine choices follow Mono Extra 0.20.4. All 5,808 comparisons matched across 22 starting
machines, 22 destinations, six tracks and both choices. These checks compared kit bytes, page values, sounding
locks and input routing. In 29 assignment cases the kit from LEVEL onward also matched saved results from
emulated OS 1.32B. Offscreen editor tests captured the plug-in state during the host's undo callback, replayed
undo and redo and compared the full saved state byte for byte. They also checked reselecting a machine, two
picks before a host flush, imported LFO values, the mouse and both Enter keys. A separate run checked all 798
parameters after each of 44 changes with a note held in a host without CLAP undo. The firmware audio check
matched for 240,000 blocks with fixed machines. The live transition limits above still apply. The new editor
and undo behavior have not been tested in Bitwig.

In 0.18.3, offscreen editor tests checked all four SCALE pages across all six tracks, including track changes
through ARP and the host's EDIT TRACK parameter. They checked that the first pad on page 2 edits step 17,
that a partial page stays visible and that visiting a shorter track preserves the page choice. Page navigation
left the saved state and undo history unchanged. The firmware audio comparison matched for 240,000 blocks
with fixed machines. The editor change has not been tested in Bitwig.

In 0.18.5, offscreen AppKit tests checked the Space latch with all 696 groups of one, two or three trig keys.
They checked all four arrows after release and verified that the next Space press and release reached the host
with those pads still selected. The firmware audio comparison matched for 240,000 blocks with fixed machines.
The keyboard tests used simulated events. Physical keyboard rollover and Bitwig's transport remain untested
with this shortcut.

In 0.19.0, offscreen AppKit tests checked the LFO captions, three badges on one dial, hover in both
directions, pin previews, held and latched trigs, playing locks and an LFO moving another's DEST.
The firmware audio comparison matched for 240,000 blocks with fixed machines and a separate
12,000-block POLY run. The new display has not been tested in Bitwig.

In 0.20.0 an offscreen AppKit test checked all three colored dots in successive frames
with a playing BASE lock, CLAP parameter modulation and three LFOs. It also checked both
limits and the return to the kit value. Core tests cover clipping between additions,
cancellation, gates and one LFO changing another's speed. The firmware comparison matched
for 240,000 blocks with fixed machines and two more runs of 12,000 blocks, one in POLY.
The host events came from the test harness. The new arcs have not been tested in Bitwig.

In 0.21.0 the offscreen AppKit test moved each of the six LV sliders and checked the track number
on the host's LEVEL gesture, the main TRK LV slider, and the unchanged AMP VOL and other levels.
It also checked fine adjustments, typed dB values, reset, host modulation, trackpad momentum between
strips, mixing with ARP open and closing mid-drag. The firmware comparison matched for 240,000 blocks
with fixed machines and two 12,000-block runs, one in POLY. The sliders have not been tried in Bitwig.

0.21.1 applies host modulation of TRK LV, including the LV sliders, in the next 48-sample frame.
Earlier it went through the unit's knob smoothing and took about 30 ms. The stored level still
moves at the unit's knob speed. Every other modulatable parameter already worked this way.
clap_test checks that a -127 offset silences the track and that 0 restores it; 0.21.0 fails it.
It has not been tried in Bitwig.

0.22.0 paints the lanes over the pads as FL Studio's step sequencer does, in both lane sets: a drag paints or
clears every cell it crosses on its lane, a right drag clears, and each press is one undo step. The offscreen
AppKit test drags on AMP, FILT and LFO and on the slide and swing tracks: a fast drag that skips cells, drags past
both ends and across the gap between the two halves, a pointer wandering over the other lanes, a right drag from
an empty cell, ctrl, the missing third lane and the undo count. Nine planted bugs each failed it. The events came
from the test, not from a mouse, and the lanes have not been tried in Bitwig. Only the editor changed, so the
firmware comparison was not run again.

0.23.0 adds the unit's copy and clear between tracks: SUPER COPY's TRACK, MELODY and MACHINE from a right-click on
a track's cell, CLR (CLEAR PATTERN) in the pattern grid and Clear Kit… in KIT's menu. The rules are Mono Extra's,
whose copy, paste and clear were compared there with emulated OS 1.32B's memory; Super's port of them was not
compared with the unit itself. The offscreen AppKit test pastes and clears each of the three between tracks and
reads the result back from the pattern's dump, the parameters and the locks, with CLR at ALL TRACKS and PER TRACK,
Clear Kit, and the undo steps. Five planted bugs each failed it. The menu was opened by the test, not a mouse, and
none of this has been tried in Bitwig. Neither the DSP nor the main CPU's model changed.

0.24.0 takes the user's DigiPRO waveforms, as Mono Extra does: from a `.syx` file or over MIDI, named on DDRW's and
DENS's wave knobs, played, saved with the project, sent back on request and from the menu, erased. The dump's code is
Mono Extra's; Super's copy was compared again with the OS's receiver and sender (1,600 dumps, 0 differ; a planted
checksum bug: 35 of 40 differ). `tests/super_test.c` sends a waveform over MIDI and checks its name, its sound against
the factory's, the answer to a request, a damaged dump refused, the state (version 14 with it, 13 without, the waveform
carried to another instance and played there) and a cut state refused; the offscreen AppKit test imports a file, reads
the knob, both menus' items, the export and the erase with their undo steps. Six planted bugs each failed one test or
both. No real user waveform or C6 file was at hand, and nothing of it has been tried in Bitwig. The DSP did not change.

0.25.0 added INTL to all three LFO tabs. In 0.25.1 the gated waveform scrolls in place of
the dot. The gate and countdown used for the display matched emulated OS 1.32B across 50,000
control frames. Offscreen AppKit tests check the moving cuts, dense pulses, stopped and fast
waves, the 4 Hz transition, host modulation and separate HOLD traces in POLY.

0.25.3 keeps the HALF marker correction from 0.25.2 and restores the original ramp outline.
The offscreen test checks the outline, both endpoints, a fast ramp and the return to zero
in ONE. The LFO model matched emulated OS 1.32B across
6,144 control frames with INTL off and on. Audio matched all 25,344,000 output words in
264,000 blocks, including 12,000 in POLY. The drawing was checked offscreen only.

0.26.0 adds [precise values](#precise-values) on the newer machines, the track strips and setup controls.
The readout tests measure the oscillator phases, sync and retrigger
counters, vowel filter coefficients, sample offsets, fade steps, detuning
and envelope gains in the native cores. The CLAP tests check formatting,
typed values and changes to related parameters. The editor tests check
all 21 machines with SYN controls. GND GND has none. The audio comparison
with emulated OS 1.32B matched all 25,344,000 output words in 264,000
blocks. The displays were checked offscreen in AppKit. These units are
calculated by the plug-in. They have not been measured on a physical unit.

0.31.0 preserves shared machine memory and continues the right filter during mono playback.
Projects with machine changes can sound different. Controls, automation IDs and the project
format are unchanged. In Normal, 33,252 live changes in six CLAP runs matched emulated
OS 1.32B. Both runs at 270 blocks per machine and one randomized run exposed
[remaining differences](#accuracy). The standard
six-track comparison including POLY matched all 25,344,000 words¹. I have not tried this
build in Bitwig or on a physical Monomachine.

0.30.2 fixes the two known [track delay differences](#accuracy) in Normal mode.
As on the emulated DSP, a sudden tempo drop with a long delay can produce
sustained loud noise even with the send closed.
The standard six-track comparison, including POLY, matched all 25,344,000 output
words in 264,000 blocks against emulated OS 1.32B¹. The Extended Ranges delay
matched 0.30.1 byte for byte over 100,000 blocks. Controls, automation and saved
projects are unchanged. I have not tried this build in Bitwig or on a physical
Monomachine.

0.30.1 adds regression tests for the KIT menu and the six stereo track meters.
The tests drive the editor offscreen, answer its kit prompts and compare the drawn
bars with the plug-in's audio output. There are no changes to controls, DSP,
automation or saved projects. In Normal, all 25,344,000 output words in 264,000
blocks matched the emulated DSPs, including 12,000 blocks in POLY. I have not
tried this build in Bitwig or compared it with a physical Monomachine.

0.30.0 adds older pattern import and bulk SysEx export. The conversion matched
emulated OS 1.32B on 96,000 generated patterns across versions 2–5. For version 3,
the comparison initialized unused chord scratch space to empty. On hardware those
unused bytes can depend on previous contents. The emulated OS received and sent
back both test files byte for byte, one with all 256 dumps and one with five
patterns and three kits. Offscreen AppKit tests used the real menu commands and
range controls with a stand-in for the system save panel. A full export matched
after import, project recall and re-export. In Normal, 25,344,000 output words
in 264,000 blocks matched the emulated DSPs, including POLY. The DSP, parameter
IDs and project format are unchanged. I have not tried this version in Bitwig
or transferred the files to a physical Monomachine.

0.29.4 adds the shared POLY row and six voice displays. Offscreen AppKit tests
send notes through the plug-in, check voice assignment, stealing, release, transpose
and stereo meters, and exercise the shared controls and track switches. I checked
50%, 100%, 150% and 200% with precise values shown and hidden. With POLY off,
the idle track band matched 0.29.3 pixel for pixel at all eight settings. The DSP,
voice allocator, parameters and state format are unchanged. In Normal, 25,344,000
output words in 264,000 blocks matched emulated OS 1.32B, including 12,000 blocks
in POLY. I have not tried this build in Bitwig.

0.29.3 adds the ARP playhead, scrolling and typed offsets. Offscreen AppKit tests
drive the arpeggiator through rests, a short loop and all 64 steps, including page
and track changes. They check the drawn marker, SID, a held key with the transport
stopped, simulated wheel and trackpad gestures, undo and state recall during edits.
I checked the editor at 50%, 100%, 150% and 200% with precise values shown and hidden.
The DSP and state format are unchanged. In Normal, all 25,344,000 output words
in 264,000 blocks matched emulated OS 1.32B, including POLY. I have not tried this
build in Bitwig or tested the gestures on a physical trackpad.

0.29.2 separates the number from the rest of the button for double-clicks.
I checked entry and reset on SWING and all six track TRANSPOSE buttons at
50%, 100%, 150% and 200% with precise values shown and hidden. Offscreen AppKit
tests compare regular drags, Shift drags and scrolling on PAGE, DEST and ADD in
JOY, VEL and KEY. They also check ARP's short dial ranges. The DSP and state
format are unchanged. In Normal, all 25,344,000 output words in 264,000 blocks
matched emulated OS 1.32B, including POLY. I have not tried this build in Bitwig.

0.29.1 adds text entry for setup dials and numeric boxes. Offscreen AppKit tests
cover both readout lines, typed units, invalid input, cancel, reset, held steps,
state recall and gestures on the Normal and Extended automation lanes. I checked
entry at 50%, 100%, 150% and 200% with precise values shown and hidden.
The DSP and state format are unchanged. In Normal, all 25,344,000 output words
in 264,000 blocks matched emulated OS 1.32B, including POLY. I have not tried
this build in Bitwig.

0.29.0 stores [both ranges](#extended-ranges-experimental). The CLAP tests
send automation and modulation to the inactive mode and compare the audio
sample for sample with a control instance. They also cover preset and project
recall, older projects, malformed states and all 1,596 parameter IDs.
Offscreen AppKit tests check gestures, undo, initial conversion and different
locks at the same step. A separate preset test filled all 5,505,024 lock
positions across both modes and restored them with each mode selected.
A playback test switched 35 times and checked held locks, modulation and
remote pages. At 44.1, 48 and 96 kHz, the 66 chorus-only state renders
matched 0.28.1 byte for byte. In Normal, all 25,344,000 output words in
264,000 blocks matched emulated OS 1.32B, including POLY. The experimental
ranges have no hardware reference. I have not tried this version in Bitwig.

0.28.1 matched values when switching [Extended Ranges](#extended-ranges-experimental).
Offscreen AppKit tests cover the six tracks, a sounding lock, an inactive
pattern, timing, nearest endpoints and state recall. In a separate playback
test at 44.1, 48 and 96 kHz, six switches at each of six feedback settings
held the coefficient within one 24-bit unit. Stereo impulse tests check the
first tap and the polarity of two repeats. With low-level noise, minimum DEL,
zero DEP and fully wet MIX, +99% feedback measured about 46 dB louder than
in 0.28.0, within 0.7 dB of −99% on each channel at those rates. The effect
depends on the input and settings. The 66 chorus-only version 15 renders
matched 0.28.0 byte for byte. With the switch off, all 25,344,000 output
words matched emulated OS 1.32B across 264,000 blocks, including POLY.
The extended sound has no hardware reference. I have not tried this build
in Bitwig.

0.28.0 expands the same [Extended Ranges switch](#extended-ranges-experimental).
With it off, all 25,344,000 output words matched emulated OS 1.32B across
264,000 blocks, including POLY. The experimental mode has no hardware
reference. Its core tests exercise all 22 machines at extreme settings and
switch back during playback. They measure three delay taps, the longest
delay at 30, 120 and 300 BPM, frozen reverb lines and the final BBOX start
position on all 24 drums. A separate timing check covered 672 swing schedules
at six speeds. At 44.1, 48 and 96 kHz, locks, LFOs, host modulation and
automation each drove DFB and chorus FB through zero. At those same rates,
loading chorus-only version 15 states for all 22 machine choices gave
byte-identical audio in 0.27.0 and 0.28.0 across 66 renders, including
the silent GND machine. CLAP and offscreen editor tests cover typed values,
version 16, filter tracking, slow playback, bend presets and edits on
the fourth page of the arpeggiator. These tests do not establish the sound
quality of every combination. I have not tried this version in Bitwig.

0.27.0 adds [Extended Ranges](#extended-ranges-experimental). With the switch off,
all 25,344,000 output words matched emulated OS 1.32B across 264,000 blocks.
Bipolar chorus feedback goes beyond the hardware. Its tests check the coefficient
at 1,271 positions and the polarity and level of stereo impulse repeats at seven
settings, including silence after the first wet tap at zero. In a separate
instrumented run at 44.1, 48 and 96 kHz, locks, LFOs, host parameter values and
host modulation each drove the feedback through zero. CLAP tests check audio,
typing, defaults, state with and without user waves, and isolation between
instances. Offscreen AppKit tests check the menu, undo, redo and double-click
defaults. The checks did not include a live Bitwig session.

0.14.4: the arpeggiator in POLY. A key went past it there and sounded as one held note; the note handler's POLY branches
are the OS's now: an arpeggiator takes the keys and the sequencer's notes first, and the poly track's own plays into the
voice allocator. A note sent on by AUTO TRACK or MULTI TRIG reaches the allocator whatever its track, as on the unit.
Checked against the OS's handler in POLY on each of the six tracks (90,000 events, what goes to the allocator and the
arpeggiators' whole state: 0 differ) and outside POLY (45,000 events, 0 differ). Not opened in a host. Not ported from
Mono Extra 0.10.1: the unit's rule that a track's sequencer is silent while a key is held on it.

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

- `tests/test_core.c` needs no firmware: tables (VO-6's too) and every machine's track against hashes taken from the firmware,
  the values' formulas measured on the machines, and MULTI ENV, the note handler and KIT > TRIG against hashes of
  their own, taken when they matched the firmware and the main OS; a kit's SysEx dump against the hash of the
  message the unit's own sender makes of the same memory, and a cleared pattern's against the unit's dump of a
  pattern it cleared. It also checks the conversion of 256 generated older patterns against the OS's result.
  Four bus hashes cover every pair of machines in isolation and in continuous playback, with and
  without a note at the switch. A separate test checks how one track reads another's effect memory.
- `tests/super_test.c` loads Mono Super from the bundle: its parameters, which track a note's channel and a
  parameter reach, the outputs, NEIBOR, the input, MACHINE and what an assign resets, MULTI TRIG's two modes,
  MULTI ENV, TRIG POS and its chain, a key let go under another, the LEGATO trigs, PORTAMENTO in both settings,
  one pattern for all six and PER TRACK, TRANSPOSE (the track's, the pattern's, FIX, MAJ, MIN, a change under a
  held key, each pattern its own, POLY), the joystick (the bend's range both ways, the controllers, a row aimed
  elsewhere, the channels), swing (a swung step's place at 80%, the next step's, 50%), slide (VOL rising between two locks, through a
  step that does not lock it, to the same end), the arpeggiators (KEY with UP, RNGE, the stop, SID, the trig
  switches, the rate, each pattern its own, a rhythm track from a state), the mutes (the envelope's release, MULTI TRIG, a muted track's
  pattern), POLY, a machine change while it sounds, its state (the older versions' too: 0.1.0's loads with MULTI
  TRIG off, as it played, 0.3.0's with PORTAMENTO ALWAYS and the LEGATO trigs on, 0.4.0's with no track muted,
  0.5.0's with each track's patterns its own, 0.6.0's with no transpose, 0.7.1's with the controllers moving
  nothing, 0.8.0's with no swing, 0.9.0's, 0.10.0's with no arpeggiator, 0.11.1's with no kit in the memory), the
  kit memory and SysEx (a kit in and out byte for byte, LOAD KIT into the parameters with the host told, a
  DigiPRO track empty and back out as it came, SAVE KIT writing only what moved, wrong checksums, lengths and
  versions refused, the memory in the state), a pattern's SysEx (a cleared pattern, one made by hand in and out
  byte for byte with its MIDI track's part, played with its lock, its settings in the parameters, its kit brought
  when it begins and not otherwise, conversions from versions 2–5, unsupported versions and bad checksums
  refused, the patterns' kits and images in the
  state, 0.12.0's state with none). It also measures impulse timing through both DSPs and 6xMONO, and checks
  notes and automation across control boundaries and resets at 44.1, 48 and 96 kHz with different host buffers.
- The "kit" part of `tests/gui_test.m` clicks KIT and selects the menu commands. It fills in the kit number
  field for Save Kit As, Load Kit and Clear Kit, checks slots 1 and 128, and undoes a clear. It exercises
  SysEx import, single kit and pattern export, and user waveform export and erase. It checks cancellation,
  undo history and editor refreshes without opening modal windows.
- The "meters" part plays notes on each track separately and on all six together at 44.1 kHz.
  It measures left and right peaks at output AB and checks the corresponding bars with precise values
  shown and hidden. It also checks silent tracks, peaks between refreshes, the 24 dB/s fall and the
  return to silence.
- The "bulk" part of `tests/gui_test.m` covers both menus, cancellation, ranges across banks, linked kits,
  empty slots, undo and a full file round trip through project state.
- `tests/gui_test.m`'s part "super" also takes the kit being played from the editor as a dump, changes it and gives
  it back: it is played, as undo steps, and the editor is made anew only after the call. The same with the pattern
  playing, which the editor then shows. The lanes as the slide and swing tracks (a cell, a drag and a right drag, the third
  lane, a name, what is drawn), the grid's CPY and PST with another track's trigs and the pattern's tracks, and a kit saved and
  loaded by number.
- `tests/clap_test.c` and `tests/gui_test.m` are Mono Track's: they check a single track and its editor. The
  bundle lists Mono Super alone; the tests reach the single tracks through a factory of their own
  (`works.reconstruction.monosuper.tracks`), which no host asks for.

## License

GPL-3.0-only. The CLAP headers in `vendor/clap` are under their own MIT
license. Elektron and Monomachine are trademarks of Elektron Music Machines;
this project is not affiliated with them.
