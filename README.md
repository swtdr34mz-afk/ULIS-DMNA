# HERRIN

(Formerly ULIS-DMNA. Projects saved with ULIS-DMNA open with HERRIN; your own presets move over by themselves.)

An eight-voice, two-part binaural hybrid synthesizer by **swtdr34mz**, in the spirit of the UDO DMNO: two identical four-voice
modules (ULIS 1 and ULIS 2), each voice two DDS-style oscillators with a centroid and six sister oscillators spread
across the stereo field, a dual-core analogue-modelled OTA filter (stereo, parallel or series, with its curated
low-, high-, band-, all-pass and phase-shifter types and two resonance types), three envelopes, two LFOs, a seven-slot
matrix, an arpeggiator per module and eight play modes (SINGLE, DUAL, SPLIT, ONE-TWO, ROTATE, RANDOM, CHAOS,
CASCADE). DRIVER, CHORUS and EQ per module, a shared DELAY and REVERB. In black leather.
VST3 for Windows, VST3 / AU for the Mac, VST3 / LV2 for Linux.

![HERRIN](docs/panel.png)

## Download

[Releases](https://github.com/swtdr34mz-afk/ULIS-DMNA/releases) → the newest → **HERRIN-<version>-Windows.zip**,
**HERRIN-<version>-macOS.zip** or **HERRIN-<version>-Linux.tar.gz**.

## Installieren

- **Windows:** Zip entpacken, den Ordner `HERRIN.vst3` nach `C:\Program Files\Common Files\VST3\` kopieren, in
  der DAW die Plugins neu einlesen. Hersteller: swtdr34mz. Ein alter Ordner `ULIS-DMNA.vst3` dort kann weg (HERRIN ersetzt
  ihn; beide zugleich zeigen manche DAWs doppelt an).
- **Mac:** Zip entpacken. `HERRIN.vst3` nach `~/Library/Audio/Plug-Ins/VST3/`, `HERRIN.component` nach
  `~/Library/Audio/Plug-Ins/Components/` (Logic, Ableton als AU). Beim ersten Start meldet macOS ggf., dass der
  Entwickler nicht verifiziert ist: Systemeinstellungen → Datenschutz & Sicherheit → *Trotzdem öffnen*.
- **Linux:** `tar xzf HERRIN-Linux.tar.gz`; `HERRIN.vst3` nach `~/.vst3/`, `HERRIN.lv2` nach `~/.lv2/`
  (Bitwig, Reaper, Ardour). `HERRIN` ist die Standalone-App (JACK oder ALSA).

## Bedienung

Ein Bedienfeld für beide Module: oben der Weg des Klangs von links nach rechts (OSC, MOD, INPUT, VCF, MIXER), unten
links das Pult mit Display, Seiten, Bänken und Tempo, rechts LFO/Hüllkurven und PLAY (Play Modes, Arpeggiator):

- **Die roten Tasten 1 / 2** wählen, welches Modul die Regler (OSC, MOD, INPUT, VCF, LFO 1, ENV 1, ENV 2), die
  Menüs und der Arpeggiator gerade bearbeiten. Im Play Mode SINGLE spielt das gewählte Modul. **SHIFT + 1**: die
  beiden Module tauschen (SWAP), **SHIFT + 2**: das gewählte ins andere kopieren (COPY).
- **Das Display und die Encoder A–D:** die Menütasten (PERF/PATCH, VOICE/VCF, MOD, ARP/SEQ, FX/EQ) wählen ein Menü,
  A blättert die Seiten, B, C und D ändern, was darüber steht (die Matrix, ENV 3, LFO 2, Velocity, Bender, die
  Filtertypen, Voice-Modus und Binaural, Rndmzr, Driver, Chorus, EQ, Delay, Reverb …). Wer einen Regler bewegt,
  sieht ihn groß im Display.
- **SHIFT:** die zweiten Funktionen in eckigen Klammern: TUNE → FINE, DELAY → [PHASE], die Fader A → [H], D → [R];
  die Tasten 1–8 → die Bänke A–H.
- **Presets wechseln:** PREV / NEXT unter dem Display; **Rechtsklick aufs Display** (oder Klick auf den Namen oben rechts) öffnet die Liste aller Presets, nach Bänken sortiert; Encoder B im Menü PERF/PATCH blättert ebenfalls.
- **Tooltips:** mit der Maus über einem Regler stehen bleiben: sein Name und eine Zeile, was er tut. Das **?** öffnet das Handbuch und schaltet die Tooltips aus und wieder an (für alle swtdr34mz-Plugins).
- **1–8:** die Performances der Bank. **MANUAL** [INIT]: das gewählte Modul auf seine Grundwerte.
- **PLAY MODE:** drehen wählt den Modus, ein Klick schaltet in SINGLE und DUAL das Modul um. SPLIT: ab der Split-Note
  spielt ULIS 1, darunter ULIS 2 (die Note im Menü PERF/PATCH). CASCADE: ULIS 1 wird zum Oszillator von ULIS 2
  (mit EXT im VCF-Mixer von ULIS 2 dosiert).
- **EXT** von ULIS 1: der Audio-Eingang des Plugins (Sidechain in der DAW).
- **Regler:** ziehen (Shift: fein), Doppelklick: Grundwert, Mausrad. **Rechtsklick:** das Menü der DAW für diesen
  Parameter (MIDI Learn, Automation …). **CC 74** verschiebt den Cutoff beider Module um die Knopfstellung herum.
- **TAP** gibt das Tempo vor (für Arpeggiator und Delay, wenn die DAW nicht spielt).

**Section zoom:** click a section's name (MIXER or CONTROL) and that section fills the window, sharp and fully playable. The X, ESC, a click beside it or on its name again brings the whole panel back.

## Phone remote

**PHONE** (on the top strip, after the model line): switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets part 1's filter, both envelopes and voice (osc mix, detune, wave / PWM, LFO, portamento), FX balance, delay feedback, reverb, tempo and volume, ARP / ARP HOLD, ALL OFF and the presets (< >).
Nothing to install; *New link* makes old codes stop working. Windows may ask once about network access: allow it for
private networks.
**EDIT** on the phone makes it your own page: hide controls, add any other control of the plugin, move and rename them, pick knob / fader / list and make your own tabs (saved on this computer; **DEFAULT** brings the original back).

## Building

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

JUCE 8 comes from GitHub (or `-DUD_JUCE_DIR=/path/to/JUCE`). The engine (`dsp/`) is plain C; its tests:

    cd tests && cc -O2 -o demo demo.c ../dsp/*.c -lm && ./demo

## License

MPL-2.0. HERRIN is unofficial and independent - not affiliated with UDO Audio; DMNO is their product.
