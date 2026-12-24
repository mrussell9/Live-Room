// The arithmetic of the split_* and import_formats checks (Tests/media.py builds this with clang++ and runs it): what
// would take minutes in plain Python. It shares no code with the helper (Source/Media): its own WAV reader, its own
// filter design, and the parts a "test-fir" pack must give are computed here ANOTHER WAY than the helper's: no chunks,
// no window, no padding code, one plain convolution of each filter over the whole input in 64-bit, the delay cut off
// the front (docs/architecture.md, "Importing a song"; the FIR and null modes are left from song splitting, removed 2026-12-23).
//
//   split_ref info <wav>                      rate, channels, frames, format, peak and rms
//   split_ref null <original> <part>...       the parts added up minus the original: peak in dBFS, where, lengths, formats
//   split_ref fir <original> <prefix> <song|vocals> [converted]
//                                             what the thirteen parts of "<prefix> - <Name>.wav" must be for a test-fir
//                                             pack, against what they are: the worst difference of each, in dBFS.
//                                             `converted`: the original is not at 44.1 kHz: the chain is computed on a
//                                             copy brought to 44.1 kHz and back by this file's own converter (a long
//                                             windowed sinc), so the comparison holds only for sound well under 20 kHz
//   split_ref diff <a> <b>                    the difference of two files: peak and rms in dB, and against a's peak
//   split_ref where <a> <b> <block>           the peak of the difference of two files in each block of that many samples, in dB
//   split_ref lag <a> <b> <most>              where the cross-correlation of a and b (both sides added) peaks, within
//                                             +-most samples; its value there and the larger neighbour's share of it
//   split_ref clicks <wav> <half> <at>...     the average of the left channel around each of the given samples
//   split_ref power <wav> <from> <to> ...     the mean power of each stretch [from, to) (all channels)
//   split_ref rate <source> <copy>            the source brought to the copy's rate by this file's own converter,
//                                             against the copy (the first two channels): worst difference in dBFS
//   split_ref make <wav> <rate> <channels> <frames> <kind> <pcm16|pcm24|float32> [seed]
//                                             made-up sound: test (clicks at known samples, the first and the last
//                                             among them, a sweep, noise), smooth (tones and slow swells, nothing above
//                                             15 kHz or a third of the rate, faded at both ends: for comparisons across a rate conversion),
//                                             song (a beat, a bass, chords, a sung-like tone: for the real models),
//                                             noise (steady), silence, dc, square (full scale), loud (beyond full
//                                             scale; float only), sweep (20 Hz to 0.49 of the rate), impulse (one
//                                             sample of 0.5 at a third of the length), sine:<Hz>:<peak>:<degrees>
//
// Prints one JSON object. Exit 0 unless a file could not be read.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using Sound = std::vector<std::vector<double>>;   // [channel][frame]

struct Wav { Sound x; double rate = 0; std::string format; };

static uint32_t u32 (const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24); }
static uint16_t u16 (const unsigned char* p) { return (uint16_t) (p[0] | (p[1] << 8)); }

static Wav readWav (const std::string& path)
{
    FILE* f = std::fopen (path.c_str(), "rb");
    if (f == nullptr) { std::fprintf (stderr, "cannot open %s\n", path.c_str()); std::exit (2); }
    std::vector<unsigned char> all;
    unsigned char buffer[1 << 16];
    for (size_t n; (n = std::fread (buffer, 1, sizeof (buffer), f)) > 0;) all.insert (all.end(), buffer, buffer + n);
    std::fclose (f);
    if (all.size() < 12 || std::memcmp (all.data(), "RIFF", 4) != 0 || std::memcmp (all.data() + 8, "WAVE", 4) != 0)
    { std::fprintf (stderr, "%s is not a RIFF WAVE file\n", path.c_str()); std::exit (2); }
    Wav w;
    int channels = 0, bits = 0, tag = 0;
    for (size_t at = 12; at + 8 <= all.size();)
    {
        const auto size = (size_t) u32 (all.data() + at + 4);
        const auto* body = all.data() + at + 8;
        if (std::memcmp (all.data() + at, "fmt ", 4) == 0)
        {
            tag = u16 (body); channels = u16 (body + 2); w.rate = u32 (body + 4); bits = u16 (body + 14);
            if (tag == 0xfffe && size >= 26) tag = u16 (body + 24);   // (the extensible form names the real one further on)
        }
        else if (std::memcmp (all.data() + at, "data", 4) == 0)
        {
            const auto bytes = std::min (size, all.size() - at - 8), each = (size_t) bits / 8;
            const auto frames = bytes / (each * (size_t) channels);
            w.x.assign ((size_t) channels, std::vector<double> (frames));
            w.format = (tag == 3 ? "float" : "pcm") + std::to_string (bits);
            for (size_t i = 0; i < frames; ++i)
                for (int c = 0; c < channels; ++c)
                {
                    const auto* p = body + (i * (size_t) channels + (size_t) c) * each;
                    double v = 0;
                    if (tag == 3 && bits == 32)      { float s; std::memcpy (&s, p, 4); v = s; }
                    else if (tag == 3 && bits == 64) { std::memcpy (&v, p, 8); }
                    else if (bits == 16)             v = (int16_t) u16 (p) / 32768.0;
                    else if (bits == 24)             v = ((int32_t) ((p[0] << 8) | (p[1] << 16) | ((uint32_t) p[2] << 24)) >> 8) / 8388608.0;
                    else if (bits == 32)             v = (int32_t) u32 (p) / 2147483648.0;
                    else { std::fprintf (stderr, "%s: a sample format this check does not read\n", path.c_str()); std::exit (2); }
                    w.x[(size_t) c][i] = v;
                }
            break;
        }
        at += 8 + size + (size & 1);
    }
    if (w.x.empty()) { std::fprintf (stderr, "%s holds no sound\n", path.c_str()); std::exit (2); }
    return w;
}

static double dB (double v) { return v > 0 ? 20.0 * std::log10 (v) : -999.0; }
static size_t frames (const Sound& s) { return s.empty() ? 0 : s[0].size(); }

static double peakOf (const Sound& s)
{
    double p = 0;
    for (auto& c : s) for (auto v : c) p = std::max (p, std::fabs (v));
    return p;
}

static double rmsOf (const Sound& s)
{
    double sum = 0; size_t n = 0;
    for (auto& c : s) { for (auto v : c) sum += v * v; n += c.size(); }
    return n > 0 ? std::sqrt (sum / (double) n) : 0;
}

//==============================================================================
// the test engine's filters (scipy.signal.firwin's design: a Hamming-windowed sinc, gain one at the band's middle)
static const int firHalf = 127;   // (and 37 samples of delay in front, which the helper must have taken off)
struct Band { const char* part; double low, high, gain; };
static const std::map<std::string, std::vector<Band>> bands {
    { "vocals", { { "vocals", 300.0, 3400.0, 0.9 } } },
    { "lead",   { { "lead", 700.0, 2500.0, 0.8 } } },
    { "parts",  { { "bass", 0.0, 180.0, 1.0 }, { "drums", 180.0, 900.0, 0.9 }, { "other", 9000.0, 15000.0, 0.5 },
                  { "vocals", 5000.0, 9000.0, 0.6 }, { "guitar", 900.0, 2400.0, 0.8 }, { "piano", 2400.0, 5000.0, 0.7 } } },
    { "kit",    { { "kick", 0.0, 220.0, 0.95 }, { "snare", 220.0, 380.0, 0.85 }, { "toms", 380.0, 520.0, 0.75 },
                  { "hh", 700.0, 860.0, 0.65 }, { "ride", 600.0, 700.0, 0.55 }, { "crash", 520.0, 600.0, 0.45 } } } };

static std::vector<double> design (const Band& b)
{
    const int taps = 2 * firHalf + 1;
    const double left = b.low <= 0 ? 0.0 : b.low / 22050.0, right = b.high / 22050.0;
    std::vector<double> h ((size_t) taps);
    for (int i = 0; i < taps; ++i)
    {
        const double m = i - firHalf;
        auto sinc = [] (double x) { return std::fabs (x) < 1e-12 ? 1.0 : std::sin (M_PI * x) / (M_PI * x); };
        h[(size_t) i] = (right * sinc (right * m) - left * sinc (left * m)) * (0.54 - 0.46 * std::cos (2.0 * M_PI * i / (taps - 1)));
    }
    const double middle = left == 0.0 ? 0.0 : 0.5 * (left + right);
    double at = 0;
    for (int i = 0; i < taps; ++i) at += h[(size_t) i] * std::cos (M_PI * (i - firHalf) * middle);
    for (auto& v : h) v *= b.gain / at;
    return h;
}

// One stage of the chain as it must be: each part the input through its filter, in step with the input (the
// engine's delay of firExtra + firHalf samples gone), silence before the first sample and after the last.
static std::map<std::string, Sound> stage (const Sound& x, const std::string& name)
{
    std::map<std::string, Sound> out;
    const auto n = (long) frames (x);
    for (auto& band : bands.at (name))
    {
        const auto h = design (band);
        Sound y (x.size(), std::vector<double> ((size_t) n, 0.0));
        for (size_t c = 0; c < x.size(); ++c)
            for (long i = 0; i < n; ++i)
            {
                double v = 0;
                const long lo = std::max (0L, i - firHalf), hi = std::min (n - 1, i + firHalf);
                for (long j = lo; j <= hi; ++j) v += x[c][(size_t) j] * h[(size_t) (firHalf - (j - i))];
                y[c][(size_t) i] = v;
            }
        out[band.part] = y;
    }
    return out;
}

static Sound minus (Sound a, const Sound& b)
{
    for (size_t c = 0; c < a.size(); ++c) for (size_t i = 0; i < a[c].size(); ++i) a[c][i] -= b[c][i];
    return a;
}

static Sound plus (Sound a, const Sound& b)
{
    for (size_t c = 0; c < a.size(); ++c) for (size_t i = 0; i < a[c].size(); ++i) a[c][i] += b[c][i];
    return a;
}

// This file's own rate converter: a Kaiser-windowed sinc, 96 zero crossings a side, cut off at the lower of the two
// half rates. In step: frame 0 out is frame 0 in. Not the helper's (that is the system's AudioConverter).
static Sound convert (const Sound& x, double from, double to, size_t framesOut)
{
    auto bessel = [] (double v) { double s = 1, t = 1; for (int k = 1; k < 60; ++k) { t *= (v / (2.0 * k)) * (v / (2.0 * k)); s += t; } return s; };
    const double cut = std::min (1.0, to / from), half = 96.0 / cut, beta = 16.0;
    const auto n = (long) frames (x);
    Sound y (x.size(), std::vector<double> (framesOut, 0.0));
    for (size_t m = 0; m < framesOut; ++m)
    {
        const double t = (double) m * from / to;
        const long lo = (long) std::ceil (t - half), hi = (long) std::floor (t + half);
        std::vector<double> w ((size_t) (hi - lo + 1));
        double sum = 0;
        for (long j = lo; j <= hi; ++j)
        {
            const double d = t - (double) j, u = d / half, s = std::fabs (d * cut) < 1e-12 ? 1.0 : std::sin (M_PI * d * cut) / (M_PI * d * cut);
            w[(size_t) (j - lo)] = cut * s * bessel (beta * std::sqrt (std::max (0.0, 1.0 - u * u))) / bessel (beta);
            sum += w[(size_t) (j - lo)];
        }
        for (size_t c = 0; c < x.size(); ++c)
        {
            double v = 0;
            for (long j = std::max (lo, 0L); j <= std::min (hi, n - 1); ++j) v += x[c][(size_t) j] * w[(size_t) (j - lo)];
            y[c][m] = v / sum;
        }
    }
    return y;
}

static const std::vector<std::pair<std::string, std::string>> leaves {
    { "leadVocals", "Lead vocals" }, { "backingVocals", "Backing vocals" }, { "bass", "Bass" }, { "guitar", "Guitar" },
    { "keys", "Keys" }, { "other", "Other" }, { "kick", "Kick" }, { "snare", "Snare" }, { "toms", "Toms" },
    { "hihat", "Hi-hat" }, { "ride", "Ride" }, { "crash", "Crash" }, { "drumRoom", "Drum room" } };

static int fir (const std::string& originalPath, const std::string& prefix, const std::string& karaoke, bool converted)
{
    const auto original = readWav (originalPath);
    const auto n = frames (original.x);
    auto song = original.x;
    size_t n44 = n;
    if (converted)
    {
        n44 = (size_t) std::max (1LL, std::llround ((double) n * 44100.0 / original.rate));
        song = convert (original.x, original.rate, 44100.0, n44);
    }
    const auto vocals = stage (song, "vocals").at ("vocals");
    const auto rest = minus (song, vocals);
    const auto lead = stage (karaoke == "song" ? song : vocals, "lead").at ("lead");
    auto sw = stage (rest, "parts");
    auto kit = stage (sw.at ("drums"), "kit");
    auto six = kit.at ("kick");
    for (auto* k : { "snare", "toms", "hh", "ride", "crash" }) six = plus (six, kit.at (k));
    std::map<std::string, Sound> want {
        { "leadVocals", lead }, { "backingVocals", minus (vocals, lead) }, { "bass", sw.at ("bass") }, { "guitar", sw.at ("guitar") },
        { "keys", sw.at ("piano") }, { "kick", kit.at ("kick") }, { "snare", kit.at ("snare") }, { "toms", kit.at ("toms") },
        { "hihat", kit.at ("hh") }, { "ride", kit.at ("ride") }, { "crash", kit.at ("crash") }, { "drumRoom", minus (sw.at ("drums"), six) } };
    if (converted)
        for (auto& w : want) w.second = convert (w.second, 44100.0, original.rate, n);
    // Other: what is left of the original itself, at its own rate
    auto other = original.x;
    for (auto& w : want) other = minus (other, w.second);
    want["other"] = other;

    std::printf ("{\"frames\": %zu, \"parts\": {", n);
    double worst = -999; std::string worstPart; bool lengths = true; const char* comma = "";
    Sound total (original.x.size(), std::vector<double> (n, 0.0));
    for (auto& leaf : leaves)
    {
        const auto have = readWav (prefix + " - " + leaf.second + ".wav");
        const auto same = frames (have.x) == n && have.x.size() == original.x.size() && have.format == "float32" && have.rate == original.rate;
        lengths = lengths && same;
        double e = 0;
        if (same)
        {
            e = peakOf (minus (have.x, want.at (leaf.first)));
            total = plus (total, have.x);
        }
        std::printf ("%s\"%s\": {\"errorDb\": %.2f, \"peakDb\": %.2f, \"sameShape\": %s}", comma, leaf.first.c_str(), dB (e), dB (peakOf (have.x)), same ? "true" : "false");
        comma = ", ";
        if (dB (e) >= worst) { worst = dB (e); worstPart = leaf.first; }
    }
    std::printf ("}, \"worstDb\": %.2f, \"worstPart\": \"%s\", \"nullDb\": %.2f, \"sameShape\": %s}\n", worst, worstPart.c_str(),
                 lengths ? dB (peakOf (minus (total, original.x))) : 0.0, lengths ? "true" : "false");
    return 0;
}

//==============================================================================
struct Random
{
    explicit Random (uint64_t seed) : state (seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}
    uint64_t next() { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return state; }
    double unit() { return (double) (next() >> 11) / 9007199254740992.0; }          // [0, 1)
    double pm() { return 2.0 * unit() - 1.0; }
    double normal() { double v = 0; for (int i = 0; i < 12; ++i) v += unit(); return v - 6.0; }
    uint64_t state;
};

static Sound make (const std::string& kind, double rate, int channels, long n, uint64_t seed)
{
    Sound x ((size_t) channels, std::vector<double> ((size_t) n, 0.0));
    Random random (seed);
    const double twoPi = 2.0 * M_PI;
    if (kind == "silence") return x;
    for (int c = 0; c < channels; ++c)
    {
        auto& y = x[(size_t) c];
        if (kind == "dc") { for (auto& v : y) v = 0.25; }
        else if (kind == "square") { for (long i = 0; i < n; ++i) y[(size_t) i] = (i / 50 + c) % 2 == 0 ? 1.0 : -1.0; }
        else if (kind == "noise") { for (auto& v : y) v = 0.1 * random.normal(); }
        else if (kind == "loud") { for (long i = 0; i < n; ++i) y[(size_t) i] = 2.5 * std::sin (twoPi * (220.0 + 110.0 * c) * i / rate) + 0.8 * random.pm(); }
        else if (kind == "impulse") { if (n > 0) y[(size_t) (n / 3)] = 0.5; }
        else if (kind == "sweep")
        {
            const double f0 = 20.0, f1 = 0.49 * rate, seconds = (double) n / rate;
            for (long i = 0; i < n; ++i)
            {
                const double t = (double) i / rate;
                y[(size_t) i] = 0.5 * std::sin (twoPi * (f0 * t + 0.5 * (f1 - f0) * t * t / seconds));
            }
        }
        else if (kind.rfind ("sine:", 0) == 0)
        {
            double hz = 1000, peak = 0.5, degrees = 0;
            std::sscanf (kind.c_str(), "sine:%lf:%lf:%lf", &hz, &peak, &degrees);
            for (long i = 0; i < n; ++i) y[(size_t) i] = peak * std::sin (twoPi * hz * i / rate + degrees * M_PI / 180.0);
        }
        else if (kind == "test")
        {
            // a sweep and noise under clicks at irregular samples, the first and the last sample among them
            const double seconds = (double) n / rate, f1 = std::min (18000.0, 0.45 * rate);
            for (long i = 0; i < n; ++i)
            {
                const double t = (double) i / rate;
                y[(size_t) i] = 0.2 * std::sin (twoPi * (30.0 * t + 0.5 * (f1 - 30.0) * t * t / std::max (seconds, 1e-9)) + c) + 0.05 * random.normal();
            }
            if (n > 0) { y[0] += 0.5; y[(size_t) (n - 1)] -= 0.5; }
            for (long at = 977 + 131 * c; at < n; at += 7919 + (long) (random.unit() * 9000.0)) y[(size_t) at] += (random.unit() < 0.5 ? 0.6 : -0.6);
        }
        else if (kind == "smooth")
        {
            struct Tone { double hz, peak, phase, swellHz, swellPhase; };
            std::vector<Tone> tones;
            const double top = std::min (15000.0, 0.34 * rate);   // (well under half of any rate it is made at)
            for (int k = 0; k < 48; ++k)
                tones.push_back ({ 40.0 * std::pow (top / 40.0, (k + random.unit()) / 48.0), 0.03 + 0.03 * random.unit(), twoPi * random.unit(),
                                   0.3 + 2.0 * random.unit(), twoPi * random.unit() });
            const long fade = std::min (n / 2, (long) (0.05 * rate));
            for (long i = 0; i < n; ++i)
            {
                const double t = (double) i / rate;
                double v = 0;
                for (auto& tone : tones) v += tone.peak * (0.6 + 0.4 * std::sin (twoPi * tone.swellHz * t + tone.swellPhase)) * std::sin (twoPi * tone.hz * t + tone.phase);
                const long edge = std::min (i, n - 1 - i);
                y[(size_t) i] = v * (edge < fade ? 0.5 - 0.5 * std::cos (M_PI * (double) edge / (double) fade) : 1.0);
            }
        }
        else if (kind == "song")
        {
            // 112 beats a minute: a kick on every beat, a snare-like burst on two and four, ticks on the half beats,
            // a bass note a beat, a chord of overdriven tones, a sung-like tone with a slow waver. All made up.
            const double beat = 60.0 / 112.0;
            const double bassNotes[] = { 55.0, 55.0, 73.42, 82.41 }, chord[] = { 196.0, 246.94, 293.66 };
            double low = 0;
            for (long i = 0; i < n; ++i)
            {
                const double t = (double) i / rate, inBeat = std::fmod (t, beat), inHalf = std::fmod (t, beat / 2.0);
                const long number = (long) (t / beat);
                const double white = random.pm();
                low += 0.25 * (white - low);
                double v = 0.5 * std::exp (-inBeat * 18.0) * std::sin (twoPi * (48.0 * inBeat + 70.0 * (1.0 - std::exp (-inBeat * 30.0)) / 30.0));
                if (number % 2 == 1) v += 0.35 * std::exp (-inBeat * 22.0) * (low + 0.4 * std::sin (twoPi * 190.0 * inBeat));
                v += 0.08 * std::exp (-inHalf * 90.0) * (white - low);
                const double bass = bassNotes[number % 4];
                v += 0.22 * (std::sin (twoPi * bass * t) + 0.3 * std::sin (twoPi * 2.0 * bass * t)) * std::min (1.0, inBeat * 200.0) * std::exp (-inBeat * 1.5);
                double strings = 0;
                for (double hz : chord) strings += std::sin (twoPi * hz * (1.0 + 0.002 * c) * t) + 0.5 * std::sin (twoPi * 2.0 * hz * t);
                v += 0.10 * std::tanh (1.8 * strings) * ((number / 8) % 2 == 0 ? 1.0 : 0.4);
                const double sung = 330.0 * (1.0 + 0.006 * std::sin (twoPi * 5.2 * t)) * (((number / 4) % 2) ? 1.122 : 1.0);
                double voice = 0;
                for (int h = 1; h <= 8; ++h) voice += std::sin (twoPi * sung * h * t) / (1.0 + 0.6 * std::fabs (sung * h - 800.0) / 400.0) / h;
                v += 0.12 * voice * (0.5 + 0.5 * std::sin (twoPi * t / (beat * 8.0) + (c ? 0.2 : 0.0)));
                y[(size_t) i] = 0.8 * v;
            }
        }
        else { std::fprintf (stderr, "no kind of sound called %s\n", kind.c_str()); std::exit (2); }
    }
    return x;
}

static void writeWav (const std::string& path, const Sound& x, double rate, const std::string& format)
{
    const int bits = format == "pcm16" ? 16 : format == "pcm24" ? 24 : 32, each = bits / 8, channels = (int) x.size();
    const auto n = frames (x);
    std::vector<unsigned char> data (n * (size_t) channels * (size_t) each);
    for (size_t i = 0; i < n; ++i)
        for (int c = 0; c < channels; ++c)
        {
            auto* p = data.data() + (i * (size_t) channels + (size_t) c) * (size_t) each;
            const double v = x[(size_t) c][i];
            if (bits == 32) { const float f = (float) v; std::memcpy (p, &f, 4); }
            else
            {
                const double scale = bits == 16 ? 32767.0 : 8388607.0;
                const auto s = (int32_t) std::lround (std::max (-1.0, std::min (1.0, v)) * scale);
                p[0] = (unsigned char) (s & 0xff); p[1] = (unsigned char) ((s >> 8) & 0xff);
                if (bits == 24) p[2] = (unsigned char) ((s >> 16) & 0xff);
            }
        }
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) { std::fprintf (stderr, "cannot write %s\n", path.c_str()); std::exit (2); }
    auto put32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto put16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); put32 ((uint32_t) (36 + data.size())); std::fwrite ("WAVEfmt ", 1, 8, f); put32 (16);
    put16 (bits == 32 ? 3 : 1); put16 ((uint16_t) channels); put32 ((uint32_t) rate); put32 ((uint32_t) (rate * channels * each));
    put16 ((uint16_t) (channels * each)); put16 ((uint16_t) bits);
    std::fwrite ("data", 1, 4, f); put32 ((uint32_t) data.size());
    if (! data.empty()) std::fwrite (data.data(), 1, data.size(), f);
    std::fclose (f);
}

int main (int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "make" && argc >= 8)
    {
        const double rate = std::atof (argv[3]);
        const auto x = make (argv[6], rate, std::atoi (argv[4]), std::atol (argv[5]), argc > 8 ? (uint64_t) std::atol (argv[8]) : 1);
        writeWav (argv[2], x, rate, argv[7]);
        std::printf ("{\"frames\": %zu, \"peakDb\": %.2f}\n", frames (x), dB (peakOf (x)));
        return 0;
    }
    if (what == "rate" && argc == 4)
    {
        auto source = readWav (argv[2]);
        auto copy = readWav (argv[3]);
        if (source.x.size() > 2) source.x.resize (2);
        const auto same = source.x.size() == copy.x.size();
        const auto mine = source.rate == copy.rate ? source.x : convert (source.x, source.rate, copy.rate, frames (copy.x));
        const auto wanted = (size_t) std::max (1LL, std::llround ((double) frames (source.x) * copy.rate / source.rate));
        std::printf ("{\"sameChannels\": %s, \"frames\": %zu, \"framesWanted\": %zu, \"format\": \"%s\", \"rate\": %.0f, \"errorDb\": %.2f, \"peakDb\": %.2f}\n",
                     same ? "true" : "false", frames (copy.x), wanted, copy.format.c_str(), copy.rate,
                     same && frames (mine) == frames (copy.x) ? dB (peakOf (minus (copy.x, mine))) : 0.0, dB (peakOf (copy.x)));
        return 0;
    }
    if (what == "info" && argc == 3)
    {
        const auto w = readWav (argv[2]);
        std::printf ("{\"rate\": %.0f, \"channels\": %zu, \"frames\": %zu, \"format\": \"%s\", \"peakDb\": %.2f, \"rmsDb\": %.2f, \"peak\": %.9g}\n",
                     w.rate, w.x.size(), frames (w.x), w.format.c_str(), dB (peakOf (w.x)), dB (rmsOf (w.x)), peakOf (w.x));
        return 0;
    }
    if (what == "null" && argc >= 4)
    {
        const auto original = readWav (argv[2]);
        const auto n = frames (original.x);
        Sound total (original.x.size(), std::vector<double> (n, 0.0));
        bool same = true, finite = true;
        for (int i = 3; i < argc; ++i)
        {
            const auto part = readWav (argv[i]);
            if (frames (part.x) != n || part.x.size() != original.x.size() || part.format != "float32" || part.rate != original.rate) { same = false; continue; }
            for (auto& c : part.x) for (auto v : c) finite = finite && std::isfinite (v);
            total = plus (total, part.x);
        }
        const auto rest = minus (total, original.x);
        double peak = 0; size_t at = 0;
        for (auto& c : rest) for (size_t i = 0; i < c.size(); ++i) if (std::fabs (c[i]) > peak) { peak = std::fabs (c[i]); at = i; }
        std::printf ("{\"frames\": %zu, \"channels\": %zu, \"parts\": %d, \"sameShape\": %s, \"finite\": %s, \"nullDb\": %.2f, \"at\": %zu, \"originalPeakDb\": %.2f}\n",
                     n, original.x.size(), argc - 3, same ? "true" : "false", finite ? "true" : "false", same ? dB (peak) : 0.0, at, dB (peakOf (original.x)));
        return 0;
    }
    if (what == "fir" && argc >= 5)
        return fir (argv[2], argv[3], argv[4], argc > 5 && std::string (argv[5]) == "converted");
    if (what == "diff" && argc == 4)
    {
        const auto a = readWav (argv[2]), b = readWav (argv[3]);
        const auto same = frames (a.x) == frames (b.x) && a.x.size() == b.x.size();
        const auto d = same ? minus (a.x, b.x) : Sound();
        std::printf ("{\"sameShape\": %s, \"framesA\": %zu, \"framesB\": %zu, \"peakDb\": %.2f, \"rmsDb\": %.2f, \"peakADb\": %.2f, \"rmsADb\": %.2f, \"againstPeakDb\": %.2f, \"againstRmsDb\": %.2f}\n",
                     same ? "true" : "false", frames (a.x), frames (b.x), same ? dB (peakOf (d)) : 0.0, same ? dB (rmsOf (d)) : 0.0, dB (peakOf (a.x)), dB (rmsOf (a.x)),
                     same && peakOf (a.x) > 0 ? dB (peakOf (d) / peakOf (a.x)) : 0.0, same && rmsOf (a.x) > 0 ? dB (rmsOf (d) / rmsOf (a.x)) : 0.0);
        return 0;
    }
    if (what == "where" && argc == 5)
    {
        const auto a = readWav (argv[2]), b = readWav (argv[3]);
        const auto block = (size_t) std::atol (argv[4]), n = std::min (frames (a.x), frames (b.x));
        std::printf ("{\"block\": %zu, \"peakDb\": [", block);
        for (size_t from = 0; from < n; from += block)
        {
            double peak = 0;
            for (size_t c = 0; c < std::min (a.x.size(), b.x.size()); ++c)
                for (size_t i = from; i < std::min (n, from + block); ++i) peak = std::max (peak, std::fabs (a.x[c][i] - b.x[c][i]));
            std::printf ("%s%.1f", from ? ", " : "", dB (peak));
        }
        std::printf ("]}\n");
        return 0;
    }
    if (what == "lag" && argc == 5)
    {
        const auto a = readWav (argv[2]), b = readWav (argv[3]);
        const long most = std::atol (argv[4]), n = (long) std::min (frames (a.x), frames (b.x));
        std::vector<double> x ((size_t) n, 0.0), y ((size_t) n, 0.0);
        for (auto& c : a.x) for (long i = 0; i < n; ++i) x[(size_t) i] += c[(size_t) i];
        for (auto& c : b.x) for (long i = 0; i < n; ++i) y[(size_t) i] += c[(size_t) i];
        std::vector<double> value ((size_t) (2 * most + 1));
        for (long lag = -most; lag <= most; ++lag)   // (positive: a is late)
        {
            double sum = 0;
            for (long i = std::max (0L, lag); i < std::min (n, n + lag); ++i) sum += x[(size_t) i] * y[(size_t) (i - lag)];
            value[(size_t) (lag + most)] = sum;
        }
        long best = 0;
        for (long lag = -most; lag <= most; ++lag) if (std::fabs (value[(size_t) (lag + most)]) > std::fabs (value[(size_t) (best + most)])) best = lag;
        double xx = 0, yy = 0;
        for (long i = 0; i < n; ++i) { xx += x[(size_t) i] * x[(size_t) i]; yy += y[(size_t) i] * y[(size_t) i]; }
        const double peak = value[(size_t) (best + most)];
        const double near = peak != 0 && std::labs (best) < most ? std::max (value[(size_t) (best + most - 1)], value[(size_t) (best + most + 1)]) / peak : 1.0;
        std::printf ("{\"lag\": %ld, \"correlation\": %.6f, \"neighbour\": %.8f, \"rmsADb\": %.2f}\n", best, xx > 0 && yy > 0 ? peak / std::sqrt (xx * yy) : 0.0, near, dB (rmsOf (a.x)));
        return 0;
    }
    if (what == "clicks" && argc >= 5)
    {
        const auto w = readWav (argv[2]);
        const long half = std::atol (argv[3]), n = (long) frames (w.x);
        std::vector<double> mean ((size_t) (2 * half + 1), 0.0);
        int used = 0;
        for (int i = 4; i < argc; ++i)
        {
            const long at = std::atol (argv[i]);
            if (at - half < 0 || at + half >= n) continue;
            for (long k = -half; k <= half; ++k) mean[(size_t) (k + half)] += w.x[0][(size_t) (at + k)];
            ++used;
        }
        std::printf ("{\"used\": %d, \"mean\": [", used);
        for (size_t k = 0; k < mean.size(); ++k) std::printf ("%s%.9g", k ? ", " : "", used ? mean[k] / used : 0.0);
        std::printf ("]}\n");
        return 0;
    }
    if (what == "power" && argc >= 5)
    {
        const auto w = readWav (argv[2]);
        const long n = (long) frames (w.x);
        std::printf ("{\"frames\": %ld, \"power\": [", n);
        for (int i = 3; i + 1 < argc; i += 2)
        {
            const long from = std::max (0L, std::atol (argv[i])), to = std::min (n, std::atol (argv[i + 1]));
            double sum = 0;
            for (auto& c : w.x) for (long k = from; k < to; ++k) sum += c[(size_t) k] * c[(size_t) k];
            std::printf ("%s%.9g", i > 3 ? ", " : "", to > from ? sum / (double) ((to - from) * (long) w.x.size()) : 0.0);
        }
        std::printf ("]}\n");
        return 0;
    }
    std::fprintf (stderr, "split_ref info|null|fir|diff|lag|clicks|power ... (see the top of Tests/split_ref.cpp)\n");
    return 2;
}
