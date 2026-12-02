## ConPianist 5.1

Fő újdonság: **a gyári OTS változatai** – gyári OTS-enként választható, melyik Yamaha hangszer beállítása legyen a gombon. Emellett az OTS Link megbízhatóbban vált, az élő játék nem késik, és több javítás a felvételben és a hangfelvételben.

### Új – a gyári OTS változatai
- A Gyári OTS beolvasása (Főmenü → ESZKÖZÖK) mostantól mind a nyolc Yamaha hangszer azonos nevű stílusfájlját beolvassa. Ahol egy gyári OTS más hangszeren másképp van beállítva, az OTS ablak gyári gombjának jobb szélén kis nyíl jelenik meg.
- A nyílra vagy jobb klikkre lenyílik a változatok listája: soronként a hangszer(ek), a Fő + Réteg hangszíne és halványabban a Bal hangszíne; pipa jelzi a használt változatot, „(alap)” az eddigit.
- A választás stílusonként és OTS-enként megmarad, és ezt használja az OTS Link, a Ctrl+F1–F4 és a Másolás gombok is. A 470 stílus 1880 gyári OTS-ének 8461 változata van; az alapváltozatok ugyanazok, mint eddig.
- **Fontos:** a változatokhoz a Gyári OTS beolvasását egyszer újra le kell futtatni; addig minden a régi szerint működik.

### Javítva
- **OTS Link:** Fill In-es Main-váltáskor is behívja a gyári OTS-t (eddig néha kimaradt). Bekapcsolt OTS Linknél a program indulásakor és a zongora újracsatlakozásakor is behívja az aktuális Main szekció gyári OTS-ét; kikapcsoltnál nem változtat semmit.
- **Élő játék:** a Keverő csatornáin játszott hangok (virtuális billentyűzet, MIDI In 2) és a kíséret szekcióváltása nem késik, amíg a program a zongora visszaigazolására vár (például OTS-behívás vagy csatlakozás alatt).
- **Felvétel:** a kvantálás ütemmutató-váltás után is a fájl ütemeihez igazodik; a kezdő tempó és ütemmutató a felvétel elején marad, ha a kezdet az ütem elejéhez igazodva korábbra kerül.
- **Hangfelvétel:** új felvétel előtt akkor is kérdez a program, ha csak a hang nincs mentve; üzenet jelzi, ha a hangeszköz az első hang előtt leáll; a WAV-mentés a fájl végét is ellenőrzi (megtelt lemez); a rendellenesen véget ért futásból maradt ideiglenes hangfájlok törlődnek.

A teljes lista a [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) fájlban van.

### Egyéb
- A program a JUCE 9.0.6-tal készül, ASIO-támogatással.
- A kiadás a tesztek befejezése előtt készült; a tesztekből adódó javítások az 5.1.1-be kerülnek.

### Ismert hibák
- Doricóból exportált kottánál a le nem zárt pedálvonalak egymás alá torlódhatnak, a sor elején több kapcsos zárójel jelenhet meg, és a tempófeliratok egymásra csúszhatnak.
- A hang és a MIDI egymáshoz igazítása a meghajtó által jelzett késésen alapul; ha a meghajtó pontatlan értéket jelez, a hang néhány ezredmásodperccel elcsúszhat.
- Az 5.0-val, a zongora eredeti dalfájljához mentett pozíciók és A–B ismétlések egy (ritkán két) ütemmel később szólnak a saját lejátszóval, mert az 5.0.1 óta a lejátszó kihagyja a dal hang nélküli beállító ütemét. Az ilyen regisztrációt egyszer újra be kell állítani és menteni.

### Telepítés
Csomagold ki a ZIP-fájlt egy tetszőleges mappába, és indítsd el a `ConPianist.exe`-t. A `Resources` mappának és a `.dll` fájloknak az `.exe` mellett kell maradniuk. A hangfelvételhez a zongora USB-meghajtója kell (Yamaha Steinberg USB Driver), az MP3-hoz a LAME kódoló (lásd az 5.0.1 kiadási jegyzetét). A gyári OTS változataihoz a Gyári OTS beolvasását (Főmenü → ESZKÖZÖK) egyszer újra le kell futtatni; a stílusfájlok helye nem változott (lásd az 5.0 kiadási jegyzetét).

<details>
<summary>English</summary>

## ConPianist 5.1

Highlight: **versions of the factory OTS** – for each factory OTS you can choose which Yamaha instrument's setup is on the button. Also: OTS Link switches more reliably, live play is no longer delayed, and several fixes in recording and audio recording.

### New – versions of the factory OTS
- Import factory OTS (main menu → TOOLS) now reads the style file of the same name from all eight Yamaha instruments. Where a factory OTS is set up differently on another instrument, a small arrow appears at the right edge of the factory button in the OTS window.
- The arrow or a right click opens the list of versions: in each row the instrument(s), the Main + Layer voice and, dimmer, the Left voice; a tick marks the version in use, "(default)" the previous one.
- The choice is kept per style and per OTS, and OTS Link, Ctrl+F1–F4 and the Copy buttons use it too. The 1880 factory OTS of the 470 styles have 8461 versions; the default versions are the same as before.
- **Important:** for the versions, Import factory OTS has to be run once more; until then everything works as before.

### Fixed
- **OTS Link:** a change to a Main section through a Fill In now also recalls the factory OTS (it was sometimes missed). With OTS Link on, the factory OTS of the current Main section is also recalled when the program starts and when the piano reconnects; with OTS Link off nothing changes.
- **Live play:** notes played on the mixer channels (virtual keyboard, MIDI In 2) and the section changes of the accompaniment are no longer delayed while the program waits for the piano's acknowledgement (e.g. while an OTS is recalled or while connecting).
- **Recording:** quantisation follows the measures of the file after a time signature change too; the tempo and time signature of the beginning stay at the beginning when the start is moved earlier to the beginning of the measure.
- **Audio recording:** the program also asks before a new recording when only the audio is unsaved; a message shows when the audio device stops before the first note; saving a WAV file also checks the end of the file (full disk); temporary audio files left behind by a program run that did not end properly are deleted.

The full list is in [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) (in Hungarian).

### Other
- The program is built with JUCE 9.0.6, with ASIO support.
- This release was made before the tests were finished; fixes found by the tests go into 5.1.1.

### Known issues
- In scores exported from Dorico, pedal lines that are not closed may pile up, several braces may appear at the start of a system, and tempo texts may overlap.
- The audio is lined up with the MIDI using the latency the driver reports; if the driver reports an inaccurate value, the audio may be off by a few milliseconds.
- Positions and A–B loops saved with 5.0 for an original song file of the piano play one (rarely two) measures later with ConPianist's own player, because since 5.0.1 the player skips the silent setup measure of the song. Such a registration has to be set and saved once more.

### Installation
Unzip the file to any folder and start `ConPianist.exe`. The `Resources` folder and the `.dll` files must stay next to the `.exe`. Audio recording needs the piano's USB driver (Yamaha Steinberg USB Driver), MP3 needs the LAME encoder (see the 5.0.1 release notes). For the versions of the factory OTS, run Import factory OTS (main menu → TOOLS) once more; the style files go where they did before (see the 5.0 release notes).

</details>
