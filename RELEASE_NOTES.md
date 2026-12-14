Free 16-step sequencer for macOS (Apple Silicon), VST3, CLAP and Audio Unit (MIDI FX). By Dani Koenig.

### New in v1.3.0
- **LINK**: put a second Grinder on the track of synth 2 and switch LINK on. It plays only the response, the first Grinder then plays only the call. No MIDI routing, works in any DAW. Sequence, mode and tension come from the first Grinder; velocity, accent and channel stay per Grinder. Both stay in sync on the bar
- The RESP channel menu is gone: LIVE now plays call and response on the same channel (one synth), LINK is the way to two synths
- **Stronger accent**: default velocity is now 70 (accent 127), so ACC steps clearly stand out
- **ACC CC**: accent steps can also send a controller (127 on accent, 0 otherwise), e.g. CC 74 for a 303-style filter accent on synths that ignore velocity. Also in the exported MIDI files

### New in v1.2.0
- **MIDI drag-out**: drag the SEQ field onto a track or into the arrangement and the sequence becomes a MIDI file (1, 2, 4 or 8 bars), e.g. to let a second synth play the same
- **Call & Response**: Grinder reads your sequence (the call) and writes an answer (the response) in the same scale
  - MIRROR (melody upside down), REVERSE (backwards), ANSWER (same rhythm a fifth away, resolving to the root) or VARY (second half varied)
  - TENSION: low = close to the call, high = more changes and tension notes. NEW rolls another variant
  - Drag CALL (call, then a rest) onto synth 1 and RESPONSE (a rest, then the answer) onto synth 2 at the same bar: they take turns
  - LIVE: Grinder plays call and response in turns, switching on the bar; the response goes out on its own MIDI channel (RESP)
- Window is a bit taller (1200 x 750) for the new CALL & RESPONSE row

### New in v1.1.2
- Manuals (EN and DE) updated: new screenshot with the orange frame

### New in v1.1.1
- **Frame**: the window now has the same 4 px orange frame as Gain, Dub Delay and Remember, so all plugins share one look

### New in v1.1.0
- **Stops with the DAW**: when you stop playback in the DAW, the sequence stops too, also with LATCH on (it no longer keeps running)
- **Two octaves**: each step now shifts -2 to +2 octaves. Click the OCT button to step through 0, +1, +2, -2, -1 (right-click goes back)
- **Random** uses the wider range: the RANDOM button rolls up to +-2 octaves, and the OCT switch jumps one or two octaves
- Manuals updated

### New in v1.0.1
- **Manuals**: new PDF manuals in English and German, attached to this release (also linked on the download page)
- Manual covers quick start, every control, recipes and install

**Download `Grinder-Installer.pkg`** and double-click it. Full guide: see INSTALL.txt in the ZIP or in the repository.

### New in v1.0.0
- The step sequencer of The One as its own plugin: every key you play is the root of a 16-step sequence
- Pitch, octave, slide, accent and ON / MUTE / SKIP per step; order FWD / REV / PING / RND; random switches
- Rate, gate, swing, length, quantized start, velocity, MIDI out channel, LATCH, THRU
- **Grinder** (MIDI FX) and **Grinder Instrument** (instrument with MIDI out for Ableton Live)
