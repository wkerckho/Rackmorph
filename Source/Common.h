#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

// Shared data model: slot parameters, project state (audio-thread safe POD),
// and timeline evaluation.
namespace rm
{
enum SlotParam
{
    FilterMode = 0, HpfFreq, HpfRes, HpfSlope, LpfFreq, LpfRes, LpfSlope, BpFreq, BpQ, BpSlope,
    EqLowFreq, EqLowGain, EqLmFreq, EqLmGain, EqLmQ, EqHmFreq, EqHmGain, EqHmQ, EqHighFreq, EqHighGain,
    EqLowBell, EqHighBell,   // 0 = shelf, 1 = bell
    CompThresh, CompRatio, CompAttack, CompRelease, CompScHp,   // strip compressor. CompThresh at 0 dB = off; CompScHp: detector high-pass, 0 = off
    Drive, DriveType, DriveLoKeep, Width, Pan, MonoBass,   // DriveType: 0 console, 1 tape, 2 tube. DriveLoKeep: 1 = bass is cut before the shaper and restored after
    Level, SendReverb, SendDelay, SendMod, SendComp, SendSat,   // Level: the channel fader in dB, kFaderOffDb = silent
    TapReverb, TapDelay, TapMod, TapComp, TapSat,      // where each send bus listens: 0 input, 1 post-filter, 2 post-EQ, 3 pre-fader, 4 post-fader
    SendReverbB, SendDelayB, TapReverbB, TapDelayB,    // second reverb and delay bus
    NumSlotParams
};

constexpr float kFaderOffDb = -60.f;   // bottom of the channel fader: -infinity

enum Section { SecFilter = 0, SecEQ, SecDyn, SecMix, SecSends, NumSections };
enum Kind { Linear, LogFreq, Discrete };

struct ParamInfo
{
    const char* id; const char* label;
    float mn, mx, def; Kind kind; Section sec; const char* unit;
};

inline const ParamInfo& info (int p)
{
    static const ParamInfo t[NumSlotParams] = {
        { "filterMode",  "Mode",    0.f,    1.f,     0.f,     Discrete, SecFilter, "" },
        { "hpfFreq",     "HPF",     20.f,   2000.f,  20.f,    LogFreq,  SecFilter, "Hz" },
        { "hpfRes",      "HP Q",    0.5f,   6.f,     0.71f,   Linear,   SecFilter, "" },
        { "hpfSlope",    "HP Slope",0.f,    1.f,     0.f,     Discrete, SecFilter, "" },
        { "lpfFreq",     "LPF",     500.f,  20000.f, 20000.f, LogFreq,  SecFilter, "Hz" },
        { "lpfRes",      "LP Q",    0.5f,   6.f,     0.71f,   Linear,   SecFilter, "" },
        { "lpfSlope",    "LP Slope",0.f,    1.f,     0.f,     Discrete, SecFilter, "" },
        { "bpFreq",      "Center",  50.f,   8000.f,  1000.f,  LogFreq,  SecFilter, "Hz" },
        { "bpQ",         "Q",       0.3f,   8.f,     0.7f,    Linear,   SecFilter, "" },
        { "bpSlope",     "BP Slope",0.f,    1.f,     0.f,     Discrete, SecFilter, "" },
        { "eqLowFreq",   "LF Hz",   30.f,   300.f,   80.f,    LogFreq,  SecEQ,     "Hz" },
        { "eqLowGain",   "LF",      -15.f,  15.f,    0.f,     Linear,   SecEQ,     "dB" },
        { "eqLowMidFreq","LM Hz",   200.f,  2500.f,  550.f,   LogFreq,  SecEQ,     "Hz" },
        { "eqLowMidGain","LM",      -15.f,  15.f,    0.f,     Linear,   SecEQ,     "dB" },
        { "eqLowMidQ",   "LM Q",    0.5f,   4.f,     1.f,     Linear,   SecEQ,     "" },
        { "eqHighMidFreq","HM Hz",  800.f,  8000.f,  2600.f,  LogFreq,  SecEQ,     "Hz" },
        { "eqHighMidGain","HM",     -15.f,  15.f,    0.f,     Linear,   SecEQ,     "dB" },
        { "eqHighMidQ",  "HM Q",    0.5f,   4.f,     1.f,     Linear,   SecEQ,     "" },
        { "eqHighFreq",  "HF Hz",   3000.f, 16000.f, 10000.f, LogFreq,  SecEQ,     "Hz" },
        { "eqHighGain",  "HF",      -15.f,  15.f,    0.f,     Linear,   SecEQ,     "dB" },
        { "eqLowBell",   "LF Shape", 0.f,   1.f,     0.f,     Discrete, SecEQ,     "" },
        { "eqHighBell",  "HF Shape", 0.f,   1.f,     0.f,     Discrete, SecEQ,     "" },
        { "compThresh",  "Thresh",  -48.f,  0.f,     0.f,     Linear,   SecDyn,    "dB" },
        { "compRatio",   "Ratio",   1.f,    20.f,    4.f,     Linear,   SecDyn,    ":1" },
        { "compAttack",  "Attack",  0.1f,   100.f,   20.f,    Linear,   SecDyn,    "ms" },
        { "compRelease", "Release", 10.f,   1000.f,  120.f,   Linear,   SecDyn,    "ms" },
        { "compScHp",    "SC HP",   0.f,    500.f,   0.f,     Linear,   SecDyn,    "Hz" },
        { "drive",       "Drive",   0.f,    100.f,   0.f,     Linear,   SecMix,    "%" },
        { "driveType",   "Type",    0.f,    2.f,     0.f,     Discrete, SecMix,    "" },
        { "driveLoKeep", "Low Keep",0.f,    1.f,     0.f,     Discrete, SecMix,    "" },
        { "width",       "Width",   0.f,    200.f,   100.f,   Linear,   SecMix,    "%" },
        { "pan",         "Pan",     -1.f,   1.f,     0.f,     Linear,   SecMix,    "" },
        { "monoBass",    "Mono Bass", 0.f,  300.f,   0.f,     Linear,   SecMix,    "Hz" },
        { "fader",       "Fader",   kFaderOffDb, 10.f, 0.f,   Linear,   SecSends,  "dB" },
        { "sendReverb",  "Reverb",  0.f,    100.f,   0.f,     Linear,   SecSends,  "%" },
        { "sendDelay",   "Delay",   0.f,    100.f,   0.f,     Linear,   SecSends,  "%" },
        { "sendMod",     "Mod",     0.f,    100.f,   0.f,     Linear,   SecSends,  "%" },
        { "sendComp",    "Comp",    0.f,    100.f,   0.f,     Linear,   SecSends,  "%" },
        { "sendSat",     "Grit",    0.f,    100.f,   0.f,     Linear,   SecSends,  "%" },
        { "tapReverb",   "Rev Tap", 0.f,    4.f,     4.f,     Discrete, SecSends,  "" },
        { "tapDelay",    "Dly Tap", 0.f,    4.f,     4.f,     Discrete, SecSends,  "" },
        { "tapMod",      "Mod Tap", 0.f,    4.f,     4.f,     Discrete, SecSends,  "" },
        { "tapComp",     "Cmp Tap", 0.f,    4.f,     4.f,     Discrete, SecSends,  "" },
        { "tapSat",      "Grt Tap", 0.f,    4.f,     4.f,     Discrete, SecSends,  "" },
        { "sendReverbB", "Reverb B",0.f,    100.f,   0.f,     Linear,   SecSends,  "%" },
        { "sendDelayB",  "Delay B", 0.f,    100.f,   0.f,     Linear,   SecSends,  "%" },
        { "tapReverbB",  "RvB Tap", 0.f,    4.f,     4.f,     Discrete, SecSends,  "" },
        { "tapDelayB",   "DlB Tap", 0.f,    4.f,     4.f,     Discrete, SecSends,  "" },
    };
    return t[p];
}

// FX buses: 0 Reverb A, 1 Delay A, 2 Modulation, 3 Crush Comp, 4 Grit, 5 Reverb B, 6 Delay B
constexpr int kNumFxBuses = 7;
inline int sendParam (int bus) { return bus < 5 ? SendReverb + bus : SendReverbB + (bus - 5); }
inline int tapParam  (int bus) { return bus < 5 ? TapReverb + bus  : TapReverbB + (bus - 5); }

// Lock groups map onto the Lock* host parameters.
enum LockGroup { LockFilterG = 0, LockEQG, LockDynG, LockDriveG, LockStereoG, LockSendsG, NumLockGroups };
inline int lockGroup (int p)
{
    if (p < EqLowFreq) return LockFilterG;
    if (p <= EqHighBell) return LockEQG;
    if (p <= CompScHp) return LockDynG;
    if (p <= DriveLoKeep) return LockDriveG;
    if (p <= MonoBass) return LockStereoG;
    return LockSendsG;
}

// Tempo-synced delay divisions (sorted by length) and their length in beats (a quarter note = 1 beat)
constexpr int kNumDelayDivs = 14;
inline const char* delayDivName (int i)
{
    static const char* n[kNumDelayDivs] = { "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/2D", "1/1" };
    return n[juce::jlimit (0, kNumDelayDivs - 1, i)];
}
inline double delayDivBeats (int i)
{
    static const double b[kNumDelayDivs] = { 0.125, 1.0 / 6, 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1.0, 4.0 / 3, 1.5, 2.0, 3.0, 4.0 };
    return b[juce::jlimit (0, kNumDelayDivs - 1, i)];
}

constexpr int kNumSlots = 9;   // 0 = Dry, 1..8
constexpr int kMaxNodes = 256;

struct SlotDsp
{
    float v[NumSlotParams];
    bool bypassed = false;
    bool secBypass[NumSections] = {};

    SlotDsp() { resetValues(); }
    void resetValues() { for (int p = 0; p < NumSlotParams; ++p) v[p] = info (p).def; }
    void resetAll() { resetValues(); bypassed = false; for (auto& b : secBypass) b = false; }
};

struct AudioNode { double beat = 0.0; int slot = 0; int transition = 0; };

struct ProjectState
{
    SlotDsp slots[kNumSlots];
    AudioNode nodes[kMaxNodes];
    int numNodes = 0;
};

// Effective value of a slot parameter after slot / section bypass (neutral = Dry defaults)
inline float effValue (const ProjectState& ps, int slot, int p)
{
    const auto& s = ps.slots[slot];
    if (slot == 0 || s.bypassed || s.secBypass[info (p).sec]) return info (p).def;
    return s.v[p];
}

// The high-pass and low-pass are out of the circuit at the end of their range. They fade in over the first couple of Hz
// (high-pass) or the first kHz (low-pass), so a morph into or out of "off" does not jump.
constexpr double kFixedBellQ = 0.7;   // LF and HF in bell mode
inline float hpfAmount (double hz) { return (float) std::clamp ((hz - 20.0) / 2.0, 0.0, 1.0); }
inline float lpfAmount (double hz) { return (float) std::clamp ((20000.0 - hz) / 1000.0, 0.0, 1.0); }

inline float shapeCurve (float u, int curve)
{
    switch (curve)
    {
        case 1: return u;
        case 2: return u * u;
        case 3: return 1.f - (1.f - u) * (1.f - u);
        case 4: return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * u);
        default: return 0.f;
    }
}

struct MorphState { int slotA = 0, slotB = 0; float t = 0.f; };

inline MorphState evaluateTimeline (const ProjectState& ps, double beat, bool follow, bool playing, int activeSlot)
{
    if (! follow || ! playing || ps.numNodes <= 0)
        return { activeSlot, activeSlot, 0.f };

    const auto* n = ps.nodes;
    const int last = ps.numNodes - 1;
    if (beat < n[0].beat) return { 0, n[0].slot, 0.f };
    if (beat >= n[last].beat) return { n[last].slot, n[last].slot, 0.f };

    int i = 0;
    while (i < last - 1 && beat >= n[i + 1].beat) ++i;
    const double u = juce::jlimit (0.0, 1.0, (beat - n[i].beat) / std::max (n[i + 1].beat - n[i].beat, 1e-4));
    return { n[i].slot, n[i + 1].slot, shapeCurve ((float) u, n[i].transition) };
}

inline const char* slotColourHex (int i)
{
    static const char* c[] = { "ff71717a", "fff97316", "ff06b6d4", "fff59e0b", "ff10b981",
                               "ffec4899", "ff8b5cf6", "ff3b82f6", "ffef4444" };
    return c[i];
}
} // namespace rm
