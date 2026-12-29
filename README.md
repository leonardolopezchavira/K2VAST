<img src="app/resources/icon.png" width="96" alt="">

# K2VAST

A software synthesizer that creates, edits and plays Kurzweil K2000 programs, setups and keymaps. It is a standalone app, a VST3 and an Audio Unit for Macs with Apple Silicon, written in C++.

K2VAST runs the original K2000 operating system in an emulation of the hardware, so programs, setups and effects work as they do on a K2000. **You need the ROM files of a K2000 that you own.** K2VAST contains none.

## What it does

- **Programs on one screen:** the signal path, all 31 algorithms and their functions, envelopes, LFOs, layers, effect and play controls, with undo and compare.
- **A library of any size:** a folder of normal `.krz` files, with search, tags, favorites and notes. A click on a sound loads and plays it. The programs, setups, keymaps and effects of your ROMs are added to it on the first start.
- **All the other editors:** setups with three zones, keymaps, samples with the 20 functions of the K2000's sample editor, all 27 effect types and Quick Access banks.
- **Tuning and MIDI:** tuning, transposition, intonation, velocity and pressure maps, output and MIDI settings, and program changes.
- **Files:** imports `.krz`, `.k25`, `.k26`, WAV, AIFF and 8SVX, and exports `.krz` files for a real K2000 and WAV.
- **In a DAW:** five stereo outputs and automation. The project keeps the complete sound with its samples.

The [status](docs/status.md) page has the details, the measurements and the comparison with K2000 Reborn.

## Install

1. Download the newest `K2VAST-…-macos.zip` from [Releases](https://github.com/leonardolopezchavira/K2VAST/releases).
2. Follow [Installing K2VAST on a Mac](docs/install.md). It also says which ROM files you need.

K2VAST needs macOS 11 or later. It has no Apple developer signature yet, so macOS stops it the first time. The install page says how to open it.

## Limits

- 24 voices, three zones in a setup and one effect at a time, as on the K2000.
- Loading a sound stops the notes for a moment.
- There are no songs and no sequencer.
- There is no version for Windows or for Intel Macs.

Stage 1 is what you see here. A new engine is planned as stage 2: see the [objective and requirements](docs/requirements.md) and the [stage 1 plan](docs/stage-1-plan.md).

## Build it yourself

On a Mac with Xcode's command line tools and CMake 3.22 or later, this builds the app and both plug-ins, and puts them in `dist`. The first time, it downloads JUCE.

    tools/dist-mac.sh

The tests of the file format, the library and the player need no ROMs and no JUCE, and also run on Linux:

    cmake -B build && cmake --build build --parallel
    for t in planner_test library_test session_test; do build/tests/$t; done

With `-DK2VAST_ROM_DIR=<folder>`, `ctest` also plays sounds with your ROMs.

## ROM files

This repository does not contain ROM files, and nobody may add them. The same goes for sounds and pictures that come from them.

## Credits and license

- The engine is from [K2000 Reborn](https://github.com/leonardolopezchavira/kurzweil-k2000-reborn), Copyright (C) Anthony C. Bartman, AGPL v3.
- The file format and the editors follow [KurzFiler](https://github.com/leonardolopezchavira/kurzfiler-arm-macos), GPL v3 or later, which is based on KurzFiler by Marc Halbrügge and Sven Thoennissen.
- The window and the plug-in formats use [JUCE](https://juce.com), AGPL v3.
- The font is Roboto Condensed, under the [SIL Open Font License](app/resources/OFL-RobotoCondensed.txt).

K2VAST is licensed under the GNU Affero General Public License v3. See [LICENSE](LICENSE).

K2VAST is not made or endorsed by Kurzweil. Kurzweil, K2000 and V.A.S.T. are trademarks of their owner.
