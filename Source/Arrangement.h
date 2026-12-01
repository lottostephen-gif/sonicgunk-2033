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
        StringArray chords;    // the chord chart, one entry per bar ("" = same as before);
                               // may be shorter than bars

        String getChord (int bar) const   { return isPositiveAndBelow (bar, chords.size()) ? chords[bar] : String(); }

        bool operator== (const Section& o) const { return name == o.name && bars == o.bars && playing == o.playing && chords == o.chords; }
    };

    Array<Section> sections;
    String title;             // the song's name, when it comes from the setlist
    String key;               // e.g. "C", "F#m"
    String songId;            // which setlist song this is ("" if none)
    bool   playing = false;
    bool   repeat = true;
    int64  startBar = 0;      // jam bar (counted from the tempo's beat 0) where the song started
    int    revision = 0;      // highest wins, like the tempo
    String editor;            // who changed it last

    int getTotalBars() const;

    bool sameContent (const Arrangement& o) const
    {
        return sections == o.sections && playing == o.playing && repeat == o.repeat && startBar == o.startBar
            && title == o.title && key == o.key && songId == o.songId;
    }

    // a copy to keep in the setlist: the song itself, not where it's playing
    Arrangement asStored() const
    {
        auto c = *this;
        c.playing = false; c.startBar = 0; c.revision = 0; c.editor = {};
        return c;
    }

    var toVar() const;
    static Arrangement fromVar (const var&);

    // Which section a jam bar falls in while playing (-1 if before the start or
    // past the end without repeat), and the bar within that section.
    int sectionForBar (int64 jamBar, int& barInSection) const;

    static String trackId (const String& player, int track)   { return player + "#" + String (track + 1); }

    String toJson() const;
    static bool fromJson (const String& json, Arrangement& out);

    static Arrangement makeDefault();
};
