// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "StudioWindow.h"

namespace SC = Sonicgunk::Colours;

namespace
{
    constexpr int labelW = 200;
    constexpr int headerH = 46;
    constexpr int rowH = 34;
    constexpr int pixelsPerBar = 22;
    constexpr int minSectionW = 96;

    void styleButton (TextButton& b, Colour bg, Colour text)
    {
        b.setColour (TextButton::buttonColourId, bg);
        b.setColour (TextButton::textColourOffId, text);
        b.setColour (TextButton::textColourOnId, text);
    }

    int sectionWidth (const Arrangement::Section& s)   { return jmax (minSectionW, jmax (1, s.bars) * pixelsPerBar); }
}

//==============================================================================
class StudioWindow::Panel : public Component, private Timer
{
public:
    explicit Panel (SonobusAudioProcessor& p) : processor (p)
    {
        setLookAndFeel (&lnf);

        title.setText ("STUDIO", dontSendNotification);
        title.setFont (Sonicgunk::headingFont (30.0f));
        title.setColour (Label::textColourId, SC::yellow);
        addAndMakeVisible (title);

        hint.setText (TRANS ("Build a song from everyone's loops: light up which loops play in each section, then press Play song. Everyone in the jam sees the same song."),
                      dontSendNotification);
        hint.setFont (Sonicgunk::uiFont (14.0f));
        hint.setColour (Label::textColourId, SC::muted);
        hint.setMinimumHorizontalScale (0.8f);
        addAndMakeVisible (hint);

        playButton.onClick = [this] { togglePlay(); };
        addAndMakeVisible (playButton);

        styleButton (repeatButton, SC::panelHi, SC::muted);
        repeatButton.setColour (TextButton::buttonOnColourId, SC::cyan);
        repeatButton.setColour (TextButton::textColourOnId, SC::onCyan);
        repeatButton.onClick = [this] { auto a = arr; a.repeat = ! a.repeat; commit (a); };
        addAndMakeVisible (repeatButton);

        styleButton (addButton, SC::panelHi, SC::cyan);
        addButton.onClick = [this] { addSection(); };
        addAndMakeVisible (addButton);

        positionLabel.setFont (Sonicgunk::headingFont (24.0f));
        positionLabel.setColour (Label::textColourId, SC::ink);
        addAndMakeVisible (positionLabel);

        editorLabel.setFont (Sonicgunk::uiFont (14.0f));
        editorLabel.setColour (Label::textColourId, SC::muted);
        addAndMakeVisible (editorLabel);

        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, true);
        addAndMakeVisible (viewport);

        arr = processor.getArrangement();
        if (arr.sections.isEmpty())
            arr = Arrangement::makeDefault();   // shown locally until someone edits it

        rebuild();
        setSize (980, 560);
        startTimerHz (20);
    }

    ~Panel() override
    {
        setLookAndFeel (nullptr);
    }

private:
    //== the scrolling grid: section headers, row labels, cells and the playhead
    class Content : public Component
    {
    public:
        explicit Content (Panel& p) : panel (p) {}

        void paint (Graphics& g) override
        {
            Sonicgunk::fillBackground (g, getLocalBounds());
            int x = labelW;
            for (int i = 0; i < panel.arr.sections.size(); ++i)
            {
                const int w = sectionWidth (panel.arr.sections.getReference (i));
                g.setColour (i % 2 == 0 ? Colour (0x40120f0b) : Colour (0x4017130e));
                g.fillRect (x, headerH, w, getHeight() - headerH);
                g.setColour (SC::rule);
                g.fillRect (x, 0, 1, getHeight());
                x += w;
            }

            // player separators
            int y = headerH;
            String lastPlayer;
            for (auto& row : panel.rows)
            {
                if (row.player != lastPlayer && lastPlayer.isNotEmpty())
                {
                    g.setColour (SC::rule.brighter (0.2f));
                    g.fillRect (0, y, getWidth(), 2);
                }
                lastPlayer = row.player;
                y += rowH;
            }
        }

        void paintOverChildren (Graphics& g) override
        {
            if (panel.playheadX >= 0)
            {
                g.setColour (SC::red);
                g.fillRect (panel.playheadX - 1, 0, 3, getHeight());
            }
        }

    private:
        Panel& panel;
    };

    struct Row
    {
        String player;   // display name of the player
        String owner;    // name used in track ids
        int track = 0;
        bool isMe = false;
    };

    //== editing
    void commit (const Arrangement& a)
    {
        processor.setArrangement (a);
        arr = processor.getArrangement();
        shownRevision = arr.revision;
        rebuild();
    }

    void addSection()
    {
        auto a = arr;
        Arrangement::Section s;
        s.name = "Part " + String (a.sections.size() + 1);
        s.bars = 4;
        if (! a.sections.isEmpty())
            s.playing = a.sections.getLast().playing;   // start from what the last section had
        a.sections.add (s);
        commit (a);
    }

    void showSectionMenu (int index, Component* target)
    {
        PopupMenu m;
        m.setLookAndFeel (&lnf);
        const auto& s = arr.sections.getReference (index);
        m.addSectionHeader (s.name + "  (" + String (s.bars) + " bars)");
        m.addItem (1, TRANS ("Rename..."));
        m.addItem (2, TRANS ("1 bar longer"), s.bars < 64);
        m.addItem (3, TRANS ("1 bar shorter"), s.bars > 1);
        m.addItem (4, TRANS ("Double length"), s.bars <= 32);
        m.addItem (5, TRANS ("Halve length"), s.bars >= 2);
        m.addSeparator();
        m.addItem (6, TRANS ("Duplicate"));
        m.addItem (7, TRANS ("Move left"), index > 0);
        m.addItem (8, TRANS ("Move right"), index < arr.sections.size() - 1);
        m.addSeparator();
        m.addItem (9, TRANS ("Delete section"), arr.sections.size() > 1);

        m.showMenuAsync (PopupMenu::Options().withTargetComponent (target),
                         [safe = Component::SafePointer<Panel> (this), index] (int r)
                         {
                             if (safe == nullptr || r == 0 || index >= safe->arr.sections.size()) return;
                             auto a = safe->arr;
                             auto& sec = a.sections.getReference (index);
                             switch (r)
                             {
                                 case 1: safe->rename (index); return;
                                 case 2: sec.bars = jmin (64, sec.bars + 1); break;
                                 case 3: sec.bars = jmax (1, sec.bars - 1); break;
                                 case 4: sec.bars = jmin (64, sec.bars * 2); break;
                                 case 5: sec.bars = jmax (1, sec.bars / 2); break;
                                 case 6: { auto copy = sec; a.sections.insert (index + 1, copy); break; }
                                 case 7: a.sections.swap (index, index - 1); break;
                                 case 8: a.sections.swap (index, index + 1); break;
                                 case 9: a.sections.remove (index); break;
                                 default: return;
                             }
                             safe->commit (a);
                         });
    }

    void rename (int index)
    {
        auto* w = new AlertWindow (TRANS ("Rename section"), {}, MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", arr.sections.getReference (index).name);
        w->addButton (TRANS ("OK"), 1, KeyPress (KeyPress::returnKey));
        w->addButton (TRANS ("Cancel"), 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([safe = Component::SafePointer<Panel> (this), w, index] (int r)
        {
            auto name = w->getTextEditorContents ("name").trim().substring (0, 24);
            if (safe != nullptr && r == 1 && name.isNotEmpty() && index < safe->arr.sections.size())
            {
                auto a = safe->arr;
                a.sections.getReference (index).name = name;
                safe->commit (a);
            }
        }), true);
    }

    void toggleCell (int section, const String& trackId)
    {
        auto a = arr;
        auto& list = a.sections.getReference (section).playing;
        if (list.contains (trackId)) list.removeString (trackId);
        else                         list.add (trackId);
        commit (a);
    }

    void togglePlay()
    {
        auto a = arr;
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
            // no tempo yet: start one; the song starts on bar 1 after the count-in
            processor.setJamTempo (tempo.bpm > 0 ? tempo.bpm : 100.0, tempo.beatsPerBar > 0 ? tempo.beatsPerBar : 4, true);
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

    //== building the grid
    std::vector<Row> currentRows() const
    {
        std::vector<Row> r;
        const String me = processor.getCurrentUsername().isNotEmpty() ? processor.getCurrentUsername() : String ("me");
        for (int k = 0; k < LoopStation::numTracks; ++k)
            r.push_back ({ TRANS ("You"), me, k, true });
        for (int i = 0; i < processor.getNumberRemotePeers(); ++i)
        {
            const auto name = processor.getRemotePeerUserName (i);
            if (name.isEmpty()) continue;
            for (int k = 0; k < LoopStation::numTracks; ++k)
                r.push_back ({ name, name, k, false });
        }
        return r;
    }

    void rebuild()
    {
        rows = currentRows();
        headerButtons.clear();
        cellButtons.clear();
        rowLabels.clear();

        int x = labelW;
        for (int i = 0; i < arr.sections.size(); ++i)
        {
            const auto& s = arr.sections.getReference (i);
            const int w = sectionWidth (s);
            auto* hb = headerButtons.add (new TextButton (s.name + "  " + String (s.bars)));
            hb->setTooltip (TRANS ("Section options"));
            styleButton (*hb, SC::panelHi, SC::ink);
            hb->setBounds (x + 3, 6, w - 6, headerH - 12);
            hb->onClick = [this, i, hb] { showSectionMenu (i, hb); };
            content.addAndMakeVisible (hb);

            for (size_t r = 0; r < rows.size(); ++r)
            {
                const auto id = Arrangement::trackId (rows[r].owner, rows[r].track);
                const bool on = s.playing.contains (id);
                auto* cb = cellButtons.add (new TextButton (on ? "ON" : ""));
                cb->setTitle (rows[r].player + " loop " + String (rows[r].track + 1) + " in " + s.name + (on ? " on" : " off"));
                styleButton (*cb, on ? SC::yellow : Colour (0xff221c15), on ? SC::onYellow : SC::muted);
                cb->setBounds (x + 4, headerH + (int) r * rowH + 4, w - 8, rowH - 8);
                cb->onClick = [this, i, id] { toggleCell (i, id); };
                content.addAndMakeVisible (cb);
            }
            x += w;
        }

        auto& loops = processor.getLoopStation();
        for (size_t r = 0; r < rows.size(); ++r)
        {
            auto* l = rowLabels.add (new Label());
            String text = rows[r].player + "  " + TRANS ("Loop") + " " + String (rows[r].track + 1);
            if (rows[r].isMe)
            {
                const int bars = loops.getLengthBars (rows[r].track);
                text << (bars > 0 ? "  (" + String (bars) + (bars == 1 ? " bar)" : " bars)") : TRANS ("  (empty)"));
            }
            l->setText (text, dontSendNotification);
            l->setFont (Sonicgunk::uiFont (14.0f, rows[r].track == 0));
            l->setColour (Label::textColourId, rows[r].isMe ? SC::ink : SC::cyan);
            l->setBounds (8, headerH + (int) r * rowH, labelW - 12, rowH);
            content.addAndMakeVisible (l);
        }

        content.setSize (jmax (x + 20, viewport.getMaximumVisibleWidth()), headerH + (int) rows.size() * rowH + 10);
        updateTransport();
        content.repaint();
    }

    //== live updates
    void timerCallback() override
    {
        auto latest = processor.getArrangement();
        bool changed = latest.revision != shownRevision && ! latest.sections.isEmpty();
        if (changed)
        {
            arr = latest;
            shownRevision = latest.revision;
        }

        // players coming and going, or our loops changing length
        auto now = currentRows();
        bool rowsChanged = now.size() != rows.size();
        for (size_t i = 0; ! rowsChanged && i < now.size(); ++i)
            rowsChanged = now[i].owner != rows[i].owner;
        String loopSig;
        for (int k = 0; k < LoopStation::numTracks; ++k)
            loopSig << processor.getLoopStation().getLengthBars (k) << ",";
        if (changed || rowsChanged || loopSig != lastLoopSig)
        {
            lastLoopSig = loopSig;
            rebuild();
        }

        updateTransport();
    }

    void updateTransport()
    {
        auto& clock = processor.getJamClock();
        const auto tempo = clock.getSettings();
        const double beat = clock.getDisplayBeat();
        const int bpb = jmax (1, tempo.beatsPerBar);

        playButton.setButtonText (arr.playing ? TRANS ("Stop song") : TRANS ("Play song"));
        styleButton (playButton, arr.playing ? SC::panelHi : SC::yellow, arr.playing ? SC::red : SC::onYellow);
        repeatButton.setToggleState (arr.repeat, dontSendNotification);
        repeatButton.setButtonText (arr.repeat ? TRANS ("Repeat on") : TRANS ("Repeat off"));

        String pos;
        int current = -1;
        playheadX = -1;
        if (arr.playing && tempo.running)
        {
            const int64 bar = beat < 0.0 ? -1 : (int64) std::floor (beat / bpb);
            int barIn = 0;
            current = arr.sectionForBar (bar, barIn);
            if (bar < arr.startBar)
                pos = TRANS ("Starting in ") + String (arr.startBar - bar) + (arr.startBar - bar == 1 ? TRANS (" bar") : TRANS (" bars"));
            else if (current < 0)
                pos = TRANS ("Song finished");
            else
            {
                const auto& s = arr.sections.getReference (current);
                pos << s.name << "  -  " << TRANS ("bar") << " " << (barIn + 1) << " " << TRANS ("of") << " " << s.bars;

                int x = labelW;
                for (int i = 0; i < current; ++i)
                    x += sectionWidth (arr.sections.getReference (i));
                const double frac = (barIn + std::fmod (jmax (0.0, beat), (double) bpb) / bpb) / jmax (1, s.bars);
                playheadX = x + (int) (frac * sectionWidth (s));
            }
        }
        else
        {
            pos = TRANS ("Stopped") + String ("  -  ") + String (arr.getTotalBars()) + TRANS (" bars");
        }
        positionLabel.setText (pos, dontSendNotification);

        for (int i = 0; i < headerButtons.size(); ++i)
            styleButton (*headerButtons[i], i == current ? SC::yellow : SC::panelHi, i == current ? SC::onYellow : SC::ink);

        String who;
        if (arr.revision == 0)                  who = TRANS ("Nobody has arranged a song yet. Light up some cells to start.");
        else if (processor.isArrangementEditor()) who = TRANS ("You changed the song last.");
        else                                     who = arr.editor + TRANS (" changed the song last.");
        editorLabel.setText (who, dontSendNotification);

        if (playheadX != lastPlayheadX)
        {
            lastPlayheadX = playheadX;
            content.repaint();
        }
    }

    void paint (Graphics& g) override
    {
        Sonicgunk::fillBackground (g, getLocalBounds());
        Sonicgunk::drawPanel (g, transportArea.toFloat(), SC::yellow, 14.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16, 12);
        title.setBounds (area.removeFromTop (38).removeFromLeft (200));
        hint.setBounds (area.removeFromTop (22));
        area.removeFromTop (8);

        transportArea = area.removeFromTop (78);
        auto t = transportArea.reduced (18, 10);
        auto line = t.removeFromTop (38);
        playButton.setBounds (line.removeFromLeft (150));
        line.removeFromLeft (10);
        repeatButton.setBounds (line.removeFromLeft (120));
        line.removeFromLeft (10);
        addButton.setBounds (line.removeFromRight (140));
        line.removeFromRight (10);
        positionLabel.setBounds (line);
        editorLabel.setBounds (t);

        area.removeFromTop (10);
        viewport.setBounds (area);
        content.setSize (jmax (content.getWidth(), viewport.getMaximumVisibleWidth()), content.getHeight());
    }

    SonobusAudioProcessor& processor;
    Sonicgunk::LookAndFeel lnf;
    Arrangement arr;
    int shownRevision = -1;
    String lastLoopSig;
    std::vector<Row> rows;
    int playheadX = -1, lastPlayheadX = -2;

    Label title, hint, positionLabel, editorLabel;
    TextButton playButton { "Play song" }, repeatButton { "Repeat" }, addButton { "Add section" };
    ::juce::Rectangle<int> transportArea;
    Viewport viewport;
    Content content { *this };
    OwnedArray<TextButton> headerButtons, cellButtons;
    OwnedArray<Label> rowLabels;
};

//==============================================================================
StudioWindow::StudioWindow (SonobusAudioProcessor& proc)
    : DocumentWindow (TRANS ("Sonicgunk 2033 - Studio"), SC::bg, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
{
    setUsingNativeTitleBar (true);
    panel = std::make_unique<Panel> (proc);
    setContentNonOwned (panel.get(), true);
    setResizable (true, false);
    setResizeLimits (720, 420, 3000, 2000);
    centreWithSize (getWidth(), getHeight());
}

StudioWindow::~StudioWindow()
{
    clearContentComponent();
    panel.reset();
}

std::unique_ptr<Component> StudioWindow::createPanel (SonobusAudioProcessor& proc)
{
    return std::make_unique<Panel> (proc);
}

void StudioWindow::showAndFocus()
{
    setVisible (true);
    toFront (true);
}
