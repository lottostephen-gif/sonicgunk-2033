// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "SonicgunkLookAndFeel.h"

// The Studio: arrange a song from everyone's loops, live. Sections run left to
// right; each row is one player's loop track; lit cells play in that section.
// The arrangement is shared with the whole jam and plays on the shared bar grid.
class StudioWindow : public DocumentWindow
{
public:
    explicit StudioWindow (SonobusAudioProcessor& proc);
    ~StudioWindow() override;

    void closeButtonPressed() override   { setVisible (false); }
    void showAndFocus();

    // The window's content on its own, for the main window's Studio tab.
    static std::unique_ptr<Component> createPanel (SonobusAudioProcessor& proc);

private:
    class Panel;
    std::unique_ptr<Panel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioWindow)
};
