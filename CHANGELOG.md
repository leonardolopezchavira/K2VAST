# Changes

## 0.1.0

The first release of K2VAST: a software synthesizer that creates, edits and plays Kurzweil K2000 programs, setups and keymaps. For Macs with Apple Silicon and macOS 11 or later, as a standalone app, a VST3 and an Audio Unit.

**You need the ROM files of a K2000 that you own.** K2VAST contains none. [Installing K2VAST on a Mac](https://github.com/leonardolopezchavira/K2VAST/blob/main/docs/install.md) says which ones, and how to open K2VAST the first time: it has no Apple developer signature yet, so macOS stops it.

- Programs on one screen: all 31 algorithms, envelopes, LFOs, layers and effect, with undo and compare.
- A library of any size, made of normal `.krz` files. The programs, setups, keymaps and effects of your ROMs are added on the first start.
- Editors for setups, keymaps, samples, effects and Quick Access banks.
- Tuning, velocity and pressure maps, output and MIDI settings, and program changes.
- Import of `.krz`, `.k25`, `.k26`, WAV, AIFF and 8SVX files. Export of `.krz` files for a real K2000, and of WAV.

Known limits:

- 24 voices, three zones in a setup and one effect at a time, as on the K2000.
- Loading a sound stops the notes for a moment.
- Changes on the Original K2000 System page are lost when the engine starts again.
- No songs or sequencer, and no version for Windows or Intel Macs.
