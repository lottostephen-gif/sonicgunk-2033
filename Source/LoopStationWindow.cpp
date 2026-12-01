// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "LoopStationWindow.h"

namespace SC = Sonicgunk::Colours;
using LS = LoopStation;

namespace
{
    void styleButton (TextButton& b, Colour bg, Colour text)
    {
        b.setColour (TextButton::buttonColourId, bg);
        b.setColour (TextButton::textColourOffId, text);
        b.setColour (TextButton::textColourOnId, text);
    }

    bool isLoopingState (LS::State s)
    {
        return s == LS::State::playing || s == LS::State::armedOverdub || s == LS::State::overdubbing
            || s == LS::State::finishingOverdub || s == LS::State::armedStop;
    }
}

//==============================================================================
// beat lights: one per beat in the bar, the current one lit
class BeatLights : public Component
{
public:
    void set (bool running, double beat, int beatsPerBar)
    {
        const int current = running && beat >= 0.0 ? (int) std::floor (beat) % jmax (1, beatsPerBar) : -1;
        const bool countIn = running && beat < 0.0;
        if (current != lit || beatsPerBar != count || countIn != inCountIn)
        {
            lit = current; count = beatsPerBar; inCountIn = countIn;
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        const int n = jmax (1, count);
        const float d = jmin ((float) getHeight() - 4.0f, (getWidth() - 4.0f) / n - 6.0f);
        for (int i = 0; i < n; ++i)
        {
            auto r = ::juce::Rectangle<float> (d, d).withCentre ({ 2.0f + (i + 0.5f) * (getWidth() - 4.0f) / n, getHeight() * 0.5f });
            const bool on = i == lit;
            const Colour c = i == 0 ? SC::yellow : SC::cyan;
            if (on)
            {
                g.setColour (c.withAlpha (0.25f));
                g.fillEllipse (r.expanded (5.0f));
            }
            g.setColour (on ? c : Colour (0xff241e17));
            g.fillEllipse (r);
            g.setColour (c.withAlpha (on ? 1.0f : 0.35f));
            g.drawEllipse (r.reduced (1.0f), 2.0f);
        }
        if (inCountIn)
        {
            g.setColour (SC::red);
            g.setFont (Sonicgunk::uiFont (13.0f, true));
            g.drawText ("COUNT-IN", getLocalBounds(), Justification::centred);
        }
    }

private:
    int lit = -1, count = 4;
    bool inCountIn = false;
};

//==============================================================================
// a thin bar showing where the loop (or the bar being recorded) is
class LoopProgress : public Component
{
public:
    void set (float pos, Colour c, bool active)
    {
        if (std::abs (pos - position) > 0.002f || c != colour || active != isActive)
        {
            position = pos; colour = c; isActive = active;
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Colour (0xff0e0b08));
        g.fillRect (r);
        if (isActive)
        {
            g.setColour (colour.withAlpha (0.85f));
            g.fillRect (r.withWidth (r.getWidth() * jlimit (0.0f, 1.0f, position)));
        }
        g.setColour (SC::rule);
        g.drawRect (r, 1.0f);
    }

private:
    float position = 0.0f;
    Colour colour = SC::cyan;
    bool isActive = false;
};

//==============================================================================
class LoopStationWindow::Panel : public Component, private Timer
{
public:
    explicit Panel (SonobusAudioProcessor& p) : processor (p), loops (p.getLoopStation())
    {
        setLookAndFeel (&lnf);
        setWantsKeyboardFocus (true);

        title.setText ("LOOP STATION", dontSendNotification);
        title.setFont (Sonicgunk::headingFont (30.0f));
        title.setColour (Label::textColourId, SC::yellow);
        addAndMakeVisible (title);

        hint.setText (TRANS ("Hit Record, play, hit it again: the loop is cut to whole bars and plays for the whole jam. Keys 1-4 work the big buttons."),
                      dontSendNotification);
        hint.setFont (Sonicgunk::uiFont (14.0f));
        hint.setColour (Label::textColourId, SC::muted);
        hint.setMinimumHorizontalScale (0.8f);
        addAndMakeVisible (hint);

        // tempo strip
        bpmLabel.setFont (Sonicgunk::headingFont (40.0f));
        bpmLabel.setColour (Label::textColourId, SC::ink);
        bpmLabel.setJustificationType (Justification::centredRight);
        addAndMakeVisible (bpmLabel);
        bpmUnit.setText ("BPM", dontSendNotification);
        bpmUnit.setFont (Sonicgunk::uiFont (14.0f, true));
        bpmUnit.setColour (Label::textColourId, SC::muted);
        addAndMakeVisible (bpmUnit);

        for (auto* b : { &minus5, &minus1, &plus1, &plus5 })
        {
            styleButton (*b, SC::panelHi, SC::cyan);
            b->setTooltip (TRANS ("Changes the tempo for everyone at the next bar. Loops recorded at another tempo stop."));
            addAndMakeVisible (*b);
        }
        minus5.onClick = [this] { nudgeTempo (-5); };
        minus1.onClick = [this] { nudgeTempo (-1); };
        plus1.onClick  = [this] { nudgeTempo (1); };
        plus5.onClick  = [this] { nudgeTempo (5); };

        styleButton (signatureButton, SC::panelHi, SC::ink);
        signatureButton.setTooltip (TRANS ("Beats per bar"));
        signatureButton.onClick = [this] { cycleSignature(); };
        addAndMakeVisible (signatureButton);

        tempoButton.onClick = [this] { toggleTempo(); };
        addAndMakeVisible (tempoButton);

        styleButton (clickButton, SC::panelHi, SC::muted);
        clickButton.setColour (TextButton::buttonOnColourId, SC::cyan);
        clickButton.setColour (TextButton::textColourOnId, SC::onCyan);
        clickButton.setClickingTogglesState (true);
        clickButton.setTooltip (TRANS ("Metronome click (only you hear it)"));
        addAndMakeVisible (clickButton);
        clickAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
            processor.getValueTreeState(), SonobusAudioProcessor::paramMetEnabled, clickButton);

        addAndMakeVisible (beatLights);

        syncButton.setTooltip (TRANS ("Loop-sync: hear everyone exactly 1, 2 or 4 bars late, perfectly in time, however far away they are. Applies to the whole jam."));
        syncButton.onClick = [this] { cycleLoopSync(); };
        addAndMakeVisible (syncButton);

        leaderLabel.setFont (Sonicgunk::uiFont (14.0f));
        leaderLabel.setColour (Label::textColourId, SC::muted);
        addAndMakeVisible (leaderLabel);

        // tracks
        for (int i = 0; i < LS::numTracks; ++i)
        {
            auto& r = rows[(size_t) i];
            r.number.setText (String (i + 1), dontSendNotification);
            r.number.setFont (Sonicgunk::headingFont (34.0f));
            r.number.setColour (Label::textColourId, SC::muted);
            r.number.setJustificationType (Justification::centred);
            addAndMakeVisible (r.number);

            r.main.onClick = [this, i] { pressMain (i); };
            addAndMakeVisible (r.main);

            styleButton (r.stopPlay, SC::panelHi, SC::ink);
            r.stopPlay.onClick = [this, i] { loops.stopOrPlay (i); };
            addAndMakeVisible (r.stopPlay);

            styleButton (r.undo, SC::panelHi, SC::cyan);
            r.undo.setTooltip (TRANS ("Remove the last layer"));
            r.undo.onClick = [this, i] { loops.undo (i); };
            addAndMakeVisible (r.undo);

            styleButton (r.clear, SC::panelHi, SC::red);
            r.clear.onClick = [this, i] { loops.clear (i); };
            addAndMakeVisible (r.clear);

            r.info.setFont (Sonicgunk::uiFont (14.0f));
            r.info.setColour (Label::textColourId, SC::muted);
            addAndMakeVisible (r.info);

            addAndMakeVisible (r.progress);
        }

        pendingBpm = processor.getJamClock().getSettings().bpm;
        setSize (980, 560);
        timerCallback();
        startTimerHz (30);
    }

    ~Panel() override
    {
        clickAttachment.reset();
        setLookAndFeel (nullptr);
    }

    bool keyPressed (const KeyPress& key) override
    {
        const auto c = key.getTextCharacter();
        if (c >= '1' && c < '1' + LS::numTracks)
        {
            pressMain (c - '1');
            return true;
        }
        return false;
    }

private:
    struct Row
    {
        Label number, info;
        TextButton main, stopPlay { "Stop" }, undo { "Undo" }, clear { "Clear" };
        LoopProgress progress;
    };

    //== tempo
    void nudgeTempo (int delta)
    {
        auto s = processor.getJamClock().getSettings();
        pendingBpm = jlimit (30.0, 300.0, std::round ((s.running ? s.bpm : pendingBpm) + delta));
        if (s.running)
            processor.setJamTempo (pendingBpm, s.beatsPerBar, true);   // switches at the next bar
        timerCallback();
    }

    void cycleSignature()
    {
        static const int choices[] = { 4, 3, 5, 6, 7, 2 };
        auto s = processor.getJamClock().getSettings();
        const int cur = s.revision > 0 ? s.beatsPerBar : pendingBeatsPerBar;
        int next = choices[0];
        for (size_t i = 0; i < std::size (choices); ++i)
            if (choices[i] == cur) { next = choices[(i + 1) % std::size (choices)]; break; }
        pendingBeatsPerBar = next;
        if (s.running)
            processor.setJamTempo (s.bpm, next, true);
        timerCallback();
    }

    void cycleLoopSync()
    {
        auto s = processor.getJamClock().getSettings();
        const int next = s.loopSyncBars == 0 ? 1 : s.loopSyncBars == 1 ? 2 : s.loopSyncBars == 2 ? 4 : 0;
        if (next > 0 && ! s.running)
            processor.setJamTempo (pendingBpm, pendingBeatsPerBar, true);   // loop-sync needs the grid
        processor.setJamLoopSync (next);
        timerCallback();
    }

    void toggleTempo()
    {
        auto s = processor.getJamClock().getSettings();
        if (s.running)
            processor.setJamTempo (s.bpm, s.beatsPerBar, false);
        else
            processor.setJamTempo (pendingBpm, pendingBeatsPerBar, true);
    }

    void pressMain (int track)
    {
        // recording needs a bar grid: start the jam's tempo if nothing's running
        if (! processor.getJamClock().getSettings().running && loops.getState (track) == LS::State::empty)
            processor.setJamTempo (pendingBpm, pendingBeatsPerBar, true);
        loops.pressMain (track);
    }

    //== display
    void timerCallback() override
    {
        auto& clock = processor.getJamClock();
        const auto s = clock.getSettings();
        const double beat = clock.getDisplayBeat();
        if (s.revision > 0)
        {
            pendingBeatsPerBar = s.beatsPerBar;
            if (s.running) pendingBpm = s.bpm;
        }

        bpmLabel.setText (String (roundToInt (s.running ? s.bpm : pendingBpm)), dontSendNotification);
        signatureButton.setButtonText (String (s.revision > 0 ? s.beatsPerBar : pendingBeatsPerBar) + "/4");
        tempoButton.setButtonText (s.running ? TRANS ("Stop tempo") : TRANS ("Start tempo"));
        styleButton (tempoButton, s.running ? SC::panelHi : SC::yellow, s.running ? SC::red : SC::onYellow);
        clickButton.setButtonText (clickButton.getToggleState() ? TRANS ("Click on") : TRANS ("Click off"));
        beatLights.set (s.running, beat, s.beatsPerBar);

        String who;
        if (s.revision == 0)               who = TRANS ("No tempo yet. Press Start tempo, or just hit Record.");
        else if (processor.isJamTempoLeader()) who = s.running ? TRANS ("You're setting the tempo for the jam.") : TRANS ("You stopped the tempo.");
        else                                who = s.running ? s.leader + TRANS (" is setting the tempo.") : s.leader + TRANS (" stopped the tempo.");
        if (s.running && beat >= 0.0)
            who << "  Bar " << (int) std::floor (beat / jmax (1, s.beatsPerBar)) + 1;
        if (s.running && s.loopSyncBars > 0)
            who << "   " << TRANS ("Loop-sync: you hear everyone ") << s.loopSyncBars
                << (s.loopSyncBars == 1 ? TRANS (" bar") : TRANS (" bars")) << TRANS (" late, in time with you.");
        leaderLabel.setText (who, dontSendNotification);

        syncButton.setButtonText (s.loopSyncBars > 0 ? TRANS ("Sync ") + String (s.loopSyncBars) + (s.loopSyncBars == 1 ? TRANS (" bar") : TRANS (" bars"))
                                                     : TRANS ("Sync off"));
        styleButton (syncButton, s.loopSyncBars > 0 ? SC::cyan : SC::panelHi, s.loopSyncBars > 0 ? SC::onCyan : SC::muted);

        for (int i = 0; i < LS::numTracks; ++i)
            updateRow (i, s.running);
    }

    void updateRow (int i, bool tempoRunning)
    {
        auto& r = rows[(size_t) i];
        const auto st = loops.getState (i);
        const int layers = loops.getLayerCount (i);
        const int bars = loops.getLengthBars (i);

        String text; Colour bg = SC::panelHi, fg = SC::ink, bar = SC::cyan;
        switch (st)
        {
            case LS::State::empty:            text = TRANS ("Record");                     bg = SC::red;    fg = Colours::white; break;
            case LS::State::armedRecord:      text = tempoRunning ? TRANS ("Starts at the next bar...") : TRANS ("Starting tempo..."); bg = SC::red.darker (0.6f); fg = Colours::white; bar = SC::red; break;
            case LS::State::recording:        text = TRANS ("Recording - tap to loop");    bg = SC::red;    fg = Colours::white; bar = SC::red; break;
            case LS::State::finishingRecord:  text = TRANS ("Finishing the bar...");       bg = SC::red.darker (0.4f); fg = Colours::white; bar = SC::red; break;
            case LS::State::playing:
            case LS::State::stopped:          text = loops.isFull (i) ? TRANS ("Layers full") : TRANS ("Overdub"); bg = SC::yellow; fg = SC::onYellow; bar = SC::yellow; break;
            case LS::State::armedOverdub:     text = TRANS ("Overdub at the next bar..."); bg = SC::yellow.darker (0.5f); fg = SC::ink; bar = SC::yellow; break;
            case LS::State::overdubbing:      text = TRANS ("Overdubbing - tap to finish"); bg = SC::red; fg = Colours::white; bar = SC::red; break;
            case LS::State::finishingOverdub: text = TRANS ("Finishing the bar...");       bg = SC::red.darker (0.4f); fg = Colours::white; bar = SC::red; break;
            case LS::State::armedStop:        text = TRANS ("Stopping at the next bar..."); bg = SC::panelHi; fg = SC::muted; break;
            case LS::State::armedPlay:        text = TRANS ("Playing at the next bar..."); bg = SC::panelHi; fg = SC::cyan; break;
        }
        r.main.setButtonText (text);
        styleButton (r.main, bg, fg);
        r.main.setEnabled (! ((st == LS::State::playing || st == LS::State::stopped) && loops.isFull (i)));

        const bool hasLoop = layers > 0 || st == LS::State::recording || st == LS::State::finishingRecord;
        const bool stopped = st == LS::State::stopped || st == LS::State::armedPlay;
        r.stopPlay.setButtonText (stopped ? TRANS ("Play") : TRANS ("Stop"));
        r.stopPlay.setEnabled (layers > 0);
        r.undo.setEnabled (hasLoop);
        r.clear.setEnabled (hasLoop || st == LS::State::armedRecord);

        // info line (also read by screen readers)
        auto peak = loops.getAndResetPeak (i);
        String info;
        if (st == LS::State::empty)                 info = TRANS ("empty");
        else if (st == LS::State::armedRecord)      info = TRANS ("waiting");
        else if (layers == 0)                       info = TRANS ("recording");
        else
        {
            info << bars << (bars == 1 ? " bar" : " bars") << "  -  " << layers << (layers == 1 ? " layer" : " layers")
                 << "  -  " << (stopped ? TRANS ("stopped") : TRANS ("playing"));

            const auto jam = processor.getJamClock().getSettings();
            const float recBpm = loops.getRecordedBpm (i);
            if (recBpm > 0.0f && std::abs (jam.bpm - recBpm) >= 0.01)
                info << TRANS (": recorded at ") << roundToInt (recBpm) << TRANS (" BPM, set the tempo back to play it");
        }
        if (peak > 0.0005f)
            info << "  -  " << roundToInt (Decibels::gainToDecibels (peak)) << " dB";
        r.info.setText (TRANS ("Track ") + String (i + 1) + ": " + info, dontSendNotification);
        r.number.setColour (Label::textColourId, layers > 0 ? SC::yellow : SC::muted);

        const bool active = isLoopingState (st) || st == LS::State::recording || st == LS::State::finishingRecord
                            || st == LS::State::armedRecord;
        r.progress.set (loops.getPosition (i), bar, active && tempoRunning);
    }

    void paint (Graphics& g) override
    {
        Sonicgunk::fillBackground (g, getLocalBounds());
        g.setColour (Colours::white.withAlpha (0.02f));
        for (int y = 0; y < getHeight(); y += 3)
            g.fillRect (0, y, getWidth(), 1);

        Sonicgunk::drawPanel (g, tempoArea.toFloat(), SC::cyan, 14.0f);
        for (auto& a : rowAreas)
            Sonicgunk::drawPanel (g, a.toFloat(), SC::rule, 12.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (18, 14);
        auto top = area.removeFromTop (40);
        title.setBounds (top.removeFromLeft (260));
        area.removeFromTop (2);
        hint.setBounds (area.removeFromTop (22));
        area.removeFromTop (10);

        tempoArea = area.removeFromTop (110);
        auto t = tempoArea.reduced (18, 12);
        auto line1 = t.removeFromTop (52);
        bpmLabel.setBounds (line1.removeFromLeft (96));
        bpmUnit.setBounds (line1.removeFromLeft (44).withTrimmedTop (18));
        for (auto* b : { &minus5, &minus1, &plus1, &plus5 })
        {
            b->setBounds (line1.removeFromLeft (52).reduced (3, 8));
        }
        line1.removeFromLeft (10);
        signatureButton.setBounds (line1.removeFromLeft (64).reduced (3, 8));
        line1.removeFromLeft (10);
        tempoButton.setBounds (line1.removeFromRight (150).reduced (0, 6));
        line1.removeFromRight (10);
        clickButton.setBounds (line1.removeFromRight (100).reduced (0, 6));
        line1.removeFromRight (8);
        syncButton.setBounds (line1.removeFromRight (110).reduced (0, 6));
        line1.removeFromRight (8);
        beatLights.setBounds (line1);
        t.removeFromTop (6);
        leaderLabel.setBounds (t);

        area.removeFromTop (12);
        const int rowH = (area.getHeight() - (LS::numTracks - 1) * 8) / LS::numTracks;
        for (int i = 0; i < LS::numTracks; ++i)
        {
            auto rowArea = area.removeFromTop (rowH);
            area.removeFromTop (8);
            rowAreas[(size_t) i] = rowArea;
            auto& r = rows[(size_t) i];
            auto a = rowArea.reduced (12, 8);
            r.number.setBounds (a.removeFromLeft (40));
            a.removeFromLeft (8);
            auto infoLine = a.removeFromBottom (18);
            r.progress.setBounds (a.removeFromBottom (6));
            a.removeFromBottom (4);
            r.main.setBounds (a.removeFromLeft (300));
            a.removeFromLeft (10);
            r.stopPlay.setBounds (a.removeFromLeft (90));
            a.removeFromLeft (8);
            r.undo.setBounds (a.removeFromLeft (80));
            a.removeFromLeft (8);
            r.clear.setBounds (a.removeFromLeft (80));
            r.info.setBounds (infoLine);
        }
    }

    SonobusAudioProcessor& processor;
    LoopStation& loops;
    Sonicgunk::LookAndFeel lnf;

    Label title, hint, bpmLabel, bpmUnit, leaderLabel;
    TextButton minus5 { "-5" }, minus1 { "-1" }, plus1 { "+1" }, plus5 { "+5" };
    TextButton signatureButton { "4/4" }, tempoButton { "Start tempo" }, clickButton { "Click" }, syncButton { "Sync off" };
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> clickAttachment;
    BeatLights beatLights;
    ::juce::Rectangle<int> tempoArea;
    std::array<::juce::Rectangle<int>, LS::numTracks> rowAreas;
    std::array<Row, LS::numTracks> rows;

    double pendingBpm = 100.0;
    int pendingBeatsPerBar = 4;
};

//==============================================================================
LoopStationWindow::LoopStationWindow (SonobusAudioProcessor& proc)
    : DocumentWindow (TRANS ("Sonicgunk 2033 - Loop Station"), SC::bg, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
{
    setUsingNativeTitleBar (true);
    panel = std::make_unique<Panel> (proc);
    setContentNonOwned (panel.get(), true);
    setResizable (false, false);
    centreWithSize (getWidth(), getHeight());
}

LoopStationWindow::~LoopStationWindow()
{
    clearContentComponent();
    panel.reset();
}

std::unique_ptr<Component> LoopStationWindow::createPanel (SonobusAudioProcessor& proc)
{
    return std::make_unique<Panel> (proc);
}

void LoopStationWindow::showAndFocus()
{
    setVisible (true);
    toFront (true);
    panel->grabKeyboardFocus();
}
