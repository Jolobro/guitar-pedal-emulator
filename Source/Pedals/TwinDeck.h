#pragma once

// Twin Deck: tape saturation into a two-machine doubletracker, modelled on the Strymon Deco plug-in.
// A digital design with no schematic, so this is a behavioural model written from its plug-in manual
// (Rev A); the name and the panel are our own.
//
// What the manual fixes:
//  - The two halves switch on and off separately. Input and Output are +/-36 dB; Studio adds 10 dB of headroom.
//  - Classic = a 2-track mastering machine, Cassette = automatic level control, compressed and fat.
//    Saturation has 40 dB of volume-compensated gain. Low Trim at zero is full bandwidth.
//  - Lag Time: -0.3 to 3 ms over the first half of the knob (through zero at the bottom), then chorus
//    (3 - 50 ms), slapback (50 - 150) and echo (to 500 ms). Blend noon = both decks equal.
//  - Sum / Invert (lag deck out of phase) / Bounce (the lag deck's right channel, inverted, goes into its
//    left input: ping-pong in stereo, a double repeat in mono or with Wide Stereo).
//  - Wide Stereo: input summed to mono, reference deck left, lag deck right.
//  - Auto Flange takes over Lag Time, Blend and Wobble (Type still counts) and beats Sync. Sync offers
//    1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, held at 500 ms when longer.
// Guesses: every curve and filter, Tone's +/-9 dB tilt, Low Trim's 20 - 300 Hz, Wobble's depth and speed,
// the 1.5 - 16 s Auto Flange cycle. The reference deck runs 3 ms late (that is what lets the lag deck get
// ahead of it) while the doubletracker is on.

#include "ReelParts.h"

namespace pe
{
class TwinDeck final : public Pedal
{
public:
    enum Knob
    {
        saturation, tone, volume, lowTrim, lagTime, blend, wobble, afRate, input, output,
        voice, type, wide, autoFlange, sync, headroom, division, tapeOn, doublerOn, numControls
    };
    enum Type { sum, invert, bounce };
    static constexpr double referenceSeconds = 0.003, maxLag = 0.5;

    static double lagSeconds (double v) noexcept
    {
        v = reel::clamp01 (v);
        return v <= 0.5 ? 0.001 * (-0.3 + 3.3 * 4.0 * v * v) : reel::expMap (2.0 * v - 1.0, 0.003, maxLag);
    }
    static double divisionBeats (int i) noexcept
    {
        static constexpr double beats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
        return beats[juce::jlimit (0, 5, i)];
    }
    static double flangeSeconds (double v) noexcept { return reel::expMap (v, 1.5, 16.0); }

    static PedalInfo makeInfo()
    {
        using namespace reel;
        auto trim = [] (const char* name) { return KnobSpec { name, 0.5f, [] (float v) { return juce::String (72.0f * v - 36.0f, 1) + " dB"; } }; };
        auto stompOn = mf::stomp ("Tape");
        auto stompDouble = mf::stomp ("Doubler");
        stompOn.defaultValue = stompDouble.defaultValue = 1.0f;
        return withHelp ({ "twindeck", "Twin Deck", "Strymon-style", juce::Colour (0xfff1efe9), juce::Colour (0xff1f3a36),
                 {
                     { "Saturation", 0.35f, [] (float v) { return juce::String (40.0f * v, 1) + " dB"; } },
                     { "Tone", 0.5f, [] (float v) { return juce::String (std::abs (v - 0.5f) < 0.005f ? "Flat" : v < 0.5f ? "Dark " : "Bright ") + (std::abs (v - 0.5f) < 0.005f ? juce::String() : formatPercent (2.0f * std::abs (v - 0.5f))); } },
                     levelKnob ("Volume", 0.5f, 12.0),
                     { "Low Trim", 0.0f, [] (float v) { return v < 0.01f ? juce::String ("Full range") : mf::hz (expMap (v, 20.0, 300.0)); } },
                     { "Lag Time", 0.3f, [] (float v) { return secondsText (lagSeconds (v)); } },
                     percent ("Blend", 0.5f),
                     percent ("Wobble", 0.3f),
                     { "AF Rate", 0.5f, [] (float v) { return juce::String (flangeSeconds (v), 1) + " s"; } },
                     trim ("Input"),
                     trim ("Output"),
                     ff::twoWay ("Voice", 0.0f, "Classic", "Cassette"),
                     ff::threeWay ("Type", 0.0f, { "Sum", "Invert", "Bounce" }),
                     toggle ("Wide Stereo", false),
                     toggle ("Auto Flange", false),
                     toggle ("Sync", false),
                     ff::twoWay ("Headroom", 0.0f, "Normal", "Studio"),
                     mf::selector ("Division", 0, { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }),
                     stompOn,
                     stompDouble,
                 },
                 "Deco-style" }, {
            "how hard the tape is driven. The loudness is evened out as you turn it up.",
            "darker to the left, brighter to the right, flat at noon.",
            "output level of the tape side.",
            "trims low end. Fully left leaves it all in.",
            "how far the second deck trails the first: flange, then chorus, slapback and echo.",
            "balance of the two decks. Noon is equal; flanging is strongest there.",
            "random speed drift on the second deck.",
            "how long one Auto Flange sweep takes, fast to slow.",
            "level going into the pedal.",
            "level leaving the pedal.",
            "Classic is a studio reel machine; Cassette levels itself for a squashed, fat tone.",
            "Sum adds the decks, Invert flips the second one, Bounce gives a second repeat.",
            "first deck to the left speaker, second deck to the right.",
            "sweeps the second deck past the first by itself. Overrides Lag Time, Blend, Wobble and Sync.",
            "locks Lag Time to Logic's tempo, using Division.",
            "Studio leaves 10 dB more room for loud tracks.",
            "the note length Sync uses. Anything over 500 ms stays at 500.",
            "switches the tape saturation side.",
            "switches the doubler side.",
        });
    }

    void prepare (double sampleRate, int maxBlock, int numChannels) override
    {
        fs = sampleRate;
        chans = juce::jlimit (1, 2, numChannels);
        for (auto& b : deck)
            b.allocate (reel::nextPow2 (0.6 * fs));
        over = std::make_unique<Oversampler> ((size_t) chans, 1);
        over->initProcessing ((size_t) maxBlock);
        reset();
    }

    void reset() override
    {
        for (auto& b : deck)
            b.clear();
        for (auto* f : { &bump, &trimmer, &pre, &post })
            f->reset();
        if (over != nullptr)
            over->reset();
        std::fill (std::begin (lagLp), std::end (lagLp), 0.0);
        std::fill (std::begin (tiltLp), std::end (tiltLp), 0.0);
        std::fill (std::begin (dcX), std::end (dcX), 0.0);
        std::fill (std::begin (dcY), std::end (dcY), 0.0);
        rng.seed (7);
        slow.reset();
        fast.reset();
        alc = flangePhase = 0.0;
        now = 0;
        started = wasFlanging = false;
        meterIn = meterOut = 0.0f;
    }

    void setTempo (double bpm) override { tempo = bpm > 1.0 ? bpm : 120.0; }
    /** 0 / 1: input and output level (volts); 2: where the lag deck is, 0.5 = level with the reference. */
    float light (int i) const override { return i == 0 ? meterIn.load() : i == 1 ? meterOut.load() : offsetLight.load(); }

    int latencySamples() const override { return latencyOf (over); }
    void setInLoop (bool inLoop) override { if (over != nullptr) over->setQuick (inLoop); }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace reel;
        const int n = (int) block.getNumSamples(), nc = juce::jmin (chans, (int) block.getNumChannels());
        const bool flanging = k[autoFlange] >= 0.5f, stereoOut = nc == 2, wideOut = k[wide] >= 0.5f && stereoOut;
        const bool cassette = k[voice] >= 0.5f;
        const int mode = juce::jlimit (0, 2, juce::roundToInt (k[type] * 2.0f));
        const double target[numSmoothed] = {
            dbToGain (72.0 * k[input] - 36.0), dbToGain (72.0 * k[output] - 36.0), 40.0 * k[saturation], levelAtNoon (k[volume], 12.0),
            18.0 * (k[tone] - 0.5), k[blend], k[wobble], k[tapeOn] >= 0.5f ? 1.0 : 0.0, k[doublerOn] >= 0.5f ? 1.0 : 0.0,
            cassette ? 1.0 : 0.0, mode == invert ? -1.0 : 1.0, mode == bounce ? 1.0 : 0.0, wideOut ? 1.0 : 0.0, flanging ? 1.0 : 0.0,
            k[headroom] >= 0.5f ? dbToGain (-10.0) : 1.0, clamp01 (k[lowTrim] * 25.0) };
        double wantedLag = lagSeconds (k[lagTime]);
        if (k[sync] >= 0.5f)
            wantedLag = juce::jmin (maxLag, divisionBeats (rotaryIndex (k[division], 6)) * 60.0 / tempo);
        if (! started)
        {
            std::copy (std::begin (target), std::end (target), std::begin (sm));
            lag = wantedLag;
            started = true;
        }
        if (flanging && ! wasFlanging)
            flangePhase = 0.0;
        wasFlanging = flanging;

        const double glide = onePole (0.015, fs), lagGlide = onePole (0.12, fs);
        bump.peak (cassette ? 110.0 : 75.0, 0.8, cassette ? 2.5 : 1.5, fs);
        trimmer.highPass (expMap (k[lowTrim], 20.0, 300.0), 0.7071, fs);
        // the machine records highs hot and plays them back down: they saturate first
        pre.peak (6500.0, 0.6, cassette ? 7.0 : 5.0, 2.0 * fs);
        post.peak (6500.0, 0.6, cassette ? -10.0 : -5.5, 2.0 * fs);
        const double tiltA = lpCoeff (900.0, fs), dcA = 1.0 - twoPi * 8.0 / fs;
        const double alcUp = onePole (0.005, fs), alcDown = onePole (0.35, fs);

        float inPeak = 0.0f, outPeak = 0.0f;
        // ---- tape saturation. The clean path goes through the same oversampling so the two line up.
        const double startDrive = sm[2], startOn = sm[7], startCass = sm[9], startHead = sm[14];
        for (int i = 0; i < n; ++i)
        {
            sm[0] += glide * (target[0] - sm[0]);
            sm[15] += glide * (target[15] - sm[15]);
            double loud = 0.0;
            double x[2] {};
            for (int c = 0; c < nc; ++c)
            {
                x[c] = sm[0] * block.getSample (c, i);
                loud = juce::jmax (loud, std::abs (x[c]));
            }
            inPeak = juce::jmax (inPeak, (float) loud);
            // Cassette's automatic level control: a fast grab and a slow recovery
            const double hot = juce::jmax (0.0, ff::gainToDb (loud * dbToGain (0.5 * target[2])) + 16.0) * 0.6;
            alc += (hot > alc ? alcUp : alcDown) * (hot - alc);
            const double squash = dbToGain ((6.0 - alc) * target[9] * target[7]);
            for (int c = 0; c < nc; ++c)
            {
                const double trimmed = x[c] + sm[15] * target[7] * (trimmer.process (c, x[c]) - x[c]);
                block.setSample (c, i, (float) (trimmed * squash));
            }
        }
        const double slide = 1.0 - std::pow (1.0 - glide, n);
        for (int p : { 2, 7, 9, 14 })
            sm[p] += slide * (target[p] - sm[p]);
        auto up = over->processSamplesUp (block.getSubsetChannelBlock (0, (size_t) nc));
        const int m = (int) up.getNumSamples();
        for (int c = 0; c < nc; ++c)
        {
            auto* d = up.getChannelPointer ((size_t) c);
            for (int i = 0; i < m; ++i)
            {
                const double t = (double) (i + 1) / (double) m;
                const double drive = startDrive + t * (sm[2] - startDrive), on = startOn + t * (sm[7] - startOn);
                const double cass = startCass + t * (sm[9] - startCass), head = startHead + t * (sm[14] - startHead);
                const double x = d[i], g = head * dbToGain (drive);
                const double hot = pre.process (c, x) * g * (0.9 + 0.3 * cass);
                const double bias = 0.08 + 0.07 * cass;
                const double bent = std::tanh (hot + bias) - std::tanh (bias);
                // volume compensated: undoes the gain while clean, and holds the level once it limits
                const double level = 0.16 * g;
                const double makeup = 1.0 / (g * (0.9 + 0.3 * cass)) * std::sqrt (1.0 + 2.2 * level * level);
                d[i] = (float) (x + on * (post.process (c, bent * makeup) - x));
            }
        }
        auto down = block.getSubsetChannelBlock (0, (size_t) nc);
        over->processSamplesDown (down);

        // ---- tone and volume, then the two decks
        const double wowInc = 0.9 / fs, flutterInc = 3.3 / fs, flangeInc = 1.0 / (flangeSeconds (k[afRate]) * fs);
        for (int i = 0; i < n; ++i, ++now)
        {
            for (int p : { 1, 3, 4, 5, 6, 8, 10, 11, 12, 13 })
                sm[p] += glide * (target[p] - sm[p]);
            lag += lagGlide * (wantedLag - lag);
            const double on = sm[7], tapeGain = 1.0 + on * (sm[3] - 1.0);
            const double lowG = dbToGain (-sm[4] * on), highG = dbToGain (sm[4] * on);
            double x[2] {};
            for (int c = 0; c < nc; ++c)
            {
                double v = block.getSample (c, i);
                v += on * (bump.process (c, v) - v);
                tiltLp[c] += tiltA * (v - tiltLp[c]);
                v = tapeGain * (lowG * tiltLp[c] + highG * (v - tiltLp[c]));
                dcY[c] = v - dcX[c] + dcA * dcY[c];
                dcX[c] = v;
                x[c] = v + on * (dcY[c] - v);
            }

            const double w = std::pow (sm[6], 1.5);
            const double wander = slow.step (wowInc, rng) + 0.22 * fast.step (flutterInc, rng);
            const double wobbleSeconds = w * wander * (0.0019 + 0.0035 * juce::jmin (1.0, juce::jmax (0.0, lag) / 0.1));
            flangePhase += flangeInc;
            flangePhase -= std::floor (flangePhase);
            const double swept = 0.0024 * std::cos (twoPi * flangePhase);
            const double offset = juce::jmax (-0.0028, (lag + wobbleSeconds) + sm[13] * (swept - lag - wobbleSeconds));
            const double lagDelay = (referenceSeconds + offset) * fs, refDelay = referenceSeconds * fs;

            const double b = sm[5] + sm[13] * (0.5 - sm[5]);
            const double wideness = sm[12];
            const double refGain = std::cos (0.5 * pi * b), lagGain = std::sin (0.5 * pi * b) * sm[10];
            const double mono = 0.5 * (x[0] + x[1]);
            double in[2] = { x[0], x[1] };
            if (nc == 2)
                for (auto& v : in)
                    v += wideness * (mono - v);
            // a long way from the reference deck, the lag deck sounds a little older
            const double age = lpCoeff (expMap (offset / 0.3, 19000.0, 6500.0), fs) * (offset < 0.004 ? 0.0 : 1.0);
            double ref[2] {}, lagged[2] {};
            for (int c = 0; c < nc; ++c)
            {
                deck[c].write (now, in[c]);
                ref[c] = deck[c].hermite ((double) now - refDelay);
                double v = deck[2 + c].hermite ((double) now - lagDelay);
                lagLp[c] += (age > 0.0 ? age : 1.0) * (v - lagLp[c]);
                lagged[c] = lagLp[c];
            }
            // Bounce: right lag deck, inverted, into the left lag deck's input (itself in mono). Read without
            // the reference deck's 3 ms, which the second pass adds again: the repeats land at lag and 2 x lag
            const double bounceDelay = juce::jmax (3.0, offset * fs);
            const double bounced = nc == 2 && sm[11] > 1.0e-5 ? sm[11] * deck[3].hermite ((double) now - bounceDelay) : 0.0;
            if (nc == 2)
            {
                // with Wide Stereo both decks carry the same mono signal, so the bounce makes a double repeat
                deck[2].write (now, in[0] - bounced);
                deck[3].write (now, in[1]);
            }
            else
            {
                deck[3].write (now, in[0]);
                const double once = deck[3].hermite ((double) now - bounceDelay);
                deck[2].write (now, in[0] - sm[11] * once);
            }
            double y[2] {};
            for (int c = 0; c < nc; ++c)
                y[c] = refGain * ref[c] + lagGain * lagged[c];
            if (nc == 2)
            {
                y[0] += wideness * (1.4142 * refGain * ref[0] - y[0]);
                y[1] += wideness * (1.4142 * lagGain * lagged[0] - y[1]);
            }
            for (int c = 0; c < nc; ++c)
            {
                const double out = sm[1] * (x[c] + sm[8] * (y[c] - x[c]));
                outPeak = juce::jmax (outPeak, (float) std::abs (out));
                block.setSample (c, i, (float) out);
            }
            if (i == n - 1)
                offsetLight = (float) clamp01 (0.5 + 0.5 * offset / 0.003);
        }
        meterIn = juce::jmax (inPeak, meterIn.load() * 0.85f);
        meterOut = juce::jmax (outPeak, meterOut.load() * 0.85f);
    }

private:
    static constexpr int numSmoothed = 16;
    double fs = 48000.0, tempo = 120.0;
    int chans = 2;
    reel::Buffer deck[4]; // reference L R, lag L R
    std::unique_ptr<Oversampler> over;
    reel::Biquad bump, trimmer, pre, post;
    reel::Rng rng;
    reel::SmoothRandom slow, fast;
    double sm[numSmoothed] {}, lagLp[2] {}, tiltLp[2] {}, dcX[2] {}, dcY[2] {};
    double lag = 0.0, alc = 0.0, flangePhase = 0.0;
    juce::int64 now = 0;
    bool started = false, wasFlanging = false;
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f }, offsetLight { 0.5f };
};
} // namespace pe
