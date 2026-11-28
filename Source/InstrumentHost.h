// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>

// Hosts one VST3 instrument inside the app. Its audio is mixed into the player's
// first input channel group, so it is sent to the jam like any other input.
// MIDI comes from MIDI devices (via processBlock) and from an on-screen /
// computer keyboard (keyboardState).
//
// Threading: load/unload/getInstance on the message thread only;
// prepare/release/process on the audio thread. A lock that the audio thread only
// try-locks guards the swap, so loading never blocks audio for long.
class InstrumentHost : public ChangeBroadcaster   // changes when an instrument is loaded or removed
{
public:
    InstrumentHost();
    ~InstrumentHost();

    //== message thread
    // Loads the first instrument found in a .vst3 file. Returns an error message,
    // or an empty string on success.
    String loadPlugin (const File& vst3File);
    void unload();

    bool isLoaded() const;
    String getName() const;
    File getLoadedFile() const          { return loadedFile; }
    AudioPluginInstance* getInstance()  { return instance.get(); }   // message thread only

    MidiKeyboardState& getKeyboardState() { return keyboardState; }

    // Fraction of the audio block's time the instrument used last block (0..1+).
    float getCpuLoad() const { return cpuLoad.load(); }

    // Highest output sample (linear) since the last call.
    float getAndResetPeak() { return outPeak.exchange (0.0f); }

    // Called before the instance is destroyed or replaced, e.g. to close its editor.
    std::function<void()> onAboutToUnload;

    // Saved with the app's state so the instrument (and its sound settings) comes
    // back on the next launch. Message thread only.
    ValueTree getStateTree() const;
    void restoreFromStateTree (const ValueTree& tree);
    static const Identifier stateTreeType;

    // "Plugins" folder next to the app's .exe, where the bundled instruments
    // (Surge XT, Cardinal) live.
    static File getBundledPluginsFolder();

    // Bundled instruments first, then .vst3 files/bundles in the standard folders.
    static Array<File> findAvailablePlugins();

    //== audio thread
    void prepare (double sampleRate, int maxBlockSize);
    void release();

    // Renders numSamples of the instrument into a stereo buffer it owns and returns
    // it, or nullptr when nothing is loaded. midi is consumed (cleared).
    const AudioBuffer<float>* process (int numSamples, MidiBuffer& midi);

private:
    std::unique_ptr<AudioPluginInstance> takeInstance();

    AudioPluginFormatManager formatManager;
    std::unique_ptr<AudioPluginInstance> instance;
    File loadedFile;

    CriticalSection swapLock;
    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;
    bool prepared = false;

    AudioBuffer<float> pluginBuffer;   // instance's full channel count
    AudioBuffer<float> stereoOut;
    MidiKeyboardState keyboardState;
    std::atomic<float> cpuLoad { 0.0f };
    std::atomic<float> outPeak { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InstrumentHost)
};
