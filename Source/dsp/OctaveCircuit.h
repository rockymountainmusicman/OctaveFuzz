#pragma once
// ---------------------------------------------------------------------------
//  OctaveCircuit.h  -  model of a classic 4-transistor octave-up fuzz
//
//  JUCE-free so it can be unit-tested with a plain compiler.
//  Signal path (see docs/circuit-notes.md):
//
//    input HPF/LPF -> Q1/Q2 gain stage (DRIVE) -> asymmetric transistor clip
//      -> C6 coupling HPF -> Q3 phase splitter (clip)
//      -> two diodes into R17 = full-wave rectifier (the octave)
//      -> C10 / C11 / C12 coupling, VOLUME, Q4 buffer
//
//  That is the Songbird voice, where all the fuzz comes before the octave. The Velvet and Hornet voices put
//  the clipping diodes after the rectifier instead (see backEndStage and docs/circuit-notes.md), so the octave survives high
//  drive. Octave, Tone and Scoop work on all three; at their defaults the Songbird voice is the original model, unchanged.
//
//  Everything is double precision in "volts" (1.0 = 1 V). The gain stage, its clip and the rectifier run at
//  four times the host rate inside (Oversampled4x): the rectifier generates a lot of high harmonics.
// ---------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cmath>
#include "Adaa.h"

namespace octave
{
constexpr double pi = 3.14159265358979323846;

// ------------------------------- parts list --------------------------------
namespace parts
{
    // input network
    constexpr double R1 = 2.2e6, R3 = 820.0e3, R4 = 680.0e3;
    constexpr double C2 = 10.0e-9, C3 = 470.0e-12;
    constexpr double sourceZ = 20.0e3;            // assumed pickup/cable impedance against C3

    // coupling into the phase splitter
    constexpr double R9 = 39.0e3, R11 = 470.0e3, R12 = 330.0e3, C6 = 10.0e-9;

    // phase splitter bias + rectifier
    constexpr double R15 = 2.2e6, R16 = 820.0e3, R17 = 100.0e3;
    constexpr double C10 = 10.0e-9;
    constexpr double Vc0 = 6.65;                  // Q3 collector DC (estimated)
    constexpr double Ve0 = 2.35;                  // Q3 emitter DC   (estimated)

    // output
    constexpr double P2 = 1.0e6;
    constexpr double C11 = 10.0e-9, R18 = 2.2e6, R19 = 2.2e6;
    constexpr double C12 = 100.0e-9, R21 = 150.0e3;

    // 1N4148 (SPICE defaults)
    constexpr double diodeIs = 2.52e-9;
    constexpr double diodeN  = 1.752;
    constexpr double thermalV = 0.02585;
}

// --------------------------------- filters ---------------------------------
struct OnePole
{
    double b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;

    void setHighpass (double fc, double fs)
    {
        const double k = std::tan (pi * fc / fs);
        b0 = 1.0 / (1.0 + k); b1 = -b0; a1 = (k - 1.0) / (1.0 + k);
    }
    void setLowpass (double fc, double fs)
    {
        const double k = std::tan (pi * fc / fs);
        b0 = k / (1.0 + k); b1 = b0; a1 = (k - 1.0) / (1.0 + k);
    }
    void reset() { x1 = y1 = 0.0; }
    double process (double x)
    {
        const double y = b0 * x + b1 * x1 - a1 * y1;
        x1 = x; y1 = y;
        return y;
    }
};

// second-order band-pass, 0 dB at the centre
struct BandPass
{
    double b0 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    void setBandpass (double fc, double q, double fs)
    {
        const double w = 2.0 * pi * fc / fs, alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
        b0 = alpha / a0; a1 = -2.0 * std::cos (w) / a0; a2 = (1.0 - alpha) / a0;
    }
    void reset() { x1 = x2 = y1 = y2 = 0.0; }
    double process (double x)
    {
        const double y = b0 * (x - x2) - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

inline double rcCorner (double r, double c) { return 1.0 / (2.0 * pi * r * c); }

// Asymmetric soft clip: different headroom for positive and negative swings.
inline double asymClip (double x, double posLimit, double negLimit)
{
    return x >= 0.0 ? posLimit * std::tanh (x / posLimit)
                    : negLimit * std::tanh (x / negLimit);
}

// ------------------------------ rectifier ----------------------------------
// D1 and D2 both feed node N, which has R17 to ground. The phase splitter
// gives A = A0 - s (collector, inverted) and B = B0 + s (emitter). R15/R16
// pre-bias both diodes to just below conduction, which is what lets small
// signals through. Bias values come from solving the DC network.
struct RectifierBias { double A0 = 0.8, B0 = 0.8, N0 = 0.45; };

inline double solveAnodeBias (double vSupply, double rBias, double n0)
{
    using namespace parts;
    const double nVt = diodeN * thermalV;
    double lo = n0, hi = vSupply;
    for (int i = 0; i < 80; ++i)
    {
        const double mid = 0.5 * (lo + hi);
        const double iR = (vSupply - mid) / rBias;
        const double iD = diodeIs * (std::exp (std::min ((mid - n0) / nVt, 40.0)) - 1.0);
        if (iD > iR) hi = mid; else lo = mid;
    }
    return 0.5 * (lo + hi);
}

inline RectifierBias solveRectifierBias()
{
    using namespace parts;
    RectifierBias b;
    double n0 = 0.4;
    for (int it = 0; it < 80; ++it)
    {
        b.A0 = solveAnodeBias (Vc0, R15, n0);
        b.B0 = solveAnodeBias (Ve0, R16, n0);
        const double i1 = (Vc0 - b.A0) / R15, i2 = (Ve0 - b.B0) / R16;
        n0 += 0.5 * ((i1 + i2) * R17 - n0);
    }
    b.N0 = n0;
    return b;
}

class Rectifier
{
public:
    void prepare (const RectifierBias& b) { bias = b; v = b.N0; }
    void reset() { v = bias.N0; }
    const RectifierBias& getBias() const { return bias; }

    double process (double s)
    {
        using namespace parts;
        const double nVt = diodeN * thermalV;
        const double A = bias.A0 - s, B = bias.B0 + s;

        for (int it = 0; it < 24; ++it)
        {
            const double e1 = std::exp (std::clamp ((A - v) / nVt, -40.0, 40.0));
            const double e2 = std::exp (std::clamp ((B - v) / nVt, -40.0, 40.0));
            const double f  = diodeIs * (e1 - 1.0) + diodeIs * (e2 - 1.0) - v / R17;
            const double df = -diodeIs / nVt * (e1 + e2) - 1.0 / R17;
            const double dv = std::clamp (-f / df, -0.5, 0.5);
            v += dv;
            if (std::abs (dv) < 1.0e-9) break;
        }
        return v;
    }

private:
    RectifierBias bias;
    double v = 0.45;
};

// The rectifier's curve (output above its resting point, for every input swing), solved from the same circuit
// equation; the ADAA table below (shared by all channels) holds it together with Q3's clip.
inline double rectifierCurve (double s, const RectifierBias& b)
{
    using namespace parts;
    const double nVt = diodeN * thermalV;
    const double A = b.A0 - s, B = b.B0 + s;
    double v = b.N0;
    for (int it = 0; it < 200; ++it)
    {
        const double e1 = std::exp (std::clamp ((A - v) / nVt, -60.0, 60.0));
        const double e2 = std::exp (std::clamp ((B - v) / nVt, -60.0, 60.0));
        const double f  = diodeIs * (e1 - 1.0) + diodeIs * (e2 - 1.0) - v / R17;
        const double df = -diodeIs / nVt * (e1 + e2) - 1.0 / R17;
        const double dv = std::clamp (-f / df, -0.5, 0.5);
        v += dv;
        if (std::abs (dv) < 1.0e-13) break;
    }
    return v - b.N0;
}

inline const ufx::adaa::TableCurve& splitterAndRectifierTable()
{
    static const ufx::adaa::TableCurve t = []
    {
        const RectifierBias b = solveRectifierBias();
        // Q3's clip and the rectifier together, as one curve: ADAA on the pair avoids the aliasing the clip would
        // otherwise hand to the rectifier
        ufx::adaa::TableCurve c; c.build ([&] (double v) { return rectifierCurve (asymClip (v, 1.75, 2.3), b); }, 64.0, 0.05, 4096); return c;
    }();
    return t;
}

// ------------------------------- 4x oversampling ---------------------------
// The octave stage alone runs at four times the host rate. A full-wave rectifier doubles every frequency it is fed,
// and the tones feeding it are already squared off by Q1/Q2, so what it makes reaches far past Nyquist; ADAA cannot
// keep that from folding back the way it can for a plain clipper. Two 2x stages of polyphase IIR half-band filters
// (pairs of all-pass chains): no reported latency, a few samples of delay at the very top only, flat to 20 kHz
// within 1e-9 dB and about -99 dB in the stop band.
struct HalfBand
{
    static constexpr int kMax = 8;
    std::array<double, kMax> a {};
    int n = 0;
    struct Chain { std::array<double, kMax / 2> x1 {}, y1 {}; };
    Chain c0, c1;
    double prevOdd = 0.0;

    template <size_t N> void set (const std::array<double, N>& coefs) { n = (int) N; for (size_t i = 0; i < N; ++i) a[i] = coefs[i]; }
    void reset() { c0 = {}; c1 = {}; prevOdd = 0.0; }

    // the all-pass chain made of every second coefficient, from 'first'
    double run (Chain& c, int first, double x)
    {
        for (int i = first, k = 0; i < n; i += 2, ++k)
        {
            const double y = a[(size_t) i] * (x - c.y1[(size_t) k]) + c.x1[(size_t) k];
            c.x1[(size_t) k] = x; c.y1[(size_t) k] = y; x = y;
        }
        return x;
    }
    // one sample in, two out (at twice the rate)
    void up (double x, double& even, double& odd) { even = run (c0, 0, x); odd = run (c1, 1, x); }
    // two samples in (at twice the rate), one out
    double down (double even, double odd)
    {
        const double y = 0.5 * (run (c0, 0, even) + run (c1, 1, prevOdd));
        prevOdd = odd;
        return y;
    }
};

class Oversampled4x
{
public:
    Oversampled4x()
    {
        static constexpr std::array<double, 8> k1 { 0.040633460924, 0.150505129023, 0.300757055992, 0.460774504961,
                                                    0.609524314896, 0.738503841119, 0.849223810392, 0.949742783705 };
        static constexpr std::array<double, 4> k2 { 0.068833225195, 0.252219560295, 0.505996957989, 0.813394666607 };
        up1.set (k1); dn1.set (k1); up2.set (k2); dn2.set (k2);
    }
    void reset() { up1.reset(); dn1.reset(); up2.reset(); dn2.reset(); }

    template <class Fn> double process (double x, Fn&& f)
    {
        double e, o, u[4];
        up1.up (x, e, o);
        up2.up (e, u[0], u[1]);              // the second stage runs on the 2x stream, in time order
        up2.up (o, u[2], u[3]);
        for (double& v : u) v = f (v);
        const double d0 = dn2.down (u[0], u[1]);
        const double d1 = dn2.down (u[2], u[3]);
        return dn1.down (d0, d1);
    }

private:
    HalfBand up1, dn1, up2, dn2;
};

// ---------------------------- the other two voices --------------------------
enum Voice { songbird = 0, velvet = 1, hornet = 2, numVoices = 3 };

// What sets a clip-after-the-octave voice apart. The structure is the one early-1970s octave fuzzes share (gain stage, splitter, rectifier,
// more gain, diodes to ground); the values are chosen by measurement, not taken from a parts list.
struct VoiceSpec
{
    double preDb, preDriveDb;       // gain into the rectifier at Drive 0, and what Drive adds
    double inHp, preLp;             // Hz: bass cut and treble cut before the rectifier, which decide how clean the octave is
    double leak;                    // rectifier imbalance: how much of the played note stays in with the octave
    double midHp;                   // Hz: coupling between the rectifier and the clipping stage
    double postDb, postDriveDb;     // gain into the clipping diodes
    double clipPos, clipNeg;        // V
    double postLp;                  // Hz
    double levelDb, levelDriveDb;   // makes Volume 7 about as loud as bypass, at any Drive
};

inline const VoiceSpec& voiceSpec (int voice)
{
    static const VoiceSpec velvetSpec { 12.0,  3.0, 60.0, 900.0, 0.06, 90.0, 4.0, 34.0, 0.30, 0.30, 6500.0, -3.0, 9.0 };
    static const VoiceSpec hornetSpec { 14.0, 8.0, 45.0, 2200.0, 0.14, 40.0, 7.0, 33.0, 0.26, 0.34, 5200.0, -3.0, 4.5 };
    return voice == hornet ? hornetSpec : velvetSpec;
}

// Germanium-style rectifier: almost no dead zone, so the octave lasts further into the decay than with D1/D2 above.
// The round bottom is 50 mV wide. 'leak' adds back some of the un-rectified note.
inline double germaniumRectifier (double v, double leak)
{
    constexpr double e = 0.05;
    return std::sqrt (v * v + e * e) - e + leak * v;
}

inline const ufx::adaa::TableCurve& germaniumTable (int voice)
{
    auto make = [] (int which)
    {
        const double leak = voiceSpec (which).leak;
        ufx::adaa::TableCurve c;
        c.build ([leak] (double v) { return germaniumRectifier (asymClip (v, 2.0, 2.0), leak); }, 64.0, 0.05, 4096);
        return c;
    };
    static const ufx::adaa::TableCurve velvetTable = make (velvet), hornetTable = make (hornet);
    return voice == hornet ? hornetTable : velvetTable;
}

// ------------------------------- the effect --------------------------------
struct ChannelParams
{
    int    voice = songbird;
    double octave = 1.0;                             // 0 = plain fuzz, 1 = full octave
    double tone = 0.5;                               // 0 dark, 0.5 flat, 1 bright
    bool   scoop = false;                            // mids cut around 1 kHz
    double drive = 0.3, volume = 0.7, blend = 0.0;   // 0..1
    double inGain = 1.0, outGain = 1.0;              // linear, applied to FS audio
    bool   active = true;
};

class OctaveChannel
{
public:
    void prepare (double sampleRate)
    {
        using namespace parts;
        fs = sampleRate;

        const double rBase = 1.0 / (1.0 / R3 + 1.0 / R4);               // C1 grounds the supply side
        const double rIn   = 1.0 / (1.0 / R1 + 1.0 / rBase);
        inHP.setHighpass (rcCorner (rIn, C2), fs);                       // ~50 Hz
        inLP.setLowpass  (rcCorner (sourceZ, C3), fs);                   // ~17 kHz
        stageLP.setLowpass (9000.0, 4.0 * fs);                           // gain-stage bandwidth (at the 4x rate)
        c6HP.setHighpass (rcCorner (R9 + 1.0 / (1.0 / R11 + 1.0 / R12), C6), 4.0 * fs);   // ~68 Hz (at the 4x rate)

        c10HP.setHighpass (rcCorner (P2, C10), fs);                      // ~16 Hz
        c11HP.setHighpass (rcCorner (1.0 / (1.0 / R18 + 1.0 / R19), C11), fs);      // ~14 Hz
        c12HP.setHighpass (rcCorner (R21, C12), fs);                     // ~11 Hz

        toneLow.setLowpass (250.0, fs);
        toneHigh.setHighpass (1500.0, fs);
        scoopBP.setBandpass (1000.0, 0.6, fs);
        voice = target.voice;
        setVoiceFilters();
        fade = 1.0;
        fadeStep = 1.0 / (0.005 * fs);

        rectifier.prepare (solveRectifierBias());
        // The gain stage's clip keeps ADAA's gentle top-end roll-off (no compensator): it is followed by the stage's own
        // 9 kHz bandwidth limit anyway, and leaving it out measured 4 dB less aliasing. The last curve is compensated,
        // so the pedal's top end stays as it was.
        clipQ12.compensate = false;
        reset();
        current = target;
        scoopMix = target.scoop ? 1.0 : 0.0;
        bypassMix = target.active ? 1.0 : 0.0;
        refresh();
    }

    void reset()
    {
        inHP.reset(); inLP.reset(); stageLP.reset(); c6HP.reset();
        c10HP.reset(); c11HP.reset(); c12HP.reset(); rectifier.reset();
        os4.reset();
        clipQ12.reset(); octave.reset(); plainQ3.reset();
        vInHP.reset(); vPreLP.reset(); vMidHP.reset(); vPostLP.reset();
        germanium.reset(); plainPre.reset(); diodes.reset();
        toneLow.reset(); toneHigh.reset(); scoopBP.reset();
    }

    void setTarget (const ChannelParams& p) { target = p; }

    // call every ~16 samples
    void updateCoefficients()
    {
        const double s = 0.2;
        current.drive   += (target.drive   - current.drive)   * s;
        current.volume  += (target.volume  - current.volume)  * s;
        current.blend   += (target.blend   - current.blend)   * s;
        current.inGain  += (target.inGain  - current.inGain)  * s;
        current.outGain += (target.outGain - current.outGain) * s;
        current.octave  += (target.octave  - current.octave)  * s;
        if (std::abs (target.octave - current.octave) < 1.0e-5) current.octave = target.octave;
        current.tone    += (target.tone    - current.tone)    * s;
        scoopMix        += ((target.scoop ? 1.0 : 0.0) - scoopMix) * s;
        bypassMix       += ((target.active ? 1.0 : 0.0) - bypassMix) * s;
        refresh();
    }

    // x: audio in full-scale units. Returns audio in full-scale units.
    // The two transistor clips and the rectifier are alias-suppressed with second-order ADAA (Adaa.h), so the circuit
    // runs at the host rate.
    double process (double x)
    {
        // a new voice: fade the effect out, change over, fade back in (5 ms each way)
        if (voice != target.voice)
        {
            fade -= fadeStep;
            if (fade <= 0.0) { fade = 0.0; voice = target.voice; reset(); setVoiceFilters(); refresh(); }
        }
        else if (fade < 1.0) fade = std::min (1.0, fade + fadeStep);

        // map FS to volts (roughly guitar level), then through the circuit
        const double v = inLP.process (inHP.process (x * 0.5 * current.inGain));
        const double n = voice == songbird ? songbirdStage (v) : backEndStage (v);

        // C10 -> VOLUME -> C11 -> Q4 buffer -> C12
        double w = c12HP.process (c11HP.process (c10HP.process (n)));
        w *= current.volume * current.volume;

        // Tone: a shelf below 250 Hz against one above 1.5 kHz; nothing at all in the middle. Scoop: 12 dB out at 1 kHz.
        const double low = toneLow.process (w), high = toneHigh.process (w);
        w += (lowGain - 1.0) * low + (highGain - 1.0) * high;
        w -= 0.75 * scoopMix * scoopBP.process (w);

        // Output Trim covers the dry signal too
        const double wet = (fade * w * 0.4 + current.blend * x) * current.outGain;
        return bypassMix * wet + (1.0 - bypassMix) * x;
    }

private:
    double songbirdStage (double v)
    {
        // Q1/Q2 gain stage and its asymmetric clip (asymClip (v, 2.0, 3.0)), the stage's bandwidth, C6, then Q3 and
        // the rectifier: run at four times the host rate (see Oversampled4x), each curve still with ADAA there
        const double g = gainLin, oct = current.octave;
        const bool plainToo = oct < 1.0;
        if (plainToo && ! plainWasOn) plainQ3.reset();
        plainWasOn = plainToo;
        return os4.process (v, [this, g, oct, plainToo] (double s)
        {
            s = clipQ12.process (s * g);
            s = stageLP.process (s);
            s = c6HP.process (s);
            // Q3 phase splitter (limited headroom, asymmetric: asymClip (v, 1.75, 2.3)), then the diodes + R17, a
            // full-wave rectifier (rectifier.process (s) - N0): one alias-suppressed curve for the two
            const double full = octave.process (s);
            // Octave down: the splitter's plain output takes over (0.5: a whole wave is much louder than a folded one)
            return plainToo ? oct * full + (1.0 - oct) * 0.5 * plainQ3.process (s) : full;
        });
    }

    // Velvet and Hornet: gain, splitter and rectifier first, then the clipping diodes
    double backEndStage (double v)
    {
        const double pre = preGain, post = postGain, oct = current.octave;
        return backLevel * os4.process (v, [this, pre, post, oct] (double s)
        {
            s = vPreLP.process (vInHP.process (s * pre));
            const double full = germanium.process (s), plain = plainPre.process (s);
            s = vMidHP.process (oct * full + (1.0 - oct) * plain);
            return vPostLP.process (diodes.process (s * post));
        });
    }

    void setVoiceFilters()
    {
        if (voice == songbird) return;
        const VoiceSpec& c = voiceSpec (voice);
        vInHP.setHighpass (c.inHp, 4.0 * fs);
        vPreLP.setLowpass (c.preLp, 4.0 * fs);
        vMidHP.setHighpass (c.midHp, 4.0 * fs);
        vPostLP.setLowpass (c.postLp, 4.0 * fs);
        germanium.curve = { &germaniumTable (voice) };
        diodes.curve = { c.clipPos, c.clipNeg };
        germanium.reset(); plainPre.reset(); diodes.reset();
    }

    void refresh()
    {
        auto lin = [] (double db) { return std::pow (10.0, db / 20.0); };
        gainLin = lin (12.0 + 44.0 * current.drive);   // +12..+56 dB
        const double t = 2.0 * current.tone - 1.0;
        lowGain  = lin (-7.0 * t);
        highGain = lin (t < 0.0 ? 15.0 * t : 11.0 * t);
        if (voice != songbird)
        {
            const VoiceSpec& c = voiceSpec (voice);
            preGain   = lin (c.preDb + c.preDriveDb * current.drive);
            postGain  = lin (c.postDb + c.postDriveDb * current.drive);
            backLevel = lin (c.levelDb + c.levelDriveDb * (1.0 - current.drive) * (1.0 - current.drive));
        }
    }

    double fs = 48000.0;
    ChannelParams target, current;
    double bypassMix = 1.0, gainLin = 10.0;
    int    voice = songbird;                          // the one running (the target's takes over once faded out)
    double fade = 1.0, fadeStep = 0.0, scoopMix = 0.0;
    double lowGain = 1.0, highGain = 1.0, preGain = 1.0, postGain = 1.0, backLevel = 1.0;
    bool   plainWasOn = false;
    OnePole inHP, inLP, stageLP, c6HP, c10HP, c11HP, c12HP;
    Rectifier rectifier;                             // the plain rectifier (kept for the tests)
    ufx::adaa::Shaper<ufx::adaa::AsymSoftLimit> clipQ12 { { 2.0, 3.0 } };
    ufx::adaa::Shaper<ufx::adaa::TableRef> octave { { &splitterAndRectifierTable() } };
    ufx::adaa::Shaper<ufx::adaa::AsymSoftLimit> plainQ3 { { 1.75, 2.3 } };
    Oversampled4x os4;

    OnePole vInHP, vPreLP, vMidHP, vPostLP, toneLow, toneHigh;
    ufx::adaa::Shaper<ufx::adaa::TableRef> germanium { { &germaniumTable (velvet) } };
    ufx::adaa::Shaper<ufx::adaa::AsymSoftLimit> plainPre { { 2.0, 2.0 } }, diodes { { 0.3, 0.3 } };
    BandPass scoopBP;
};

} // namespace octave
