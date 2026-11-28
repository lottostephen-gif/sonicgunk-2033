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

    // Freeze: the patch is locked (the window closes its editor and won't switch
    // instruments) and the instrument renders on its own high-priority thread a
    // little ahead of the audio, so a CPU spike in a big patch uses up that headroom
    // instead of crackling. Costs a few ms of latency on the instrument only.
    // Message thread only.
    void setFrozen (bool shouldBeFrozen);
    bool isFrozen() const { return frozen.load(); }

    // Extra latency freezing adds, at the current sample rate and block size.
    int getFreezeLatencyMs() const;

    // Times the audio had to play silence because the instrument thread fell
    // behind while frozen (counts since freezing).
    int getFreezeDropouts() const { return dropouts.load(); }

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
    // The jam's tempo and position for this block, passed to the instrument as its
    // host transport (so Cardinal's clocks and Surge's tempo-synced LFOs follow it).
    void setTransport (bool running, double bpm, int beatsPerBar, double blockStartBeat, double beatsPerSample);

    void prepare (double sampleRate, int maxBlockSize);
    void release();

    // Renders numSamples of the instrument into a stereo buffer it owns and returns
    // it, or nullptr when nothing is loaded. midi is consumed (cleared).
    const AudioBuffer<float>* process (int numSamples, MidiBuffer& midi);

private:
    std::unique_ptr<AudioPluginInstance> takeInstance();

    //== transport given to the instrument
    class JamPlayHead : public AudioPlayHead
    {
    public:
        Optional<PositionInfo> getPosition() const override;
        std::atomic<bool> running { false };
        std::atomic<double> bpm { 120.0 }, beat { 0.0 }, beatsPerSample { 0.0 }, sampleRate { 48000.0 };
        std::atomic<int> beatsPerBar { 4 };
        std::atomic<double> aheadBeats { 0.0 };   // set by the freeze thread while rendering ahead
    };
    JamPlayHead playHead;

    //== freeze
    class RenderThread;
    const AudioBuffer<float>* processFrozen (int numSamples, MidiBuffer& midi);   // audio thread, swapLock held
    void renderAhead();      // render thread
    void resetFreezeQueues(); // both locks held
    int freezeTargetFill() const;

    struct QueuedMidi { uint8 bytes[3]; uint8 size; };
    static constexpr int freezeChunk = 256;          // samples rendered per step
    static constexpr int ringCapacity = 16384;
    static constexpr int midiCapacity = 2048;

    std::atomic<bool> frozen { false };
    std::atomic<int> dropouts { 0 };
    bool priming = true;   // audio thread only, reset under both locks
    AbstractFifo audioFifo { ringCapacity };
    AudioBuffer<float> ring { 2, ringCapacity };
    AbstractFifo midiFifo { midiCapacity };
    std::vector<QueuedMidi> midiQueue = std::vector<QueuedMidi> (midiCapacity);
    MidiBuffer renderMidi;
    std::unique_ptr<RenderThread> renderThread;

    AudioPluginFormatManager formatManager;
    std::unique_ptr<AudioPluginInstance> instance;
    File loadedFile;

    // Lock order: renderLock, then swapLock. The audio thread only try-locks
    // swapLock; the render thread only takes renderLock, so audio never waits on it.
    CriticalSection renderLock;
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
