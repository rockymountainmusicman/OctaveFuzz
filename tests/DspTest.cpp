// JUCE-free sanity checks for the octave circuit model.
#include "OctaveCircuit.h"
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf ("FAIL: %s\n", msg); ++failures; } } while (0)

static double tone (const std::vector<double>& x, double f, double fs)
{
    double re = 0, im = 0;
    for (size_t n = 0; n < x.size(); ++n)
    {
        const double w = 2.0 * octave::pi * f * (double) n / fs;
        re += x[n] * std::cos (w);
        im -= x[n] * std::sin (w);
    }
    return std::sqrt (re * re + im * im) * 2.0 / (double) x.size();
}

// Runs a sine through the channel; returns the second half of the output.
static std::vector<double> run (octave::ChannelParams p, double f, double amp, double fs)
{
    octave::OctaveChannel ch;
    ch.setTarget (p);
    ch.prepare (fs);
    const int n = (int) fs;                 // 1 second
    std::vector<double> out;
    for (int i = 0; i < n; ++i)
    {
        if (i % 64 == 0) ch.updateCoefficients();
        const double y = ch.process (amp * std::sin (2 * octave::pi * f * i / fs));
        if (i >= n / 2) out.push_back (y);
    }
    return out;
}

int main()
{
    const double fs = 192000.0;

    // 1. DC bias of the rectifier is sensible: diodes pre-biased just below conduction
    {
        const auto b = octave::solveRectifierBias();
        std::printf ("bias A0=%.3f B0=%.3f N0=%.3f\n", b.A0, b.B0, b.N0);
        CHECK (b.N0 > 0.2 && b.N0 < 0.8, "node N0 in 0.2..0.8 V");
        CHECK (b.A0 > b.N0 && b.A0 - b.N0 < 0.5, "D1 forward bias below 0.5 V");
        CHECK (b.B0 > b.N0 && b.B0 - b.N0 < 0.5, "D2 forward bias below 0.5 V");
    }

    // 2. Rectifier is full-wave: a sine in gives mostly 2f out
    {
        octave::Rectifier r;
        r.prepare (octave::solveRectifierBias());
        const double f = 192.0;
        std::vector<double> y;
        for (int i = 0; i < (int) fs; ++i)
        {
            const double v = r.process (1.5 * std::sin (2 * octave::pi * f * i / fs));
            if (i >= (int) fs / 2) y.push_back (v);
        }
        const double f1 = tone (y, f, fs), f2 = tone (y, 2 * f, fs);
        std::printf ("rectifier  f=%.3f  2f=%.3f\n", f1, f2);
        CHECK (f2 > 3.0 * f1, "rectifier output dominated by 2nd harmonic");
    }

    // 3. Whole channel at low drive and moderate level: octave present
    {
        octave::ChannelParams p;
        p.drive = 0.0; p.volume = 1.0;
        const auto y = run (p, 192.0, 0.3, fs);
        const double f1 = tone (y, 192.0, fs), f2 = tone (y, 384.0, fs);
        std::printf ("channel low drive  f=%.4f  2f=%.4f\n", f1, f2);
        CHECK (f2 > 1.5 * f1, "octave dominates at low drive");
    }

    // 4. Silence in -> silence out; output finite and bounded at max drive
    {
        octave::ChannelParams p;
        p.drive = 1.0; p.volume = 1.0;
        const auto z = run (p, 192.0, 0.0, fs);
        double peak0 = 0; for (double v : z) peak0 = std::max (peak0, std::abs (v));
        CHECK (peak0 < 1e-6, "silence stays silent");

        const auto h = run (p, 192.0, 0.5, fs);
        double peak = 0; bool finite = true;
        for (double v : h) { peak = std::max (peak, std::abs (v)); finite = finite && std::isfinite (v); }
        std::printf ("max drive peak = %.3f\n", peak);
        CHECK (finite && peak < 2.0, "bounded at max drive");
    }

    // 5. Volume scales output; bypass passes input
    {
        octave::ChannelParams p;
        p.drive = 0.3;
        p.volume = 0.5;  const auto a = run (p, 192.0, 0.3, fs);
        p.volume = 1.0;  const auto b = run (p, 192.0, 0.3, fs);
        double pa = 0, pb = 0;
        for (double v : a) pa = std::max (pa, std::abs (v));
        for (double v : b) pb = std::max (pb, std::abs (v));
        CHECK (pb > 2.5 * pa, "volume taper: full is >2.5x half");

        p.active = false;
        const auto byp = run (p, 192.0, 0.3, fs);
        CHECK (std::abs (tone (byp, 192.0, fs) - 0.3) < 0.01, "bypass passes input at unity");
    }

    std::printf (failures ? "%d FAILURES\n" : "All DSP tests passed\n", failures);
    return failures ? 1 : 0;
}
