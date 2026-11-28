// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "LoopStation.h"

LoopStation::LoopStation() = default;

//==============================================================================
// message thread

void LoopStation::ensureLayer (Track& t, int index, int samples)
{
    // only touches a layer the audio thread isn't using yet (index >= layerCount)
    auto& layer = t.layers[(size_t) index];
    if (layer == nullptr || layer->getNumSamples() < samples)
        layer = std::make_unique<AudioBuffer<float>> (2, jmax (1, samples));
    layer->clear();
}

void LoopStation::pressMain (int track)
{
    auto& t = tracks[(size_t) track];
    const auto s = t.state.load();

    if (s == State::empty)
        ensureLayer (t, 0, maxFirstPassSamples.load());
    else if ((s == State::playing || s == State::stopped) && t.layerCount.load() < maxLayers)
        ensureLayer (t, t.layerCount.load(), loopSamples (t));

    t.command.store (cmdMain, std::memory_order_release);
}

void LoopStation::stopOrPlay (int track)  { tracks[(size_t) track].command.store (cmdStopOrPlay, std::memory_order_release); }
void LoopStation::undo (int track)        { tracks[(size_t) track].command.store (cmdUndo, std::memory_order_release); }
void LoopStation::clear (int track)       { tracks[(size_t) track].command.store (cmdClear, std::memory_order_release); }

void LoopStation::clearAll()
{
    for (int i = 0; i < numTracks; ++i)
        clear (i);
}

void LoopStation::setArrangementPlan (const ArrangementPlan& p)
{
    const SpinLock::ScopedLockType sl (planLock);
    pendingPlan = p;
}

//==============================================================================
// audio thread: the song decides which tracks play, section by section

void LoopStation::decideArrangementAtBar (int64 jamBar, std::array<int, numTracks>& actions)
{
    actions.fill (arrNone);
    auto stopAll = [&actions] { actions.fill (arrStop); };

    if (! plan.playing)
    {
        if (planWasPlaying)
            stopAll();   // the song was stopped: stop on this bar line
        planWasPlaying = false;
        lastPlanSection = -2;
        return;
    }

    planWasPlaying = true;

    // find the section this bar is in
    int total = 0;
    for (int i = 0; i < plan.numSections; ++i)
        total += jmax (1, plan.bars[(size_t) i]);

    int section = -1, barInSection = 0;
    if (total > 0 && jamBar >= plan.startBar)
    {
        int64 rel = jamBar - plan.startBar;
        if (rel >= total && plan.repeat)
            rel %= total;
        if (rel < total)
        {
            for (int i = 0; i < plan.numSections; ++i)
            {
                const int b = jmax (1, plan.bars[(size_t) i]);
                if (rel < b) { section = i; barInSection = (int) rel; break; }
                rel -= b;
            }
        }
    }

    if (jamBar < plan.startBar)
        return;   // waiting for the song to start

    if (section < 0)
    {
        // past the end of a song that doesn't repeat
        if (lastPlanSection != -1)
            stopAll();
        lastPlanSection = -1;
        return;
    }

    // act at the start of each section (or straight away if we've just joined mid-section)
    if (barInSection != 0 && section == lastPlanSection)
        return;
    lastPlanSection = section;

    const uint8 mask = plan.masks[(size_t) section];
    for (int k = 0; k < numTracks; ++k)
        actions[(size_t) k] = ((mask >> k) & 1) ? (barInSection == 0 ? arrPlayFromTop : arrKeepPlaying) : arrStop;
}

//==============================================================================
// audio thread

void LoopStation::prepare (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    maxFirstPassSamples = (int) (newSampleRate * maxLoopSeconds);

    // recorded loops belong to the old sample rate: start over
    for (auto& t : tracks)
    {
        t.state = State::empty;
        t.layerCount = 0;
        t.lengthBars = 0;
        t.loopSamplesPublished = 0;
        t.lengthSamples = 0;
        t.recordLayer = -1;
        t.recordedBpm = 0.0f;
        t.command = cmdNone;
    }
}

void LoopStation::applyCommand (Track& t, int cmd, const JamClock&)
{
    const auto s = t.state.load();

    auto resetTrack = [&t]
    {
        t.state = State::empty;
        t.layerCount = 0;
        t.lengthBars = 0;
        t.loopSamplesPublished = 0;
        t.lengthSamples = 0;
        t.recordLayer = -1;
        t.position = 0.0f;
        t.recordedBpm = 0.0f;
    };

    switch (cmd)
    {
        case cmdMain:
            switch (s)
            {
                case State::empty:            t.state = State::armedRecord; break;
                case State::armedRecord:      resetTrack(); break;                       // cancel
                case State::recording:        t.state = State::finishingRecord; break;
                case State::playing:
                case State::stopped:
                    if (t.layerCount.load() < maxLayers)
                        t.state = State::armedOverdub;
                    break;
                case State::armedOverdub:     t.state = State::playing; break;           // cancel
                case State::overdubbing:      t.state = State::finishingOverdub; break;
                default: break;
            }
            break;

        case cmdStopOrPlay:
            switch (s)
            {
                case State::playing:
                case State::armedOverdub:
                case State::overdubbing:
                case State::finishingOverdub: t.state = State::armedStop; break;
                case State::armedStop:        t.state = t.recordLayer >= 0 ? State::overdubbing : State::playing; break;
                case State::stopped:          t.state = State::armedPlay; break;
                case State::armedPlay:        t.state = State::stopped; break;
                case State::recording:        t.state = State::finishingRecord; break;
                default: break;
            }
            break;

        case cmdUndo:
            if (t.recordLayer >= 0)
            {
                // throw away the overdub in progress
                t.layerCount = jmax (1, t.layerCount.load() - 1);
                t.recordLayer = -1;
                t.state = s == State::armedStop ? State::armedStop : State::playing;
            }
            else if (s == State::armedOverdub)
            {
                t.state = State::playing;
            }
            else if (t.layerCount.load() > 1)
            {
                t.layerCount = t.layerCount.load() - 1;
            }
            else
            {
                resetTrack();   // undoing the only layer empties the track
            }
            break;

        case cmdClear:
            resetTrack();
            break;

        default:
            break;
    }
}

bool LoopStation::process (const JamClock& clock, const AudioBuffer<float>& input, int inStart, int inChans,
                           int numSamples, AudioBuffer<float>& out)
{
    out.clear (0, numSamples);

    if (! clock.isRunning())
    {
        // without a bar grid nothing can play or record; only clear/undo take effect
        for (auto& t : tracks)
        {
            const int cmd = t.command.load (std::memory_order_acquire);
            if (cmd == cmdClear || cmd == cmdUndo)
            {
                t.command = cmdNone;
                applyCommand (t, cmd, clock);
            }
        }
        return false;
    }

    const double startBeat = clock.getBlockStartBeat();
    const double bps = clock.getBeatsPerSample();          // beats per sample
    const int bpb = clock.getBeatsPerBar();
    if (bps <= 0.0)
        return false;

    // the first bar line at or after the block start, if it falls inside this block
    // (and isn't in the count-in before beat 0)
    const double nextBar = std::ceil (startBeat / bpb - 1.0e-9) * bpb;
    int barIdx = (int) std::ceil ((nextBar - startBeat) / bps - 1.0e-9);
    if (barIdx >= numSamples || nextBar < 0.0)
        barIdx = -1;

    const float* inL = (inStart >= 0 && inStart < input.getNumChannels()) ? input.getReadPointer (inStart) : nullptr;
    const float* inR = (inL != nullptr && inChans > 1 && inStart + 1 < input.getNumChannels()) ? input.getReadPointer (inStart + 1) : inL;
    float* outL = out.getWritePointer (0);
    float* outR = out.getWritePointer (1);

    // pick up the latest song arrangement, and apply it on this block's bar line
    {
        const SpinLock::ScopedTryLockType sl (planLock);
        if (sl.isLocked())
            plan = pendingPlan;
    }
    std::array<int, numTracks> songActions;
    songActions.fill (arrNone);
    if (barIdx >= 0)
        decideArrangementAtBar ((int64) std::llround (nextBar / bpb), songActions);

    bool anySound = false;

    for (int trackIndex = 0; trackIndex < numTracks; ++trackIndex)
    {
        auto& t = tracks[(size_t) trackIndex];
        const int songAction = songActions[(size_t) trackIndex];
        const int cmd = t.command.exchange (cmdNone, std::memory_order_acquire);
        if (cmd != cmdNone)
            applyCommand (t, cmd, clock);

        auto isLooping = [] (State s)
        {
            return s == State::playing || s == State::armedOverdub || s == State::overdubbing
                || s == State::finishingOverdub || s == State::armedStop;
        };

        // a loop only fits the tempo it was recorded at: stop it if the jam's tempo
        // has changed (Play works again once the tempo is back)
        const bool tempoMatches = t.lengthSamples == 0 || std::abs (clock.getBpm() - t.recordedBpm.load()) < 0.01;
        if (! tempoMatches)
        {
            const auto s = t.state.load();
            if (isLooping (s) || s == State::armedPlay)
            {
                t.recordLayer = -1;
                t.state = State::stopped;
            }
        }

        if (t.lengthSamples > 0 && isLooping (t.state.load()))
        {
            double rel = std::fmod (startBeat - t.loopStartBeat, t.loopBeats);
            if (rel < 0.0) rel += t.loopBeats;
            const int expected = jlimit (0, t.lengthSamples - 1, (int) std::lround (rel / t.loopBeats * t.lengthSamples) % t.lengthSamples);
            int diff = std::abs (expected - t.playPos);
            diff = jmin (diff, t.lengthSamples - diff);
            if (diff > 64)
                t.playPos = expected;
        }

        float peak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            // musical transitions happen exactly on the bar line
            if (i == barIdx)
            {
                switch (t.state.load())
                {
                    case State::armedRecord:
                        t.state = State::recording;
                        t.recordStartBeat = nextBar;
                        t.writePos = 0;
                        break;

                    case State::finishingRecord:
                    {
                        const int bars = jmax (1, (int) std::lround ((nextBar - t.recordStartBeat) / bpb));
                        t.loopBeats = (double) bars * bpb;
                        t.lengthSamples = jlimit (1, t.layers[0]->getNumSamples(), (int) std::lround (t.loopBeats / bps));
                        t.loopStartBeat = t.recordStartBeat;
                        t.playPos = 0;
                        t.lengthBars = bars;
                        t.loopSamplesPublished = t.lengthSamples;
                        t.recordedBpm = (float) clock.getBpm();
                        t.layerCount = 1;
                        t.state = State::playing;
                        break;
                    }

                    case State::armedOverdub:
                        t.recordLayer = t.layerCount.load();
                        t.layerCount = t.recordLayer + 1;
                        t.state = State::overdubbing;
                        break;

                    case State::finishingOverdub:
                        t.recordLayer = -1;
                        t.state = State::playing;
                        break;

                    case State::armedStop:
                        t.recordLayer = -1;
                        t.state = State::stopped;
                        break;

                    case State::armedPlay:
                    {
                        double rel = std::fmod (nextBar - t.loopStartBeat, t.loopBeats);
                        if (rel < 0.0) rel += t.loopBeats;
                        t.playPos = (int) std::lround (rel / t.loopBeats * t.lengthSamples) % jmax (1, t.lengthSamples);
                        t.state = State::playing;
                        break;
                    }

                    default: break;
                }

                // then the song arrangement, if it's playing: start/stop this track
                const auto st = t.state.load();
                const bool busyRecording = st == State::recording || st == State::finishingRecord || st == State::armedRecord;
                const bool fitsTempo = std::abs (clock.getBpm() - t.recordedBpm.load()) < 0.01;
                if (songAction != arrNone && t.lengthSamples > 0 && ! busyRecording)
                {
                    if (songAction == arrStop || ! fitsTempo)
                    {
                        if (isLooping (st) || st == State::armedPlay)
                        {
                            t.recordLayer = -1;
                            t.state = State::stopped;
                        }
                    }
                    else
                    {
                        if (st != State::overdubbing && st != State::finishingOverdub)
                        {
                            t.recordLayer = -1;
                            t.state = State::playing;
                        }
                        if (songAction == arrPlayFromTop)
                        {
                            // each section starts its loops from the top
                            t.loopStartBeat = nextBar;
                            t.playPos = 0;
                        }
                    }
                }
            }

            const auto s = t.state.load();
            const float l = inL != nullptr ? inL[i] : 0.0f;
            const float r = inR != nullptr ? inR[i] : 0.0f;

            if (s == State::recording || s == State::finishingRecord)
            {
                auto* layer = t.layers[0].get();
                if (layer != nullptr && t.writePos < layer->getNumSamples())
                {
                    layer->setSample (0, t.writePos, l);
                    layer->setSample (1, t.writePos, r);
                    ++t.writePos;
                    peak = jmax (peak, std::abs (l), std::abs (r));
                }
                else if (s == State::recording)
                {
                    t.state = State::finishingRecord;   // out of room: wrap up at the next bar
                }
            }
            else if (isLooping (s) && t.lengthSamples > 0)
            {
                float sl = 0.0f, sr = 0.0f;
                const int layers = t.layerCount.load();
                for (int k = 0; k < layers; ++k)
                {
                    if (auto* layer = t.layers[(size_t) k].get())
                    {
                        sl += layer->getSample (0, t.playPos);
                        sr += layer->getSample (1, t.playPos);
                    }
                }

                if (t.recordLayer >= 0 && (s == State::overdubbing || s == State::finishingOverdub || s == State::armedStop))
                {
                    if (auto* layer = t.layers[(size_t) t.recordLayer].get())
                    {
                        layer->addSample (0, t.playPos, l);
                        layer->addSample (1, t.playPos, r);
                    }
                }

                outL[i] += sl;
                outR[i] += sr;
                peak = jmax (peak, std::abs (sl), std::abs (sr));

                if (++t.playPos >= t.lengthSamples)
                    t.playPos = 0;
            }
        }

        // progress for the UI
        const auto s = t.state.load();
        if (s == State::recording || s == State::finishingRecord || s == State::armedRecord)
        {
            double rel = std::fmod (startBeat, (double) bpb);
            if (rel < 0.0) rel += bpb;
            t.position = (float) (rel / bpb);
        }
        else if (t.lengthSamples > 0)
        {
            t.position = (float) t.playPos / (float) t.lengthSamples;
        }

        if (peak > t.peak.load())
            t.peak = peak;
        anySound = anySound || peak > 0.0f;
    }

    return anySound;
}
