// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "Arrangement.h"

// One song in the setlist: its sections, chords, title and key (all in the
// arrangement), plus the tempo it's played at.
struct Song
{
    Arrangement arrangement;   // playing/startBar/revision are not used here
    double bpm = 100.0;
    int beatsPerBar = 4;

    String getTitle() const   { return arrangement.title.isNotEmpty() ? arrangement.title : String ("Untitled"); }

    var toVar() const;
    static Song fromVar (const var&);
    static Song makeNew (const String& title, double bpm, int beatsPerBar);
};

// The jam's setlist. Shared with everyone like the arrangement (highest revision
// wins), and saved on your computer whenever you change it.
struct Setlist
{
    Array<Song> songs;
    int current = -1;        // the song everyone is on (-1: none)
    int revision = 0;
    String editor;

    var toVar() const;
    static Setlist fromVar (const var&);

    static File getFile();
    static Setlist loadOrDefault();
    bool save() const;

    static Setlist makeDefault();
};

namespace Chords
{
    // Moves a chord ("F#m7/C#") or key ("Bb") by semitones. useFlats picks Bb over A#.
    String transpose (const String& chord, int semitones, bool useFlats);

    // Whether a key ("F", "Dm", "Eb") is usually written with flats.
    bool keyUsesFlats (const String& key);

    // "C G Am F" or "C | G | Am F | F" -> one entry per bar. In the first form
    // each word is a bar; with bar lines, a bar can hold several chords.
    // "%" or "/" means "same as the bar before".
    StringArray parseBars (const String& text);
    String formatBars (const StringArray& bars);
}
