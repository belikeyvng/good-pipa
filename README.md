# Good Pipa

**A physical-modelling Chinese pipa for your DAW (digital audio workstation).**
Made by PressPray Audio with JUCE 8 and C++.

Good Pipa does not play back recordings. We simulate the instrument itself: a vibrating string, a nail that pulls and
releases it, a wooden soundboard that rings, and the small human accidents (finger thumps, squeaks, uneven timing) that
make a real player sound like a person. Think of it as building a tiny virtual pipa and then playing it, instead of
taking photographs of one.

> **Status: v0.3 (first plugin build).** The sound engine is complete and tested with measurements, but the body
> resonances and fret buzz are still first-guess values that need calibrating against real pipa recordings. See
> [Known limitations](#known-limitations-and-roadmap).

---

## Contents

1. [Install](#1-install)
2. [Quick start](#2-quick-start)
3. [Playing it: range, keyswitches, controllers](#3-playing-it)
4. [Articulations in detail](#4-articulations-in-detail)
5. [Knob reference](#5-knob-reference)
6. [Presets](#6-presets)
7. [How the sound is made](#7-how-the-sound-is-made)
8. [Project layout](#8-project-layout)
9. [Building and the update workflow](#9-building-and-the-update-workflow)
10. [Troubleshooting](#10-troubleshooting)
11. [Known limitations and roadmap](#known-limitations-and-roadmap)
12. [Licence notes](#licence-notes)

---

## 1. Install

**From a GitHub build**

1. Open the repository's **Actions** tab and click the latest green run of **Build Good Pipa**.
2. Under **Artifacts**, download **GoodPipa-Windows** and unzip it.
3. Copy the folder `Good Pipa.vst3` into `C:\Program Files\Common Files\VST3\` (Windows asks for admin permission).
4. The zip also contains `Good Pipa.exe`, a standalone version for quick testing without a DAW.

**FL Studio**

1. *Options > Manage plugins*, then **Find plugins** (a verify scan is fine).
2. Find **Good Pipa** in the plugin database and add it to your favourites if you like.
3. Open it from *Add > Good Pipa* in the channel rack.

Good Pipa is a 64-bit VST3 (Virtual Studio Technology 3) instrument. It works in any host that loads VST3.

---

## 2. Quick start

1. Load Good Pipa on a channel and open its piano roll.
2. Play notes in the white/black key range from **A3 to E8** (FL Studio naming, see below). They sound as **Pluck**.
3. Put a short note on one of the **green keys at the very bottom (C0 to C#1)** to switch articulation. For example C0
   is Pluck and D#0 is Tremolo. The setting stays until you change it.
4. Try the preset menu at the top, then turn **Strike**, **Twang** and **Human** to taste.

**Note names.** FL Studio calls middle C "C5". All names in the plugin and in this document use that convention.
Standard (scientific) naming is one octave lower, so FL's A3 is the standard A2.

---

## 3. Playing it

### Playable range

| | MIDI (Musical Instrument Digital Interface) note | FL Studio name | Standard name |
|---|---|---|---|
| Lowest note | 45 | A3 | A2 |
| Highest note | 100 | E8 | E7 |
| Keyswitch zone | 0 to 13 | C0 to C#1 | C-1 to C#0 |

Notes between 14 and 44, and above 100, are ignored. On the plugin's keyboard they are drawn grey.

### Keyswitches

A keyswitch is a note outside the playing range that selects *how* the following notes are played, like a player
changing right-hand technique without touching the notes.

| Key | Articulation | Chinese label | Hold or overlap needed? |
|---|---|---|---|
| C0  | Pluck      | 单弹 | no |
| C#0 | Muted      | 闷音 | no |
| D0  | Harmonic   | 泛音 | no |
| D#0 | Tremolo    | 轮指 | hold the key; the roll runs while it is down |
| E0  | Sweep      | 扫弦 | play chords |
| F0  | Slide Up   | 上滑 | no |
| F#0 | Slide Down | 下滑 | no |
| G0  | Bend Back  | 回滑 | no |
| G#0 | Push Bend  | 推弦 | no |
| A0  | Vibrato    | 揉弦 | no |
| A#0 | Gliss      | 滑音 | overlap notes (second note pressed before the first is released) |
| B0  | Legato     | 连音 | overlap notes |
| C1  | Slap       | 拍弦 | no |
| C#1 | Soft       | 托弹 | no |

You can also click an articulation button on the screen. The articulation is a normal plugin parameter, so it can be
automated in your DAW. If you press a keyswitch, the button follows.

> The Chinese labels have not been checked by a native speaker yet. Please review them before release.

### Controllers

| Control | What it does |
|---|---|
| Pitch wheel | Bends every sounding string by up to +/- 2 semitones |
| **BEND** strip (left of the keyboard) | Same as the pitch wheel; springs back to centre when released |
| Mod wheel (CC1) | Slide size (2 to 12 semitones), Push Bend size (1 to 4 semitones) and Vibrato depth |
| Sustain pedal (CC64) | Keeps strings ringing after key-up until the pedal is released |
| CC123 / CC120 | All notes off / all sound off |

(CC means "continuous controller", the numbered MIDI messages sent by wheels, pedals and knobs.)

---

## 4. Articulations in detail

| Articulation | What happens |
|---|---|
| **Pluck** | A normal nail stroke. Strength follows velocity; the nail itself is shaped by **Pick**, **Strike** and **Brightness**. |
| **Soft** | Fingertip instead of nail: softer, rounder, noticeably quieter, much less strike. |
| **Muted** | Palm-muted. Decay is about 14 times shorter and the highs are cut hard. |
| **Harmonic** | Flute-like touch tone: very little high content, shorter ring, plucked at the string's midpoint. This is an approximation; true harmonics (choosing the string and node) are on the roadmap. |
| **Tremolo** | While the key is held, the plugin plays the five-finger roll: a repeating cycle of five strokes. Stroke 1 is the strongest; each finger differs slightly in strength, contact point, hardness and push direction. The roll starts a little slower, fades in over about 0.35 s, and its timing wanders slowly (like a real hand) instead of jittering randomly. Occasional weak "ghost" strokes appear when **Human** is up. Speed comes from **Trem Rate**. Each stroke re-plucks the *same live string*, so the ring-over sounds natural. |
| **Sweep** | Chords are strummed instead of struck together. Notes arriving within 40 ms of each other are spread 16 ms apart, each a little softer, in the order the host sends them. |
| **Slide Up / Slide Down** | Pluck, wait 0.30 s, then glide up or down by the slide size over **Slide Speed** and stay there. A faint string squeak is added while the finger moves. |
| **Bend Back** | Like Slide Up, then hold about 0.7 s, then return to the original pitch. |
| **Push Bend** | A quick push of 1 to 4 semitones (mod wheel) and a return. Its timing scales with **Slide Speed** (400 ms is the reference). |
| **Vibrato** | Finger vibrato at about 5.5 Hz. It begins 0.2 s after the pluck and grows over 0.45 s. Depth is 0.22 semitones, up to 0.72 with the mod wheel. |
| **Gliss** | If another note is still held, the *sounding string* glides to the new pitch over **Slide Speed** with no new pluck. If nothing is held, it plays as a normal pluck. |
| **Legato** | Overlapping notes become hammer-ons (new note higher, tap at 55% of the velocity) or pull-offs (new note lower, tap at 30%) with an 8 ms glide. |
| **Slap** | Percussive: maximum nail edge, strong soundboard knock, short decay. |

**Gesture notes always finish.** Slides, Bend Back and Push Bend finish their whole movement before the string is
damped, even if you release the key early. The **Release** knob then takes over.

---

## 5. Knob reference

Seventeen knobs in three groups. All of them can be automated and are saved with your project. Double-click a knob to
reset it.

### Tone

| Knob | Range (default) | What it does |
|---|---|---|
| **Brightness** 音色 | 0 to 100% (70%) | Overall high-frequency content. Narrows the nail pulse (brighter attack) and moves the string's high-frequency damping corner. |
| **Twang** 铮鸣 | 0 to 100% (55%) | The pitch "flick" of a hard pluck (the string tightens, then settles) and the amount of fret buzz. A separate knob from Strike on purpose. |
| **Metal** 钢弦 | 0 to 100% (70%) | 0 = nylon-like, 100 = steel-like. Higher values let the highs ring longer and stretch the overtones slightly, which adds the bell-like edge. |
| **Pick** 义甲 | 0 to 100% (75%) | Nail hardness: soft fingertip to hard plectrum. Also sets how sharply the nail releases the string. |
| **Strike** 打击 | 0 to 100% (60%) | The knock of the nail on the wood: the transient at the start of each note. |

### Body

| Knob | Range (default) | What it does |
|---|---|---|
| **Thin** 清透 | 0 to 100% (60%) | Removes low-mid boom from the soundboard and raises the low cut (20 Hz up to 140 Hz). Higher = thinner, more focused, "recorded dry" feel. |
| **Resonance** 共鸣 | 0 to 100% (40%) | How long the soundboard's resonances ring. |
| **Soundboard** 箱体 | 0 to 100% (45%) | How much of the soundboard's sound is mixed in. |
| **Sympathy** 共振 | 0 to 100% (25%) | Sympathetic ringing: the other strings hum along when your notes share overtones with them. |
| **Hall** 混响 | 0 to 100% (0%) | A simple stereo reverb (JUCE's built-in one). Off by default so the raw instrument stays raw. |

### Playing

| Knob | Range (default) | What it does |
|---|---|---|
| **Sustain** 余韵 | 0.3x to 3.0x (1.0x) | Multiplies the natural ring time of the strings. |
| **Pluck Pos** 拨位 | Bridge to Neck ("Near bridge") | Where along the string the nail plucks. Near the bridge is thin and nasal, near the neck is rounder. |
| **Release** 止音 | 0.05 to 3.0 s (0.35 s) | How quickly a string is damped after key-up. |
| **Trem Rate** 摇速 | 4 to 24 Hz (14 Hz) | Speed of the Tremolo roll. |
| **Slide Speed** 滑速 | 30 to 1000 ms (400 ms) | Duration of slides, glissandos and bends. |
| **Human** 人感 | 0 to 100% (50%) | All the human imperfection (see below). |
| **Output** 音量 | -24 to +6 dB (0 dB) | Master level. |

### What "Human" changes

At 0% every note is identical and exactly on the grid. As it goes up we add, per note:

- small random lateness (up to 10 ms at 100%; notes are never played early, so the plugin has no latency)
- tiny pitch errors (about 1.5 cents at 50%; a cent is a hundredth of a semitone)
- velocity, pluck position, nail hardness, strike and push-direction variation
- a soft finger thump when a fretted (non-open-string) note is pressed
- string squeak during slides
- in Tremolo, slower timing drift and occasional ghost strokes

---

## 6. Presets

Use the arrows or the menu at the top. A preset only sets the knobs; it never changes the articulation.

| Preset | Character |
|---|---|
| **Steel Pick** | The default: bright steel strings, firm nail, thin and focused. |
| **Nylon Soft** | Warmer and rounder, softer attack, a little more body. |
| **Bright Solo** | Brightest and sharpest; short pluck position, quick release. |
| **Dry Studio** | Very thin and dry, light body, short release; sits easily in a mix. |
| **Warm Room** | More body and sympathy, longer ring, some hall. |
| **Percussive Bite** | Maximum nail and strike, short ring, fast tremolo. |

---

## 7. How the sound is made

This section is for anyone who wants to understand or change the engine. All of it lives in `Source/PipaEngine.h`.

### One string

A string is a **delay line in a loop**. Imagine a pulse running along the string, bouncing off both ends, and coming
back: the time for one round trip sets the pitch. Each trip it passes through:

- a **low-pass filter**: high overtones die faster than low ones, as in a real string
- a chain of **allpass filters**: a stiff string's overtones are slightly higher than exact multiples, which gives the
  bell-like "metal" character (the **Metal** knob)
- **tension modulation**: a hard pluck stretches the string, so the pitch flicks up and then settles (the **Twang** knob)
- a **fret-buzz** effect: when the string swings wide it shortens slightly on a contact point and adds sizzle

Each note uses **two copies** of this loop, nearly the same pitch, standing for the string's two vibration directions.
Their slow beating and two-stage decay add realism. We keep the detune very small (0.3 cents) so the sound stays focused.

### The nail

The pluck is a short pulse: it **rises slowly** (nail pulling the string) and **falls very fast** (the release). That
fast edge is what gives the bright, metallic bite. We also add a comb filter that models *where* on the string the pluck
happens (**Pluck Pos**), plus a burst of bright scrape noise.

### The wood

A separate **strike burst** (short, damped, wood-like ringing tones plus a click) goes straight into the soundboard, and
fretted notes add a soft low **thump**. The **soundboard** itself is a bank of 15 resonators.

> The resonator frequencies are a physics-based placeholder. A real pipa's body has its own fingerprint, which we plan
> to measure.

### Four strings and eight channels

A pipa has four strings tuned **A2, D3, E3, A3** (standard naming). Each note is assigned to the highest open string at
or below its pitch, and the plugin has eight string channels for polyphony:

- pressing the **same note again** re-plucks the live string (this is what makes rolls sound right)
- a different note on a string keeps only about 15% of the old vibration, like a finger moving to a new fret
- a re-pluck of the same pitch keeps about 70%
- if all eight channels are in use, the oldest held note is taken

### Sympathetic strings

Four extra "twin" strings, one per real string, are driven by the **other** strings' sound and feed the soundboard. When
overtones line up (A2 and A3 share many), they hum along. The connection is one-way by design, so it can never run away
into feedback.

---

## 8. Project layout

```
good-pipa/
|-- CMakeLists.txt              build definition (fetches JUCE 8.0.9 automatically)
|-- README.md                   this file
|-- .gitignore
|-- .github/workflows/build.yml GitHub Actions build for Windows
`-- Source/
    |-- PipaEngine.h            all sound: strings, nail, soundboard, sympathetic strings
    |-- Params.h                the 17 knobs, 14 articulations, 6 presets (single source of truth)
    |-- PluginProcessor.h/.cpp  MIDI handling, articulation logic, tremolo, human variation, state saving
    `-- PluginEditor.h/.cpp     the user interface
```

**Where to change things**

| I want to... | Edit |
|---|---|
| Change a knob's default, range or label | `Params.h` (`kKnobs`) |
| Add or edit a preset | `Params.h` (`kPresets`, same order as `kKnobs`) |
| Rename an articulation label | `Params.h` (`kArts`) |
| Change what an articulation does | `PluginProcessor.cpp` (`startNote`, `tremRun`) |
| Change the sound itself | `PipaEngine.h` |
| Change the look | `PluginEditor.cpp` (colours at the top of `PluginEditor.h`) |

> **Once the plugin is released, do not rename a knob `id` in `Params.h`.** The id is how saved projects find the
> setting. Renaming one silently resets that knob in every song that used it. New knobs can be added freely.

---

## 9. Building and the update workflow

### The normal loop (GitHub does the building)

Every update follows the same steps:

1. Replace the changed files in your local copy of the repo.
2. In a terminal inside the repo folder:
   ```
   git add .
   git commit -m "Short note about what changed"
   git push
   ```
3. Open the **Actions** tab. The run **Build Good Pipa** starts by itself (about 5 to 10 minutes).
4. Green tick: download **GoodPipa-Windows** from the run's **Artifacts** and install it as in [section 1](#1-install).
5. Red cross: open the run, copy the red error lines and send them to whoever is helping (me).

You can also start a build without a code change with **Run workflow** on the Actions page.

### Making a release

1. Raise the version in `CMakeLists.txt` (`project(GoodPipa VERSION 0.3.0 ...)`).
2. Commit and push.
3. Tag and push the tag:
   ```
   git tag v0.3.1
   git push origin v0.3.1
   ```
   The zip is attached to a GitHub Release automatically.

Build artifacts (the downloadable zips) are kept by GitHub for 90 days by default. Releases are kept permanently.

### Building on your own computer (optional)

You need CMake 3.22 or newer and Visual Studio 2022 with the "Desktop development with C++" workload.

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

The plugin is produced under `build/GoodPipa_artefacts/Release/VST3/`.

### Technical notes

- Windows builds use the static runtime, so the plugin needs no Visual C++ redistributable on the user's machine.
- The source files contain Chinese text, so the compiler is told to read them as UTF-8 (`/utf-8` in `CMakeLists.txt`).
- The audio code never allocates memory while playing (no hidden stalls in the audio thread).
- The plugin identifiers are `Prpa` (manufacturer) and `Gpip` (plugin). Do not change them after release, or hosts
  will treat it as a different plugin.

### Adding macOS later

JUCE builds the same project on a Mac. When we need it, a second job on `macos-latest` in `build.yml` (with
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`) produces a universal VST3. For distribution outside your own machines,
macOS plugins must also be code-signed and notarised.

---

## 10. Troubleshooting

| Problem | What to try |
|---|---|
| Plugin does not appear in FL Studio | Check the folder is exactly `C:\Program Files\Common Files\VST3\Good Pipa.vst3`, then run **Find plugins** again with *verify* on. |
| Silence when playing | Make sure notes are in the range A3 to E8 (FL naming); notes below that and the green zone do nothing. Check the **Output** knob. |
| Chinese labels show as boxes | The machine lacks a Chinese-capable system font. Windows normally has one; please report the system and version. |
| Windows SmartScreen warns about `Good Pipa.exe` | The build is not code-signed yet. The VST3 itself is not affected. |
| Build is red on GitHub | Open the failed run, expand the failing step, and copy the lines containing `error`. |
| Articulation did not change | A keyswitch must be a *note-on* on C0 to C#1. If the plugin is on a track with MIDI filtering, check it passes those keys. |
| Gliss/Legato just plucks | The first note must still be held when the second one starts. |

---

## Known limitations and roadmap

**Limitations in v0.3**

- The soundboard resonances and fret buzz are physics-based first guesses, not yet calibrated against real recordings.
- **Harmonic** and **Muted** are approximations of the real techniques.
- The output is a mono instrument spread to stereo by the Hall only; there is no stereo miking model yet.
- The tuning menu at the top right is a placeholder with one entry (A D E A).
- Pitch wheel range is fixed at +/- 2 semitones.
- Windows only for now.
- The Chinese labels still need a native-speaker review.

**Roadmap**

1. Calibrate against real pipa recordings: body resonances, decay times, buzz and attack.
2. True harmonics (string and node choice) and better muting.
3. Room, mic-position and soundboard effects.
4. Per-string stereo placement and a mic-distance control.
5. Additional tunings; selectable pitch-wheel range.
6. macOS build, installer and code signing.

---

## Licence notes

- Good Pipa is (c) PressPray Audio. All rights reserved unless you decide otherwise.
- The plugin is built with **JUCE**. JUCE's free Personal licence covers small commercial use with a splash screen and
  a revenue limit; otherwise a paid licence or open-sourcing under the GPL is required. **Check the current terms at
  https://juce.com/get-juce before selling Good Pipa.**
- VST is a trademark of Steinberg Media Technologies GmbH.
