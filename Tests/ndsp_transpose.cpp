// Tests/ndsp_transpose.py builds and runs this: how much delay does a Neural DSP plugin's Transpose add, and does it hold
// still while a note rings? The plugin (a VST3) is loaded with JUCE's own host classes, prepared at 48 kHz in pieces of 64
// samples, and fed made-up signals as fast as it will go. No audio device is opened, nothing is played, Live Room is not
// involved. The plugin is made as neutral as it will go (every section off that has an on/off, the gate off) and every
// figure is also given against the same plugin at Transpose 0, which takes out what the rest of the chain adds.
//
//   ndsp_transpose <plugin.vst3> <out folder>      one JSON line per figure on stdout; WAVs of the riff in the folder
//   ndsp_transpose <plugin.vst3> <out folder> list  lists the parameters and what Transpose's values read as, then stops
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <random>
using namespace juce;

static constexpr double FS = 48000.0;
static constexpr int BLK = 64;
typedef std::vector<float> Sig;

static std::unique_ptr<AudioPluginInstance> load (const String& path)
{
    AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat());
    OwnedArray<PluginDescription> d; VST3PluginFormat f; f.findAllTypesForFile (d, path);
    if (d.isEmpty()) { fprintf (stderr, "no plugin in %s\n", path.toRawUTF8()); exit (2); }
    String err; auto p = fm.createPluginInstance (*d[0], FS, BLK, err);
    if (p == nullptr) { fprintf (stderr, "did not load: %s\n", err.toRawUTF8()); exit (2); }
    p->setPlayConfigDetails (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels(), FS, BLK);
    p->prepareToPlay (FS, BLK);
    return p;
}
static AudioProcessorParameter* findParam (AudioPluginInstance& p, const String& name)
{
    for (auto* q : p.getParameters()) if (q->getName (64) == name) return q;
    return nullptr;
}
static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

// Which normalised value reads as "<st> st": the plugin's own text says so (found by scanning: the text is round (24 v - 12),
// so the value is (st + 12) / 24), and this checks it does.
static double transposeValue (AudioProcessorParameter& t, int st)
{
    const double v = (st + 12) / 24.0; const String want = (st > 0 ? "+" : "") + String (st) + " st";
    const String got = t.getText ((float) v, 32).trim();
    return (got == want || (st > 0 && got == String (st) + " st") || (st == 0 && got == "0 st")) ? v : -1.0;
}

struct Rig
{
    std::unique_ptr<AudioPluginInstance> p;
    AudioProcessorParameter* transpose = nullptr;
    String log;
    // A section's on/off switch is named "...Section..." or "Active ...": all of those off, the gate off.
    void makeNeutral()
    {
        for (auto* q : p->getParameters())
        {
            const String n = q->getName (64);
            const bool section = (n.containsIgnoreCase ("Section") && n.containsIgnoreCase ("Active")) || n == "Gate Active" || n == "Doubler Active";
            if (section) { q->setValue (0.0f); log << n << "=" << q->getText (q->getValue(), 32) << "; "; }
        }
        pump (200);
    }
    void setTranspose (int st)
    {
        const double v = transposeValue (*transpose, st);
        if (v < 0) { fprintf (stderr, "no value for %d st\n", st); exit (2); }
        transpose->setValue ((float) v); pump (200);
        silence (1.5);   // let anything the change starts finish before the signal comes
    }
    Sig run (const Sig& in, Sig* right = nullptr)
    {
        const int nch = jmax (2, p->getTotalNumOutputChannels());
        AudioBuffer<float> b (nch, BLK); MidiBuffer m; Sig out (in.size());
        if (right) right->assign (in.size(), 0.0f);
        for (size_t s = 0; s < in.size(); s += BLK)
        {
            const int n = (int) jmin ((size_t) BLK, in.size() - s);
            b.clear();
            for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, in[s + i]);
            p->processBlock (b, m);
            for (int i = 0; i < n; ++i) { out[s + i] = b.getSample (0, i); if (right) (*right)[s + i] = b.getSample (1, i); }
        }
        return out;
    }
    void silence (double secs) { run (Sig ((size_t) (secs * FS), 0.0f)); }
};

// ---- the made-up signals (the same kinds as the design check's: git show ce8bf06:docs/transpose-design-check.py) ----
static Sig karplus (double f, int n, double loop, unsigned seed)
{
    std::mt19937 r (seed); std::uniform_real_distribution<double> u (-1, 1);
    const int n0 = (int) (FS / f); std::vector<double> buf (n0 + 1); for (auto& v : buf) v = u (r);
    Sig o (n); int i = 0;
    for (int k = 0; k < n; ++k) { const double a = buf[i], b = buf[(i + 1) % (n0 + 1)]; o[k] = (float) a; buf[i] = loop * 0.5 * (a + b); i = (i + 1) % (n0 + 1); }
    return o;
}
static Sig chord (const std::vector<double>& fs, int n, double loop, unsigned seed)
{
    Sig o (n, 0.0f); unsigned s = seed;
    for (double f : fs) { auto k = karplus (f, n, loop, s++); for (int i = 0; i < n; ++i) o[i] += k[i] / (float) fs.size(); }
    return o;
}
static const std::vector<double> E2 { 82.41 }, E5 { 82.41, 123.47, 164.81 };
static Sig placed (const Sig& s, double at, double total, float gain)
{
    Sig o ((size_t) (total * FS), 0.0f); const size_t a = (size_t) (at * FS);
    for (size_t i = 0; i < s.size() && a + i < o.size(); ++i) o[a + i] = gain * s[i];
    return o;
}

// ---- measuring ----
static double rms2 (const Sig& y, long a, long b) { double s = 0; for (long i = a; i < b; ++i) s += (double) y[i] * y[i]; return s / jmax (1L, b - a); }
static long onset (const Sig& y, long from, long to, double frac)
{
    float pk = 0; for (long i = from; i < to; ++i) pk = jmax (pk, std::abs (y[i]));
    for (long i = from; i < to; ++i) if (std::abs (y[i]) > frac * pk) return i;
    return -1;
}
static double frequency (const Sig& y, long a, long b)   // positive-going crossings, with hysteresis, interpolated
{
    float pk = 0; for (long i = a; i < b; ++i) pk = jmax (pk, std::abs (y[i])); const float h = 0.1f * pk;
    std::vector<double> t; bool armed = false;
    for (long i = a + 1; i < b; ++i)
    {
        if (y[i] < -h) armed = true;
        if (armed && y[i - 1] <= 0 && y[i] > 0) { t.push_back (i - 1 + (0.0 - y[i - 1]) / (double) (y[i] - y[i - 1])); armed = false; }
    }
    return t.size() < 3 ? 0.0 : (t.size() - 1) * FS / (t.back() - t.front());
}
// the share of the power that is not within +-3 bins of f (windowed DFT), in dB below the tone
static double restPeakOffsetHz = 0, restPeakDb = 0;   // (set by restBelowTone: the strongest thing that is not the tone, how far from it and how far under it)
static double restBelowTone (const Sig& y, long a, long b, double f)
{
    const long M = b - a; std::vector<double> w (M); double tot = 0;
    for (long i = 0; i < M; ++i) { w[i] = (0.5 - 0.5 * std::cos (2 * M_PI * i / (M - 1))) * y[a + i]; tot += w[i] * w[i]; }
    const long k0 = (long) std::llround (f * M / FS); double tone = 0;
    for (long k = k0 - 3; k <= k0 + 3; ++k)
    {
        std::complex<double> X = 0; const double om = -2 * M_PI * k / M;
        for (long i = 0; i < M; ++i) X += w[i] * std::polar (1.0, om * i);
        tone += std::norm (X);
    }
    tone = 2 * tone / M;   // (both halves of the spectrum)
    {   // the strongest bin outside the tone's, up to 8 kHz (a table of twiddles, so M log M is not needed)
        std::vector<std::complex<double>> tw (M); for (long i = 0; i < M; ++i) tw[i] = std::polar (1.0, -2 * M_PI * i / M);
        double best = 0; long bk = 0;
        for (long k = 1; k < M / 6; ++k)
        {
            if (std::abs (k - k0) <= 3) continue;
            std::complex<double> X = 0; long idx = 0; for (long i = 0; i < M; ++i) { X += w[i] * tw[idx]; idx += k; if (idx >= M) idx -= M; }
            if (std::norm (X) > best) { best = std::norm (X); bk = k; }
        }
        restPeakOffsetHz = (bk - f * M / FS) * FS / M; restPeakDb = 10 * std::log10 (jmax (1e-30, best) / jmax (1e-30, tone * M / 2));
    }
    return 10 * std::log10 (jmax (1e-30, tot - tone) / jmax (1e-30, tone));
}
// The sine's envelope: the peak of every half period. Dips are the half periods that fall under the median by 0.5 dB.
struct Dips { int count = 0; double perSecond = 0, worstDb = 0, spacingMs = 0; };
static Dips dips (const Sig& y, long a, long b, double f)
{
    const long half = (long) (FS / f / 2); std::vector<double> pk; std::vector<long> at;
    for (long i = a; i + half < b; i += half) { float m = 0; for (long j = 0; j < half; ++j) m = jmax (m, std::abs (y[i + j])); pk.push_back (m); at.push_back (i); }
    auto s = pk; std::sort (s.begin(), s.end()); const double med = s[s.size() / 2];
    Dips d; double last = -1, gaps = 0; int ng = 0; bool in = false;
    for (size_t i = 0; i < pk.size(); ++i)
    {
        const double db = 20 * std::log10 (jmax (1e-9, pk[i]) / med);
        if (db < -0.5) { if (! in) { ++d.count; if (last >= 0) { gaps += (at[i] - last); ++ng; } last = (double) at[i]; } d.worstDb = jmin (d.worstDb, db); in = true; } else in = false;
    }
    d.perSecond = d.count / ((b - a) / FS); d.spacingMs = ng ? gaps / ng / FS * 1000.0 : 0;
    return d;
}

// A ringing note with a marker (a short swell, a Hann bump 8 ms wide, 6 times the level) every 50 ms; where each marker
// comes out, against where it went in, is the delay that a thing in a ringing note meets at that moment.
static const int MARK_FIRST = 28800 /*0.6 s*/, MARK_EVERY = 2400, MARK_N = 40, MARK_W = 384;
static Sig withMarkers (Sig x, int off)
{
    for (int k = 0; k < MARK_N; ++k)
    {
        const long c = MARK_FIRST + off + (long) k * MARK_EVERY;
        for (int i = -MARK_W / 2; i < MARK_W / 2; ++i)
            if (c + i >= 0 && c + i < (long) x.size()) x[c + i] *= 1.0f + 5.0f * (0.5f + 0.5f * std::cos (2.0f * (float) M_PI * i / MARK_W));
    }
    return x;
}
static std::vector<double> markerCentres (const Sig& y, int off)   // sample position of each marker's energy centroid (-1: none found)
{
    std::vector<double> c;
    const int E = 96;   // 2 ms of power
    for (int k = 0; k < MARK_N; ++k)
    {
        const long tk = MARK_FIRST + off + (long) k * MARK_EVERY, a = tk - 200, b = tk + 2150;
        std::vector<double> p; for (long i = a; i < b; ++i) p.push_back (rms2 (y, i - E / 2, i + E / 2));
        auto s = p; std::sort (s.begin(), s.end()); const double base = s[s.size() / 2];
        double sw = 0, sx = 0; for (size_t i = 0; i < p.size(); ++i) { const double w = jmax (0.0, p[i] - 4 * base); sw += w; sx += w * (a + (long) i); }
        c.push_back (sw > 0 ? sx / sw : -1.0);
    }
    return c;
}

static void writeWav (const String& path, const Sig& s)
{
    File f (path); f.deleteFile(); std::unique_ptr<FileOutputStream> o (f.createOutputStream()); if (! o) return;
    WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (o.get(), FS, 1, 24, {}, 0));
    if (! wr) return; o.release();
    AudioBuffer<float> b (1, (int) s.size()); for (size_t i = 0; i < s.size(); ++i) b.setSample (0, (int) i, jlimit (-1.0f, 1.0f, s[i]));
    wr->writeFromAudioSampleBuffer (b, 0, (int) s.size());
}
static void json (const char* kind, int st, const String& body) { printf ("{\"kind\":\"%s\",\"st\":%d,%s}\n", kind, st, body.toRawUTF8()); fflush (stdout); }
static String arr (const std::vector<double>& v) { String s = "["; for (size_t i = 0; i < v.size(); ++i) s << (i ? "," : "") << String (v[i], 2); return s + "]"; }

int main (int argc, char** argv)
{
    if (argc < 3) return 2;
    ScopedJuceInitialiser_GUI init;
    const String plugin = argv[1], outDir = argv[2]; File (outDir).createDirectory();
    Rig rig; rig.p = load (plugin);
    rig.transpose = findParam (*rig.p, "Transpose");
    if (! rig.transpose) { printf ("{\"kind\":\"error\",\"what\":\"no parameter named Transpose\"}\n"); return 3; }
    if (argc > 3 && String (argv[3]) == "list")
    {
        for (auto* q : rig.p->getParameters()) if (! q->getName (64).startsWith ("MIDI CC")) printf ("%d | %s | %s | steps %d | automatable %d\n", q->getParameterIndex(), q->getName (64).toRawUTF8(), q->getText (q->getValue(), 32).toRawUTF8(), q->getNumSteps(), (int) q->isAutomatable());
        { String last; for (int i = 0; i <= 2400; ++i) { auto t = rig.transpose->getText ((float) (i / 2400.0), 32); if (t != last) printf ("Transpose text starts at %.5f: %s\n", i / 2400.0, t.toRawUTF8()); last = t; } }
        for (int st : { -12, -5, -2, -1, 0, 1, 2, 7, 12 }) printf ("Transpose %+d st = normalised %.5f (text '%s')\n", st, transposeValue (*rig.transpose, st), rig.transpose->getText ((float) transposeValue (*rig.transpose, st), 32).toRawUTF8());
        return 0;
    }
    rig.makeNeutral();
    json ("setup", 0, "\"plugin\":\"" + rig.p->getName() + "\",\"neutral\":\"" + rig.log.replace ("\"", "'") + "\",\"inCh\":" + String (rig.p->getTotalNumInputChannels()) + ",\"outCh\":" + String (rig.p->getTotalNumOutputChannels()));

    rig.setTranspose (1); rig.setTranspose (0);   // (a probe found the first 0 silent until the plugin had been moved off it once)
    const std::vector<int> shifts { 0, -1, -2, -5, -12, 2, 7 };
    std::vector<long> clickAt (shifts.size());
    std::vector<double> baseMark[2][4]; std::vector<long> baseOnset (4, 0);
    for (size_t si = 0; si < shifts.size(); ++si)
    {
        const int st = shifts[si];
        rig.p->reset(); rig.setTranspose (st); rig.silence (1.0);
        json ("latency", st, "\"samples\":" + String (rig.p->getLatencySamples()) + ",\"text\":\"" + rig.transpose->getText (rig.transpose->getValue(), 32) + "\"");

        // 1. a click (one sample) at 0.5 s: where its peak comes out
        { Sig x (48000, 0.0f); x[24000] = 0.5f; auto y = rig.run (x); long pk = 0; for (long i = 0; i < (long) y.size(); ++i) if (std::abs (y[i]) > std::abs (y[pk])) pk = i;
          if (si == 0) json ("neutral", 0, "\"clickPeakIn\":0.5,\"clickPeakOut\":" + String (y[pk], 4) + ",\"clickDelayMs\":" + String ((pk - 24000) / 48.0, 2));
          clickAt[si] = pk; json ("click", st, "\"peakMs\":" + String ((pk - 24000) / 48.0, 2) + ",\"vsZeroMs\":" + String ((pk - clickAt[0]) / 48.0, 2) + ",\"peak\":" + String (y[pk], 3)); }

        // 2. a sharp pluck (low E, then the power chord) at 0.5 s: when the output first passes 20 % of its peak
        for (int w = 0; w < 2; ++w)
        {
            rig.p->reset(); rig.silence (0.5);
            Sig note = w == 0 ? karplus (82.41, 24000, 0.998, 5) : chord (E5, 24000, 0.998, 11); auto x = placed (note, 0.5, 1.0, 0.3f);
            auto y = rig.run (x); const long o = onset (y, 24000 - 480, 24000 + 4800, 0.2), oi = onset (x, 24000 - 480, 24000 + 4800, 0.2);
            if (si == 0) baseOnset[w] = o;
            json (w == 0 ? "pluckE2" : "pluckE5", st, "\"onsetMs\":" + String ((o - oi) / 48.0, 2) + ",\"vsZeroMs\":" + String ((o - baseOnset[w]) / 48.0, 2));
        }

        // 3. ringing notes with a marker every 50 ms, for 2 s; four runs with the markers 12.5 ms apart from each other's,
        //    so the delay is seen every 12.5 ms (one run alone, every 50 ms, would alias a quick sawtooth)
        for (int w = 0; w < 2; ++w)
        {
            std::vector<std::pair<double, double>> got, gotAbs; int lost = 0;
            for (int o = 0; o < 4; ++o)
            {
                const int off = o * MARK_EVERY / 4;
                rig.p->reset(); rig.silence (0.5);
                Sig note = w == 0 ? karplus (82.41, 144000, 0.9999, 21) : chord (E5, 144000, 0.9999, 31);
                for (auto& v : note) v *= 0.1f;
                auto x = withMarkers (note, off); auto y = rig.run (x); auto c = markerCentres (y, off);
                auto& base = baseMark[w][o]; if (si == 0) base = c;
                for (int k = 0; k < MARK_N; ++k)
                {
                    const double tk = MARK_FIRST + off + (double) k * MARK_EVERY;
                    if (c[k] >= 0 && base[k] >= 0) { got.push_back ({ (tk - MARK_FIRST) / 48.0, (c[k] - base[k]) / 48.0 }); gotAbs.push_back ({ (tk - MARK_FIRST) / 48.0, (c[k] - tk) / 48.0 }); } else ++lost;
                }
                if (st == 0 && w == 0 && o == 0) json ("ringLevel", 0, "\"inRms\":" + String (std::sqrt (rms2 (x, 0, (long) x.size())), 4) + ",\"outRms\":" + String (std::sqrt (rms2 (y, 0, (long) y.size())), 4));
            }
            std::sort (got.begin(), got.end()); std::sort (gotAbs.begin(), gotAbs.end());
            std::vector<double> t, vs, ab; for (auto& g : got) { t.push_back (g.first); vs.push_back (g.second); } for (auto& g : gotAbs) ab.push_back (g.second);
            json (w == 0 ? "ringE2" : "ringE5", st, "\"found\":" + String ((int) vs.size()) + ",\"lost\":" + String (lost) + ",\"tMs\":" + arr (t) + ",\"vsZeroMs\":" + arr (vs) + ",\"absMs\":" + arr (ab));
        }

        // 4. sines: pitch in cents, the rest of the sound, dips in level
        for (double f : { 110.0, 330.0 })
        {
            rig.p->reset(); rig.silence (0.5);
            Sig s (96000); for (size_t i = 0; i < s.size(); ++i) s[i] = 0.2f * (float) std::sin (2 * M_PI * f * i / FS);
            auto y = rig.run (s); const long a = 36000, b = 90000;
            const double fo = frequency (y, a, b), fi = f * std::pow (2.0, st / 12.0);
            const Dips d = dips (y, a, b, fi);
            json (f < 200 ? "sine110" : "sine330", st, "\"freq\":" + String (fo, 3) + ",\"cents\":" + String (1200 * std::log2 (fo / fi), 2) + ",\"restDb\":" + String (restBelowTone (y, a, a + 48000, fi), 1) + ",\"sideHz\":" + String (restPeakOffsetHz, 1) + ",\"sideDb\":" + String (restPeakDb, 1)
                  + ",\"level\":" + String (std::sqrt (2 * rms2 (y, a, b)), 3) + ",\"dips\":" + String (d.count) + ",\"dipsPerS\":" + String (d.perSecond, 2) + ",\"worstDipDb\":" + String (d.worstDb, 1) + ",\"dipSpacingMs\":" + String (d.spacingMs, 1));
        }

        // 5. the riff: eight palm-muted hits a second, ten of them; how late each attack comes out. Files for the owner.
        {
            const int step = 6000, hits = 10; Sig x ((size_t) step * hits + 2400, 0.0f); unsigned seed = 3;
            for (int h = 0; h < hits; ++h) for (size_t k = 0; k < E5.size(); ++k)
            {
                auto n = karplus (E5[k], step, 0.97, seed + 7 * h + (unsigned) k);
                for (int j = 0; j < step; ++j) x[(size_t) h * step + j] += 0.5f * n[j] / (float) E5.size();
            }
            Sig xx = placed (x, 0.25, 2.0, 0.8f);   // a lead-in of silence
            rig.p->reset(); rig.silence (0.5); auto y = rig.run (xx); const long lead = (long) (0.25 * FS);
            std::vector<double> late, vs;
            for (int h = 1; h < hits; ++h)
            {
                const long t0 = lead + (long) h * step; float pk = 0; for (long i = t0; i < t0 + 480; ++i) pk = jmax (pk, std::abs (xx[i]));
                float before = 0; for (long i = t0 - 240; i < t0; ++i) before = jmax (before, std::abs (y[i]));
                const double thr = jmax (0.5 * pk, 2.0 * before); long t = -1; for (long i = t0; i < t0 + 2400; ++i) if (std::abs (y[i]) > thr) { t = i; break; }
                long tin = -1; for (long i = t0; i < t0 + 480; ++i) if (std::abs (xx[i]) > 0.5 * pk) { tin = i; break; }
                late.push_back (t < 0 ? -1 : (t - tin) / 48.0);
            }
            static std::vector<double> baseLate; if (si == 0) baseLate = late;
            for (size_t h = 0; h < late.size(); ++h) vs.push_back (late[h] < 0 ? -1 : late[h] - baseLate[h]);
            json ("riff", st, "\"lateMs\":" + arr (late) + ",\"vsZeroMs\":" + arr (vs));
            if (st == -2 || st == -5 || st == 0)
            {
                writeWav (outDir + "/riff_E5_ndsp_" + (st == 0 ? String ("0") : String (st)) + ".wav", y);
                if (st == 0) writeWav (outDir + "/riff_E5_dry.wav", xx);
            }
        }
    }
    return 0;
}
