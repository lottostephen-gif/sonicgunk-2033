// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "Arrangement.h"

int Arrangement::getTotalBars() const
{
    int total = 0;
    for (auto& s : sections)
        total += jmax (1, s.bars);
    return total;
}

int Arrangement::sectionForBar (int64 jamBar, int& barInSection) const
{
    barInSection = 0;
    const int total = getTotalBars();
    if (! playing || total <= 0 || jamBar < startBar)
        return -1;

    int64 rel = jamBar - startBar;
    if (rel >= total)
    {
        if (! repeat)
            return -1;
        rel %= total;
    }

    for (int i = 0; i < sections.size(); ++i)
    {
        const int b = jmax (1, sections.getReference (i).bars);
        if (rel < b)
        {
            barInSection = (int) rel;
            return i;
        }
        rel -= b;
    }
    return -1;
}

String Arrangement::toJson() const
{
    return JSON::toString (toVar(), true);
}

var Arrangement::toVar() const
{
    auto root = std::make_unique<DynamicObject>();
    root->setProperty ("title", title);
    root->setProperty ("key", key);
    root->setProperty ("songId", songId);
    root->setProperty ("playing", playing);
    root->setProperty ("repeat", repeat);
    root->setProperty ("startBar", (int64) startBar);
    root->setProperty ("revision", revision);
    root->setProperty ("editor", editor);

    Array<var> secs;
    for (auto& s : sections)
    {
        auto o = std::make_unique<DynamicObject>();
        o->setProperty ("name", s.name);
        o->setProperty ("bars", s.bars);
        Array<var> tracks;
        for (auto& t : s.playing)
            tracks.add (t);
        o->setProperty ("playing", tracks);
        // trailing empty bars are left out
        StringArray ch (s.chords);
        while (! ch.isEmpty() && ch[ch.size() - 1].isEmpty())
            ch.remove (ch.size() - 1);
        if (! ch.isEmpty())
        {
            Array<var> cv;
            for (auto& c : ch)
                cv.add (c);
            o->setProperty ("chords", cv);
        }
        secs.add (var (o.release()));
    }
    root->setProperty ("sections", secs);

    return var (root.release());
}

bool Arrangement::fromJson (const String& json, Arrangement& out)
{
    var v;
    if (JSON::parse (json, v).failed() || ! v.isObject())
        return false;
    out = fromVar (v);
    return true;
}

Arrangement Arrangement::fromVar (const var& v)
{
    Arrangement a;
    a.title    = v.getProperty ("title", "").toString().substring (0, 60);
    a.key      = v.getProperty ("key", "").toString().substring (0, 8);
    a.songId   = v.getProperty ("songId", "").toString().substring (0, 40);
    a.playing  = (bool) v.getProperty ("playing", false);
    a.repeat   = (bool) v.getProperty ("repeat", true);
    a.startBar = (int64) v.getProperty ("startBar", 0);
    a.revision = (int) v.getProperty ("revision", 0);
    a.editor   = v.getProperty ("editor", "").toString();

    if (auto* secs = v.getProperty ("sections", var()).getArray())
    {
        for (auto& sv : *secs)
        {
            Section s;
            s.name = sv.getProperty ("name", "Part").toString();
            s.bars = jlimit (1, 64, (int) sv.getProperty ("bars", 4));
            if (auto* tracks = sv.getProperty ("playing", var()).getArray())
                for (auto& t : *tracks)
                    s.playing.add (t.toString());
            if (auto* ch = sv.getProperty ("chords", var()).getArray())
                for (int i = 0; i < jmin (ch->size(), s.bars); ++i)
                    s.chords.add (ch->getReference (i).toString().substring (0, 16));
            a.sections.add (s);
        }
    }

    return a;
}

Arrangement Arrangement::makeDefault()
{
    Arrangement a;
    for (auto [name, bars] : { std::pair<const char*, int> { "Intro", 4 }, { "Verse", 8 }, { "Chorus", 8 }, { "Outro", 4 } })
    {
        Section s;
        s.name = name;
        s.bars = bars;
        a.sections.add (s);
    }
    return a;
}
