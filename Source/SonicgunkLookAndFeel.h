// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>

// The Sonicgunk 2033 neon street-tech look: near-black panels, acid yellow for
// primary actions and active state, cyan for secondary/info, hot red for warnings.
// Panels and buttons have angled clipped corners.
namespace Sonicgunk
{
    namespace Colours
    {
        const juce::Colour bg       { 0xff07080c };
        const juce::Colour panel    { 0xff10121a };
        const juce::Colour panelHi  { 0xff161a26 };
        const juce::Colour ink      { 0xffe9f1f5 };
        const juce::Colour muted    { 0xff8b97a3 };
        const juce::Colour rule     { 0xff262b38 };
        const juce::Colour yellow   { 0xfff3e600 };
        const juce::Colour cyan     { 0xff00e5ff };
        const juce::Colour red      { 0xffff1f4f };
        const juce::Colour onYellow { 0xff0a0a00 };
        const juce::Colour onCyan   { 0xff041014 };
    }

    // Interim fonts until Rajdhani / Chakra Petch are embedded: Bahnschrift ships
    // with Windows 10/11 and has the same condensed, technical feel.
    inline juce::Font headingFont (float height)
    {
        return juce::Font ("Bahnschrift", height, juce::Font::bold);
    }

    inline juce::Font uiFont (float height, bool bold = false)
    {
        return juce::Font ("Bahnschrift", height, bold ? juce::Font::bold : juce::Font::plain);
    }

    // Rectangle with the top-right and bottom-left corners cut off.
    inline juce::Path clippedRect (juce::Rectangle<float> r, float cut)
    {
        cut = juce::jmin (cut, r.getWidth() * 0.5f, r.getHeight() * 0.5f);
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getY());
        p.lineTo (r.getRight() - cut, r.getY());
        p.lineTo (r.getRight(), r.getY() + cut);
        p.lineTo (r.getRight(), r.getBottom());
        p.lineTo (r.getX() + cut, r.getBottom());
        p.lineTo (r.getX(), r.getBottom() - cut);
        p.closeSubPath();
        return p;
    }

    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, float cut = 16.0f)
    {
        auto p = clippedRect (r, cut);
        g.setGradientFill (juce::ColourGradient (Colours::panelHi, r.getX(), r.getY(),
                                                 Colours::panel, r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (Colours::rule);
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (accent);
        g.fillRect (r.withWidth (3.0f).reduced (0.0f, cut));
    }

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            using namespace juce;
            setColour (ResizableWindow::backgroundColourId, Colours::bg);
            setColour (TextButton::buttonColourId, Colours::cyan);
            setColour (TextButton::buttonOnColourId, Colours::yellow);
            setColour (TextButton::textColourOffId, Colours::onCyan);
            setColour (TextButton::textColourOnId, Colours::onYellow);
            setColour (Label::textColourId, Colours::ink);
            setColour (TextEditor::backgroundColourId, Colour (0xff000000));
            setColour (TextEditor::textColourId, Colours::ink);
            setColour (TextEditor::outlineColourId, Colours::rule);
            setColour (TextEditor::focusedOutlineColourId, Colours::cyan);
            setColour (TextEditor::highlightColourId, Colours::cyan.withAlpha (0.35f));
            setColour (CaretComponent::caretColourId, Colours::yellow);
            setColour (ToggleButton::textColourId, Colours::ink);
            setColour (ToggleButton::tickColourId, Colours::yellow);
            setColour (ToggleButton::tickDisabledColourId, Colours::muted);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
        {
            return uiFont (juce::jlimit (14.0f, 26.0f, buttonHeight * 0.42f), true);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& backgroundColour,
                                   bool highlighted, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            auto cut = juce::jmin (14.0f, r.getHeight() * 0.3f);
            auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : backgroundColour;
            if (! b.isEnabled())   c = Colours::rule;
            else if (down)         c = c.darker (0.25f);
            else if (highlighted)  c = c.brighter (0.15f);

            auto p = clippedRect (r, cut);
            g.setColour (c);
            g.fillPath (p);

            if (b.hasKeyboardFocus (false))
            {
                g.setColour (Colours::red);
                g.strokePath (clippedRect (r.reduced (1.5f), cut), juce::PathStrokeType (2.5f));
            }
        }

        void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
        {
            g.setColour (ed.findColour (juce::TextEditor::backgroundColourId));
            g.fillPath (clippedRect ({ 0.0f, 0.0f, (float) w, (float) h }, 10.0f));
        }

        void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
        {
            auto focused = ed.hasKeyboardFocus (true) && ! ed.isReadOnly();
            g.setColour (ed.findColour (focused ? juce::TextEditor::focusedOutlineColourId
                                                : juce::TextEditor::outlineColourId));
            g.strokePath (clippedRect ({ 0.5f, 0.5f, w - 1.0f, h - 1.0f }, 10.0f),
                          juce::PathStrokeType (focused ? 2.0f : 1.0f));
        }
    };
}
