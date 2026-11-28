# Third-party notices

Der Editor bezieht die folgenden Komponenten aus öffentlichen, fest gepinnten Quellen. Die Produktlizenz bleibt AGPLv3; die Lizenzen der jeweiligen Fremdkomponenten bleiben zusätzlich wirksam.

## JUCE 9.0.2

- Verwendung: Standalone-Editor und UI-Tests
- Quelle: https://github.com/juce-framework/JUCE/tree/9.0.2
- Fixierter Upstream-Commit: `72782788ce18c2d4d760b28e0921d6ffc6431102`
- Lizenz: AGPLv3 oder kommerzielle JUCE-Lizenz; dieses Projekt verwendet ausdrücklich den **AGPLv3**-Weg
- Copyright: Raw Material Software Limited und Mitwirkende
- Die vollständigen Lizenztexte einschließlich der von JUCE mitgelieferten Drittkomponenten befinden sich im beim Build bezogenen JUCE-Quellbaum.

## Preact 10.29.8

- Verwendung: kompiliert im versionierten Pattern-Lab-Bundle `assets/pattern-lab/assets/index-*.js`
- Quelle: https://github.com/preactjs/preact/tree/10.29.8
- Lizenz: MIT
- Copyright: Jason Miller und Mitwirkende

```text
The MIT License (MIT)

Copyright (c) 2015-present Jason Miller

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Microsoft WebView2 SDK 1.0.3485.44

- Verwendung: statischer WebView2-Loader des Standalone-Editors unter Windows
- Öffentliche Quelle: NuGet `Microsoft.Web.WebView2` 1.0.3485.44
- SHA-256 des NuGet-Pakets: `bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e`
- Lizenz: BSD-style-Lizenz der Microsoft Corporation; vollständiger Text in `LICENSE.txt` des beim Build bezogenen Pakets
- Die Microsoft Edge WebView2 Runtime ist eine separate Windows-Systemkomponente und wird von diesem Repository nicht ausgeliefert.

## Microsoft Visual C++ Runtime (Windows-Paket)

Die benötigten Release-x64-Laufzeit-DLLs stammen aus dem Visual-Studio-2019-Redistributable und liegen neben der Anwendung. Es handelt sich nicht um Debug-DLLs oder Build-Werkzeuge. Der Hinweis steht im Paket unter `licenses/Microsoft-VC-Runtime.txt`.

Referenz zur anwendungslokalen Bereitstellung: https://learn.microsoft.com/en-us/cpp/windows/walkthrough-deploying-a-visual-cpp-application-to-an-application-local-folder?view=msvc-170

## Reverse-Engineering-Attribution

Die klar als `RE/Extended` gekennzeichneten LFO-/VCF-Erkenntnisse stammen aus **Dope Robot – Unofficial TB-3 MIDI Sysex Implementation v1.4.1 (23.08.2024)**, veröffentlicht auf der [Dope-Robot-TB-3-Ressourcenseite](https://www.doperobot.com/tb3.html). Diese inoffizielle Quelle wird nicht als Roland-Dokumentation dargestellt. Die Attribution bleibt zusätzlich in den Protokollquellen und `REFERENCES.md` erhalten.

Die Pattern-Pufferadressen, Fünfblockstruktur und Einzel-Step-Formen wurden zusätzlich aus **Dope Robot Editor 2.21** verifiziert. Die Original-Paneldatei und ihre Grafiken werden nicht weiterverteilt; das Produkt verwendet eine eigene Implementierung mit sachlicher Quellenangabe.
