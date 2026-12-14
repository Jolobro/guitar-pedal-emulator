#pragma once

// The King Of Gear Oxford Drive V2: the component model in OxfordDriveCircuit.h with the values
// fitted to the user's own pedal (OxfordDriveFit.h).
//
// Controls as on the pedal: Bass, Contour, Treble, Gain, Volume, the CLIP toggle (Si / LED /
// asy, top to bottom) and the VOICE toggle ('91 / '01 / '88, top to bottom).
// Unlike the real pedal, every CLIP/VOICE combination comes out equally loud (a fixed trim per
// mode, from the fit), and Volume at noon is unity gain at Gain 5 with the tone knobs at noon.

#include "CircuitPedal.h"
#include "OxfordDriveFit.h"

namespace pe
{
namespace oxd
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { bass, contour, treble, gain, volume, clip, voice };

    /** Switch value (bottom 0, middle 0.5, top 1) to CLIP mode: top Si, middle LED, bottom asym. */
    static int clipMode (float v) noexcept { return v >= 0.75f ? Circuit::si : (v >= 0.25f ? Circuit::led : Circuit::asym); }
    /** Switch value to VOICE: top '91, middle '01, bottom '88. */
    static int voiceMode (float v) noexcept { return v >= 0.75f ? Circuit::v91 : (v >= 0.25f ? Circuit::v01 : Circuit::v88); }

    /** Volume pot (100k audio taper) as a gain: 1 at noon, about +21 dB fully up. */
    static double volumeGain (float v) noexcept { return cs::audioTaper (v) / cs::audioTaper (0.5); }

    void prepare (double fs)
    {
        // One circuit per CLIP position (the diodes are part of the structure); only the
        // selected one runs.
        for (int m = 0; m < 3; ++m)
        {
            circuits[(size_t) m].setParams (fittedParams());
            circuits[(size_t) m].prepare (fs, m);
        }
        reset();
    }

    void reset()
    {
        for (auto& c : circuits)
            c.reset();
    }

    void setControls (const KnobValues& k)
    {
        const auto m = clipMode (k[clip]);
        const auto v = voiceMode (k[voice]);
        circuits[(size_t) m].setControls (k[gain], k[bass], k[contour], k[treble], v);
        if (m != active)
        {
            circuits[(size_t) m].reset(); // a toggle flick: start the new diodes from rest
            active = m;
        }
        outGain = volumeGain (k[volume]) * modeTrim (m, v);
    }

    double process (double vin) noexcept { return circuits[(size_t) active].process (vin) * outGain; }

    int activeClip() const noexcept { return active; }
    const Circuit& circuit (int m) const noexcept { return circuits[(size_t) m]; }

private:
    std::array<Circuit, 3> circuits;
    int active = Circuit::si;
    double outGain = 1.0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace oxd

class OxfordDrive final : public CircuitPedal<oxd::Model>
{
public:
    OxfordDrive() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        PedalInfo info { "tkogoxforddrive", "Oxford Drive", "The King Of Gear",
                         juce::Colour (0xff161616), juce::Colour (0xffd9b45a),
                         {
                             { "Bass", 0.5f, oxd::dial },
                             { "Contour", 0.5f, oxd::dial },
                             { "Treble", 0.5f, oxd::dial },
                             { "Gain", 0.5f, oxd::dial },
                             { "Volume", 0.5f, oxd::dial },
                             { "Clip", 1.0f, [] (float v) { const char* n[] = { "Si", "LED", "Asym" }; return juce::String (n[oxd::Model::clipMode (v)]); } },
                             { "Voice", 1.0f, [] (float v) { const char* n[] = { "'91", "'01", "'88" }; return juce::String (n[oxd::Model::voiceMode (v)]); } },
                         } };
        for (auto i : { oxd::Model::clip, oxd::Model::voice })
        {
            info.knobs[(size_t) i].isSwitch = true;
            info.knobs[(size_t) i].isThreeWay = true;
        }
        info.knobs[oxd::Model::clip].positionNames = { "asy", "LED", "Si" };
        info.knobs[oxd::Model::voice].positionNames = { "'88", "'01", "'91" };
        return info;
    }
};
} // namespace pe
