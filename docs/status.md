# Status

Stage 1 works: K2VAST opens, edits, saves and plays K2000 programs, setups, keymaps, samples and effects, with the original K2000 operating system as its engine. It has been tested by programs, and tried on a Mac by a person who played it. Updated on 29 December 2026.

## What works

- **Formats:** standalone app, VST3 and Audio Unit for Macs with Apple Silicon. The window and the plug-in also build on Linux, for the tests.
- **One window:** the signal path of a program, its modulation sources, envelopes, effect and play controls are on one screen. A click on the name at the top opens the library over it.
- **Light and Dark:** the window opens in the light look, and Settings has the dark one.
- **Library:** a folder of normal .krz files of any size. Search, tags, favorites, notes, copy between banks. K2VAST adds the programs, setups, keymaps and effects of every setup ROM that it finds, once.
- **Import and export:** .krz, .k25 and .k26 files, WAV and AIFF samples; .krz files for a real K2000.
- **Program editor:** all 31 algorithms and their functions, envelopes, LFOs, FUNs, layers, output, effect and common values, with undo and compare.
- **Setups, keymaps, samples:** zones and controllers; key and velocity ranges, tuning and volume; start, loop and end, and the 20 functions of the K2000's Sample Editor (such as Normalize, Reverse, Time Warp and Crossfade Loop).
- **Effects:** all 27 types with their values. A built-in effect is edited as a copy.
- **Quick Access banks:** ten programs or setups each.
- **Tuning and Response:** tune, transpose, intonation, velocity map and pressure map.
- **Master and MIDI:** mono or stereo outputs, what goes to the effect, the MIDI channel, All Notes Off, bend smoothing, volume, pan, output pair and gain with their locks, and what the controllers do in programs. The settings of a K2000 for its disk, its MIDI output and 16 separate channels are left out, because K2VAST has none of these.
- **Program changes:** they choose a sound by its number from the open bank, with the hundreds of a K2000 (Extended, Kurzweil or 0-127). If the open sound has changes that are not saved, a program change does nothing.
- **The original display:** "Original K2000 System" in the menu shows the pages of the original system, for what has no page of its own yet.

## Measured

On the Linux test computer, with the ROMs of a K2000:

| What | Result |
|---|---|
| A sound of the ROMs | 0.11 s on average, 0.47 s at most (2,248 programs and setups). A later fix for the effects adds about 0.02 s |
| 4 MB of samples | 0.07 s |
| An edit of a value | less than 0.05 s |
| First start | about 5 s, then 0.5 s |
| Speed of the engine | about 9 times faster than real time |

On a Mac these numbers are not known yet.

## The sound, compared with K2000 Reborn

Both synths played the same notes with 1,495 programs and 753 setups of five ROM versions, and with 15 programs that have samples of their own (29 December 2026). No two takes of a K2000 are equal, because LFOs and random values run freely. So the question is whether K2VAST is further from Reborn than Reborn is from itself.

- **Programs:** they match. The typical difference in level is 0.1 to 0.2 dB. In a few of the 1.2 and 1.0C ROMs, a small difference stays, mostly under 1 dB. For 1.0C this is expected: Reborn plays them with their own old system, and K2VAST with 3.87.
- **Setups:** they match, also in how they answer velocity: setups have the curve of the K2000's own keyboard, and programs have the linear curve that the K2000 uses for MIDI. The older setup ROMs have another keyboard curve. K2VAST uses the curve of the ROM that it runs, so setups of the older ROMs are 1.5 to 2 dB louder than on an old K2000.
- **An effect that is not there:** the K2VX setups 671, 679 and 688 use effect 309, which their ROM does not have. The K2000 keeps the effect of the sound before, and K2VAST takes effect 1.
- **Found and corrected:** the effects unit stood still while a sound was loaded. After some setups it crashed, and every sound after that had the wrong effect.

`tests/reborn` has the programs for this comparison. Stage 2 will be compared in the same way.

## Stage 2, the new engine

Steps 1 to 5 of 8, the preparation, the first sound, the control part, the voice sound and the effects, are done. K2VAST still plays with the original system. The new engine is only for tests: it plays programs with all their layers, controllers, DSP functions and effects, and says what it leaves out. It does not play setups yet.

- **Sound of step 2:** `synth/` plays samples from the ROMs and your own ones in the four playback modes, with keymaps, loops, alternate start, stereo, the amplitude envelope and the envelope that is stored with each sample. Old notes ring out when you load another sound.
- **Same control values:** `tests/original_test` plays 146 notes with both engines: piano, organ, 40 notes of factory keymaps, and 80 programs with random settings. Pitch, output and playback mode are the same, and each level is within 0.2 dB (at the soft start of an attack; elsewhere 0.1 dB) every 10 ms. Some envelope segments are 20 ms longer in the original system, from the way it rounds; the new engine takes the time that the program has.
- **Same sound:** for the piano, the organ and the factory keymaps, each third of an octave is within 0.5 dB. For most notes, the difference is more than 40 dB below the sound.
- **Control part of step 3:** the three envelopes and their control, both ASRs, both LFOs with all shapes, the four FUNs, all control sources, key and velocity tracking, the layer rules (ranges, enable, delay, triggers, pedals, release options), mono mode, legato, portamento, pitch bend and Globals. All of it is written from the manual and from measurements.
- **Factory programs:** for 4098 of 4222 layers (97%) from all five setup ROMs, the pitch and the level are the same as in the original system at each step of 20 ms. Most of the other layers use Globals.
- **Made programs:** 60 programs with random chains of control sources: 45 are the same all the time. In the others, a small difference in time or rounding grows in the chain. The test permits 25%.
- **Portamento across samples:** a glide plays the sample of each key range on its way, as the manual says (page 6-23). The original system tells the sample chip to do this at a step of the glide, and the new engine follows it. The present engine ignored this order while a note sounded, so the pitch was wrong. A recording of Leonardo's K2000 (program 40, OS 3.87) has every note in tune, so the present engine follows the order now too: with it, the same notes are within about 1 dB of the K2000 in almost every third of an octave.
- **DSP functions of step 4:** all 31 algorithms and all DSP functions, written from the manual and from measurements with test signals. Each function in each algorithm that allows it, at a low, a middle and a high setting (2229 checks), is within 0.5 dB of the original system in each third of an octave. An oscillator goes on from the last note, so two notes of the original system are not the same either; there, the new engine is within the range of several notes.
- **Factory sounds with DSP functions:** of 620 layers of setup ROM 6.0, 87% are within 0.5 dB in each third of an octave. Of the 199 programs with all their layers together, 70% are, and for all but four the level is within 0.5 dB (the largest difference is 1.5 dB). In most of the others, the sound depends on the start time of each layer, on random sources or on the phase of an oscillator.
- **Effects of step 5:** all 27 types, the wet/dry mix with its control source, and the parameters A and B. They were made from measurements: test signals went into the original effects unit, and the delays, gains and filters came out of its answers. Its firmware was not read. The reverbs have the same echoes as the original, not a new design.
- **Same effects:** with noise as the input, each value of each type at its lowest and its highest setting (716 settings, with the movement of the chorus off) is within 0.15 dB of the original unit in each third of an octave from 63 Hz to 12.5 kHz, while the noise plays and after it. In a program, all effects of setup ROM 6.0 are within 1 dB. A chorus or a flange moves freely, so there the new engine is within the range of several notes. Loud sounds that overload the loop of a delay are only nearly the same.
- **Checked with recordings of a K2000:** programs 118 (long reverb) and 88 (chorus, delay and room). The new engine is as close to them as the original system.
- **Layers, pedals and mono mode:** 231 short pieces, one or more for each function, are the same. Of 320 random phrases, 313 are the same.
- **Checked with a real K2000 (OS 3.87):** portamento and the filter between the words of a sample now follow recordings of one, in both engines. All corrections, with patches for K2000 Reborn and KurzFiler, are in the [log of corrections](engine-corrections.md).
- **Layers of one note and notes of a chord** do not begin at the same time in the original system, but in steps of about 2 ms, as its processor gets them ready. The new engine does the same, but always in the same order of steps, where the original changes a little each time. This is heard when two layers have almost the same pitch.
- **Two combinations are left out:** `NOISE+` in block 3 together with `! AMP` in block 4 (two layers of the program Gremlin Group), and algorithm 19 without one of its two functions (no factory program). The original system makes an odd sound there; for the first one, a recording of a K2000 confirms it. The new engine reports them, so such a program must stay on the original system.
- **Known differences:** the FUN equation `warp4(a,b)` is not there, so a program that uses it must stay on the original system. In mono mode without legato, a note that comes during the delay of a layer can start that layer in a different way. The time at which a shared (Globals) LFO, ASR or FUN starts can differ. In the first 40 ms of a note, a crossfade from the note's own sources can differ.
- **Load:** with 24 voices, the new engine needs 1 to 5% of a core of the test computer (2.1 GHz Xeon), and the original system 12 to 26% for the same notes. The effect adds less than 1%.
- **Tests without ROMs:** `tests/synth_test` compares the new engine with stored values of the original system, for programs with a sound that the test makes: 80 programs for the first sound, 60 for the control sources, 291 short pieces for layers, pedals and mono mode, 203 settings of the DSP functions and 166 of the effects. It also makes sure that the audio thread takes no memory.

- **Factory sounds from the files:** `core/setup_rom` reads the programs, setups, keymaps, samples and effects of a setup ROM without starting the original system. For all five versions they are byte for byte the same as the ones that the running system shows. The library now gets them in this way, in less than a second for all versions instead of more than a minute.
- **Recorder:** `player/chip_log` gives every value that the original system writes to the sound chips and the effects unit, with its time. `tools/chip_log.cpp` writes it to a file.
- **What to build first:** `tools/rom_usage.cpp` counts what the factory sounds use: 27 of the 31 algorithms, 60 of the 62 DSP functions, 41 of the 51 FUN equations and 20 of the 27 effect types.
- **ROM files:** each engine has its own list of the files that it needs. The new engine starts without any.
- **Switch:** with the environment variable `K2VAST_ENGINE=new`, K2VAST starts the new engine. It is only for tests.
- **Load of the present engine:** with 24 voices and an effect, 26 to 42% of a core of the Linux test computer (seven programs of setup ROM 6.0 or K2VX 5.00, 2.1 GHz Xeon).

## Not done yet

- An Apple developer signature.
- A Windows version.
- Stage 2, the new engine: steps 6 to 8.

## Limits

- 24 voices, three zones in a setup and one effect at a time, because the original system has these limits. Stage 2 is a new engine.
- You need the ROM files of your own K2000.
- There is no Apple developer signature, so macOS asks before the first start.
- What you change on the original display is lost when the engine starts again.
- Loading a sound stops the notes for a moment.
- Quick Access banks, and the tables for intonation, velocity and pressure, are not read from the ROMs.
- "Quick" in the sample functions does not exist, because each function always uses its best quality. A crossfade does not shorten the sample as on the K2000. A second sound with another sample rate is converted.
- The app does not add the samples of the ROMs to the library. They play inside programs, and a new keymap can use them.
- Songs and the sequencer are left out on purpose.

## Tests

`ctest` runs the tests of the file format, the library, the editors, the effects and the sample functions. With `-DK2VAST_ROM_DIR=<folder>` it also plays sounds with your ROMs. GitHub runs all tests without ROMs on Linux and macOS, and Apple's `auval` for the Audio Unit.
