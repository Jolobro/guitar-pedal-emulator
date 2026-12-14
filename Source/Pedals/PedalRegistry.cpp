#include "Pedal.h"

#include "BixonicExpandora.h"
#include "BossOD3.h"
#include "BossHM2.h"
#include "ChaseBlissMood.h"
#include "CleanBoost.h"
#include "DeviEverShoegazer.h"
#include "DigiTechWhammy.h"
#include "EHXBadStone.h"
#include "EHXDeluxeMemoryMan.h"
#include "EHXDoubleMuff.h"
#include "EHXEchoflanger.h"
#include "EHXMicroSynth.h"
#include "EHXSmallClone.h"
#include "EHXSmallStone.h"
#include "EQDRainbowMachine.h"
#include "FenderGodzilla.h"
#include "IbanezDE7.h"
#include "JHSMuffuletta.h"
#include "KlonCentaur.h"
#include "LovetoneBigCheese.h"
#include "LovetoneBrownSource.h"
#include "LovetoneDoppelganger.h"
#include "LovetoneFlange.h"
#include "LovetoneMeatball.h"
#include "LovetoneRingStinger.h"
#include "LovetoneWobulator.h"
#include "Marshall.h"
#include "MontrealCountTo5.h"
#include "OxfordDrive.h"
#include "RogerMayer.h"
#include "SmallsoundBigsoundMini.h"
#include "SolaSoundToneBender.h"
#include "TestDrive.h"
#include "TKOGEQ201.h"
#include "TubeFactor.h"
#include "XXLDistortion.h"
#include "ZvexFuzzFactory.h"

namespace pe
{
namespace
{
template <typename PedalClass>
PedalType makeType()
{
    return { PedalClass::makeInfo(), [] { return std::make_unique<PedalClass>(); } };
}
} // namespace

const std::vector<PedalType>& getPedalTypes()
{
    // Add new pedals here. Order = order in the "Add Pedal" menu.
    static const std::vector<PedalType> types {
        makeType<CleanBoost>(),
        makeType<TestDrive>(),
        makeType<XXLDistortion>(),
        makeType<TubeFactor>(),
        makeType<LovetoneBigCheese>(),
        makeType<LovetoneBrownSource>(),
        makeType<LovetoneMeatball>(),
        makeType<LovetoneDoppelganger>(),
        makeType<LovetoneWobulator>(),
        makeType<LovetoneRingStinger>(),
        makeType<LovetoneFlange>(),
        makeType<RogerMayerAxisFuzz>(),
        makeType<RogerMayerOctavia>(),
        makeType<SolaSoundToneBender>(),
        makeType<MarshallGuvnor>(),
        makeType<MarshallBluesbreaker>(),
        makeType<BixonicExpandora>(),
        makeType<DeviEverShoegazer>(),
        makeType<IbanezDE7>(),
        makeType<ZvexFuzzFactory>(),
        makeType<ZvexFuzzFactory7>(),
        makeType<EHXDeluxeMemoryMan>(),
        makeType<EHXSmallStone>(),
        makeType<EHXBadStone>(),
        makeType<EHXSmallClone>(),
        makeType<EHXEchoflanger>(),
        makeType<EHXDoubleMuff>(),
        makeType<MontrealCountTo5>(),
        makeType<BossOD3>(),
        makeType<BossHM2>(),
        makeType<JHSMuffuletta>(),
        makeType<OxfordDrive>(),
        makeType<KlonCentaur>(),
        makeType<TKOGEQ201>(),
        makeType<FenderGodzilla>(),
        makeType<EQDRainbowMachine>(),
        makeType<DigiTechWhammy>(),
        makeType<ChaseBlissMood>(),
        makeType<EHXMicroSynth>(),
        makeType<SmallsoundBigsoundMini>(),
    };
    return types;
}

int findPedalType (const juce::String& id)
{
    const auto& types = getPedalTypes();
    for (int i = 0; i < (int) types.size(); ++i)
        if (types[(size_t) i].info.id == id)
            return i;
    return -1;
}

juce::String formatPercent (float normalised)
{
    return juce::String (juce::roundToInt (normalised * 100.0f)) + "%";
}
} // namespace pe
