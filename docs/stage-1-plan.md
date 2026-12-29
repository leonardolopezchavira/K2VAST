# Stage 1 plan: the original system

Stage 1 is a complete synth that runs the original K2000 operating system inside the Reborn engine. See [requirements.md](requirements.md) for the reasons.

## Parts

| Folder | What it does | Depends on |
| --- | --- | --- |
| `engine/` | The K2000 hardware: processor, sound chips, effects. A copy of the engine in KurzFiler 2.10.0, which is Reborn 1.2.0 with small changes in `k2/machine.*` and `fx/` | nothing |
| `core/` | The objects: read and write `.krz` files, and read, change and create programs, keymaps, setups, samples and effects | nothing |
| `library/` | The library on disk: import, search, favorites, tags, notes, export | `core/` |
| `player/` | The boundary between the synth and an engine, the K2000 engine behind it, and the fast loading | `core/`, `engine/` |
| `app/` | The JUCE plug-in and app, and the window | all |
| `tests/` | Tests, and comparisons with KurzFiler | all |

## Rules

1. **One boundary.** The library, the editors and the window use only `player/sound_engine.h`. Nothing else may include a file from `engine/`, except the K2000 implementation of that boundary. Stage 2 replaces that implementation.
2. **Unknown data stays.** A byte that the code does not know is kept as it is. Values are limited only when the user changes them.
3. **Objects do not change in place.** Each edit makes a new object. Undo keeps the old one.
4. **KurzFiler is the reference.** For the same input, `core/` must give the same bytes as KurzFiler. `tests/compare` checks this.
5. **No ROM data in this repository.** The user selects the folder of their own ROM files.

## How a sound starts

1. The library gives the object and everything that it uses, from the disk.
2. The planner compares this with what the engine already has. It gives free numbers to the new objects.
3. Samples go straight into the sample memory. The other objects go in as K2000 messages, while the engine runs silently.
4. The program goes to number 599, and the engine selects it. A setup also goes to number 599.
5. If the memory is full, the engine starts again empty and loads only this object.

## Steps

Details are in [status.md](status.md).

| Step | State |
| --- | --- |
| 1. Requirements and plan in the repository | Done |
| 2. Project skeleton with the Reborn engine | Done |
| 3. Read and write `.krz` files, checked against KurzFiler | Done |
| 4. Editing code for programs, keymaps, setups and samples | Done |
| 5. Library on disk, and the fast loading | Done |
| 6. Standalone app, VST3 and Audio Unit | Done |
| 7. Main window: everything on one screen, with the library at the top | Done, second design |
| 8. The editors that KurzFiler does not have | Done, except the remaining master and MIDI settings |
| 9. Measure the load times, and compare the sound with Reborn | Load times measured on Linux. The sound matches, see [status.md](status.md) |
