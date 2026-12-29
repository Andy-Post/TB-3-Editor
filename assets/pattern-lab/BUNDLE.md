# Pattern Lab release bundle (U2-FIX, offline)

Source: Pattern Generator V5 @ `31256096d11db0c425a34c4d0c8e625189ea8577` (generator branch `main`). This commit contains the BPM field fix for UX-007 F-02 (only complete values from 40 to 300 are handed on) and reproduces the files below byte for byte. The bundle was first built from `bfa4897b68017b1eb8b10f898057428999686ba3` plus `tools/pattern-lab/ux007-f02-bpm-input.patch`; the patch is kept as a record and must not be applied again. Future bundle builds start from generator `main`. The release output is versioned in this directory; the generator source repository is not an editor build input.
Build: `npm run build:release` (TypeScript check plus Vite release build, no sourcemap). No network URLs (only XML namespace strings). Generator algorithms are unchanged. Source A and candidate B are directly editable in the existing pattern view and are persisted independently. Playback belongs to the native global transport (TB-3, A or B); the WebView has no duplicate transport or MIDI clock. A sent TB-3 Start is shown as unconfirmed because the device provides no playback-state acknowledgement.

| File | SHA-256 |
|---|---|
| index.html | d2e088af117c1bff8f2888ed93796ef60c4648b2492a93c815c8104b15a6a6cf |
| assets/index-B1mBFXl5.js | cf66719174dc0390bfeb672d5d5d8ac5abb1dc8abcf07726cc79c9b733e61c41 |
| assets/index-BRamgqj3.css | 7cbc16f3dc2863e115541d9025199d4a7137f718edcad6575c288d9b8e990ba2 |

Staged by CMake POST_BUILD next to the exe as `PatternLab/`, served only via the WebView2 resource provider.
