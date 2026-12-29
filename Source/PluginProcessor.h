#pragma once
#include "Common.h"
#include "Dsp.h"
#include <array>
#include <atomic>

class RackMorphProcessor : public juce::AudioProcessor,
                           public juce::ChangeBroadcaster,
                           private juce::AsyncUpdater,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    struct SlotMeta { juce::String name; juce::Colour colour; };
    struct Node     { int id; double beat; int slot; int transition; };
    struct Marker   { int id; double beat; juce::String label; juce::Colour colour; };

    RackMorphProcessor();
    ~RackMorphProcessor() override;

    // ---- AudioProcessor ----
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RackMorph"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void updateTrackProperties (const TrackProperties&) override;

    // ---- host parameters ----
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setParamValue (const juce::String& id, float realValue);   // with gesture, for UI buttons

    // ---- project model (message thread only) ----
    rm::ProjectState project;
    SlotMeta meta[rm::kNumSlots];
    std::vector<Node> nodes;
    std::vector<Marker> markers;
    // size of the fixed layout; the editor scales it to the window
    static constexpr int kDesignW = 944, kDesignH = 600, kMinEditorW = 755, kMaxEditorW = 2266;
    int selectedSlot = 1, zoomBars = 8, editorWidth = kDesignW;
    double snapBeats = 0.25;

    void commit (bool notify = true);
    void setSlotParam (int slot, int p, float v);
    void setSlotBypass (int slot, bool b);
    void setSectionBypass (int slot, int sec, bool b);
    void resetSlot (int slot);
    void clearTimeline();   // removes every node and marker; slots are kept
    void copySlot (int slot);
    void pasteSlot (int slot);
    void setSlotName (int slot, const juce::String& n);

    int  addNode (double beat, int slot);
    void moveNode (int id, double beat, int slot);
    void setNodeTransition (int id, int t);
    void deleteNode (int id);
    int  addMarker (double beat, const juce::String& label);
    void setMarkerLabel (int id, const juce::String& label);
    void deleteMarker (int id);

    juce::String getTrackName() const { const juce::SpinLock::ScopedLockType l (nameLock); return trackName; }

    // ---- telemetry (audio -> UI) ----
    std::atomic<float> peakL { 0.f }, peakR { 0.f }, grDb { 0.f }, dynGrDb { 0.f }, morphT { 0.f };
    std::atomic<int> morphA { 0 }, morphB { 0 };
    std::atomic<double> hostPpq { 0.0 }, hostBpm { 120.0 }, beatsPerBar { 4.0 };
    std::atomic<bool> hostPlaying { false };

private:
    void handleAsyncUpdate() override;
    void parameterChanged (const juce::String&, float) override;
    juce::ValueTree buildProjectTree() const;
    void loadProjectTree (const juce::ValueTree&);

    int nextId = 1;
    rm::SlotDsp clipboard; bool hasClipboard = false;
    juce::String trackName;
    mutable juce::SpinLock nameLock;

    // thread hand-off
    juce::SpinLock lock;
    rm::ProjectState shared;
    std::atomic<bool> dirty { true };

    // ---- audio thread ----
    static constexpr int kChunk = 512, kSub = 32;
    enum Ctrl { C_Drive, C_Gain, C_Width, C_Pan, C_Rev, C_Dly, C_Mod, C_Cmp, C_Sat, C_Level,
                C_TapRev, C_TapDly, C_TapMod, C_TapCmp, C_TapSat, C_DrvType, C_LoKeep, C_RevB, C_DlyB, C_TapRevB, C_TapDlyB, C_Mono, NumCtrl };

    struct FxParams
    {
        struct Rev { float size, damp, decay, pre, loCut; int mode; };
        struct Dly { float timeMs, fb, loCut, hiCut, spread, mod; int voice, div; bool sync; };
        Rev rev[2]; Dly dl[2];
        float modRate, modDepth, modAmount, modTone, compThresh, compRatio, compRel, compDrive, compOut, satDrive, satFocus, satTilt, mixAmt, outGain;
        int modMode, modDiv, satFlavor;
        bool modSync;
    };

    void processChunk (float* L, float* R, int n, int blockOffset, const FxParams& fx);
    rm::MorphState computeTargets (double beat);

    // per-block transport snapshot used by computeTargets()
    bool blkFollow = true, blkPlaying = false, blkDynamic = false, blkLocked[rm::NumLockGroups] {};
    int blkActive = 1;
    double blkBeat = 0.0, blkBeatsPerSample = 0.0;
    void updateFilterCoefs();

    rm::ProjectState local;
    double sr = 44100.0;
    float cur[rm::NumSlotParams] {}, tgt[rm::NumSlotParams] {};
    bool firstBlock = true, wasMoving = false, ctrlInit = false;
    float prevCtrl[NumCtrl] {};
    float prevIn = 1.f, prevMix = 1.f, prevOut = 1.f, prevGate[8] { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f };
    float tauGlideMs = 25.f;
    bool wasPlaying = false, flushBuses = false;   // clear reverb / delay / modulation tails when playback starts
    double lastCallMs = 0.0, expectedBeat = -1.0;
    void resetBusTails() { for (auto& r : reverb) r.reset(); for (auto& d : dly) d.reset(); mod.reset(); comp.grDb = 0.f; }

    rm::dsp::Biquad hp1, hp2, lp1, lp2, eqLow, eqLm, eqHm, eqHigh, eqLowPeak, eqHighPeak, scHp;
    rm::dsp::SvfBandpass svf, svf2;
    juce::dsp::Oversampling<float> os2 { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true };
    juce::dsp::Oversampling<float> os4 { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true };
    int latencyFor[3] { 0, 0, 0 };
    float dcX[2] {}, dcY[2] {}, tapeLp[2] {};
    rm::dsp::Biquad loPre, loPost;      // "Low Keep": inverse low shelves around the drive shaper
    float lastLoKeep = -1.f;
    rm::dsp::StereoComp stripComp;      // the strip compressor (the Crush Comp bus has its own)
    float compMakeDb = 0.f;   // strip compressor make-up, moving with the same attack and release as its gain reduction
    rm::dsp::Biquad monoAp, monoHp1, monoHp2;   // "Mono Bass"
    float lastMono = -1.f;

    rm::dsp::Reverb reverb[2];
    rm::dsp::StereoDelay dly[2];
    rm::dsp::Modulation mod;
    rm::dsp::StereoComp comp;
    rm::dsp::HardwareDrive compDrv;
    rm::dsp::Saturator sat;
    rm::dsp::IntDelay dryDelay[2], fltDelay[2], eqDelay[2];
    std::vector<float> fltBuf[2], eqBuf[2];   // send tap points: post-filter, post-EQ (input tap = dryBuf)

    std::array<std::vector<float>, NumCtrl> ctrl;
    std::vector<float> dryBuf[2];
    std::vector<float> monoRight;   // the second channel of a mono-out instance

    // cached parameter pointers
    std::atomic<float> *pActive, *pFollow, *pGlide, *pAutoGain, *pMix, *pIn, *pOut, *pLock[rm::NumLockGroups],
        *pOs, *pMute[8], *pSolo[8], *pModMode, *pModSync, *pModDiv, *pModRate, *pModDepth, *pModAmount, *pModTone,
        *pCompThresh, *pCompRatio, *pCompRel, *pCompDrive, *pCompOut, *pSatFlavor, *pSatDrive, *pSatFocus, *pSatTilt;

    struct RevPtr { std::atomic<float> *size, *damp, *mode, *decay, *pre, *loCut; } pRev[2];
    struct DlyPtr { std::atomic<float> *voice, *sync, *time, *div, *fb, *loCut, *hiCut, *spread, *mod; } pDl[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackMorphProcessor)
};
