// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "Setlist.h"

//==============================================================================
var Song::toVar() const
{
    auto o = std::make_unique<DynamicObject>();
    o->setProperty ("arrangement", arrangement.toVar());
    o->setProperty ("bpm", bpm);
    o->setProperty ("beatsPerBar", beatsPerBar);
    return var (o.release());
}

Song Song::fromVar (const var& v)
{
    Song s;
    s.arrangement = Arrangement::fromVar (v.getProperty ("arrangement", var()));
    s.arrangement.playing = false;
    s.arrangement.startBar = 0;
    s.arrangement.revision = 0;
    if (s.arrangement.songId.isEmpty())
        s.arrangement.songId = Uuid().toDashedString();
    if (s.arrangement.sections.isEmpty())
        s.arrangement.sections = Arrangement::makeDefault().sections;
    s.bpm = jlimit (30.0, 300.0, (double) v.getProperty ("bpm", 100.0));
    s.beatsPerBar = jlimit (1, 16, (int) v.getProperty ("beatsPerBar", 4));
    return s;
}

Song Song::makeNew (const String& title, double bpm, int beatsPerBar)
{
    Song s;
    s.arrangement = Arrangement::makeDefault();
    s.arrangement.title = title;
    s.arrangement.key = "C";
    s.arrangement.songId = Uuid().toDashedString();
    s.bpm = bpm;
    s.beatsPerBar = beatsPerBar;
    return s;
}

//==============================================================================
var Setlist::toVar() const
{
    auto o = std::make_unique<DynamicObject>();
    o->setProperty ("current", current);
    Array<var> list;
    for (auto& s : songs)
        list.add (s.toVar());
    o->setProperty ("songs", list);
    return var (o.release());
}

Setlist Setlist::fromVar (const var& v)
{
    Setlist s;
    if (auto* list = v.getProperty ("songs", var()).getArray())
        for (auto& sv : *list)
            if (s.songs.size() < 100)
                s.songs.add (Song::fromVar (sv));
    s.current = (int) v.getProperty ("current", -1);
    if (! isPositiveAndBelow (s.current, s.songs.size()))
        s.current = s.songs.isEmpty() ? -1 : 0;
    return s;
}

File Setlist::getFile()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
               .getChildFile ("Sonicgunk 2033").getChildFile ("setlist.json");
}

Setlist Setlist::loadOrDefault()
{
    auto f = getFile();
    if (f.existsAsFile())
    {
        var v;
        if (JSON::parse (f.loadFileAsString(), v).wasOk() && v.isObject())
        {
            auto s = fromVar (v);
            if (! s.songs.isEmpty())
                return s;
        }
    }
    return makeDefault();
}

bool Setlist::save() const
{
    auto f = getFile();
    f.getParentDirectory().createDirectory();
    return f.replaceWithText (JSON::toString (toVar()));
}

Setlist Setlist::makeDefault()
{
    Setlist s;
    auto song = Song::makeNew ("Example: four chords", 100.0, 4);
    auto& secs = song.arrangement.sections;
    const char* charts[] = { "C G Am F",
                             "C G Am F C G F F",
                             "F G C Am F G C C",
                             "F G C C" };
    for (int i = 0; i < secs.size() && i < 4; ++i)
        secs.getReference (i).chords = Chords::parseBars (charts[i]);
    s.songs.add (song);
    s.current = 0;
    return s;
}

//==============================================================================
namespace Chords
{
    namespace
    {
        const char* sharpNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const char* flatNames[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };

        // reads a note name at the start of text; returns its length (0 if none)
        int readNote (const String& text, int& pitchClass)
        {
            if (text.isEmpty()) return 0;
            static const int letters[] = { 9, 11, 0, 2, 4, 5, 7 };   // A..G
            const auto c = CharacterFunctions::toUpperCase (text[0]);
            if (c < 'A' || c > 'G') return 0;
            pitchClass = letters[c - 'A'];
            int len = 1;
            if (text.length() > 1 && (text[1] == '#' || text[1] == 'b'))
            {
                pitchClass += text[1] == '#' ? 1 : -1;
                len = 2;
            }
            pitchClass = (pitchClass + 12) % 12;
            return len;
        }

        String transposeOne (const String& chord, int semis, bool flats)
        {
            int pc = 0;
            const int len = readNote (chord, pc);
            if (len == 0)
                return chord;   // "N.C.", "%" and so on stay as they are
            String rest = chord.substring (len);
            String bass;
            const int slash = rest.lastIndexOfChar ('/');
            if (slash >= 0)
            {
                int bpc = 0;
                const auto b = rest.substring (slash + 1);
                if (readNote (b, bpc) == b.length() && b.isNotEmpty())
                {
                    bass = "/" + String ((flats ? flatNames : sharpNames)[(bpc + semis % 12 + 12) % 12]);
                    rest = rest.substring (0, slash);
                }
            }
            return String ((flats ? flatNames : sharpNames)[(pc + semis % 12 + 12) % 12]) + rest + bass;
        }
    }

    String transpose (const String& chord, int semitones, bool useFlats)
    {
        // a bar can hold several chords separated by spaces
        StringArray parts;
        parts.addTokens (chord, " ", "");
        for (auto& p : parts)
            p = transposeOne (p, semitones, useFlats);
        return parts.joinIntoString (" ");
    }

    bool keyUsesFlats (const String& key)
    {
        int pc = 0;
        const int len = readNote (key, pc);
        if (len == 0) return false;
        if (len == 2) return key[1] == 'b';
        const bool minor = key.substring (len).startsWithChar ('m');
        // F major, and D G C F minor, are written with flats
        return minor ? (pc == 2 || pc == 7 || pc == 0 || pc == 5) : pc == 5;
    }

    StringArray parseBars (const String& text)
    {
        StringArray bars;
        const auto t = text.trim();
        if (t.containsChar ('|'))
        {
            StringArray cells;
            cells.addTokens (t, "|", "");
            for (auto c : cells)
            {
                c = c.trim();
                if (c.isEmpty() && bars.isEmpty()) continue;   // a leading bar line
                bars.add (c);
            }
            while (! bars.isEmpty() && bars[bars.size() - 1].isEmpty())
                bars.remove (bars.size() - 1);   // a trailing bar line
        }
        else
        {
            bars.addTokens (t, " \t\n", "");
            bars.removeEmptyStrings();
        }
        for (auto& b : bars)
        {
            b = b.substring (0, 16).trim();
            if (b == "%" || b == "/" || b == "-")
                b = {};
        }
        return bars;
    }

    String formatBars (const StringArray& bars)
    {
        bool multi = false;
        for (auto& b : bars)
            multi |= b.containsChar (' ');
        StringArray out;
        for (auto& b : bars)
            out.add (b.isEmpty() ? String ("%") : b);
        return multi ? "| " + out.joinIntoString (" | ") + " |" : out.joinIntoString (" ");
    }
}
