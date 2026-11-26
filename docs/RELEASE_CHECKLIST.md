# Release readiness checklist

**English** | [Deutsch](RELEASE_CHECKLIST.de.md)

Assessment base: accepted standalone production commit `3de45babe949c77eedd865426b9ebec344a2a4e7` with embedded Pattern Lab source `bfa4897b68017b1eb8b10f898057428999686ba3`, public repository history through `8511b70`, and curated documentation from `cb78af2`. This checklist does not approve publication or choose a new license.

## 1. Completed product and public-repository groundwork

- [x] **Standalone U1/U2 functional acceptance PASS** on `3de45ba`: FIX2.01–FIX2.04 PASS and FIX2.05 PASS within the logged scope.
- [x] Accepted package `TB3-Standalone-Editor-0.1.0-3de45ba.zip` has SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`; ZIP test and all 23 internal checksums passed.
- [x] Public hardware-acceptance summary is retained unchanged in [U2_MANUELLE_ABNAHME.md](U2_MANUELLE_ABNAHME.md).
- [x] Productive application code and the accepted Pattern Lab bundle are unchanged.
- [x] Public repository contains only the product and curated public documentation; no private Git history was imported.
- [x] No private Swiss Army Knife project, raw diagnostic archive, internal packaging script or DopeRobot graphic asset was added.
- [x] Download link and personal JC/Dope Robot acknowledgement from `8511b70` are preserved in both README files.
- [x] English and German feature reference, user guide, build guide and troubleshooting reflect the accepted U2 behavior and the public CMake configuration.
- [x] Existing AGPLv3 decision and copyright are documented; no new project-license decision was made.
- [x] DopeRobot attribution links to the public resource page and remains separate from official Roland sources.
- [x] Preact's MIT notice is present in `THIRD_PARTY_NOTICES.md` and `licenses/preact-LICENSE.txt`.
- [x] Changelog and public acceptance report are current.

## 2. Publication boundaries resolved by this repository

- **Private history:** not imported. The public repository starts from the curated product history instead of exposing older internal artifacts.
- **Diagnostic evidence:** raw session logs and capability exports remain outside the public repository; the public U2 summary records the relevant results and limitations.
- **Generator source:** the accepted package already includes `pattern-lab-generator-source-bfa4897.zip`, so a separate public generator repository is not required for the corresponding-source distribution. Verify that this archive remains attached to the release package.
- **DopeRobot graphics:** not included. Factual textual attribution and the public Dope Robot link are used instead.
- **Legacy tools:** Java/Maven and Swiss Army Knife sources are not active build targets or dependencies of this public product.
- **Packaging:** the accepted U2 package and `source/BAUEN.txt` are the references for this release. No new build or packaging run is required for the documentation update.

## 3. Actual remaining release-readiness issues

| ID | Issue | Current evidence | Required resolution |
|---|---|---|---|
| R1 | **Clean-machine runtime test missing** | The accepted U2 package passed its internal checks, but there is no recorded start on a machine without preinstalled WebView2/VC++ runtime. | Test the complete accepted package on the supported clean Windows target: normal start, Pattern Lab and missing-WebView fallback. Record OS/runtime details. |
| R2 | **Current U2 screenshots missing** | All curated images are historical: S2 Performance layouts and an older Pattern Lab diagnostics view. | Capture priority-1 images in [SCREENSHOTS.md](SCREENSHOTS.md) on the accepted U2 build and revalidate captions/links. Historical images are labeled and are not presented as current UI. |
| R3 | **Download status must be updated after publication** | The preserved `8511b70` text correctly says the ZIP is not yet publicly available. A separate `v0.1.0` draft is prepared for later publication. | Immediately after the release is published, change the README download status to the actual available state and verify the release asset URL/hash. Do not claim availability before that step. |

R1 and R2 are documentation/acceptance gaps, not evidence of a defect in the accepted product. R3 is a required post-publication documentation update, not a reason to create another release.

## 4. Disclosed limitations, not current acceptance blockers

- **Title-bar delay:** documented non-acceptance-blocking UI issue.
- **Earlier reconnect observation:** `distortion-drive 0 → 109` on S1 `29e2331` was read-only with no outgoing write and remains unexplained. U2 Disconnect/Reconnect acceptance passed, but the old observation is not declared root-caused or fixed.
- **Generator V5 musical validation:** technical tests and U2 functional acceptance do not prove broad musical usefulness of the distance model.
- **Clock evidence:** outgoing `F8` is not individually logged. Acceptance rests on manual hardware observation and software tests.
- **SMF target:** export writes source A, even when playback B is selected.
- **VST3 productization:** a separate later phase, not a replacement for or blocker of the accepted standalone product.

## 5. License and attribution review

The existing project decision uses **AGPLv3** for the standalone editor, VST3 and Pattern Lab. `LICENSE.md` contains the license text and copyright `(C) 2026 AndyPost`.

Before the already prepared release is published, verify that its package still contains:

- `LICENSE.md` and `THIRD_PARTY_NOTICES.md`;
- exact editor and generator corresponding-source archives;
- unmodified JUCE source and license;
- Preact package and MIT notice;
- WebView2 NuGet package, LICENSE and NOTICE;
- Release x64 MSVC runtime DLLs and their notice;
- `source/BAUEN.txt`, `RELEASE_INFO.txt` and `SHA256SUMS.txt`.

Roland manuals in `docs/primary/` are ignored deliberately and are not redistributed. DopeRobot's document is cited as a technical source; citation does not by itself grant rights to redistribute the source PDF or related artwork. No DopeRobot graphic is included in this public repository.

The archived Java/Maven/Bitwig extension is not part of this product build. If it is ever published separately, it needs its own dependency and package review.

## 6. Public versus internal material

Public product documentation includes:

- `README.md`, `README.de.md`, `CHANGELOG*.md`, `LICENSE.md`, `THIRD_PARTY_NOTICES.md`, `licenses/`;
- `docs/FEATURES*`, `USER_GUIDE*`, `BUILD*`, `TROUBLESHOOTING*`, `SCREENSHOTS*`, `RELEASE_CHECKLIST*`, `U2_MANUELLE_ABNAHME.md` and curated `docs/screenshots/`;
- required product source and protocol references after review.

Kept outside the public repository:

- private history and development/evidence artifacts;
- raw session logs and capability exports;
- internal packaging scripts and machine-specific paths;
- DopeRobot graphics with unconfirmed redistribution rights;
- build outputs and the accepted ZIP itself as an unnecessary duplicate repository artifact.

This is a publication boundary, not permission to delete preserved internal evidence.

## 7. Final checks for this documentation update and the prepared release

- [x] Fetch and fast-forward `origin/main` through `8511b70`; no force-push or private-history merge.
- [x] Preserve the download section and personal JC/Dope Robot acknowledgement.
- [x] Keep productive code, Pattern Lab bundle, accepted ZIP and hardware acceptance unchanged.
- [x] Adapt build instructions to the public CMake options and hash-checked WebView2 download.
- [x] Check bilingual structure, Markdown links/anchors, release hashes and public file set without running builds or hardware tests.
- [ ] Publish the existing `v0.1.0` draft separately through the designated human workflow; do not create another GitHub release for this documentation commit.
- [ ] Verify the published asset is exactly `TB3-Standalone-Editor-0.1.0-3de45ba.zip` with SHA-256 `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`.
- [ ] Update the README download status after publication and verify the Releases link.
- [ ] Replace historical screenshots and complete the clean-machine test when the required environment is available.

## 8. Evidence references

- Accepted public U2 report: [U2_MANUELLE_ABNAHME.md](U2_MANUELLE_ABNAHME.md)
- Accepted package SHA-256: `460247bdb1d6136c6f7d65f73dbeb1af0314156230da2bddcb30b418af5a9a24`
- Pattern bundle identity/hashes: `assets/pattern-lab/BUNDLE.md`
- Third-party inventory: `THIRD_PARTY_NOTICES.md`
- Current product/delivery limitations: `OFFENE-PUNKTE.md`
