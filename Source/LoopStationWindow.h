// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "SonicgunkLookAndFeel.h"

// The Loop Station: the jam's shared tempo at the top, four loop tracks below.
class LoopStationWindow : public DocumentWindow
{
public:
    explicit LoopStationWindow (SonobusAudioProcessor& proc);
    ~LoopStationWindow() override;

    void closeButtonPressed() override   { setVisible (false); }   // loops keep playing
    void showAndFocus();

    // The window's content on its own, for the main window's Loops tab.
    static std::unique_ptr<Component> createPanel (SonobusAudioProcessor& proc);

private:
    class Panel;
    std::unique_ptr<Panel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopStationWindow)
};
