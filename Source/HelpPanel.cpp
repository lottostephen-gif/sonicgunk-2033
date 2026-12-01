// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "HelpPanel.h"

using namespace Sonicgunk;
namespace SC = Sonicgunk::Colours;

//==============================================================================
// Lays out one article: headings, numbered steps, bullets and plain paragraphs,
// wrapped to the width it's given.
class HelpPanel::ArticleView : public Component
{
public:
    void setArticle (const HelpArticle* a)
    {
        blocks.clear();
        if (a != nullptr)
        {
            blocks.add ({ Block::title, a->title, {} });
            blocks.add ({ Block::section, a->section.toUpperCase(), {} });

            String para;
            auto flush = [&] { if (para.isNotEmpty()) blocks.add ({ Block::para, para, {} }); para.clear(); };

            for (auto line : StringArray::fromLines (a->body))
            {
                line = line.trimEnd();
                if (line.isEmpty()) { flush(); continue; }

                if (line.startsWith ("# "))      { flush(); blocks.add ({ Block::heading, line.substring (2), {} }); }
                else if (line.startsWith ("- ")) { flush(); blocks.add ({ Block::bullet, line.substring (2), String::charToString (0x2022) }); }
                else if (line.startsWith ("   ")) { flush(); blocks.add ({ Block::subBullet, line.trimStart().fromFirstOccurrenceOf ("- ", false, false), "-" }); }
                else if (isStep (line))
                {
                    flush();
                    blocks.add ({ Block::step, line.fromFirstOccurrenceOf (". ", false, false), line.upToFirstOccurrenceOf (".", false, false) });
                }
                else
                    para << (para.isEmpty() ? "" : " ") << line;
            }
            flush();
        }
        layout();
    }

    void setWidthAndLayout (int w)   { setSize (w, getHeight()); layout(); }

    void paint (Graphics& g) override
    {
        for (auto& b : blocks)
        {
            if (b.kind == Block::heading)
            {
                g.setColour (SC::yellow);
                g.fillRect (b.textArea.getX(), b.textArea.getY() - 6.0f, 28.0f, 2.0f);
            }
            if (b.marker.isNotEmpty())
            {
                const bool step = b.kind == Block::step;
                auto m = Rectangle<float> (b.textArea.getX() - (step ? 34.0f : 22.0f), b.textArea.getY() + 1.0f, step ? 24.0f : 14.0f, step ? 24.0f : 22.0f);
                if (step)
                {
                    g.setColour (SC::cyan);
                    g.fillPath (clippedRect (m, 6.0f));
                    g.setColour (SC::onCyan);
                    g.setFont (uiFont (15.0f, true));
                }
                else
                {
                    g.setColour (b.kind == Block::bullet ? SC::cyan : SC::muted);
                    g.setFont (uiFont (18.0f, true));
                }
                g.drawText (b.marker, m, Justification::centred);
            }
            b.layout.draw (g, b.textArea);
        }
    }

private:
    struct Block
    {
        enum Kind { title, section, heading, para, step, bullet, subBullet } kind;
        String text, marker;
        TextLayout layout;
        Rectangle<float> textArea;
    };

    static bool isStep (const String& line)
    {
        const int dot = line.indexOf (". ");
        return dot > 0 && dot <= 2 && line.substring (0, dot).containsOnly ("0123456789");
    }

    void layout()
    {
        const float pad = 28.0f;
        const float w = jmax (200.0f, (float) getWidth() - pad * 2);
        float y = pad;

        for (auto& b : blocks)
        {
            Font f = uiFont (17.0f);
            Colour c = SC::ink;
            float indent = 0, gapBefore = 0, gapAfter = 10;

            switch (b.kind)
            {
                case Block::title:     f = headingFont (34.0f); c = SC::ink; gapAfter = 2; break;
                case Block::section:   f = uiFont (13.0f, true); c = SC::cyan; gapAfter = 18; break;
                case Block::heading:   f = headingFont (24.0f); c = SC::yellow; gapBefore = 16; gapAfter = 8; break;
                case Block::para:      gapAfter = 12; break;
                case Block::step:      indent = 36; gapAfter = 10; break;
                case Block::bullet:    indent = 24; gapAfter = 6; break;
                case Block::subBullet: indent = 60; c = SC::muted.brighter (0.4f); gapAfter = 6; break;
            }

            AttributedString as;
            as.setWordWrap (AttributedString::byWord);
            as.setLineSpacing (b.kind == Block::title || b.kind == Block::heading ? 0.0f : 3.0f);
            as.append (b.text, f, c);
            b.layout.createLayout (as, w - indent);

            y += gapBefore;
            b.textArea = { pad + indent, y, w - indent, jmax (b.layout.getHeight(), b.marker.isNotEmpty() ? 24.0f : 0.0f) };
            y += b.textArea.getHeight() + gapAfter;
        }

        setSize (getWidth(), (int) std::ceil (y + pad));
        repaint();
    }

    Array<Block> blocks;
};

//==============================================================================
HelpPanel::HelpPanel()
{
    setLookAndFeel (&lnf);
    setOpaque (true);

    title.setText (TRANS ("HELP"), dontSendNotification);
    title.setFont (headingFont (30.0f));
    title.setColour (Label::textColourId, SC::yellow);
    addAndMakeVisible (title);

    searchHint.setText (TRANS ("Ask a question or type words, like \"add module\" or \"beat\""), dontSendNotification);
    searchHint.setFont (uiFont (14.0f));
    searchHint.setColour (Label::textColourId, SC::muted);
    addAndMakeVisible (searchHint);

    search.setFont (uiFont (18.0f));
    search.setTextToShowWhenEmpty (TRANS ("Search help..."), SC::muted);
    search.setIndents (10, 8);
    search.onTextChange = [this] { rebuildList(); };
    search.onReturnKey = [this] {
        // jump to the best match
        for (int i = 0; i < rows.size(); ++i)
            if (! rows[i].isHeader) { list.selectRow (i); break; }
    };
    search.onEscapeKey = [this] { search.clear(); rebuildList(); };
    addAndMakeVisible (search);

    noResults.setText (TRANS ("Nothing found. Try fewer or simpler words."), dontSendNotification);
    noResults.setFont (uiFont (15.0f));
    noResults.setColour (Label::textColourId, SC::muted);
    noResults.setJustificationType (Justification::centredTop);
    addChildComponent (noResults);

    list.setRowHeight (34);
    list.setColour (ListBox::backgroundColourId, SC::panel);
    list.setColour (ListBox::outlineColourId, SC::rule);
    list.setOutlineThickness (1);
    addAndMakeVisible (list);

    article = std::make_unique<ArticleView>();
    articleViewport.setViewedComponent (article.get(), false);
    articleViewport.setScrollBarsShown (true, false);
    articleViewport.setScrollBarThickness (10);
    addAndMakeVisible (articleViewport);

    rebuildList();
    showArticle (0);
}

HelpPanel::~HelpPanel()
{
    articleViewport.setViewedComponent (nullptr, false);
    setLookAndFeel (nullptr);
}

void HelpPanel::paint (Graphics& g)
{
    Sonicgunk::fillBackground (g, getLocalBounds());
    drawPanel (g, articleViewport.getBounds().toFloat().expanded (1.0f), SC::cyan);
}

void HelpPanel::resized()
{
    auto r = getLocalBounds().reduced (20, 16);

    auto left = r.removeFromLeft (jlimit (240, 380, r.getWidth() / 3));
    r.removeFromLeft (20);

    title.setBounds (left.removeFromTop (40));
    searchHint.setBounds (left.removeFromTop (22));
    left.removeFromTop (4);
    search.setBounds (left.removeFromTop (42));
    left.removeFromTop (10);
    list.setBounds (left);
    noResults.setBounds (left.reduced (10, 20));

    articleViewport.setBounds (r.reduced (2));
    article->setWidthAndLayout (articleViewport.getMaximumVisibleWidth());
}

void HelpPanel::setSearch (const String& text)
{
    search.setText (text, true);
}

void HelpPanel::showArticle (int index)
{
    auto& all = getHelpArticles();
    if (! isPositiveAndBelow (index, all.size()))
        return;

    currentArticle = index;
    article->setArticle (&all.getReference (index));
    article->setWidthAndLayout (articleViewport.getMaximumVisibleWidth());
    articleViewport.setViewPosition (0, 0);

    for (int i = 0; i < rows.size(); ++i)
        if (! rows[i].isHeader && rows[i].article == index && ! list.isRowSelected (i))
            list.selectRow (i, false, true);
    list.repaint();
}

int HelpPanel::score (const HelpArticle& a, const StringArray& words)
{
    const String t = a.title.toLowerCase(), k = (a.keywords + " " + a.section).toLowerCase(), b = a.body.toLowerCase();
    int total = 0, matched = 0;
    for (auto& w : words)
    {
        int s = 0;
        if (t.contains (w)) s += 6;
        if (k.contains (w)) s += 4;
        const int timesInBody = (b.length() - b.replace (w, {}).length()) / w.length();
        s += jmin (4, timesInBody);
        if (s > 0) ++matched;
        total += s;
    }
    // articles that match more of the words come first
    return total > 0 ? matched * 100 + total : 0;
}

void HelpPanel::rebuildList()
{
    rows.clear();
    auto& all = getHelpArticles();

    // keep the words that carry meaning ("how do I add a module" -> "add module")
    static const StringArray ignore { "how", "do", "does", "i", "a", "an", "the", "to", "is", "it", "my", "me", "can", "you",
                                      "what", "why", "where", "when", "of", "in", "on", "and", "or", "with", "for", "make",
                                      "get", "use", "using", "this", "that", "there", "are", "be", "should", "want", "would" };
    StringArray words;
    for (auto w : StringArray::fromTokens (search.getText().toLowerCase(), " ,.?!:;\"'()/", ""))
    {
        w = w.trim();
        if (w.isEmpty() || ignore.contains (w)) continue;
        if (w.length() > 4 && w.endsWith ("s")) w = w.dropLastCharacters (1);   // modules -> module, beats -> beat
        words.addIfNotAlreadyThere (w);
    }
    // a search made only of small words ("how do I make") still searches with them
    if (words.isEmpty())
        for (auto w : StringArray::fromTokens (search.getText().toLowerCase(), " ,.?!", ""))
            if (w.trim().length() >= 3) words.addIfNotAlreadyThere (w.trim());

    if (words.isEmpty())
    {
        String lastSection;
        for (int i = 0; i < all.size(); ++i)
        {
            if (all[i].section != lastSection)
                rows.add ({ true, all[i].section, -1 }), lastSection = all[i].section;
            rows.add ({ false, all[i].title, i });
        }
    }
    else
    {
        Array<std::pair<int, int>> hits;   // score, article
        for (int i = 0; i < all.size(); ++i)
            if (auto s = score (all[i], words))
                hits.add ({ s, i });
        std::stable_sort (hits.begin(), hits.end(), [] (auto& x, auto& y) { return x.first > y.first; });

        if (! hits.isEmpty())
            rows.add ({ true, String (hits.size()) + (hits.size() == 1 ? TRANS (" match") : TRANS (" matches")), -1 });
        for (auto& h : hits)
            rows.add ({ false, all[h.second].title, h.second });
    }

    noResults.setVisible (rows.isEmpty());
    list.updateContent();
    list.deselectAllRows();

    // show the best match straight away while typing
    if (words.isEmpty())
        showArticle (currentArticle >= 0 ? currentArticle : 0);
    else if (rows.size() > 1)
        showArticle (rows[1].article);
    list.repaint();
}

int HelpPanel::getNumRows()   { return rows.size(); }

void HelpPanel::paintListBoxItem (int row, Graphics& g, int width, int height, bool selected)
{
    if (! isPositiveAndBelow (row, rows.size()))
        return;

    auto& r = rows.getReference (row);
    if (r.isHeader)
    {
        g.setColour (SC::cyan);
        g.setFont (uiFont (13.0f, true));
        g.drawText (r.text.toUpperCase(), 12, 0, width - 24, height - 4, Justification::bottomLeft);
        return;
    }

    if (selected)
    {
        g.setColour (SC::yellow);
        g.fillRect (0, 2, 4, height - 4);
        g.setColour (SC::panelHi);
        g.fillRect (4, 2, width - 4, height - 4);
    }
    g.setColour (selected ? SC::yellow : SC::ink);
    g.setFont (uiFont (16.0f, selected));
    g.drawText (r.text, 20, 0, width - 28, height, Justification::centredLeft, true);
}

void HelpPanel::listBoxItemClicked (int row, const MouseEvent&)
{
    if (isPositiveAndBelow (row, rows.size()) && ! rows[row].isHeader)
        showArticle (rows[row].article);
}

void HelpPanel::selectedRowsChanged (int row)
{
    if (! isPositiveAndBelow (row, rows.size()))
        return;
    if (rows[row].isHeader)
    {
        // skip over headers when moving with the arrow keys
        const int next = row + 1 < rows.size() ? row + 1 : row - 1;
        if (isPositiveAndBelow (next, rows.size()) && ! rows[next].isHeader)
            list.selectRow (next);
        return;
    }
    if (rows[row].article != currentArticle)
        showArticle (rows[row].article);
}
