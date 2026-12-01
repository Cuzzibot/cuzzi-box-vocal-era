#include "Presets.h"
#include "Parameters.h"

namespace cb
{
namespace
{
using namespace pid;

const EraSetting kNone[] = { { easySpace, 50 }, { noise, 18 } };

// Ike's own starting point (from the Nov 30 mix of his vocal): soul era,
// tube condenser, VOX levelling, doubler, wet polished plate + echo.
const EraSetting kIke[] = {
    { inTrim, 2 }, { noise, 20 }, { mic, 0 }, { micColor, 40 }, { hpf, 90 }, { warmth, 10 },
    { eq2Freq, 230 }, { eq2Gain, -3 }, { eq2Q, 1 }, { eq3Freq, 2600 }, { eq3Gain, 2.5f }, { eq3Q, 0.8f },
    { presence, 55 }, { presFreq, 3500 }, { air, 35 }, { airFreq, 11000 }, { tame, 35 }, { deessFreq, 6000 },
    { compMode, 2 }, { smooth, 55 }, { ride, 10 }, { drive, 20 }, { echoSync, 0 }, { echoLowCut, 350 },
    { echoHighCut, 4000 }, { echoWow, 15 }, { spaceType, 0 }, { widthMode, 1 }, { toneTilt, 40 },
    { echo, 55 }, { echoTime, 341 }, { echoFeedback, 40 }, { echoDuck, 45 }, { space, 82 }, { spaceDecay, 3.0f },
    { spacePreDelay, 40 }, { spaceDamp, 45 }, { spaceDuck, 35 }, { width, 35 }, { output, 3.5f },
    { tuneRefMode, 1 } };

// Clean modern pop/R&B lead: upfront, bright, short plate, little echo.
const EraSetting kCleanLead[] = {
    { noise, 20 }, { echo, 10 }, { space, 18 }, { spaceDecay, 1.2f }, { presence, 35 }, { air, 40 }, { smooth, 50 }, { tame, 40 }, { width, 25 } };

// Rap / spoken upfront: dry, dense, de-essed, doubled.
const EraSetting kRapUpfront[] = {
    { noise, 22 }, { echo, 8 }, { space, 14 }, { spaceType, 2 }, { spaceDecay, 0.8f }, { smooth, 65 }, { tame, 45 }, { drive, 35 }, { width, 30 }, { widthMode, 1 } };

// Dreamy / ambient: long plate, dotted echo, wide.
const EraSetting kDreamy[] = {
    { noise, 16 }, { echo, 55 }, { echoFeedback, 50 }, { space, 75 }, { spaceDecay, 4.0f }, { spacePreDelay, 50 }, { width, 55 },
    { spaceDuck, 40 }, { echoDuck, 45 }, { air, 30 } };

// Roots dub throws: the Kingston era with more echo splash.
const EraSetting kRootsThrow[] = { { noise, 18 }, { echo, 60 }, { echoFeedback, 62 }, { echoDuck, 15 } };

const StarterPreset kPresets[] = {
    { "Roots Dub",        "Reggae / Dub",  "70s roots: dynamic mic, tape, spring and long echo throws", 0, kNone, (int) std::size (kNone) },
    { "Roots Dub Throws", "Reggae / Dub",  "Roots dub with echo that is allowed to splash",            0, kRootsThrow, (int) std::size (kRootsThrow) },
    { "80s Soul",         "Soul / R&B",    "Warm tube, smooth opto, big plate",                        1, kNone, (int) std::size (kNone) },
    { "90s R&B",          "Soul / R&B",    "Silky, bright and polished",                               2, kNone, (int) std::size (kNone) },
    { "Clean Lead",       "Pop / R&B",     "Upfront, bright, short plate, little echo",                2, kCleanLead, (int) std::size (kCleanLead) },
    { "2000s",            "Hip-Hop / Pop", "Tight, punchy, crisp doubles",                             3, kNone, (int) std::size (kNone) },
    { "Modern Trap",      "Hip-Hop / Trap","Hard tune lane, dense, bright, wide",                      4, kNone, (int) std::size (kNone) },
    { "Rap Upfront",      "Hip-Hop / Trap","Dry, dense and in your face",                              4, kRapUpfront, (int) std::size (kRapUpfront) },
    { "Dreamy",           "Ambient",       "Long plate, dotted echo, wide",                            1, kDreamy, (int) std::size (kDreamy) },
    { "Ike Sound",        "Ike",           "Ike's polished wet soul vocal",                            1, kIke, (int) std::size (kIke) },
};
} // namespace

int getNumStarterPresets() { return (int) std::size (kPresets); }
const StarterPreset& getStarterPreset (int index) { return kPresets[juce::jlimit (0, getNumStarterPresets() - 1, index)]; }

void applyStarterPreset (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto& p = getStarterPreset (index);
    applyEra (apvts, p.era);
    auto set = [&apvts] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            prm->endChangeGesture();
        }
    };
    for (auto* id : { easyClean, easyWarm, easyBig, easySpace }) set (id, 50.0f);
    set (easyTune, 0.0f);
    for (int i = 0; i < p.numOverrides; ++i) set (p.overrides[i].paramId, p.overrides[i].value);
}
} // namespace cb
