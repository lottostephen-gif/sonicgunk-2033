// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonicgunkLookAndFeel.h"
#include "HelpContent.h"

// The HELP tab: a search box and topic list on the left, the article on the right.
// Everything is built in; nothing goes online.
class HelpPanel : public Component, private ListBoxModel
{
public:
    HelpPanel();
    ~HelpPanel() override;

    void paint (Graphics&) override;
    void resized() override;

    void showArticle (int articleIndex);
    void setSearch (const String& text);

private:
    class ArticleView;

    struct Row { bool isHeader; String text; int article; };

    void rebuildList();
    static int score (const HelpArticle&, const StringArray& words);

    int getNumRows() override;
    void paintListBoxItem (int row, Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const MouseEvent&) override;
    void selectedRowsChanged (int lastRowSelected) override;

    Sonicgunk::LookAndFeel lnf;
    Label title, searchHint, noResults;
    TextEditor search;
    ListBox list { "topics", this };
    std::unique_ptr<ArticleView> article;
    Viewport articleViewport;
    Array<Row> rows;
    int currentArticle = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HelpPanel)
};
