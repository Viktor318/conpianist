## ConPianist 5.4

Fő újdonságok: **Lejátszási lista**, **a dalok konvertálása hangfájlba és lejátszásuk a zongora hangján** (zongora nélkül is), **kórus** a keverőkben és az OTS-ben, élethűbb **beépített szintetizátor**, és sokkal szebb **kottarajzolás**.

### Új
- **Lejátszási lista.** Az oda tett dalokat a program egymás után betölti és lejátssza, kottával együtt; a teljes lista vagy egy dal ismételhető. Megnyitása: a felső sáv ikonja vagy az L billentyű. A Dalválasztóból egy dal vagy a látható dalok mind hozzáadhatók.
- **Konvertálás FLAC-ba.** A Lejátszási lista dalait a program lejátssza a zongorán, és a hangjukat (USB-n) hangfájlba veszi fel a dal mellé: egy fájlba, vagy szólamonként külön (jobb kéz, bal kéz, kíséret). Indulás előtt ellenőrzi a hangbemenetet, egy halk próbahanggal is.
- **Audio lejátszási mód.** A felvett hang szól a kottával együtt, a zongora hangján, zongora nélkül is, például iPaden. Jobb kéz, Bal kéz és Kíséret csúszka, hangerő százalékban. Ha egy dalnak nincs felvétele, a program magától másik lejátszóra vált.
- **Kórus** a Keverőben, a Hangerőegyensúlyban, a Stílus keverőben és az OTS ablakban. A billentyűs és a stílusszólamoké USB-kapcsolattal állítható.
- **Beépített szintetizátor, XG 2. rész:** a dalok fényesség-, felfutás-, zengetés- és kórusbeállításai is szólnak, a zengető és a kórus a zongorához mérve.
- **Térképfájl a hangkészletekhez:** a hangkészlet mellé tett, azonos nevű `.map` fájl megadja, hogy a zongora hangszíneit a hangkészlet melyik hangja játssza.
- **Dalválasztó:** a mappák almappái a fában, BPM oszlop (a dal kezdő tempója) és Hang oszlop (van-e felvétel).
- **Kottakészítő eszközök** (`Tools`): zongorakotta a dal MIDI-fájljából (`midi2musicxml.py`), és Sibeliusból készült PDF-ek olvasása (`pdf2musicxml`).

### Változott
- **A bal panel Windowson és iPaden egyforma:** a Lejátszás alatt Zongora, Saját, MIDI Out és Audio gomb, az Élő játék alatt Zongora és Keverő.
- **Kíséret ablak:** nagyobb, jobban elkülönülő szekciógombok; a szóló szakasz narancs, a következő fehér keretes.
- **Dalválasztó:** a dal nevére kattintva a betöltött dalnál nyílik.
- **Kotta:** nagyobb menügomb. Az ujjrend nem emeli feltűnően magasra az íveket, és triolánál csak a számmal ütköző ujjszám kerül kijjebb. Az ütem kiszélesedik, ha egy felirat nem fér el benne; a két kéz dalszövege egy vonalban áll.
- **iPad:** az almenük érintésre azonnal nyílnak.
- **JUCE 9.0.7**, és átírt belső részek (felvétel, regisztrációk, lejátszó, a zongora jelzéseinek feldolgozása) a megbízhatóbb működésért.

### Javítva
- **Összeomlások a kottánál:** láthatatlan hangokat tartalmazó kották (például MuseScore-ból letöltöttek) kirajzolásakor a program leállt, és ha ez volt az utolsó dal, el sem indult.
- **Zongorára váltáskor** a dal gyorsabban szólt, és a kíséret egy része hiányzott.
- **Szólamok menü:** két kottasoros és négykezes zongorakottánál is a megfelelő kottasorokat mutatja.
- **Kotta:** az ujjrend, a díszítőjelek, a dalszöveg és a szöveges utasítások nem ülnek rá a hangfejre vagy az ütemvonalra; az ívek a sortörésnél és a gerendáknál a helyükön vannak; a pontozás pontja nem tűnik el a szomszédos hangfej mögött.
- **PDF-kotta:** hosszú előretekeréskor a kotta utolsó ütemére ugrik; MusicXML-re váltva a kotta a lejátszás helyén jelenik meg.

A teljes lista a [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) fájlban van.

### Ismert hibák és korlátok
- Az új funkciók nagy része iPaden még nincs kipróbálva.
- Konvertálni csak USB-n csatlakoztatott zongorával lehet. Közben ne szóljon más a zongorán, mert minden rákerül a felvételre.
- Hálózati kapcsolattal a billentyűs és a stílusszólamok kórusa nem állítható.
- A Release változat korábban egyszer leállt, amikor más program által foglalt ASIO-eszközt választottunk az Audio fülön; azóta nem ismétlődött meg. Ha előfordul, az újraindítás után válassz másik eszközt.
- A PDF-ből és MIDI-ből készített MusicXML-kották egy része még hibás; a kotta ellenőrzése ilyenkor a PDF-kottát ajánlja, ha van.

### Telepítés
Csomagold ki a ZIP-fájlt egy tetszőleges mappába, és indítsd el a `ConPianist.exe`-t. A `Resources` mappának és a `.dll` fájloknak az `.exe` mellett kell maradniuk. Saját hangkészlet (és a térképfájlja) a `%APPDATA%\ConPianist\SoundFonts` mappába tehető. A hangfelvételhez és a konvertáláshoz a zongora USB-meghajtója kell (Yamaha Steinberg USB Driver), az MP3-hoz a LAME kódoló (lásd az 5.0.1 kiadási jegyzetét).

### iPad-változat (próbaváltozat)
A release-ben külön letölthető az iPad-változat is (`ConPianist-5.4-iPad-preview.zip`, benne az `.ipa` és a licencek).
- **Telepítés:** az `.ipa` aláíratlan, a saját Apple ID-ddal kell aláírni és telepíteni, például a Sideloadlyval vagy az AltStore-ral. Ingyenes Apple ID-vel az aláírás 7 nap után lejár, ilyenkor újra kell telepíteni. Ha a telepítés az „Installing” lépésnél megáll, az iPad újraindítása segíthet.
- **Követelmény:** iPadOS 15 vagy újabb. Kipróbálva iPad Pro 12,9" (5. generáció, M1) gépen.
- **Kapcsolat:** az alap a „Csak USB” (USB-kábellel a zongorához); hálózaton is működik, de iPaden lassú.
- **Adatok:** a dalokat, kottákat, felvételeket, hangkészleteket, az OTS- és a stílusfájlokat a Fájlok alkalmazással lehet az iPad saját tárhelyén lévő ConPianist mappába másolni, ugyanabban a szerkezetben, mint a PC-n a `%APPDATA%\ConPianist` mappában. A PC-n készült FLAC-felvételek a dallal és a `.audio.xml` fájllal együtt másolandók.

<details>
<summary>English</summary>

## ConPianist 5.4

Highlights: a **Playlist**, **converting songs to audio files and playing them in the piano's own sound** (also without the piano), **chorus** in the mixers and in OTS, a more faithful **built-in synthesizer**, and much nicer **score display**.

### New
- **Playlist.** The program loads and plays the songs in it one after the other, with their scores; the whole list or one song can be repeated. It opens with the icon in the top bar or the L key. One song or all the songs shown can be added from the Song Selector.
- **Convert to FLAC.** The program plays the songs of the Playlist on the piano and records their sound (over USB) into an audio file beside the song: into one file, or separately by part (right hand, left hand, backing). It checks the audio input before starting, also with a quiet test note.
- **Audio playback mode.** The recorded sound plays with the score, in the piano's own sound, also without the piano, e.g. on the iPad. Right hand, Left hand and Backing sliders, volume in percent. If a song has no recording, the program changes to another player by itself.
- **Chorus** in the Mixer, the Balance, the Style mixer and the OTS window. For the keyboard and style parts it can be set over the USB connection.
- **Built-in synthesizer, XG part 2:** the brightness, attack, reverb and chorus settings of the songs are heard, too, with the reverb and the chorus matched to measurements of the piano.
- **Map file for SoundFonts:** a `.map` file with the same name beside the SoundFont tells which of its sounds plays each voice of the piano.
- **Song Selector:** the subfolders in the tree, a BPM column (the song's starting tempo) and a Sound column (whether there is a recording).
- **Score making tools** (`Tools`): a piano score from the song's MIDI file (`midi2musicxml.py`), and reading PDFs made with Sibelius (`pdf2musicxml`).

### Changed
- **The left panel is the same on Windows and iPad:** Piano, Own, MIDI Out and Audio buttons under Playback, Piano and Mixer under Live Play.
- **Accompaniment window:** larger section buttons that stand out more; the playing section is orange, the next one has a white frame.
- **Song Selector:** clicking the song's name opens it at the loaded song.
- **Scores:** a larger menu button. Fingerings no longer push slurs up too high, and at a triplet only the digit that would touch the number is moved out. A measure widens if a text does not fit in it; the lyrics of the two hands are in one line.
- **iPad:** submenus open at once on a tap.
- **JUCE 9.0.7**, and rewritten internal parts (recording, registrations, player, handling the piano's messages) for more reliable operation.

### Fixed
- **Crashes with scores:** drawing a score with invisible notes (e.g. downloaded from MuseScore) closed the program, and if that was the last song, the program did not even start.
- **After switching to the Piano player** the song played faster and a part of the backing was missing.
- **Parts menu:** it shows the right staves in two-staff and four-hand piano scores, too.
- **Scores:** fingerings, ornaments, lyrics and texts no longer sit on noteheads or barlines; slurs are in their place at line breaks and beams; augmentation dots no longer disappear behind the next notehead.
- **PDF scores:** a long fast-forward jumps to the last measure of the score; when changing to MusicXML the score appears at the playing position.

The full list is in [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) (in Hungarian).

### Known issues and limits
- Most of the new functions have not been tried on the iPad yet.
- Converting needs the piano connected over USB. Nothing else should sound on the piano meanwhile, as everything gets into the recording.
- Over the network the chorus of the keyboard and style parts cannot be set.
- The Release build closed once earlier when an ASIO device used by another program was chosen on the Audio tab; it has not happened since. If it happens, choose another device after restarting.
- Some of the MusicXML scores made from PDF and MIDI are still faulty; the score check recommends the PDF score then, if there is one.

### Installation
Unpack the ZIP file into any folder and start `ConPianist.exe`. The `Resources` folder and the `.dll` files must stay beside the `.exe`. Your own SoundFonts (and their map files) go into `%APPDATA%\ConPianist\SoundFonts`. Audio recording and converting need the piano's USB driver (Yamaha Steinberg USB Driver), MP3 needs the LAME encoder (see the 5.0.1 release notes).

### iPad version (preview)
The iPad version can be downloaded separately from the release (`ConPianist-5.4-iPad-preview.zip`, with the `.ipa` and the licences).
- **Installing:** the `.ipa` is unsigned; sign and install it with your own Apple ID, e.g. with Sideloadly or AltStore. With a free Apple ID the signature expires after 7 days and the app must be installed again. If the installation stops at "Installing", restarting the iPad may help.
- **Requirement:** iPadOS 15 or later. Tested on an iPad Pro 12.9" (5th generation, M1).
- **Connection:** the default is "USB only" (a USB cable to the piano); the network works too, but is slow on the iPad.
- **Data:** songs, scores, recordings, SoundFonts, OTS and style files can be copied with the Files app into the ConPianist folder in the iPad's own storage, in the same layout as `%APPDATA%\ConPianist` on the PC. Copy FLAC recordings made on the PC together with the song and its `.audio.xml` file.

</details>
