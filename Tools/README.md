# Segédprogramok

## pdf2musicxml – kotta-PDF-ből MusicXML

A zongora dalaihoz tartozó vektoros kotta-PDF-ekből MusicXML-kottát készít a ConPianist kottanézetéhez, és a
dal MIDI-fájljával ellenőrzi. Leírása: [pdf2musicxml/README.md](pdf2musicxml/README.md).

## midi2musicxml.py – zongorakotta a Yamaha dalok MIDI-fájljaiból

A zongora dalainak MIDI-fájljaiból (például az 50 Popular dalaiból) és a zongoradarabok
MIDI-fájljaiból (például a 50 Greats for the Piano darabjaiból) MusicXML-kottát készít a
ConPianist kottanézetéhez: két kottasor (jobb kéz: 1-es, bal kéz: 2-es csatorna), akkordjelekkel
és dalszöveggel. A kotta nem olyan szép, mint a Yamaha PDF-je, de a hangok, az akkordjelek és a
szöveg a MIDI-fájl szerint a helyükön vannak.

- **Ritmus:** ahol a fájlban vezérlősáv van (a két kéz hangjainak 1-es leütési erejű, rácsra
  igazított másolata), a hangok kezdete abból jön; máshol a lejátszott hangokat ütemrészenként a
  legközelebbi egyszerű ritmusra igazítja (nyolcad, tizenhatod, harmincketted, triola). A
  felvételen a billentyű felengedése ingadozik, ezért a szünet előtti hosszú hang vége kerek
  értékre kerül: a legalább két ütemrésznyié a legközelebbi ütemrészre, az egy és két ütemrész
  közöttié a legközelebbi fél ütemrészre (például pontozott fél, nem félhang átkötve nyolcadra).
- **Zongoradarabok** (akkordjel és dalszöveg nélküli fájlok): ha egy kéz vezérlősávja (jobb kéz:
  15-ös, bal kéz: 16-os csatorna) a kéz minden hangját tartalmazza, a hangok magából a
  vezérlősávból jönnek, mert a lejátszott hangok a rubato miatt messze eshetnek az ütemrésztől.
  Ha mindkét kéz így jön, a szkript a két kezet külön igazítja ritmusra (az egyik játszhat triolát,
  miközben a másik tizenhatodokat), és azt a felosztást választja, amelyre a hangok pontosan
  illeszkednek. A vezérlősávban néhány hang leütési ereje lehet 1-nél nagyobb. Ahol a díszítő
  futamok semmilyen felosztásra nem illeszkednek (például a Nocturne op. 9/2-ben, vagy a 6/8-os
  ütemben egy nyolcadon belüli triola a Blumenliedben), ott a hangok a legközelebbi helyre kerülnek.
- **Díszítések és tört akkordok** (zongoradaraboknál): a hangonként kiírt háromhangos díszítés (a
  hang, a szomszédja, újra a hang) helyett egy hang áll a hagyományos jellel, mindig a kottasor
  fölött – áthúzott jel (mordent), ha a szomszéd alul van, áthúzás nélküli (Pralltriller), ha felül.
  A jel azt mutatja, ami a MIDI-fájlban szól; ez eltérhet a nyomtatott kiadástól. A hosszabb
  trillák hangonként kiírva maradnak. A tört akkord (legalább három hang gyorsan egymás után,
  alulról felfelé, együtt kitartva – a két kéz hangjai együtt) egy akkordként áll arpeggio-jellel.
- **Vezérlősáv nélküli, szerkesztett zongoradarabok** (például a Bach-invenciók MIDI-fájljai, ahol
  minden hang a rácson van, a díszítések gyors hangokként kijátszva): a szkript a két kezet külön
  igazítja ritmusra, a pontosan illeszkedő felosztással, és előtte a kijátszott díszítéseket egy
  hanggá vonja össze, jellel:
  - mordent és Pralltriller: három gyors hang (a hang, a szomszédja, újra a hang); ha ugyanaz a
    hang szól közvetlenül előtte, és a díszítés nem a tizenhatod-rácson kezdődik, az ugyanaz a hang
    (a díszítés a hang közepén van);
  - trilla: két szomszédos hang legalább négyszer váltakozva, legfeljebb két hang bevezetéssel és
    két hang zárással; a rövid, sima (legfeljebb öt hang) Pralltriller-jelet kap, a hosszabb „tr”
    jelet;
  - a díszített hang a következő hangig tart;
  - a háromhangos alak nem díszítés, ha közvetlenül előtte vagy utána gyors hang van (kiírt
    figura); ha egy darabban több ilyen kiírt figura van, mint díszítés (mint a 6. invencióban), a
    darab háromhangos alakjai mind kiírt hangok maradnak;
  - a rácsra eső rés szünet marad (nem zárul be), mert a szerkesztett fájlban az írott szünet;
  - ha a fájlban nincs előjegyzés, a hangnemet a hangokból állapítja meg (a dúr és moll hangnemek
    közül az, amelyikhez a hangok időtartama a legjobban illik; ha a záró basszushang hangneme
    majdnem ugyanolyan jó, az); a módosított hangok a hangnemtől két kvinttel lejjebb kezdődő
    kvintsor szerint kapnak nevet (moll hangnemben a vezetőhang és a felemelt negyedik fok kereszt,
    például a-mollban gisz és disz, g-mollban fisz és cisz).
- **Kulcsváltás** (minden kottában, mindkét kézben; a cél a jól olvasható kotta):
  - a bal kéz ott áll violinkulcsban, ahol a hangok a basszuskulcs két felső pótvonala fölé mennek
    (F4 vagy magasabb), a jobb kéz ott basszuskulcsban, ahol a violinkulcs két alsó pótvonala alá
    (G3 vagy mélyebb) – legalább két egymást követő ütemben; egyetlen ilyen ütem miatt nem vált
    (a határ a szkript elején állítható: `CLEF_MIN_MEASURES`);
  - csak az ütemben megütött hangok számítanak, az áthúzódó, kitartott hang nem indít váltást;
  - nem számít az az ütem, amelyhez a másik kulcsban összesen több pótvonal kellene;
  - a kulcs addig marad, amíg az ütemek hangjai még elérik a második pótvonalat (bal kéz: E4, jobb
    kéz: A3), és ott vált vissza, ahol a hangok legfeljebb egy pótvonalig mennek;
  - a kulcs csak olyan ütemvonalon vált, amelyen abban a kézben nem megy át kitartott hang (átkötés
    alatt soha): a váltás a legközelebbi ilyen ütemvonalra kerül;
  - két ilyen szakasz között egy-két ütemre, amely a másik kulcsban sem rosszabb, nem vált vissza.
- **Hajlítás** (dalszöveges kottáknál): ha egy szótag hangja után a jobb kézben szöveg nélküli
  hangok jönnek (a következő szótagig, egy ütemrésznyi szünetig vagy a szövegsor végéig), azokat a
  szótagon kell énekelni: ív köti össze őket a szótag hangjától az utolsóig, a hangfejek oldalán
  (a szárakkal ellentétes oldalon), a szó végi szótag után pedig vonal áll az utolsó hangig. A szavak
  a MIDI-fájl szerinti helyükön maradnak. Négynél több ilyen hang (`MELISMA_MAX`) már zongorás
  átvezetés, oda nem kerül ív. Ahol a bal kéz viszi a dallamot, ott is így van, de csak két bal kézi
  szótag között, és csak egyes hangokon (akkordon nem): az utolsó szótag után a bal kéz már a
  kíséretet játszhatja.
- **Szinkópa:** a nyolcadnyi késéssel kezdődő, egy negyed hosszú hang (nyolcad, negyed, nyolcad)
  egy negyedként áll, nem két átkötött nyolcadként; 4/4-ben csak ha nem lépi át az ütem közepét.
- **Zongoradarab vége:** a darab az utolsó megütött hang ütemével ér véget; az azon túl kitartott
  záróhangok (a fájlban kijátszott korona) az ütemvonalnál végződnek, koronával (a felső
  kottasoron a hangok fölött, az alsón alattuk), és nem lesz belőlük üres záróütem.
- A szünet előtti hang, amely fél ütemrésznél hosszabb és egy ütemrésznél rövidebb (fél ütemrészen
  kezdődik, páros lüktetésű ütemben), a közelebbi kerek értéket kapja, félúton a rövidebbet:
  nyolcad, nem nyolcad átkötve tizenhatodra. Az énekelt, kitartott hangokra ez nem vonatkozik.
- **Akkordjelek** az XF akkordeseményekből, **dalszöveg** az XF szövegeseményekből. A fájlban a
  szavak egészben állnak: a több szótagú szavakat a szkript szótagokra bontja (angol kiejtési
  szótár és elválasztási szabályok alapján), a szótagok a következő hangokra kerülnek. Ahol a
  jobb kéz szünetel, és a bal kéz játssza a dallamot (legalább három egymást követő szó,
  `LH_WORDS_MIN`, mind a bal kéz egy-egy önálló hangján), a szótagok a bal kéz hangjaihoz kerülnek,
  az alsó kottasor fölé. A többi szöveg, amely alatt nincs hang (például a háttérvokálé), dőlt
  betűvel, szótagolás nélkül a két kottasor közé kerül.
- Ütemmutató, előjegyzés és a kezdő tempó a fájlból; a beállító ütem (amelyben nem szól semmi)
  kimarad, mint a kézzel készített kottákban.
- INTRO az első ütemben, END egy üres záró ütemben (ha a fájlban van ilyen jelölés); ezek és a
  többi szakaszjelölés (INTERLUDE, ENDING) a két kottasor között, a felső kottasorhoz kötve; a
  kotta végén kettős záró ütemvonal.
- A gerendázás a kottaírás szabályai szerint; az ütemrészen átnyúló hang az ütemrész határán
  átkötve. Az énekelt hang a következő hangig kitart (a zongora rövidebben játszhatja), és vele a
  bal kéz is, ahol ugyanabban a ritmusban játszik.

**Korlátok:** kezenként egy szólam (a hosszabb hang a kéz következő hangjánál véget ér, a rövid
rések bezárulnak); nincs dinamika, ív, pedál és ismétlőjel; cím és szerző nincs a kottában. A
nem angol szavak (például spanyol) is angol szabály szerint bomlanak szótagokra.

Kell hozzá: Python a `pyphen` és a `cmudict` csomaggal (`pip install pyphen cmudict`); a
`syllables.py` (a szótagolás) mellette kell legyen.

```
python midi2musicxml.py                                  az aktuális mappa dalai (→ .\MusicXML)
python midi2musicxml.py "C:\MIDI\dalok"                   (→ C:\MIDI\dalok\MusicXML)
python midi2musicxml.py "C:\MIDI\dalok" "C:\MIDI\kottak"   saját kimeneti mappa
python midi2musicxml.py "C:\MIDI\dalok\dal.mid"           egyetlen fájl
```

A bemeneti mappa összes MIDI-fájlját átalakítja (az almappákkal együtt); a kották a kimeneti
mappába kerülnek, ugyanazokkal az almappákkal és nevekkel (`.musicxml`). Fájlonként egy sort ír
(az ütemek, az akkordjelek és a szótagok száma), a végén összesítést. A MIDI-fájlokat nem
változtatja meg; a kimeneti mappában a korábbi, azonos nevű kottát felülírja. Ha a szkriptet
közvetlenül a `Songs` valamelyik mappáján futtatod, a kották átnézése után töröld a `MusicXML`
mappát, különben a Dalválasztó a saját mappáknál a benne lévő fájlokat is mutatja; a dalok mellé
másolt kotta pedig felülírja az ott lévő (például kézzel javított) kottát.

A kották Yamaha dalokból készülnek: saját használatra valók, nem kerülnek a repóba.

## pdf_ujjrend.py és pdf_json.py – ujjrend és ütemkövetés vektoros kotta-PDF-ből

Két segédprogram egy darab vektoros kotta-PDF-jéhez és a midi2musicxml.py-val készült
MusicXML-kottájához (például a 50 Greats for the Piano darabjaihoz és a Bach-invenciókhoz). A
PDF-et a közös `pdf_vektor.py` olvassa: a hangjegyfejeket, az ujjrendszámokat, a kulcsokat (a sor
közbeni kulcsváltással együtt), a kottasorokat és az ütemvonalakat; így minden hangjegyfejnek
tudja a hangmagasságát (a vonalat vagy közt). A PDF hangjait a kotta hangjaival hangmagasság
szerint, azonos sorrendben párosítja, kezenként: először az egész darabon, hogy megtalálja, a
kotta ütemei a PDF melyik ütemében vannak, aztán ütemenként. Egy hang többlet vagy hiány
bármelyik oldalon (kiírt díszítés, csak egyszer lerajzolt átkötött hang) csak saját magát ejti
ki; két párosított hang között, ha ugyanannyi hang maradt mindkét oldalon, azok is sorban
párosulnak (például másként írt módosított hang). A sor elején az ismétlőjel előtti üres rész nem
ütem.

- **Ismétlés:** a PDF ismétlőjeleit (vastag ütemvonal pontokkal) és az első és második befejezést
  („1.” és „2.” a kottasor fölött) is leolvassa, és a PDF ütemeit a lejátszás sorrendjében veszi,
  ahogy a MIDI-fájl játssza (a 6. invenció, a Valse 64-1); az ismételt szakasz mindkét körben
  ugyanazokat a PDF-ütemeket kapja.
- **Kétszeres hangértékek:** ha egy PDF-ütembe a kotta két üteme esik (a 14. invenció MIDI-fájlja
  kétszeres hangértékekkel van felvéve), mindkettő a PDF-ütem saját részéhez tartozik.
- **Két részre tört ütem:** ha a kotta egy üteme a PDF-ben két ütemben áll (a sor vagy egy szakasz
  végén kettétörve, például felütés a következő szakaszba, mint a Valse 64-2-ben), mindkét részhez
  tartozik.

- **pdf_ujjrend.py** – az ujjrendeket a PDF-ből a kottába írja, a PDF szerinti oldalra (a hang
  fölé vagy alá); a díszítések ujjai („3 2”) külön-külön, balról jobbra; az ismételt szakaszban
  mindkét körbe. A kottában lévő ujjrendeket lecseréli, így többször is futtatható. A végén kiírja,
  hány ujjrend került a kottába, és azokat, amelyeknek a hangját nem találta.
- **pdf_json.py** – a ConPianist ütemkövetéséhez a JSON-fájlt készíti el a PDF mellé, azonos
  néven, a Yamaha-kották JSON-jaival azonos formában: ütemenként az oldal, az ütem helye és az
  ütemrészek helye, a kottasorok helye és a lejátszási sorrend (az ismétléssel együtt, mint a
  Yamaha fájljaiban). A kétszeres hangértékű MIDI-fájl ütemei a PDF-ütem két felét kapják, a
  második rész első hangjánál elválasztva; a két részre tört ütem egy lejátszott ütem két
  PDF-ütemmel (ütemrészei a két rész között megosztva). Felütéses darabnál (a kotta első ütemében
  mindkét kézben legalább egy ütemrésznyi szünettel kezdődik) az első hang előtti ütemrészek a
  kottában nem szereplőként kerülnek a JSON-ba, mint a Yamaha fájljaiban. Egy ütemrész a rajta
  kezdődő hang hangjegyfejénél van;
  ha ott nem kezdődik hang (szünet, kitartott hang), a szomszédos hangok közé kerül, az idő
  arányában. Az üres kezdő ütemek számát a PDF melletti, azonos nevű MIDI-fájlból számolja ki: az
  elsőt (a beállító ütemet) a zongora és a ConPianist is kihagyja, a többi a kottában nem szereplő
  ütemként kerül a JSON-ba (mint a Yamaha fájljaiban; a 50 Classics négy darabján ellenőrizve).

Csak vektoros PDF-fel működnek, amelynek kottafontja az Opus (Sibelius-kiadás, például a Piano
Street kottái); szkennelt PDF-nél és más kottaírók PDF-jénél kiírják, hogy nem találtak
hangjegyfejet, és nem írnak semmit.

### Használat (Windows)

Kell hozzá a `pymupdf` csomag (`pip install pymupdf`); a `pdf_json.py`-nak a midi2musicxml.py is
kell (a MIDI-fájl olvasásához), ezért annak csomagjai is (`pyphen`, `cmudict`).

```
cd C:\Dev\conpianist\Tools
python pdf_ujjrend.py "...\02 - Invention 8.S669.pdf" "...\02 - Invention 8.S669.musicxml"
python pdf_json.py "...\02 - Invention 8.S669.pdf" "...\02 - Invention 8.S669.musicxml"
```

A `pdf_ujjrend.py` harmadik paraméterként más kimeneti fájlt is kaphat; nélküle a megadott
kottába írja az ujjrendet. A `pdf_json.py` harmadik paramétere a MIDI-fájl, ha nem a PDF mellett
van. Ha a midi2musicxml.py újra elkészíti a kottát, az ujjrendek elvesznek: a `pdf_ujjrend.py`-t
újra le kell futtatni.

A ConPianist a PDF-et és a JSON-t a dal MIDI-fájlja mellett, azonos néven keresi. A PDF-ek és a
kották saját használatra valók, nem kerülnek a repóba.

## elso_utem_torlese.py – az üres kezdő ütemek törlése MIDI-fájlokból

A zongora saját dalaiból mentett Yamaha MIDI-fájlok első üteme egy hang nélküli
„beállító ütem”: GM/XG-reset, hangszínek, hangerő, zengetés, az XF-adatok (cím, szerző).
A zongora saját példánya enélkül kezdődik, ezért a fájl, a kotta és a zongora dala között
egy ütem eltérés lenne (hálózati lejátszásnál a kotta egy ütemmel lemaradna, lejátszási
mód váltásakor a dal rossz ütemre ugrana).

Egyes dalok a beállító ütem után további üres (csendes) ütemekkel kezdődnek (például a
Classic21, Bach C-dúr prelúdiuma: két üres ütem), a kották viszont az első hangot tartalmazó
ütemmel indulnak.

A szkript az összes üres kezdő ütemet törli, egészen az első hangot tartalmazó ütemig:
- a beállító adatok megmaradnak a fájl elején, változatlan sorrendben, utánuk a többi üres
  ütem egyéb adatai (vezérlők, szövegek stb.);
- a beállító ütem ideiglenes tempója és ütemmutatója kimarad, helyükre az első hangot
  tartalmazó ütem elején érvényes tempó és ütemmutató kerül (a közbülső üres ütemek tempói
  közül csak ez marad meg);
- minden más (hangok, tempóváltások, pedál, akkordjelölések) pontosan a törölt ütemekkel
  előrébb kerül;
- az első hangot tartalmazó ütem megmarad akkor is, ha szünettel kezdődik (például a
  felütésnél, amelyet a Yamaha egy egész ütem végére tesz).

Ha egy ütemnél többet töröl, a kiírt sorban megadja a számukat.

Csak azokat a fájlokat alakítja át, amelyek első ütemében nincs hang, de vannak beállító
adatok, és a 2. ütem elején saját tempó és ütemmutató áll (így írja a Yamaha). A már átalakított fájlokat, és amelyek nem ilyenek,
kihagyja, és megírja, miért. Az eredeti fájlokat nem változtatja meg: az újakat egy külön
mappába írja, ugyanazokkal az almappákkal és nevekkel. Átalakítás után visszaolvassa és
ellenőrzi az új fájlt.

### Használat (Windows)

1. Telepítsd a Pythont a [python.org](https://www.python.org/downloads/) oldalról (a
   telepítőben jelöld be: „Add python.exe to PATH”). Más nem kell hozzá.
2. Nyiss egy parancssort (Start menü → „cmd”), és lépj abba a mappába, ahol a MIDI-fájlok
   vannak, például:

   ```
   cd "C:\MIDI\Classics"
   ```

3. Futtasd a szkriptet a repó `Tools` mappájából, paraméterek nélkül:

   ```
   python "C:\...\conpianist\Tools\elso_utem_torlese.py"
   ```

   Az átalakított fájlok a mappán belül a `Converted` mappába kerülnek (`.\Converted`),
   pontosan az eredeti nevükkel, az almappákkal együtt. A `Converted` mappát magát a szkript
   nem nézi át, így többször is futtatható. Más mappa is megadható:

   ```
   python elso_utem_torlese.py "C:\MIDI\eredeti"                         (→ C:\MIDI\eredeti\Converted)
   python elso_utem_torlese.py "C:\MIDI\eredeti" "C:\MIDI\atalakitott"   (saját kimeneti mappa)
   python elso_utem_torlese.py "C:\MIDI\eredeti\dal.mid"                (egyetlen fájl)
   ```

4. A szkript minden fájlról egy sort ír:
   - `MIDI-fájl sikeresen átalakítva, üres kezdő ütem törölve.` (vagy: `..., 2 üres kezdő
     ütem törölve.`, ha több ütemet törölt);
   - `Nem találtam üres ütemet a fájl elején, MIDI-fájl kihagyva.` (ilyen a már átalakított
     fájl is);
   - `Az első ütem üres, de nincsenek benne a Yamaha beállító adatai (hangszínek, hangerő,
     GM/XG-reset), MIDI-fájl kihagyva.` (például egy szándékosan üresen hagyott ütem);
   - `Az első ütem üres, de a második ütem elején nincs saját tempó (vagy ütemmutató, vagy
     egyik sem) (nem a Yamaha beállító üteme), MIDI-fájl kihagyva.`
   - `A fájlban nincs hang, MIDI-fájl kihagyva.`
   - `A konvertálás nem sikerült, hibás a MIDI-fájl (...)`, zárójelben az okkal.

   A végén összesítés áll.
5. Az átalakított fájlokat másold a `Songs` mappában a régiek helyére (előtte készíts
   róluk biztonsági másolatot a `Songs` mappán kívül), és a kottákból is töröld az üres
   kezdő ütemeket, ha vannak bennük. A régi szkripttel már átalakított, egy üres ütemmel
   kezdődő fájlokat az eredeti (a zongorából mentett) fájlból alakítsd át újra: az átalakított
   fájlban már nincs meg a beállító ütem, ezért a szkript kihagyja. Ha a szkriptet közvetlenül a `Songs` valamelyik mappájában futtatod, a
   cserék után töröld a `Converted` mappát, különben a Dalválasztó a saját mappáknál
   (például Music Library) a benne lévő fájlokat is mutatja.

A dalfájlok nem kerülnek a repóba.

## terkep_javaslat.py – térképjavaslat egy SoundFont hangkészlethez

A beépített szintetizátor a hangkészlet mellől betölti a hangkészlet **térképfájlját** (azonos
név, `.map` kiterjesztés; leírása: `Source/Piano/SoundFontMap.h`): ebben áll, hogy a zongora
melyik hangszínét és dobkészletét a hangkészlet melyik hangja játssza, és hogy a hangkészlet
dobkészletei XG- vagy GS-kiosztásúak-e. A szkript ehhez készít kiinduló javaslatot, amelyet
füllel ellenőrizni és kézzel javítani kell. Python 3 kell hozzá, más nem (a `sf2.py` a
hangkészlet olvasója, mellette kell lennie).

```
python terkep_javaslat.py "<hangkészlet>.sf2" --songs "<mappa a dalok MIDI-fájljaival>"
```

- A zongora hangszíneit a program `Source/Piano/Presets.cpp` fájljából olvassa (`--presets`
  adhat meg másikat); a szkriptben nincs hangszínlista.
- `--songs`: a megadott mappa (és almappái) dalaiból megszámolja, melyik hangszínt és melyik
  dobbillentyűt hányszor játsszák. A térképben a használt hangszínek állnak elöl, a dobrészben
  pedig az is szerepel, hány dobhangra nincs minta a javasolt készletben.
- `--out`: a térképfájl helye (alapértelmezés: a hangkészlet mellett).
- A túl nagy hangkészletnél elég a fájl vége is (a hangszíntáblákkal); ekkor a `--name` és a
  `--size` adja meg az egész fájl nevét és méretét.

Egy sor: `8:0:1 = 0:25 ; Steel Guitar [Mega Voice] -> Steel Guitar ; exact ; 10176 notes in 8 songs`
– bal oldalt a zongora hangszíne (bank MSB:bank LSB:program), jobb oldalt a hangkészlet bankja
és programja; a pontosvessző utáni rész megjegyzés (a program nem olvassa). A találat módja:
`exact` (azonos név), `name` (hasonló név, 0–1), `xg` (az azonos bank LSB-jű XG-hangszín,
sorrend és név szerint párosítva – az olyan hangkészletnél, amelynek változatbankjai 0-tól
sorban számozottak), `program` (a hangszín General MIDI programszáma), `family` (csak a
hangszercsalád). A `[kits]` rész a hangkészlet dobkészleteinek kiosztása (`xg`, `gs`, `?`), a
`[drums]` a zongora dobkészleteinek megfeleltetése.

A térképfájlok és a hangkészletek nem kerülnek a repóba.


## dobszint_kiolvaso.py – a dobkészletek alapértékeinek kiolvasása a zongorából

A zongora dalai a dobhangok hangerejét (XG Drum Setup) a készlet alapértékeihez képest
állítják, de az alapértékekről a Data List csak annyit ír, hogy „a hangtól függ”. A szkript
ezeket magából a zongorából kérdezi le: minden dobkészlet minden hangjához (13–91) a
hangerőt, a csoportot (melyik hang némítja el a másikat), a teret, a zengetés- és
kórusküldést, és azt, hogy a hang melyik készlet melyik hangjából származik.

Kell hozzá: Python a `mido` és a `python-rtmidi` csomaggal (`pip install mido python-rtmidi`),
a zongora USB-n, és szabad port: a ConPianist és a Smart Pianist közben ne fusson (a zongora
egyszerre egy USB-kapcsolatot enged).

```
python dobszint_kiolvaso.py --list      a gép MIDI-portjai
python dobszint_kiolvaso.py --proba     válaszol-e a zongora (néhány másodperc)
python dobszint_kiolvaso.py             a teljes kiolvasás (néhány perc)
python dobszint_kiolvaso.py --onteszt   a szkript saját próbája, zongora nélkül
```

- `--port`: a zongora MIDI-portja nevének részlete (alapérték: `CSP`); ha a bemenet neve más,
  `--in-port`.
- A próba három kérést küld, és mindent kiír, ami visszajön. A zongora leírása nem mondja meg,
  hogy a Drum Setup lekérdezhető-e; ez a próbából derül ki.
- A teljes kiolvasás minden készletet kiválaszt a 10-es szólamon (ettől a szólam Drum Setupja
  a készlet alapértékeire áll), és hangonként lekérdezi. A végén XG-alaphelyzetet küld: a
  zongora nem a kiolvasás előtti állapotában marad.
- A dobkészletek listáját a program `Source/Piano/Presets.cpp` fájljából veszi.
- Az eredmény: `%APPDATA%\ConPianist\DrumSetup.txt` (`--out` adhat meg másikat). Ez a zongorából
  származó adat, nem kerül a repóba.

## vezerlo_meres.py – a zongora hangszínvezérlőinek mérése

Az XG nem ad mértékegységet a hangszínvezérlőkhöz (fényesség, rezonancia, felfutás, elhalás,
lecsengés), ezért a beépített szintetizátor lépései becslések. A szkript megméri, mit
csinálnak ezek a zongorán: MIDI-n lejátszik egy-egy hangot a vezérlő különböző értékeivel,
a zongora USB-hangbemenetéről felveszi, és kiszámolja a változást. A dobhang hangerejének
(Drum Setup) görbéjét is megméri.

Kell hozzá: a `mido`, `python-rtmidi`, `sounddevice` és `numpy` csomag
(`pip install mido python-rtmidi sounddevice numpy`), a zongora USB-n, és szabad MIDI-port
(a ConPianist és a Smart Pianist ne fusson). A zongora a hangokat hangosan lejátssza.

```
python vezerlo_meres.py --list      a MIDI-portok és a hangbemenetek
python vezerlo_meres.py --proba     jön-e hang a bemeneten, hat-e a fényesség (néhány másodperc)
python vezerlo_meres.py             a teljes mérés (121 felvétel, kb. 12 perc)
python vezerlo_meres.py --wav <mappa>   korábbi felvételek újraelemzése, mérés nélkül
python vezerlo_meres.py --onteszt   a szkript saját próbája, zongora nélkül
```

- `--port`: a zongora MIDI-portja nevének részlete (alapérték: `CSP`); `--hang`: a
  hangbemenet nevének részlete vagy a `--list` szerinti sorszáma (alapérték: `CSP`).
- `--csak`: csak a felsorolt csoportok: `fenyesseg`, `rezonancia`, `felfutas`, `elhalas`,
  `lecsenges`, `dob`, `zengetes`, `variation`, `korus` (vesszővel).
- A `korus` csoport (26 felvétel, kb. 4,5 perc) 8 másodperces hangokkal méri a kórust, 10
  típusra és a küldés (CC 93) szerint: mennyit változtat a szinten, milyen mély és milyen gyors
  a hang lebegése (a szint ingadozása), mennyire tér el a két csatorna, és mennyire szélesíti a
  hangmagasságot. Két egyszerű hangszínnel mér (fuvola, négyszögjel), mert nem tudni előre,
  melyiknek nincs saját lebegése; a küldés nélküli felvétel mutatja meg, mit csinál a hangszín
  magától.
- A `zengetes` csoport (18 felvétel, kb. 2 perc) rövid orgonahangokkal méri a zengetőt: a
  zengés szintjét a hanghoz képest a küldés (CC 91) szerint, és a szintet és a 60 dB-es
  lecsengési időt 11 zengetéstípusra. A `variation` csoport (5 felvétel, fél perc) a
  zengetésként használt Variation effektet méri a küldése (CC 94) szerint; az első felvétele
  azt mutatja meg, más-e az átkapcsolás utáni első hang. Az effektek beállítása után a szkript
  egy másodpercet vár (a zongora az átkapcsolt effektet egy pillanatig némítani látszik). A szint a
  hang vége utáni 0,1–0,3 másodperc átlaga; a 0-s küldés felvétele adja a hang saját
  lecsengését, amit a szkript levon.
- A fényességnél a szkript a 127-es értékhez hasonlít: megkeresi, hol esik a hang 3 dB-lel a
  nyitott szűrős felvétel alá, és ebből számolja, hány centet zár a szűrő egy lépésre. Az
  időknél a lépés timecentben áll (1200 = kétszer annyi idő).
- A zongora az elején és a végén XG-alaphelyzetet kap.
- A felfutásnál a táblázat azt is megadja, mennyivel hosszabb az idő a 64-es értékhez képest (a
  zongora időt ad hozzá, nem szoroz); ha a hang a végén még erősödik, „>” jelzi, hogy a felfutás
  hosszabb a 6 másodperces hangnál. A lecsengést vibrafonon és nejlonhúros gitáron méri (a
  zongorahangszín nem reagál rá).
- Az eredmény: `%APPDATA%\ConPianist\Meres` – futásonként egy `eredmeny_<dátum>_<idő>.txt` és a
  felvételek WAV-ban (az azonos nevű felvételt az újabb futás felülírja). A
  felvételek a zongora hangjai, nem kerülnek a repóba.

## szolam_felderito.py – elérhetők-e a billentyűs szólamok az XG szólamüzeneteivel

Az OTS a Fő, a Réteg és a Bal szólamnak ma hat dolgát állítja be (hangszín, be/ki, hangerő,
oktáv, tér, zengetés). A kórust, a hangszínszabályzót, a fényességet és társaikat az XG
szólamüzeneteivel lehetne (`F0 43 10 4C 08 nn pp vv F7`), ha a zongora ezeket a billentyűs
szólamokra elfogadja. A szkript ezt deríti ki: melyik részszám (nn) válaszol, mit tartalmaz,
és melyik tartozik a Fő, a Réteg és a Bal szólamhoz.

Kell hozzá: a `mido` és a `python-rtmidi` csomag, a zongora USB-n, szabad MIDI-porttal. A
ConPianist közben csak hálózati módban futhat (Kapcsolat beállításai: „Csak hálózat”), vagy a
Smart Pianist Wi-Fin – ezekkel lehet közben a szólamokon változtatni.

```
python szolam_felderito.py --list           a gép MIDI-portjai
python szolam_felderito.py                  a válaszoló részek táblázata
python szolam_felderito.py --figyel         mi változik, amikor változtatsz valamit
python szolam_felderito.py --effekt         az effektek típusa (zengető, kórus, Variation, Insertion)
python szolam_felderito.py --kuld NN PP V   az NN rész PP paramétere (hexa) legyen V
python szolam_felderito.py --onteszt        a szkript saját próbája, zongora nélkül
```

- A táblázat részenként: hangszín (a neve a program `Presets.cpp` fájljából), csatorna, mód,
  hangerő, tér, kórus-, zengetés- és Variation-küldés, fényesség, rezonancia, felfutás, elhalás.
- `--figyel`: változtass meg egy dolgot egy billentyűs szólamon (például a Fő hangszínét), majd
  Enter; a szkript kiírja, melyik részszámban mi változott. Így derül ki, melyik nn melyik szólam.
- `--kuld`: beállít egy értéket (például a kórusküldést: `--kuld 20 12 100`), visszaolvassa, és
  megmondja, átvette-e a zongora; hogy a hangon is hallatszik-e, azt a billentyűkön lehet
  kipróbálni. Az előző értéket a visszaállító paranccsal együtt kiírja (a megadott portokkal).
- `--effekt`: kiírja, milyen típusra van állítva a zengető, a kórus és a Variation egység (a
  Variation bekötésével), és az Insertion effektek típusát a szólamukkal. Ebből látszik, mire megy
  egy szólam küldése: ha a kórus egységén éppen késleltetés van, a szólam kórusküldése
  késleltetésként szól (a szkript ezt jelzi). A `--figyel` az effekteket is figyeli.
- **A két port:** a zongorának két MIDI-kimenete és egy bemenete van; a `--port` azt adja meg,
  hová megy a kérdés, az `--in-port` azt, honnan jön a válasz. Az első porton (alapérték) a dal 16
  szólama válaszol, a billentyűs szólamok a másodikon:
  `python szolam_felderito.py --port CSP-170-2 --in-port CSP-170-1` – ott a 01 a Fő, a 02 a Réteg,
  a 03 a Bal szólam (hangszínváltással ellenőrizve), a 08–0F a tartalmukból ítélve a stílus
  szólamai (CSP-170, 2026. december 17.).
- A `--kuld` kivételével minden parancs csak kérdez (XG Dump Request és Parameter Request); csak a
  `--kuld` változtat a zongorán, azt az egy értéket. A szkript fájlt nem ír.
