#pragma once
#include "UIKit.h"

namespace ui
{
// ====================================================================== SlotCard ==
class SlotCard : public juce::Component
{
public:
    SlotCard (RackMorphProcessor& p, int slotIdx)
        : proc (p), idx (slotIdx), bypassBtn ("ON", "BYP"), auditionBtn (""), copyBtn ("COPY"), pasteBtn ("PASTE")
    {
        styleBypass (bypassBtn); bypassBtn.fontSize = 8.f;
        auditionBtn.icon = FlatButton::Speaker; auditionBtn.makeToggle();
        auditionBtn.fillOn = Colour (0x4410b981); auditionBtn.textColOn = col::green;
        copyBtn.fontSize = pasteBtn.fontSize = 7.5f;
        for (auto* b : { &bypassBtn, &auditionBtn, &copyBtn, &pasteBtn }) addAndMakeVisible (*b);

        bypassBtn.onClick = [this] { proc.setSlotBypass (idx, bypassBtn.getToggleState()); };
        auditionBtn.onClick = [this]
        {
            proc.setParamValue ("FollowTimeline", 0.f);
            proc.setParamValue ("ActiveSlot", (float) idx);
        };
        copyBtn.onClick  = [this] { proc.copySlot (idx); };
        pasteBtn.onClick = [this] { proc.pasteSlot (idx); };
    }

    void resized() override
    {
        bypassBtn.setBounds (40, 3, 26, 14);
        auditionBtn.setBounds (68, 3, 24, 14);
        copyBtn.setBounds (5, getHeight() - 21, 27, 16);
        pasteBtn.setBounds (34, getHeight() - 21, 31, 16);
        rebuildCurve();
    }

    void refresh()
    {
        bypassBtn.setToggleState (proc.project.slots[idx].bypassed, juce::dontSendNotification);
        rebuildCurve();
        repaint();
    }
    void tick (float w, bool auditioning)
    {
        auditionBtn.setToggleState (auditioning, juce::dontSendNotification);
        if (std::abs (w - weight) > 0.004f) { weight = w; repaint(); }
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        proc.selectedSlot = idx;
        proc.sendChangeMessage();
    }

    void paint (Graphics& g) override
    {
        const auto& sd = proc.project.slots[idx];
        const auto& meta = proc.meta[idx];
        const bool selected = proc.selectedSlot == idx;
        const float a = sd.bypassed ? 0.45f : 1.f;
        const auto accent = meta.colour;
        auto b = getLocalBounds().toFloat();

        g.setColour (col::surface);
        g.fillRoundedRectangle (b.reduced (0.5f), 5.f);
        g.setColour (selected ? accent : col::border);
        g.drawRoundedRectangle (b.reduced (selected ? 1.f : 0.5f), 5.f, selected ? 1.6f : 1.f);

        // activity LED
        const float lw = sd.bypassed ? 0.f : weight;
        g.setColour (accent.withAlpha (0.18f + 0.82f * lw));
        g.fillEllipse (9.f, 6.f, 8.f, 8.f);
        if (lw > 0.02f) { g.setColour (accent.withAlpha (0.25f * lw)); g.fillEllipse (6.f, 3.f, 14.f, 14.f); }

        g.setColour (col::text.withAlpha (a));
        g.setFont (mono (10.f, true));
        g.drawText (juce::String (idx).paddedLeft ('0', 2), 21, 3, 18, 14, juce::Justification::centredLeft, false);

        g.setFont (sans (10.5f, true));
        g.setColour (accent.withAlpha (a));
        g.drawText (meta.name, 4, 20, getWidth() - 8, 13, juce::Justification::centred, true);

        // mini frequency response
        auto cr = juce::Rectangle<float> (6.f, 35.f, (float) getWidth() - 12.f, 34.f);
        g.setColour (col::surface2); g.fillRoundedRectangle (cr, 3.f);
        g.setColour (col::border); g.drawHorizontalLine ((int) cr.getCentreY(), cr.getX(), cr.getRight());
        g.setColour (accent.withAlpha (a));
        g.strokePath (curve, juce::PathStrokeType (1.4f));

        // readouts
        const float drv = rm::effValue (proc.project, idx, rm::Drive), wid = rm::effValue (proc.project, idx, rm::Width);
        g.setFont (mono (8.5f)); g.setColour (col::dim.withAlpha (a == 1.f ? 1.f : 0.6f));
        g.drawText ("Drv " + juce::String (juce::roundToInt (drv)) + "%", 6, 72, 48, 11, juce::Justification::centredLeft, false);
        g.drawText ("W:" + juce::String (juce::roundToInt (wid)) + "%", getWidth() - 50, 72, 44, 11, juce::Justification::centredRight, false);

        // send bars R D M C S
        static const char* lab[rm::kNumFxBuses] = { "D", "d", "R", "r", "M", "C", "S" };   // lower case = the B bus
        static const int busAt[rm::kNumFxBuses] = { 1, 6, 0, 5, 2, 3, 4 };           // display order: delays, reverbs, then the rest
        const float slotW = ((float) getWidth() - 12.f) / (float) rm::kNumFxBuses;
        for (int i = 0; i < rm::kNumFxBuses; ++i)
        {
            const float v = rm::effValue (proc.project, idx, rm::sendParam (busAt[i])) / 100.f;
            const float bx = 6.f + slotW * (float) i + (slotW - 8.f) * 0.5f;
            g.setColour (col::surface2); g.fillRoundedRectangle (bx, 86.f, 8.f, 16.f, 2.f);
            g.setColour (accent.withAlpha (a));
            g.fillRoundedRectangle (bx, 86.f + 16.f * (1.f - v), 8.f, 16.f * v, 2.f);
            g.setColour (col::dim); g.setFont (mono (7.f));
            g.drawText (lab[i], (int) (bx - 3.f), 102, 14, 9, juce::Justification::centred, false);
        }

        // footer badge
        juce::String badge; Colour bc = col::dim;
        if (sd.bypassed)               { badge = "BYP"; bc = col::amber; }
        else if (weight > 0.001f)      { badge = juce::String (juce::roundToInt (weight * 100.f)) + "%"; bc = accent; }
        else                           badge = sd.v[rm::FilterMode] > 0.5f ? "BP" : "HP/LP";
        g.setColour (bc); g.setFont (mono (8.5f, true));
        g.drawText (badge, 66, getHeight() - 21, getWidth() - 68, 16, juce::Justification::centred, false);
    }

private:
    void rebuildCurve()
    {
        using namespace rm;
        using rm::dsp::BiquadCoefs;
        curve.clear();
        const float cw = (float) getWidth() - 12.f, ch = 34.f;
        if (cw < 10.f) return;
        auto v = [this] (int p) { return (double) effValue (proc.project, idx, p); };
        const double sr = 48000.0;
        const double hf = v (HpfFreq), lf = v (LpfFreq);
        const bool bp = v (FilterMode) > 0.5;
        const auto h1 = BiquadCoefs::highpass (sr, hf, v (HpfRes)), h2 = BiquadCoefs::highpass (sr, hf, 0.707);
        const auto l1 = BiquadCoefs::lowpass (sr, lf, v (LpfRes)),  l2 = BiquadCoefs::lowpass (sr, lf, 0.707);
        const auto e1 = v (EqLowBell) > 0.5 ? BiquadCoefs::peaking (sr, v (EqLowFreq), v (EqLowGain), kFixedBellQ)
                                              : BiquadCoefs::lowShelf (sr, v (EqLowFreq), v (EqLowGain));
        const auto e2 = BiquadCoefs::peaking (sr, v (EqLmFreq), v (EqLmGain), v (EqLmQ));
        const auto e3 = BiquadCoefs::peaking (sr, v (EqHmFreq), v (EqHmGain), v (EqHmQ));
        const auto e4 = v (EqHighBell) > 0.5 ? BiquadCoefs::peaking (sr, v (EqHighFreq), v (EqHighGain), kFixedBellQ)
                                               : BiquadCoefs::highShelf (sr, v (EqHighFreq), v (EqHighGain));
        const double bpQ = v (BpQ), f0 = v (BpFreq);
        const bool bp24 = v (BpSlope) > 0.5;
        const int N = 64;
        for (int k = 0; k < N; ++k)
        {
            const double f = 20.0 * std::pow (1000.0, (double) k / (N - 1));
            double mag = 1.0;
            if (! bp)
            {
                const double hpA = hpfAmount (hf), lpA = lpfAmount (lf);
                mag *= 1.0 + hpA * (h1.magnitude (f, sr) * (v (HpfSlope) > 0.5 ? h2.magnitude (f, sr) : 1.0) - 1.0);
                mag *= 1.0 + lpA * (l1.magnitude (f, sr) * (v (LpfSlope) > 0.5 ? l2.magnitude (f, sr) : 1.0) - 1.0);
            }
            else
            {
                const double x = f / f0 - f0 / f, m1 = 1.0 / std::sqrt (1.0 + bpQ * bpQ * x * x);
                mag *= bp24 ? m1 * m1 : m1;
            }
            mag *= e1.magnitude (f, sr) * e2.magnitude (f, sr) * e3.magnitude (f, sr) * e4.magnitude (f, sr);
            const double db = juce::jlimit (-18.0, 18.0, 20.0 * std::log10 (juce::jmax (mag, 1e-4)));
            const float x = 6.f + cw * (float) k / (float) (N - 1);
            const float y = 35.f + ch * 0.5f - (float) (db / 18.0) * (ch * 0.5f - 1.f);
            if (k == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        }
    }

    RackMorphProcessor& proc;
    int idx;
    FlatButton bypassBtn, auditionBtn, copyBtn, pasteBtn;
    juce::Path curve;
    float weight = 0.f;
};

// ===================================================================== HeaderBar ==
class HeaderBar : public juce::Component
{
public:
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    explicit HeaderBar (RackMorphProcessor& p)
        : proc (p), followBtn ("MANUAL SLOT", "TIMELINE ON"), autoBtn ("AUTO-GAIN"), dryBtn ("DRY"),
          in ("Input", Knob::Compact), glide ("Glide", Knob::Compact), mix ("Mix", Knob::Compact), out ("Output", Knob::Compact)
    {
        followBtn.makeToggle(); followBtn.fillOn = Colour (0x3306b6d4); followBtn.textColOn = Colour (0xff22d3ee);
        autoBtn.makeToggle();   autoBtn.fillOn = Colour (0x3310b981);   autoBtn.textColOn = col::green;
        dryBtn.makeToggle();    dryBtn.fillOn = Colour (0x44a1a1aa);    dryBtn.textColOn = col::text;
        for (auto* b : { &followBtn, &autoBtn, &dryBtn }) addAndMakeVisible (*b);
        autoBtn.setTooltip ("Auto-Gain: compensates the level added or removed by the drive and the compressors. The EQ is left alone.");
        followAtt = std::make_unique<BA> (proc.apvts, "FollowTimeline", followBtn);
        autoAtt   = std::make_unique<BA> (proc.apvts, "AutoGain", autoBtn);
        dryBtn.onClick = [this]
        {
            proc.setParamValue ("FollowTimeline", 0.f);
            proc.setParamValue ("ActiveSlot", 0.f);
        };

        in.attach (proc.apvts, "InputGain", true);
        in.format = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + "dB"; };
        in.slider.setTooltip ("Input trim: sets the level into the whole strip");
        glide.attach (proc.apvts, "MorphGlide");
        glide.format = [] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 2) + "s" : juce::String (juce::roundToInt (v)) + "ms"; };
        mix.attach (proc.apvts, "MasterMix");
        mix.format = [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; };
        out.attach (proc.apvts, "OutputGain", true);
        out.format = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + "dB"; };
        for (auto* k : { &in, &glide, &mix, &out }) { k->setAccent (col::text); addAndMakeVisible (*k); }

        osBox.addItemList ({ "Off", "2x", "4x" }, 1);
        osBox.setTooltip ("Oversampling for the drive saturation (higher = less aliasing, more CPU and latency)");
        addAndMakeVisible (osBox);
        osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "Oversampling", osBox);
    }

    void resized() override
    {
        followBtn.setBounds (288, 11, 100, 22);
        autoBtn.setBounds (394, 11, 80, 22);
        dryBtn.setBounds (480, 11, 48, 22);
        in.setBounds (536, 2, 76, 40);
        glide.setBounds (614, 2, 68, 40);
        mix.setBounds (686, 2, 64, 40);
        out.setBounds (754, 2, 76, 40);
        osBox.setBounds (852, 11, 56, 22);
    }

    void tick()
    {
        const float l = proc.peakL.exchange (0.f), r = proc.peakR.exchange (0.f);
        dispL = juce::jmax (l, dispL * 0.88f);
        dispR = juce::jmax (r, dispR * 0.88f);
        const bool follow = proc.apvts.getRawParameterValue ("FollowTimeline")->load() > 0.5f;
        const bool dry = ! follow && (int) proc.apvts.getRawParameterValue ("ActiveSlot")->load() == 0;
        dryBtn.setToggleState (dry, juce::dontSendNotification);
        repaint();
    }

    void paint (Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (col::surface); g.fillRoundedRectangle (b, 6.f);
        g.setColour (col::border);  g.drawRoundedRectangle (b.reduced (0.5f), 6.f, 1.f);

        g.setColour (col::text);
        g.setFont (sans (14.f, true));
        g.drawText ("RACKMORPH", 12, 4, 104, 20, juce::Justification::centredLeft, false);
        {
            const juce::String sub = "Automation made easy by Achtpoot Audio";
            const auto subFont = sans (7.5f, false);
            juce::GlyphArrangement ga; ga.addLineOfText (subFont, sub, 0.f, 0.f);
            auto pill = juce::Rectangle<float> (102.f, 8.f, ga.getBoundingBox (0, -1, false).getWidth() + 14.f, 14.f);
            g.setColour (Colour (0xff27272a)); g.fillRoundedRectangle (pill, 7.f);
            g.setColour (col::dim); g.setFont (subFont);
            g.drawText (sub, pill.toNearestInt(), juce::Justification::centred, false);
        }

        // transport
        const bool playing = proc.hostPlaying.load();
        const double ppq = proc.hostPpq.load(), bpb = juce::jmax (1.0, proc.beatsPerBar.load());
        const int bar = (int) std::floor (ppq / bpb) + 1, beat = (int) std::floor (std::fmod (ppq, bpb)) + 1;
        g.setColour (playing ? col::green : col::dim);
        if (playing) { juce::Path t; t.addTriangle (12.f, 28.f, 12.f, 38.f, 20.f, 33.f); g.fillPath (t); }
        else { g.fillRect (12.f, 28.f, 3.f, 10.f); g.fillRect (18.f, 28.f, 3.f, 10.f); }
        g.setColour (col::text); g.setFont (mono (10.f));
        g.drawText (juce::String (proc.hostBpm.load(), 1) + " BPM   " + juce::String (juce::jmax (1, bar)) + "." + juce::String (juce::jmax (1, beat)),
                    26, 26, 140, 14, juce::Justification::centredLeft, false);
        g.setColour (col::dim); g.setFont (sans (9.f));
        g.drawText (proc.getTrackName().isEmpty() ? juce::String ("(no track name)") : proc.getTrackName(),
                    170, 26, 120, 14, juce::Justification::centredLeft, true);

        g.setColour (col::dim); g.setFont (sans (8.5f, true));
        g.drawText ("OS", 834, 11, 16, 22, juce::Justification::centredRight, false);

        // meters
        auto meter = [&] (float x, float v)
        {
            const float db = juce::Decibels::gainToDecibels (v, -60.f);
            const float f = juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f);
            const float h = 32.f, y0 = 6.f;
            g.setColour (col::surface2); g.fillRoundedRectangle (x, y0, 7.f, h, 2.f);
            g.setColour (db > -1.f ? col::red : db > -9.f ? col::amber : col::green);
            g.fillRoundedRectangle (x, y0 + h * (1.f - f), 7.f, h * f, 2.f);
        };
        meter ((float) getWidth() - 20.f, dispL); meter ((float) getWidth() - 11.f, dispR);
        g.setColour (col::dim); g.setFont (mono (7.f));
        g.drawText ("L R", getWidth() - 24, 37, 24, 7, juce::Justification::centred, false);
    }

private:
    RackMorphProcessor& proc;
    FlatButton followBtn, autoBtn, dryBtn;
    Knob in, glide, mix, out;
    std::unique_ptr<BA> followAtt, autoAtt;
    juce::ComboBox osBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;
    float dispL = 0.f, dispR = 0.f;
};

// ===================================================================== Inspector ==
class Inspector : public juce::Component
{
public:
    explicit Inspector (RackMorphProcessor& p)
        : proc (p), slotBypass ("ON", "BYP"), resetBtn ("Reset Strip"), loKeepBtn ("LOW KEEP"),
          modeBtn ("HP + LP", "BANDPASS"), hpSlope ("12 dB", "24 dB"), lpSlope ("12 dB", "24 dB"), bpSlope ("12 dB", "24 dB"), advBtn ("Edit"),
          lfShape ("SHELF", "BELL"), hfShape ("SHELF", "BELL"),
          qLm ("Q"), qHm ("Q"), scHp ("SC HP")
    {
        using namespace rm;
        for (int s = 0; s < NumSections; ++s)
        {
            styleBypass (secBypass[s]); styleLock (lockBtn[s]);
            addAndMakeVisible (secBypass[s]); addAndMakeVisible (lockBtn[s]);
            secBypass[s].onClick = [this, s] { proc.setSectionBypass (proc.selectedSlot, s, secBypass[s].getToggleState()); };
        }
        lockBtn[SecFilter].onClick = [this] { proc.setParamValue ("LockFilter", lockBtn[SecFilter].getToggleState() ? 1.f : 0.f); };
        lockBtn[SecEQ].onClick     = [this] { proc.setParamValue ("LockEQ", lockBtn[SecEQ].getToggleState() ? 1.f : 0.f); };
        lockBtn[SecDyn].onClick    = [this] { proc.setParamValue ("LockDynamics", lockBtn[SecDyn].getToggleState() ? 1.f : 0.f); };
        lockBtn[SecMix].onClick    = [this]
        {
            const float v = lockBtn[SecMix].getToggleState() ? 1.f : 0.f;
            proc.setParamValue ("LockDrive", v); proc.setParamValue ("LockStereo", v);
        };
        lockBtn[SecSends].onClick  = [this] { proc.setParamValue ("LockSends", lockBtn[SecSends].getToggleState() ? 1.f : 0.f); };

        styleBypass (slotBypass); slotBypass.fontSize = 9.f;
        slotBypass.onClick = [this] { proc.setSlotBypass (proc.selectedSlot, slotBypass.getToggleState()); };
        for (auto* b : { &slotBypass, &resetBtn, &advBtn }) addAndMakeVisible (*b);

        resetBtn.onClick = [this] { proc.resetSlot (proc.selectedSlot); };

        addAndMakeVisible (nameEd);
        nameEd.setInputRestrictions (18);
        nameEd.setFont (sans (12.f, true));
        nameEd.setJustification (juce::Justification::centredLeft);
        nameEd.setIndents (4, 2);
        nameEd.onTextChange = [this] { proc.setSlotName (proc.selectedSlot, nameEd.getText()); };

        modeBtn.makeToggle(); modeBtn.fontSize = 9.f;
        hpSlope.makeToggle(); lpSlope.makeToggle();
        modeBtn.onClick = [this] { proc.setSlotParam (proc.selectedSlot, FilterMode, modeBtn.getToggleState() ? 1.f : 0.f); };
        hpSlope.onClick = [this] { proc.setSlotParam (proc.selectedSlot, HpfSlope, hpSlope.getToggleState() ? 1.f : 0.f); };
        lpSlope.onClick = [this] { proc.setSlotParam (proc.selectedSlot, LpfSlope, lpSlope.getToggleState() ? 1.f : 0.f); };
        bpSlope.makeToggle();
        bpSlope.onClick = [this] { proc.setSlotParam (proc.selectedSlot, BpSlope, bpSlope.getToggleState() ? 1.f : 0.f); };
        for (auto* b : { &modeBtn, &hpSlope, &lpSlope, &bpSlope }) addAndMakeVisible (*b);

        lfShape.makeToggle(); hfShape.makeToggle(); lfShape.fontSize = hfShape.fontSize = 8.f;
        lfShape.onClick = [this] { proc.setSlotParam (proc.selectedSlot, EqLowBell, lfShape.getToggleState() ? 1.f : 0.f); };
        hfShape.onClick = [this] { proc.setSlotParam (proc.selectedSlot, EqHighBell, hfShape.getToggleState() ? 1.f : 0.f); };
        addAndMakeVisible (lfShape); addAndMakeVisible (hfShape);

        // drive character + low-end protection (Output panel)
        driveBox.addItemList ({ "Console", "Tape", "Tube" }, 1);
        driveBox.setTooltip ("Drive character: Console (tanh), Tape (soft knee, loses highs), Tube (asymmetric, even harmonics)");
        driveBox.onChange = [this] { if (! refreshing) proc.setSlotParam (proc.selectedSlot, DriveType, (float) (driveBox.getSelectedId() - 1)); };
        addAndMakeVisible (driveBox);
        loKeepBtn.makeToggle(); loKeepBtn.fontSize = 8.f;
        loKeepBtn.setTooltip ("Low Keep: bass is reduced before the saturation and restored afterwards, so lows stay clean");
        loKeepBtn.onClick = [this] { proc.setSlotParam (proc.selectedSlot, DriveLoKeep, loKeepBtn.getToggleState() ? 1.f : 0.f); };
        addAndMakeVisible (loKeepBtn);

        for (int i = 0; i < NumSlotParams; ++i)
        {
            if (info (i).kind == Discrete) continue;
            if (i >= rm::Level) continue;   // sends and taps: shown as faders in the Mixer panel
            if (i == EqLmQ || i == EqHmQ || i == rm::CompScHp) continue;
            knobs[i] = std::make_unique<Knob> (info (i).label);
            knobs[i]->setupSlotParam (i);
            knobs[i]->onChange = [this, i] (float v) { proc.setSlotParam (proc.selectedSlot, i, v); };
            addAndMakeVisible (*knobs[i]);
        }
        knobs[HpfFreq]->setLabel ("HPF"); knobs[LpfFreq]->setLabel ("LPF"); knobs[BpFreq]->setLabel ("Center");
        knobs[HpfRes]->setLabel ("HP Q"); knobs[LpfRes]->setLabel ("LP Q"); knobs[BpQ]->setLabel ("Q");
        for (int i : { EqLowFreq, EqLmFreq, EqHmFreq, EqHighFreq }) knobs[i]->setLabel (juce::String (info (i).label));
        knobs[EqLowGain]->setLabel ("LF"); knobs[EqLmGain]->setLabel ("LM"); knobs[EqHmGain]->setLabel ("HM"); knobs[EqHighGain]->setLabel ("HF");
        knobs[CompThresh]->format  = [] (double v) { return v > -0.05 ? juce::String ("Off") : juce::String (v, 1) + "dB"; };
        knobs[CompRatio]->format   = [] (double v) { return juce::String (v, 1) + ":1"; };
        knobs[CompAttack]->format  = [] (double v) { return juce::String (v, v < 10.0 ? 1 : 0) + "ms"; };
        knobs[CompRelease]->format = [] (double v) { return juce::String (juce::roundToInt (v)) + "ms"; };
        knobs[CompRatio]->slider.setSkewFactorFromMidPoint (4.0);
        knobs[CompAttack]->slider.setSkewFactorFromMidPoint (10.0);
        knobs[CompRelease]->slider.setSkewFactorFromMidPoint (150.0);
        knobs[MonoBass]->format = [] (double v) { return v < 1.0 ? juce::String ("Off") : juce::String (juce::roundToInt (juce::jmax (20.0, v))) + "Hz"; };
        static const char* faderLabels[8] = { "Fader", "Rev A", "Dly A", "Mod", "Cmp", "Grit", "Rev B", "Dly B" };
        for (int k = 0; k < 8; ++k)
        {
            const int p = k == 0 ? (int) rm::Level : rm::sendParam (k - 1);
            faders[k] = std::make_unique<Fader> (faderLabels[k], k > 0);
            faders[k]->setupSlotParam (p);
            static const char* busIds[8] = { "Out", "Rev", "Dly", "Mod", "Cmp", "Grit", "RevB", "DlyB" };
            faders[k]->attachSoloMute (proc.apvts, juce::String ("Solo") + busIds[k], juce::String ("Mute") + busIds[k]);
            faders[k]->onChange = [this, p] (float v) { proc.setSlotParam (proc.selectedSlot, p, v); };
            if (k > 0) faders[k]->onTap = [this, k] (int t) { proc.setSlotParam (proc.selectedSlot, rm::tapParam (k - 1), (float) t); };
            addAndMakeVisible (*faders[k]);
        }

        qLm.onChange = [this] (float v) { proc.setSlotParam (proc.selectedSlot, EqLmQ, v); };
        qHm.onChange = [this] (float v) { proc.setSlotParam (proc.selectedSlot, EqHmQ, v); };
        addAndMakeVisible (qLm); addAndMakeVisible (qHm);
        scHp.setTooltip ("Sidechain high-pass: the compressor ignores the lows below this frequency. Drag to set, double-click for off.");
        scHp.onChange = [this] (float v) { proc.setSlotParam (proc.selectedSlot, rm::CompScHp, v); };
        addAndMakeVisible (scHp);
        advBtn.onClick = [this] { if (onAdvFx) onAdvFx(); };

    }

    std::function<void()> onAdvFx;

    void refresh()
    {
        using namespace rm;
        const int s = proc.selectedSlot;
        const auto& sd = proc.project.slots[s];
        const auto accent = proc.meta[s].colour;

        slotBypass.setToggleState (sd.bypassed, juce::dontSendNotification);
        for (int i = 0; i < NumSections; ++i)
            secBypass[i].setToggleState (sd.secBypass[i], juce::dontSendNotification);
        for (int i = 0; i < NumSlotParams; ++i)
            if (knobs[i])
            {
                knobs[i]->setValue (sd.v[i]);
                knobs[i]->setAccent (accent);
                knobs[i]->setAlpha (sd.bypassed || sd.secBypass[info (i).sec] ? 0.4f : 1.f);
            }
        for (int k = 0; k < 8; ++k)
        {
            faders[k]->setValue (sd.v[k == 0 ? (int) rm::Level : rm::sendParam (k - 1)]);
            if (k > 0) faders[k]->setTap ((int) std::lround (sd.v[rm::tapParam (k - 1)]));
            faders[k]->setAccent (accent);
            faders[k]->setAlpha (sd.bypassed || sd.secBypass[SecSends] ? 0.4f : 1.f);
        }
        refreshing = true;
        driveBox.setSelectedId ((int) std::lround (sd.v[DriveType]) + 1, juce::dontSendNotification);
        refreshing = false;
        loKeepBtn.setToggleState (sd.v[DriveLoKeep] > 0.5f, juce::dontSendNotification);
        loKeepBtn.fillOn = accent.withAlpha (0.25f); loKeepBtn.textColOn = accent;
        const float mixA = sd.bypassed || sd.secBypass[SecMix] ? 0.4f : 1.f;
        driveBox.setAlpha (mixA); loKeepBtn.setAlpha (mixA);
        lfShape.setToggleState (sd.v[EqLowBell] > 0.5f, juce::dontSendNotification);
        hfShape.setToggleState (sd.v[EqHighBell] > 0.5f, juce::dontSendNotification);
        for (auto* b : { &lfShape, &hfShape })
        {
            b->fillOn = accent.withAlpha (0.25f); b->textColOn = accent;
            b->setAlpha (sd.bypassed || sd.secBypass[SecEQ] ? 0.4f : 1.f);
        }
        scHp.setValue (sd.v[rm::CompScHp]); scHp.setAccent (accent);
        scHp.setAlpha (sd.bypassed || sd.secBypass[SecDyn] ? 0.4f : 1.f);
        qLm.setValue (sd.v[EqLmQ]); qHm.setValue (sd.v[EqHmQ]);
        qLm.setAccent (accent); qHm.setAccent (accent);
        const bool bp = sd.v[FilterMode] > 0.5f;
        modeBtn.setToggleState (bp, juce::dontSendNotification);
        modeBtn.fillOn = accent.withAlpha (0.25f); modeBtn.textColOn = accent;
        hpSlope.setToggleState (sd.v[HpfSlope] > 0.5f, juce::dontSendNotification);
        lpSlope.setToggleState (sd.v[LpfSlope] > 0.5f, juce::dontSendNotification);
        bpSlope.setToggleState (sd.v[BpSlope] > 0.5f, juce::dontSendNotification);
        for (auto* b : { &hpSlope, &lpSlope, &bpSlope }) { b->fillOn = accent.withAlpha (0.25f); b->textColOn = accent; }
        // only the controls of the active filter mode are shown
        for (auto* k : { knobs[HpfFreq].get(), knobs[HpfRes].get(), knobs[LpfFreq].get(), knobs[LpfRes].get() }) k->setVisible (! bp);
        for (auto* k : { knobs[BpFreq].get(), knobs[BpQ].get() }) k->setVisible (bp);
        hpSlope.setVisible (! bp); lpSlope.setVisible (! bp); bpSlope.setVisible (bp);

        if (! nameEd.hasKeyboardFocus (true) && nameEd.getText() != proc.meta[s].name)
            nameEd.setText (proc.meta[s].name, false);
        repaint();
    }

    void tick()
    {
        auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
        lockBtn[rm::SecFilter].setToggleState (P ("LockFilter"), juce::dontSendNotification);
        lockBtn[rm::SecEQ].setToggleState (P ("LockEQ"), juce::dontSendNotification);
        lockBtn[rm::SecDyn].setToggleState (P ("LockDynamics"), juce::dontSendNotification);
        repaint (panelRect[rm::SecDyn]);   // live gain reduction meter
        lockBtn[rm::SecMix].setToggleState (P ("LockDrive") && P ("LockStereo"), juce::dontSendNotification);
        lockBtn[rm::SecSends].setToggleState (P ("LockSends"), juce::dontSendNotification);
    }

    void resized() override
    {
        using namespace rm;
        const int px[5] = { 4, 144, 380, 524, 668 }, pw[5] = { 136, 232, 140, 140, 272 }, py = 34, ph = 170;
        for (int i = 0; i < NumSections; ++i)
        {
            panelRect[i] = { px[i], py, pw[i], ph };
            lockBtn[i].setBounds (px[i] + pw[i] - 8 - 34, py + 3, 34, 14);
            secBypass[i].setBounds (px[i] + pw[i] - 8 - 34 - 4 - 30, py + 3, 30, 14);
        }
        // bar
        nameEd.setBounds (86, 5, 150, 22);
        slotBypass.setBounds (244, 6, 44, 20);
        resetBtn.setBounds (294, 6, 84, 20);

        // filter
        {
            const int x = px[0], y = py;
            // top row: mode selector and the slope toggles (only the ones of the active mode are visible)
            modeBtn.setBounds (x + 4, y + 24, 56, 18);
            hpSlope.setBounds (x + 64, y + 24, 34, 18);  lpSlope.setBounds (x + 100, y + 24, 34, 18);
            bpSlope.setBounds (x + 64, y + 24, 70, 18);
            const int r1 = y + 48, r2 = y + 108;
            knobs[HpfFreq]->setBounds (x + 4, r1, 60, 56);   knobs[HpfRes]->setBounds (x + 68, r1, 60, 56);
            knobs[LpfFreq]->setBounds (x + 4, r2, 60, 56);   knobs[LpfRes]->setBounds (x + 68, r2, 60, 56);
            const int rb = y + 78;   // bandpass: one centred row
            knobs[BpFreq]->setBounds (x + 4, rb, 60, 56);    knobs[BpQ]->setBounds (x + 68, rb, 60, 56);
        }
        // EQ
        {
            const int x = px[1], y = py;
            lfShape.setBounds (x + 6, y + 24, 46, 20);   qLm.setBounds (x + 56, y + 24, 58, 20);
            qHm.setBounds (x + 118, y + 24, 58, 20);    hfShape.setBounds (x + 180, y + 24, 46, 20);
            const int gains[4] = { EqLowGain, EqLmGain, EqHmGain, EqHighGain };
            const int freqs[4] = { EqLowFreq, EqLmFreq, EqHmFreq, EqHighFreq };
            for (int i = 0; i < 4; ++i)
            {
                knobs[gains[i]]->setBounds (x + 4 + i * 57, y + 50, 56, 56);
                knobs[freqs[i]]->setBounds (x + 4 + i * 57, y + 110, 56, 56);
            }
        }
        // dynamics (the gain reduction meter is painted in the top row)
        {
            const int x = px[SecDyn], y = py;
            scHp.setBounds (x + 82, y + 24, 52, 20);
            knobs[CompThresh]->setBounds (x + 12, y + 50, 56, 56);  knobs[CompRatio]->setBounds (x + 72, y + 50, 56, 56);
            knobs[CompAttack]->setBounds (x + 12, y + 110, 56, 56); knobs[CompRelease]->setBounds (x + 72, y + 110, 56, 56);
        }
        // mix
        {
            const int x = px[SecMix], y = py;
            driveBox.setBounds (x + 6, y + 24, 72, 20);   loKeepBtn.setBounds (x + 82, y + 24, 52, 20);
            knobs[Drive]->setBounds (x + 12, y + 50, 56, 56);  knobs[Width]->setBounds (x + 72, y + 50, 56, 56);   // same knob size and rows as the EQ panel
            knobs[Pan]->setBounds   (x + 12, y + 110, 56, 56); knobs[MonoBass]->setBounds (x + 72, y + 110, 56, 56);
        }
        // sends
        {
            const int x = px[SecSends], y = py;
            advBtn.setBounds (x + 70, y + 3, 44, 14);
            // display order: Fader, Delay A, Delay B, Reverb A, Reverb B, Mod, Comp, Grit (fader index k: 0 Fader, 1 Rev, 2 Dly, 3 Mod, 4 Cmp, 5 Grit, 6 Rev B, 7 Dly B)
            static const int faderAt[8] = { 0, 2, 7, 1, 6, 3, 4, 5 };
            for (int j = 0; j < 8; ++j) faders[faderAt[j]]->setBounds (x + 4 + j * 33, y + 24, 33, 142);
        }
    }

    void paint (Graphics& g) override
    {
        using namespace rm;
        const int s = proc.selectedSlot;
        const auto accent = proc.meta[s].colour;

        g.setColour (col::surface); g.fillRoundedRectangle (getLocalBounds().toFloat().withHeight (30.f), 6.f);
        g.setColour (col::border);  g.drawRoundedRectangle (getLocalBounds().toFloat().withHeight (30.f).reduced (0.5f), 6.f, 1.f);
        g.setColour (accent); g.fillRoundedRectangle (10.f, 9.f, 12.f, 12.f, 3.f);
        g.setColour (col::text); g.setFont (mono (11.f, true));
        g.drawText ("Slot " + juce::String (s).paddedLeft ('0', 2), 26, 5, 58, 20, juce::Justification::centredLeft, false);
        g.setColour (col::dim); g.setFont (sans (9.f));
        g.drawText ("Focused strip inspector  -  click a slot card to edit it", getWidth() - 320, 5, 310, 20, juce::Justification::centredRight, false);

        static const char* titles[NumSections] = { "FILTER", "EQ", "DYNAMICS", "OUTPUT", "MIXER" };
        for (int i = 0; i < NumSections; ++i)
        {
            auto r = panelRect[i].toFloat();
            const bool byp = proc.project.slots[s].secBypass[i] || proc.project.slots[s].bypassed;
            g.setColour (col::surface); g.fillRoundedRectangle (r, 6.f);
            g.setColour (col::border);  g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
            g.setColour ((byp ? col::dim : accent));
            g.fillRoundedRectangle (r.getX() + 8.f, r.getY() + 7.f, 3.f, 8.f, 1.f);
            g.setColour (byp ? col::dim : col::text); g.setFont (sans (9.f, true));
            g.drawText (titles[i], (int) r.getX() + 16, (int) r.getY() + 3, (int) r.getWidth() - 80, 16, juce::Justification::centredLeft, false);
        }

        {   // gain reduction of the strip compressor, 0 .. -18 dB, growing from the right
            const auto r = panelRect[SecDyn].toFloat();
            const juce::Rectangle<float> box (r.getX() + 6.f, r.getY() + 24.f, 72.f, 20.f);
            g.setColour (col::surface2); g.fillRoundedRectangle (box, 3.f);
            g.setColour (col::border);   g.drawRoundedRectangle (box, 3.f, 1.f);
            g.setColour (col::dim); g.setFont (sans (8.5f, true));
            g.drawText ("GR", box.toNearestInt().withTrimmedLeft (5).withTrimmedBottom (4), juce::Justification::centredLeft, false);
            const float gr = proc.dynGrDb.load(), f = juce::jlimit (0.f, 1.f, -gr / 18.f);
            g.setColour (col::text); g.setFont (mono (9.f));
            g.drawText (juce::String (gr, 1), box.toNearestInt().withTrimmedRight (5).withTrimmedBottom (4), juce::Justification::centredRight, false);
            const juce::Rectangle<float> bar (box.getX() + 5.f, box.getBottom() - 5.f, box.getWidth() - 10.f, 3.f);   // under the read-out
            g.setColour (col::bg); g.fillRoundedRectangle (bar, 1.5f);
            g.setColour (accent);  g.fillRoundedRectangle (bar.withLeft (bar.getRight() - bar.getWidth() * f), 1.5f);
        }
    }

private:
    using enum_t = int;
    RackMorphProcessor& proc;
    std::unique_ptr<Knob> knobs[rm::NumSlotParams];
    FlatButton secBypass[rm::NumSections] = { FlatButton ("ON"), FlatButton ("ON"), FlatButton ("ON"), FlatButton ("ON"), FlatButton ("ON") };
    FlatButton lockBtn[rm::NumSections]   = { FlatButton ("LOCK"), FlatButton ("LOCK"), FlatButton ("LOCK"), FlatButton ("LOCK"), FlatButton ("LOCK") };
    FlatButton slotBypass, resetBtn, modeBtn, hpSlope, lpSlope, bpSlope, advBtn, loKeepBtn, lfShape, hfShape;
    juce::ComboBox driveBox;
    bool refreshing = false;
    QSelector qLm, qHm;
    HzSelector scHp;
    std::unique_ptr<Fader> faders[8];   // Direct + the seven send levels (with tap chips)
    juce::TextEditor nameEd;
    juce::Rectangle<int> panelRect[rm::NumSections];
    static constexpr int FilterMode = rm::FilterMode, HpfSlope = rm::HpfSlope, LpfSlope = rm::LpfSlope, BpFreq = rm::BpFreq, BpQ = rm::BpQ, BpSlope = rm::BpSlope;
    static constexpr int HpfFreq = rm::HpfFreq, LpfFreq = rm::LpfFreq, HpfRes = rm::HpfRes, LpfRes = rm::LpfRes;
    static constexpr int EqLmQ = rm::EqLmQ, EqHmQ = rm::EqHmQ, EqLowBell = rm::EqLowBell, EqHighBell = rm::EqHighBell;
    static constexpr int EqLowGain = rm::EqLowGain, EqLmGain = rm::EqLmGain, EqHmGain = rm::EqHmGain, EqHighGain = rm::EqHighGain;
    static constexpr int EqLowFreq = rm::EqLowFreq, EqLmFreq = rm::EqLmFreq, EqHmFreq = rm::EqHmFreq, EqHighFreq = rm::EqHighFreq;
    static constexpr int Drive = rm::Drive, Width = rm::Width, Pan = rm::Pan, MonoBass = rm::MonoBass;
    static constexpr int CompThresh = rm::CompThresh, CompRatio = rm::CompRatio, CompAttack = rm::CompAttack, CompRelease = rm::CompRelease;
    static constexpr int SendSat = rm::SendSat, TapReverb = rm::TapReverb;
    static constexpr int SecSends = rm::SecSends;
};

// =================================================================== FxBusEditor ==
// Modal editor for the global FX bus settings: pick a bus, edit its parameters.
// Everything is driven by the `buses` table below - adding a bus or parameter is one entry.
class FxBusEditor : public juce::Component
{
public:
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct ParamDef
    {
        juce::String id, label;
        std::function<juce::String (double)> fmt;   // knob read-out
        juce::StringArray choices;                  // non-empty -> drop-down instead of a knob
        bool bipolar = false;
        bool toggle = false;      // on/off button instead of a knob
        bool sameSlot = false;    // knob that shares the slot of the previous knob (only one of the two is shown, see showIf)
        juce::String showIf;      // host parameter id; "!id" = shown while off. Empty = always shown
        int width = 150;          // drop-down width
    };
    struct BusDef { juce::String name, blurb; Colour accent; std::vector<ParamDef> params; bool grMeter = false; };

    explicit FxBusEditor (RackMorphProcessor& p) : proc (p), closeBtn ("CLOSE")
    {
        auto pct = [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; };
        auto hz  = [] (double v) { return fmtHz (v) + "Hz"; };
        auto cutFmt = [] (double v) { return v <= 21.0 ? juce::String ("Off") : fmtHz (v) + "Hz"; };
        auto reverbDef = [&] (const juce::String& s, const juce::String& name, Colour accent)
        {
            return BusDef { name, "Algorithmic reverb (8 combs, 4 allpasses per side): Room, Hall or Plate with real decay time, pre-delay, size, damping and a low cut on the input.", accent,
              { { "FXReverbMode" + s, "Mode", nullptr, { "Room", "Hall", "Plate" }, false, false, false, "", 110 },
                { "FXReverbDecay" + s, "Decay", [] (double v) { return v < 10.0 ? juce::String (v, 2) + "s" : juce::String (v, 1) + "s"; } },
                { "FXReverbPre" + s, "Pre-delay", [] (double v) { return juce::String (juce::roundToInt (v)) + "ms"; } },
                { "FXReverbSize" + s, "Size", pct }, { "FXReverbDamp" + s, "Damping", pct },
                { "FXReverbLoCut" + s, "Low Cut", cutFmt } } };
        };
        auto delayDef = [&] (const juce::String& s, const juce::String& name, Colour accent)
        {
            return BusDef { name, "Digital, tape or BBD echoes: synced or free time, tone cuts in the loop, spread from mono to ping-pong, wow / flutter.", accent,
              { { "FXDelayVoice" + s, "Voicing", nullptr, { "Digital", "Tape", "BBD" }, false, false, false, "", 110 },
                { "FXDelaySync" + s, "Sync", nullptr, {}, false, true },
                { "FXDelayTime" + s, "Time", [] (double v) { return v < 1000.0 ? juce::String (juce::roundToInt (v)) + "ms" : juce::String (v / 1000.0, 2) + "s"; }, {}, false, false, false, "!FXDelaySync" + s },
                { "FXDelayDiv" + s, "Division", [] (double v) { return juce::String (rm::delayDivName (juce::roundToInt (v))); }, {}, false, false, true, "FXDelaySync" + s },
                { "FXDelayFB" + s, "Feedback", pct },
                { "FXDelayLoCut" + s, "Low Cut", cutFmt },
                { "FXDelayHiCut" + s, "High Cut", [] (double v) { return v >= 19900.0 ? juce::String ("Off") : fmtHz (v) + "Hz"; } },
                { "FXDelaySpread" + s, "Spread", [] (double v) { return v < 3.0 ? juce::String ("Mono") : v > 97.0 ? juce::String ("Ping-pong") : juce::String (juce::roundToInt (v)) + "%"; } },
                { "FXDelayMod" + s, "Mod", pct } } };
        };        buses = {
            reverbDef ("", "Reverb A", Colour (0xff06b6d4)),
            delayDef ("", "Delay A", Colour (0xfff59e0b)),
            { "Modulation", "Chorus, flanger, phaser, vibrato, tremolo or auto-pan from one LFO, free or tempo-synced. The second knob follows the mode.", Colour (0xffec4899),
              { { "FXModMode", "Mode", nullptr, { "Chorus", "Flanger", "Phaser", "Vibrato", "Tremolo", "Auto-Pan" }, false, false, false, "", 110 },
                { "FXModSync", "Sync", nullptr, {}, false, true },
                { "FXModRate", "Rate", [] (double v) { return juce::String (v, 2) + "Hz"; }, {}, false, false, false, "!FXModSync" },
                { "FXModDiv", "Rate", [] (double v) { return juce::String (rm::delayDivName (juce::roundToInt (v))); }, {}, false, false, true, "FXModSync" },
                { "FXModDepth", "Depth", pct },
                { "FXModAmount", "Width", pct, {}, false, false, false, "FXModMode==0|3" },
                { "FXModAmount", "Feedback", pct, {}, false, false, true, "FXModMode==1" },
                { "FXModAmount", "Resonance", pct, {}, false, false, true, "FXModMode==2" },
                { "FXModAmount", "Shape", [] (double v) { return v < 5.0 ? juce::String ("Sine") : v > 95.0 ? juce::String ("Square") : juce::String (juce::roundToInt (v)) + "%"; }, {}, false, false, true, "FXModMode==4|5" },
                { "FXModTone", "Tone", [] (double v) { return v < -0.5 ? "Dark " + juce::String (juce::roundToInt (-v)) + "%" : v > 0.5 ? "Bright " + juce::String (juce::roundToInt (v)) + "%" : juce::String ("Flat"); }, {}, true } } },
            { "Crush Comp", "Stereo-linked parallel compressor (3 ms attack, 6 dB knee) with hardware-style drive and make-up.", Colour (0xfff97316),
              { { "FXCompThresh", "Threshold", [] (double v) { return juce::String (v, 1) + "dB"; } },
                { "FXCompRatio", "Ratio", [] (double v) { return juce::String (v, 1) + ":1"; } },
                { "FXCompRel", "Release", [] (double v) { return juce::String (juce::roundToInt (v)) + "ms"; } },
                { "FXCompDrive", "Drive", pct },
                { "FXCompOutput", "Output", [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + "dB"; } } }, true },
            { "Grit Bus", "Parallel saturation: pick a flavour, drive it, choose which part of the spectrum it works on, tilt the result.", Colour (0xff8b5cf6),
              { { "FXSatFlavor", "Flavor", nullptr, { "Console", "Tape", "Tube", "Diode" } },
                { "FXSatDrive", "Drive", pct },
                { "FXSatFocus", "Focus", [] (double v) { return v < -0.5 ? "Lows " + juce::String (juce::roundToInt (-v)) + "%" : v > 0.5 ? "Highs " + juce::String (juce::roundToInt (v)) + "%" : juce::String ("Full"); }, {}, true },
                { "FXSatTilt", "Tone", [] (double v) { return v < -0.5 ? "Dark " + juce::String (juce::roundToInt (-v)) + "%" : v > 0.5 ? "Bright " + juce::String (juce::roundToInt (v)) + "%" : juce::String ("Flat"); }, {}, true } } },
            reverbDef ("B", "Reverb B", Colour (0xff22d3ee)),
            delayDef ("B", "Delay B", Colour (0xfffbbf24)),
        };

        for (int b = 0; b < (int) buses.size(); ++b)
        {
            auto tab = std::make_unique<FlatButton> (buses[(size_t) b].name);
            tab->makeToggle(); tab->fontSize = 11.f;
            tab->fillOn = buses[(size_t) b].accent.withAlpha (0.22f); tab->textColOn = buses[(size_t) b].accent;
            tab->textColOff = col::text;
            tab->onClick = [this, b] { select (b); };
            addAndMakeVisible (*tab);
            tabs.push_back (std::move (tab));

            for (auto& pd : buses[(size_t) b].params)
            {
                Item it; it.bus = b; it.label = pd.label; it.sameSlot = pd.sameSlot; it.showIf = pd.showIf; it.width = pd.width;
                if (pd.toggle)
                {
                    it.btn = std::make_unique<FlatButton> (pd.label.toUpperCase());
                    it.btn->makeToggle(); it.btn->fontSize = 9.f;
                    it.btn->fillOn = buses[(size_t) b].accent.withAlpha (0.25f); it.btn->textColOn = buses[(size_t) b].accent;
                    it.batt = std::make_unique<BtnAtt> (proc.apvts, pd.id, *it.btn);
                    addChildComponent (*it.btn);
                }
                else if (pd.choices.isEmpty())
                {
                    it.knob = std::make_unique<Knob> (pd.label);
                    it.knob->attach (proc.apvts, pd.id, pd.bipolar);
                    it.knob->format = pd.fmt;
                    it.knob->setAccent (buses[(size_t) b].accent);
                    addChildComponent (*it.knob);
                }
                else
                {
                    it.combo = std::make_unique<juce::ComboBox>();
                    it.combo->addItemList (pd.choices, 1);
                    it.att = std::make_unique<CA> (proc.apvts, pd.id, *it.combo);
                    addChildComponent (*it.combo);
                }
                items.push_back (std::move (it));
            }
        }
        // per bus: mute / solo (global) and the send level of the slot being edited, so a bus can be auditioned from here
        static const char* busIds[7] = { "Rev", "Dly", "Mod", "Cmp", "Grit", "RevB", "DlyB" };
        for (int b = 0; b < 7; ++b)
        {
            sendFaders[b] = std::make_unique<Fader> ("Send", false);
            sendFaders[b]->setupSlotParam (rm::sendParam (b));
            sendFaders[b]->setAccent (buses[(size_t) b].accent);
            sendFaders[b]->attachSoloMute (proc.apvts, juce::String ("Solo") + busIds[b], juce::String ("Mute") + busIds[b]);
            sendFaders[b]->onChange = [this, b] (float v) { proc.setSlotParam (proc.selectedSlot, rm::sendParam (b), v); };
            addChildComponent (*sendFaders[b]);
        }
        addAndMakeVisible (closeBtn);
        closeBtn.onClick = [this] { setVisible (false); };
        select (0);
    }

    void select (int b)
    {
        selected = juce::jlimit (0, (int) buses.size() - 1, b);
        for (size_t i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState ((int) i == selected, juce::dontSendNotification);
        layoutItems();
        repaint();
    }

    void tick()
    {
        if (! isVisible()) return;
        layoutItems();   // controls can depend on other parameters (e.g. Time / Division on Sync)
        auto& sf = *sendFaders[(size_t) selected];
        if (! sf.slider.isMouseButtonDown()) sf.setValue (proc.project.slots[proc.selectedSlot].v[rm::sendParam (selected)]);
        if (buses[(size_t) selected].grMeter) repaint (panel);
        else repaint (sendCaption);
    }

    void resized() override
    {
        panel = { (getWidth() - 740) / 2, 70, 740, 290 };
        closeBtn.setBounds (panel.getRight() - 72, panel.getY() + 10, 60, 20);
        for (size_t i = 0; i < tabs.size(); ++i)
            {
            static const int busAt[7] = { 1, 6, 0, 5, 2, 3, 4 };   // tab order: Delay A, Delay B, Reverb A, Reverb B, Modulation, Comp, Grit
            int pos = 0; for (int j = 0; j < 7; ++j) if (busAt[j] == (int) i) pos = j;
            tabs[i]->setBounds (panel.getX() + 14, panel.getY() + 46 + pos * 32, 150, 28);
        }
        layoutItems();
    }

    void paint (Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.62f));
        g.setColour (col::surface); g.fillRoundedRectangle (panel.toFloat(), 8.f);
        g.setColour (col::border.brighter (0.2f)); g.drawRoundedRectangle (panel.toFloat().reduced (0.5f), 8.f, 1.f);
        g.setColour (col::text); g.setFont (sans (12.f, true));
        g.drawText ("FX BUS EDITOR", panel.getX() + 14, panel.getY() + 10, 300, 20, juce::Justification::centredLeft, false);
        g.setColour (col::border); g.drawVerticalLine (panel.getX() + 178, (float) panel.getY() + 44, (float) panel.getBottom() - 14);

        const auto& bus = buses[(size_t) selected];
        const int cx = panel.getX() + 200, cy = panel.getY() + 44;
        g.setColour (bus.accent); g.setFont (sans (18.f, true));
        g.drawText (bus.name, cx, cy, 400, 26, juce::Justification::centredLeft, false);
        g.setColour (col::dim); g.setFont (sans (10.f));
        g.drawText (bus.blurb, cx, cy + 26, panel.getRight() - cx - 16, 16, juce::Justification::centredLeft, false);

        {   // which slot the send fader belongs to
            const int s = proc.selectedSlot;
            g.setColour (proc.meta[s].colour); g.setFont (sans (8.5f, true));
            g.drawText (proc.meta[s].name.toUpperCase(), sendCaption, juce::Justification::centred, true);
        }
        g.setFont (sans (8.5f, true));
        for (auto& it : items)
            if (it.bus == selected && it.combo)
                g.drawText (it.label.toUpperCase(), it.combo->getX() - 76, it.combo->getY(), 70, it.combo->getHeight(),
                            juce::Justification::centredRight, false);

        if (bus.grMeter)
        {
            const float gr = proc.grDb.load(), f = juce::jlimit (0.f, 1.f, -gr / 24.f);
            const juce::Rectangle<float> bar ((float) cx, (float) cy + 214.f, 330.f, 14.f);
            g.setColour (col::dim); g.setFont (sans (8.5f, true));
            g.drawText ("GAIN REDUCTION", cx, cy + 198, 200, 12, juce::Justification::centredLeft, false);
            g.setColour (col::bg); g.fillRoundedRectangle (bar, 3.f);
            g.setColour (col::amber); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * f), 3.f);
            g.setColour (col::text); g.setFont (mono (13.f, true));
            g.drawText (juce::String (gr, 1) + " dB", (int) bar.getRight() + 10, (int) bar.getY() - 3, 90, 20, juce::Justification::centredLeft, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { if (! panel.contains (e.getPosition())) setVisible (false); }

private:
    using BtnAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    struct Item
    {
        int bus = 0; juce::String label; bool sameSlot = false; juce::String showIf; int width = 150;
        std::unique_ptr<Knob> knob; std::unique_ptr<juce::ComboBox> combo; std::unique_ptr<CA> att;
        std::unique_ptr<FlatButton> btn; std::unique_ptr<BtnAtt> batt;
    };

    bool condition (const juce::String& s) const
    {
        if (s.isEmpty()) return true;
        if (s.contains ("=="))
        {
            const auto id = s.upToFirstOccurrenceOf ("==", false, false);
            const int v = juce::roundToInt (proc.apvts.getRawParameterValue (id)->load());
            for (auto& n : juce::StringArray::fromTokens (s.fromFirstOccurrenceOf ("==", false, false), "|", {}))
                if (n.getIntValue() == v) return true;
            return false;
        }
        const bool neg = s.startsWithChar ('!');
        const bool on = proc.apvts.getRawParameterValue (neg ? s.substring (1) : s)->load() > 0.5f;
        return neg ? ! on : on;
    }

    void layoutItems()
    {
        const int cx = panel.getX() + 200, cy = panel.getY() + 44;
        const int faderX = panel.getRight() - 62;                     // send fader + mute / solo on the right edge
        const int knobAreaRight = faderX - 8;
        int nk = 0;
        for (auto& it : items) if (it.bus == selected && it.knob && ! it.sameSlot) ++nk;
        const int step = nk > 1 ? juce::jmin (112, (knobAreaRight - cx - 100) / (nk - 1)) : 112;   // many knobs: pull them closer
        const int kw = juce::jmin (100, step - 4);
        int slot = -1, comboX = cx;
        for (auto& it : items)
        {
            const bool on = it.bus == selected && condition (it.showIf);
            if (it.knob)
            {
                if (it.bus == selected && ! it.sameSlot) ++slot;
                it.knob->setVisible (on);
                if (it.bus == selected) it.knob->setBounds (cx + juce::jmax (0, slot) * step, cy + 84, kw, 112);
            }
            if (it.combo)
            {
                it.combo->setVisible (on);
                if (it.bus == selected) { it.combo->setBounds (comboX + 76, cy + 50, it.width, 24); comboX += 76 + it.width + 18; }
            }
            if (it.btn)
            {
                it.btn->setVisible (on);
                if (it.bus == selected) { it.btn->setBounds (comboX, cy + 50, 64, 24); comboX += 64 + 18; }
            }
        }
        for (int b = 0; b < 7; ++b)
        {
            sendFaders[b]->setVisible (b == selected);
            if (b == selected) sendFaders[b]->setBounds (faderX, cy, 50, 230);
        }
        sendCaption = { faderX - 6, cy + 232, 62, 12 };
    }
    RackMorphProcessor& proc;
    std::vector<BusDef> buses;
    std::vector<std::unique_ptr<FlatButton>> tabs;
    std::vector<Item> items;
    FlatButton closeBtn;
    std::unique_ptr<Fader> sendFaders[7];
    juce::Rectangle<int> sendCaption;
    int selected = 0;
    juce::Rectangle<int> panel { 30, 70, 740, 290 };
};} // namespace ui
