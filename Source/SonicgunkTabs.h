// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonicgunkLookAndFeel.h"

// The main window's tab bar: JAM | INSTRUMENT | DRUMS | LOOPS | STUDIO | SONGS | ADVANCED | HELP, with
// Chat and Audio setup buttons on the right.
class SonicgunkTabBar : public Component, private Timer
{
public:
    enum Tab { jam = 0, instrument, drums, loops, studio, songs, advanced, help, numTabs };

    SonicgunkTabBar()
    {
        setLookAndFeel (&lnf);
        static const char* names[] = { "JAM", "INSTRUMENT", "DRUMS", "LOOPS", "STUDIO", "SONGS", "ADVANCED", "HELP" };
        for (int i = 0; i < numTabs; ++i)
        {
            auto* b = tabs.add (new TextButton (names[i]));
            b->setRadioGroupId (4711);
            b->setClickingTogglesState (true);
            b->onClick = [this, i] { if (onTabSelected) onTabSelected (i); };
            style (*b, false);
            addAndMakeVisible (b);
        }

        chatButton.onClick = [this] { if (onChat) onChat(); };
        addAndMakeVisible (chatButton);
        audioButton.onClick = [this] { if (onAudioSetup) onAudioSetup(); };
        setButton (audioButton, Sonicgunk::Colours::panelHi, Sonicgunk::Colours::cyan);
        addAndMakeVisible (audioButton);

        setCurrentTab (jam);
        startTimerHz (4);
    }

    ~SonicgunkTabBar() override   { setLookAndFeel (nullptr); }

    std::function<void (int)> onTabSelected;
    std::function<void()> onChat, onAudioSetup;
    std::function<bool()> isChatOpen, hasUnreadChat;

    void setCurrentTab (int t)
    {
        current = t;
        for (int i = 0; i < tabs.size(); ++i)
        {
            tabs[i]->setToggleState (i == t, dontSendNotification);
            style (*tabs[i], i == t);
        }
    }

    int getCurrentTab() const   { return current; }

    void paint (Graphics& g) override
    {
        g.fillAll (Sonicgunk::Colours::panel);
        Sonicgunk::Grime::apply (g, getLocalBounds().toFloat(), 0.9f, { 5, 11 });
        g.setColour (Sonicgunk::Colours::rule);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
        g.setColour (juce::Colour (0x10fff4dc));
        g.fillRect (0, 0, getWidth(), 1);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 6);
        audioButton.setBounds (r.removeFromRight (120));
        r.removeFromRight (8);
        chatButton.setBounds (r.removeFromRight (120));
        r.removeFromRight (16);
        const int w = jmin (136, r.getWidth() / numTabs);
        for (auto* b : tabs)
        {
            b->setBounds (r.removeFromLeft (w - 6));
            r.removeFromLeft (6);
        }
    }

private:
    static void setButton (TextButton& b, Colour bg, Colour text)
    {
        b.setColour (TextButton::buttonColourId, bg);
        b.setColour (TextButton::buttonOnColourId, bg);
        b.setColour (TextButton::textColourOffId, text);
        b.setColour (TextButton::textColourOnId, text);
    }

    static void style (TextButton& b, bool selected)
    {
        setButton (b, selected ? Sonicgunk::Colours::yellow : Sonicgunk::Colours::panelHi,
                      selected ? Sonicgunk::Colours::onYellow : Sonicgunk::Colours::ink);
    }

    void timerCallback() override
    {
        const bool open = isChatOpen && isChatOpen();
        const bool unread = ! open && hasUnreadChat && hasUnreadChat();
        chatButton.setButtonText (open ? TRANS ("Close chat") : unread ? TRANS ("Chat (new)") : TRANS ("Chat"));
        setButton (chatButton, unread ? Sonicgunk::Colours::yellow : Sonicgunk::Colours::panelHi,
                               unread ? Sonicgunk::Colours::onYellow : Sonicgunk::Colours::cyan);
    }

    Sonicgunk::LookAndFeel lnf;
    OwnedArray<TextButton> tabs;
    TextButton chatButton { "Chat" }, audioButton { "Audio setup" };
    int current = jam;
};

//==============================================================================
// A tab's page: either fills the page, or shows fixed-size content centred, with
// scroll bars when it's bigger than the page (a big plugin editor, say).
class SonicgunkTabPage : public Component, private ComponentListener
{
public:
    SonicgunkTabPage (std::unique_ptr<Component> c, bool fillPage)
        : content (std::move (c)), fill (fillPage)
    {
        setOpaque (true);
        if (fill)
        {
            addAndMakeVisible (*content);
        }
        else
        {
            holder.addAndMakeVisible (*content);
            viewport.setViewedComponent (&holder, false);
            viewport.setScrollBarsShown (true, true);
            addAndMakeVisible (viewport);
            content->addComponentListener (this);
        }
    }

    ~SonicgunkTabPage() override
    {
        if (! fill)
            content->removeComponentListener (this);
    }

    Component& getContent()   { return *content; }

    void paint (Graphics& g) override   { Sonicgunk::fillBackground (g, getLocalBounds()); }

    void resized() override
    {
        if (fill)
            content->setBounds (getLocalBounds());
        else
        {
            viewport.setBounds (getLocalBounds());
            layoutHolder();
        }
    }

private:
    void componentMovedOrResized (Component&, bool, bool wasResized) override
    {
        if (wasResized && ! inLayout)
            layoutHolder();
    }

    void layoutHolder()
    {
        inLayout = true;
        const int vw = viewport.getMaximumVisibleWidth(), vh = viewport.getMaximumVisibleHeight();
        const int cw = content->getWidth(), ch = content->getHeight();
        holder.setSize (jmax (vw, cw), jmax (vh, ch));
        content->setTopLeftPosition ((holder.getWidth() - cw) / 2, jmax (0, (holder.getHeight() - ch) / 2));
        inLayout = false;
    }

    std::unique_ptr<Component> content;
    bool fill;
    Component holder;     // declared before the viewport that shows it, so it outlives it
    Viewport viewport;
    bool inLayout = false;
};
