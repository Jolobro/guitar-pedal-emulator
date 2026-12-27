// The Autopilot tests. Included by EngineTests.cpp (uses its helpers).

static void autopilotTests()
{
    std::cout << "The Autopilot\n";
    using K = pe::Autopilot::Knob;
    const juce::String id = "autopilot";
    const auto note = [] (float amp) { return [amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); }; };

    // Defaults = the Test Drive, sample for sample (after the 20 ms knob smoothing)
    {
        auto td = defaultsFor ("testdrive");
        auto ap = defaultsFor (id);
        for (float d : { 0.1f, 0.4f, 1.0f })
        {
            td[0] = ap[K::drive] = d;
            const auto a = runPedal ("testdrive", td, 0.5, note (0.2f));
            const auto b = runPedal (id, ap, 0.5, note (0.2f));
            float worst = 0.0f;
            for (int i = 4800; i < a.getNumSamples(); ++i)
                worst = juce::jmax (worst, std::abs (a.getSample (0, i) - b.getSample (0, i)));
            check (worst < 1e-5f, "Autopilot: defaults match the Test Drive at Drive " + juce::String (d, 1) + " (max diff " + juce::String (worst, 8) + ")");
        }
    }

    // Gate: hiss well below the threshold is muted, a note is not
    {
        auto k = defaultsFor (id);
        k[K::gate] = 0.6f; // -60 dBFS
        juce::Random r (1);
        const auto hiss = runPedal (id, k, 1.0, [&r] (int) { return 0.0001f * (r.nextFloat() * 2.0f - 1.0f); });
        const auto played = runPedal (id, k, 1.0, note (0.1f));
        check (rmsOf (hiss, 0, 24000, 48000) < 1e-7f && rmsOf (played, 0, 24000, 48000) > 0.05f, "Autopilot: Gate mutes hiss and passes notes");
    }

    // Handling cuts lows before the clipper
    {
        auto k = defaultsFor (id);
        const auto flat = sineGainDb (id, k, 60.0, 0.0005f);
        k[K::handling] = 1.0f;
        const auto cut = sineGainDb (id, k, 60.0, 0.0005f);
        check (flat - cut > 12.0f, "Autopilot: Handling cuts 60 Hz (" + juce::String (flat - cut, 1) + " dB)");
    }

    // Boost: the Clean Boost in front of the clipper (+5 dB at its default, small signal)
    {
        auto k = defaultsFor (id);
        const auto off = sineGainDb (id, k, 220.0, 0.0005f);
        k[K::boost] = 1.0f;
        const auto on = sineGainDb (id, k, 220.0, 0.0005f);
        check (std::abs (on - off - 5.0f) < 0.2f, "Autopilot: Boost adds the Clean Boost's 5 dB before the drive (" + juce::String (on - off, 2) + " dB)");
    }

    // Special, Sustain: a quiet and a loud note come out closer in level
    {
        auto spread = [&] (bool on)
        {
            auto k = defaultsFor (id);
            k[K::drive] = 0.0f;
            k[K::special] = on ? 1.0f : 0.0f;
            k[K::depth] = 1.0f;
            return sineGainDb (id, k, 220.0, 0.01f) + 20.0f * std::log10 (0.01f) - (sineGainDb (id, k, 220.0, 0.3f) + 20.0f * std::log10 (0.3f));
        };
        const auto off = spread (false), on = spread (true);
        check (std::abs (on) < 3.0f && std::abs (off) > 20.0f, "Autopilot: Sustain evens out quiet and loud notes (" + juce::String (off, 1) + " -> " + juce::String (on, 1) + " dB)");
    }

    // Special, Freeze: a note keeps sounding after the guitar stops
    {
        auto k = defaultsFor (id);
        k[K::specialType] = 0.5f;
        auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        p->prepare (48000.0, 512, 2);
        const int n = 96000;
        juce::AudioBuffer<float> o (2, n);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
                o.setSample (ch, i, i < 48000 ? 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0) : 0.0f);
        for (int pos = 0; pos < n; pos += 512)
        {
            k[K::special] = pos >= 38400 ? 1.0f : 0.0f; // stomp it while the note is still playing
            juce::dsp::AudioBlock<float> blk (o);
            p->process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
        }
        const auto hum = toneMagnitude (o, 0, 220.0, 72000, 96000);
        check (hum > 0.05, "Autopilot: Freeze keeps the note going after the input stops (" + juce::String (hum, 3) + ")");
    }

    // Special, Feedback: a held note grows its octave
    {
        auto octave = [&] (bool on)
        {
            auto k = defaultsFor (id);
            k[K::specialType] = 1.0f;
            k[K::special] = on ? 1.0f : 0.0f;
            k[K::drive] = 0.2f;
            const auto o = runPedal (id, k, 4.0, note (0.05f));
            return toneMagnitude (o, 0, 440.0, 144000, 192000) / toneMagnitude (o, 0, 220.0, 144000, 192000);
        };
        const auto off = octave (false), on = octave (true);
        check (on > off * 10.0, "Autopilot: Feedback blooms into the octave (" + juce::String (off, 4) + " -> " + juce::String (on, 4) + " of the note)");
    }

    // Curve: 5 settings, level-matched within 3 dB of Tanh on a guitar-level note at Drive noon
    {
        auto levelOf = [&] (int c)
        {
            auto k = defaultsFor (id);
            k[K::drive] = 0.5f;
            k[K::curve] = pe::rotaryValue (c, pe::Autopilot::numCurves);
            return juce::Decibels::gainToDecibels (rmsOf (runPedal (id, k, 0.6, note (0.1f)), 0, 14400, 28800));
        };
        const auto ref = levelOf (0);
        bool ok = true;
        juce::String line = "        curve levels re Tanh (dB):";
        for (int c = 1; c < pe::Autopilot::numCurves; ++c)
        {
            const auto diff = levelOf (c) - ref;
            line << " " << juce::String (diff, 1);
            ok = ok && std::abs (diff) < 3.0f;
        }
        std::cout << line << "\n";
        check (ok, "Autopilot: every curve is level-matched to Tanh");
        auto k = defaultsFor (id);
        k[K::curve] = 1.0f;
        check (pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info.knobs[K::curve].format (1.0f) == "Rectifier", "Autopilot: the Curve knob's last step is Rectifier");
    }

    // Stages: more stages = more gain and a squarer wave (Tanh)
    {
        auto k = defaultsFor (id);
        k[K::drive] = 0.3f;
        const auto one = sineGainDb (id, k, 220.0, 0.001f);
        k[K::stages] = 1.0f; // 4x
        const auto ten = sineGainDb (id, k, 220.0, 0.001f);
        check (ten - one > 20.0f, "Autopilot: 4 stages add gain (" + juce::String (one, 1) + " -> " + juce::String (ten, 1) + " dB)");
    }

    // Knee: both ends stay within 3 dB of tanh's level
    {
        auto levelAt = [&] (float kn)
        {
            auto k = defaultsFor (id);
            k[K::drive] = 0.5f;
            k[K::knee] = kn;
            return juce::Decibels::gainToDecibels (rmsOf (runPedal (id, k, 0.6, note (0.1f)), 0, 14400, 28800));
        };
        const auto mid = levelAt (0.5f), soft = levelAt (0.0f), hard = levelAt (1.0f);
        std::cout << "        Knee levels re tanh (dB): softest " << juce::String (soft - mid, 1) << ", hardest " << juce::String (hard - mid, 1) << "\n";
        check (std::abs (soft - mid) < 3.0f && std::abs (hard - mid) < 3.0f, "Autopilot: Knee ends are level-matched");
    }

    // EQ: each band boosts and cuts its own range and is flat at noon (small signal, so no clipping)
    {
        const std::pair<int, double> bands[] { { K::bass, 40.0 }, { K::middle, 600.0 }, { K::treble, 10000.0 } };
        for (const auto& [knob, hz] : bands)
        {
            auto k = defaultsFor (id);
            const auto flat = sineGainDb (id, k, hz, 0.0005f);
            k[(size_t) knob] = 1.0f;
            const auto up = sineGainDb (id, k, hz, 0.0005f) - flat;
            k[(size_t) knob] = 0.0f;
            const auto down = sineGainDb (id, k, hz, 0.0005f) - flat;
            check (std::abs (up - 12.0f) < 1.0f && std::abs (down + 12.0f) < 1.0f,
                   "Autopilot: EQ band at " + juce::String (hz, 0) + " Hz (" + juce::String (up, 1) + " / " + juce::String (down, 1) + " dB)");
        }
    }

    // VU meter: shows the distortion, whatever the volume (needle 0..1; 0 VU is 0.71 along the dial)
    {
        const auto guitar = [] (float rms) { return [rms] (int i) // a note with six harmonics
        {
            double v = 0.0;
            for (int h = 1; h <= 6; ++h) v += std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * h * i / 48000.0 + h) / h;
            return (float) (rms * v / 0.8636);
        }; };
        const auto needle = [&] (const pe::KnobValues& k, const std::function<float (int)>& in)
        {
            auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
            p->prepare (48000.0, 512, 2);
            juce::AudioBuffer<float> o (2, 48000);
            for (int i = 0; i < o.getNumSamples(); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    o.setSample (ch, i, in (i));
            for (int pos = 0; pos < o.getNumSamples(); pos += 512)
                p->process (juce::dsp::AudioBlock<float> (o).getSubBlock ((size_t) pos, (size_t) juce::jmin (512, o.getNumSamples() - pos)), k);
            return p->light (0) * 0.70795f;
        };
        const auto hiss = [r = juce::Random (1)] (int) mutable { return 0.0001f * (r.nextFloat() * 2.0f - 1.0f); };

        const auto base = defaultsFor (id);
        const auto normal = needle (base, guitar (0.08f));
        auto off = 0.0f;
        for (auto [knob, v] : { std::pair { K::level, 0.0f }, { K::level, 1.0f }, { K::filter, 0.0f }, { K::filter, 1.0f }, { K::bass, 1.0f }, { K::middle, 0.0f }, { K::treble, 1.0f } })
        {
            auto k = base;
            k[(size_t) knob] = v;
            off = juce::jmax (off, std::abs (needle (k, guitar (0.08f)) - normal));
        }
        check (off < 0.005f, "Autopilot: Level, Filter and the EQ don't move the VU meter (" + juce::String (off, 4) + " at most)");

        for (int c = 0; c < pe::Autopilot::numCurves; ++c)
        {
            juce::String line;
            auto last = -1.0f, first = 0.0f;
            bool rises = true;
            for (float d : { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
            {
                auto k = base;
                k[K::curve] = pe::rotaryValue (c, pe::Autopilot::numCurves);
                k[K::drive] = d;
                const auto now = needle (k, guitar (0.08f));
                if (last < 0.0f) first = now;
                rises = rises && now >= last - 0.005f;
                last = now;
                line << " " << juce::String (now, 2);
            }
            check (rises && last > 0.9f && first < (c == pe::Autopilot::rectifier ? 0.65f : 0.15f), "Autopilot: the VU meter rises with Drive," + line + " (curve " + juce::String (c) + ")");
        }

        auto k = base;
        const auto soft = needle (k, guitar (0.03f)), hard = needle (k, guitar (0.2f));
        k[K::boost] = 1.0f; k[K::boostLevel] = 0.5f;
        const auto boosted = needle (k, guitar (0.08f));
        k = base; k[K::stages] = pe::rotaryValue (1, pe::Autopilot::maxStages);
        const auto twice = needle (k, guitar (0.08f));
        check (soft < normal - 0.05f && hard > normal + 0.1f && boosted > normal + 0.1f && twice > normal + 0.1f, "Autopilot: picking harder, Boost and Stages move it too ("
               + juce::String (soft, 2) + " soft, " + juce::String (normal, 2) + " normal, " + juce::String (hard, 2) + " hard, " + juce::String (boosted, 2) + " boosted, " + juce::String (twice, 2) + " with 2 stages)");

        k = base; k[K::drive] = 1.0f;
        const auto silent = needle (k, [&] (int i) { return i < 24000 ? guitar (0.08f) (i) : 0.0f; }), idle = needle (k, hiss);
        k[K::curve] = 1.0f; // Rectify
        const auto idleRectify = needle (k, hiss);
        k = base; k[K::drive] = 1.0f; k[K::stages] = 1.0f; k[K::gate] = 0.6f;
        const auto gated = needle (k, hiss);
        check (silent < 0.01f && idle < 0.02f && idleRectify < 0.12f && gated < 0.01f, "Autopilot: the VU meter rests when you do (" + juce::String (silent, 3) + " after a note, "
               + juce::String (idle, 3) + " hiss, " + juce::String (idleRectify, 3) + " hiss in Rectify, " + juce::String (gated, 3) + " hiss behind the Gate)");
    }

    // The drawn panel: buttons set their parameters, the hatch opens and closes
    {
        PedalProcessor proc;
        proc.addPedal (pe::findPedalType (id));
        const auto slot = proc.getChain()[0];
        auto face = pe::makeAutopilotFace (proc, slot);
        std::function<juce::Component* (juce::Component&, const juce::String&)> find = [&] (juce::Component& c, const juce::String& name) -> juce::Component*
        {
            if (c.getName() == name) return &c;
            for (auto* child : c.getChildren())
                if (auto* f = find (*child, name)) return f;
            return nullptr;
        };
        auto click = [&] (const juce::String& name)
        {
            auto* c = find (*face, name);
            if (c == nullptr) return;
            const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), { 5.0f, 5.0f }, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, { 5.0f, 5.0f }, now, 1, false);
            c->mouseDown (e);
            c->mouseUp (e);
        };
        auto value = [&] (int k) { return proc.apvts.getParameter (PedalProcessor::knobParamId (slot, k))->getValue(); };
        bool ok = true;
        const auto& knobs = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info.knobs;
        for (const auto& [knob, count] : { std::pair<int, int> { K::curve, 4 }, { K::stages, 4 }, { K::slope, 2 }, { K::specialType, 3 } })
            for (int i = count; --i >= 0;)
            {
                click (knobs[(size_t) knob].name + " " + juce::String (i + 1));
                ok = ok && pe::rotaryIndex (value (knob), count) == i;
            }
        check (ok, "Autopilot: every Curve, Stages, Slope and Special Type button selects its setting");
        for (auto k : { K::drive, K::filter, K::level, K::handling, K::gate, K::speed, K::boostLevel, K::depth, K::knee, K::bass, K::middle, K::treble })
        {
            auto* s = dynamic_cast<juce::Slider*> (find (*face, knobs[(size_t) k].name));
            if (s != nullptr) s->setValue (0.31, juce::sendNotificationSync);
            ok = ok && s != nullptr && std::abs (value (k) - 0.31f) < 1.0e-4f;
        }
        check (ok, "Autopilot: all 12 knobs on the panel move their parameters");
        click ("Boost"); click ("Special"); click ("Pedal");
        const auto bypass = [&] { return proc.apvts.getParameter (PedalProcessor::bypassParamId (slot))->getValue(); };
        ok = value (K::boost) > 0.5f && value (K::special) > 0.5f && bypass() > 0.5f;
        click ("Boost"); click ("Special"); click ("Pedal");
        check (ok && value (K::boost) < 0.5f && value (K::special) < 0.5f && bypass() < 0.5f, "Autopilot: Boost, Special and Pedal buttons switch on and off");
        ok = ! pe::isAutopilotHatchOpen (proc, slot);
        auto animate = [] { for (int i = 0; i < 40; ++i) { juce::Timer::callPendingTimersSynchronously(); juce::Thread::sleep (17); } };
        auto insideShown = [&] { return find (*face, "Knee")->getParentComponent()->isVisible(); };
        ok = ok && ! insideShown();
        click ("Hatch");
        animate();
        ok = ok && pe::isAutopilotHatchOpen (proc, slot) && insideShown();
        click ("Hatch");
        animate();
        check (ok && ! insideShown() && ! pe::isAutopilotHatchOpen (proc, slot), "Autopilot: the hatch opens and closes");
    }

    // Extreme settings stay finite and bounded
    {
        bool ok = true;
        for (float sl : { 0.0f, 1.0f })
            for (int c = 0; c < pe::Autopilot::numCurves; ++c)
                {
                    auto k = defaultsFor (id);
                    k[K::slope] = sl;
                    k[K::drive] = 1.0f; k[K::handling] = 1.0f; k[K::level] = 1.0f; k[K::gate] = 1.0f;
                    k[K::boost] = 1.0f; k[K::boostLevel] = 1.0f; k[K::special] = 1.0f; k[K::depth] = 1.0f; k[K::specialType] = sl; k[K::curve] = pe::rotaryValue (c, pe::Autopilot::numCurves); k[K::stages] = 1.0f; k[K::knee] = (float) (c % 2);
                    k[K::bass] = k[K::middle] = k[K::treble] = 1.0f;
                    const auto o = runPedal (id, k, 0.5, note (0.5f));
                    for (int i = 0; i < o.getNumSamples(); ++i)
                        if (! std::isfinite (o.getSample (0, i)) || std::abs (o.getSample (0, i)) > 20.0f)
                            ok = false;
                }
        check (ok, "Autopilot: extreme settings stay finite and bounded");
    }
}

/** PedalTests --autopilot-curves : output level of every curve at a few Drive settings (for volume matching). */
static void autopilotCurveLevels()
{
    using K = pe::Autopilot::Knob;
    for (float amp : { 0.03f, 0.1f, 0.3f })
        for (float d : { 0.2f, 0.5f, 0.8f })
        {
            juce::String line = "amp " + juce::String (amp) + " drive " + juce::String (d) + ":";
            for (int c = 0; c < pe::Autopilot::numCurves; ++c)
            {
                auto k = defaultsFor ("autopilot");
                k[K::drive] = d;
                k[K::curve] = pe::rotaryValue (c, pe::Autopilot::numCurves);
                const auto o = runPedal ("autopilot", k, 0.6, [amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
                line << " " << juce::String (juce::Decibels::gainToDecibels (rmsOf (o, 0, 14400, 28800)), 1);
            }
            std::cout << line << "\n";
        }
}
