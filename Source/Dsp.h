#pragma once
#include <juce_dsp/juce_dsp.h>
#include <complex>
#include <vector>

namespace rm::dsp
{
constexpr double kPi = 3.14159265358979323846;

// ---------------------------------------------------------------- biquad -------
struct BiquadCoefs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static BiquadCoefs make (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }
    static BiquadCoefs lowpass (double sr, double f, double q)
    {
        const double w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        return make ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static BiquadCoefs highpass (double sr, double f, double q)
    {
        const double w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        return make ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static BiquadCoefs allpass (double sr, double f, double q)
    {
        const double w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        return make (1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al);
    }
    static BiquadCoefs peaking (double sr, double f, double gainDb, double q)
    {
        const double A = std::pow (10.0, gainDb / 40), w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        return make (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    static BiquadCoefs lowShelf (double sr, double f, double gainDb, double q = 0.707)
    {
        const double A = std::pow (10.0, gainDb / 40), w = 2 * kPi * f / sr, c = std::cos (w);
        const double beta = 2 * std::sqrt (A) * (std::sin (w) / (2 * q));
        return make (A * ((A + 1) - (A - 1) * c + beta), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - beta),
                     (A + 1) + (A - 1) * c + beta, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - beta);
    }
    static BiquadCoefs highShelf (double sr, double f, double gainDb, double q = 0.707)
    {
        const double A = std::pow (10.0, gainDb / 40), w = 2 * kPi * f / sr, c = std::cos (w);
        const double beta = 2 * std::sqrt (A) * (std::sin (w) / (2 * q));
        return make (A * ((A + 1) + (A - 1) * c + beta), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - beta),
                     (A + 1) - (A - 1) * c + beta, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - beta);
    }
    double magnitude (double f, double sr) const
    {
        const double w = 2 * kPi * f / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2 * w);
        return std::abs ((b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2));
    }
};

struct Biquad
{
    BiquadCoefs c;
    double z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
    float process (int ch, float x) noexcept
    {
        const double y = c.b0 * x + z1[ch];
        z1[ch] = c.b1 * x - c.a1 * y + z2[ch];
        z2[ch] = c.b2 * x - c.a2 * y;
        return (float) y;
    }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
};

// TPT state-variable filter, band-pass output normalised to unity peak gain
struct SvfBandpass
{
    double g = 0.1, k = 1.0, a1 = 1.0;
    double s1[2] = { 0, 0 }, s2[2] = { 0, 0 };
    void set (double sr, double f, double q)
    {
        g = std::tan (kPi * f / sr);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
    }
    float process (int ch, float x) noexcept
    {
        const double hp = (x - (k + g) * s1[ch] - s2[ch]) * a1;
        const double bp = g * hp + s1[ch];
        s1[ch] = g * hp + bp;
        const double lp = g * bp + s2[ch];
        s2[ch] = g * bp + lp;
        return (float) (k * bp);
    }
    void reset() { s1[0] = s1[1] = s2[0] = s2[1] = 0; }
};

// --------------------------------------------------------------- delay lines ----
struct DelayLine
{
    std::vector<float> buf; int w = 0;
    void prepare (int n) { buf.assign ((size_t) std::max (n, 4), 0.f); w = 0; }
    // read BEFORE push: d = 1 returns the most recently pushed sample
    float read (float d) const noexcept
    {
        const int size = (int) buf.size();
        d = juce::jlimit (1.0f, (float) (size - 2), d);
        const int i0 = (int) d; const float fr = d - (float) i0;
        int p0 = w - i0; if (p0 < 0) p0 += size;
        int p1 = p0 - 1; if (p1 < 0) p1 += size;
        return buf[(size_t) p0] + fr * (buf[(size_t) p1] - buf[(size_t) p0]);
    }
    void push (float x) noexcept { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
};

struct IntDelay
{
    std::vector<float> buf; int w = 0, len = 0;
    void prepare (int maxLen) { buf.assign ((size_t) std::max (maxLen, 0) + 1, 0.f); w = 0; len = 0; }
    void setLength (int n) { len = juce::jlimit (0, (int) buf.size() - 1, n); }
    float process (float x) noexcept
    {
        buf[(size_t) w] = x;
        int r = w - len; if (r < 0) r += (int) buf.size();
        const float out = buf[(size_t) r];
        if (++w >= (int) buf.size()) w = 0;
        return out;
    }
};

struct OnePoleLP
{
    float y = 0.f, a = 1.f;
    void setCutoff (double sr, double f) { a = (float) (1.0 - std::exp (-2.0 * kPi * f / sr)); }
    float process (float x) noexcept { y += a * (x - y); return y; }
};

// ------------------------------------------------------------------- reverb -----
struct Reverb
{
    // 8 damped combs + 4 allpasses per channel. Modes retune the network (Room small and dense, Hall large and slow to build,
    // Plate bright and diffuse). Decay is a real RT60: every comb's feedback is derived from its own length.
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int maxLen = (int) (0.12 * sr);
        for (int c = 0; c < 2; ++c)
        {
            for (auto& x : comb[c]) { x.dl.prepare (maxLen); x.lp = 0.f; }
            for (auto& x : ap[c]) x.prepare (maxLen);
            hp[c] = 0.f;
        }
        pre[0].prepare ((int) (0.26 * sr)); pre[1].prepare ((int) (0.26 * sr));
        size = tSize = 1.f; preS = tPre = 0.f; first = true; duck = 1.f; duckDir = 0; mode = tMode = 1; refresh = 0;
        kSize = (float) (1.0 - std::exp (-1.0 / (0.15 * sr)));
        kPre = (float) (1.0 - std::exp (-1.0 / (0.05 * sr)));
        duckStep = (float) (1.0 / (0.030 * sr));
        setParams (1, 2.5f, 0.f, 0.5f, 0.5f, 20.f);
        first = true;   // those were placeholders: the first real settings apply at once, without a mode cross-fade
    }

    // clears every tail (no allocation, safe on the audio thread)
    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            for (auto& x : comb[c]) { std::fill (x.dl.buf.begin(), x.dl.buf.end(), 0.f); x.lp = 0.f; }
            for (auto& x : ap[c]) std::fill (x.dl.buf.begin(), x.dl.buf.end(), 0.f);
            std::fill (pre[c].buf.begin(), pre[c].buf.end(), 0.f);
            hp[c] = 0.f;
        }
    }

    // decaySec 0.2..20, preMs 0..200, size 0..1, damp 0..1
    void setParams (int newMode, float decaySec, float preMs, float sizeNorm, float damp, float loCutHz)
    {
        tMode = std::clamp (newMode, 0, 2);
        decay = std::clamp (decaySec, 0.2f, 20.f);
        tPre = std::clamp (preMs, 0.f, 200.f) * 0.001f * (float) sr;
        tSize = 0.5f + std::clamp (sizeNorm, 0.f, 1.f);                 // 0.5x .. 1.5x
        dampAmt = std::clamp (damp, 0.f, 1.f);
        hpA = loCutHz <= 21.f ? 0.f : (float) (1.0 - std::exp (-2.0 * kPi * loCutHz / sr));
        if (first) { size = tSize; preS = tPre; mode = tMode; first = false; recalc(); }
        else if (tMode != mode && duckDir == 0) duckDir = -1;           // fade out, retune, fade in
    }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        if (duckDir != 0)
        {
            duck += duckDir * duckStep;
            if (duckDir < 0 && duck <= 0.f) { duck = 0.f; mode = tMode; recalc(); duckDir = 1; }
            else if (duckDir > 0 && duck >= 1.f) { duck = 1.f; duckDir = 0; }
        }
        size += kSize * (tSize - size); preS += kPre * (tPre - preS);
        if (--refresh <= 0) { refresh = 32; recalc(); }

        float in[2] = { inL, inR };
        float o[2];
        const float mono = 0.5f * (inL + inR);
        for (int c = 0; c < 2; ++c)
        {
            float x = 0.7f * mono + 0.3f * in[c];
            pre[c].push (x);
            x = preS > 1.f ? pre[c].read (preS) : x;
            if (hpA > 0.f) { hp[c] += hpA * (x - hp[c]); x -= hp[c]; }
            float s = 0.f;
            for (int i = 0; i < 8; ++i)
            {
                auto& cb = comb[c][i];
                const float out = cb.dl.read (cb.len);
                cb.lp += dampA * (out - cb.lp);
                cb.dl.push (x + cb.lp * cb.fb);
                s += out;
            }
            s *= 0.25f;
            for (int i = 0; i < 4; ++i) s = ap[c][i].process (s, apLen[c][i]);
            o[c] = s * duck;
        }
        outL = o[0]; outR = o[1];
    }

private:
    struct Comb { DelayLine dl; float lp = 0.f, len = 1000.f, fb = 0.8f; };
    struct Allpass
    {
        DelayLine dl;
        void prepare (int n) { dl.prepare (n); }
        float process (float in, float len) noexcept
        {
            const float b = dl.read (len);
            const float v = in - 0.5f * b;
            dl.push (v);
            return b + 0.5f * v;
        }
    };

    void recalc()
    {
        static const float combMs[8] = { 25.3f, 26.9f, 28.9f, 30.7f, 32.2f, 33.8f, 35.3f, 36.7f };
        static const float apMs[4]   = { 12.6f, 10.0f, 7.7f, 5.1f };
        static const float modeScale[3] = { 0.55f, 1.5f, 0.9f };         // room, hall, plate
        static const float modeBright[3] = { 1.0f, 0.8f, 1.5f };          // plate keeps more top end
        static const float modeAp[3] = { 0.8f, 1.0f, 1.25f };            // plate is more diffuse
        const float scale = modeScale[mode] * size;
        const float ms = 0.001f * (float) sr;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 8; ++i)
            {
                auto& cb = comb[c][i];
                cb.len = std::min ((combMs[i] + 0.55f * c * (1.f + i * 0.3f)) * scale * ms, (float) (0.115 * sr));
                cb.fb = std::pow (10.f, -3.f * cb.len / ((float) sr * decay));       // -60 dB after `decay` seconds
                cb.fb = std::min (cb.fb, 0.9995f);
            }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i) apLen[c][i] = std::min ((apMs[i] + 0.4f * c) * modeAp[mode] * std::sqrt (size) * ms, (float) (0.115 * sr));
        const double hz = (16000.0 - 13500.0 * dampAmt) * modeBright[mode];
        dampA = (float) (1.0 - std::exp (-2.0 * kPi * std::min (hz, 0.45 * sr) / sr));
    }

    double sr = 44100.0;
    Comb comb[2][8]; Allpass ap[2][4]; DelayLine pre[2];
    float apLen[2][4] {}, hp[2] {};
    float size = 1.f, tSize = 1.f, preS = 0.f, tPre = 0.f, decay = 2.5f, dampAmt = 0.5f, dampA = 0.5f, hpA = 0.f;
    float kSize = 0.001f, kPre = 0.001f, duck = 1.f, duckStep = 0.01f;
    int mode = 1, tMode = 1, duckDir = 0, refresh = 0; bool first = true;
};
// --------------------------------------------------------------- modulation -----
class Modulation
{
public:
    // Modes: 0 chorus, 1 flanger, 2 phaser, 3 vibrato, 4 tremolo, 5 auto-pan. `amount` is the mode's second control:
    // chorus / vibrato = stereo width, flanger = feedback, phaser = resonance, tremolo / auto-pan = wave shape (sine -> square).
    void prepare (double s)
    {
        sr = s;
        for (auto& l : dl) l.prepare ((int) (0.05 * sr));
        reset();
        kS = (float) (1.0 - std::exp (-1.0 / (0.03 * sr)));
        duckStep = (float) (1.0 / (0.030 * sr));
    }
    void reset()
    {
        for (auto& l : dl) std::fill (l.buf.begin(), l.buf.end(), 0.f);
        for (int c = 0; c < 2; ++c) { fbS[c] = tlp[c] = thp[c] = 0.f; for (auto& z : apZ[c]) z = 0.f; }
        phase = 0.0; duck = 1.f; duckDir = 0; first = true;
    }

    void setParams (int newMode, float rateHz, float depthN, float amountN, float tone)
    {
        tMode = std::clamp (newMode, 0, 5);
        tRate = std::clamp (rateHz, 0.02f, 20.f); tDepth = std::clamp (depthN, 0.f, 1.f); tAmount = std::clamp (amountN, 0.f, 1.f);
        const float tn = std::clamp (tone, -1.f, 1.f);
        auto aOf = [this] (double f) { return (float) (1.0 - std::exp (-2.0 * kPi * f / sr)); };
        tLp = tn < 0.f ? aOf (std::min (0.45 * sr, 16000.0 * std::pow (1500.0 / 16000.0, (double) -tn))) : 1.f;   // dark: LP down to 1.5 kHz
        tHp = tn > 0.f ? aOf (20.0 * std::pow (900.0 / 20.0, (double) tn)) : 0.f;                              // bright: HP up to 900 Hz
        if (first) { mode = tMode; rate = tRate; depth = tDepth; amount = tAmount; lpA = tLp; hpA = tHp; first = false; }
        else if (tMode != mode && duckDir == 0) duckDir = -1;
    }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        if (duckDir != 0)
        {
            duck += duckDir * duckStep;
            if (duckDir < 0 && duck <= 0.f) { duck = 0.f; mode = tMode; duckDir = 1; for (int c = 0; c < 2; ++c) { fbS[c] = 0.f; for (auto& z : apZ[c]) z = 0.f; } }
            else if (duckDir > 0 && duck >= 1.f) { duck = 1.f; duckDir = 0; }
        }
        rate += kS * (tRate - rate); depth += kS * (tDepth - depth); amount += kS * (tAmount - amount);
        lpA += kS * (tLp - lpA); hpA += kS * (tHp - hpA);
        phase += (double) rate / sr; if (phase >= 1.0) phase -= 1.0;

        const float in[2] = { inL, inR };
        float out[2];
        const float msS = 0.001f * (float) sr;
        for (int c = 0; c < 2; ++c)
        {
            auto lfoAt = [&] (double off) { double p = phase + off; p -= std::floor (p); return (float) std::sin (2.0 * kPi * p); };
            float y = 0.f;
            switch (mode)
            {
                case 0:   // chorus: two voices a third of a cycle apart, width spreads left and right
                {
                    const double off = c * 0.5 * amount;
                    const float d1 = dl[c].read ((17.f + 5.f * depth * lfoAt (off)) * msS);
                    const float d2 = dl[c].read ((21.f + 5.f * depth * lfoAt (off + 0.33)) * msS);
                    dl[c].push (in[c]);
                    y = 0.62f * (d1 + d2);
                    break;
                }
                case 1:   // flanger: short swept delay with feedback
                {
                    const float l = lfoAt (c * 0.25);
                    const float ms = 2.6f * std::pow (3.0f, depth * l) * (0.6f + 0.4f * depth);
                    const float d = dl[c].read (std::max (1.f, ms * msS));
                    dl[c].push (in[c] + fbS[c] * 0.85f * amount);
                    fbS[c] = d;
                    y = d * (1.f - 0.85f * amount);      // a comb peaks at 1 / (1 - fb): keep the level steady as feedback rises
                    break;
                }
                case 2:   // phaser: six first-order allpasses with resonance
                {
                    const float l = lfoAt (c * 0.125);
                    const float f = 180.f * std::pow (18.f, 0.5f + 0.5f * depth * l);
                    const float tn = std::tan ((float) kPi * std::min (f, 0.45f * (float) sr) / (float) sr);
                    const float a = (tn - 1.f) / (tn + 1.f);
                    float x = in[c] + fbS[c] * 0.8f * amount;
                    for (auto& z : apZ[c]) { const float v = a * x + z; z = x - a * v; x = v; }
                    fbS[c] = x;
                    y = x * (1.f - 0.7f * amount);
                    break;
                }
                case 3:   // vibrato: pure pitch wobble
                {
                    const double off = c * 0.5 * amount;
                    const float d = dl[c].read ((5.5f + 4.f * depth * lfoAt (off)) * msS);
                    dl[c].push (in[c]);
                    y = d;
                    break;
                }
                case 5:   // auto-pan: constant-power balance swept by the LFO; the return is the change from the original, like tremolo
                {
                    const float k = 1.f + 14.f * amount;
                    const float p = depth * std::tanh (k * lfoAt (0.0)) / std::tanh (k);          // -1 (left) .. +1 (right)
                    const float ang = (p + 1.f) * 0.7853982f;                                       // 0 .. pi/2
                    const float g = 1.4142136f * (c == 0 ? std::cos (ang) : std::sin (ang));      // centre = unity on both sides
                    y = in[c] * (g - 1.f);
                    break;
                }
                default:  // tremolo: the return is the change in gain, so dry + return = the tremolo'd signal at 100% send
                {
                    const float s = lfoAt (0.0);                       // both channels in phase: pure level modulation, no panning
                    const float k = 1.f + 14.f * amount;
                    const float shaped = std::tanh (k * s) / std::tanh (k);       // sine -> square
                    const float g = 1.f - depth * 0.5f * (1.f - shaped);
                    y = in[c] * (g - 1.f);
                    break;
                }
            }
            if (mode < 4)   // keep the wet level in the same range across the delay modes
                y *= 0.8f;
            tlp[c] += lpA * (y - tlp[c]); float z = tlp[c];
            if (hpA > 1e-4f) { thp[c] += hpA * (z - thp[c]); z -= thp[c]; }
            out[c] = z * duck;
        }
        outL = out[0]; outR = out[1];
    }

private:
    DelayLine dl[2];
    float apZ[2][6] = {};
    float fbS[2] = { 0, 0 }, tlp[2] = { 0, 0 }, thp[2] = { 0, 0 };
    double phase = 0.0, sr = 44100.0;
    int mode = 0, tMode = 0, duckDir = 0; bool first = true;
    float rate = 0.8f, tRate = 0.8f, depth = 0.5f, tDepth = 0.5f, amount = 0.5f, tAmount = 0.5f;
    float lpA = 1.f, tLp = 1.f, hpA = 0.f, tHp = 0.f, kS = 0.001f, duck = 1.f, duckStep = 0.01f;
};
// -------------------------------------------------------------- compressor ------
struct StereoComp
{
    float grDb = 0.f;
    float process (float l, float r, float thresh, float ratio, float atk, float rel, float knee = 6.f) noexcept
    {
        const float lvl = std::max (std::abs (l), std::abs (r));
        const float db = 20.f * std::log10 (std::max (lvl, 1e-6f));
        const float over = db - thresh;
        float outDb;
        if (2.f * over < -knee) outDb = db;
        else if (2.f * std::abs (over) <= knee) outDb = db + (1.f / ratio - 1.f) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.f * knee);
        else outDb = thresh + over / ratio;
        const float target = outDb - db;                     // <= 0
        const float c = target < grDb ? atk : rel;
        grDb = c * grDb + (1.f - c) * target;
        if (grDb > 0.f) grDb = 0.f;
        return std::pow (10.f, grDb / 20.f);
    }
};

// ------------------------------------------------------- hardware-style drive ----
// Gentle saturation for the harmonics of compressor hardware (FET / VCA / transformer): a warped tanh (a little even harmonic)
// with first-order anti-derivative anti-aliasing, so it needs no oversampling. The pre-gain goes 0 .. +24 dB and the level is
// matched at -20 dBFS, so more drive means more density rather than just more volume. 0 = bypass.
struct HardwareDrive
{
    void prepare (double sampleRate) { dcR = 1.0 - 2.0 * kPi * 8.0 / sampleRate; reset(); }
    void reset() { for (int c = 0; c < 2; ++c) wPrev[c] = dcX[c] = dcY[c] = 0.0; }

    float process (int ch, float xin, float drive) noexcept
    {
        if (drive < 1e-3f) { wPrev[ch] = 0.0; return xin; }
        const double d = drive, G = std::pow (10.0, d * 1.2), K = 0.3 * d;
        auto warp = [K] (double u) { return u + K * u * u / (1.0 + std::fabs (u)); };
        const double x = xin, w = warp (G * x), dw = w - wPrev[ch];
        auto logCosh = [] (double v) { const double a = std::fabs (v); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; };
        const double y = std::fabs (dw) < 1e-5 ? std::tanh (0.5 * (w + wPrev[ch])) : (logCosh (w) - logCosh (wPrev[ch])) / dw;
        wPrev[ch] = w;
        const double s = y * (0.1 / std::tanh (warp (G * 0.1)));
        const double out = s - dcX[ch] + dcR * dcY[ch];   // remove the DC left by the even part
        dcX[ch] = s; dcY[ch] = out;
        return (float) (x + (out - x) * std::min (1.0, d * 20.0));
    }

    double wPrev[2] {}, dcX[2] {}, dcY[2] {}, dcR = 0.999;
};
// ------------------------------------------------------------------ delay bus -----
// Stereo delay with three voicings (digital / tape / BBD), a low cut and high cut inside the loop, a Spread control that goes from
// mono through a stereo offset to full ping-pong, and a wow / flutter macro. Feedback tops out at 95%, so the loop always loses
// gain and needs no limiter: the tape / BBD saturation is part of the voicing and only ever lowers the loop gain.
class StereoDelay
{
public:
    struct Params
    {
        int voice = 0;               // 0 digital, 1 tape, 2 BBD
        float timeSamples = 10000.f;
        float feedback = 0.4f;       // 0 .. 0.95
        float loCutHz = 20.f, hiCutHz = 20000.f;
        float spread = 1.f;          // 0 mono, 0.5 stereo offset, 1 ping-pong
        float mod = 0.f;             // wow / flutter macro 0 .. 1
    };

    void prepare (double sampleRate, double maxSeconds)
    {
        sr = sampleRate;
        for (auto& l : line) l.prepare ((int) (maxSeconds * sr));
        maxDelay = (float) (maxSeconds * sr) - 8.f;
        k10 = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));
        k30 = (float) (1.0 - std::exp (-1.0 / (0.030 * sr)));
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& l : line) std::fill (l.buf.begin(), l.buf.end(), 0.f);
        for (int c = 0; c < 2; ++c) lo[c] = hi[c] = v1[c] = v2[c] = 0.f;
        phW = phF = 0.0;
    }

    void setParams (const Params& p)
    {
        const int v = std::clamp (p.voice, 0, 2);
        static const float satK[3]   = { 0.f, 1.4f, 1.0f };           // loop saturation
        static const float vcHz[3]   = { 0.f, 7500.f, 3800.f };       // voicing low-pass (0 = none)
        static const float vcPoles[3] = { 0.f, 0.f, 1.f };            // BBD: second pole
        static const float baseMod[3] = { 0.f, 0.12f, 0.08f };        // tape and BBD always drift a little
        static const float depthMs[3] = { 3.5f, 2.5f, 3.0f }, flutMs[3] = { 0.f, 0.25f, 0.f }, wowHzV[3] = { 0.4f, 0.6f, 1.2f };
        auto aOf = [this] (double f) { return (float) (1.0 - std::exp (-2.0 * kPi * std::min (f, 0.45 * sr) / sr)); };
        tSat = satK[v]; tVcA = vcHz[v] > 0.f ? aOf (vcHz[v]) : 1.f; tVc2 = vcPoles[v];
        tLoA = aOf (std::max (20.f, p.loCutHz)); tHiA = aOf (std::max (200.f, p.hiCutHz));
        tTime = std::clamp (p.timeSamples, 4.f, maxDelay);
        tFb = std::clamp (p.feedback, 0.f, 0.95f);
        tCross = std::max (0.f, (p.spread - 0.5f) * 2.f);
        tOff = (float) (0.020 * std::sin (kPi * std::clamp (p.spread, 0.f, 1.f)) * sr);   // up to 20 ms Haas offset at the middle
        tMod = baseMod[v] + (1.f - baseMod[v]) * std::clamp (p.mod, 0.f, 1.f);
        tDepth = depthMs[v] * 0.001f * (float) sr; tFlut = flutMs[v] * 0.001f * (float) sr;
        wowInc = 2.0 * kPi * wowHzV[v] / sr; flutInc = 2.0 * kPi * 6.7 / sr;
        if (first)
        {
            sat = tSat; vcA = tVcA; vc2 = tVc2; loA = tLoA; hiA = tHiA; time = tTime; fb = tFb; cross = tCross; off = tOff;
            mod = tMod; depth = tDepth; flut = tFlut; first = false;
        }
    }

    // `in`: the mono send. outL / outR: the delayed taps (the return).
    void process (float in, float& outL, float& outR) noexcept
    {
        sat += k30 * (tSat - sat); vcA += k30 * (tVcA - vcA); vc2 += k30 * (tVc2 - vc2);
        loA += k10 * (tLoA - loA); hiA += k10 * (tHiA - hiA);
        time += k30 * (tTime - time); off += k30 * (tOff - off);
        fb += k10 * (tFb - fb); cross += k10 * (tCross - cross);
        mod += k30 * (tMod - mod); depth += k30 * (tDepth - depth); flut += k30 * (tFlut - flut);
        phW += wowInc; phF += flutInc;
        if (phW > 2.0 * kPi) phW -= 2.0 * kPi;
        if (phF > 2.0 * kPi) phF -= 2.0 * kPi;

        float m[2];
        for (int c = 0; c < 2; ++c)
            m[c] = mod * (depth * (float) std::sin (phW + c * 1.5707963) + flut * (float) std::sin (phF + c * 1.5707963));
        const float dL = line[0].read (time + m[0]), dR = line[1].read (time + off + m[1]);

        const float x = cross;
        float w[2] = { in + fb * ((1.f - x) * dL + x * dR), in * (1.f - x) + fb * ((1.f - x) * dR + x * dL) };
        for (int c = 0; c < 2; ++c)
        {
            lo[c] += loA * (w[c] - lo[c]);   float y = w[c] - lo[c];        // low cut
            hi[c] += hiA * (y - hi[c]);      y = hi[c];                      // high cut
            v1[c] += vcA * (y - v1[c]);      v2[c] += vcA * (v1[c] - v2[c]); // voicing: tape one pole, BBD two poles
            y = v1[c] + (v2[c] - v1[c]) * vc2;
            if (sat > 1e-3f) y = std::tanh (sat * y) / sat;                   // tape / BBD saturation
            line[c].push (y);
        }
        outL = dL; outR = dR;
    }

private:
    DelayLine line[2];
    double sr = 48000.0, phW = 0.0, phF = 0.0, wowInc = 0.0, flutInc = 0.0;
    float maxDelay = 1000.f, k10 = 0.01f, k30 = 0.003f;
    bool first = true;
    float tSat = 0, tVcA = 1, tVc2 = 0, tLoA = 0.01f, tHiA = 1, tTime = 10000, tFb = 0.4f, tCross = 1, tOff = 0, tMod = 0, tDepth = 0, tFlut = 0;
    float sat = 0, vcA = 1, vc2 = 0, loA = 0.01f, hiA = 1, time = 10000, fb = 0.4f, cross = 1, off = 0, mod = 0, depth = 0, flut = 0;
    float lo[2] {}, hi[2] {}, v1[2] {}, v2[2] {};
};
// ------------------------------------------------------------ Grit bus saturator ----
// Four flavours (console, tape, tube, diode / fuzz) with first-order anti-derivative anti-aliasing (the bus runs at the base
// rate, so no oversampling), preceded by FOCUS (which part of the spectrum is driven: lows <- full range -> highs) and followed by
// TONE (a tilt around 700 Hz). The level is matched: at start-up the saturator measures how loud each flavour gets at every drive
// setting for a -12 dBFS sine and compensates for it, so turning Drive up (or switching flavour) adds density, not volume.
class Saturator
{
public:
    static constexpr int kFlavors = 4;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        smoothCoef = 1.0 - std::exp (-1.0 / (0.02 * sr));
        fadeStep = 1.0 / (0.02 * sr);
        dcR = 1.0 - 2.0 * kPi * 8.0 / sr;
        calibrate();
        reset();
    }

    void reset()
    {
        for (int f = 0; f < kFlavors; ++f) for (int c = 0; c < 2; ++c) vPrev[f][c] = 0.0;
        for (int c = 0; c < 2; ++c) { tapeLp[c] = dcX[c] = dcY[c] = 0.0; }
        for (auto* b : { &lp, &hp, &tiltLo, &tiltHi }) b->reset();
    }

    // Call once per chunk. drive 0..1, focus -1..1 (lows .. highs), tilt -1..1 (dark .. bright).
    void setControl (int flavor, double drive, double focus, double tilt)
    {
        flavor = std::clamp (flavor, 0, kFlavors - 1);
        if (! started) { cur = old = flavor; fade = 0.0; started = true; gDrive = drive; gFocus = focus; gTilt = tilt; updateCoefs(); }
        else if (flavor != cur) { old = cur; cur = flavor; fade = 1.0; }   // short cross-fade so a flavour change never clicks
        tDrive = std::clamp (drive, 0.0, 1.0); tFocus = std::clamp (focus, -1.0, 1.0); tTilt = std::clamp (tilt, -1.0, 1.0);
    }

    void process (float& l, float& r) noexcept
    {
        gDrive += smoothCoef * (tDrive - gDrive);
        gFocus += smoothCoef * (tFocus - gFocus);
        gTilt  += smoothCoef * (tTilt - gTilt);
        if ((++ctr & 31) == 0) updateCoefs();

        float io[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            double x = io[c];
            if (lpOn) x = lp.process (c, (float) x);
            if (hpOn) x = hp.process (c, (float) x);
            double y = shape (cur, c, x) * compGain (cur);
            if (fade > 0.0) y += (shape (old, c, x) * compGain (old) - y) * fade;
            const double out = y - dcX[c] + dcR * dcY[c];      // the asymmetric flavours create DC
            dcX[c] = y; dcY[c] = out;
            float o = (float) out;
            if (tiltOn) o = tiltHi.process (c, tiltLo.process (c, o));
            io[c] = o;
        }
        if (fade > 0.0) fade = std::max (0.0, fade - fadeStep);
        l = io[0]; r = io[1];
    }

private:
    static double logCosh (double v) { const double a = std::fabs (v); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }

    // Memoryless curve f(v) and its antiderivative F(v) per flavour; ADAA uses (F(v) - F(vPrev)) / (v - vPrev).
    static double curve (int f, double v)
    {
        switch (f)
        {
            case 1:  return v / std::sqrt (1.0 + v * v);
            case 2:  return v >= 0.0 ? std::tanh (v) : std::tanh (1.4 * v) / 1.4;
            case 3:  return std::clamp (v, -0.7, 1.0);
            default: return std::tanh (v);
        }
    }
    static double antiderivative (int f, double v)
    {
        switch (f)
        {
            case 1:  return std::sqrt (1.0 + v * v);
            case 2:  return v >= 0.0 ? logCosh (v) : logCosh (1.4 * v) / 1.96;
            case 3:  return v > 1.0 ? v - 0.5 : v < -0.7 ? -0.7 * v - 0.245 : 0.5 * v * v;
            default: return logCosh (v);
        }
    }

    double shape (int f, int c, double x)
    {
        static const double decades[kFlavors] = { 1.8, 1.5, 1.6, 2.0 };   // pre-gain: 10^(drive * decades) -> 0 .. +36 / +30 / +32 / +40 dB
        const double dr = gDrive, G = std::pow (10.0, dr * decades[f]);
        double v = G * x;
        if (f == 0) v += 0.075 * dr * x * x;                                // a touch of 2nd harmonic
        const double dv = v - vPrev[f][c];
        const double y = std::fabs (dv) < 1e-5 ? curve (f, 0.5 * (v + vPrev[f][c])) : (antiderivative (f, v) - antiderivative (f, vPrev[f][c])) / dv;
        vPrev[f][c] = v;
        if (f == 1) { tapeLp[c] += tapeA * (y - tapeLp[c]); return tapeLp[c]; }   // tape loses highs as it is driven
        return y;
    }

    double compGain (int f) const
    {
        if (calibrating) return 1.0;
        const double p = std::clamp (gDrive, 0.0, 1.0) * 10.0;
        const int i = std::min (9, (int) p);
        return comp[f][i] + (comp[f][i + 1] - comp[f][i]) * (p - i);
    }

    void updateCoefs()
    {
        const double fmax = 0.45 * sr;
        const bool wantLp = gFocus < -0.01, wantHp = gFocus > 0.01;
        if (wantLp) lp.c = BiquadCoefs::lowpass (sr, std::min (fmax, 20000.0 * std::pow (150.0 / 20000.0, -gFocus)), 0.70710678);
        if (wantHp) hp.c = BiquadCoefs::highpass (sr, std::min (fmax, 20.0 * std::pow (3000.0 / 20.0, gFocus)), 0.70710678);
        if (lpOn && ! wantLp) lp.reset();
        if (hpOn && ! wantHp) hp.reset();
        lpOn = wantLp; hpOn = wantHp;
        tiltOn = std::fabs (gTilt) > 0.005;
        if (tiltOn)
        {
            tiltLo.c = BiquadCoefs::lowShelf (sr, 700.0, -6.0 * gTilt);
            tiltHi.c = BiquadCoefs::highShelf (sr, 700.0, 6.0 * gTilt);
        }
        tapeA = 1.0 - std::exp (-2.0 * kPi * std::max (3000.0, 16000.0 - 10000.0 * gDrive) / sr);
    }

    void calibrate()
    {
        calibrating = true; started = true;
        const int n = (int) (sr * 0.15), skip = n / 3;
        for (int f = 0; f < kFlavors; ++f)
            for (int i = 0; i <= 10; ++i)
            {
                reset();
                cur = old = f; fade = 0.0;
                gDrive = tDrive = i / 10.0; gFocus = tFocus = gTilt = tTilt = 0.0;
                lpOn = hpOn = tiltOn = false; updateCoefs();
                double sIn = 0.0, sOut = 0.0;
                for (int k = 0; k < n; ++k)
                {
                    const float x = (float) (0.25 * std::sin (2.0 * kPi * 1000.0 * k / sr));
                    float a = x, b = x;
                    process (a, b);
                    if (k >= skip) { sIn += (double) x * x; sOut += (double) a * a; }
                }
                comp[f][i] = std::clamp (std::sqrt (sIn / std::max (sOut, 1e-12)), 0.05, 4.0);
            }
        calibrating = false;
        started = false;   // the first setControl() snaps to the real settings
        reset();
    }

    double sr = 48000.0, smoothCoef = 0.001, fadeStep = 0.001, dcR = 0.999;
    int cur = 0, old = 0, ctr = 0;
    double fade = 0.0;
    bool started = false, calibrating = false, lpOn = false, hpOn = false, tiltOn = false;
    double tDrive = 0.0, gDrive = 0.0, tFocus = 0.0, gFocus = 0.0, tTilt = 0.0, gTilt = 0.0, tapeA = 0.5;
    double vPrev[kFlavors][2] {}, tapeLp[2] {}, dcX[2] {}, dcY[2] {};
    double comp[kFlavors][11] {};
    Biquad lp, hp, tiltLo, tiltHi;
};
inline float dbToLin (float db) { return std::pow (10.f, db / 20.f); }
} // namespace rm::dsp
