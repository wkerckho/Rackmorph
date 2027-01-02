// Headless sanity checks for the RackMorph DSP / state code (no audio device, no UI).
#include "../Source/PluginEditor.h"
#include <chrono>
#include <cstdio>

namespace
{
struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setPpqPosition (ppq); i.setBpm (bpm); i.setIsPlaying (playing);
        i.setTimeSignature (TimeSignature { 4, 4 });
        return i;
    }
};

int failures = 0;
void check (bool ok, const char* what, double v = 0.0)
{
    std::printf ("[%s] %s (%.4f)\n", ok ? "PASS" : "FAIL", what, v);
    if (! ok) ++failures;
}

constexpr double kSr = 48000.0;
constexpr int kBlock = 480;

// Runs `blocks` blocks of a 1 kHz sine through the processor, returns RMS of the second half (L) and tracks finiteness.
struct RunResult { double rmsIn = 0, rmsOut = 0, peak = 0; bool finite = true; };

// Fader all the way down and every send tapped before it: only the FX returns are heard.
void wetOnly (RackMorphProcessor& p)
{
    p.setSlotParam (1, rm::Level, rm::kFaderOffDb);
    for (int bus = 0; bus < rm::kNumFxBuses; ++bus) p.setSlotParam (1, rm::tapParam (bus), 3.f);
}

RunResult run (RackMorphProcessor& p, int blocks, double amp = 0.3, FakeHead* head = nullptr, double ppqPerBlock = 0.0, double freq = 1000.0)
{
    RunResult r; double sIn = 0, sOut = 0; long cnt = 0; double ph = 0;
    juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi;
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < kBlock; ++i)
        {
            const float s = (float) (amp * std::sin (ph)); ph += 2.0 * juce::MathConstants<double>::pi * freq / kSr;
            buf.setSample (0, i, s); buf.setSample (1, i, s);
        }
        if (head) head->ppq += ppqPerBlock;
        p.processBlock (buf, midi);
        for (int i = 0; i < kBlock; ++i)
        {
            const float o = buf.getSample (0, i);
            if (! std::isfinite (o)) r.finite = false;
            if (b >= blocks / 2) { sOut += (double) o * o; sIn += amp * amp * 0.5; ++cnt; }
            r.peak = juce::jmax (r.peak, (double) std::abs (o));
        }
    }
    r.rmsIn = std::sqrt (sIn / (double) cnt); r.rmsOut = std::sqrt (sOut / (double) cnt);
    return r;
}
}

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    juce::ScopedJuceInitialiser_GUI init;
    juce::SystemStats::setApplicationCrashHandler ([] (void*) { std::printf ("CRASH\n%s\n", juce::SystemStats::getStackBacktrace().toRawUTF8()); std::_Exit (3); });

    // ---- 1. neutral strip is transparent -------------------------------------------------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        auto r = run (p, 60);
        check (r.finite, "neutral: output finite");
        check (std::abs (r.rmsOut / r.rmsIn - 1.0) < 0.03, "neutral: unity gain at 1 kHz", r.rmsOut / r.rmsIn);
        check (p.getLatencySamples() >= 0, "latency reported", p.getLatencySamples());
    }
    // ---- 2. every drive type, with and without Low Keep, stays finite and bounded ---------------------------
    for (int type = 0; type < 3; ++type)
        for (int lk = 0; lk < 2; ++lk)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setSlotParam (1, rm::Drive, 70.f); p.setSlotParam (1, rm::DriveType, (float) type); p.setSlotParam (1, rm::DriveLoKeep, (float) lk);
            p.setSlotParam (1, rm::SendComp, 40.f); p.setSlotParam (1, rm::SendSat, 40.f);
            auto r = run (p, 60);
            juce::String msg = "drive type " + juce::String (type) + (lk ? " + low keep" : "") + ": finite, bounded, audible";
            check (r.finite && r.peak <= 1.5 && r.rmsOut > 0.05, msg.toRawUTF8(), r.rmsOut);
        }
    {
        // the three characters must really sound different (waveform crest factor differs), and tape < console in highs
        double crest[3];
        for (int type = 0; type < 3; ++type)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setSlotParam (1, rm::Drive, 35.f); p.setSlotParam (1, rm::DriveType, (float) type);
            auto r = run (p, 60);
            crest[type] = r.peak / r.rmsOut;
        }
        std::printf ("      crest console %.3f  tape %.3f  tube %.3f\n", crest[0], crest[1], crest[2]);
        check (std::abs (crest[0] - crest[1]) > 0.01 && std::abs (crest[0] - crest[2]) > 0.01 && std::abs (crest[1] - crest[2]) > 0.01,
               "drive types: three distinct waveforms", std::abs (crest[0] - crest[2]));
    }
    {
        // Low Keep: transparent for linear signals, and a 60 Hz tone distorts less with it on
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setSlotParam (1, rm::DriveLoKeep, 1.f);
        auto r = run (p, 80, 0.3, nullptr, 0.0, 60.0);
        check (r.finite && std::abs (r.rmsOut / r.rmsIn - 1.0) < 0.03, "low keep, drive off: unity at 60 Hz", r.rmsOut / r.rmsIn);
        double crest[2];
        for (int lk = 0; lk < 2; ++lk)
        {
            RackMorphProcessor q; q.prepareToPlay (kSr, kBlock);
            q.setSlotParam (1, rm::Drive, 20.f); q.setSlotParam (1, rm::DriveLoKeep, (float) lk);
            auto rr = run (q, 160, 0.3, nullptr, 0.0, 60.0);
            crest[lk] = rr.peak / rr.rmsOut;
        }
        std::printf ("      60 Hz crest: low keep off %.3f, on %.3f (sine = 1.414)\n", crest[0], crest[1]);
        check (crest[1] > crest[0] + 0.03, "low keep: 60 Hz tone stays cleaner (less clipped)", crest[1] - crest[0]);
    }
    {
        // timeline reset clears nodes + markers but keeps slot settings
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setSlotParam (2, rm::Drive, 33.f); p.addNode (0.0, 1); p.addNode (8.0, 2); p.addMarker (4.0, "A");
        p.clearTimeline();
        check (p.nodes.empty() && p.markers.empty() && p.project.numNodes == 0, "timeline reset: nodes and markers cleared");
        check (std::abs (p.project.slots[2].v[rm::Drive] - 33.f) < 1e-4f, "timeline reset: slot settings kept");
    }    // ---- 2b. drive types are level-matched (tape is the reference) at a typical -10 dBFS level ----------------
    for (int d : { 25, 50, 75, 100 })
    {
        double dB[3];
        for (int type = 0; type < 3; ++type)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setParamValue ("AutoGain", 0.f);   // the shapers themselves are compared
            p.setSlotParam (1, rm::Drive, (float) d); p.setSlotParam (1, rm::DriveType, (float) type);
            auto r = run (p, 80, 0.3);
            dB[type] = 20.0 * std::log10 (r.rmsOut / r.rmsIn);
        }
        juce::String msg = "drive " + juce::String (d) + "%: console / tube within 0.5 dB of tape (" + juce::String (dB[0] - dB[1], 2) + " / " + juce::String (dB[2] - dB[1], 2) + ")";
        check (std::abs (dB[0] - dB[1]) < 0.5 && std::abs (dB[2] - dB[1]) < 0.5, msg.toRawUTF8(), dB[1]);
    }    // ---- 3. drive adds level-dependent distortion but auto-gain keeps loudness sane ------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setSlotParam (1, rm::Drive, 100.f);
        auto r = run (p, 60);
        check (r.finite && r.rmsOut / r.rmsIn > 0.3 && r.rmsOut / r.rmsIn < 3.0, "drive 100%: loudness within 0.3x..3x", r.rmsOut / r.rmsIn);
    }
    // ---- 3b. high drive really clips: a 0.3 sine becomes nearly square; all oversampling modes work ------------
    for (int mode = 0; mode < 3; ++mode)
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setParamValue ("Oversampling", (float) mode);
        p.setSlotParam (1, rm::Drive, 100.f);
        auto r = run (p, 60);
        const double crest = r.peak / r.rmsOut;   // sine = 1.414, square = 1.0
        juce::String msg = "drive 100%, OS mode " + juce::String (mode) + ": heavily clipped (crest factor < 1.3)";
        check (r.finite && crest < 1.3, msg.toRawUTF8(), crest);
    }
    // ---- 3c. bandpass slot: finite, attenuates far-off frequencies relative to the centre ----------------------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setSlotParam (1, rm::FilterMode, 1.f); p.setSlotParam (1, rm::BpFreq, 4000.f); p.setSlotParam (1, rm::BpQ, 2.f);
        auto r = run (p, 60);   // 1 kHz sine, centre 4 kHz -> clearly attenuated
        check (r.finite && r.rmsOut / r.rmsIn < 0.5, "bandpass @4 kHz attenuates a 1 kHz tone", r.rmsOut / r.rmsIn);
    }
    // ---- 3d. per-slot Direct level and per-bus send taps ------------------------------------------------------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        wetOnly (p);                       // nothing but sends -> silence when no send is open
        auto r = run (p, 60);
        check (r.finite && r.rmsOut < 1e-4, "fader off, no sends: silent", r.rmsOut);
        p.setSlotParam (1, rm::SendDelay, 100.f);                  // delay return only
        r = run (p, 200);
        check (r.finite && r.rmsOut > 0.01 && r.rmsOut < r.rmsIn * 2.0, "fader off + delay send: only the echo is heard", r.rmsOut);
    }
    {
        // a send tapped at the input must not hear the drive; tapped post-output it does
        double level[2] = { 0, 0 };
        for (int tap = 0; tap < 2; ++tap)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setSlotParam (1, rm::Drive, 100.f); wetOnly (p); p.setSlotParam (1, rm::SendSat, 100.f);
            p.setSlotParam (1, rm::TapSat, tap == 0 ? 0.f : 3.f);   // input or pre-fader
            auto r = run (p, 120);
            check (r.finite, "tap test finite");
            level[tap] = r.rmsOut;
        }
        check (std::abs (level[0] - level[1]) > 0.05 * level[1], "send tap: input tap and pre-fader tap give different signals", level[0] / level[1]);
    }
    {
        // tap values survive a state round-trip
        RackMorphProcessor a; a.prepareToPlay (kSr, kBlock);
        a.setSlotParam (2, rm::TapDelay, 1.f); a.setSlotParam (2, rm::Level, -9.f);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        RackMorphProcessor b; b.prepareToPlay (kSr, kBlock); b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (b.project.slots[2].v[rm::TapDelay] == 1.f && std::abs (b.project.slots[2].v[rm::Level] + 9.f) < 1e-4f, "state: fader + tap");
    }    // ---- 3e. mixer mute / solo ---------------------------------------------------------------------------------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setParamValue ("MuteOut", 1.f);
        auto r = run (p, 60);
        check (r.finite && r.rmsOut < 1e-4, "mute OUT: direct signal silent", r.rmsOut);
    }
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setSlotParam (1, rm::SendDelay, 100.f);
        p.setParamValue ("SoloOut", 1.f);               // solo OUT: the delay return is gated off, direct stays
        auto r = run (p, 200);
        check (r.finite && std::abs (r.rmsOut / r.rmsIn - 1.0) < 0.05, "solo OUT: only the direct signal remains", r.rmsOut / r.rmsIn);
    }
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        p.setSlotParam (1, rm::SendDelay, 100.f);
        p.setParamValue ("SoloDly", 1.f);               // solo DLY: direct muted, echo audible
        auto r = run (p, 200);
        check (r.finite && r.rmsOut > 0.01 && r.rmsOut < r.rmsIn * 2.0, "solo DLY: only the delay return is heard", r.rmsOut);
        p.setParamValue ("MuteDly", 1.f);               // soloed AND muted -> silence
        r = run (p, 100);
        check (r.finite && r.rmsOut < 1e-3, "solo + mute on the same bus: silent", r.rmsOut);
    }    // ---- 3f. crush comp bus: Output is make-up gain, Drive adds harmonics at a matched level --------------------
    {
        auto compBus = [&] (double drive, double outDb, double amp)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            wetOnly (p); p.setSlotParam (1, rm::SendComp, 100.f);
            p.setParamValue ("FXCompThresh", 0.f);          // above the signal: no gain reduction, isolates drive / output
            p.setParamValue ("FXCompDrive", (float) drive); p.setParamValue ("FXCompOutput", (float) outDb);
            return run (p, 80, amp);
        };
        auto base = compBus (0, 0, 0.1);
        auto boosted = compBus (0, 6, 0.1);
        check (base.finite && boosted.finite && std::abs (20.0 * std::log10 (boosted.rmsOut / base.rmsOut) - 6.0) < 0.3,
               "comp output +6 dB: +6 dB at the return", 20.0 * std::log10 (boosted.rmsOut / base.rmsOut));
        auto driven = compBus (100, 0, 0.1);
        check (driven.finite && std::abs (20.0 * std::log10 (driven.rmsOut / base.rmsOut)) < 2.0,
               "comp drive 100%: level matched near -20 dBFS (within 2 dB)", 20.0 * std::log10 (driven.rmsOut / base.rmsOut));
        auto hot0 = compBus (0, 0, 0.5), hot100 = compBus (100, 0, 0.5);
        check (hot100.finite && hot100.peak / hot100.rmsOut < hot0.peak / hot0.rmsOut - 0.05,
               "comp drive 100%: loud peaks are rounded off (lower crest factor)", hot0.peak / hot0.rmsOut - hot100.peak / hot100.rmsOut);
    }    // ---- 3g. Grit bus saturator: level match, flavours, focus, tone ---------------------------------------------
    {
        auto grit = [&] (int flavor, double drive, double focus, double tilt, double amp, double freq, int blocks = 80)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            wetOnly (p); p.setSlotParam (1, rm::SendSat, 100.f);
            p.setParamValue ("FXSatFlavor", (float) flavor); p.setParamValue ("FXSatDrive", (float) drive);
            p.setParamValue ("FXSatFocus", (float) focus);   p.setParamValue ("FXSatTilt", (float) tilt);
            return run (p, blocks, amp, nullptr, 0.0, freq);
        };
        // 1. level match: at the -12 dBFS reference the return stays at the same level (0.6 = the bus return gain) for every flavour / drive
        double worst = 0.0; const char* names[4] = { "console", "tape", "tube", "diode" };
        for (int f = 0; f < 4; ++f)
            for (double d : { 0.0, 25.0, 50.0, 75.0, 100.0 })
            {
                auto r = grit (f, d, 0, 0, 0.25, 1000.0);
                const double dev = 20.0 * std::log10 (r.rmsOut / (0.6 * r.rmsIn));
                worst = std::max (worst, std::abs (dev));
                if (! r.finite || std::abs (dev) > 1.5) std::printf ("      %s drive %.0f: %+.2f dB\n", names[f], d, dev);
            }
        check (worst < 1.5, "grit: all flavours / drives within 1.5 dB of the reference level", worst);
        // 2. flavours differ in harmonic character: tube / diode are asymmetric (strong 2nd harmonic), console / tape are not
        double h2[4], h3[4];
        for (int f = 0; f < 4; ++f)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            wetOnly (p); p.setSlotParam (1, rm::SendSat, 100.f);
            p.setParamValue ("FXSatFlavor", (float) f); p.setParamValue ("FXSatDrive", 40.f);
            juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi;
            std::vector<double> cap; double ph = 0;
            for (int bl = 0; bl < 60; ++bl)
            {
                for (int i = 0; i < kBlock; ++i) { const float s = (float) (0.25 * std::sin (ph)); ph += 2.0 * juce::MathConstants<double>::pi * 1000.0 / kSr; buf.setSample (0, i, s); buf.setSample (1, i, s); }
                p.processBlock (buf, midi);
                if (bl >= 20) for (int i = 0; i < kBlock; ++i) cap.push_back (buf.getSample (0, i));
            }
            auto mag = [&] (double hz)
            {
                double re = 0, im = 0;
                for (size_t i = 0; i < cap.size(); ++i) { const double w = 2.0 * juce::MathConstants<double>::pi * hz * (double) i / kSr; re += cap[i] * std::cos (w); im += cap[i] * std::sin (w); }
                return std::sqrt (re * re + im * im);
            };
            const double f1 = mag (1000.0);
            h2[f] = mag (2000.0) / f1; h3[f] = mag (3000.0) / f1;
        }
        std::printf ("      H2/H3 vs fundamental: console %.3f/%.3f  tape %.3f/%.3f  tube %.3f/%.3f  diode %.3f/%.3f\n",
                     h2[0], h3[0], h2[1], h3[1], h2[2], h3[2], h2[3], h3[3]);
        check (h2[2] > 3.0 * h2[0] && h2[2] > 3.0 * h2[1] && h2[3] > 3.0 * h2[0] && h2[3] > 3.0 * h2[1],
               "grit: tube and diode are asymmetric (2nd harmonic), console and tape are not", h2[2] / std::max (h2[0], 1e-9));
        check (std::abs (h3[0] - h3[1]) > 0.01 * std::max (h3[0], h3[1]) && std::abs (h3[0] - h3[3]) > 0.01 * std::max (h3[0], h3[3]),
               "grit: odd-harmonic content differs between flavours", h3[0] - h3[1]);        // 3. focus: lows only keeps 100 Hz and removes 5 kHz; highs only the opposite
        const double lo_lows = grit (0, 30, -100, 0, 0.25, 100.0).rmsOut, lo_highs = grit (0, 30, 100, 0, 0.25, 100.0).rmsOut;
        const double hi_lows = grit (0, 30, -100, 0, 0.25, 5000.0).rmsOut, hi_highs = grit (0, 30, 100, 0, 0.25, 5000.0).rmsOut;
        check (lo_lows > 4.0 * lo_highs, "grit focus: lows setting drives the lows (100 Hz), highs setting does not", lo_lows / std::max (lo_highs, 1e-9));
        check (hi_highs > 4.0 * hi_lows, "grit focus: highs setting drives the highs (5 kHz), lows setting does not", hi_highs / std::max (hi_lows, 1e-9));
        // 4. tone tilts the spectrum: bright = more highs / fewer lows than dark
        const double hiB = grit (0, 0, 0, 100, 0.25, 6000.0).rmsOut, hiD = grit (0, 0, 0, -100, 0.25, 6000.0).rmsOut;
        const double loB = grit (0, 0, 0, 100, 0.25, 120.0).rmsOut, loD = grit (0, 0, 0, -100, 0.25, 120.0).rmsOut;
        check (hiB > 1.8 * hiD && loD > 1.8 * loB, "grit tone: bright tilts up the highs and down the lows (and vice versa)", hiB / hiD);
        // 5. switching flavour while running stays finite and bounded
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            wetOnly (p); p.setSlotParam (1, rm::SendSat, 100.f); p.setParamValue ("FXSatDrive", 90.f);
            bool ok = true; double pk = 0;
            for (int f = 0; f < 8; ++f)
            {
                p.setParamValue ("FXSatFlavor", (float) (f % 4));
                auto r = run (p, 6, 0.4); ok = ok && r.finite; pk = std::max (pk, r.peak);
            }
            check (ok && pk <= 1.0, "grit: flavour switching is finite and bounded", pk);
        }
    }    // ---- 3h. Delay bus -----------------------------------------------------------------------------------
    {
        struct Cap { std::vector<float> l, r; };
        // Runs the processor with `src(sampleIndex)` as input and returns both output channels. Delay only: Direct 0, Delay send 100%.
        auto delayRun = [&] (std::function<void (RackMorphProcessor&)> setup, std::function<float (long)> src, int blocks)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setParamValue ("Oversampling", 0.f);                   // no oversampling latency: echoes land exactly where expected
            wetOnly (p); p.setSlotParam (1, rm::SendDelay, 100.f);
            p.setParamValue ("FXDelayLoCut", 20.f); p.setParamValue ("FXDelayHiCut", 20000.f);
            setup (p);
            Cap c; juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < kBlock; ++i, ++n) { const float s = src (n); buf.setSample (0, i, s); buf.setSample (1, i, s); }
                p.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i) { c.l.push_back (buf.getSample (0, i)); c.r.push_back (buf.getSample (1, i)); }
            }
            return c;
        };
        auto peakAt = [] (const std::vector<float>& v, long from, long to)
        {
            long best = from; float bv = 0.f;
            for (long i = from; i < std::min<long> (to, (long) v.size()); ++i) if (std::abs (v[(size_t) i]) > bv) { bv = std::abs (v[(size_t) i]); best = i; }
            return std::make_pair (best, (double) bv);
        };
        auto impulse = [] (long n) { return n == 100 ? 1.f : 0.f; };

        // free time: one echo at 100 ms
        auto c1 = delayRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXDelaySync", 0.f); p.setParamValue ("FXDelayTime", 100.f);
                                                          p.setParamValue ("FXDelayFB", 0.f); p.setParamValue ("FXDelaySpread", 0.f); }, impulse, 40);
        auto e1 = peakAt (c1.l, 3000, 9000);
        check (std::abs ((double) (e1.first - 100) - 4800.0) <= 4 && e1.second > 0.5, "delay: free time 100 ms puts the echo at 4800 samples", (double) (e1.first - 100));
        check (std::abs (c1.l[(size_t) e1.first] - c1.r[(size_t) e1.first]) < 1e-5f, "delay: spread 0 is mono (L = R)");

        // synced: 1/4 at 120 bpm = 500 ms
        auto c2 = delayRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXDelaySync", 1.f); p.setParamValue ("FXDelayDiv", 8.f);
                                                          p.setParamValue ("FXDelayFB", 0.f); p.setParamValue ("FXDelaySpread", 0.f); }, impulse, 80);
        auto e2 = peakAt (c2.l, 20000, 28000);
        check (std::abs ((double) (e2.first - 100) - 24000.0) <= 6 && e2.second > 0.5, "delay: sync 1/4 at 120 bpm puts the echo at 24000 samples", (double) (e2.first - 100));

        // ping-pong: first echo left only, second echo right only
        auto c3 = delayRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXDelaySync", 0.f); p.setParamValue ("FXDelayTime", 100.f);
                                                          p.setParamValue ("FXDelayFB", 80.f); p.setParamValue ("FXDelaySpread", 100.f); }, impulse, 60);
        auto l1 = peakAt (c3.l, 4000, 5600), r1 = peakAt (c3.r, 4000, 5600), r2 = peakAt (c3.r, 9000, 10600), l2 = peakAt (c3.l, 9000, 10600);
        check (l1.second > 0.5 && r1.second < 0.02 && r2.second > 0.3 && l2.second < 0.02, "delay: spread 100% ping-pongs (echo 1 left, echo 2 right)", r2.second);

        // feedback never runs away, in any voicing, even at the maximum
        bool stable = true; double worstPk = 0;
        for (int v = 0; v < 3; ++v)
        {
            auto c = delayRun ([v] (RackMorphProcessor& p) { p.setParamValue ("FXDelayVoice", (float) v); p.setParamValue ("FXDelaySync", 0.f);
                                                              p.setParamValue ("FXDelayTime", 50.f); p.setParamValue ("FXDelayFB", 95.f); p.setParamValue ("FXDelayMod", 100.f); },
                              [] (long n) { return n < 4800 ? 0.4f * (float) std::sin (0.13 * (double) n) : 0.f; }, 300);
            double tailBefore = 0, tailAfter = 0;
            for (size_t i = 0; i < c.l.size(); ++i)
            {
                stable = stable && std::isfinite (c.l[i]); worstPk = std::max (worstPk, (double) std::abs (c.l[i]));
                if (i >= 100000 && i < 110000) tailBefore = std::max (tailBefore, (double) std::abs (c.l[i]));
                if (i >= c.l.size() - 10000) tailAfter = std::max (tailAfter, (double) std::abs (c.l[i]));
            }
            stable = stable && tailAfter < tailBefore;
        }
        check (stable && worstPk < 1.0, "delay: feedback 95% decays and stays bounded in all voicings", worstPk);

        // voicings differ in brightness: an 8 kHz tone comes back loudest from digital, darkest from BBD
        double lvl[3];
        for (int v = 0; v < 3; ++v)
        {
            auto c = delayRun ([v] (RackMorphProcessor& p) { p.setParamValue ("FXDelayVoice", (float) v); p.setParamValue ("FXDelaySync", 0.f);
                                                              p.setParamValue ("FXDelayTime", 20.f); p.setParamValue ("FXDelayFB", 0.f); },
                              [] (long n) { return 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 8000.0 * (double) n / kSr); }, 60);
            double s = 0; for (size_t i = c.l.size() / 2; i < c.l.size(); ++i) s += (double) c.l[i] * c.l[i];
            lvl[v] = std::sqrt (s / (double) (c.l.size() / 2));
        }
        std::printf ("      8 kHz level: digital %.4f  tape %.4f  bbd %.4f\n", lvl[0], lvl[1], lvl[2]);
        check (lvl[0] > lvl[1] && lvl[1] > lvl[2] && lvl[2] < 0.3 * lvl[0], "delay: voicings get darker (digital > tape > BBD)", lvl[2] / lvl[0]);

        // low cut / high cut
        auto toneLevel = [&] (double hz, double lo, double hi)
        {
            auto c = delayRun ([lo, hi] (RackMorphProcessor& p) { p.setParamValue ("FXDelaySync", 0.f); p.setParamValue ("FXDelayTime", 20.f); p.setParamValue ("FXDelayFB", 0.f);
                                                                    p.setParamValue ("FXDelayLoCut", (float) lo); p.setParamValue ("FXDelayHiCut", (float) hi); },
                               [hz] (long n) { return 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) n / kSr); }, 60);
            double s = 0; for (size_t i = c.l.size() / 2; i < c.l.size(); ++i) s += (double) c.l[i] * c.l[i];
            return std::sqrt (s / (double) (c.l.size() / 2));
        };
        check (toneLevel (100.0, 1000.0, 20000.0) < 0.15 * toneLevel (100.0, 20.0, 20000.0), "delay: low cut 1 kHz removes a 100 Hz tone");
        check (toneLevel (8000.0, 20.0, 1000.0) < 0.15 * toneLevel (8000.0, 20.0, 20000.0), "delay: high cut 1 kHz removes an 8 kHz tone");

        // modulation: a steady tone's zero-crossing spacing wobbles only when Mod is up
        auto wobble = [&] (double modPct)
        {
            auto c = delayRun ([modPct] (RackMorphProcessor& p) { p.setParamValue ("FXDelaySync", 0.f); p.setParamValue ("FXDelayTime", 80.f); p.setParamValue ("FXDelayFB", 0.f);
                                                                   p.setParamValue ("FXDelayMod", (float) modPct); },
                               [] (long n) { return 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (double) n / kSr); }, 300);
            std::vector<double> gaps; long last = -1;
            for (size_t i = 40000; i + 1 < c.l.size(); ++i)
                if (c.l[i] <= 0.f && c.l[i + 1] > 0.f) { if (last >= 0) gaps.push_back ((double) ((long) i - last)); last = (long) i; }
            double m = 0; for (double g : gaps) m += g; m /= (double) std::max<size_t> (1, gaps.size());
            double v = 0; for (double g : gaps) v += (g - m) * (g - m);
            return std::sqrt (v / (double) std::max<size_t> (1, gaps.size()));
        };
        const double w0 = wobble (0), w1 = wobble (100);
        std::printf ("      zero-crossing spread: mod 0 %.4f, mod 100 %.4f samples\n", w0, w1);
        check (w1 > 4.0 * w0 + 0.01, "delay: Mod adds pitch wobble", w1);

        // changing the time while running is smooth (finite, bounded)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            wetOnly (p); p.setSlotParam (1, rm::SendDelay, 100.f); p.setParamValue ("FXDelaySync", 0.f);
            bool ok = true; double pk = 0;
            for (int k = 0; k < 10; ++k) { p.setParamValue ("FXDelayTime", k % 2 ? 40.f : 900.f); auto r = run (p, 8, 0.3); ok = ok && r.finite; pk = std::max (pk, r.peak); }
            check (ok && pk <= 1.0, "delay: time changes while running stay finite and bounded", pk);
        }
    }    // ---- 3i. Reverb bus ----------------------------------------------------------------------------------
    {
        auto revRun = [&] (std::function<void (RackMorphProcessor&)> setup, int blocks, std::function<void (RackMorphProcessor&, int)> perBlock = nullptr)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setParamValue ("Oversampling", 0.f);
            wetOnly (p); p.setSlotParam (1, rm::SendReverb, 100.f);
            setup (p);
            std::vector<float> out; juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0;
            for (int b = 0; b < blocks; ++b)
            {
                if (perBlock) perBlock (p, b);
                for (int i = 0; i < kBlock; ++i, ++n) { const float s = n == 100 ? 1.f : 0.f; buf.setSample (0, i, s); buf.setSample (1, i, s); }
                p.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i) out.push_back (buf.getSample (0, i));
            }
            return out;
        };
        auto rmsDb = [] (const std::vector<float>& v, double t0, double t1)
        {
            double s = 0; const size_t a = (size_t) (t0 * kSr), b = std::min (v.size(), (size_t) (t1 * kSr));
            for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
            return 10.0 * std::log10 (s / (double) (b - a) + 1e-20);
        };
        // decay time: level drop between two windows 0.5 s apart should be ~30 dB for a 1 s RT60 (damping adds a little)
        for (int mode = 0; mode < 3; ++mode)
        {
            auto v = revRun ([mode] (RackMorphProcessor& p) { p.setParamValue ("FXReverbMode", (float) mode); p.setParamValue ("FXReverbDecay", 1.f);
                                                               p.setParamValue ("FXReverbPre", 0.f); }, 200);
            const double drop = rmsDb (v, 0.25, 0.35) - rmsDb (v, 0.75, 0.85);
            check (drop > 20.0 && drop < 45.0, (juce::String ("reverb: mode ") + juce::String (mode) + " decay 1 s falls ~30 dB per 0.5 s").toRawUTF8(), drop);
        }
        auto lo = revRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXReverbDecay", 0.5f); }, 300);
        auto hi = revRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXReverbDecay", 5.f); }, 300);
        check (rmsDb (hi, 1.0, 1.2) > rmsDb (lo, 1.0, 1.2) + 20.0, "reverb: longer decay keeps the tail much louder");
        // pre-delay: nothing before 100 ms
        auto pd = revRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXReverbPre", 100.f); }, 100);
        double early = 0; for (size_t i = 0; i < (size_t) (0.09 * kSr); ++i) early = std::max (early, (double) std::abs (pd[i]));
        check (early < 1e-4, "reverb: pre-delay 100 ms keeps the first 90 ms silent", early);
        // size stretches the early reflections (first energy arrives later in a bigger space)
        auto firstHit = [&] (float size)
        {
            auto v = revRun ([size] (RackMorphProcessor& p) { p.setParamValue ("FXReverbSize", size); p.setParamValue ("FXReverbPre", 0.f); }, 40);
            for (size_t i = 0; i < v.size(); ++i) if (std::abs (v[i]) > 1e-4f) return (double) i;
            return 1e9;
        };
        check (firstHit (100.f) > firstHit (0.f), "reverb: larger Size delays the first reflection");
        // low cut removes low-frequency energy of the tail
        auto flat = revRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXReverbLoCut", 20.f); }, 100);
        auto cut  = revRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXReverbLoCut", 1000.f); }, 100);
        check (rmsDb (cut, 0.4, 1.0) < rmsDb (flat, 0.4, 1.0) - 2.0, "reverb: low cut reduces tail energy");
        // mode changes mid-tail and extremes stay finite / bounded
        bool ok = true; double pk = 0;
        auto sw = revRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXReverbDecay", 20.f); p.setParamValue ("FXReverbSize", 100.f); }, 300,
                          [] (RackMorphProcessor& p, int b) { if (b % 10 == 0) p.setParamValue ("FXReverbMode", (float) ((b / 10) % 3)); if (b % 7 == 0) p.setParamValue ("FXReverbSize", (b / 7) % 2 ? 0.f : 100.f); });
        for (float s : sw) { ok = ok && std::isfinite (s); pk = std::max (pk, (double) std::abs (s)); }
        check (ok && pk < 1.0, "reverb: mode / size switching with 20 s decay stays finite and bounded", pk);
    }
    // ---- 3j. Modulation bus ------------------------------------------------------------------------------
    {
        auto modRun = [&] (std::function<void (RackMorphProcessor&)> setup, bool direct, int blocks, std::function<void (RackMorphProcessor&, int)> perBlock = nullptr)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setParamValue ("Oversampling", 0.f);
            if (direct) p.setSlotParam (1, rm::Level, 0.f); else wetOnly (p); p.setSlotParam (1, rm::SendMod, 100.f);
            setup (p);
            std::vector<float> out; juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0;
            for (int b = 0; b < blocks; ++b)
            {
                if (perBlock) perBlock (p, b);
                for (int i = 0; i < kBlock; ++i, ++n) { const float s = 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (double) n / kSr); buf.setSample (0, i, s); buf.setSample (1, i, s); }
                p.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i) out.push_back (buf.getSample (0, i));
            }
            return out;
        };
        const char* names[6] = { "chorus", "flanger", "phaser", "vibrato", "tremolo", "auto-pan" };
        for (int m = 0; m < 6; ++m)
        {
            auto v = modRun ([m] (RackMorphProcessor& p) { p.setParamValue ("FXModMode", (float) m); p.setParamValue ("FXModDepth", 100.f); p.setParamValue ("FXModAmount", 100.f); }, m >= 4, 200);
            bool ok = true; double pk = 0, e = 0;
            for (size_t i = 0; i < v.size(); ++i) { ok = ok && std::isfinite (v[i]); pk = std::max (pk, (double) std::abs (v[i])); if (i > v.size() / 2) e += (double) v[i] * v[i]; }
            check (ok && pk < 1.0 && e > 1e-3, (juce::String ("modulation: ") + names[m] + " produces bounded output at max depth / amount").toRawUTF8(), pk);
        }
        // tempo sync: tremolo 1/4 at 120 bpm = 2 Hz -> envelope has ~2 cycles per second
        auto cyclesPerSec = [&] (bool sync)
        {
            auto v = modRun ([sync] (RackMorphProcessor& p) { p.setParamValue ("FXModMode", 4.f); p.setParamValue ("FXModDepth", 100.f); p.setParamValue ("FXModAmount", 0.f);
                                                               p.setParamValue ("FXModSync", sync ? 1.f : 0.f); p.setParamValue ("FXModDiv", 8.f); p.setParamValue ("FXModRate", 5.f); }, true, 400);
            std::vector<double> env; for (size_t i = 0; i + 480 <= v.size(); i += 480) { double s = 0; for (size_t k = 0; k < 480; ++k) s += (double) v[i + k] * v[i + k]; env.push_back (std::sqrt (s / 480)); }
            double mn = 1e9, mx = 0; for (double x : env) { mn = std::min (mn, x); mx = std::max (mx, x); }
            int up = 0; const double mid = 0.5 * (mn + mx);
            for (size_t i = 1; i < env.size(); ++i) if (env[i - 1] < mid && env[i] >= mid) ++up;
            return std::make_pair ((double) up / ((double) v.size() / kSr), mx / std::max (mn, 1e-9));
        };
        auto sy = cyclesPerSec (true), fr = cyclesPerSec (false);
        check (std::abs (sy.first - 2.0) < 0.4, "modulation: synced 1/4 at 120 bpm gives a 2 Hz LFO", sy.first);
        check (std::abs (fr.first - 5.0) < 0.6, "modulation: free rate 5 Hz gives a 5 Hz LFO", fr.first);
        check (sy.second > 2.0, "modulation: tremolo at full depth modulates the level strongly", sy.second);
        // depth 0 tremolo adds nothing
        auto flatT = modRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXModMode", 4.f); p.setParamValue ("FXModDepth", 0.f); }, true, 100);
        double mn = 1e9, mx = 0; for (size_t i = flatT.size() / 2; i < flatT.size(); ++i) { mn = std::min (mn, (double) std::abs (flatT[i])); mx = std::max (mx, (double) std::abs (flatT[i])); }
        check (mx < 0.31 && mx > 0.29, "modulation: tremolo depth 0 leaves the signal untouched", mx);
        // mode switching while running stays bounded
        bool ok = true; double pk = 0;
        auto sw = modRun ([] (RackMorphProcessor& p) { p.setParamValue ("FXModDepth", 100.f); p.setParamValue ("FXModAmount", 100.f); }, true, 300,
                         [] (RackMorphProcessor& p, int b) { if (b % 6 == 0) p.setParamValue ("FXModMode", (float) ((b / 6) % 6)); });
        for (float s : sw) { ok = ok && std::isfinite (s); pk = std::max (pk, (double) std::abs (s)); }
        check (ok && pk < 1.0, "modulation: mode switching stays finite and bounded", pk);
    }
    // ---- 3k. Auto-pan: L and R levels swing in opposite directions, total power stays ~constant, tremolo stays in phase -------------
    {
        auto lr = [&] (int mode)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); p.setParamValue ("Oversampling", 0.f);
            p.setSlotParam (1, rm::Level, 0.f); p.setSlotParam (1, rm::SendMod, 100.f);
            p.setParamValue ("FXModMode", (float) mode); p.setParamValue ("FXModDepth", 100.f); p.setParamValue ("FXModAmount", 0.f); p.setParamValue ("FXModRate", 2.f);
            juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0;
            double sl = 0, sr2 = 0, sll = 0, srr = 0, minP = 1e9, maxP = 0;
            for (int b = 0; b < 400; ++b)
            {
                for (int i = 0; i < kBlock; ++i, ++n) { const float s = 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (double) n / kSr); buf.setSample (0, i, s); buf.setSample (1, i, s); }
                p.processBlock (buf, midi);
                if (b > 50 && b % 2 == 0)
                {
                    double el = 0, er = 0; for (int i = 0; i < kBlock; ++i) { el += buf.getSample (0, i) * buf.getSample (0, i); er += buf.getSample (1, i) * buf.getSample (1, i); }
                    sl += el; sr2 += er; sll += el * er; srr += el * el + er * er;
                    const double pw = el + er; minP = std::min (minP, pw); maxP = std::max (maxP, pw);
                }
            }
            return std::make_tuple (sll / std::max (srr, 1e-12), maxP / std::max (minP, 1e-12));
        };
        auto [corrPan, powPan] = lr (5);
        auto [corrTrem, powTrem] = lr (4);
        std::printf ("      L/R envelope product: auto-pan %.3f, tremolo %.3f\n", corrPan, corrTrem);
        check (corrPan < 0.25 * corrTrem, "auto-pan: L and R levels move in opposition (tremolo moves them together)", corrPan);
        check (powPan < 1.5, "auto-pan: total power stays roughly constant", powPan);
    }
    // ---- 3l. Second reverb and delay bus ------------------------------------------------------------------
    {
        auto runImp = [&] (std::function<void (RackMorphProcessor&)> setup, int blocks)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); p.setParamValue ("Oversampling", 0.f);
            wetOnly (p);
            setup (p);
            std::vector<float> out; juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0;
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < kBlock; ++i, ++n) { const float s = n == 100 ? 1.f : 0.f; buf.setSample (0, i, s); buf.setSample (1, i, s); }
                p.processBlock (buf, midi);
                for (int i = 0; i < kBlock; ++i) out.push_back (buf.getSample (0, i));
            }
            return out;
        };
        auto energy = [] (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < std::min (b, v.size()); ++i) s += (double) v[i] * v[i]; return s; };
        auto firstEcho = [] (const std::vector<float>& v, size_t from) { for (size_t i = from; i < v.size(); ++i) if (std::abs (v[i]) > 0.2f) return (long) i - 100; return -1L; };

        // each reverb is driven only by its own send
        auto rA = runImp ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::SendReverb, 100.f); }, 60);
        auto rB = runImp ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::SendReverbB, 100.f); }, 60);
        auto none = runImp ([] (RackMorphProcessor&) {}, 60);
        check (energy (rA, 0, 20000) > 1e-6 && energy (rB, 0, 20000) > 1e-6 && energy (none, 0, 20000) < 1e-9, "bus B: reverb A and reverb B each answer to their own send");
        // independent settings: B at a long decay rings far longer than A at a short one
        auto rLong = runImp ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::SendReverbB, 100.f); p.setSlotParam (1, rm::SendReverb, 100.f);
                                                          p.setParamValue ("FXReverbDecay", 0.3f); p.setParamValue ("FXReverbDecayB", 8.f); p.setParamValue ("FXReverbMuteDummy", 0.f); }, 300);
        auto rShortOnly = runImp ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::SendReverb, 100.f); p.setParamValue ("FXReverbDecay", 0.3f); }, 300);
        check (energy (rLong, (size_t) (1.5 * kSr), (size_t) (2.5 * kSr)) > 100.0 * energy (rShortOnly, (size_t) (1.5 * kSr), (size_t) (2.5 * kSr)), "bus B: reverb B decay is independent of reverb A");
        // delays: A at 100 ms, B at 250 ms, both audible at their own time
        auto dd = runImp ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::SendDelay, 100.f); p.setSlotParam (1, rm::SendDelayB, 100.f);
                                                       p.setParamValue ("FXDelaySync", 0.f); p.setParamValue ("FXDelayTime", 100.f); p.setParamValue ("FXDelayFB", 0.f); p.setParamValue ("FXDelaySpread", 0.f);
                                                       p.setParamValue ("FXDelaySyncB", 0.f); p.setParamValue ("FXDelayTimeB", 250.f); p.setParamValue ("FXDelayFBB", 0.f); p.setParamValue ("FXDelaySpreadB", 0.f);
                                                       p.setParamValue ("FXDelayLoCut", 20.f); p.setParamValue ("FXDelayHiCut", 20000.f); p.setParamValue ("FXDelayLoCutB", 20.f);
                                                       p.setParamValue ("FXDelayHiCutB", 20000.f); p.setParamValue ("FXDelayVoiceB", 0.f); }, 60);
        const long ea = firstEcho (dd, 1000);
        const long eb = firstEcho (dd, 4800 + 600);
        check (std::abs (ea - 4800) <= 4 && std::abs (eb - 12000) <= 4, "bus B: delay A (100 ms) and delay B (250 ms) echo at their own times", (double) eb);
        // mute / solo on the B buses
        auto soloB = runImp ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::SendReverb, 100.f); p.setSlotParam (1, rm::SendReverbB, 100.f); p.setParamValue ("SoloRevB", 1.f); }, 60);
        auto muteB = runImp ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::SendReverbB, 100.f); p.setParamValue ("MuteRevB", 1.f); }, 60);
        check (energy (soloB, 0, 20000) > 1e-6 && energy (soloB, 0, 20000) < 1.05 * energy (rB, 0, 20000) && energy (muteB, 0, 20000) < 1e-9, "bus B: solo and mute act on the B bus only");
        // taps and send levels survive a state round trip
        {
            RackMorphProcessor p1; p1.prepareToPlay (kSr, kBlock);
            p1.setSlotParam (2, rm::SendReverbB, 37.f); p1.setSlotParam (2, rm::TapDelayB, 1.f);
            juce::MemoryBlock mb; p1.getStateInformation (mb);
            RackMorphProcessor p2; p2.prepareToPlay (kSr, kBlock); p2.setStateInformation (mb.getData(), (int) mb.getSize());
            check (std::abs (p2.project.slots[2].v[rm::SendReverbB] - 37.f) < 1e-3f && std::abs (p2.project.slots[2].v[rm::TapDelayB] - 1.f) < 1e-3f, "bus B: send level and tap are saved with the project");
        }
    }
    // ---- 3m. stale FX tails are cleared when playback starts -----------------------------------------------
    {
        struct PH : juce::AudioPlayHead
        {
            bool playing = false; double ppq = 0.0;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo pi; pi.setIsPlaying (playing); pi.setBpm (120.0); pi.setPpqPosition (ppq); return pi;
            }
        } ph;
        RackMorphProcessor p; p.setPlayHead (&ph); p.prepareToPlay (kSr, kBlock); p.setParamValue ("Oversampling", 0.f);
        p.setSlotParam (1, rm::Level, 0.f); p.setSlotParam (1, rm::SendDelay, 100.f); p.setSlotParam (1, rm::SendReverb, 100.f);
        p.setParamValue ("FXDelayFB", 90.f); p.setParamValue ("FXDelayLoCut", 20.f); p.setParamValue ("FXDelayHiCut", 20000.f);
        juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0;
        auto block = [&] (bool loud) { for (int i = 0; i < kBlock; ++i, ++n) { const float s = loud ? 0.4f * (float) std::sin (0.05 * (double) n) : 0.f; buf.setSample (0, i, s); buf.setSample (1, i, s); } p.processBlock (buf, midi); };
        for (int b = 0; b < 100; ++b) block (true);                   // feed the buses while stopped
        p.setSlotParam (1, rm::SendDelay, 0.f); p.setSlotParam (1, rm::SendReverb, 0.f);   // now no slot sends anything
        for (int b = 0; b < 5; ++b) block (false);                    // the old tail is still ringing
        double tail = 0; for (int i = 0; i < kBlock; ++i) tail = std::max (tail, (double) std::abs (buf.getSample (0, i)));
        ph.playing = true;
        for (int b = 0; b < 4; ++b) block (false);                    // transport starts: fade + clear
        double after = 0; for (int b = 0; b < 20; ++b) { block (false); for (int i = 0; i < kBlock; ++i) after = std::max (after, (double) std::abs (buf.getSample (0, i))); }
        std::printf ("      tail before play %.4f, after %.6f\n", tail, after);
        check (tail > 0.01 && after < 1e-4, "playback start clears leftover delay / reverb tails", after);
    }
    // ---- 3n. starting playback mid-song on a slot without sends leaves no echo ---------------------------------
    {
        struct PH : juce::AudioPlayHead
        {
            bool playing = false; double ppq = 0.0;
            juce::Optional<PositionInfo> getPosition() const override { PositionInfo pi; pi.setIsPlaying (playing); pi.setBpm (120.0); pi.setPpqPosition (ppq); return pi; }
        } ph;
        RackMorphProcessor p; p.setPlayHead (&ph); p.prepareToPlay (kSr, kBlock); p.setParamValue ("Oversampling", 0.f);
        p.setParamValue ("FollowTimeline", 1.f);
        wetOnly (p); p.setSlotParam (1, rm::SendDelay, 100.f); p.setSlotParam (1, rm::SendReverb, 100.f);
        p.addNode (0.0, 1); p.addNode (8.0, 2);                          // slot 2 is neutral: no sends
        juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0;
        auto block = [&] { for (int i = 0; i < kBlock; ++i, ++n) { const float s = 0.3f * (float) std::sin (0.07 * (double) n); buf.setSample (0, i, s); buf.setSample (1, i, s); } p.processBlock (buf, midi); };
        ph.playing = true; ph.ppq = 2.0;
        for (int b = 0; b < 60; ++b) { block(); ph.ppq += kBlock / kSr * 2.0; }       // play on slot 1: echoes build
        ph.playing = false;
        for (int b = 0; b < 10; ++b) block();
        ph.playing = true; ph.ppq = 12.0;                                  // start again, mid-song, on slot 2
        double dev = 0; long m0 = n;
        for (int b = 0; b < 40; ++b)
        {
            std::vector<float> in (kBlock); for (int i = 0; i < kBlock; ++i) in[(size_t) i] = 0.3f * (float) std::sin (0.07 * (double) (n + i));
            block(); ph.ppq += kBlock / kSr * 2.0;
            double bd = 0; for (int i = 0; i < kBlock; ++i) bd = std::max (bd, (double) std::abs (buf.getSample (0, i) - in[(size_t) i]));
            if (b >= 2) dev = std::max (dev, bd);      // the first block fades out whatever stale tail was left
        }
        (void) m0;
        std::printf ("      deviation from the dry signal after a mid-song start: %.5f\n", dev);
        check (dev < 0.02, "mid-song start on a send-free slot adds no echo or reverb", dev);
    }
    // ---- 3o. input trim, strip compressor, mono bass, post-fader sends, no output clipper ------------------
    {
        auto gainDb = [] (std::function<void (RackMorphProcessor&)> setup, double amp = 0.3, double freq = 1000.0)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); setup (p);
            auto r = run (p, 120, amp, nullptr, 0.0, freq);
            return 20.0 * std::log10 (std::max (r.rmsOut, 1e-9) / r.rmsIn);
        };
        const double in6 = gainDb ([] (RackMorphProcessor& p) { p.setParamValue ("InputGain", 6.f); });
        check (std::abs (in6 - 6.0) < 0.2, "input gain +6 dB", in6);
        const double fdr = gainDb ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::Level, -12.f); });
        check (std::abs (fdr + 12.0) < 0.2, "fader -12 dB", fdr);
        const double hot = gainDb ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::Level, 10.f); }, 0.8);
        check (std::abs (hot - 10.0) < 0.2, "no clipper: +10 dB on a hot signal stays linear", hot);
        // -10 dBFS peak into a -30 dB threshold at 4:1 is reduced 15 dB, with 11.25 dB given back as make-up
        const double cmp = gainDb ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::CompThresh, -30.f); p.setSlotParam (1, rm::CompRelease, 1000.f); }, 0.316);
        check (cmp < -2.0 && cmp > -5.0, "compressor: reduces a signal above the threshold (net of make-up)", cmp);
        const double byp = gainDb ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::CompThresh, -30.f); p.setSectionBypass (1, rm::SecDyn, true); }, 0.316);
        check (std::abs (byp) < 0.2, "compressor: section bypass", byp);
        // a send after the fader follows it; a send before the fader does not
        auto send = [] (float level, int tap)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
            p.setParamValue ("MuteOut", 1.f);
            p.setSlotParam (1, rm::Level, level); p.setSlotParam (1, rm::SendSat, 100.f); p.setSlotParam (1, rm::TapSat, (float) tap);
            return run (p, 120).rmsOut;
        };
        check (send (rm::kFaderOffDb, 4) < 1e-5 && send (rm::kFaderOffDb, 3) > 0.01 && send (-24.f, 4) < 0.5 * send (0.f, 4), "sends: post-fader follows the fader, pre-fader does not");
        // mono bass: an out-of-phase (pure side) signal disappears below the corner and stays above it
        auto side = [] (double freq)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); p.setSlotParam (1, rm::MonoBass, 200.f);
            juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; double ph = 0, sum = 0;
            for (int b = 0; b < 100; ++b)
            {
                for (int i = 0; i < kBlock; ++i) { const float v = (float) (0.3 * std::sin (ph)); ph += 2.0 * juce::MathConstants<double>::pi * freq / kSr; buf.setSample (0, i, v); buf.setSample (1, i, -v); }
                p.processBlock (buf, midi);
                if (b >= 50) for (int i = 0; i < kBlock; ++i) sum += (double) buf.getSample (0, i) * buf.getSample (0, i);
            }
            return std::sqrt (sum / (50.0 * kBlock)) / (0.3 / std::sqrt (2.0));
        };
        check (side (40.0) < 0.05 && side (2000.0) > 0.95, "mono bass: side removed below, kept above", side (40.0));
        RackMorphProcessor a; a.setSlotParam (2, rm::CompThresh, -18.f); a.setSlotParam (2, rm::MonoBass, 90.f); a.setSectionBypass (2, rm::SecDyn, true); a.setParamValue ("InputGain", 3.f);
        juce::MemoryBlock mb; a.getStateInformation (mb);
        RackMorphProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (b.project.slots[2].v[rm::CompThresh] == -18.f && b.project.slots[2].v[rm::MonoBass] == 90.f && b.project.slots[2].secBypass[rm::SecDyn]
                   && std::abs (b.apvts.getRawParameterValue ("InputGain")->load() - 3.f) < 1e-3f, "state: dynamics, mono bass, input gain");
    }
    // ---- 3p. mono and mono -> stereo layouts -------------------------------------------------------------
    for (int outs : { 1, 2 })
    {
        RackMorphProcessor p;
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::mono());
        layout.outputBuses.add (outs == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        const bool accepted = p.setBusesLayout (layout);
        p.prepareToPlay (kSr, kBlock);
        p.setSlotParam (1, rm::Pan, -1.f);
        juce::AudioBuffer<float> buf (outs, kBlock); juce::MidiBuffer midi; double ph = 0, l = 0, r = 0;
        for (int b = 0; b < 100; ++b)
        {
            for (int i = 0; i < kBlock; ++i) { buf.setSample (0, i, (float) (0.3 * std::sin (ph))); if (outs == 2) buf.setSample (1, i, 0.9f); ph += 2.0 * juce::MathConstants<double>::pi * 1000.0 / kSr; }
            p.processBlock (buf, midi);
            if (b >= 50) for (int i = 0; i < kBlock; ++i) { l += std::pow (buf.getSample (0, i), 2); if (outs == 2) r += std::pow (buf.getSample (1, i), 2); }
        }
        const double rms = 0.3 / std::sqrt (2.0), lv = std::sqrt (l / (50.0 * kBlock)) / rms, rv = std::sqrt (r / (50.0 * kBlock)) / rms;
        if (outs == 1) check (accepted && std::abs (lv - 1.0) < 0.03, "mono in / mono out: unity, pan ignored", lv);
        else           check (accepted && std::abs (lv - 1.0) < 0.03 && rv < 0.01, "mono in / stereo out: pans the input, ignores channel 2", lv);
    }
    // ---- 3q. filters out of circuit at the end of their range; LF / HF shelf or bell ---------------------
    {
        auto db = [] (std::function<void (RackMorphProcessor&)> setup, double freq)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); setup (p);
            auto r = run (p, 120, 0.3, nullptr, 0.0, freq);
            return 20.0 * std::log10 (r.rmsOut / r.rmsIn);
        };
        for (double f : { 20.0, 20000.0 })
        {
            const double flat = db ([] (RackMorphProcessor&) {}, f);
            check (std::abs (flat) < 0.1, "neutral strip is flat at the band edges", flat);
        }
        const double cutLo = db ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::HpfFreq, 200.f); }, 50.0);
        const double cutHi = db ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::LpfFreq, 2000.f); }, 8000.0);
        check (cutLo < -18.0 && cutHi < -18.0, "high-pass and low-pass still cut when engaged", cutLo);
        // a shelf keeps its gain far below / above the corner, a bell returns to flat
        for (int high = 0; high < 2; ++high)
        {
            double g[2];
            for (int bell = 0; bell < 2; ++bell)
                g[bell] = db ([high, bell] (RackMorphProcessor& p)
                {
                    p.setParamValue ("AutoGain", 0.f);
                    p.setSlotParam (1, high ? rm::EqHighGain : rm::EqLowGain, 12.f);
                    p.setSlotParam (1, high ? rm::EqHighFreq : rm::EqLowFreq, high ? 3000.f : 300.f);
                    p.setSlotParam (1, high ? rm::EqHighBell : rm::EqLowBell, (float) bell);
                }, high ? 18000.0 : 30.0);
            check (g[0] > 10.0 && g[1] < 3.0, high ? "HF: shelf holds the boost, bell does not" : "LF: shelf holds the boost, bell does not", g[1]);
        }
    }
    // ---- 3r. Auto-Gain: drive and compressors are compensated, EQ is not; pan never boosts ----------------
    {
        auto db = [] (std::function<void (RackMorphProcessor&)> setup, double amp = 0.178)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); setup (p);
            auto r = run (p, 120, amp);
            return 20.0 * std::log10 (r.rmsOut / r.rmsIn);
        };
        double worst = 0.0;
        for (int type = 0; type < 3; ++type)
            for (float d : { 10.f, 25.f, 50.f, 75.f, 100.f })
                worst = std::max (worst, std::abs (db ([type, d] (RackMorphProcessor& p) { p.setSlotParam (1, rm::DriveType, (float) type); p.setSlotParam (1, rm::Drive, d); })));
        check (worst < 1.0, "auto-gain: every drive setting stays within 1 dB at -18 dBFS RMS", worst);
        const double off = db ([] (RackMorphProcessor& p) { p.setParamValue ("AutoGain", 0.f); p.setSlotParam (1, rm::Drive, 50.f); });
        check (off > 6.0, "auto-gain off: drive is not compensated", off);
        const double eq = db ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::EqLmFreq, 1000.f); p.setSlotParam (1, rm::EqLmGain, 6.f); });
        check (std::abs (eq - 6.0) < 0.3, "auto-gain: an EQ boost is left alone", eq);
        auto bus = [&] (float autoGain)
        {
            return db ([autoGain] (RackMorphProcessor& p) { p.setParamValue ("AutoGain", autoGain); wetOnly (p); p.setSlotParam (1, rm::SendComp, 100.f);
                                                            p.setParamValue ("FXCompThresh", -24.f); p.setParamValue ("FXCompRatio", 4.f); });
        };
        check (std::abs ((bus (1.f) - bus (0.f)) - 9.0) < 0.3, "auto-gain: Crush Comp gets 9 dB make-up at -24 dB, 4:1", bus (1.f) - bus (0.f));
        const double panned = db ([] (RackMorphProcessor& p) { p.setSlotParam (1, rm::Pan, -1.f); });
        check (std::abs (panned) < 0.1, "pan hard left: left side unchanged", panned);
    }
    // ---- 3s. compressor sidechain high-pass: the detector ignores lows, the audio is not filtered ---------
    {
        auto reduction = [] (float scHz, double freq)
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); p.setParamValue ("AutoGain", 0.f);
            p.setSlotParam (1, rm::CompThresh, -30.f); p.setSlotParam (1, rm::CompScHp, scHz);
            auto r = run (p, 120, 0.3, nullptr, 0.0, freq);
            return 20.0 * std::log10 (r.rmsOut / r.rmsIn);
        };
        const double lowOff = reduction (0.f, 60.0), lowOn = reduction (400.f, 60.0), highOff = reduction (0.f, 4000.0), highOn = reduction (400.f, 4000.0);
        check (lowOff < -6.0 && lowOn > -0.5, "sidechain high-pass: a 60 Hz tone no longer triggers the compressor", lowOn);
        check (std::abs (highOn - highOff) < 0.3, "sidechain high-pass: highs are compressed as before", highOn - highOff);
    }
    // ---- 3t. the Dynamics section morphs, locks and switches off without jumps ----------------------------
    {
        auto setComp = [] (RackMorphProcessor& p, int slot, float thr, float ratio, float att, float rel, float sc)
        {
            p.setSlotParam (slot, rm::CompThresh, thr); p.setSlotParam (slot, rm::CompRatio, ratio);
            p.setSlotParam (slot, rm::CompAttack, att); p.setSlotParam (slot, rm::CompRelease, rel); p.setSlotParam (slot, rm::CompScHp, sc);
        };
        // half way between two slots sounds like one slot with the half-way settings
        auto level = [&] (bool morph, bool lock, double freq)
        {
            RackMorphProcessor p; FakeHead head; p.setPlayHead (&head); p.prepareToPlay (kSr, kBlock);
            setComp (p, 1, -12.f, 2.f, 10.f, 100.f, 0.f);
            setComp (p, 2, -36.f, 8.f, 30.f, 300.f, 200.f);
            setComp (p, 3, -24.f, 5.f, 20.f, 200.f, 100.f);
            if (morph) { p.setNodeTransition (p.addNode (0.0, 1), 1); p.addNode (16.0, 2); if (lock) p.setParamValue ("LockDynamics", 1.f); }
            else       p.setParamValue ("FollowTimeline", 0.f);
            p.setParamValue ("ActiveSlot", morph ? 1.f : 3.f);
            head.ppq = 8.0;
            auto r = run (p, 200, 0.3, &head, 1.0e-7, freq);
            p.setPlayHead (nullptr);
            return 20.0 * std::log10 (r.rmsOut / r.rmsIn);
        };
        for (double f : { 100.0, 1000.0 })
        {
            const double d = level (true, false, f) - level (false, false, f);
            check (std::abs (d) < 0.2, "morph: compressor and SC HP half way equal the half-way settings", d);
        }
        check (std::abs (level (true, true, 1000.0) - level (true, false, 1000.0)) > 0.5, "lock dynamics: holds the active slot's compressor");

        // Switching from a compressing slot to one without compression: the level must glide, never jump.
        // Largest change between neighbouring 1 ms cycle peaks of a 1 kHz tone, in dB.
        for (int how = 0; how < 3; ++how)   // to Off, to a bypassed section, and from Off back to compressing
        {
            RackMorphProcessor p; p.prepareToPlay (kSr, kBlock); p.setParamValue ("FollowTimeline", 0.f); p.setParamValue ("MorphGlide", 0.f);
            setComp (p, 1, -30.f, 4.f, 20.f, 500.f, 0.f);
            if (how == 1) { setComp (p, 2, -30.f, 4.f, 20.f, 500.f, 0.f); p.setSectionBypass (2, rm::SecDyn, true); }
            const int from = how == 2 ? 2 : 1, to = how == 2 ? 1 : 2;
            p.setParamValue ("ActiveSlot", (float) from);
            juce::AudioBuffer<float> buf (2, kBlock); juce::MidiBuffer midi; long n = 0; double last = 0, worst = 0;
            for (int b = 0; b < 200; ++b)
            {
                if (b == 100) p.setParamValue ("ActiveSlot", (float) to);
                for (int i = 0; i < kBlock; ++i, ++n) { const float v = (float) (0.3 * std::sin (2.0 * juce::MathConstants<double>::pi * (double) n / 48.0)); buf.setSample (0, i, v); buf.setSample (1, i, v); }
                p.processBlock (buf, midi);
                for (int c = 0; c < kBlock; c += 48)
                {
                    double pk = 0; for (int i = c; i < c + 48; ++i) pk = std::max (pk, (double) std::abs (buf.getSample (0, i)));
                    if (b >= 60) worst = std::max (worst, std::abs (20.0 * std::log10 (pk / last)));
                    last = pk;
                }
            }
            const char* what[3] = { "compressor to Off: no jump in level", "compressor to a bypassed section: no jump in level", "Off to compressor: no jump in level" };
            check (worst < 1.5, what[how], worst);
        }
    }
    // ---- 4. timeline evaluation (pure function) -------------------------------------------
    {
        rm::ProjectState ps;
        ps.numNodes = 2;
        ps.nodes[0] = { 4.0, 2, 1 }; ps.nodes[1] = { 8.0, 5, 0 };
        auto m = rm::evaluateTimeline (ps, 2.0, true, true, 1);
        check (m.slotA == 0 && m.slotB == 2 && m.t == 0.f, "timeline: before first node -> Dry..S2");
        m = rm::evaluateTimeline (ps, 6.0, true, true, 1);
        check (m.slotA == 2 && m.slotB == 5 && std::abs (m.t - 0.5f) < 1e-4f, "timeline: linear midpoint", m.t);
        ps.nodes[0].transition = 0;
        m = rm::evaluateTimeline (ps, 7.9, true, true, 1);
        check (m.t == 0.f, "timeline: step holds slotA");
        m = rm::evaluateTimeline (ps, 9.0, true, true, 1);
        check (m.slotA == 5 && m.slotB == 5, "timeline: after last node holds");
        m = rm::evaluateTimeline (ps, 6.0, false, true, 3);
        check (m.slotA == 3 && m.slotB == 3, "timeline: manual mode uses ActiveSlot");
        check (std::abs (rm::shapeCurve (0.5f, 4) - 0.5f) < 1e-6f && rm::shapeCurve (0.5f, 2) == 0.25f && rm::shapeCurve (0.5f, 3) == 0.75f, "curve shapes");
    }
    // ---- 5. audio-thread morph between slots with a fake transport -----------------------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        FakeHead head; p.setPlayHead (&head);
        p.setSlotParam (1, rm::EqHighGain, 0.f);
        p.setSlotParam (2, rm::Drive, 60.f);
        const int first = p.addNode (0.0, 1); p.addNode (16.0, 2);
        check (p.nodes[0].transition == 0, "timeline: a new node steps by default");
        p.setNodeTransition (first, 1);
        head.ppq = 7.9;
        run (p, 4, 0.3, &head, 0.001);
        check (p.morphA.load() == 1 && p.morphB.load() == 2, "morph: slots A=1 B=2 published");
        check (p.morphT.load() > 0.45f && p.morphT.load() < 0.55f, "morph: t near 0.5 at beat 8 of 0..16", p.morphT.load());
        p.setPlayHead (nullptr);
    }
    // ---- 6. state round-trip -----------------------------------------------------------------
    {
        RackMorphProcessor a; a.prepareToPlay (kSr, kBlock);
        a.setSlotParam (3, rm::EqLowGain, 5.f); a.setSlotParam (3, rm::DriveType, 2.f); a.setSlotParam (3, rm::DriveLoKeep, 1.f); a.setSlotName (3, "My Bass"); a.addNode (4.0, 3); a.addNode (12.0, 0);
        a.setNodeTransition (a.nodes[0].id, 4); a.addMarker (8.0, "Drop");
        a.setParamValue ("MasterMix", 42.f); a.selectedSlot = 3;
        juce::MemoryBlock mb; a.getStateInformation (mb);
        RackMorphProcessor b; b.prepareToPlay (kSr, kBlock);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (b.meta[3].name == "My Bass", "state: slot name");
        check (std::abs (b.project.slots[3].v[rm::EqLowGain] - 5.f) < 1e-4f, "state: slot values (LF +5 dB)");
        check (b.project.slots[3].v[rm::DriveType] == 2.f && b.project.slots[3].v[rm::DriveLoKeep] == 1.f, "state: drive type + low keep");
        check (b.nodes.size() == 2 && b.nodes[0].transition == 4 && b.nodes[1].slot == 0, "state: timeline nodes");
        check (b.markers.size() == 1 && b.markers[0].label == "Drop", "state: markers");
        check (b.selectedSlot == 3, "state: selected slot");
        check (std::abs (b.apvts.getRawParameterValue ("MasterMix")->load() - 42.f) < 1e-3f, "state: host parameter");
    }
    // ---- 6a. plain editor create/destroy
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        { std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); std::printf ("      created\n"); }
        { std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setSize (1180, 750); std::printf ("      resized\n"); }
        std::printf ("      destroyed after resize OK\n");
        { std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); ed->setSize (0, 0); std::printf ("      shrunk0\n"); }
        std::printf ("      destroyed after shrink OK\n");
        std::printf ("      destroyed OK\n");
    }
    // ---- 6b. editor size is remembered across editor close/reopen and in saved state ------------------------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, kBlock);
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            check (ed->getWidth() == 944 && ed->getHeight() == 600, "editor: opens at 944x600", ed->getWidth() * 10000.0 + ed->getHeight());
            check (ed->isResizable(), "editor: isResizable");
            ed->setSize (1180, 750);
            check (p.editorWidth == 1180, "editor: width stored on resize", p.editorWidth);
            std::printf ("      shrinking...\n");
            ed->setSize (0, 0);   // some hosts shrink the view while closing it
            std::printf ("      shrunk, closing\n");
        }
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            std::printf ("      closed, reopening: %p w=%d h=%d\n", (void*) ed.get(), ed->getWidth(), ed->getHeight());
            check (ed->getWidth() == 1180 && ed->getHeight() == 750, "editor: reopens at the remembered size", ed->getWidth());
        }
        juce::MemoryBlock mb; p.getStateInformation (mb);
        RackMorphProcessor q; q.prepareToPlay (kSr, kBlock); q.setStateInformation (mb.getData(), (int) mb.getSize());
        check (q.editorWidth == 1180, "editor: width restored from saved state", q.editorWidth);
    }
    // ---- 7. CPU cost, worst case (everything engaged) ------------------------------------
    {
        RackMorphProcessor p; p.prepareToPlay (kSr, 512);
        p.setSlotParam (1, rm::SendReverb, 80.f); p.setSlotParam (1, rm::SendDelay, 48.f); p.setSlotParam (1, rm::DriveType, 1.f);
        p.setSlotParam (1, rm::DriveLoKeep, 1.f);
        p.setSlotParam (1, rm::SendComp, 100.f); p.setSlotParam (1, rm::SendSat, 100.f);
        p.setSlotParam (1, rm::SendMod, 100.f);  p.setSlotParam (1, rm::Drive, 100.f);
        p.setSlotParam (1, rm::CompThresh, -30.f); p.setSlotParam (1, rm::MonoBass, 120.f);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        juce::Random rnd (1);
        const int blocks = (int) (kSr * 10 / 512);
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b)
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) buf.setSample (c, i, rnd.nextFloat() * 0.5f - 0.25f);
            p.processBlock (buf, midi);
        }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("      10 s of audio rendered in %.3f s  (%.1f%% of one core)\n", sec, sec / 10.0 * 100.0);
        check (sec < 5.0, "cpu: worst case faster than realtime", sec);
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
