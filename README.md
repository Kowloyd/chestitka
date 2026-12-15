# CHESTITKA! — Granular Delay | Pitch Shifter
### by fifty**ONE**³ · VST3 / AU / Standalone · Windows, macOS (Apple Silicon + Intel), Linux

![CHESTITKA!](docs/screenshot.png)

CHESTITKA! snima ulazni zvuk u bafer, sjecka ga na kratka zrna (grains) i pušta ih sa kašnjenjem,
unazad, transponovana ili razbacana po stereo slici. Inspirisano granularnim pedalama poput Red Panda
Particle; zvuk, kod i dizajn su naši.

---

## Novo u v1.4

- **Novi GUI 1100 × 760**: antracit faceplate (boutique pedala + studijski procesor), naslov Montserrat
  ExtraBold, hardverski displej za presete, metalni prekidači i footswitch-evi, tanke bež / terakota linije,
  logo i fifty**ONE**³ dolje u sredini.
- **MONO / STEREO** metalni prekidač (pravi DSP, bez klikova pri prebacivanju).
- **LO CUT / HI CUT** na wet signalu (12 dB/okt, glatke promjene).
- **SYNC** metalni prekidač (FREE / SYNC), 14 notnih vrijednosti uključujući triole i punktirane.
- **MIDI LEARN** dugme, MIDI IN / OUT, Program Change.
- **20 fabričkih preseta + USER banka**: save, overwrite, rename, delete.
- **Zoom 50–150 %** (dugme SIZE ili povlačenje ugla), pamti se.
- **Ispravljeno**: tekst koji je iskakao iznad knobova (bili su to tooltip opisi). Tooltip-ova više nema.
- **Ispravljeno**: bool parametri se uvijek tačno vraćaju iz projekta (pronašao pluginval).

---

## Kontrole

| Sekcija | Kontrola | Šta radi |
|---|---|---|
| **TIME** | DELAY | Odakle iz prošlosti se uzimaju zrna, 1 ms – 2,5 s. Uz SYNC: notna vrijednost (1/32 … 1/1, T = triola, . = punktirana). |
| | GRAIN | Veličina zrna, 5–500 ms. |
| | DENSITY | Zrna u sekundi, 0,5–80. GRAIN lampica treperi uz svako zrno. |
| | FREE / SYNC | Metalni prekidač: slobodno vrijeme ili tempo DAW-a (prati promjene tempa, radi i kad je transport zaustavljen). |
| **PITCH** | PITCH | ±12 polutonova (u RANDOM PITCH i PITCH LFO modu je to opseg). |
| | MOD | Zavisi od moda (tabela ispod). |
| | QUANTIZE | Free, Semitones, Octaves, Oct + 5th, Major, Minor Pent., Intervals. |
| **FEEDBACK** | FEEDBACK | Ponavljanja; skroz desno = beskonačno (meki limiter). |
| | TONE | Low-pass u feedback petlji. |
| | FEEDBACK TYPE | Reprocess · Post · Ping-Pong · Grain Repeat. |
| **FILTER** | LO CUT | High-pass na wet signalu, 20 Hz (OFF) – 1 kHz. |
| | HI CUT | Low-pass na wet signalu, 1 kHz – 20 kHz (OFF). |
| **OUTPUT** | BLEND | Dry / wet, equal-power. |
| | SPREAD | Nasumičan stereo raspored zrna. |
| | MONO / STEREO | MONO: (L+R)/2 na oba kanala, zrna u sredini. STEREO: L i R odvojeno, sa stereo slikom. |
| **MODE** | 8 modova | Random · Density · LFO · Random Pitch · Reverse · Detune · Pitch Density · Pitch LFO |
| dolje | FREEZE | Zamrzava bafer; zrna nastavljaju da sviraju zarobljeni zvuk. |
| | ON | Bypass sa „trails"; DAW-ov bypass koristi isti parametar. |
| | GRAINS displej | Uživo prikazuje zrna: koliko su daleko u prošlosti (x), visinu tona (y) i jačinu. |

Dupli klik na knob vraća podrazumijevanu vrijednost.

| Mod | MOD dugme |
|---|---|
| Random | koliko su zrna razbacana |
| Density | udio „labavih" zrna (0 = glatko) |
| LFO | brzina LFO-a (0,05–8 Hz) |
| Random Pitch | vjerovatnoća da je zrno transponovano |
| Reverse | razbacanost |
| Detune | širina detune-a (do ±40 centi) |
| Pitch Density | tekstura (0 = čist pitch shifter) |
| Pitch LFO | brzina LFO-a (arpeđo) |

---

## Preseti

- Klik na **displej**: meni sa FACTORY i USER bankom, Save, Save As, Rename, Delete i Open folder.
- **BANK** prebacuje između FACTORY i USER banke; **< >** listaju unutar banke.
- **SAVE**: user preset se prepisuje, a fabrički se snima pod novim imenom u USER banku.
- Displej pokazuje **EDITED** kad promijeniš preset i **SAVED** kad snimiš.
- User preseti su fajlovi u `Documents/fiftyONE3/CHESTITKA/Presets/` (`.chestitka`), lako ih je kopirati i dijeliti.
- MONO / STEREO, FREEZE i ON nisu dio preseta (to su podešavanja rutiranja i nastupa), ali se čuvaju u projektu.
- Fabrički preseti su i u DAW-ovoj listi programa.

---

## MIDI

**MIDI LEARN:** klikni dugme MIDI LEARN (prsten zasvijetli), klikni kontrolu, pa pomjeri knob ili pritisni
dugme na kontroleru. Kontrola koja čeka MIDI pulsira terakota okvirom; dodijeljene imaju malu tačku.
Drugi način: **desni klik na kontrolu** → MIDI Learn / Forget MIDI.
- CC pomjera knobove i prekidače; MIDI nota uključuje ili isključuje FREEZE / ON / prekidače.
- Jedna CC poruka kontroliše jednu kontrolu (ponovni learn je premješta).
- Dodjele se čuvaju u projektu i kao podrazumijevane za nove instance.

**MIDI SETUP** meni: MIDI Thru, slanje CC-a kad se naučena kontrola pomjeri (za kontrolere sa LED prstenovima
ili motorizovanim faderima), Program Change → preset (0–19 fabrički, 20+ user), slanje Program Change-a pri
promjeni preseta, kanal za Program Change, lista dodjela, brisanje svih dodjela.
**MIDI IN / OUT** lampice trepere uz poruke.

### MIDI po DAW-ovima

| DAW | Kako MIDI stiže do CHESTITKA! |
|---|---|
| **Logic Pro** | Logic šalje MIDI samo „MIDI-controlled" efektima, zato postoje dvije AU verzije:<br>• **Cestitka** (Audio FX): ubaciš je na gitarski kanal kao svaki efekat. Za MIDI koristi Logic-ov *Learn Assignment* (Control Surfaces → Learn), što radi sa svim parametrima.<br>• **Cestitka MIDI**: napravi *Software Instrument* kanal, u Instrument slot izaberi *AU MIDI-controlled Effects → Cestitka Audio → Cestitka MIDI*, pa u meniju **Side Chain** (gore desno u prozoru plugina) izaberi gitarski kanal. MIDI kontroler šalješ na taj instrument kanal; tada rade ugrađeni MIDI LEARN, Program Change i MIDI OUT. |
| **Ableton Live** | Napravi MIDI kanal, *MIDI To* → gitarski kanal → *Cestitka* (VST3). |
| **Cubase / Nuendo** | MIDI kanal, *Output* → *Cestitka* (VST3). |
| **Reaper** | Uključi MIDI ulaz na kanalu sa pluginom ili napravi MIDI send ka njemu. |
| **Bitwig, Studio One, FL Studio** | Usmjeri MIDI kanal ili kontroler na plugin (VST3 prima MIDI). |
| **Samostalna aplikacija** | *Options → Audio/MIDI Settings* → izaberi MIDI ulaz i MIDI izlaz. |

U svakom DAW-u radi i njegovo sopstveno mapiranje kontrolera na parametre plugina, kao i automatizacija.

---

## Kvalitet i validacija

Rezultati testova (Linux build, lokalno; CI ponavlja isto na Windows-u i Mac-u):

- **pluginval, nivo 10 (najstroži): SUCCESS**. Pokriva otvaranje, editor, obradu zvuka, stanje, automatizaciju,
  thread safety parametara, sabirnice i fuzz test parametara.
- **auval** (Apple-ov test, isti koji radi Logic) pokreće se u CI za obje AU verzije.
- **AddressSanitizer + UBSan**: bez curenja memorije, nedozvoljenih pristupa i nedefinisanog ponašanja.
- **0 alokacija memorije u audio callback-u** (mjereno dok rade MIDI ulaz i izlaz).
- **44,1 / 48 / 88,2 / 96 / 192 kHz** × bafer 32–4096 (i nasumične veličine): bez klikova, NaN-ova i skokova
  nivoa; najviše ~18 % jednog jezgra pri 192 kHz i baferu od 32 uzorka.
- **SYNC**: tačno do milisekunde za 1/4, 1/8, 1/8., 1/4T, 1/2 i promjenu tempa.
- **LO / HI CUT**: ravno kad su OFF (±1 dB); kad rade, 100 Hz / 8 kHz su prigušeni više od 35 dB.
  Pomjeranje tokom sviranja je bez klikova.
- **MONO / STEREO**: nema curenja između kanala u STEREO; u MONO su L i R identični; razlika u jačini 0,13 dB;
  prebacivanje bez klikova.
- **Latencija: 0 uzoraka**; BLEND 0 i bypass daju ulaz bit-identičan.
- Anti-aliasing za pitch nagore, WSOLA poravnanje zrna i freeze bez klikova (iz v1.1).

Testovi su dio projekta:
```
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCESTITKA_PLUGIN_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release                         # DSP engine
build/CestitkaPluginTest_artefacts/Release/CestitkaPluginTest   # plugin: presets, MIDI, mono/stereo, filteri, sync, RT safety
```

---

## Build

Potrebno: CMake ≥ 3.22, Git i kompajler (Windows: Visual Studio 2022 · macOS: Xcode · Linux: build-essential +
`libasound2-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libfreetype6-dev libfontconfig1-dev`).

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
JUCE 8 se preuzme automatski (ili `-DJUCE_DIR=/putanja/do/JUCE`). Rezultati su u `build/Cestitka_artefacts/Release/`
(na Mac-u i `build/CestitkaMidi_artefacts/Release/AU/Cestitka MIDI.component`).

**GitHub:** svaki push pokreće `.github/workflows/build.yml`: build za Windows, macOS i Linux, testovi, pluginval,
auval i paketi pod *Actions → Artifacts*. Instalacija: `INSTALL.md`.

U DAW listi plugin se zove **Cestitka** (ASCII ime: VST3 alat za `moduleinfo.json` kvari slova sa kvačicama).

---

## Struktura

```
Source/GranularEngine.h      granularni engine (C++ bez JUCE-a): zrna, WSOLA, anti-alias, freeze, feedback
Source/WetFilters.h          LO CUT / HI CUT (TPT SVF)
Source/PluginProcessor.*     parametri, MONO/STEREO, sync, miks, bypass, MIDI, stanje
Source/MidiControl.h         MIDI learn tabela i opcije (lock-free)
Source/Presets.*             fabrički preseti i USER banka
Source/PluginEditor.*        GUI 1100 × 760 (zoom 50–150 %)
Source/PedalLookAndFeel.*    knobovi, fontovi, boje
tests/engine_test.cpp        DSP: modovi, stabilnost, pitch, freeze, klikovi, aliasing
tests/plugin_test.cpp        plugin: preseti, MIDI learn, mono/stereo, filteri, sync, sample rate-ovi, alokacije
tests/snapshot.cpp           alat za snimke GUI-ja (razvoj)
Resources/                   fontovi Inter i Montserrat (SIL OFL 1.1), logo.png
```

## Licence
- **JUCE 8**: AGPLv3 ili komercijalna licenca (besplatni „Starter" plan do 50.000 $ prihoda godišnje).
  Za prodaju ili dijeljenje sa zatvorenim kodom treba JUCE licenca.
- **Inter** i **Montserrat**: SIL Open Font License 1.1 (`Resources/*-LICENSE.txt`).
- fiftyONE³ logo pripada vlasniku. „Red Panda" i „Particle" su zaštitni znaci svojih vlasnika; CHESTITKA! nije povezana sa njima.
