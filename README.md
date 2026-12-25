# ConPianist

> Ez a [hugbug/conpianist](https://github.com/hugbug/conpianist) projekt **[Viktor318](https://github.com/Viktor318/conpianist) általi saját forkja**, saját célú, magánhasználatú továbbfejlesztésre, egy Yamaha CSP-170 zongorához. English: [README.en.md](README.en.md).

A **ConPianist** (Connected Pianist) a Yamaha CSP (Clavinova Smart Piano) sorozatú digitális zongorák vezérlőprogramja, a Yamaha „Smart Pianist” alkalmazásának alternatívája. Ez a változat **Windowson** és **iPaden** fut: a zongorát hálózaton vagy USB-kábelen éri el, és zongora nélkül is tud dalokat lejátszani a beépített szintetizátorán vagy egy MIDI-eszközön.

![A főablak](docs/screenshots/main-hu.png)

## Tartalom

- [Letöltés és telepítés](#letöltés-és-telepítés)
- [Funkciók](#funkciók): [Kapcsolat](#kapcsolat) · [Lejátszás](#lejátszás) · [Kotta](#kotta) · [Hangszín és Keverő](#hangszín-és-keverő) · [Élő játék](#élő-játék) · [Kíséret és OTS](#kíséret-és-ots) · [Felvétel](#felvétel) · [A zongora beállításai](#a-zongora-beállításai) · [Beépített szintetizátor](#beépített-szintetizátor) · [iPad](#ipad)
- [Erről a forkról](#erről-a-forkról)
- [Segédprogramok](#segédprogramok)
- [Tervek](#tervek)
- [Köszönetnyilvánítás](#köszönetnyilvánítás)

## Letöltés és telepítés

### Windows

A lefordított, 64 bites változat a [Releases](https://github.com/Viktor318/conpianist/releases) oldalon található. A ZIP-fájlt egy tetszőleges mappába kell kicsomagolni, és a `ConPianist.exe`-t elindítani. A `Resources` mappának és a `.dll` fájloknak az `.exe` mellett kell maradniuk.

A program adatai a `%APPDATA%\ConPianist` mappában vannak:

| Mappa | Mi van benne |
|---|---|
| `Songs` | a dalok és a kották; innen indul a megnyitás |
| `Songs\User Songs\Recorded Songs` | a felvételek |
| `Songs\Demo Midi Songs` | ide érdemes másolni a ZIP `Demo Midi Songs` mappáját |
| `Styles` | a gyári OTS-hez a Yamaha hangszerek stílusfájljai (nincsenek a ZIP-ben), modell szerinti almappákban |
| `SoundFonts` | saját hangkészletek a beépített szintetizátorhoz (`.sf2`, `.sf3`) |

A gyári OTS-hez a stílusfájlokat a `Styles` mappa `CVP-809`, `CVP-709`, `Genos`, `PSR-SX900`, `PSR-SX700`, `PSR-SX600`, `PSR-S970` vagy `PSR-S950` almappájába kell tenni, majd a Főmenü › ESZKÖZÖK › Gyári OTS beolvasása pontot választani.

### iPad

Az iPad-változat nincs az App Store-ban. Forrásból fordítható (a repóban lévő GitHub Actions munkafolyamattal, Mac nélkül is), és a számítógépről telepíthető az iPadre. A program mappája a Fájlok alkalmazásban látszik; a dalok, a kották és a saját hangkészletek oda másolhatók.

## Funkciók

### Kapcsolat

- **Hálózaton vagy USB-kábelen**, Wi-Fi nélkül is. A Kapcsolat beállításaiban a Kapcsolat módja: „USB, ha nincs: hálózat”, „Csak USB” vagy „Csak hálózat”. A zongora MIDI-portját a program magától megtalálja, és kiírja, melyiket választotta.
- **Állapotvesztés nélkül csatlakozik:** induláskor beolvassa a zongora teljes állapotát, és megjeleníti.
- **A kapcsolat magától helyreáll**, ha az USB-kábelt kihúzták és visszadugták.
- **Zongora nélkül is használható:** ha a zongora nem érhető el, a lejátszás a MIDI Outra vált. Ez alapból a beépített szintetizátor; a MIDI- és audiobeállításokban más MIDI-eszköz is megadható (például loopMIDI-n át egy szoftveres hangszer).
- **Ugyanabban az állapotban indul, ahogy bezárták:** lejátszási mód, hangszínek, kíséret, Keverő, a betöltött dal és a pozíció, az ablakok helye.

![Kapcsolat beállításai](docs/screenshots/connection-hu.png)

### Lejátszás

- **Négy lejátszási mód**, a bal panelen választható:
  - *Zongora* (a zongora lejátszója): Stream Lights és Segéd, hálózaton és USB-n is;
  - *Saját* (saját lejátszó a zongorán): a ConPianist játssza a dalt a zongora hangján;
  - *MIDI Out* (saját lejátszó MIDI-eszközön): a MIDI- és audiobeállításokban megadott MIDI Outon, vagyis a beépített szintetizátoron vagy egy MIDI-eszközön, zongora nélkül is;
  - *Audio*: a dal korábban felvett hangja szól a kottával együtt, zongora nélkül is a zongora hangján.
- **Dalválasztó:** a zongora beépített dalai a Smart Pianist mappaszerkezetében, és a saját mappák MIDI-fájljai almappákkal, kereséssel, a dal tempójával. A Bonus dalok eredeti címmel és zeneszerzővel jelennek meg.
- **Lejátszási lista:** a dalok egymás után, kottával; a teljes lista vagy egy dal ismétlésével.
- **Konvertálás FLAC-ba:** a Lejátszási lista dalainak hangját a program felveszi a zongoráról (USB-n), egy fájlba vagy szólamonként külön (jobb kéz, bal kéz, kíséret); ezek szólnak az Audio módban.
- **Vezérlés:** indítás, szünet, pozíció, ugrás ütemenként, a gombot hosszan nyomva a dal elejére és végére; A–B ismétlés.
- **Tempó, transzponálás, hangerő**; a saját lejátszónál **sebesség** a dal saját tempójához képest, a tempóváltások megtartásával.
- **Szólamok:** kíséret, jobb kéz, bal kéz külön kapcsolható.
- **Stream Lights** (ki, be, lassú, gyors) és **Segéd** (vezetett gyakorlás) a zongora lejátszójával.
- **A zongora beépített dalai kimenthetők** MIDI-fájlba, saját használatra.

![Dalválasztó](docs/screenshots/song-selector-hu.png)

### Kotta

- **MusicXML-kotta** (`.musicxml`, `.xml`, `.mxl`) a lejátszással szinkronban, akkordjelölésekkel és ujjrenddel. A kottát a dal mellé, külön fájlban kell megadni.
- **PDF-kotta** a Kotta fülön: a dal mellé tett PDF, a kotta JSON-fájlja alapján ütemkövetéssel és lapozással.
- **Követi az ismétléseket:** ismétlőjel, kapu, D.C., D.S., Fine, Coda.
- **Ugrás dupla kattintással** az ütemre; az A–B jelek a kottában egérrel mozgathatók.
- **Nagyítás** a felülettől függetlenül, állítható hangjegy-térköz, görgetés lejátszás közben.
- **A kotta ellenőrzése** a dal MIDI-fájljához, az eltérő ütemek listájával.

### Hangszín és Keverő

- **A zongora minden hangszíne** (több mint hétszáz) a Fő, a Réteg és a Bal kéz szólamhoz; oktáveltolás és osztáspont.
- **Keverő** a dal 16 csatornájához: be- és kikapcsolás, hangerő, tér, zengetés, kórus, szintjelző.
- **A dal csatornáinak hangszíne módosítható** a Keverőben; a panelhangok mellett a zongora XG, GM2 és GS hangszínei is választhatók, pontos névvel.
- **Csatornamenü:** hangszín átvétele a Hangszín fülről, alaphelyzet csatornánként.
- **A lejátszó váltásakor a beállítások megmaradnak;** a zongora és a MIDI Out között a hangszínek a Yamaha ↔ General MIDI megfelelőjükre váltanak.

![Hangszínválasztás](docs/screenshots/voices-hu.png)

![Keverő](docs/screenshots/mixer-hu.png)

### Élő játék

- **Virtuális billentyűzet**, átméretezhető; a saját lejátszónál mutatja a jobb és a bal kéz lejátszott hangjait.
- **Játék MIDI-billentyűzetről** (MIDI In, a zongora mellett vagy helyett) és a virtuális billentyűzetről, a beállított transzponálással.
- **Két mód:** a zongora saját hangján (a Hangszín fül szólamaival), vagy a Keverő egy vagy több csatornáján rétegezve, csatornánkénti hangszínnel, hangerővel és oktávval.

### Kíséret és OTS

- **Kíséret ablak** a zongora stílusaihoz: indítás, Sync Start, szakaszok (Intro 1–3, Main A–D, Fill In, Break, Ending 1–3), Tap Tempo, a felismert akkord kijelzése.
- **Mind a 470 stílus** kategóriák szerint, ütemmutató szerinti szűrővel.
- **Akkordfelismerés és split pont**; a kíséret részei (Dob, Basszus, Egyéb) külön kapcsolhatók.
- **Nyolc regisztrációs memória** saját névvel (stílus, tempó, hangnem, szólamok, a kíséret keverője), F1–F8 gyorsbillentyűvel.
- **Kíséret keverő** a kíséret nyolc szólamához, zengetéssel és kórussal.
- **OTS (One Touch Setting):** stílusonként 8 saját és 4 gyári beállítás. A gyári OTS a Yamaha CVP, Genos és PSR hangszerek stílusfájljaiból olvasható be, a CSP-170 hangszíneire fordítva.

![Kíséret és OTS](docs/screenshots/accompaniment-hu.png)

### Felvétel

- **Az élő játék felvétele MIDI-fájlba:** a zongora billentyűi, a MIDI-billentyűzet és a virtuális billentyűzet.
- **Három mód:** kíséret nélkül, a zongora kíséretével (a játék és a kíséret külön fájlba is), vagy a saját lejátszó dala fölé, rétegenként.
- **Metronóm, beszámolás, automatikus indítás** az első hangra; visszahallgatás, kvantálás mentéskor.
- **A fájlba bekerül** a hangnem, a felismert akkordok, a tempóváltások, a hangszínek és a keverőbeállítások, így kottaszerkesztőben (Dorico, MuseScore) kotta készíthető belőle.
- **Hangfelvétel a MIDI-felvétel mellé:** a zongora hangja USB-n (a CSP-170 hangkártyaként, ASIO-val), a MIDI-fájllal pontosan egy időben kezdődve. WAV, FLAC, OGG vagy MP3 (az MP3-hoz a LAME kódoló kell), normalizálással.

![Felvétel](docs/screenshots/recording-hu.png)

### A zongora beállításai

- **Piano Room:** fedél helyzete, fényesség, környezet, billentés érzékenysége, hangolás, rezonanciák, a billentyűzet külön transzponálása.
- **Hangerőegyensúly** a stílus, a fő, a bal, a réteg, a dal, a mikrofon és az aux in csatornára.
- **Állapot mentése és betöltése** (`.conmem`): a beállítások egy dalhoz rendelhetők, a dal csatornáinak saját hangszíneivel együtt.
- **Kétnyelvű felület** (magyar, angol): Főmenü › NYELV / LANGUAGE.

### Beépített szintetizátor

- **Dalok lejátszása zongora nélkül,** SoundFont hangkészlettel. Ez az alapértelmezett MIDI Out; a MIDI- és audiobeállítások MIDI fülén állítható, a hangkimenet az Audio fülön választható.
- **A programmal a GeneralUser GS hangkészlet jön;** saját `.sf2` vagy `.sf3` fájl a `SoundFonts` mappába másolható, és a Hangkészlet listából választható.
- **Érti a zongora dalait:** a zongora hangszíneit és dobkészleteit a betöltött hangkészlet legközelebbi hangjára fordítja (XG, Mega Voice, a dobkészletek kiosztása), és követi a dalok fényesség-, burkológörbe-, zengetés- és kórusbeállításait.
- **Térképfájl a hangkészlethez:** a hangkészlet mellé tett, azonos nevű `.map` fájl megadja, hogy a zongora hangszíneit a hangkészlet melyik hangja játssza.
- **Választható hangkimenet,** Windowson ASIO-n vagy kis késésű Windows Audio kimeneten is.

### iPad

- **Ugyanazok a beállítóablakok, mint Windowson:** Kapcsolat beállításai, MIDI- és audiobeállítások.
- **Érintésre alakított felület:** nagyobb gombok és listák, hosszú érintés a jobb gomb helyett, mozgatható segédablakok, fekvő tájolás.
- **Súgó mód:** a felső sáv „?” gombjával a megérintett vezérlő súgószövege jelenik meg.
- **MIDI-billentyűzet a zongora helyett vagy mellett:** a MIDI- és audiobeállításokban a MIDI In listából választható; a zongora közben hálózaton elérhető marad.
- **MIDI Out:** a beépített szintetizátor, a program saját virtuális portja (más szintetizátor-alkalmazásoknak), vagy egy másik alkalmazás vagy eszköz portja.
- **A beépített szintetizátor hangja felvehető** a Hangkártya ablakban.
- **Ami iPaden nincs:** MP3-mentés.

![A főablak iPaden](docs/screenshots/ipad-main-hu.png)

## Erről a forkról

Az eredeti programhoz képest ebben a változatban új: a magyar felület, az USB-kapcsolat, a saját lejátszó és a Dalválasztó, a MIDI Out és a beépített szintetizátor, a Lejátszási lista és a lejátszás hangfelvételből, az élő játék és a felvétele, a hangfelvétel, a Kíséret, az OTS és a kíséret keverő, a PDF-kotta és a kotta ismétléskövetése, az iPad-változat, valamint számos összeomlás és lefagyás javítása. A fordítás mai eszközökkel történik (Visual Studio 2026, JUCE 9.0.7, vcpkg).

A részletes változáslista verziónként a [CHANGELOG.md](CHANGELOG.md) fájlban található.

## Segédprogramok

A `Tools` mappában:

- **Üres kezdő ütemek törlése** a zongora dalaiból mentett MIDI-fájlokból, hogy a fájl, a kotta és a zongora dala ütemre egyezzen: [Tools/README.md](Tools/README.md).
- **pdf2musicxml:** kotta-PDF-ből MusicXML-kottát készít a kottanézethez, és a dal MIDI-fájljával összeveti: [Tools/pdf2musicxml/README.md](Tools/pdf2musicxml/README.md).
- **midi2musicxml:** a dal MIDI-fájljából készít zongorakottát, akkordjelekkel és dalszöveggel, ha a fájlban van: `Tools/midi2musicxml.py`.

## Tervek

A következő verziók terve a [docs/Tervek.md](docs/Tervek.md) fájlban található. Az 5.4 után: hibajavítások (5.5), az akkordmenet-lejátszó, a MIDI áthangszerelő, az élő játék a Keverőn és a kotta létrehozása MIDI-fájlból (5.6), a kottakezelés fejlesztése (5.7). Párhuzamosan készül egy magyar kézikönyv (PDF).

## Köszönetnyilvánítás

Az eredeti program [hugbug](https://github.com/hugbug/conpianist) munkája. A ConPianist a következő könyvtárakat használja:

- [JUCE](https://juce.com) a felülethez, a MIDI- és a hangkezeléshez;
- [Lomse](https://github.com/lenmus/lomse) a kották megjelenítéséhez;
- [PDFium](https://pdfium.googlesource.com/pdfium/) a PDF-kották megjelenítéséhez (a [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries) kész fordításaival);
- [Arduino AppleMIDI Library](https://github.com/lathoub/Arduino-AppleMIDI-Library) a zongorával való hálózati kommunikációhoz;
- [TinySoundFont2](https://github.com/anzz1/TinySoundFont2) (a [TinySoundFont](https://github.com/schellingb/TinySoundFont) folytatása) és [stb_vorbis](https://github.com/nothings/stb) a beépített szintetizátorhoz.

A beépített szintetizátor hangkészlete a [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS) (S. Christian Collins); a licence a `Resources/soundfonts` mappában található.
