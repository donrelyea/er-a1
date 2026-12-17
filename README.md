# ER-A1

ER-A1 is a two-part analog-modeling instrument for macOS and Windows, inspired by the Korg Electribe EA-1 (1999).

Not affiliated with, endorsed by, or sponsored by Korg Inc. Korg and Electribe are trademarks of their respective owners.

It builds as a universal (arm64 + x86_64) VST3, AU, and standalone app on macOS, and as an x64 VST3 and standalone app on Windows.

A fresh instance is a MIDI instrument. Both parts play the notes a host sends,
and the internal step sequencer stays off until you turn it on. That is the
setup Reason needs: Reason records, cuts, and pastes on its own note lane, and
it does not accept MIDI output from a VST plugin.

The voice model is documented in [docs/HARDWARE_NOTES.md](docs/HARDWARE_NOTES.md).

## Downloads / Testing

Public macOS and Windows builds are on the latest GitHub Release. Testers can
download them without a GitHub account:

<https://github.com/donrelyea/er-a1/releases/latest>

- `ER-A1-macOS-universal.zip` is the universal (arm64 + x86_64) VST3, AU, and
  standalone app. Install steps are in the next section. That zip is signed
  and notarized when the Apple signing secrets are set; otherwise it is
  unsigned, and the quarantine notes below apply.
- `ER-A1-Windows-x64.zip` is the 64-bit VST3 and standalone. Copy the
  `ER-A1.vst3` folder to `C:\Program Files\Common Files\VST3\`, then rescan
  plug-ins in the DAW. `INSTALL-WINDOWS.txt` in the zip has the same steps.
  `ER-A1.exe` is the standalone app and can run from any folder.

Pull requests run `.github/workflows/macos.yml` and
`.github/workflows/windows.yml` (Release build, unit tests, and pluginval at
strictness 5). Pushing a `v*` tag runs `.github/workflows/release.yml`, which
publishes both zips on that release. You can also run the release workflow by
hand and pass an existing `v*` tag.

## Install

macOS steps are below. Windows steps are in Downloads / Testing above.

The GitHub Actions artifact `ER-A1-macOS-universal` is a zip of:

- `ER-A1.vst3`
- `ER-A1.component`
- `ER-A1.app`

Unzip it and copy the bundles into the user plug-in folders:

```bash
cp -R ER-A1.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R ER-A1.component ~/Library/Audio/Plug-Ins/Components/
```

The standalone app can live in `/Applications` or anywhere else.

### Unsigned builds and quarantine

CI signs and notarizes only when the repository secrets `MACOS_CERT_P12_BASE64`,
`MACOS_CERT_PASSWORD`, `APPLE_API_KEY_P8_BASE64`, `APPLE_API_KEY_ID`,
`APPLE_API_ISSUER_ID`, and `APPLE_TEAM_ID` are all present. Otherwise the
artifact is unsigned. macOS marks files downloaded from the browser or from
GitHub with a quarantine flag, and a host will then refuse to load the plug-in.

Clear it on the VST3 (and the AU, if you use it):

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/ER-A1.vst3
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/ER-A1.component
```

Then rescan plug-ins in the host. Do not commit certificates or passwords into
this repo. The signing script reads them from the environment and deletes its
temporary keychain when it finishes.

## Reason

Reason Studios loads a VST3 instrument as a rack device. It will not take MIDI
from the plug-in, so ER-A1 does not pretend to be a MIDI source. You play it
from Reason's note lane, and you automate it from Reason's automation lanes.

1. Install `ER-A1.vst3` as above and rescan. In Reason, create an instrument
   and choose **ER-A1**. It appears as a rack device with a note lane.
2. Leave **Play Mode** on **MIDI**. That is the default. The step sequencer
   does not run, so recording, cutting, and pasting on the Reason lane is the
   whole performance.
3. **Layer** is the default MIDI route. Every note on the lane plays both
   parts, whatever channel Reason uses for that lane. Draw a line, hit play,
   and you should hear the two-part stack.
4. **Split** sends channel 1 to part 1 and channel 2 to part 2. Use it when
   the two parts should be independent. Set the note channel in Reason's tool
   window, or use two lanes. The **Layer Channel** box (All, or a single
   channel) applies only while Layer is selected.
5. Notes, note-offs, overlapping notes, and portamento follow the part:
   - A note-on starts the voice. The filter envelope restarts.
   - A note-off closes the amp. The release is a few milliseconds, because the
     original amp is a gate, not a long ADSR.
   - A new note that overlaps the one already held does not restart the filter
     envelope. Pitch moves to the new note. That is the legato behaviour.
   - **Portamento** slews every new pitch when the knob is above zero, including
     after a gap. Turn it up to hear glide. The hardware glide is this knob,
     not a per-note MIDI message.
   - **Bend** follows pitch-bend messages, over the Bend range knob.
   - **Velocity** is ignored at 0, which matches the original. Raise the Vel
     knob if a Reason velocity lane should change the level.
6. Every knob is a host parameter. In Reason, automate **Part 1 Cutoff**,
   **Part 2 Resonance**, **Master**, and the rest from an automation lane.
   The panel shows one part at a time. Part Select only changes which knobs
   you are looking at. Both parts keep their own parameters, so a lane can
   move Part 2 while the panel is showing Part 1. Double-click a knob to
   return it to its default.
7. The step sequencer and the MIDI drag area are optional.
   - Set Play Mode to **Seq** or **Both**, then run Reason's transport. The
     pattern locks to Reason's tempo and position. **Both** plays the pattern
     and the lane on the same monophonic part, so the latest note wins.
   - If Reason is stopped, press **Play** on the panel. That starts the
     pattern on the Tempo knob. **Stop** ends it. Space does the same thing
     when the panel has keyboard focus.
   - Reason still cannot receive MIDI from the device. To get the current
     pattern onto a Reason lane, drag **Drag Part 1**, **Drag Part 2**, or
     **Drag Both** onto the lane. Part 1 lands on MIDI channel 1 and part 2
     on channel 2, with the pattern tempo written into the file. **Save .mid**
     writes the same both-parts file if you would rather not drag. Dropped
     notes play back through the instrument in MIDI mode. Set Portamento if
     the phrase should slide. Accent steps are stored as a higher velocity;
     raise Vel if you want to hear that.

Factory programs change the two sounds and the stored pattern. They do not
switch you out of MIDI mode or start the sequencer.

## Panel

The faceplate is the light blue-gray layout of that generation of groovebox:
dark knobs, step keys with LEDs, and a part select. **ORIG** lights while the
part knobs still match the loaded factory program.

Step keys edit the pattern for the selected part. Click a key to toggle its
trigger and select it. Double-click clears it back to a rest on C4. The note
and gate sliders, Accent, and Glide edit the selected step. Pages 1–4 cover
up to 64 steps. Length sets how many of those pages play. **Keys** turns the
same sixteen buttons into a little keyboard for the selected part, so the
standalone app can be played without a MIDI controller.

Motion records one knob of movement per part. Choose the target, set Motion to
Smooth or Trig Hold, and the pattern stores a value per step. Smooth connects
them. Trig Hold picks up the value when that step triggers. Motion only runs
while the sequencer is running.

## Factory programs

Seventeen programs, including Init. They cover saw and octave basses, detuned
saws, a sync lead, fifths, a sub, distortion, ring modulation, a slow flange,
a pulse stack, the decimator, an acid slide with glide steps, short blips,
cross-mod, a tempo delay, and a two-bar filter motion sweep. Init is the
default stack: saw on part 1, square an octave up on part 2, sequencer loaded
but not running.

Short renders of several of those programs are in `demos/`. Panel shots are in
`docs/screenshots/`.

## Build

JUCE 9.0.6 is fetched by CMake. You need a C++17 compiler and CMake 3.22 or
newer. The macOS CI build uses Ninja. The Windows CI build uses the Visual
Studio generator and MSVC.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

On macOS the release build used in CI is universal:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --parallel 3
```

On Windows, from a Visual Studio developer prompt or any shell where CMake can
see MSVC:

```bat
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Pass `-DERA1_JUCE_PATH=/path/to/JUCE` to use a local JUCE 9.0.6 checkout
instead of the download.

`ERA1Render` writes the demo WAVs (`./build/ERA1Render --demos demos`).
`ERA1Shot` writes a panel PNG. pluginval is not vendored; CI downloads it.

The macOS workflow is `.github/workflows/macos.yml`. It builds the universal
binaries, runs the unit tests, renders demos, and runs pluginval at strictness
5. The artifact is `ER-A1-macOS-universal`. The Windows workflow is
`.github/workflows/windows.yml`. It builds Release x64, runs the unit tests,
and runs pluginval at strictness 5. The artifact is `ER-A1-Windows-x64`.
Tagged releases are published by `.github/workflows/release.yml`.

## License

ER-A1 is free software under the [GNU Affero General Public License v3.0](LICENSE).
You can redistribute it and change it under the terms of that license. JUCE
9.0.6 is used under its AGPLv3 option for open source: CMake downloads it at
build time, and it is not vendored in this repository. Third-party notes are
in [LICENSES.md](LICENSES.md).
