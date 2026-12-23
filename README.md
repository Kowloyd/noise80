# NOISE-80

Polifoni sintisajzer sa dva sloja u kojem je jedini izvor zvuka šum. Verzija 1.0.0.

**Stanje:** sve faze su završene. Windows i Linux verzije su kompajlirane i testirane. macOS verzija još nije kompajlirana.

## Build preko GitHuba

Build se nikad ne pokreće sam. Kad ga želiš: **Actions → Build NOISE-80 → Run workflow**. U polju **Which version to build** biraš Windows, macOS, Linux ili sve. Build pravi VST3 i Standalone (na Macu i AU), pokreće sve testove, `pluginval` i na Macu `auval`. Gotovi fajlovi su na dnu stranice tog pokretanja, pod **Artifacts**. Uputstvo za instalaciju je u `INSTALL.md`.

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
| `Source/Presets` | `FactoryBank.inc` je fabrička banka u čitljivom obliku. Tu su i korisnički preseti, Random i Lock |
| `Source/GUI` | Panel, kontrole, preset browser i `HorizonDisplay`. Pozadina je tvoja fotografija, smanjena na 48 x 50 tačaka |
| `Source` | `PluginProcessor` i `PluginEditor` |
| `Tests` | DSP, motor, efekti, procesor i učitavanje gotovog VST3 |

## Pravila za izmjene

- ID parametra se nikad ne mijenja. `Tests/parameter_ids.txt` je zamrznuta lista, a novi parametri idu na kraj svoje grupe i u tu listu.
- Redoslijed izbora (izvori šuma, odredišta modulacije i slično) je dio sačuvanih projekata. Novi se dodaju samo na kraj.
- `PLUGIN_CODE` i `PLUGIN_MANUFACTURER_CODE` se ne mijenjaju, inače DAW više ne prepoznaje plugin u starim projektima.
- Ništa što se poziva iz `processBlock` ne alocira memoriju, ne čita fajlove i ne zaključava.
- `Engine` radi na 44,1 ili 48 kHz sa 2x oversamplingom u nelinearnim dijelovima, a viši sample rate se dobija na izlazu. Kasni oko 0,7 ms i to prijavljuje DAW-u.
- Nema oscilatora. Test `dsp_tonal` gasi šum i provjerava da ton nestane.

## Panel

- **Gore UPPER, dole LOWER**, a traka svjetla između njih pokazuje spektar zvuka.
- **Ladica na dnu:** klavijatura, matrica modulacije, aftertouch, sviranje, efekti, Ring Modulation i Random.
- **Kontrole:** povlačenje mijenja vrijednost, dvoklik je vraća na početnu, a desni klik nudi upis broja i Lock.
- **Klik na ime preseta** otvara browser sa pretragom.
- Prozor se povećava i smanjuje povlačenjem donjeg desnog ugla.

## Preseti

- **Fabrički:** 100 zvukova u 10 kategorija. Mijenjaju se u `FactoryBank.inc`, a način pisanja je objašnjen na vrhu tog fajla. Greške u banci prijavljuje test `presets_bank`.
- **Korisnički:** po jedan `.n80preset` fajl, na Macu u `~/Library/Audio/Presets/Noise80/NOISE-80`, a na Windowsu u `%APPDATA%\Noise80\NOISE-80\Presets`. Cijela banka se izvozi kao `.n80bank`.
- **Preset ne mijenja** glavnu glasnoću, štim i MPE postavke.
- Program `noise80_preset_demo` snima sve fabričke presete u jedan WAV.

## Licenca

Plugin koristi JUCE 9 pod licencom AGPLv3.
