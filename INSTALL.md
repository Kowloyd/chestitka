# CHESTITKA! — instalacija

U paketu su:
- **Cestitka.vst3**: plugin za DAW (Ableton, Cubase, Reaper, FL Studio, Studio One, Bitwig...)
- **Cestitka.component**: Audio Unit, samo za Mac (Logic Pro, GarageBand)
- **Cestitka.app / Cestitka.exe**: samostalna aplikacija, radi bez DAW-a (za brzo isprobavanje sa gitarom)

U DAW-u se plugin zove **Cestitka** (proizvođač „Cestitka Audio"), kategorija Delay.

---

## Windows

1. Raspakuj preuzeti ZIP.
2. Kopiraj folder **Cestitka.vst3** u:
   ```
   C:\Program Files\Common Files\VST3\
   ```
   (Windows će tražiti administratorsku dozvolu: klikni *Continue*.)
3. Otvori DAW i pokreni skeniranje pluginova (npr. Ableton: *Options → Preferences → Plug-ins → Rescan*;
   Reaper: *Options → Preferences → VST → Re-scan*; FL Studio: *Options → Manage plugins → Find plugins*).
4. Ako Windows prikaže „Windows protected your PC" kad pokrećeš **Cestitka.exe**:
   *More info → Run anyway*. (Plugin nije potpisan komercijalnim sertifikatom; to je normalno za sopstvene buildove.)

## macOS

1. Raspakuj preuzeti ZIP (dupli klik).
2. Otvori Finder → meni **Go → Go to Folder...** (⇧⌘G) i upiši:
   ```
   ~/Library/Audio/Plug-Ins/
   ```
3. Kopiraj:
   - **Cestitka.vst3** u folder `VST3`
   - **Cestitka.component** u folder `Components` (za Logic / GarageBand)
4. **Važno:** macOS blokira pluginove preuzete sa interneta koji nisu notarizovani kod Apple-a.
   Otvori **Terminal** (Applications → Utilities) i nalijepi:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Cestitka.vst3 ~/Library/Audio/Plug-Ins/Components/Cestitka.component
   ```
   Za samostalnu aplikaciju (ako je koristiš):
   ```
   xattr -dr com.apple.quarantine /putanja/do/Cestitka.app
   ```
   (Najlakše: otkucaj `xattr -dr com.apple.quarantine ` pa prevuci aplikaciju u Terminal prozor.)
5. Logic Pro: ako se plugin ne pojavi, otvori *Logic Pro → Settings → Plug-in Manager* i klikni *Reset & Rescan Selection*.
   Ostali DAW-ovi: rescan pluginova u podešavanjima.

Radi na Intel i Apple Silicon (M1/M2/M3/M4) Mac-ovima, macOS 10.13 ili noviji.

---

## Samostalna aplikacija (bez DAW-a)
Pokreni **Cestitka.exe** / **Cestitka.app**, pa u **Options → Audio/MIDI Settings** izaberi zvučnu karticu,
ulaz (gitara) i izlaz. Gornja traka „Audio input is muted" se gasi klikom na *Settings*, pa isključi *Mute audio input*.
Koristi slušalice, da ne nastane mikrofonija.

## Deinstalacija
Obriši **Cestitka.vst3** (i **Cestitka.component** na Mac-u) iz foldera u koji si ih kopirao.
