// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "JoinJamView.h"

using namespace juce;
namespace SC = Sonicgunk::Colours;

namespace
{
    const String codeAlphabet = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    const String groupPrefix  = "sonicgunk2033-";
    constexpr int codeLength  = 6;
    constexpr int tickHz      = 10;
    constexpr uint32 joinTimeoutMs = 20000;

    // middle dot separator; built from its code point so it survives any source encoding
    const String dot = String ("  ") + String::charToString ((juce_wchar) 0x00b7) + "  ";

    void styleButton (TextButton& b, Colour bg, Colour text)
    {
        b.setColour (TextButton::buttonColourId, bg);
        b.setColour (TextButton::textColourOffId, text);
        b.setColour (TextButton::textColourOnId, text);
    }

    void styleFieldLabel (Label& l, const String& text)
    {
        l.setText (text, dontSendNotification);
        l.setFont (Sonicgunk::uiFont (15.0f, true));
        l.setColour (Label::textColourId, SC::muted);
        l.setBorderSize ({ 0, 2, 0, 0 });
    }

    void styleEditor (TextEditor& e, float fontHeight, const String& hint)
    {
        e.setFont (Sonicgunk::uiFont (fontHeight));
        e.setIndents (14, 0);
        e.setJustification (Justification::centredLeft);
        e.setTextToShowWhenEmpty (hint, SC::muted.withAlpha (0.6f));
        e.setSelectAllWhenFocused (true);
    }
}

//==============================================================================
class JoinJamView::PlayerList : public Component
{
public:
    struct Player
    {
        String name;
        bool isYou = false, connected = true, hearing = false;
        int syncTenths = -1;   // loop-sync delay in tenths of a second, -1 = not synced
        bool operator== (const Player& o) const
        {
            return name == o.name && isYou == o.isYou && connected == o.connected && hearing == o.hearing
                && syncTenths == o.syncTenths;
        }
    };

    void setPlayers (const Array<Player>& newPlayers)
    {
        if (newPlayers == players)
            return;
        players = newPlayers;
        repaint();
    }

    int getNumPlayers() const { return players.size(); }

    void paint (Graphics& g) override
    {
        constexpr int rowH = 40;
        auto area = getLocalBounds();

        if (players.size() <= 1)
        {
            g.setColour (SC::muted);
            g.setFont (Sonicgunk::uiFont (16.0f));
            auto r = area;
            r.removeFromTop (rowH);
            g.drawFittedText (TRANS ("Nobody else is here yet. Send your friends the room code."),
                              r.reduced (6, 4), Justification::centredTop, 2);
        }

        for (auto& p : players)
        {
            auto row = area.removeFromTop (rowH);
            if (row.getBottom() > getHeight())
                break;

            auto jack = row.removeFromLeft (rowH).toFloat().withSizeKeepingCentre (20.0f, 20.0f);
            bool lit = p.isYou || p.hearing;

            if (lit)
            {
                g.setColour (SC::yellow.withAlpha (0.22f));
                g.fillEllipse (jack.expanded (6.0f));
            }
            g.setColour (Colours::black);
            g.fillEllipse (jack);
            g.setColour (lit ? SC::yellow : Colour (0xff3a4152));
            g.drawEllipse (jack.reduced (1.5f), 3.0f);
            if (lit)
                g.fillEllipse (jack.reduced (6.0f));

            String status;
            Colour statusColour = SC::muted;
            if (p.isYou)            status = TRANS ("you");
            else if (! p.connected) { status = TRANS ("can't reach them"); statusColour = SC::red; }
            else if (p.hearing)     { status = TRANS ("playing"); statusColour = SC::yellow; }
            else                    status = TRANS ("connected");

            if (! p.isYou && p.connected && p.syncTenths >= 0)
            {
                // loop-sync: how far behind we play them (always a whole interval, minus the network)
                status << "  +" << String (p.syncTenths / 10.0, 1) << " s";
                if (! p.hearing) statusColour = SC::cyan;
            }

            g.setFont (Sonicgunk::uiFont (15.0f));
            g.setColour (statusColour);
            auto statusArea = row.removeFromRight (140);
            g.drawText (status, statusArea.reduced (8, 0), Justification::centredRight);

            g.setFont (Sonicgunk::uiFont (19.0f, true));
            g.setColour (SC::ink);
            g.drawText (p.name, row.reduced (4, 0), Justification::centredLeft, true);

            g.setColour (SC::rule);
            g.fillRect (row.getX(), row.getBottom() - 1, getWidth() - row.getX(), 1);
        }
    }

private:
    Array<Player> players;
};

//==============================================================================
JoinJamView::JoinJamView (SonobusAudioProcessor& proc) : processor (proc)
{
    setLookAndFeel (&lnf);
    setOpaque (true);
    setWantsKeyboardFocus (false);

    styleFieldLabel (nameLabel, TRANS ("YOUR NAME"));
    styleFieldLabel (codeLabel, TRANS ("ROOM CODE"));
    addAndMakeVisible (nameLabel);
    addAndMakeVisible (codeLabel);

    styleEditor (nameEditor, 22.0f, TRANS ("What your friends see"));
    nameEditor.setInputRestrictions (32);
    nameEditor.addListener (this);
    addAndMakeVisible (nameEditor);

    styleEditor (codeEditor, 26.0f, TRANS ("e.g. K7Q-M2X"));
    codeEditor.setInputRestrictions (12, codeAlphabet + codeAlphabet.toLowerCase() + "- ");
    codeEditor.addListener (this);
    addAndMakeVisible (codeEditor);

    styleButton (joinButton, SC::yellow, SC::onYellow);
    joinButton.addListener (this);
    addAndMakeVisible (joinButton);

    styleButton (newJamButton, SC::cyan, SC::onCyan);
    newJamButton.addListener (this);
    addAndMakeVisible (newJamButton);

    inJamLabel.setText (TRANS ("YOU'RE IN THE JAM") + dot + TRANS ("ROOM"), dontSendNotification);
    inJamLabel.setFont (Sonicgunk::uiFont (15.0f, true));
    inJamLabel.setColour (Label::textColourId, SC::muted);
    addChildComponent (inJamLabel);

    roomCodeLabel.setFont (Sonicgunk::headingFont (44.0f));
    roomCodeLabel.setColour (Label::textColourId, SC::cyan);
    addChildComponent (roomCodeLabel);

    styleButton (copyCodeButton, SC::cyan, SC::onCyan);
    copyCodeButton.addListener (this);
    addChildComponent (copyCodeButton);

    playerList = std::make_unique<PlayerList>();
    addChildComponent (*playerList);

    styleButton (muteMicButton, SC::panelHi, SC::ink);
    muteMicButton.setColour (TextButton::buttonOnColourId, SC::red);
    muteMicButton.setColour (TextButton::textColourOnId, Colours::white);
    muteMicButton.setClickingTogglesState (true);
    addChildComponent (muteMicButton);
    muteAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getValueTreeState(), SonobusAudioProcessor::paramMainSendMute, muteMicButton);

    styleButton (leaveButton, SC::panelHi, SC::red);
    leaveButton.addListener (this);
    addChildComponent (leaveButton);

    styleButton (chatButton, SC::panelHi, SC::cyan);
    chatButton.setTooltip (TRANS ("Text chat with everyone in the jam"));
    chatButton.addListener (this);
    addChildComponent (chatButton);

    statusLabel.setFont (Sonicgunk::uiFont (16.0f));
    statusLabel.setJustificationType (Justification::centred);
    statusLabel.setColour (Label::textColourId, SC::cyan);
    addAndMakeVisible (statusLabel);

    audioLabel.setFont (Sonicgunk::uiFont (14.0f));
    audioLabel.setColour (Label::textColourId, SC::muted);
    audioLabel.setMinimumHorizontalScale (0.7f);
    addAndMakeVisible (audioLabel);

    styleButton (studioButton, SC::panelHi, SC::yellow);
    studioButton.setTooltip (TRANS ("Arrange a song from everyone's loops"));
    studioButton.addListener (this);
    addAndMakeVisible (studioButton);

    styleButton (loopsButton, SC::panelHi, SC::yellow);
    loopsButton.setTooltip (TRANS ("Loop Station and the jam's shared tempo"));
    loopsButton.addListener (this);
    addAndMakeVisible (loopsButton);

    styleButton (instrumentButton, SC::panelHi, SC::yellow);
    instrumentButton.setTooltip (TRANS ("Play a built-in synth into the jam"));
    instrumentButton.addListener (this);
    addAndMakeVisible (instrumentButton);

    styleButton (audioSetupButton, SC::panelHi, SC::cyan);
    audioSetupButton.addListener (this);
    addAndMakeVisible (audioSetupButton);

    styleButton (advancedButton, SC::panelHi, SC::muted);
    advancedButton.setTooltip (TRANS ("Show the full mixer and every setting"));
    advancedButton.addListener (this);
    addAndMakeVisible (advancedButton);

    setState (isInGroup() ? State::inJam : State::lobby);
    startTimerHz (tickHz);
}

JoinJamView::~JoinJamView()
{
    muteAttachment.reset();
    setLookAndFeel (nullptr);
}

//==============================================================================
String JoinJamView::normaliseCode (const String& typed)
{
    String out;
    for (auto c : typed.toUpperCase())
        if (codeAlphabet.containsChar (c))
            out += c;   // drops dashes and spaces
    return out;
}

String JoinJamView::formatCode (const String& code)
{
    return code.length() == codeLength ? code.substring (0, 3) + "-" + code.substring (3) : code;
}

String JoinJamView::groupNameForCode (const String& code)  { return groupPrefix + code; }

String JoinJamView::codeForGroupName (const String& group)
{
    return group.startsWith (groupPrefix) ? group.substring (groupPrefix.length()) : String();
}

String JoinJamView::makeNewCode()
{
    auto& rnd = Random::getSystemRandom();
    String code;
    for (int i = 0; i < codeLength; ++i)
        code += codeAlphabet[rnd.nextInt (codeAlphabet.length())];
    return code;
}

void JoinJamView::setUserName (const String& name)  { nameEditor.setText (name, false); }
String JoinJamView::getUserName() const             { return nameEditor.getText().trim(); }

bool JoinJamView::isInGroup() const
{
    return processor.isConnectedToServer() && processor.getCurrentJoinedGroup().isNotEmpty();
}

//==============================================================================
void JoinJamView::joinWithCode (const String& rawCode)
{
    auto name = getUserName();
    if (name.isEmpty())
    {
        setStatus (TRANS ("Type your name first, so friends know who's playing."), SC::red);
        nameEditor.grabKeyboardFocus();
        return;
    }

    auto code = normaliseCode (rawCode);
    if (code.length() != codeLength)
    {
        setStatus (TRANS ("Room codes are 6 characters, like K7Q-M2X."), SC::red);
        codeEditor.grabKeyboardFocus();
        return;
    }

    codeEditor.setText (formatCode (code), false);

    AooServerConnectionInfo info;
    info.userName      = name;
    info.groupName     = groupNameForCode (code);
    info.groupPassword = code;
    info.groupIsPublic = false;
    info.serverHost    = DEFAULT_SERVER_HOST;
    info.serverPort    = DEFAULT_SERVER_PORT;
    info.timestamp     = Time::currentTimeMillis();

    setState (State::joining);
    setStatus (TRANS ("Joining room ") + formatCode (code) + "...", SC::cyan);

    if (onJoin)
        onJoin (info);
}

void JoinJamView::showServerMessage (const String& message)
{
    if (message.isEmpty() || state == State::inJam)
        return;

    auto lower = message.toLowerCase();
    // (an unexpected drop out of a jam is reported by timerCallback, so "disconnected"
    //  isn't treated as an error here: after pressing Leave it's expected)
    bool isError = lower.contains ("fail") || lower.contains ("error") || lower.contains ("unable")
                || lower.contains ("could not") || lower.contains ("couldn't");

    if (isError && state == State::joining)
        setState (State::lobby);

    if (state != State::lobby || isError)
        setStatus (message, isError ? SC::red : SC::cyan);
}

void JoinJamView::setStatus (const String& text, Colour colour)
{
    statusLabel.setColour (Label::textColourId, colour);
    statusLabel.setText (text, dontSendNotification);
}

void JoinJamView::setState (State newState)
{
    state = newState;
    bool lobbyish = state != State::inJam;

    for (Component* c : { (Component*) &nameLabel, (Component*) &nameEditor, (Component*) &codeLabel,
                          (Component*) &codeEditor, (Component*) &joinButton, (Component*) &newJamButton })
        c->setVisible (lobbyish);

    for (Component* c : { (Component*) &inJamLabel, (Component*) &roomCodeLabel, (Component*) &copyCodeButton,
                          (Component*) playerList.get(), (Component*) &muteMicButton, (Component*) &leaveButton,
                          (Component*) &chatButton })
        c->setVisible (! lobbyish);

    bool joining = state == State::joining;
    joinButton.setEnabled (! joining);
    newJamButton.setEnabled (! joining);
    nameEditor.setEnabled (! joining);
    codeEditor.setEnabled (! joining);
    joinButton.setButtonText (joining ? TRANS ("JOINING...") : TRANS ("JOIN JAM"));

    if (joining)
        joinStartedMs = Time::getMillisecondCounter();

    if (state == State::inJam)
        setStatus ({}, SC::cyan);

    updateAudioLabel();
    resized();
    repaint();
}

void JoinJamView::updateAudioLabel()
{
    auto* adm = getAudioDeviceManager ? getAudioDeviceManager() : nullptr;
    auto* dev = adm ? adm->getCurrentAudioDevice() : nullptr;

    if (dev == nullptr)
    {
        audioLabel.setColour (Label::textColourId, SC::red);
        audioLabel.setText (TRANS ("No audio device. Press Audio setup."), dontSendNotification);
        return;
    }

    auto type = adm->getCurrentAudioDeviceType();
    auto ms = dev->getCurrentSampleRate() > 0
                ? roundToInt (1000.0 * dev->getCurrentBufferSizeSamples() / dev->getCurrentSampleRate()) : 0;

    String text = dev->getName();
    if (! dev->getName().containsIgnoreCase (type))
        text << dot << type;
    if (ms > 0)
        text << dot << ms << " ms";

    audioLabel.setColour (Label::textColourId, type == "ASIO" ? SC::muted : SC::muted.brighter (0.2f));
    audioLabel.setText (text, dontSendNotification);
}

//==============================================================================
void JoinJamView::timerCallback()
{
    ++ticks;

    bool inGroup = isInGroup();

    // after pressing Leave, wait until the processor has actually left
    if (leaving && ! inGroup)
        leaving = false;

    if (leaving)
        ; // stay in the lobby
    else if (inGroup && state != State::inJam)
        setState (State::inJam);
    else if (! inGroup && state == State::inJam)
    {
        setState (State::lobby);
        setStatus (TRANS ("Lost the connection to the jam. Press Join Jam to get back in."), SC::red);
    }
    else if (state == State::joining && Time::getMillisecondCounter() - joinStartedMs > joinTimeoutMs)
    {
        setState (State::lobby);
        setStatus (TRANS ("Couldn't get into the jam. Check your internet and try again."), SC::red);
    }

    if (state == State::inJam)
    {
        auto group = processor.getCurrentJoinedGroup();
        auto code = codeForGroupName (group);
        roomCodeLabel.setText (code.isNotEmpty() ? formatCode (code) : group, dontSendNotification);

        auto tempo = processor.getJamClock().getSettings();
        String header = TRANS ("YOU'RE IN THE JAM") + dot + TRANS ("ROOM");
        if (tempo.running)
            header << dot << roundToInt (tempo.bpm) << " BPM  " << tempo.beatsPerBar << "/4";
        if (tempo.running && tempo.loopSyncBars > 0)
            header << dot << TRANS ("LOOP-SYNC ") << tempo.loopSyncBars << (tempo.loopSyncBars == 1 ? TRANS (" BAR") : TRANS (" BARS"));
        inJamLabel.setText (header, dontSendNotification);

        Array<PlayerList::Player> players;
        players.add ({ processor.getCurrentUsername().isNotEmpty() ? processor.getCurrentUsername() : getUserName(),
                       true, true, true });

        for (int i = 0; i < processor.getNumberRemotePeers(); ++i)
        {
            const float syncMs = processor.getRemotePeerLoopSyncDelayMs (i);
            players.add ({ processor.getRemotePeerUserName (i), false,
                           processor.getRemotePeerConnected (i), processor.getRemotePeerRecvActive (i),
                           syncMs >= 0.0f ? roundToInt (syncMs / 100.0f) : -1 });
        }

        playerList->setPlayers (players);
        muteMicButton.setButtonText (muteMicButton.getToggleState() ? TRANS ("Mic muted") : TRANS ("Mute my mic"));

        const bool chatOpen = isChatOpen && isChatOpen();
        const bool unread = ! chatOpen && hasUnreadChat && hasUnreadChat();
        chatButton.setButtonText (chatOpen ? TRANS ("Close chat") : unread ? TRANS ("Chat (new)") : TRANS ("Chat"));
        styleButton (chatButton, unread ? SC::yellow : SC::panelHi, unread ? SC::onYellow : SC::cyan);
    }

    if (ticks % tickHz == 0)
        updateAudioLabel();

    // one subtle glitch flicker on the title, every six seconds
    bool shouldGlitch = (ticks % (6 * tickHz)) < 2;
    if (shouldGlitch != glitching)
    {
        glitching = shouldGlitch;
        repaint (titleArea);
    }
}

void JoinJamView::buttonClicked (Button* b)
{
    if (b == &joinButton)
        joinWithCode (codeEditor.getText());
    else if (b == &newJamButton)
        joinWithCode (makeNewCode());
    else if (b == &copyCodeButton)
    {
        SystemClipboard::copyTextToClipboard (roomCodeLabel.getText());
        setStatus (TRANS ("Code copied. Text it to your friends."), SC::yellow);
    }
    else if (b == &chatButton)
    {
        if (onChat) onChat();
    }
    else if (b == &leaveButton)
    {
        leaving = true;
        setState (State::lobby);
        if (onLeave) onLeave();
        setStatus (TRANS ("You left the jam."), SC::muted);
    }
    else if (b == &studioButton)
    {
        if (studioWindow == nullptr)
            studioWindow = std::make_unique<StudioWindow> (processor);
        studioWindow->showAndFocus();
    }
    else if (b == &loopsButton)
    {
        if (loopWindow == nullptr)
            loopWindow = std::make_unique<LoopStationWindow> (processor);
        loopWindow->showAndFocus();
    }
    else if (b == &instrumentButton)
    {
        if (instrumentWindow == nullptr)
            instrumentWindow = std::make_unique<InstrumentWindow> (processor.getInstrumentHost());
        instrumentWindow->showAndPick();
    }
    else if (b == &audioSetupButton)
    {
        if (onAudioSetup) onAudioSetup();
    }
    else if (b == &advancedButton)
    {
        if (onAdvanced) onAdvanced();
    }
}

void JoinJamView::textEditorReturnKeyPressed (TextEditor& e)
{
    if (&e == &nameEditor && codeEditor.getText().isEmpty())
        codeEditor.grabKeyboardFocus();
    else if (state == State::lobby)
        joinWithCode (codeEditor.getText());
}

void JoinJamView::textEditorTextChanged (TextEditor&)
{
    if (state == State::lobby && statusLabel.findColour (Label::textColourId) == SC::red)
        setStatus ({}, SC::cyan);
}

//==============================================================================
void JoinJamView::paint (Graphics& g)
{
    g.fillAll (SC::bg);

    // faint scanlines
    g.setColour (Colours::white.withAlpha (0.022f));
    for (int y = 0; y < getHeight(); y += 3)
        g.fillRect (0, y, getWidth(), 1);

    // soft cyan and red glows in opposite corners
    g.setGradientFill (ColourGradient (SC::cyan.withAlpha (0.10f), (float) getWidth(), 0.0f,
                                       Colours::transparentBlack, getWidth() * 0.45f, getHeight() * 0.45f, true));
    g.fillRect (getLocalBounds());
    g.setGradientFill (ColourGradient (SC::red.withAlpha (0.08f), 0.0f, (float) getHeight(),
                                       Colours::transparentBlack, getWidth() * 0.4f, getHeight() * 0.55f, true));
    g.fillRect (getLocalBounds());

    // title with chromatic split; a stronger shifted split during the glitch
    auto title = String ("SONICGUNK 2033");
    auto tr = titleArea.withHeight (titleArea.getHeight() - 24);
    g.setFont (Sonicgunk::headingFont ((float) jmin (52, tr.getHeight())));
    int split = glitching ? 4 : 2;
    int shift = glitching ? 2 : 0;
    g.setColour (SC::red);
    g.drawText (title, tr.translated (split + shift, glitching ? 1 : 0), Justification::centredLeft);
    g.setColour (SC::cyan);
    g.drawText (title, tr.translated (-split + shift, glitching ? -1 : 0), Justification::centredLeft);
    g.setColour (SC::yellow);
    g.drawText (title, tr.translated (shift, 0), Justification::centredLeft);

    g.setFont (Sonicgunk::uiFont (17.0f));
    g.setColour (SC::muted);
    g.drawText (TRANS ("Live jamming with your crew. Pick a name, punch in the room code, hit Join."),
                titleArea.withTrimmedTop (titleArea.getHeight() - 24), Justification::centredLeft, true);

    Sonicgunk::drawPanel (g, cardArea.toFloat(), state == State::inJam ? SC::yellow : SC::cyan, 18.0f);
}

void JoinJamView::resized()
{
    auto area = getLocalBounds().reduced (jmax (16, getWidth() / 20), 20);
    area = area.withSizeKeepingCentre (jmin (620, area.getWidth()), area.getHeight());

    titleArea = area.removeFromTop (84);
    area.removeFromTop (14);

    // footer buttons, right-aligned; shrink together when the screen is narrow
    // (e.g. with the chat panel open)
    {
        auto footer = area.removeFromBottom (44);
        const std::pair<TextButton*, int> buttons[] = { { &studioButton, 84 }, { &loopsButton, 78 }, { &instrumentButton, 112 },
                                                        { &audioSetupButton, 112 }, { &advancedButton, 100 } };
        constexpr int gap = 8;
        int wanted = 0;
        for (auto& b : buttons) wanted += b.second + gap;
        const float scale = jmin (1.0f, (float) footer.getWidth() / (float) wanted);
        for (int i = (int) std::size (buttons) - 1; i >= 0; --i)
        {
            buttons[i].first->setBounds (footer.removeFromRight (roundToInt (buttons[i].second * scale)).reduced (0, 4));
            footer.removeFromRight (roundToInt (gap * scale));
        }
    }
    // the audio device gets its own line above the buttons
    audioLabel.setBounds (area.removeFromBottom (18));

    area.removeFromBottom (4);
    statusLabel.setBounds (area.removeFromBottom (30));
    area.removeFromBottom (8);

    cardArea = area;
    auto card = area.reduced (26, 22);

    if (state != State::inJam)
    {
        nameLabel.setBounds (card.removeFromTop (22));
        nameEditor.setBounds (card.removeFromTop (46));
        card.removeFromTop (16);
        codeLabel.setBounds (card.removeFromTop (22));
        codeEditor.setBounds (card.removeFromTop (52));
        card.removeFromTop (20);
        joinButton.setBounds (card.removeFromTop (64));
        card.removeFromTop (14);
        newJamButton.setBounds (card.removeFromTop (44).withSizeKeepingCentre (jmin (260, card.getWidth()), 44));
    }
    else
    {
        inJamLabel.setBounds (card.removeFromTop (22));
        auto codeRow = card.removeFromTop (56);
        copyCodeButton.setBounds (codeRow.removeFromRight (130).withSizeKeepingCentre (130, 40));
        roomCodeLabel.setBounds (codeRow);
        card.removeFromTop (12);

        // Mute | Chat | Leave, sharing the row when it's narrow
        auto bottom = card.removeFromBottom (52);
        const int side = jmin (140, (bottom.getWidth() - 20) / 3);
        leaveButton.setBounds (bottom.removeFromRight (side));
        bottom.removeFromRight (10);
        chatButton.setBounds (bottom.removeFromRight (side));
        bottom.removeFromRight (10);
        muteMicButton.setBounds (bottom);
        card.removeFromBottom (14);

        playerList->setBounds (card);
    }
}
