## ConPianist 5.3

Fő újdonságok: **beépített szintetizátor** Windowson és iPaden (a dalok zongora nélkül is megszólalnak, a zongora XG-dalai is), **egységes Kapcsolat és MIDI- és audiobeállítások ablak**, **választható hangkimenet**, és az **iPad-felület** érintésre alakítva.

### Új
- **Beépített szintetizátor** (Windows és iPad). A program SoundFont hangkészlettel maga is le tudja játszani a dalokat, zongora és külső MIDI-eszköz nélkül. Ez lett az alapértelmezett MIDI Out. A programmal a GeneralUser GS hangkészlet jön; saját `.sf2` vagy `.sf3` fájl a `SoundFonts` mappába másolható, és a Hangkészlet listából választható.
- **A szintetizátor érti a zongora dalait.** A Yamaha panel- és XG-hangszínek, a dobkészletek, a második dobszólam, a kikapcsolt szólamok és a Mega Voice szólamok (gitárok, basszusok, vonósok, rezesek) a helyükön szólnak: nincsenek furcsa hangok, a dob dobon szól.
- **A szintetizátor hangja felvehető** a Felvétel ablakban: az Audio fülön a Forrás lehet „Hangeszköz” (a bemenet, például a zongora USB-s hangja) vagy „Beépített szintetizátor” (a programon belül, zajmentesen).
- **Választható hangkimenet:** az Audio fülön a Bemenet fölött Kimenet sor, Teszt gombbal; a szintetizátor ASIO-n vagy kis késésű Windows Audio kimeneten is szólhat.
- **MIDI-billentyűzet a zongora helyett vagy mellett:** a MIDI In sorban választott billentyűzettel a Keverő csatornáin lehet játszani, zongora nélkül a beépített szintetizátoron.

### Változott
- **Kapcsolat beállításai és MIDI- és audiobeállítások, Windowson és iPaden egyformán.** A Kapcsolat ablakban csak a zongora elérése van: IP-cím, Kapcsolat módja, a zongora MIDI-portja; „(automatikus)” állásnál alatta látszik, melyik portot találta meg a program. Az Eszközök menü új MIDI- és audiobeállítások ablakában két fül van: MIDI (MIDI In, MIDI Out, Hangkészlet) és Audio (a korábbi Hangkártya ablak, kimenettel bővítve). A MIDI Outnak nincs többé „(nincs)” állása. A korábbi beállításokat a program átveszi.
- **A hangeszköz nem indul újra feleslegesen.** Fülváltáskor nincs megszakadás; ASIO-nál a bemenet a kimenettel együtt nyitva marad, így hangfelvétel indításakor sincs.
- **ASIO: a meghajtó saját vezérlőpultjában állított pufferméretet a program átveszi** (Yamaha Steinberg USB ASIO-val kipróbálva). A megnyitott bemeneten mindig van kijelölt csatorna, és a program eszközönként megjegyzi, melyik volt az.
- **Ha a választott hangeszköz nem érhető el** (például a zongora ki van kapcsolva), a szintetizátor a rendszer alapértelmezett kimenetén szól, a választás megmarad.
- **iPad-felület:** a segédablakok mozgathatók, a listák, menük, gombok és csúszkák ujjhoz méretezve, az alapnagyítás 1,3, hosszú érintés a jobb gomb helyett, súgó mód („?” gomb) a súgóbuborékok helyett, csak fekvő tájolás. A visszaugrás és előreugrás gombja egy érintésre ütést, két gyors érintésre ütemet lép.
- **Felső sáv:** egyforma ikonok, keskeny ablaknál görgethető ikonsor. A Felvétel ablak alacsonyabb, a pozíciócsúszka a Lejátszás gomb mellé került.
- **Főmenü:** zongora nélkül szürke, ami csak a zongorának szól; az állapotsor kiírja, ha a zongora nem érhető el. OK gomb a beállítóablakokban.
- **„A programról” ablak** és a **README** új szerkezettel és szöveggel, új képernyőképekkel.

### Javítva
- Transzponáláskor a második dobszólam (9-es csatorna) nem csúszik el.
- Hangkészletváltás után nem lesz hamis a dal (a hangmagasság-hajlítás tartománya megmarad).
- Windowson induláskor a főablak nem marad a háttérben.
- Kotta: a korona a hangsúlyjel és az akkord fölé, az ujjrend a korona fölé kerül.
- A követővonal és a PDF-kotta kiemelése nem késik egy ütemet 13 Classics-dalnál a zongora lejátszójával.
- pdf2musicxml: zászlók, ismétlőjelek, kapuk, Segno, D.S. és Coda a Bonus dalok kottáiban; „cresc.”.
- Két kis memóriaszivárgás a dalbetöltésben és az üzenetsorban.

A teljes lista a [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) fájlban van.

### Ismert hibák
- A Release változat egyszer leállt, amikor más program által foglalt ASIO-eszközt (Creative, a Voicemeeter mellett) választottunk az Audio fülön; később nem ismétlődött meg (ilyenkor szabályosan hibaüzenet jelenik meg). Ha előfordul, a program újraindítása után válassz másik eszközt.
- A Yamaha Steinberg USB ASIO-nál a Pufferméret lista csak az aktuális értéket mutatja; a méret a Vezérlőpult gombbal, a meghajtó saját ablakában állítható, a program a bezárása után átveszi.
- A Késés sor iPaden a kimenet késését a pufferméret nélkül mutatja (Windowson azzal együtt); a működést ez nem érinti.
- A PDF-ből átalakított MusicXML-kották egy része még hibás; a kotta ellenőrzése ilyenkor a PDF-kottát ajánlja, ha van.

### Telepítés
Csomagold ki a ZIP-fájlt egy tetszőleges mappába, és indítsd el a `ConPianist.exe`-t. A `Resources` mappának (benne az új `soundfonts` mappával, a beépített hangkészlettel és a licencével) és a `.dll` fájloknak az `.exe` mellett kell maradniuk. Saját hangkészlet a `%APPDATA%\ConPianist\SoundFonts` mappába tehető. A hangfelvételhez a zongora USB-meghajtója kell (Yamaha Steinberg USB Driver), az MP3-hoz a LAME kódoló (lásd az 5.0.1 kiadási jegyzetét).

### iPad-változat (próbaváltozat)
A release-ben külön letölthető az iPad-változat is (`ConPianist-5.3-iPad-preview.zip`, benne az `.ipa` és a licencek). A felület már érintésre készült, a beépített szintetizátorral a program zongora nélkül is megszólal.
- **Telepítés:** az `.ipa` aláíratlan, a saját Apple ID-ddal kell aláírni és telepíteni, például a Sideloadlyval vagy az AltStore-ral. Ingyenes Apple ID-vel az aláírás 7 nap után lejár, ilyenkor újra kell telepíteni.
- **Követelmény:** iPadOS 15 vagy újabb. Kipróbálva iPad Pro 12,9" (5. generáció, M1) gépen.
- **Kapcsolat:** az alap a „Csak USB” (USB-kábellel a zongorához); hálózaton is működik, de iPaden lassú.
- **Adatok:** a dalokat, kottákat, hangkészleteket, az OTS- és a stílusfájlokat a Fájlok alkalmazással lehet az iPad saját tárhelyén lévő ConPianist mappába másolni, ugyanabban a szerkezetben, mint a PC-n a `%APPDATA%\ConPianist` mappában. A program naplója ugyanitt, a Logs mappában van.

<details>
<summary>English</summary>

## ConPianist 5.3

Highlights: a **built-in synthesizer** on Windows and iPad (songs can be played without the piano, the piano's XG songs included), **unified Connection and MIDI and Audio Settings windows**, a **selectable audio output**, and the **iPad interface** reworked for touch.

### New
- **Built-in synthesizer** (Windows and iPad). The program can play the songs itself with a SoundFont, without the piano or an external MIDI device. It is the default MIDI Out now. The GeneralUser GS SoundFont comes with the program; your own `.sf2` or `.sf3` file can be copied into the `SoundFonts` folder and chosen in the SoundFont list.
- **The synthesizer understands the piano's songs.** Yamaha panel and XG voices, drum kits, the second drum part, muted parts and Mega Voice parts (guitars, basses, strings, brass) sound in their place: no odd sounds, drums play on drums.
- **The synthesizer's sound can be recorded** in the Recorder window: on the Audio tab the Source is either "Audio device" (the input, e.g. the piano's USB audio) or "Built-in synthesizer" (inside the program, without noise).
- **Selectable audio output:** an Output row above the Input on the Audio tab, with a Test button; the synthesizer can play through ASIO or a low-latency Windows Audio output.
- **A MIDI keyboard instead of or beside the piano:** with the keyboard chosen in the MIDI In row you can play on the Mixer channels, without the piano on the built-in synthesizer.

### Changed
- **Connection Settings and MIDI and Audio Settings, the same on Windows and iPad.** The Connection window holds only how the piano is reached: IP address, Connection mode, the piano's MIDI port; with "(automatic)" the port found is shown below. The new MIDI and Audio Settings window in the Tools menu has two tabs: MIDI (MIDI In, MIDI Out, SoundFont) and Audio (the former Audio Interface window, extended with the output). MIDI Out has no "(none)" item any more. Earlier settings are taken over.
- **The audio device is not restarted needlessly.** No gap when changing tabs; with ASIO the input stays open with the output, so there is none when a recording starts either.
- **ASIO: a buffer size set in the driver's own control panel is taken over** (tested with the Yamaha Steinberg USB ASIO). An open input always has channels selected, and the program remembers them per device.
- **If the chosen audio device is not available** (e.g. the piano is switched off), the synthesizer plays through the system's default output; the choice is kept.
- **iPad interface:** movable tool windows; lists, menus, buttons and sliders sized for fingers; default zoom 1.3; long press instead of right click; a help mode ("?" button) instead of tooltips; landscape only. The rewind and forward buttons step a beat on one tap and a measure on two quick taps.
- **Top bar:** icons of equal size, a scrollable icon row in a narrow window. The Recorder window is less tall, the position slider moved beside the Play button.
- **Main menu:** items meant only for the piano are greyed without it; the status bar says when the piano is not available. OK buttons in the settings windows.
- **About window** and **README** with a new structure and text, and new screenshots.

### Fixed
- The second drum part (channel 9) is no longer shifted by transposing.
- The song is no longer out of tune after changing the SoundFont (the pitch bend range is kept).
- On Windows the main window no longer stays in the background at start.
- Scores: the fermata goes above the accent and the chord, the fingering above the fermata.
- The cursor line and the PDF score highlight are no longer a measure late in 13 Classics songs with the piano's player.
- pdf2musicxml: flags, repeat signs, voltas, Segno, D.S. and Coda in the Bonus song scores; "cresc.".
- Two small memory leaks in song loading and the message queue.

The full list is in [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) (in Hungarian).

### Known issues
- The Release build closed once when an ASIO device used by another program (Creative, beside Voicemeeter) was chosen on the Audio tab; it did not happen again (normally an error message is shown). If it happens, restart the program and choose another device.
- With the Yamaha Steinberg USB ASIO the Buffer size list shows only the current value; the size is set with the Control Panel button in the driver's own window, and the program takes it over after it is closed.
- On the iPad the Latency row shows the output latency without the buffer size (on Windows with it); this does not affect how it works.
- Some of the MusicXML scores converted from PDF are still faulty; the score check recommends the PDF score then, if there is one.

### Installation
Unpack the ZIP file into any folder and start `ConPianist.exe`. The `Resources` folder (with the new `soundfonts` folder: the bundled SoundFont and its licence) and the `.dll` files must stay beside the `.exe`. Your own SoundFonts go into `%APPDATA%\ConPianist\SoundFonts`. Audio recording needs the piano's USB driver (Yamaha Steinberg USB Driver), MP3 needs the LAME encoder (see the 5.0.1 release notes).

### iPad version (preview)
The iPad version can be downloaded separately from the release (`ConPianist-5.3-iPad-preview.zip`, with the `.ipa` and the licences). The interface is made for touch now, and with the built-in synthesizer the program plays without the piano, too.
- **Installing:** the `.ipa` is unsigned; sign and install it with your own Apple ID, e.g. with Sideloadly or AltStore. With a free Apple ID the signature expires after 7 days and the app must be installed again.
- **Requirement:** iPadOS 15 or later. Tested on an iPad Pro 12.9" (5th generation, M1).
- **Connection:** the default is "USB only" (a USB cable to the piano); the network works too, but is slow on the iPad.
- **Data:** songs, scores, SoundFonts, OTS and style files can be copied with the Files app into the ConPianist folder in the iPad's own storage, in the same layout as `%APPDATA%\ConPianist` on the PC. The program's log is there too, in the Logs folder.

</details>
