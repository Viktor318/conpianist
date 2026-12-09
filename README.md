# ConPianist

> Ez ennek a projektnek **[Viktor318](https://github.com/Viktor318/conpianist) általi saját fork-ja**, saját célú, magánhasználatú továbbfejlesztésre. Az eredeti projekt: [hugbug/conpianist](https://github.com/hugbug/conpianist). Az angol nyelvű eredeti README a [README.en.md](README.en.md) fájlban található.

**ConPianist**, vagyis **Connected Pianist**, egy alkalmazás a Yamaha CSP (Clavinova Smart Piano) sorozatú digitális zongorák vezérlésére. Alternatívája a Yamaha saját "Smart Pianist" alkalmazásának. A Smart Pianist-tel ellentétben, ami iOS-en és Androidon fut, a Connected Pianist asztali rendszerekre készült — macOS, Windows és Linux alá. iPad-en is működik.

## Letöltés

A lefordított, Windowson (64 bit) futtatható változat a [Releases](https://github.com/Viktor318/conpianist/releases) oldalon található. A ZIP-fájlt egy tetszőleges mappába kell kicsomagolni, és a `ConPianist.exe`-t elindítani. A `Resources` mappának és a `.dll` fájloknak az `.exe` mellett kell maradniuk. A dalok és kották megnyitása alapból a `%APPDATA%\ConPianist\Songs`, a zongoraállapot (`.conmem`) mentése és betöltése a `%APPDATA%\ConPianist` mappában indul (mindkettő a saját, utoljára használt mappáját megjegyzi); a felvételek a `Songs\User Songs\Recorded Songs` mappába kerülnek. A ZIP-ben lévő `Demo Midi Songs` mappa tartalmát érdemes a `%APPDATA%\ConPianist\Songs\Demo Midi Songs` mappába másolni. A gyári OTS-hez a Yamaha hangszerek stílusfájljai kellenek (ezek nincsenek a ZIP-ben): a `%APPDATA%\ConPianist\Styles` mappa modell szerinti almappáiba (`CVP-809`, `CVP-709`, `Genos`, `PSR-SX900`, `PSR-SX700`, `PSR-SX600`, `PSR-S970`, `PSR-S950`) kell tenni őket, majd a Főmenü → ESZKÖZÖK → Gyári OTS beolvasása pontot választani.

## Funkciók

A program egyelőre nem teljes értékű helyettesítője a hivatalos alkalmazásnak. Ennek ellenére már most is tud:
- csatlakozni a zongorához hálózaton vagy kábelen keresztül;
- állapotvesztés nélkül csatlakozni/újracsatlakozni: a program indításkor beolvassa a zongora teljes állapotát, és megjeleníti a felületen;
- **ugyanabban az állapotban indulni, ahogy bezárták**: bezáráskor a program elmenti a lejátszási módot, a hangszíneket, a Piano Room és a hangerőegyensúly beállításait, a kíséret beállításait (stílus, tempó, akkordfelismerés, split pont, a kíséret keverője), a Keverőt, a Lejátszás panelt, a betöltött dalt és a dalban elért pozíciót, és a következő indításkor ezeket visszaállítja; az ablakok helyét is megjegyzi;
- MIDI-fájlokat feltölteni a zongorára hálózaton keresztül;
- **a zongorához USB-kábelen is csatlakozni, Wi-Fi nélkül**: a zongora saját lejátszója USB-n is működik, a Stream Lights-szal és a Segéddel (a dalt a program rendszerüzenetekben tölti fel). A bal panel Lejátszás részében választható, ki játssza a dalt: „A zongora lejátszója”, „Saját lejátszó a zongorán” (a ConPianist lejátszója: tempó, transzponálás, ismétlés, szólamok, kotta szinkron; Stream Lights és Segéd nélkül) vagy „Saját lejátszó MIDI-eszközön”; a Kapcsolat beállításainál pedig, hogyan kapcsolódjon: „USB, ha nincs: hálózat”, „Csak USB” vagy „Csak hálózat”. A választást a program megjegyzi;
- **MIDI-fájlokat lejátszani más MIDI-eszközre is** (pl. loopMIDI-n keresztül szoftveres hangszerre, például a Cantabile-be): a Kapcsolat beállításaiban a MIDI Out és a MIDI In 2 állítható be; ha a zongora nem érhető el, a lejátszás automatikusan a MIDI-eszközre vált, a zongora mellett pedig a Lejátszás részben kézzel is választható. A Keverő ilyenkor szabványos MIDI-vezérlőket és General MIDI hangszíneket használ, a virtuális billentyűzet és a MIDI In 2 a Keverőben kiválasztott élő játék csatornákon (akár többön, rétegezve) szól, a beállított transzponálással;
- **dalt választani a Dalválasztóban** (felső sáv ikonja vagy a bal panel dalneve): a zongora beépített dalai (a Smart Pianist mappaszerkezetében) és a saját mappák MIDI-fájljai, kereséssel; hálózati lejátszásnál a zongora a saját dalát tölti be fájl nélkül, USB-n és MIDI-eszközön a dal mappájában lévő MIDI-fájlt; a dalhoz tartozó kotta a dal mappájából töltődik be;
- a lejátszó váltásakor (hálózat, USB, MIDI-eszköz) megtartani a Keverő és a bal panel beállításait; a zongora és a MIDI-eszköz között a hangszínek a Yamaha ↔ General MIDI megfelelőjükre váltanak;
- a feltöltött MIDI-fájlok lejátszását vezérelni: indítás, szünet, pozíció; ugrás ütemenként, a tekerőgombokat 1 másodpercig nyomva pedig a dal elejére, illetve az utolsó ütemre; lejátszás közben betöltött dal magától indul;
- a "stream lights" (billentyű-kivilágítás) vezérlése: ki, be, lassú, gyors;
- a segéd (vezetett gyakorlás) mód vezérlése: ki, be, mód kiválasztása;
- részek kiválasztása: kíséret, jobb kéz, bal kéz;
- kiválasztott szakasz lejátszása ismétlődő (loop) módban;
- hangerő, tempó, transzponálás beállítása; USB-s és MIDI-eszközös lejátszásnál **sebesség** a dal saját tempójához képest (a dal tempóváltásaival együtt);
- hangszínek kiválasztása (mind a hétszáznál is több) a fő, bal kezes és réteg (layer) hangokhoz;
- oktáveltolás és osztáspont (fő/bal) beállítása;
- keverő az összes klasszikus funkcióval: MIDI-csatornák ki/be kapcsolása, hangerő, pan, zengetés, zengetéstípus; a csatornák szintjelzője mutatja a megszólaló hangokat (a némított csatornáét szürkén);
- extra funkciók a keverőben: rész-kiválasztás MIDI-csatornánként, hangszín kiválasztása közvetlenül a MIDI-csatornákból;
- **a zenedarab csatornáinak hangszínét módosítani a keverőben** (pl. a jobb és bal kéz szólamát más hangszínen hallgatni): a panel hangokon kívül a zongora **XG, GM2 és GS hangszínei** is választhatók, pontos névvel;
- **virtuális billentyűzet**: átméretezhető (a felette lévő vonal húzásával), USB-s és MIDI-eszközös lejátszásnál mutatja a jobb és bal kéz szólamának lejátszott hangjait;
- **élő játék** a virtuális billentyűzettel és egy második MIDI-bemenettel (MIDI In 2), a beállított transzponálással: vagy a zongora saját hangján (a Hangszín fül beállításaival: Fő, Réteg, Bal kéz az osztásponttal), vagy a Keverőben kiválasztott egy vagy több csatornán (rétegezve) – a dalban nem használt csatornákon is, saját hangszínnel, hangerővel, pannal, zengetéssel és csatornánkénti oktávval; a Hangszín fül szólamainak beállításai egy kattintással átvehetők a Keverő csatornáira;
- **élő játék felvétele** külön, nyitva tartható ablakban (a felső sáv ikonjával): felveszi a virtuális billentyűzetet, a MIDI In 2-t és a zongora saját billentyűit, három módban: kíséret nélkül, a zongora kíséretével (stílus; a játék és a kíséret külön fájlba is menthető), vagy a saját lejátszó dala fölé (USB-n és MIDI-eszközön; rétegenként is, egy korábbi felvétel betölthető hozzá); a fájlnév megadható, dátum szerinti almappákkal és időbélyeggel; automatikus (első hangra induló, csend után leálló) vagy kézi indítással, metronómmal, csengővel és beszámolással; a felvétel visszahallgatható, mentéskor kvantálható, és a hangszínekkel, keverőbeállításokkal együtt önálló MIDI-fájlba menthető, amelyből kottaszerkesztővel (pl. Dorico, MuseScore) kotta készíthető; a fájlba bekerül a beállított hangnem, a felismert akkordok, a tempóváltások és a sávok hangszínneve is. Amíg a Smart Pianist is csatlakozik a zongorához, a zongora saját billentyűi nem kerülnek a felvételbe, mert a zongora ilyenkor nem küldi őket USB-n;
- **a zongora kíséretének (stílus) vezérlése** külön, nyitva tartható ablakban (a felső sáv ikonjával): indítás és leállítás, Sync Start, a szakaszok (Intro 1–3, Main A–D, Fill In, Break, Ending 1–3, Auto Fill), tempó Tap Tempóval, a kíséret hangereje, a felismert akkord kijelzése a darab (dúr vagy moll) hangneme szerint, gyorsbillentyűk (az Intro és az Ending is), amelyek a program minden ablakában működnek; a zongora mind a 470 stílusa kategóriák szerint választható a programba épített listából, a név mellett a stílus típusával és ütemmutatójával, ütemmutató szerinti szűrővel; akkordfelismerés (Full/Lower) és split pont, a billentyűről is megadható; a kíséret részei (Dob, Basszus, Egyéb) külön kapcsolhatók; **nyolc regisztrációs memória** (stílus, tempó, hangnem, a billentyűzet szólamai, a kíséret keverője) saját névvel, F1–F8 gyorsbillentyűvel;
- **kíséret keverő** külön ablakban a kíséret nyolc szólamához (Rhythm 1–2, Bass, Chord 1–2, Pad, Phrase 1–2): be- és kikapcsolás, hangerő, tér, zengetés, a szólam hangszínének nevével; dupla kattintás a stílus saját értékére állít vissza;
- **OTS (One Touch Setting)** külön, nyitva tartható ablakban (a felső sáv ikonjával vagy a Kíséret ablak OTS gombjával): stílusonként **8 saját beállítás** a Fő, a Réteg és a Bal szólamhoz (hangszín, be/ki, hangerő, oktáv, tér, zengetés), Shift+F1–F8-cal is behívható, és a stílusok **4 gyári OTS-e**, a Yamaha hangszerek (CVP-809, CVP-709, Genos, PSR-SX900/SX700/SX600, PSR-S970/S950) stílusfájljaiból beolvasva, a CSP-170 hangszíneire fordítva: Ctrl+F1–F4, OTS Linkkel a Main A–D gombokra; a gyári OTS is módosítható és menthető;
- hangerőegyensúly (balansz) beállítása külön, nyitva tartható ablakban a stílus/fő/bal/réteg/dal/mikrofon/aux in csatornákra: hangerő, tér, zengetés, zengetéstípus;
- **Piano Room** nyitva tartható ablakban (a felső sáv hangvilla ikonjával): a zongora hangzásának finomhangolása — fedél helyzete, fényesség, környezet (zengetés), billentés érzékenysége, hangolás, virtuális rezonanciamodellezés (VRM), tompító- és húrrezonancia, billentyűfelengedési hang;
- kották megjelenítése a lejátszási pozícióval szinkronban: a kottákat külön MusicXML-fájlban (`.musicxml`, `.xml` vagy tömörített `.mxl`) kell megadni (közvetlenül a MIDI-fájlból nem jeleníthető meg kotta); a kotta **követi az ismétléseket** (ismétlőjel, volta, D.C., D.S., Fine, Coda), egy ütemére duplán kattintva oda ugrik a lejátszás, a dal a kotta utolsó ütemével ér véget (akkor is, ha a MIDI-fájl tovább tart), és megjelennek benne az **akkordjelölések** és az **ujjrend**; az A–B ismétlés jelei a kottában egérrel mozgathatók, Ctrl+kattintással (a B Ctrl+Shift+kattintással) is megadhatók; hibás kottafájl nem fagyasztja le a programot;
- a regisztrációs memória (beállítások) MIDI-dalokhoz rendelése, **a zenedarab csatornáinak saját hangszíneivel együtt**;
- **kétnyelvű (magyar/angol) kezelőfelület** — a nyelv a Főmenü → NYELV / LANGUAGE pontban váltható.

## Képernyőképek

![Lejátszás kottával](docs/screenshots/playback-hu.png)

![Hangszínválasztás](docs/screenshots/voices-hu.png)

![Keverő](docs/screenshots/mixer-hu.png)

## Köszönetnyilvánítás

A ConPianist forráskódja a következő könyvtárakat tartalmazza:
- [Lomse](https://github.com/lenmus/lomse) a kották megjelenítéséhez;
- [PDFium](https://pdfium.googlesource.com/pdfium/) a PDF-kották megjelenítéséhez (a [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries) kész fordításaival, Windowson és iOS-en);
- [Arduino AppleMIDI Library](https://github.com/lathoub/Arduino-AppleMIDI-Library) a zongorával való hálózati kommunikációhoz;
- [TinySoundFont2](https://github.com/anzz1/TinySoundFont2) (a [TinySoundFont](https://github.com/schellingb/TinySoundFont) folytatása) és [stb_vorbis](https://github.com/nothings/stb) a beépített szintetizátorhoz (iPad és Windows).

A beépített szintetizátor hangkészlete a [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS) (S. Christian Collins), a licence a `Resources/soundfonts` mappában található.

## Erről a fork-ról

Ez a változat saját, magáncélú felhasználásra készül egy Yamaha CSP-170 zongorához, modern fejlesztői eszközökkel (Visual Studio 2026, JUCE 9.0.6, vcpkg) újra buildelve. Az eredeti programhoz képest a legfontosabb változások:
- kétnyelvű (magyar/angol) kezelőfelület, a szakkifejezések a CSP-170 magyar használati útmutatóját követik;
- a zenedarab csatornáinak hangszíne módosítható a keverőben, és a regisztrációs memóriába is mentődik;
- kapcsolat USB-n, Wi-Fi nélkül is: a zongora saját lejátszója (Stream Lights, Segéd) USB-n is működik, és választható a ConPianist saját lejátszója is, a dal saját tempójához képest állítható sebességgel; a lejátszó a bal panelen, a kapcsolat módja (USB, ha nincs: hálózat / Csak USB / Csak hálózat) a Kapcsolat beállításainál választható;
- Dalválasztó a zongora beépített dalaihoz és a saját dalokhoz, a Smart Pianist mappaszerkezetében;
- lejátszás más MIDI-eszközre is (pl. loopMIDI → Cantabile), zongora nélkül, General MIDI hangszínekkel;
- a lejátszott hangok megjelennek a virtuális billentyűzeten, amely át is méretezhető;
- élő játék a virtuális billentyűzettel és a MIDI In 2-vel, transzponálással: a zongora saját hangján (Hangszín fül) vagy a Keverő csatornáin (rétegezve, a dalban nem használt csatornákon is, csatornánkénti oktávval);
- a Keverő csatornamenüjében hangszín átvétele a Hangszín fülről, és Alaphelyzet csatornánként;
- élő játék felvétele MIDI-fájlba metronómmal, beszámolással, visszahallgatással és kvantálással, három felvételi móddal (a játék és a kíséret külön fájlba is; rétegenként a dal fölé), dátum szerinti almappákkal és időbélyeggel;
- a zongora hangjának felvétele a MIDI-felvétel mellé (a CSP-170 USB-n hangkártyaként, ASIO-val), a MIDI-fájllal pontosan egy időben kezdődve: WAV, FLAC, OGG vagy MP3 (az MP3-hoz a LAME kódoló kell), normalizálással; Hangkártya ablak az eszköz kiválasztásához, szintjelzővel;
- Kíséret ablak a zongora kíséretének (stílus) vezérléséhez, a Smart Pianistből el nem érhető Intro 2–3 és Ending 2–3 szakaszokkal, beépített stíluslistával, ütem szűrővel, akkordfelismerés- és split pont beállítással, nyolc regisztrációs memóriával;
- saját és gyári OTS a stílusokhoz, külön OTS ablakkal; a gyári OTS a Yamaha CVP, Genos és PSR hangszerek stílusfájljaiból, gyári OTS-enként választható, melyik hangszer változata legyen a gombon;
- kíséret keverő a kíséret nyolc szólamához, a kíséret részei (Dob, Basszus, Egyéb) a Kíséret ablakban, és nyitva tartható Hangerőegyensúly ablak Stílus csíkkal; szintjelző a Keverő csatornáin; nyitva tartható Piano Room;
- a kotta követi az ismétléseket, dupla kattintással ugrás az ütemre, az A–B jelek egérrel mozgathatók, akkordjelölések és ujjrend a kottában, tömörített MusicXML (`.mxl`), védelem hibás kottafájl ellen; frissebb kottamegjelenítő (Lomse 0.30);
- PDF-kotta a Kotta fülön (a Yamaha-kották és a Bonus dalok PDF-je, vagy egy MIDI-fájl melletti PDF), a kotta JSON-fájlja alapján ütemkövetéssel, lapozással, ismétlésekkel, ugrással és A–B jelekkel;
- a kotta nagyítása a felülettől függetlenül, állítható hangjegy-térköz, görgetés lejátszás közben (visszaugrás a lejátszott sorra), és a kotta ellenőrzése a dal MIDI-fájljához (az eltérő ütemek listájával);
- a zongora beépített dalainak kimentése MIDI-fájlba (saját használatra), a Bonus dalok eredeti címmel és zeneszerzővel a Dalválasztóban;
- a felvett MIDI-fájlba bekerül a hangnem, az akkordok, a tempóváltások és a sávok hangszínneve;
- a zongora XG, GM2 és GS hangszínei a Keverő menüjében, pontos névvel;
- a zongora billentyűzetének külön transzponálása a Piano Roomban;
- indulás a bezáráskori állapotban (lejátszási mód, hangszínek, kíséret, Keverő, dal, pozíció, az ablakok helye), a lejátszó váltásakor pedig a beállítások megmaradnak;
- ugrás a dal elejére és végére a tekerőgombok hosszan nyomásával;
- a kapcsolat az USB-kábel visszadugása után magától helyreáll;
- több összeomlás és lefagyás javítása (dalszöveget tartalmazó kották, MIDI-feltöltés, hálózati csatlakozás, szálkezelés);
- apróbb kényelmi javítások, pl. rákérdezés létező fájl felülírása előtt.

A részletes változáslista a [CHANGELOG.md](CHANGELOG.md) fájlban található.

A `Tools` mappában segédprogram van a zongora dalaiból mentett MIDI-fájlokhoz: törli az üres kezdő ütemeket (a beállító ütemet és az utána esetleg következő üres ütemeket), hogy a fájl, a kotta és a zongora dala ütemre egyezzen (leírás: [Tools/README.md](Tools/README.md)). A `Tools/pdf2musicxml` szkript a zongora dalaihoz tartozó kotta-PDF-ekből (vektoros és képként tárolt oldalakból is) MusicXML-kottát készít a kottanézethez, és a dal MIDI-fájljával összeveti (leírás: [Tools/pdf2musicxml/README.md](Tools/pdf2musicxml/README.md)).

**Tervezett fejlesztés:** a következő verziók terve a [docs/Tervek.md](docs/Tervek.md) fájlban található. Az 5.2 után az 5.3 következik: az iPad-változat (érintésre alakított felület, beépített szintetizátor), a beépített szintetizátor Windowson is, és az 5.2 tesztjeiből adódó javítások; majd az akkordmenet-lejátszó (5.4), a MIDI áthangszerelő és az élő játék a Keverőn (5.5), és a kottakezelés fejlesztése (5.6). Párhuzamosan készül egy magyar kézikönyv (PDF).
