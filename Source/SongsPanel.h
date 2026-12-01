// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"

// The SONGS tab: the jam's setlist on the left, the current song's chord chart on
// the right. The chart follows the song as it plays (the current bar lights up on
// everyone's screen). Click a bar to type its chord.
namespace SongsPanel
{
    std::unique_ptr<Component> create (SonobusAudioProcessor& processor);
}
