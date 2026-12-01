# Sonicgunk 2033

Live jamming over the internet with your friends, in one app. Pick a name, type the room code, hit **Join Jam**, and play together with low-latency, peer-to-peer audio. A built-in synth (Surge XT or the Cardinal modular rack) lets you jam without any other gear.

Sonicgunk 2033 is a fork of [SonoBus](https://github.com/sonosaurus/sonobus) by Jesse Chappell, rebuilt around a simpler front screen and built-in instruments. It's free and open source under the GPL-3.

> **Status:** early (0.4). Windows only for now; Mac is planned.

## Download

Get the latest Windows installer from the [Releases page](https://github.com/lottostephen-gif/sonicgunk-2033/releases).

Windows will show a blue "Windows protected your PC" warning, because the installer isn't code-signed. Click **More info**, then **Run anyway**. The installer doesn't need admin rights.

## Jamming with friends

1. **Wired is best.** Plug your computer into your router with an Ethernet cable if you can. Wi-Fi works, but adds delay and dropouts.
2. **Use headphones** if you have a microphone, or everyone will hear an echo.
3. **One person starts the jam.** Type your name and press **Start a new jam**. You get a 6-character room code like `K7Q-M2X`. Press **Copy code** and text it to your friends.
4. **Everyone else joins.** Type your name, paste the room code, and press **Join Jam**.

The app opens full size, with everything in tabs along the top: **Jam**, **Instrument**, **Drums**, **Loops**, **Studio**, **Songs**, **Advanced** and **Help**, plus **Chat** and **Audio setup** on the right.

The app picks your audio interface by itself, preferring ASIO drivers (the low-latency drivers most music interfaces come with). **Audio setup** lets you change it. **Advanced** shows the full SonoBus mixer, with per-person levels, effects, recording and latency tools.

## Built-in instruments

Press **Instrument** to play a synth into the jam. Your friends hear it like any other input, and you hear it too.

- **Surge XT**: a full-featured keyboard synth with thousands of patches.
- **CardinalSynth**: a modular synth rack with over 1,300 open-source modules.
- Any other VST3 instrument installed on your computer.

Play from a MIDI keyboard, click the on-screen keys, or use your computer keys on any tab, even after clicking into the synth's own window (`A W S E D F T G Y H U J K O L P ;`, with `Z` / `X` to move an octave). Turn **Computer keys** off while you type in the synth's own text boxes, like Cardinal's module search. **Test sound** plays a chord so you can check it works. The app remembers your instrument and its settings.

If a big patch crackles, press **Freeze**. It locks the patch and runs it with a small safety buffer, which adds up to about 11 ms of delay to the synth only.

## Shared tempo and the Loop Station

Press **Loops** to open the Loop Station.

- **Shared tempo:** set the BPM and beats per bar, then press **Start tempo**. Everyone in the jam follows the same bar grid, adjusted for each player's network delay. Whoever starts or changes the tempo leads, and changes land on the next bar line. **Click** turns on a metronome only you hear, and the built-in synth follows the tempo too.
- **Loops:** each of the four tracks has one big button. Press **Record**: it starts on the next bar, and starts the tempo if none is running. Press it again and the loop is cut to whole bars and starts playing. **Overdub** adds layers, **Undo** removes the last one, **Stop/Play** switch at the next bar, and **Clear** empties the track. Keys **1-4** work the big buttons.
- Loops record what you play (your mic, guitar or built-in synth) and play back into your sound, so the whole jam hears them. A loop only plays at the tempo it was recorded at: changing the tempo stops it until the tempo is set back.

## Loop-sync: play in time across any distance

Network delay means you hear your friends a little late, which makes tight playing hard. In the Loop Station, the **Sync** button switches on loop-sync for the whole jam: you hear everyone exactly **1, 2 or 4 bars late**, landing on the beat with you, however far away they are. You still hear yourself, your loops and the click live. It works best for grooves and jams that repeat, and each player's row on the Join Jam screen shows how far behind you hear them. Talking is delayed too, so turn Sync off between songs to chat.

## Chat

Once you're in a jam, **Chat** opens text chat with everyone in the room (or privately with one person). The button turns yellow and says **Chat (new)** when someone has written.

## Drums: the drum machine

Press **Drums** for a built-in drum machine: eight synthesized drums (kick, snare, clap, closed and open hat, tom, rim, cowbell) and a 16-step sequencer with eight patterns. Press **Play**, click squares to add hits, or pick one of the **Starter beats**. When the jam's tempo is running, the drums start on the next bar and stay locked to everyone; otherwise they run on their own. The jam hears them like anything else you play, and the Loop Station can record them.

There's plenty to dig into: accents, a chance for each step to play (75%, 50% or 25%), ratchets (2 to 4 quick hits in one step), a separate length for each row for polyrhythms, mutes, and per-drum tune, decay, tone, drive, pan and level. **Swing**, **Grit** and **Crush** work on the whole kit. Right-click a square, a drum name or a pattern for more. Everything is saved on your computer.

## Songs: chord charts and the setlist

Press **Songs** for the setlist and the current song's chord chart. Click a song to switch the whole jam to it: its sections, chords and tempo. **Next song** moves down the list, and **New song**, **Details**, **Up**, **Down** and **Delete** manage it.

Click a bar in the chart to type its chord (Tab goes to the next bar), or click a section's name to type it all at once, like `C G Am F`. Use bar lines for two chords in a bar: `C | G | Am F | F`. **Key -** and **Key +** transpose the whole song. While the song plays, the current bar lights up on everyone's screen. The sections are the Studio's, so change their names and lengths there.

Everyone in the jam sees the same setlist, and it's saved on your computer whenever you change it.

## Help

The **Help** tab is a built-in guide that works offline. Type a question in plain words, like "how do I add a module" or "make a beat", and the best match opens. It covers everything in the app, plus step-by-step guides for patching Cardinal: adding modules, connecting cables, building a beat that follows the jam's tempo, and playing notes from your keyboard.

## Studio: arrange a song live

Press **Studio** to build a song from everyone's loops. The song is a row of sections (Intro, Verse, Chorus...), and each row is one player's loop track. Light up a cell to play that loop in that section. Click a section name to rename it, change its length, duplicate, move or delete it, and use **Add section** for more.

Press **Play song** and it starts on the next bar. At the start of every section, each player's loops start (from the top) or stop exactly on the bar line. **Repeat** loops the whole song. Everyone in the jam sees and can edit the same song: the last change wins, and edits apply the next time a section starts.

## Building from source (Windows)

You need Visual Studio 2022 with **Desktop development with C++**, plus Git.

```powershell
git clone https://github.com/lottostephen-gif/sonicgunk-2033.git
cd sonicgunk-2033
cmake -G "Visual Studio 17 2022" -A x64 -B build
cmake --build build --config Release --target SonoBus_Standalone --parallel
powershell -ExecutionPolicy Bypass -File scripts\fetch-instruments.ps1
```

The app is built as `build\SonoBus_artefacts\Release\Standalone\Sonicgunk 2033.exe`. The last step downloads Surge XT and Cardinal (about 1.45 GB the first time, then cached) from their official releases and puts them in a `Plugins` folder next to the app. The `cmake` that comes with Visual Studio works; run the commands from a "Developer PowerShell for VS 2022" if `cmake` isn't on your PATH.

To build the installer, install [Inno Setup 6](https://jrsoftware.org/isinfo.php) and run:

```powershell
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\sonicgunk-2033.iss
```

GitHub Actions builds the installer on every push. Pushing a tag like `v0.1.0` also publishes it as a release.

## Roadmap

1. ~~Simple Join Jam screen~~
2. ~~Built-in instruments (VST3 hosting, Surge XT, Cardinal, Freeze)~~
3. ~~Shared tempo and Loop Station~~
4. ~~Studio: arrange a song from everyone's loops, live~~
5. ~~Loop-sync mode (NINJAM-style), chat, chord charts and a shared setlist~~
6. Built-in AI helper for "why can't I hear Mike?"-type questions.
7. Video.

## Credits and licenses

- **[SonoBus](https://sonobus.net)** by Jesse Chappell and contributors does the networking, audio engine and full mixer. Sonicgunk 2033 is based on SonoBus 1.7.2 ([original README](doc/SONOBUS_README.md)).
- **[Surge XT](https://surge-synthesizer.github.io)** by the Surge Synth Team and **[Cardinal](https://cardinal.kx.studio)** by DISTRHO are separate GPL-3 programs, bundled unmodified. The installer includes a notice saying where their source code is.
- **[JUCE](https://juce.com)** (GPL-3 option) is the application framework.
- **ASIO** support uses Steinberg's ASIO SDK under its GPL-3 option. ASIO is a trademark of Steinberg Media Technologies GmbH.
- **Fonts:** [Rajdhani](https://fonts.google.com/specimen/Rajdhani) (Indian Type Foundry) and [Chakra Petch](https://fonts.google.com/specimen/Chakra+Petch) (The Chakra Petch Project Authors), under the [SIL Open Font License](fonts/).

Sonicgunk 2033 is licensed under the [GNU General Public License v3](LICENSE), with the same [app-store exception](LICENSE_EXCEPTION) as SonoBus.
