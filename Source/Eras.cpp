#include "Eras.h"
#include "Parameters.h"

namespace cb
{
namespace
{
using namespace pid;

// Mic index: 0 Vintage Tube Condenser, 1 Ribbon, 2 70s Dynamic,
//            3 Broadcast Dynamic, 4 Modern Bright Condenser, 5 Phone
// compMode: 0 Opto, 1 FET, 2 Vox.  satMode: 0 Tape, 1 Tube, 2 Console.
// spaceType: 0 Plate, 1 Spring, 2 Room.  widthMode: 0 Micro Shift, 1 Doubler, 2 Wide.
// echoNote: 0 1/2, 1 1/4D, 2 1/4, 3 1/4T, 4 1/8D, 5 1/8, 6 1/8T, 7 1/16

// 70s KINGSTON DUB - the roots lane: dynamic mic into tape, warm and dark,
// spring tank, long filtered echo throws that are allowed to splash.
const EraSetting kKingston[] = {
    { mic, 2 }, { micProx, 60 }, { micColor, 65 },
    { tame, 25 }, { deessFreq, 5500 }, { deessRange, 8 },
    { smoothRes, 15 }, { resDepth, 6 }, { resSpeed, 35 }, { resSharp, 40 },
    { smooth, 45 }, { compMode, 0 }, { compThresh, -22 }, { compRatio, 3 }, { compAttack, 15 }, { compRelease, 300 },
    { drive, 40 }, { satMode, 0 }, { satMaxDrive, 22 }, { satBias, 20 },
    { hpf, 90 }, { warmth, 40 }, { warmFreq, 200 }, { presence, 15 }, { presFreq, 3200 }, { air, -25 }, { airFreq, 10000 },
    { eq1Freq, 120 }, { eq1Gain, 0 }, { eq2Freq, 900 }, { eq2Gain, 1.5f }, { eq2Q, 0.8f },
    { eq3Freq, 2500 }, { eq3Gain, 0 }, { eq3Q, 1 }, { eq4Freq, 9000 }, { eq4Gain, -2 },
    { echo, 45 }, { echoSync, 1 }, { echoNote, 1 }, { echoTime, 450 }, { echoFeedback, 58 },
    { echoLowCut, 280 }, { echoHighCut, 2800 }, { echoWow, 45 }, { echoDuck, 20 },
    { space, 35 }, { spaceType, 1 }, { spaceDecay, 2.2f }, { spacePreDelay, 10 }, { spaceDamp, 55 }, { spaceDuck, 20 }, { spaceLowCut, 120 },
    { width, 15 }, { widthMode, 1 }, { dblDelay, 18 }, { dblDetune, 5 }, { widthLowCut, 200 },
    { mix, 100 }, { output, -1 },
    { ride, 20 }, { rideTarget, -18 }, { rideSpeed, 50 }, { toneTilt, -20 },
};

// 80s SOUL - tube condenser, smooth opto, silky plate, polished but warm.
const EraSetting kSoul[] = {
    { mic, 0 }, { micProx, 50 }, { micColor, 55 },
    { tame, 35 }, { deessFreq, 6500 }, { deessRange, 10 },
    { smoothRes, 25 }, { resDepth, 7 }, { resSpeed, 45 }, { resSharp, 50 },
    { smooth, 50 }, { compMode, 0 }, { compThresh, -24 }, { compRatio, 4 }, { compAttack, 12 }, { compRelease, 220 },
    { drive, 25 }, { satMode, 1 }, { satMaxDrive, 20 }, { satBias, 35 },
    { hpf, 80 }, { warmth, 25 }, { warmFreq, 180 }, { presence, 20 }, { presFreq, 4000 }, { air, 20 }, { airFreq, 12000 },
    { eq1Freq, 120 }, { eq1Gain, 0 }, { eq2Freq, 400 }, { eq2Gain, -1 }, { eq2Q, 1 },
    { eq3Freq, 2500 }, { eq3Gain, 0 }, { eq3Q, 1 }, { eq4Freq, 10000 }, { eq4Gain, 0 },
    { echo, 20 }, { echoSync, 1 }, { echoNote, 5 }, { echoTime, 250 }, { echoFeedback, 25 },
    { echoLowCut, 200 }, { echoHighCut, 5000 }, { echoWow, 20 }, { echoDuck, 40 },
    { space, 40 }, { spaceType, 0 }, { spaceDecay, 2.6f }, { spacePreDelay, 30 }, { spaceDamp, 40 }, { spaceDuck, 30 }, { spaceLowCut, 120 },
    { width, 35 }, { widthMode, 1 }, { dblDelay, 14 }, { dblDetune, 7 }, { widthLowCut, 220 },
    { mix, 100 }, { output, -1 },
    { ride, 30 }, { rideTarget, -18 }, { rideSpeed, 50 }, { toneTilt, 0 },
};

// 90s R&B - tube condenser, console glue, more air, stacked-vocal width.
const EraSetting kRnb[] = {
    { mic, 0 }, { micProx, 45 }, { micColor, 45 },
    { tame, 40 }, { deessFreq, 7000 }, { deessRange, 10 },
    { smoothRes, 30 }, { resDepth, 8 }, { resSpeed, 50 }, { resSharp, 55 },
    { smooth, 55 }, { compMode, 0 }, { compThresh, -26 }, { compRatio, 4.5f }, { compAttack, 8 }, { compRelease, 160 },
    { drive, 30 }, { satMode, 2 }, { satMaxDrive, 20 }, { satBias, 25 },
    { hpf, 90 }, { warmth, 10 }, { warmFreq, 160 }, { presence, 25 }, { presFreq, 4500 }, { air, 35 }, { airFreq, 12500 },
    { eq1Freq, 120 }, { eq1Gain, 0 }, { eq2Freq, 350 }, { eq2Gain, -1.5f }, { eq2Q, 1.2f },
    { eq3Freq, 2500 }, { eq3Gain, 0 }, { eq3Q, 1 }, { eq4Freq, 12000 }, { eq4Gain, 1 },
    { echo, 15 }, { echoSync, 1 }, { echoNote, 4 }, { echoTime, 280 }, { echoFeedback, 25 },
    { echoLowCut, 250 }, { echoHighCut, 6000 }, { echoWow, 15 }, { echoDuck, 50 },
    { space, 35 }, { spaceType, 0 }, { spaceDecay, 1.8f }, { spacePreDelay, 25 }, { spaceDamp, 35 }, { spaceDuck, 35 }, { spaceLowCut, 120 },
    { width, 45 }, { widthMode, 0 }, { dblDelay, 12 }, { dblDetune, 9 }, { widthLowCut, 250 },
    { mix, 100 }, { output, -1.5f },
    { ride, 40 }, { rideTarget, -18 }, { rideSpeed, 50 }, { toneTilt, 10 },
};

// 2000s NEPTUNES/TIMBALAND lane - bright condenser, punchy FET, dry and tight
// up front, short slap/16th echoes, small bright plate.
const EraSetting kTwoK[] = {
    { mic, 4 }, { micProx, 40 }, { micColor, 35 },
    { tame, 45 }, { deessFreq, 7500 }, { deessRange, 12 },
    { smoothRes, 35 }, { resDepth, 8 }, { resSpeed, 60 }, { resSharp, 60 },
    { smooth, 65 }, { compMode, 2 }, { compThresh, -26 }, { compRatio, 6 }, { compAttack, 3 }, { compRelease, 80 },
    { drive, 30 }, { satMode, 2 }, { satMaxDrive, 18 }, { satBias, 20 },
    { hpf, 100 }, { warmth, 0 }, { warmFreq, 180 }, { presence, 35 }, { presFreq, 5000 }, { air, 45 }, { airFreq, 13000 },
    { eq1Freq, 120 }, { eq1Gain, 0 }, { eq2Freq, 300 }, { eq2Gain, -2 }, { eq2Q, 1.2f },
    { eq3Freq, 3000 }, { eq3Gain, 1 }, { eq3Q, 1 }, { eq4Freq, 12000 }, { eq4Gain, 1.5f },
    { echo, 12 }, { echoSync, 1 }, { echoNote, 7 }, { echoTime, 120 }, { echoFeedback, 20 },
    { echoLowCut, 300 }, { echoHighCut, 7000 }, { echoWow, 5 }, { echoDuck, 55 },
    { space, 15 }, { spaceType, 0 }, { spaceDecay, 0.9f }, { spacePreDelay, 15 }, { spaceDamp, 25 }, { spaceDuck, 40 }, { spaceLowCut, 120 },
    { width, 55 }, { widthMode, 0 }, { dblDelay, 9 }, { dblDetune, 11 }, { widthLowCut, 300 },
    { mix, 100 }, { output, 0 },
    { ride, 45 }, { rideTarget, -18 }, { rideSpeed, 50 }, { toneTilt, 20 },
};

// MODERN TRAP lane - bright condenser slammed by FET, saturated, very airy,
// wide doubles, quarter-note throws ducked hard so the words stay clean.
const EraSetting kTrap[] = {
    { mic, 4 }, { micProx, 55 }, { micColor, 40 },
    { tame, 55 }, { deessFreq, 7500 }, { deessRange, 14 },
    { smoothRes, 45 }, { resDepth, 10 }, { resSpeed, 70 }, { resSharp, 65 },
    { smooth, 75 }, { compMode, 2 }, { compThresh, -30 }, { compRatio, 8 }, { compAttack, 1 }, { compRelease, 60 },
    { drive, 45 }, { satMode, 1 }, { satMaxDrive, 24 }, { satBias, 40 },
    { hpf, 120 }, { warmth, -10 }, { warmFreq, 180 }, { presence, 30 }, { presFreq, 4500 }, { air, 55 }, { airFreq, 14000 },
    { eq1Freq, 120 }, { eq1Gain, 0 }, { eq2Freq, 300 }, { eq2Gain, -2.5f }, { eq2Q, 1.4f },
    { eq3Freq, 2500 }, { eq3Gain, 0 }, { eq3Q, 1 }, { eq4Freq, 14000 }, { eq4Gain, 2 },
    { echo, 30 }, { echoSync, 1 }, { echoNote, 2 }, { echoTime, 400 }, { echoFeedback, 30 },
    { echoLowCut, 350 }, { echoHighCut, 6000 }, { echoWow, 10 }, { echoDuck, 75 },
    { space, 25 }, { spaceType, 0 }, { spaceDecay, 1.4f }, { spacePreDelay, 20 }, { spaceDamp, 30 }, { spaceDuck, 60 }, { spaceLowCut, 120 },
    { width, 60 }, { widthMode, 0 }, { dblDelay, 11 }, { dblDetune, 13 }, { widthLowCut, 320 },
    { mix, 100 }, { output, -1 },
    { ride, 50 }, { rideTarget, -18 }, { rideSpeed, 50 }, { toneTilt, 25 },
};

template <size_t N>
constexpr int count (const EraSetting (&)[N]) { return (int) N; }

const Era kEras[] = {
    { "70s Kingston Dub", "70s DUB", "70s", kKingston, count (kKingston) },
    { "80s Soul", "80s SOUL", "80s", kSoul, count (kSoul) },
    { "90s R&B", "90s R&B", "90s", kRnb, count (kRnb) },
    { "2000s Neptunes/Timbaland", "2000s", "00s", kTwoK, count (kTwoK) },
    { "Modern Trap", "TRAP", "NOW", kTrap, count (kTrap) },
};
} // namespace

int getNumEras() { return (int) std::size (kEras); }

const Era& getEra (int index) { return kEras[juce::jlimit (0, getNumEras() - 1, index)]; }

void applyEra (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto& era = getEra (index);
    for (int i = 0; i < era.numSettings; ++i)
    {
        if (auto* p = apvts.getParameter (era.settings[i].paramId))
        {
            const float norm = p->convertTo0to1 (era.settings[i].value);
            p->beginChangeGesture();
            p->setValueNotifyingHost (norm);
            p->endChangeGesture();
        }
        else
        {
            jassertfalse; // unknown id in an era table
        }
    }
}
} // namespace cb
