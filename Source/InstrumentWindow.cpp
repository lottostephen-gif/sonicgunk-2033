// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "InstrumentWindow.h"
#include "ComputerKeyboard.h"

namespace SC = Sonicgunk::Colours;

namespace
{
    constexpr int headerH = 60;
    constexpr int keyboardH = 96;
    constexpr int hintH = 36;
    constexpr int minW = 860;
    constexpr int emptyH = 220;
    constexpr int frozenH = 200;

    void styleButton (TextButton& b, Colour bg, Colour text)
    {
        b.setColour (TextButton::buttonColourId, bg);
        b.setColour (TextButton::textColourOffId, text);
        b.setColour (TextButton::textColourOnId, text);
    }

    Array<File> findInstalledVst3()   { return InstrumentHost::findAvailablePlugins(); }
}

//==============================================================================
class InstrumentWindow::Panel : public Component,
                                private Timer,
                                private ComponentListener,
                                private ChangeListener
{
public:
    explicit Panel (InstrumentHost& h)
        : host (h),
          keyboard (h.getKeyboardState(), MidiKeyboardComponent::horizontalKeyboard)
    {
        setLookAndFeel (&lnf);

        nameLabel.setFont (Sonicgunk::headingFont (28.0f));
        nameLabel.setColour (Label::textColourId, SC::yellow);
        addAndMakeVisible (nameLabel);

        cpuLabel.setFont (Sonicgunk::uiFont (15.0f, true));
        cpuLabel.setJustificationType (Justification::centredRight);
        addAndMakeVisible (cpuLabel);

        styleButton (loadButton, SC::yellow, SC::onYellow);
        loadButton.onClick = [this] { showPicker(); };
        addAndMakeVisible (loadButton);

        levelLabel.setFont (Sonicgunk::uiFont (15.0f, true));
        levelLabel.setJustificationType (Justification::centredRight);
        addAndMakeVisible (levelLabel);

        styleButton (testButton, SC::cyan, SC::onCyan);
        testButton.setTooltip (TRANS ("Plays a short chord so you can check the instrument makes sound"));
        testButton.onClick = [this] { playTestChord(); };
        addAndMakeVisible (testButton);

        styleButton (removeButton, SC::panelHi, SC::red);
        removeButton.onClick = [this] { host.unload(); };   // the change message refreshes us
        addAndMakeVisible (removeButton);

        freezeButton.setTooltip (TRANS ("Locks the patch and runs it with a safety buffer, so big patches don't crackle"));
        freezeButton.onClick = [this] { host.setFrozen (! host.isFrozen()); };   // change message refreshes us
        addAndMakeVisible (freezeButton);

        frozenLabel.setFont (Sonicgunk::uiFont (17.0f));
        frozenLabel.setColour (Label::textColourId, SC::ink);
        frozenLabel.setJustificationType (Justification::centred);
        addChildComponent (frozenLabel);

        emptyLabel.setFont (Sonicgunk::uiFont (17.0f));
        emptyLabel.setColour (Label::textColourId, SC::muted);
        emptyLabel.setJustificationType (Justification::centred);
        emptyLabel.setText (TRANS ("No instrument loaded yet. Pick one of your VST3 synths:"),
                            dontSendNotification);
        addAndMakeVisible (emptyLabel);

        keyboard.setColour (MidiKeyboardComponent::keyDownOverlayColourId, SC::yellow);
        keyboard.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, SC::cyan.withAlpha (0.35f));
        keyboard.setColour (MidiKeyboardComponent::keySeparatorLineColourId, SC::rule);
        keyboard.setColour (MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);
        keyboard.setKeyPressBaseOctave (5);
        keyboard.setLowestVisibleKey (36);
        if (ComputerKeyboard::isSupported())
        {
            // the app-wide computer keyboard plays notes instead (it works even
            // after clicking into the plugin), so the on-screen one is mouse-only
            keyboard.clearKeyMappings();
            keyboard.setWantsKeyboardFocus (false);
        }
        addAndMakeVisible (keyboard);

        hintLabel.setFont (Sonicgunk::uiFont (14.0f));
        hintLabel.setColour (Label::textColourId, SC::muted);
        hintLabel.setText (TRANS ("Play from your MIDI keyboard, or click the keys and use your computer keyboard: A W S E D F T G Y H U J K"),
                           dontSendNotification);
        addAndMakeVisible (hintLabel);

        keysButton.setClickingTogglesState (false);
        keysButton.onClick = [] {
            if (auto* ck = ComputerKeyboard::getActive())
                ck->setEnabled (! ck->isEnabled());
        };
        keysButton.setVisible (ComputerKeyboard::isSupported());
        addChildComponent (keysButton);

        host.onAboutToUnload = [this] { clearEditor(); };
        host.addChangeListener (this);

        refresh();
        startTimerHz (4);
    }

    ~Panel() override
    {
        host.removeChangeListener (this);
        host.onAboutToUnload = nullptr;
        clearEditor();
        setLookAndFeel (nullptr);
    }

    void showPicker()
    {
        PopupMenu menu;
        menu.setLookAndFeel (&lnf);
        installed = findInstalledVst3();

        if (installed.isEmpty())
            menu.addItem (-1, TRANS ("No VST3 plugins found in the usual folders"), false);

        for (int i = 0; i < installed.size(); ++i)
            menu.addItem (i + 1, installed[i].getFileNameWithoutExtension(), true,
                          installed[i] == host.getLoadedFile());

        menu.addSeparator();
        menu.addItem (1000, TRANS ("Browse for a .vst3 file..."));

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&loadButton),
                            [safe = Component::SafePointer<Panel> (this)] (int result)
                            {
                                if (safe == nullptr || result <= 0) return;
                                if (result == 1000) safe->browse();
                                else                safe->load (safe->installed[result - 1]);
                            });
    }

private:
    void playTestChord()
    {
        auto& ks = host.getKeyboardState();
        for (int note : { 60, 64, 67 })
            ks.noteOn (1, note, 0.8f);

        Timer::callAfterDelay (700, [safe = Component::SafePointer<Panel> (this)]
        {
            if (safe != nullptr)
                for (int note : { 60, 64, 67 })
                    safe->host.getKeyboardState().noteOff (1, note, 0.0f);
        });
    }

    void browse()
    {
        chooser = std::make_unique<FileChooser> (TRANS ("Pick a VST3 instrument"),
                                                 File ("C:\\Program Files\\Common Files\\VST3"), "*.vst3");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                                  | FileBrowserComponent::canSelectDirectories,
                              [safe = Component::SafePointer<Panel> (this)] (const FileChooser& fc)
                              {
                                  if (safe != nullptr && fc.getResult() != File())
                                      safe->load (fc.getResult());
                              });
    }

    void load (const File& f)
    {
        nameLabel.setText (TRANS ("Loading ") + f.getFileNameWithoutExtension() + "...", dontSendNotification);
        nameLabel.repaint();

        auto error = host.loadPlugin (f);
        if (error.isNotEmpty())
        {
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, TRANS ("Couldn't load instrument"), error);
            refresh();
        }
        // on success the host's change message refreshes us
    }

    void changeListenerCallback (ChangeBroadcaster*) override   { refresh(); }

    void clearEditor()
    {
        if (editor != nullptr)
        {
            editor->removeComponentListener (this);
            editor.reset();   // its destructor tells the plugin it's gone
        }
    }

    void refresh()
    {
        clearEditor();

        const bool frozen = host.isFrozen();

        if (auto* inst = host.getInstance(); inst != nullptr && frozen)
        {
            // frozen: no editor (saves CPU, and the patch can't be changed)
            nameLabel.setText (host.getName(), dontSendNotification);
            frozenLabel.setText (TRANS ("FROZEN. The patch is locked and runs with a safety buffer so it won't crackle.")
                                     + "\n" + TRANS ("Adds up to ") + String (host.getFreezeLatencyMs())
                                     + TRANS (" ms of delay to this instrument only. Unfreeze to edit or change it."),
                                 dontSendNotification);
        }
        else if (inst != nullptr)
        {
            nameLabel.setText (host.getName(), dontSendNotification);
            editor.reset (inst->hasEditor() ? inst->createEditorIfNeeded() : nullptr);
            if (editor == nullptr)
                editor = std::make_unique<GenericAudioProcessorEditor> (*inst);
            editor->addComponentListener (this);
            addAndMakeVisible (*editor);
        }
        else
        {
            nameLabel.setText (TRANS ("INSTRUMENT"), dontSendNotification);
        }

        // nothing loaded: list installed instruments right in the window
        choiceButtons.clear();
        if (! host.isLoaded())
        {
            installed = findInstalledVst3();
            for (int i = 0; i < jmin (installed.size(), maxChoices); ++i)
            {
                auto* b = choiceButtons.add (new TextButton (installed[i].getFileNameWithoutExtension()));
                styleButton (*b, SC::panelHi, SC::ink);
                // loading rebuilds this list, so don't do it inside the button's own click
                b->onClick = [safe = Component::SafePointer<Panel> (this), f = installed[i]]
                {
                    MessageManager::callAsync ([safe, f] { if (safe != nullptr) safe->load (f); });
                };
                addAndMakeVisible (b);
            }
            auto* browseB = choiceButtons.add (new TextButton (TRANS ("Browse for a .vst3 file...")));
            styleButton (*browseB, SC::panelHi, SC::cyan);
            browseB->onClick = [this] { browse(); };
            addAndMakeVisible (browseB);

            if (installed.isEmpty())
                emptyLabel.setText (TRANS ("No VST3 instruments found in the usual folder. Install one (like Surge XT or Cardinal), or browse for a .vst3 file:"),
                                    dontSendNotification);
        }

        loadButton.setButtonText (TRANS ("Change instrument"));
        loadButton.setVisible (host.isLoaded());   // when empty, the body lists the choices
        removeButton.setVisible (host.isLoaded());
        testButton.setVisible (host.isLoaded());
        freezeButton.setVisible (host.isLoaded());
        loadButton.setEnabled (! frozen);          // locked while frozen
        removeButton.setEnabled (! frozen);
        freezeButton.setButtonText (frozen ? TRANS ("Unfreeze") : TRANS ("Freeze"));
        styleButton (freezeButton, frozen ? SC::yellow : SC::panelHi, frozen ? SC::onYellow : SC::cyan);
        frozenLabel.setVisible (frozen && host.isLoaded());
        emptyLabel.setVisible (! host.isLoaded());
        updateSize();
        resized();   // header layout depends on which buttons are visible
        timerCallback();
    }

    void updateSize()
    {
        int w = minW, bodyH = jmax (emptyH, 70 + choiceButtons.size() * (choiceH + 8));
        if (host.isFrozen())
            bodyH = frozenH;
        else if (editor != nullptr)
        {
            w = jmax (minW, editor->getWidth());
            bodyH = editor->getHeight();
        }
        setSize (w, headerH + bodyH + keyboardH + hintH);
    }

    void componentMovedOrResized (Component&, bool, bool wasResized) override
    {
        if (wasResized)
            updateSize();
    }

    void timerCallback() override
    {
        if (auto* ck = ComputerKeyboard::getActive())
        {
            const bool on = ck->isEnabled();
            hintLabel.setText (on ? TRANS ("Play from your MIDI keyboard, or your computer keys on any tab: A W S E D F T G Y H U J K O L P (")
                                        + ck->describeRange() + TRANS ("). Z / X move an octave.")
                                  : TRANS ("Computer keys are off, so you can type in the instrument's own boxes. Your MIDI keyboard still plays."),
                               dontSendNotification);
            keysButton.setButtonText (on ? TRANS ("Computer keys: ON") : TRANS ("Computer keys: OFF"));
            keysButton.setColour (TextButton::buttonColourId, on ? SC::cyan : SC::panelHi);
            keysButton.setColour (TextButton::textColourOffId, on ? SC::onCyan : SC::muted);
        }

        if (! host.isLoaded())
        {
            cpuLabel.setText ({}, dontSendNotification);
            levelLabel.setText ({}, dontSendNotification);
            return;
        }

        auto peak = host.getAndResetPeak();
        if (peak < 0.0005f)
        {
            levelLabel.setColour (Label::textColourId, SC::muted);
            levelLabel.setText (TRANS ("OUT silent"), dontSendNotification);
        }
        else
        {
            auto db = roundToInt (Decibels::gainToDecibels (peak));
            levelLabel.setColour (Label::textColourId, db >= 0 ? SC::red : SC::cyan);
            levelLabel.setText ("OUT " + String (db) + " dB" + (db >= 0 ? "  CLIP" : ""), dontSendNotification);
        }

        auto load = roundToInt (host.getCpuLoad() * 100.0f);
        smoothed = jmax (load, (smoothed * 3 + load) / 4);   // rise fast, fall slowly
        Colour c = smoothed < 50 ? SC::muted : smoothed < 80 ? SC::yellow : SC::red;
        String text = "CPU " + String (smoothed) + "%";
        if (host.isFrozen() && host.getFreezeDropouts() > 0)
        {
            text << "  " << host.getFreezeDropouts() << " drop" << (host.getFreezeDropouts() == 1 ? "" : "s");
            c = SC::red;
        }
        else if (smoothed >= 80)
            text << (host.isFrozen() ? "" : "  - try Freeze");
        cpuLabel.setColour (Label::textColourId, c);
        cpuLabel.setText (text, dontSendNotification);
    }

    void paint (Graphics& g) override
    {
        Sonicgunk::fillBackground (g, getLocalBounds());
        g.setColour (SC::panel);
        g.fillRect (getLocalBounds().removeFromTop (headerH));
        g.setColour (SC::rule);
        g.fillRect (0, headerH - 1, getWidth(), 1);
    }

    void resized() override
    {
        auto area = getLocalBounds();

        auto header = area.removeFromTop (headerH).reduced (14, 10);
        removeButton.setBounds (header.removeFromRight (90));
        header.removeFromRight (8);
        loadButton.setBounds (header.removeFromRight (170));
        header.removeFromRight (8);
        if (testButton.isVisible())
        {
            testButton.setBounds (header.removeFromRight (110));
            header.removeFromRight (8);
        }
        if (freezeButton.isVisible())
        {
            freezeButton.setBounds (header.removeFromRight (100));
            header.removeFromRight (8);
        }
        auto meters = header.removeFromRight (150);
        cpuLabel.setBounds (meters.removeFromTop (meters.getHeight() / 2));
        levelLabel.setBounds (meters);
        nameLabel.setBounds (header);

        auto hintRow = area.removeFromBottom (hintH).reduced (12, 0);
        if (keysButton.isVisible())
        {
            keysButton.setBounds (hintRow.removeFromRight (180).reduced (0, 2));
            hintRow.removeFromRight (10);
        }
        hintLabel.setBounds (hintRow);
        keyboard.setBounds (area.removeFromBottom (keyboardH));

        if (editor != nullptr)
            editor->setTopLeftPosition (area.getX() + (area.getWidth() - editor->getWidth()) / 2, area.getY());
        frozenLabel.setBounds (area.reduced (40, 20));
        auto body = area.reduced (30, 14);
        emptyLabel.setBounds (body.removeFromTop (40));
        body.removeFromTop (8);
        for (auto* b : choiceButtons)
        {
            b->setBounds (body.removeFromTop (choiceH).withSizeKeepingCentre (jmin (360, body.getWidth()), choiceH));
            body.removeFromTop (8);
        }
    }

    static constexpr int maxChoices = 8;
    static constexpr int choiceH = 40;
    OwnedArray<TextButton> choiceButtons;

    InstrumentHost& host;
    Sonicgunk::LookAndFeel lnf;
    Label nameLabel, cpuLabel, levelLabel, emptyLabel, hintLabel, frozenLabel;
    TextButton loadButton { "Load instrument" }, removeButton { "Remove" }, testButton { "Test sound" }, freezeButton { "Freeze" }, keysButton { "Computer keys: ON" };
    MidiKeyboardComponent keyboard;
    std::unique_ptr<AudioProcessorEditor> editor;
    std::unique_ptr<FileChooser> chooser;
    Array<File> installed;
    int smoothed = 0;
};

//==============================================================================
InstrumentWindow::InstrumentWindow (InstrumentHost& h)
    : DocumentWindow (TRANS ("Sonicgunk 2033 - Instrument"), SC::bg, DocumentWindow::closeButton | DocumentWindow::minimiseButton),
      host (h)
{
    setUsingNativeTitleBar (true);
    panel = std::make_unique<Panel> (host);
    setContentNonOwned (panel.get(), true);
    setResizable (false, false);
    centreWithSize (getWidth(), getHeight());
}

InstrumentWindow::~InstrumentWindow()
{
    clearContentComponent();
    panel.reset();
}

std::unique_ptr<Component> InstrumentWindow::createPanel (InstrumentHost& h)
{
    return std::make_unique<Panel> (h);
}

void InstrumentWindow::closeButtonPressed()
{
    // keep the instrument playing; just hide the window
    setVisible (false);
}

void InstrumentWindow::showAndPick()
{
    // when nothing is loaded the window itself lists the installed instruments
    setVisible (true);
    toFront (true);
}
