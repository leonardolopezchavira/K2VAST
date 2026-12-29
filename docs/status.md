# Status

Stage 1 works: K2VAST opens, edits, saves and plays K2000 programs, setups, keymaps, samples and effects, with the original K2000 operating system as its engine. It has been tested by programs, and tried on a Mac by a person who played it. Updated on 29 December 2026.

## What works

- **Formats:** standalone app, VST3 and Audio Unit for Macs with Apple Silicon. The window and the plug-in also build on Linux, for the tests.
- **One window:** the signal path of a program, its modulation sources, envelopes, effect and play controls are on one screen. A click on the name at the top opens the library over it.
- **Library:** a folder of normal .krz files of any size. Search, tags, favorites, notes, copy between banks. K2VAST adds the programs, setups, keymaps and effects of every setup ROM that it finds, once.
- **Import and export:** .krz, .k25 and .k26 files, WAV and AIFF samples; .krz files for a real K2000.
- **Program editor:** all 31 algorithms and their functions, envelopes, LFOs, FUNs, layers, output, effect and common values, with undo and compare.
- **Setups, keymaps, samples:** zones and controllers; key and velocity ranges, tuning and volume; start, loop and end, and the 20 functions of the K2000's Sample Editor (such as Normalize, Reverse, Time Warp and Crossfade Loop).
- **Effects:** all 27 types with their values. A built-in effect is edited as a copy.
- **Quick Access banks:** ten programs or setups each.
- **Tuning and Response:** tune, transpose, intonation, velocity map and pressure map.
- **The original display:** "Original K2000 System" in the menu shows the pages of the original system, for what has no page of its own yet.

## Measured

On the Linux test computer, with the ROMs of a K2000:

| What | Result |
|---|---|
| A sound of the ROMs | 0.11 s on average, 0.47 s at most (2,248 programs and setups) |
| 4 MB of samples | 0.07 s |
| An edit of a value | less than 0.05 s |
| First start | about 5 s, then 0.5 s |
| Speed of the engine | about 9 times faster than real time |

On a Mac these numbers are not known yet.

## Not done yet

- A page for the Master and MIDI settings, apart from tuning, transposition and the response tables.
- A direct comparison of the sound with K2000 Reborn.
- The samples of the ROMs as entries of the library. They play inside programs, and a new keymap can use them.
- An Apple developer signature.
- A Windows version.
- Stage 2, the new engine.

## Limits

- 24 voices, three zones in a setup and one effect at a time, because the original system has these limits. Stage 2 is a new engine.
- You need the ROM files of your own K2000.
- There is no Apple developer signature, so macOS asks before the first start.
- What you change on the original display is lost when the engine starts again.
- Loading a sound stops the notes for a moment.
- Quick Access banks, and the tables for intonation, velocity and pressure, are not read from the ROMs.
- "Quick" in the sample functions does not exist, because each function always uses its best quality. A crossfade does not shorten the sample as on the K2000. A second sound with another sample rate is converted.
- One setup of the first K2000 (version 1.0C), "Bells Amoure", is silent. The reason is not known.
- Songs and the sequencer are left out on purpose.

## Tests

`ctest` runs the tests of the file format, the library, the editors, the effects and the sample functions. With `-DK2VAST_ROM_DIR=<folder>` it also plays sounds with your ROMs. GitHub runs all tests without ROMs on Linux and macOS, and Apple's `auval` for the Audio Unit.
