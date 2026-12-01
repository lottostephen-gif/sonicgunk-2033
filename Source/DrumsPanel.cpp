// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "DrumsPanel.h"
#include "SonicgunkLookAndFeel.h"
#include "SonicgunkGrime.h"

namespace
{
    namespace P = Sonicgunk::Print;
    using DM = DrumMachine;

    Colour trackColour (int t)
    {
        static const Colour cols[] = { P::rust, P::orange, P::ochre, P::teal, P::sea, P::pink, P::violet, P::coral };
        return cols[jlimit (0, DM::numTracks - 1, t)];
    }

    //==========================================================================
    // Worn hardware: bakelite knobs, chunky keys with chipped paint.
    class DrumLnf : public Sonicgunk::LookAndFeel
    {
    public:
        void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, Slider& s) override
        {
            auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
            const float d = jmin (area.getWidth(), area.getHeight());
            auto r = Rectangle<float> (d, d).withCentre (area.getCentre());
            const auto c = r.getCentre();
            const float rad = d * 0.5f;
            const auto accent = s.findColour (Slider::rotarySliderFillColourId);

            // scale ticks printed on the hull
            g.setColour (P::inkDark.withAlpha (0.75f));
            for (int i = 0; i <= 10; ++i)
            {
                const float a = startAngle + (endAngle - startAngle) * i / 10.0f;
                const float r1 = rad - 1.0f, r2 = rad - (i % 5 == 0 ? 7.0f : 4.5f);
                g.drawLine (c.x + std::sin (a) * r1, c.y - std::cos (a) * r1,
                            c.x + std::sin (a) * r2, c.y - std::cos (a) * r2, i % 5 == 0 ? 1.6f : 1.0f);
            }

            // value arc
            const float arcR = rad - 9.0f;
            Path track, value;
            track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
            g.setColour (P::inkDark.withAlpha (0.5f));
            g.strokePath (track, PathStrokeType (3.0f));
            const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
            const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
            const float to = startAngle + (endAngle - startAngle) * pos;
            value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, to), jmax (from, to), true);
            g.setColour (accent);
            g.strokePath (value, PathStrokeType (3.0f));

            // the knob: dark bakelite, a bit scuffed
            const float kr = arcR - 5.0f;
            auto kb = Rectangle<float> (kr * 2, kr * 2).withCentre (c);
            g.setColour (Colour (0x66000000));
            g.fillEllipse (kb.translated (1.5f, 2.5f));
            g.setGradientFill (ColourGradient (Colour (0xff3a3128), kb.getX(), kb.getY(),
                                               Colour (0xff120e0a), kb.getRight(), kb.getBottom(), false));
            g.fillEllipse (kb);
            Path kp;
            kp.addEllipse (kb);
            Sonicgunk::Grime::apply (g, kp, 0.8f, { x * 3, y * 5 });
            g.setColour (Colour (0x30fff4dc));
            g.drawEllipse (kb.reduced (1.0f), 1.0f);

            // cream pointer
            const float a = startAngle + (endAngle - startAngle) * pos;
            g.setColour (s.isMouseOverOrDragging() ? P::amber : P::cream);
            g.drawLine (c.x + std::sin (a) * kr * 0.25f, c.y - std::cos (a) * kr * 0.25f,
                        c.x + std::sin (a) * (kr - 2.0f), c.y - std::cos (a) * (kr - 2.0f), 2.6f);
        }

        void drawButtonBackground (Graphics& g, Button& b, const Colour& bgColour, bool highlighted, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (1.0f);
            auto c = b.getToggleState() ? b.findColour (TextButton::buttonOnColourId) : bgColour;
            if (! b.isEnabled()) c = c.withMultipliedSaturation (0.3f).darker (0.4f);
            else if (highlighted && ! down) c = c.brighter (0.12f);

            const float press = down ? 1.5f : 0.0f;
            const float cut = jmin (10.0f, r.getHeight() * 0.28f);
            // key side (depth), then the face
            g.setColour (c.darker (0.75f));
            g.fillPath (Sonicgunk::clippedRect (r.withTrimmedTop (3.0f), cut));
            auto face = r.withTrimmedBottom (3.0f - press).withTrimmedTop (press);
            auto fp = Sonicgunk::clippedRect (face, cut);
            g.setGradientFill (ColourGradient (c.brighter (0.1f), face.getX(), face.getY(),
                                               c.darker (0.15f), face.getX(), face.getBottom(), false));
            g.fillPath (fp);
            Sonicgunk::Grime::apply (g, fp, 0.75f, { b.getX() * 7, b.getY() * 3 });
            g.setColour (Colour (0x28fff4dc));
            g.drawHorizontalLine ((int) face.getY() + 1, face.getX() + 2.0f, face.getRight() - cut);
            g.setColour (Colour (0x80000000));
            g.strokePath (fp, PathStrokeType (1.0f));

            if (b.hasKeyboardFocus (false))
            {
                g.setColour (P::amber);
                g.strokePath (Sonicgunk::clippedRect (face.reduced (1.5f), cut), PathStrokeType (2.0f));
            }
        }

        Font getTextButtonFont (TextButton&, int h) override
        {
            return Sonicgunk::headingFont (jlimit (15.0f, 26.0f, h * 0.5f));
        }
    };

    void styleKey (TextButton& b, Colour bg, Colour text)
    {
        b.setColour (TextButton::buttonColourId, bg);
        b.setColour (TextButton::buttonOnColourId, bg);
        b.setColour (TextButton::textColourOffId, text);
        b.setColour (TextButton::textColourOnId, text);
    }

    const Colour keyDark { 0xff2b241c };

    //==========================================================================
    class Knob : public Component
    {
    public:
        Knob (const String& n, Colour accent) : name (n)
        {
            slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            slider.setColour (Slider::rotarySliderFillColourId, accent);
            slider.setMouseDragSensitivity (180);
            slider.onDragStart = [this] { repaint(); };
            slider.onDragEnd = [this] { repaint(); };
            addAndMakeVisible (slider);
            slider.addMouseListener (this, false);
        }

        Slider slider;
        std::function<String (double)> format;

        void setAccent (Colour c)   { slider.setColour (Slider::rotarySliderFillColourId, c); slider.repaint(); }

        void paint (Graphics& g) override
        {
            auto r = getLocalBounds().removeFromBottom (18).toFloat();
            const bool showValue = slider.isMouseOverOrDragging() && format;
            g.setColour (showValue ? P::inkDark : P::inkDark.withAlpha (0.85f));
            g.setFont (Sonicgunk::headingFont (14.0f));
            g.drawText (showValue ? format (slider.getValue()) : name, r, Justification::centred);
        }

        void resized() override   { slider.setBounds (getLocalBounds().withTrimmedBottom (18)); }
        void mouseEnter (const MouseEvent&) override   { repaint(); }
        void mouseExit (const MouseEvent&) override    { repaint(); }

    private:
        String name;
    };

    String percent (double v)   { return String (roundToInt (v * 100.0)) + "%"; }

    //==========================================================================
    // The 8 x 16 grid of steps, with track names, mutes and lengths.
    class StepGrid : public Component
    {
    public:
        enum Mode { modeHit = 0, modeAccent, modeChance, modeRatchet };

        explicit StepGrid (DM& d) : dm (d) {}

        std::function<void (int)> onSelectTrack;
        int selectedTrack = 0;
        int mode = modeHit;

        static constexpr int nameW = 118, muteW = 34, lenW = 58, gap = 4;

        Rectangle<int> rowArea (int t) const
        {
            const int rowH = getHeight() / DM::numTracks;
            return { 0, t * rowH, getWidth(), rowH };
        }
        Rectangle<int> nameRect (int t) const  { return rowArea (t).removeFromLeft (nameW).reduced (0, 2); }
        Rectangle<int> muteRect (int t) const  { return rowArea (t).withTrimmedLeft (nameW + gap).removeFromLeft (muteW).reduced (0, 2); }
        Rectangle<int> lenRect (int t) const   { return rowArea (t).removeFromRight (lenW).reduced (0, 2); }
        Rectangle<int> stepsArea (int t) const
        {
            auto r = rowArea (t);
            r.removeFromLeft (nameW + gap + muteW + gap * 2);
            r.removeFromRight (lenW + gap * 2);
            return r;
        }
        Rectangle<int> cellRect (int t, int s) const
        {
            auto r = stepsArea (t);
            const float groupGap = 6.0f;
            const float cw = (r.getWidth() - groupGap * 3 - gap * (DM::numSteps - 1)) / (float) DM::numSteps;
            const float x = r.getX() + s * (cw + gap) + (s / 4) * groupGap;
            return Rectangle<float> (x, (float) r.getY() + 2.0f, cw, r.getHeight() - 4.0f).toNearestInt();
        }

        void paint (Graphics& g) override
        {
            const int pat = dm.getCurrentPattern();
            for (int t = 0; t < DM::numTracks; ++t)
            {
                const auto col = trackColour (t);
                const float fl = dm.getAndDecayFlash (t);

                // name plate
                auto nr = nameRect (t).toFloat();
                auto np = Sonicgunk::clippedRect (nr, 8.0f);
                g.setColour (Colour (0xff1e1812));
                g.fillPath (np);
                g.setColour (col.withAlpha (0.35f + 0.65f * jlimit (0.0f, 1.0f, fl)));
                g.fillRect (nr.removeFromLeft (7.0f).reduced (0.0f, 3.0f));
                Sonicgunk::Grime::apply (g, np, 0.7f, { t * 31, t * 17 });
                if (t == selectedTrack)
                {
                    g.setColour (P::amber);
                    g.strokePath (np, PathStrokeType (2.0f));
                }
                g.setColour (t == selectedTrack ? P::amber : P::cream);
                g.setFont (Sonicgunk::headingFont (jlimit (14.0f, 20.0f, nr.getHeight() * 0.42f)));
                g.drawText (DM::getTrackShortName (t), nr.withTrimmedLeft (6.0f), Justification::centredLeft);

                // mute
                auto mr = muteRect (t).toFloat();
                const bool muted = dm.isMuted (t);
                auto mp = Sonicgunk::clippedRect (mr, 6.0f);
                g.setColour (muted ? P::rust : Colour (0xff1e1812));
                g.fillPath (mp);
                Sonicgunk::Grime::apply (g, mp, 0.6f);
                g.setColour (muted ? P::cream : P::cream.withAlpha (0.45f));
                g.setFont (Sonicgunk::headingFont (15.0f));
                g.drawText ("M", mr, Justification::centred);

                // steps
                const int len = dm.getLength (pat, t);
                const int play = dm.getPlayStep (t);
                for (int s = 0; s < DM::numSteps; ++s)
                {
                    auto cr = cellRect (t, s).toFloat();
                    const bool inLen = s < len;
                    const auto wellCol = ((s / 4) % 2 == 0) ? Colour (0xff2a221a) : Colour (0xff221b14);
                    g.setColour (inLen ? wellCol : Colour (0xff120e0b));
                    g.fillRoundedRectangle (cr, 3.0f);
                    if (! inLen)
                    {
                        g.setColour (Colour (0x18fff4dc));
                        for (float hx = cr.getX() - cr.getHeight(); hx < cr.getRight(); hx += 7.0f)
                            g.drawLine (jmax (cr.getX(), hx), cr.getBottom() - jmax (0.0f, cr.getX() - hx),
                                        jmin (cr.getRight(), hx + cr.getHeight()), cr.getY() + jmax (0.0f, hx + cr.getHeight() - cr.getRight()), 1.0f);
                        continue;
                    }

                    const auto st = dm.getStep (pat, t, s);
                    if (st.isOn())
                    {
                        auto pad = cr.reduced (2.0f);
                        const auto pc = st.velocity >= 2 ? col.brighter (0.25f) : col.darker (0.25f);
                        const float pct = DM::Step::chancePercent (st.chance) / 100.0f;
                        if (st.chance > 0)
                        {
                            g.setColour (pc.withAlpha (0.22f));
                            g.fillRoundedRectangle (pad, 2.5f);
                        }
                        auto filled = pad.withTrimmedTop (pad.getHeight() * (1.0f - pct));
                        g.setGradientFill (ColourGradient (pc.brighter (0.15f), filled.getX(), filled.getY(),
                                                           pc.darker (0.2f), filled.getX(), filled.getBottom(), false));
                        g.fillRoundedRectangle (filled, 2.5f);
                        Sonicgunk::Grime::apply (g, filled, 0.55f, { s * 13, t * 29 });

                        if (st.velocity >= 2)
                        {
                            g.setColour (P::cream.withAlpha (0.85f));
                            g.fillRect (pad.getX() + 3.0f, pad.getY() + 3.0f, pad.getWidth() - 6.0f, 2.5f);
                        }
                        // ratchet: the pad split into its quick hits
                        for (int k = 1; k <= st.ratchet; ++k)
                        {
                            const float yy = pad.getY() + pad.getHeight() * k / (st.ratchet + 1.0f);
                            g.setColour (Colour (0xcc120e0a));
                            g.fillRect (pad.getX(), yy - 1.0f, pad.getWidth(), 2.0f);
                        }
                        if (st.chance > 0 && pad.getWidth() > 26.0f)
                        {
                            g.setColour (P::cream);
                            g.setFont (Sonicgunk::uiFont (11.0f, true));
                            g.drawText (String (DM::Step::chancePercent (st.chance)) + "%", pad.reduced (2.0f), Justification::centredTop);
                        }
                    }

                    if (s == play && dm.isRunning())
                    {
                        g.setColour (P::amber.withAlpha (0.22f));
                        g.fillRoundedRectangle (cr.expanded (1.5f), 4.0f);
                        g.setColour (P::amber);
                        g.drawRoundedRectangle (cr.expanded (1.0f), 4.0f, 2.0f);
                    }
                }

                // length
                auto lr = lenRect (t).toFloat();
                auto lp = Sonicgunk::clippedRect (lr, 6.0f);
                g.setColour (len < DM::numSteps ? Colour (0xff3a2a1a) : Colour (0xff1e1812));
                g.fillPath (lp);
                Sonicgunk::Grime::apply (g, lp, 0.6f);
                g.setColour (len < DM::numSteps ? P::amber : P::cream.withAlpha (0.6f));
                g.setFont (Sonicgunk::headingFont (15.0f));
                g.drawText (String (len) + " st", lr, Justification::centred);
            }
        }

        void mouseDown (const MouseEvent& e) override
        {
            dragging = false;
            const auto pos = e.getPosition();
            for (int t = 0; t < DM::numTracks; ++t)
            {
                if (nameRect (t).contains (pos))
                {
                    if (e.mods.isPopupMenu()) { trackMenu (t); return; }
                    select (t);
                    dm.audition (t, e.mods.isShiftDown());
                    return;
                }
                if (muteRect (t).contains (pos))
                {
                    dm.setMuted (t, ! dm.isMuted (t));
                    repaint();
                    return;
                }
                if (lenRect (t).contains (pos))
                {
                    lengthMenu (t);
                    return;
                }
                for (int s = 0; s < DM::numSteps; ++s)
                {
                    if (! cellRect (t, s).expanded (gap / 2 + 3, 2).contains (pos)) continue;
                    const int pat = dm.getCurrentPattern();
                    if (s >= dm.getLength (pat, t))
                    {
                        dm.setLength (pat, t, s + 1);   // clicking past the end makes the track longer
                        repaint();
                        return;
                    }
                    select (t);
                    if (e.mods.isPopupMenu()) { stepMenu (t, s); return; }
                    clickStep (t, s);
                    return;
                }
            }
        }

        void mouseDrag (const MouseEvent& e) override
        {
            if (! dragging || (mode != modeHit && mode != modeAccent)) return;
            const int pat = dm.getCurrentPattern();
            const auto pos = e.getPosition();
            for (int s = 0; s < dm.getLength (pat, dragTrack); ++s)
            {
                if (! cellRect (dragTrack, s).withY (rowArea (dragTrack).getY()).withHeight (rowArea (dragTrack).getHeight())
                          .expanded (gap / 2 + 3, 0).contains (pos.withY (rowArea (dragTrack).getCentreY())))
                    continue;
                auto st = dm.getStep (pat, dragTrack, s);
                if (st.velocity != dragVelocity)
                {
                    st.velocity = dragVelocity;
                    dm.setStep (pat, dragTrack, s, st);
                    if (dragVelocity > 0 && ! dm.isRunning()) dm.audition (dragTrack, dragVelocity >= 2);
                    repaint();
                }
            }
        }

    private:
        void select (int t)
        {
            if (selectedTrack != t)
            {
                selectedTrack = t;
                if (onSelectTrack) onSelectTrack (t);
            }
            repaint();
        }

        void clickStep (int t, int s)
        {
            const int pat = dm.getCurrentPattern();
            auto st = dm.getStep (pat, t, s);
            switch (mode)
            {
                case modeHit:
                    st.velocity = st.isOn() ? 0 : 1;
                    if (! st.isOn()) { st.chance = 0; st.ratchet = 0; }
                    break;
                case modeAccent:
                    st.velocity = st.velocity >= 2 ? 1 : 2;
                    break;
                case modeChance:
                    if (! st.isOn()) { st.velocity = 1; st.chance = 1; }
                    else st.chance = (st.chance + 1) % 4;
                    break;
                case modeRatchet:
                    if (! st.isOn()) { st.velocity = 1; st.ratchet = 1; }
                    else st.ratchet = (st.ratchet + 1) % 4;
                    break;
                default: break;
            }
            dm.setStep (pat, t, s, st);
            dragging = true;
            dragTrack = t;
            dragVelocity = st.velocity;
            if (st.isOn() && ! dm.isRunning())
                dm.audition (t, st.velocity >= 2);
            repaint();
        }

        void stepMenu (int t, int s)
        {
            const int pat = dm.getCurrentPattern();
            const auto st = dm.getStep (pat, t, s);
            PopupMenu m;
            m.addSectionHeader (String (DM::getTrackName (t)) + ", step " + String (s + 1));
            m.addItem (1, "Off", true, ! st.isOn());
            m.addItem (2, "Hit", true, st.velocity == 1);
            m.addItem (3, "Accent (louder)", true, st.velocity >= 2);
            PopupMenu chance, ratchet;
            for (int c = 0; c < 4; ++c)
                chance.addItem (10 + c, c == 0 ? String ("Always") : String (DM::Step::chancePercent (c)) + "% of the time", true, st.isOn() && st.chance == c);
            for (int k = 0; k < 4; ++k)
                ratchet.addItem (20 + k, k == 0 ? String ("One hit") : String (k + 1) + " quick hits", true, st.isOn() && st.ratchet == k);
            m.addSubMenu ("Chance", chance);
            m.addSubMenu ("Repeats (ratchet)", ratchet);
            SafePointer<StepGrid> safe (this);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (cellRect (t, s))),
                             [safe, t, s, pat] (int r)
            {
                if (safe == nullptr || r == 0) return;
                auto& d = safe->dm;
                auto x = d.getStep (pat, t, s);
                if (r >= 1 && r <= 3) { x.velocity = r - 1; if (r == 1) x = {}; }
                else if (r >= 10 && r < 14) { if (! x.isOn()) x.velocity = 1; x.chance = r - 10; }
                else if (r >= 20 && r < 24) { if (! x.isOn()) x.velocity = 1; x.ratchet = r - 20; }
                d.setStep (pat, t, s, x);
                safe->repaint();
            });
        }

        void lengthMenu (int t)
        {
            const int pat = dm.getCurrentPattern();
            PopupMenu m;
            m.addSectionHeader (String (DM::getTrackName (t)) + ": loop length in steps");
            for (int l = DM::numSteps; l >= 1; --l)
                m.addItem (l, String (l) + (l == 16 ? " (one bar)" : l == 12 ? " (three beats)" : l == 3 || l == 5 || l == 7 ? " (polyrhythm)" : ""),
                           true, dm.getLength (pat, t) == l);
            SafePointer<StepGrid> safe (this);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (lenRect (t))),
                             [safe, t, pat] (int r)
            {
                if (safe == nullptr || r == 0) return;
                safe->dm.setLength (pat, t, r);
                safe->repaint();
            });
        }

        void trackMenu (int t)
        {
            PopupMenu m;
            m.addSectionHeader (DM::getTrackName (t));
            m.addItem (1, "Clear this row");
            m.addItem (2, "Fill every beat");
            m.addItem (3, "Fill every 8th");
            m.addSeparator();
            m.addItem (4, "Reset this drum's sound");
            SafePointer<StepGrid> safe (this);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (nameRect (t))),
                             [safe, t] (int r)
            {
                if (safe == nullptr || r == 0) return;
                auto& d = safe->dm;
                const int pat = d.getCurrentPattern();
                for (int s = 0; s < DM::numSteps; ++s)
                {
                    DM::Step st;
                    if (r == 2) st.velocity = s % 4 == 0 ? 1 : 0;
                    if (r == 3) st.velocity = s % 2 == 0 ? 1 : 0;
                    if (r <= 3) d.setStep (pat, t, s, st);
                }
                if (r == 4)
                    for (int p = 0; p < DM::numParams; ++p)
                        d.setParam (t, p, DM::getParamDefault (t, p));
                if (safe->onSelectTrack) safe->onSelectTrack (t);
                safe->repaint();
            });
        }

        DM& dm;
        bool dragging = false;
        int dragTrack = 0, dragVelocity = 0;
    };

    //==========================================================================
    class Panel : public Component, private Timer
    {
    public:
        explicit Panel (SonobusAudioProcessor& p) : processor (p), dm (p.getDrumMachine()), grid (dm)
        {
            setLookAndFeel (&lnf);
            setOpaque (true);

            playButton.onClick = [this] { dm.setPlaying (! dm.isPlayingRequested()); updateButtons(); };
            addAndMakeVisible (playButton);

            for (auto* b : { &tempoDown, &tempoUp })
            {
                styleKey (*b, keyDark, P::cream);
                addAndMakeVisible (b);
            }
            tempoDown.onClick = [this] { nudgeTempo (-1); };
            tempoUp.onClick = [this] { nudgeTempo (1); };
            tempoDown.setTooltip ("Slower (changes the jam's tempo for everyone)");
            tempoUp.setTooltip ("Faster (changes the jam's tempo for everyone)");

            for (int i = 0; i < DM::numPatterns; ++i)
            {
                auto* b = patternButtons.add (new TextButton (String::charToString ((juce_wchar) ('A' + i))));
                b->onClick = [this, i]
                {
                    if (ModifierKeys::currentModifiers.isPopupMenu()) return;
                    dm.selectPattern (i);
                    updateButtons();
                    grid.repaint();
                };
                b->addMouseListener (this, false);
                b->setTooltip ("Pattern " + b->getButtonText() + ". While playing, it switches at the end of the bar. Right-click to copy or clear.");
                addAndMakeVisible (b);
            }

            static const char* modeNames[] = { "HIT", "ACCENT", "CHANCE", "REPEAT" };
            static const char* modeTips[] = {
                "Click a square to add or remove a hit. Drag to paint.",
                "Click a square to make it louder (a stripe shows it's accented).",
                "Click a square to cycle how often it plays: always, 75%, 50%, 25%.",
                "Click a square to split it into 2, 3 or 4 quick hits (rolls and flams)." };
            for (int i = 0; i < 4; ++i)
            {
                auto* b = modeButtons.add (new TextButton (modeNames[i]));
                b->onClick = [this, i] { grid.mode = i; updateButtons(); };
                b->setTooltip (modeTips[i]);
                addAndMakeVisible (b);
            }

            startersButton.onClick = [this] { showStarters(); };
            styleKey (startersButton, P::teal.darker (0.3f), P::cream);
            addAndMakeVisible (startersButton);
            clearButton.onClick = [this] { showClear(); };
            styleKey (clearButton, keyDark, P::cream);
            addAndMakeVisible (clearButton);

            grid.onSelectTrack = [this] (int) { updateTrackKnobs(); repaint (soundArea); };
            addAndMakeVisible (grid);

            for (int i = 0; i < DM::numParams; ++i)
            {
                auto* k = trackKnobs.add (new Knob (DM::getParamName (i), trackColour (0)));
                const auto range = DM::getParamRange (i);
                k->slider.setRange (range.getStart(), range.getEnd(), i == DM::tune ? 1.0 : 0.0);
                k->slider.onValueChange = [this, i, k] { dm.setParam (grid.selectedTrack, i, (float) k->slider.getValue()); };
                k->slider.onDragEnd = [this] { if (! dm.isRunning()) dm.audition (grid.selectedTrack); };
                if (i == DM::tune)
                    k->format = [] (double v) { const int st = roundToInt (v); return (st > 0 ? "+" : "") + String (st) + " st"; };
                else if (i == DM::pan)
                    k->format = [] (double v) { const int x = roundToInt (v * 100.0); return x == 0 ? String ("CENTRE") : (x < 0 ? "L" : "R") + String (std::abs (x)); };
                else
                    k->format = percent;
                addAndMakeVisible (k);
            }

            hitButton.onClick = [this] { dm.audition (grid.selectedTrack, true); };
            styleKey (hitButton, P::rust, P::cream);
            addAndMakeVisible (hitButton);

            for (int i = 0; i < DM::numGlobals; ++i)
            {
                auto* k = globalKnobs.add (new Knob (DM::getGlobalName (i), P::amber));
                k->slider.setRange (0.0, 1.0);
                k->slider.setValue (dm.getGlobal (i), dontSendNotification);
                k->slider.onValueChange = [this, i, k] { dm.setGlobal (i, (float) k->slider.getValue()); };
                k->format = i == DM::swing ? std::function<String (double)> ([] (double v) { return String (50 + roundToInt (v * 25.0)) + "% swing"; })
                                           : std::function<String (double)> (percent);
                addAndMakeVisible (k);
            }
            globalKnobs[DM::swing]->slider.setDoubleClickReturnValue (true, 0.0);
            globalKnobs[DM::grit]->slider.setDoubleClickReturnValue (true, 0.15);
            globalKnobs[DM::crush]->slider.setDoubleClickReturnValue (true, 0.0);
            globalKnobs[DM::volume]->slider.setDoubleClickReturnValue (true, 0.7);

            updateTrackKnobs();
            updateButtons();
            savedChange = dm.getChangeCount();
            startTimerHz (30);
        }

        ~Panel() override
        {
            if (dm.getChangeCount() != savedChange)
                dm.save();
            setLookAndFeel (nullptr);
        }

        void paint (Graphics& g) override
        {
            if (background.isNull() || background.getWidth() != getWidth() || background.getHeight() != getHeight())
                renderBackground();
            g.drawImageAt (background, 0, 0);

            // tempo readout: a dim amber lamp display
            auto td = tempoDisplay.toFloat();
            g.setColour (Colour (0xff0d0a07));
            g.fillRoundedRectangle (td, 4.0f);
            g.setColour (Colour (0x30ffb347));
            g.drawRoundedRectangle (td.reduced (0.5f), 4.0f, 1.0f);
            const auto s = processor.getJamClock().getSettings();
            const bool jam = s.running;
            const bool waiting = dm.isPlayingRequested() && ! dm.isRunning();
            auto tr = td.reduced (10.0f, 4.0f);
            g.setColour (P::amber);
            g.setFont (Sonicgunk::headingFont (30.0f));
            g.drawText (String (roundToInt (s.bpm)), tr.removeFromLeft (52.0f), Justification::centredLeft);
            g.setFont (Sonicgunk::headingFont (13.0f));
            auto top = tr.removeFromTop (tr.getHeight() * 0.5f);
            g.setColour (P::amber.withAlpha (0.8f));
            g.drawText ("BPM  " + String (s.beatsPerBar) + "/4", top, Justification::bottomLeft);
            g.setColour (waiting ? (blink ? P::amber : P::amber.withAlpha (0.4f)) : P::amber.withAlpha (0.6f));
            g.drawText (waiting ? "WAITING FOR THE BAR" : jam ? "LOCKED TO THE JAM" : "FREE RUNNING", tr, Justification::topLeft);

            // selected drum's name on the sound strip
            const int t = grid.selectedTrack;
            g.setColour (trackColour (t));
            g.fillRect (soundLabel.withWidth (6).toFloat());
            g.setColour (P::inkDark);
            g.setFont (Sonicgunk::headingFont (22.0f));
            g.drawText (String (DM::getTrackName (t)).toUpperCase(), soundLabel.withTrimmedLeft (12), Justification::centredLeft);
        }

        void resized() override
        {
            auto body = getLocalBounds().reduced (18);
            hull = body;
            body = body.reduced (22, 18);

            auto row1 = body.removeFromTop (64);
            nameplate = row1.removeFromLeft (300);
            row1.removeFromLeft (12);
            playButton.setBounds (row1.removeFromLeft (128).reduced (0, 6));
            row1.removeFromLeft (12);
            tempoDown.setBounds (row1.removeFromLeft (36).reduced (0, 12));
            tempoDisplay = row1.removeFromLeft (176).reduced (4, 6);
            tempoUp.setBounds (row1.removeFromLeft (36).reduced (0, 12));
            row1.removeFromLeft (16);
            patternLabel = row1.removeFromLeft (84);
            const int pw = jlimit (34, 52, row1.getWidth() / DM::numPatterns);
            for (auto* b : patternButtons)
                b->setBounds (row1.removeFromLeft (pw).reduced (2, 9));

            body.removeFromTop (6);
            auto row2 = body.removeFromTop (40);
            modeLabel = row2.removeFromLeft (96);
            for (auto* b : modeButtons)
                b->setBounds (row2.removeFromLeft (100).reduced (2, 2));
            row2.removeFromLeft (16);
            startersButton.setBounds (row2.removeFromLeft (150).reduced (2, 2));
            clearButton.setBounds (row2.removeFromLeft (90).reduced (2, 2));
            row2.removeFromLeft (12);
            hintArea = row2;

            auto bottom = body.removeFromBottom (132);
            body.removeFromBottom (10);
            gridTray = body;
            grid.setBounds (body.reduced (12, 10));

            soundArea = bottom;
            auto masterArea = bottom.removeFromRight (jmin (360, bottom.getWidth() / 3));
            bottom.removeFromRight (16);
            auto sa = bottom.reduced (12, 8);
            soundLabel = sa.removeFromLeft (150).withTrimmedBottom (40);
            hitButton.setBounds (Rectangle<int> (soundLabel.getX() + 12, soundLabel.getBottom() + 2, 96, 34));
            const int kw = jmin (96, sa.getWidth() / DM::numParams);
            for (auto* k : trackKnobs)
                k->setBounds (sa.removeFromLeft (kw));
            masterBox = masterArea;
            auto ma = masterArea.reduced (10, 8).withTrimmedTop (18);
            const int gw = ma.getWidth() / DM::numGlobals;
            for (auto* k : globalKnobs)
                k->setBounds (ma.removeFromLeft (gw));

            background = {};
        }

        void mouseDown (const MouseEvent& e) override
        {
            for (int i = 0; i < patternButtons.size(); ++i)
                if (e.eventComponent == patternButtons[i] && e.mods.isPopupMenu())
                    patternMenu (i);
        }

    private:
        //== drawing the hull once per size
        void renderBackground()
        {
            background = Image (Image::RGB, jmax (1, getWidth()), jmax (1, getHeight()), true);
            Graphics g (background);
            const auto all = getLocalBounds().toFloat();

            // deep space, a few stars, and a big printed planet rising behind the machine
            g.fillAll (P::space);
            Random rnd (33);
            for (int i = 0; i < 220; ++i)
            {
                const float x = rnd.nextFloat() * all.getWidth(), y = rnd.nextFloat() * all.getHeight();
                const float d = 0.6f + rnd.nextFloat() * rnd.nextFloat() * 2.0f;
                g.setColour (P::cream.withAlpha (0.15f + rnd.nextFloat() * 0.5f));
                g.fillEllipse (x, y, d, d);
            }
            const float pr = jmax (all.getWidth(), all.getHeight()) * 0.55f;
            auto planet = Rectangle<float> (pr * 2, pr * 2).withCentre ({ all.getRight() - pr * 0.35f, all.getY() - pr * 0.45f });
            g.setGradientFill (ColourGradient (P::coral.withAlpha (0.55f), planet.getCentreX() - pr * 0.3f, planet.getBottom() - pr * 0.25f,
                                               P::violet.withAlpha (0.25f), planet.getCentreX(), planet.getY(), true));
            g.fillEllipse (planet);
            {
                // halftone dots, like a cheap print
                Graphics::ScopedSaveState ss (g);
                Path pp;
                pp.addEllipse (planet);
                g.reduceClipRegion (pp);
                g.setColour (P::space.withAlpha (0.35f));
                for (float y = 0; y < all.getHeight(); y += 7.0f)
                    for (float x = (int (y / 7.0f) % 2) * 3.5f; x < all.getWidth(); x += 7.0f)
                        g.fillEllipse (x, y, 2.4f, 2.4f);
            }
            Sonicgunk::Grime::apply (g, all, 0.5f);

            // the machine: a battered brass hull
            Sonicgunk::Grime::drawHullPlate (g, hull.toFloat(), 26.0f, P::hull, 3);

            // name plate
            auto np = nameplate.toFloat();
            g.setColour (P::inkDark);
            g.setFont (Sonicgunk::headingFont (34.0f));
            g.drawText ("RHYTHM UNIT", np.withTrimmedBottom (22.0f), Justification::bottomLeft);
            g.setColour (P::inkDark.withAlpha (0.7f));
            g.setFont (Sonicgunk::uiFont (12.0f, true));
            g.drawText ("SG-33  /  8-VOICE SYNTHETIC PERCUSSION", np.withTrimmedTop (44.0f), Justification::topLeft);
            // a little painted stripe, like a paperback spine
            g.setColour (P::rust);
            g.fillRect (np.getX() + 222.0f, np.getY() + 16.0f, 72.0f, 5.0f);
            g.setColour (P::teal);
            g.fillRect (np.getX() + 222.0f, np.getY() + 24.0f, 52.0f, 5.0f);

            g.setColour (P::inkDark);
            g.setFont (Sonicgunk::headingFont (17.0f));
            g.drawText ("PATTERN", patternLabel.toFloat(), Justification::centredLeft);
            g.drawText ("SQUARES:", modeLabel.toFloat(), Justification::centredLeft);
            g.setColour (P::inkDark.withAlpha (0.75f));
            g.setFont (Sonicgunk::uiFont (13.0f));
            g.drawFittedText ("Click squares to add hits. Right-click a square, a drum name or a pattern for more. "
                              "Double-click a knob to reset it.",
                              hintArea, Justification::centredLeft, 2);

            // recessed tray for the grid
            auto tray = gridTray.toFloat();
            auto tp = Sonicgunk::clippedRect (tray, 14.0f);
            g.setColour (Colour (0xff17120d));
            g.fillPath (tp);
            Sonicgunk::Grime::apply (g, tp, 0.8f, { 40, 90 });
            g.setColour (Colour (0x55000000));
            g.strokePath (tp, PathStrokeType (3.0f));
            g.setColour (P::hullLight.withAlpha (0.35f));
            g.drawHorizontalLine ((int) tray.getBottom(), tray.getX() + 14.0f, tray.getRight());

            // sound strip and master box: slightly darker inset plates
            for (auto r : { soundArea.withTrimmedRight (masterBox.getWidth() + 16), masterBox })
            {
                auto rf = r.toFloat();
                auto p = Sonicgunk::clippedRect (rf, 12.0f);
                g.setColour (P::hullDark.withAlpha (0.35f));
                g.fillPath (p);
                g.setColour (P::inkDark.withAlpha (0.5f));
                g.strokePath (p, PathStrokeType (1.0f));
            }
            g.setColour (P::inkDark);
            g.setFont (Sonicgunk::headingFont (16.0f));
            g.drawText ("MASTER", masterBox.reduced (14, 6).removeFromTop (18).toFloat(), Justification::topLeft);
            g.setFont (Sonicgunk::uiFont (11.0f, true));
            g.setColour (P::inkDark.withAlpha (0.65f));
            g.drawText ("SELECTED DRUM", soundLabel.toFloat().translated (12.0f, -22.0f), Justification::centredLeft);
        }

        //== state
        void timerCallback() override
        {
            if (++ticks % 8 == 0)
            {
                blink = ! blink;
                updateButtons();
                repaint (tempoDisplay);
            }
            grid.repaint();

            // keep the global knobs in step (a starter beat or a load may change them)
            for (int i = 0; i < DM::numGlobals; ++i)
                if (! globalKnobs[i]->slider.isMouseButtonDown())
                    globalKnobs[i]->slider.setValue (dm.getGlobal (i), dontSendNotification);

            // save a moment after the last change
            const int c = dm.getChangeCount();
            if (c != lastChange) { lastChange = c; quietTicks = 0; }
            else if (c != savedChange && ++quietTicks > 45)
            {
                dm.save();
                savedChange = c;
            }
        }

        void updateButtons()
        {
            const bool want = dm.isPlayingRequested(), run = dm.isRunning();
            if (run)        { playButton.setButtonText ("STOP"); styleKey (playButton, P::amber, P::inkDark); }
            else if (want)  { playButton.setButtonText ("WAIT..."); styleKey (playButton, blink ? P::amber : P::amber.darker (0.5f), P::inkDark); }
            else            { playButton.setButtonText ("PLAY"); styleKey (playButton, P::rust, P::cream); }

            const int cur = dm.getCurrentPattern(), q = dm.getQueuedPattern();
            for (int i = 0; i < patternButtons.size(); ++i)
            {
                auto* b = patternButtons[i];
                if (i == cur)                   styleKey (*b, P::amber, P::inkDark);
                else if (i == q)                styleKey (*b, blink ? P::amber.darker (0.3f) : keyDark, blink ? P::inkDark : P::amber);
                else                            styleKey (*b, keyDark, dm.isPatternEmpty (i) ? P::cream.withAlpha (0.4f) : P::cream);
            }
            for (int i = 0; i < modeButtons.size(); ++i)
                styleKey (*modeButtons[i], grid.mode == i ? P::amber : keyDark, grid.mode == i ? P::inkDark : P::cream);
        }

        void updateTrackKnobs()
        {
            const int t = grid.selectedTrack;
            for (int i = 0; i < trackKnobs.size(); ++i)
            {
                auto& s = trackKnobs[i]->slider;
                s.setValue (dm.getParam (t, i), dontSendNotification);
                s.setDoubleClickReturnValue (true, DM::getParamDefault (t, i));
                trackKnobs[i]->setAccent (trackColour (t));
            }
            hitButton.setButtonText ("HIT " + String (DM::getTrackShortName (t)));
            styleKey (hitButton, trackColour (t).darker (0.2f), P::inkDark);
        }

        void nudgeTempo (int delta)
        {
            const auto s = processor.getJamClock().getSettings();
            const double step = ModifierKeys::currentModifiers.isShiftDown() ? 5.0 : 1.0;
            processor.setJamTempo (jlimit (30.0, 300.0, std::round (s.bpm) + delta * step), s.beatsPerBar, s.running);
            repaint (tempoDisplay);
        }

        void showStarters()
        {
            const int pat = dm.getCurrentPattern();
            PopupMenu m;
            m.addSectionHeader ("Put a starter beat in pattern " + String::charToString ((juce_wchar) ('A' + pat)));
            const auto names = DM::getStarterNames();
            for (int i = 0; i < names.size(); ++i)
                m.addItem (i + 1, names[i]);
            SafePointer<Panel> safe (this);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&startersButton), [safe, pat] (int r)
            {
                if (safe == nullptr || r == 0) return;
                safe->dm.loadStarter (pat, r - 1);
                safe->updateButtons();
                safe->grid.repaint();
            });
        }

        void showClear()
        {
            const int pat = dm.getCurrentPattern();
            PopupMenu m;
            m.addItem (1, "Clear pattern " + String::charToString ((juce_wchar) ('A' + pat)));
            m.addItem (2, "Clear the " + String (DM::getTrackName (grid.selectedTrack)).toLowerCase() + " row");
            m.addSeparator();
            m.addItem (3, "Unmute every drum");
            SafePointer<Panel> safe (this);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&clearButton), [safe, pat] (int r)
            {
                if (safe == nullptr || r == 0) return;
                auto& d = safe->dm;
                if (r == 1) d.clearPattern (pat);
                if (r == 2)
                    for (int s = 0; s < DM::numSteps; ++s)
                        d.setStep (pat, safe->grid.selectedTrack, s, {});
                if (r == 3)
                    for (int t = 0; t < DM::numTracks; ++t)
                        d.setMuted (t, false);
                safe->updateButtons();
                safe->grid.repaint();
            });
        }

        void patternMenu (int pat)
        {
            const String name = String::charToString ((juce_wchar) ('A' + pat));
            PopupMenu m, copyTo;
            m.addSectionHeader ("Pattern " + name);
            for (int i = 0; i < DM::numPatterns; ++i)
                if (i != pat)
                    copyTo.addItem (100 + i, "Pattern " + String::charToString ((juce_wchar) ('A' + i)));
            m.addSubMenu ("Copy it to", copyTo);
            m.addItem (1, "Clear it");
            SafePointer<Panel> safe (this);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (patternButtons[pat]), [safe, pat] (int r)
            {
                if (safe == nullptr || r == 0) return;
                if (r == 1) safe->dm.clearPattern (pat);
                if (r >= 100) safe->dm.copyPattern (pat, r - 100);
                safe->updateButtons();
                safe->grid.repaint();
            });
        }

        SonobusAudioProcessor& processor;
        DM& dm;
        DrumLnf lnf;
        StepGrid grid;
        TextButton playButton { "PLAY" }, tempoDown { "-" }, tempoUp { "+" };
        TextButton startersButton { "STARTER BEATS" }, clearButton { "CLEAR" }, hitButton { "HIT" };
        OwnedArray<TextButton> patternButtons, modeButtons;
        OwnedArray<Knob> trackKnobs, globalKnobs;

        Image background;
        Rectangle<int> hull, nameplate, tempoDisplay, patternLabel, modeLabel, hintArea, gridTray, soundArea, soundLabel, masterBox;
        int ticks = 0, lastChange = 0, savedChange = 0, quietTicks = 0;
        bool blink = false;
    };
}

std::unique_ptr<Component> DrumsPanel::create (SonobusAudioProcessor& processor)
{
    return std::make_unique<Panel> (processor);
}
