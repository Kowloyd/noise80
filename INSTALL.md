# Instalacija NOISE-80

Zatvori DAW prije kopiranja, a poslije ga pokreni i pusti da ponovo skenira pluginove.

## macOS

Raspakuj zip fajlove i kopiraj:

| Fajl | Folder |
| --- | --- |
| `NOISE-80.component` (Logic, GarageBand) | `~/Library/Audio/Plug-Ins/Components` |
| `NOISE-80.vst3` (ostali DAW-ovi) | `~/Library/Audio/Plug-Ins/VST3` |
| `NOISE-80.app` (bez DAW-a) | `/Applications` |

Plugin nije potpisan Apple nalogom, pa ga macOS u početku blokira. U Terminalu pokreni:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/NOISE-80.component
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/NOISE-80.vst3
xattr -dr com.apple.quarantine /Applications/NOISE-80.app
```

Komanda uklanja Appleovu provjeru za ta tri fajla. Koristi je samo za verziju iz svog repozitorijuma.

## Windows

1. Raspakuj preuzeti zip.
2. Kopiraj cijeli folder `NOISE-80.vst3` u `C:\Program Files\Common Files\VST3`. Windows će tražiti dozvolu administratora.
3. Otvori DAW i pusti da ponovo skenira pluginove.

`NOISE-80.exe` se pokreće bez DAW-a i može da se svira mišem ili tastaturom. Zvučnu kartu i MIDI klavijaturu biraš pod **Options**.

Fajlovi nisu potpisani komercijalnim sertifikatom, pa Windows pri prvom pokretanju `NOISE-80.exe` može prikazati upozorenje SmartScreen. Za verziju iz svog repozitorijuma izaberi **More info → Run anyway**.

## Linux

Kopiraj cijeli folder `NOISE-80.vst3` u `~/.vst3`.
