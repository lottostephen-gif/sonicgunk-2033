// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"

// The DRUMS tab: the built-in drum machine's step grid, patterns and kit.
namespace DrumsPanel
{
    std::unique_ptr<Component> create (SonobusAudioProcessor& processor);
}
