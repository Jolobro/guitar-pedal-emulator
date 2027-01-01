#include "Pedal.h"

#include "Afterglow.h"
#include "BixonicExpandora.h"
#include "BossBuckets.h"
#include "BossCE1.h"
#include "BossDigital.h"
#include "BossDrives.h"
#include "BossMotion.h"
#include "BossOD3.h"
#include "BossHM2.h"
#include "CarlMartinCompressor.h"
#include "ChaseBlissBadMood.h"
#include "ChaseBlissMood.h"
#include "ChaseBlissLostFound.h"
#include "CleanBoost.h"
#include "CrowtherHotCake.h"
#include "DeviEverShoegazer.h"
#include "DeadReckoning.h"
#include "DewPoint.h"
#include "DigiTechWhammy.h"
#include "DBAAbsoluteDestruction.h"
#include "DBAFuzzWar.h"
#include "DBARooms.h"
#include "DBASpaceBender.h"
#include "DBATotalSonicAnnihilation.h"
#include "DOD250.h"
#include "DOD440.h"
#include "DODGonkulator.h"
#include "DrumRunner.h"
#include "DunlopWah.h"
#include "EAELongsword.h"
#include "EBSMultiDrive.h"
#include "EBSValveDrive.h"
#include "SIBEchodrive.h"
#include "SIBVaridrive.h"
#include "EHXBadStone.h"
#include "EHXDeluxeMemoryMan.h"
#include "EHXDoubleMuff.h"
#include "EHXEchoflanger.h"
#include "EHXMicroSynth.h"
#include "EHXSmallClone.h"
#include "EHXSmallStone.h"
#include "EQDRainbowMachine.h"
#include "Fairfield20More.h"
#include "FairfieldAccountant.h"
#include "FairfieldBarbershop.h"
#include "FairfieldMeetMaude.h"
#include "FairfieldRandysRevenge.h"
#include "FairfieldRogerThat.h"
#include "FairfieldShallowWater.h"
#include "FenderGodzilla.h"
#include "FenderShieldsBlender.h"
#include "FulltoneOCD.h"
#include "GliderFuzz.h"
#include "IbanezDE7.h"
#include "JHSBonsai.h"
#include "MXRDistortion.h"
#include "MXRDynaComp.h"
#include "JHSClover.h"
#include "JHSMuffuletta.h"
#include "JHSPackRat.h"
#include "KlonCentaur.h"
#include "Line6AM4.h"
#include "Line6DL4.h"
#include "Line6DM4.h"
#include "Line6FM4.h"
#include "Line6MM4.h"
#include "LovetoneBigCheese.h"
#include "LovetoneBrownSource.h"
#include "LovetoneDoppelganger.h"
#include "LovetoneFlange.h"
#include "LovetoneMeatball.h"
#include "LovetoneRingStinger.h"
#include "LovetoneWobulator.h"
#include "Marshall.h"
#include "ManticFlexPro.h"
#include "MontrealCountTo5.h"
#include "MoogMF101S.h"
#include "MoogMF102S.h"
#include "MoogMF103S.h"
#include "MoogMF104S.h"
#include "MoogMF105S.h"
#include "MoogMF107S.h"
#include "MoogMF108S.h"
#include "MoogMF109S.h"
#include "MXRPhaser.h"
#include "NoiseGate.h"
#include "OxfordDrive.h"
#include "RogerMayer.h"
#include "SayAgain.h"
#include "Skywave.h"
#include "ThinIce.h"
#include "Murmuration.h"
#include "TwelveClocks.h"
#include "AllClear.h"
#include "FaultLine.h"
#include "PorchLight.h"
#include "Heliopause.h"
#include "WaxAndWane.h"
#include "SmallsoundBigsoundMini.h"
#include "SolaSoundToneBender.h"
#include "TestDrive.h"
#include "Autopilot.h"
#include "HKRotosphere.h"
#include "HKTubeman.h"
#include "TKOGEQ201.h"
#include "Tech21BassDriver.h"
#include "Tech21DoubleDrive.h"
#include "Tech21SansAmp.h"
#include "TubeFactor.h"
#include "TwinDeck.h"
#include "XXLDistortion.h"
#include "YamahaSPX90.h"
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
        makeType<Autopilot>(),
        makeType<NoiseGate>(),
        makeType<XXLDistortion>(),
        makeType<Tech21SansAmp>(),
        makeType<Tech21DoubleDrive>(),
        makeType<Tech21BassDriver>(),
        makeType<TubeFactor>(),
        makeType<HKTubeman>(),
        makeType<HKRotosphere>(),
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
        makeType<BossCE1>(),
        makeType<JHSMuffuletta>(),
        makeType<JHSPackRat>(),
        makeType<JHSBonsai>(),
        makeType<JHSClover>(),
        makeType<OxfordDrive>(),
        makeType<KlonCentaur>(),
        makeType<CrowtherHotCake>(),
        makeType<FulltoneOCD>(),
        makeType<EAELongsword>(),
        makeType<MXRDistortion>(),
        makeType<TKOGEQ201>(),
        makeType<FenderGodzilla>(),
        makeType<FenderShieldsBlender>(),
        makeType<EQDRainbowMachine>(),
        makeType<DigiTechWhammy>(),
        makeType<ChaseBlissMood>(),
        makeType<ChaseBlissBadMood>(),
        makeType<EHXMicroSynth>(),
        makeType<SmallsoundBigsoundMini>(),
        makeType<FairfieldAccountant>(),
        makeType<FairfieldBarbershop>(),
        makeType<Fairfield20More>(),
        makeType<FairfieldRogerThat>(),
        makeType<FairfieldShallowWater>(),
        makeType<FairfieldMeetMaude>(),
        makeType<FairfieldRandysRevenge>(),
        makeType<ChaseBlissLostFound>(),
        makeType<MoogMF101S>(),
        makeType<MoogMF102S>(),
        makeType<MoogMF103S>(),
        makeType<MoogMF104S>(),
        makeType<MoogMF105S>(),
        makeType<MoogMF107S>(),
        makeType<MoogMF108S>(),
        makeType<MoogMF109S>(),
        makeType<ManticFlexPro>(),
        makeType<TwinDeck>(),
        makeType<DrumRunner>(),
        makeType<Afterglow>(),
        makeType<EBSValveDrive>(),
        makeType<EBSMultiDrive>(),
        makeType<CarlMartinCompressor>(),
        makeType<YamahaSPX90>(),
        makeType<Line6DL4>(),
        makeType<Line6MM4>(),
        makeType<Line6FM4>(),
        makeType<Line6DM4>(),
        makeType<Line6AM4>(),
        makeType<SIBVaridrive>(),
        makeType<SIBEchodrive>(),
        makeType<DunlopWah>(),
        makeType<MXRPhaser>(),
        makeType<DOD250>(),
        makeType<DOD440>(),
        makeType<DODGonkulator>(),
        makeType<BossBD2>(),
        makeType<BossDS1>(),
        makeType<BossMT2>(),
        makeType<BossFZ5>(),
        makeType<BossDF2>(),
        makeType<BossMZ2>(),
        makeType<BossCE2>(),
        makeType<BossDC2>(),
        makeType<BossVB2>(),
        makeType<BossBF3>(),
        makeType<BossTR2>(),
        makeType<BossPN2>(),
        makeType<BossSL2>(),
        makeType<BossDM2>(),
        makeType<BossDD8>(),
        makeType<BossTE2>(),
        makeType<BossRV6>(),
        makeType<BossPS2>(),
        makeType<BossMO2>(),
        makeType<BossTW1>(),
        makeType<BossAW3>(),
        makeType<BossAC3>(),
        makeType<MXRDynaComp>(),
        makeType<DBATotalSonicAnnihilation>(),
        makeType<DBAFuzzWar>(),
        makeType<DBAAbsoluteDestruction>(),
        makeType<DBASpaceBender>(),
        makeType<DBARooms>(),
        makeType<GliderFuzz>(),
        makeType<Skywave>(),
        makeType<DewPoint>(),
        makeType<DeadReckoning>(),
        makeType<SayAgain>(),
        makeType<ThinIce>(),
        makeType<Murmuration>(),
        makeType<TwelveClocks>(),
        makeType<AllClear>(),
        makeType<FaultLine>(),
        makeType<PorchLight>(),
        makeType<Heliopause>(),
        makeType<WaxAndWane>(),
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

bool canSoundByItself (int typeIndex)
{
    // New pedals with an echo, a reverb, a loop, a sequencer or an oscillation of their own: add them here.
    static const juce::StringArray ids {
        // delays
        "ibanezde7", "ehxdeluxememoryman", "sibechodrive", "fairfieldmeetmaude", "moogmf104s", "drumrunner",
        "bossdm2", "bossdd8", "bosste2", "bossps2", "twindeck", "ehxechoflanger",
        // loopers, samplers and anything that can hold a note
        "line6dl4", "mtlasmcountto5", "chaseblissmood", "chaseblissbadmood", "chaseblisslostfound", "eqdrainbowmachine",
        // fuzzes that go on once a note has set them off
        "zvexfuzzfactory", "zvexfuzzfactory7", "devievershoegazer",
        // a chorus and a vibe that howl
        "dbaspacebender", "skywave",
        // a choir, echoes and birds
        "dewpoint",
        // it remembers
        "deadreckoning",
        // its echoes and its room, and notes that hang on
        "sayagain",
        // reverbs
        "afterglow", "bossrv6", "yamahaspx90er2", "dbarooms",
        // a lake, a flock of echoes, a chord that hangs in the air while time stands still, and a wheel that takes its time to stop
        "thinice", "murmuration", "twelveclocks", "allclear",
        // ground that goes on breaking, and a probe whose answers are still on their way
        "faultline", "heliopause",
        // feedback loops
        "dbatsa2"
    };
    static const std::vector<bool> byType = []
    {
        std::vector<bool> can;
        for (const auto& type : getPedalTypes())
            can.push_back (ids.contains (type.info.id));
        return can;
    }();
    return juce::isPositiveAndBelow (typeIndex, (int) byType.size()) && byType[(size_t) typeIndex];
}

juce::String formatPercent (float normalised)
{
    return juce::String (juce::roundToInt (normalised * 100.0f)) + "%";
}
} // namespace pe
