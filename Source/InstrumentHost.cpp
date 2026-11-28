// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "InstrumentHost.h"

namespace
{
    // headroom so an unexpectedly large audio block still fits without allocating
    int bufferSamplesFor (int blockSize) { return jmax (blockSize, 4096); }
}

InstrumentHost::InstrumentHost()
{
    formatManager.addFormat (new VST3PluginFormat());
}

InstrumentHost::~InstrumentHost()
{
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
    // createPluginInstance already prepared it; release first so the bus layout set
    // above is really applied (JUCE skips a repeat prepare at the same rate/size)
    newInstance->releaseResources();
    newInstance->prepareToPlay (sr, bs);

    auto chans = jmax (2, newInstance->getTotalNumInputChannels(), newInstance->getTotalNumOutputChannels());

    if (onAboutToUnload && instance != nullptr)
        onAboutToUnload();

    std::unique_ptr<AudioPluginInstance> old;
    {
        const ScopedLock sl (swapLock);
        old = std::move (instance);
        instance = std::move (newInstance);
        pluginBuffer.setSize (chans, bufferSamplesFor (bs), false, true, false);
        stereoOut.setSize (2, bufferSamplesFor (bs), false, true, false);
        loadedFile = vst3File;
        keyboardState.reset();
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
        instance->setStateInformation (data.getData(), (int) data.getSize());
}

std::unique_ptr<AudioPluginInstance> InstrumentHost::takeInstance()
{
    const ScopedLock sl (swapLock);
    loadedFile = File();
    cpuLoad = 0.0f;
    return std::move (instance);
}

void InstrumentHost::unload()
{
    if (instance == nullptr)
        return;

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
void InstrumentHost::prepare (double sampleRate, int maxBlockSize)
{
    const ScopedLock sl (swapLock);
    currentSampleRate = sampleRate;
    currentBlockSize = maxBlockSize;
    prepared = true;

    if (instance != nullptr)
    {
        instance->releaseResources();
        instance->prepareToPlay (sampleRate, maxBlockSize);
        auto chans = jmax (2, instance->getTotalNumInputChannels(), instance->getTotalNumOutputChannels());
        pluginBuffer.setSize (chans, bufferSamplesFor (maxBlockSize), false, true, false);
        stereoOut.setSize (2, bufferSamplesFor (maxBlockSize), false, true, false);
    }
}

void InstrumentHost::release()
{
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

    auto peak = jmax (stereoOut.getMagnitude (0, 0, numSamples), stereoOut.getMagnitude (1, 0, numSamples));
    if (peak > outPeak.load())
        outPeak = peak;

    auto elapsedSec = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - start);
    auto blockSec = numSamples / currentSampleRate;
    if (blockSec > 0.0)
        cpuLoad = (float) (elapsedSec / blockSec);

    return &stereoOut;
}
