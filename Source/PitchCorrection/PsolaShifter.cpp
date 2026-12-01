#include "PsolaShifter.h"
#include <algorithm>

namespace aura
{
void PsolaShifter::prepare (double sampleRate, float minFrequencyHz, float maxFormantFactor)
{
    maxFormant = maxFormantFactor;
    maxPeriod = (float) (sampleRate / minFrequencyHz);
    minPeriod = (float) (sampleRate / 1200.0);
    unvoicedPeriod = (float) (sampleRate * 0.005);
    lookahead = (int) std::ceil (maxPeriod * maxFormant) + 4;
    latency = lookahead + (int) std::ceil (maxPeriod) + 4;

    const int size = latency * 2 + (int) maxPeriod * 4;
    input.setSize (size);
    accum.setSize (size);
    weights.setSize (size);
    reset();
}

void PsolaShifter::reset()
{
    input.clear(); accum.clear(); weights.clear();
    n = 0;
    synthPos = anaMark = 0.0;
}

float PsolaShifter::processSample (float x, float period, float ratio, float formantFactor) noexcept
{
    input.write (n, x);

    const bool voiced = period > 0.0f;
    const float P = voiced ? std::clamp (period, minPeriod, maxPeriod) : unvoicedPeriod;
    const float r = voiced ? std::clamp (ratio, 0.5f, 2.0f) : 1.0f;
    const float f = std::clamp (formantFactor, 0.5f, maxFormant);
    const double Ps = (double) P / r;
    const double limit = (double) (n - lookahead);

    while (synthPos <= limit)
    {
        if (std::abs (synthPos - anaMark) > 4.0 * P) anaMark = synthPos;
        while (anaMark + P <= synthPos) anaMark += P;  // skip grains (pitch up) ...
        while (anaMark > synthPos) anaMark -= P;       // ... or repeat them (pitch down)
        placeGrain (synthPos, anaMark, P, f);
        synthPos += Ps;
    }

    const int64_t o = n - latency;
    const float y = accum.read (o), w = weights.read (o);
    accum.write (o, 0.0f);
    weights.write (o, 0.0f);
    ++n;
    return y / std::max (w, 0.35f);
}

void PsolaShifter::placeGrain (double synthCentre, double anaCentre, float period, float f) noexcept
{
    const auto first = (int64_t) std::ceil (synthCentre - period);
    const auto last = (int64_t) std::floor (synthCentre + period);
    const double invP = 1.0 / period;

    for (int64_t d = first; d <= last; ++d)
    {
        const double k = (double) d - synthCentre;
        const auto w = (float) (0.5 + 0.5 * std::cos (kPi * k * invP));
        if (w <= 0.0f) continue;
        const float s = input.readInterpolated (anaCentre + k * f);
        accum.add (d, s * w);
        weights.add (d, w);
    }
}
} // namespace aura
