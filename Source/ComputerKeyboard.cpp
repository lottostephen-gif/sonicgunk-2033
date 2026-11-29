// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "ComputerKeyboard.h"

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
    // virtual key -> semitones above the base note (the layout of a piano)
    int semitoneForKey (int vk)
    {
        switch (vk)
        {
            case 'A': return 0;  case 'W': return 1;  case 'S': return 2;  case 'E': return 3;
            case 'D': return 4;  case 'F': return 5;  case 'T': return 6;  case 'G': return 7;
            case 'Y': return 8;  case 'H': return 9;  case 'U': return 10; case 'J': return 11;
            case 'K': return 12; case 'O': return 13; case 'L': return 14; case 'P': return 15;
           #if JUCE_WINDOWS
            case VK_OEM_1: return 16;   // ;
           #endif
            default: return -1;
        }
    }

    ComputerKeyboard* activeInstance = nullptr;

   #if JUCE_WINDOWS
    LRESULT CALLBACK keyboardHookProc (int code, WPARAM wParam, LPARAM lParam)
    {
        if (code == HC_ACTION && activeInstance != nullptr)
        {
            const bool up = (lParam & (1u << 31)) != 0;
            const bool repeat = ! up && (lParam & (1 << 30)) != 0;
            if (! repeat)
                activeInstance->handleKey ((int) wParam, ! up);
        }
        return CallNextHookEx (nullptr, code, wParam, lParam);
    }
   #endif
}

ComputerKeyboard::ComputerKeyboard (MidiKeyboardState& state) : keyboardState (state)
{
   #if JUCE_WINDOWS
    // a hook on our own GUI thread sees key messages for every window it owns,
    // including plugin editors, without taking them away from anyone
    activeInstance = this;
    hook = (void*) SetWindowsHookExW (WH_KEYBOARD, keyboardHookProc, nullptr, GetCurrentThreadId());
   #endif
    startTimerHz (10);
}

ComputerKeyboard::~ComputerKeyboard()
{
   #if JUCE_WINDOWS
    if (hook != nullptr)
        UnhookWindowsHookEx ((HHOOK) hook);
   #endif
    if (activeInstance == this)
        activeInstance = nullptr;
    releaseAll();
}

bool ComputerKeyboard::isSupported()
{
   #if JUCE_WINDOWS
    return true;
   #else
    return false;
   #endif
}

ComputerKeyboard* ComputerKeyboard::getActive()   { return activeInstance; }

String ComputerKeyboard::describeRange() const
{
    const int b = baseNote.load();
    return MidiMessage::getMidiNoteName (b, true, true, 4) + " to " + MidiMessage::getMidiNoteName (b + 16, true, true, 4);
}

void ComputerKeyboard::setEnabled (bool shouldBeEnabled)
{
    enabled = shouldBeEnabled;
    if (! shouldBeEnabled)
        releaseAll();
}

bool ComputerKeyboard::allowed() const
{
    if (! enabled.load())
        return false;

    if (! Process::isForegroundProcess())
        return false;

   #if JUCE_WINDOWS
    if (GetKeyState (VK_CONTROL) < 0 || GetKeyState (VK_MENU) < 0 || GetKeyState (VK_LWIN) < 0 || GetKeyState (VK_RWIN) < 0)
        return false;
   #endif

    // typing in one of our text fields
    if (dynamic_cast<TextEditor*> (Component::getCurrentlyFocusedComponent()) != nullptr)
        return false;

    return true;
}

bool ComputerKeyboard::handleKey (int vk, bool down)
{
    if (! down)
    {
        // always let go of a note we started, even if things changed meanwhile
        auto it = held.find (vk);
        if (it == held.end())
            return false;
        keyboardState.noteOff (1, it->second, 0.0f);
        held.erase (it);
        return true;
    }

    if (! allowed())
        return false;

    if (vk == 'Z' || vk == 'X')
    {
        baseNote = jlimit (12, 96, baseNote.load() + (vk == 'Z' ? -12 : 12));
        return true;
    }

    const int semis = semitoneForKey (vk);
    if (semis < 0 || held.count (vk) > 0)
        return false;

    const int note = jlimit (0, 127, baseNote.load() + semis);
    held[vk] = note;
    keyboardState.noteOn (1, note, 0.8f);
    return true;
}

void ComputerKeyboard::releaseAll()
{
    for (auto& kv : held)
        keyboardState.noteOff (1, kv.second, 0.0f);
    held.clear();
}

void ComputerKeyboard::timerCallback()
{
    // switched to another app with keys held down: don't leave notes hanging
    if (! held.empty() && ! Process::isForegroundProcess())
        releaseAll();
}
