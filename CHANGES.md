# HERRIN (formerly ULIS-DMNA) – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 2.4
- Less work while playing: the sound engine no longer asks the system for memory in every block <!-- no-announce -->

## 2.3
- Fix: when a DAW resets all controllers (CC 121) the sustain pedal is up again, no note stays held. <!-- no-announce -->

## 2.2
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 2.1
- VOICE LIMIT, from 1 to all 8 voices, for a computer that is short of power: VOICE/VCF, page 2 (VOICES). Off as it comes, kept with your project and not with the sound. <!-- no-announce -->

## 2.0
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 1.9
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 1.8
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.7
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->
- The buttons and the display are only drawn when they change, not thirty times a second: far less CPU with the window open. <!-- no-announce -->

## 1.6
- The toggle switches are rebuilt as real 3D models: up, down and middle now read at a glance. <!-- no-announce -->

## 1.5
- Fix: the echo no longer chirps when its TIME is thrown from one end to the other, and the first echo after a program change is in tune at once. <!-- no-announce -->

## 1.4
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.3
- The two parts are called PART 1 and PART 2 in the display and the help (they still showed the old name ULIS)

## 1.2
- A synced LFO 1 or LFO 2 shows its note value (1/4, 1/8, 1/8T ...) instead of Hz; LFO 1's HF modes show their real rate. <!-- no-announce -->

## 1.1
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.7
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.6.17
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 0.6.16
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 0.6.15
- Fix: the toggle switches always react - a click on the lever itself flips it over; dragging and the mouse wheel throw it too. <!-- no-announce -->

## 0.6.14
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 0.6.13
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 0.6.12
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 0.6.11
- Sound: more analogue - the oscillators drift slowly like real VCOs (a gentle wander every few seconds instead of a fast wobble), and a new output stage keeps big chords clean: a limiter rides the level instead of clipping, a little low-end weight, shrill highs tamed, never past -3 dBFS. <!-- no-announce -->

## 0.6.10
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 0.6.9
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.6.8
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.6.7
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 0.6.6
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 0.6.5
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 0.6.4
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 0.6.3
- Lighter on the CPU: with no key down, nothing at the input and the effects gone, the synth rests instead of computing silence <!-- no-announce -->

## 0.6.2
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 0.6.1
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 0.6.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - VELVET DOMINA (pad), SATIN BRASS (poly) and SUB DOMINANT (bass). HERRIN is an instrument to learn, not a preset dispenser
- Already had HERRIN? Your own programs stay right where they are, and the old factory programs are kept for you in Programs/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update

## 0.5.18
- Fix: the ping-pong delay sits as loud on the right as on the left (it leaned to the left)

## 0.5.17
- Fix: the knobs are solid again - the leather no longer shows through them.

## 0.5.16
- New: CLAP version in every download (Windows: put the .clap into C:\Program Files\Common Files\CLAP, Linux: ~/.clap; the Mac installer does it for you)
<!-- no-announce -->

## 0.5.15
- MPE: switch it on in the patch menu (click the display) - each note its own pitch bend (48 semitones), pressure and slide (CC 74); saved with the project

## 0.5.14
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.5.13
- Tests: the click test also moves the drives and the distortion. <!-- no-announce -->

## 0.5.12
- Tests: a click test (wave, the effects in and out, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 0.5.11
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 0.5.10
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 0.5.9
- Fix: no more hanging notes when you change the program while holding keys (e.g. to a program with the arpeggiator or unison on, or back). Letting go of the keys now always ends the notes.

## 0.5.8
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 0.5.7
- Fix: your own patches stay selected. After WRITE (or loading one of yours) the panel no longer jumps back to the last factory patch, and a project or DAW preset now remembers which patch was open, yours included (Cubase). (Thanks for the reports on Discord!)

## 0.5.6
- The display now also shows what you turn on a MIDI controller (MIDI learn) or what host automation moves: name and value, just like turning a knob with the mouse.

## 0.5.5
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 0.5.4
- New: save your own sounds. SAVE (next to PREV / NEXT) asks for a name and puts the sound into your user presets; right-click the display for "Save current sound..." and "Open preset folder". (Thanks marcellix for the report!)

## 0.5.3
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 0.5.2
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 0.5.1
- The name on the panel is easy to read now: HERRIN is still pressed into the leather, but filled with light ink.

## 0.5.0
- ULIS-DMNA is now called HERRIN. Your projects open as before (same plugin ID, same automation), and your own presets and settings move over by themselves. On Windows you can delete the old ULIS-DMNA.vst3 folder; the Mac installer removes the old copy itself.
- A new panel layout: the sound runs left to right along the top (OSC, MOD, INPUT, VCF, MIXER); below, the control desk with display, pages, banks and tempo, next to LFO/ENV and PLAY (play modes and arpeggiator).
- The name is stamped into the leather now, with a new tagline. Sound and presets unchanged.

## 0.4.2
- Larger print on the panel: the small legends are easier to read, also on a 1080p screen; long ones get a little narrower instead of running into each other.

## 0.4.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 0.4.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 0.3.0
New: PHONE REMOTE. Click PHONE on the top strip, switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets part 1's filter, envelopes and voice, the delay and reverb, tempo, volume, Arp / Arp Hold, ALL OFF and the presets - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 0.2.4
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 0.2.3
- Loads much faster: the panel used to take several seconds to appear the first time (its leather was drawn pixel by pixel on one core). Now it is drawn on all cores in the background as soon as the plugin loads, so the window is usually ready the moment you open it - and reopening it is instant.
- The plugin itself starts quicker too (its wave tables are built about ten times faster). Sound and look unchanged.

## 0.2.2
- PREV and NEXT buttons under the display: step through the presets one by one.
- All presets in one list: right-click the display (or click the preset's name at its top right) and pick any preset, sorted by bank A-H with its kind (PAD, BASS, LEAD ...); your own presets below them.

## 0.2.1
- Easier to read: all the panel's print is larger - the toggle switches' names, the knobs' and faders' scales and the small legends by about a third, the rest a little. (Thanks for the tip on YouTube!)
- The toggle switches look real now: a chrome hex nut and washer screwed into the leather, the threaded bushing, a polished bat lever with a ball tip that catches the lamp and throws a soft shadow - each one a little different.

## 0.2.0
- New: section zoom. Click a section's name (MIXER or CONTROL; a small magnifier shows under the mouse) and that section fills the window, sharp and fully playable - handy on small screens and laptops. The X, ESC, a click beside it or on its name again brings back the whole panel. (The MPC version stays as it is.)

## 0.1.1
- The knobs: the leather no longer shows through them (on Windows and the Mac the panel's pictures are now drawn the same way everywhere).
- Stability: extreme CROSS settings could stall an oscillator and crash the delay; guarded, and a fuzz test (random patches) added to the checks.
- The knobs drawn finer: knurls with a lit and a shaded face, a chamfer catching the light, a slightly dished satin top with the lamp's reflection, the pointer painted into a groove, each knob its own.

## 0.1.0
- First version: two four-voice modules (ULIS 1, ULIS 2) after the UDO DMNO, BINAURAL (two super voices per module, each a full left and right synth), eight play modes: SINGLE, DUAL, SPLIT, ONE-TWO, ROTATE, RANDOM, CHAOS (with the Rndmzr odds), CASCADE.
- Oscillators: SINE, SAW, SQUARE, PULSE, TRI, NOISE and single-cycle waves (VOX, ORGAN, BELL, GLASS, REED, DIGI), drones on OSC 2, DETUNE with six sister oscillators spread across the stereo field, WAVE/PWM, PITCH MOD and CROSS modulation, DDS SYNC both ways.
- The dual-core filter: STEREO, PARALLEL or SERIES with the DMNO's filter types (4PLP to the 4-pole phase shifter and their pairs), resonance type 1 (keeps the lows) or 2 (vintage), DELTA-CUTOFF, KEYTRACK, ENV 1 / LFO 1 / OSC 2 modulation, O.DRIVE in the mixer.
- LFO 1 up to audio rate (HF, HF TRK, into OSC 1 or 2), LFO 2 from the mod wheel or aftertouch, ENV 1 (with HOLD and LOOP), ENV 2, ENV 3, a seven-slot matrix, an arpeggiator per module, DRIVER, CHORUS and EQ per module, DELAY and REVERB.
- The panel laid out like the DMNO ON, in black pebbled leather with red stitching, a lamp reflected in its grain, polished where hands rest; one set of controls for both modules (the red buttons choose), the VFD with encoders A–D for everything the panel hides.
- 43 factory performances: pads, keys, basses, leads, brass, arps, bells, drums and the play modes.
- VST3 for Windows, VST3 / AU / Standalone for the Mac, VST3 / LV2 / Standalone for Linux.
