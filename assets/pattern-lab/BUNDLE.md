# Pattern Lab release bundle (U2-FIX, offline)

Source: Pattern Generator V5 @ `bfa4897b68017b1eb8b10f898057428999686ba3`. The release output is versioned in this directory; the generator source repository is not an editor build input.
Build: `npm run build:release` (TypeScript check plus Vite release build, no sourcemap). No network URLs (only XML namespace strings). Generator algorithms are unchanged. Source A and candidate B are directly editable in the existing pattern view and are persisted independently. Playback belongs to the native global transport (TB-3, A or B); the WebView has no duplicate transport or MIDI clock. A sent TB-3 Start is shown as unconfirmed because the device provides no playback-state acknowledgement.

| File | SHA-256 |
|---|---|
| index.html | 79ecd2680b6f37ca242d840e24a56717cf21df282e4f9b112700fced4d36238b |
| assets/index-BxWggFXZ.js | bc37e61af72c12e001ace1b85acaf0df6d999b9cc87bd3b76a719289e80ace61 |
| assets/index-BRamgqj3.css | 7cbc16f3dc2863e115541d9025199d4a7137f718edcad6575c288d9b8e990ba2 |

Staged by CMake POST_BUILD next to the exe as `PatternLab/`, served only via the WebView2 resource provider.
