# Release readiness checklist — v0.3.0

**English** | [Deutsch](RELEASE_CHECKLIST.de.md)

Assessment base: standalone 0.3.0 with binary origin commit `d541cec63f0b601e3997092e5c55bd8902eb0fb6` and embedded Pattern Lab source `bfa4897b68017b1eb8b10f898057428999686ba3`. The existing public history on `main` is retained. This checklist does not replace the owner's final approval and makes no new licensing decision.

## 1. Product scope completed

- [x] R1 safe preset management: independent IDs, checked Save/Save As, confirmed replacement, Trash/Restore, Rename/Duplicate and metadata.
- [x] R2 PRM/A/B workflows, including the corrected direct step guide without backup and the separately guarded PRM export.
- [x] The existing five-block SysEx transfer remains unchanged; historical SYSEX-P6 results stay bound to their original run and are not presented as a new hardware test.
- [x] English and German README, feature reference, user guide, build/troubleshooting documentation, changelog and release notes describe version 0.3.0.
- [x] Download links target tag `v0.3.0` and the ZIP/checksum assets, without embedding a self-referential ZIP hash in the tracked README.

## 2. Public repository boundaries

- [x] Only standalone application sources, shared product code, software tests and public user/developer documentation are included.
- [x] No internal VST3 or Swiss Army Knife sources, controller/handoff files, raw hardware reports, session logs, internal packaging scripts or development-status artifacts are added.
- [x] No executable, DLL, release ZIP or other build output is tracked in Git.
- [x] `build/`, `artifacts/` and other local output directories remain ignored.
- [x] The public history is extended through a normal commit; no force-push and no private-history merge are used.
- [x] DopeRobot graphics and Roland source PDFs are not redistributed. Factual attribution and public source links remain.

## 3. Verified release package

Asset name: `TB3-Standalone-Editor-0.3.0-rc-d541cec63f0b.zip`.

- [x] The already verified build application is retained byte-for-byte.
- [x] The package contains `PatternLab/`, Release x64 VC++ runtime DLLs, licenses, bilingual user guides, release notes, changelog and `SHA256SUMS.txt`.
- [x] The original internal editor-source archive is replaced by an archive of the cleaned public standalone source commit.
- [x] `source/` also contains the pinned generator, JUCE, Preact and WebView2 material plus `BAUEN.txt`.
- [x] `RELEASE_INFO.txt` distinguishes binary origin commit from public source commit and contains no private build paths.
- [x] Verified package evidence: 20/20 CTests, 27/27 offline self-tests on the build application and 27/27 on the extracted package application.
- [x] ZIP CRC/path checks and all 30 internal SHA-256 entries pass after public-source replacement.
- [x] The ZIP SHA-256 sidecar file is generated from the final asset rather than embedded in it.

## 4. License and corresponding-source review

The existing project decision uses **AGPLv3** for the standalone editor and Pattern Lab. `LICENSE.md` contains the license text and copyright `(C) 2026 AndyPost`.

The package must retain:

- `LICENSE.md`, `THIRD_PARTY_NOTICES.md` and `licenses/`;
- the exact public standalone editor-source archive and generator source;
- unmodified JUCE source and license;
- Preact package and MIT notice;
- WebView2 NuGet package, LICENSE and NOTICE;
- Release x64 MSVC runtime DLLs and their notice;
- `source/BAUEN.txt`, `RELEASE_INFO.txt` and `SHA256SUMS.txt`.

## 5. Remaining approval and publication steps

- [ ] Review the final local commit, public file list and release assets.
- [ ] Obtain the owner's explicit approval for external publication.
- [ ] Fast-forward `origin/main` to the reviewed local commit without force-push.
- [ ] Push the annotated local tag `v0.3.0`.
- [ ] Create the GitHub release `TB-3 Standalone Editor 0.3.0` with the prepared bilingual notes.
- [ ] Upload only the final ZIP and its `.zip.sha256` sidecar as release assets.
- [ ] Download both published assets and verify their hashes and the README release links.

## 6. Documented non-blocking follow-ups

- Clean-machine behavior without preinstalled WebView2/VC++ runtime remains untested.
- Current screenshots remain pending; existing images are explicitly labeled historical.
- The known title-bar delay, SMF source-A behavior and other product limits remain documented in `OFFENE-PUNKTE.md`, the README and user guide.

## 7. References

- Release notes: [../RELEASE_NOTES.md](../RELEASE_NOTES.md) / [../RELEASE_NOTES.de.md](../RELEASE_NOTES.de.md)
- Pattern bundle identity/hashes: [../assets/pattern-lab/BUNDLE.md](../assets/pattern-lab/BUNDLE.md)
- Third-party inventory: [../THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)
- Current product/delivery limitations: [../OFFENE-PUNKTE.md](../OFFENE-PUNKTE.md)
