// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "SongsPanel.h"
#include "SonicgunkLookAndFeel.h"

namespace SC = Sonicgunk::Colours;
using Rect = ::juce::Rectangle<int>;

namespace
{
    constexpr int sectionHeaderH = 38;
    constexpr int cellH = 70;
    constexpr int cellGap = 6;
    constexpr int sectionGap = 18;
    constexpr int songRowH = 54;

    void styleButton (TextButton& b, Colour bg, Colour text)
    {
        b.setColour (TextButton::buttonColourId, bg);
        b.setColour (TextButton::buttonOnColourId, bg);
        b.setColour (TextButton::textColourOffId, text);
        b.setColour (TextButton::textColourOnId, text);
    }

    String songInfo (const Song& s)
    {
        String t;
        if (s.arrangement.key.isNotEmpty())
            t << TRANS ("Key of ") << s.arrangement.key << "  |  ";
        t << String (s.bpm, s.bpm == std::floor (s.bpm) ? 0 : 1) << " BPM  |  " << s.beatsPerBar << "/4";
        return t;
    }
}

//==============================================================================
class SongsPanelImpl : public Component, private Timer, private ListBoxModel
{
public:
    explicit SongsPanelImpl (SonobusAudioProcessor& p) : processor (p)
    {
        setLookAndFeel (&lnf);
        setOpaque (true);

        setlistTitle.setText (TRANS ("SETLIST"), dontSendNotification);
        setlistTitle.setFont (Sonicgunk::headingFont (30.0f));
        setlistTitle.setColour (Label::textColourId, SC::yellow);
        addAndMakeVisible (setlistTitle);

        setlistHint.setFont (Sonicgunk::uiFont (14.0f));
        setlistHint.setColour (Label::textColourId, SC::muted);
        setlistHint.setJustificationType (Justification::topLeft);
        addAndMakeVisible (setlistHint);

        songList.setRowHeight (songRowH);
        songList.setColour (ListBox::backgroundColourId, SC::panel);
        songList.setColour (ListBox::outlineColourId, SC::rule);
        songList.setOutlineThickness (1);
        addAndMakeVisible (songList);

        auto setupSmall = [this] (TextButton& b, std::function<void()> f)
        {
            styleButton (b, SC::panelHi, SC::cyan);
            b.onClick = std::move (f);
            addAndMakeVisible (b);
        };
        setupSmall (newButton, [this] { newSong(); });
        setupSmall (detailsButton, [this] { editDetails(); });
        setupSmall (upButton, [this] { moveSong (-1); });
        setupSmall (downButton, [this] { moveSong (1); });
        setupSmall (deleteButton, [this] { deleteSong(); });
        deleteButton.setColour (TextButton::textColourOffId, SC::red);

        styleButton (nextButton, SC::cyan, SC::onCyan);
        nextButton.onClick = [this] {
            const auto s = processor.getSetlist();
            if (s.current + 1 < s.songs.size())
                processor.selectSong (s.current + 1);
        };
        addAndMakeVisible (nextButton);

        songTitle.setFont (Sonicgunk::headingFont (42.0f));
        songTitle.setColour (Label::textColourId, SC::ink);
        songTitle.setMinimumHorizontalScale (0.6f);
        addAndMakeVisible (songTitle);

        songInfoLabel.setFont (Sonicgunk::uiFont (16.0f));
        songInfoLabel.setColour (Label::textColourId, SC::cyan);
        addAndMakeVisible (songInfoLabel);

        styleButton (transposeDown, SC::panelHi, SC::ink);
        styleButton (transposeUp, SC::panelHi, SC::ink);
        transposeDown.setTooltip (TRANS ("Move every chord down a half step"));
        transposeUp.setTooltip (TRANS ("Move every chord up a half step"));
        transposeDown.onClick = [this] { transpose (-1); };
        transposeUp.onClick = [this] { transpose (1); };
        addAndMakeVisible (transposeDown);
        addAndMakeVisible (transposeUp);

        playButton.onClick = [this] { togglePlay(); };
        addAndMakeVisible (playButton);

        positionLabel.setFont (Sonicgunk::headingFont (26.0f));
        positionLabel.setColour (Label::textColourId, SC::ink);
        addAndMakeVisible (positionLabel);

        chartHint.setText (TRANS ("Click a bar to type its chord (Tab goes to the next bar). Click a section name to type a whole section, like \"C G Am F\". Change sections in the Studio."),
                           dontSendNotification);
        chartHint.setFont (Sonicgunk::uiFont (13.0f));
        chartHint.setColour (Label::textColourId, SC::muted);
        chartHint.setMinimumHorizontalScale (0.7f);
        addAndMakeVisible (chartHint);

        chartViewport.setViewedComponent (&chart, false);
        chartViewport.setScrollBarsShown (true, false);
        chartViewport.setScrollBarThickness (10);
        addAndMakeVisible (chartViewport);

        cellEditor.setFont (Sonicgunk::headingFont (30.0f));
        cellEditor.setJustification (Justification::centred);
        cellEditor.setColour (TextEditor::backgroundColourId, Colour (0xff0b0907));
        cellEditor.setColour (TextEditor::focusedOutlineColourId, SC::yellow);
        cellEditor.setInputRestrictions (16);
        cellEditor.onReturnKey = [this] { finishEditing (true, 0); };
        cellEditor.onEscapeKey = [this] { finishEditing (false, 0); };
        cellEditor.onFocusLost = [this] { finishEditing (true, 0); };
        cellEditor.addKeyListener (&tabListener);
        chart.addChildComponent (cellEditor);

        refreshFromProcessor (true);
        startTimerHz (20);
    }

    ~SongsPanelImpl() override
    {
        cellEditor.removeKeyListener (&tabListener);
        setLookAndFeel (nullptr);
    }

    void paint (Graphics& g) override
    {
        Sonicgunk::fillBackground (g, getLocalBounds());
        Sonicgunk::drawPanel (g, headerArea.toFloat(), SC::yellow, 14.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (18, 14);

        auto left = r.removeFromLeft (jlimit (260, 360, r.getWidth() / 4));
        r.removeFromLeft (18);

        setlistTitle.setBounds (left.removeFromTop (38));
        setlistHint.setBounds (left.removeFromTop (38));
        left.removeFromTop (4);
        nextButton.setBounds (left.removeFromBottom (44));
        left.removeFromBottom (8);
        auto row2 = left.removeFromBottom (34);
        left.removeFromBottom (6);
        auto row1 = left.removeFromBottom (34);
        left.removeFromBottom (8);
        newButton.setBounds (row1.removeFromLeft (row1.getWidth() / 2 - 3));
        row1.removeFromLeft (6);
        detailsButton.setBounds (row1);
        const int third = (row2.getWidth() - 12) / 3;
        upButton.setBounds (row2.removeFromLeft (third));
        row2.removeFromLeft (6);
        downButton.setBounds (row2.removeFromLeft (third));
        row2.removeFromLeft (6);
        deleteButton.setBounds (row2);
        songList.setBounds (left);

        headerArea = r.removeFromTop (112);
        auto h = headerArea.reduced (18, 10);
        auto top = h.removeFromTop (50);
        playButton.setBounds (top.removeFromRight (150).reduced (0, 4));
        top.removeFromRight (14);
        transposeUp.setBounds (top.removeFromRight (64).reduced (0, 6));
        top.removeFromRight (6);
        transposeDown.setBounds (top.removeFromRight (64).reduced (0, 6));
        top.removeFromRight (14);
        songTitle.setBounds (top);
        auto bottom = h;
        positionLabel.setBounds (bottom.removeFromRight (jmin (460, bottom.getWidth() / 2)));
        songInfoLabel.setBounds (bottom);

        r.removeFromTop (8);
        chartHint.setBounds (r.removeFromTop (20));
        r.removeFromTop (6);
        chartViewport.setBounds (r);
        layoutChart();
    }

private:
    //== the chord chart
    struct CellPos { int section = -1, bar = -1; };

    class Chart : public Component
    {
    public:
        explicit Chart (SongsPanelImpl& o) : owner (o) {}

        void paint (Graphics& g) override   { owner.paintChart (g); }
        void mouseDown (const MouseEvent& e) override   { owner.chartClicked (e.getPosition()); }
        void mouseMove (const MouseEvent& e) override
        {
            const auto hit = owner.cellAt (e.getPosition());
            const int sec = owner.sectionHeaderAt (e.getPosition());
            setMouseCursor (hit.section >= 0 || sec >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
            if (hit.section != hover.section || hit.bar != hover.bar)
            {
                hover = hit;
                repaint();
            }
        }
        void mouseExit (const MouseEvent&) override   { hover = {}; repaint(); }

        CellPos hover;

    private:
        SongsPanelImpl& owner;
    };

    struct TabListener : public KeyListener
    {
        explicit TabListener (SongsPanelImpl& o) : owner (o) {}
        bool keyPressed (const KeyPress& k, Component*) override
        {
            if (k.getKeyCode() == KeyPress::tabKey)
            {
                owner.finishEditing (true, k.getModifiers().isShiftDown() ? -1 : 1);
                return true;
            }
            return false;
        }
        SongsPanelImpl& owner;
    };

    int barsPerLine() const
    {
        const int w = chartViewport.getMaximumVisibleWidth() - 24;
        return w >= 8 * 120 ? 8 : (w >= 4 * 110 ? 4 : 2);
    }

    void layoutChart()
    {
        sectionTops.clearQuick();
        const int perLine = barsPerLine();
        int y = 8;
        for (auto& s : arr.sections)
        {
            sectionTops.add (y);
            const int lines = (jmax (1, s.bars) + perLine - 1) / perLine;
            y += sectionHeaderH + lines * (cellH + cellGap) + sectionGap;
        }
        chart.setSize (jmax (200, chartViewport.getMaximumVisibleWidth()), y + 10);
        if (editing.section >= 0)
            cellEditor.setBounds (cellBounds (editing.section, editing.bar).reduced (4));
        chart.repaint();
    }

    Rect cellBounds (int section, int bar) const
    {
        const int perLine = barsPerLine();
        const int w = (chart.getWidth() - 24 - (perLine - 1) * cellGap) / perLine;
        const int y = sectionTops[section] + sectionHeaderH + (bar / perLine) * (cellH + cellGap);
        return { 12 + (bar % perLine) * (w + cellGap), y, w, cellH };
    }

    Rect sectionHeaderBounds (int section) const
    {
        return { 12, sectionTops[section], chart.getWidth() - 24, sectionHeaderH - 6 };
    }

    CellPos cellAt (Point<int> p) const
    {
        for (int s = 0; s < arr.sections.size() && s < sectionTops.size(); ++s)
            for (int b = 0; b < jmax (1, arr.sections.getReference (s).bars); ++b)
                if (cellBounds (s, b).contains (p))
                    return { s, b };
        return {};
    }

    int sectionHeaderAt (Point<int> p) const
    {
        for (int s = 0; s < arr.sections.size() && s < sectionTops.size(); ++s)
            if (sectionHeaderBounds (s).withWidth (260).contains (p))
                return s;
        return -1;
    }

    // the chord to show in a bar: its own, or "%" when it carries on from before
    String chordShown (int section, int bar, bool& isRepeat) const
    {
        isRepeat = false;
        const auto c = arr.sections.getReference (section).getChord (bar);
        if (c.isNotEmpty())
            return c;
        // anything earlier in the song?
        for (int s = section; s >= 0; --s)
        {
            const auto& sec = arr.sections.getReference (s);
            for (int b = (s == section ? bar - 1 : sec.bars - 1); b >= 0; --b)
                if (sec.getChord (b).isNotEmpty())
                {
                    isRepeat = true;
                    return "%";
                }
        }
        return {};
    }

    void paintChart (Graphics& g)
    {
        Sonicgunk::fillBackground (g, getLocalBounds());

        if (arr.sections.isEmpty())
        {
            g.setColour (SC::muted);
            g.setFont (Sonicgunk::uiFont (16.0f));
            g.drawText (TRANS ("No song yet. Press New song on the left."), chart.getLocalBounds(), Justification::centred);
            return;
        }

        for (int s = 0; s < arr.sections.size() && s < sectionTops.size(); ++s)
        {
            const auto& sec = arr.sections.getReference (s);
            const bool currentSection = s == playSection;

            auto hb = sectionHeaderBounds (s);
            g.setColour (currentSection ? SC::yellow : SC::ink);
            g.setFont (Sonicgunk::headingFont (24.0f));
            const auto name = sec.name.toUpperCase();
            g.drawText (name, hb, Justification::centredLeft);
            const int nameW = (int) std::ceil (Sonicgunk::headingFont (24.0f).getStringWidthFloat (name));
            g.setColour (SC::muted);
            g.setFont (Sonicgunk::uiFont (14.0f));
            g.drawText (String (sec.bars) + (sec.bars == 1 ? TRANS (" bar") : TRANS (" bars")) + "   " + TRANS ("type chords..."),
                        hb.withTrimmedLeft (nameW + 14), Justification::centredLeft);

            for (int b = 0; b < jmax (1, sec.bars); ++b)
            {
                auto cb = cellBounds (s, b).toFloat();
                const bool now = currentSection && b == playBar;
                const bool hover = chart.hover.section == s && chart.hover.bar == b;

                g.setColour (now ? SC::yellow : (hover ? SC::panelHi.brighter (0.15f) : SC::panel));
                g.fillPath (Sonicgunk::clippedRect (cb, 10.0f));
                g.setColour (now ? SC::yellow : SC::rule);
                g.strokePath (Sonicgunk::clippedRect (cb.reduced (0.5f), 10.0f), PathStrokeType (1.0f));

                // bar number
                g.setColour (now ? SC::onYellow.withAlpha (0.6f) : SC::muted.withAlpha (0.7f));
                g.setFont (Sonicgunk::uiFont (11.0f));
                g.drawText (String (b + 1), cb.reduced (8, 5).toNearestInt(), Justification::topLeft);

                bool repeat = false;
                const auto text = chordShown (s, b, repeat);
                if (text.isNotEmpty() && ! (editing.section == s && editing.bar == b))
                {
                    g.setColour (now ? SC::onYellow : (repeat ? SC::muted.withAlpha (0.6f) : SC::ink));
                    const float size = text.length() > 8 ? 22.0f : (text.length() > 5 ? 28.0f : 36.0f);
                    g.setFont (Sonicgunk::headingFont (repeat ? 26.0f : size));
                    g.drawFittedText (text, cb.reduced (10, 6).toNearestInt(), Justification::centred, 1, 0.6f);
                }
            }
        }
    }

    void chartClicked (Point<int> p)
    {
        const auto hit = cellAt (p);
        if (hit.section >= 0)
        {
            startEditing (hit.section, hit.bar);
            return;
        }
        const int sec = sectionHeaderAt (p);
        if (sec >= 0)
            showSectionMenu (sec);
    }

    void startEditing (int section, int bar)
    {
        if (! isPositiveAndBelow (section, arr.sections.size()))
            return;
        editing = { section, bar };
        cellEditor.setText (arr.sections.getReference (section).getChord (bar), false);
        cellEditor.setBounds (cellBounds (section, bar).reduced (4));
        cellEditor.setVisible (true);
        cellEditor.grabKeyboardFocus();
        cellEditor.selectAll();
        chartViewport.setViewPosition (chartViewport.getViewPositionX(),
                                       jlimit (0, jmax (0, chart.getHeight() - chartViewport.getHeight()),
                                               jmin (chartViewport.getViewPositionY(), cellBounds (section, bar).getY() - 50)));
        auto cb = cellBounds (section, bar);
        if (cb.getBottom() > chartViewport.getViewPositionY() + chartViewport.getMaximumVisibleHeight())
            chartViewport.setViewPosition (0, cb.getBottom() - chartViewport.getMaximumVisibleHeight() + 20);
        chart.repaint();
    }

    void finishEditing (bool keep, int move)
    {
        if (editing.section < 0 || inFinish)
            return;
        inFinish = true;
        const auto pos = editing;
        editing = {};
        cellEditor.setVisible (false);

        if (keep && isPositiveAndBelow (pos.section, arr.sections.size()))
        {
            auto text = cellEditor.getText().trim();
            if (text == "%" || text == "/" || text == "-")
                text = {};
            auto a = arr;
            auto& ch = a.sections.getReference (pos.section).chords;
            if (ch[pos.bar] != text)
            {
                while (ch.size() <= pos.bar)
                    ch.add ({});
                ch.set (pos.bar, text);
                commit (a);
            }
        }
        inFinish = false;

        if (move != 0)
        {
            int s = pos.section, b = pos.bar + move;
            if (b >= arr.sections.getReference (s).bars) { ++s; b = 0; }
            if (b < 0 && s > 0) { --s; b = arr.sections.getReference (s).bars - 1; }
            if (isPositiveAndBelow (s, arr.sections.size()) && b >= 0)
                startEditing (s, b);
        }
        chart.repaint();
    }

    void showSectionMenu (int index)
    {
        PopupMenu m;
        m.setLookAndFeel (&lnf);
        const auto& sec = arr.sections.getReference (index);
        m.addSectionHeader (sec.name);
        m.addItem (1, TRANS ("Type the chords for this section..."));
        PopupMenu copyFrom;
        for (int i = 0; i < arr.sections.size(); ++i)
            if (i != index && ! arr.sections.getReference (i).chords.isEmpty())
                copyFrom.addItem (100 + i, arr.sections.getReference (i).name);
        m.addSubMenu (TRANS ("Copy chords from"), copyFrom, copyFrom.getNumItems() > 0);
        m.addItem (2, TRANS ("Clear chords"), ! sec.chords.isEmpty());

        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (chart.localAreaToGlobal (sectionHeaderBounds (index).withWidth (260))),
                         [safe = Component::SafePointer<SongsPanelImpl> (this), index] (int r)
                         {
                             if (safe == nullptr || r == 0 || index >= safe->arr.sections.size()) return;
                             if (r == 1) { safe->typeSection (index); return; }
                             auto a = safe->arr;
                             auto& s = a.sections.getReference (index);
                             if (r == 2)
                                 s.chords.clear();
                             else if (r >= 100 && r - 100 < a.sections.size())
                             {
                                 s.chords = a.sections.getReference (r - 100).chords;
                                 while (s.chords.size() > s.bars)
                                     s.chords.remove (s.chords.size() - 1);
                             }
                             safe->commit (a);
                         });
    }

    void typeSection (int index)
    {
        const auto& sec = arr.sections.getReference (index);
        auto* w = new AlertWindow (TRANS ("Chords for ") + sec.name,
                                   TRANS ("One chord per bar, like:  C G Am F\nFor two chords in a bar, use bar lines:  C | G | Am F | F\n% means the same as the bar before. This section is ")
                                       + String (sec.bars) + TRANS (" bars long."),
                                   MessageBoxIconType::NoIcon);
        w->setLookAndFeel (&lnf);
        w->addTextEditor ("chords", Chords::formatBars (sec.chords));
        w->addButton (TRANS ("OK"), 1, KeyPress (KeyPress::returnKey));
        w->addButton (TRANS ("Cancel"), 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([safe = Component::SafePointer<SongsPanelImpl> (this), w, index] (int r)
        {
            if (safe == nullptr || r != 1 || index >= safe->arr.sections.size()) return;
            auto a = safe->arr;
            auto& s = a.sections.getReference (index);
            s.chords = Chords::parseBars (w->getTextEditorContents ("chords"));
            while (s.chords.size() > s.bars)
                s.chords.remove (s.chords.size() - 1);
            safe->commit (a);
        }), true);
    }

    void transpose (int semis)
    {
        if (arr.sections.isEmpty()) return;
        auto a = arr;
        const bool flats = a.key.isNotEmpty() ? Chords::keyUsesFlats (Chords::transpose (a.key, semis, true))
                                              : false;
        if (a.key.isNotEmpty())
            a.key = Chords::transpose (a.key, semis, flats);
        for (auto& s : a.sections)
            for (auto& c : s.chords)
                c = Chords::transpose (c, semis, flats);
        commit (a);
    }

    void commit (const Arrangement& a)
    {
        processor.setArrangement (a);
        arr = processor.getArrangement();
        shownArrRevision = arr.revision;
        layoutChart();
        songList.repaint();
        updateHeader();
    }

    //== the setlist
    int getNumRows() override   { return setlist.songs.size(); }

    void paintListBoxItem (int row, Graphics& g, int width, int height, bool) override
    {
        if (! isPositiveAndBelow (row, setlist.songs.size()))
            return;
        auto song = setlist.songs[row];
        const bool current = row == setlist.current;
        if (current)
        {
            song.arrangement = arr.songId == song.arrangement.songId ? arr : song.arrangement;   // live title and key
            const auto t = processor.getJamClock().getSettings();
            if (t.revision > 0) { song.bpm = t.bpm; song.beatsPerBar = t.beatsPerBar; }
            g.setColour (SC::panelHi);
            g.fillRect (0, 2, width, height - 4);
            g.setColour (SC::yellow);
            g.fillRect (0, 2, 4, height - 4);
        }

        g.setColour (current ? SC::yellow : SC::muted);
        g.setFont (Sonicgunk::headingFont (22.0f));
        g.drawText (String (row + 1), 12, 0, 30, height, Justification::centredLeft);

        g.setColour (current ? SC::yellow : SC::ink);
        g.setFont (Sonicgunk::uiFont (17.0f, current));
        g.drawText (song.getTitle(), 44, 6, width - 52, height / 2 - 4, Justification::bottomLeft, true);
        g.setColour (current ? SC::cyan : SC::muted);
        g.setFont (Sonicgunk::uiFont (13.0f));
        g.drawText (songInfo (song), 44, height / 2 + 1, width - 52, height / 2 - 6, Justification::topLeft, true);
    }

    void listBoxItemClicked (int row, const MouseEvent&) override
    {
        if (isPositiveAndBelow (row, setlist.songs.size()) && row != setlist.current)
            processor.selectSong (row);
        refreshFromProcessor (true);
    }

    void newSong()
    {
        auto s = processor.getSetlist();
        const auto t = processor.getJamClock().getSettings();
        s.songs.add (Song::makeNew (TRANS ("New song ") + String (s.songs.size() + 1),
                                    t.bpm > 0 ? t.bpm : 100.0, t.beatsPerBar > 0 ? t.beatsPerBar : 4));
        processor.setSetlist (s);
        processor.selectSong (s.songs.size() - 1);
        refreshFromProcessor (true);
        editDetails();
    }

    void editDetails()
    {
        const auto s = processor.getSetlist();
        if (! isPositiveAndBelow (s.current, s.songs.size()))
            return;
        const auto t = processor.getJamClock().getSettings();
        const auto bpm = t.revision > 0 ? t.bpm : s.songs[s.current].bpm;
        const auto bpb = t.revision > 0 ? t.beatsPerBar : s.songs[s.current].beatsPerBar;

        auto* w = new AlertWindow (TRANS ("Song details"), {}, MessageBoxIconType::NoIcon);
        w->setLookAndFeel (&lnf);
        w->addTextEditor ("title", arr.title, TRANS ("Title"));
        w->addTextEditor ("key", arr.key, TRANS ("Key (like C, Am, F#, Bb)"));
        w->addTextEditor ("bpm", String (bpm, bpm == std::floor (bpm) ? 0 : 1), TRANS ("Tempo (BPM)"));
        w->addTextEditor ("bpb", String (bpb), TRANS ("Beats per bar"));
        w->addButton (TRANS ("OK"), 1, KeyPress (KeyPress::returnKey));
        w->addButton (TRANS ("Cancel"), 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([safe = Component::SafePointer<SongsPanelImpl> (this), w, bpm, bpb] (int r)
        {
            if (safe == nullptr || r != 1) return;
            auto a = safe->arr;
            a.title = w->getTextEditorContents ("title").trim().substring (0, 60);
            a.key = w->getTextEditorContents ("key").trim().removeCharacters (" ").substring (0, 8);
            safe->commit (a);

            const double newBpm = jlimit (30.0, 300.0, w->getTextEditorContents ("bpm").getDoubleValue());
            const int newBpb = jlimit (1, 16, w->getTextEditorContents ("bpb").getIntValue());
            auto& proc = safe->processor;
            if ((std::abs (newBpm - bpm) > 0.001 && newBpm > 0) || newBpb != bpb)
            {
                const auto t = proc.getJamClock().getSettings();
                proc.setJamTempo (newBpm > 0 ? newBpm : bpm, newBpb, t.running);
            }
            auto s = proc.getSetlist();
            if (isPositiveAndBelow (s.current, s.songs.size()))
            {
                auto& song = s.songs.getReference (s.current);
                song.arrangement = proc.getArrangement().asStored();
                song.bpm = newBpm > 0 ? newBpm : bpm;
                song.beatsPerBar = newBpb;
                proc.setSetlist (s);
            }
            safe->refreshFromProcessor (true);
        }), true);
    }

    void moveSong (int delta)
    {
        auto s = processor.getSetlist();
        const int to = s.current + delta;
        if (! isPositiveAndBelow (s.current, s.songs.size()) || ! isPositiveAndBelow (to, s.songs.size()))
            return;
        s.songs.swap (s.current, to);
        s.current = to;
        processor.setSetlist (s);
        refreshFromProcessor (true);
    }

    void deleteSong()
    {
        const auto s = processor.getSetlist();
        if (! isPositiveAndBelow (s.current, s.songs.size()))
            return;
        AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, TRANS ("Delete song"),
                                      TRANS ("Delete \"") + arr.title + TRANS ("\" from the setlist? Its chords and sections go too."),
                                      TRANS ("Delete"), TRANS ("Cancel"), this,
                                      ModalCallbackFunction::create ([safe = Component::SafePointer<SongsPanelImpl> (this)] (int r)
        {
            if (safe == nullptr || r != 1) return;
            auto& proc = safe->processor;
            auto s = proc.getSetlist();
            if (! isPositiveAndBelow (s.current, s.songs.size())) return;
            s.songs.remove (s.current);
            const int next = jmin (s.current, s.songs.size() - 1);
            s.current = -1;          // nothing to keep from the song we're deleting
            proc.setSetlist (s);
            if (next >= 0)
                proc.selectSong (next);
            safe->refreshFromProcessor (true);
        }));
    }

    //== transport
    void togglePlay()
    {
        auto a = processor.getArrangement();
        if (a.sections.isEmpty())
            return;
        if (a.playing)
        {
            a.playing = false;   // loops stop on the next bar line
            commit (a);
            return;
        }

        auto& clock = processor.getJamClock();
        auto tempo = clock.getSettings();
        if (! tempo.running)
        {
            const auto s = processor.getSetlist();
            double bpm = tempo.bpm > 0 ? tempo.bpm : 100.0;
            int bpb = tempo.beatsPerBar > 0 ? tempo.beatsPerBar : 4;
            if (tempo.revision == 0 && isPositiveAndBelow (s.current, s.songs.size()))
            {
                bpm = s.songs[s.current].bpm;
                bpb = s.songs[s.current].beatsPerBar;
            }
            processor.setJamTempo (bpm, bpb, true);   // the song starts on bar 1 after the count-in
            a.startBar = 0;
        }
        else
        {
            const double beat = clock.getDisplayBeat();
            a.startBar = beat < 0.0 ? 0 : (int64) std::floor (beat / jmax (1, tempo.beatsPerBar)) + 1;   // next bar
        }
        a.playing = true;
        commit (a);
    }

    //== keeping up with the jam
    void refreshFromProcessor (bool force)
    {
        const auto latest = processor.getArrangement();
        bool arrChanged = force || latest.revision != shownArrRevision || ! latest.sameContent (lastSeen);
        if (arrChanged)
        {
            lastSeen = latest;
            arr = latest;
            if (arr.sections.isEmpty() && arr.revision == 0)
                arr = Arrangement::makeDefault();
            shownArrRevision = latest.revision;
            if (editing.section >= arr.sections.size() || (editing.section >= 0 && editing.bar >= arr.sections.getReference (editing.section).bars))
                finishEditing (false, 0);
            layoutChart();
        }

        const auto sl = processor.getSetlist();
        if (force || sl.revision != setlist.revision || sl.editor != setlist.editor || sl.songs.size() != setlist.songs.size()
            || sl.current != setlist.current || arrChanged)
        {
            setlist = sl;
            songList.updateContent();
            songList.repaint();
        }

        const bool haveSong = isPositiveAndBelow (setlist.current, setlist.songs.size());
        detailsButton.setEnabled (haveSong);
        deleteButton.setEnabled (haveSong);
        upButton.setEnabled (haveSong && setlist.current > 0);
        downButton.setEnabled (haveSong && setlist.current < setlist.songs.size() - 1);
        nextButton.setEnabled (haveSong && setlist.current < setlist.songs.size() - 1);
        if (haveSong && setlist.current + 1 < setlist.songs.size())
            nextButton.setButtonText (TRANS ("Next song: ") + setlist.songs[setlist.current + 1].getTitle());
        else
            nextButton.setButtonText (TRANS ("Last song"));

        String hint = TRANS ("Click a song to switch the whole jam to it.");
        if (setlist.revision > 0 && setlist.editor != processor.getCurrentUsername())
            hint << "\n" << TRANS ("Setlist from ") << setlist.editor;
        else if (setlist.revision == 0 && processor.getNumberRemotePeers() > 0)
            hint << "\n" << TRANS ("Only you see this list until you pick a song.");
        setlistHint.setText (hint, dontSendNotification);

        updateHeader();
    }

    void updateHeader()
    {
        songTitle.setText (arr.title.isNotEmpty() ? arr.title : TRANS ("Untitled song"), dontSendNotification);

        const auto t = processor.getJamClock().getSettings();
        Song shown;
        shown.arrangement = arr;
        const bool haveSong = isPositiveAndBelow (setlist.current, setlist.songs.size());
        shown.bpm = t.revision > 0 ? t.bpm : (haveSong ? setlist.songs[setlist.current].bpm : 100.0);
        shown.beatsPerBar = t.revision > 0 ? t.beatsPerBar : (haveSong ? setlist.songs[setlist.current].beatsPerBar : 4);
        songInfoLabel.setText (songInfo (shown), dontSendNotification);

        playButton.setButtonText (arr.playing ? TRANS ("Stop song") : TRANS ("Play song"));
        styleButton (playButton, arr.playing ? SC::panelHi : SC::yellow, arr.playing ? SC::red : SC::onYellow);
    }

    void timerCallback() override
    {
        refreshFromProcessor (false);

        // where the song is
        auto& clock = processor.getJamClock();
        const auto tempo = clock.getSettings();
        const double beat = clock.getDisplayBeat();
        const int bpb = jmax (1, tempo.beatsPerBar);
        int sec = -1, bar = -1;
        String pos;
        if (arr.playing && tempo.running)
        {
            const int64 jamBar = beat < 0.0 ? -1 : (int64) std::floor (beat / bpb);
            int barIn = 0;
            sec = arr.sectionForBar (jamBar, barIn);
            if (jamBar < arr.startBar)
            {
                const auto n = arr.startBar - jamBar;
                pos = TRANS ("Starting in ") + String (n) + (n == 1 ? TRANS (" bar") : TRANS (" bars"));
            }
            else if (sec < 0)
                pos = TRANS ("Song finished");
            else
            {
                bar = barIn;
                const auto& s = arr.sections.getReference (sec);
                pos << s.name << "  " << (barIn + 1) << "/" << s.bars;
                const int nextSec = sec + 1 < arr.sections.size() ? sec + 1 : (arr.repeat ? 0 : -1);
                if (nextSec >= 0)
                    pos << "   " << TRANS ("next: ") << arr.sections.getReference (nextSec).name;
            }
        }
        else
            pos = TRANS ("Stopped");
        positionLabel.setText (pos, dontSendNotification);
        positionLabel.setJustificationType (Justification::centredRight);

        if (sec != playSection || bar != playBar)
        {
            const bool newSection = sec != playSection;
            playSection = sec;
            playBar = bar;
            chart.repaint();

            // keep the playing line in view (not while someone is typing)
            if (sec >= 0 && editing.section < 0 && (newSection || bar % barsPerLine() == 0))
            {
                auto cb = cellBounds (sec, bar);
                const int viewTop = chartViewport.getViewPositionY();
                const int viewH = chartViewport.getMaximumVisibleHeight();
                if (cb.getY() - sectionHeaderH < viewTop || cb.getBottom() > viewTop + viewH)
                    chartViewport.setViewPosition (0, jmax (0, cb.getY() - sectionHeaderH - 10));
            }
        }
    }

    SonobusAudioProcessor& processor;
    Sonicgunk::LookAndFeel lnf;

    Arrangement arr, lastSeen;
    int shownArrRevision = -1;
    Setlist setlist;
    Array<int> sectionTops;
    int playSection = -1, playBar = -1;
    CellPos editing;
    bool inFinish = false;

    Label setlistTitle, setlistHint, songTitle, songInfoLabel, positionLabel, chartHint;
    ListBox songList { "setlist", this };
    TextButton newButton { "New song" }, detailsButton { "Details" }, upButton { "Up" }, downButton { "Down" },
               deleteButton { "Delete" }, nextButton { "Next song" };
    TextButton transposeDown { "Key -" }, transposeUp { "Key +" }, playButton { "Play song" };
    Rect headerArea;
    Viewport chartViewport;
    Chart chart { *this };
    TextEditor cellEditor;
    TabListener tabListener { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsPanelImpl)
};

std::unique_ptr<Component> SongsPanel::create (SonobusAudioProcessor& processor)
{
    return std::make_unique<SongsPanelImpl> (processor);
}
