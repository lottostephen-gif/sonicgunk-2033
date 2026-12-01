// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>

// The Sonicgunk 2033 look: battered hardware from a 1970s sci-fi paperback. Deep
// space behind warm, scuffed panels; saffron for primary actions and active state,
// faded teal for secondary/info, rust red for warnings. Everything is a bit used:
// grime rubbed into panels and keys, paint worn off the edges. Panels and buttons
// have angled clipped corners.
namespace Sonicgunk
{
    namespace Colours
    {
        // (names kept from the neon days: "yellow" is now saffron, "cyan" faded teal)
        const juce::Colour bg       { 0xff0d0e14 };
        const juce::Colour panel    { 0xff19150f };
        const juce::Colour panelHi  { 0xff251f17 };
        const juce::Colour ink      { 0xffece0c0 };
        const juce::Colour muted    { 0xff9c907a };
        const juce::Colour rule     { 0xff3a3127 };
        const juce::Colour yellow   { 0xfff2b13a };
        const juce::Colour cyan     { 0xff6cc3bd };
        const juce::Colour red      { 0xffd9472f };
        const juce::Colour onYellow { 0xff241c12 };
        const juce::Colour onCyan   { 0xff0f1b1a };
    }

    // Embedded fonts (SIL Open Font License 1.1, see fonts/OFL-*.txt):
    // Rajdhani Bold for headings, Chakra Petch Regular / SemiBold for UI text.
    // The typefaces are created once and shared.
    //
    // Both fonts have very tall line metrics (Rajdhani covers Devanagari, Chakra Petch
    // covers Thai), and JUCE sizes a font by its full line height, so their Latin
    // letters come out about half the size of a typical font. Each typeface gets a
    // scale factor that makes a capital letter 70% of the requested height.
    struct EmbeddedFace
    {
        juce::Typeface::Ptr typeface;
        float scale = 1.0f;

        EmbeddedFace (const void* data, int size)
            : typeface (juce::Typeface::createSystemTypefaceFor (data, (size_t) size))
        {
            juce::GlyphArrangement ga;
            ga.addLineOfText (juce::Font (typeface).withHeight (100.0f), "H", 0.0f, 0.0f);
            juce::Path outline;   // ink of the letter, not its line box
            ga.createPath (outline);
            auto capHeight = outline.getBounds().getHeight();
            if (capHeight > 1.0f)
                scale = 70.0f / capHeight;
        }

        juce::Font withHeight (float height) const   { return juce::Font (typeface).withHeight (height * scale); }
    };

    inline juce::Font headingFont (float height)
    {
        static const EmbeddedFace face (BinaryData::RajdhaniBold_ttf, BinaryData::RajdhaniBold_ttfSize);
        return face.withHeight (height);
    }

    inline juce::Font uiFont (float height, bool bold = false)
    {
        static const EmbeddedFace regular (BinaryData::ChakraPetchRegular_ttf, BinaryData::ChakraPetchRegular_ttfSize);
        static const EmbeddedFace semibold (BinaryData::ChakraPetchSemiBold_ttf, BinaryData::ChakraPetchSemiBold_ttfSize);
        return (bold ? semibold : regular).withHeight (height);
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

    //==========================================================================
    // Grime: a seamless tile of specks, scratches and stains, rubbed into surfaces.
    namespace Grime
    {
        inline const juce::Image& tile()
        {
            static const juce::Image img = []
            {
                using namespace juce;
                constexpr int size = 256;
                Image im (Image::ARGB, size, size, true);
                Graphics g (im);
                Random r (2033);

                // everything is drawn nine times, shifted by a tile, so the edges wrap
                auto wrapped = [&] (const std::function<void (float, float)>& draw)
                {
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                            draw ((float) (dx * size), (float) (dy * size));
                };

                for (int i = 0; i < 12; ++i)   // stains
                {
                    const float x = r.nextFloat() * size, y = r.nextFloat() * size;
                    const float rad = 20.0f + r.nextFloat() * 60.0f;
                    const auto c = Colour (0xff1a1006).withAlpha (0.05f + r.nextFloat() * 0.10f);
                    wrapped ([&] (float ox, float oy)
                    {
                        g.setGradientFill (ColourGradient (c, x + ox, y + oy, c.withAlpha (0.0f), x + ox + rad, y + oy, true));
                        g.fillEllipse (x + ox - rad, y + oy - rad, rad * 2, rad * 2);
                    });
                }

                for (int i = 0; i < 2200; ++i)   // specks of dirt and chipped paint
                {
                    const float x = r.nextFloat() * size, y = r.nextFloat() * size;
                    const float d = 0.5f + r.nextFloat() * r.nextFloat() * 2.2f;
                    const bool light = r.nextFloat() < 0.3f;
                    g.setColour (light ? Colour (0xfffff4dc).withAlpha (0.04f + r.nextFloat() * 0.10f)
                                       : Colour (0xff000000).withAlpha (0.06f + r.nextFloat() * 0.22f));
                    wrapped ([&] (float ox, float oy) { g.fillEllipse (x + ox, y + oy, d, d); });
                }

                for (int i = 0; i < 30; ++i)   // scratches
                {
                    const float x = r.nextFloat() * size, y = r.nextFloat() * size;
                    const float len = 8.0f + r.nextFloat() * 80.0f;
                    const float a = (r.nextFloat() < 0.6f ? (r.nextFloat() - 0.5f) * 0.5f : r.nextFloat() * 3.14f);
                    const bool light = r.nextFloat() < 0.65f;
                    g.setColour (light ? Colour (0xfffff4dc).withAlpha (0.05f + r.nextFloat() * 0.12f)
                                       : Colour (0xff000000).withAlpha (0.10f + r.nextFloat() * 0.15f));
                    const float w = 0.5f + r.nextFloat() * 0.8f;
                    wrapped ([&] (float ox, float oy)
                    {
                        g.drawLine (x + ox, y + oy, x + ox + std::cos (a) * len, y + oy + std::sin (a) * len, w);
                    });
                }
                return im;
            }();
            return img;
        }

        // A bigger, softer tile for whole page backgrounds: dust, faint stars and
        // broad stains, no long scratches (they make the repeat easy to spot).
        inline const juce::Image& dustTile()
        {
            static const juce::Image img = []
            {
                using namespace juce;
                constexpr int size = 512;
                Image im (Image::ARGB, size, size, true);
                Graphics g (im);
                Random r (1977);
                auto wrapped = [&] (const std::function<void (float, float)>& draw)
                {
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                            draw ((float) (dx * size), (float) (dy * size));
                };
                for (int i = 0; i < 18; ++i)   // broad stains
                {
                    const float x = r.nextFloat() * size, y = r.nextFloat() * size;
                    const float rad = 50.0f + r.nextFloat() * 140.0f;
                    const auto c = (r.nextFloat() < 0.7f ? Colour (0xff000000) : Colour (0xff3a2614)).withAlpha (0.08f + r.nextFloat() * 0.12f);
                    wrapped ([&] (float ox, float oy)
                    {
                        g.setGradientFill (ColourGradient (c, x + ox, y + oy, c.withAlpha (0.0f), x + ox + rad, y + oy, true));
                        g.fillEllipse (x + ox - rad, y + oy - rad, rad * 2, rad * 2);
                    });
                }
                for (int i = 0; i < 5000; ++i)   // dust, and the odd star
                {
                    const float x = r.nextFloat() * size, y = r.nextFloat() * size;
                    const bool light = r.nextFloat() < 0.25f;
                    const float d = light ? 0.6f + r.nextFloat() * r.nextFloat() * 1.8f : 0.5f + r.nextFloat() * 1.6f;
                    g.setColour (light ? Colour (0xfffff4dc).withAlpha (0.03f + r.nextFloat() * r.nextFloat() * 0.35f)
                                       : Colour (0xff000000).withAlpha (0.08f + r.nextFloat() * 0.2f));
                    wrapped ([&] (float ox, float oy) { g.fillEllipse (x + ox, y + oy, d, d); });
                }
                for (int i = 0; i < 10; ++i)   // a few faint hairline scratches
                {
                    const float x = r.nextFloat() * size, y = r.nextFloat() * size;
                    const float len = 6.0f + r.nextFloat() * 30.0f, a = r.nextFloat() * 3.14f;
                    g.setColour (Colour (0xfffff4dc).withAlpha (0.03f + r.nextFloat() * 0.05f));
                    wrapped ([&] (float ox, float oy)
                    {
                        g.drawLine (x + ox, y + oy, x + ox + std::cos (a) * len, y + oy + std::sin (a) * len, 0.6f);
                    });
                }
                return im;
            }();
            return img;
        }

        // Rubs the grime into a shape. amount 0..1.
        inline void apply (juce::Graphics& g, const juce::Path& area, float amount, juce::Point<int> offset = {})
        {
            juce::Graphics::ScopedSaveState s (g);
            g.setTiledImageFill (tile(), offset.x, offset.y, juce::jlimit (0.0f, 1.0f, amount));
            g.fillPath (area);
        }

        inline void apply (juce::Graphics& g, juce::Rectangle<float> area, float amount, juce::Point<int> offset = {})
        {
            juce::Graphics::ScopedSaveState s (g);
            g.setTiledImageFill (tile(), offset.x, offset.y, juce::jlimit (0.0f, 1.0f, amount));
            g.fillRect (area);
        }

        // Paint worn off a shape's edges: a light rub along the outline, dirt
        // gathered towards the bottom.
        inline void wearEdges (juce::Graphics& g, const juce::Path& shape, juce::Rectangle<float> r, float dirt = 0.25f)
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (shape);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x00000000), r.getX(), r.getCentreY(),
                                                     juce::Colour (0xff000000).withAlpha (dirt), r.getX(), r.getBottom(), false));
            g.fillPath (shape);
            g.setColour (juce::Colour (0x1cfff4dc));
            g.strokePath (shape, juce::PathStrokeType (3.0f));
        }
    }

    // A page background: deep space with a warm haze and grime.
    inline void fillBackground (juce::Graphics& g, juce::Rectangle<int> area)
    {
        auto r = area.toFloat();
        g.setColour (Colours::bg);
        g.fillRect (area);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x1ad9813b), r.getRight(), r.getY(),
                                                 juce::Colour (0x00d9813b), r.getRight() - r.getWidth() * 0.6f, r.getY() + r.getHeight() * 0.6f, true));
        g.fillRect (area);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x14e0608a), r.getX(), r.getBottom(),
                                                 juce::Colour (0x00e0608a), r.getX() + r.getWidth() * 0.45f, r.getBottom() - r.getHeight() * 0.5f, true));
        g.fillRect (area);
        juce::Graphics::ScopedSaveState s (g);
        g.setTiledImageFill (Grime::dustTile(), 0, 0, 0.9f);
        g.fillRect (area);
    }

    // Faint stars and a big halftone-printed planet, like an old paperback cover.
    inline void drawSpaceBackdrop (juce::Graphics& g, juce::Rectangle<float> all, juce::Point<float> planetCentre, float planetRadius,
                                   juce::Colour planetLit, juce::Colour planetDark)
    {
        using namespace juce;
        Random rnd (33);
        const int stars = (int) (all.getWidth() * all.getHeight() / 9000.0f);
        for (int i = 0; i < stars; ++i)
        {
            const float x = all.getX() + rnd.nextFloat() * all.getWidth(), y = all.getY() + rnd.nextFloat() * all.getHeight();
            const float d = 0.6f + rnd.nextFloat() * rnd.nextFloat() * 2.0f;
            g.setColour (Colours::ink.withAlpha (0.1f + rnd.nextFloat() * 0.45f));
            g.fillEllipse (x, y, d, d);
        }
        auto planet = juce::Rectangle<float> (planetRadius * 2, planetRadius * 2).withCentre (planetCentre);
        g.setGradientFill (ColourGradient (planetLit, planetCentre.x - planetRadius * 0.45f, planetCentre.y - planetRadius * 0.5f,
                                           planetDark, planetCentre.x + planetRadius * 0.4f, planetCentre.y + planetRadius * 0.5f, false));
        g.fillEllipse (planet);

        // halftone dots, like a cheap print
        Graphics::ScopedSaveState ss (g);
        Path pp;
        pp.addEllipse (planet);
        g.reduceClipRegion (pp);
        g.setColour (Colours::bg.withAlpha (0.35f));
        const auto clip = g.getClipBounds().toFloat();
        const float startY = std::floor (clip.getY() / 7.0f) * 7.0f;
        for (float y = startY; y < clip.getBottom(); y += 7.0f)
        {
            const float startX = std::floor (clip.getX() / 7.0f) * 7.0f + ((int) (y / 7.0f) % 2) * 3.5f;
            for (float x = startX; x < clip.getRight(); x += 7.0f)
                g.fillEllipse (x, y, 2.4f, 2.4f);
        }
    }

    // A scuffed panel: warm dark plate, a chipped accent stripe, grime and worn edges.
    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, float cut = 16.0f)
    {
        auto p = clippedRect (r, cut);
        g.setGradientFill (juce::ColourGradient (Colours::panelHi, r.getX(), r.getY(),
                                                 Colours::panel, r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour (accent);
        g.fillRect (r.withWidth (4.0f).reduced (0.0f, cut));
        {
            // big panels mostly get the soft dust, so the scratch tile's repeat doesn't show
            const bool big = r.getWidth() * r.getHeight() > 250000.0f;
            juce::Graphics::ScopedSaveState s (g);
            g.setTiledImageFill (Grime::dustTile(), (int) r.getX(), (int) r.getY(), 0.8f);
            g.fillPath (p);
            Grime::apply (g, p, big ? 0.35f : 0.85f, { (int) r.getX() * 3, (int) r.getY() * 7 });
        }
        Grime::wearEdges (g, p, r);
        g.setColour (Colours::rule);
        g.strokePath (p, juce::PathStrokeType (1.0f));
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
            setColour (TextEditor::backgroundColourId, Colour (0xff0b0907));
            setColour (TextEditor::textColourId, Colours::ink);
            setColour (TextEditor::outlineColourId, Colours::rule);
            setColour (TextEditor::focusedOutlineColourId, Colours::cyan);
            setColour (TextEditor::highlightColourId, Colours::cyan.withAlpha (0.35f));
            setColour (CaretComponent::caretColourId, Colours::yellow);
            setColour (ToggleButton::textColourId, Colours::ink);
            setColour (ToggleButton::tickColourId, Colours::yellow);
            setColour (ToggleButton::tickDisabledColourId, Colours::muted);
            setColour (AlertWindow::backgroundColourId, Colours::panel);
            setColour (AlertWindow::textColourId, Colours::ink);
            setColour (AlertWindow::outlineColourId, Colours::cyan);
            setColour (PopupMenu::backgroundColourId, Colours::panel);
            setColour (PopupMenu::textColourId, Colours::ink);
            setColour (PopupMenu::headerTextColourId, Colours::yellow);
            setColour (PopupMenu::highlightedBackgroundColourId, Colours::yellow);
            setColour (PopupMenu::highlightedTextColourId, Colours::onYellow);
            setColour (ListBox::backgroundColourId, Colours::panel);
            setColour (ScrollBar::thumbColourId, Colours::rule.brighter (0.4f));
            setColour (Slider::thumbColourId, Colours::yellow);
            setColour (Slider::trackColourId, Colours::rule);
            setColour (ComboBox::backgroundColourId, Colours::panelHi);
            setColour (ComboBox::textColourId, Colours::ink);
            setColour (ComboBox::outlineColourId, Colours::rule);
            setColour (ComboBox::arrowColourId, Colours::yellow);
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

            // a worn key: darker lip underneath, grime, paint rubbed off the edges
            g.setColour (c.darker (0.7f));
            g.fillPath (clippedRect (r, cut));
            const float press = down ? 1.0f : 0.0f;
            auto face = r.withTrimmedBottom (2.0f - press).withTrimmedTop (press);
            auto fp = clippedRect (face, cut);
            g.setGradientFill (juce::ColourGradient (c.brighter (0.08f), face.getX(), face.getY(),
                                                     c.darker (0.12f), face.getX(), face.getBottom(), false));
            g.fillPath (fp);
            Grime::apply (g, fp, 0.7f, { b.getX() * 7, b.getY() * 3 });
            Grime::wearEdges (g, fp, face, 0.15f);

            if (b.hasKeyboardFocus (false))
            {
                g.setColour (Colours::red);
                g.strokePath (clippedRect (r.reduced (1.5f), cut), juce::PathStrokeType (2.5f));
            }
        }

        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
            Grime::apply (g, juce::Rectangle<float> ((float) w, (float) h), 0.7f);
            g.setColour (Colours::rule);
            g.drawRect (0, 0, w, h);
        }

        void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
        {
            auto p = clippedRect ({ 0.0f, 0.0f, (float) w, (float) h }, 10.0f);
            g.setColour (ed.findColour (juce::TextEditor::backgroundColourId));
            g.fillPath (p);
            Grime::apply (g, p, 0.35f);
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
