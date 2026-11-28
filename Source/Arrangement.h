// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>

// A song arrangement shared by the whole jam: a row of sections (Intro, Verse...),
// each some number of bars long, and for each section which players' loop tracks
// play. Every player's app plays its own loops from it, on the shared bar grid.
//
// Loop tracks are named "<player name>#<track number 1-4>".
struct Arrangement
{
    struct Section
    {
        String name;
        int bars = 4;
        StringArray playing;   // loop tracks that play in this section

        bool operator== (const Section& o) const { return name == o.name && bars == o.bars && playing == o.playing; }
    };

    Array<Section> sections;
    bool   playing = false;
    bool   repeat = true;
    int64  startBar = 0;      // jam bar (counted from the tempo's beat 0) where the song started
    int    revision = 0;      // highest wins, like the tempo
    String editor;            // who changed it last

    int getTotalBars() const;

    // Which section a jam bar falls in while playing (-1 if before the start or
    // past the end without repeat), and the bar within that section.
    int sectionForBar (int64 jamBar, int& barInSection) const;

    static String trackId (const String& player, int track)   { return player + "#" + String (track + 1); }

    String toJson() const;
    static bool fromJson (const String& json, Arrangement& out);

    static Arrangement makeDefault();
};
