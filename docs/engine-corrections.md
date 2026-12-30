# Corrections of the sound engine

This log lists each correction of the sound that K2VAST has made to its two engines, so that it can go into K2000 Reborn and KurzFiler later. Add a new row and a patch with each new correction.

- **Present engine:** the original K2000 system in a copy of K2000 Reborn 1.2.0, in `engine/src`.
- **New engine:** written for K2VAST, in `synth`. It shares no code with the other projects.

## Overview

| # | Correction | Present engine | New engine | K2000 Reborn | KurzFiler |
|---|---|---|---|---|---|
| 1 | Stereo samples play on both sides | `2c03db5` | from the start | needs patch 1 | needs patch 1 |
| 2 | Portamento changes the sample at each key range | `24322be` | `16bc0df` | needs patch 2 | needs patch 2 |
| 3 | Filter between the words of a sample | `58beffc` | `58beffc` | needs patch 3 | needs patch 3 |
| 4 | The effects unit runs during a silent load | `e0de50d` | does not apply | does not need it | has it (its pull request 39) |

The state of the other two projects was checked on 2026-12-29: K2000 Reborn at `145c970`, KurzFiler at `bf406a6`.

## How to put the patches in

The patches 1 to 3 change only `calvin/calvin.cpp` and `calvin/calvin.h`. Those files are the same in both projects, and all three patches go in without a conflict. Keep the order.

```sh
# K2000 Reborn
for p in 1-stereo-samples 2-portamento-across-samples 3-sample-filter; do
  git apply --directory=src <K2VAST>/docs/engine-corrections/$p.patch; done

# KurzFiler
for p in 1-stereo-samples 2-portamento-across-samples 3-sample-filter; do
  git apply --directory=engine/src <K2VAST>/docs/engine-corrections/$p.patch; done
engine/build.sh   # makes app/k2.wasm again; needs Emscripten
```

**Tests of K2000 Reborn** (`tests/test_calvin.cpp`): with patches 1 and 2, all 16 pass. With patch 3, five of them need new numbers: `calvin_clean`, `calvin_bidirectional`, `calvin_bidirectional_turns_smoothly`, `calvin_reverse` and `calvin_noise`. They expect the old filter, which gave each word back exactly at the recorded pitch. The hashes in `snd_hash` and `snd_hash_effect` need the ROM files and were not run. They will change too, because every sound changes a little.

The patches were not yet tried in a build of the K2000 Reborn app or of `k2.wasm`.

## 1. Stereo samples play on both sides

- **Error:** only the left side of a stereo sample was heard.
- **Cause:** the K2000 starts both voices of a stereo layer with one write to its sample chip. Bit 5 of the run register (0x16) starts the next voice too. The engine did not know that bit.
- **Correction:** `Calvin::write` starts the next voice when bit 5 is set.
- **Evidence:** what the original system writes to the chip. Not compared with a recording of a K2000.
- **Test:** `tests/engines_test.cpp`, "both sides of a stereo layer".

## 2. Portamento changes the sample at each key range

- **Error:** a glide that reached another key range of the keymap played a wrong extra note, for example 196 Hz and 234 Hz in program 40, JR's Lead.
- **Cause:** during the glide, the K2000 system writes the place of the next sample (loop, end, start) and a rate for it. The engine read the place only when a voice started, but used the new rate.
- **Correction:** a write to the low word of the start (register 0x02) while the voice runs moves the voice to the new sample at once. The next rate counts at once too, without a glide from the old one. Noise is left alone.
- **In the new engine:** the control part finds the key range at each 20 ms step of the glide. The volume in the header of the new sample does not count, only the volume in the keymap. The first note of a glide begins with the sample of the key where the pitch starts.
- **Evidence:** a recording of a K2000 with OS 3.87. After the correction, almost every third of an octave is within about 1 dB. A comparison by ear with that K2000 agreed.
- **Tests:** `tests/engines_test.cpp`, "the second sample"; `tests/synth_test.cpp`, "a portamento goes from one sample to the next one, in tune", and 13 scenes in `tests/synth_scenes.h`.

## 3. Filter between the words of a sample

- **Error:** the highest treble of a sample was too bright, most of all in noise.
- **Cause:** the filter of the sample chip was not known. K2000 Reborn has a clean one, a guess of its author.
- **Correction:** a filter 12 words wide, with the response measured on a K2000. The weights are a sum of 15 cosines; the numbers are in `makeFilter()` in `calvin.cpp`.

| Frequency (1 = half the rate of the words) | 0.1 | 0.2 | 0.3 | 0.4 | 0.5 | 0.6 | 0.66 | 0.74 | 0.82 | 0.9 | 0.98 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| K2000, dB | 0.3 | 0.5 | 0.3 | -0.2 | -0.4 | 0.1 | 0.25 | -0.8 | -3.0 | -7.2 | -13.5 |

- **Evidence:** recordings of a K2000 with OS 3.87: the harmonics of program 199 at four pitches, and the white noise of program 196 at three rates. All are on one curve. The mean difference in the treble above 4 kHz went from 1.2 to 0.2 dB in program 196, from 0.8 to 0.25 dB in program 199 and from 0.7 to 0.4 dB in program 111.
- **Second check:** a recording that was not used for the measurement, program 84, Acoustic Guitar, keys 31 to 108. At the start of the notes, the mean difference above 12.5 kHz went from 2.8 to 2.0 dB. Below 10 kHz it stayed at 0.2 to 0.4 dB. In program 69, Marimba, from 5 to 10 kHz, it went from 1.2 to 0.5 dB. The rest at the very top may be the analog output of the K2000; it is not corrected.
- **Limit:** below about -100 dB the recording has only its own noise, so false tones that weak could not be compared.
- **Test:** `tests/chip_filter.h`, for both engines.

## 4. The effects unit runs during a silent load

- **Error:** after some setups, every later sound had the effect of an earlier one.
- **Cause:** K2VAST and KurzFiler let the K2000 run without sound while they load. The effects unit stood still during that time, and then got all messages at once. Its processor crashed.
- **Correction:** `Fx::pass()` keeps its processor running during the load.
- **K2000 Reborn** has no silent load, so its effects unit never stands still.
- **Evidence:** found by comparing K2VAST with K2000 Reborn, `tests/reborn`.

## Corrections of the new engine only

These are in `synth`, which the other projects do not have. The present engine is right in all of them, because the original K2000 system does this work there. Found in step 4 by comparing all factory layers with the original system, pull request 6.

- **Fine Hz of an oscillator (PCH page):** it was missing. The original uses half of the value, at most 19 cents.
- **Enable of a layer by a key number:** key 60 was outside a range that starts at 60.
- **A key without a sample:** the layer plays when one of its functions makes a sound, such as SINE.
- **Very short and flat envelope segments:** some of them are one step of 20 ms longer.
- **AMPENV as a control source:** 0 only while a natural envelope is at its full level.
- **LF oscillator with a range past its scale** (program 60, Industry Set, layer 25): the range stays at 1000 Hz. The present engine already did this, and a recording of a K2000 agrees with it.
- **Layers of one note** begin in steps of about 2 ms, not all together. This changes how two layers with almost the same pitch beat.

These were found in step 5, after Leonardo heard a difference in the reverb of program 22, Klicomp tree. The reverb was right, but the sound that went into it was not:

- **Start of a note with a shaper:** in the original, the functions work one time with the values of the note before its sample begins. 2PARAM SHAPER makes a constant from silence, so its note begins with a click. In the new engine this click was missing, and so were up to 10 dB of the treble of a short note.
- **LP2RES:** the original also limits the two products inside this filter, not only their sums. This is heard when a loud and sudden sound goes into it.
- **Notes of a chord** begin one after the other too, in the same steps of about 2 ms as the layers. Four keys of a program with two layers need about 10 ms.

## Found while the effects were measured (step 5)

No correction was needed. The present engine runs the original effects unit, and the new engine (`synth/effects.cpp`) does the same as that unit. Keep these facts for the other projects:

- **Times:** a delay, a pre-delay or a decay time is 9/8 of the time on the display. A delay of 500 ms gives echoes every 562.5 ms. The K2000 has the same echoes in the recordings of programs 88 and 118.
- **EQ and Dry as the source of a chorus, a flange or a delay:** the unit does the opposite of what the display of the K2000 says. K2VAST shows the names as the K2000 does. This was not checked with a K2000.
- **Wet/dry mix:** 50% is not two times half of the volume. Both sides are 3 dB down there, and from 44% down the dry sound is at its full volume.
- **Parameters A and B:** a source moves a value through its whole range. The delay feedback has one more step, which holds the sound for ever, as `RepeatHold` does. In "EQ, Flange, Delay" the flange delay goes up to 60 ms, although the display ends at 10 ms.
- **Bypass** as parameter A or B changes nothing that can be heard.
- **Not taken over:** if the next program has the same effect, the original unit keeps the values that A and B moved before. The new engine begins with the values of the effect. The new engine is also silent sooner: the old effect goes away in 120 ms, and the new one begins without a rest of the old sound.

## Open questions about the present engine

Nothing was changed for these.

- `NOISE+` in block 3 together with `! AMP` in block 4 gives a whistle in place of noise (program 194, Gremlin Group, layers 15 and 16). A recording of a K2000 with OS 3.87 (effect on) shows that the whistle is real:
  - **Keys G1 to A#1:** the present engine agrees, within about 3 dB in the thirds of an octave from 1 to 16 kHz.
  - **Keys D#1 to F#1:** the K2000 plays a rough tone that moves around 2.75 kHz. The present engine plays a clean, steady tone at 2526 Hz. The cause is not known.
  - **New engine:** it makes plain noise there, which is wrong. It reports the combination until it can make the whistle.
- Algorithm 19 without a function in block 1 or 2 makes a strange sound. No factory program has it, and it was not checked with a K2000.

## Changes that are not corrections

These are also in `engine/src`, but the other projects do not need them for the right sound:

- `f47b660`: outputs in mono, and only the left side to the effect, for the Master page of K2VAST.
- `sampleRoom`, `midiWaiting`, `quiet` and `midiGap` in `k2/machine.h`: fast loading. KurzFiler has them too.

## Checked with a K2000, no correction needed

Recordings of OS 3.87 agree with the present engine in: pitch, steps of the velocity, envelopes, attacks from the first millisecond on (program 69), the decay of plucked notes (program 84), tremolo, distortion (programs 89 and 131, from soft to loud) the reverb down to the noise of the recording (program 118), and the speed and depth of the chorus (program 88). Programs 40, 102, 199, 111, 84, 69 and 196 were compared too. The recordings themselves have about 20% of the right channel in the left one. That comes from the analog path, so the pan of the engines stays as it is.
