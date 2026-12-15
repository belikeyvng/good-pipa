// PipaEngine.h - Good Pipa DSP core (header-only, real-time safe: no allocation while playing)
//
//   pluck -> [string A + string B (two vibration directions)] x 8 string channels
//                      |                         \__ one-way sympathetic "twin" strings (open A D E A)
//                      + strike / finger-thump bursts
//                      v
//                 soundboard (bank of resonators) -> output
//
// Settings marked PLACEHOLDER are physics-based first guesses to be calibrated against
// real pipa recordings.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pipa {

constexpr double kPi = 3.14159265358979323846;

struct Rng {
    uint32_t s;
    explicit Rng (uint32_t seed = 12345u) : s (seed) {}
    float uniform() { s = s * 1664525u + 1013904223u; return (s >> 8) * (1.0f / 16777216.0f); }
    float bipolar() { return uniform() * 2.0f - 1.0f; }
    float gauss()   { float u = uniform() + uniform() + uniform() + uniform(); return (u - 2.0f) * 1.7320508f; }
};

inline double clampd (double x, double lo, double hi) { return std::min (hi, std::max (lo, x)); }
inline double midiToHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

// ------------------------------------------------------------------ loop-filter design
inline double onePoleMag (double a, double w)
{
    return (1.0 - a) / std::sqrt (1.0 - 2.0 * a * std::cos (w) + a * a);
}

struct LoopDesign { double g; double a; };

// Gain g and damping pole a so the string decays in t60Low seconds at the fundamental and faster
// at high frequencies:  T60(f) = t60Low / (1 + (f/fc)^2)
inline LoopDesign designLoop (double sr, double f0, double t60Low, double fc)
{
    auto G = [&] (double f) {
        double t60 = t60Low / (1.0 + (f / fc) * (f / fc));
        return std::pow (10.0, -3.0 / (f0 * t60));
    };
    double fh = std::min (std::max (3200.0, 3.0 * f0), 0.45 * sr);
    double w0 = 2.0 * kPi * f0 / sr, wh = 2.0 * kPi * fh / sr;
    double wanted = G (fh) / G (f0);
    double lo = 0.0, hi = 0.97;
    for (int i = 0; i < 24; ++i)
    {
        double mid = 0.5 * (lo + hi);
        double r = onePoleMag (mid, wh) / onePoleMag (mid, w0);
        if (r > wanted) lo = mid; else hi = mid;
    }
    LoopDesign d;
    d.a = 0.5 * (lo + hi);
    d.g = std::min (0.99995, G (f0) / onePoleMag (d.a, w0));
    return d;
}

inline double loopPhaseDelay (double a, double c, int nAP, double w)
{
    using C = std::complex<double>;
    C z1 = std::polar (1.0, -w);
    C H = (1.0 - a) / (C (1.0) - a * z1);
    C A = (C (c) + z1) / (C (1.0) + c * z1);
    double ph = std::arg (H) + nAP * std::arg (A);
    return -ph / w;
}

// ------------------------------------------------------------------ string loop
class Waveguide
{
public:
    static constexpr int kMaxAP = 8;

    void prepare (double sampleRate, double lowestFreq)
    {
        sr_ = sampleRate;
        uint32_t need = (uint32_t) (sampleRate / lowestFreq) + 16, size = 1;
        while (size < need) size <<= 1;
        buf_.assign (size, 0.0f);
        mask_ = size - 1;
        w_ = 0; lp_ = 0.0f; lastY_ = 0.0f; relGain_ = 1.0f;
        for (int k = 0; k < kMaxAP; ++k) x1_[k] = y1_[k] = 0.0f;
    }

    void setTuning (double f0, double t60, double fc, double disp, int nAP)
    {
        f0_ = f0;
        LoopDesign d = designLoop (sr_, f0, t60, fc);
        g_ = (float) d.g;
        a_ = (float) d.a;
        c_ = (float) disp;
        nAP_ = std::min (nAP, kMaxAP);
        comp_ = loopPhaseDelay (a_, c_, nAP_, 2.0 * kPi * f0 / sr_);
    }

    // Fret/bridge contact: when the string swings wider than `thresh` its effective length
    // shortens by up to `amount` samples per unit of excess amplitude.
    void setBuzz (double thresh, double amount) { buzzTh_ = (float) thresh; buzzK_ = (float) amount; }
    void setRelease (float perTripGain) { relGain_ = perTripGain; }

    // a finger / nail touching the string: everything vibrating loses energy (k = 1 keeps all)
    void scaleState (float k)
    {
        for (auto& s : buf_) s *= k;
        lp_ *= k; lastY_ *= k;
        for (int i = 0; i < kMaxAP; ++i) { x1_[i] *= k; y1_[i] *= k; }
    }

    float tick (float in, double mod)
    {
        double D = sr_ / (f0_ * mod) - comp_;
        D -= buzzK_ * std::max (0.0f, std::fabs (lastY_) - buzzTh_);
        D = clampd (D, 2.0, (double) mask_ - 4.0);
        float r = readLagrange (D);

        lp_ = (1.0f - a_) * r + a_ * lp_;
        float y = g_ * relGain_ * lp_;

        for (int k = 0; k < nAP_; ++k)
        {
            float yo = c_ * y + x1_[k] - c_ * y1_[k];
            x1_[k] = y; y1_[k] = yo; y = yo;
        }

        lastY_ = y;
        buf_[w_ & mask_] = y + in;
        ++w_;
        return y;
    }

private:
    float readLagrange (double D) const
    {
        int iD = (int) D;
        double t = D - iD;
        float sm1 = buf_[(w_ - (uint32_t) (iD - 1)) & mask_];
        float s0  = buf_[(w_ - (uint32_t) (iD    )) & mask_];
        float s1  = buf_[(w_ - (uint32_t) (iD + 1)) & mask_];
        float s2  = buf_[(w_ - (uint32_t) (iD + 2)) & mask_];
        double hm1 = -t * (t - 1.0) * (t - 2.0) / 6.0;
        double h0  = (t + 1.0) * (t - 1.0) * (t - 2.0) / 2.0;
        double h1  = -(t + 1.0) * t * (t - 2.0) / 2.0;
        double h2  = (t + 1.0) * t * (t - 1.0) / 6.0;
        return (float) (hm1 * sm1 + h0 * s0 + h1 * s1 + h2 * s2);
    }

    double sr_ = 48000.0, f0_ = 220.0, comp_ = 0.0;
    std::vector<float> buf_;
    uint32_t mask_ = 0, w_ = 0;
    float g_ = 0.99f, a_ = 0.3f, c_ = -0.1f, lp_ = 0.0f, relGain_ = 1.0f;
    int nAP_ = 3;
    float x1_[kMaxAP] = {}, y1_[kMaxAP] = {};
    float buzzTh_ = 1.0e9f, buzzK_ = 0.0f, lastY_ = 0.0f;
};

// ------------------------------------------------------------------ settings
struct SoundParams   // everything the front panel can change (knob values, real units)
{
    float brightness = 0.70f, twang = 0.55f, metal = 0.70f, pick = 0.75f, strike = 0.60f;
    float thin = 0.60f, resonance = 0.40f, soundboard = 0.45f, sympathetic = 0.25f, hall = 0.0f;
    float sustain = 1.0f;       // x natural decay time
    float pluckPos = 0.13f;     // fraction of string length from the bridge
    float release = 0.35f;      // seconds to damp after key-up
    float tremRate = 14.0f;     // Hz
    float slideMs = 400.0f;
    float human = 0.5f;
    float outputDb = 0.0f;
};

struct StringParams
{
    double metal = 0.7, fcMul = 1.0, t60Base = 2.6, tensionMod = 0.012;
    double buzzThresh = 0.20, buzzAmount = 0.5;
    double detuneCents = 0.3;        // 2nd vibration direction: small detune = narrow, focused sound
    double secondT60Ratio = 1.9;

    double t60For (double f) const { return clampd (t60Base * std::pow (220.0 / f, 0.4), 0.8, 8.0); }
    double fc() const              { return (900.0 + 2600.0 * metal) * fcMul; }
    double dispersion() const      { return -0.10 - 0.12 * metal; }
    int sections() const           { return metal > 0.7 ? 4 : 3; }
};

// one stroke
struct Pluck
{
    double freq = 220.0, velocity = 0.7, pluckPos = 0.13, nailHardness = 0.75, edge = 0.6;
    double brightness = 0.7, strike = 0.4, secondGain = 0.28, squeak = 0.008;
    double t60Scale = 1.0, fcScale = 1.0;       // < 1 = muted / harmonic character
    double dampSame = 0.70, dampOther = 0.15;   // how much of the old vibration survives
    double vibDepth = 0.0, vibRate = 5.5, vibStart = 0.5;   // finger vibrato (semitones, Hz, s)
    int pathCount = 0;
    float pathT[8] = {}, pathS[8] = {};         // pitch path: (seconds since pluck, semitones)
    void addPath (float t, float s) { if (pathCount < 8) { pathT[pathCount] = t; pathS[pathCount] = s; ++pathCount; } }
};

// ------------------------------------------------------------------ one string (2 polarisations)
class StringChannel
{
public:
    static constexpr int kExcSlots = 4, kExcMax = 4096;

    void prepare (double sr, uint32_t seed)
    {
        sr_ = sr;
        A_.prepare (sr, 40.0);
        B_.prepare (sr, 40.0);
        rng_ = Rng (seed);
        for (auto& e : exc_) e.on = false;
        act_ = 0.0; grace_ = 0; cur_ = base_;
    }

    void setParams (const StringParams& sp) { sp_ = sp; applyPitch (cur_); }
    void setBend (double semis) { if (std::fabs (semis - bend_) > 1.0e-4) { bend_ = semis; bendDirty_ = true; } }

    double baseHz() const { return base_; }
    bool ringing() const  { return act_ > 1.0e-7; }
    bool active() const   { return grace_ > 0 || act_ > 1.0e-10; }
    double level() const  { return act_; }
    double pathValue() const { return pathVal_; }

    void damp (float k) { A_.scaleState (k); B_.scaleState (k); act_ *= (double) k * k; }

    void release (double seconds)
    {
        float g = (float) std::pow (10.0, -3.0 / (std::max (cur_, 20.0) * std::max (seconds, 0.02)));
        A_.setRelease (g); B_.setRelease (g);
    }

    void pluck (const Pluck& p)
    {
        t60Scale_ = p.t60Scale; fcScale_ = p.fcScale;
        base_ = p.freq;
        A_.setRelease (1.0f); B_.setRelease (1.0f);
        A_.setBuzz (sp_.buzzThresh, sp_.buzzAmount);
        B_.setBuzz (sp_.buzzThresh, sp_.buzzAmount);

        pathCount_ = std::min (p.pathCount, 8);
        for (int i = 0; i < pathCount_; ++i) { pathT_[i] = p.pathT[i]; pathS_[i] = p.pathS[i]; }
        pathActive_ = pathCount_ > 0;
        vibDepth_ = p.vibDepth; vibRate_ = p.vibRate; vibStart_ = p.vibStart;
        vibActive_ = p.vibDepth > 0.0;
        squeak_ = p.squeak; squeakLevel_ = 0.0; slopeSm_ = 0.0; lastSemis_ = 0.0;
        n_ = 0;
        pathVal_ = pathCount_ > 0 ? (double) pathS_[0] : 0.0;
        applyPitch (base_ * std::pow (2.0, (pathVal_ + bend_) / 12.0));

        int slot = 0;                                   // free excitation slot, else oldest
        for (int i = 0; i < kExcSlots; ++i) if (! exc_[i].on) { slot = i; break; }
        buildExcitation (p, exc_[slot]);
        grace_ = (int) (2.5 * sr_ / std::max (p.freq, 40.0)) + exc_[slot].len + 128;
    }

    // glide the string to a new pitch (relative to its base) without re-plucking
    void glideTo (double targetSemis, double seconds)
    {
        pathCount_ = 2;
        pathT_[0] = 0.0f; pathS_[0] = (float) pathVal_;
        pathT_[1] = (float) std::max (seconds, 0.004); pathS_[1] = (float) targetSemis;
        n_ = 0; pathActive_ = true; lastSemis_ = pathVal_;
        grace_ = std::max (grace_, (int) (seconds * sr_) + 256);
    }

    void softExcite (const Pluck& p)               // hammer-on / pull-off tap
    {
        int slot = 0;
        for (int i = 0; i < kExcSlots; ++i) if (! exc_[i].on) { slot = i; break; }
        buildExcitation (p, exc_[slot]);
        grace_ = std::max (grace_, exc_[slot].len + 256);
    }

    float tick()
    {
        if ((n_ & 31) == 0 && (pathActive_ || vibActive_ || bendDirty_)) updatePitch();
        ++n_;
        if (grace_ > 0) --grace_;

        float exA = 0.0f, exB = 0.0f;
        for (auto& e : exc_)
            if (e.on)
            {
                float v = e.data[e.pos++];
                exA += v; exB += v * e.gB;
                if (e.pos >= e.len) e.on = false;
            }

        float sq = 0.0f;
        if (squeakLevel_ > 0.0 && squeak_ > 0.0)
        {
            float nz = rng_.bipolar();
            sq = (nz - prevNoise_) * (float) (squeak_ * squeakLevel_);
            prevNoise_ = nz;
        }

        double mod = 1.0 + sp_.tensionMod * powA_;
        float yA = A_.tick (exA + sq, mod);
        float yB = B_.tick (exB + sq * 0.5f, mod);
        powA_ = std::max ((double) yA * yA, powA_ * 0.9993);
        act_  = std::max ((double) yA * yA + (double) yB * yB, act_ * 0.9993);
        return yA + yB;
    }

private:
    struct Exc { float data[kExcMax]; int len = 0, pos = 0; float gB = 0.28f; bool on = false; };

    void applyPitch (double f)
    {
        cur_ = f;
        double t60 = clampd (sp_.t60For (f) * t60Scale_, 0.06, 12.0);
        double fc = sp_.fc() * fcScale_;
        double detune = std::pow (2.0, sp_.detuneCents / 1200.0);
        A_.setTuning (f, t60, fc, sp_.dispersion(), sp_.sections());
        B_.setTuning (f * detune, t60 * sp_.secondT60Ratio, fc, sp_.dispersion(), sp_.sections());
    }

    double pathSemis (double t) const
    {
        if (pathCount_ == 0) return 0.0;
        if (t <= pathT_[0]) return pathS_[0];
        if (t >= pathT_[pathCount_ - 1]) return pathS_[pathCount_ - 1];
        for (int i = 1; i < pathCount_; ++i)
            if (t <= pathT_[i])
            {
                double u = (t - pathT_[i - 1]) / std::max (1.0e-6, (double) (pathT_[i] - pathT_[i - 1]));
                double s = u * u * (3.0 - 2.0 * u);
                return pathS_[i - 1] + s * (pathS_[i] - pathS_[i - 1]);
            }
        return pathS_[pathCount_ - 1];
    }

    void updatePitch()
    {
        double t = n_ / sr_;
        double semis = pathCount_ > 0 ? pathSemis (t) : 0.0;
        if (pathCount_ > 0 && t >= pathT_[pathCount_ - 1]) pathActive_ = false;
        pathVal_ = semis;
        double vib = 0.0;
        if (vibActive_ && t > vibStart_)
        {
            double u = t - vibStart_;
            vib = vibDepth_ * std::min (1.0, u / 0.45) * std::sin (2.0 * kPi * vibRate_ * u);
        }
        applyPitch (base_ * std::pow (2.0, (semis + vib + bend_) / 12.0));

        // squeak = sustained movement in one direction (a finger sliding); smoothing cancels vibrato
        double slope = (semis - lastSemis_) / (32.0 / sr_);
        lastSemis_ = semis;
        slopeSm_ += 0.006 * (slope - slopeSm_);
        squeakLevel_ = clampd ((std::fabs (slopeSm_) - 2.5) / 3.0, 0.0, 1.0);
        if (! pathActive_) { squeakLevel_ = 0.0; slopeSm_ = 0.0; }
        bendDirty_ = false;
    }

    // nail pull-and-release: slow rise, fast fall (the fast edge = sharp, metallic bite),
    // pluck-position comb and bright scrape noise
    void buildExcitation (const Pluck& p, Exc& e)
    {
        double v = clampd (p.velocity, 0.02, 1.0);
        double widthMs = (1.4 - 0.95 * v * p.nailHardness) * (1.45 - 0.7 * clampd (p.brightness, 0.0, 1.0));
        int Lr = std::max (6, (int) (0.85 * widthMs * 1e-3 * sr_));
        double fallFrac = 0.5 - 0.44 * clampd (p.edge, 0.0, 1.0) * (0.5 + 0.5 * v);
        int Lf = std::max (2, (int) (Lr * fallFrac));
        int Ln = (int) (0.004 * sr_);
        int baseLen = std::min (std::max (Lr + Lf, Ln), kExcMax / 2);
        std::fill (scratch_, scratch_ + baseLen, 0.0f);
        for (int i = 0; i < Lr && i < baseLen; ++i)
            scratch_[i] += (float) (v * 0.5 * (1.0 - std::cos (kPi * i / Lr)));
        for (int j = 0; j < Lf && Lr + j < baseLen; ++j)
            scratch_[Lr + j] += (float) (v * 0.5 * (1.0 + std::cos (kPi * j / Lf)));
        float prev = 0.0f;
        double scrape = 0.10 * std::pow (v, 1.5) * (0.6 + 0.8 * p.edge);
        for (int i = 0; i < Ln && i < baseLen; ++i)
        {
            float nz = rng_.bipolar();
            scratch_[i] += (nz - prev) * (float) (scrape * std::exp (-i / (0.0012 * sr_)));
            prev = nz;
        }
        int m = std::max (1, (int) std::lround (p.pluckPos * sr_ / std::max (p.freq, 40.0)));
        int total = std::min (baseLen + m + 4, kExcMax);
        for (int i = 0; i < total; ++i)
        {
            float a = i < baseLen ? scratch_[i] : 0.0f;
            float b = (i >= m && i - m < baseLen) ? scratch_[i - m] : 0.0f;
            e.data[i] = a - b;
        }
        e.len = total; e.pos = 0; e.gB = (float) p.secondGain; e.on = true;
    }

    double sr_ = 48000.0, base_ = 220.0, cur_ = 220.0, bend_ = 0.0;
    double powA_ = 0.0, act_ = 0.0, pathVal_ = 0.0, lastSemis_ = 0.0, slopeSm_ = 0.0;
    double squeak_ = 0.0, squeakLevel_ = 0.0, t60Scale_ = 1.0, fcScale_ = 1.0;
    double vibDepth_ = 0.0, vibRate_ = 5.5, vibStart_ = 0.5;
    int pathCount_ = 0, grace_ = 0;
    float pathT_[8] = {}, pathS_[8] = {};
    bool pathActive_ = false, vibActive_ = false, bendDirty_ = false;
    size_t n_ = 0;
    float prevNoise_ = 0.0f;
    StringParams sp_;
    Waveguide A_, B_;
    Rng rng_;
    Exc exc_[kExcSlots];
    float scratch_[kExcMax];
};

// ------------------------------------------------------------------ soundboard
class Body
{
public:
    void prepare (double sr) { sr_ = sr; hpX_ = hpY_ = 0.0f; configure (0.6, 0.4, 0.45); }

    // thin: 0..1 removes low-mid boom; resonance: how long the wood rings; amount: soundboard level
    void configure (double thin, double resonance, double amount)
    {
        struct Mode { double f, q, g; };
        static const Mode modes[kModes] = {   // PLACEHOLDER fingerprint, to be measured on a real pipa
            {105, 6, 0.55}, {175, 10, 0.40}, {250, 12, 0.45}, {330, 14, 0.35}, {445, 16, 0.35},
            {600, 18, 0.28}, {780, 20, 0.25}, {1000, 22, 0.22}, {1350, 25, 0.18}, {1800, 28, 0.15},
            {2500, 30, 0.10}, {3400, 30, 0.08}, {4500, 35, 0.09}, {6000, 35, 0.07}, {7800, 40, 0.05}};
        double qScale = 0.6 + 1.2 * resonance, wetScale = 0.25 + 1.5 * amount;
        for (int i = 0; i < kModes; ++i)
        {
            const Mode& m = modes[i];
            double w0 = 2.0 * kPi * std::min (m.f, 0.45 * sr_) / sr_;
            double alpha = std::sin (w0) / (2.0 * m.q * qScale), a0 = 1.0 + alpha;
            Biquad& b = bq_[i];
            b.b0 = (float) (alpha / a0); b.b2 = (float) (-alpha / a0);
            b.a1 = (float) (-2.0 * std::cos (w0) / a0); b.a2 = (float) ((1.0 - alpha) / a0);
            double lowScale = m.f < 450.0 ? 1.0 - 0.8 * thin : (m.f < 900.0 ? 1.0 - 0.4 * thin : 1.0);
            b.gain = (float) (m.g * lowScale * wetScale);
        }
        hpR_ = (float) std::exp (-2.0 * kPi * (20.0 + 120.0 * thin) / sr_);
    }

    float tick (float x)
    {
        float wet = 0.0f;
        for (auto& b : bq_)
        {
            float y = b.b0 * x + b.z1;
            b.z1 = b.z2 - b.a1 * y;
            b.z2 = b.b2 * x - b.a2 * y;
            wet += b.gain * y;
        }
        float o = 0.45f * x + wet;
        float y = o - hpX_ + hpR_ * hpY_;
        hpX_ = o; hpY_ = y;
        return y;
    }

private:
    static constexpr int kModes = 15;
    struct Biquad { float b0 = 0, b2 = 0, a1 = 0, a2 = 0, gain = 0, z1 = 0, z2 = 0; };
    Biquad bq_[kModes];
    double sr_ = 48000.0;
    float hpX_ = 0, hpY_ = 0, hpR_ = 0.99f;
};

// ------------------------------------------------------------------ the instrument
class PipaInstrument
{
public:
    static constexpr int kCh = 8, kLanes = 4, kBurst = 16, kBurstMax = 4096;

    static int laneFor (int midi)    // highest open string (A2 D3 E3 A3) at or below the note
    {
        int s = 0;
        for (int i = 0; i < kLanes; ++i) if (kOpenMidi[i] <= midi) s = i;
        return s;
    }
    static bool isOpen (int midi) { for (int i = 0; i < kLanes; ++i) if (kOpenMidi[i] == midi) return true; return false; }

    void prepare (double sr)
    {
        sr_ = sr;
        rng_ = Rng (4242u);
        for (int i = 0; i < kCh; ++i)
        {
            ch_[i].prepare (sr, 1000u + 77u * (uint32_t) i);
            midi_[i] = -1; held_[i] = false; lane_[i] = i % kLanes; age_[i] = 0;
        }
        for (int l = 0; l < kLanes; ++l) { twin_[l].prepare (sr, 40.0); }
        for (auto& b : bursts_) b.on = false;
        body_.prepare (sr);
        setSound (SoundParams());
    }

    void setSound (const SoundParams& s)
    {
        sound_ = s;
        StringParams sp;
        sp.metal = s.metal;
        sp.fcMul = 0.45 + 0.9 * s.brightness;
        sp.t60Base = 2.6 * s.sustain;
        sp.tensionMod = 0.022 * s.twang;
        sp.buzzAmount = 0.9 * s.twang;
        sp_ = sp;
        for (auto& c : ch_) c.setParams (sp_);
        for (int l = 0; l < kLanes; ++l) tuneTwin (l, midiToHz (kOpenMidi[l]));
        sympK_ = 0.048f * s.sympathetic;
        body_.configure (s.thin, s.resonance, s.soundboard);
    }

    void setBend (double semis) { for (auto& c : ch_) c.setBend (semis); }

    int trigger (int midi, const Pluck& p)
    {
        int lane = laneFor (midi);
        int ch = findChannel (midi, lane);
        StringChannel& c = ch_[ch];
        if (c.ringing())
            c.damp ((float) (midi_[ch] == midi ? p.dampSame : p.dampOther));
        c.pluck (p);
        twin_[lane].scaleState (0.2f);
        tuneTwin (lane, p.freq);
        midi_[ch] = midi; held_[ch] = true; lane_[ch] = lane; age_[ch] = ++clock_;
        if (p.strike > 0.0) addBurst (buildStrike (p));
        return ch;
    }

    // hammer-on / pull-off / glissando on an already sounding string
    void changePitch (int ch, int newMidi, double newFreq, double glideSec, const Pluck* tap)
    {
        StringChannel& c = ch_[ch];
        double target = 12.0 * std::log2 (newFreq / c.baseHz());
        c.glideTo (target, glideSec);
        if (tap) c.softExcite (*tap);
        midi_[ch] = newMidi; lane_[ch] = laneFor (newMidi); age_[ch] = ++clock_;
    }

    void noteOff (int ch, double releaseSec)
    {
        if (ch < 0 || ch >= kCh) return;
        ch_[ch].release (releaseSec);
        held_[ch] = false;
        const int lane = lane_[ch];
        for (int i = 0; i < kCh; ++i) if (held_[i] && lane_[i] == lane) return;
        tuneTwin (lane, midiToHz (kOpenMidi[lane]));
    }

    void thump (double level) { addBurst (buildThump (level)); }

    float laneLevel (int lane) const
    {
        double m = 0.0;
        for (int i = 0; i < kCh; ++i) if (lane_[i] == lane) m = std::max (m, ch_[i].level());
        return (float) std::sqrt (m);
    }

    float tick()
    {
        float outs[kCh], sum = 0.0f, matched[kLanes] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (int i = 0; i < kCh; ++i)
        {
            outs[i] = ch_[i].active() ? ch_[i].tick() : 0.0f;
            sum += outs[i];
            matched[lane_[i]] += outs[i];     // a string never excites its own sympathetic twin
        }
        float x = sum;
        for (int l = 0; l < kLanes; ++l)
            x += twin_[l].tick (sympK_ * (sum - matched[l]), 1.0);   // twins ring when OTHER strings excite them

        for (auto& b : bursts_)
            if (b.on)
            {
                x += b.data[b.pos++];
                if (b.pos >= b.len) b.on = false;
            }
        return body_.tick (x);
    }

private:
    struct Burst { float data[kBurstMax]; int len = 0, pos = 0; bool on = false; };

    int findChannel (int midi, int lane)
    {
        for (int i = 0; i < kCh; ++i) if (midi_[i] == midi) return i;                   // re-pluck a live string
        int best = -1; double bl = 1e30;
        for (int i = 0; i < kCh; ++i)                                                  // free string in this lane
            if (! held_[i] && lane_[i] == lane && ch_[i].level() < bl) { bl = ch_[i].level(); best = i; }
        if (best >= 0) return best;
        for (int i = 0; i < kCh; ++i)                                                  // any free string
            if (! held_[i] && ch_[i].level() < bl) { bl = ch_[i].level(); best = i; }
        if (best >= 0) return best;
        int oldest = 0;                                                                // steal the oldest
        for (int i = 1; i < kCh; ++i) if (age_[i] < age_[oldest]) oldest = i;
        return oldest;
    }

    void tuneTwin (int l, double f)
    {
        twin_[l].setTuning (f, sp_.t60For (f) * 1.2, sp_.fc(), sp_.dispersion(), sp_.sections());
    }

    void addBurst (const Burst& b)
    {
        int slot = 0;
        for (int i = 0; i < kBurst; ++i) if (! bursts_[i].on) { slot = i; break; }
        std::memcpy (bursts_[slot].data, b.data, sizeof (float) * (size_t) b.len);
        bursts_[slot].len = b.len; bursts_[slot].pos = 0; bursts_[slot].on = true;
    }

    // soundboard knock: a few short, damped, wood-like resonances + a snap of noise
    const Burst& buildStrike (const Pluck& p)
    {
        double v = clampd (p.velocity, 0.02, 1.0);
        double level = p.strike * std::pow (v, 1.3) * 0.35;
        static const double fr[4] = {900.0, 1500.0, 2300.0, 3300.0};
        static const double tau[4] = {0.005, 0.004, 0.003, 0.0025};
        static const double am[4] = {1.0, 0.8, 0.6, 0.4};
        int L = std::min (kBurstMax, (int) (0.03 * sr_));
        double f[4], ph[4];
        for (int k = 0; k < 4; ++k) { f[k] = fr[k] * (1.0 + 0.06 * rng_.gauss()); ph[k] = 2 * kPi * rng_.uniform(); }
        float prev = 0.0f;
        for (int i = 0; i < L; ++i)
        {
            double t = i / sr_, s = 0.0;
            for (int k = 0; k < 4; ++k) s += am[k] * std::sin (2 * kPi * f[k] * t + ph[k]) * std::exp (-t / tau[k]);
            float nz = rng_.bipolar();
            s += 0.6 * (nz - prev) * std::exp (-t / 0.0008);
            prev = nz;
            tmp_.data[i] = (float) (level * s);
        }
        tmp_.len = L;
        return tmp_;
    }

    const Burst& buildThump (double level)
    {
        int L = std::min (kBurstMax, (int) (0.02 * sr_));
        float lp = 0.0f;
        for (int i = 0; i < L; ++i)
        {
            lp += 0.15f * (rng_.bipolar() - lp);
            tmp_.data[i] = (float) (level * 1.2 * lp * std::exp (-i / (0.006 * sr_)));
        }
        tmp_.len = L;
        return tmp_;
    }

    static constexpr int kOpenMidi[kLanes] = {45, 50, 52, 57};   // A2 D3 E3 A3

    double sr_ = 48000.0;
    float sympK_ = 0.012f;
    uint32_t clock_ = 0;
    Rng rng_;
    SoundParams sound_;
    StringParams sp_;
    StringChannel ch_[kCh];
    int midi_[kCh], lane_[kCh];
    bool held_[kCh];
    uint32_t age_[kCh];
    Waveguide twin_[kLanes];
    Body body_;
    Burst bursts_[kBurst];
    Burst tmp_;
};

}  // namespace pipa
