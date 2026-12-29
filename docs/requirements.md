# K2VAST: objective and requirements

Exported on 2026-12-29 from the [requirements document](https://claude.ai/artifact/LmaudtnY8ykjaWFDREnfLr). If the two differ, the document is newer.

## Objective

K2VAST is a modern software synthesizer that can create, edit and play Kurzweil K2000 programs and setups.

It is a new instrument: a standalone app with VST3 and Audio Unit plug-ins, with a library far larger than the hardware’s memory and all the editing of a real K2000. It uses the engine of [K2000 Reborn](https://github.com/leonardolopezchavira/kurzweil-k2000-reborn). [KurzFiler](https://github.com/leonardolopezchavira/kurzfiler-arm-macos) stays a separate program, as the librarian and editor for Kurzweil files and the hardware K2000.

## Where the project stands

Stage 1 works: K2VAST opens, edits, saves and plays K2000 programs, setups, keymaps, samples and effects, with the original K2000 system as its engine. It has been tried on a Mac by its owner.

| Part | State on 29 December 2026 |
| --- | --- |
| Standalone app, VST3 and Audio Unit | Built for Macs with Apple Silicon ([installation](install.md)) |
| One-screen interface with the library at the top | Built |
| Editors | Built, except a page for the remaining Master and MIDI settings |
| Programs, setups, keymaps and effects of the ROMs | Added to the library automatically from the user's own ROM files |
| Samples of the ROMs | Play inside programs, but the app does not add them to the library |
| Direct comparison of the sound with Reborn | Done: the sound matches ([results](status.md)) |
| Windows version | Not started |
| New engine (stage 2) | Not started |

[status.md](status.md) lists the functions, the measured speeds and the known limits.

## The two source projects

K2VAST builds on two programs, and each supplied a large part of it. Reborn has the engine, the standalone app and the plug-in. KurzFiler 2.10.0 has the library, most of the editors, and a fast way to load its objects into the same engine.

|  | KurzFiler 2.10.0 | K2000 Reborn 1.2.0 |
| --- | --- | --- |
| Role | Librarian, editors and player | Emulator of the K2000 hardware |
| Built with | JavaScript and Electron, with the engine compiled to WebAssembly | C++17, JUCE 8 |
| Runs as | App for macOS (Apple Silicon) and Windows | Standalone app and VST3 for macOS (Apple Silicon), Windows and Linux |
| Needs for sound | 14 ROM files, or a real K2000 over MIDI | ROM files from a real K2000 |
| Operating system it runs | v3.87C | v3.87C or v1.0C |
| Audio outputs | Stereo mix | Stereo mix and four separate pairs |
| License | GPL v3 or later, engine under AGPL v3 | AGPL v3 |

The engine runs the original K2000 operating system in both projects. That system handles the envelopes, LFOs, FUNs and voice allocation, and it loads the microcode that the emulated sound chips run. This is why the engine needs the ROM files, and why it keeps the limits of the hardware:

- 24 voices
- Three zones in a setup
- About 760 KB of memory for programs, setups, keymaps and other objects
- 64 MB of sample memory

### The loading method, taken from KurzFiler

1. KurzFiler finds the keymaps, samples and effect that a program or setup needs, and sends only what the engine does not have yet.
2. Samples go straight into the engine’s 64 MB of sample memory. The other objects go in as K2000 MIDI messages, while the engine runs silently and faster than a real K2000.
3. The object plays from number 599 inside the engine. The user’s files do not change.
4. The engine runs in its own thread and makes the sound about 11 ms ahead, or up to 43 ms on a slow computer.

The engine source is a copy of Reborn 1.2.0 with small changes in the machine and the effects unit. Later fixes in Reborn must be copied into KurzFiler and K2VAST, or they will differ.

## General requirements

### 1. Run as a standalone app, a VST3 and an Audio Unit

- All versions have the same functions and share one library. The Audio Unit is only for macOS, for example for Logic Pro.
- A DAW project restores the complete sound, including its samples, also if the library changed later.

### 2. Hold a large library without the hardware’s memory limit

- The library holds setups, programs, keymaps, samples and effects on the computer’s disk. Its size is limited only by the disk.
- Objects are not limited to the K2000’s numbers 1 to 999. The synth gives them free numbers when it loads them.
- Import `.krz` files, and export `.krz` files that a real K2000 can load.
- Search, favorites, tags and notes work for setups and keymaps too, not only for programs.

This works with the present engine. The library stays on disk, and the engine’s memory holds only the objects that are playing, as KurzFiler does now. One limit remains with the original operating system: everything that plays at the same time must fit in the engine’s object memory and its 64 MB of sample memory. One program or setup normally uses a small part of the object memory.

### 3. Edit everything that a real K2000 can edit

KurzFiler already covers the largest editors. Every editor in this list is an original K2000 function, from the Musician’s Guide. Where KurzFiler has the editor, it was the guide; the others are written new:

| K2000 editor | In KurzFiler 2.10.0 | In K2VAST |
| --- | --- | --- |
| Program, with all its layers | Yes | Built |
| Keymap | Yes | Built |
| Setup | Yes | Built |
| Sample: start, loop and end | Yes | Built |
| Sample: DSP functions such as Normalize, Reverse, Mix, Resample, Time Warp and Pitch Shift | No | Built, 20 functions |
| Effect | Selects an effect, but does not edit it | Built, all 27 types |
| Quick Access banks | No | Built |
| Intonation tables, velocity maps and pressure maps | No | Built |
| Song: events, tracks, steps and arrangement | No | Left out |
| Master and MIDI settings | No | Tune and transpose built; the rest only on the original display, where changes are lost at the next engine start |

Each editor has undo, and you hear each change while you play.

### 4. Play anything in the library almost immediately

- Play any K2000 program, setup or keymap from the library, without opening its file and without disk menus.
- Load the keymaps, samples and effect that the object needs automatically.
- Hear each edit while you play, before you save.
- Previews never overwrite the user’s own objects.

Proposed targets for “almost immediately”, and what K2VAST reached on the Linux test computer. Nothing is measured on a Mac yet:

| Action | Target | KurzFiler 2.10.0, from its README | K2VAST, measured |
| --- | --- | --- | --- |
| Play an object that uses only built-in sounds | Under 0.1 s | No figure given | 0.11 s on average, 0.47 s at most |
| Play an object with up to 8 MB of samples | Under 1 s | Under 1 s with small samples, 1 to 2 s with 64 MB | 0.07 s with 4 MB |
| Hear a parameter change | Under 0.05 s | No figure given | Under 0.05 s |

Loading at the K2000’s MIDI speed could not meet these targets: one second of a mono 44.1 kHz sample takes about 52 seconds to send. K2VAST, like KurzFiler, writes samples directly into the engine’s memory. Loading a sound still stops the notes for a moment.

### 5. Be a modern instrument

These points are proposals that follow from the objective:

- One window for library, editors and playing. The display of the original system opens from the menu.
- The DAW can automate the main controls.
- The sound matches Reborn for the same program and notes.

## Constraints and proposed scope

- **ROM files:** the synth never includes Kurzweil ROM data. The factory sounds are in the sample ROMs, so programs that use them need those files with any engine.
- **License:** K2VAST is under AGPL v3, like the engine. The parts that follow KurzFiler come from GPL v3 or later code, which allows this.
- **K2500 and K2600:** out of scope for the synth. KurzFiler continues to handle their files.
- **First platform:** macOS on Apple Silicon. Windows follows, because both projects already support it.
- **Hardware K2000:** sending to and reading from a real K2000 stays in KurzFiler.
- **Recording samples:** the synth imports audio files, but has no sampling input. Reborn has none either.
- **Code:** all or most of the synth is written in C++, like the Reborn engine. KurzFiler’s code is the guide, and the reference to compare results against. For example, both programs must read the same `.krz` file in the same way and write the same data.

## Engine plan

K2VAST runs the original K2000 operating system inside the Reborn engine. This is stage 1, and it works. A new engine replaces it in stage 2.

|  | Stage 1: original system | Stage 2: new engine |
| --- | --- | --- |
| ROM files needed | All, as Reborn needs now | Only the sample ROMs, for factory sounds |
| Voices | 24 | Can be more |
| Zones in a setup | 3 | Can be more |
| Library size | Limited only by the disk | Limited only by the disk |

- The library, editors and interface reach the engine through one fixed boundary, so that stage 2 replaces the engine and not the rest of the synth.
- The new engine must reproduce the envelopes, LFOs, FUNs and voice allocation. It also needs its own replacement for the sound-chip microcode and the effects firmware.
- The stage 1 engine is the reference: both engines play the same programs, and the results are compared.

## Decided

- **Interface:** one screen that shows everything, in the manner of Arturia Pigments, with a library that opens from the top center. There is no keyboard on the screen, and nothing imitates the hardware.
- **Separate product:** the synth is a new standalone app, VST3 and Audio Unit. KurzFiler stays as it is.
- **Library size:** the hardware’s memory limit must not limit the library.
- **Editing:** everything that a real K2000 can edit, except songs. The sequencer is left out.
- **Language:** C++ for all or most of the code, with KurzFiler as the guide and reference.
- **Engine:** the original operating system first, a new engine later.
- **Name and repository:** the synth is called K2VAST, and its code goes in [leonardolopezchavira/K2VAST](https://github.com/leonardolopezchavira/K2VAST).
- **ROM versions:** operating system 3.87, with setup ROM 6.0, or K2VX 5.00 when the expansion sound ROMs are there.
