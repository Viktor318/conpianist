# pdf2musicxml

Vektoros zongorakotta-PDF → MusicXML konverter (Python, Windows/macOS/Linux) a ConPianist kottáihoz.
2026. november 11. óta a ConPianist repó része (`Tools/pdf2musicxml`, a v8-as csomagból), a fejlesztése itt folytatódik.
A parancsokat ebből a mappából kell futtatni (`cd Tools\pdf2musicxml`).

Fájlok: `pdf2musicxml.py`, `p2m/__init__.py`, `p2m/extract.py`, `p2m/recognize.py`, `p2m/finale.py`,
`p2m/opus.py`, `p2m/musicxml.py`, `p2m/midi.py`, `p2m/compare.py`, `p2m/miditrim.py`, `p2m/catalog.json`, `p2m/templates.json`.

A `.json` fájlt a PDF mellől magától megtalálja; más mappa: `--json MAPPA`, kikapcsolás: `--no-json`.
Önálló MIDI-vágás: `py -m p2m.miditrim *.mid -o kimeneti_mappa` (korábban `midi_trim.py`).

Nem optikai felismerés: a PDF-ben tárolt vektoros alakzatokat (kottafej, szár, gerenda, számjegy stb.)
olvassa ki pontos koordinátákkal, és ezekből építi fel a kottát.

## Telepítés (Windows)

    py -m pip install pymupdf fonttools

A képként tárolt kottaoldalakhoz (lásd „Képként tárolt kották”) még két csomag kell:

    py -m pip install numpy opencv-python

A `fonttools` a Finale-ből és a Sibeliusból (Opus betűkészlettel) készült PDF-ekhez kell (lásd lent), a többihez nem.

Opcionális: [Tesseract OCR](https://github.com/UB-Mannheim/tesseract/wiki) – a cím, a szerző és a tempójelzés
kiolvasásához (ezek a PDF-ben körvonalként vannak, nem szövegként). Ha nincs telepítve, a cím a fájlnévből jön,
a többi parancssorból adható meg.

## Használat

    py pdf2musicxml.py kotta.pdf
    py pdf2musicxml.py *.pdf -o kimenet
    py pdf2musicxml.py kotta.pdf --title "Cím" --composer "Szerző" --tempo "Allegretto" --bpm 104

Ellenőrzés MIDI fájllal (ajánlott, ha van):

    py pdf2musicxml.py *.pdf -o kimenet --midi MIDI_mappa

A `--midi` egy fájl vagy egy mappa lehet; mappánál név szerint párosítja a PDF-eket a `.mid` fájlokkal.
Ha a PDF mellett ott van az azonos nevű `.mid` fájl, azt `--midi` nélkül is megtalálja (ahogy a `.json` fájlt).
A program a Yamaha-dalfájlok kottahű „guide” csatornáit (15: jobb kéz, 16: bal kéz) veti össze hangról hangra
a felismert ütemekkel. Az elején lévő üres ütemeket és a felütést magától kiegyenlíti, az ismétléseket és a
D.C./D.S. ugrásokat követi. Az egyértelmű oktáveltérést (8va) kijavítja és jelzi a kottában; minden más
eltérést ütemszámmal felsorol a jelentés „MIDI összevetés” részében. A szerző nevét is a MIDI-ből veszi. Ha egy főhang előtt előke áll, és a MIDI-ben a főhang legfeljebb előkénként egy tizenhatoddal (összesen legfeljebb egy nyolcaddal) később szól, az nem eltérés: az előkét ütésre játsszák. Az ilyen hangok számát a jelentés külön sorban adja meg.

A kezdő tempójelzés helye: a szöveg és a metronómjelzés a kottasor bal szélénél kezdődik, a kulcs fölött.
A `default-x` értéke a kottasor bal széle az ütem első hangoszlopához képest, tizedvonalközben, a PDF-ből számolva
(így keskeny ablakban sem csúszik rá az első hangok ujjrendjére). A metronómjelzés `default-y="35"`, fölötte a
szöveg `default-y="60"` értéket kap; metronómjelzés nélkül a szöveg `default-y="40"`. A vízszintes hely
felülírható: `--tempo-x -105`.

Az átkötés oldala (`orientation`) is a PDF szerinti, így a kéthangos akkord két íve felül és alul fut.
A crescendo- és decrescendo-villák kezdete és vége `<offset>` értéket kap, ha nem hangra esik (például egy hosszú
hang közepén kezdődik). Az időpont a legközelebbi hangkezdethez igazodik: a hangok közé eső időpontnak a Lomse saját
oszlopot nyitna, és a körülötte lévő hangokat egymásra rajzolná.

Ívek: átkötés csak egy szólam két szomszédos, azonos magasságú hangja között lehet; ha közöttük más hang is van,
az ív kötőív. A kötőív oldala (a hangok fölött vagy alatt) a PDF szerint kerül a kottába (`placement`).
A kötőívek sorszáma (`number`) a fájl sorrendjéhez igazodik: egy sorszám csak akkor használható újra, ha az íve a
fájlban is korábban véget ért (különben a másik sor egyszerre végződő ívével ütközne, és a Lomse rossz hangokat kötne össze).

Szólamnév: csak akkor látszik, ha a PDF-ben is szerepel (négykezesnél „Piano I”, „Piano II”); különben
`print-object="no"` jelöli, így a Lomse nem írja ki.

Szöveges utasítások (rit., a tempo, dolce, cresc. stb.): a PDF szerint a sor fölé vagy alá kerülnek (`placement`), és
mind `default-y` értéket kap (a szöveg alja a sor felső vonalától, tizedvonalközben), mert a Lomse a szöveget csak
ebből teszi a sorok közé. A sor alatti szövegek a legközelebbi hanghoz kötődnek, a PDF szerinti eltolással
(`relative-x`); az alsó sor alattiak (Fine, D.C. al Fine) az alsó sorhoz igazodnak.
Ha ugyanarra a hangra dinamikai jel is kerül (p dolce), a szöveg a jel után kezdődik. A nem rövidített szavak
(dolce, legato, cantabile stb.) után az OCR által olvasott pont lekerül.
A fermata iránya mindig ki van írva: `type="upright"` vagy `type="inverted"`.

Kulcsváltás az ütem utolsó hangja után: a következő ütem elejére kerül, a Lomse az ütemvonal elé rajzolja.

Sorvégen megtört villa: ha a villa két vonala nem ér össze, az a megtört villa egyik darabja; a két darabból egy villa
lesz.

Visszaugrások: a D.C. és a Fine felirat mellé lejátszási utasítás is kerül (`<sound dacapo="yes"/>`, `<sound fine="yes"/>`),
a szakasz végére (az első ismétlőjelhez, kettős vagy záró ütemvonalhoz), mert a kottamegjelenítő a feliratot magát nem követi.
Ha egy ismétlőjelhez a szakaszában nincs kiírt kezdő ismétlőjel, a szakasz eleje (az előző ismétlőjel, kettős vagy záró
ütemvonal utáni ütem) `<sound forward-repeat="yes"/>` utasítást kap; ebből a kottában semmi nem látszik.
A D.C. és a Fine felirata ahhoz az ütemhez tartozik, ahol a szöveg véget ér. A D.S. és a Coda is megvan: a segno
jel (`<segno/>`, `<sound segno="1"/>`) annak az ütemnek az elejére kerül, amelyik fölött áll (ütemvonal fölött a
következőére), a D.S. felirat ütemének végére `<sound dalsegno="1"/>`. Két Coda jel közül az első a „to Coda”
(`<sound tocoda="1"/>` az ütem végén), az utolsó a Coda kezdete (`<sound coda="1"/>`); egyetlen Coda jel csak rajz.
A korona az akkord külső hangjához kerül (fent álló: a legfelsőhöz), hogy a megjelenítő az akkordon túlra rajzolja.
A korona azé az akkordé, amelyiknek kívül áll: az álló minden fej fölött, a fordított minden fej alatt (a két sor
közti korona így az alsó soré, akkor is, ha a felső akkord szárvége közelebb van).
A Yamaha copyright sora („© Yamaha Music…”) nem a kotta szövege: a `<rights>` elembe kerül. A csonkán kiolvasott sor („usic Entertainment Holdings,”) is kimarad a kottából. A félreolvasott „cresc.”
(CTESC., CreSC.) javítva kerül a kottába. Szám nélkül olvasott kapu (a Bonus dalokban a szám szöveges betű): az ismétlőjelnél végződő az első, az utána kezdődő a
második; a hosszú első kapu vonala csak az első és az utolsó sora fölött van megrajzolva.

Pedáljelek: mindig a fölöttük lévő sorhoz tartoznak, akkor is, ha a mély hangok miatt lejjebb kerültek.

Két szólam egy sorban: az akkord mellé jobbra tolt (szekund vagy terc távolságra lévő) hang az akkorddal együtt szól.

Fájlnevek: a kimenet neve a PDF nevével egyezik, ékezetekkel és írásjelekkel együtt
(`Bartók – Román népi táncok.pdf` → `Bartók – Román népi táncok.musicxml`). A MIDI-párosítás ékezet-,
szóköz- és írásjel-független, a macOS-en létrejött (szétbontott ékezetű) neveket is felismeri.

Cím és MIDI-előkészítés (a ConPianisthoz így ajánlott):

    py pdf2musicxml.py *.pdf -o kimenet --midi MIDI_mappa --midi-out kimenet

- A cím a fájlnévből jön, a `ClassicNN` előtag nélkül (`Classic09 Polonaise op.53 Héroïque.pdf` →
  „Polonaise op.53 Héroïque”). A PDF-ből olvasott cím: `--title-from-pdf`.
- `--midi-out`: a MIDI-ket ide írja, eredeti névvel. Ha a MIDI a kottához képest teljes üres ütem(ek)kel
  később kezdődik, azokat levágja; a SysEx és minden más üzenet megmarad (a levágott részből a 0. időpontra
  kerül). Felütésnél a felütés ütemének csonka szünete megmarad, a MIDI első üteme mindig teljes.
  A többi MIDI bájtra azonos másolat.

Minden PDF mellé két fájl készül:

- `kotta.musicxml` – az eredmény (MuseScore, Dorico, Lomse)
- `kotta.report.txt` – ellenőrző jelentés: ütemhossz-eltérések, párosítatlan jelek, fel nem használt alakzatok

**A jelentés a lényeg:** ha 0 figyelmeztetés és 0 fel nem használt jel van, akkor a PDF minden alakzata
bekerült a kottába, és minden ütem hossza stimmel. Ami a jelentésben szerepel, azt kézzel kell megnézni.

## Finale-ből készült PDF-ek (Lesson)

A zongora Lesson dalainak kottái (Beyer, Burgmüller, Czerny 100, Czerny 30, Hanon; 303 kotta) Finale-ből
készültek: a kottajelek bennük nem körvonalak, hanem egy kottabetűkészlet (Kousaku, a Maestro kiosztásával)
karakterei, a dinamikai jelek a Chaconne betűkészleté. A szkript ezt magától észreveszi, és ilyenkor a jeleket
a karakterkódból olvassa ki (`p2m/finale.py`), nem alakmintákból; a jelek pontos méretét a PDF-be ágyazott
betűkészletből veszi. A vonalak (kottasor, szár, gerenda, ütemvonal, ív) itt is rajzolt elemek.

Karakterből felismert jelek: kottafejek, kulcsok, szünetek (egésztől 32-edig), módosítójelek (kettős kereszt
és kettős bé is), zászlók, pontok, ujjrend, ütemmutató, Ped. és feloldás, hangsúly, marcato, tenuto,
staccatissimo, fermata, trilla, triolaszám, az 1. és 2. befejezés (volta) száma; dinamika: p, pp, ppp, mp, mf, f, ff, sf, sfz, fp.
A szám nélküli triolákat és szextolákat (az első ütem után „simile”, vagy sehol nincs szám) szólamonként felismeri,
hatos és tizenkettes gerendacsoportban, felváltva föl és le álló szárakkal is. A szünettel kezdődő vagy szünetet
tartalmazó triolát is (egy szünet és két összegerendázott hang), és a zászlós hangból és utána két összegerendázott
hangból álló triolát is, ellentétes szárakkal (Czerny100 99: minden negyed első hangja lefelé álló szárú basszus- vagy
dallamhang, utána két fölfelé álló szárú nyolcad). 2026. december 6. óta a nem Finale-ből készült vektoros kottákban
is (eddig csak a Finale-kottákban és a képként tároltakban): csak akkor, ha a szólam enélkül túllógna az ütemen, és
a triolákkal pontosan kitölti. A felismert triola száma a kottában mindig látszik,
akkor is, ha a nyomtatott kotta az első csoportok után elhagyja. Az egymásra nyomott két kottafej
(egy hang két szólamban) két szárat kap. A külön zászlós (nem gerendás) tizenhatod kettős zászlója is a hanghoz tartozik.
Az ismeretlen karaktereket a jelentés felsorolja.

**Ütemszámok a sorok elején** (2026. december 24.): a felső kottasor fölött, a sor elején álló számjegyek nem a kotta
jelei: a dőlt 0 nem hangfej, a 2 nem duola, és a szám nem kerül feliratként a kottába. Máshol a csak számokból álló
szöveg akkor marad felirat, ha ujjrend lehet („5 3 2”, „4-5”); a kihagyottakat a jelentés „szam, nem felirat” sora adja
meg. A Yamaha copyright sorának darabjai („© Yan”, „ment Holding”) is kimaradnak. A tempójelzés a vessző után is megmarad
(„Allegro, ma non troppo”).

**Triolák és ütemkezdetek a MIDI szerint** (2026. december 24.): ha a PDF mellett MIDI és JSON fájl is van, a konverter
minden olyan ütemet, amelynek hangjai nem a MIDI szerinti időben állnak, a MIDI alapján újra beoszt. Ez kell ott, ahol a
szám nélküli triola szólama egyedül nem tölti ki az ütemet, mert a dallam átmegy a másik kézbe, és a hiányzó időt nem
jelöli szünet (Harmonie des anges, 10. ütem; Arabesque No.1, 1. ütem). Triola akkor lesz a hármas gerendacsoportból (vagy
egy szünetből és két összegerendázott hangból), ha a hangjai a MIDI-ben a leírt hossz kétharmadánként követik egymást. Az
új beosztás csak akkor marad meg, ha az ütem több hangja egyezik a MIDI-vel, mint előtte, a hangok legalább 60%-a
egyezik, és nem lesz az ütemmutatónál hosszabb szólam, kettészakadt triola vagy egymásra csúszott hang. Az így
beosztott ütemeket a jelentés „utemek a MIDI idejevel” sora sorolja fel. Csak az egyszólamú (kétkezes) kottákban működik.

Állapot (2026. november 15.): a 303 kottából 196-ban minden hang egyezik a MIDI-vel,
a hangok 97,6%-a egyezik összesen. Még nincs bekötve: a szöveges feliratok (a PDF-ben sima szövegként
megvannak, OCR nem kell hozzájuk), a szögletes vonallal jelölt pedál, a 8va karakter (a szaggatott vonalat
kezeli), trillavonal, zárójelek. Ismert hibák: két szólam egy sorban (a ritmus
szétesik), átkötések egy része, hosszú ívek, ismétlések sorrendje néhány kottában.

## Sibeliusból készült PDF-ek (Piano Street, Opus betűkészlet)

A Piano Street kottái (például a 50 Greats keringői: Valse op.64-1 és 64-2) Sibeliusból készültek: a kottajelek
az Opus, OpusSpecial és OpusText betűkészlet karakterei (a PDF-be ágyazott TrueType-részhalmazok). A szkript ezt
magától észreveszi, és a jeleket a karakterkódból olvassa ki (`p2m/opus.py`); a jelek pontos méretét a beágyazott
betűkészletből veszi (glifindex szerint, ezért kell a `fonttools`). 2026. december 20. óta.

Karakterből felismert jelek: kottafejek (kis fej: előke vagy kadencia), kulcsok, C ütemmutató, szünetek (egésztől
64-edig), módosítójelek (kettős is), pont, zászlók, hangsúly, fermata, Ped. és feloldás, díszítőjelek (prall:
`inverted-mordent`, vonalas: `mordent`, tr, turn), trillahullám, ismétlőpontok, zárójelek, a 8va „8”-a és „va”-ja,
a csoportszámok (OpusText számjegyek és a kis Opus-számjegyek: 3, 5, 6, 8, „24”), a dinamika betűi (p, f, m → pp, mf
stb.), az 1. és 2. befejezés („1.”, „2.”), az ujjrend (félkövér kis számjegyek). A feliratok (leggiero, cresc.,
descresc., poco riten., Più mosso, Tempo giusto) a PDF szövegéből jönnek.

Sajátosságok és szabályok:
- a gerendák négyoldalú kitöltött alakzatok, az ívek és átkötések kitöltött görbék ugyanazzal a görbével körberajzolva
  (vagy csak körberajzolt görbék): egy-egy ív lesz belőlük, nem kettő; a fej közepénél induló rövid görbe átkötés;
- a 8va szaggatott vonala darabonként van rajzolva: egy vonallá áll össze; a sor elején folytatódó 8va „(8)” és
  néhány (akár egy) szaggatás – ez is 8va, nem nyolcas csoport; a darab végéig tartó 8va vége az utolsó hang után;
- a két sorra tört ütem (ugyanaz az ütem két rendszer végén és elején, a kettő együtt egy ütemnyi) egy ütem lesz,
  a közben váltó előjegyzéssel és kulccsal együtt (így a kotta és a MIDI ütemszáma egyezik);
- az ismétlőjel előtti üres terület a sor elején nem ütem;
- a kadencia kis hangjai (például Valse 64-1 vége) normál kis (cue) hangok, a csoport idejét kitöltve (9 hang 3/4-ben:
  láthatatlan triolák);
- a villák a két kottasor között állnak (a MusicXML-ben az alsó sor fölött); a basszus alatti villa a basszus alá
  kerül, saját számmal (a kettő futhat egyszerre); a díszítőjelek a hang fölött;
- az egy hangra (akkordra) a MIDI alapján tett oktávváltás (8va-vonal nélkül) nem kerül a kottába `octave-shift`-ként
  (a Lomse ezt eldobja): a hang úgy van leírva, ahogy szól. Ez a többi kottára is érvényes.

Állapot (2026. december 20.): Valse 64-1: 125 ütem, a hangok 1360/1363-a egyezik a MIDI-vel; Valse 64-2: 193 ütem,
1785/1827. Ismert hibák: a 85. ütem nyolchangos csoportja, a 129. ütem rövid alsó sora, a sortörésen átnyúló ívek
egy része (a jelentés „ív vége párosítatlan” sorai), az „mf” egy helyen kimarad.

## Képként tárolt kották (50 Classics, Original Compositions)

Az 50 Classics 30 eredeti darabjából 26-nak a PDF-jében a kottaoldal egyetlen kép, nincsenek benne körvonalak.
Ezeknél a `p2m/raster.py` a képből keresi meg a kottavonalakat, kottafejeket, szárakat, gerendákat, íveket és a
többi jelet (a jelmintákat a `p2m/image_templates.json` tartalmazza), és ugyanolyan alakzatokat ad tovább, mint
amilyeneket a vektoros oldalról olvas a szkript; innen a feldolgozás közös. A szkript magától felismeri az ilyen
oldalt. Lassabb, mint a vektoros: kottánként 2–10 perc.

A felismerés bizonytalanabb, mint a vektoros oldalon. Állapot (2026. november 15., a hangok egyezése a MIDI-vel):
a Prelude, a Menuett BWV Anh.114 és a Maple Leaf Rag 99% fölött, a K.545, a Turkish March, a Für Elise és a
The Entertainer 95% fölött; a sűrű, többszólamú darabok (Fantaisie-Impromptu, La prière d'une Vierge,
Liebesträume) 70% körül vagy alatta. A szám nélküli triolák közül itt csak a hármas gerendacsoportokat veszi
triolának (a szünetek hossza a képen bizonytalanabb).

**Szövegek a képes oldalakon** (Tesseract kell hozzá): a feliratok itt a kép részei. A szkript a kottasorokon
kívül álló, betű méretű alakzatok sorait szövegként olvassa be (tempófelirat, „Trio”, „stacc.”, „r.h.”, „a tempo”),
és a betűket kiveszi a képből, hogy ne váljanak kottajellé (a betűkből korábban hegyes staccato és staccato pont
lett). A rosszul olvasott szót a zenei szavak listája igazítja helyre (grazloso → grazioso); ami a listától messze
esik, csak akkor marad meg, ha az olvasás biztos. A dinamikai jeleket, a Ped. jelet, a cresc., dim. és rit. szót
továbbra is a jelminták ismerik fel. A sor fölött álló, nagybetűvel kezdődő szöveg félkövér (tempó, szakaszcím),
a többi dőlt. Tesseract nélkül a képes kottákba nem kerül szöveg.

**Átkötések a képes oldalakon:** az ütemvonalon átmenő ívet az ütemvonal kivétele kettévágja, a két darabot a
szkript újra összeilleszti. Az akkord egymás alatti átkötései közül mindegyik a saját magasságában álló, azonos
hangpárt kapja meg (a legközelebbi kottafej az akkord másik hangja is lehet, így az átkötésből kötőív lett).

Nyomkövetés a fejlesztéshez: `P2M_DEBUG=mappa` (a felismert alakzatok képe oldalanként), `P2M_TRACE=x0,y0,x1,y1`.

## Amit felismer

Kulcsok (soronként, kulcsváltással), előjegyzés, ütemmutató (számok és C; ha a kottában nem találja, például a
Bonus dalok körvonalas számjegyeinél, a JSON-fájlból veszi, ott csak a számokat), hangok és akkordok (szekund-akkordok is),
pontozás, gerendák, zászlók, szünetek (egésztől tizenhatodig), módosítójelek, két szólam soronként,
ujjrend (fent/lent, akkordra halmozva is), dinamika (ppp–ff, sf), crescendo-villák,
pedál (a kottában Ped. felirat és vonal, lásd lent), átkötések és kötőívek (rendszerhatáron át is),
staccato, staccatissimo, tenuto, hangsúly, marcato, fermata, arpeggio, ismétlőjelek, 1./2. befejezés (volta),
duola és triola, felütés, coda-jel, sor- és oldaltörések.
OCR-rel (Tesseract kell hozzá): cím, szerző, tempó, szöveges utasítások (dolce, a tempo, poco rit., Fine, D.C. stb.).
Az OCR-rel olvasott szövegeket a jelentés külön felsorolja, ezeket érdemes átolvasni.

### Ismétlőjelek ellenőrzése

A jelentés „Ismetlojelek” része (csak ha a kottában van ismétlés) megszámolja a záró ismétlőjeleket és a kapukat,
és felkiáltójellel jelzi, ha egy kezdő ismétlőjelnek nincs záró párja, ha az 1. kapu végén nincs záró ismétlőjel,
ha az 1. kapu után nincs 2. kapu (vagy fordítva), és ha a MIDI lejátszási sorrendje nem következik a kottából.
A darab eleji, ki nem írt kezdet nem hiba. Külön sor sorolja fel azokat az ütemhatárokat, ahol a PDF sortörésénél
két ütemvonal találkozik (a sor végén kettős ütemvonal vagy záró ismétlőjel, a következő sor elején kezdő
ismétlőjel): ezek a kottanézetben egyetlen jelként jelennek meg.

**Pedál:** a nyomtatott kottában Ped. felirat és feloldó csillag áll; a szkript a lenyomást Ped. felirattal
és vonallal írja ki, a felengedést a vonal vége jelzi, csillag nélkül (a kettő együtt zsúfolt volt).
Ha a pedál lenyomva marad és új Ped. jön, a vonal ott véget ér és új kezdődik. A pár nélküli jel
vonal nélkül marad: a soha fel nem oldott Ped. csak felirat, a Ped. nélküli feloldás csak csillag.

**Díszítések:** a trilla, a mordent és a turn jele a hanghoz kötve bekerül a kottába (`<ornaments>`; a mordent
felső váltóhangos formában, ahogy a MIDI játssza). A MIDI ezeket kijátssza: a kijátszott hangokat az összevetés
nem veszi eltérésnek, a jelentés külön sorban adja meg a számukat.

**Tempó:** a kotta elején mindig áll metronómjel. Ha a nyomtatott kotta megadja, az az érték; ha nem, a MIDI-ből
az első hat ütem középértéke (medián, az idővel súlyozva): a felvételek szabadon játszottak, szinte minden ütésen
más tempó áll, a középérték az, ami köré a többi csoportosul, és a lassú indítás vagy a frázis végi lassítás nem
húzza el úgy, mint az átlagot. A jel hangértéke az ütemmutató nevezője: 6/8-ban nyolcad, 3/4-ben és 4/4-ben
negyed, 2/2-ben fél. A kotta metronómjelének csak a számát olvassa, a hangjegyét nem: összetett ütemben (6/8, 9/8,
12/8) pontozott negyednek, egyébként negyednek veszi; nyolcados ütemmutatónál nyolcadnak, ha az sokkal közelebb van
a MIDI tempójához („Andante (♪=132)” 12/8-ban). „=” nélkül olvasott háromjegyű számnál az első jegy lehet a „≈”
jel („(♩.≈60)” → „(360)”): a kettő közül a MIDI tempójához közelebbit veszi. A darab közben álló új tempófelirat (Allegro, Più lento,
Tempo di Valse) félkövér, és megkapja a MIDI ottani tempóját; az „a tempo” az előtte érvényes, a „Tempo I” a kezdő
tempót. Ezek csak lejátszási adatok (`<sound tempo>`), számként nem látszanak. A jelentés „Tempo” része felsorolja
a beírt értékeket és a forrásukat. A Finale-kották félkövér feliratai (tempó, Thema, Var.) szövegként olvashatók.

**8va a Finale-kottákban:** a szaggatott vonal a két kottasor között áll, gyakran a felső sorhoz közelebb. Ha az
elején „8va” jel áll, a vonal az alatta lévő sorhoz tartozik (a jelével és a záró kampójával együtt), nem a
fölötte lévő sor basszusához.

**D.C. al Fine, Fine a Finale-kottákban:** a dőlt betűs felirat szövegként olvasható a PDF-ből; a kottába kerül,
a lejátszási utasítással együtt (a szakasz végén lép életbe, ahogy a többi kottában).

**Előkék:** ha a darab előkével indul, a MIDI első hangja az előke; az összevetés a kezdőpontot ezért az első
ütemek legjobb illeszkedése alapján keresi meg. Előkéről induló ív mindig kötőív, akkor is, ha a főhang
ugyanaz a hang.

## Ismert hiányok

- a képként beágyazott kották (az Original Compositions nagy része): ezeket nem kezeli
- zárójeles hangok, zárójeles módosítójelek zárójele, zárójeles alternatív ujjrend, „(× 2)” megjegyzések
- ujjcsere jelölés („1-3”, ívvel összekötött ujjszámok)
- 8va vonalak: MIDI nélkül az oktávváltás nem érvényesül a hangmagasságban (MIDI-vel javítja)
- segno, D.S./D.C. csak szövegként, ugrásként nem
- előkék, 32-edek, triolán/duolán kívüli n-olák
- ütem közbeni előjegyzés-váltás (rendszer elején kezeli, és a Sibelius-kottákban a két sorra tört, összevont ütemben)
- más kiadó/más kottagrafika: a `p2m/catalog.json` alak-szignatúrái ehhez a sorozathoz készültek;
  új jelet a jelentés „ismeretlen alak” soraiból lehet felvenni

## Felépítés

- `p2m/extract.py` – látható vektoros alakzatok kiolvasása (rétegek, vágóterületek kezelése)
- `p2m/recognize.py` – kottasorok, ütemek, glifek, hangok, ritmus, szólamok, jelek
- `p2m/finale.py` – Finale-ből készült PDF: a kottabetűkészlet karakterei → jelek
- `p2m/opus.py` – Sibeliusból készült PDF (Opus betűkészlet): a karakterek → jelek, dőlt feliratok, csoportszámok
- `p2m/musicxml.py` – hangmagasság-számítás, MusicXML 3.1 író
- `p2m/midi.py`, `p2m/compare.py` – MIDI olvasó és összevetés (külső csomag nélkül)
- `p2m/catalog.json` – alak-szignatúra → jel neve
