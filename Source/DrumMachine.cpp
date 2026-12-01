// SPDX-License-Identifier: GPLv3-or-later
// Sonicgunk 2033 - based on SonoBus by Jesse Chappell

#include "DrumMachine.h"

namespace
{
    constexpr float twoPi = MathConstants<float>::twoPi;

    const char* trackNames[]  = { "Kick", "Snare", "Clap", "Closed hat", "Open hat", "Tom", "Rim", "Cowbell" };
    const char* shortNames[]  = { "KICK", "SNARE", "CLAP", "C-HAT", "O-HAT", "TOM", "RIM", "BELL" };
    const char* paramNames[]  = { "TUNE", "DECAY", "TONE", "DRIVE", "PAN", "LEVEL" };
    const char* globalNames[] = { "SWING", "GRIT", "CRUSH", "VOLUME" };
    const char* paramKeys[]   = { "tune", "decay", "tone", "drive", "pan", "level" };
    const char* globalKeys[]  = { "swing", "grit", "crush", "volume" };

    // Starter beats. One string per track: . off, x hit, X accent, ? 50% chance,
    // r two quick hits. A string shorter than 16 sets that track's length.
    struct Starter { const char* name; const char* tracks[DrumMachine::numTracks]; };
    const Starter starters[] = {
        { "Back beat",          { "X.......X.x.....", "....X.......X...", "", "x.x.x.x.x.x.x.x.", "", "", "", "" } },
        { "Four on the floor",  { "X...X...X...X...", "", "....X.......X...", "x...x...x...x...", "..x...x...x...x.", "", "", "" } },
        { "Boom bap",           { "X......x..X.....", "....X.......X...", "", "x.x.x.x.x.x.x.?x", "", "", ".......x......x.", "" } },
        { "Breakbeat",          { "X.x.......xx....", "....X..x.x..X..x", "", "x.x.x.x.x.x.x.x.", "", "", "", "" } },
        { "Half time",          { "X.........x.....", "........X.......", "", "x.xrx.x.x.xrx...", "..............x.", "", "", "" } },
        { "Motorik",            { "X...x...X.x.x...", "....X.......X...", "", "Xxx?Xxx?Xxx?Xxx?", "", "..............xx", "", "" } },
        { "Polyrhythm 3:4:5",   { "X...X...X...X...", "", "", "x.x.x.x.x.x.x.x.", "", "", "x..", "x...." } },
    };
}

const char* DrumMachine::getTrackName (int t)      { return trackNames[jlimit (0, numTracks - 1, t)]; }
const char* DrumMachine::getTrackShortName (int t) { return shortNames[jlimit (0, numTracks - 1, t)]; }
const char* DrumMachine::getParamName (int p)      { return paramNames[jlimit (0, numParams - 1, p)]; }
const char* DrumMachine::getGlobalName (int p)     { return globalNames[jlimit (0, numGlobals - 1, p)]; }

Range<float> DrumMachine::getParamRange (int p)
{
    if (p == tune) return { -12.0f, 12.0f };
    if (p == pan)  return { -1.0f, 1.0f };
    return { 0.0f, 1.0f };
}

float DrumMachine::getParamDefault (int track, int p)
{
    switch (p)
    {
        case tune:  return 0.0f;
        case decay: return track == openHat ? 0.4f : 0.5f;
        case tone:  return 0.5f;
        case drive: return track == kick ? 0.15f : 0.0f;
        case pan:
        {
            static const float pans[] = { 0.0f, 0.0f, 0.05f, 0.2f, 0.2f, -0.25f, 0.3f, -0.3f };
            return pans[track];
        }
        case level:
        {
            static const float levels[] = { 0.85f, 0.75f, 0.7f, 0.55f, 0.55f, 0.7f, 0.6f, 0.5f };
            return levels[track];
        }
        default: return 0.0f;
    }
}

StringArray DrumMachine::getStarterNames()
{
    StringArray names;
    for (auto& s : starters)
        names.add (s.name);
    return names;
}

//==============================================================================
DrumMachine::DrumMachine()
{
    for (auto& s : patterns) s = 0;
    for (auto& l : lengths)  l = numSteps;
    for (int t = 0; t < numTracks; ++t)
    {
        for (int p = 0; p < numParams; ++p)
            params[(size_t) (t * numParams + p)] = getParamDefault (t, p);
        muted[(size_t) t] = false;
        playStep[(size_t) t] = -1;
        flash[(size_t) t] = 0.0f;
    }
    globals[swing] = 0.0f;
    globals[grit] = 0.15f;
    globals[crush] = 0.0f;
    globals[volume] = 0.7f;
    decidedStep.fill (-1);
    decidedPass.fill (true);

    for (int p = 0; p < 4; ++p)
        loadStarter (p, p);
}

void DrumMachine::clearPattern (int p)
{
    for (int t = 0; t < numTracks; ++t)
    {
        for (int s = 0; s < numSteps; ++s)
            patterns[idx (p, t, s)] = 0;
        lengths[(size_t) (p * numTracks + t)] = numSteps;
    }
    touch();
}

void DrumMachine::copyPattern (int from, int to)
{
    if (from == to) return;
    for (int t = 0; t < numTracks; ++t)
    {
        for (int s = 0; s < numSteps; ++s)
            patterns[idx (to, t, s)] = patterns[idx (from, t, s)].load();
        lengths[(size_t) (to * numTracks + t)] = lengths[(size_t) (from * numTracks + t)].load();
    }
    touch();
}

bool DrumMachine::isPatternEmpty (int p) const
{
    for (int t = 0; t < numTracks; ++t)
        for (int s = 0; s < numSteps; ++s)
            if (getStep (p, t, s).isOn())
                return false;
    return true;
}

void DrumMachine::loadStarter (int p, int starter)
{
    if (! isPositiveAndBelow (starter, (int) std::size (starters))) return;
    clearPattern (p);
    for (int t = 0; t < numTracks; ++t)
    {
        const String row (starters[starter].tracks[t]);
        if (row.isEmpty()) continue;
        for (int s = 0; s < jmin (numSteps, row.length()); ++s)
        {
            Step st;
            switch (row[s])
            {
                case 'x': st.velocity = 1; break;
                case 'X': st.velocity = 2; break;
                case '?': st.velocity = 1; st.chance = 2; break;
                case 'r': st.velocity = 1; st.ratchet = 1; break;
                default: break;
            }
            patterns[idx (p, t, s)] = st.pack();
        }
        if (row.length() < numSteps)
            lengths[(size_t) (p * numTracks + t)] = row.length();
    }
    touch();
}

void DrumMachine::selectPattern (int p)
{
    p = jlimit (0, numPatterns - 1, p);
    queuedPattern = p;
    if (! wantPlaying.load() && ! running.load())
        currentPattern = p;
    touch();
}

void DrumMachine::audition (int track, bool accent)
{
    auditionMask |= (1u << track);
    if (accent) auditionAccent |= (1u << track);
}

//==============================================================================
var DrumMachine::toVar() const
{
    auto root = std::make_unique<DynamicObject>();
    root->setProperty ("version", 1);
    root->setProperty ("pattern", currentPattern.load());

    Array<var> pats;
    for (int p = 0; p < numPatterns; ++p)
    {
        Array<var> tracks;
        for (int t = 0; t < numTracks; ++t)
        {
            String hex;
            for (int s = 0; s < numSteps; ++s)
                hex << String::toHexString ((int) patterns[idx (p, t, s)].load()).paddedLeft ('0', 2);
            auto o = std::make_unique<DynamicObject>();
            o->setProperty ("steps", hex);
            o->setProperty ("length", getLength (p, t));
            tracks.add (var (o.release()));
        }
        pats.add (tracks);
    }
    root->setProperty ("patterns", pats);

    Array<var> kit;
    for (int t = 0; t < numTracks; ++t)
    {
        auto o = std::make_unique<DynamicObject>();
        for (int p = 0; p < numParams; ++p)
            o->setProperty (paramKeys[p], getParam (t, p));
        o->setProperty ("mute", isMuted (t));
        kit.add (var (o.release()));
    }
    root->setProperty ("kit", kit);

    auto g = std::make_unique<DynamicObject>();
    for (int p = 0; p < numGlobals; ++p)
        g->setProperty (globalKeys[p], getGlobal (p));
    root->setProperty ("globals", var (g.release()));
    return var (root.release());
}

void DrumMachine::fromVar (const var& v)
{
    if (! v.isObject()) return;
    if (auto* pats = v.getProperty ("patterns", var()).getArray())
    {
        for (int p = 0; p < jmin (numPatterns, pats->size()); ++p)
        {
            auto* tracks = (*pats)[p].getArray();
            if (tracks == nullptr) continue;
            for (int t = 0; t < jmin (numTracks, tracks->size()); ++t)
            {
                const auto& tv = (*tracks)[t];
                const String hex = tv.getProperty ("steps", String());
                for (int s = 0; s < numSteps; ++s)
                    patterns[idx (p, t, s)] = (uint8) (hex.substring (s * 2, s * 2 + 2).getHexValue32() & 0x3f);
                lengths[(size_t) (p * numTracks + t)] = jlimit (1, numSteps, (int) tv.getProperty ("length", numSteps));
            }
        }
    }
    if (auto* kit = v.getProperty ("kit", var()).getArray())
    {
        for (int t = 0; t < jmin (numTracks, kit->size()); ++t)
        {
            const auto& kv = (*kit)[t];
            for (int p = 0; p < numParams; ++p)
                params[(size_t) (t * numParams + p)] = getParamRange (p).clipValue ((float) (double) kv.getProperty (paramKeys[p], getParamDefault (t, p)));
            muted[(size_t) t] = (bool) kv.getProperty ("mute", false);
        }
    }
    const auto g = v.getProperty ("globals", var());
    for (int p = 0; p < numGlobals; ++p)
        globals[(size_t) p] = jlimit (0.0f, 1.0f, (float) (double) g.getProperty (globalKeys[p], getGlobal (p)));
    const int cur = jlimit (0, numPatterns - 1, (int) v.getProperty ("pattern", 0));
    currentPattern = cur;
    queuedPattern = cur;
}

File DrumMachine::getFile()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
               .getChildFile ("Sonicgunk 2033").getChildFile ("drums.json");
}

void DrumMachine::load()
{
    auto f = getFile();
    if (! f.existsAsFile()) return;
    var v;
    if (JSON::parse (f.loadFileAsString(), v).wasOk())
        fromVar (v);
}

bool DrumMachine::save() const
{
    auto f = getFile();
    f.getParentDirectory().createDirectory();
    return f.replaceWithText (JSON::toString (toVar()));
}

//==============================================================================
void DrumMachine::Svf::set (float fc, float q, double sr)
{
    fc = jlimit (20.0f, (float) (sr * 0.45), fc);
    g = std::tan (MathConstants<float>::pi * fc / (float) sr);
    k = 1.0f / jmax (0.1f, q);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

float DrumMachine::Svf::process (float x, float& bp, float& hp)
{
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    bp = v1;
    hp = x - k * v1 - v2;
    return v2;
}

void DrumMachine::prepare (double sr, int)
{
    sampleRate = sr > 0 ? sr : 48000.0;
    for (auto& v : voices)
        v.active = false;
}

void DrumMachine::trigger (int track, float velocity)
{
    auto& v = voices[(size_t) track];
    v.active = true;
    v.t = 0;
    v.vel = velocity;
    v.ratio = std::pow (2.0f, getParam (track, tune) / 12.0f);
    v.decay = getParam (track, decay);
    v.tone = getParam (track, tone);
    v.driveAmt = getParam (track, drive);
    const float angle = (getParam (track, pan) + 1.0f) * MathConstants<float>::pi * 0.25f;
    v.panL = std::cos (angle);
    v.panR = std::sin (angle);
    const float l = getParam (track, level);
    v.lvl = l * l * 1.3f;
    v.choke = 1.0f;
    v.choking = false;
    for (auto& p : v.ph) p = 0;
    // a little random start phase for the metal, so repeats aren't identical
    if (track == closedHat || track == openHat || track == cowbell)
        for (auto& p : v.ph) p = (noise() + 1.0f) * 0.5f;
    v.f1.reset();
    v.f2.reset();

    const float r = v.ratio, tn = v.tone;
    switch (track)
    {
        case snare:     v.f1.set (1800.0f * r, 0.7f, sampleRate); break;
        case clap:      v.f1.set ((900.0f + tn * 1800.0f) * r, 1.6f, sampleRate); break;
        case closedHat:
        case openHat:   v.f1.set ((5500.0f + tn * 5000.0f) * r, 0.8f, sampleRate);
                        v.f2.set (11000.0f, 0.7f, sampleRate); break;
        case tom:       v.f1.set (600.0f * r, 0.7f, sampleRate); break;
        case rim:       v.f1.set (3200.0f * r, 2.0f, sampleRate); break;
        case cowbell:   v.f1.set ((900.0f + tn * 2600.0f) * r, 1.4f, sampleRate); break;
        default: break;
    }

    // a closed hat chokes the open hat, like on the real machines
    if (track == closedHat && voices[openHat].active)
        voices[openHat].choking = true;

    flash[(size_t) track] = jmax (flash[(size_t) track].load(), velocity);
}

float DrumMachine::renderVoice (int track, VoiceState& v)
{
    const float T = (float) v.t;
    const float sr = (float) sampleRate;
    const float r = v.ratio;
    float out = 0.0f, endT = 1.0f;
    float bp = 0, hp = 0;

    auto advance = [] (double& ph, float inc) { ph += inc; ph -= std::floor (ph); };
    auto sq = [] (double ph) { return ph < 0.5 ? 1.0f : -1.0f; };

    switch (track)
    {
        case kick:
        {
            const float dec = 0.08f + v.decay * 1.1f;
            const float sweep = 1.0f + (2.0f + v.tone * 5.0f) * std::exp (-T / 0.028f);
            advance (v.ph[0], 48.0f * r * sweep / sr);
            const float body = std::sin (twoPi * (float) v.ph[0]) * std::exp (-T / dec);
            const float click = noise() * std::exp (-T / 0.0018f) * (0.1f + v.tone * 0.5f);
            out = body + click;
            endT = dec * 7.0f;
            break;
        }
        case snare:
        {
            const float bodyDec = 0.05f + v.decay * 0.1f, noiseDec = 0.06f + v.decay * 0.35f;
            advance (v.ph[0], 185.0f * r / sr);
            advance (v.ph[1], 331.0f * r / sr);
            const float body = (std::sin (twoPi * (float) v.ph[0]) * 0.6f + std::sin (twoPi * (float) v.ph[1]) * 0.4f)
                               * std::exp (-T / bodyDec);
            v.f1.process (noise(), bp, hp);
            const float snap = 0.35f + v.tone * 0.9f;
            out = body * 0.8f + hp * snap * std::exp (-T / noiseDec);
            endT = noiseDec * 7.0f;
            break;
        }
        case clap:
        {
            const float tail = 0.04f + v.decay * 0.4f;
            float env;
            if (T < 0.03f)
                env = std::exp (-std::fmod (T, 0.01f) / 0.0035f);   // three quick hands
            else
                env = 0.85f * std::exp (-(T - 0.03f) / tail);
            v.f1.process (noise(), bp, hp);
            out = bp * env * 2.4f;
            endT = 0.03f + tail * 7.0f;
            break;
        }
        case closedHat:
        case openHat:
        {
            static const float freqs[] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
            float m = 0.0f;
            for (int i = 0; i < 6; ++i)
            {
                advance (v.ph[i], freqs[i] * 1.7f * r / sr);
                m += sq (v.ph[i]);
            }
            m = m * (1.0f / 6.0f) + noise() * 0.3f;
            v.f1.process (m, bp, hp);
            float bp2, hp2;
            const float lp = v.f2.process (hp, bp2, hp2);
            const float dec = track == closedHat ? 0.012f + v.decay * 0.12f : 0.1f + v.decay * 0.9f;
            out = lp * std::exp (-T / dec) * 1.6f;
            endT = dec * 7.0f;
            break;
        }
        case tom:
        {
            const float dec = 0.12f + v.decay * 0.8f;
            advance (v.ph[0], 105.0f * r * (1.0f + 0.6f * std::exp (-T / 0.06f)) / sr);
            const float body = std::sin (twoPi * (float) v.ph[0]) * std::exp (-T / dec);
            const float thump = v.f1.process (noise(), bp, hp) * std::exp (-T / 0.03f) * v.tone * 1.5f;
            out = body + thump;
            endT = dec * 7.0f;
            break;
        }
        case rim:
        {
            const float dec = 0.012f + v.decay * 0.08f;
            advance (v.ph[0], 1720.0f * r / sr);
            const float body = std::sin (twoPi * (float) v.ph[0]) * std::exp (-T / dec);
            v.f1.process (noise(), bp, hp);
            out = body * 0.7f + bp * std::exp (-T / 0.004f) * (0.3f + v.tone * 1.5f);
            endT = dec * 8.0f;
            break;
        }
        case cowbell:
        {
            advance (v.ph[0], 540.0f * r / sr);
            advance (v.ph[1], 800.0f * r / sr);
            const float m = (sq (v.ph[0]) + sq (v.ph[1])) * 0.5f;
            v.f1.process (m, bp, hp);
            const float dec = 0.08f + v.decay * 0.6f;
            out = bp * (0.6f * std::exp (-T / 0.012f) + 0.4f * std::exp (-T / dec)) * 1.6f;
            endT = dec * 7.0f;
            break;
        }
        default: break;
    }

    if (v.driveAmt > 0.001f)
        out = std::tanh (out * (1.0f + v.driveAmt * 7.0f)) * (1.0f - v.driveAmt * 0.3f);

    if (v.choking)
    {
        v.choke *= 0.997f;
        if (v.choke < 0.001f) v.active = false;
    }

    v.t += 1.0 / sampleRate;
    if (T > endT)
        v.active = false;

    return out * v.vel * v.lvl * v.choke;
}

//==============================================================================
bool DrumMachine::process (const JamClock& clock, double freeBpm, int numSamples, AudioBuffer<float>& out)
{
    out.clear (0, numSamples);
    if (numSamples <= 0) return false;

    const bool clockRun = clock.isRunning();
    const bool want = wantPlaying.load();
    const bool active = armed || running.load();

    if (! want)
    {
        if (active)
        {
            armed = false;
            running = false;
            for (auto& p : playStep) p = -1;
            currentPattern = queuedPattern.load();
        }
    }
    else if (! active || clockRun != wasClockRunning)
    {
        // start: on the jam's next bar line, or right now when running on our own
        armed = true;
        running = false;
        lastSwitchStep = -1;
        decidedStep.fill (-1);
        if (clockRun)
        {
            const int bpb = jmax (1, clock.getBeatsPerBar());
            const double bar = std::ceil (clock.getBlockStartBeat() / bpb - 1e-9);
            startStep = (int64) bar * bpb * 4;
        }
        else
        {
            freeBeat = 0.0;
            startStep = 0;
        }
    }
    wasClockRunning = clockRun;

    double beat0, bps;
    if (clockRun)
    {
        beat0 = clock.getBlockStartBeat();
        bps = clock.getBeatsPerSample();
    }
    else
    {
        bps = jlimit (20.0, 400.0, freeBpm) / 60.0 / sampleRate;
        beat0 = freeBeat;
        freeBeat += bps * numSamples;
    }
    const double beat1 = beat0 + bps * numSamples;

    std::array<Event, 512> events;
    int numEvents = 0;
    auto addEvent = [&] (int offset, int track, float vel)
    {
        if (numEvents < (int) events.size())
            events[(size_t) numEvents++] = { jlimit (0, numSamples - 1, offset), track, vel };
    };

    // auditions from the UI play right away
    const auto aud = auditionMask.exchange (0);
    const auto audAcc = auditionAccent.exchange (0);
    for (int t = 0; t < numTracks; ++t)
        if (aud & (1u << t))
            addEvent (0, t, (audAcc & (1u << t)) ? 1.0f : 0.7f);

    if ((armed || running.load()) && bps > 0.0)
    {
        const float swingAmt = getGlobal (swing) * 0.5f;   // odd steps late by up to half a step
        const int64 sFirst = (int64) std::floor (beat0 * 4.0) - 1;
        const int64 sLast = (int64) std::floor (beat1 * 4.0);

        for (int64 s = jmax (sFirst, startStep); s <= sLast; ++s)
        {
            const int64 rel = s - startStep;
            const double tStep = (double) s * 0.25 + ((rel & 1) ? swingAmt * 0.25 : 0.0);
            const bool stepStartsHere = tStep >= beat0 && tStep < beat1;

            if (stepStartsHere && rel % numSteps == 0 && s != lastSwitchStep)
            {
                lastSwitchStep = s;
                currentPattern = queuedPattern.load();
                if (armed) { armed = false; running = true; }
            }
            if (armed) continue;

            const int pat = currentPattern.load();
            for (int t = 0; t < numTracks; ++t)
            {
                const int len = getLength (pat, t);
                const int pos = (int) (rel % len);
                if (stepStartsHere)
                    playStep[(size_t) t] = pos;

                const auto st = getStep (pat, t, pos);
                if (! st.isOn() || isMuted (t)) continue;

                const int hits = st.ratchet + 1;
                for (int k = 0; k < hits; ++k)
                {
                    const double th = tStep + k * 0.25 / hits;
                    if (th < beat0 || th >= beat1) continue;
                    if (decidedStep[(size_t) t] != s)
                    {
                        decidedStep[(size_t) t] = s;
                        decidedPass[(size_t) t] = st.chance == 0
                            || (noise() + 1.0f) * 50.0f < (float) Step::chancePercent (st.chance);
                    }
                    if (! decidedPass[(size_t) t]) continue;
                    float vel = st.velocity >= 2 ? 1.0f : 0.62f;
                    if (k > 0) vel *= 0.8f;
                    addEvent ((int) ((th - beat0) / bps), t, vel);
                }
            }
        }
    }

    // events in time order
    std::sort (events.begin(), events.begin() + numEvents,
               [] (const Event& a, const Event& b) { return a.offset < b.offset; });

    bool anyVoice = false;
    for (auto& v : voices)
        anyVoice |= v.active;
    if (! anyVoice && numEvents == 0)
        return false;

    const float gritAmt = getGlobal (grit), crushAmt = getGlobal (crush);
    const float vol = getGlobal (volume) * 1.4f;
    const float holdN = 1.0f + crushAmt * crushAmt * 15.0f;
    const float q = std::pow (2.0f, 15.0f - crushAmt * 11.0f);

    auto* L = out.getWritePointer (0);
    auto* R = out.getWritePointer (out.getNumChannels() > 1 ? 1 : 0);
    int ev = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        while (ev < numEvents && events[(size_t) ev].offset <= i)
        {
            trigger (events[(size_t) ev].track, events[(size_t) ev].vel);
            ++ev;
        }

        float l = 0.0f, r = 0.0f;
        for (int t = 0; t < numTracks; ++t)
        {
            auto& v = voices[(size_t) t];
            if (! v.active) continue;
            const float x = renderVoice (t, v);
            l += x * v.panL;
            r += x * v.panR;
        }

        // the kit's grit (soft saturation; always a little, as a safety limiter)
        const float g = 1.0f + gritAmt * 6.0f;
        l = std::tanh (l * g) * (1.0f - gritAmt * 0.35f);
        r = std::tanh (r * g) * (1.0f - gritAmt * 0.35f);

        if (crushAmt > 0.001f)
        {
            holdCount += 1.0f;
            if (holdCount >= holdN)
            {
                holdCount -= holdN;
                holdL = std::round (l * q) / q;
                holdR = std::round (r * q) / q;
            }
            l = holdL;
            r = holdR;
        }

        L[i] = l * vol;
        if (R != L) R[i] = r * vol;
    }
    return true;
}
