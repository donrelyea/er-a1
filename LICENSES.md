# Licenses

## ER-A1

Copyright Don Relyea. The application source in this repository (synth,
sequencer, UI, tests, and build scripts) is released under the GNU Affero
General Public License v3.0. The full license text is in [LICENSE](LICENSE).

## JUCE

ER-A1 is built with [JUCE 9.0.6](https://juce.com). JUCE is not vendored here.
CMake downloads it at configure time, or you can pass `-DERA1_JUCE_PATH` to a
local checkout.

This public project uses JUCE under its AGPLv3 option for open source. The
program as a whole, including the JUCE portions linked into a build, is
distributed under the GNU Affero General Public License v3.0. See the
[JUCE license](https://juce.com/legal/juce-9-licence/) for the upstream terms.

## Sounds

Every factory sound is synthesized in `Source/Synth/Voice.cpp`. There are no
sampled waveforms and no recordings taken from another instrument.

The oscillators use the public polyBLEP band-limiting technique for saw and
square. Triangle is a low-harmonic wave. The filter is an original nonlinear
four-pole ladder with a cutoff-dependent resonance ripple. Delay, chorus, and
distortion are original.

## Other tools

- pluginval, used only in CI, is GPL. It is downloaded at build time and is
  not linked into ER-A1.
- The macOS workflow uses GitHub Actions, CMake, Ninja, ccache, and ffmpeg.
- The Windows workflow uses GitHub Actions, CMake, and MSVC.
