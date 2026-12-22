# NOISE-80

Polifoni sintisajzer sa dva sloja u kojem je jedini izvor zvuka šum. Verzija 0.4.1.

**Stanje:** završena je Faza 4 (efekti i plugin). Svi testovi prolaze na Linuxu, uključujući učitavanje gotovog VST3 fajla. macOS i Windows verzije još nisu kompajlirane. Pravi GUI i preseti dolaze kasnije. Do tada plugin prikazuje listu svih parametara.

## Build preko GitHuba

Build se nikad ne pokreće sam. Kad ga želiš: **Actions → Build NOISE-80 → Run workflow**. Pravi macOS (VST3, AU, Standalone), Windows (VST3, Standalone) i Linux (VST3, Standalone) verziju, pokreće sve testove, `auval` i `pluginval`. Gotovi fajlovi su na dnu stranice tog pokretanja, pod **Artifacts**. Uputstvo za instalaciju je u `INSTALL.md`.

## Build na svom računaru

Potrebni su CMake 3.22 ili noviji i Xcode, Visual Studio 2022 ili GCC/Clang. JUCE 9.0.7 se preuzima sam.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DNOISE80_INSTALL_AFTER_BUILD=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`-DNOISE80_BUILD_PLUGIN=OFF` pravi samo DSP i njegove testove, bez JUCE-a.

## Raspored koda

| Folder | Sadržaj |
| --- | --- |
| `Source/DSP` | Zvuk: šum, tonalna banka, filteri, glasovi, efekti, `Engine`. Bez JUCE-a |
| `Source/Parameters` | `ParameterDefinitions` je jedina lista svih 248 parametara. `ParameterState` je povezuje sa DAW-om |
| `Source` | `PluginProcessor` i privremeni `PluginEditor` |
| `Tests` | DSP, motor, efekti, procesor i učitavanje gotovog VST3 |

## Pravila za izmjene

- ID parametra se nikad ne mijenja. `Tests/parameter_ids.txt` je zamrznuta lista, a novi parametri idu na kraj svoje grupe i u tu listu.
- Redoslijed izbora (izvori šuma, odredišta modulacije i slično) je dio sačuvanih projekata. Novi se dodaju samo na kraj.
- `PLUGIN_CODE` i `PLUGIN_MANUFACTURER_CODE` se ne mijenjaju, inače DAW više ne prepoznaje plugin u starim projektima.
- Ništa što se poziva iz `processBlock` ne alocira memoriju, ne čita fajlove i ne zaključava.
- `Engine` radi na 44,1 ili 48 kHz sa 2x oversamplingom u nelinearnim dijelovima, a viši sample rate se dobija na izlazu. Kasni oko 0,7 ms i to prijavljuje DAW-u.
- Nema oscilatora. Test `dsp_tonal` gasi šum i provjerava da ton nestane.

## Licenca

Plugin koristi JUCE 9 pod licencom AGPLv3.
