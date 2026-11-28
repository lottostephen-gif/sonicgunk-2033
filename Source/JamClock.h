// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>

// The jam's shared tempo grid.
//
// One player (the "leader": whoever set the tempo last) picks the bpm, the beats
// per bar, and the moment beat 0 happens, as a time on their own system clock.
// Everyone else converts that moment to their own clock using the estimated
// offset between the two machines (from SonoBus's peer pings), so every player's
// click and loops land on the same bar lines in real time.
//
// Times are seconds on the local OSC/NTP clock (aoo_osctime_toseconds).
// Message/network threads call the setters; the audio thread calls advance()
// once per block and reads the block's position.
class JamClock
{
public:
    struct Settings
    {
        bool   running = false;
        double bpm = 100.0;
        int    beatsPerBar = 4;
        double anchorLocalSec = 0.0;   // local clock time of beat 0
        int    revision = 0;            // increases with every change; highest wins
        String leader;                  // who set it
        int    loopSyncBars = 0;        // loop-sync: hear everyone this many bars late, on the grid (0 = off)
    };

    Settings getSettings() const;
    void setSettings (const Settings& s);

    // audio thread: call once per block with the local clock time of the block start
    void advance (double blockStartSec, int numSamples, double sampleRate);

    // valid after advance(), audio thread
    bool   isRunning() const          { return blockRunning; }
    double getBlockStartBeat() const   { return blockBeat; }
    double getBeatsPerSample() const   { return beatsPerSample; }
    double getBpm() const              { return blockBpm; }
    int    getBeatsPerBar() const      { return blockBeatsPerBar; }
    int    getLoopSyncBars() const     { return blockRunning ? blockLoopSyncBars : 0; }

    // any thread: rough current beat, for UI display (negative = count-in)
    double getDisplayBeat() const      { return displayBeat.load(); }

private:
    mutable SpinLock lock;
    Settings settings;

    // audio thread state: a sample-counting beat position gently steered towards
    // the wall-clock target, so block timing jitter doesn't wobble the grid
    bool   blockRunning = false;
    double blockBeat = 0.0, beatsPerSample = 0.0, blockBpm = 100.0;
    int    blockBeatsPerBar = 4;
    int    blockLoopSyncBars = 0;
    double nextBeat = 0.0;
    bool   haveNextBeat = false;
    int    lastRevision = -1;
    std::atomic<double> displayBeat { 0.0 };
};
