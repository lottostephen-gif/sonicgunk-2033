// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "SonobusPluginProcessor.h"
#include "SonicgunkLookAndFeel.h"
#include "InstrumentWindow.h"
#include "LoopStationWindow.h"
#include "StudioWindow.h"

// The simple front door of Sonicgunk 2033: type a name and a room code (or start
// a new jam) and press one big button. Once in, it shows who is there, a mic mute
// and Leave. Everything else in SonoBus stays reachable through "Advanced".
class JoinJamView : public Component,
                    private Timer,
                    private Button::Listener,
                    private TextEditor::Listener
{
public:
    explicit JoinJamView (SonobusAudioProcessor& proc);
    ~JoinJamView() override;

    // Asks the editor to connect with these details.
    std::function<void (const AooServerConnectionInfo&)> onJoin;
    std::function<void()> onLeave;
    std::function<void()> onAdvanced;
    std::function<void()> onAudioSetup;
    std::function<void()> onChat;
    std::function<bool()> isChatOpen;
    std::function<bool()> hasUnreadChat;
    std::function<AudioDeviceManager*()> getAudioDeviceManager;

    void setUserName (const String& name);
    String getUserName() const;

    // Messages from the connection layer (errors, "connecting..." and so on).
    void showServerMessage (const String& message);

    // Room codes: 6 characters from an alphabet without look-alikes (no 0/O, 1/I/L).
    static String normaliseCode (const String& typed);
    static String formatCode (const String& code);   // "K7QM2X" -> "K7Q-M2X"
    static String groupNameForCode (const String& code);
    static String codeForGroupName (const String& group);
    static String makeNewCode();

    void paint (Graphics&) override;
    void resized() override;

private:
    enum class State { lobby, joining, inJam };

    class PlayerList;

    void timerCallback() override;
    void buttonClicked (Button*) override;
    void textEditorReturnKeyPressed (TextEditor&) override;
    void textEditorTextChanged (TextEditor&) override;

    void joinWithCode (const String& code);
    void setState (State newState);
    void setStatus (const String& text, Colour colour);
    void updateAudioLabel();
    bool isInGroup() const;

    SonobusAudioProcessor& processor;
    Sonicgunk::LookAndFeel lnf;

    State state = State::lobby;
    uint32 joinStartedMs = 0;
    int ticks = 0;
    bool glitching = false;
    bool leaving = false;

    ::juce::Rectangle<int> titleArea, cardArea;   // Windows' GDI Rectangle() is in scope too

    // lobby
    Label nameLabel, codeLabel;
    TextEditor nameEditor, codeEditor;
    TextButton joinButton { "JOIN JAM" };
    TextButton newJamButton { "Start a new jam" };

    // in the jam
    Label inJamLabel, roomCodeLabel;
    TextButton copyCodeButton { "Copy code" };
    std::unique_ptr<PlayerList> playerList;
    TextButton muteMicButton { "Mute my mic" };
    TextButton leaveButton { "Leave jam" };
    TextButton chatButton { "Chat" };
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> muteAttachment;

    // always
    Label statusLabel, audioLabel;
    TextButton instrumentButton { "Instrument" };
    std::unique_ptr<InstrumentWindow> instrumentWindow;
    TextButton loopsButton { "Loops" };
    std::unique_ptr<LoopStationWindow> loopWindow;
    TextButton studioButton { "Studio" };
    std::unique_ptr<StudioWindow> studioWindow;
    TextButton audioSetupButton { "Audio setup" };
    TextButton advancedButton { "Advanced" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JoinJamView)
};
