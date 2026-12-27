#pragma once

// Chase Bliss Lost + Found: two stereo channels with six effects each (twelve in all), run in
// series either way round or in parallel. It's a digital pedal: its sound is firmware, there is no
// schematic, and the user has no recordings, so this is a behavioural model built from the manual
// ("A Field Guide to Effects") and the user's product photo.
//
// What the manual fixes:
//  - MODIFY is two-way: noon = no effect, left of it effect A, right of it effect B, and the further
//    from noon the more of it. TIME and the hidden ALT are each effect's other two controls.
//      1 Reverb  A Slow-verb (size + swell / decay / diffusion)   B Useful Ambience (size / decay / diffusion)
//      2 Pitch   A Orchestral Swell (swell time / pitch / feedback)  B Pitch Repeater (delay / pitch / 2..16 repeats)
//      3 Warp    A Pinging Phaser (rate / 2..64 poles / resonance)   B Spectral Modulator (rate / depth / resonance)
//      4 Delay   A Tape Echo (up to 4 s / feedback / stability)      B Grain Tumbler (grain size / feedback / shape)
//      5 Synth   A Impulse Synthesizer (portamento / texture / attack-release, sub-octave, polyphonic)
//                B Sympathetic Resonator (onset / feedback / octave -1 0 +1, polyphonic pitch tracking)
//      6 Bend    A Ensemble Expander (rate / depth / 2..6 voices)    B Gen Lite (rate / depth + noise / crinkles + snags)
//  - Pitch steps from noon outwards: -oct, 0 (about 10:00), +4th, +5th, +oct.
//  - Holding a footswitch: Freeze (1, 2), Pause (3), Infinite (4, 5A), Pitch Freeze (5B), Random (6A),
//    Tape Stop (6B, at the speed TIME sets).
//  - BLEND: parallel = balance of the two channels, series = mix of the second effect.
//  - Hidden options and their defaults: ALT noon; EQ noon (left darker, right thinner); SPILL none
//    (sends the dry signal into the second effect in series); GLUE none (compressor, then saturator,
//    at the end of the chain); SPREAD to the left, both or the right channel.
//  - The L SWAP / R SWAP dip switches give one channel the other channel's effects.
//
// Judgment calls (the manual gives no numbers beyond those above): every time / rate range, the
// algorithms themselves (LostFoundParts.h), GLUE working on the whole output, MIX at noon = both
// at full level, and BLEND only mattering while both channels are on. The pedal's SYNC is a SYNC
// control here: off = the UNSYNC dip switch, on = TIME picks subdivisions of Logic's tempo (not for
// Reverb and Synth, whose TIME isn't a rhythm). Not modelled: LATCH and TRAILS dips, dry kill (MIX
// fully up), wet volume, tap tempo, presets and ramping (use the plugin's presets and automation).

#include "LostFoundParts.h"

namespace pe
{
class ChaseBlissLostFound final : public Pedal
{
public:
    enum Knob
    {
        timeL, mixK, timeR, modifyL, blendK, modifyR, modeL, routingK, modeR, switchL, switchR,
        altL, spillK, altR, eqL, glueK, eqR, spreadK, swapK, syncK
    };
    enum Routing { leftIntoRight, parallel, rightIntoLeft };
    enum Spread { spreadOff, spreadLeft, spreadBoth, spreadRight };
    enum Swap { swapOff, swapLeft, swapRight };

    static PedalInfo makeInfo()
    {
        using namespace lostfound;
        auto threeWay = [] (const char* name, float def, std::array<juce::String, 3> names)
        {
            KnobSpec k { name, def, [names] (float v) { return names[(size_t) juce::jlimit (0, 2, juce::roundToInt (v * 2.0f))]; } };
            k.isSwitch = true;
            k.isThreeWay = true;
            k.positionNames = names;
            return k;
        };
        auto rotary = [] (const char* name, float def, std::vector<juce::String> names)
        {
            KnobSpec k { name, def, [names] (float v) { return names[(size_t) rotaryIndex (v, (int) names.size())]; } };
            k.rotaryNames = names;
            return k;
        };
        auto footswitch = [] (const char* name, float def)
        {
            KnobSpec k { name, def, [] (float v) { return juce::String (v >= 0.75f ? "Held" : (v >= 0.25f ? "On" : "Off")); } };
            k.isFootswitch = true;
            k.hasHold = true;
            return k;
        };
        auto modify = [] (float v)
        {
            return modifyIsOff (v) ? juce::String ("No effect")
                                   : juce::String (modifyIsB (v) ? "B " : "A ") + formatPercent ((float) modifyAmount (v));
        };
        auto eq = [] (float v)
        {
            return std::abs (v - 0.5f) < 0.015f ? juce::String ("Flat")
                                                : juce::String (v < 0.5f ? "Darker " : "Brighter ") + formatPercent (2.0f * std::abs (v - 0.5f));
        };
        PedalInfo info { "chaseblisslostfound", "Lost + Found", "Chase Bliss",
                         juce::Colour (0xff1c1c1b), juce::Colour (0xffece5d3),
                         {
                             { "L Time", 0.5f, formatPercent },
                             { "Mix", 0.5f, formatPercent },
                             { "R Time", 0.5f, formatPercent },
                             { "L Modify", 0.0f, modify },
                             { "Blend", 0.5f, formatPercent },
                             { "R Modify", 0.75f, modify },
                             threeWay ("L Effect", 0.5f, { "1 Reverb", "2 Pitch", "3 Warp" }),
                             threeWay ("Routing", 0.5f, { "L > R", "L + R", "L < R" }),
                             threeWay ("R Effect", 0.5f, { "4 Delay", "5 Synth", "6 Bend" }),
                             footswitch ("Left", 0.5f),
                             footswitch ("Right", 0.0f),
                             { "L Alt", 0.5f, formatPercent },
                             { "Spill", 0.0f, formatPercent },
                             { "R Alt", 0.5f, formatPercent },
                             { "L EQ", 0.5f, eq },
                             { "Glue", 0.0f, formatPercent },
                             { "R EQ", 0.5f, eq },
                             rotary ("Spread", 0.0f, { "Off", "Left", "Both", "Right" }),
                             rotary ("Swap", 0.0f, { "Off", "L Swap", "R Swap" }),
                             rotary ("Sync", 0.0f, { "Free", "Tempo" }),
                         } };
        return info;
    }

    /** Which of the twelve effects a channel is set to. */
    static int effectFor (bool rightChannel, const KnobValues& k) noexcept
    {
        const float m = k[rightChannel ? modifyR : modifyL];
        if (lostfound::modifyIsOff (m))
            return lostfound::fxNone;
        const int swap = rotaryIndex (k[swapK], 3);
        const bool rightBank = rightChannel ? swap != swapRight : swap == swapLeft;
        const int toggle = juce::jlimit (0, 2, juce::roundToInt (k[rightChannel ? modeR : modeL] * 2.0f));
        return (rightBank ? 6 : 0) + 2 * toggle + (lostfound::modifyIsB (m) ? 1 : 0);
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        for (auto& side : fx)
            for (int c = 0; c < 2; ++c)
                side[c].prepare (fs, c == 1);
        reset();
    }

    void reset() override
    {
        for (auto& side : fx)
            for (auto& c : side)
                c.reset();
        started = false;
        counter = 0;
        comp = 0.0;
        std::fill (std::begin (asleep), std::end (asleep), true);
    }

    void setTempo (double bpm) override { tempo = bpm > 1.0 ? bpm : 120.0; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace lostfound;
        const int n = (int) block.getNumSamples();
        const int chans = juce::jmin ((int) block.getNumChannels(), numCh);

        const int spread = rotaryIndex (k[spreadK], 4);
        const int wantedRoute = juce::jlimit (0, 2, juce::roundToInt (k[routingK] * 2.0f));
        const bool sync = k[syncK] >= 0.5f;
        const double target[numSmoothed] = { k[timeL], k[timeR], modifyAmount (k[modifyL]), modifyAmount (k[modifyR]), k[altL], k[altR],
                                             k[eqL], k[eqR], k[mixK], k[blendK], k[spillK], k[glueK] };
        const bool on[2] = { k[switchL] >= 0.25f, k[switchR] >= 0.25f };

        if (! started)
        {
            std::copy (std::begin (target), std::end (target), std::begin (sm));
            route = wantedRoute;
            routeGain = 1.0;
            for (int s = 0; s < 2; ++s)
                gain[s] = on[s] ? 1.0 : 0.0;
            started = true;
        }

        Controls ctl[2];
        for (int s = 0; s < 2; ++s)
        {
            auto& c = ctl[s];
            c.fx = effectFor (s == 1, k);
            c.timeRaw = k[s == 0 ? timeL : timeR];
            c.amountRaw = target[2 + s];
            c.altRaw = k[s == 0 ? altL : altR];
            c.hold = k[s == 0 ? switchL : switchR] >= 0.75f;
            c.spread = chans == 2 && (spread == spreadBoth || spread == (s == 0 ? spreadLeft : spreadRight));
            c.beatSeconds = sync ? 60.0 / tempo : 0.0;
            // a channel that was off starts clean
            if (on[s] && asleep[s])
            {
                for (auto& f : fx[s])
                    f.reset();
                asleep[s] = false;
            }
        }

        const double glide = onePole (0.02, fs / controlStep), step = 1.0 / (0.008 * fs);
        const double compAttack = onePole (0.004, fs), compRelease = onePole (0.15, fs);

        for (int i = 0; i < n; ++i)
        {
            if (--counter <= 0)
            {
                counter = controlStep;
                for (int p = 0; p < numSmoothed; ++p)
                    sm[p] += glide * (target[p] - sm[p]);
                for (int s = 0; s < 2; ++s)
                {
                    ctl[s].time = sm[0 + s];
                    ctl[s].amount = sm[2 + s];
                    ctl[s].alt = sm[4 + s];
                    ctl[s].eq = sm[6 + s];
                    if (! asleep[s])
                        for (int c = 0; c < chans; ++c)
                            fx[s][c].control (ctl[s]);
                }
            }
            for (int s = 0; s < 2; ++s)
            {
                gain[s] += juce::jlimit (-step, step, (on[s] ? 1.0 : 0.0) - gain[s]);
                if (! on[s] && gain[s] <= 0.0)
                    asleep[s] = true;
            }
            // the routing toggle: duck, switch, come back
            routeGain += juce::jlimit (-step, step, (wantedRoute == route ? 1.0 : 0.0) - routeGain);
            if (wantedRoute != route && routeGain <= 0.0)
                route = wantedRoute;

            const double any = 1.0 - (1.0 - gain[0]) * (1.0 - gain[1]), both = gain[0] * gain[1];
            const double mix = sm[8], blend = sm[9];
            const double dryMix = juce::jmin (1.0, 2.0 * (1.0 - mix)), wetMix = juce::jmin (1.0, 2.0 * mix);

            double out[2] {};
            for (int c = 0; c < chans; ++c)
            {
                const double x = block.getSample (c, i);
                double y = 0.0, dry = dryMix * x;
                if (route == parallel)
                {
                    const double bal[2] = { std::cos (0.5 * lostfound::pi * blend), std::sin (0.5 * lostfound::pi * blend) };
                    for (int s = 0; s < 2; ++s)
                        if (! asleep[s])
                            y += gain[s] * (1.0 + both * (bal[s] - 1.0)) * fx[s][c].process (x);
                    y *= wetMix;
                }
                else
                {
                    const int a = route == leftIntoRight ? 0 : 1, b = 1 - a;
                    const double first = asleep[a] ? x : x + gain[a] * (fx[a][c].process (x) - x);
                    // SPILL moves the dry signal from the output into the second effect, at its MIX level
                    const double spill = sm[10] * both;
                    const double in = first * (1.0 + (wetMix - 1.0) * spill) + spill * dry;
                    dry *= 1.0 - spill;
                    double second = in;
                    if (! asleep[b])
                        second += gain[b] * (1.0 + both * (blend - 1.0)) * (fx[b][c].process (in) - in);
                    y = second * (wetMix + (1.0 - wetMix) * spill);
                }
                out[c] = x + any * (dry + routeGain * y - x);
            }

            // GLUE: compression first, then it overloads
            const double glue = sm[11] * any;
            if (glue > 1.0e-4)
            {
                const double peak = juce::jmax (std::abs (out[0]), std::abs (out[1]));
                const double thresholdDb = -10.0 - 26.0 * juce::jmin (1.0, 1.6 * glue);
                const double over = juce::jmax (0.0, 20.0 * std::log10 (peak + 1.0e-9) - thresholdDb) * 0.75; // 4:1
                comp += (over > comp ? compAttack : compRelease) * (over - comp);
                const double makeup = -0.5 * thresholdDb * juce::jmin (1.0, 1.6 * glue);
                const double g = std::pow (10.0, (makeup - comp) / 20.0), sat = juce::jmax (0.0, glue - 0.45) / 0.55;
                const double drive = 1.0 + 9.0 * sat * sat, in = juce::jmin (1.0, glue * 8.0);
                for (int c = 0; c < chans; ++c)
                {
                    const double squeezed = out[c] * g;
                    const double hot = softClip (drive * squeezed) / std::pow (drive, 0.55);
                    const double satMix = juce::jmin (1.0, 4.0 * sat);
                    out[c] += in * (squeezed + satMix * (hot - squeezed) - out[c]);
                }
            }
            else
                comp = 0.0;

            for (int c = 0; c < chans; ++c)
                block.setSample (c, i, (float) out[c]);
        }
    }

    /** For tests. */
    const lostfound::FxChannel& getFx (int side, int channel) const { return fx[side][channel]; }

private:
    static constexpr int numSmoothed = 12;
    double fs = 48000.0, tempo = 120.0;
    int numCh = 2;
    lostfound::FxChannel fx[2][2]; // [left / right side of the pedal][audio channel]
    double sm[numSmoothed] {};
    bool started = false, asleep[2] { true, true };
    int counter = 0, route = parallel;
    double gain[2] {}, routeGain = 1.0, comp = 0.0;
};
} // namespace pe
