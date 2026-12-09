# ConPianist

> **This is a personal fork** by [Viktor318](https://github.com/Viktor318/conpianist) of the original project [hugbug/conpianist](https://github.com/hugbug/conpianist), maintained for a Yamaha CSP-170. The main documentation of this fork is in Hungarian ([README.md](README.md)); the text below is the original English README.
>
> **New in this fork** (see [CHANGELOG.md](CHANGELOG.md), in Hungarian):
> - bilingual user interface (English/Hungarian), switchable in the main menu (LANGUAGE);
> - the voices of the song's MIDI channels can be changed in the mixer, and they are saved in the registration memory (`.conmem`);
> - connection over USB without Wi-Fi too: the piano's own player (Stream Lights, Guide) works over USB as well (the song is uploaded in system exclusive messages), and ConPianist's own player can be chosen too; the player is chosen in the Playback section of the left panel, the connection mode (USB, otherwise network / USB only / Network only) in Connection Settings;
> - songs can also be played on another MIDI device (MIDI Out, e.g. via loopMIDI to a software instrument such as Cantabile) – automatically when the piano is not available, or chosen in the Playback section; the mixer then uses standard MIDI controllers and General MIDI voices, and a secondary input (MIDI In 2) is played through to MIDI Out;
> - a Song Selector (top bar icon or the song name in the left panel) for the piano's built-in songs (in the folder structure of Smart Pianist) and the MIDI files of the user's folders, with a search; with network playback the piano loads its own song without a file, over USB and on a MIDI device the MIDI file in the song's folder is played; the score of a song is loaded from its folder;
> - with ConPianist's own player (USB, MIDI device) a speed control relative to the song's own tempo (the tempo changes of the song are kept);
> - the played notes are shown on the virtual keyboard, which can be resized;
> - Live Play with the virtual keyboard and MIDI In 2, with the transposition applied: either on the piano's own keyboard parts (the Voice tab settings: Main, Layer, Left with the split point) or on one or more (layered) mixer channels – also on channels not used in the song, with their own voice, volume, pan, reverb and a per-channel octave;
> - recording of Live Play in a separate window that can stay open (top bar icon): the virtual keyboard, MIDI In 2 and the piano's own keys, in three modes: without accompaniment, with the piano's accompaniment (style; the playing and the accompaniment can also be saved into separate files), or over a song of ConPianist's own player (USB, MIDI device; also layer by layer, an earlier recording can be loaded for it); the file name can be given, with subfolders by date and a time stamp; started automatically (on the first note, stopped after silence) or manually, with metronome, bell and count-in; the recording can be listened back, optionally quantized, and saved as a standalone MIDI file with its voices and mixer settings, the key, the recognised chords, the tempo changes and the voice names of the tracks (the piano's own keys are not recorded while Smart Pianist is connected too, because the piano does not send them over USB then);
> - recording of the piano's sound next to the MIDI recording (the CSP-170 works as an audio interface over USB, with ASIO), starting exactly with the MIDI file: WAV, FLAC, OGG or MP3 (MP3 needs the LAME encoder), with normalisation; an Audio Interface window to choose the device, with a level meter;
> - an Accompaniment window (top bar icon) to control the piano's accompaniment (style): start and stop, Sync Start, the sections (Intro 1–3, Main A–D, Fill In, Break, Ending 1–3, Auto Fill), tempo with Tap Tempo, accompaniment volume, the recognised chord spelled in the (major or minor) key of the piece, keyboard shortcuts (Intro and Ending too) that work in every window of the program; all 470 styles of the piano are chosen by category from a list built into the program, shown with their type and time signature, with a time signature filter; chord detection area (Full/Lower) and split point, which can also be given by pressing a key; the parts of the accompaniment switched in groups (Rhythm, Bass, Others); eight registration memories (style, tempo, key, the keyboard parts, the accompaniment mixer) with optional names, recalled with F1–F8;
> - an accompaniment mixer window for the eight parts of the accompaniment (Rhythm 1–2, Bass, Chord 1–2, Pad, Phrase 1–2): on/off, volume, pan, reverb, with the name of the part's voice; a double click sets a control back to the style's own value;
> - OTS (One Touch Setting) in a separate window (top bar icon or the OTS button of the Accompaniment window): 8 own setups per style for Main, Layer and Left (voice, on/off, volume, octave, pan, reverb), also recalled with Shift+F1–F8, and the 4 factory OTS of the styles, read from the style files of Yamaha instruments (CVP-809, CVP-709, Genos, PSR-SX900/SX700/SX600, PSR-S970/S950) and mapped to the voices of the CSP-170: Ctrl+F1–F4, with OTS Link on the Main A–D buttons; where the instruments differ, the version of each factory OTS (which instrument's setup is on the button) can be chosen; a factory OTS can be modified and saved too;
> - a level meter on the mixer channels shows the notes played (grey on a muted channel);
> - the Balance window and Piano Room stay open like the other windows; the Balance window has a Style strip for the whole accompaniment;
> - the score follows repeats (repeat signs, voltas, D.C., D.S., Fine, Coda), a double click on a measure jumps there, the song ends with the last measure of the score (also if the MIDI file goes on), chord symbols and fingerings are shown, the A–B loop marks can be dragged with the mouse or set with Ctrl+click (B: Ctrl+Shift+click), compressed MusicXML (`.mxl`) is accepted, and a faulty score file cannot freeze the program; newer score renderer (Lomse 0.30);
> - PDF scores in the Score tab (the PDFs of the Yamaha scores and the Bonus songs, or a PDF next to a MIDI file), with bar following from the score's JSON file: page turning, repeats, jumps and A–B marks;
> - score zoom independent of the user interface, adjustable note spacing, scrolling during playback (back to the row being played), and a check of the score against the song's MIDI file (with the list of differing measures);
> - saving the piano's built-in songs to MIDI files (for personal use), the Bonus songs with their original titles and composers in the Song Selector;
> - the XG, GM2 and GS voices of the piano can be chosen in the mixer channel menu, with their exact names;
> - a separate transpose setting for the piano's keyboard in Piano Room;
> - in the mixer channel menu: take the voice and settings of a keyboard part (Main / Layer / Left) from the Voice tab, and reset a channel;
> - switching the player keeps the mixer and left-panel settings; between the piano and a MIDI device, voices are mapped to their Yamaha ↔ General MIDI equivalents;
> - the program starts in the state it was closed in (playback output, voices, Piano Room, balance, accompaniment, mixer, Playback panel, song, position – saved to `LastState.conmem`), and remembers the positions of its windows;
> - holding the rewind / forward button for 1 second jumps to the beginning / last measure of the song; a song loaded during playback starts by itself;
> - the connection recovers by itself after the USB cable is plugged in again; "Reset Connection" also reopens the MIDI device and rechecks the network;
> - builds with current tools (Visual Studio 2026, JUCE 9.0.6, vcpkg); several crash and freeze fixes (including threading).
>
> A ready-to-run Windows (64-bit) build is available on the [Releases](https://github.com/Viktor318/conpianist/releases) page: unzip it to any folder and start `ConPianist.exe` (the `Resources` folder and the `.dll` files must stay next to the `.exe`). Opening songs and scores starts in `%APPDATA%\ConPianist\Songs`, saving and loading the piano state (`.conmem`) in `%APPDATA%\ConPianist` (each remembers the folder it used last); recordings go to `Songs\User Songs\Recorded Songs`. It is worth copying the contents of the included `Demo Midi Songs` folder to `%APPDATA%\ConPianist\Songs\Demo Midi Songs`. The factory OTS need the style files of Yamaha instruments (not included): put them into the model subfolders (`CVP-809`, `CVP-709`, `Genos`, `PSR-SX900`, `PSR-SX700`, `PSR-SX600`, `PSR-S970`, `PSR-S950`) of `%APPDATA%\ConPianist\Styles`, then choose main menu → TOOLS → Import factory OTS.
>
> The `Tools` folder has a script for the MIDI files saved from the piano's songs: it removes the empty measures at the beginning (the setup measure and any empty measures after it), so that the file, the score and the piano's song have the same measures (see [Tools/README.md](Tools/README.md), in Hungarian). The `Tools/pdf2musicxml` script makes MusicXML scores for the score view from the score PDFs of the piano's songs (vector and image pages), and checks them against the song's MIDI file (see [Tools/pdf2musicxml/README.md](Tools/pdf2musicxml/README.md), in Hungarian).
>
> **Planned:** the plan of the next versions is in [docs/Tervek.md](docs/Tervek.md) (in Hungarian). After 5.2 comes 5.3: the iPad version (a touch-friendly user interface, a built-in synthesizer), the built-in synthesizer on Windows too, and the fixes found by the tests of 5.2; then a chord progression player (5.4), a MIDI setup editor and live play on the mixer (5.5), and improvements of the score display (5.6). A user manual (PDF, in Hungarian) is written in parallel.

**ConPianist** or **Connected Pianist** is an app to control Yamaha digital pianos of CSP (Clavinova Smart Piano) series. This is an alternative to Yamaha's own app "Smart Pianist". Unlike Smart Pianist, which works on iOS and Android, Connected Pianist is designed for desktop systems - macOS, Windows and Linux. It works on iPad too though.

## Features

The program is not an adequate replacement for the official app yet. Nonetheless the program already can:
- connect to piano via network or cable;
- connect/reconnect without losing piano state: the program reads whole piano state on start and indicates it in the UI;
- upload midi-files to piano via network (but can't upload via USB cable);
- playback control of uploaded midi-files: start, pause, position;
- stream lights control: on, off, slow, fast;
- guide mode control: on, off, guide mode;
- select parts: backing, right hand, left hand;
- playback selected fragment in a loop;
- volume, tempo, transpose;
- select voices (all seven hundreds) for main, left and layer;
- octave shift and split point (main/left) setting;
- mixer with all classic functions: midi-channels on/off, volume, pan, reverb, reverb effect;
- extra functions in mixer: part selection for midi-channels, voice selection directly from midi-channels;
- balance for main/left/layer/song/mic/auxin: volume, pan, reverb, reverb effect;
- show scores with correct playback position: scores must be provided in a separate muscixml-file (can't show scores directly from midi-file);
- registration memory (settings) associated with midi-songs.

## Screenshots

![Playback with scores](docs/screenshots/playback-en.png)

![Voice selection](docs/screenshots/voices-en.png)

![Mixer](docs/screenshots/mixer-en.png)

## Acknowledgements

The source code of ConPianist includes following libraries:
- [Lomse](https://github.com/lenmus/lomse) to display scores;
- [Arduino AppleMIDI Library](https://github.com/lathoub/Arduino-AppleMIDI-Library) to communicate with piano via network;
- [TinySoundFont2](https://github.com/anzz1/TinySoundFont2) (a continuation of [TinySoundFont](https://github.com/schellingb/TinySoundFont)) and [stb_vorbis](https://github.com/nothings/stb) for the built-in synthesizer (iPad and Windows).

The SoundFont of the built-in synthesizer is [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS) by S. Christian Collins; its license is in the `Resources/soundfonts` folder.
