#include "Media.h"

/*  Loudness and peak of a file, measured as it goes by. Nothing here changes the sound: the app uses the figures to
    choose a starting level for an imported song (appendix A 3, "Loudness").

    Integrated loudness, ITU-R BS.1770-4: each channel through the K-weighting (a high shelf, then a high-pass; the
    two filters are made for the file's own rate from the standard's analogue form), the mean square of 400 ms blocks
    that overlap by 75 %, blocks under -70 LUFS left out, then blocks more than 10 LU under the mean of the rest left
    out. One or two channels, each counted fully (so a mono file reads 3 dB under the same sound on both sides, as
    the standard has it).

    True peak, the standard's annex 2: the largest value of the sound between its samples, estimated by four times
    oversampling (twice from 96 kHz, none from 192 kHz). Never under the plain sample peak.
*/
namespace media
{
namespace
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    double run (double x)
    {
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

Biquad shelf (double rate)
{
    const double f0 = 1681.974450955533, gain = 3.999843853973347, q = 0.7071752369554196;
    const auto k = std::tan (juce::MathConstants<double>::pi * f0 / rate);
    const auto vh = std::pow (10.0, gain / 20.0), vb = std::pow (vh, 0.4996667741545416);
    const auto a0 = 1.0 + k / q + k * k;
    Biquad f;
    f.b0 = (vh + vb * k / q + k * k) / a0;
    f.b1 = 2.0 * (k * k - vh) / a0;
    f.b2 = (vh - vb * k / q + k * k) / a0;
    f.a1 = 2.0 * (k * k - 1.0) / a0;
    f.a2 = (1.0 - k / q + k * k) / a0;
    return f;
}

Biquad highPass (double rate)
{
    const double f0 = 38.13547087602444, q = 0.5003270373238773;
    const auto k = std::tan (juce::MathConstants<double>::pi * f0 / rate);
    const auto a0 = 1.0 + k / q + k * k;
    Biquad f;
    f.b0 = 1.0;
    f.b1 = -2.0;
    f.b2 = 1.0;
    f.a1 = 2.0 * (k * k - 1.0) / a0;
    f.a2 = (1.0 - k / q + k * k) / a0;
    return f;
}

double bessel0 (double x)
{
    double sum = 1.0, term = 1.0;

    for (int k = 1; k < 40; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }

    return sum;
}
}

struct Meter::Impl
{
    static constexpr int tapsEach = 16;   // (taps of the oversampling filter for each new sample)

    Impl (double r, int ch) : rate (r), channels (ch), tenth (juce::jmax (1, juce::roundToInt (r * 0.1)))
    {
        for (int c = 0; c < ch; ++c)
        {
            shelves.push_back (shelf (r));
            highs.push_back (highPass (r));
        }

        over = r < 96000.0 ? 4 : (r < 192000.0 ? 2 : 1);

        if (over > 1)
        {
            // a low-pass at the file's own half rate, windowed (Kaiser, beta 9), cut into `over` phases
            const auto length = over * tapsEach;
            const auto centre = 0.5 * (length - 1);
            phases.assign ((size_t) over, std::vector<double> ((size_t) tapsEach));

            for (int i = 0; i < length; ++i)
            {
                const auto t = (i - centre) / over;
                const auto sinc = std::abs (t) < 1.0e-12 ? 1.0 : std::sin (juce::MathConstants<double>::pi * t) / (juce::MathConstants<double>::pi * t);
                const auto w = (i - centre) / centre;
                const auto window = bessel0 (9.0 * std::sqrt (juce::jmax (0.0, 1.0 - w * w))) / bessel0 (9.0);
                phases[(size_t) (i % over)][(size_t) (i / over)] = sinc * window;
            }

            for (auto& p : phases)   // (each phase passes a steady level unchanged)
            {
                double sum = 0.0;

                for (auto v : p) sum += v;
                for (auto& v : p) v /= sum;
            }

            history.assign ((size_t) ch, std::vector<double> ((size_t) tapsEach, 0.0));
        }
    }

    void add (const float* const* data, int frames)
    {
        for (int c = 0; c < channels; ++c)
        {
            auto& s = shelves[(size_t) c];
            auto& h = highs[(size_t) c];
            auto* x = data[c];

            // (the block sums of all channels are added together: every channel counts 1)
            for (int i = 0; i < frames; ++i)
            {
                const auto v = (double) x[i];
                peak = juce::jmax (peak, std::abs (v));
                const auto k = h.run (s.run (v));

                if (c == 0)
                    pending.push_back (k * k);
                else
                    pending[(size_t) i] += k * k;
            }

            if (over > 1)
            {
                auto& past = history[(size_t) c];

                for (int i = 0; i < frames; ++i)
                {
                    std::memmove (past.data(), past.data() + 1, sizeof (double) * (size_t) (tapsEach - 1));
                    past[(size_t) tapsEach - 1] = (double) x[i];

                    for (auto& p : phases)
                    {
                        double y = 0.0;

                        for (int k = 0; k < tapsEach; ++k)
                            y += p[(size_t) k] * past[(size_t) (tapsEach - 1 - k)];

                        truePeak = juce::jmax (truePeak, std::abs (y));
                    }
                }
            }
        }

        for (auto v : pending)
        {
            tenthSum += v;

            if (++inTenth == tenth)
            {
                tenths.push_back (tenthSum / tenth);
                tenthSum = 0.0;
                inTenth = 0;
            }
        }

        pending.clear();
    }

    double lufs() const
    {
        std::vector<double> blocks;

        for (size_t i = 0; i + 4 <= tenths.size(); ++i)
            blocks.push_back (0.25 * (tenths[i] + tenths[i + 1] + tenths[i + 2] + tenths[i + 3]));

        auto meanAbove = [&blocks] (double gate)
        {
            double sum = 0.0;
            int count = 0;

            for (auto z : blocks)
            {
                if (z > 0.0 && -0.691 + 10.0 * std::log10 (z) > gate)
                {
                    sum += z;
                    ++count;
                }
            }

            return count > 0 ? sum / count : 0.0;
        };

        const auto first = meanAbove (-70.0);

        if (first <= 0.0)
            return -std::numeric_limits<double>::infinity();

        const auto second = meanAbove (juce::jmax (-70.0, -0.691 + 10.0 * std::log10 (first) - 10.0));
        return second > 0.0 ? -0.691 + 10.0 * std::log10 (second) : -std::numeric_limits<double>::infinity();
    }

    double rate;
    int channels, tenth, over = 1, inTenth = 0;
    double tenthSum = 0.0, peak = 0.0, truePeak = 0.0;
    std::vector<Biquad> shelves, highs;
    std::vector<double> pending, tenths;
    std::vector<std::vector<double>> phases, history;
};

Meter::Meter (double rate, int channels) : impl (new Impl (rate, channels)) {}
Meter::~Meter() = default;

void Meter::add (const float* const* data, int frames)
{
    if (frames > 0)
        impl->add (data, frames);
}

var Meter::result() const
{
    return object ({ { "lufs", numberOrNull (impl->lufs()) },
                     { "truePeakDb", decibels (juce::jmax (impl->peak, impl->truePeak)) },
                     { "peakDb", decibels (impl->peak) } });
}
}
