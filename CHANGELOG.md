# Changes

## Not released yet

- Stereo samples play on both sides. Until now, only the left side was there.
- Portamento is in tune. A glide that reached another key range of the keymap played a wrong extra note, for example in the lead sounds. Checked with a recording of a real K2000.
- The top of the treble is that of a K2000. The filter between the points of a sample was a guess; now it has the response measured on a real one. Noise and bright samples are a little softer at the very top, other sounds are almost the same.

## 0.2.0

K2VAST has a light look now, and it is easier to read. Your sounds, your library and the projects of your DAW stay as they are.

- **Light and Dark:** K2VAST opens in the light look. To go back to the dark one, open Settings (the gear at the top right) and click Change at Appearance.
- Text has three sizes instead of many, and no text is as small as before.
- Faint text, such as values that are off, has more contrast.
- On the page of a setup, the controls of each zone are directly below the zone.
- The hint in the search box of the library stays until you type.
- Wider scroll bars, and the same tabs on all pages.

You need the ROM files of a K2000 that you own. [Installing K2VAST on a Mac](https://github.com/leonardolopezchavira/K2VAST/blob/main/docs/install.md) says which ones, and how to open K2VAST the first time: it has no Apple developer signature yet, so macOS stops it. Do the same steps again for this version. The known limits of 0.1.0 still apply.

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
