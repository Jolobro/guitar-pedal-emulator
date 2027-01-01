#include "PedalCatalog.h"

#include <map>

namespace pe
{
const juce::StringArray& effectTypes()
{
    static const juce::StringArray order { "Boost & Utility", "Overdrive", "Distortion", "Fuzz",
                                           "Filter", "Modulation", "Pitch", "Delay", "Reverb", "Multi-Effect", "Other" };
    return order;
}

juce::String effectTypeOf (const PedalInfo& info)
{
    // New pedals: add a line here (unlisted ones land in "Other").
    static const std::map<juce::String, juce::String> types {
        { "cleanboost", "Boost & Utility" },
        { "noisegate", "Boost & Utility" },
        { "testdrive", "Boost & Utility" },
        { "fairfieldaccountant", "Boost & Utility" },
        { "carlmartincomplimiter", "Boost & Utility" },
        { "jhsclover", "Boost & Utility" },
        { "mxrdynacomp", "Boost & Utility" },
        { "dbatsa2", "Boost & Utility" },

        { "hktubefactor", "Overdrive" },
        { "hktubeman", "Overdrive" },
        { "tech21doubledrive", "Overdrive" },
        { "tech21bassdriver", "Overdrive" },
        { "hkrotosphere", "Modulation" },
        { "marshallbluesbreaker", "Overdrive" },
        { "bossod3", "Overdrive" },
        { "tkogoxforddrive", "Overdrive" },
        { "lovetonebrownsource", "Overdrive" },
        { "ehxdoublemuff", "Overdrive" },
        { "kloncentaur", "Overdrive" },
        { "crowtherhotcake", "Overdrive" },
        { "fulltoneocd", "Overdrive" },
        { "eaelongsword", "Overdrive" },
        { "ebsvalvedrive", "Overdrive" },
        { "ebsmultidrive", "Overdrive" },
        { "sibvaridrive", "Overdrive" },
        { "autopilot", "Overdrive" },
        { "tkogeq201", "Overdrive" },
        { "fairfieldbarbershop", "Overdrive" },
        { "jhsbonsai", "Overdrive" },
        { "moogmf109s", "Overdrive" },

        { "faultline", "Distortion" },
        { "heliopause", "Distortion" }, // (where Logic keeps its Bitcrusher)
        { "tech21xxl", "Distortion" },
        { "tech21sansamp", "Distortion" },
        { "marshallguvnor", "Distortion" },
        { "bixonicexpandora", "Distortion" },
        { "bosshm2", "Distortion" },
        { "fendergodzilla", "Distortion" },
        { "fairfield20more", "Distortion" },
        { "fairfieldrogerthat", "Distortion" },
        { "jhspackrat", "Distortion" },
        { "mxrdistortion", "Distortion" },
        { "dod250", "Overdrive" },
        { "dod440", "Filter" },
        { "dodgonkulator", "Modulation" },

        { "lovetonebigcheese", "Fuzz" },
        { "rogermayeraxisfuzz", "Fuzz" },
        { "rogermayeroctavia", "Fuzz" },
        { "solasoundmk4hybrid", "Fuzz" },
        { "devievershoegazer", "Fuzz" },
        { "zvexfuzzfactory", "Fuzz" },
        { "zvexfuzzfactory7", "Fuzz" },
        { "jhsmuffuletta", "Fuzz" },
        { "ssbsmini", "Fuzz" },
        { "manticflexpro", "Fuzz" },
        { "fendershieldsblender", "Fuzz" },
        { "dbafuzzwar", "Fuzz" },
        { "dbaabsolutedestruction", "Fuzz" },
        { "gliderfuzz", "Fuzz" },

        { "dunlopcrybaby", "Filter" },
        { "lovetonemeatball", "Filter" },
        { "ehxmicrosynth", "Filter" },
        { "moogmf101s", "Filter" },
        { "moogmf105s", "Filter" },

        { "lovetonedoppelganger", "Modulation" },
        { "lovetonewobulator", "Modulation" },
        { "lovetoneringstinger", "Modulation" },
        { "lovetoneflange", "Modulation" },
        { "bossce1", "Modulation" },
        { "mxrphaser", "Modulation" },
        { "ehxsmallstone", "Modulation" },
        { "ehxbadstone", "Modulation" },
        { "ehxsmallclone", "Modulation" },
        { "ehxechoflanger", "Modulation" },
        { "eqdrainbowmachine", "Modulation" },
        { "fairfieldshallowwater", "Modulation" },
        { "dbaspacebender", "Modulation" },
        { "fairfieldrandysrevenge", "Modulation" },
        { "moogmf102s", "Modulation" },
        { "moogmf103s", "Modulation" },
        { "moogmf108s", "Modulation" },
        { "skywave", "Modulation" },
        { "twelveclocks", "Modulation" },
        { "porchlight", "Modulation" },
        { "waxandwane", "Modulation" },

        { "digitechwhammy", "Pitch" },
        { "allclear", "Pitch" },
        { "moogmf107s", "Pitch" },

        { "ibanezde7", "Delay" },
        { "murmuration", "Delay" },
        { "ehxdeluxememoryman", "Delay" },
        { "sibechodrive", "Delay" },
        { "mtlasmcountto5", "Delay" },
        { "fairfieldmeetmaude", "Delay" },
        { "chaseblissmood", "Delay" },
        { "moogmf104s", "Delay" },

        { "drumrunner", "Delay" },
        { "line6dl4", "Delay" },
        { "line6mm4", "Modulation" },
        { "line6fm4", "Filter" },
        { "line6dm4", "Distortion" },
        { "line6am4", "Overdrive" },

        { "afterglow", "Reverb" },
        { "thinice", "Reverb" },
        { "dbarooms", "Reverb" },
        { "yamahaspx90er2", "Reverb" },

        { "chaseblisslostfound", "Multi-Effect" },
        { "dewpoint", "Multi-Effect" },
        { "deadreckoning", "Multi-Effect" },
        { "sayagain", "Multi-Effect" },
        { "twindeck", "Modulation" },
        { "chaseblissbadmood", "Delay" },

        { "bossbd2", "Overdrive" },
        { "bossds1", "Distortion" },
        { "bossmt2", "Distortion" },
        { "bossdf2", "Distortion" },
        { "bossmz2", "Distortion" },
        { "bossfz5", "Fuzz" },
        { "bossce2", "Modulation" },
        { "bossdc2", "Modulation" },
        { "bossvb2", "Modulation" },
        { "bossbf3", "Modulation" },
        { "bosstr2", "Modulation" },
        { "bosspn2", "Modulation" },
        { "bosssl2", "Modulation" },
        { "bossdm2", "Delay" },
        { "bossdd8", "Delay" },
        { "bosste2", "Delay" },
        { "bossrv6", "Reverb" },
        { "bossps2", "Pitch" },
        { "bossmo2", "Pitch" },
        { "bosstw1", "Filter" },
        { "bossaw3", "Filter" },
        { "bossac3", "Filter" },
    };
    const auto it = types.find (info.id);
    return it != types.end() ? it->second : juce::String ("Other");
}

juce::String makerOf (const PedalInfo& info)
{
    return (info.maker == "Utility" || info.maker == "Placeholder") ? juce::String ("Utility") : info.maker;
}

bool matchesSearch (const PedalInfo& info, const juce::String& typed)
{
    const juce::String punctuation ("-'./&+, ");
    const auto text = (info.name + " " + info.maker + " " + effectTypeOf (info) + " " + info.menuNote).toLowerCase();
    const auto squeezed = text.removeCharacters (punctuation);
    if (const auto whole = typed.toLowerCase().removeCharacters (punctuation); whole.isNotEmpty() && squeezed.contains (whole))
        return true;
    for (const auto& word : juce::StringArray::fromTokens (typed.toLowerCase(), " ", {}))
        if (const auto plain = word.removeCharacters (punctuation); plain.isNotEmpty() && ! text.contains (word) && ! squeezed.contains (plain))
            return false;
    return true;
}
} // namespace pe
