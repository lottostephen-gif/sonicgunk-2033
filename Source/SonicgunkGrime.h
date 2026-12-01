// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonicgunkLookAndFeel.h"

// Extra paperback colours for hardware-style panels (brass hulls, rust, dusty
// teal, pool pink, cream paper). The grime itself is in SonicgunkLookAndFeel.h.
namespace Sonicgunk
{
    namespace Print
    {
        const juce::Colour space     { 0xff0b0d16 };
        const juce::Colour hull      { 0xffa88b52 };
        const juce::Colour hullLight { 0xffc9ad6e };
        const juce::Colour hullDark  { 0xff6f5932 };
        const juce::Colour inkDark   { 0xff241c12 };
        const juce::Colour cream     { 0xffefe3c2 };
        const juce::Colour well      { 0xff1c1712 };
        const juce::Colour rust      { 0xffc4552d };
        const juce::Colour orange    { 0xffd9813b };
        const juce::Colour ochre     { 0xffe0b54a };
        const juce::Colour teal      { 0xff5f9ea0 };
        const juce::Colour sea       { 0xff86bfb2 };
        const juce::Colour pink      { 0xffe0608a };
        const juce::Colour violet    { 0xffb06fb0 };
        const juce::Colour coral     { 0xffe88a6a };
        const juce::Colour amber     { 0xffffb347 };
    }

    namespace Grime
    {
        // Riveted hull plate with seams, scuffs and grime.
        inline void drawHullPlate (juce::Graphics& g, juce::Rectangle<float> r, float cut, juce::Colour base, int seed = 0)
        {
            using namespace juce;
            auto p = clippedRect (r, cut);
            g.setGradientFill (ColourGradient (base.brighter (0.18f), r.getX(), r.getY(),
                                               base.darker (0.35f), r.getX(), r.getBottom(), false));
            g.fillPath (p);

            {
                Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (p);
                // panel seams
                Random rnd (seed + 7);
                g.setColour (base.darker (0.6f).withAlpha (0.55f));
                float x = r.getX() + 120.0f + rnd.nextFloat() * 160.0f;
                while (x < r.getRight() - 60.0f)
                {
                    g.fillRect (x, r.getY(), 1.2f, r.getHeight());
                    x += 220.0f + rnd.nextFloat() * 260.0f;
                }
                // rivets along the top and bottom
                for (float rx = r.getX() + 14.0f; rx < r.getRight() - 10.0f; rx += 46.0f)
                    for (float ry : { r.getY() + 7.0f, r.getBottom() - 9.0f })
                    {
                        g.setColour (base.darker (0.7f).withAlpha (0.8f));
                        g.fillEllipse (rx - 2.2f, ry - 2.2f, 4.4f, 4.4f);
                        g.setColour (base.brighter (0.5f).withAlpha (0.5f));
                        g.fillEllipse (rx - 1.6f, ry - 1.8f, 2.2f, 2.0f);
                    }
            }

            apply (g, p, 0.9f, { seed * 37, seed * 91 });
            wearEdges (g, p, r);
            g.setColour (base.darker (0.8f));
            g.strokePath (p, PathStrokeType (1.2f));
        }
    }
}
