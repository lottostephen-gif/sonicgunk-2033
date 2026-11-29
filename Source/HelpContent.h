// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>

// The built-in guide shown on the HELP tab: short how-to articles about the app
// and about patching the Cardinal modular synth. Plain text; a line starting with
// "# " is a heading, "- " a bullet, "1. " a numbered step.
struct HelpArticle
{
    String section;    // e.g. "Jamming", "Cardinal"
    String title;
    String keywords;   // extra words people might search for
    String body;
};

const Array<HelpArticle>& getHelpArticles();
