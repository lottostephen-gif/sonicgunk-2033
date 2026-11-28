// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "InstrumentHost.h"

namespace
{
    // headroom so an unexpectedly large audio block still fits without allocating
    int bufferSamplesFor (int blockSize) { return jmax (blockSize, 4096); }
}

//==============================================================================
class InstrumentHost::RenderThread : public Thread
{
public:
    explicit RenderThread (InstrumentHost& h) : Thread ("Sonicgunk instrument"), host (h) {}

    void run() override
    {
        while (! threadShouldExit())
        {
            host.renderAhead();
            wait (5);   // woken early by the audio thread after each block
        }
    }

private:
    InstrumentHost& host;
};

//==============================================================================
Optional<AudioPlayHead::PositionInfo> InstrumentHost::JamPlayHead::getPosition() const
{
    PositionInfo info;
    const double b = beat.load() + aheadBeats.load();
    const int bpb = jmax (1, beatsPerBar.load());
    const bool playing = running.load() && b >= 0.0;   // stopped during the count-in

    info.setBpm (bpm.load());
    info.setTimeSignature (TimeSignature { bpb, 4 });
    info.setIsPlaying (playing);
    info.setIsRecording (false);
    info.setIsLooping (false);

    const double ppq = jmax (0.0, b);
    info.setPpqPosition (ppq);
    info.setPpqPositionOfLastBarStart (std::floor (ppq / bpb) * bpb);
    info.setBarCount ((int64) std::floor (ppq / bpb));

    const double secs = ppq * 60.0 / jmax (1.0, bpm.load());
    info.setTimeInSeconds (secs);
    info.setTimeInSamples ((int64) (secs * sampleRate.load()));
    return info;
}

void InstrumentHost::setTransport (bool running, double bpm, int beatsPerBar, double blockStartBeat, double beatsPerSample)
{
    playHead.running = running;
    playHead.bpm = bpm;
    playHead.beatsPerBar = beatsPerBar;
    playHead.beat = blockStartBeat;
    playHead.beatsPerSample = beatsPerSample;
}

//==============================================================================
InstrumentHost::InstrumentHost()
{
    formatManager.addFormat (new VST3PluginFormat());
    renderThread = std::make_unique<RenderThread> (*this);
}

InstrumentHost::~InstrumentHost()
{
    renderThread->stopThread (2000);
    removeAllChangeListeners();
    onAboutToUnload = nullptr;
    unload();
}

//==============================================================================
String InstrumentHost::loadPlugin (const File& vst3File)
{
    if (! vst3File.exists())
        return TRANS ("That file doesn't exist.");

    VST3PluginFormat vst3;
    OwnedArray<PluginDescription> found;
    vst3.findAllTypesForFile (found, vst3File.getFullPathName());

    if (found.isEmpty())
        return TRANS ("No VST3 plugin found in ") + vst3File.getFileName();

    // prefer an instrument; fall back to whatever the file offers
    const PluginDescription* desc = found.getFirst();
    for (auto* d : found)
        if (d->isInstrument) { desc = d; break; }

    double sr;
    int bs;
    {
        const ScopedLock sl (swapLock);
        sr = currentSampleRate;
        bs = currentBlockSize;
    }

    String error;
    auto newInstance = formatManager.createPluginInstance (*desc, sr, bs, error);
    if (newInstance == nullptr)
        return error.isNotEmpty() ? error : TRANS ("The plugin couldn't be opened.");

    // stereo out of the main bus, nothing else
    newInstance->disableNonMainBuses();
    if (newInstance->getBusCount (false) > 0)
        newInstance->setChannelLayoutOfBus (false, 0, AudioChannelSet::stereo());
    if (newInstance->getBusCount (true) > 0)
        newInstance->setChannelLayoutOfBus (true, 0, AudioChannelSet::disabled());

    newInstance->setNonRealtime (false);
    newInstance->setPlayHead (&playHead);
    // createPluginInstance already prepared it; release first so the bus layout set
    // above is really applied (JUCE skips a repeat prepare at the same rate/size)
    newInstance->releaseResources();
    newInstance->prepareToPlay (sr, bs);

    auto chans = jmax (2, newInstance->getTotalNumInputChannels(), newInstance->getTotalNumOutputChannels());

    if (onAboutToUnload && instance != nullptr)
        onAboutToUnload();

    std::unique_ptr<AudioPluginInstance> old;
    {
        const ScopedLock rl (renderLock);
        const ScopedLock sl (swapLock);
        old = std::move (instance);
        instance = std::move (newInstance);
        pluginBuffer.setSize (chans, bufferSamplesFor (bs), false, true, false);
        stereoOut.setSize (2, bufferSamplesFor (bs), false, true, false);
        loadedFile = vst3File;
        keyboardState.reset();
        resetFreezeQueues();
    }

    if (old != nullptr)
        old->releaseResources();

    sendChangeMessage();
    return {};
}

//==============================================================================
File InstrumentHost::getBundledPluginsFolder()
{
    return File::getSpecialLocation (File::currentExecutableFile).getParentDirectory().getChildFile ("Plugins");
}

Array<File> InstrumentHost::findAvailablePlugins()
{
    VST3PluginFormat vst3;
    Array<File> bundled, system;

    auto bundledDir = getBundledPluginsFolder();
    if (bundledDir.isDirectory())
        for (auto& id : vst3.searchPathsForPlugins (FileSearchPath (bundledDir.getFullPathName()), true, false))
            bundled.addIfNotAlreadyThere (File (id));

    for (auto& id : vst3.searchPathsForPlugins (vst3.getDefaultLocationsToSearch(), true, false))
    {
        File f (id);
        // skip a system copy of something we already bundle
        bool dup = false;
        for (auto& b : bundled)
            dup = dup || b.getFileName().equalsIgnoreCase (f.getFileName());
        if (! dup)
            system.addIfNotAlreadyThere (f);
    }

    bundled.sort();
    system.sort();
    bundled.addArray (system);
    return bundled;
}

//==============================================================================
const Identifier InstrumentHost::stateTreeType ("SonicgunkInstrument");

namespace
{
    const Identifier fileProp ("file");
    const Identifier pluginStateProp ("pluginState");
    const Identifier frozenProp ("frozen");
}

ValueTree InstrumentHost::getStateTree() const
{
    ValueTree tree (stateTreeType);

    // an empty file means "no instrument", so removing one is remembered too
    tree.setProperty (fileProp, instance != nullptr ? loadedFile.getFullPathName() : String(), nullptr);

    if (instance != nullptr)
    {
        MemoryBlock data;
        instance->getStateInformation (data);
        if (data.getSize() > 0)
            tree.setProperty (pluginStateProp, data.toBase64Encoding(), nullptr);
        tree.setProperty (frozenProp, isFrozen(), nullptr);
    }

    return tree;
}

void InstrumentHost::restoreFromStateTree (const ValueTree& tree)
{
    if (! tree.hasType (stateTreeType))
        return;

    auto path = tree.getProperty (fileProp).toString();

    if (path.isEmpty())
    {
        unload();
        return;
    }

    File file (path);

    // the app folder may have moved since: look for the same plugin in our bundle
    if (! file.exists())
    {
        auto bundled = getBundledPluginsFolder().getChildFile (file.getFileName());
        if (bundled.exists())
            file = bundled;
    }

    if (file != loadedFile || instance == nullptr)
    {
        // a missing plugin (uninstalled or moved) just leaves the slot empty
        if (! file.exists() || loadPlugin (file).isNotEmpty())
        {
            DBG ("Couldn't restore instrument " << path);
            return;
        }
    }

    MemoryBlock data;
    if (instance != nullptr && data.fromBase64Encoding (tree.getProperty (pluginStateProp).toString()) && data.getSize() > 0)
    {
        // don't let the render thread run the plugin while its state is replaced
        const ScopedLock rl (renderLock);
        instance->setStateInformation (data.getData(), (int) data.getSize());
    }

    setFrozen ((bool) tree.getProperty (frozenProp, false));
}

std::unique_ptr<AudioPluginInstance> InstrumentHost::takeInstance()
{
    const ScopedLock rl (renderLock);
    const ScopedLock sl (swapLock);
    loadedFile = File();
    cpuLoad = 0.0f;
    resetFreezeQueues();
    return std::move (instance);
}

void InstrumentHost::unload()
{
    if (instance == nullptr)
        return;

    setFrozen (false);

    if (onAboutToUnload)
        onAboutToUnload();

    if (auto old = takeInstance())
        old->releaseResources();

    sendChangeMessage();
}

bool InstrumentHost::isLoaded() const   { return instance != nullptr; }

String InstrumentHost::getName() const
{
    return instance != nullptr ? instance->getName() : String();
}

//==============================================================================
void InstrumentHost::setFrozen (bool shouldBeFrozen)
{
    if (shouldBeFrozen && instance == nullptr)
        shouldBeFrozen = false;

    if (frozen.load() == shouldBeFrozen)
        return;

    {
        const ScopedLock rl (renderLock);
        const ScopedLock sl (swapLock);
        frozen = shouldBeFrozen;
        resetFreezeQueues();
        keyboardState.allNotesOff (0);   // don't leave notes hanging across the switch
    }

    if (shouldBeFrozen)
        renderThread->startThread (Thread::Priority::highest);
    else
        renderThread->stopThread (2000);

    sendChangeMessage();
}

int InstrumentHost::freezeTargetFill() const
{
    // one device block plus one chunk of headroom
    return jmin (ringCapacity - freezeChunk, currentBlockSize + freezeChunk);
}

int InstrumentHost::getFreezeLatencyMs() const
{
    // Compared with playing live: after each block is played, one chunk of rendered
    // audio is still queued ahead of a new note, and a note can wait up to one
    // chunk to be picked up by the render thread.
    const int extraSamples = 2 * freezeChunk;
    return currentSampleRate > 0.0 ? roundToInt (1000.0 * extraSamples / currentSampleRate) : 0;
}

void InstrumentHost::resetFreezeQueues()
{
    audioFifo.reset();
    midiFifo.reset();
    priming = true;
    dropouts = 0;
}

void InstrumentHost::renderAhead()
{
    const ScopedLock rl (renderLock);

    if (! frozen.load() || instance == nullptr || ! prepared)
        return;

    const int target = freezeTargetFill();
    const auto outChans = instance->getTotalNumOutputChannels();

    while (audioFifo.getNumReady() < target && audioFifo.getFreeSpace() >= freezeChunk
           && ! renderThread->threadShouldExit())
    {
        // everything played since the last chunk starts this chunk (at most ~5 ms late)
        renderMidi.clear();
        {
            int s1, n1, s2, n2;
            const int count = midiFifo.getNumReady();
            midiFifo.prepareToRead (count, s1, n1, s2, n2);
            for (int i = 0; i < n1; ++i) renderMidi.addEvent (midiQueue[(size_t) (s1 + i)].bytes, midiQueue[(size_t) (s1 + i)].size, 0);
            for (int i = 0; i < n2; ++i) renderMidi.addEvent (midiQueue[(size_t) (s2 + i)].bytes, midiQueue[(size_t) (s2 + i)].size, 0);
            midiFifo.finishedRead (n1 + n2);
        }

        // this chunk plays after everything already queued
        playHead.aheadBeats = audioFifo.getNumReady() * playHead.beatsPerSample.load();

        auto start = Time::getHighResolutionTicks();

        AudioBuffer<float> block (pluginBuffer.getArrayOfWritePointers(), pluginBuffer.getNumChannels(), freezeChunk);
        block.clear();
        instance->processBlock (block, renderMidi);

        auto elapsedSec = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - start);
        cpuLoad = (float) (elapsedSec / (freezeChunk / currentSampleRate));

        int s1, n1, s2, n2;
        audioFifo.prepareToWrite (freezeChunk, s1, n1, s2, n2);
        for (int ch = 0; ch < 2; ++ch)
        {
            const int src = outChans <= 0 ? -1 : jmin (ch, outChans - 1);
            if (src < 0)
            {
                if (n1 > 0) ring.clear (ch, s1, n1);
                if (n2 > 0) ring.clear (ch, s2, n2);
            }
            else
            {
                if (n1 > 0) ring.copyFrom (ch, s1, block, src, 0, n1);
                if (n2 > 0) ring.copyFrom (ch, s2, block, src, n1, n2);
            }
        }
        audioFifo.finishedWrite (n1 + n2);
    }
}

const AudioBuffer<float>* InstrumentHost::processFrozen (int numSamples, MidiBuffer& midi)
{
    // queue this block's notes for the render thread (3-byte messages only)
    for (const auto meta : midi)
    {
        if (meta.numBytes > 3 || midiFifo.getFreeSpace() < 1)
            continue;
        int s1, n1, s2, n2;
        midiFifo.prepareToWrite (1, s1, n1, s2, n2);
        auto& q = midiQueue[(size_t) (n1 > 0 ? s1 : s2)];
        q.size = (uint8) meta.numBytes;
        std::memcpy (q.bytes, meta.data, (size_t) meta.numBytes);
        midiFifo.finishedWrite (1);
    }
    midi.clear();

    stereoOut.clear (0, numSamples);

    const int ready = audioFifo.getNumReady();
    if (priming && ready >= freezeTargetFill() - freezeChunk)
        priming = false;   // enough audio queued up to start playing it

    if (! priming)
    {
        const int toRead = jmin (numSamples, ready);
        int s1, n1, s2, n2;
        audioFifo.prepareToRead (toRead, s1, n1, s2, n2);
        for (int ch = 0; ch < 2; ++ch)
        {
            if (n1 > 0) stereoOut.copyFrom (ch, 0, ring, ch, s1, n1);
            if (n2 > 0) stereoOut.copyFrom (ch, n1, ring, ch, s2, n2);
        }
        audioFifo.finishedRead (n1 + n2);

        if (toRead < numSamples)
            ++dropouts;
    }

    renderThread->notify();
    return &stereoOut;
}

//==============================================================================
void InstrumentHost::prepare (double sampleRate, int maxBlockSize)
{
    const ScopedLock rl (renderLock);
    const ScopedLock sl (swapLock);
    currentSampleRate = sampleRate;
    currentBlockSize = maxBlockSize;
    playHead.sampleRate = sampleRate;
    prepared = true;
    resetFreezeQueues();

    if (instance != nullptr)
    {
        instance->releaseResources();
        instance->prepareToPlay (sampleRate, maxBlockSize);
        auto chans = jmax (2, instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels());
        pluginBuffer.setSize (chans, jmax (bufferSamplesFor (maxBlockSize), freezeChunk), false, true, false);
        stereoOut.setSize (2, bufferSamplesFor (maxBlockSize), false, true, false);
    }
}

void InstrumentHost::release()
{
    const ScopedLock rl (renderLock);
    const ScopedLock sl (swapLock);
    prepared = false;
    if (instance != nullptr)
        instance->releaseResources();
}

const AudioBuffer<float>* InstrumentHost::process (int numSamples, MidiBuffer& midi)
{
    const ScopedTryLock sl (swapLock);

    if (! sl.isLocked() || instance == nullptr || ! prepared
        || numSamples > pluginBuffer.getNumSamples() || numSamples > stereoOut.getNumSamples())
    {
        midi.clear();
        return nullptr;
    }

    // add notes played on the on-screen / computer keyboard
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    const AudioBuffer<float>* result = nullptr;

    if (frozen.load())
    {
        result = processFrozen (numSamples, midi);
    }
    else
    {
        playHead.aheadBeats = 0.0;
        auto start = Time::getHighResolutionTicks();

        AudioBuffer<float> block (pluginBuffer.getArrayOfWritePointers(), pluginBuffer.getNumChannels(), numSamples);
        block.clear();
        instance->processBlock (block, midi);
        midi.clear();

        auto outChans = instance->getTotalNumOutputChannels();
        if (outChans <= 0)
        {
            stereoOut.clear (0, numSamples);
        }
        else
        {
            stereoOut.copyFrom (0, 0, block, 0, 0, numSamples);
            stereoOut.copyFrom (1, 0, block, outChans > 1 ? 1 : 0, 0, numSamples);
        }

        auto elapsedSec = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - start);
        auto blockSec = numSamples / currentSampleRate;
        if (blockSec > 0.0)
            cpuLoad = (float) (elapsedSec / blockSec);

        result = &stereoOut;
    }

    auto peak = jmax (stereoOut.getMagnitude (0, 0, numSamples), stereoOut.getMagnitude (1, 0, numSamples));
    if (peak > outPeak.load())
        outPeak = peak;

    return result;
}
