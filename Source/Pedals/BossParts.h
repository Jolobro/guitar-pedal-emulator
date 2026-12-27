#pragma once

// Parts shared by the Boss compact pedals (BossDrives.h, BossBuckets.h, BossMotion.h, BossDigital.h):
// control descriptions, the wrapper that runs a voice with smoothed knobs, delay lines, a reverb.

#include "EHXParts.h"
#include "LostFoundParts.h" // Buffer, PitchTracker, ClassicShifter
#include "MoogerParts.h"    // selector(), stomp()
#include "ReelParts.h"      // Biquad
#include "SharedSides.h"

#include <atomic>

namespace pe
{
namespace boss
{
constexpr double pi = juce::MathConstants<double>::pi, twoPi = 2.0 * pi;

inline double glideFor (double seconds, double rate) noexcept { return 1.0 - std::exp (-1.0 / (seconds * rate)); }
inline double expRange (double v, double lo, double hi) noexcept { return lo * std::pow (hi / lo, std::clamp (v, 0.0, 1.0)); }
inline double db (double x) noexcept { return std::pow (10.0, x / 20.0); }
inline double triangle (double p) noexcept { return p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p; }

// ---- controls
inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
inline KnobSpec knob (const char* name, float v) { return { name, v, dial }; }
inline juce::String hzText (double hz) { return juce::String (hz, hz < 1.0 ? 2 : 1) + " Hz"; }
inline juce::String msText (double ms) { return ms < 1000.0 ? juce::String (juce::roundToInt (ms)) + " ms" : juce::String (ms / 1000.0, 2) + " s"; }
template <typename Map> KnobSpec mapped (const char* name, float v, Map map) { return { name, v, [map] (float x) { return juce::String (map (x)); } }; }

/** The switch every Waza Craft pedal has: Standard (the original circuit) or Custom. */
inline KnobSpec waza (const char* customShort = "C", juce::String customName = "Custom")
{
    KnobSpec k { "Waza", 0.0f, [customName] (float v) { return v >= 0.5f ? customName : juce::String ("Standard"); } };
    k.isSwitch = true;
    k.positionNames = { "S", {}, customShort };
    return k;
}
inline KnobSpec output (bool stereo) { return ff::twoWay ("Output", stereo ? 1.0f : 0.0f, "MONO", "ST"); }
inline KnobSpec sync (bool on = false) { return ff::twoWay ("Sync", on ? 1.0f : 0.0f, "FREE", "SYNC"); }
inline PedalInfo info (const char* id, const char* name, juce::uint32 body, juce::uint32 ink, std::vector<KnobSpec> knobs)
{
    return { id, name, "Boss", juce::Colour (body), juce::Colour (ink), std::move (knobs) };
}

/** A knob turned to note lengths: the nearest division to what the knob says on its own. */
inline double syncedSeconds (double seconds, double bpm, double maxSeconds) noexcept
{
    return lostfound::syncSeconds (seconds, 60.0 / std::max (20.0, bpm), maxSeconds);
}

// ---- the wrapper
/** How a voice is wired to the two sides. */
enum class Wiring
{
    perSide, // a mono pedal: each side gets a voice of its own (only out[0] counts)
    mono,    // its Output switch says MONO: the sum of both sides goes in, and out[0] comes out on both
    spread,  // one input, two outputs: the sum of both sides goes in
    stereo   // two inputs, two outputs
};

/** Runs a Voice with smoothed knobs, OsStages doublings of the sample rate. The Voice has:
      void prepare (double fs); void reset();
      void set (const std::array<double, kKnobsPerPedal>& k, double bpm);   // every 16 samples
      void tick (const double* in, double* out);                           // left and right
      static constexpr int copies;                                         // 2 if it's ever wired perSide, else 1
      static Wiring wiring (const KnobValues&);
    and, if it has any, double light (int) const. */
template <typename Voice, int OsStages = 0>
class Fx : public Pedal
{
public:
    explicit Fx (const PedalInfo& i)
    {
        for (size_t k = 0; k < i.knobs.size(); ++k)
            stepped[k] = i.knobs[k].isSwitch || i.knobs[k].isFootswitch || ! i.knobs[k].rotaryNames.empty();
        used = i.knobs.size();
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        chans = juce::jlimit (1, 2, numChannels);
        const auto fs = sampleRate * (double) (1 << OsStages);
        if constexpr (OsStages > 0)
        {
            over = std::make_unique<Oversampler> ((size_t) chans, (size_t) OsStages);
            over->initProcessing ((size_t) maxBlockSize);
        }
        glide = glideFor (0.015, fs / chunk);
        closely = glideFor (0.003, fs / chunk);
        for (auto& v : voices)
            v.prepare (fs);
        sides.prepare (sampleRate);
        fresh = true;
    }
    void reset() override
    {
        if (over != nullptr)
            over->reset();
        for (auto& v : voices)
            v.reset();
        sides.reset();
        fresh = true;
    }
    void setTempo (double b) override { bpm = b > 1.0 ? b : 120.0; }
    int latencySamples() const override { return latencyOf (over); }
    void setInLoop (bool inLoop) override { if (over != nullptr) over->setQuick (inLoop); }
    void setMoving (std::uint64_t knobs) override { moving = knobs; }
    float light (int i) const override { return juce::isPositiveAndBelow (i, 4) ? lights[(size_t) i].load (std::memory_order_relaxed) : 0.0f; }

    void process (juce::dsp::AudioBlock<float> whole, const KnobValues& k) override
    {
        auto block = whole.getSubsetChannelBlock (0, juce::jmin ((size_t) chans, whole.getNumChannels()));
        const auto wiring = Voice::wiring (k);
        jassert (wiring != Wiring::perSide || Voice::copies == 2);
        int working = 1;
        if constexpr (Voice::copies == 2)
        {
            if (wiring == Wiring::perSide)
                working = sides.begin (block, [this] { voices[1] = voices[0]; });
            else
                sides.reset(); // one voice for both sides: when they part, the right one starts from this one
        }

        if (over != nullptr)
        {
            // The oversampler hands back as many channels as it was made for, however many went in. On a one-channel
            // block the spare one still holds the last block's sound, so leave it out.
            auto up = over->processSamplesUp (block).getSubsetChannelBlock (0, block.getNumChannels());
            run (up, k, wiring, working);
            over->processSamplesDown (block);
        }
        else
            run (block, k, wiring, working);
        if (wiring == Wiring::perSide)
            sides.end (block);

        if constexpr (requires (const Voice v) { v.light (0); })
            for (int i = 0; i < 4; ++i)
                lights[(size_t) i].store ((float) voices.front().light (i), std::memory_order_relaxed);
    }

    /** For tests. */
    const Voice& inner() const noexcept { return voices.front(); }

private:
    static constexpr int chunk = 16;

    void run (juce::dsp::AudioBlock<float> block, const KnobValues& k, Wiring wiring, int working) noexcept
    {
        const int n = (int) block.getNumSamples();
        const bool two = block.getNumChannels() == 2, sum = wiring == Wiring::mono || wiring == Wiring::spread;
        for (int start = 0; start < n; start += chunk)
        {
            for (size_t i = 0; i < used; ++i)
                current[i] = fresh || stepped[i] ? (double) k[i] : current[i] + ((moving >> i & 1u) != 0 ? closely : glide) * (k[i] - current[i]);
            for (int v = 0; v < (fresh ? Voice::copies : working); ++v)
            {
                voices[(size_t) v].set (current, bpm);
                if (fresh)
                    voices[(size_t) v].reset();
            }
            fresh = false;
            for (int i = start; i < juce::jmin (n, start + chunk); ++i)
            {
                double in[2] { block.getSample (0, i), 0.0 }, out[2] {};
                in[1] = two ? (double) block.getSample (1, i) : in[0];
                if (sum)
                    in[0] = in[1] = 0.5 * (in[0] + in[1]);
                voices.front().tick (in, out);
                if (working == 2)
                {
                    const double right[2] { in[1], in[1] };
                    double both[2] {};
                    voices.back().tick (right, both);
                    out[1] = both[0];
                }
                else if (wiring == Wiring::perSide || wiring == Wiring::mono)
                    out[1] = out[0];
                if (two)
                {
                    block.setSample (0, i, (float) out[0]);
                    block.setSample (1, i, (float) out[1]);
                }
                else
                    block.setSample (0, i, (float) (0.5 * (out[0] + out[1])));
            }
        }
    }

    int chans = 2;
    size_t used = 0;
    bool fresh = true;
    double bpm = 120.0, glide = 0.1, closely = 0.5;
    std::uint64_t moving = 0;
    std::array<bool, kKnobsPerPedal> stepped {};
    std::array<double, kKnobsPerPedal> current {};
    std::array<std::atomic<float>, 4> lights {};
    std::unique_ptr<Oversampler> over;
    std::array<Voice, (size_t) Voice::copies> voices;
    SharedSides sides;
};
using Knobs = std::array<double, kKnobsPerPedal>;

// ---- delay lines
/** A delay line whose memory is only touched once it is used (every slot holds every pedal). */
class Line
{
public:
    void prepare (double maxSeconds, double fs) { buffer.allocate (lostfound::nextPow2 (maxSeconds * fs + 8.0)); w = 0; }
    void reset() noexcept { buffer.clear(); w = 0; }
    void write (double x) noexcept { buffer.write (w++, x); }
    double read (double samples) const noexcept { return buffer.hermite ((double) w - std::clamp (samples, 3.0, (double) buffer.size - 4.0)); }
    double linear (double samples) const noexcept { return buffer.linear ((double) w - std::clamp (samples, 2.0, (double) buffer.size - 4.0)); }
    double at (int samples) const noexcept { return buffer.at (w - samples); }
    juce::int64 now() const noexcept { return w; }
    /** Fades out the last few samples, for when what comes next doesn't follow on from them. */
    void fadeEnd (int samples) noexcept
    {
        for (int i = 0; i < samples; ++i)
            buffer.write (w - 1 - i, buffer.at (w - 1 - i) * (0.5 - 0.5 * std::cos (pi * i / samples)));
    }

private:
    lostfound::Buffer buffer;
    juce::int64 w = 0;
};

/** A pitch shifter for use inside loops and layers: two crossfading heads on a short line. */
class Heads
{
public:
    void prepare (double fs, double windowSeconds) { window = windowSeconds * fs; line.prepare (2.0 * windowSeconds + 0.01, fs); reset(); }
    void reset() noexcept { line.reset(); phase = 0.0; }
    double tick (double x, double ratio) noexcept
    {
        line.write (x);
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        const double other = phase < 0.5 ? phase + 0.5 : phase - 0.5;
        const double g = std::sin (pi * phase);
        return g * g * line.linear (4.0 + phase * window) + (1.0 - g * g) * line.linear (4.0 + other * window);
    }

private:
    Line line;
    double window = 2400.0, phase = 0.0;
};

struct Follower
{
    double e = 0.0, up = 0.1, down = 0.001;
    void set (double attack, double release, double fs) noexcept { up = glideFor (attack, fs); down = glideFor (release, fs); }
    double push (double x) noexcept { const auto a = std::abs (x); return e += (a > e ? up : down) * (a - e); }
};

// ---- reverb
/** Eight delay lines feeding each other through a Hadamard matrix, with diffusing all-passes in
    front, a damping filter and a slow wobble in each line. Stereo in, stereo out. */
class Tank
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : lines) l.prepare (0.16, fs);
        for (auto& l : diffusers) l.prepare (0.03, fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto& l : lines) l.reset();
        for (auto& l : diffusers) l.reset();
        for (auto& f : damp) f.reset();
        for (auto& f : cut) f.reset();
        phase = 0.0;
    }
    void set (double sizeScale, double seconds, double dampHz, double cutHz, double wobbleMs, double wobbleHz, double diffusion) noexcept
    {
        static constexpr double ms[] = { 29.7, 37.1, 41.9, 47.3, 53.9, 61.7, 71.3, 83.9 };
        for (size_t i = 0; i < 8; ++i)
        {
            length[i] = std::min (0.15, ms[i] * 0.001 * sizeScale) * fs;
            gain[i] = std::pow (10.0, -3.0 * length[i] / fs / std::max (0.05, seconds)) / std::sqrt (8.0);
            damp[i].setHz (dampHz, fs);
            cut[i].setHz (cutHz, fs);
        }
        wobble = wobbleMs * 0.001 * fs;
        speed = wobbleHz / fs;
        g = diffusion;
    }
    void tick (double l, double r, double& outL, double& outR, bool hold = false) noexcept
    {
        static constexpr double dms[] = { 4.77, 7.31, 11.9, 17.3, 5.13, 7.97, 12.7, 18.1 };
        double in[2] { l, r };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
            {
                auto& d = diffusers[(size_t) (4 * c + i)];
                const double z = d.at ((int) (dms[4 * c + i] * 0.001 * fs));
                const double v = in[c] - g * z;
                d.write (v);
                in[c] = z + g * v;
            }
        phase += speed;
        phase -= std::floor (phase);
        double y[8];
        for (int i = 0; i < 8; ++i)
        {
            const double move = wobble * (1.0 + std::sin (twoPi * (phase + i * 0.125)));
            const double z = lines[(size_t) i].linear (length[(size_t) i] + move);
            y[i] = hold ? z / std::sqrt (8.0) : gain[(size_t) i] * cut[(size_t) i].highpass (damp[(size_t) i].lowpass (z));
        }
        outL = 1.4 * (y[0] - y[2] + y[4] - y[6] + 0.5 * (y[1] + y[7]));
        outR = 1.4 * (y[1] - y[3] + y[5] - y[7] + 0.5 * (y[0] + y[6]));
        for (int step = 1; step < 8; step <<= 1)
            for (int i = 0; i < 8; i += 2 * step)
                for (int j = i; j < i + step; ++j)
                {
                    const double a = y[j], b = y[j + step];
                    y[j] = a + b;
                    y[j + step] = a - b;
                }
        for (int i = 0; i < 8; ++i)
            lines[(size_t) i].write (y[i] + (hold ? 0.0 : 0.35 * in[i & 1]));
    }

private:
    double fs = 48000.0, wobble = 0.0, speed = 0.0, phase = 0.0, g = 0.6;
    std::array<Line, 8> lines, diffusers;
    std::array<ehx::OnePole, 8> damp, cut;
    std::array<double, 8> length {}, gain {};
};
} // namespace boss
} // namespace pe
