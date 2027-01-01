// Headless checks for the pedalboard engine: run `build/PedalTests_artefacts/Release/PedalTests`
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Pedals/XXLDistortion.h"
#include "Pedals/Autopilot.h"
#include "Pedals/TubeFactor.h"
#include "Pedals/HKRotosphere.h"
#include "Pedals/HKTubeman.h"
#include "Pedals/Tech21BassDriver.h"
#include "Pedals/Tech21DoubleDrive.h"
#include "Pedals/Tech21SansAmp.h"
#include "Pedals/LovetoneBigCheese.h"
#include "Pedals/LovetoneFlange.h"
#include "Pedals/CircuitSolver.h"
#include "Pedals/RogerMayer.h"
#include "Pedals/SolaSoundToneBender.h"
#include "Pedals/DeviEverShoegazer.h"
#include "Pedals/ZvexFuzzFactory.h"
#include "Pedals/BossOD3.h"
#include "Pedals/BossCE1.h"
#include "Pedals/BossBuckets.h"
#include "Pedals/BossDigital.h"
#include "Pedals/BossDrives.h"
#include "Pedals/BossMotion.h"
#include "Pedals/BossHM2.h"
#include "Pedals/IbanezDE7.h"
#include "Pedals/JHSBonsai.h"
#include "Pedals/JHSClover.h"
#include "Pedals/JHSMuffuletta.h"
#include "Pedals/JHSPackRat.h"
#include "Pedals/EHXDoubleMuff.h"
#include "Pedals/OxfordDrive.h"
#include "Pedals/KlonCentaur.h"
#include "Pedals/CrowtherHotCake.h"
#include "Pedals/FulltoneOCD.h"
#include "Pedals/GliderFuzz.h"
#include "Pedals/Skywave.h"
#include "Pedals/ThinIce.h"
#include "Pedals/Murmuration.h"
#include "Pedals/TwelveClocks.h"
#include "Pedals/AllClear.h"
#include "Pedals/FaultLine.h"
#include "Pedals/PorchLight.h"
#include "Pedals/Heliopause.h"
#include "Pedals/WaxAndWane.h"
#include "UI/LivingFace.h"
#include "Pedals/EAELongsword.h"
#include "Pedals/MXRDistortion.h"
#include "Pedals/MXRDynaComp.h"
#include "Pedals/DOD250.h"
#include "Pedals/DOD440.h"
#include "Pedals/DODGonkulator.h"
#include "Pedals/EBSValveDrive.h"
#include "Pedals/DunlopWah.h"
#include "Pedals/SIBEchodrive.h"
#include "Pedals/SIBVaridrive.h"
#include "Pedals/EBSMultiDrive.h"
#include "Pedals/CarlMartinCompressor.h"
#include "Pedals/YamahaSPX90.h"
#include "Pedals/FenderGodzilla.h"
#include "Pedals/FenderShieldsBlender.h"
#include "Pedals/TKOGEQ201.h"
#include "Pedals/SmallsoundBigsoundMini.h"
#include "Pedals/Fairfield20More.h"
#include "Pedals/FairfieldAccountant.h"
#include "Pedals/FairfieldBarbershop.h"
#include "Pedals/FairfieldMeetMaude.h"
#include "Pedals/FairfieldRandysRevenge.h"
#include "Pedals/FairfieldRogerThat.h"
#include "Pedals/FairfieldShallowWater.h"
#include "Pedals/ManticFlexPro.h"
#include "Pedals/MoogMF101S.h"
#include "Pedals/MoogMF102S.h"
#include "Pedals/MoogMF103S.h"
#include "Pedals/MoogMF104S.h"
#include "Pedals/MoogMF105S.h"
#include "Pedals/MoogMF107S.h"
#include "Pedals/MoogMF108S.h"
#include "Pedals/MoogMF109S.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <functional>
#include <iostream>

namespace
{
int failures = 0;

/** PEDALTESTS_CPU=report is for a computer that's shared or slower than the Mac the limits were set on (GitHub's
    Windows one): there a check of speed says SLOW and doesn't count as a failure. */
bool isSpeedCheck (const juce::String& what)
{
    for (auto* words : { "CPU", "real time", "realtime", " opens in " })
        if (what.contains (words))
            return true;
    return false;
}

void check (bool condition, const juce::String& what)
{
    static const bool onlyReportSpeed = juce::SystemStats::getEnvironmentVariable ("PEDALTESTS_CPU", {}) == "report";
    const bool slow = ! condition && onlyReportSpeed && isSpeedCheck (what);
    std::cout << (condition ? "  PASS  " : slow ? "  SLOW  " : "  FAIL  ") << what << "\n";
    if (! condition && ! slow)
        ++failures;
}

juce::String chainString (const PedalProcessor& p)
{
    juce::StringArray s;
    for (auto slot : p.getChain())
        s.add (pe::getPedalTypes()[(size_t) p.getSlotType (slot)].info.id + "@" + juce::String (slot));
    return s.joinIntoString (",");
}

float renderRms (PedalProcessor& p, float inputLevel = 0.25f)
{
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double sumSq = 0.0;
    int n = 0;

    for (int block = 0; block < 20; ++block)
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                buffer.setSample (ch, i, inputLevel * std::sin (0.05f * (float) (block * 512 + i)));

        p.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
            {
                const auto v = buffer.getSample (ch, i);
                if (! std::isfinite (v))
                    return -1.0f;
                sumSq += v * v;
                ++n;
            }
    }

    return (float) std::sqrt (sumSq / n);
}

void setParam (PedalProcessor& p, const juce::String& id, float realValue)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}
} // namespace

namespace
{
/** PedalTests --render in.wav out.wav pedalId k1 k2 ... : run one pedal over a file (knobs 0..10, missing = 5). */
int renderFile (int argc, char** argv)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File (argv[2])));
    if (reader == nullptr)
        return 2;
    const int n = (int) reader->lengthInSamples;
    juce::AudioBuffer<float> buf (1, n);
    reader->read (&buf, 0, n, 0, true, false);

    const auto type = pe::findPedalType (argv[4]);
    if (type < 0)
        return 4;
    auto pedal = pe::getPedalTypes()[(size_t) type].create();
    pedal->prepare (reader->sampleRate, 512, 1);
    pe::KnobValues k {};
    for (int i = 0; i < pe::kKnobsPerPedal; ++i)
        k[(size_t) i] = 5 + i < argc ? (float) std::atof (argv[5 + i]) / 10.0f : 0.5f;
    for (int pos = 0; pos < n; pos += 512)
    {
        juce::dsp::AudioBlock<float> blk (buf);
        pedal->process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
    }

    juce::File out (argv[3]);
    out.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (out);
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions{}.withSampleRate (reader->sampleRate)
                                                   .withNumChannels (1).withBitsPerSample (32)
                                                   .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    return writer != nullptr && writer->writeFromAudioSampleBuffer (buf, 0, n) ? 0 : 3;
}
} // namespace

namespace
{
/** Run one pedal directly on a generated stereo signal; returns the output (2 x n). */
juce::AudioBuffer<float> runPedal (const juce::String& id, const pe::KnobValues& k, double seconds,
                                   const std::function<float (int)>& input, double fs = 48000.0)
{
    auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
    pedal->prepare (fs, 512, 2);
    const int n = (int) (seconds * fs);
    juce::AudioBuffer<float> buf (2, n);
    for (int i = 0; i < n; ++i)
        buf.setSample (0, i, input (i)), buf.setSample (1, i, input (i));
    for (int pos = 0; pos < n; pos += 512)
    {
        juce::dsp::AudioBlock<float> blk (buf);
        pedal->process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
    }
    return buf;
}

float rmsOf (const juce::AudioBuffer<float>& b, int ch, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i)
        s += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return (float) std::sqrt (s / juce::jmax (1, to - from));
}

bool allFiniteIn (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (ch, i)) || std::abs (b.getSample (ch, i)) > 50.0f)
                return false;
    return true;
}

pe::KnobValues defaultsFor (const juce::String& id)
{
    pe::KnobValues k {};
    k.fill (0.5f);
    const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
    for (size_t i = 0; i < info.knobs.size(); ++i)
        k[i] = info.knobs[i].defaultValue;
    return k;
}

/** A plucked-note test signal: 110 Hz with harmonics and a decaying envelope, every 0.5 s. */
float pluck (int i, double fs = 48000.0)
{
    const auto t = (double) i / fs;
    const auto tn = std::fmod (t, 0.5);
    const auto env = std::exp (-tn * 6.0);
    double v = 0.0;
    for (int h = 1; h <= 6; ++h)
        v += std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * h * t) / h;
    return (float) (0.25 * env * v);
}

/** Energy of x at frequency f (single-bin DFT) over a range. */
double toneMagnitude (const juce::AudioBuffer<float>& b, int ch, double f, int from, int to, double fs = 48000.0)
{
    double re = 0, im = 0;
    for (int i = from; i < to; ++i)
    {
        const auto ph = 2.0 * juce::MathConstants<double>::pi * f * i / fs;
        re += b.getSample (ch, i) * std::cos (ph);
        im += b.getSample (ch, i) * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (to - from);
}

void lovetoneTests()
{
    std::cout << "Lovetone pedals\n";
    const juce::StringArray ids { "lovetonebigcheese", "lovetonebrownsource", "lovetonemeatball",
                                  "lovetonedoppelganger", "lovetonewobulator", "lovetoneringstinger", "lovetoneflange" };
    const auto dryPluck = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    const auto dryRms = rmsOf (dryPluck, 0, 0, dryPluck.getNumSamples());

    for (auto& id : ids)
    {
        const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
        auto k = defaultsFor (id);
        const auto out = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        const auto lvl = rmsOf (out, 0, 4800, out.getNumSamples());
        const auto db = juce::Decibels::gainToDecibels (lvl / dryRms);
        check (allFiniteIn (out) && db > -18.0f && db < 14.0f, info.name + ": default level " + juce::String (db, 1) + " dB re dry");

        // every control at both ends (and every rotary position), full-scale input
        bool ok = true;
        for (size_t c = 0; c < info.knobs.size(); ++c)
        {
            const auto positions = info.knobs[c].rotaryNames.empty() ? 2 : (int) info.knobs[c].rotaryNames.size();
            for (int pos = 0; pos < positions; ++pos)
            {
                auto kk = defaultsFor (id);
                kk[c] = info.knobs[c].rotaryNames.empty() ? (float) pos : pe::rotaryValue (pos, positions);
                const auto o = runPedal (id, kk, 0.3, [] (int i) { return 0.95f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
                if (! allFiniteIn (o))
                {
                    ok = false;
                    std::cout << "        non-finite/huge with control " << info.knobs[c].name << " at " << pos << "\n";
                }
            }
        }
        check (ok, info.name + ": finite at every control extreme with a full-scale input");

        const auto start = juce::Time::getMillisecondCounterHiRes();
        runPedal (id, k, 10.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        check (ms < 2500.0, info.name + ": CPU, 10 s stereo took " + juce::String (ms, 0) + " ms (" + juce::String (ms / 100.0, 1) + "% of one core)");
    }

    {
        auto k = defaultsFor ("lovetonebigcheese");
        k[0] = 0.15f; const auto lo = runPedal ("lovetonebigcheese", k, 1.0, [] (int i) { return 0.001f * std::sin (0.05f * (float) i); });
        k[0] = 0.95f; const auto hi = runPedal ("lovetonebigcheese", k, 1.0, [] (int i) { return 0.001f * std::sin (0.05f * (float) i); });
        const auto r = juce::Decibels::gainToDecibels (rmsOf (hi, 0, 24000, 48000) / rmsOf (lo, 0, 24000, 48000));
        check (r > 3.0f, "Big Cheese: more Curds = more gain on a quiet input (" + juce::String (r, 1) + " dB)");
        k[3] = pe::rotaryValue (3, 4); // Cheese
        const auto ch = runPedal ("lovetonebigcheese", k, 1.0, [] (int i) { return 0.001f * std::sin (0.05f * (float) i); });
        const auto d = juce::Decibels::gainToDecibels (rmsOf (ch, 0, 24000, 48000) / rmsOf (hi, 0, 24000, 48000));
        check (std::abs (d) > 1.0f, "Big Cheese: Cheese mode changes the response to a quiet note (" + juce::String (d, 1) + " dB)");
    }
    {
        auto k = defaultsFor ("lovetonebrownsource");
        k[0] = 0.05f; const auto lo = runPedal ("lovetonebrownsource", k, 1.0, [] (int i) { return 0.02f * std::sin (0.1f * (float) i); });
        k[0] = 0.95f; const auto hi = runPedal ("lovetonebrownsource", k, 1.0, [] (int i) { return 0.02f * std::sin (0.1f * (float) i); });
        const auto r = juce::Decibels::gainToDecibels (rmsOf (hi, 0, 24000, 48000) / rmsOf (lo, 0, 24000, 48000));
        check (r > 6.0f, "Brown Source: more Drive = more gain (" + juce::String (r, 1) + " dB)");
    }
    {
        auto k = defaultsFor ("lovetonemeatball");
        k[5] = 0.0f; // blend fully dry
        const auto o = runPedal ("lovetonemeatball", k, 1.0, [] (int i) { return pluck (i); });
        const auto d = juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, 48000) / rmsOf (dryPluck, 0, 4800, 48000));
        check (std::abs (d) < 0.5f, "Meatball: Blend at 0 is the dry signal (" + juce::String (d, 2) + " dB)");
        // the envelope opens the low-pass: a loud note is brighter (relative to its level) than a quiet one
        auto k2 = defaultsFor ("lovetonemeatball");
        k2[0] = 0.4f;
        auto brightness = [&] (float level)
        {
            const auto b = runPedal ("lovetonemeatball", k2, 0.5, [level] (int i) { return level * std::sin (2.0f * juce::MathConstants<float>::pi * 1760.0f * (float) i / 48000.0f); });
            return toneMagnitude (b, 0, 1760.0, 12000, 24000) / level;
        };
        const auto quiet = brightness (0.002f), loud = brightness (0.3f);
        check (loud > quiet * 2.0, "Meatball: playing harder opens the filter (" + juce::String (juce::Decibels::gainToDecibels (loud / quiet), 1) + " dB more 1.76 kHz)");
    }
    {
        auto k = defaultsFor ("lovetonedoppelganger");
        k[9] = 1.0f; // Spectral: LFO off
        const auto o = runPedal ("lovetonedoppelganger", k, 2.0, [] (int i) { return 0.2f * std::sin (0.05f * (float) i); });
        const auto a = rmsOf (o, 0, 48000, 60000), b = rmsOf (o, 0, 84000, 96000);
        check (std::abs (juce::Decibels::gainToDecibels (a / b)) < 0.1f, "Doppelganger: Spectral holds the sweep still");
        k[9] = 0.0f;
        const auto sw = runPedal ("lovetonedoppelganger", k, 3.0, [] (int i) { return 0.2f * std::sin (0.12f * (float) i); });
        float mn = 1e9f, mx = 0.0f;
        for (int s = 24000; s + 2400 < sw.getNumSamples(); s += 2400)
        {
            const auto r = rmsOf (sw, 0, s, s + 2400);
            mn = juce::jmin (mn, r); mx = juce::jmax (mx, r);
        }
        check (juce::Decibels::gainToDecibels (mx / mn) > 6.0f, "Doppelganger: the LFO sweeps notches past a tone (" + juce::String (juce::Decibels::gainToDecibels (mx / mn), 1) + " dB swing)");
        k[10] = 1.0f; k[5] = 0.0f; // Vibrato with Blend at 0 = nothing left
        const auto v = runPedal ("lovetonedoppelganger", k, 0.5, [] (int i) { return 0.2f * std::sin (0.05f * (float) i); });
        check (rmsOf (v, 0, 4800, 24000) < 0.002f, "Doppelganger: Vibrato removes the dry signal");
    }
    {
        auto k = defaultsFor ("lovetonewobulator");
        k[4] = pe::rotaryValue (1, 4); // Panner
        k[2] = k[3] = 1.0f;
        const auto o = runPedal ("lovetonewobulator", k, 3.0, [] (int i) { return 0.2f * std::sin (0.05f * (float) i); });
        std::vector<double> el, er;
        for (int s = 24000; s + 480 < o.getNumSamples(); s += 480)
        {
            el.push_back (rmsOf (o, 0, s, s + 480));
            er.push_back (rmsOf (o, 1, s, s + 480));
        }
        double ml = 0, mr = 0;
        for (size_t j = 0; j < el.size(); ++j) { ml += el[j]; mr += er[j]; }
        ml /= (double) el.size(); mr /= (double) er.size();
        double corr = 0, nl = 0, nr = 0;
        for (size_t j = 0; j < el.size(); ++j)
        {
            const auto l = el[j] - ml, r = er[j] - mr;
            corr += l * r; nl += l * l; nr += r * r;
        }
        const auto c = corr / std::sqrt (nl * nr);
        check (c < -0.3, "Wobulator: Panner moves left and right in opposition (correlation " + juce::String (c, 2) + ")");
        k[6] = 0.0f; // Left footswitch off: left is dry
        const auto lOff = runPedal ("lovetonewobulator", k, 1.0, [] (int i) { return 0.2f * std::sin (0.05f * (float) i); });
        check (std::abs (rmsOf (lOff, 0, 24000, 48000) - 0.2f / std::sqrt (2.0f)) < 0.003f, "Wobulator: the Left footswitch bypasses the left side");
    }
    {
        auto k = defaultsFor ("lovetoneringstinger");
        k[9] = 1.0f; k[5] = 1.0f; // Octave, fully wet
        const auto o = runPedal ("lovetoneringstinger", k, 1.0, [] (int i) { return 0.2f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * (float) i / 48000.0f); });
        const auto f1 = toneMagnitude (o, 0, 220.0, 24000, 48000), f2 = toneMagnitude (o, 0, 440.0, 24000, 48000);
        check (f2 > 3.0 * f1, "Ring Stinger: Octave mode puts the octave above the note (" + juce::String (juce::Decibels::gainToDecibels (f2 / f1), 1) + " dB)");
        k[9] = 0.0f; k[3] = 0.0f; // Ring, Drive at zero
        const auto s = runPedal ("lovetoneringstinger", k, 0.5, [] (int i) { return 0.2f * std::sin (0.05f * (float) i); });
        check (rmsOf (s, 0, 4800, 24000) < 0.003f, "Ring Stinger: Drive at zero mutes the effect");
        auto kv = defaultsFor ("lovetoneringstinger");
        const auto a = runPedal ("lovetoneringstinger", kv, 1.0, [] (int i) { return pluck (i); });
        kv[10] = 1.0f;
        const auto b = runPedal ("lovetoneringstinger", kv, 1.0, [] (int i) { return pluck (i); });
        check (rmsOf (b, 0, 4800, 48000) > 1.5f * rmsOf (a, 0, 4800, 48000), "Ring Stinger: Volume turns it up toward the original's level");
    }
    {
        using F = pe::LovetoneFlange;
        const juce::String id = "lovetoneflange";
        auto sine = [] (float hz, float level) { return [hz, level] (int i) { return level * std::sin (2.0f * juce::MathConstants<float>::pi * hz * (float) i / 48000.0f); }; };
        auto swing = [] (const juce::AudioBuffer<float>& b, int ch, int win)
        {
            float mn = 1e9f, mx = 0.0f;
            for (int s = 24000; s + win < b.getNumSamples(); s += win)
            {
                const auto r = rmsOf (b, ch, s, s + win);
                mn = juce::jmin (mn, r); mx = juce::jmax (mx, r);
            }
            return juce::Decibels::gainToDecibels (mx / juce::jmax (1e-9f, mn));
        };

        // where Manual puts the delay (LFO depth at zero)
        juce::String ms;
        for (auto m : { 0.0, 0.25, 0.5, 0.7, 0.8, 0.9, 1.0 })
        {
            pe::lt::FlangeCircuit c;
            c.prepare (48000.0);
            pe::lt::FlangeCircuit::Controls ctl;
            ctl.manual = m;
            ctl.depth = 0.0;
            c.setControls (ctl);
            for (int i = 0; i < 48000; ++i)
                c.process (0.0);
            ms << juce::String (m, 2) << "=" << juce::String (c.currentDelayMs(), 2) << "ms ";
        }
        std::cout << "  Flange delay vs Manual: " << ms << "\n";
        std::cout << "  Flange rate range: " << pe::lt::FlangeCircuit::rateHz (0.0) << " .. " << pe::lt::FlangeCircuit::rateHz (1.0) << " Hz\n";

        auto k = defaultsFor (id);
        const auto fl = runPedal (id, k, 4.0, sine (1500.0f, 0.1f));
        const auto sw = swing (fl, 0, 1200);
        check (sw > 6.0f, "Flange: the sweep moves notches past a tone (" + juce::String (sw, 1) + " dB swing)");

        k[F::action] = 0.5f; // Action at 12:00: delay out of the mix
        const auto still = runPedal (id, k, 3.0, sine (1500.0f, 0.1f));
        check (swing (still, 0, 1200) < 0.5f, "Flange: Action at noon leaves no flanging");

        k = defaultsFor (id);
        k[F::time] = 0.0f;
        k[F::space] = 1.0f;
        k[F::rate] = 0.3f;
        const auto trem = runPedal (id, k, 4.0, sine (440.0f, 0.1f));
        const auto ts = swing (trem, 0, 480);
        check (ts > 15.0f, "Flange: Space is a deep tremolo (" + juce::String (ts, 1) + " dB swing)");

        k = defaultsFor (id);
        k[F::stereo] = 1.0f;
        k[F::action] = 0.5f;
        const auto st = runPedal (id, k, 1.0, sine (440.0f, 0.1f));
        check (rmsOf (st, 1, 24000, 48000) < 1e-4f && rmsOf (st, 0, 24000, 48000) > 0.02f,
               "Flange: in stereo the Time output is the delay path only (silent with Action at noon)");

        auto ring = [&] (float reaction)
        {
            auto kk = defaultsFor (id);
            kk[F::reaction] = reaction;
            kk[F::depth] = 0.0f;
            const auto o = runPedal (id, kk, 3.0, [] (int i) { return i < 4800 ? pluck (i) : 0.0f; });
            return rmsOf (o, 0, 96000, 144000);
        };
        const auto quiet = ring (0.5f), osc = ring (0.95f);
        check (quiet < 1e-4f && osc > 0.01f, "Flange: Reaction past 3:00 self-oscillates (" + juce::String (osc, 3) + " V rms vs "
                                                 + juce::String (quiet, 6) + " at noon)");
    }
}
} // namespace

/** Level of a steady sine through a pedal (dB re its input), measured after it settles. */
static float sineGainDb (const juce::String& id, const pe::KnobValues& k, double hz, float amp)
{
    const auto o = runPedal (id, k, 0.6, [hz, amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0); });
    return juce::Decibels::gainToDecibels ((float) toneMagnitude (o, 0, hz, 14400, 28800) / amp, -200.0f);
}

/** Share of a pedal's output energy above `hz` (dB re the total), for a 220 Hz note. */
static float highShareDb (const juce::String& id, const pe::KnobValues& k, float amp, double hz)
{
    const auto o = runPedal (id, k, 0.6, [amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
    juce::AudioBuffer<float> hp (1, o.getNumSamples());
    hp.copyFrom (0, 0, o, 0, 0, o.getNumSamples());
    // four cascaded one-pole high-passes (24 dB/oct) at hz
    const auto a = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * hz / 48000.0);
    auto* x = hp.getWritePointer (0);
    for (int pass = 0; pass < 4; ++pass)
    {
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i < hp.getNumSamples(); ++i)
        {
            const auto y = a * (py + x[i] - px);
            px = x[i];
            x[i] = py = y;
        }
    }
    return juce::Decibels::gainToDecibels (rmsOf (hp, 0, 14400, 28800) / rmsOf (o, 0, 14400, 28800), -200.0f);
}

/** chunk of chunks: every chunks-th pedal only, so the pedals can be tested side by side. */
static void classicPedalTests (int chunk = 0, int chunks = 1)
{
    std::cout << "Roger Mayer, Sola Sound, Marshall, Bixonic\n";
    const juce::StringArray ids { "rogermayeraxisfuzz", "rogermayeroctavia", "solasoundmk4hybrid",
                                  "marshallguvnor", "marshallbluesbreaker", "bixonicexpandora", "devievershoegazer", "ibanezde7",
                                  "zvexfuzzfactory", "zvexfuzzfactory7", "bossod3", "ehxdeluxememoryman", "jhsmuffuletta", "tkogoxforddrive", "ehxdoublemuff", "kloncentaur", "bosshm2", "fendergodzilla", "fendershieldsblender", "ssbsmini", "jhspackrat", "jhsbonsai", "crowtherhotcake", "fulltoneocd", "eaelongsword", "ebsvalvedrive", "ebsmultidrive", "carlmartincomplimiter", "jhsclover", "sibvaridrive", "sibechodrive", "dunlopcrybaby", "bossce1", "mxrdistortion", "dod250", "dod440", "dodgonkulator",
                                  "tech21doubledrive", "tech21bassdriver", "tech21sansamp", "hktubeman", "hkrotosphere" };
    const auto dryPluck = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    const auto dryRms = rmsOf (dryPluck, 0, 0, dryPluck.getNumSamples());

    for (int n = chunk; n < ids.size(); n += chunks)
    {
        const auto& id = ids[n];
        const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
        auto k = defaultsFor (id);
        const auto out = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        const auto lvl = rmsOf (out, 0, 4800, out.getNumSamples());
        const auto db = juce::Decibels::gainToDecibels (lvl / dryRms);
        check (allFiniteIn (out) && db > -6.0f && db < 6.0f, info.name + ": default level " + juce::String (db, 1) + " dB re dry");

        const auto silent = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
        const auto idle = rmsOf (silent, 0, 0, silent.getNumSamples());
        check (idle < 1e-3f, info.name + ": quiet with no input, default settings (" + juce::String (juce::Decibels::gainToDecibels (idle, -200.0f), 1) + " dBFS)");

        bool ok = true;
        for (size_t c = 0; c < info.knobs.size(); ++c)
        {
            const auto positions = info.knobs[c].rotaryNames.empty() ? 2 : (int) info.knobs[c].rotaryNames.size();
            for (int pos = 0; pos < positions; ++pos)
            {
                auto kk = defaultsFor (id);
                kk[c] = info.knobs[c].rotaryNames.empty() ? (float) pos : pe::rotaryValue (pos, positions);
                const auto o = runPedal (id, kk, 0.3, [] (int i) { return 0.95f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
                if (! allFiniteIn (o))
                {
                    ok = false;
                    std::cout << "        non-finite/huge with control " << info.knobs[c].name << " at " << pos << "\n";
                }
            }
        }
        check (ok, info.name + ": finite at every control extreme with a full-scale input");

        const auto start = juce::Time::getMillisecondCounterHiRes();
        runPedal (id, k, 10.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        // the Shoe Gazer is two complete circuits (two pedals in one box): twice the budget
        const auto budget = 3000.0;
        check (ms < budget, info.name + ": CPU, 10 s stereo took " + juce::String (ms, 0) + " ms (" + juce::String (ms / 100.0, 1) + "% of one core)");
    }
    if (chunk > 0)
        return;

    {
        auto show = [] (const juce::String& name, const std::vector<std::pair<juce::String, double>>& op)
        {
            juce::String line = "        " + name + " bias:";
            for (auto& [n, v] : op) line << "  " << n << " " << juce::String (v, 2) << " V";
            std::cout << line << "\n";
        };
        pe::RogerMayerAxisFuzz axis; axis.prepare (48000.0, 512, 2);
        show ("Axis Fuzz", axis.model (0).operatingPoint());
        pe::RogerMayerOctavia oct; oct.prepare (48000.0, 512, 2);
        show ("Octavia", oct.model (0).operatingPoint());
        pe::DeviEverShoegazer sg; sg.prepare (48000.0, 512, 2);
        show ("Shoe Gazer", sg.model (0).operatingPoint());
        pe::ZvexFuzzFactory ff; ff.prepare (48000.0, 512, 2);
        show ("Fuzz Factory", ff.model (0).operatingPoint());
        pe::BossOD3 od3; od3.prepare (48000.0, 512, 2);
        show ("OD-3", od3.model (0).operatingPoint());
        pe::BossHM2 hm2; hm2.prepare (48000.0, 512, 2);
        show ("HM-2", hm2.model (0).operatingPoint());
        pe::SolaSoundToneBender tb; tb.prepare (48000.0, 512, 2);
        const auto op = tb.model (0).operatingPoint();
        show ("Tone Bender", op);
        check (op[2].second > 3.5 && op[2].second < 6.0 && op[4].second > 1.2 && op[4].second < 3.5,
               "Tone Bender (hybrid): Q1/Q2 and Q3 biased near the measured MKIV voltages (4.9 V, 2.5 V)");
        auto standard = defaultsFor ("solasoundmk4hybrid");
        standard[3] = 0.0f;
        juce::AudioBuffer<float> scratch (2, 64);
        scratch.clear();
        tb.process (juce::dsp::AudioBlock<float> (scratch), standard);
        const auto ops = tb.model (0).operatingPoint();
        show ("Tone Bender standard", ops);
        check (ops[2].second > 3.5 && ops[2].second < 6.0 && ops[4].second > 1.2 && ops[4].second < 3.5,
               "Tone Bender (standard, germanium): biased near the measured MKIV voltages");
    }
    for (auto [id, knob] : { std::pair<const char*, int> { "rogermayeraxisfuzz", 0 }, { "rogermayeroctavia", 0 }, { "solasoundmk4hybrid", 0 },
                             { "marshallguvnor", 4 }, { "marshallbluesbreaker", 0 }, { "bixonicexpandora", 2 } })
    {
        juce::String line = juce::String ("        ") + id + " level vs volume:";
        for (float v : { 0.25f, 0.5f, 0.75f, 1.0f })
        {
            auto k = defaultsFor (id);
            k[(size_t) knob] = v;
            const auto o = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
            line << "  " << juce::String (v, 2) << ": " << juce::String (juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, o.getNumSamples()) / dryRms), 1);
        }
        std::cout << line << "\n";
    }

    auto quietGainRises = [] (const juce::String& id, int knob, const juce::String& what)
    {
        auto k = defaultsFor (id);
        k[(size_t) knob] = 0.1f; const auto lo = sineGainDb (id, k, 440.0, 0.002f);
        k[(size_t) knob] = 0.9f; const auto hi = sineGainDb (id, k, 440.0, 0.002f);
        check (hi - lo > 3.0f, what + " (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB on a quiet input)");
    };
    quietGainRises ("rogermayeraxisfuzz", 1, "Axis Fuzz: more Fuzz = more gain");
    quietGainRises ("rogermayeroctavia", 1, "Octavia: more Fuzz = more gain");
    quietGainRises ("solasoundmk4hybrid", 2, "Tone Bender: more Fuzz = more gain");
    quietGainRises ("marshallbluesbreaker", 2, "Bluesbreaker: more Gain = more gain");
    quietGainRises ("bixonicexpandora", 0, "Expandora: more Gain = more gain");
    {
        const juce::String sgId = "devievershoegazer";
        auto k = defaultsFor (sgId);
        k[5] = 0.0f; // Soda Meiser alone
        k[0] = 0.1f; const auto lo = sineGainDb (sgId, k, 440.0, 2e-5f);
        k[0] = 0.9f; const auto hi = sineGainDb (sgId, k, 440.0, 2e-5f);
        check (hi - lo > 3.0f, "Shoe Gazer: more SM Texture (pregain) = more gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
        k = defaultsFor (sgId);
        k[4] = 0.0f; // Torn's Peaker alone
        k[2] = 0.0f; const auto thin = sineGainDb (sgId, k, 150.0, 0.002f) - sineGainDb (sgId, k, 3000.0, 0.002f);
        k[2] = 1.0f; const auto full = sineGainDb (sgId, k, 150.0, 0.002f) - sineGainDb (sgId, k, 3000.0, 0.002f);
        check (full - thin > 6.0f, "Shoe Gazer: TP Texture adds low end (150 Hz re 3 kHz: " + juce::String (thin, 1) + " -> " + juce::String (full, 1) + " dB)");
        for (auto [sm, tp] : { std::pair { 1.0f, 0.0f }, std::pair { 0.0f, 1.0f }, std::pair { 1.0f, 1.0f } })
        {
            k = defaultsFor (sgId);
            k[4] = sm; k[5] = tp;
            const auto o = runPedal (sgId, k, 2.0, [] (int i) { return pluck (i); });
            std::cout << "        Shoe Gazer SM " << (sm > 0.5f ? "on " : "off") << " TP " << (tp > 0.5f ? "on " : "off") << ": "
                      << juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, o.getNumSamples()) / dryRms) << " dB re dry\n";
        }
        k = defaultsFor (sgId);
        k[4] = 0.0f; k[5] = 0.0f;
        const auto through = runPedal (sgId, k, 0.5, [] (int i) { return pluck (i); });
        const auto dry = runPedal ("cleanboost", [] { pe::KnobValues z {}; z.fill (0.0f); return z; }(), 0.5, [] (int i) { return pluck (i); });
        check (std::abs (rmsOf (through, 0, 0, through.getNumSamples()) / rmsOf (dry, 0, 0, dry.getNumSamples()) - 1.0f) < 0.05f,
               "Shoe Gazer: both halves off passes the guitar through");
        // the Cymru toggles each change the sound
        const auto base = runPedal (sgId, defaultsFor (sgId), 2.0, [] (int i) { return pluck (i); });
        for (auto [idx, name] : { std::pair { 6, "TP Osc" }, std::pair { 7, "Order Reverse" }, std::pair { 8, "SM Chaos" } })
        {
            k = defaultsFor (sgId);
            k[(size_t) idx] = 1.0f;
            const auto o = runPedal (sgId, k, 2.0, [] (int i) { return pluck (i); });
            double diff = 0.0, ref = 0.0;
            for (int i = 4800; i < o.getNumSamples(); ++i)
            {
                diff += juce::square ((double) o.getSample (0, i) - base.getSample (0, i));
                ref += juce::square ((double) base.getSample (0, i));
            }
            // a short pluck, then silence: does it keep going on its own?
            const auto idle = runPedal (sgId, k, 3.0, [] (int i) { return i < 4800 ? pluck (i) : 0.0f; });
            const auto changeDb = 10.0 * std::log10 (diff / ref + 1e-30);
            check (allFiniteIn (o) && changeDb > -20.0, juce::String ("Shoe Gazer: ") + name + " changes the sound (difference "
                                                            + juce::String (changeDb, 1) + " dB re signal; level "
                                                            + juce::String (juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, o.getNumSamples()) / dryRms), 1)
                                                            + " dB; idle " + juce::String (juce::Decibels::gainToDecibels (rmsOf (idle, 0, 96000, 144000), -200.0f), 1) + " dBFS 2 s after a pluck)");
        }
        // each toggle, flipped on mid-play: no audio block may come near its real-time deadline,
        // and no mode may cost much more than the default (TP Osc once took 3x the time on some samples)
        auto timeBlocks = [&] (int toggle)
        {
            auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (sgId)].create();
            pedal->prepare (48000.0, 512, 2);
            juce::AudioBuffer<float> buf (2, 512);
            auto kk = defaultsFor (sgId);
            double worst = 0.0, total = 0.0, peak = 0.0;
            for (int b = 0; b < 48000 * 6 / 512; ++b)
            {
                if (toggle >= 0)
                    kk[(size_t) toggle] = b * 512 >= 48000 ? 1.0f : 0.0f;
                for (int i = 0; i < 512; ++i)
                {
                    const auto v = pluck (b * 512 + i);
                    buf.setSample (0, i, v);
                    buf.setSample (1, i, v);
                }
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                juce::dsp::AudioBlock<float> blk (buf);
                pedal->process (blk, kk);
                const auto dt = juce::Time::getMillisecondCounterHiRes() - t0;
                worst = std::max (worst, dt);
                total += dt;
                peak = std::max (peak, (double) buf.getMagnitude (0, 0, 512));
            }
            return std::tuple { worst, total, peak };
        };
        const auto [baseWorst, baseTotal, basePeak] = timeBlocks (-1);
        juce::ignoreUnused (baseWorst, basePeak);
        const auto blockMs = 512.0 / 48.0;
        for (auto [idx, name] : { std::pair { 6, "TP Osc" }, std::pair { 7, "Order Reverse" }, std::pair { 8, "SM Chaos" } })
        {
            const auto [worst, total, peak] = timeBlocks (idx);
            check (worst < 0.6 * blockMs && total < 1.35 * baseTotal && peak < 4.0,
                   juce::String ("Shoe Gazer: ") + name + " keeps up in real time (slowest 512-sample block " + juce::String (worst, 1) + " ms of "
                       + juce::String (blockMs, 1) + "; total " + juce::String (total / baseTotal, 2) + "x default; peak " + juce::String (peak, 2) + ")");
        }
    }
    {
        auto k = defaultsFor ("rogermayeraxisfuzz");
        for (float amp : { 0.05f, 0.15f, 0.4f })
        {
            k[2] = 1.0f; const auto cut = highShareDb ("rogermayeraxisfuzz", k, amp, 5000.0);
            k[2] = 0.0f; const auto open = highShareDb ("rogermayeraxisfuzz", k, amp, 5000.0);
            std::cout << "        Axis Fuzz energy above 5 kHz, " << amp << " V note: network out " << open << " dB, in " << cut << " dB\n";
        }
        k[2] = 1.0f; const auto in = sineGainDb ("rogermayeraxisfuzz", k, 12000.0, 0.002f);
        k[2] = 0.0f; const auto out = sineGainDb ("rogermayeraxisfuzz", k, 12000.0, 0.002f);
        check (in - out > 2.0f, "Axis Fuzz: the Stock switch's 220R/1n network adds its top-end peak (12 kHz: "
                                    + juce::String (out, 1) + " -> " + juce::String (in, 1) + " dB)");
        auto t = defaultsFor ("solasoundmk4hybrid");
        t[3] = 1.0f; const auto hyb = runPedal ("solasoundmk4hybrid", t, 2.0, [] (int i) { return pluck (i); });
        t[3] = 0.0f; const auto ger = runPedal ("solasoundmk4hybrid", t, 2.0, [] (int i) { return pluck (i); });
        const auto dh = juce::Decibels::gainToDecibels (rmsOf (hyb, 0, 4800, hyb.getNumSamples()) / dryRms);
        const auto dg = juce::Decibels::gainToDecibels (rmsOf (ger, 0, 4800, ger.getNumSamples()) / dryRms);
        check (allFiniteIn (ger) && std::abs (dh - dg) < 6.0f, "Tone Bender: Standard mode works and sits near Hybrid's level ("
                                                                 + juce::String (dg, 1) + " vs " + juce::String (dh, 1) + " dB)");
    }

    {
        auto k = defaultsFor ("rogermayeroctavia");
        const auto o = runPedal ("rogermayeroctavia", k, 0.6, [] (int i) { return 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
        const auto f1 = toneMagnitude (o, 0, 220.0, 14400, 28800), f2 = toneMagnitude (o, 0, 440.0, 14400, 28800);
        check (f2 > f1, "Octavia: the octave above is stronger than the note (" + juce::String (juce::Decibels::gainToDecibels ((float) (f2 / f1)), 1) + " dB)");
        const auto a = runPedal ("rogermayeraxisfuzz", defaultsFor ("rogermayeraxisfuzz"), 0.6, [] (int i) { return 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
        const auto a1 = toneMagnitude (a, 0, 220.0, 14400, 28800), a2 = toneMagnitude (a, 0, 440.0, 14400, 28800);
        std::cout << "        (Axis Fuzz for comparison: octave " << juce::Decibels::gainToDecibels ((float) (a2 / a1)) << " dB re the note)\n";
    }

    auto bandRises = [] (const juce::String& id, int knob, double hz, float amp, const juce::String& what, pe::KnobValues base)
    {
        auto k = base;
        k[(size_t) knob] = 0.0f; const auto lo = sineGainDb (id, k, hz, amp);
        k[(size_t) knob] = 1.0f; const auto hi = sineGainDb (id, k, hz, amp);
        check (hi - lo > 3.0f, what + " (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB at " + juce::String (hz, 0) + " Hz)");
    };
    {
        auto k = defaultsFor ("marshallguvnor");
        k[0] = 0.0f; // least gain, small signal: the tone stack in its linear range
        bandRises ("marshallguvnor", 1, 80.0, 0.002f, "Guv'nor: Bass", k);
        bandRises ("marshallguvnor", 2, 700.0, 0.002f, "Guv'nor: Middle", k);
        bandRises ("marshallguvnor", 3, 5000.0, 0.002f, "Guv'nor: Treble", k);
        for (double hz : { 100.0, 400.0, 1000.0, 2500.0, 6000.0 })
            std::cout << "        Guv'nor flat-knob response " << hz << " Hz: " << sineGainDb ("marshallguvnor", k, hz, 0.002f) << " dB\n";
    }
    {
        auto k = defaultsFor ("marshallbluesbreaker");
        k[2] = 0.0f;
        bandRises ("marshallbluesbreaker", 1, 4000.0, 0.01f, "Bluesbreaker: Tone brightens", k);
        auto t = defaultsFor ("solasoundmk4hybrid");
        t[2] = 0.0f;
        t[1] = 0.0f;
        const auto lo = sineGainDb ("solasoundmk4hybrid", t, 3000.0, 0.001f) - sineGainDb ("solasoundmk4hybrid", t, 150.0, 0.001f);
        t[1] = 1.0f;
        const auto hi = sineGainDb ("solasoundmk4hybrid", t, 3000.0, 0.001f) - sineGainDb ("solasoundmk4hybrid", t, 150.0, 0.001f);
        check (hi - lo > 6.0f, "Tone Bender: Tone moves from bass to treble (3k vs 150 Hz: " + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
        auto x = defaultsFor ("bixonicexpandora");
        x[0] = 0.2f;
        bandRises ("bixonicexpandora", 1, 4000.0, 0.002f, "Expandora: Tone brightens", x);
    }
    {
        // the expander: quiet notes get less gain than loud ones (before the clipper flattens them)
        auto k = defaultsFor ("bixonicexpandora");
        k[3] = 0.0f; k[4] = 0.0f; k[0] = 0.3f; // D1, D2 both Hi
        const auto quiet = sineGainDb ("bixonicexpandora", k, 220.0, 0.0005f);
        k[3] = 1.0f; k[4] = 1.0f; // both Lo
        const auto crunch = sineGainDb ("bixonicexpandora", k, 220.0, 0.0005f);
        check (quiet > crunch, "Expandora: D1+D2 Hi has more gain than both Lo (" + juce::String (crunch, 1) + " vs " + juce::String (quiet, 1) + " dB)");
    }
    {
        // DE7: a short click, then find each echo
        const juce::String id = "ibanezde7";
        auto click = [] (int i) { return i < 96 ? 0.4f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 500.0 * i / 48000.0) : 0.0f; };
        auto echoAt = [&] (const pe::KnobValues& k, double seconds)
        {
            const auto o = runPedal (id, k, seconds, click);
            // envelope in 5 ms windows after the dry click
            int best = 0; float bestRms = 0.0f;
            for (int w = 480; w + 240 < o.getNumSamples(); w += 120)
            {
                const auto r = rmsOf (o, 0, w, w + 240);
                if (r > bestRms) { bestRms = r; best = w; }
            }
            return std::pair { (best + 120) / 48.0, bestRms };
        };
        for (auto [rangeVal, name, lo, hi] : { std::tuple { 0.0f, "S", 30.0, 160.0 }, std::tuple { 0.5f, "M", 120.0, 650.0 }, std::tuple { 1.0f, "L", 480.0, 2600.0 } })
            for (auto [t, want] : { std::pair { 0.0f, lo }, std::pair { 1.0f, hi } })
            {
                auto k = defaultsFor (id);
                k[3] = rangeVal; k[2] = t; k[1] = 0.0f; k[0] = 1.0f;
                const auto [ms, amp] = echoAt (k, hi / 1000.0 + 0.4);
                check (std::abs (ms - want) < 0.06 * want + 4.0, juce::String ("DE7: range ") + name + ", Delay Time " + juce::String (t, 0)
                                                                 + ": echo at " + juce::String (ms, 0) + " ms (want " + juce::String (want, 0) + ")");
            }
        // repeats: none with Repeat at 0, several with it up
        auto countEchoes = [&] (float rep, float modeVal)
        {
            auto k = defaultsFor (id);
            k[3] = 0.0f; k[2] = 0.5f; k[1] = rep; k[0] = 1.0f; k[4] = modeVal;
            const auto o = runPedal (id, k, 1.5, click);
            const auto period = (int) std::round (0.030 * std::pow (160.0 / 30.0, 0.5) * 48000.0);
            std::vector<float> peaks;
            for (int n = 1; n <= 8; ++n)
                peaks.push_back (rmsOf (o, 0, n * period - 240, n * period + 240));
            return peaks;
        };
        const auto none = countEchoes (0.0f, 0.0f), some = countEchoes (0.6f, 0.0f);
        check (none[2] < 0.05f * none[0] && some[2] > 0.15f * some[0],
               "DE7: Repeat adds repeats (3rd echo re 1st: " + juce::String (none[2] / none[0], 3) + " at 0, " + juce::String (some[2] / some[0], 2) + " at 6)");
        {
            // the echo stage on its own
            juce::String line = "        DE7 echo stage alone (0.1 V):";
            for (double hz : { 80.0, 150.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0 })
            {
                pe::de7::EchoStage st;
                st.prepare (192000.0);
                double acc = 0.0;
                for (int i = 0; i < 192000 / 2; ++i)
                {
                    const auto y = st.process (0.1 * std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 192000.0));
                    if (i >= 192000 / 4) acc += y * y;
                }
                line << "  " << hz << ": " << juce::String (juce::Decibels::gainToDecibels (std::sqrt (acc / (192000 / 4)) / (0.1 / std::sqrt (2.0))), 1);
            }
            std::cout << line << "\n";
        }
        // echo mode trims each repeat's bass and treble: look at the 4th echo of a pluck
        auto repeatBands = [&] (float modeVal)
        {
            auto k = defaultsFor (id);
            k[3] = 0.5f; k[2] = 0.3f; k[1] = 0.95f; k[0] = 1.0f; k[4] = modeVal;
            const auto period = (int) std::round (0.120 * std::pow (650.0 / 120.0, 0.3) * 48000.0);
            // a 50 ms burst of white noise: energy at every frequency (the test pluck stops at 660 Hz)
            std::vector<float> burst (2400);
            juce::Random rng (42);
            for (auto& v : burst)
                v = 0.03f * (2.0f * rng.nextFloat() - 1.0f); // quiet enough to stay out of the clipping diodes
            const auto o = runPedal (id, k, 5.0 * period / 48000.0 + 0.3, [&burst] (int i) { return i < 2400 ? burst[(size_t) i] : 0.0f; });
            // energy in a band (cascaded one-pole high- then low-passes), in the n-th echo's window
            auto band = [&] (int n, double loHz, double hiHz)
            {
                juce::AudioBuffer<float> f (1, o.getNumSamples());
                f.copyFrom (0, 0, o, 0, 0, o.getNumSamples());
                auto* x = f.getWritePointer (0);
                for (int pass = 0; pass < 12; ++pass)
                {
                    const bool high = pass < 6; // six poles each way, so the mids can't leak into the treble reading
                    const auto hz = high ? loHz : hiHz;
                    if (hz <= 0.0) continue;
                    const auto a1 = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * hz / 48000.0);
                    float px = 0.0f, py = 0.0f;
                    for (int i = 0; i < f.getNumSamples(); ++i)
                    {
                        const auto y = high ? a1 * (py + x[i] - px) : (1.0f - a1) * x[i] + a1 * py;
                        px = x[i];
                        x[i] = py = y;
                    }
                }
                return rmsOf (f, 0, n * period, n * period + 2400);
            };
            // treble (above 3 kHz) and bass (below 150 Hz), each relative to the mids (400-1500 Hz)
            auto treble = [&] (int n) { return band (n, 3000.0, 0.0) / band (n, 400.0, 1500.0); };
            auto bass = [&] (int n) { return band (n, 0.0, 150.0) / band (n, 400.0, 1500.0); };
            return std::tuple { treble (4) / treble (1), bass (4) / bass (1),
                                rmsOf (o, 0, 4 * period, 4 * period + 2400) / rmsOf (o, 0, period, period + 2400) };
        };
        const auto [dHi, dLo, dLevel] = repeatBands (0.0f);
        const auto [eHi, eLo, eLevel] = repeatBands (1.0f);
        auto db = [] (float r) { return juce::String (juce::Decibels::gainToDecibels (r, -200.0f), 1); };
        std::cout << "        DE7 4th repeat re 1st (re mids): treble Delay " << db (dHi) << " / Echo " << db (eHi)
                  << " dB, bass Delay " << db (dLo) << " / Echo " << db (eLo) << " dB, level Delay " << db (dLevel) << " / Echo " << db (eLevel) << " dB\n";
        check (eHi < dHi * 0.5f && eLo < dLo * 0.7f, "DE7: in Echo mode the repeats lose treble and bass faster than in Delay mode");
        // with Delay Level at 0, only the dry signal is left
        auto kDry = defaultsFor (id);
        kDry[0] = 0.0f;
        const auto dryOnly = runPedal (id, kDry, 1.0, [] (int i) { return pluck (i); });
        const auto dryRef = runPedal ("cleanboost", [] { pe::KnobValues z {}; z.fill (0.0f); return z; }(), 1.0, [] (int i) { return pluck (i); });
        check (std::abs (rmsOf (dryOnly, 0, 0, 48000) / rmsOf (dryRef, 0, 0, 48000) - 1.0f) < 0.05f, "DE7: Delay Level at 0 leaves just the dry guitar");

        // ---- added features ----
        // runs the DE7 at 48 kHz in stereo with knobs that may change block by block
        auto runDE7 = [] (std::function<pe::KnobValues (double)> knobsAt, double seconds, std::function<float (int)> input,
                          double bpm = 120.0, int channels = 2)
        {
            pe::IbanezDE7 pedal;
            pedal.prepare (48000.0, 512, 2);
            pedal.setTempo (bpm);
            const int n = (int) (seconds * 48000.0);
            juce::AudioBuffer<float> buf (channels, n);
            for (int i = 0; i < n; ++i)
                for (int ch = 0; ch < channels; ++ch)
                    buf.setSample (ch, i, input (i));
            for (int pos = 0; pos < n; pos += 512)
            {
                juce::dsp::AudioBlock<float> blk (buf);
                pedal.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), knobsAt (pos / 48000.0));
            }
            return buf;
        };
        auto zeroCrossingHz = [] (const juce::AudioBuffer<float>& b, int ch, double from, double to)
        {
            int crossings = 0;
            const int a = (int) (from * 48000.0), e = (int) (to * 48000.0);
            for (int i = a + 1; i < e; ++i)
                if ((b.getSample (ch, i - 1) < 0.0f) != (b.getSample (ch, i) < 0.0f))
                    ++crossings;
            return crossings / 2.0 / (to - from);
        };
        auto firstEcho = [] (const juce::AudioBuffer<float>& b, int ch, double fromSec, double toSec)
        {
            int best = 0; float bestRms = 0.0f;
            for (int w = (int) (fromSec * 48000); w + 240 < juce::jmin (b.getNumSamples(), (int) (toSec * 48000)); w += 48)
            {
                const auto r = rmsOf (b, ch, w, w + 240);
                if (r > bestRms) { bestRms = r; best = w; }
            }
            return (best + 120) / 48.0;
        };

        {
            // why it clicked: maxed-out repeats ran into the hard clamp in front of the codec, and the
            // sharp dip that made went round the loop with every repeat. Measure the sharpest kink
            // (second difference at 48 kHz) once the repeats have built up.
            auto sharpest = [] (bool legacy)
            {
                const double fs = 192000.0;
                pe::de7::DE7Line line;
                line.legacyLoop = legacy;
                line.prepare (fs);
                pe::de7::LineParams p;
                p.lagBits = 65536.0;
                p.clockHz = 65536.0 / (0.12 * std::pow (650.0 / 120.0, 0.3));
                p.feedback = 1.02;
                line.setParams (p);
                line.reset();
                double last = 0.0, peak = 0.0, worst = 0.0;
                std::array<double, 3> h {};
                for (int i = 0; i < (int) (fs * 12.0); ++i)
                {
                    const auto in = i < (int) (fs * 2.0) ? (double) pluck (i / 4) : 0.0;
                    const auto y = line.process (in, last, line);
                    last = y;
                    if (i % 4 != 0) continue;
                    h = { h[1], h[2], y };
                    if (i >= (int) (fs * 4.0))
                    {
                        worst = std::max (worst, std::abs (h[2] - 2.0 * h[1] + h[0]));
                        peak = std::max (peak, std::abs (y));
                    }
                }
                return std::pair { worst, peak };
            };
            const auto [oldKink, oldPeak] = sharpest (true);
            const auto [newKink, newPeak] = sharpest (false);
            check (newKink < 0.4 * oldKink && newPeak < 0.6 * oldPeak,
                   "DE7: maxed-out repeats without the recirculating clicks (sharpest kink " + juce::String (oldKink, 3) + " before, " + juce::String (newKink, 3)
                       + " now; peak " + juce::String (oldPeak, 2) + " V before, " + juce::String (newPeak, 2) + " V now)");
        }
        {
            // the limiter: Repeat full, a few plucks, then let it self-oscillate
            auto k = defaultsFor (id);
            k[1] = 1.0f; k[0] = 1.0f; k[2] = 0.3f;
            const auto o = runDE7 ([k] (double) { return k; }, 14.0, [] (int i) { return i < 48000 ? pluck (i) : 0.0f; });
            const auto mid = rmsOf (o, 0, 6 * 48000, 8 * 48000), late = rmsOf (o, 0, 12 * 48000, 14 * 48000);
            const auto peak = o.getMagnitude (0, 2 * 48000, 12 * 48000);
            check (peak < 1.0f && late > 0.01f && std::abs (juce::Decibels::gainToDecibels (late / mid)) < 3.0f,
                   "DE7: with Repeat full the repeats self-oscillate at a steady level (peak " + juce::String (peak, 2) + " V; "
                       + juce::String (juce::Decibels::gainToDecibels (late / mid), 1) + " dB drift from 7 s to 13 s)");
        }
        {
            // Infinite: switched on after a pluck, the loop neither fades nor grows, and new playing isn't added
            auto k = defaultsFor (id);
            k[1] = 0.4f; k[0] = 1.0f; k[2] = 0.3f;
            auto knobsAt = [k] (double t) { auto kk = k; kk[5] = t >= 0.6 ? 1.0f : 0.0f; return kk; };
            const auto o = runDE7 (knobsAt, 20.0, [] (int i) { return i < 14400 ? pluck (i) : 0.0f; });
            const auto early = rmsOf (o, 0, 2 * 48000, 4 * 48000), late = rmsOf (o, 0, 18 * 48000, 20 * 48000);
            const auto withNewNote = runDE7 (knobsAt, 6.0, [] (int i) { return i < 14400 || (i > 3 * 48000 && i < 3 * 48000 + 14400) ? pluck (i) : 0.0f; });
            const auto after = rmsOf (withNewNote, 0, (int) (4.0 * 48000), (int) (6.0 * 48000));
            const auto before = rmsOf (o, 0, (int) (4.0 * 48000), (int) (6.0 * 48000));
            check (early > 0.005f && std::abs (juce::Decibels::gainToDecibels (late / early)) < 1.0f && std::abs (juce::Decibels::gainToDecibels (after / before)) < 0.5f,
                   "DE7: Infinite repeats forever at the same level (" + juce::String (juce::Decibels::gainToDecibels (late / early), 2) + " dB from 3 s to 19 s; a note played later changes the loop by "
                       + juce::String (juce::Decibels::gainToDecibels (after / before), 2) + " dB)");
        }
        {
            // Infinite + Add: a second note played into the loop stays there, and the loop holds
            // its level afterwards; while you play, each re-recorded pass loses or gains little
            auto k = defaultsFor (id);
            k[1] = 0.4f; k[0] = 1.0f; k[2] = 0.3f;
            auto knobsAt = [k] (bool addOn, float timeKnob = 0.3f, float rangeKnob = 0.5f)
            {
                return [k, addOn, timeKnob, rangeKnob] (double t) { auto kk = k; kk[5] = t >= 0.6 ? 1.0f : 0.0f; kk[8] = addOn ? 1.0f : 0.0f; kk[2] = timeKnob; kk[3] = rangeKnob; return kk; };
            };
            auto twoNotes = [] (int i) { return i < 14400 || (i >= 2 * 48000 && i < 2 * 48000 + 14400) ? pluck (i) : 0.0f; };
            const auto with = runDE7 (knobsAt (true), 16.0, twoNotes);
            const auto without = runDE7 (knobsAt (false), 6.0, twoNotes);
            const auto withLoop = rmsOf (with, 0, 4 * 48000, 6 * 48000), withoutLoop = rmsOf (without, 0, 4 * 48000, 6 * 48000);
            const auto late = rmsOf (with, 0, 14 * 48000, 16 * 48000);
            // ageing: hold a loop, then "play" a faint 30 Hz hum (just enough to keep it recording) for 5 s
            auto ageing = [&] (float timeKnob, float rangeKnob, double delaySeconds)
            {
            // a hum that flips polarity every pass, so it cancels in the loop instead of piling up
            const auto humHz = (std::round (30.0 * delaySeconds) + 0.5) / delaySeconds;
            const auto hum = runDE7 (knobsAt (true, timeKnob, rangeKnob), 8.0, [humHz] (int i) { return i < 14400 ? pluck (i) : (i >= 2 * 48000 && i < 7 * 48000 ? 0.005f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * humHz * i / 48000.0) : 0.0f); });
            const auto passes = 5.0 / delaySeconds;
            juce::AudioBuffer<float> loopOnly (hum);
            {
                // keep what's above 80 Hz: the guitar loop, not the recorded hum
                auto* x = loopOnly.getWritePointer (0);
                const auto a1 = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 80.0 / 48000.0);
                for (int pass = 0; pass < 6; ++pass)
                {
                    float px = 0.0f, py = 0.0f;
                    for (int i = 0; i < loopOnly.getNumSamples(); ++i) { const auto y = a1 * (py + x[i] - px); px = x[i]; x[i] = py = y; }
                }
            }
            return juce::Decibels::gainToDecibels (rmsOf (loopOnly, 0, (int) (7.2 * 48000), 8 * 48000) / rmsOf (loopOnly, 0, (int) (1.2 * 48000), 2 * 48000)) / passes;
            };
            const auto perPass = ageing (0.3f, 0.5f, 0.12 * std::pow (650.0 / 120.0, 0.3));
            const auto perPassShort = ageing (0.8f, 0.0f, 0.03 * std::pow (160.0 / 30.0, 0.8));
            const auto perPassLong = ageing (0.0f, 1.0f, 0.48);
            std::cout << "        DE7 Add, loop change per re-recorded pass: M " << perPass << " dB, S (115 ms) " << perPassShort << " dB, L (480 ms) " << perPassLong << " dB\n";
            check (withLoop > 1.2f * withoutLoop && std::abs (juce::Decibels::gainToDecibels (late / withLoop)) < 1.0f && std::abs (perPass) < 0.15 && std::abs (perPassShort) < 0.15 && std::abs (perPassLong) < 0.15,
                   "DE7: Infinite + Add records new playing into the loop (+" + juce::String (juce::Decibels::gainToDecibels (withLoop / withoutLoop), 1)
                       + " dB vs without Add), then holds (" + juce::String (juce::Decibels::gainToDecibels (late / withLoop), 2) + " dB over 10 s); "
                       + juce::String (perPass, 3) + " dB per pass while playing");
        }
        {
            // Range changes bend what's repeating: a 440 Hz tone, then switch range with it still in memory
            auto k = defaultsFor (id);
            k[1] = 0.0f; k[0] = 1.0f; k[2] = 0.3f; k[3] = 0.5f;
            auto tone = [] (int i) { return i < 48000 ? 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / 48000.0) : 0.0f; };
            const auto down = runDE7 ([k] (double t) { auto kk = k; kk[3] = t >= 1.0 ? 1.0f : 0.5f; return kk; }, 2.0, tone);
            const auto up = runDE7 ([k] (double t) { auto kk = k; kk[3] = t >= 1.0 ? 0.0f : 0.5f; return kk; }, 1.2, tone);
            const auto downHz = zeroCrossingHz (down, 0, 1.03, 1.2), upHz = zeroCrossingHz (up, 0, 1.012, 1.035);
            check (downHz < 300.0 && upHz > 600.0, "DE7: switching Range bends the repeats (M to L: " + juce::String (downHz, 0) + " Hz, M to S: "
                                                       + juce::String (upHz, 0) + " Hz, from 440 Hz)");
            // and once the glide is over the new range's delay is in place, at the right pitch
            auto lateClick = [] (int i) { return i >= 3 * 48000 && i < 3 * 48000 + 96 ? 0.4f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 500.0 * (i - 3 * 48000) / 48000.0) : 0.0f; };
            const auto settledRun = runDE7 ([k] (double t) { auto kk = k; kk[3] = t >= 0.5 ? 1.0f : 0.5f; return kk; }, 4.2, lateClick);
            const auto want = 480.0 * std::pow (2600.0 / 480.0, 0.3);
            const auto got = firstEcho (settledRun, 0, 3.05, 4.2) - 3000.0;
            auto toneAfter = [&] (double rangeVal)
            {
                auto kk = k; kk[3] = 0.5f;
                return runDE7 ([kk, rangeVal] (double t) { auto k2 = kk; k2[3] = t >= 0.3 ? (float) rangeVal : 0.5f; return k2; }, 6.0,
                               [] (int i) { return i >= 4 * 48000 && i < 5 * 48000 ? 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / 48000.0) : 0.0f; });
            };
            const auto t2 = toneAfter (0.0);
            check (std::abs (got - want) < 0.03 * want && std::abs (zeroCrossingHz (t2, 0, 5.005, 5.045) - 440.0) < 15.0,
                   "DE7: after the glide the new delay is exact (" + juce::String (got, 0) + " ms, want " + juce::String (want, 0) + ") and notes play at pitch ("
                       + juce::String (zeroCrossingHz (t2, 0, 5.005, 5.045), 0) + " Hz)");
        }
        {
            // Ping-Pong: first repeat on the left, second on the right, third on the left
            auto k = defaultsFor (id);
            k[1] = 0.6f; k[0] = 1.0f; k[2] = 0.0f; k[3] = 0.5f; k[6] = 1.0f;
            const auto o = runDE7 ([k] (double) { return k; }, 0.5, click);
            auto at = [&] (int ch, double ms) { const auto c = (int) (ms * 48.0); return rmsOf (o, ch, c - 480, c + 480); };
            const auto d = 120.0;
            const bool bounces = at (0, d) > 8.0f * at (1, d) && at (1, 2 * d) > 8.0f * at (0, 2 * d) && at (0, 3 * d) > 8.0f * at (1, 3 * d);
            const auto mono = runDE7 ([k] (double) { return k; }, 0.5, click, 120.0, 1);
            auto atMono = [&] (double ms) { const auto c = (int) (ms * 48.0); return rmsOf (mono, 0, c - 480, c + 480); };
            check (bounces && atMono (d) > 0.01f && atMono (2 * d) > 0.01f,
                   "DE7: Ping-Pong bounces left, right, left (L/R at 1st repeat " + juce::String (juce::Decibels::gainToDecibels (at (0, d) / at (1, d)), 0)
                       + " dB, 2nd " + juce::String (juce::Decibels::gainToDecibels (at (0, 2 * d) / at (1, 2 * d)), 0) + " dB); on a mono output both repeats are heard");
        }
        {
            // Sync: the delay follows the tempo
            const auto n = (int) pe::de7::syncNames.size();
            for (auto [idx, bpm, wantMs] : { std::tuple { 3, 120.0, 500.0 }, std::tuple { 5, 120.0, 375.0 }, std::tuple { 6, 90.0, 333.3 }, std::tuple { 8, 140.0, 107.1 }, std::tuple { 1, 60.0, 2000.0 } })
            {
                auto k = defaultsFor (id);
                k[1] = 0.0f; k[0] = 1.0f; k[7] = pe::rotaryValue (idx, n);
                const auto o = runDE7 ([k] (double) { return k; }, wantMs / 1000.0 + 0.3, click, bpm);
                const auto got = firstEcho (o, 0, 0.02, wantMs / 1000.0 + 0.3);
                check (std::abs (got - wantMs) < 0.02 * wantMs + 3.0, "DE7: Sync " + pe::de7::syncNames[(size_t) idx] + " at " + juce::String (bpm, 0)
                                                                         + " bpm: echo at " + juce::String (got, 0) + " ms (want " + juce::String (wantMs, 0) + ")");
            }
        }
    }
}

static void fuzzFactoryTests()
{
    std::cout << "ZVEX Fuzz Factory\n";
    using K = pe::zv::FuzzFactoryModel<true>::Knob;
    const juce::String ff = "zvexfuzzfactory", ff7 = "zvexfuzzfactory7";
    auto idleDb = [] (const juce::String& id, const pe::KnobValues& k)
    {
        const auto o = runPedal (id, k, 1.0, [] (int i) { return i < 2400 ? 0.3f * (float) std::sin (0.05 * i) : 0.0f; });
        return juce::Decibels::gainToDecibels (rmsOf (o, 0, 24000, o.getNumSamples()), -200.0f);
    };

    // Gate: turning it right squelches what follows the note
    {
        auto k = defaultsFor (ff);
        k[K::gate] = 0.0f; const auto open = sineGainDb (ff, k, 440.0, 0.003f);
        k[K::gate] = 1.0f; const auto shut = sineGainDb (ff, k, 440.0, 0.003f);
        check (open - shut > 10.0f, "Fuzz Factory: Gate right squelches quiet signals (" + juce::String (open, 1) + " -> " + juce::String (shut, 1) + " dB)");
    }
    // Drive adds gain, and means nothing with Comp fully right
    {
        auto k = defaultsFor (ff);
        k[K::comp] = 0.0f;
        k[K::drive] = 0.0f; const auto lo = sineGainDb (ff, k, 440.0, 0.002f);
        k[K::drive] = 1.0f; const auto hi = sineGainDb (ff, k, 440.0, 0.002f);
        check (hi - lo > 6.0f, "Fuzz Factory: more Drive = more gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
        k[K::comp] = 1.0f;
        k[K::drive] = 0.0f; const auto a = sineGainDb (ff, k, 440.0, 0.002f);
        k[K::drive] = 1.0f; const auto b = sineGainDb (ff, k, 440.0, 0.002f);
        check (std::abs (a - b) < 0.5f, "Fuzz Factory: Drive does nothing with Comp fully right (" + juce::String (a, 1) + " vs " + juce::String (b, 1) + " dB)");
    }
    // Low Stab is soft and squishy: quieter, less gain
    {
        auto k = defaultsFor (ff);
        const auto full = sineGainDb (ff, k, 440.0, 0.002f);
        k[K::stab] = 0.2f;
        const auto low = sineGainDb (ff, k, 440.0, 0.002f);
        check (full - low > 3.0f, "Fuzz Factory: low Stab starves the circuit (" + juce::String (full, 1) + " -> " + juce::String (low, 1) + " dB)");
    }
    // FF7 at Subs 5 with the tone off is the Fuzz Factory
    {
        const auto a = runPedal (ff, defaultsFor (ff), 1.0, [] (int i) { return pluck (i); });
        const auto b = runPedal (ff7, defaultsFor (ff7), 1.0, [] (int i) { return pluck (i); });
        double diff = 0.0;
        for (int i = 0; i < a.getNumSamples(); ++i)
            diff = std::max (diff, (double) std::abs (a.getSample (0, i) - b.getSample (0, i)));
        check (diff < 1e-4, "Fuzz Factory 7: Subs 5, tone off = the original Fuzz Factory (max diff " + juce::String (diff, 6) + ")");
    }
    // Subs: fatter to the left, thinner to the right
    {
        auto k = defaultsFor (ff7);
        auto bass = [&] (int pos) { k[K::subs] = pe::rotaryValue (pos, 9); return sineGainDb (ff7, k, 30.0, 0.002f) - sineGainDb (ff7, k, 1000.0, 0.002f); };
        juce::String line = "        Subs, 30 Hz re 1 kHz:";
        std::array<float, 9> b {};
        for (int pos = 0; pos < 9; ++pos) { b[(size_t) pos] = bass (pos); line << "  " << juce::String (b[(size_t) pos], 1); }
        std::cout << line << "\n";
        check (b[0] - b[8] > 12.0f && b[0] >= b[4] && b[4] >= b[8], "Fuzz Factory 7: Subs fatter to the left, thinner to the right");
    }
    // Tone: only with its footswitch on; turned down it rolls off the top
    {
        auto k = defaultsFor (ff7);
        k[K::tone] = 0.0f;
        const auto off = highShareDb (ff7, k, 0.1f, 3000.0);
        k[K::toneOn] = 1.0f;
        const auto dark = highShareDb (ff7, k, 0.1f, 3000.0);
        k[K::tone] = 1.0f;
        const auto open = highShareDb (ff7, k, 0.1f, 3000.0);
        check (off - dark > 10.0f && open - dark > 6.0f, "Fuzz Factory 7: Tone rolls off highs when switched on (energy above 3 kHz: off "
               + juce::String (off, 1) + ", tone 0 " + juce::String (dark, 1) + ", tone 10 " + juce::String (open, 1) + " dB)");
    }
    // Squeals: map which settings keep sounding with no input
    {
        int squeals = 0, total = 0;
        for (float stab : { 0.2f, 0.5f, 1.0f })
        {
            juce::String line = "        idle dBFS, Stab " + juce::String (stab, 1) + " (rows Comp 0/.5/1, cols Gate 0/.5/1, Drive 1):";
            for (float comp : { 0.0f, 0.5f, 1.0f })
            {
                line << " |";
                for (float gate : { 0.0f, 0.5f, 1.0f })
                {
                    auto k = defaultsFor (ff);
                    k[K::stab] = stab; k[K::comp] = comp; k[K::gate] = gate;
                    const auto db = idleDb (ff, k);
                    line << " " << juce::String (db, 0);
                    ++total;
                    squeals += db > -40.0f;
                }
            }
            std::cout << line << "\n";
        }
        check (squeals > 0 && squeals < total, "Fuzz Factory: some settings squeal on their own, others are quiet (" + juce::String (squeals) + " of " + juce::String (total) + ")");
    }
}

static void muffulettaTests()
{
    std::cout << "JHS Muffuletta\n";
    using K = pe::muff::Model::Knob;
    const juce::String id = "jhsmuffuletta";
    const auto& names = pe::muff::modeNames();
    auto inMode = [&] (int m) { auto k = defaultsFor (id); k[K::mode] = pe::rotaryValue (m, pe::muff::numModes); return k; };

    // bias: every transistor sits in its active region, the op-amp references where the dividers put them
    {
        pe::JHSMuffuletta p; p.prepare (48000.0, 512, 2);
        for (int m = 0; m < pe::muff::numModes; ++m)
        {
            const auto op = p.model (0).operatingPoint (m);
            juce::String line = "        " + names[(size_t) m] + " bias:";
            bool ok = true;
            for (auto& [n, v] : op)
            {
                line << "  " << n << " " << juce::String (v, 2);
                if (n.endsWith (" C") || n.startsWith ("IC")) ok &= v > 2.0 && v < 8.0;
            }
            std::cout << line << "\n";
            check (ok, "Muffuletta " + names[(size_t) m] + ": collectors / op-amp outputs biased between 2 and 8 V");
        }
        const auto op = p.model (0).operatingPoint (pe::muff::opAmp);
        check (std::abs (op[0].second - 4.5) < 0.1 && std::abs (op[1].second - 4.95) < 0.1, "Muffuletta Op-Amp: references at 4.5 V and 4.95 V");
    }

    const auto dryPluck = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    const auto dryRms = rmsOf (dryPluck, 0, 0, dryPluck.getNumSamples());
    std::vector<juce::AudioBuffer<float>> plucks;
    for (int m = 0; m < pe::muff::numModes; ++m)
    {
        const auto& nm = names[(size_t) m];
        auto k = inMode (m);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto o = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        plucks.push_back (o);
        const auto db = juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, o.getNumSamples()) / dryRms);
        check (allFiniteIn (o) && db > -10.0f && db < 10.0f, "Muffuletta " + nm + ": default level " + juce::String (db, 1) + " dB re dry");
        check (ms < 800.0, "Muffuletta " + nm + ": CPU, 2 s stereo took " + juce::String (ms, 0) + " ms");

        // Sustain adds gain (small signal)
        auto kk = k;
        kk[K::sustain] = 0.2f; const auto lo = sineGainDb (id, kk, 440.0, 0.0002f);
        kk[K::sustain] = 1.0f; const auto hi = sineGainDb (id, kk, 440.0, 0.0002f);
        check (hi - lo > 6.0f, "Muffuletta " + nm + ": more Sustain = more gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");

        // Tone: right is brighter
        kk = k;
        kk[K::tone] = 0.0f; const auto dark = highShareDb (id, kk, 0.1f, 3000.0);
        kk[K::tone] = 1.0f; const auto bright = highShareDb (id, kk, 0.1f, 3000.0);
        check (bright - dark > 6.0f, "Muffuletta " + nm + ": Tone right is brighter (energy above 3 kHz " + juce::String (dark, 1) + " -> " + juce::String (bright, 1) + " dB)");

        // small-signal response at noon tone, for the listening notes
        kk = k; kk[K::sustain] = 0.5f;
        juce::String line = "        " + nm + " response at noon (dB re 1 kHz):";
        const auto ref = sineGainDb (id, kk, 1000.0, 0.0005f);
        for (double hz : { 100.0, 250.0, 500.0, 2000.0, 4000.0 })
            line << "  " << juce::String ((int) hz) << " Hz " << juce::String (sineGainDb (id, kk, hz, 0.0005f) - ref, 1);
        std::cout << line << "\n";

        const auto silent = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
        const auto idle = rmsOf (silent, 0, 0, silent.getNumSamples());
        {
            // zero crossings in the last 0.25 s: a steady tone means the circuit oscillates
            int zc = 0;
            for (int i = 12001; i < silent.getNumSamples(); ++i)
                zc += (silent.getSample (0, i - 1) < 0.0f) != (silent.getSample (0, i) < 0.0f);
            check (idle < 1e-3f, "Muffuletta " + nm + ": quiet with no input (" + juce::String (juce::Decibels::gainToDecibels (idle, -200.0f), 1)
                                   + " dBFS, ~" + juce::String (zc * 2) + " Hz)");
        }
    }
    // the modes are different circuits
    {
        double minDiff = 1e9;
        for (size_t a = 0; a < plucks.size(); ++a)
            for (size_t b = a + 1; b < plucks.size(); ++b)
            {
                double d = 0.0, e = 0.0;
                for (int i = 4800; i < plucks[a].getNumSamples(); ++i)
                {
                    const auto x = plucks[a].getSample (0, i), y = plucks[b].getSample (0, i);
                    d += (x - y) * (x - y); e += x * x + y * y;
                }
                // Russian (V8) and Civil War (V7) are the same circuit bar 470p vs 500p caps (Kit Rae's traces)
                if (! (a == pe::muff::russian && b == pe::muff::civilWar))
                    minDiff = std::min (minDiff, d / e);
                else
                    std::cout << "        Russian vs Civil War relative difference " << juce::String (d / e, 4) << "\n";
            }
        check (minDiff > 0.01, "Muffuletta: the modes sound different (Russian/Civil War aside; smallest relative difference " + juce::String (minDiff, 3) + ")");
    }
    // turning the mode rotary while playing stays clean
    {
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        pedal->prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> buf (2, 512);
        bool ok = true;
        for (int blk = 0; blk < 600; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                const auto v = 0.4f * (float) std::sin (0.05 * (blk * 512 + i));
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            const auto k = inMode ((blk / 25) % pe::muff::numModes);
            pedal->process (juce::dsp::AudioBlock<float> (buf), k);
            ok &= allFiniteIn (buf);
        }
        check (ok, "Muffuletta: switching modes while playing stays finite");
    }
    // boards saved when the rotary had six modes keep their mode; new ones round-trip
    {
        PedalProcessor p;
        p.addPedal (pe::findPedalType (id));
        auto* mode = p.apvts.getParameter ("s1_k4");
        bool oldOk = true, newOk = true;
        for (int m = 0; m < pe::muff::numModes; ++m)
        {
            mode->setValueNotifyingHost (pe::rotaryValue (m, pe::muff::numModes));
            auto xml = p.createStateXml();
            mode->setValueNotifyingHost (0.0f);
            p.applyStateXml (*xml);
            newOk &= mode->getCurrentValueAsText() == names[(size_t) m];
            if (m < 6)
            {
                xml->getChildByName ("Chain")->getChildByName ("Pedal")->removeAttribute ("k4_positions");
                xml->getChildByAttribute ("id", "s1_k4")->setAttribute ("value", pe::rotaryValue (m, 6));
                p.applyStateXml (*xml);
                oldOk &= mode->getCurrentValueAsText() == names[(size_t) m];
            }
        }
        check (newOk, "Muffuletta: every mode survives save and load");
        check (oldOk, "Muffuletta: boards saved with six modes load on the same mode");
    }
}

static void doubleMuffTests()
{
    std::cout << "EHX Double Muff\n";
    using K = pe::dmuff::Model::Knob;
    const juce::String id = "ehxdoublemuff";
    auto withMode = [&] (bool dbl) { auto k = defaultsFor (id); k[K::doubleMode] = dbl ? 1.0f : 0.0f; return k; };

    {
        pe::EHXDoubleMuff p; p.prepare (48000.0, 512, 2);
        juce::String line = "        bias:";
        bool ok = true;
        for (auto& [n, v] : p.model (0).operatingPoint())
        {
            line << "  " << n << " " << juce::String (v, 2);
            if (n.endsWith ("Q2 C")) ok &= v > 3.0 && v < 8.0;
            if (n.endsWith ("Q1 C")) ok &= v > 1.0 && v < 3.0;
        }
        std::cout << line << "\n";
        check (ok, "Double Muff: Q1 collectors 1-3 V, Q2 collectors 3-8 V (GGG chart: 1.7 / 5.4 V)");
    }

    const auto dryPluck = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    const auto dryRms = rmsOf (dryPluck, 0, 0, dryPluck.getNumSamples());
    std::array<juce::AudioBuffer<float>, 2> outs;
    for (int m = 0; m < 2; ++m)
    {
        const juce::String nm = m == 1 ? "Double" : "Single";
        const auto k = withMode (m == 1);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto o = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        outs[(size_t) m] = o;
        const auto db = juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, o.getNumSamples()) / dryRms);
        check (allFiniteIn (o) && db > -12.0f && db < 12.0f, "Double Muff " + nm + ": default level " + juce::String (db, 1) + " dB re dry");
        check (ms < 800.0, "Double Muff " + nm + ": CPU, 2 s stereo took " + juce::String (ms, 0) + " ms");

        auto kk = k;
        kk[K::muff1] = 0.3f; const auto lo = sineGainDb (id, kk, 440.0, 0.0002f);
        kk[K::muff1] = 1.0f; const auto hi = sineGainDb (id, kk, 440.0, 0.0002f);
        check (hi - lo > 10.0f, "Double Muff " + nm + ": Muff 1 raises the output (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");

        juce::String line = "        " + nm + " small-signal response (dB re 1 kHz):";
        const auto ref = sineGainDb (id, k, 1000.0, 0.00005f);
        for (double hz : { 50.0, 100.0, 250.0, 500.0, 2000.0, 5000.0 })
            line << "  " << juce::String ((int) hz) << " Hz " << juce::String (sineGainDb (id, k, hz, 0.00005f) - ref, 1);
        std::cout << line << "  | 1 kHz gain " << juce::String (ref, 1) << " dB\n";

        const auto silent = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
        const auto idle = rmsOf (silent, 0, 0, silent.getNumSamples());
        check (idle < 1e-3f, "Double Muff " + nm + ": quiet with no input (" + juce::String (juce::Decibels::gainToDecibels (idle, -200.0f), 1) + " dBFS)");
    }
    {
        // Muff 2 only matters in Double mode, where more of it drives the second Muff harder
        auto k = withMode (false);
        k[K::muff2] = 0.1f; const auto a = sineGainDb (id, k, 440.0, 0.0002f);
        k[K::muff2] = 1.0f; const auto b = sineGainDb (id, k, 440.0, 0.0002f);
        check (std::abs (a - b) < 0.05f, "Double Muff Single: Muff 2 does nothing (" + juce::String (a, 2) + " vs " + juce::String (b, 2) + " dB)");
        k = withMode (true);
        k[K::muff2] = 0.1f; const auto c = sineGainDb (id, k, 440.0, 0.00002f);
        k[K::muff2] = 0.6f; const auto d = sineGainDb (id, k, 440.0, 0.00002f);
        check (d - c > 6.0f, "Double Muff Double: Muff 2 drives the second Muff harder (" + juce::String (c, 1) + " -> " + juce::String (d, 1) + " dB)");

        // the second Muff loads MUFF 2's wiper (its input is held near virtual ground), so Double adds
        // ~12 dB of small-signal gain, and clips a second time
        const auto single = sineGainDb (id, withMode (false), 440.0, 0.00002f);
        const auto dbl = sineGainDb (id, withMode (true), 440.0, 0.00002f);
        check (dbl - single > 8.0f, "Double Muff: Double has more gain than Single (" + juce::String (single, 1) + " vs " + juce::String (dbl, 1) + " dB, small signal)");
        auto thd = [&] (bool d)
        {
            const auto o = runPedal (id, withMode (d), 0.6, [] (int i) { return 0.01f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
            const auto f = toneMagnitude (o, 0, 220.0, 14400, 28800);
            const auto all = rmsOf (o, 0, 14400, 28800) * std::sqrt (2.0);
            return juce::Decibels::gainToDecibels ((float) (std::sqrt (std::max (0.0, all * all - f * f)) / f), -200.0f);
        };
        const auto ts = thd (false), td = thd (true);
        check (td > ts + 3.0f, "Double Muff: Double distorts more (harmonics re fundamental " + juce::String (ts, 1) + " -> " + juce::String (td, 1) + " dB, 10 mV 220 Hz)");
    }
    {
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        pedal->prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> buf (2, 512);
        bool ok = true;
        for (int blk = 0; blk < 300; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                const auto v = 0.4f * (float) std::sin (0.05 * (blk * 512 + i));
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            pedal->process (juce::dsp::AudioBlock<float> (buf), withMode ((blk / 25) % 2 == 0));
            ok &= allFiniteIn (buf);
        }
        check (ok, "Double Muff: flipping Single/Double while playing stays finite");
    }
    // oversampling: CPU and aliasing (non-harmonic energy on a loud high E, Double, both knobs up)
    for (int stages : { 2, 1, 0 })
    {
        const double fs = 44100.0;
        pe::EHXDoubleMuff pedal;
        pedal.setOversamplingStages (stages);
        pedal.prepare (fs, 512, 2);
        auto k = withMode (true);
        k[K::muff1] = 0.75f; k[K::muff2] = 1.0f;
        const auto f0 = 1318.5;
        const int n = (int) (2.0 * fs);
        juce::AudioBuffer<float> b (2, n);
        for (int i = 0; i < n; ++i)
        {
            const auto v = 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * f0 * i / fs);
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (int pos = 0; pos < n; pos += 512)
        {
            juce::dsp::AudioBlock<float> blk (b);
            pedal.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
        }
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        double total = 0.0, harmonics = 0.0;
        const int a = (int) fs, e = n;
        for (int i = a; i < e; ++i) total += juce::square ((double) b.getSample (0, i));
        total /= (double) (e - a);
        for (int h = 1; h * f0 < fs * 0.5; ++h)
            harmonics += juce::square (toneMagnitude (b, 0, h * f0, a, e, fs)) * 0.5;
        std::cout << "        " << (1 << stages) << "x: " << juce::String (ms / 20.0, 1) << "% of a core (mono), high E non-harmonic energy "
                  << juce::String (10.0 * std::log10 (std::max (1e-30, total - harmonics) / total), 1) << " dB re the output\n";
    }
}

static void od3Tests()
{
    std::cout << "Boss OD-3\n";
    using K = pe::od3::Model::Knob;
    const juce::String id = "bossod3";
    // Drive: about 16 dB to 43 dB of gain in the first stage (small signal, before the diodes)
    {
        auto k = defaultsFor (id);
        k[K::drive] = 0.0f; const auto lo = sineGainDb (id, k, 1000.0, 0.0005f);
        k[K::drive] = 1.0f; const auto hi = sineGainDb (id, k, 1000.0, 0.0005f);
        check (hi - lo > 15.0f, "OD-3: Drive adds gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB at 1 kHz, small signal)");
    }
    // It overdrives: a loud note is compressed far more than a quiet one
    {
        auto k = defaultsFor (id);
        const auto quiet = sineGainDb (id, k, 440.0, 0.002f), loud = sineGainDb (id, k, 440.0, 0.3f);
        check (quiet - loud > 12.0f, "OD-3: clips (gain " + juce::String (quiet, 1) + " dB quiet, " + juce::String (loud, 1) + " dB loud)");
    }
    // Tone: up is brighter
    {
        auto k = defaultsFor (id);
        k[K::tone] = 0.0f; const auto dark = highShareDb (id, k, 0.1f, 3000.0);
        k[K::tone] = 1.0f; const auto bright = highShareDb (id, k, 0.1f, 3000.0);
        check (bright - dark > 6.0f, "OD-3: Tone up is brighter (energy above 3 kHz " + juce::String (dark, 1) + " -> " + juce::String (bright, 1) + " dB)");
    }
    // Level: silent at zero, louder turned up
    {
        auto k = defaultsFor (id);
        k[K::level] = 0.0f; const auto off = sineGainDb (id, k, 440.0, 0.05f);
        k[K::level] = 1.0f; const auto full = sineGainDb (id, k, 440.0, 0.05f);
        check (off < -60.0f && full > 0.0f, "OD-3: Level 0 = silent, Level 10 = boost (" + juce::String (off, 1) + ", " + juce::String (full, 1) + " dB)");
    }
    // The clipping stages limit the level before IC1A: it never reaches its rails (where the solver's opAmp clamp would leak inside a feedback loop)
    {
        pe::od3::Model m; m.prepare (192000.0);
        pe::KnobValues k {}; k[K::level] = 0.5f; k[K::tone] = 0.5f; k[K::drive] = 1.0f;
        m.setControls (k); m.reset();
        double lo = 1e9, hi = -1e9;
        for (int i = 0; i < 192000; ++i)
        {
            m.process (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 192000.0));
            if (i > 96000) { lo = std::min (lo, m.ic1aOut()); hi = std::max (hi, m.ic1aOut()); }
        }
        check (lo > 0.9 && hi < pe::od3::Model::va - 0.9, "OD-3: IC1A stays inside its swing at full Drive (swings " + juce::String (lo, 2) + " to " + juce::String (hi, 2) + " V)");
    }
    // Frequency response at low drive, small signal
    {
        auto k = defaultsFor (id);
        k[K::drive] = 0.0f;
        juce::String line = "        response, Drive 0, Tone 5 (dB):";
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 1600.0, 3000.0, 6000.0, 10000.0 })
            line << "  " << juce::String (f, 0) << " " << juce::String (sineGainDb (id, k, f, 0.0005f), 1);
        std::cout << line << "\n";
    }
    // the solver keeps up: no failed samples on a loud pluck at full drive
    {
        pe::BossOD3 p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id); k[K::drive] = 1.0f;
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
        juce::dsp::AudioBlock<float> blk (b);
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        const auto& c = p.model (0).circuit();
        check (c.statFailures == 0, "OD-3: solver converges on a hot pluck at full Drive (" + juce::String (c.statFallbacks) + " fallbacks, "
               + juce::String (c.statFailures) + " failures, " + juce::String ((double) c.statIterations / (double) std::max (1LL, c.statSolves), 2) + " iterations/sample)");
    }
}

#include "HM2Tests.inc"
#include "GodzillaTests.inc"
#include "ShieldsBlenderTests.inc"
#include "UI/AutopilotFace.h"
#include "AutopilotTests.inc"
#include "SSBSMiniTests.inc"
#include "FairfieldTests.inc"
#include "OverdriveTests.inc"
#include "LongswordTests.inc"
#include "JHSTests.inc"
#include "MXRDistortionTests.inc"
#include "EBSTests.inc"
#include "HKTech21Tests.inc"
#include "SIBTests.inc"
#include "DunlopTests.inc"
#include "CarlMartinTests.inc"
#include "SPX90Tests.inc"
#include "ManticTests.inc"
#include "ReelTests.inc"
#include "DL4Tests.inc"
#include "Line6FoursTests.inc"
#include "EQ201Tests.inc"

static void klonTests()
{
    std::cout << "Klon Centaur\n";
    using K = pe::klon::Model::Knob;
    const juce::String id = "kloncentaur";
    {
        pe::KlonCentaur p; p.prepare (48000.0, 512, 2);
        juce::String line = "        bias:";
        for (auto& [n, v] : p.model (0).operatingPoint()) line << "  " << n << " " << juce::String (v, 2) << " V";
        std::cout << line << "\n";
    }
    // Gain: more gain, and the clean share falls as it turns up (small signal, 1 kHz)
    {
        auto k = defaultsFor (id);
        juce::String line = "        small-signal gain at 1 kHz by Gain (dB):";
        float lo = 0, hi = 0;
        for (float g : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            k[K::gain] = g;
            const auto db = sineGainDb (id, k, 1000.0, 0.0005f);
            line << "  " << juce::String (g * 10.0f, 1) << ": " << juce::String (db, 1);
            if (g == 0.0f) lo = db;
            if (g == 1.0f) hi = db;
        }
        std::cout << line << "\n";
        check (hi - lo > 15.0f, "Centaur: Gain adds gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
    }
    // Clean at Gain 0 even when hit hard (the 18 V summing/tone stages), clips at Gain 10
    {
        auto k = defaultsFor (id);
        k[K::gain] = 0.0f;
        const auto q0 = sineGainDb (id, k, 440.0, 0.002f), l0 = sineGainDb (id, k, 440.0, 0.3f);
        k[K::gain] = 1.0f;
        const auto q1 = sineGainDb (id, k, 440.0, 0.002f), l1 = sineGainDb (id, k, 440.0, 0.3f);
        check (q0 - l0 < 3.0f, "Centaur: near-clean at Gain 0 (gain " + juce::String (q0, 1) + " dB quiet, " + juce::String (l0, 1) + " dB loud)");
        check (q1 - l1 > 10.0f, "Centaur: clips at Gain 10 (gain " + juce::String (q1, 1) + " dB quiet, " + juce::String (l1, 1) + " dB loud)");
    }
    // Treble: up is brighter
    {
        auto k = defaultsFor (id);
        auto tilt = [&] (float t) { k[K::treble] = t; return sineGainDb (id, k, 5000.0, 0.0005f) - sineGainDb (id, k, 500.0, 0.0005f); };
        const auto dark = tilt (0.0f), mid = tilt (0.5f), bright = tilt (1.0f);
        check (bright - dark > 10.0f && mid > dark && mid < bright, "Centaur: Treble up is brighter (5 kHz re 500 Hz: " + juce::String (dark, 1) + ", " + juce::String (mid, 1) + ", " + juce::String (bright, 1) + " dB)");
    }
    // Output: silent at zero, a big boost at full
    {
        auto k = defaultsFor (id);
        k[K::gain] = 0.0f;
        k[K::output] = 0.0f; const auto off = sineGainDb (id, k, 440.0, 0.05f);
        k[K::output] = 1.0f; const auto full = sineGainDb (id, k, 440.0, 0.05f);
        check (off < -45.0f && full > 6.0f, "Centaur: Output 0 = silent, Output 10 = boost at Gain 0 (" + juce::String (off, 1) + ", " + juce::String (full, 1) + " dB)");
    }
    // Frequency response, small signal
    for (float g : { 0.0f, 0.5f, 1.0f })
    {
        auto k = defaultsFor (id);
        k[K::gain] = g;
        juce::String line = "        response, Gain " + juce::String (g * 10.0f, 0) + ", Treble 5 (dB):";
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
            line << "  " << juce::String (f, 0) << " " << juce::String (sineGainDb (id, k, f, 0.0005f), 1);
        std::cout << line << "\n";
    }
    // IC2A's 27 V of swing: it stays clean on a hot note at Gain 0, full Output
    {
        pe::klon::Model m; m.prepare (192000.0);
        auto k = defaultsFor (id); k[K::gain] = 0.0f; k[K::output] = 1.0f;
        m.setControls (k); m.reset();
        double lo = 1e9, hi = -1e9;
        for (int i = 0; i < 192000; ++i)
        {
            m.process (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 192000.0));
            if (i > 96000) { lo = std::min (lo, m.ic2aOut()); hi = std::max (hi, m.ic2aOut()); }
        }
        check (lo > -7.4 && hi < 16.4, "Centaur: IC2A has headroom for a 0.5 V note at Gain 0 (swings " + juce::String (lo, 2) + " to " + juce::String (hi, 2) + " V)");
    }
    // the solver keeps up: no failed samples on a hot pluck at full gain
    {
        pe::KlonCentaur p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id); k[K::gain] = 1.0f;
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
        juce::dsp::AudioBlock<float> blk (b);
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        const auto& c = p.model (0).circuit();
        check (c.statFailures == 0 && allFiniteIn (b), "Centaur: solver converges on a hot pluck at full Gain (" + juce::String (c.statFallbacks) + " fallbacks, "
               + juce::String (c.statFailures) + " failures, " + juce::String ((double) c.statIterations / (double) std::max (1LL, c.statSolves), 2) + " iterations/sample)");
    }
}

static void memoryManTests()
{
    std::cout << "EHX Deluxe Memory Man\n";
    const juce::String id = "ehxdeluxememoryman";
    auto click = [] (int i) { return i < 96 ? 0.4f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 500.0 * i / 48000.0) : 0.0f; };
    // envelope peak (5 ms windows) after the dry click: { ms, rms }
    auto echoAt = [&] (const pe::KnobValues& k, double seconds)
    {
        const auto o = runPedal (id, k, seconds, click);
        int best = 0; float bestRms = 0.0f;
        for (int w = 960; w + 240 < o.getNumSamples(); w += 120)
        {
            const auto r = rmsOf (o, 0, w, w + 240);
            if (r > bestRms) { bestRms = r; best = w; }
        }
        return std::pair { (best + 120) / 48.0, bestRms };
    };
    for (auto [t, want] : { std::pair { 0.0f, 41.7 }, std::pair { 0.5f, 296.0 }, std::pair { 1.0f, 550.0 } })
    {
        auto k = defaultsFor (id);
        k[3] = t; k[2] = 0.0f; k[1] = 1.0f; k[4] = 0.0f;
        const auto [ms, amp] = echoAt (k, want / 1000.0 + 0.3);
        check (std::abs (ms - want) < 0.05 * want + 3.0, "Memory Man: Delay " + juce::String (t, 1) + " echo at " + juce::String (ms, 0) + " ms (want " + juce::String (want, 0) + ")");
    }
    {
        // Blend fully dry: the preamp alone (Level at the default)
        auto k = defaultsFor (id);
        k[1] = 0.0f;
        const auto o = runPedal (id, k, 1.0, click);
        check (rmsOf (o, 0, 9600, 48000) < 1e-4f, "Memory Man: Blend at 0 has no repeats");
        // and a 60 ms note's echo is about as loud as the dry note at Blend 1, Feedback 0
        auto note = [] (int i) { return i < 2880 ? 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 300.0 * i / 48000.0) : 0.0f; };
        k[1] = 1.0f; k[2] = 0.0f; k[4] = 0.0f; k[3] = 0.5f;
        const auto e = runPedal (id, k, 0.5, note);
        const auto wet = rmsOf (e, 0, 14208 + 960, 14208 + 2400); // 296 ms later
        k[1] = 0.0f;
        const auto d = runPedal (id, k, 0.1, note);
        const auto dry = rmsOf (d, 0, 960, 2400);
        const auto db = juce::Decibels::gainToDecibels (wet / dry);
        check (std::abs (db) < 4.0f, "Memory Man: echo level re dry " + juce::String (db, 1) + " dB");
    }
    {
        // wet response re dry (steady sines, Feedback 0)
        for (float dl : { 0.0f, 1.0f })
        {
            juce::String line = "        wet re dry, Delay " + juce::String (dl, 0) + ":";
            for (double hz : { 60.0, 120.0, 250.0, 1000.0, 2000.0, 2500.0, 3000.0, 3500.0, 4500.0 })
            {
                auto k = defaultsFor (id);
                k[2] = 0.0f; k[3] = dl; k[4] = 0.0f;
                k[1] = 1.0f; const auto w = sineGainDb (id, k, hz, 0.1f);
                k[1] = 0.0f; const auto d = sineGainDb (id, k, hz, 0.1f);
                line << " " << juce::String (hz, 0) << ":" << juce::String (w - d, 1);
            }
            std::cout << line << "\n";
        }
    }
    {
        // repeats grow with Feedback; full Feedback runs away on its own
        auto run = [&] (float fb)
        {
            auto k = defaultsFor (id);
            k[3] = 0.0f; k[2] = fb; k[1] = 1.0f; k[4] = 0.0f;
            return runPedal (id, k, 6.0, click);
        };
        const auto oNone = run (0.0f), oSome = run (0.75f), oFull = run (1.0f);
        const auto none = rmsOf (oNone, 0, 48000 * 5, 48000 * 6), full = rmsOf (oFull, 0, 48000 * 5, 48000 * 6);
        const int period = 2002; // 41.7 ms
        const auto e1 = rmsOf (oSome, 0, period - 240, period + 240), e3 = rmsOf (oSome, 0, 3 * period - 240, 3 * period + 240);
        check (e3 > 0.1f * e1 && e3 < e1, "Memory Man: Feedback 7.5 gives decaying repeats (3rd re 1st " + juce::String (e3 / e1, 2) + ")");
        check (none < 1e-4f, "Memory Man: no repeats with Feedback at 0");
        check (full > 0.05f, "Memory Man: full Feedback self-oscillates (" + juce::String (full, 3) + " V rms)");
    }
    {
        // Vibrato bends the pitch of a held tone faster than Chorus
        auto wobble = [&] (float mode)
        {
            auto k = defaultsFor (id);
            k[1] = 1.0f; k[2] = 0.0f; k[3] = 0.0f; k[4] = 1.0f; k[5] = mode;
            const auto o = runPedal (id, k, 3.0, [] (int i) { return 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * i / 48000.0); });
            // zero-crossing periods: count how often the period swings
            std::vector<double> periods;
            double last = -1.0;
            for (int i = 48000; i < o.getNumSamples() - 1; ++i)
                if (o.getSample (0, i) <= 0.0f && o.getSample (0, i + 1) > 0.0f)
                {
                    const auto t = (double) i + o.getSample (0, i) / (o.getSample (0, i) - o.getSample (0, i + 1));
                    if (last >= 0.0) periods.push_back (t - last);
                    last = t;
                }
            double lo = 1e9, hi = 0.0;
            int turns = 0;
            for (size_t j = 2; j < periods.size(); ++j)
            {
                lo = std::min (lo, periods[j]); hi = std::max (hi, periods[j]);
                if ((periods[j] - periods[j - 1]) * (periods[j - 1] - periods[j - 2]) < 0.0) ++turns;
            }
            const auto cents = 1200.0 * std::log2 (hi / lo);
            return std::pair { cents, turns };
        };
        const auto [cc, ct] = wobble (0.0f);
        const auto [vc, vt] = wobble (1.0f);
        std::cout << "        pitch swing at full Depth, 42 ms: chorus " << cc << " cents, vibrato " << vc << " cents\n";
        check (vc > 30.0 && cc > 10.0 && vc > cc, "Memory Man: Depth bends the pitch, more in Vibrato (" + juce::String (cc, 0) + " / " + juce::String (vc, 0) + " cents)");
    }
    {
        // more Level = more gain and, cranked, overdrive
        auto k = defaultsFor (id);
        k[1] = 0.0f;
        k[0] = 0.2f; const auto lo = sineGainDb (id, k, 220.0, 0.05f);
        k[0] = 0.9f; const auto hi = sineGainDb (id, k, 220.0, 0.05f);
        check (hi - lo > 12.0f, "Memory Man: Level sets the gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
        k[0] = 1.0f;
        const auto loud = sineGainDb (id, k, 220.0, 1.0f);
        check (loud < 18.0f, "Memory Man: the preamp clips when pushed (" + juce::String (loud, 1) + " dB at 1 V in)");
    }
}

#include "EHXModulationTests.inc"
#include "CountTo5Tests.inc"
#include "RainbowMachineTests.inc"
#include "WhammyTests.inc"
#include "MoodTests.inc"
#include "LostFoundTests.inc"
#include "BadMoodTests.inc"
#include "MicroSynthTests.inc"
#include "MoogTests.inc"
#include "CE1Tests.inc"
#include "BossCompactTests.inc"
#include "MXRPhaserTests.inc"
#include "DODTests.inc"
#include "DynaCompTests.inc"

// Circuit::opAmp() inside negative feedback: the output must stay between its rails
static void oxfordTests()
{
    std::cout << "TKOG Oxford Drive\n";
    using K = pe::oxd::Model::Knob;
    const juce::String id = "tkogoxforddrive";
    const float clipPos[] = { 1.0f, 0.5f, 0.0f };  // Si, LED, asym (top to bottom)
    const float voicePos[] = { 1.0f, 0.5f, 0.0f }; // '91, '01, '88
    const char* clipName[] = { "Si", "LED", "asym" };
    const char* voiceName[] = { "'91", "'01", "'88" };
    // the panel legends map to the right modes
    check (pe::oxd::Model::clipMode (1.0f) == pe::oxd::Circuit::si && pe::oxd::Model::clipMode (0.5f) == pe::oxd::Circuit::led
               && pe::oxd::Model::clipMode (0.0f) == pe::oxd::Circuit::asym && pe::oxd::Model::voiceMode (1.0f) == pe::oxd::Circuit::v91
               && pe::oxd::Model::voiceMode (0.5f) == pe::oxd::Circuit::v01 && pe::oxd::Model::voiceMode (0.0f) == pe::oxd::Circuit::v88,
           "Oxford Drive: CLIP top/middle/bottom = Si/LED/asym, VOICE = '91/'01/'88");
    check (std::abs (pe::oxd::Model::volumeGain (0.5f) - 1.0) < 1e-9 && pe::oxd::Model::volumeGain (0.0f) == 0.0
               && pe::oxd::Model::volumeGain (1.0f) > 8.0,
           "Oxford Drive: Volume is unity at noon, silent at 0, a big boost at 10");

    // All nine CLIP/VOICE modes equally loud at the default settings, on a guitar-like signal
    // (single notes across the neck at the level of the test guitar the trims were set with)
    {
        auto strum = [] (int i)
        {
            static const double notes[] = { 82.4, 110.0, 146.8, 196.0, 246.9, 329.6, 392.0, 523.3, 659.3, 440.0 };
            const auto t = (double) i / 48000.0;
            double v = 0.0;
            for (int k = std::max (0, (int) (t / 0.3) - 6); k <= (int) (t / 0.3); ++k)
            {
                const auto tt = t - 0.3 * k;
                for (int h = 1; h <= 12; ++h)
                    v += std::sin (2.0 * juce::MathConstants<double>::pi * notes[k % 10] * h * tt) / std::pow ((double) h, 1.3) * std::exp (-4.0 * tt);
            }
            return (float) (0.15 * v); // K-weighted about -22 dBFS, like the test guitar
        };
        const auto dry = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 4.0, strum);
        // K-weighted (ITU-R BS.1770, 48 kHz coefficients) like the trims in OxfordDriveFit.h
        auto kRms = [] (const juce::AudioBuffer<float>& b)
        {
            double s1[2] {}, s2[2] {}, sum = 0.0; int n = 0;
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const double x = b.getSample (0, i);
                const double y1 = 1.53512485958697 * x + s1[0];
                s1[0] = -2.69169618940638 * x - (-1.69065929318241) * y1 + s1[1];
                s1[1] = 1.19839281085285 * x - 0.73248077421585 * y1;
                const double y2 = y1 + s2[0];
                s2[0] = -2.0 * y1 - (-1.99004745483398) * y2 + s2[1];
                s2[1] = y1 - 0.99007225036621 * y2;
                if (i >= 4800) { sum += y2 * y2; ++n; }
            }
            return (float) std::sqrt (sum / std::max (1, n));
        };
        const auto dryRms = kRms (dry);
        float lo = 1e9f, hi = -1e9f;
        juce::String line = "        K-weighted level re dry (dB):";
        for (int m = 0; m < 3; ++m)
            for (int v = 0; v < 3; ++v)
            {
                auto k = defaultsFor (id);
                k[K::clip] = clipPos[m]; k[K::voice] = voicePos[v];
                const auto o = runPedal (id, k, 4.0, strum);
                const auto db = juce::Decibels::gainToDecibels (kRms (o) / dryRms);
                lo = std::min (lo, db); hi = std::max (hi, db);
                line << "  " << clipName[m] << voiceName[v] << " " << juce::String (db, 1);
            }
        std::cout << line << "\n";
        check (hi - lo < 3.0f, "Oxford Drive: all CLIP/VOICE modes within 3 dB of each other (spread " + juce::String (hi - lo, 1) + " dB)");
        check (lo > -4.0f && hi < 4.0f, "Oxford Drive: about unity at Volume noon, Gain 5 (" + juce::String (lo, 1) + " .. " + juce::String (hi, 1) + " dB)");
    }
    // Gain: more distortion turned up (a quiet note is compressed less at Gain 0)
    {
        auto k = defaultsFor (id);
        k[K::gain] = 0.0f; const auto g0 = sineGainDb (id, k, 440.0, 0.003f);
        k[K::gain] = 1.0f; const auto g10 = sineGainDb (id, k, 440.0, 0.003f);
        check (g10 - g0 > 10.0f, "Oxford Drive: Gain adds gain (" + juce::String (g0, 1) + " -> " + juce::String (g10, 1) + " dB, quiet 440 Hz)");
        const auto loud = sineGainDb (id, k, 440.0, 0.3f);
        check (g10 - loud > 20.0f, "Oxford Drive: clips at full Gain (" + juce::String (g10, 1) + " dB quiet, " + juce::String (loud, 1) + " dB loud)");
    }
    // Tone controls (at full Gain, so the clipper sets the level and the EQ shows after it)
    {
        auto k = defaultsFor (id); k[K::gain] = 1.0f;
        k[K::bass] = 0.0f; const auto b0 = sineGainDb (id, k, 80.0, 0.1f);
        k[K::bass] = 1.0f; const auto b10 = sineGainDb (id, k, 80.0, 0.1f);
        check (b10 - b0 > 6.0f, "Oxford Drive: Bass up = more 80 Hz (" + juce::String (b0, 1) + " -> " + juce::String (b10, 1) + " dB)");
        k = defaultsFor (id); k[K::gain] = 1.0f;
        k[K::treble] = 0.0f; const auto t0 = highShareDb (id, k, 0.1f, 3000.0);
        k[K::treble] = 1.0f; const auto t10 = highShareDb (id, k, 0.1f, 3000.0);
        check (t10 - t0 > 6.0f, "Oxford Drive: Treble up is brighter (energy above 3 kHz " + juce::String (t0, 1) + " -> " + juce::String (t10, 1) + " dB)");
        k = defaultsFor (id); k[K::gain] = 1.0f;
        k[K::contour] = 0.0f; const auto c0 = sineGainDb (id, k, 700.0, 0.1f);
        k[K::contour] = 1.0f; const auto c10 = sineGainDb (id, k, 700.0, 0.1f);
        check (c0 - c10 > 10.0f, "Oxford Drive: Contour up scoops the mids (700 Hz " + juce::String (c0, 1) + " -> " + juce::String (c10, 1) + " dB)");
    }
    // VOICE: '01 is the brightest, '91 the darkest (full Gain)
    {
        float share[3];
        for (int v = 0; v < 3; ++v)
        {
            auto k = defaultsFor (id); k[K::gain] = 1.0f; k[K::voice] = voicePos[v];
            share[v] = highShareDb (id, k, 0.1f, 4000.0);
        }
        check (share[1] > share[2] && share[2] > share[0], "Oxford Drive: Voice '01 brightest, then '88, then '91 (energy above 4 kHz "
               + juce::String (share[0], 1) + ", " + juce::String (share[1], 1) + ", " + juce::String (share[2], 1) + " dB)");
    }
    // Flicking the toggles while playing stays finite, and the solver converges on a hot pluck
    {
        pe::OxfordDrive p; p.prepare (48000.0, 512, 1);
        juce::AudioBuffer<float> b (1, 48000 * 3);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
        juce::dsp::AudioBlock<float> blk (b);
        auto k = defaultsFor (id); k[K::gain] = 1.0f; k[K::bass] = 1.0f; k[K::contour] = 0.0f;
        int step = 0;
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512, ++step)
        {
            k[K::clip] = clipPos[(step / 10) % 3];
            k[K::voice] = voicePos[(step / 30) % 3];
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        }
        check (allFiniteIn (b), "Oxford Drive: finite while flicking CLIP and VOICE on a hot input");
        long long failures_ = 0, fallbacks = 0;
        for (int m = 0; m < 3; ++m)
        {
            failures_ += p.model (0).circuit (m).failures();
            fallbacks += p.model (0).circuit (m).fallbacks();
        }
        check (failures_ == 0, "Oxford Drive: solver converges on a hot pluck at full Gain in every CLIP mode ("
               + juce::String (fallbacks) + " fallbacks, " + juce::String (failures_) + " failures)");
    }
}

static void opAmpRailTests()
{
    std::cout << "Solver op-amp rails\n";
    // inverting gain of 10 around a mid-rail bias: Ri 1k, Rf 10k
    auto run = [] (double lo, double hi, double bias, double amp, double& outMin, double& outMax, double& linErr, long long& fails)
    {
        pe::cs::Circuit c;
        const auto in = c.node(), ref = c.node(), minus = c.node(), out = c.node();
        const auto src = c.voltageSource (in, pe::cs::Circuit::gnd, bias);
        c.voltageSource (ref, pe::cs::Circuit::gnd, bias);
        c.resistor (in, minus, 1.0e3);
        c.resistor (minus, out, 10.0e3);
        c.resistor (out, pe::cs::Circuit::gnd, 10.0e3); // a load
        c.opAmp (ref, minus, out, lo, hi);
        const auto pr = c.addProbe (out);
        c.prepare (48000.0);
        outMin = 1e9; outMax = -1e9; linErr = 0.0;
        for (int i = 0; i < 4800; ++i)
        {
            const auto s = amp * std::sin (2.0 * 3.14159265358979 * 1000.0 * i / 48000.0);
            c.setSource (src, bias + s);
            c.process();
            const auto v = c.probe (pr);
            outMin = std::min (outMin, v);
            outMax = std::max (outMax, v);
            linErr = std::max (linErr, std::abs (v - (bias - 10.0 * s)));
        }
        fails = c.statFailures;
    };
    double mn, mx, err;
    long long fails;
    run (-6.5, 6.5, 0.0, 1.0, mn, mx, err, fails);
    check (mx < 6.55 && mn > -6.55 && mx > 6.3 && mn < -6.3 && fails == 0,
           "opAmp: inverting x10 on 1 V stays inside +-6.5 V rails (got " + juce::String (mn, 2) + " .. " + juce::String (mx, 2) + " V)");
    run (-6.5, 6.5, 0.0, 0.3, mn, mx, err, fails);
    check (err < 0.01 && fails == 0, "opAmp: linear below the rails (x10 on 0.3 V, worst error " + juce::String (err * 1000.0, 2) + " mV)");
    run (1.0, 8.0, 4.5, 1.0, mn, mx, err, fails);
    check (mx < 8.05 && mn > 0.95 && mx > 7.8 && mn < 1.2 && fails == 0,
           "opAmp: asymmetric rails 1..8 V hold too (got " + juce::String (mn, 2) + " .. " + juce::String (mx, 2) + " V)");
}

#include "BoardTests.inc"
#include "BoardUiTests.inc"
#include "ModulationTests.inc"
#include "StereoTests.inc"
#include "TSA2Tests.inc"
#include "DBATests.inc"
#include "GliderFuzzTests.inc"
#include "SkywaveTests.inc"
#include "DewPointTests.inc"
#include "DeadReckoningTests.inc"
#include "SayAgainTests.inc"
#include "OriginalsCommon.inc"
#include "ThinIceTests.inc"
#include "MurmurationTests.inc"
#include "TwelveClocksTests.inc"
#include "AllClearTests.inc"
#include "FaultLineTests.inc"
#include "PorchLightTests.inc"
#include "HeliopauseTests.inc"
#include "WaxAndWaneTests.inc"

/** The pedals from the listening pages, by id. */
struct Original { const char* id; void (*tests) (int); int parts; const originals::Suspect* suspect; };
static const std::array<Original, 8> theOriginals { Original { "thinice", thinIceTests, thinIceTestParts, &thinicetests::pedal }, Original { "murmuration", murmurationTests, murmurationTestParts, &murmurationtests::pedal },
                                                    Original { "twelveclocks", twelveClocksTests, twelveClocksTestParts, &twelveclockstests::pedal }, Original { "allclear", allClearTests, allClearTestParts, &allcleartests::pedal },
                                                    Original { "faultline", faultLineTests, faultLineTestParts, &faultlinetests::pedal }, Original { "porchlight", porchLightTests, porchLightTestParts, &porchlighttests::pedal },
                                                    Original { "heliopause", heliopauseTests, heliopauseTestParts, &heliopausetests::pedal },
                                                    Original { "waxandwane", waxAndWaneTests, waxAndWaneTestParts, &waxandwanetests::pedal } };

/** Every pedal at its real size, on a board by itself, and the whole window with the browser open. */
static int allPictures (const juce::File& folder)
{
    int notWritten = folder.createDirectory() ? 0 : 1;
    const auto save = [&] (const juce::Image& image, const juce::String& name)
    {
        const auto file = folder.getChildFile (name + ".png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
            ++notWritten;
    };
    for (const auto& type : pe::getPedalTypes())
    {
        PedalProcessor processor;
        processor.addPedal (pe::findPedalType (type.info.id));
        PedalEditor editor (processor);
        editor.setZoom (1.0);
        auto& pedal = *editor.getBoard().getItems()[0];
        save (pedal.createComponentSnapshot (pedal.getLocalBounds(), true, 1.0f), type.info.id);
    }

    PedalProcessor processor;
    for (auto* id : { "testdrive", "lovetonemeatball", "bossod3", "line6dl4" })
        if (const auto type = pe::findPedalType (id); type >= 0)
            processor.addPedal (type);
    PedalEditor editor (processor);
    editor.setZoom (1.0);
    editor.setSize (1500, 620);
    editor.setBrowserOpen (true);
    juce::SharedResourcePointer<pe::PedalPictures> pictures; // (they'd come in one by one)
    for (const auto type : editor.getBrowser()->getListed())
        pictures->draw (type);
    save (editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f), "window");
    return notWritten == 0 ? 0 : 5;
}

/** The per-pedal tests: those numbered part, part + parts, part + 2 * parts... */
static void runPedalGroups (int part, int parts)
{
    std::vector<std::function<void()>> groups { [] { boardTests (0); }, [] { boardTests (1); }, [] { boardTests (2); }, [] { boardTests (3); }, [] { boardTests (4); }, boardUiTests, lovetoneTests, [] { classicPedalTests (0, 4); }, [] { classicPedalTests (1, 4); },
                                           [] { classicPedalTests (2, 4); }, [] { classicPedalTests (3, 4); }, fuzzFactoryTests, ehxModulationTests, memoryManTests, muffulettaTests, packRatTests, bonsaiTests, hotCakeTests, ocdTests, longswordTests, mxrDistortionTests, dod250Tests, dod440Tests, dodGonkulatorTests, dynaCompTests, valveDriveTests, multiDriveTests, varidriveTests, [] { hkTech21Tests (0); }, [] { hkTech21Tests (1); }, [] { hkTech21Tests (2); }, [] { hkTech21Tests (3); }, [] { hkTech21Tests (4); }, wahTests, mxrPhaserTests, [] { bossCompactTests (0, 4); }, [] { bossCompactTests (1, 4); }, [] { bossCompactTests (2, 4); }, [] { bossCompactTests (3, 4); }, [] { ce1Tests (0); }, [] { ce1Tests (1); }, [] { ce1Tests (2); }, [] { echodriveTests (0); }, [] { echodriveTests (1); }, [] { echodriveTests (2); }, [] { echodriveTests (3); }, carlMartinTests, doubleMuffTests, oxfordTests, klonTests, hm2Tests, godzillaTests, whammyTests, dropTuneTests, shieldsBlenderTests, autopilotTests, eq201Tests, ssbsMiniTests, moogTests, flexProTests, [] { reelTests(); }, opAmpRailTests, cloverTests, spx90Tests, [] { dl4Tests (0); }, [] { dl4Tests (1); }, [] { dl4Tests (2); }, [] { dl4Tests (3); }, [] { line6FoursTests (0); }, [] { line6FoursTests (1); }, [] { line6FoursTests (2); }, [] { line6FoursTests (3); },
                                           [] { stereoTests (0, 8); }, [] { stereoTests (1, 8); }, [] { stereoTests (2, 8); }, [] { stereoTests (3, 8); }, [] { stereoTests (4, 8); }, [] { stereoTests (5, 8); }, [] { stereoTests (6, 8); }, [] { stereoTests (7, 8); },
                                           [] { tsa2Tests (0); }, [] { tsa2Tests (1); }, [] { tsa2Tests (2); }, [] { tsa2Tests (3); }, [] { tsa2Tests (4); }, [] { tsa2Tests (5); }, [] { tsa2Tests (6); }, [] { tsa2Tests (7); },
                                           [] { tsa2Tests (8); }, [] { tsa2Tests (9); }, [] { tsa2Tests (10); }, [] { tsa2Tests (11); },
                                           [] { modulationTests (0); }, [] { modulationTests (1); }, [] { modulationTests (2); }, [] { modulationTests (3); }, [] { modulationTests (4); },
                                           [] { modulationTests (5); }, [] { modulationTests (6); }, [] { modulationTests (7); }, [] { modulationTests (8); }, [] { modulationTests (9); }, [] { modulationTests (10); }, [] { modulationTests (11); },
                                           [] { dbaTests (0); }, [] { dbaTests (1); }, [] { dbaTests (2); }, [] { dbaTests (3); }, [] { dbaTests (4); }, [] { dbaTests (5); }, [] { dbaTests (6); },
                                           gliderFuzzTests, [] { skywaveTests (0); }, [] { skywaveTests (1); }, [] { skywaveTests (2); }, [] { skywaveTests (3); },
                                           [] { dewPointTests (0); }, [] { dewPointTests (1); }, [] { dewPointTests (2); }, [] { dewPointTests (3); }, [] { dewPointTests (4); }, [] { dewPointTests (5); }, deadReckoningTests, sayAgainTests };
    for (const auto& pedal : theOriginals)
        for (int which = 0; which < pedal.parts; ++which)
            groups.push_back ([&pedal, which] { pedal.tests (which); });
    for (int i = part; i < (int) groups.size(); i += parts)
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        groups[(size_t) i]();
        std::cout << "  (group " << i << ": " << juce::String ((juce::Time::getMillisecondCounterHiRes() - start) / 1000.0, 1) << " s)\n";
    }
}

int main (int argc, char** argv)
{
    // PedalTests --part=1/4 : one of several independent parts of the full run, to run side by side
    // (0/4 .. 3/4 together cover everything; part 0 has the plugin-wide tests)
    int part = 0, parts = 1;
    pe::keepUiSettingsIn (juce::File::createTempFile (".settings")); // never the user's own zoom and favourites
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--part="))
    {
        const auto text = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        parts = juce::jmax (1, text.fromFirstOccurrenceOf ("/", false, false).getIntValue());
        part = juce::jlimit (0, parts - 1, text.getIntValue());
        if (part > 0)
        {
            juce::ScopedJuceInitialiser_GUI juce; // the button tests need its timers
            runPedalGroups (part, parts);
            std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
            return failures == 0 ? 0 : 1;
        }
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--hkt21")) // --hkt21, or --hkt21=2 for one part (0 to 4)
    {
        juce::ScopedJuceInitialiser_GUI juce;
        const auto which = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        for (int i = 0; i < hkTech21Parts; ++i)
            if (which.isEmpty() || which.getIntValue() == i)
                hkTech21Tests (i);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--wah")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        wahTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 4 && juce::String (argv[1]) == "--tsa2-render")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        return tsa2tests::render (argc, argv);
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--dba")) // --dba, or --dba=3 for one part (0 to 6)
    {
        juce::ScopedJuceInitialiser_GUI juce;
        const auto which = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        for (int i = 0; i < 7; ++i)
            if (which.isEmpty() || which.getIntValue() == i)
                dbaTests (i);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--tsa2")) // --tsa2, or --tsa2=3 for one part
    {
        juce::ScopedJuceInitialiser_GUI juce;
        const auto text = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        for (int which = 0; which < tsa2TestParts; ++which)
            if (text.isEmpty() || text.getIntValue() == which)
                tsa2Tests (which);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--stereo")) // --stereo, or --stereo=0/8 for one part of eight
    {
        juce::ScopedJuceInitialiser_GUI juce;
        const auto text = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        const int chunks = juce::jmax (1, text.fromFirstOccurrenceOf ("/", false, false).getIntValue());
        stereoTests (juce::jlimit (0, chunks - 1, text.getIntValue()), chunks);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--boss")) // --boss, or --boss=0/8 for one part of eight
    {
        juce::ScopedJuceInitialiser_GUI juce;
        const auto text = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        const int chunks = juce::jmax (1, text.fromFirstOccurrenceOf ("/", false, false).getIntValue());
        bossCompactTests (juce::jlimit (0, chunks - 1, text.getIntValue()), chunks);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--skywave")) // --skywave, or --skywave=2 for one part (0 to 3)
    {
        const juce::String arg (argv[1]);
        juce::ScopedJuceInitialiser_GUI juce;
        skywaveTests (arg.contains ("=") ? arg.fromFirstOccurrenceOf ("=", false, false).getIntValue() : -1);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--dewpoint")) // --dewpoint, or --dewpoint=2 for one part (0 to 5)
    {
        const juce::String arg (argv[1]);
        juce::ScopedJuceInitialiser_GUI juce;
        dewPointTests (arg.contains ("=") ? arg.fromFirstOccurrenceOf ("=", false, false).getIntValue() : -1);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    for (const auto& pedal : theOriginals)
    {
        const juce::String arg (argc >= 2 ? argv[1] : ""), flag ("--" + juce::String (pedal.id));
        if (arg == flag || arg.startsWith (flag + "=")) // --thinice, or --thinice=2 for one part
        {
            juce::ScopedJuceInitialiser_GUI juce;
            pedal.tests (arg.contains ("=") ? arg.fromFirstOccurrenceOf ("=", false, false).getIntValue() : -1);
            std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
            return failures == 0 ? 0 : 1;
        }
        if (argc >= 6 && arg == "--living" && juce::String (argv[2]) == pedal.id) // --living thinice out.png 4 6 [hold] [2]: its panel after 6 s of its 5th sound
        {
            juce::ScopedJuceInitialiser_GUI juce;
            return originals::livingPicture (*pedal.suspect, juce::StringArray (argv + 3, argc - 3));
        }
    }
    if (argc >= 2 && juce::String (argv[1]) == "--sayagain")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        sayAgainTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--deadreckoning")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        deadReckoningTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--gliderfuzz")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        gliderFuzzTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--autopilot-picture") // remakes Source/Art/autopilot_picture.png
    {
        juce::ScopedJuceInitialiser_GUI juce;
        pe::PedalPictures pictures;
        juce::File out (argv[2]);
        out.deleteFile();
        juce::FileOutputStream os (out);
        return juce::PNGImageFormat().writeImageToStream (pictures.drawFromPanel (pe::findPedalType ("autopilot")), os) ? 0 : 5;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--pictures") // a picture of every pedal and of the window, into a folder
    {
        juce::ScopedJuceInitialiser_GUI juce;
        return allPictures (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[2])));
    }
    if (argc >= 2 && juce::String (argv[1]) == "--window-events") // scrolling, pinching and clicking in a real window
    {
        juce::ScopedJuceInitialiser_GUI juce;
        modtests::throughAWindow();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--mod")) // --mod, or --mod=2 for one part
    {
        juce::ScopedJuceInitialiser_GUI juce;
        const auto text = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        for (int which = 0; which < modulationTestParts; ++which)
            if (text.isEmpty() || text.getIntValue() == which)
                modulationTests (which);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--boardui")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        boardUiTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]).startsWith ("--board")) // --board, or --board=2 for one part
    {
        juce::ScopedJuceInitialiser_GUI juce;
        const auto text = juce::String (argv[1]).fromFirstOccurrenceOf ("=", false, false);
        for (int which = 0; which < boardTestParts; ++which)
            if (text.isEmpty() || text.getIntValue() == which)
                boardTests (which);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--solver")
    {
        opAmpRailTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--ehx")
    {
        ehxModulationTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--whammy")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        whammyTests();
        dropTuneTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--rainbow")
    {
        rainbowMachineTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--microsynth")
    {
        microSynthTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--lostfound")
    {
        lostFoundTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--mood")
    {
        moodTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 4 && juce::String (argv[1]) == "--badmood-render")
        return badMoodRender (argv[2], argv[3]);
    if (argc >= 2 && juce::String (argv[1]) == "--badmood")
    {
        badMoodTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--countto5")
    {
        countTo5Tests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--dmm")
    {
        memoryManTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--render-shoegazer")
    {
        // the same DI through the Shoegazer at 4x and 2x oversampling, for listening
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File ("/Users/jonah/Music/Logic/Bounces/Pedal Tests/Clean Test Audio.wav")));
        if (reader == nullptr) { std::cout << "can't read the DI\n"; return 1; }
        const auto fs = reader->sampleRate;
        const auto from = (juce::int64) (35.0 * fs);
        const auto len = (int) (30.0 * fs);
        juce::AudioBuffer<float> di (2, len);
        reader->read (&di, 0, len, from, true, true);

        const juce::String id = "devievershoegazer";
        struct Setting { const char* name; std::function<void (pe::KnobValues&)> set; };
        const std::vector<Setting> settings {
            { "1 Default", [] (pe::KnobValues&) {} },
            { "2 High gain", [] (pe::KnobValues& k) { k[0] = 1.0f; k[2] = 0.9f; } },
            { "3 TP Osc on", [] (pe::KnobValues& k) { k[6] = 1.0f; } },
            { "4 Clean-ish (Soda Meiser only, low Texture)", [] (pe::KnobValues& k) { k[0] = 0.1f; k[5] = 0.0f; } },
        };
        for (const auto& st : settings)
        {
            auto k = defaultsFor (id);
            st.set (k);
            juce::AudioBuffer<float> outs[3];
            double ms[3] {};
            for (int stages : { 2, 1, 0 })
            {
                auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
                dynamic_cast<pe::CircuitPedal<pe::dv::ShoegazerModel>&> (*pedal).setOversamplingStages (stages);
                pedal->prepare (fs, 512, 2);
                juce::AudioBuffer<float> buf (di);
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int pos = 0; pos < len; pos += 512)
                {
                    juce::dsp::AudioBlock<float> blk (buf);
                    pedal->process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, len - pos)), k);
                }
                ms[stages] = juce::Time::getMillisecondCounterHiRes() - t0;
                outs[stages] = buf;
            }
            // one normalisation for both versions of a setting, so the pair stays level-matched
            const auto peak = std::max ({ outs[0].getMagnitude (0, len), outs[1].getMagnitude (0, len), outs[2].getMagnitude (0, len) });
            // a stray spike would set the normalisation: report the peak re the 99.9th-percentile level
            for (int stages : { 2, 1, 0 })
            {
                std::vector<float> mags ((size_t) len);
                for (int i = 0; i < len; ++i) mags[(size_t) i] = std::abs (outs[stages].getSample (0, i));
                std::nth_element (mags.begin(), mags.begin() + (long) (len * 0.999), mags.end());
                auto above = [&] (double hz)
                {
                    juce::AudioBuffer<float> f (1, len);
                    f.copyFrom (0, 0, outs[stages], 0, 0, len);
                    auto* x = f.getWritePointer (0);
                    const auto a1 = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * hz / fs);
                    for (int pass = 0; pass < 6; ++pass)
                    {
                        float px = 0.0f, py = 0.0f;
                        for (int i = 0; i < len; ++i) { const auto y = a1 * (py + x[i] - px); px = x[i]; x[i] = py = y; }
                    }
                    return juce::String (juce::Decibels::gainToDecibels (rmsOf (f, 0, 0, len) / rmsOf (outs[stages], 0, 0, len)), 1);
                };
                std::cout << "    " << (1 << stages) << "x energy above 5 / 10 / 15 kHz: " << above (5000.0) << " / " << above (10000.0) << " / " << above (15000.0) << " dB;";
                std::cout << " peak " << juce::String (juce::Decibels::gainToDecibels (outs[stages].getMagnitude (0, len) / mags[(size_t) (len * 0.999)]), 1)
                          << " dB above the 99.9th percentile\n";
            }
            const auto gain = peak > 0.0f ? juce::Decibels::decibelsToGain (-1.0f) / peak : 1.0f;
            for (int stages : { 2, 1, 0 })
            {
                auto& b = outs[stages];
                b.applyGain (gain);
                const auto file = outDir.getChildFile (juce::String (st.name) + (stages == 2 ? " - 4x (current).wav" : stages == 1 ? " - 2x.wav" : " - 1x.wav"));
                file.deleteFile();
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
                auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (fs).withNumChannels (2).withBitsPerSample (24));
                w->writeFromAudioSampleBuffer (b, 0, len);
            }
            // how different the two are, and the difference above 5 kHz (where aliasing shows most)
            double diff = 0.0, ref = 0.0;
            for (int i = 0; i < len; ++i)
            {
                diff += juce::square ((double) outs[2].getSample (0, i) - outs[0].getSample (0, i));
                ref += juce::square ((double) outs[2].getSample (0, i));
            }
            std::cout << st.name << ": CPU for 30 s stereo, 4x " << juce::String (ms[2], 0) << " ms (" << juce::String (ms[2] / 300.0, 1)
                      << "% of a core), 2x " << juce::String (ms[1], 0) << " ms (" << juce::String (ms[1] / 300.0, 1) << "%), 1x " << juce::String (ms[0], 0) << " ms (" << juce::String (ms[0] / 300.0, 1) << "%); 1x differs from 4x by "
                      << juce::String (10.0 * std::log10 (diff / ref + 1e-30), 1) << " dB re signal\n";
        }
        // aliasing on a high, loud note: energy that isn't a harmonic of the note
        for (int stages : { 2, 1, 0 })
        {
            auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
            dynamic_cast<pe::CircuitPedal<pe::dv::ShoegazerModel>&> (*pedal).setOversamplingStages (stages);
            pedal->prepare (fs, 512, 2);
            auto k = defaultsFor (id);
            k[0] = 1.0f; k[2] = 0.9f;
            const auto f0 = 1318.5; // E6, the 24th fret on the high E string
            const int n = (int) (2.0 * fs);
            juce::AudioBuffer<float> b (2, n);
            for (int i = 0; i < n; ++i)
            {
                const auto v = 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * f0 * i / fs);
                b.setSample (0, i, v); b.setSample (1, i, v);
            }
            for (int pos = 0; pos < n; pos += 512)
            {
                juce::dsp::AudioBlock<float> blk (b);
                pedal->process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
            }
            double total = 0.0, harmonics = 0.0;
            const int a = (int) fs, e = n;
            for (int i = a; i < e; ++i) total += juce::square ((double) b.getSample (0, i));
            total /= (double) (e - a);
            for (int h = 1; h * f0 < fs * 0.5; ++h)
                harmonics += juce::square (toneMagnitude (b, 0, h * f0, a, e, fs)) * 0.5;
            std::cout << "High E (1319 Hz), high gain, " << (1 << stages) << "x: non-harmonic energy "
                      << juce::String (10.0 * std::log10 (std::max (1e-30, total - harmonics) / total), 1) << " dB re the output\n";
        }
        return 0;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--muff")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        muffulettaTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && (juce::String (argv[1]) == "--packrat" || juce::String (argv[1]) == "--bonsai"))
    {
        juce::String (argv[1]) == "--packrat" ? packRatTests() : bonsaiTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && (juce::String (argv[1]) == "--hotcake" || juce::String (argv[1]) == "--ocd"))
    {
        juce::String (argv[1]) == "--hotcake" ? hotCakeTests() : ocdTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--mxrphaser")
    {
        mxrPhaserTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--ce1")
    {
        for (int i = 0; i < 3; ++i) // --ce1 N runs one of its three parts
            if (argc < 3 || juce::String (argv[2]).getIntValue() == i)
                ce1Tests (i);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--dod")
    {
        dod250Tests();
        dod440Tests();
        dodGonkulatorTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--dynacomp")
    {
        dynaCompTests();
        std::cout << (failures == 0 ? "ALL PASSED\n" : juce::String (failures) + " FAILED\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--mxrdist")
    {
        mxrDistortionTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--clover")
    {
        cloverTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--multidrive")
    {
        multiDriveTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && (juce::String (argv[1]) == "--varidrive" || juce::String (argv[1]) == "--echodrive"))
    {
        // --echodrive N runs one of its four parts
        if (juce::String (argv[1]) == "--varidrive")
            varidriveTests();
        else
            for (int i = 0; i < 4; ++i)
                if (argc < 3 || juce::String (argv[2]).getIntValue() == i)
                    echodriveTests (i);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--valvedrive")
    {
        valveDriveTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--spx90")
    {
        spx90Tests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--spx90-dump")
    {
        spx90Dump (juce::File (argv[2]));
        return 0;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--carlmartin")
    {
        carlMartinTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--doublemuff")
    {
        doubleMuffTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--oxford")
    {
        oxfordTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--eq201")
    {
        eq201Tests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--fairfield")
    {
        fairfieldTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--flexpro")
    {
        flexProTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--fours")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        // --fours N runs one of its four parts (MM4, FM4, DM4, AM4)
        for (int i = 0; i < 4; ++i)
            if (argc < 3 || juce::String (argv[2]).getIntValue() == i)
                line6FoursTests (i);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--dl4")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        // --dl4 N runs one of its four parts
        for (int i = 0; i < 4; ++i)
            if (argc < 3 || juce::String (argv[2]).getIntValue() == i)
                dl4Tests (i);
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--reel")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        reelTests (argc >= 3 ? argv[2] : "");
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--moog")
    {
        juce::ScopedJuceInitialiser_GUI juce;
        moogTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--mini")
    {
        ssbsMiniTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--autopilot-curves")
    {
        autopilotCurveLevels();
        return 0;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--autopilot")
    {
        autopilotTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--longsword")
    {
        longswordTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--shields")
    {
        shieldsBlenderTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--godzilla")
    {
        godzillaTests();
    microSynthTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--klon")
    {
        klonTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--hm2")
    {
        hm2Tests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--od3")
    {
        od3Tests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--fuzzfactory")
    {
        fuzzFactoryTests();
    od3Tests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--classic")
    {
        classicPedalTests();
        std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
        return failures == 0 ? 0 : 1;
    }
    juce::ScopedJuceInitialiser_GUI juce;
    if (argc >= 2 && juce::String (argv[1]) == "--paint-speed") // how long the window takes to draw: whole, and just round one moving knob
    {
        PedalProcessor proc;
        for (const char* id : { "line6dl4", "bosshm2", "afterglow", "kloncentaur", "jhsmuffuletta", "drumrunner", "bossce2", "autopilot" })
            proc.addPedal (pe::findPedalType (id));
        for (int slot = 0; slot < pe::kMaxSlots; ++slot)
            proc.addLink (slot % pe::kNumLfos, pe::ModTarget::knob (slot, 0));
        PedalEditor ed (proc);
        ed.setZoom (1.0);
        ed.setStripOpen (true);
        const auto time = [&] (const juce::String& what, juce::Rectangle<int> area)
        {
            ed.createComponentSnapshot (area, true, 2.0f);
            const auto start = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 10; ++i)
                ed.createComponentSnapshot (area, true, 2.0f);
            std::cout << what << ": " << juce::String ((juce::Time::getMillisecondCounterHiRes() - start) / 10.0, 1) << " ms\n";
        };
        const auto around = [&] (int item)
        {
            auto& pedal = *ed.getBoard().getItems()[item];
            return ed.getLocalArea (&pedal, pedal.getLocalBounds()).withSizeKeepingCentre (80, 80);
        };
        for (const auto width : { 1040, 1700 })
        {
            ed.setSize (width, 760);
            ed.setFitBoard (false);
            time (juce::String (width) + " px wide, life-size: everything", ed.getLocalBounds());
            time ("  round a knob on the first pedal", around (0));
            time ("  the strip", ed.getStrip()->getBounds());
            ed.setFitBoard (true);
            time ("  fitted: everything", ed.getLocalBounds());
            for (int i = 0; i < 8; ++i)
                time ("  fitted: round the middle of pedal " + juce::String (i + 1), around (i));
        }
        // every step of zooming draws the window at another size
        juce::Array<double> steps;
        for (int i = 0; i < 12; ++i)
        {
            ed.zoomBoard (1.06f, { 700.0f, 200.0f });
            const auto start = juce::Time::getMillisecondCounterHiRes();
            ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f);
            steps.add (juce::Time::getMillisecondCounterHiRes() - start);
        }
        std::cout << "zooming in on all eight, ms for each step:";
        for (const auto ms : steps)
            std::cout << " " << juce::String (ms, 0);
        std::cout << "\n";
        return 0;
    }
    if (argc >= 4 && juce::String (argv[1]) == "--make-preset") // PedalTests --make-preset file.pedalboard pedalId... s1_k3:0.5... : a board as a preset file
    {
        juce::ScopedJuceInitialiser_GUI juce;
        PedalProcessor proc;
        for (int i = 3; i < argc; ++i)
            if (const juce::String arg (argv[i]); arg.containsChar (':'))
                proc.apvts.getParameter (arg.upToFirstOccurrenceOf (":", false, false))->setValueNotifyingHost (arg.fromFirstOccurrenceOf (":", false, false).getFloatValue());
            else
                proc.addPedal (pe::findPedalType (arg));
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[2]));
        proc.presets.setCurrentPresetName (file.getFileNameWithoutExtension());
        return proc.createStateXml()->writeTo (file) ? 0 : 1;
    }
    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
    {
        // PedalTests --snapshot out.png pedalId... : render the editor with those pedals on the board
        PedalProcessor proc;
        proc.setPlayConfigDetails (2, 2, 48000.0, 512);
        proc.prepareToPlay (48000.0, 512);
        // (a "--zoom=150" argument then zooms, in the window size that gives)
        int zoomPercent = 100, swapFor = -1, mapFor = -1;
        bool showBrowser = false, fit = false, showStrip = false;
        float boardScale = 1.0f;
        juce::Point<float> boardPoint;
        juce::String searchFor;
        juce::Point<int> snapshotSize { 1200, 560 };
        for (int i = 3; i < argc; ++i)
        {
            const juce::String arg (argv[i]);
            if (arg.startsWith ("--zoom="))
                zoomPercent = arg.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            else if (arg.startsWith ("--set=")) // --set=s1_k2:0.5 : a parameter, 0..1
                proc.apvts.getParameter (arg.fromFirstOccurrenceOf ("=", false, false).upToFirstOccurrenceOf (":", false, false))
                    ->setValueNotifyingHost (arg.fromLastOccurrenceOf (":", false, false).getFloatValue());
            else if (arg.startsWith ("--size=")) // --size=1200x560
                snapshotSize = { arg.fromFirstOccurrenceOf ("=", false, false).getIntValue(), arg.fromLastOccurrenceOf ("x", false, false).getIntValue() };
            else if (arg == "--browser" || arg.startsWith ("--search=")) // the browser open (and something typed in it)
            {
                showBrowser = true;
                searchFor = arg.fromFirstOccurrenceOf ("=", false, false);
            }
            else if (arg == "--fit")
                fit = true;
            else if (arg == "--strip") // the LFOs and the envelope follower
                showStrip = true;
            else if (arg.startsWith ("--link=")) // --link=0,2,3,0.4 : LFO 1 (4 = the envelope) moves slot 2's third knob (0 = on/off; slot 0: the Mixer's) by that much
            {
                const auto parts = juce::StringArray::fromTokens (arg.fromFirstOccurrenceOf ("=", false, false), ",", {});
                const auto slot = parts[1].getIntValue() - 1, control = parts[2].getIntValue() - 1;
                proc.setLinkAmount (parts[0].getIntValue(), slot < 0 ? pe::ModTarget::split (control) : control < 0 ? pe::ModTarget::onOff (slot) : pe::ModTarget::knob (slot, control), parts[3].getFloatValue(), false);
            }
            else if (arg.startsWith ("--map=")) // while mapping that source
                mapFor = arg.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            else if (arg.startsWith ("--board=")) // --board=1.5,600,200 : the board zoomed that far, at a point on it
            {
                const auto parts = juce::StringArray::fromTokens (arg.fromFirstOccurrenceOf ("=", false, false), ",", {});
                boardScale = parts[0].getFloatValue();
                boardPoint = { parts[1].getFloatValue(), parts[2].getFloatValue() };
            }
            else if (arg.startsWith ("--swap=")) // choosing a replacement for the pedal at this place
                swapFor = arg.fromFirstOccurrenceOf ("=", false, false).getIntValue();
            else if (arg.startsWith ("--splitter=")) // --splitter=1 : the Splitter there, the Mixer at the end
                proc.addSplitter (arg.fromFirstOccurrenceOf ("=", false, false).getIntValue());
            else if (arg.startsWith ("--onB=")) // --onB=2 : the third pedal on path B
                proc.setPath (proc.getChain()[(size_t) arg.fromFirstOccurrenceOf ("=", false, false).getIntValue()], 1);
            else if (arg.startsWith ("--move=")) // --move=4,2 : something from one place to another
                proc.movePedal (arg.fromFirstOccurrenceOf ("=", false, false).getIntValue(), arg.fromLastOccurrenceOf (",", false, false).getIntValue());
            else if (arg == "--hatch") // The Autopilot in the first slot, hatch open
                pe::setAutopilotHatchOpen (proc, proc.getChain()[0], true);
            else
                proc.addPedal (pe::findPedalType (arg));
        }
        renderRms (proc); // so the panel lights have something to show
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        dynamic_cast<PedalEditor&> (*ed).setZoom (1.0);
        ed->setSize (snapshotSize.x, snapshotSize.y);
        auto& editor = dynamic_cast<PedalEditor&> (*ed);
        editor.setZoom (zoomPercent / 100.0);
        editor.setFitBoard (fit);
        if (showStrip)
            editor.setStripOpen (true);
        editor.zoomBoard (boardScale, boardPoint);
        editor.getBoard().getModulation().setMapping (mapFor);
        if (showBrowser)
        {
            editor.setBrowserOpen (true);
            editor.getBrowser()->setSearch (searchFor);
        }
        if (swapFor >= 0)
            editor.startSwap (swapFor);
        if (editor.isBrowserOpen())
        {
            juce::SharedResourcePointer<pe::PedalPictures> pictures; // (they'd come in one by one)
            for (const auto type : editor.getBrowser()->getListed())
                pictures->draw (type);
        }
        for (int i = 0; i < 15; ++i) // lets meters and lamps catch up with the sound
        {
            renderRms (proc);
            juce::Timer::callPendingTimersSynchronously();
            juce::Thread::sleep (17);
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File out (argv[2]);
        out.deleteFile();
        juce::FileOutputStream os (out);
        return juce::PNGImageFormat().writeImageToStream (img, os) ? 0 : 5;
    }
    if (argc >= 2 && juce::String (argv[1]) == "--diag-cheese")
    {
        for (auto [curds, m] : { std::pair { 0.15, 1 }, { 0.5, 1 }, { 0.95, 1 }, { 0.5, 3 }, { 0.95, 3 } })
        {
            pe::lt::BigCheeseCircuit c;
            c.prepare (192000.0);
            c.setControls (curds, 0.5, (pe::lt::BigCheeseCircuit::Mode) m, true);
            c.reset();
            const auto& f = c.fuzzCircuit();
            std::cout << "curds " << curds << " mode " << m << ": ";
            for (int nd = 1; nd <= f.getNumNodes(); ++nd)
                std::cout << juce::String (f.voltage (nd), 3) << " ";
            double peak = 0; int iters = 0;
            for (int i = 0; i < 192000; ++i)
            {
                const auto y = c.process (0.02 * std::sin (2.0 * 3.14159 * 220.0 * i / 192000.0));
                if (i > 96000) peak = std::max (peak, std::abs (y));
                iters += c.lastIterations();
            }
            std::cout << " | out peak " << peak << " avg iters " << (double) iters / 192000.0 << "\n";
        }
        return 0;
    }
    if (argc >= 5 && juce::String (argv[1]) == "--render")
        return renderFile (argc, argv);

    const int boost = pe::findPedalType ("cleanboost");
    const int drive = pe::findPedalType ("testdrive");

    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    std::cout << "Empty board\n";
    const auto dryRms = renderRms (p);
    check (std::abs (dryRms - 0.25f / std::sqrt (2.0f)) < 0.01f, "unity gain with no pedals (rms " + juce::String (dryRms) + ")");

    std::cout << "Host parameter order\n";
    {
        // The Audio Unit's list: by version hint, then by the id's hash. Logic takes the folder order from it.
        PedalProcessor q;
        q.addPedal (drive);
        std::vector<juce::AudioProcessorParameterWithID*> list;
        for (auto* param : q.getParameters())
            list.push_back (dynamic_cast<juce::AudioProcessorParameterWithID*> (param));
        std::sort (list.begin(), list.end(), [] (auto* a, auto* b)
        {
            return std::make_pair (a->getVersionHint(), (juce::uint32) a->paramID.hashCode())
                 < std::make_pair (b->getVersionHint(), (juce::uint32) b->paramID.hashCode());
        });

        juce::StringArray folders;
        for (auto* param : list)
            for (auto* group : q.getParameterTree().getGroupsForParameter (param))
                folders.addIfNotAlreadyThere (group->getName());
        check (folders.joinIntoString (",").startsWith ("Slot 1,Slot 2,Slot 3,Slot 4,Slot 5,Slot 6,Slot 7,Slot 8,Splitter & Mixer,"), "slot folders: " + folders.joinIntoString (","));
        // newer parameters go after every older one: Logic finds saved automation by position
        bool behind = list.size() == 336 + 23;
        for (size_t i = 0; i < list.size(); ++i)
            behind = behind && (i >= 330) == (list[i]->getVersionHint() >= 5) && (i >= 336) == (list[i]->getVersionHint() == 6);
        check (behind, "the 330 parameters from before the Splitter keep their places, then its 6, then the limiter's and the LFOs' 23");

        bool sorted = true;
        for (int slot = 0; slot < pe::kMaxSlots; ++slot)
        {
            auto previous = q.apvts.getParameter (PedalProcessor::bypassParamId (slot))->getName (100);
            sorted = sorted && previous.startsWith (juce::String (slot + 1) + " ");
            for (int k = 0; k < pe::kKnobsPerPedal; ++k)
            {
                const auto name = q.apvts.getParameter (PedalProcessor::knobParamId (slot, k))->getName (100);
                sorted = sorted && previous.compareIgnoreCase (name) < 0;
                previous = name;
            }
        }
        check (sorted, "names sort in knob order, Bypass first");

        // saved boards keep "s1_bypass" for slot 1, as before the two ids were swapped
        setParam (q, PedalProcessor::bypassParamId (0), 1.0f);
        const auto xml = q.createStateXml();
        auto* saved1 = xml->getChildByAttribute ("id", "s1_bypass");
        auto* saved4 = xml->getChildByAttribute ("id", "s4_bypass");
        check (saved1 != nullptr && saved1->getDoubleAttribute ("value") > 0.5
                   && saved4 != nullptr && saved4->getDoubleAttribute ("value") < 0.5, "slot 1's bypass is saved as s1_bypass");
        PedalProcessor r;
        r.applyStateXml (*xml);
        check (r.apvts.getParameter (PedalProcessor::bypassParamId (0))->getValue() > 0.5f
                   && r.apvts.getParameter (PedalProcessor::bypassParamId (3))->getValue() < 0.5f, "slot 1's bypass is restored to slot 1");
    }

    std::cout << "Add / names\n";
    check (p.addPedal (boost), "add Clean Boost");
    check (p.addPedal (drive), "add Test Drive");
    check (chainString (p) == "cleanboost@0,testdrive@1", "chain order: " + chainString (p));
    check (p.apvts.getParameter ("s1_k1")->getName (100) == "1 Clean Boost: 01 Boost", "automation name: " + p.apvts.getParameter ("s1_k1")->getName (100));
    check (p.apvts.getParameter ("s2_k3")->getName (100) == "2 Test Drive: 03 Level", "automation name: " + p.apvts.getParameter ("s2_k3")->getName (100));
    check (p.apvts.getParameter ("s1_k1")->getCurrentValueAsText() == "5.0 dB", "knob text: " + p.apvts.getParameter ("s1_k1")->getCurrentValueAsText());
    check (renderRms (p) > 0.0f, "audio passes through two pedals");

    std::cout << "Reorder\n";
    setParam (p, "s1_k1", 0.9f); // distinctive boost value
    p.movePedal (1, 0);
    check (chainString (p) == "testdrive@1,cleanboost@0", "moved drive first: " + chainString (p));
    check (std::abs (p.apvts.getParameter ("s1_k1")->getValue() - 0.9f) < 1e-4f, "boost knob value moved with the pedal");

    std::cout << "Bypass\n";
    p.removePedalAt (0); // leave only the boost
    setParam (p, "s1_k1", 1.0f); // +20 dB
    const auto boosted = renderRms (p);
    setParam (p, PedalProcessor::bypassParamId (0), 1.0f);
    renderRms (p); // let the crossfade finish
    const auto bypassed = renderRms (p);
    check (std::abs (juce::Decibels::gainToDecibels (boosted / dryRms) - 20.0f) < 0.5f, "boost adds 20 dB (" + juce::String (juce::Decibels::gainToDecibels (boosted / dryRms), 2) + ")");
    check (std::abs (bypassed - dryRms) < 0.001f, "bypass returns the dry level");
    setParam (p, PedalProcessor::bypassParamId (0), 0.0f);

    std::cout << "Pre-gain / master\n";
    setParam (p, PedalProcessor::bypassParamId (0), 1.0f);
    setParam (p, PedalProcessor::preGainId, 6.0f);
    setParam (p, PedalProcessor::masterId, -12.0f);
    renderRms (p);
    const auto gained = renderRms (p);
    check (std::abs (juce::Decibels::gainToDecibels (gained / dryRms) + 6.0f) < 0.2f, "pre-gain +6 and master -12 = -6 dB (" + juce::String (juce::Decibels::gainToDecibels (gained / dryRms), 2) + ")");

    std::cout << "Save / restore\n";
    p.addPedal (drive, 0);
    setParam (p, "s2_k2", 0.123f);
    juce::MemoryBlock state;
    p.getStateInformation (state);

    PedalProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());
    check (chainString (restored) == chainString (p), "chain restored: " + chainString (restored));
    check (std::abs (restored.apvts.getParameter ("s2_k2")->getValue() - 0.123f) < 1e-4f, "knob restored");
    check (restored.apvts.getParameter (PedalProcessor::masterId)->getCurrentValueAsText() == "-12.0 dB", "master restored");

    {
        // a project saved when pedals had 12 knob parameters: no s*_k13 .. k20 in it
        juce::String text (juce::CharPointer_UTF8 (static_cast<const char*> (state.getData()) + 8), state.getSize() - 8);
        auto old = juce::parseXML (text);
        int removed = 0;
        if (old != nullptr)
            for (auto* e = old->getFirstChildElement(); e != nullptr;)
            {
                auto* next = e->getNextElement();
                const auto id = e->getStringAttribute ("id");
                if (id.contains ("_k") && id.fromLastOccurrenceOf ("_k", false, false).getIntValue() > pe::kVersion2KnobsPerPedal)
                {
                    old->removeChildElement (e, true);
                    ++removed;
                }
                e = next;
            }
        juce::MemoryBlock oldState;
        if (old != nullptr)
            juce::AudioProcessor::copyXmlToBinary (*old, oldState);
        PedalProcessor fromOld;
        fromOld.setStateInformation (oldState.getData(), (int) oldState.getSize());
        check (removed == pe::kMaxSlots * (pe::kKnobsPerPedal - pe::kVersion2KnobsPerPedal) && chainString (fromOld) == chainString (p)
                   && std::abs (fromOld.apvts.getParameter ("s2_k2")->getValue() - 0.123f) < 1e-4f,
               "a 12-knob project from before the board grew still loads (" + juce::String (removed) + " newer parameters missing)");
    }

    std::cout << "Zoom\n";
    {
        PedalEditor ed (p);
        ed.setZoom (1.0);
        ed.setSize (900, 500);
        auto find = [&ed] (auto&& self, juce::Component& c) -> pe::PedalComponent*
        {
            if (auto* found = dynamic_cast<pe::PedalComponent*> (&c))
                return found;
            for (auto* child : c.getChildren())
                if (auto* found = self (self, *child))
                    return found;
            return nullptr;
        };
        auto* pedal = find (find, ed);
        check (pedal != nullptr, "the editor shows the pedals");
        if (pedal != nullptr)
        {
            auto onScreen = [&] { return ed.getLocalArea (pedal, pedal->getLocalBounds()).getWidth(); };
            const int normal = onScreen();
            bool scales = true, fits = true;
            for (double z : { 1.1, 1.25, 1.5, 1.75, 2.0 })
            {
                ed.setZoom (z);
                scales = scales && std::abs (onScreen() - normal * z) <= 2.0;
                // whatever the window's size, the whole pedal is on the board (scrolling reaches it)
                fits = fits && pedal->getY() >= 0 && pedal->getBottom() <= pedal->getParentHeight();
            }
            check (scales, "every zoom step enlarges the pedals by that much");
            check (fits, "no zoom step cuts a pedal off");
            ed.setZoom (1.0);
            check (ed.getWidth() == 900 && ed.getHeight() == 500 && onScreen() == normal, "back at 100% the window is as it was");
        }
    }

    std::cout << "Board full / reset\n";
    while (p.addPedal (boost)) {}
    check ((int) p.getChain().size() == pe::kMaxSlots, "board holds " + juce::String (pe::kMaxSlots) + " pedals");
    p.resetBoard();
    check (p.getChain().empty(), "reset empties the board");
    check (p.apvts.getParameter (PedalProcessor::masterId)->getCurrentValueAsText() == "0.0 dB", "reset restores master");

    std::cout << "Tech 21 XXL\n";
    {
        const int xxl = pe::findPedalType ("tech21xxl");
        check (xxl >= 0 && p.addPedal (xxl), "add XXL");
        check (p.apvts.getParameter ("s1_k4")->getName (100) == "1 XXL: 04 Drive", "automation name: " + p.apvts.getParameter ("s1_k4")->getName (100));
        check (p.apvts.getParameter ("s1_k2")->getCurrentValueAsText() == "5.0", "tone text: " + p.apvts.getParameter ("s1_k2")->getCurrentValueAsText());
        check (p.apvts.getParameter ("s1_k1")->getCurrentValueAsText() == "0.0 dB", "level at noon is 0 dB: " + p.apvts.getParameter ("s1_k1")->getCurrentValueAsText());
        check (p.apvts.getParameter ("s1_k5")->getName (100) == "1 XXL: 05 Input", "automation name: " + p.apvts.getParameter ("s1_k5")->getName (100));
        check (p.apvts.getParameter ("s1_k5")->getCurrentValueAsText() == "0.0 dB", "input at noon is 0 dB: " + p.apvts.getParameter ("s1_k5")->getCurrentValueAsText());
        p.apvts.getParameter ("s1_k5")->setValueNotifyingHost (0.0f);
        const auto trimmedDown = renderRms (p, 0.002f);
        p.apvts.getParameter ("s1_k5")->setValueNotifyingHost (1.0f);
        const auto trimmedUp = renderRms (p, 0.002f);
        p.apvts.getParameter ("s1_k5")->setValueNotifyingHost (0.5f);
        check (trimmedUp > trimmedDown * 2.0f, "Input knob drives the circuit harder (" + juce::String (juce::Decibels::gainToDecibels (trimmedUp / trimmedDown), 1) + " dB more out)");
        const auto loud = renderRms (p);
        check (loud > dryRms * 0.05f && loud < dryRms * 4.0f, "XXL output level sane (" + juce::String (juce::Decibels::gainToDecibels (loud / dryRms), 1) + " dB re dry)");

        bool allFinite = true;
        for (float t : { 0.0f, 1.0f })
            for (float w : { 0.0f, 1.0f })
                for (float d : { 0.0f, 1.0f })
                {
                    p.apvts.getParameter ("s1_k2")->setValueNotifyingHost (t);
                    p.apvts.getParameter ("s1_k3")->setValueNotifyingHost (w);
                    p.apvts.getParameter ("s1_k4")->setValueNotifyingHost (d);
                    allFinite = allFinite && renderRms (p, 1.0f) > 0.0f;
                }
        check (allFinite, "finite, non-silent output at every knob extreme with a full-scale input");

        p.apvts.getParameter ("s1_k2")->setValueNotifyingHost (0.5f);
        p.apvts.getParameter ("s1_k3")->setValueNotifyingHost (0.5f);
        p.apvts.getParameter ("s1_k4")->setValueNotifyingHost (0.0f);
        const auto quietLow = renderRms (p, 0.002f);
        p.apvts.getParameter ("s1_k4")->setValueNotifyingHost (1.0f);
        const auto quietHigh = renderRms (p, 0.002f);
        check (quietHigh > quietLow * 1.5f, "more Drive = more gain on a quiet input (" + juce::String (juce::Decibels::gainToDecibels (quietHigh / quietLow), 1) + " dB)");

        // CPU: 10 s of stereo audio at 48 kHz
        pe::XXLDistortion pedal;
        pedal.prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> b (2, 512);
        pe::KnobValues k {}; k.fill (0.5f);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 48000 * 10 / 512; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int j = 0; j < 512; ++j)
                    b.setSample (ch, j, 0.3f * std::sin (0.03f * (float) (i * 512 + j)));
            juce::dsp::AudioBlock<float> blk (b);
            pedal.process (blk, k);
        }
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        check (ms < 2000.0, "CPU: 10 s of stereo XXL took " + juce::String (ms, 0) + " ms (" + juce::String (ms / 100.0, 1) + "% of one core)");
        p.resetBoard();
    }

    std::cout << "Hughes & Kettner Tube Factor\n";
    {
        const int tf = pe::findPedalType ("hktubefactor");
        check (tf >= 0 && p.addPedal (tf), "add Tube Factor");
        check (p.apvts.getParameter ("s1_k1")->getName (100) == "1 Tube Factor: 01 Drive", "automation name: " + p.apvts.getParameter ("s1_k1")->getName (100));
        check (p.apvts.getParameter ("s1_k4")->getCurrentValueAsText() == "Off", "Factor starts off: " + p.apvts.getParameter ("s1_k4")->getCurrentValueAsText());
        const auto level = renderRms (p);
        check (level > dryRms * 0.05f && level < dryRms * 4.0f, "Tube Factor output level sane (" + juce::String (juce::Decibels::gainToDecibels (level / dryRms), 1) + " dB re dry)");

        bool allFinite = true;
        for (float d : { 0.0f, 1.0f })
            for (float v : { 0.0f, 1.0f })
                for (float f : { 0.0f, 1.0f })
                {
                    p.apvts.getParameter ("s1_k1")->setValueNotifyingHost (d);
                    p.apvts.getParameter ("s1_k2")->setValueNotifyingHost (v);
                    p.apvts.getParameter ("s1_k4")->setValueNotifyingHost (f);
                    allFinite = allFinite && renderRms (p, 1.0f) > 0.0f;
                }
        check (allFinite, "finite, non-silent output at every control extreme with a full-scale input");

        p.apvts.getParameter ("s1_k2")->setValueNotifyingHost (0.5f);
        p.apvts.getParameter ("s1_k1")->setValueNotifyingHost (0.1f);
        p.apvts.getParameter ("s1_k4")->setValueNotifyingHost (0.0f);
        renderRms (p, 0.01f); // let the drive knob settle after the extremes above
        const auto off = renderRms (p, 0.01f);
        p.apvts.getParameter ("s1_k4")->setValueNotifyingHost (1.0f);
        renderRms (p, 0.01f);
        const auto on = renderRms (p, 0.01f);
        check (on > off * 2.0f, "Factor adds gain (" + juce::String (juce::Decibels::gainToDecibels (on / off), 1) + " dB)");

        // Voice switch: Post / Off / Pre all keep a usable level
        p.apvts.getParameter ("s1_k1")->setValueNotifyingHost (0.5f);
        p.apvts.getParameter ("s1_k2")->setValueNotifyingHost (1.0f);
        renderRms (p);
        const auto post = renderRms (p);
        p.apvts.getParameter ("s1_k6")->setValueNotifyingHost (1.0f);
        check (p.apvts.getParameter ("s1_k6")->getName (100) == "1 Tube Factor: 06 Voice", "automation name: " + p.apvts.getParameter ("s1_k6")->getName (100));
        check (p.apvts.getParameter ("s1_k6")->getCurrentValueAsText() == "Pre", "Voice text at 1: " + p.apvts.getParameter ("s1_k6")->getCurrentValueAsText());
        renderRms (p);
        const auto pre = renderRms (p);
        p.apvts.getParameter ("s1_k6")->setValueNotifyingHost (0.5f);
        check (p.apvts.getParameter ("s1_k6")->getCurrentValueAsText() == "Off", "Voice text at 0.5: " + p.apvts.getParameter ("s1_k6")->getCurrentValueAsText());
        renderRms (p);
        const auto voiceOff = renderRms (p);
        auto dbRe = [&] (float x) { return juce::Decibels::gainToDecibels (x / post); };
        check (pre > 0.0f && std::abs (dbRe (pre)) < 12.0f, "Voice Pre keeps a usable level (" + juce::String (dbRe (pre), 1) + " dB vs Post)");
        check (voiceOff > 0.0f && std::abs (dbRe (voiceOff)) < 12.0f, "Voice Off keeps a usable level (" + juce::String (dbRe (voiceOff), 1) + " dB vs Post)");
        p.apvts.getParameter ("s1_k6")->setValueNotifyingHost (0.0f);

        pe::TubeFactor pedal;
        pedal.prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> b (2, 512);
        pe::KnobValues k {}; k.fill (0.5f); k[3] = 1.0f;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 48000 * 10 / 512; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int j = 0; j < 512; ++j)
                    b.setSample (ch, j, 0.3f * std::sin (0.03f * (float) (i * 512 + j)));
            juce::dsp::AudioBlock<float> blk (b);
            pedal.process (blk, k);
        }
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        check (ms < 3000.0, "CPU: 10 s of stereo Tube Factor took " + juce::String (ms, 0) + " ms (" + juce::String (ms / 100.0, 1) + "% of one core)");
        p.resetBoard();
    }

    runPedalGroups (part, parts);

    {
        std::cout << "12 controls per pedal\n";
        PedalProcessor q;
        check (q.apvts.getParameter ("s8_k12") != nullptr, "slot 8 has a 12th knob parameter");
        q.addPedal (pe::findPedalType ("lovetonedoppelganger"));
        check (q.apvts.getParameter ("s1_k12")->getName (100) == "1 Doppelganger: 12 Dual LFO", "automation name: " + q.apvts.getParameter ("s1_k12")->getName (100));
        q.addPedal (pe::findPedalType ("lovetonemeatball"));
        check (q.apvts.getParameter ("s2_k10")->getCurrentValueAsText() == "3", "rotary text: " + q.apvts.getParameter ("s2_k10")->getCurrentValueAsText());
    }

    std::cout << "Mono in, stereo out\n";
    PedalProcessor mono;
    mono.setPlayConfigDetails (1, 2, 48000.0, 512);
    mono.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    for (int i = 0; i < 256; ++i)
        buf.setSample (0, i, 0.5f);
    buf.clear (1, 0, 256);
    mono.processBlock (buf, midi);
    check (std::abs (buf.getSample (1, 100) - buf.getSample (0, 100)) < 1e-9f && buf.getSample (0, 100) > 0.4f, "mono signal copied to both outputs");
    {
        // a ping-pong delay on a mono track
        PedalProcessor pp;
        pp.setPlayConfigDetails (1, 2, 48000.0, 512);
        pp.prepareToPlay (48000.0, 512);
        pp.addPedal (pe::findPedalType ("ibanezde7"));
        pp.apvts.getParameter ("s1_k7")->setValueNotifyingHost (1.0f); // Ping-Pong
        pp.apvts.getParameter ("s1_k1")->setValueNotifyingHost (1.0f); // Delay Level
        double diff = 0.0;
        for (int b = 0; b < 40; ++b)
        {
            juce::AudioBuffer<float> blk (2, 512);
            blk.clear();
            if (b == 0)
                for (int i = 0; i < 96; ++i)
                    blk.setSample (0, i, 0.4f * (float) std::sin (0.065 * i));
            pp.processBlock (blk, midi);
            for (int i = 0; i < 512; ++i)
                diff += std::abs (blk.getSample (0, i) - blk.getSample (1, i));
        }
        check (diff > 1.0, "mono track: Ping-Pong makes the two outputs differ (" + juce::String (diff, 1) + ")");
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\n" + std::to_string (failures) + " FAILURE(S)\n");
    return failures == 0 ? 0 : 1;
}
