# ConPianist

> This is a **personal fork** by [Viktor318](https://github.com/Viktor318/conpianist) of [hugbug/conpianist](https://github.com/hugbug/conpianist), developed for private use with a Yamaha CSP-170. Magyarul: [README.md](README.md).

**ConPianist** (Connected Pianist) is an app to control Yamaha digital pianos of the CSP (Clavinova Smart Piano) series, an alternative to Yamaha's own "Smart Pianist" app. This version runs on **Windows** and on the **iPad**: it reaches the piano over the network or a USB cable, and it can also play songs without the piano, on its built-in synthesizer or on a MIDI device.

![Main window](docs/screenshots/main-en.png)

## Contents

- [Download and installation](#download-and-installation)
- [Features](#features): [Connection](#connection) · [Playback](#playback) · [Score](#score) · [Voice and Mixer](#voice-and-mixer) · [Live Play](#live-play) · [Accompaniment and OTS](#accompaniment-and-ots) · [Recording](#recording) · [Piano settings](#piano-settings) · [Built-in synthesizer](#built-in-synthesizer) · [iPad](#ipad)
- [About this fork](#about-this-fork)
- [Tools](#tools)
- [Plans](#plans)
- [Acknowledgements](#acknowledgements)

## Download and installation

### Windows

A ready-to-run 64-bit build is on the [Releases](https://github.com/Viktor318/conpianist/releases) page. Unzip it to any folder and start `ConPianist.exe`. The `Resources` folder and the `.dll` files must stay next to the `.exe`.

The data of the program is in the `%APPDATA%\ConPianist` folder:

| Folder | What it holds |
|---|---|
| `Songs` | songs and scores; opening a file starts here |
| `Songs\User Songs\Recorded Songs` | recordings |
| `Songs\Demo Midi Songs` | copy the `Demo Midi Songs` folder of the ZIP here |
| `Styles` | the style files of Yamaha instruments for the factory OTS (not in the ZIP), in subfolders by model |
| `SoundFonts` | your own SoundFonts for the built-in synthesizer (`.sf2`, `.sf3`) |

For the factory OTS, put the style files into the `CVP-809`, `CVP-709`, `Genos`, `PSR-SX900`, `PSR-SX700`, `PSR-SX600`, `PSR-S970` or `PSR-S950` subfolder of `Styles`, then choose Main menu › TOOLS › Import factory OTS.

### iPad

The iPad version is not in the App Store. It can be built from source (with the GitHub Actions workflow in the repository, without a Mac too) and installed on the iPad from a computer. The folder of the program is visible in the Files app; songs, scores and your own SoundFonts can be copied there.

## Features

### Connection

- **Over the network or a USB cable**, without Wi-Fi too. In Connection Settings the connection mode is "USB, otherwise network", "USB only" or "Network only". The program finds the MIDI port of the piano by itself and shows which one it has chosen.
- **Connects without losing the piano's state:** on start it reads the whole state of the piano and shows it.
- **The connection recovers by itself** after the USB cable is unplugged and plugged in again.
- **Usable without the piano:** when the piano is not available, playback switches to MIDI Out. By default this is the built-in synthesizer; another MIDI device (such as a software instrument through loopMIDI) can be set in the MIDI and Audio Settings.
- **Starts in the state it was closed in:** playback output, voices, accompaniment, Mixer, the loaded song and its position, the positions of the windows.

![Connection Settings](docs/screenshots/connection-en.png)

### Playback

- **Four ways of playback**, chosen in the left panel:
  - *Piano* (the piano's own player): Stream Lights and Guide, over the network and over USB;
  - *Own* (own player on the piano): ConPianist plays the song with the piano's sounds;
  - *MIDI Out* (own player on a MIDI device): on the MIDI Out of the MIDI and Audio Settings, that is the built-in synthesizer or a MIDI device, also without the piano;
  - *Audio*: the song's sound recorded earlier plays with the score, in the piano's own sound even without the piano.
- **Song Selector:** the piano's built-in songs in the folder structure of Smart Pianist, and the MIDI files of your own folders with their subfolders, a search and the tempo of the songs. The Bonus songs are shown with their original titles and composers.
- **Playlist:** songs one after the other, with their scores; the whole list or one song can be repeated.
- **Convert to FLAC:** records the sound of the Playlist's songs from the piano (over USB), into one file or separately by part (right hand, left hand, backing); these play in the Audio mode.
- **Transport:** start, pause, position, jump by measure, hold the button to jump to the beginning or the end of the song; A–B loop.
- **Tempo, transpose, volume**; with the own player a **speed** control relative to the song's own tempo, keeping its tempo changes.
- **Parts:** backing, right hand and left hand can be switched separately.
- **Stream Lights** (off, on, slow, fast) and **Guide** with the piano's own player.
- **The piano's built-in songs can be saved** to MIDI files, for personal use.

![Song Selector](docs/screenshots/song-selector-en.png)

### Score

- **MusicXML scores** (`.musicxml`, `.xml`, `.mxl`) in sync with playback, with chord symbols and fingerings. The score is a separate file next to the song.
- **PDF scores** in the Score tab: a PDF next to the song, with bar following and page turning from the score's JSON file.
- **Follows repeats:** repeat signs, voltas, D.C., D.S., Fine, Coda.
- **Double click a measure** to jump there; the A–B marks can be dragged in the score.
- **Zoom** independent of the user interface, adjustable note spacing, scrolling during playback.
- **Score check** against the song's MIDI file, with the list of differing measures.

### Voice and Mixer

- **All voices of the piano** (more than seven hundred) for Main, Layer and Left; octave shift and split point.
- **Mixer** for the 16 channels of the song: on/off, volume, pan, reverb, chorus, level meter.
- **The voices of the song's channels can be changed** in the Mixer; besides the panel voices, the XG, GM2 and GS voices of the piano can be chosen too, with their exact names.
- **Channel menu:** take a voice from the Voice tab, reset a channel.
- **Switching the player keeps the settings;** between the piano and MIDI Out, voices are mapped to their Yamaha ↔ General MIDI equivalents.

![Voice selection](docs/screenshots/voices-en.png)

![Mixer](docs/screenshots/mixer-en.png)

### Live Play

- **Virtual keyboard**, resizable; with the own player it shows the notes played by the right and the left hand.
- **Play from a MIDI keyboard** (MIDI In, beside the piano or instead of it) and the virtual keyboard, with the transposition applied.
- **Two modes:** on the piano's own keyboard parts (the Voice tab), or on one or more Mixer channels layered, each with its own voice, volume and octave.

### Accompaniment and OTS

- **Accompaniment window** for the piano's styles: start, Sync Start, sections (Intro 1–3, Main A–D, Fill In, Break, Ending 1–3), Tap Tempo, the recognised chord.
- **All 470 styles** by category, with a time signature filter.
- **Chord detection and split point**; the parts of the accompaniment (Rhythm, Bass, Others) can be switched separately.
- **Eight registration memories** with their own names (style, tempo, key, keyboard parts, accompaniment mixer), on the F1–F8 keys.
- **Accompaniment mixer** for the eight parts of the accompaniment, with reverb and chorus.
- **OTS (One Touch Setting):** 8 own and 4 factory setups per style. The factory OTS is read from the style files of Yamaha CVP, Genos and PSR instruments and translated to the voices of the CSP-170.

![Accompaniment and OTS](docs/screenshots/accompaniment-en.png)

### Recording

- **Recording of Live Play to a MIDI file:** the piano's keys, a MIDI keyboard and the virtual keyboard.
- **Three modes:** without accompaniment, with the piano's accompaniment (the playing and the accompaniment can go to separate files), or over the song of the own player, layer by layer.
- **Metronome, count-in, automatic start** on the first note; listening back, quantising on save.
- **The file contains** the key, the recognised chords, the tempo changes, the voices and the mixer settings, so a notation program (Dorico, MuseScore) can make a score of it.
- **Audio recording next to the MIDI recording:** the sound of the piano over USB (the CSP-170 as an audio interface, with ASIO), starting exactly with the MIDI file. WAV, FLAC, OGG or MP3 (MP3 needs the LAME encoder), with normalisation.

![Recorder](docs/screenshots/recording-en.png)

### Piano settings

- **Piano Room:** lid position, brightness, environment, touch curve, tuning, resonances, a separate transpose setting for the keyboard.
- **Balance** for the style, main, left, layer, song, mic and aux in channels.
- **Save State and Load State** (`.conmem`): the settings can be stored with a song, including the voices of the song's channels.
- **Bilingual user interface** (English, Hungarian): Main menu › LANGUAGE.

### Built-in synthesizer

- **Plays songs without the piano,** with a SoundFont. It is the default MIDI Out; it is set on the MIDI tab of the MIDI and Audio Settings, the audio output on the Audio tab.
- **The program comes with the GeneralUser GS SoundFont;** your own `.sf2` or `.sf3` file can be copied into the `SoundFonts` folder and chosen from the SoundFont list.
- **Understands the piano's songs:** it maps the piano's voices and drum kits to the nearest sound of the loaded SoundFont (XG, Mega Voice, the layout of the drum kits), and follows the brightness, envelope, reverb and chorus settings of the songs.
- **Map file for a SoundFont:** a `.map` file with the same name beside the SoundFont tells which of its sounds plays each voice of the piano.
- **Selectable audio output,** on Windows also through ASIO or a low-latency Windows Audio output.

### iPad

- **The same settings windows as on Windows:** Connection Settings, MIDI and Audio Settings.
- **A touch-friendly user interface:** larger buttons and lists, a long press instead of the right mouse button, movable tool windows, landscape orientation.
- **Help mode:** with the "?" button of the top bar, touching a control shows its help text.
- **A MIDI keyboard instead of the piano or beside it:** chosen from the MIDI In list of the MIDI and Audio Settings; the piano stays reachable over the network meanwhile.
- **MIDI Out:** the built-in synthesizer, the program's own virtual port (for other synthesizer apps), or a port of another app or device.
- **The sound of the built-in synthesizer can be recorded** in the Audio Interface window.
- **Not on the iPad:** saving MP3.

![Main window on the iPad](docs/screenshots/ipad-main-en.png)

## About this fork

New in this version compared with the original program: the Hungarian user interface, the USB connection, the own player and the Song Selector, MIDI Out and the built-in synthesizer, the Playlist and playback from audio recordings, Live Play and its recording, audio recording, the Accompaniment, OTS and accompaniment mixer windows, PDF scores and repeat following in the score, the iPad version, and many crash and freeze fixes. It builds with current tools (Visual Studio 2026, JUCE 9.0.7, vcpkg).

The detailed list of changes by version is in [CHANGELOG.md](CHANGELOG.md) (in Hungarian).

## Tools

In the `Tools` folder:

- **Removing the empty measures** at the beginning of the MIDI files saved from the piano's songs, so that the file, the score and the piano's song have the same measures: [Tools/README.md](Tools/README.md) (in Hungarian).
- **pdf2musicxml:** makes a MusicXML score from a score PDF for the score view, and compares it with the song's MIDI file: [Tools/pdf2musicxml/README.md](Tools/pdf2musicxml/README.md) (in Hungarian).
- **midi2musicxml:** makes a piano score from the song's MIDI file, with chord symbols and lyrics if the file has them: `Tools/midi2musicxml.py`.

## Plans

The plan of the next versions is in [docs/Tervek.md](docs/Tervek.md) (in Hungarian). After 5.4: bug fixes (5.5), a chord progression player, a MIDI setup editor, live play on the Mixer and making a score from a MIDI file (5.6), improvements of the score display (5.7). A user manual (PDF, in Hungarian) is written in parallel.

## Acknowledgements

The original program is the work of [hugbug](https://github.com/hugbug/conpianist). ConPianist uses the following libraries:

- [JUCE](https://juce.com) for the user interface, MIDI and audio;
- [Lomse](https://github.com/lenmus/lomse) to display scores;
- [PDFium](https://pdfium.googlesource.com/pdfium/) to display PDF scores (with the prebuilt binaries of [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries));
- [Arduino AppleMIDI Library](https://github.com/lathoub/Arduino-AppleMIDI-Library) to communicate with the piano over the network;
- [TinySoundFont2](https://github.com/anzz1/TinySoundFont2) (a continuation of [TinySoundFont](https://github.com/schellingb/TinySoundFont)) and [stb_vorbis](https://github.com/nothings/stb) for the built-in synthesizer.

The SoundFont of the built-in synthesizer is [GeneralUser GS](https://github.com/mrbumpy409/GeneralUser-GS) by S. Christian Collins; its license is in the `Resources/soundfonts` folder.
