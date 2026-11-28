// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "JamClock.h"

// Four loop tracks locked to the jam's shared bar grid.
//
// A track records what you play (your first input group: mic/guitar plus the
// built-in synth, never the other loops), and plays it back into that same input
// group so the jam hears it like live playing. Everything starts and stops on bar
// lines, so loops are always whole bars and stay in time with everyone.
//
// The UI (message thread) sends commands; the audio thread acts on them at the
// right musical moment. Memory for a recording is allocated by the message thread
// when the button is pressed, never on the audio thread.
class LoopStation
{
public:
    static constexpr int numTracks = 4;
    static constexpr int maxLayers = 6;
    static constexpr double maxLoopSeconds = 60.0;

    enum class State
    {
        empty,
        armedRecord,       // waiting for the next bar to start recording
        recording,
        finishingRecord,   // recording until the next bar line, then loop
        playing,
        armedOverdub,
        overdubbing,
        finishingOverdub,
        armedStop,
        stopped,
        armedPlay
    };

    LoopStation();

    //== message thread
    // The one big button: record / finish recording / overdub / finish overdub.
    void pressMain (int track);
    void stopOrPlay (int track);
    void undo (int track);
    void clear (int track);
    void clearAll();

    State getState (int track) const          { return tracks[(size_t) track].state.load(); }
    float getPosition (int track) const       { return tracks[(size_t) track].position.load(); }   // 0..1 through the loop
    int   getLengthBars (int track) const     { return tracks[(size_t) track].lengthBars.load(); }
    int   getLayerCount (int track) const     { return tracks[(size_t) track].layerCount.load(); }
    float getAndResetPeak (int track)         { return tracks[(size_t) track].peak.exchange (0.0f); }
    // tempo the loop was recorded at; it can only play at that tempo (0 = none yet)
    float getRecordedBpm (int track) const    { return tracks[(size_t) track].recordedBpm.load(); }
    bool  isFull (int track) const            { return getLayerCount (track) >= maxLayers; }

    // The song arrangement, reduced to what this player's tracks do: per section,
    // its length and which of our 4 tracks play (bit mask). While the song plays,
    // tracks are started (from the top of the loop) or stopped at each section's
    // first bar line. Message/network threads.
    struct ArrangementPlan
    {
        static constexpr int maxSections = 64;
        bool  playing = false;
        bool  repeat = true;
        int64 startBar = 0;
        int   numSections = 0;
        std::array<int, maxSections> bars {};
        std::array<uint8, maxSections> masks {};
    };
    void setArrangementPlan (const ArrangementPlan& plan);

    //== audio thread
    void prepare (double sampleRate, int maxBlockSize);

    // Records from `input` (channels inStart.. of the first input group, as captured
    // before loops are added) and renders all tracks into `out` (stereo, cleared
    // here). Returns true if any track produced sound.
    bool process (const JamClock& clock, const AudioBuffer<float>& input, int inStart, int inChans,
                  int numSamples, AudioBuffer<float>& out);

private:
    enum Command { cmdNone = 0, cmdMain, cmdStopOrPlay, cmdUndo, cmdClear };

    struct Track
    {
        std::atomic<State> state { State::empty };
        std::atomic<int> command { cmdNone };
        std::atomic<int> layerCount { 0 };
        std::atomic<int> lengthBars { 0 };
        std::atomic<float> position { 0.0f };
        std::atomic<float> peak { 0.0f };
        std::atomic<int> loopSamplesPublished { 0 };   // loop length, for sizing overdub layers
        std::atomic<float> recordedBpm { 0.0f };

        std::array<std::unique_ptr<AudioBuffer<float>>, maxLayers> layers;

        // audio thread only
        int lengthSamples = 0;      // loop length; 0 while recording the first pass
        double loopStartBeat = 0.0; // beat where the loop's first bar began
        double loopBeats = 0.0;
        double recordStartBeat = 0.0;
        int writePos = 0;           // first recording
        int playPos = 0;
        int recordLayer = -1;       // layer being written while overdubbing
    };

    void applyCommand (Track& t, int cmd, const JamClock& clock);
    void ensureLayer (Track& t, int index, int samples);   // message thread
    static int loopSamples (const Track& t) { return jmax (1, t.loopSamplesPublished.load()); }

    // audio thread: what the song wants each track to do at this bar line
    enum ArrangementAction { arrNone = 0, arrPlayFromTop, arrKeepPlaying, arrStop };
    void decideArrangementAtBar (int64 jamBar, std::array<int, numTracks>& actions);

    std::array<Track, numTracks> tracks;
    double sampleRate = 48000.0;

    SpinLock planLock;
    ArrangementPlan pendingPlan;   // guarded by planLock
    ArrangementPlan plan;          // audio thread copy
    int lastPlanSection = -2;      // audio thread: section last applied (-1 = past the end)
    bool planWasPlaying = false;
    std::atomic<int> maxFirstPassSamples { 48000 * 60 };
};
