## ConPianist 5.2

Fő újdonságok: **PDF-kotta ütemkövetéssel**, **dalfeltöltés USB-n** (a zongora saját lejátszója Wi-Fi nélkül is), valamint a kottanézet sok fejlesztése: nagyítás, állítható hangjegy-térköz, görgetés lejátszás közben, és a kotta ellenőrzése a MIDI-fájlhoz.

### Új
- **PDF-kotta a Kotta fülön, ütemkövetéssel.** A Songs → PDF Score mappa Yamaha-kottái, a Bonus dalok, és minden MIDI-fájl mellett álló, azonos nevű `.pdf` megjelenik a Kotta fülön. Ha a kotta JSON-fájlja is megvan (a Yamaha-kottáknál mindig), lejátszás közben kis sarokjelek mutatják az éppen szóló ütemet, egy narancs vonal az ütést, és a program lapoz. Az ismétléseket és a felütést is követi. Dupla kattintás egy ütemre: oda ugrik a lejátszás; Ctrl+kattintás: A jel, Ctrl+Shift+kattintás: B jel. Ha MusicXML is van, a Kotta menü Formátum pontjában lehet váltani.
- **Dalfeltöltés USB-n.** USB-kapcsolatnál a program rendszerüzenetekben tölti fel a dalt a zongorára, ahogy a Smart Pianist. Így a zongora saját lejátszója, a Stream Lights és a Segéd Wi-Fi-adapter nélkül is működik, a saját MIDI-fájlokkal és a beépített dalokkal is.
- **A kotta nagyítása a felülettől függetlenül** (MusicXML és PDF): Ctrl+görgő, Ctrl+„+”/„−”/0, iPaden két ujjal, vagy a Kotta menü Nagyítás almenüje. A nagyított kotta görgethető.
- **Állítható hangjegy-térköz** a MusicXML-kottához (Kotta menü → Térköz): Szoros, Normál (az alap), Tág, Nagyon tág, és Egyéni 1,0 és 3,0 között. A hangok szellősebbek lesznek, a méretük nem változik.
- **A kotta ellenőrzése** (Kotta menü): összeveti a betöltött kottát a dal MIDI-fájljával, megmondja, honnan követi a kotta a dalt, és melyik ütemekben térnek el a hangok (a kotta saját ütemszámaival). Az eredmény szövegfájlba is menthető.
- **A zongora beépített dalainak kimentése MIDI-fájlba** (Főmenü → ESZKÖZÖK → Export, csak saját használatra), egyenként vagy mappánként.
- **Dalválasztó:** a Bonus dalok eredeti címmel, zeneszerzővel, a megjelenésük sorrendjében, ha a dalok listája a mappában van.

### Változott
- **Kapcsolat módja választható** a Kapcsolat beállításainál: „USB, ha nincs: hálózat” (az alap), „Csak USB”, „Csak hálózat”. Az USB mindig elsődleges, ha elérhető. Az állapotsor mutatja, hogyan csatlakozott a program.
- **A lejátszók új neve:** „A zongora lejátszója”, „Saját lejátszó a zongorán”, „Saját lejátszó MIDI-eszközön”.
- **Görgetés lejátszás közben:** a kézi görgetés nem vész el; a húzás elengedése vagy az utolsó görgőkattanás után egy másodperccel a kotta visszaugrik a lejátszott sorra. Ha az alsó sorból bármennyi látszik, csak annyit csúszik, hogy teljesen látsszon.
- **Duola, triola és a többi tuplet jele a gerendához kerül**, az ujjrend azon túl, külön sorba.
- **A Kotta menü oldalra nyíló almenükkel** (Formátum, Szólamok, Hangszernevek, Oldalak, Nagyítás, Térköz); a Dalválasztó Kotta oszlopa a PDF-kottát is jelzi.
- **Az OTS Link minden indításkor kikapcsolva indul**, ahogy a Yamaha hangszereken.
- A Főmenüben a nyelvválasztás oldalra nyíló almenü.

### Javítva
- **MusicXML-kotta:** a követővonal nem csúszik el több kulcs- vagy előjegyzésváltásnál egy ütem elején (Cakewalk, Impromptu op.90-2, Tango); üres kottasornál nem nyúlik át az oldalon, és a kotta tovább görget; nem lesz összenyomott az első sor (Feuillet d'album); a hibás triolajeles kották nem omlanak össze; a vonal a kotta elején vár, amíg a dal üres bevezető ütemei szólnak.
- **Saját lejátszó:** a dal az első ütemétől számoz, ahogy a zongora, így 28 dalban (13 Classics-, 15 Bonus-dal) nem csúszik el egy ütemmel a PDF-kotta kiemelése.
- **pdf2musicxml:** ütemmutató a Bonus dalok kottáiban is; szám nélküli triolák zászlós hanggal és gerendás párral (Czerny100 99).

A teljes lista a [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) fájlban van.

### Ismert hibák
- A PDF-ből átalakított MusicXML-kották egy része még hibás; a kotta ellenőrzése ilyenkor a PDF-kottát ajánlja, ha van.
- Doricóból exportált kottánál a le nem zárt pedálvonalak egymás alá torlódhatnak, a sor elején több kapcsos zárójel jelenhet meg, és a tempófeliratok egymásra csúszhatnak.
- A hang és a MIDI egymáshoz igazítása a meghajtó által jelzett késésen alapul; ha a meghajtó pontatlan értéket jelez, a hang néhány ezredmásodperccel elcsúszhat.
- A PDF-kotta csak Windowson és iPaden jelenik meg.

### Telepítés
Csomagold ki a ZIP-fájlt egy tetszőleges mappába, és indítsd el a `ConPianist.exe`-t. A `Resources` mappának és a `.dll` fájloknak (köztük az új `pdfium.dll`-nek) az `.exe` mellett kell maradniuk. A PDF-kották a `%APPDATA%\ConPianist\Songs\PDF Score` mappába kerülnek (a Yamaha-kották PDF-, JSON- és MIDI-fájljai), vagy egy MIDI-fájl mellé, azonos néven. A hangfelvételhez a zongora USB-meghajtója kell (Yamaha Steinberg USB Driver), az MP3-hoz a LAME kódoló (lásd az 5.0.1 kiadási jegyzetét).

### iPad-változat (próbaváltozat)
A release-ben külön letölthető az iPad-változat is (`ConPianist-5.2-iPad-preview.zip`, benne az `.ipa` és a licencek). Ez próbaváltozat: a program fut, a zongorához csatlakozik, a kotta és az OTS működik, de a felülete még nincs érintésre alakítva (a gombokat néha többször kell megérinteni, az ablakok az asztali elrendezést követik).
- **Telepítés:** az `.ipa` aláíratlan, a saját Apple ID-ddal kell aláírni és telepíteni, például a Sideloadlyval vagy az AltStore-ral. Ingyenes Apple ID-vel az aláírás 7 nap után lejár, ilyenkor újra kell telepíteni.
- **Követelmény:** iPadOS 15 vagy újabb. Kipróbálva iPad Pro 12,9" (5. generáció, M1) gépen.
- **Kapcsolat:** az alap a „Csak USB” (USB-kábellel a zongorához); hálózaton is működik, de iPaden lassú.
- **Adatok:** a dalokat, kottákat, az OTS- és a stílusfájlokat a Fájlok alkalmazással lehet az iPad saját tárhelyén lévő ConPianist mappába másolni, ugyanabban a szerkezetben, mint a PC-n a `%APPDATA%\ConPianist` mappában. A program naplója ugyanitt, a Logs mappában van.

<details>
<summary>English</summary>

## ConPianist 5.2

Highlights: **PDF scores with bar following**, **song upload over USB** (the piano's own player without Wi-Fi), and many improvements of the score view: zoom, adjustable note spacing, scrolling during playback, and a check of the score against the MIDI file.

### New
- **PDF score in the Score tab, with bar following.** The Yamaha scores of the Songs → PDF Score folder, the Bonus songs, and any `.pdf` of the same name next to a MIDI file are shown in the Score tab. When the score's JSON file is there too (always for the Yamaha scores), small corner marks show the measure being played, an orange line the beat, and the program turns the pages. Repeats and pickups are followed. Double click a measure to jump there; Ctrl+click sets the A mark, Ctrl+Shift+click the B mark. When there is a MusicXML score too, the Format item of the Score menu switches between them.
- **Song upload over USB.** Over USB the program uploads the song to the piano in system exclusive messages, like Smart Pianist. So the piano's own player, Stream Lights and Guide work without a Wi-Fi adapter too, with your own MIDI files and the built-in songs.
- **Score zoom independent of the user interface** (MusicXML and PDF): Ctrl+wheel, Ctrl+"+"/"−"/0, two fingers on the iPad, or the Zoom submenu of the Score menu. A zoomed score can be scrolled.
- **Adjustable note spacing** for MusicXML scores (Score menu → Spacing): Tight, Normal (default), Wide, Very Wide, and Custom between 1.0 and 3.0. The notes get more room, their size does not change.
- **Check Score** (Score menu): compares the loaded score with the song's MIDI file, tells where the score follows the song and in which measures the notes differ (with the score's own measure numbers). The result can be saved to a text file.
- **Saving the piano's built-in songs to MIDI files** (main menu → TOOLS → Export, for personal use only), one by one or by folder.
- **Song Selector:** the Bonus songs with their original titles and composers, in the order they were published, when the list of the songs is in the folder.

### Changed
- **The connection mode can be chosen** in Connection Settings: "USB, otherwise network" (default), "USB only", "Network only". USB always comes first when available. The status bar shows how the program is connected.
- **New names of the players:** "Piano's own player", "Own player on the piano", "Own player on MIDI device".
- **Scrolling during playback:** scrolling by hand is kept; one second after the drag is released or after the last wheel step the score returns to the row being played. When any part of the bottom row is visible, it only slides up until the row is fully shown.
- **The sign of duplets, triplets and other tuplets goes next to the beam**, the fingering beyond it, in a row of its own.
- **The Score menu has submenus** (Format, Score Parts, Instrument Names, Pages, Zoom, Spacing); the Score column of the Song Selector shows PDF scores too.
- **OTS Link is off whenever the program starts**, like on the Yamaha instruments.
- The language choice in the main menu is a submenu.

### Fixed
- **MusicXML score:** the follow line no longer runs ahead after several clef or key changes at the start of a measure (Cakewalk, Impromptu op.90-2, Tango); with an empty staff it no longer spans the page and the score keeps scrolling; the first system is no longer squeezed (Feuillet d'album); scores with broken tuplet marks no longer crash; the line waits at the start of the score while the song's empty lead-in measures play.
- **Own player:** the song is counted from its first measure, like on the piano, so the PDF score highlight is no longer one measure off in 28 songs (13 Classics, 15 Bonus songs).
- **pdf2musicxml:** time signatures in the Bonus song scores too; triplets without a number made of a flagged note and a beamed pair (Czerny100 99).

The full list is in [CHANGELOG.md](https://github.com/Viktor318/conpianist/blob/develop/CHANGELOG.md) (in Hungarian).

### Known issues
- Some of the MusicXML scores converted from PDF are still faulty; Check Score then recommends the PDF score, if there is one.
- In scores exported from Dorico, pedal lines that are not closed may pile up, several braces may appear at the start of a system, and tempo texts may overlap.
- The audio is lined up with the MIDI using the latency the driver reports; if the driver reports an inaccurate value, the audio may be off by a few milliseconds.
- PDF scores are shown only on Windows and on the iPad.

### Installation
Unzip the file to any folder and start `ConPianist.exe`. The `Resources` folder and the `.dll` files (among them the new `pdfium.dll`) must stay next to the `.exe`. PDF scores go into `%APPDATA%\ConPianist\Songs\PDF Score` (the PDF, JSON and MIDI files of the Yamaha scores), or next to a MIDI file, with the same name. Audio recording needs the piano's USB driver (Yamaha Steinberg USB Driver), MP3 needs the LAME encoder (see the 5.0.1 release notes).

### iPad version (preview)
The release also has the iPad version as a separate download (`ConPianist-5.2-iPad-preview.zip`, with the `.ipa` and the licenses). It is a preview: the program runs, connects to the piano, the score and the OTS work, but the user interface is not adapted to touch yet (buttons sometimes need several taps, the windows follow the desktop layout).
- **Installation:** the `.ipa` is unsigned; sign and install it with your own Apple ID, e.g. with Sideloadly or AltStore. With a free Apple ID the signature expires after 7 days, then it has to be installed again.
- **Requirements:** iPadOS 15 or later. Tested on an iPad Pro 12.9" (5th generation, M1).
- **Connection:** "USB only" is the default (USB cable to the piano); the network works too, but it is slow on the iPad.
- **Data:** songs, scores, OTS and style files can be copied with the Files app into the ConPianist folder on the iPad (On My iPad › ConPianist), in the same structure as in `%APPDATA%\ConPianist` on the PC. The program's log is there too, in the Logs folder.

</details>
