# Installing K2VAST on a Mac

You need a Mac with Apple Silicon, macOS 11 or later, and the ROM files of your own K2000. K2VAST contains no ROMs.

1. Download the newest `K2VAST-…-macos.zip` from [Releases](https://github.com/leonardolopezchavira/K2VAST/releases), and unzip it. To try a build that is newer than the last release, open the newest successful run of the [macOS workflow](https://github.com/leonardolopezchavira/K2VAST/actions/workflows/macos.yml) and download `K2VAST-macos`. For that you must be signed in to GitHub.
2. Copy the parts that you want:
   - `K2VAST.app` to Applications: this is the standalone synth.
   - `K2VAST.vst3` to `~/Library/Audio/Plug-Ins/VST3`.
   - `K2VAST.component` to `~/Library/Audio/Plug-Ins/Components`: this is the Audio Unit, for Logic and GarageBand.
3. K2VAST has no Apple developer signature yet, so macOS stops it the first time. For the app, open System Settings, Privacy & Security, and choose Open Anyway. For the plug-ins, run this in Terminal:

       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/K2VAST.vst3 ~/Library/Audio/Plug-Ins/Components/K2VAST.component

4. Open K2VAST. If K2000 Reborn or KurzFiler already knows your ROM folder, K2VAST uses the same one. If not, open Settings (the gear at the top right) and choose the folder at K2000 ROM files. The names of the files do not matter.

The first start takes some seconds more. Then K2VAST reads the programs, setups, keymaps and effects of your ROMs into the library, in the folder "K2000 ROMs". This takes about a minute, and you can play while it works.

Your library is in `Music/K2VAST Library`. Each bank there is a normal .krz file.

## First steps

- Click the name at the top center to open the library. One click on a sound loads it, a double click also closes the library.
- Play with a MIDI keyboard, or with the keys A to ; of the computer. Z and X change the octave. In the standalone app, Options chooses the MIDI keyboard and the audio output.
- Drag a knob to change it. Undo, Redo and Compare are at the top left, and the menu beside the name K2VAST has the rest.

## Which ROM files

- The operating system 3.87 (2 files), the effects processor and the character set of the display.
- A setup ROM (2 files): K2VX 5.00, 6.0, 1.2 or 1.0. With the Orchestral or Contemporary board, K2VAST uses the K2VX one. Otherwise it uses 6.0 if it is there.
- The base sounds (8 files).
- Optional: the Orchestral and the Contemporary board (4 files each).

If something is missing, Settings names it.
