<img src="app/resources/icon.png" width="96" alt="">

# K2VAST

A software synthesizer that creates, edits and plays Kurzweil K2000 programs, setups and keymaps. It is made as a standalone app, a VST3 and an Audio Unit, in C++.

Stage 1 works: everything that a program has is on one screen, the library opens from the top, and any sound in it plays at once. The engine is the original K2000 system for now, and a new engine is planned as stage 2. [Status](docs/status.md) says what works now, and what does not.

- [Installing K2VAST on a Mac](docs/install.md)
- [Objective and requirements](docs/requirements.md)
- [Stage 1 plan](docs/stage-1-plan.md)

## ROM files

K2VAST runs the original K2000 operating system, so it needs the ROM files of a K2000 that you own. This repository does not contain them, and nobody may add them. On the first start, the app asks for the folder with the files.

## Credits and license

- The engine is from [K2000 Reborn](https://github.com/leonardolopezchavira/kurzweil-k2000-reborn), Copyright (C) Anthony C. Bartman, AGPL v3.
- The file format and the editors follow [KurzFiler](https://github.com/leonardolopezchavira/kurzfiler-arm-macos), GPL v3 or later, which is based on KurzFiler by Marc Halbrügge and Sven Thoennissen.
- The window and the plug-in formats use [JUCE](https://juce.com), AGPL v3.

K2VAST is licensed under the GNU Affero General Public License v3. See [LICENSE](LICENSE).

K2VAST is not made or endorsed by Kurzweil. Kurzweil, K2000 and V.A.S.T. are trademarks of their owner.
