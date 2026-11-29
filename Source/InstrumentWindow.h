// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "InstrumentHost.h"
#include "SonicgunkLookAndFeel.h"

// Window for the built-in instrument: pick a VST3, see its own interface, watch
// its CPU use, and play it from the on-screen keyboard or the computer keys.
class InstrumentWindow : public DocumentWindow
{
public:
    explicit InstrumentWindow (InstrumentHost& host);
    ~InstrumentWindow() override;

    void closeButtonPressed() override;

    // Shows the window, opening the instrument picker if nothing is loaded yet.
    void showAndPick();

    // The window's content on its own, for the main window's Instrument tab.
    static std::unique_ptr<Component> createPanel (InstrumentHost& host);

private:
    class Panel;
    std::unique_ptr<Panel> panel;
    InstrumentHost& host;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InstrumentWindow)
};
