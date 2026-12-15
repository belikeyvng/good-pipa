# Good Pipa

Physical-modelling pipa instrument (VST3) by PressPray Audio. JUCE 8 + CMake.

## Build on GitHub
1. Push this folder to a GitHub repository (branch `main`).
2. Open the **Actions** tab - the workflow **Build Good Pipa** runs on every push (or press *Run workflow*).
3. When it is green, open the run and download the artifact **GoodPipa-Windows** (a zip).
4. Unzip and copy the folder `Good Pipa.vst3` into `C:\Program Files\Common Files\VST3\`.
5. In FL Studio: *Options > Manage plugins > Find plugins*, then add **Good Pipa** from the plugin list.

To publish a download on GitHub Releases, push a tag such as `v0.3.0` - the zip is attached automatically.

## Local build (optional)
    cmake -S . -B build -A x64
    cmake --build build --config Release

## Playing it
Keyswitches (articulations) sit on the lowest keys, C0 to C#1 (FL Studio naming, middle C = C5):

| Key | Articulation | Key | Articulation |
|---|---|---|---|
| C0  | Pluck      | F#0 | Slide Down |
| C#0 | Muted      | G0  | Bend Back  |
| D0  | Harmonic   | G#0 | Push Bend  |
| D#0 | Tremolo (hold the key) | A0 | Vibrato |
| E0  | Sweep (play chords) | A#0 | Gliss (overlap notes) |
| F0  | Slide Up   | B0  | Legato (overlap notes) |
| C1  | Slap       | C#1 | Soft |

Playable range: A2 to E6 (notes 45-100, FL Studio names A3 to E7).
Mod wheel: slide size (2-12 semitones), push-bend size and vibrato depth.
Sustain pedal and pitch wheel (+/-2 semitones) are supported. Notes held in Gliss/Legato mode must overlap.

## Licence note
JUCE is free for small commercial use under its Personal licence (splash screen, revenue limit) and otherwise needs a paid
licence or GPL. Check https://juce.com/get-juce before selling this plugin.
