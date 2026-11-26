# Screenshot inventory and shot list

**English** | [Deutsch](SCREENSHOTS.de.md)

All images in `docs/screenshots/` are real application captures copied from the repository's recorded layout evidence. No interface mockups or synthetic screenshots are used.

## Included images

| File | View and source | Status/caveat |
|---|---|---|
| [performance-normal-e756039.png](screenshots/performance-normal-e756039.png) | Performance, normal mode, 1600×759, S2 commit `e756039`; from `artifacts/S2/final/e756039/layout-normal/view-0/requested-1600.png` | **Historical S2.** Accepted U2 adds the global transport row and refined controls. Offline values are unknown; replace with an accepted U2 capture. |
| [performance-mini-e756039.png](screenshots/performance-mini-e756039.png) | Performance/Mini navigation, normal mode, 900×759, same source/commit | **Historical S2.** Replace with current U2 Mini including `GO/ST` and `PN`. |
| [pattern-lab-diagnostics-3c6e193.png](screenshots/pattern-lab-diagnostics-3c6e193.png) | Pattern Lab start screen, diagnostics build `3c6e193`, 1700×699; from `artifacts/G3/a2/3c6e193/layout-pattern-lab-final/requested-1700.png` | **Historical.** Inspector, local Panic/Reload, hardware-release checkbox and duplicate WebView transport are not representative of current normal mode. Replace for release. |

Older private VST3 evidence images are not included in the public repository and are not reused in the README.

## Capture conventions for replacements

- Use the exact release candidate and record its commit/EXE SHA-256 in the evidence note.
- Prefer 1600×900 outer-window captures for Full layout and 900×900 for Mini examples; keep a consistent scale within a series.
- Use normal mode for user-facing images unless the section explicitly documents diagnostics.
- Load meaningful, redistributable example data. Do not expose private patch names, user folders, port identifiers or other personal/local information unless intentionally cleared for publication.
- Show `–` only when the purpose is to explain unknown values. Feature screenshots should generally show a completed read and real values.
- Use PNG, descriptive lowercase filenames and relative Markdown links. Do not overwrite an evidence image to imply a different commit; add the replacement and update captions.
- Keep original acceptance captures under `artifacts/` unchanged. The curated files here are presentation copies.

## Required before public release

Priority 1 images are needed for a complete user-facing release page. Priority 2 images complete the reference guide.

| Priority | Proposed filename | Exact view and desired content |
|---:|---|---|
| 1 | `performance-connected.png` | Current normal-mode Performance after identity confirmation and completed read; meaningful values, visible trust lines and confirmed `TB-3` chip. |
| 1 | `pattern-lab-variant.png` | Accepted U2 normal-mode Pattern Lab with a redistributable 16-step source A, generated candidate B, changed-cell highlighting, distance bars, direct editor controls, zone/seed controls and global (not duplicate) transport. Replace the historical diagnostics image. |
| 1 | `global-transport.png` | Global transport row showing source selector with TB-3/A/B and, for TB-3 internal, the truthful `START GESENDET · UNBESTÄTIGT` state; companion context from Pattern Lab. |
| 1 | `sound.png` | Current Sound view with official oscillator/mixer/Decay/Volume values read from the device. |
| 1 | `effects-dynamic.png` | Current Effects view with a selected effect such as Delay or EQ showing renamed dynamic slots and valid ranges. |
| 1 | `library-compare.png` | Library with a non-private saved patch, tags/Favorite, Complete/Partial label and a meaningful patch/working/trust comparison. |
| 1 | `device-connected.png` | Normal Device view with selected example-safe port names, confirmed identity, completed read status and Extended Layer off. |
| 2 | `pattern-lab-masks.png` | Source with layer lock and steps 13–16 selected, plus target-distance/mask feedback. |
| 2 | `pattern-lab-neuinterpretation.png` | Neuinterpretation selected and the Schichttausch selector open or clearly visible; experimental warning shown. |
| 2 | `pattern-lab-fremd.png` | Fremd result with DNA-constrained generation and experimental note; no claim of musical validation. |
| 2 | `pattern-lab-history.png` | Several kept nodes, Undo/Redo controls, a branch and operator log. |
| 2 | `pattern-lab-import-assumptions.png` | Imported MIDI with Importannahmen expanded; use a redistributable clip and no local path. |
| 2 | `extended-layer.png` | Sound with Extended warning/on state and manually read LFO/VCF values, including the safety panel. Make read-only versus Retrigger-writable status clear. |
| 2 | `pattern-lab-mini.png` | Current Mini Pattern Lab with wrapped native toolbar and usable content at the minimum supported layout. |
| 2 | `diagnostics.png` | Explicit diagnostics-only Inspector/MIDI Monitor/capability view, clearly labeled as `--diagnostics`; sanitize paths and raw data. |
| 3 | `receive-complete.png` | Completion dialog after a successful Receive with safe example patch name and no private path. |
| 3 | `recovery-conflict.png` | Trust conflict/reconnect comparison demonstrating retained intent without implying an automatic write. |

## Final visual check

After replacing images, verify every README/user-guide link on GitHub, confirm that no historical image is presented as current, and compare visible labels with the final application build. Do not mark the shot list complete merely because placeholder files exist.
