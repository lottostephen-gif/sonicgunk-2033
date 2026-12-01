// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#pragma once

#include <JuceHeader.h>
#include "JamClock.h"

// A built-in drum machine: eight synthesized drums (no samples) and a 16-step
// sequencer with eight patterns.
//
// Simple to use: press play, click squares. Complex to master: every step can be
// accented, given a chance of playing, or ratcheted into fast repeats; every
// track can have its own length (polyrhythms); every drum has tune, decay, tone
// and drive; and the whole kit goes through swing, grit and a bit crusher.
//
// When the jam's shared tempo is running, the drums lock to its bar grid (they
// start on the next bar line, like loops). Otherwise they run on their own at the
// tempo you set in the Studio.
//
// The output is added to your first input group, like the built-in synth, so the
// jam hears it, the Loop Station can record it, and the recorder captures it.
//
// The UI writes steps and settings through atomics; the audio thread reads them.
class DrumMachine
{
public:
    static constexpr int numTracks = 8;
    static constexpr int numSteps = 16;
    static constexpr int numPatterns = 8;

    enum Voice { kick = 0, snare, clap, closedHat, openHat, tom, rim, cowbell };
    static const char* getTrackName (int track);
    static const char* getTrackShortName (int track);

    // A step, packed in a byte: velocity (0 off, 1 hit, 2 accent), chance (0 always,
    // 1 = 75%, 2 = 50%, 3 = 25%), ratchet (0..3 = 1..4 hits).
    struct Step
    {
        int velocity = 0, chance = 0, ratchet = 0;
        bool isOn() const   { return velocity > 0; }
        uint8 pack() const  { return (uint8) ((velocity & 3) | ((chance & 3) << 2) | ((ratchet & 3) << 4)); }
        static Step unpack (uint8 b)   { Step s; s.velocity = b & 3; s.chance = (b >> 2) & 3; s.ratchet = (b >> 4) & 3; return s; }
        static int chancePercent (int c)   { return 100 - 25 * c; }
    };

    enum Param { tune = 0, decay, tone, drive, pan, level, numParams };
    static const char* getParamName (int p);
    static Range<float> getParamRange (int p);
    static float getParamDefault (int track, int p);

    enum GlobalParam { swing = 0, grit, crush, volume, numGlobals };
    static const char* getGlobalName (int p);

    DrumMachine();

    //== message thread
    Step getStep (int pattern, int track, int step) const   { return Step::unpack (patterns[idx (pattern, track, step)].load()); }
    void setStep (int pattern, int track, int step, Step s)  { patterns[idx (pattern, track, step)] = s.pack(); touch(); }
    int  getLength (int pattern, int track) const            { return lengths[(size_t) (pattern * numTracks + track)].load(); }
    void setLength (int pattern, int track, int len)         { lengths[(size_t) (pattern * numTracks + track)] = jlimit (1, numSteps, len); touch(); }
    void clearPattern (int pattern);
    void copyPattern (int from, int to);
    bool isPatternEmpty (int pattern) const;
    // the starter beats: 0 = none (just the names)
    static StringArray getStarterNames();
    void loadStarter (int pattern, int starter);

    float getParam (int track, int p) const     { return params[(size_t) (track * numParams + p)].load(); }
    void  setParam (int track, int p, float v)  { params[(size_t) (track * numParams + p)] = getParamRange (p).clipValue (v); touch(); }
    float getGlobal (int p) const               { return globals[(size_t) p].load(); }
    void  setGlobal (int p, float v)            { globals[(size_t) p] = jlimit (0.0f, 1.0f, v); touch(); }
    bool  isMuted (int track) const             { return muted[(size_t) track].load(); }
    void  setMuted (int track, bool m)          { muted[(size_t) track] = m; touch(); }

    void setPlaying (bool shouldPlay)   { wantPlaying = shouldPlay; }
    bool isPlayingRequested() const     { return wantPlaying.load(); }
    // true once the pattern is actually running (it may wait for the next bar line)
    bool isRunning() const              { return running.load(); }

    // switches now when stopped, otherwise at the end of the current pattern
    void selectPattern (int p);
    int  getCurrentPattern() const      { return currentPattern.load(); }
    int  getQueuedPattern() const       { return queuedPattern.load(); }

    // which step each track is on (-1 when stopped), and a flash per track on each hit
    int   getPlayStep (int track) const        { return playStep[(size_t) track].load(); }
    float getAndDecayFlash (int track)         { auto v = flash[(size_t) track].load(); flash[(size_t) track] = v * 0.7f; return v; }

    void audition (int track, bool accent = false);

    // saved in %APPDATA%\Sonicgunk 2033\drums.json; the UI saves when this changes
    int getChangeCount() const   { return changeCount.load(); }
    var toVar() const;
    void fromVar (const var&);
    static File getFile();
    void load();
    bool save() const;

    //== audio thread
    void prepare (double sampleRate, int maxBlockSize);
    // renders into `out` (stereo, cleared here); returns true if anything sounded
    bool process (const JamClock& clock, double freeBpm, int numSamples, AudioBuffer<float>& out);

private:
    static size_t idx (int p, int t, int s)   { return (size_t) ((p * numTracks + t) * numSteps + s); }
    void touch()   { ++changeCount; }

    std::array<std::atomic<uint8>, numPatterns * numTracks * numSteps> patterns;
    std::array<std::atomic<int>, numPatterns * numTracks> lengths;
    std::array<std::atomic<float>, numTracks * numParams> params;
    std::array<std::atomic<float>, numGlobals> globals;
    std::array<std::atomic<bool>, numTracks> muted;
    std::atomic<bool> wantPlaying { false }, running { false };
    std::atomic<int> currentPattern { 0 }, queuedPattern { 0 };
    std::array<std::atomic<int>, numTracks> playStep;
    std::array<std::atomic<float>, numTracks> flash;
    std::atomic<uint32> auditionMask { 0 }, auditionAccent { 0 };
    std::atomic<int> changeCount { 0 };

    // ---- audio thread
    struct Svf
    {
        float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
        void set (float fc, float q, double sr);
        void reset()   { ic1 = ic2 = 0; }
        // returns lowpass, writes band and high
        float process (float x, float& bp, float& hp);
    };

    struct VoiceState
    {
        bool active = false;
        double t = 0;         // seconds since the hit
        float vel = 1, ratio = 1, decay = 0.5f, tone = 0.5f, driveAmt = 0, panL = 0.7f, panR = 0.7f, lvl = 0.8f;
        float choke = 1;      // fades to 0 when choked
        bool choking = false;
        double ph[6] {};
        Svf f1, f2;
    };

    void trigger (int track, float velocity);
    float renderVoice (int track, VoiceState& v);
    float noise()   { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (int32) rng * (1.0f / 2147483648.0f); }

    struct Event { int offset; int track; float vel; };

    std::array<VoiceState, numTracks> voices;
    double sampleRate = 48000.0;
    uint32 rng = 0x2033cafe;
    bool wasRunning = false, wasClockRunning = false;
    int64 startStep = 0;          // the global 16th where the pattern started
    bool armed = false;           // waiting for startStep
    double freeBeat = 0;
    std::array<int64, numTracks> decidedStep;
    std::array<bool, numTracks> decidedPass;
    int64 lastSwitchStep = -1;
    float holdL = 0, holdR = 0, holdCount = 0;
};
