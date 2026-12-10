# CHESTITKA! by fiftyONE³ — granular delay & pitch (VST3 / AU / Standalone)

![Čestitka](docs/screenshot.png)

Čestitka je plugin inspirisan granularnim delay pedalama (tipa Red Panda Particle).
Ulazni zvuk se snima u bafer, sjecka na kratke „zrna" (grains) i ta zrna se puštaju
sa kašnjenjem, unazad, transponovana ili nasumično razbacana po stereo slici.
Ovo nije kopija ni zvanični proizvod Red Panda; zvuk i dizajn su naši.

---

## Novo u v1.2: izgled
- Naziv **CHESTITKA!** na vrhu pedale, fontom Syne ExtraBold.
- fiftyONE³ logo (bijela sito-štampa) na dnu, između footswitch-eva, a ispod njega **fifty`ONE`³** (ONE boldovano, 3 kao kub).
- GRAIN lampica i SYNC prekidač su u redu sa LED diodama.
- Logo se mijenja zamjenom fajla `Resources/logo.png` (bijelo na providnoj pozadini).

## Novo u v1.1: uklonjeno pucketanje

- **Anti-aliasing za pitch nagore**: zrna koja sviraju brže (više od 1 polutona gore) čitaju kopiju zvuka
  propuštenu kroz Butterworth filter 12. reda. Ranije su se visoke frekvencije „presavijale" u čujni opseg
  (digitalno krckanje, naročito kroz feedback). Ton koji bi se presavio sada je ~72 dB tiši.
- **FREEZE bez klikova**: nova zrna čitaju zvuk do trenutka pritiska, a snimanje traje dok zrna koja već
  sviraju ne završe. Pri gašenju freeze-a šav između starog i novog zvuka se pretapa (12 ms).
- **FB TYPE bez klikova**: feedback putevi se pretapaju (≈12 ms) umjesto da se naglo prebace.
- **BLEND equal-power**: dry + wet više ne mogu da pređu 0 dBFS i da klipuju na izlazu.
- Do 96 zrna istovremeno (bilo je 64), pa nema „rupa" pri velikoj gustini.
- Novi automatski testovi: detektor klikova (okretanje dugmadi, freeze, promjena modova i FB TYPE) i test aliasinga.

---

## Kontrole

| Kontrola | Šta radi |
|---|---|
| **DELAY** | Odakle iz prošlosti se uzimaju zrna, 0–2,5 s. Uz uključen SYNC bira notnu vrijednost (1/32 … 1/1) prema tempu DAW-a. |
| **GRAIN** | Veličina zrna, 5–500 ms. Kratko = zujanje i tekstura, dugo = glatko. |
| **DENSITY** | Koliko zrna u sekundi se pokreće (0,5–80). |
| **PITCH** | Transpozicija ±12 polutonova. U modovima RANDOM PITCH i PITCH LFO ovo je *opseg*. |
| **MOD** | Zavisi od moda (vidi tabelu ispod). |
| **FEEDBACK** | Ponavljanja. Skroz desno = beskonačno; meki limiter drži nivo pod kontrolom. |
| **TONE** | Low-pass filter u feedback petlji, pa je svako ponavljanje tamnije. |
| **BLEND** | Dry/wet, equal-power: jačina ostaje ujednačena kroz cijeli opseg, bez klipovanja na izlazu. |
| **MODE** | 8 modova (tabela ispod). |
| **QUANTIZE** | Kvantizacija visine: Free, Semitones, Octaves, Oct + 5th, Major, Minor Pent., Intervals. |
| **FB TYPE** | **Reprocess**: ponavljanja se ponovo granulišu · **Post**: čist eho zrna · **Ping-Pong** · **Grain Repeat**: zrna se ponavljaju i tiše (stutter). |
| **SPREAD** | Nasumično stereo pozicioniranje zrna. |
| **FREEZE** | Footswitch: „zamrzava" bafer i zrna nastavljaju da sviraju zarobljeni zvuk. |
| **ON** | Footswitch: bypass sa „trails" (eho se prirodno izgubi). DAW-ov bypass koristi isti parametar. |
| **SYNC** | Mini prekidač: gore = FREE (ms), dolje = SYNC (tempo). |
| **GRAIN LED** | Treperi uz svako novo zrno. |

Dupli klik na dugme vraća podrazumijevanu vrijednost. Prozor može da se razvlači, a pedala se skalira.

### Modovi

| # | Mod | MOD dugme |
|---|---|---|
| 1 | **Random**: zrna sa nasumičnih mjesta unutar delay prozora | koliko je razbacano |
| 2 | **Density**: pravilan niz zrna na DELAY vremenu | udio „labavih" zrna (0 = glatko, 1 = zrnasto) |
| 3 | **LFO**: LFO šeta mjesto čitanja kroz delay | brzina LFO-a (0,05–8 Hz) |
| 4 | **Random Pitch**: svako zrno dobija nasumičnu (kvantizovanu) visinu | vjerovatnoća da je zrno transponovano |
| 5 | **Reverse**: zrna sviraju unazad | razbacanost |
| 6 | **Detune**: tri glasa (L/C/R) blago raštimovana, za chorus/dupliranje | širina detune-a (do ±40 centi) |
| 7 | **Pitch Density**: klasični granularni pitch shifter | tekstura (0 = čist, 1 = grub) |
| 8 | **Pitch LFO**: LFO stepenasto mijenja visinu kroz kvantizer (arpeđo) | brzina LFO-a |

### Fabrički preset-i
Init · Oblak · Talasi · Svjetlucanje · Unazad · Hor · Oktava gore · Oktava dolje · Arpeđo · Mucanje · Shimmer

---

## Kvalitet zvuka (šta je urađeno „ispod haube")

- **Poravnanje zrna (WSOLA)**: svako novo zrno se pomoću kros-korelacije poravna u fazi sa zrnom koje svira.
  Zato pitch shift zvuči čisto, bez „treperenja", i ton je tačan (test: 220 Hz → +12 = 440,0 Hz).
- Kubna (Catmull-Rom) interpolacija, Hann prozori, normalizacija preklapanja prema tome koliko su zrna u fazi.
- Feedback petlja: DC-blokator, TPT state-variable low-pass i soft-clip, pa je stabilna i na maksimumu.
- Sve izglađeno (blend, feedback, tone, bypass) da nema klikova. Nema alokacije memorije u audio niti.
- Mono ulaz → stereo izlaz je podržan (gitara u stereo oblak).
- CPU: oko 1 % jednog jezgra po instanci.

---

## Kako napraviti plugin (build)

Potrebno: **CMake ≥ 3.22**, **Git** i kompajler:
- **Windows**: Visual Studio 2022 (radno okruženje „Desktop development with C++")
- **macOS**: Xcode (+ `xcode-select --install`)
- **Linux**: `sudo apt install build-essential cmake libasound2-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libfreetype6-dev libfontconfig1-dev`

U folderu projekta:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE 8 se automatski preuzme pri prvom pokretanju. Ako ga već imaš: `-DJUCE_DIR=/putanja/do/JUCE`.

Gotov plugin je u `build/Cestitka_artefacts/Release/`:
- `VST3/Cestitka.vst3`: kopiraj u
  - Windows: `C:\Program Files\Common Files\VST3\`
  - macOS: `~/Library/Audio/Plug-Ins/VST3/`
  - Linux: `~/.vst3/`
- `AU/Cestitka.component` (samo macOS): `~/Library/Audio/Plug-Ins/Components/`
- `Standalone/`: samostalna aplikacija za brzo isprobavanje bez DAW-a

Test DSP engine-a: `ctest --test-dir build -C Release`

### Gotove Windows i macOS verzije preko GitHub-a (bez instaliranja alata)

1. Napravi besplatan nalog na **github.com** i prijavi se.
2. Gore desno **+ → New repository**, ime npr. `chestitka`, izaberi **Public** (neograničeno besplatnih build minuta;
   Private takođe radi, ali macOS build troši besplatne minute brže) i klikni **Create repository**.
3. Na stranici novog repozitorijuma klikni **uploading an existing file** i prevuci **sav sadržaj** foldera `Cestitka`
   (ne sam folder, nego ono što je u njemu). Mora biti uključen i skriveni folder **`.github`**:
   - Mac: u Finder-u pritisni **⌘⇧.** (Cmd+Shift+tačka) da se pokažu skriveni folderi.
   - Windows: u File Explorer-u *View → Show → Hidden items*.
   Zatim klikni **Commit changes**.
4. Otvori karticu **Actions**. Build kreće sam (ako GitHub pita, klikni *I understand my workflows, go ahead and enable them*).
   Traje oko 10–20 minuta.
5. Kad run dobije zelenu kvačicu, klikni na njega i dole, pod **Artifacts**, preuzmi
   **CHESTITKA-Windows** ili **CHESTITKA-macOS**.
6. Instaliraj po uputstvu iz `INSTALL.md` (nalazi se i unutar preuzetog paketa).

Svaki sljedeći put kad promijeniš kod i ponovo ga postaviš, GitHub automatski napravi nove verzije.

> Napomena: u listi pluginova u DAW-u ime je **Cestitka** (bez kvačice), a na samoj pedali piše **Čestitka**.
> To je namjerno: VST3 alat koji pravi `moduleinfo.json` kvari slovo „Č", pa neki hostovi plugin ne bi učitali.

---

## Struktura

```
Source/GranularEngine.h      DSP: granularni engine (čist C++, bez JUCE-a, testiran)
Source/PluginProcessor.*     parametri, preset-i, miks, bypass, tempo sync
Source/PluginEditor.*        GUI: pedala, dugmad, footswitch-evi, LED
Source/PedalLookAndFeel.*    crtanje antracit kućišta i potenciometara
tests/engine_test.cpp        testovi: svi modovi × feedback tipovi, stabilnost, tačnost pitcha, freeze
Resources/                   fontovi Inter i Syne (SIL OFL 1.1), logo.png
```

## Licence
- **JUCE 8**: AGPLv3 ili komercijalna licenca (besplatni „Starter" plan za prihod do 50.000 $ godišnje).
  Ako plugin prodaješ ili dijeliš kao zatvoreni kod, treba ti JUCE licenca. Vidi juce.com/get-juce.
- **Inter** i **Syne** fontovi: SIL Open Font License 1.1 (`Resources/Inter-LICENSE.txt`, `Resources/Syne-LICENSE.txt`).
- fiftyONE³ logo pripada vlasniku.
- „Red Panda" i „Particle" su zaštitni znaci svojih vlasnika; Čestitka nije povezana sa njima.
