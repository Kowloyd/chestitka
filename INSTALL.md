# CHESTITKA! — instalacija

U paketu su:
- **Cestitka.vst3**: plugin za DAW (Ableton, Cubase, Reaper, FL Studio, Studio One, Bitwig...), prima i šalje MIDI
- **Cestitka.component** (samo Mac): Audio Unit, običan Audio FX za Logic Pro / GarageBand
- **Cestitka MIDI.component** (samo Mac): ista CHESTITKA! kao Logic-ov „MIDI-controlled effect", za MIDI LEARN
  i Program Change u Logic-u (vidi dolje)
- **Cestitka.app / Cestitka.exe**: samostalna aplikacija, radi bez DAW-a

U DAW-u traži **Cestitka** (proizvođač „Cestitka Audio"), kategorija Delay.

---

## macOS (Apple Silicon M1–M5 i Intel)

1. Dupli klik na preuzeti ZIP da se raspakuje.
2. Finder → **Go → Go to Folder...** (⇧⌘G) → upiši `~/Library/Audio/Plug-Ins/` i Enter.
3. Kopiraj:
   - **Cestitka.vst3** u folder `VST3`
   - **Cestitka.component** i **Cestitka MIDI.component** u folder `Components`

   Ako neki folder ne postoji, napravi ga.
4. Otvori **Terminal** (Applications → Utilities) i nalijepi, pa Enter:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Cestitka.vst3 ~/Library/Audio/Plug-Ins/Components/Cestitka.component ~/Library/Audio/Plug-Ins/Components/"Cestitka MIDI.component"
   ```
   Bez ovoga macOS blokira plugin, jer nije notarizovan kod Apple-a.
5. **Logic Pro**: *Logic Pro → Settings → Plug-in Manager*, označi Cestitka i klikni *Reset & Rescan Selection*.
   Ostali DAW-ovi: pokreni rescan pluginova.

### Logic Pro: koju verziju koristiti
- **Cestitka** (Audio FX): ubaci je na gitarski kanal u bilo koji Audio FX slot. Sve radi: preseti, MONO/STEREO,
  SYNC sa tempom projekta i automatizacija. Za MIDI kontroler koristi Logic-ov *Learn Assignment*.
- **Cestitka MIDI**: kad želiš ugrađeni MIDI LEARN, Program Change ili MIDI OUT:
  1. Napravi novi **Software Instrument** kanal.
  2. U **Instrument** slot izaberi *AU MIDI-controlled Effects → Cestitka Audio → Cestitka MIDI*.
  3. U prozoru plugina, gore desno, u meniju **Side Chain** izaberi gitarski kanal (ili ulaz audio kartice).
  4. MIDI kontroler šalji na taj instrument kanal (izaberi ga u tracks listi).

  Gitarski kanal tada utišaj ili mu isključi izlaz, da ne čuješ gitaru dva puta.

### Samostalna aplikacija (Mac)
Prevuci **Cestitka.app** u Applications, pa u Terminalu: `xattr -dr com.apple.quarantine /Applications/Cestitka.app`

---

## Windows

1. Raspakuj ZIP.
2. Kopiraj folder **Cestitka.vst3** u `C:\Program Files\Common Files\VST3\` (potvrdi administratorsku dozvolu).
3. U DAW-u pokreni rescan pluginova:
   - Ableton: *Options → Preferences → Plug-ins → Rescan*
   - Reaper: *Options → Preferences → VST → Re-scan*
   - FL Studio: *Options → Manage plugins → Find plugins*
4. Ako za **Cestitka.exe** Windows prikaže „Windows protected your PC": *More info → Run anyway*.

---

## Samostalna aplikacija (bez DAW-a)
*Options → Audio/MIDI Settings*: izaberi zvučnu karticu, ulaz (gitara) i izlaz, pa MIDI ulaz i izlaz ako ih
koristiš. Traka „Audio input is muted" nestaje kad u *Settings* isključiš *Mute audio input*. Koristi slušalice.

## Gdje su moji preseti
`Documents/fiftyONE3/CHESTITKA/Presets/`: svaki preset je jedan `.chestitka` fajl. Kopiraj ih na drugi računar
u isti folder i pojaviće se u USER banci.

## Deinstalacija
Obriši `Cestitka.vst3` i, na Mac-u, `Cestitka.component` i `Cestitka MIDI.component` iz foldera u koje si ih kopirao.
