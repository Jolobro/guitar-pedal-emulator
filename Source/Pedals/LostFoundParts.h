#pragma once

// The twelve effects of the Chase Bliss Lost + Found, as one mono processor (FxChannel) that can
// run any of them. See ChaseBlissLostFound.h for what comes from the manual and what is a guess.

#include "DigiTechWhammy.h" // PitchTracker + ClassicShifter (period-aligned pitch shifter)

#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace pe
{
namespace lostfound
{
constexpr double pi = juce::MathConstants<double>::pi;
constexpr double twoPi = 2.0 * pi;

enum Fx
{
    fxNone = -1, // MODIFY at noon: the channel passes its input
    slowVerb, ambience, swell, repeater, phaser, spectral,   // 1A 1B 2A 2B 3A 3B
    tapeEcho, grainTumbler, synth, resonator, ensemble, genLite, // 4A 4B 5A 5B 6A 6B
    numFx
};

constexpr int controlStep = 16; // samples between coefficient updates

inline double clamp01 (double v) noexcept { return juce::jlimit (0.0, 1.0, v); }
inline double expMap (double v, double lo, double hi) noexcept { return lo * std::pow (hi / lo, clamp01 (v)); }
inline double onePole (double seconds, double rate) noexcept { return 1.0 - std::exp (-1.0 / juce::jmax (1.0e-9, seconds * rate)); }
inline double lpCoeff (double hz, double rate) noexcept { return 1.0 - std::exp (-twoPi * juce::jmin (hz, 0.45 * rate) / rate); }
inline double softClip (double x) noexcept { return x / std::sqrt (1.0 + x * x); }

/** Straight up to 0.7, then rounding off towards 1.2: keeps loops stable at unity feedback. */
inline double softLimit (double x) noexcept
{
    const double a = std::abs (x);
    return a <= 0.7 ? x : (x < 0.0 ? -1.0 : 1.0) * (0.7 + 0.5 * std::tanh ((a - 0.7) / 0.5));
}

inline int nextPow2 (double n) noexcept
{
    int s = 1;
    while ((double) s < n)
        s <<= 1;
    return s;
}

// ---- MODIFY: noon is no effect, left of it the A effect, right of it the B effect
inline bool modifyIsOff (float m) noexcept { return std::abs (m - 0.5f) < 0.02f; }
inline bool modifyIsB (float m) noexcept { return m > 0.5f; }
inline double modifyAmount (float m) noexcept { return clamp01 ((std::abs ((double) m - 0.5) - 0.02) / 0.48); }

/** The five printed pitch steps, from noon outwards. 10 o'clock is unison. */
constexpr int numPitches = 5;
constexpr double pitchSemis[numPitches] = { -12.0, 0.0, 5.0, 7.0, 12.0 };
inline int pitchIndex (double amount) noexcept { return juce::jlimit (0, numPitches - 1, juce::roundToInt (amount * 5.0) - 1); }

// ---- knob ranges
inline double echoSeconds (double t) noexcept { return expMap (t, 0.04, 4.0); } // "up to four seconds"
inline double swellSeconds (double t) noexcept { return expMap (t, 0.08, 2.4); }
inline double grainSeconds (double t) noexcept { return expMap (t, 0.03, 1.2); }
inline double lfoSeconds (double t) noexcept { return expMap (t, 12.0, 0.1); }
inline int repeatCount (double alt) noexcept { return 2 + juce::roundToInt (14.0 * clamp01 (alt)); } // 2 .. 16
/** More repeats = closer together, so the whole string always fits. */
inline double repeatSeconds (double t, int repeats) noexcept { return expMap (t, 0.025, 1.0) * std::pow (2.0 / (double) repeats, 0.88); }
inline int poleCount (double amount) noexcept { return 2 * juce::roundToInt (expMap (amount, 1.0, 32.0)); } // 2 .. 64
inline int voiceCount (double alt) noexcept { return 2 + juce::roundToInt (4.0 * clamp01 (alt)); } // 2 .. 6
inline int octaveShift (double alt) noexcept { return alt < 0.25 ? -1 : (alt > 0.75 ? 1 : 0); }

/** The subdivision of the beat nearest to `seconds`, within `maxSeconds`. */
inline double syncSeconds (double seconds, double beatSeconds, double maxSeconds) noexcept
{
    static constexpr double beats[] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 16.0 };
    double best = beats[0] * beatSeconds, bestErr = 1.0e9;
    for (auto b : beats)
        if (const double s = b * beatSeconds, err = std::abs (std::log (s / seconds)); s <= maxSeconds * 1.0001 && err < bestErr)
            best = s, bestErr = err;
    return best;
}

/** Zeroed on allocation without touching the pages, so effects that never run cost no memory. */
class Buffer
{
public:
    Buffer() = default;
    Buffer (const Buffer& other) { *this = other; }
    /** Allocates only if the sizes differ, so on the audio thread one buffer may take over another's contents. */
    Buffer& operator= (const Buffer& other)
    {
        if (this == &other)
            return *this;
        if (size != other.size)
            allocate (other.size);
        if (other.dirty)
            juce::FloatVectorOperations::copy (data.get(), other.data.get(), size);
        else
            clear();
        dirty = other.dirty;
        return *this;
    }

    void allocate (int newSize)
    {
        size = newSize;
        mask = newSize - 1;
        data.calloc ((size_t) newSize);
        dirty = false;
    }
    void clear() noexcept
    {
        if (dirty)
            juce::FloatVectorOperations::clear (data.get(), size);
        dirty = false;
    }
    void write (juce::int64 i, double x) noexcept { data[(size_t) (i & mask)] = (float) x; dirty = true; }
    double at (juce::int64 i) const noexcept { return (double) data[(size_t) (i & mask)]; }
    double linear (double pos) const noexcept
    {
        const double fl = std::floor (pos), f = pos - fl;
        const auto i = (juce::int64) fl;
        return at (i) + f * (at (i + 1) - at (i));
    }
    double hermite (double pos) const noexcept
    {
        const double fl = std::floor (pos), f = pos - fl;
        const auto i = (juce::int64) fl;
        const double a = at (i - 1), b = at (i), c = at (i + 1), d = at (i + 2);
        const double c1 = 0.5 * (c - a), c2 = a - 2.5 * b + 2.0 * c - 0.5 * d, c3 = 0.5 * (d - a) + 1.5 * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
    int size = 0, mask = 0;

private:
    juce::HeapBlock<float> data;
    bool dirty = false;
};

struct Rng
{
    std::uint32_t s = 1;
    void seed (std::uint32_t v) noexcept { s = v * 2654435761u + 0x9e3779b9u; if (s == 0) s = 1; }
    double next() noexcept // 0 .. 1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (double) s / 4294967296.0;
    }
    double bipolar() noexcept { return 2.0 * next() - 1.0; }
};

/** Smooth random movement: cosine glides between random points, one per cycle. */
struct SmoothRandom
{
    double a = 0.0, b = 0.0, ph = 1.0;
    void reset() noexcept { a = b = 0.0; ph = 1.0; }
    double step (double inc, Rng& rng) noexcept
    {
        ph += inc;
        if (ph >= 1.0)
        {
            ph -= std::floor (ph);
            a = b;
            b = rng.bipolar();
        }
        return a + (b - a) * (0.5 - 0.5 * std::cos (pi * ph));
    }
};

/** The EQ hidden option: noon = out of circuit, darker to the left, thinner to the right. */
class TiltEq
{
public:
    void reset() noexcept { std::fill (std::begin (z), std::end (z), 0.0); }
    void set (double e, double fs) noexcept
    {
        amount = juce::jmin (1.0, juce::jmax (0.0, std::abs (e - 0.5) - 0.01) * 25.0);
        low = e < 0.5;
        coeff = low ? lpCoeff (expMap (2.0 * e, 300.0, 18000.0), fs) : lpCoeff (expMap (2.0 * e - 1.0, 25.0, 2500.0), fs);
    }
    double process (double x) noexcept
    {
        if (amount <= 0.0)
        {
            z[0] = z[1] = x * (low ? 1.0 : 0.0);
            return x;
        }
        double y = x;
        for (auto& s : z)
        {
            s += coeff * (y - s);
            y = low ? s : y - s;
        }
        return x + amount * (y - x);
    }

private:
    double z[2] {}, coeff = 1.0, amount = 0.0;
    bool low = true;
};

//==============================================================================
/** Polyphonic note tracker for the Synth effects: a chromatic bank of complex resonators (C2 .. E6)
    on a decimated copy of the input, read every ~10 ms, with each note's harmonics masked. */
class NoteTracker
{
public:
    static constexpr int lowNote = 36, numNotes = 53, maxNotes = 6;
    struct Note { int midi = 0; double level = 0.0, cents = 0.0; };

    void prepare (double fs) noexcept
    {
        dec = juce::jmax (1, juce::roundToInt (fs / 12000.0));
        rate = fs / dec;
        lpA = lpCoeff (4000.0, fs);
        envRel = onePole (0.08, rate);
        for (int k = 0; k < numNotes; ++k)
        {
            const double f = 440.0 * std::pow (2.0, (lowNote + k - 69) / 12.0);
            const double r = std::exp (-twoPi * 0.02 * f / rate), w = twoPi * f / rate;
            cr[k] = r * std::cos (w);
            ci[k] = r * std::sin (w);
            g[k] = 1.0 - r;
            advance[k] = w * hop;
            hz[k] = f;
        }
        reset();
    }

    void reset() noexcept
    {
        for (int k = 0; k < numNotes; ++k)
            ar[k] = ai[k] = br[k] = bi[k] = pr[k] = pi_[k] = 0.0, on[k] = 0;
        lp1 = lp2 = env = 0.0;
        decCount = hopCount = count = 0;
    }

    /** True when a new reading is ready. */
    bool push (double x) noexcept
    {
        lp1 += lpA * (x - lp1);
        lp2 += lpA * (lp1 - lp2);
        if (++decCount < dec)
            return false;
        decCount = 0;
        const double in = lp2, mag = std::abs (in);
        env = mag > env ? mag : env + envRel * (mag - env);
        for (int k = 0; k < numNotes; ++k)
        {
            const double r1 = cr[k] * ar[k] - ci[k] * ai[k] + g[k] * in;
            ai[k] = cr[k] * ai[k] + ci[k] * ar[k];
            ar[k] = r1;
            const double r2 = cr[k] * br[k] - ci[k] * bi[k] + g[k] * ar[k];
            bi[k] = cr[k] * bi[k] + ci[k] * br[k] + g[k] * ai[k];
            br[k] = r2;
        }
        if (++hopCount < hop)
            return false;
        hopCount = 0;
        analyse();
        return true;
    }

    int count = 0;
    Note notes[maxNotes];
    double env = 0.0; // input peak level

private:
    static constexpr int hop = 128;

    void analyse() noexcept
    {
        double e[numNotes], m[numNotes], top = 0.0;
        for (int k = 0; k < numNotes; ++k)
        {
            e[k] = m[k] = 2.0 * std::sqrt (br[k] * br[k] + bi[k] * bi[k]);
            top = juce::jmax (top, e[k]);
        }
        const double threshold = juce::jmax (0.0025, 0.14 * top);
        count = 0;
        for (int k = 0; k < numNotes; ++k)
        {
            const bool peak = (k == 0 || e[k] >= e[k - 1]) && (k == numNotes - 1 || e[k] > e[k + 1]);
            const bool hit = peak && m[k] > threshold * (on[k] > 1 ? 0.45 : 1.0);
            if (hit)
            {
                // its harmonics can't be notes of their own unless they stand well clear of it
                static constexpr int off[] = { 12, 19, 24, 28, 31, 34, 36 };
                static constexpr double part[] = { 1.5, 1.2, 0.9, 0.7, 0.6, 0.5, 0.5 };
                for (int h = 0; h < 7; ++h)
                    for (int d = -1; d <= 1; ++d)
                        if (const int j = k + off[h] + d; j < numNotes)
                            m[j] -= part[h] * e[k];
            }
            on[k] = hit ? juce::jmin (6, on[k] + 1) : juce::jmax (0, juce::jmin (on[k], 4) - 1);
            if (hit && on[k] > 1 && count < maxNotes)
            {
                // fine tuning from how far the phase moved since the last reading
                const double phase = std::atan2 (bi[k] * pr[k] - br[k] * pi_[k], br[k] * pr[k] + bi[k] * pi_[k]);
                double d = phase - advance[k];
                d -= twoPi * std::round (d / twoPi);
                const double f = hz[k] + d * rate / (twoPi * hop);
                const double cents = f > 0.0 ? juce::jlimit (-60.0, 60.0, 1200.0 * std::log2 (f / hz[k])) : 0.0;
                notes[count++] = { lowNote + k, e[k], cents };
            }
        }
        for (int k = 0; k < numNotes; ++k)
            pr[k] = br[k], pi_[k] = bi[k];
    }

    double cr[numNotes] {}, ci[numNotes] {}, g[numNotes] {}, advance[numNotes] {}, hz[numNotes] {};
    double ar[numNotes] {}, ai[numNotes] {}, br[numNotes] {}, bi[numNotes] {}, pr[numNotes] {}, pi_[numNotes] {};
    int on[numNotes] {};
    double lpA = 1.0, lp1 = 0.0, lp2 = 0.0, envRel = 0.01, rate = 12000.0;
    int dec = 4, decCount = 0, hopCount = 0;
};

/** Hands the tracked notes to six voices. A voice whose note stops is released when other notes are
    still sounding; when everything stops, the last notes stay (so tails and drones ring on). */
class VoiceBank
{
public:
    static constexpr int num = 6;
    struct Voice
    {
        int midi = 0;
        double cents = 0.0, level = 0.0;
        bool gate = false, used = false;
        int age = 0, missing = 0;
    };
    Voice v[num];

    void reset() noexcept { for (auto& x : v) x = {}; }

    /** nearest: reuse the released voice closest in pitch (portamento); otherwise the one idle longest. */
    void update (const NoteTracker& t, bool nearest) noexcept
    {
        bool taken[NoteTracker::maxNotes] {};
        for (auto& x : v)
        {
            ++x.age;
            if (! x.gate)
                continue;
            bool found = false;
            for (int n = 0; n < t.count && ! found; ++n)
                if (! taken[n] && t.notes[n].midi == x.midi)
                {
                    taken[n] = found = true;
                    x.cents = t.notes[n].cents;
                    x.level = t.notes[n].level;
                    x.missing = 0;
                }
            if (! found && t.count > 0 && ++x.missing > 2)
                x.gate = false, x.age = 0;
        }
        for (int n = 0; n < t.count; ++n)
        {
            if (taken[n])
                continue;
            // the free voice nearest in pitch (so portamento glides the short way); unused ones last
            int best = -1;
            double bestCost = 1.0e9;
            for (int i = 0; i < num; ++i)
            {
                if (v[i].gate)
                    continue;
                double cost = v[i].used ? std::abs (v[i].midi - t.notes[n].midi) + 0.02 * juce::jmin (v[i].age, 1000) : 200.0;
                if (! nearest)
                    cost = v[i].used ? (v[i].midi == t.notes[n].midi ? -3.0e6 : -(double) juce::jmin (v[i].age, 1000000)) : -2.0e6;
                if (cost < bestCost)
                    best = i, bestCost = cost;
            }
            if (best < 0)
                break;
            v[best].midi = t.notes[n].midi;
            v[best].cents = t.notes[n].cents;
            v[best].level = t.notes[n].level;
            v[best].gate = v[best].used = true;
            v[best].age = v[best].missing = 0;
        }
    }
};

//==============================================================================
/** What one channel's effect is being asked to do (updated every controlStep samples). */
struct Controls
{
    int fx = fxNone;
    double time = 0.5, amount = 0.5, alt = 0.5, eq = 0.5; // gliding
    double timeRaw = 0.5, amountRaw = 0.5, altRaw = 0.5;  // for everything that steps
    bool hold = false, spread = false;
    double beatSeconds = 0.0; // 0 = TIME runs free
};

/** One effect on one audio channel. Both channels run the same thing in step; with Spread on, the
    second one gets different modulation phases, delay lengths and random choices. */
class FxChannel
{
public:
    void prepare (double sampleRate, bool isSecond)
    {
        fs = sampleRate;
        second = isSecond;
        scale = fs / 48000.0;
        main.allocate (nextPow2 (4.2 * fs));
        half = main.size / 2;
        for (auto& l : lines)
            l.allocate (nextPow2 (16000.0 * scale));
        for (auto& a : aps)
            a.allocate (nextPow2 (2000.0 * scale));
        for (auto& p : pipes)
            p.allocate (nextPow2 (fs / 28.0));
        tracker.prepare (fs);
        pitchTracker.prepare (fs);
        shifter.prepare (fs);
        fadeStep = 1.0 / (0.006 * fs);
        glide = onePole (0.05, fs);
        delayGlide = onePole (0.17, fs);
        hpFixed = lpCoeff (38.0, fs);
        lp9k = lpCoeff (9000.0, fs);
        bandSetup();
        reset();
    }

    /** Back to silence. Only clears what the last effect used. */
    void reset() noexcept
    {
        clearState();
        active = fxNone;
        fade = 0.0;
        first = true;
    }

    void control (const Controls& c) noexcept
    {
        if (first)
        {
            active = c.fx;
            fade = 1.0;
            first = false;
            ctl = c;
            spreadNow = c.spread;
            seedRandom();
            snap = true;
        }
        const bool wantsChange = c.fx != active || c.spread != spreadNow;
        if (wantsChange && fade <= 0.0)
        {
            clearState();
            active = c.fx;
            spreadNow = c.spread;
            seedRandom();
            snap = true;
        }
        fadeTarget = c.fx != active || c.spread != spreadNow ? 0.0 : 1.0;
        ctl = c;
        eq.set (c.eq, fs);
        switch (active)
        {
            case slowVerb:
            case ambience: verbControl(); break;
            case swell: swellControl(); break;
            case repeater: repeaterControl(); break;
            case phaser: phaserControl(); break;
            case spectral: spectralControl(); break;
            case tapeEcho: tapeControl(); break;
            case grainTumbler: grainControl(); break;
            case synth: synthControl(); break;
            case resonator: resonatorControl(); break;
            case ensemble: ensembleControl(); break;
            case genLite: genControl(); break;
            default: break;
        }
        snap = false;
    }

    double process (double x) noexcept
    {
        fade += juce::jlimit (-fadeStep, fadeStep, fadeTarget - fade);
        hold += juce::jlimit (-fadeStep, fadeStep, (ctl.hold ? 1.0 : 0.0) - hold);
        double y = x;
        switch (active)
        {
            case slowVerb:
            case ambience: y = verb (x); break;
            case swell: y = swellTick (x); break;
            case repeater: y = repeaterTick (x); break;
            case phaser: y = phaserTick (x); break;
            case spectral: y = spectralTick (x); break;
            case tapeEcho: y = tapeTick (x); break;
            case grainTumbler: y = grainTick (x); break;
            case synth: y = synthTick (x); break;
            case resonator: y = resonatorTick (x); break;
            case ensemble: y = ensembleTick (x); break;
            case genLite: y = genTick (x); break;
            default: break;
        }
        ++w;
        return fade * (active == tapeEcho ? y : eq.process (y)); // the echo has the EQ inside its loop
    }

    // For tests
    const VoiceBank& getVoices() const noexcept { return voices; }

private:
    bool alt() const noexcept { return second && spreadNow; }
    void seedRandom() noexcept { rng.seed (alt() ? 77u : 11u); }

    double synced (double seconds, double maxSeconds) const noexcept
    {
        return ctl.beatSeconds > 0.0 ? syncSeconds (seconds, ctl.beatSeconds, maxSeconds) : seconds;
    }
    double lfoInc() const noexcept { return 1.0 / (synced (lfoSeconds (ctl.beatSeconds > 0.0 ? ctl.timeRaw : ctl.time), 60.0) * fs); }

    void clearState() noexcept
    {
        main.clear();
        for (auto& l : lines) l.clear();
        for (auto& a : aps) a.clear();
        for (auto& p : pipes) p.clear();
        w = 0;
        hold = 0.0;
        wasHeld = false;
        eq.reset();
        std::fill (std::begin (lineLen), std::end (lineLen), 0.0);
        std::fill (std::begin (lineAp), std::end (lineAp), 0.0);
        std::fill (std::begin (lineLp), std::end (lineLp), 0.0);
        lfo = 0.0;
        tracker.reset();
        voices.reset();
        pitchTracker.reset();
        shifter.reset();
        std::fill (std::begin (apZ), std::end (apZ), 0.0);
        std::fill (std::begin (bandA), std::end (bandA), 0.0);
        std::fill (std::begin (bandB), std::end (bandB), 0.0);
        std::fill (std::begin (bandEnv), std::end (bandEnv), 0.0);
        std::fill (std::begin (tapGain), std::end (tapGain), 0.0);
        for (auto& g : grains) g = {};
        for (auto& r : rnd) r.reset();
        for (auto& o : osc) o = {};
        for (auto& p : pipe) p = {};
        capture = {};
        z1 = z2 = z3 = fb1 = 0.0;
        tapFade = 1.0;
        grainClock = 1.0e9;
        grainStep = 0;
        env = 0.0;
        unity = -1.0;
        stopSpeed = 1.0;
        stopDelay = 0.0;
        stopGain = 1.0;
        snagPh = 1.0;
        crinkle = 1.0;
        crinkleTarget = 1.0;
        crinkleLeft = 0;
    }

    //==========================================================================
    // "Freeze" for the pitch effects: the effect's own output is always being recorded in the second
    // half of the main buffer; holding the switch loops the last stretch of it.
    struct Capture { juce::int64 write = 0, start = 0; double length = 1.0, pos = 0.0; };

    double captureTick (double live, double seconds, bool pad) noexcept
    {
        const auto base = (juce::int64) half;
        const auto ring = (juce::int64) half - 1;
        if (ctl.hold && ! wasHeld)
        {
            capture.length = juce::jlimit (0.05 * fs, (double) half - 2048.0, seconds * fs);
            capture.start = capture.write - (juce::int64) capture.length;
            capture.pos = 0.0;
        }
        if (! ctl.hold && hold <= 0.0)
        {
            main.write (base + (capture.write & ring), live);
            ++capture.write;
        }
        wasHeld = ctl.hold;
        if (hold <= 0.0)
            return live;

        auto read = [&] (double p) { return main.at (base + ((capture.start + (juce::int64) p) & ring)); };
        const double len = std::floor (capture.length);
        double y = 0.0;
        if (pad)
        {
            // two overlapping passes half a loop apart: no seam, a continuous pad
            for (int h = 0; h < 2; ++h)
            {
                double p = capture.pos + 0.5 * len * h;
                if (p >= len)
                    p -= len;
                const double s = std::sin (pi * p / len);
                y += s * s * read (p);
            }
        }
        else
        {
            // a plain loop, crossfading into what came just before its start
            const double xf = juce::jmin (0.01 * fs, 0.25 * len), into = capture.pos - (len - xf);
            y = read (capture.pos);
            if (into > 0.0)
                y += into / xf * (read (capture.pos - len) - y);
        }
        if (++capture.pos >= len)
            capture.pos = 0.0;
        return live + hold * (y - live);
    }

    //==========================================================================
    // 1A Slow-verb / 1B Useful Ambience
    static constexpr int numLines = 8;

    void verbControl() noexcept
    {
        const bool slow = active == slowVerb;
        static constexpr double base[numLines] = { 1187, 1433, 1759, 2069, 2411, 2801, 3259, 3797 };
        const double size = slow ? expMap (ctl.time, 0.9, 4.0) : expMap (ctl.time, 0.3, 3.6);
        const double rt60 = slow ? expMap (ctl.amount, 0.6, 40.0) : expMap (ctl.amount, 0.25, 60.0);
        lfo += 0.31 * controlStep / fs;
        lfo -= std::floor (lfo);
        for (int i = 0; i < numLines; ++i)
        {
            const double wide = alt() ? 1.0 + 0.011 * (double) ((i * 5) % 8 - 4) : 1.0;
            lineTarget[i] = juce::jmin ((double) lines[i].size - 16.0,
                                        base[i] * size * wide * scale + 5.0 * scale * std::sin (twoPi * (lfo + 0.125 * i + (alt() ? 0.3 : 0.0))));
            if (snap)
                lineLen[i] = lineTarget[i];
            lineG[i] = std::pow (10.0, -3.0 * lineLen[i] / (rt60 * fs));
        }
        // long decays pile energy up: feed the tank less so the level stays about the same
        verbIn = 0.3 * std::pow (1.0 - lineG[3] * lineG[3], 0.4);
        smear = ctl.alt;
        damp = lpCoeff (slow ? 3800.0 : 6500.0, fs);
        if (slow)
        {
            // the swell: reflections that get louder over the swell time, then the tank. With
            // DIFFUSION down only every fourth one is left, so you hear separate echoes.
            const double t = swellSeconds (0.15 + 0.8 * ctl.time) * fs * 0.8;
            double sumSq = 0.0;
            for (int i = 0; i < numTaps; ++i)
            {
                const double pos = (double) (i + 1) / numTaps;
                const double jitter = i % 4 == 3 ? 0.0 : 0.6 * std::sin (12.9898 * (i + 1) + (alt() ? 2.0 : 0.0)) / numTaps;
                tapPosTarget[i] = juce::jmax (1.0, t * (pos + jitter));
                tapG[i] = pos * std::sqrt (pos) * (i % 4 == 3 ? 1.0 : juce::jmin (1.0, 1.5 * smear)) * ((i * 7) % 5 < 2 ? -1.0 : 1.0);
                sumSq += tapG[i] * tapG[i];
                if (snap)
                    tapPos[i] = tapPosTarget[i];
            }
            for (auto& g : tapG)
                g *= 0.8 / std::sqrt (sumSq);
        }
    }

    double allpass (int i, double len, double g, double x) noexcept
    {
        const double d = aps[i].at (w - (juce::int64) (len * scale));
        const double v = x + g * d;
        aps[i].write (w, v);
        return d - g * v;
    }

    double verb (double x) noexcept
    {
        double in = x;
        if (active == slowVerb)
        {
            main.write (w, x);
            in = 0.0;
            for (int i = 0; i < numTaps; ++i)
            {
                tapPos[i] += glide * (tapPosTarget[i] - tapPos[i]);
                in += tapG[i] * main.linear ((double) w - tapPos[i]);
            }
        }
        in *= 1.0 - hold;
        static constexpr double inAp[4] = { 142, 107, 379, 277 };
        double d = verbIn * in;
        for (int i = 0; i < 4; ++i)
            d = allpass (i, inAp[i] * (alt() ? 1.13 : 1.0), 0.7 * smear, d);

        static constexpr double loopAp[numLines] = { 1021, 1327, 863, 1153, 1249, 941, 1429, 1087 };
        double out[numLines], sum = 0.0, y = 0.0;
        for (int i = 0; i < numLines; ++i)
        {
            // the lines glide to their new length, so turning TIME bends the trails
            lineLen[i] += glide * (lineTarget[i] - lineLen[i]);
            const double whole = std::floor (lineLen[i] - 0.5), frac = lineLen[i] - whole, c = (1.0 - frac) / (1.0 + frac);
            // allpass interpolation: lossless, so a frozen pad keeps its top end
            const auto p = w - (juce::int64) whole;
            const double s = c * (lines[i].at (p) - lineAp[i]) + lines[i].at (p - 1);
            lineAp[i] = s;
            lineLp[i] += damp * (s - lineLp[i]);
            const double damped = lineLp[i] + hold * (s - lineLp[i]);
            out[i] = allpass (4 + i, loopAp[i], 0.55 * smear, damped);
            sum += out[i];
            y += out[i] * (i % 2 == 0 ? 1.0 : -1.0);
        }
        for (int i = 0; i < numLines; ++i)
        {
            const double g = lineG[i] + hold * (1.0 - lineG[i]);
            lines[i].write (w, softLimit (g * (out[i] - 0.25 * sum) + d * ((i >> 1) % 2 == 0 ? 1.0 : -1.0)));
        }
        return (active == slowVerb ? 1.6 : 0.85) * y;
    }

    //==========================================================================
    // 2A Orchestral Swell: pitch-shifted reflections that fade in over the swell time
    double shift (double x, int index) noexcept
    {
        // unison skips the shifter
        const double u = pitchSemis[index] == 0.0 ? 1.0 : 0.0;
        if (unity < 0.0)
            unity = u;
        unity += juce::jlimit (-fadeStep, fadeStep, u - unity);
        pitchTracker.push (x);
        const double s = shifter.process (x, std::pow (2.0, pitchSemis[index] / 12.0), pitchTracker.period(), false);
        return s + unity * (x - s);
    }

    void swellControl() noexcept
    {
        pitchStep = pitchIndex (ctl.amountRaw);
        swellLen = synced (swellSeconds (ctl.beatSeconds > 0.0 ? ctl.timeRaw : ctl.time), 2.5) * fs;
        lfo += 0.23 * controlStep / fs;
        lfo -= std::floor (lfo);
        double sumSq = 0.0;
        for (int i = 0; i < numTaps; ++i)
        {
            const double pos = (double) (i + 1) / numTaps;
            tapPosTarget[i] = swellLen * pos * (1.0 - 0.02 * (1.0 - pos) * (double) ((i * (alt() ? 7 : 3)) % 5))
                              + (1.0 + std::sin (twoPi * (lfo + 0.31 * i + (alt() ? 0.4 : 0.0)))) * 0.0009 * fs;
            tapG[i] = pos * ((i * 11) % 7 < 3 ? -1.0 : 1.0);
            sumSq += tapG[i] * tapG[i];
            if (snap)
                tapPos[i] = tapPosTarget[i];
        }
        for (auto& g : tapG)
            g *= 1.0 / std::sqrt (sumSq);
    }

    double swellTick (double x) noexcept
    {
        // the last reflection goes round again through the shifter: trails that keep climbing
        const double in = x * (1.0 - hold) + 0.92 * ctl.alt * fb1 * (1.0 - hold);
        const double s = shift (softLimit (in), pitchStep);
        main.write (w & (half - 1), s);
        double y = 0.0;
        for (int i = 0; i < numTaps; ++i)
        {
            tapPos[i] += glide * (tapPosTarget[i] - tapPos[i]);
            const double r = readHalf (tapPos[i]);
            y += tapG[i] * r;
            if (i == numTaps - 1)
                fb1 = r;
        }
        return captureTick (y, juce::jmax (0.5, swellLen / fs), true);
    }

    /** Reads the first half of the main buffer (its own ring), `delay` samples back. */
    double readHalf (double delay) const noexcept
    {
        const double pos = (double) w - juce::jlimit (1.0, (double) half - 4.0, delay), fl = std::floor (pos), f = pos - fl;
        const auto i = (juce::int64) fl;
        const double a = main.at (i & (half - 1)), b = main.at ((i + 1) & (half - 1));
        return a + f * (b - a);
    }

    //==========================================================================
    // 2B Pitch Repeater: every note comes back N times, shifted
    void repeaterControl() noexcept
    {
        pitchStep = pitchIndex (ctl.amountRaw);
        repeats = repeatCount (ctl.altRaw);
        double s = repeatSeconds (ctl.timeRaw, repeats);
        if (ctl.beatSeconds > 0.0)
            s = syncSeconds (s, ctl.beatSeconds, (double) (half - 8) / ((repeats - 1) * fs));
        spacingTarget = juce::jmin (s * fs, (double) (half - 8) / (repeats - 1));
        if (snap)
            spacingA = spacingB = spacingTarget;
    }

    double repeaterTick (double x) noexcept
    {
        main.write (w & (half - 1), shift (x * (1.0 - hold), pitchStep));
        // a new spacing crossfades in (no pitch bend)
        if (tapFade >= 1.0 && std::abs (spacingTarget - spacingB) > 0.002 * spacingB)
        {
            spacingA = spacingB;
            spacingB = spacingTarget;
            tapFade = 0.0;
        }
        tapFade = juce::jmin (1.0, tapFade + 1.0 / (0.03 * fs));
        double y = 0.0;
        const double level = 1.0 / std::sqrt (0.5 * repeats);
        for (int i = 0; i < 16; ++i)
        {
            tapGain[i] += 0.002 * ((i < repeats ? level : 0.0) - tapGain[i]);
            if (tapGain[i] < 1.0e-5)
                continue;
            // the repeats are spread round the stereo field when Spread is on
            const double side = spreadNow ? ((i % 2 == 1) == second ? 1.25 : 0.45) : 1.0;
            const double b = readHalf (1.0 + i * spacingB);
            const double r = tapFade >= 1.0 ? b : readHalf (1.0 + i * spacingA) * (1.0 - tapFade) + tapFade * b;
            y += side * tapGain[i] * r;
        }
        return captureTick (0.8 * y, repeats * spacingB / fs, false);
    }

    //==========================================================================
    // 3A Pinging Phaser: 2 .. 64 first-order all-pass stages
    static constexpr int maxPoles = 64;

    void phaserControl() noexcept
    {
        if (! ctl.hold)
            lfo += lfoInc() * controlStep;
        lfo -= std::floor (lfo);
        const double s = std::sin (twoPi * (lfo + (alt() ? 0.25 : 0.0)));
        const double f = juce::jmin (0.4 * fs, 700.0 * std::pow (2.0, 2.2 * s)); // 150 Hz .. 3.2 kHz
        const double t = std::tan (pi * f / fs);
        const double next = (t - 1.0) / (t + 1.0);
        if (snap)
            apC = next;
        apInc = (next - apC) / controlStep;
        const int n = poleCount (ctl.amountRaw);
        if (snap)
            polesA = polesB = n;
        if (tapFade >= 1.0 && n != polesB)
        {
            polesA = polesB;
            polesB = n;
            tapFade = 0.0;
        }
        fbG = 0.96 * std::pow (ctl.alt, 0.7);
    }

    double phaserTick (double x) noexcept
    {
        apC += apInc;
        tapFade = juce::jmin (1.0, tapFade + 1.0 / (0.004 * fs));
        // resonance: the cascade back into its own input, trimmed so it doesn't run away in level
        double s = softLimit (x * (1.0 - 0.45 * fbG) + fbG * fb1), a = 0.0, b = 0.0;
        for (int i = 0; i < maxPoles; ++i)
        {
            const double y = apC * s + apZ[i];
            apZ[i] = s - apC * y;
            s = y;
            if (i + 1 == polesA) a = y;
            if (i + 1 == polesB) b = y;
        }
        fb1 = a + tapFade * (b - a);
        return 0.75 * (x + fb1);
    }

    //==========================================================================
    // 3B Spectral Modulator: the input rebuilt from 24 bands, each one squared up and re-voiced
    static constexpr int numBands = 24;

    void bandSetup() noexcept
    {
        for (int k = 0; k < numBands; ++k)
        {
            const double f = juce::jmin (0.42 * fs, 80.0 * std::pow (2.0, 7.0 * k / (numBands - 1))); // 80 Hz .. 10 kHz
            const double g = std::tan (pi * f / fs), q = 1.0 / 3.3;
            bG[k] = g;
            bK[k] = q;
            bA[k] = 1.0 / (1.0 + g * (g + q));
            bRel[k] = onePole (2.0 / f + 0.004, fs);
        }
    }

    void spectralControl() noexcept
    {
        if (! ctl.hold)
            lfo += lfoInc() * controlStep;
        lfo -= std::floor (lfo);
        const double phase = lfo + (alt() ? 0.25 : 0.0), a = ctl.amount;
        // low DEPTH: a gentle ripple running down the bands. High: a narrowing window sweeps them.
        const double centre = 0.5 * (numBands - 1) * (1.0 + 0.9 * std::sin (twoPi * phase)), width = 9.0 - 6.0 * a;
        for (int k = 0; k < numBands; ++k)
        {
            const double ripple = 1.0 + (0.25 + 0.6 * a) * std::sin (twoPi * (3.0 * phase + 0.19 * k));
            const double d = (k - centre) / width, window = 1.7 * std::exp (-d * d);
            const double g = ripple * (1.0 + a * (window - 1.0));
            if (snap)
                bandGain[k] = g;
            bandInc[k] = (g - bandGain[k]) / controlStep;
        }
        drive = 0.9 + 7.0 * ctl.alt * ctl.alt;
        driveTrim = 1.0 / softClip (0.75 * drive) * 0.62;
    }

    double spectralTick (double x) noexcept
    {
        double y = 0.0;
        for (int k = 0; k < numBands; ++k)
        {
            const double v3 = x - bandB[k];
            const double v1 = bA[k] * (bandA[k] + bG[k] * v3), v2 = bandB[k] + bG[k] * v1;
            bandA[k] = 2.0 * v1 - bandA[k];
            bandB[k] = 2.0 * v2 - bandB[k];
            const double b = bK[k] * v1, m = std::abs (b);
            bandEnv[k] = m > bandEnv[k] ? m : bandEnv[k] + bRel[k] * (m - bandEnv[k]);
            bandGain[k] += bandInc[k];
            // clipped against its own level, so the band keeps its dynamics but not its shape
            const double e = bandEnv[k] + 2.0e-5;
            y += bandGain[k] * e * driveTrim * softClip (drive * b / e);
        }
        return 0.66 * y;
    }

    //==========================================================================
    // 4A Tape Echo
    void tapeControl() noexcept
    {
        delayTarget = synced (echoSeconds (ctl.timeRaw), 4.0) * fs;
        if (snap)
            delayNow = delayTarget;
        const double age = ctl.alt;
        damp = lpCoeff (expMap (age, 9000.0, 2200.0), fs);
        hp = lpCoeff (45.0 + 90.0 * age, fs);
        fbG = 1.06 * std::pow (ctl.amount, 0.85); // a touch over unity at full: it holds itself up
        tapeDrive = 1.0 + 2.0 * age;
        wobble = age * age;
    }

    double tapeTick (double x) noexcept
    {
        if (ctl.hold && ! wasHeld)
            loopLen = (juce::int64) std::round (delayNow); // the loop is exactly one echo long
        wasHeld = ctl.hold;
        if (hold <= 0.0)
            delayNow += delayGlide * (delayTarget - delayNow);
        lfo += 1.0 / fs;
        const double drift = rnd[0].step (0.9 / fs, rng);
        const double wow = wobble * fs * (0.0016 * (1.0 + std::sin (twoPi * 0.63 * lfo + (alt() ? 1.5 : 0.0))) + 0.0012 * (1.0 + drift)
                                          + 0.00016 * (1.0 + std::sin (twoPi * 7.3 * lfo)));
        double y = main.hermite ((double) w - juce::jmin (delayNow + wow, main.size - 8.0));
        z1 += damp * (y - z1);
        z2 += hp * (z1 - z2);
        y = eq.process (z1 - z2);
        const double rec = softClip (0.55 * tapeDrive * (x * (1.0 - hold) + fbG * y)) / (0.55 * tapeDrive);
        // held: the tape copies itself untouched, so the loop never wears out
        const double copy = hold > 0.0 ? main.at (w - loopLen) : 0.0;
        main.write (w, rec + hold * (copy - rec));
        return y;
    }

    //==========================================================================
    // 4B Grain Tumbler
    struct Grain { double pos = 0.0, age = 0.0, len = 1.0; bool active = false; };

    void grainControl() noexcept
    {
        grainLen = synced (grainSeconds (ctl.timeRaw), 1.3) * fs;
        fbG = 1.0 * std::pow (ctl.amount, 0.8);
        shape = ctl.alt;
    }

    double grainWindow (double t, double len) const noexcept
    {
        // PLUCKY: a 2 ms attack and a fast decay. SMOOTH: a Hann bell.
        const double rise = juce::jmax (0.002 * fs / len, 0.5 * shape);
        if (t < rise)
            return 0.5 - 0.5 * std::cos (pi * t / rise);
        const double u = (t - rise) / (1.0 - rise), pluck = (1.0 - u) * (1.0 - u) * (1.0 - u);
        return pluck + shape * (0.5 + 0.5 * std::cos (pi * u) - pluck);
    }

    double grainTick (double x) noexcept
    {
        if (ctl.hold && ! wasHeld)
        {
            frozenAt = w;
            grainStep = 0;
        }
        wasHeld = ctl.hold;
        if (++grainClock >= 0.5 * grainLen)
        {
            grainClock = 0.0;
            // anything from just now to a few grains ago, in whole grains: jumbled echoes
            const int slots = juce::jlimit (2, 12, (int) (2.4 * fs / grainLen));
            double pick = rng.next();
            if (ctl.hold)
            {
                // captured: an eight-step pattern, a different one at every spot on the TIME knob
                Rng r;
                r.seed ((std::uint32_t) (grainStep % 8) + 8u * (std::uint32_t) juce::roundToInt (ctl.timeRaw * 48.0) + (alt() ? 4096u : 0u));
                r.next();
                pick = r.next();
                ++grainStep;
            }
            const double back = std::floor (pick * slots) * 0.5 * grainLen + 8.0;
            const double end = ctl.hold ? (double) frozenAt - grainLen : (double) w;
            for (auto& g : grains)
                if (! g.active)
                {
                    g = { end - back, 0.0, grainLen, true };
                    break;
                }
        }
        double y = 0.0;
        for (auto& g : grains)
        {
            if (! g.active)
                continue;
            y += grainWindow (g.age / g.len, g.len) * main.linear (g.pos);
            g.pos += 1.0;
            if (++g.age >= g.len)
                g.active = false;
        }
        if (ctl.hold)
            --w; // captured: the tape stands still (process() moves it on again) and nothing is recorded
        else
            main.write (w, softLimit (x + fbG * y));
        return 1.15 * y;
    }

    //==========================================================================
    // 5A Impulse Synthesizer: a sub-octave polysynth on the tracked notes
    struct Osc { double pitch = 0.0, phA = 0.0, phB = 0.5, amp = 0.0, lp = 0.0, inc = 0.0; bool started = false; };

    static double blep (double t, double dt) noexcept
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }

    void synthControl() noexcept
    {
        const double rate = fs / controlStep;
        porta = onePole (expMap (ctl.time, 0.004, 1.6), rate);
        attack = onePole (expMap (ctl.alt, 0.004, 1.2), fs);
        release = onePole (expMap (ctl.alt, 0.06, 4.0), fs);
        const double gate = tracker.env > 0.002 || ctl.hold ? 1.0 : 0.0; // only closes when the input is silent
        envTarget = gate;
        for (int i = 0; i < VoiceBank::num; ++i)
        {
            const auto& v = voices.v[i];
            auto& o = osc[i];
            if (! v.used)
                continue;
            const double target = v.midi + 0.01 * v.cents - 12.0; // an octave below what you play
            if (! o.started)
                o.pitch = target, o.started = true;
            o.pitch += porta * (target - o.pitch);
            o.inc = 440.0 * std::pow (2.0, (o.pitch - 69.0) / 12.0) / fs;
            // gentle compression: quiet notes still make a big synth
            const double level = v.gate ? 0.55 * std::pow (juce::jmin (1.0, v.level), 0.6) : 0.0;
            if (! ctl.hold)
                o.amp += onePole (level > o.amp ? 0.02 : 0.2, rate) * (level - o.amp);
        }
        fc = lpCoeff (expMap (ctl.amount, 260.0, 6000.0), fs);
        damp = lpCoeff (expMap (ctl.amount, 500.0, 12000.0), fs);
    }

    double synthTick (double x) noexcept
    {
        if (tracker.push (x) && ! ctl.hold)
            voices.update (tracker, true);
        env += (envTarget > env ? attack : release) * (envTarget - env);
        const double det = alt() ? 0.0023 : 0.0016;
        double y = 0.0;
        for (auto& o : osc)
        {
            if (o.amp < 1.0e-5)
                continue;
            const double ia = o.inc * (1.0 + det), ib = o.inc * (1.0 - det);
            o.phA += ia; if (o.phA >= 1.0) o.phA -= 1.0;
            o.phB += ib; if (o.phB >= 1.0) o.phB -= 1.0;
            const double saws = 2.0 * o.phA - 1.0 - blep (o.phA, ia) + 2.0 * o.phB - 1.0 - blep (o.phB, ib);
            o.lp += damp * (saws - o.lp);
            y += o.amp * o.lp;
        }
        // the filter opens and closes with the envelope
        const double c = fc * (0.12 + 0.88 * env);
        z1 += c * (y - z1);
        z2 += c * (z1 - z2);
        z3 += hpFixed * (z2 - z3);
        return softLimit (0.95 * env * (z2 - z3));
    }

    //==========================================================================
    // 5B Sympathetic Resonator: six pipes (comb filters) that retune to what you play
    struct Pipe { double weight = 0.0, length = 0.0, g = 0.0, in = 0.0, lp = 0.0; int note = -1; bool retune = false; };

    void resonatorControl() noexcept
    {
        const double rate = fs / controlStep;
        onset = onePole (expMap (ctl.time, 0.004, 1.2), rate);
        const double t60 = ctl.amount > 0.985 ? 1.0e6 : expMap (ctl.amount, 0.25, 30.0);
        const int octave = 12 * octaveShift (ctl.altRaw);
        static const double lpDelay = (1.0 - pipeLp) / pipeLp;
        for (int i = 0; i < VoiceBank::num; ++i)
        {
            auto& p = pipe[i];
            const auto& v = voices.v[i];
            p.weight += onset * ((v.gate ? 1.0 : 0.0) - p.weight);
            const int note = v.midi + octave;
            if (v.gate && note != p.note)
            {
                // a pipe is retuned once it has faded (or straight away if it was quiet)
                p.retune = true;
                if (pipeFade[i] <= 0.0)
                {
                    pipes[i].clear();
                    p = {};
                    p.note = note;
                    p.weight = 0.0;
                }
            }
            else
                p.retune = false;
            if (p.note >= 0)
            {
                const double f = 440.0 * std::pow (2.0, (p.note - 69 + (alt() ? 0.06 : 0.0)) / 12.0);
                p.length = fs / f - lpDelay;
                p.g = std::pow (10.0, -3.0 / (f * t60));
                p.in = 0.3 * std::pow (1.0 - juce::jmin (p.g, 0.9995), 0.45);
            }
        }
    }

    double resonatorTick (double x) noexcept
    {
        if (tracker.push (x) && ! ctl.hold)
            voices.update (tracker, false);
        z1 += hpFixed * (x - z1); // no DC into the pipes
        const double in = x - z1;
        double y = 0.0;
        for (int i = 0; i < VoiceBank::num; ++i)
        {
            auto& p = pipe[i];
            pipeFade[i] += juce::jlimit (-fadeStep, fadeStep, (p.retune ? 0.0 : 1.0) - pipeFade[i]);
            if (p.note < 0)
                continue;
            const double s = pipes[i].hermite ((double) w - p.length);
            p.lp += pipeLp * (s - p.lp);
            pipes[i].write (w, softLimit (p.in * p.weight * in + p.g * p.lp));
            y += pipeFade[i] * (0.35 + 0.65 * p.weight) * p.lp;
        }
        return 0.5 * softLimit (y);
    }

    //==========================================================================
    // 6A Ensemble Expander: 2 .. 6 modulated voices
    void ensembleControl() noexcept
    {
        const double inc = lfoInc(), period = 1.0 / (inc * fs);
        lfo += inc * controlStep;
        lfo -= std::floor (lfo);
        repeats = voiceCount (ctl.altRaw);
        // milliseconds of movement; less of it at high speed, but still enough to gonk
        const double dev = ctl.amount * juce::jmin (6.5, 4.2 * std::sqrt (period)) * 0.001 * fs;
        for (int i = 0; i < 6; ++i)
        {
            const double ph = lfo + (double) i / repeats + (alt() ? 0.25 + 0.5 / repeats : 0.0);
            const double cyclic = std::sin (twoPi * ph) + 0.12 * std::sin (twoPi * (5.0 * ph + 0.3 * i));
            const double random = 1.3 * rnd[i].step (1.7 * inc * controlStep, rng);
            const double m = cyclic + hold * (random - cyclic);
            tapPosTarget[i] = 0.0011 * i * fs + 0.0025 * fs + dev * (1.35 + m);
            if (snap)
                tapPos[i] = tapPosTarget[i];
            tapInc[i] = (tapPosTarget[i] - tapPos[i]) / controlStep;
        }
    }

    double ensembleTick (double x) noexcept
    {
        main.write (w, x);
        const double level = 1.15 / std::sqrt ((double) repeats);
        double y = 0.0;
        for (int i = 0; i < 6; ++i)
        {
            tapPos[i] += tapInc[i];
            tapGain[i] += 0.002 * ((i < repeats ? level : 0.0) - tapGain[i]);
            if (tapGain[i] > 1.0e-5)
                y += tapGain[i] * main.hermite ((double) w - juce::jmax (2.0, tapPos[i]));
        }
        z1 += lp9k * (y - z1); // bucket-brigade / early digital top end
        return z1;
    }

    //==========================================================================
    // 6B Gen Lite: worn tape. Hold = tape stop
    void genControl() noexcept
    {
        const double inc = lfoInc(), period = 1.0 / (inc * fs);
        lfo += inc * controlStep;
        lfo -= std::floor (lfo);
        const double a = ctl.amount, c = ctl.alt;
        // depth as pitch deviation (about +/-1.4 % flat out), so it stays musical at every rate
        const double dev = juce::jmin (0.009, 0.014 * a * period / twoPi) * fs;
        const double wow = dev * (std::sin (twoPi * (lfo + (alt() ? 0.2 : 0.0))) + 0.5 * rnd[0].step (2.3 * inc * controlStep, rng));
        // snags: now and then the tape catches, drags, then lets go
        const double perStep = controlStep / fs;
        if (snagPh >= 1.0)
        {
            if (rng.next() < 0.9 * c * c * perStep)
            {
                snagPh = 0.0;
                snagSize = (0.004 + 0.012 * rng.next()) * (0.4 + 0.6 * c) * fs;
            }
        }
        else
            snagPh = juce::jmin (1.0, snagPh + perStep / 0.28);
        const double snag = snagPh < 1.0 ? snagSize * (0.5 - 0.5 * std::cos (twoPi * snagPh)) : 0.0;
        // crinkles: short dips where the tape lifts off the head
        if (--crinkleLeft <= 0)
        {
            crinkleTarget = 1.0;
            if (rng.next() < 9.0 * c * c * perStep)
            {
                crinkleTarget = 1.0 - (0.35 + 0.6 * rng.next()) * c;
                crinkleLeft = juce::jmax (1, (int) ((0.012 + 0.05 * rng.next()) / perStep));
            }
        }
        const double target = 0.002 * fs + 1.6 * dev + wow + snag;
        if (snap)
            tapPos[0] = target;
        tapInc[0] = (target - tapPos[0]) / controlStep;
        damp = lpCoeff (expMap (c, 8500.0, 4200.0), fs);
        hiss = 0.0045 * a * a;
        stopRate = 1.0 / (expMap (1.0 - ctl.time, 0.12, 3.0) * fs);
    }

    double genTick (double x) noexcept
    {
        main.write (w, x);
        tapPos[0] += tapInc[0];
        crinkle += 0.006 * (48000.0 / fs) * (crinkleTarget - crinkle);

        // tape stop: the playback speed runs down to nothing and back up when you let go
        if (ctl.hold)
        {
            stopSpeed = juce::jmax (0.0, stopSpeed - stopRate);
            wasHeld = true;
        }
        else if (wasHeld)
        {
            // let go: duck, jump back to now, spin up
            stopGain -= fadeStep;
            if (stopGain <= 0.0)
            {
                stopGain = stopDelay = stopSpeed = 0.0;
                wasHeld = false;
            }
        }
        else
        {
            stopGain = juce::jmin (1.0, stopGain + fadeStep);
            stopSpeed = juce::jmin (1.0, stopSpeed + 1.0 / (0.12 * fs));
            if (stopSpeed >= 1.0 && stopDelay > 0.0)
                stopDelay = juce::jmax (0.0, stopDelay - 0.004); // ease back to zero lag
        }
        stopDelay = juce::jmin (stopDelay + 1.0 - stopSpeed, main.size * 0.9);

        double y = main.hermite ((double) w - juce::jmax (2.0, tapPos[0]) - stopDelay);
        y = softClip (0.8 * y) / 0.8 + hiss * rng.bipolar();
        z1 += damp * crinkle * (y - z1);
        z2 += damp * (z1 - z2);
        z3 += hpFixed * (z2 - z3);
        return crinkle * stopGain * juce::jmin (1.0, 4.0 * stopSpeed) * (z2 - z3);
    }

    //==========================================================================
    double fs = 48000.0, scale = 1.0, fadeStep = 0.003;
    bool second = false, first = true, snap = false, spreadNow = false;
    int active = fxNone;
    double fade = 0.0, fadeTarget = 1.0, hold = 0.0;
    bool wasHeld = false;
    Controls ctl;
    TiltEq eq;
    Rng rng;
    juce::int64 w = 0;

    Buffer main;
    int half = 0;
    Buffer lines[numLines], aps[4 + numLines], pipes[VoiceBank::num];

    // shared scratch, reused by whichever effect is running
    static constexpr int numTaps = 20;
    double tapPos[numTaps] {}, tapPosTarget[numTaps] {}, tapG[numTaps] {}, tapInc[numTaps] {}, tapGain[numTaps] {};
    double z1 = 0.0, z2 = 0.0, z3 = 0.0, fb1 = 0.0, fbG = 0.0, damp = 1.0, lfo = 0.0, tapFade = 1.0;
    double glide = 0.0004, delayGlide = 0.00012, hpFixed = 0.005, lp9k = 0.7; // set in prepare()
    SmoothRandom rnd[6];

    double lineLen[numLines] {}, lineTarget[numLines] {}, lineG[numLines] {}, lineAp[numLines] {}, lineLp[numLines] {};
    double smear = 0.5, verbIn = 0.25;

    whammy::PitchTracker pitchTracker;
    whammy::ClassicShifter shifter;
    int pitchStep = 0, repeats = 2;
    double unity = -1.0, swellLen = 4800.0, spacingA = 4800.0, spacingB = 4800.0, spacingTarget = 4800.0;
    Capture capture;

    double apZ[maxPoles] {}, apC = 0.0, apInc = 0.0;
    int polesA = 2, polesB = 2;

    double bG[numBands] {}, bK[numBands] {}, bA[numBands] {}, bRel[numBands] {};
    double bandA[numBands] {}, bandB[numBands] {}, bandEnv[numBands] {}, bandGain[numBands] {}, bandInc[numBands] {};
    double drive = 1.0, driveTrim = 1.0;

    double delayNow = 24000.0, delayTarget = 24000.0, hp = 0.005, tapeDrive = 1.0, wobble = 0.0;
    juce::int64 loopLen = 24000, frozenAt = 0;

    Grain grains[6];
    double grainClock = 1.0e9, grainLen = 4800.0, shape = 0.5;
    int grainStep = 0;

    NoteTracker tracker;
    VoiceBank voices;
    Osc osc[VoiceBank::num];
    double porta = 0.1, attack = 0.01, release = 0.001, env = 0.0, envTarget = 0.0, fc = 0.1;
    static constexpr double pipeLp = 0.72;
    Pipe pipe[VoiceBank::num];
    double pipeFade[VoiceBank::num] {};
    double onset = 0.1;

    double stopSpeed = 1.0, stopDelay = 0.0, stopGain = 1.0, stopRate = 0.0001, hiss = 0.0;
    double snagPh = 1.0, snagSize = 0.0, crinkle = 1.0, crinkleTarget = 1.0;
    int crinkleLeft = 0;
};
} // namespace lostfound
} // namespace pe
