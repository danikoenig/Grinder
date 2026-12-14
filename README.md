# Grinder

**Manual (PDF):** [English](https://github.com/danikoenig/Grinder/releases/latest/download/Grinder-Manual-EN.pdf) | [Deutsch](https://github.com/danikoenig/grinder/releases/latest/download/Grinder-Manual-DE.pdf)

Free 16-step sequencer for macOS (Apple Silicon), VST3, CLAP and Audio Unit (MIDI FX, plus an instrument version with MIDI out for Ableton Live).
By Dani Koenig. The step sequencer of [The One](https://github.com/danikoenig/TheOne) as a stand-alone plugin: MIDI in, MIDI out.

![Grinder](docs/screenshot.png)

## How it works

Play a key. It becomes the root note of the sequence and the 16 steps play from there, in time with the DAW tempo.
Hold the key, or switch LATCH on to let it run (it stops when the DAW stops). Every new key you play changes the root, so you can play the sequence like a bassline.

## Features

- **16 steps**, each with **Pitch** (drag the bar, -24 to +24 semitones from the key you play), **Octave** (-2 to +2), **Slide**, **Accent** and **ON / MUTE / SKIP**
- **Slide** glides into the next step: the next note starts before the old one ends (legato overlap), so a mono synth with glide slides like a 303. The same pitch ties instead of retriggering
- **Order**: forward, reverse, ping-pong, random. Skipped steps are left out of the sequence, muted steps are rests
- **Length** 1 to 16, **Rate** 1/2 to 1/32T synced to the DAW tempo, **Gate** up to legato, **Swing**
- **Quantize**: the first step waits for the DAW grid. Off = starts the moment you press the key
- **Random**: a chance (and Pitch / Oct / Acc switches) that lets steps borrow another step's pitch, jump one or two octaves or flip the accent while they play, plus random velocity
- **Velocity** and **Accent velocity**, MIDI out channel 1 to 16
- **MIDI drag-out**: drag SEQ onto a track and the sequence becomes a MIDI file (1, 2, 4 or 8 bars), e.g. to let a second synth play the same
- **Call & Response**: Grinder reads your sequence and writes an answer in the same scale. MIRROR (upside down), REVERSE, ANSWER (a fifth away, resolving to the root) or VARY, with a TENSION knob and NEW for another variant. Drag CALL (call, then rest) onto synth 1 and RESPONSE (rest, then answer) onto synth 2: they take turns. LIVE plays both in turns from one Grinder
- **LINK**: a second Grinder on the track of synth 2 with LINK on plays only the response, the first one only the call. No MIDI routing, works in any DAW
- **ACC CC**: accent steps can also send a controller (e.g. CC 74 for a 303-style filter accent). Default velocity is 70, accent 127
- **Thru**: also send the keys you play. SEQ ON off makes the plugin transparent
- **RANDOM** rolls a new pattern, **INIT** resets everything, **STOP** silences the sequence (also with LATCH on)
- Runs on the DAW tempo and position (loops and jumps stay in time). Without a running DAW it uses the Tempo knob
- **Resizable window**: drag the bottom right corner (60 % to 200 %), opens at 100 %
- Everything is saved with the project and can be automated

## Use

- **Bitwig**: put Grinder on an instrument track before the instrument.
- **Logic Pro**: MIDI FX slot > Audio Units > Dani Koenig > Grinder.
- **Ableton Live**: use **Grinder Instrument** (instrument with MIDI output, installed together with Grinder):
  1. MIDI track 1: load *Grinder Instrument*. Play keys on this track or put a clip with notes on it.
  2. MIDI track 2 with your synth: *MIDI From* = track 1, below that choose *Grinder Instrument*. Set *Monitor* to *In*.

## Install

Download the latest release: [Releases](https://github.com/danikoenig/Grinder/releases).
`Grinder-Installer.pkg` installs VST3, AU and CLAP. See [INSTALL.txt](INSTALL.txt).

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build --config Release --target Grinder_VST3 Grinder_AU GrinderInst_VST3 GrinderInst_AU
```

JUCE 8.0.4 is downloaded automatically. GitHub Actions builds every push on `main`; a tag `v*` or a commit message with `[release]` creates a release.

Tests:

```
# sequencer core (no JUCE): timing, orders, slide, latch, swing, transport jumps, block-size independence
g++ -std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined -I Source tests/CoreTest.cpp -o coretest && ./coretest

# plugin: MIDI in/out, panic, state, GUI snapshot as PNG
cmake -B build-snap -DGRINDER_TEST_SRC=tests/GuiSnapshot.cpp -DGRINDER_NO_CLAP=ON
cmake --build build-snap --target GrinderTest GrinderInstTest && ./build-snap/GrinderTest snapshot.png
```
