// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell
//
// The built-in guide. Plain ASCII on purpose (no smart quotes or dashes) so it
// shows the same whatever the source file encoding.

#include "HelpContent.h"

const Array<HelpArticle>& getHelpArticles()
{
    static const HelpArticle list[] {

    //==========================================================================
    { "Jamming", "Start or join a jam", "room code join new session connect friends",
R"(# Start a jam
1. On the JAM tab, type your name.
2. Press Start a new jam. You get a 6-character room code like K7Q-M2X.
3. Press Copy code and text it to your friends.

# Join a friend's jam
1. Type your name.
2. Type or paste the room code they sent you.
3. Press JOIN JAM.

Once you're in, you see who's playing. A lit yellow dot means you can hear them right now. Mute my mic stops sending your sound; Leave jam ends the session.

# Before you play
- Plug your computer into the router with a cable if you can. Wi-Fi adds delay and dropouts.
- Use headphones if you have a microphone, or everyone hears an echo.)" },

    { "Jamming", "Audio setup, headphones and delay", "audio interface asio buffer latency crackle device settings sound card",
R"(The app picks your audio interface by itself and prefers ASIO, the low-latency driver most music interfaces come with. The device and buffer are shown at the bottom of the JAM tab.

# Change the device or buffer
Press Audio setup (top right). There you can pick the device, inputs and outputs, and the buffer size.

# Buffer size
- Smaller buffer = less delay, but more risk of crackles.
- Around 5 to 11 ms is a good start. If it crackles, go one step bigger.

# You'll always hear friends a little late
The internet itself adds delay. Wired connections, close-by friends and small buffers help. For songs that repeat, try Loop-sync (see its topic) which puts everyone exactly on the beat.)" },

    { "Jamming", "Chat and talking", "text message talk voice speak microphone",
R"(# Talking
Your microphone goes to everyone live, the same as your playing. If your interface has a mic on another input, you can talk between songs.

# Text chat
Press Chat (top right, or in the jam card). The panel opens on the right. Write to everyone, or pick one person for a private chat. The button turns yellow and says Chat (new) when someone has written.

# Loop-sync delays talking too
With Loop-sync on, everything friends send reaches you 1 to 4 bars late, talking included. Turn Sync off between songs if you want to chat by voice.)" },

    //==========================================================================
    { "Instruments", "Play the built-in synth", "instrument synth keyboard midi surge cardinal play notes computer keys octave",
R"(Open the INSTRUMENT tab. Pick a synth from the list (Surge XT, CardinalSynth, or any VST3 synth on your computer). It plays into your sound, so the whole jam hears it, and the app remembers it for next time.

# Ways to play it
- A MIDI keyboard plugged into your computer.
- Your computer keys, on any tab: A W S E D F T G Y H U J K O L P are piano keys. Z and X move down or up an octave. The INSTRUMENT tab shows which notes they cover.
- Click the on-screen keys with the mouse.

Test sound plays a short chord so you can check it works. OUT shows the level coming out of the synth.

# Typing in a synth's own text box
The computer keys play notes even while you type in a box inside the synth (like Cardinal's module search). Switch Computer keys off on the INSTRUMENT tab while you type, then back on.)" },

    { "Instruments", "Freeze: stop crackles", "freeze crackle cpu glitch dropout lock",
R"(Big patches can use a lot of computer power, and at small buffer sizes that can crackle.

Press Freeze on the INSTRUMENT tab:
- The synth's screen closes (that alone saves power) and the patch is locked.
- The synth plays from a small safety buffer, so a spike in CPU doesn't crackle.
- It adds up to about 11 ms of delay to the synth only.

Press Unfreeze to edit the patch again. If the CPU readout shows drops in red while frozen, your computer is still too busy: close other programs or use a bigger audio buffer.)" },

    { "Instruments", "Surge XT basics", "surge patch preset sound browse",
R"(Surge XT is a big keyboard synth with thousands of ready-made sounds.

- Patch Browser (top middle): the arrows next to Category and Patch step through sounds. Click the patch name to open the full list.
- Change sound quickly: use the Patch arrows while playing a few notes.
- Save a sound you made: Save, in the Patch Browser.

Surge also has tempo-synced LFOs and effects; they follow the jam's shared tempo.)" },

    //==========================================================================
    { "Loops and songs", "Shared tempo and the click", "tempo bpm metronome click count-in time signature leader",
R"(Open the LOOPS tab. The strip at the top is the jam's shared tempo.

1. Set the BPM with -5 -1 +1 +5, and the beats per bar with the 4/4 button.
2. Press Start tempo. After a short count-in, everyone in the jam follows the same bar grid.
3. Click on: a metronome only you hear.

Whoever starts or changes the tempo leads; it says who at the bottom of the strip. A change lands on the next bar line. The built-in synth follows the tempo too (Cardinal's clocks, Surge's tempo-synced LFOs).)" },

    { "Loops and songs", "Loop Station: record loops", "loop looper record overdub undo layer bar",
R"(Open the LOOPS tab. There are four loop tracks, each with one big button.

1. Press Record (or key 1, 2, 3, 4). Recording starts on the next bar; if no tempo is running, it starts one with a count-in.
2. Play something.
3. Press the button again. The loop is cut to whole bars and starts playing.

# Then
- Overdub: add another layer on top. Press again to finish at the next bar.
- Undo: remove the last layer.
- Stop / Play: switch at the next bar.
- Clear: empty the track.

Loops record what you play (mic, guitar or the built-in synth), never the other loops, and the whole jam hears them. A loop only plays at the tempo it was recorded at: change the tempo and it stops until you set the tempo back.)" },

    { "Loops and songs", "Drums: the drum machine", "drum drums drum machine beat beats kick snare hat pattern sequencer rhythm groove swing step",
R"(Open the DRUMS tab for a built-in drum machine. Eight drums, no samples needed, and the jam hears them like anything else you play.

# Quick start
1. Press PLAY. Pattern A already has a beat in it.
2. Click squares to add or remove hits. Drag across a row to paint.
3. Click a drum's name to hear it and change its sound with the knobs below.

If the jam's tempo is running, the drums start on the next bar and stay locked to everyone. Otherwise they run on their own at the tempo shown; - and + change it (that changes the jam's tempo for everyone).

# Patterns
- A to H are eight patterns. While playing, the next one starts at the end of the bar (it blinks while waiting).
- STARTER BEATS puts a ready-made beat in the current pattern.
- Right-click a pattern to copy it to another or clear it.

# Shaping the groove
Pick what clicking a square does:
- HIT: on or off.
- ACCENT: louder (a cream stripe shows it).
- CHANCE: plays always, 75%, 50% or 25% of the time, so the beat never repeats exactly.
- REPEAT: 2, 3 or 4 quick hits in one step, for rolls and flams.
Right-click any square to set all of these at once.

# Going deeper
- The number at the end of each row is that row's length. Give tracks different lengths (3, 5, 7...) for polyrhythms that drift against the bar. Clicking a hatched square makes the row longer.
- M mutes a row.
- Each drum has TUNE, DECAY, TONE, DRIVE, PAN and LEVEL. Double-click a knob to reset it.
- MASTER: SWING pushes every second step late; GRIT saturates the whole kit; CRUSH lowers the sample rate and bits for a dusty sampler sound.
- The Loop Station records the drums, so you can loop a beat and then change it.

Everything saves on its own.)" },

    { "Loops and songs", "Loop-sync: play on the beat across any distance", "loop sync ninjam interval delay lag latency in time",
R"(Normally you hear friends a little late, which makes tight playing hard.

On the LOOPS tab, press Sync to turn on Loop-sync for the whole jam (1, 2 or 4 bars). Then you hear everyone exactly that many bars late, landing right on the beat with you, however far away they are. You still hear yourself, your loops and the click live.

It works best for grooves and jams that repeat. Each player's line on the JAM tab shows how far behind you hear them. Talking is delayed too, so switch it off between songs.)" },

    { "Loops and songs", "Studio: arrange a song", "studio song arrange section verse chorus intro outro timeline daw",
R"(Open the STUDIO tab to build a song from everyone's loops.

1. The song is a row of sections: Intro, Verse, Chorus, Outro to start.
2. Each row is one loop track: yours and every other player's.
3. Click a cell to light it: that loop plays in that section.
4. Press Play song. It starts on the next bar. At the start of each section, every player's loops start (from the top) or stop exactly on the bar line.

- Click a section's name to rename it, change its length, duplicate, move or delete it. Add section adds more.
- Repeat loops the whole song.
- Everyone sees and can edit the same song. Edits apply the next time a section starts.)" },

    { "Loops and songs", "Songs: chord charts and the setlist", "chords chord chart setlist song songs key transpose lead sheet next song list",
R"(Open the SONGS tab. The setlist is on the left, and the chord chart of the current song is on the right.

# Switch songs
- Click a song in the setlist and the whole jam switches to it: its sections, chords and tempo.
- Next song moves one down the list.
- New song adds one; Details sets its title, key, tempo and beats per bar. Up, Down and Delete arrange the list.

# Write the chords
1. Click a bar and type its chord, like Am7 or F/C. Press Tab to go to the next bar, Enter to finish.
2. Or click a section's name and type the whole section at once: C G Am F (one chord per bar).
3. Two chords in one bar? Use bar lines: C | G | Am F | F
4. An empty bar shows % and means the same chord carries on.

Key - and Key + move every chord (and the key) a half step down or up.

# Playing
Press Play song. The current bar lights up yellow on everyone's screen, and the top shows the section and what comes next. The sections are the same as in the STUDIO tab: change their names and lengths there.

The setlist is saved on your computer whenever you change it. When a friend changes theirs, you see their list instead.)" },

    //==========================================================================
    { "Cardinal", "Cardinal: how the rack works", "cardinal eurorack modular rack module jack cable patch vcv basics",
R"(CardinalSynth is a modular synth: a rack of small modules you connect with cables, like a real Eurorack.

- Modules each do one job: make a tone (oscillator, VCO), shape volume (envelope, ADSR), turn it up and down (amplifier, VCA), filter it (VCF), keep time (clock), step through notes (sequencer), and so on.
- Jacks are the round sockets. Each one is either an INPUT (receives a signal) or an OUTPUT (sends one).
- A cable always goes from an OUTPUT to an INPUT. Two inputs or two outputs joined together do nothing.
- Signals are either sound or control (pitch, gate/trigger, slow movements).

# The two Cardinal modules that connect to the app
- Host MIDI: brings in the notes you play (MIDI keyboard, computer keys, on-screen keys).
- Host Audio: anything you plug into its Left/Right inputs is what you and the jam hear.
- Host Time: the jam's tempo, as a clock you can patch.

If a patch is silent, follow the path from Host Audio backwards: something must be making sound and reaching it.)" },

    { "Cardinal", "Cardinal: add a module", "cardinal add module browser search insert new module find",
R"(1. Right-click on an empty part of the rack (the grey rails between modules).
2. The module browser opens. Type what you want, for example: clock, sequencer, kick, drum, VCO, filter, reverb.
3. Click a module to drop it into the rack.

# Tips
- Drag a module by its panel to move it.
- To remove a module, right-click it and choose Delete.
- Cardinal includes over 1,300 open-source modules (Fundamental, Befaco, Bogaudio, Mutable Instruments' Audible Instruments, Surge and more), but not commercial or VCV Library modules.
- While you type in the module search, switch Computer keys off on the INSTRUMENT tab, or the letters also play notes.)" },

    { "Cardinal", "Cardinal: connect and remove cables", "cardinal cable wire patch connect disconnect remove delete",
R"(# Connect
Click and hold on a jack, drag to another jack, and let go. Remember: OUTPUT to INPUT.

# Several cables
An output can feed many inputs: drag more cables from the same output.

# Remove
Grab the cable's end at a jack, drag it off into empty space, and let go.

# Knobs
Drag a knob up or down to turn it. Right-click a knob for more options, like typing an exact value.)" },

    { "Cardinal", "Cardinal: make a beat", "cardinal beat drum drums kick snare hat rhythm sequencer clock pattern groove",
R"(A beat needs three things: a clock (when), a sequencer (which steps), and a drum (the sound).

1. Add Host Time (search "host time"). It gives you a clock that follows the jam's tempo. If you'd rather use your own speed, add a clock module instead (search "clock").
2. Add a sequencer (search "seq"). Fundamental SEQ 3 is a simple 8-step one.
3. Add a drum, for example a kick (search "kick"; Befaco Kickall is a good one).
4. Patch the clock's beat or clock OUTPUT into the sequencer's CLOCK input.
5. Light up the steps you want to hit (the step buttons on the sequencer).
6. Patch the sequencer's trigger or gate OUTPUT into the drum's TRIGGER input.
7. Patch the drum's OUTPUT into Host Audio's Left/M input (and Right, for both ears).
8. Start the jam's tempo on the LOOPS tab. The beat plays in time with everyone.

# More drums
Add another drum (search "snare", "hat" or "drum") and drive it from another sequencer, or from another row of the same one, with different steps lit. A mixer module (search "mixer") lets you balance them before Host Audio.

# Record it as a loop
Press Record on the LOOPS tab while it plays: now it's a loop you can use in the Studio.)" },

    { "Cardinal", "Cardinal: play notes from your keyboard", "cardinal keyboard midi notes play vco host midi pitch gate",
R"(To play a Cardinal patch with your MIDI keyboard or computer keys:

1. Add Host MIDI (search "host midi").
2. Patch its V/Oct OUTPUT into an oscillator's V/OCT input (pitch).
3. Patch its Gate OUTPUT into an envelope's GATE input (search "ADSR").
4. Oscillator OUTPUT into an amplifier's IN (search "VCA"); envelope OUTPUT into the amplifier's CV input.
5. Amplifier OUTPUT into Host Audio.

The quickest way to get exactly this: Cardinal's own File menu > New (factory template). It's the default patch, already wired to play from your keys.)" },

    { "Cardinal", "Cardinal: save, load and start over", "cardinal save load export patch file new template start over reset",
R"(Cardinal's own menu bar is at the top of its window, inside the INSTRUMENT tab.

- File > Save as / Export: save your patch to a file.
- File > Open: load a patch file.
- File > Open demo / example project: ready-made patches to learn from.
- File > New (factory template): the default patch (plays from your keys). Save first if you want to keep what you had.

The app also remembers your current patch when you quit, and brings it back next time.)" },

    //==========================================================================
    { "Help", "No sound? Checklist", "no sound silent nothing hear quiet broken not working troubleshoot",
R"(Work down the list:

1. INSTRUMENT tab: press Test sound. Does OUT show a level (like -8 dB)?
   - No: the synth itself is silent. In Cardinal, check the patch reaches Host Audio and listens to Host MIDI (see "Cardinal: play notes from your keyboard"), or use File > New (factory template).
   - Yes: the synth works; keep going.
2. Is the right audio device chosen? Audio setup (top right).
3. Are your headphones or speakers on the outputs the app uses (usually outputs 1 and 2)?
4. In a jam: is your mic muted (Mute my mic)? Does the friend's dot light up yellow when they play?
5. Loops only play while the tempo is running, and only at the tempo they were recorded at.)" },

    { "Help", "Advanced: the full mixer", "advanced mixer sonobus settings levels effects recording latency per person",
R"(The ADVANCED tab shows the full SonoBus mixer that Sonicgunk 2033 is built on:

- A level and pan for each person, and for each of their inputs.
- Effects on your inputs (EQ, compressor, gate, reverb).
- Recording the jam, each person to their own track.
- Latency tools and network quality settings.

Everything you set there carries over when you go back to the other tabs.)" },
    };

    static const Array<HelpArticle> articles (list, (int) std::size (list));
    return articles;
}
