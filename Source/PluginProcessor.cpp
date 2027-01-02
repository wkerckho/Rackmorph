#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace rm;
using rm::dsp::BiquadCoefs;

// ============================================================ drive shapers ===
namespace
{
// Level match between the three characters: tape is the reference (it stays closest to the unprocessed level); console and tube are
// trimmed to it. Gains were measured as the RMS difference to tape over sine levels of -20 / -10 / -3 dBFS and averaged
// (linear gain at drive 0, 10, 25, 50, 75, 100 %).
float matchGain (const float* g, float dr)
{
    static const float at[6] = { 0.f, 0.1f, 0.25f, 0.5f, 0.75f, 1.f };
    int k = 0; while (k < 4 && dr > at[k + 1]) ++k;
    return g[k] + (g[k + 1] - g[k]) * (dr - at[k]) / (at[k + 1] - at[k]);
}

// The static curve of one drive character (0 console, 1 tape, 2 tube). Tape also loses highs, which the caller adds.
float driveShape (int type, float x, float dr)
{
    static const float consoleMatch[6] = { 1.f, 0.917f, 0.861f, 0.837f, 0.891f, 0.949f };
    static const float tubeMatch[6]    = { 1.f, 0.982f, 0.971f, 0.991f, 1.039f, 1.078f };
    switch (type)
    {
        case 1:   // tape: softer, algebraic knee
        {
            const float u = x * std::pow (10.f, dr * 1.5f);
            return u / std::sqrt (1.f + u * u) / (1.f + 0.1f * dr);
        }
        case 2:   // tube: asymmetric clipping (positive half soft, negative half harder) -> even harmonics
        {
            const float u = x * std::pow (10.f, dr * 1.6f);
            const float y = u >= 0.f ? std::tanh (u) : std::tanh (1.4f * u) / 1.4f;
            return y / (1.f + 0.1f * dr) * matchGain (tubeMatch, dr);
        }
        default:  // console: tanh with a touch of 2nd harmonic
        {
            const float u = x * std::pow (10.f, dr * 1.8f);     // 0 .. +36 dB of pre-gain
            return std::tanh (u + 0.075f * dr * x * x) / (1.f + 0.14f * dr) * matchGain (consoleMatch, dr);
        }
    }
}

// Auto-Gain for the drive: how many dB each character raises a sine at the reference level of -18 dBFS RMS, measured from the
// curves themselves in steps of 5 % drive. `type` is fractional while morphing between slots.
float driveLevelDb (float type, float drive01)
{
    static const auto table = []
    {
        std::array<std::array<float, 21>, 3> t {};
        const float amp = 1.41421356f * std::pow (10.f, -18.f / 20.f);
        constexpr int N = 256;
        for (int k = 0; k < 3; ++k)
            for (int d = 0; d <= 20; ++d)
            {
                const float dr = (float) d / 20.f, wet = juce::jmin (1.f, dr * 10.f);
                double mean = 0.0, in = 0.0, out = 0.0;
                float x[N], y[N];
                for (int i = 0; i < N; ++i)
                {
                    x[i] = amp * std::sin (juce::MathConstants<float>::twoPi * (float) i / (float) N);
                    y[i] = driveShape (k, x[i], dr); mean += y[i] / (double) N;
                }
                for (int i = 0; i < N; ++i)
                {
                    const double o = x[i] + (y[i] - mean - x[i]) * wet;   // the shaper is faded in and its DC removed, as in the audio path
                    in += (double) x[i] * x[i]; out += o * o;
                }
                t[(size_t) k][(size_t) d] = (float) (10.0 * std::log10 (out / in));
            }
        return t;
    }();
    auto at = [&] (int k)
    {
        const float p = juce::jlimit (0.f, 1.f, drive01) * 20.f;
        const int i = juce::jmin (19, (int) p);
        return table[(size_t) k][(size_t) i] + (table[(size_t) k][(size_t) i + 1] - table[(size_t) k][(size_t) i]) * (p - (float) i);
    };
    const float tp = juce::jlimit (0.f, 2.f, type);
    const int k0 = juce::jmin (1, (int) tp);
    return at (k0) + (at (k0 + 1) - at (k0)) * (tp - (float) k0);
}

// Make-up gain of both compressors: half of the reduction a full-scale signal would get
float compMakeUpDb (float thresh, float ratio) { return -0.5f * thresh * (1.f - 1.f / ratio); }
}

// ============================================================ parameter layout ===
juce::AudioProcessorValueTreeState::ParameterLayout RackMorphProcessor::createLayout()
{
    using PID = juce::ParameterID;
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    auto rng = [] (float mn, float mx, float centre = 0.f)
    {
        juce::NormalisableRange<float> r (mn, mx);
        if (centre > 0.f) r.setSkewForCentre (centre);
        return r;
    };
    auto addF = [&] (const juce::String& id, const juce::String& name, juce::NormalisableRange<float> r, float def, const char* unit)
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (PID { id, 1 }, name, r, def, Attr().withLabel (unit)));
    };
    auto addB = [&] (const juce::String& id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (PID { id, 1 }, name, def));
    };

    l.add (std::make_unique<juce::AudioParameterInt> (PID { "ActiveSlot", 1 }, "Active Slot", 0, 8, 1));
    addB ("FollowTimeline", "Follow Timeline", true);
    addF ("MorphGlide", "Morph Glide", rng (0.f, 2000.f, 150.f), 25.f, "ms");
    addB ("AutoGain", "Auto Gain", true);
    for (const char* bus : { "Out", "Rev", "Dly", "Mod", "Cmp", "Grit", "RevB", "DlyB" })   // mixer monitoring: one mute + one solo per fader
    {
        l.add (std::make_unique<juce::AudioParameterBool> (PID { juce::String ("Mute") + bus, 1 }, juce::String ("Mute ") + bus, false));
        l.add (std::make_unique<juce::AudioParameterBool> (PID { juce::String ("Solo") + bus, 1 }, juce::String ("Solo ") + bus, false));
    }
    addF ("MasterMix", "Master Mix", rng (0.f, 100.f), 100.f, "%");
    addF ("InputGain", "Input Gain", rng (-24.f, 24.f, 0.f), 0.f, "dB");
    addF ("OutputGain", "Output Gain", rng (-24.f, 12.f), 0.f, "dB");
    addB ("LockFilter", "Lock Filter", false);
    addB ("LockEQ", "Lock EQ", false);
    addB ("LockDynamics", "Lock Dynamics", false);
    addB ("LockDrive", "Lock Drive", false);
    addB ("LockStereo", "Lock Stereo", false);
    addB ("LockSends", "Lock Sends", false);
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "Oversampling", 1 }, "Oversampling",
                                                         juce::StringArray { "Off", "2x", "4x" }, 1));
    for (int k = 0; k < 2; ++k)   // two identical reverbs and two identical delays (A = original ids, B = "B" suffix)
    {
        const juce::String s = k ? "B" : "", nm = k ? " B" : "";
        addF ("FXReverbSize" + s, "Reverb" + nm + " Size", rng (0.f, 100.f), k ? 40.f : 62.f, "%");
        addF ("FXReverbDamp" + s, "Reverb" + nm + " Damp", rng (0.f, 100.f), 45.f, "%");
        l.add (std::make_unique<juce::AudioParameterChoice> (PID { "FXReverbMode" + s, 1 }, "Reverb" + nm + " Mode", juce::StringArray { "Room", "Hall", "Plate" }, k ? 0 : 1));
        addF ("FXReverbDecay" + s, "Reverb" + nm + " Decay", rng (0.2f, 20.f, 2.f), k ? 0.9f : 2.5f, "s");
        addF ("FXReverbPre" + s, "Reverb" + nm + " Pre-delay", rng (0.f, 200.f, 60.f), k ? 4.f : 20.f, "ms");
        addF ("FXReverbLoCut" + s, "Reverb" + nm + " Low Cut", rng (20.f, 1000.f, 140.f), 20.f, "Hz");
        l.add (std::make_unique<juce::AudioParameterChoice> (PID { "FXDelayVoice" + s, 1 }, "Delay" + nm + " Voicing",
                                                             juce::StringArray { "Digital", "Tape", "BBD" }, k ? 1 : 0));
        addB ("FXDelaySync" + s, "Delay" + nm + " Sync", true);
        addF ("FXDelayTime" + s, "Delay" + nm + " Time", rng (1.f, 2000.f, 250.f), k ? 220.f : 350.f, "ms");
        {
            juce::StringArray divs; for (int i = 0; i < kNumDelayDivs; ++i) divs.add (delayDivName (i));
            l.add (std::make_unique<juce::AudioParameterChoice> (PID { "FXDelayDiv" + s, 1 }, "Delay" + nm + " Division", divs, k ? 8 : 7));   // A: 1/8D, B: 1/4
        }
        addF ("FXDelayFB" + s, "Delay" + nm + " Feedback", rng (0.f, 95.f), k ? 30.f : 42.f, "%");
        addF ("FXDelayLoCut" + s, "Delay" + nm + " Low Cut", rng (20.f, 1000.f, 140.f), 100.f, "Hz");
        addF ("FXDelayHiCut" + s, "Delay" + nm + " High Cut", rng (500.f, 20000.f, 3500.f), k ? 4500.f : 6000.f, "Hz");
        addF ("FXDelaySpread" + s, "Delay" + nm + " Spread", rng (0.f, 100.f), k ? 40.f : 100.f, "%");   // mono -> stereo offset -> ping-pong
        addF ("FXDelayMod" + s, "Delay" + nm + " Mod", rng (0.f, 100.f), 0.f, "%");                      // wow / flutter
    }    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "FXModMode", 1 }, "Mod Mode",
                                                         juce::StringArray { "Chorus", "Flanger", "Phaser", "Vibrato", "Tremolo", "Auto-Pan" }, 0));
    addB ("FXModSync", "Mod Sync", false);
    {
        juce::StringArray divs; for (int i = 0; i < kNumDelayDivs; ++i) divs.add (delayDivName (i));
        l.add (std::make_unique<juce::AudioParameterChoice> (PID { "FXModDiv", 1 }, "Mod Rate Division", divs, 13));   // 1/1
    }
    addF ("FXModRate", "Mod Rate", rng (0.05f, 10.f, 0.8f), 0.8f, "Hz");
    addF ("FXModDepth", "Mod Depth", rng (0.f, 100.f), 55.f, "%");
    addF ("FXModAmount", "Mod Amount", rng (0.f, 100.f), 50.f, "%");   // width / feedback / resonance / shape, by mode
    addF ("FXModTone", "Mod Tone", rng (-100.f, 100.f), 0.f, "%");
    addF ("FXCompThresh", "Comp Threshold", rng (-48.f, 0.f), -22.f, "dB");
    addF ("FXCompRatio", "Comp Ratio", rng (1.f, 20.f, 5.f), 6.f, ":1");
    addF ("FXCompRel", "Comp Release", rng (10.f, 500.f, 90.f), 80.f, "ms");
    addF ("FXCompDrive", "Comp Drive", rng (0.f, 100.f), 0.f, "%");         // hardware-style harmonics after the gain reduction
    addF ("FXCompOutput", "Comp Output", rng (-12.f, 18.f), 0.f, "dB");      // make-up for the gain reduction
    l.add (std::make_unique<juce::AudioParameterChoice> (PID { "FXSatFlavor", 1 }, "Grit Flavor",
                                                         juce::StringArray { "Console", "Tape", "Tube", "Diode" }, 0));
    addF ("FXSatDrive", "Grit Drive", rng (0.f, 100.f), 55.f, "%");
    addF ("FXSatFocus", "Grit Focus", rng (-100.f, 100.f), 0.f, "%");    // which part of the spectrum is driven: lows .. highs
    addF ("FXSatTilt", "Grit Tone", rng (-100.f, 100.f), 0.f, "%");      // tilt after the saturation: dark .. bright
    return l;
}

// ================================================================ construction ===
RackMorphProcessor::RackMorphProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RackMorph", createLayout())
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pActive = P ("ActiveSlot"); pFollow = P ("FollowTimeline"); pGlide = P ("MorphGlide"); pAutoGain = P ("AutoGain");
    pMix = P ("MasterMix"); pOut = P ("OutputGain"); pIn = P ("InputGain");
    pLock[LockFilterG] = P ("LockFilter"); pLock[LockEQG] = P ("LockEQ"); pLock[LockDynG] = P ("LockDynamics"); pLock[LockDriveG] = P ("LockDrive");
    pLock[LockStereoG] = P ("LockStereo"); pLock[LockSendsG] = P ("LockSends");
    pOs = P ("Oversampling");
    {
        static const char* busIds[8] = { "Out", "Rev", "Dly", "Mod", "Cmp", "Grit", "RevB", "DlyB" };
        for (int b = 0; b < 8; ++b)
        {
            pMute[b] = apvts.getRawParameterValue (juce::String ("Mute") + busIds[b]);
            pSolo[b] = apvts.getRawParameterValue (juce::String ("Solo") + busIds[b]);
        }
    }
    for (int k = 0; k < 2; ++k)
    {
        auto Q = [this, k] (const char* id) { return apvts.getRawParameterValue (juce::String (id) + (k ? "B" : "")); };
        pRev[k] = { Q ("FXReverbSize"), Q ("FXReverbDamp"), Q ("FXReverbMode"), Q ("FXReverbDecay"), Q ("FXReverbPre"), Q ("FXReverbLoCut") };
        pDl[k] = { Q ("FXDelayVoice"), Q ("FXDelaySync"), Q ("FXDelayTime"), Q ("FXDelayDiv"), Q ("FXDelayFB"), Q ("FXDelayLoCut"), Q ("FXDelayHiCut"), Q ("FXDelaySpread"), Q ("FXDelayMod") };
    }
    pModMode = P ("FXModMode"); pModRate = P ("FXModRate"); pModDepth = P ("FXModDepth");    pModSync = P ("FXModSync"); pModDiv = P ("FXModDiv"); pModAmount = P ("FXModAmount"); pModTone = P ("FXModTone");
    pCompThresh = P ("FXCompThresh"); pCompRatio = P ("FXCompRatio"); pCompRel = P ("FXCompRel");
    pCompDrive = P ("FXCompDrive"); pCompOut = P ("FXCompOutput");
    pSatFlavor = P ("FXSatFlavor"); pSatDrive = P ("FXSatDrive"); pSatFocus = P ("FXSatFocus"); pSatTilt = P ("FXSatTilt");
    for (int i = 0; i < kNumSlots; ++i)
    {
        meta[i].name = i == 0 ? "Dry" : "Slot " + juce::String (i).paddedLeft ('0', 2);
        meta[i].colour = juce::Colour::fromString (slotColourHex (i));
    }
    for (auto& c : ctrl) c.assign ((size_t) kChunk, 0.f);
    dryBuf[0].assign ((size_t) kChunk, 0.f);
    dryBuf[1].assign ((size_t) kChunk, 0.f);
    monoRight.assign ((size_t) kChunk, 0.f);
    for (int c = 0; c < 2; ++c) { fltBuf[c].assign ((size_t) kChunk, 0.f); eqBuf[c].assign ((size_t) kChunk, 0.f); }
    apvts.addParameterListener ("Oversampling", this);
    commit (false);
}

RackMorphProcessor::~RackMorphProcessor()
{
    apvts.removeParameterListener ("Oversampling", this);
    cancelPendingUpdate();
}

void RackMorphProcessor::parameterChanged (const juce::String&, float) { triggerAsyncUpdate(); }
void RackMorphProcessor::handleAsyncUpdate()
{
    setLatencySamples (latencyFor[juce::jlimit (0, 2, (int) std::lround (pOs->load()))]);
}

juce::AudioProcessorEditor* RackMorphProcessor::createEditor() { return new RackMorphEditor (*this); }

bool RackMorphProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    // mono -> mono, mono -> stereo and stereo -> stereo
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (out == mono || out == stereo) && (in == out || in == mono);
}

void RackMorphProcessor::updateTrackProperties (const TrackProperties& p)
{
    const juce::SpinLock::ScopedLockType l (nameLock);
    trackName = p.name.value_or (juce::String());
}

void RackMorphProcessor::setParamValue (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

// ================================================================ project model ===
void RackMorphProcessor::commit (bool notify)
{
    std::stable_sort (nodes.begin(), nodes.end(), [] (const Node& a, const Node& b) { return a.beat < b.beat; });
    project.numNodes = juce::jmin ((int) nodes.size(), kMaxNodes);
    for (int i = 0; i < project.numNodes; ++i)
        project.nodes[i] = { nodes[(size_t) i].beat, nodes[(size_t) i].slot, nodes[(size_t) i].transition };
    project.slots[0].resetAll();
    {
        const juce::SpinLock::ScopedLockType l (lock);
        shared = project;
        dirty = true;
    }
    if (notify) sendChangeMessage();
}

void RackMorphProcessor::setSlotParam (int slot, int p, float v)
{
    if (slot < 1 || slot >= kNumSlots) return;
    project.slots[slot].v[p] = juce::jlimit (info (p).mn, info (p).mx, v);
    commit();
}
void RackMorphProcessor::setSlotBypass (int slot, bool b) { if (slot >= 1 && slot < kNumSlots) { project.slots[slot].bypassed = b; commit(); } }
void RackMorphProcessor::setSectionBypass (int slot, int sec, bool b) { if (slot >= 1 && slot < kNumSlots) { project.slots[slot].secBypass[sec] = b; commit(); } }
void RackMorphProcessor::resetSlot (int slot) { if (slot >= 1 && slot < kNumSlots) { project.slots[slot].resetAll(); commit(); } }
void RackMorphProcessor::clearTimeline() { nodes.clear(); markers.clear(); commit(); }
void RackMorphProcessor::copySlot (int slot) { if (slot >= 1 && slot < kNumSlots) { clipboard = project.slots[slot]; hasClipboard = true; } }
void RackMorphProcessor::pasteSlot (int slot)
{
    if (! hasClipboard || slot < 1 || slot >= kNumSlots) return;
    const bool byp = project.slots[slot].bypassed;
    project.slots[slot] = clipboard;
    project.slots[slot].bypassed = byp;
    commit();
}
void RackMorphProcessor::setSlotName (int slot, const juce::String& n) { if (slot >= 1 && slot < kNumSlots) { meta[slot].name = n.substring (0, 18); sendChangeMessage(); } }

int RackMorphProcessor::addNode (double beat, int slot)
{
    if ((int) nodes.size() >= kMaxNodes) return -1;
    nodes.push_back ({ nextId, juce::jmax (0.0, beat), juce::jlimit (0, 8, slot), 0 });   // new nodes step; a curve is chosen where a morph is wanted
    commit();
    return nextId++;
}
void RackMorphProcessor::moveNode (int id, double beat, int slot)
{
    for (auto& n : nodes)
        if (n.id == id) { n.beat = juce::jmax (0.0, beat); n.slot = juce::jlimit (0, 8, slot); break; }
    commit();
}
void RackMorphProcessor::setNodeTransition (int id, int t) { for (auto& n : nodes) if (n.id == id) n.transition = juce::jlimit (0, 4, t); commit(); }
void RackMorphProcessor::deleteNode (int id)
{
    nodes.erase (std::remove_if (nodes.begin(), nodes.end(), [id] (const Node& n) { return n.id == id; }), nodes.end());
    commit();
}
int RackMorphProcessor::addMarker (double beat, const juce::String& label)
{
    static const char* cols[] = { "fff97316", "ff06b6d4", "fff59e0b", "ff10b981", "ffec4899", "ff8b5cf6" };
    markers.push_back ({ nextId, juce::jmax (0.0, beat), label, juce::Colour::fromString (cols[markers.size() % 6]) });
    sendChangeMessage();
    return nextId++;
}
void RackMorphProcessor::setMarkerLabel (int id, const juce::String& label) { for (auto& m : markers) if (m.id == id) m.label = label.substring (0, 24); sendChangeMessage(); }
void RackMorphProcessor::deleteMarker (int id)
{
    markers.erase (std::remove_if (markers.begin(), markers.end(), [id] (const Marker& m) { return m.id == id; }), markers.end());
    sendChangeMessage();
}

// ----------------------------------------------------------------- persistence ---
static const char* sb[NumSections] = { "filterBypass", "eqBypass", "dynBypass", "mixBypass", "sendsBypass" };

juce::ValueTree RackMorphProcessor::buildProjectTree() const
{
    juce::ValueTree t ("RackMorphProject");
    t.setProperty ("selectedSlot", selectedSlot, nullptr);
    t.setProperty ("zoomBars", zoomBars, nullptr);
    t.setProperty ("snapBeats", snapBeats, nullptr);
    t.setProperty ("nextId", nextId, nullptr);
    t.setProperty ("editorWidth", editorWidth, nullptr);
    for (int s = 1; s < kNumSlots; ++s)
    {
        juce::ValueTree st ("Slot");
        const auto& sd = project.slots[s];
        st.setProperty ("idx", s, nullptr);
        st.setProperty ("name", meta[s].name, nullptr);
        st.setProperty ("colour", meta[s].colour.toString(), nullptr);
        st.setProperty ("bypassed", sd.bypassed, nullptr);
        for (int i = 0; i < NumSections; ++i) st.setProperty (sb[i], sd.secBypass[i], nullptr);
        for (int p = 0; p < NumSlotParams; ++p) st.setProperty (info (p).id, sd.v[p], nullptr);
        t.appendChild (st, nullptr);
    }
    for (auto& n : nodes)
    {
        juce::ValueTree nt ("Node");
        nt.setProperty ("id", n.id, nullptr); nt.setProperty ("beat", n.beat, nullptr);
        nt.setProperty ("slot", n.slot, nullptr); nt.setProperty ("transitionOut", n.transition, nullptr);
        t.appendChild (nt, nullptr);
    }
    for (auto& m : markers)
    {
        juce::ValueTree mt ("Marker");
        mt.setProperty ("id", m.id, nullptr); mt.setProperty ("beat", m.beat, nullptr);
        mt.setProperty ("label", m.label, nullptr); mt.setProperty ("color", m.colour.toString(), nullptr);
        t.appendChild (mt, nullptr);
    }
    return t;
}

void RackMorphProcessor::loadProjectTree (const juce::ValueTree& t)
{
    selectedSlot = juce::jlimit (1, 8, (int) t.getProperty ("selectedSlot", 1));
    zoomBars = (int) t.getProperty ("zoomBars", 8);
    snapBeats = (double) t.getProperty ("snapBeats", 0.25);
    nextId = (int) t.getProperty ("nextId", 1);
    editorWidth = juce::jlimit (kMinEditorW, kMaxEditorW, (int) t.getProperty ("editorWidth", kDesignW));
    nodes.clear(); markers.clear();

    for (auto st : t)
    {
        if (st.hasType ("Slot"))
        {
            const int s = juce::jlimit (1, 8, (int) st.getProperty ("idx", 1));
            auto& sd = project.slots[s];
            meta[s].name = st.getProperty ("name", meta[s].name).toString().substring (0, 18);
            meta[s].colour = juce::Colour::fromString (st.getProperty ("colour", meta[s].colour.toString()).toString());
            sd.bypassed = st.getProperty ("bypassed", false);
            for (int i = 0; i < NumSections; ++i) sd.secBypass[i] = st.getProperty (sb[i], false);
            for (int p = 0; p < NumSlotParams; ++p)
                sd.v[p] = juce::jlimit (info (p).mn, info (p).mx, (float) (double) st.getProperty (info (p).id, info (p).def));
        }
        else if (st.hasType ("Node"))
            nodes.push_back ({ (int) st["id"], juce::jmax (0.0, (double) st["beat"]), juce::jlimit (0, 8, (int) st["slot"]),
                               juce::jlimit (0, 4, (int) st["transitionOut"]) });
        else if (st.hasType ("Marker"))
            markers.push_back ({ (int) st["id"], juce::jmax (0.0, (double) st["beat"]), st["label"].toString(),
                                 juce::Colour::fromString (st["color"].toString()) });
    }
    for (auto& n : nodes) nextId = juce::jmax (nextId, n.id + 1);
    for (auto& m : markers) nextId = juce::jmax (nextId, m.id + 1);
    commit();
}

void RackMorphProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("RackMorphProject"), nullptr);
    state.appendChild (buildProjectTree(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void RackMorphProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (! xml->hasTagName (apvts.state.getType())) return;
        auto vt = juce::ValueTree::fromXml (*xml);
        auto proj = vt.getChildWithName ("RackMorphProject");
        if (proj.isValid()) vt.removeChild (proj, nullptr);
        apvts.replaceState (vt);
        if (proj.isValid()) loadProjectTree (proj);
    }
}

// ===================================================================== audio ======
void RackMorphProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    os2.initProcessing ((size_t) kChunk); os4.initProcessing ((size_t) kChunk);
    os2.reset(); os4.reset();
    latencyFor[0] = 0;
    latencyFor[1] = juce::roundToInt (os2.getLatencyInSamples());
    latencyFor[2] = juce::roundToInt (os4.getLatencyInSamples());
    for (auto& dd : dryDelay) dd.prepare (latencyFor[2]);
    for (auto& pd : fltDelay) pd.prepare (latencyFor[2]);
    for (auto& pd : eqDelay) pd.prepare (latencyFor[2]);
    setLatencySamples (latencyFor[juce::jlimit (0, 2, (int) std::lround (pOs->load()))]);

    for (auto& r : reverb) r.prepare (sr);
    for (auto& d : dly) d.prepare (sr, 6.5);
    mod.prepare (sr);
    comp.grDb = 0.f; compDrv.prepare (sr);
    stripComp.grDb = 0.f; compMakeDb = 0.f; dynGrDb = 0.f; prevIn = dsp::dbToLin (pIn->load());
    monoAp.reset(); monoHp1.reset(); monoHp2.reset(); lastMono = -1.f;
    sat.prepare (sr);
    for (auto* b : { &hp1, &hp2, &lp1, &lp2, &eqLow, &eqLm, &eqHm, &eqHigh, &eqLowPeak, &eqHighPeak, &scHp }) b->reset();
    svf.reset(); svf2.reset();
    dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.f;
    firstBlock = true; ctrlInit = false; wasMoving = true;
    dirty = true;
}

void RackMorphProcessor::updateFilterCoefs()
{
    const double fmax = 0.45 * sr;
    auto F = [&] (int p) { return juce::jlimit (10.0, fmax, std::exp ((double) cur[p])); };
    const double hf = F (HpfFreq), lf = F (LpfFreq);
    hp1.c = BiquadCoefs::highpass (sr, hf, cur[HpfRes]);
    hp2.c = BiquadCoefs::highpass (sr, hf, 0.707);
    lp1.c = BiquadCoefs::lowpass (sr, lf, cur[LpfRes]);
    lp2.c = BiquadCoefs::lowpass (sr, lf, 0.707);
    svf.set (sr, F (BpFreq), cur[BpQ]);
    svf2.set (sr, F (BpFreq), cur[BpQ]);
    eqLow.c  = BiquadCoefs::lowShelf (sr, F (EqLowFreq), cur[EqLowGain]);
    eqLm.c   = BiquadCoefs::peaking (sr, F (EqLmFreq), cur[EqLmGain], cur[EqLmQ]);
    eqHm.c   = BiquadCoefs::peaking (sr, F (EqHmFreq), cur[EqHmGain], cur[EqHmQ]);
    eqHigh.c = BiquadCoefs::highShelf (sr, F (EqHighFreq), cur[EqHighGain]);
    eqLowPeak.c  = BiquadCoefs::peaking (sr, F (EqLowFreq), cur[EqLowGain], kFixedBellQ);
    eqHighPeak.c = BiquadCoefs::peaking (sr, F (EqHighFreq), cur[EqHighGain], kFixedBellQ);
    scHp.c = BiquadCoefs::highpass (sr, juce::jmax (20.0, (double) cur[CompScHp]), 0.70710678);
}

void RackMorphProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 1 || n == 0) return;
    // the strip always runs in stereo: a mono input feeds both sides, and a mono output is the sum of the two
    const bool monoOut = getTotalNumOutputChannels() == 1 || buffer.getNumChannels() < 2;
    if (! monoOut && getTotalNumInputChannels() == 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    {   // pick up the latest project snapshot (never block the audio thread)
        const juce::SpinLock::ScopedTryLockType l (lock);
        if (l.isLocked() && dirty.load()) { local = shared; dirty = false; }
    }

    // ---- host transport ----
    double beat = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) hostBpm = *b;
            if (auto ts = pos->getTimeSignature()) beatsPerBar = ts->numerator * 4.0 / juce::jmax (1, ts->denominator);
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) beat = *p;
            else if (auto s = pos->getTimeInSamples())   // host without ppq: derive it from the sample position
                beat = (double) *s / sr * hostBpm.load() / 60.0;
        }
    hostPpq = beat; hostPlaying = playing;
    {   // stale FX tails: if the host stopped calling us (idle / bypassed track) the old echoes would resume on the next play
        const double now = juce::Time::getMillisecondCounterHiRes();
        const double blockMs = 1000.0 * n / sr;
        if (lastCallMs > 0.0 && now - lastCallMs > 250.0 + 4.0 * blockMs) resetBusTails();
        lastCallMs = now;
        const bool jumped = playing && wasPlaying && expectedBeat >= 0.0 && std::abs (beat - expectedBeat) > 0.05;   // seek / loop
        if (playing && ! wasPlaying) flushBuses = true;      // transport start: fade the return out over this chunk, then clear
        if ((playing && ! wasPlaying) || jumped)
        {   // jump straight to the settings of the slot at the new position instead of gliding from wherever we were
            firstBlock = true; ctrlInit = false;
        }
        wasPlaying = playing;
        expectedBeat = playing ? beat + (double) n * juce::jlimit (20.0, 400.0, hostBpm.load()) / 60.0 / sr : -1.0;
    }

    // ---- timeline evaluation: once per block here, then again per sub-block while the transport runs ----
    blkFollow = pFollow->load() > 0.5f;
    blkActive = juce::jlimit (0, 8, (int) std::lround (pActive->load()));
    blkPlaying = playing; blkBeat = beat;
    blkBeatsPerSample = juce::jlimit (20.0, 400.0, hostBpm.load()) / 60.0 / sr;
    for (int g = 0; g < NumLockGroups; ++g) blkLocked[g] = pLock[g]->load() > 0.5f;

    const auto ms = computeTargets (beat);
    morphA = ms.slotA; morphB = ms.slotB; morphT = ms.t;
    blkDynamic = blkFollow && blkPlaying && local.numNodes > 0;
    if (firstBlock) { for (int p = 0; p < NumSlotParams; ++p) cur[p] = tgt[p]; firstBlock = false; }
    tauGlideMs = juce::jmax (4.f, pGlide->load());
    FxParams fx;
    for (int k = 0; k < 2; ++k)
    {
        const auto& r = pRev[k]; const auto& d = pDl[k];
        fx.rev[k] = { r.size->load() * 0.01f, r.damp->load() * 0.01f, r.decay->load(), r.pre->load(), r.loCut->load(), (int) std::lround (r.mode->load()) };
        fx.dl[k] = { d.time->load(), d.fb->load() * 0.01f, d.loCut->load(), d.hiCut->load(), d.spread->load() * 0.01f, d.mod->load() * 0.01f,
                     (int) std::lround (d.voice->load()), (int) std::lround (d.div->load()), d.sync->load() > 0.5f };
    }    fx.modMode = (int) std::lround (pModMode->load()); fx.modRate = pModRate->load(); fx.modDepth = pModDepth->load() * 0.01f;
    fx.modSync = pModSync->load() > 0.5f; fx.modDiv = (int) std::lround (pModDiv->load()); fx.modAmount = pModAmount->load() * 0.01f; fx.modTone = pModTone->load() * 0.01f;
    fx.compThresh = pCompThresh->load(); fx.compRatio = pCompRatio->load(); fx.compRel = pCompRel->load();
    fx.compDrive = pCompDrive->load() * 0.01f;
    fx.compOut = dsp::dbToLin (pCompOut->load() + (pAutoGain->load() > 0.5f ? compMakeUpDb (fx.compThresh, fx.compRatio) : 0.f));
    fx.satFlavor = (int) std::lround (pSatFlavor->load()); fx.satDrive = pSatDrive->load() * 0.01f;
    fx.satFocus = pSatFocus->load() * 0.01f; fx.satTilt = pSatTilt->load() * 0.01f;
    fx.mixAmt = pMix->load() * 0.01f; fx.outGain = dsp::dbToLin (pOut->load());

    auto* L = buffer.getWritePointer (0);
    auto* R = monoOut ? L : buffer.getWritePointer (1);
    for (int off = 0; off < n; off += kChunk)
    {
        const int m = juce::jmin (kChunk, n - off);
        if (! monoOut) { processChunk (L + off, R + off, m, off, fx); continue; }
        std::copy (L + off, L + off + m, monoRight.begin());
        processChunk (L + off, monoRight.data(), m, off, fx);
        for (int i = 0; i < m; ++i) L[off + i] = 0.5f * (L[off + i] + monoRight[(size_t) i]);
    }
    float pl = 0.f, pr = 0.f;
    for (int i = 0; i < n; ++i) { pl = juce::jmax (pl, std::abs (L[i])); pr = juce::jmax (pr, std::abs (R[i])); }
    peakL = juce::jmax (peakL.load(), pl);
    peakR = juce::jmax (peakR.load(), pr);
    grDb = comp.grDb;
    dynGrDb = stripComp.grDb;
}

rm::MorphState RackMorphProcessor::computeTargets (double beat)
{
    const auto ms = evaluateTimeline (local, beat, blkFollow, blkPlaying, blkActive);
    for (int p = 0; p < NumSlotParams; ++p)
    {
        int a = ms.slotA, b = ms.slotB; float t = ms.t;
        if (blkLocked[lockGroup (p)]) { a = b = blkActive; t = 0.f; }
        const float vA = effValue (local, a, p), vB = effValue (local, b, p);
        switch (info (p).kind)
        {
            case LogFreq:   tgt[p] = std::log (vA) + (std::log (vB) - std::log (vA)) * t; break;   // ln f (log interpolation)
            // Filter mode / slopes are crossfaded along the morph (rather than switched at t = 0.5) so they never jump;
            // the per-parameter 15 ms smoothing in processChunk handles step transitions.
            default:        tgt[p] = vA + (vB - vA) * t; break;
        }
    }
    return ms;
}

void RackMorphProcessor::processChunk (float* L, float* R, int n, int blockOffset, const FxParams& fx)
{
    {   // global input trim, ahead of everything: the dry path, the input send tap and the strip all see it
        const float g1 = dsp::dbToLin (pIn->load());
        for (int i = 0; i < n; ++i)
        {
            const float g = prevIn + (g1 - prevIn) * (float) (i + 1) / (float) n;
            L[i] *= g; R[i] *= g;
        }
        prevIn = g1;
    }
    // dry path, delayed to line up with the oversampler latency
    for (int i = 0; i < n; ++i)
    {
        dryBuf[0][(size_t) i] = dryDelay[0].process (L[i]);
        dryBuf[1][(size_t) i] = dryDelay[1].process (R[i]);
    }

    // ---- pass 1: smoothing, filter, EQ (sub-blocks) ----
    for (int s0 = 0; s0 < n; s0 += kSub)
    {
        const int m = juce::jmin (kSub, n - s0);
        if (blkDynamic)   // sample-accurate morph: re-evaluate the timeline at the middle of every sub-block
            computeTargets (blkBeat + (double) (blockOffset + s0 + m / 2) * blkBeatsPerSample);
        const float cGlide = std::exp (-(float) m / (tauGlideMs * 0.001f * (float) sr));
        const float cFast  = std::exp (-(float) m / (0.015f * (float) sr));
        bool moving = false;
        for (int p = 0; p < NumSlotParams; ++p)
        {
            const auto& pi = info (p);
            const float range = pi.kind == LogFreq ? std::log (pi.mx / pi.mn) : (pi.mx - pi.mn);
            const float d = cur[p] - tgt[p];
            if (std::abs (d) > 1e-4f * range)
            {
                cur[p] = tgt[p] + d * (pi.kind == Discrete ? cFast : cGlide);
                moving = true;
            }
            else cur[p] = tgt[p];
        }
        if (moving || wasMoving) updateFilterCoefs();
        wasMoving = moving;

        const float bpMix = cur[FilterMode], hpMix = cur[HpfSlope], lpMix = cur[LpfSlope], bsMix = cur[BpSlope];
        // strip compressor (after the EQ): stereo-linked, with half of the reduction at 0 dBFS given back as make-up gain
        const float thr = cur[CompThresh], ratio = cur[CompRatio];
        const bool compOn = thr < -0.01f;
        const float cAtk = std::exp (-1.f / (cur[CompAttack] * 0.001f * (float) sr));
        const float cRel = std::exp (-1.f / (cur[CompRelease] * 0.001f * (float) sr));
        const float knee = juce::jmin (6.f, -2.f * thr);   // shrinks to nothing as the threshold reaches "off"
        const float makeTarget = compOn && pAutoGain->load() > 0.5f ? compMakeUpDb (thr, ratio) : 0.f;
        const float scAmt = juce::jlimit (0.f, 1.f, cur[CompScHp] / 20.f);   // detector high-pass, fading in over the first 20 Hz

        const float hpOn = hpfAmount (std::exp ((double) cur[HpfFreq])), lpOn = lpfAmount (std::exp ((double) cur[LpfFreq]));
        const float lowBell = cur[EqLowBell], highBell = cur[EqHighBell];

        for (int i = s0; i < s0 + m; ++i)
        {
            float* ch[2] = { L, R };
            for (int c = 0; c < 2; ++c)
            {
                const float x = ch[c][i];
                const float h1 = hp1.process (c, x), h2 = hp2.process (c, h1);
                const float hp = x + (h1 + (h2 - h1) * hpMix - x) * hpOn;
                const float l1 = lp1.process (c, hp), l2 = lp2.process (c, l1);
                const float a = hp + (l1 + (l2 - l1) * lpMix - hp) * lpOn;
                const float b1 = svf.process (c, x), b2 = svf2.process (c, b1);
                const float b = b1 + (b2 - b1) * bsMix;
                float y = a + (b - a) * bpMix;
                fltBuf[(size_t) c][(size_t) i] = y;
                // shelf and bell both run, so switching or morphing between them is a clean crossfade
                const float ls = eqLow.process (c, y), lb = eqLowPeak.process (c, y);
                y = ls + (lb - ls) * lowBell;
                y = eqLm.process (c, y); y = eqHm.process (c, y);
                const float hs = eqHigh.process (c, y), hb = eqHighPeak.process (c, y);
                y = hs + (hb - hs) * highBell;
                eqBuf[(size_t) c][(size_t) i] = y;
                ch[c][i] = y;
            }
            // the detector's own copy of the signal; the filter always runs so that it can be switched in without a jump
            const float hpL = scHp.process (0, L[i]), hpR = scHp.process (1, R[i]);
            // switched off (or morphed to Off) the compressor lets go at its release time, and the make-up leaves along with it
            if (compOn || stripComp.grDb < -0.01f || compMakeDb > 0.01f)
            {
                compMakeDb += (1.f - (makeTarget > compMakeDb ? cAtk : cRel)) * (makeTarget - compMakeDb);
                const float g = stripComp.process (L[i] + (hpL - L[i]) * scAmt, R[i] + (hpR - R[i]) * scAmt,
                                                   compOn ? thr : 100.f, ratio, cAtk, cRel, compOn ? knee : 0.f) * dsp::dbToLin (compMakeDb);
                L[i] *= g; R[i] *= g;
            }
            else { stripComp.grDb = 0.f; compMakeDb = 0.f; }
        }

        // control values (ramped across the sub-block)
        const float ag = pAutoGain->load() > 0.5f ? -driveLevelDb (cur[DriveType], cur[Drive] * 0.01f) : 0.f;   // EQ is never compensated
        float nv[NumCtrl] = { cur[Drive], dsp::dbToLin (ag), cur[Width] * 0.01f, getTotalNumOutputChannels() == 1 ? 0.f : cur[Pan],   // no panning on a mono output
                              cur[SendReverb] * 0.01f, cur[SendDelay] * 0.01f, cur[SendMod] * 0.01f,
                              cur[SendComp] * 0.01f, cur[SendSat] * 0.01f, cur[Level] <= kFaderOffDb + 0.01f ? 0.f : dsp::dbToLin (cur[Level]),
                              cur[TapReverb], cur[TapDelay], cur[TapMod], cur[TapComp], cur[TapSat], cur[DriveType], cur[DriveLoKeep],
                              cur[SendReverbB] * 0.01f, cur[SendDelayB] * 0.01f, cur[TapReverbB], cur[TapDelayB], cur[MonoBass] };
        if (! ctrlInit) { for (int k = 0; k < NumCtrl; ++k) prevCtrl[k] = nv[k]; ctrlInit = true; }
        for (int k = 0; k < NumCtrl; ++k)
        {
            for (int i = 0; i < m; ++i)
                ctrl[(size_t) k][(size_t) (s0 + i)] = prevCtrl[k] + (nv[k] - prevCtrl[k]) * (float) (i + 1) / (float) m;
            prevCtrl[k] = nv[k];
        }
    }

    // ---- send tap points (post-filter, post-EQ), delayed so they line up with the oversampled main path ----
    const int osMode = juce::jlimit (0, 2, (int) std::lround (pOs->load()));
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].setLength (latencyFor[osMode]); fltDelay[c].setLength (latencyFor[osMode]); eqDelay[c].setLength (latencyFor[osMode]);
        for (int i = 0; i < n; ++i)
        {
            fltBuf[(size_t) c][(size_t) i] = fltDelay[c].process (fltBuf[(size_t) c][(size_t) i]);
            eqBuf[(size_t) c][(size_t) i]  = eqDelay[c].process (eqBuf[(size_t) c][(size_t) i]);
        }
    }

    // ---- pass 2: drive (console / tape / tube shapers, optional Low Keep), with Off / 2x / 4x oversampling ----
    {
        // Low Keep: the bass is cut by inverse low shelves *before* the shaper and restored *after* it. Linear signals pass
        // unchanged, but the low end hits the saturation ~12 dB lower, so it stays clean while the mids and highs get the grit.
        const float lk = ctrl[C_LoKeep][(size_t) (n - 1)];
        const bool useLk = lk > 0.002f;
        if (useLk)
        {
            if (std::abs (lk - lastLoKeep) > 1e-4f)
            {
                loPre.c  = BiquadCoefs::lowShelf (sr, 140.0, -12.0 * (double) lk);
                loPost.c = BiquadCoefs::lowShelf (sr, 140.0, +12.0 * (double) lk);
                lastLoKeep = lk;
            }
            for (int i = 0; i < n; ++i) { L[i] = loPre.process (0, L[i]); R[i] = loPre.process (1, R[i]); }
        }
        else if (lastLoKeep >= 0.f) { loPre.reset(); loPost.reset(); lastLoKeep = -1.f; }

        const float dcR = 1.f - 4e-4f / (float) (1 << osMode);
        const float drEnd = ctrl[C_Drive][(size_t) (n - 1)] * 0.01f;
        const float tapeHz = juce::jmin (16000.f, 0.45f * (float) sr * (float) (1 << osMode)) - 10000.f * drEnd;   // tape loses highs as it is driven
        const float tapeA = 1.f - std::exp (-2.f * juce::MathConstants<float>::pi * juce::jmax (3000.f, tapeHz) / ((float) sr * (float) (1 << osMode)));

        auto shape = [&] (int type, float x, float dr, size_t c) -> float
        {
            const float y = driveShape (type, x, dr);
            if (type != 1) return y;
            tapeLp[c] += tapeA * (y - tapeLp[c]);   // tape loses highs as it is driven
            return tapeLp[c];
        };

        auto saturate = [&] (float* d, size_t count, size_t c)
        {
            for (size_t j = 0; j < count; ++j)
            {
                const float dr = ctrl[C_Drive][j >> osMode] * 0.01f;
                if (dr <= 5e-4f) continue;
                const float tp = juce::jlimit (0.f, 2.f, ctrl[C_DrvType][j >> osMode]);   // fractional while morphing between slots
                const int k0 = juce::jmin (1, (int) tp);
                const float fr = tp - (float) k0;
                const float x = d[j];
                float s = shape (k0, x, dr, c);
                if (fr > 1e-3f) s += (shape (k0 + 1, x, dr, c) - s) * fr;
                const float y = s - dcX[c] + dcR * dcY[c];            // remove the DC created by the asymmetric terms
                dcX[c] = s; dcY[c] = y;
                d[j] = x + (y - x) * juce::jmin (1.f, dr * 10.f);
            }
        };
        if (osMode == 0) { saturate (L, (size_t) n, 0); saturate (R, (size_t) n, 1); }
        else
        {
            float* chans[2] = { L, R };
            juce::dsp::AudioBlock<float> blk (chans, 2, (size_t) n);
            auto& o = osMode == 1 ? os2 : os4;
            auto up = o.processSamplesUp (blk);
            for (size_t c = 0; c < 2; ++c) saturate (up.getChannelPointer (c), up.getNumSamples(), c);
            o.processSamplesDown (blk);
        }
        if (useLk)
            for (int i = 0; i < n; ++i) { L[i] = loPost.process (0, L[i]); R[i] = loPost.process (1, R[i]); }
    }
    // ---- pass 3: width, mono bass, pan, fader, FX buses, master mix ----
    // Mono Bass: a Linkwitz-Riley high-pass on the side signal, and the matching all-pass on the mid so the two stay in phase.
    const float monoHz = ctrl[C_Mono][(size_t) (n - 1)];
    const float monoAmt = juce::jlimit (0.f, 1.f, monoHz / 20.f);
    if (monoAmt > 0.f && std::abs (monoHz - lastMono) > 0.1f)
    {
        const double f = juce::jmax (20.0, (double) monoHz);
        monoHp1.c = monoHp2.c = BiquadCoefs::highpass (sr, f, 0.70710678);
        monoAp.c = BiquadCoefs::allpass (sr, f, 0.70710678);
        lastMono = monoHz;
    }
    else if (monoAmt <= 0.f && lastMono >= 0.f) { monoAp.reset(); monoHp1.reset(); monoHp2.reset(); lastMono = -1.f; }
    const float bpm = (float) juce::jlimit (20.0, 400.0, hostBpm.load());
    mod.setParams (fx.modMode, fx.modSync ? (float) ((double) bpm / 60.0 / delayDivBeats (fx.modDiv)) : fx.modRate, fx.modDepth, fx.modAmount, fx.modTone);
    for (int k = 0; k < 2; ++k)
    {
        const auto& r = fx.rev[k]; const auto& d = fx.dl[k];
        reverb[k].setParams (r.mode, r.decay, r.pre, r.size, r.damp, r.loCut);
        rm::dsp::StereoDelay::Params dp;
        dp.voice = d.voice;
        dp.timeSamples = d.sync ? (float) (60.0 / (double) bpm * delayDivBeats (d.div) * sr) : d.timeMs * 0.001f * (float) sr;
        dp.feedback = d.fb; dp.loCutHz = d.loCut; dp.hiCutHz = d.hiCut; dp.spread = d.spread; dp.mod = d.mod;
        dly[k].setParams (dp);
    }    sat.setControl (fx.satFlavor, fx.satDrive, fx.satFocus, fx.satTilt);
    const float atk = std::exp (-1.f / (0.003f * (float) sr));
    const float rel = std::exp (-1.f / (juce::jmax (1.f, fx.compRel) * 0.001f * (float) sr));
    bool anySolo = false;
    for (int b = 0; b < 8; ++b) anySolo = anySolo || pSolo[b]->load() > 0.5f;
    float gateTarget[8];
    for (int b = 0; b < 8; ++b)
        gateTarget[b] = (pMute[b]->load() > 0.5f || (anySolo && pSolo[b]->load() <= 0.5f)) ? 0.f : 1.f;
    const bool flush = flushBuses;
    const float halfPi = juce::MathConstants<float>::halfPi;

    for (int i = 0; i < n; ++i)
    {
        const float gain = ctrl[C_Gain][(size_t) i];
        float l = L[i] * gain, r = R[i] * gain;

        float M = 0.5f * (l + r), S = 0.5f * (l - r) * ctrl[C_Width][(size_t) i];
        if (monoAmt > 0.f)
        {
            M += (monoAp.process (0, M) - M) * monoAmt;
            S += (monoHp2.process (0, monoHp1.process (0, S)) - S) * monoAmt;
        }
        l = M + S; r = M - S;
        // balance: the side panned towards stays as it is, the other one fades out, so nothing ever gets louder
        const float pan = ctrl[C_Pan][(size_t) i];
        if (pan > 0.f) l *= std::cos (juce::jmin (1.f, pan) * halfPi);
        else if (pan < 0.f) r *= std::cos (juce::jmin (1.f, -pan) * halfPi);

        const float fader = ctrl[C_Level][(size_t) i];
        // each send bus listens at its own tap point: 0 input, 1 post-filter, 2 post-EQ, 3 pre-fader, 4 post-fader (crossfaded while morphing)
        static const int tapCtrl[7] = { C_TapRev, C_TapDly, C_TapMod, C_TapCmp, C_TapSat, C_TapRevB, C_TapDlyB };
        float tL[7], tR[7];
        for (int bus = 0; bus < 7; ++bus)
        {
            const float tp = juce::jlimit (0.f, 4.f, ctrl[(size_t) tapCtrl[bus]][(size_t) i]);
            const int k0 = (int) tp, k1 = juce::jmin (4, k0 + 1);
            const float fr = tp - (float) k0;
            const float sl[5] = { dryBuf[0][(size_t) i], fltBuf[0][(size_t) i], eqBuf[0][(size_t) i], l, l * fader };
            const float sr_[5] = { dryBuf[1][(size_t) i], fltBuf[1][(size_t) i], eqBuf[1][(size_t) i], r, r * fader };
            tL[bus] = sl[k0] + (sl[k1] - sl[k0]) * fr;
            tR[bus] = sr_[k0] + (sr_[k1] - sr_[k0]) * fr;
        }
        // mixer mute / solo: gates on the returns (direct signal + the five buses), ramped across the chunk
        const float gtt = (float) (i + 1) / (float) n;
        float gate[8];
        for (int b = 0; b < 8; ++b) gate[b] = prevGate[b] + (gateTarget[b] - prevGate[b]) * gtt;
        const float dirA = fader * gate[0];

        const float sRev = ctrl[C_Rev][(size_t) i], sDly = ctrl[C_Dly][(size_t) i], sMod = ctrl[C_Mod][(size_t) i],
                    sCmp = ctrl[C_Cmp][(size_t) i], sSat = ctrl[C_Sat][(size_t) i];

        // reverb
        float rvL, rvR, rbL, rbR;
        reverb[0].process (tL[0] * sRev * 0.35f, tR[0] * sRev * 0.35f, rvL, rvR);
        reverb[1].process (tL[5] * ctrl[C_RevB][(size_t) i] * 0.35f, tR[5] * ctrl[C_RevB][(size_t) i] * 0.35f, rbL, rbR);

        // delay
        float dL, dR, eL, eR;
        dly[0].process (0.5f * (tL[1] + tR[1]) * sDly, dL, dR);
        dly[1].process (0.5f * (tL[6] + tR[6]) * ctrl[C_DlyB][(size_t) i], eL, eR);

        // modulation
        float mL, mR;
        mod.process (tL[2], tR[2], mL, mR);

        // parallel compression
        // the detector sees the tap signal at full level (the send only scales the return)
        const float g = comp.process (tL[3], tR[3], fx.compThresh, fx.compRatio, atk, rel);
        const float cL = compDrv.process (0, tL[3] * g * 0.85f, fx.compDrive) * fx.compOut * sCmp,
                    cR = compDrv.process (1, tR[3] * g * 0.85f, fx.compDrive) * fx.compOut * sCmp;

        // grit bus
        float gL = tL[4], gR = tR[4];
        sat.process (gL, gR);
        gL *= sSat * 0.6f; gR *= sSat * 0.6f;

        const float bg = flush ? 1.f - (float) (i + 1) / (float) n : 1.f;
        rvL *= bg; rvR *= bg; rbL *= bg; rbR *= bg; dL *= bg; dR *= bg; eL *= bg; eR *= bg; mL *= bg; mR *= bg;
        const float wetL = l * dirA + rvL * gate[1] + dL * gate[2] + mL * sMod * gate[3] + cL * gate[4] + gL * gate[5] + rbL * gate[6] + eL * gate[7];
        const float wetR = r * dirA + rvR * gate[1] + dR * gate[2] + mR * sMod * gate[3] + cR * gate[4] + gR * gate[5] + rbR * gate[6] + eR * gate[7];

        const float t = (float) (i + 1) / (float) n;
        const float mixA = prevMix + (fx.mixAmt - prevMix) * t;
        const float outG = prevOut + (fx.outGain - prevOut) * t;
        const float dl = dryBuf[0][(size_t) i], dr = dryBuf[1][(size_t) i];
        L[i] = (dl + (wetL - dl) * mixA) * outG;   // no clipper: levels above 0 dBFS are the host's to handle
        R[i] = (dr + (wetR - dr) * mixA) * outG;
    }
    prevMix = fx.mixAmt; prevOut = fx.outGain;
    for (int b = 0; b < 8; ++b) prevGate[b] = gateTarget[b];
    if (flush) { resetBusTails(); flushBuses = false; }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackMorphProcessor(); }
