CONTENT = {
"title": "GRINDER", "file": "Grinder", "repo": "Grinder",
"accent": "#f7d154", "accent2": "#ff8a3d",
"en": {
 "subtitle": "16-step sequencer",
 "kind": "MIDI effect for macOS (Apple Silicon)  \xb7  VST3, Audio Unit and CLAP",
 "by": "by Dani Koenig",
 "intro": ("Grinder is the step sequencer of The One as its own plugin. Play a key: it becomes the root note of a 16-step sequence "
           "that runs in time with your DAW. Every step has its own pitch, octave, slide and accent, and can be on, muted or skipped. "
           "Grinder makes no sound itself: MIDI goes in, MIDI comes out and plays your synth."),
 "note": "Think of a 303 on a mono synth with glide: slides, accents and a bassline you change while it plays.",
 "blocks": [("Two versions", [
   ("Grinder", "MIDI effect. For Bitwig, Logic Pro (MIDI FX), Reaper, Cubase and other DAWs that accept MIDI effects."),
   ("Grinder Instrument", "Instrument with MIDI output, for Ableton Live. Makes no sound, it only sends MIDI to other tracks."),
 ])],
 "quick_title": "Quick start",
 "quick": [
   ("Bitwig, Reaper", "Put <b>Grinder</b> on an instrument track before the synth. Play a key and the sequence runs from that key."),
   ("Logic Pro", "Instrument track: MIDI FX slot &gt; Audio Units &gt; Dani Koenig &gt; Grinder."),
   ("Ableton Live", "1. MIDI track 1: load <b>Grinder Instrument</b>.<br/>"
                    "2. MIDI track 2 with your synth: <i>MIDI From</i> = track 1, below that <i>Grinder Instrument</i>. Monitor = <i>In</i>.<br/>"
                    "3. Play a key on track 1 (or put a clip with notes on it). The sequence plays on your synth."),
 ],
 "first": ("First patch: load Grinder before a bass synth and play a low key. Drag a few bars up and down, switch SLIDE and ACC on for some steps, "
           "turn LATCH on and play with the sound. Press <b>RANDOM</b> for a new pattern."),
 "sections": [
  ("#e0a800", "PLAY", [
    ("SEQ ON", "Sequencer on. Off: the plugin passes your notes straight through."),
    ("LATCH", "The sequence keeps running after you let go of the key. A new key changes the root. It still stops when you stop the DAW."),
    ("QUANTIZE", "Quantize start: the first step waits for the next grid line of the DAW. Off: it starts the moment you press the key."),
    ("THRU", "Also sends the notes you play, next to the sequence."),
    ("ROOT / NOW", "ROOT shows the key you hold. NOW shows the note that sounds."),
    ("RANDOM", "Rolls a new pattern (pitches, octaves, slides, accents, rests). Everything else stays."),
    ("INIT", "Sets every control and step back to its default."),
    ("STOP", "Silences the sequence, also when LATCH is on. Play a key to start again."),
  ]),
  ("#1fb3c8", "TIMING", [
    ("RATE", "Drop-down. Step length, synced to the DAW tempo: 1/2, 1/4, 1/8, 1/8T, 1/16 (default), 1/16T, 1/32, 1/32T."),
    ("ORDER", "FWD (forward), REV (reverse), PING (ping-pong) or RND (random). Skipped steps are left out."),
    ("LENGTH", "Number of steps in the loop, 1 to 16."),
    ("GATE", "Note length in % of the step. Fully right = legato."),
    ("SWING", "Delays every second step. 50 % = straight, 67 % = triplet feel."),
    ("TEMPO", "Only used when the DAW gives no tempo (e.g. standalone tests)."),
  ]),
  ("#ff4d5e", "RANDOM", [
    ("CHANCE", "How often the random switches change a step while it plays."),
    ("PITCH", "Switch: sometimes plays the pitch of another step."),
    ("OCT", "Switch: sometimes jumps one or two octaves up or down."),
    ("ACC", "Switch: sometimes flips the accent of a step."),
    ("VEL RND", "Random velocity variation per note, so it sounds less mechanical."),
  ]),
  ("#7f8bd0", "OUTPUT", [
    ("MIDI CH", "MIDI channel of the notes that come out (CH 1 to CH 16)."),
    ("VELOCITY", "Velocity of normal steps (1 to 127, default 70)."),
    ("ACCENT", "Velocity of steps with ACC (default 127). The gap to VELOCITY is what you hear as accent."),
    ("ACC CC", "Accent steps also send this controller: 127 on accent, 0 otherwise. Map it to the filter in your synth for a 303-style accent, also on synths that ignore velocity. CC 74 = cutoff on most synths. OFF = velocity only."),
  ]),
  ("#b388ff", "CALL & RESPONSE", [
    ("Idea", "Grinder reads your sequence (the call) and writes an answer (the response). Call and response take turns, each on its own synth. All new notes stay in the scale of your sequence."),
    ("BARS", "How long the call plays before the response answers: 1, 2, 4 or 8 bars. Also the length of the SEQ file."),
    ("MODE", "MIRROR = melody upside down. REVERSE = backwards. ANSWER = same rhythm a fifth away, the last note resolves to the root (or ends open on the fifth if the call already ends on the root). VARY = first half stays, second half is varied."),
    ("TENSION", "Low = close to the call. High = more changed notes, some rests and tension notes."),
    ("NEW", "Rolls a different response with the same mode and tension."),
    ("LIVE", "One Grinder plays call and response in turns, switching exactly on the bar (one synth plays both)."),
    ("LINK", "For two synths: put a second Grinder on the track of synth 2 and switch LINK on. It plays only the response, the first Grinder then plays only the call. No routing needed. Sequence, mode and tension are set in the first Grinder; VELOCITY, ACCENT, ACC CC and the channel stay per Grinder. With more than one Grinder, click the status line to choose which one to answer."),
    ("SEQ / CALL / RESPONSE", "Drag a field onto a track or into the arrangement: it becomes a MIDI file. SEQ = the sequence. CALL = sequence, then a rest. RESPONSE = rest, then the answer. Put CALL on synth 1 and RESPONSE on synth 2 at the same bar: they take turns."),
    ("Root", "The files use the last key you played (shown as \"based on\"). The RND switches only act live, the files contain the written pattern."),
  ]),
  ("#ff7a2f", "STEPS", [
    ("Bar", "Pitch of the step in semitones from the key you play, -24 to +24. Drag the bar."),
    ("OCT", "Shifts the step by up to two octaves (-2 to +2). Click steps through 0, +1, +2, -2, -1, right-click goes back."),
    ("SLIDE", "Glides into the next step without a new attack (legato overlap)."),
    ("ACC", "Plays the step with the accent velocity."),
    ("ON / MUTE / SKIP", "Button at the bottom of each step. ON plays the step. MUTE is a rest. SKIP leaves the step out of the sequence."),
  ]),
 ],
 "recipes": [
   ("Acid bassline", "Rate 1/16, Gate 50 %, Order FWD. Set a few steps to +12 or +7, SLIDE on two or three steps, ACC on the offbeats. Synth in mono with glide."),
   ("Evolving line", "Turn LATCH on, Chance 30 %, switch PITCH and ACC on. The pattern changes slowly while it plays."),
   ("Short loop", "Length 5 or 7 against a 4/4 beat: the phrase shifts against the drums."),
   ("Swing it", "Swing 60 % to 67 % and Gate 40 % for a loose, bouncy groove."),
   ("Call and response", "Write a call, MODE ANSWER, Tension 30 %, BARS 2. Second Grinder on synth 2 with LINK on. NEW until you like the answer, then drag CALL and RESPONSE into the arrangement."),
 ],
 "tips": [
   "Every key you play is the root: change the key and the whole sequence moves with it.",
   "Steps, order and all settings are saved with the project and can be automated.",
   "The sequence follows the DAW tempo and transport. Standalone, TEMPO sets the speed.",
   "With MIDI CH you choose which MIDI channel the sequence plays on, so several synths can listen to one Grinder.",
 ],
 "install": ("Download <b>Grinder-Installer.pkg</b> from github.com/danikoenig/Grinder/releases and double-click it. "
             "The installer puts Grinder and Grinder Instrument into the VST3, Components and CLAP folders. "
             "Restart the DAW and rescan the plugins. To remove everything, use Grinder-Uninstaller.pkg. "
             "Requirements: Apple Silicon Mac (M1 or newer), macOS 11 or newer."),
},
"de": {
 "subtitle": "16-Step-Sequencer",
 "kind": "MIDI-Effekt für macOS (Apple Silicon)  \xb7  VST3, Audio Unit und CLAP",
 "by": "von Dani Koenig",
 "intro": ("Grinder ist der Step-Sequencer aus The One als eigenes Plugin. Spiel eine Taste: Sie wird zum Grundton einer 16-Step-Sequenz, "
           "die im Takt deiner DAW läuft. Jeder Step hat eigene Tonhöhe, Oktave, Slide und Akzent und kann an, stumm oder übersprungen sein. "
           "Grinder macht selbst keinen Ton: MIDI rein, MIDI raus, und dein Synth spielt."),
 "note": "Denk an eine 303 auf einem Mono-Synth mit Glide: Slides, Akzente und eine Bassline, die du beim Spielen veränderst.",
 "blocks": [("Zwei Versionen", [
   ("Grinder", "MIDI-Effekt. Für Bitwig, Logic Pro (MIDI-FX), Reaper, Cubase und andere DAWs mit MIDI-Effekten."),
   ("Grinder Instrument", "Instrument mit MIDI-Ausgang, für Ableton Live. Macht keinen Ton, schickt nur MIDI an andere Spuren."),
 ])],
 "quick_title": "Schnellstart",
 "quick": [
   ("Bitwig, Reaper", "<b>Grinder</b> auf einer Instrumentenspur vor den Synth legen. Taste spielen, die Sequenz läuft ab dieser Taste."),
   ("Logic Pro", "Instrumentenspur: MIDI-FX-Slot &gt; Audio Units &gt; Dani Koenig &gt; Grinder."),
   ("Ableton Live", "1. MIDI-Spur 1: <b>Grinder Instrument</b> laden.<br/>"
                    "2. MIDI-Spur 2 mit deinem Synth: <i>MIDI From</i> = Spur 1, darunter <i>Grinder Instrument</i>. Monitor = <i>In</i>.<br/>"
                    "3. Auf Spur 1 eine Taste spielen (oder einen Clip mit Noten anlegen). Die Sequenz spielt auf deinem Synth."),
 ],
 "first": ("Erster Patch: Grinder vor einen Bass-Synth legen und eine tiefe Taste spielen. Ein paar Balken hoch und runter ziehen, bei einigen Steps SLIDE und ACC einschalten, "
           "LATCH an und mit dem Sound spielen. <b>RANDOM</b> würfelt ein neues Pattern."),
 "sections": [
  ("#e0a800", "PLAY", [
    ("SEQ ON", "Sequencer an. Aus: Das Plugin lässt deine Noten direkt durch."),
    ("LATCH", "Die Sequenz läuft weiter, wenn du die Taste loslässt. Eine neue Taste ändert den Grundton. Sie stoppt trotzdem, wenn du die DAW stoppst."),
    ("QUANTIZE", "Quantisierter Start: Der erste Step wartet auf die nächste Rasterlinie der DAW. Aus: Start im Moment des Tastendrucks."),
    ("THRU", "Sendet zusätzlich die Noten, die du spielst."),
    ("ROOT / NOW", "ROOT zeigt die gehaltene Taste. NOW zeigt die klingende Note."),
    ("RANDOM", "Würfelt ein neues Pattern (Tonhöhen, Oktaven, Slides, Akzente, Pausen). Alles andere bleibt."),
    ("INIT", "Setzt alle Regler und Steps auf die Grundstellung."),
    ("STOP", "Stoppt die Sequenz, auch bei LATCH. Eine Taste spielen startet sie wieder."),
  ]),
  ("#1fb3c8", "TIMING", [
    ("RATE", "Auswahlmenü. Steplänge, synchron zum DAW-Tempo: 1/2, 1/4, 1/8, 1/8T, 1/16 (Grundstellung), 1/16T, 1/32, 1/32T."),
    ("ORDER", "FWD (vorwärts), REV (rückwärts), PING (Ping-Pong) oder RND (zufällig). Übersprungene Steps fallen weg."),
    ("LENGTH", "Anzahl Steps im Loop, 1 bis 16."),
    ("GATE", "Notenlänge in % des Steps. Ganz rechts = legato."),
    ("SWING", "Verzögert jeden zweiten Step. 50 % = gerade, 67 % = Triolen-Gefühl."),
    ("TEMPO", "Wird nur benutzt, wenn die DAW kein Tempo liefert (z.B. Standalone-Tests)."),
  ]),
  ("#ff4d5e", "RANDOM", [
    ("CHANCE", "Wie oft die Zufallsschalter einen Step beim Abspielen verändern."),
    ("PITCH", "Schalter: spielt manchmal die Tonhöhe eines anderen Steps."),
    ("OCT", "Schalter: springt manchmal ein oder zwei Oktaven hoch oder runter."),
    ("ACC", "Schalter: dreht manchmal den Akzent eines Steps um."),
    ("VEL RND", "Zufällige Velocity-Schwankung pro Note, damit es weniger mechanisch klingt."),
  ]),
  ("#7f8bd0", "OUTPUT", [
    ("MIDI CH", "MIDI-Kanal der ausgehenden Noten (CH 1 bis CH 16)."),
    ("VELOCITY", "Velocity normaler Steps (1 bis 127, Grundstellung 70)."),
    ("ACCENT", "Velocity von Steps mit ACC (Grundstellung 127). Der Abstand zu VELOCITY ist das, was du als Accent hörst."),
    ("ACC CC", "Accent-Steps senden zusätzlich diesen Controller: 127 bei Accent, sonst 0. Im Synth auf das Filter legen für einen Accent wie bei der 303, auch bei Synths, die Velocity ignorieren. CC 74 = Cutoff bei den meisten Synths. OFF = nur Velocity."),
  ]),
  ("#b388ff", "CALL & RESPONSE", [
    ("Idee", "Grinder liest deine Sequenz (den Call) und schreibt eine Antwort (die Response). Call und Response wechseln sich ab, jede auf einem eigenen Synth. Alle neuen Töne bleiben in der Tonleiter deiner Sequenz."),
    ("BARS", "Wie lange der Call spielt, bevor die Antwort kommt: 1, 2, 4 oder 8 Takte. Auch die Länge des SEQ-Files."),
    ("MODE", "MIRROR = Melodie auf den Kopf gestellt. REVERSE = rückwärts. ANSWER = gleicher Rhythmus, eine Quinte versetzt, der letzte Ton löst auf den Grundton auf (oder endet offen auf der Quinte, wenn der Call schon auf dem Grundton endet). VARY = erste Hälfte bleibt, zweite Hälfte wird variiert."),
    ("TENSION", "Wenig = nahe am Call. Viel = mehr veränderte Töne, einige Pausen und Spannungstöne."),
    ("NEW", "Würfelt eine andere Antwort mit gleichem Modus und gleicher Tension."),
    ("LIVE", "Ein Grinder spielt Call und Response abwechselnd, der Wechsel kommt genau auf dem Takt (ein Synth spielt beides)."),
    ("LINK", "Für zwei Synths: ein zweites Grinder auf die Spur von Synth 2 setzen und LINK einschalten. Es spielt nur die Antwort, das erste Grinder dann nur noch den Call. Kein Routing nötig. Sequenz, Modus und Tension stellst du im ersten Grinder ein; VELOCITY, ACCENT, ACC CC und Kanal bleiben pro Grinder. Gibt es mehrere Grinder, wählst du mit einem Klick auf die Statuszeile, welchem geantwortet wird."),
    ("SEQ / CALL / RESPONSE", "Feld auf eine Spur oder ins Arrangement ziehen: Es wird ein MIDI-File. SEQ = die Sequenz. CALL = Sequenz, dann Pause. RESPONSE = Pause, dann die Antwort. CALL auf Synth 1 und RESPONSE auf Synth 2 an denselben Takt legen: Sie wechseln sich ab."),
    ("Grundton", "Die Files verwenden die zuletzt gespielte Taste (angezeigt als \"based on\"). Die RND-Schalter wirken nur live, die Files enthalten das geschriebene Pattern."),
  ]),
  ("#ff7a2f", "STEPS", [
    ("Balken", "Tonhöhe des Steps in Halbtönen ab der gespielten Taste, -24 bis +24. Balken ziehen."),
    ("OCT", "Verschiebt den Step um bis zu zwei Oktaven (-2 bis +2). Klick schaltet 0, +1, +2, -2, -1 durch, Rechtsklick geht zurück."),
    ("SLIDE", "Gleitet in den nächsten Step, ohne neuen Anschlag (Legato-Überlappung)."),
    ("ACC", "Spielt den Step mit der Akzent-Velocity."),
    ("ON / MUTE / SKIP", "Taste unten an jedem Step. ON spielt den Step. MUTE ist eine Pause. SKIP nimmt den Step aus der Sequenz."),
  ]),
 ],
 "recipes": [
   ("Acid-Bassline", "Rate 1/16, Gate 50 %, Order FWD. Ein paar Steps auf +12 oder +7, SLIDE bei zwei oder drei Steps, ACC auf den Offbeats. Synth mono mit Glide."),
   ("Sich entwickelnde Linie", "LATCH an, Chance 30 %, PITCH und ACC einschalten. Das Pattern verändert sich langsam, während es läuft."),
   ("Kurzer Loop", "Length 5 oder 7 gegen einen 4/4-Beat: Die Phrase verschiebt sich gegen die Drums."),
   ("Mit Swing", "Swing 60 % bis 67 % und Gate 40 % für einen lockeren, federnden Groove."),
   ("Call and Response", "Call schreiben, MODE ANSWER, Tension 30 %, BARS 2. Zweites Grinder auf Synth 2 mit LINK an. NEW drücken, bis dir die Antwort gefällt, dann CALL und RESPONSE ins Arrangement ziehen."),
 ],
 "tips": [
   "Jede gespielte Taste ist der Grundton: Wechselst du die Taste, wandert die ganze Sequenz mit.",
   "Steps, Reihenfolge und alle Einstellungen werden mit dem Projekt gespeichert und lassen sich automatisieren.",
   "Die Sequenz folgt Tempo und Transport der DAW. Im Standalone bestimmt TEMPO die Geschwindigkeit.",
   "Mit MIDI CH wählst du den MIDI-Kanal der Sequenz, so können mehrere Synths auf einen Grinder hören.",
 ],
 "install": ("Lade <b>Grinder-Installer.pkg</b> von github.com/danikoenig/Grinder/releases und doppelklicke es. "
             "Der Installer legt Grinder und Grinder Instrument in die Ordner VST3, Components und CLAP. "
             "DAW neu starten und Plugins neu scannen. Entfernen: Grinder-Uninstaller.pkg. "
             "Voraussetzungen: Mac mit Apple Silicon (M1 oder neuer), macOS 11 oder neuer."),
},
}
