# MIX AURA AUTO TUNE 007

Real-time vocal pitch correction plugin (VST3, Windows x64) — C++17, JUCE 8, CMake. Pitch correction only: no effects.

## Controls
- **Retune Speed** (0–400 ms): how fast notes snap to the target.
- **Humanize**: keeps natural vibrato/expression around each note.
- **Flex-Tune**: the further a note is from the target, the less it is corrected (lets intentional bends through).
- **A4 Reference** (420–460 Hz): tuning reference (e.g. 432 / 440 / 442).
- **Key / Scale**: define allowed notes. **Detect Key**: click, sing/play the song, click **Apply Key**.
- **Allowed notes keyboard**: click keys to enable/disable notes (switches scale to Custom).
- **Bypass**: latency-aligned A/B against the original voice (also exposed as the host bypass).
- IN/OUT meters, central meter showing sung note, corrected note, cents and Hz.

## DSP
`Source/PitchDetection` (YIN) → `Source/PitchCorrection` (scale quantizer, corrector, TD-PSOLA shifter that preserves timbre) → `Source/DSP/TuneEngine`.
Latency ≈ 27 ms, reported to the host. Offline tests: `tests/OfflineTest.cpp` (37 checks).

## Build (Windows 10/11)
Requires Visual Studio 2022 (Desktop C++), CMake ≥ 3.22, Git.
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release
```
Output: `build/AutoTune007_artefacts/Release/VST3/MIX AURA AUTO TUNE 007.vst3` and `.../Standalone/MIX AURA AUTO TUNE 007.exe` (test app). CI also runs pluginval and builds `MIX_AURA_AUTO_TUNE_WINDOWS.zip`, checking the VST3 bundle and binary before uploading it. A `v*` tag publishes the package as a GitHub Release asset.

## Install in FL Studio
Copy the `.vst3` to `C:\Program Files\Common Files\VST3\`, then Options → Manage plugins → Find plugins. Insert on the vocal track's mixer slot.

## GitHub Actions
`.github/workflows/build-windows.yml` first validates and uploads a source bundle from Ubuntu, then downloads it to a safe temporary directory on Windows to build and test the x64 plugin. CI validates the VST3 with pluginval and verifies the contents of `MIX_AURA_AUTO_TUNE_WINDOWS.zip` before uploading it as an Actions artifact. Pushing a `v*` tag also publishes the ZIP on a GitHub Release.

## Updating
Edit sources, bump `VERSION` in CMakeLists.txt, rebuild, run tests, replace the `.vst3` (FL Studio closed).

## Versao 2.0 - Atualizacao profissional
- Correcao natural: sem cortes entre silabas (correcao mantida em pausas curtas, retorno suave), filtro mediano contra erros de oitava, detector YIN com fallback para voz soprosa e gate em -60 dB.
- Controles: Key, Scale, Auto Key, Speed, Note Transition, Correction Amount, Humanize, Formant, Vibrato, Flex-Tune, Range, Reference Tuning, Input Gain, Output Gain, Bypass, Monitor (Corrigido / Original / Delta) e Scale Notes.
- 12 tonalidades (C, C#, D, Eb, E, F, F#, G, Ab, A, Bb, B) e 15 escalas: Chromatic, Major, Minor, Harmonic/Melodic Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, pentatonicas, Blues, Whole Tone e Custom.
- Auto Key com indice de confianca, tom alternativo e aviso de sinal com acompanhamento/acordes.
- Nova interface: medidor de afinacao, grafico de pitch original x corrigido, teclado de notas, medidores IN/OUT.

## Licenciamento
Veja LICENCIAMENTO.md (configurar ANTES de compilar para venda).
