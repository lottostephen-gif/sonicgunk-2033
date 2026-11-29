// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>

// Plays the built-in instrument from the computer keyboard anywhere in the app,
// even after clicking into a plugin's own window (which takes keyboard focus away
// from JUCE). Keys: A W S E D F T G Y H U J K O L P ; (one octave and a bit, like a
// piano), Z / X move down / up an octave.
//
// It stays out of the way while you're typing in a text field (name, room code,
// chat), while Ctrl or Alt is held, and when the app isn't in front.
// Windows only for now; elsewhere the on-screen keyboard's own key handling is used.
class ComputerKeyboard : private Timer
{
public:
    explicit ComputerKeyboard (MidiKeyboardState& state);
    ~ComputerKeyboard() override;

    static bool isSupported();
    static ComputerKeyboard* getActive();

    int getBaseNote() const { return baseNote.load(); }   // MIDI note of the A key
    String describeRange() const;                          // e.g. "C4 to E5"

    // switched off, the keys type normally (say, in a plugin's own search box)
    void setEnabled (bool shouldBeEnabled);
    bool isEnabled() const   { return enabled.load(); }

    // called by the platform hook; returns true if the key was used for a note
    bool handleKey (int virtualKey, bool down);

private:
    void timerCallback() override;
    bool allowed() const;
    void releaseAll();

    MidiKeyboardState& keyboardState;
    std::atomic<int> baseNote { 60 };   // middle C
    std::atomic<bool> enabled { true };
    std::map<int, int> held;            // virtual key -> note it started
    void* hook = nullptr;
};
