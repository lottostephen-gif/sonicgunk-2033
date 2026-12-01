// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "JamClock.h"

JamClock::Settings JamClock::getSettings() const
{
    const SpinLock::ScopedLockType sl (lock);
    return settings;
}

void JamClock::setSettings (const Settings& s)
{
    const SpinLock::ScopedLockType sl (lock);
    settings = s;
}

void JamClock::advance (double blockStartSec, int numSamples, double sampleRate)
{
    Settings s;
    {
        const SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked())
        {
            // keep last block's grid going this block
            if (blockRunning)
            {
                blockBeat = nextBeat;
                nextBeat += beatsPerSample * numSamples;
            }
            return;
        }
        s = settings;
    }

    blockRunning = s.running && s.bpm > 0.0 && sampleRate > 0.0;
    if (s.bpm > 0.0)
        blockBpm = s.bpm;   // kept while stopped too: the drum machine runs at it on its own
    if (! blockRunning)
    {
        haveNextBeat = false;
        displayBeat = 0.0;
        return;
    }

    blockBpm = s.bpm;
    blockBeatsPerBar = jmax (1, s.beatsPerBar);
    blockLoopSyncBars = jmax (0, s.loopSyncBars);
    beatsPerSample = s.bpm / 60.0 / sampleRate;

    const double target = (blockStartSec - s.anchorLocalSec) * s.bpm / 60.0;

    if (! haveNextBeat || s.revision != lastRevision)
    {
        blockBeat = target;
    }
    else
    {
        // follow our own sample count, nudged towards the clock; jump if far off
        const double err = target - nextBeat;
        const double errSec = std::abs (err) * 60.0 / s.bpm;
        blockBeat = errSec > 0.020 ? target : nextBeat + err * 0.05;
    }

    lastRevision = s.revision;
    haveNextBeat = true;
    nextBeat = blockBeat + beatsPerSample * numSamples;
    displayBeat = blockBeat;
}
