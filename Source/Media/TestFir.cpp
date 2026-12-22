#include "Media.h"

/*  The test engine (appendix A 5, "engine": "test-fir" in a pack): it stands where a model stands and is nothing but
    a fixed band-split filter for each part, 255 taps with linear phase behind 37 samples of pure delay, put there on
    purpose. Like a model it is right only away from a chunk's edges (inside one chunk it filters from silence), so
    the chunk plan must pad, overlap and remove the delay correctly for the parts to come out right. What each part
    must be for a given input can be computed another way (one plain convolution over the whole input):
    Tests/split_align.py does, and compares sample for sample. No model file, no MLX.

    The bands are the trial's (stem-trial/scripts/stemlib.py, _FIR_BANDS), designed as scipy.signal.firwin designs
    them: a windowed sinc (Hamming), its gain set to one at the middle of its band (at 0 Hz for a low-pass).
*/
namespace media
{
namespace
{
constexpr int firHalf = 127, firExtra = 37;

struct Band { const char* part; double low, high, gain; };   // (low 0: a low-pass)

const std::vector<Band>& bandsOf (const String& role)
{
    static const std::vector<Band> vocals { { "vocals", 300.0, 3400.0, 0.9 } };
    static const std::vector<Band> lead { { "lead", 700.0, 2500.0, 0.8 } };
    static const std::vector<Band> parts { { "bass", 0.0, 180.0, 1.0 }, { "drums", 180.0, 900.0, 0.9 }, { "other", 9000.0, 15000.0, 0.5 },
                                           { "vocals", 5000.0, 9000.0, 0.6 }, { "guitar", 900.0, 2400.0, 0.8 }, { "piano", 2400.0, 5000.0, 0.7 } };
    static const std::vector<Band> kit { { "kick", 0.0, 220.0, 0.95 }, { "snare", 220.0, 380.0, 0.85 }, { "toms", 380.0, 520.0, 0.75 },
                                         { "hh", 700.0, 860.0, 0.65 }, { "ride", 600.0, 700.0, 0.55 }, { "crash", 520.0, 600.0, 0.45 } };

    if (role == "vocals") return vocals;
    if (role == "lead")   return lead;
    if (role == "parts")  return parts;
    if (role == "kit")    return kit;

    fail ("modelDamaged", "the test engine has no stage called " + role);
}

std::vector<double> firwin (double low, double high, double gain)
{
    const auto taps = 2 * firHalf + 1;
    const auto pi = juce::MathConstants<double>::pi;
    const auto left = low <= 0.0 ? 0.0 : low / (0.5 * modelRate), right = high / (0.5 * modelRate);
    auto sinc = [pi] (double x) { return std::abs (x) < 1.0e-12 ? 1.0 : std::sin (pi * x) / (pi * x); };
    std::vector<double> h ((size_t) taps);

    for (int i = 0; i < taps; ++i)
    {
        const auto m = (double) (i - firHalf);
        const auto hamming = 0.54 - 0.46 * std::cos (2.0 * pi * i / (taps - 1));
        h[(size_t) i] = (right * sinc (right * m) - left * sinc (left * m)) * hamming;
    }

    const auto middle = left == 0.0 ? 0.0 : 0.5 * (left + right);
    double at = 0.0;

    for (int i = 0; i < taps; ++i)
        at += h[(size_t) i] * std::cos (pi * (i - firHalf) * middle);

    for (auto& v : h)
        v *= gain / at;

    return h;
}

struct TestFir final : Engine
{
    TestFir (const String& role, int chunkSize)
    {
        chunk = chunkSize;
        delay = firExtra + firHalf;
        marginLeft = firExtra + 2 * firHalf - delay;   // (the filter's reach into the past)
        marginRight = delay;                           // (the samples whose output never arrives)

        for (auto& band : bandsOf (role))
        {
            parts.add (band.part);
            taps.push_back (firwin (band.low, band.high, band.gain));
        }

        work.resize ((size_t) chunk + 2 * (size_t) firHalf);
    }

    void process (const float* const* in, const std::vector<int>& keep, float* const* const* out) override
    {
        const auto length = 2 * firHalf + 1;

        for (int c = 0; c < 2; ++c)
        {
            // (silence before the chunk: the filter starts from nothing, as the comment at the top says)
            std::fill (work.begin(), work.begin() + (length - 1), 0.0);

            for (int i = 0; i < chunk; ++i)
                work[(size_t) (length - 1 + i)] = (double) in[c][i];

            for (size_t k = 0; k < keep.size(); ++k)
            {
                auto& h = taps[(size_t) keep[k]];
                auto* y = out[k][c];

                // out[n] = sum over j of h[j] * in[n - firExtra - j]
                for (int n = 0; n < chunk; ++n)
                {
                    if (n < firExtra)
                    {
                        y[n] = 0.0f;
                        continue;
                    }

                    auto* x = work.data() + (length - 1) + (n - firExtra);
                    double v = 0.0;

                    for (int j = 0; j < length; ++j)
                        v += h[(size_t) j] * x[-j];

                    y[n] = (float) v;
                }
            }
        }
    }

    var facts() const override { return object ({ { "engine", "test-fir" } }); }

    std::vector<std::vector<double>> taps;
    std::vector<double> work;
};
}

int testFirDefaultChunk (const String& role)
{
    return role == "parts" ? 176400 : (role == "kit" ? 130560 : 352800);
}

std::unique_ptr<Engine> makeTestFir (const String& role, int chunk)
{
    if (chunk <= 2 * (firExtra + 2 * firHalf))
        fail ("modelDamaged", "a chunk of " + String (chunk) + " samples is too short for the test engine");

    return std::make_unique<TestFir> (role, chunk);
}
}
