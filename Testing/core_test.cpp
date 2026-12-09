// Headless check of the reverb core: tail level, decay behaviour, stability.
#include "../Source/reverbx/ReverbXCore.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr double kFs = 48000.0;
constexpr int kBlock = 512;

struct Result
{
    bool finite = true;
    float peakEarly = 0.0f;   // 0.03 s .. 1.0 s
    float rmsLate = 0.0f;     // 3.0 s .. 6.0 s
    float peakAbs = 0.0f;
};

Result run (reverbx::Params p, int mode, float decaySeconds)
{
    reverbx::Engine engine;
    engine.prepare (kFs, kBlock);
    p.mode = mode;
    p.decay = decaySeconds;
    p.mix = 1.0f;

    Result res;
    std::vector<float> l (kBlock, 0.0f), r (kBlock, 0.0f);

    // warm up: let the mix smoother settle on the wet signal
    for (int pos = 0; pos < (int) (kFs * 0.5); pos += kBlock)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        engine.process (l.data(), r.data(), kBlock, p);
    }

    double lateEnergy = 0.0;
    long lateCount = 0;

    for (int pos = 0; pos < (int) (kFs * 6.0); pos += kBlock)
    {
        for (int i = 0; i < kBlock; ++i)
        {
            const int n = pos + i;
            const float impulse = (n < 64) ? 0.5f : 0.0f;   // short burst
            l[(size_t) i] = impulse;
            r[(size_t) i] = impulse;
        }

        engine.process (l.data(), r.data(), kBlock, p);

        for (int i = 0; i < kBlock; ++i)
        {
            const int n = pos + i;
            const float a = l[(size_t) i];
            const float b = r[(size_t) i];
            if (! std::isfinite (a) || ! std::isfinite (b)) res.finite = false;
            const float m = std::max (std::fabs (a), std::fabs (b));
            res.peakAbs = std::max (res.peakAbs, m);
            if (n > (int) (kFs * 0.03) && n < (int) kFs)
                res.peakEarly = std::max (res.peakEarly, m);
            if (n > (int) (kFs * 3.0))
            {
                lateEnergy += (double) a * a + (double) b * b;
                lateCount += 2;
            }
        }
    }

    res.rmsLate = lateCount > 0 ? (float) std::sqrt (lateEnergy / (double) lateCount) : 0.0f;
    return res;
}

int check (const char* name, const Result& r, bool wantTail)
{
    bool ok = r.finite && r.peakAbs < 6.0f;
    if (wantTail)
        ok = ok && r.peakEarly > 0.002f && r.peakEarly < 4.0f;
    std::printf ("%-16s finite=%d earlyPeak=%.5f lateRms=%.6f peak=%.4f  %s\n",
                 name, (int) r.finite, (double) r.peakEarly, (double) r.rmsLate,
                 (double) r.peakAbs, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
} // namespace

int main()
{
    int fails = 0;

    reverbx::Params base;
    base.size = 0.7f;
    base.predelayMs = 20.0f;
    base.damp = 0.35f;
    base.lowCutHz = 120.0f;
    base.highCutHz = 12000.0f;
    base.width = 1.0f;

    const char* names[5] = { "room", "plate1", "plate2", "hall", "shimmer" };

    float shortLate = 0.0f, longLate = 0.0f;

    for (int mode = 0; mode < 5; ++mode)
    {
        const Result r = run (base, mode, 3.0f);
        fails += check (names[mode], r, true);
    }

    const Result s = run (base, 3, 0.6f);
    const Result lng = run (base, 3, 8.0f);
    shortLate = s.rmsLate;
    longLate = lng.rmsLate;

    const bool decayOk = (shortLate > 0.0f) && (longLate > shortLate * 1.5f);
    std::printf ("decay-order      short(0.6s)=%.6f long(8s)=%.6f  %s\n",
                 (double) shortLate, (double) longLate, decayOk ? "PASS" : "FAIL");
    fails += decayOk ? 0 : 1;

    reverbx::Params extreme = base;
    extreme.size = 1.0f;
    extreme.damp = 0.0f;
    extreme.shimmer = 1.0f;
    extreme.pulse = 1.0f;
    extreme.pulseHz = 8.0f;
    extreme.ducking = 1.0f;
    extreme.clean = 1.0f;
    extreme.width = 2.0f;
    extreme.output = 12.0f;
    extreme.predelayMs = 500.0f;
    fails += check ("extreme", run (extreme, 4, 20.0f), false);

    reverbx::Params minimum = base;
    minimum.size = 0.0f;
    minimum.mix = 0.0f;
    fails += check ("min-settings", run (minimum, 0, 0.15f), false);

    std::printf ("%s\n", fails == 0 ? "ALL PASS" : "SOME TESTS FAILED");
    return fails == 0 ? 0 : 1;
}
