// Tests/ndsp_doubler.py builds and runs this: what does a Neural DSP plugin's Doubler do (docs/nam-plan.md 5e, step D0)?
// Is one side the untouched sound, how far behind is the other, does that distance move, how loud is each side, what does
// Spread change, what do the two sides add up to, and what latency does the plugin report with it on. The plugin (a VST3
// that is already installed) is loaded with JUCE's own host classes, prepared at 48 kHz in pieces of 64 samples, and fed
// made-up signals as fast as it will go, the same signal on both of its inputs. No audio device is opened, nothing is
// played, Live Room is not involved, nothing is installed or downloaded. The plugin is made as neutral as it will go
// (every section off that has an on/off, the gate off), so that what is left between the input and the output is the
// Doubler; one part switches the sections back on, to see what the Doubler costs and does with the amp in the chain.
//
//   ndsp_doubler <plugin.vst3> <out folder>                 one JSON line per figure on stdout
//   ndsp_doubler <plugin.vst3> <out folder> list            lists the parameters, and what the Doubler's read as; then stops
//   ndsp_doubler <plugin.vst3> <out folder> render <in.wav> the file's first channel through the neutral plugin with the
//                                                           Doubler on (Spread at its ends, its middle, 5 and 6 ms): stereo WAVs in the folder
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
using namespace juce;

static constexpr double FS = 48000.0;
static constexpr int BLK = 64;
typedef std::vector<float> Sig;
struct Two { Sig l, r; };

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

struct Rig
{
    std::unique_ptr<AudioPluginInstance> p;
    AudioProcessorParameter* active = nullptr; AudioProcessorParameter* spread = nullptr;
    std::vector<AudioProcessorParameter*> sections; String log;
    double lastMicrosPerBlock = 0;
    // A section's on/off switch is named "...Section..." or "Active ...": all of those off, the gate off.
    void makeNeutral()
    {
        for (auto* q : p->getParameters())
        {
            const String n = q->getName (64);
            const bool section = (n.containsIgnoreCase ("Section") && n.containsIgnoreCase ("Active")) || n == "Gate Active";
            if (section) { if (q->getValue() > 0.5f) sections.push_back (q); q->setValue (0.0f); log << n << "=" << q->getText (q->getValue(), 32) << "; "; }
        }
        pump (200);
    }
    void sectionsOn (bool on) { for (auto* q : sections) q->setValue (on ? 1.0f : 0.0f); pump (200); silence (1.0); }
    void doubler (bool on, float spreadValue)
    {
        active->setValue (on ? 1.0f : 0.0f); if (spreadValue >= 0) spread->setValue (spreadValue);
        pump (200); silence (1.5);   // let anything the change starts finish before the signal comes
    }
    Two run (const Sig& in)
    {
        const int nch = jmax (2, p->getTotalNumOutputChannels(), p->getTotalNumInputChannels());
        AudioBuffer<float> b (nch, BLK); MidiBuffer m; Two out; out.l.assign (in.size(), 0.0f); out.r.assign (in.size(), 0.0f);
        const auto t0 = std::chrono::steady_clock::now(); size_t blocks = 0;
        for (size_t s = 0; s < in.size(); s += BLK, ++blocks)
        {
            const int n = (int) jmin ((size_t) BLK, in.size() - s);
            b.clear();
            for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, in[s + (size_t) i]);
            p->processBlock (b, m);
            for (int i = 0; i < n; ++i) { out.l[s + (size_t) i] = b.getSample (0, i); out.r[s + (size_t) i] = b.getSample (1, i); }
        }
        lastMicrosPerBlock = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count() / (double) jmax ((size_t) 1, blocks);
        return out;
    }
    void silence (double secs) { run (Sig ((size_t) (secs * FS), 0.0f)); }
};

// ---- the made-up signals ----
static constexpr long CLICK_FIRST = 24000, CLICK_EVERY = 4800; static constexpr int CLICKS = 300;   // a click every 100 ms for 30 s
static Sig clicks() { Sig x ((size_t) (CLICK_FIRST + (long) CLICKS * CLICK_EVERY + 4800), 0.0f); for (int k = 0; k < CLICKS; ++k) x[(size_t) (CLICK_FIRST + (long) k * CLICK_EVERY)] = 0.5f; return x; }
static Sig sine (double f, double secs, float level) { Sig s ((size_t) (secs * FS)); for (size_t i = 0; i < s.size(); ++i) s[i] = level * (float) std::sin (2 * M_PI * f * (double) i / FS); return s; }
static Sig noise (double secs, float level, unsigned seed) { std::mt19937 r (seed); std::uniform_real_distribution<float> u (-1, 1); Sig s ((size_t) (secs * FS)); for (auto& v : s) v = level * u (r); return s; }

// ---- measuring ----
static double rms (const Sig& y, long a, long b) { double s = 0; for (long i = a; i < b; ++i) s += (double) y[(size_t) i] * y[(size_t) i]; return std::sqrt (s / (double) jmax (1L, b - a)); }
static double db (double x) { return 20.0 * std::log10 (jmax (1.0e-12, x)); }
static double frequency (const Sig& y, long a, long b)   // positive-going crossings, with hysteresis, interpolated
{
    float pk = 0; for (long i = a; i < b; ++i) pk = jmax (pk, std::abs (y[(size_t) i])); const float h = 0.1f * pk;
    std::vector<double> t; bool armed = false;
    for (long i = a + 1; i < b; ++i)
    {
        if (y[(size_t) i] < -h) armed = true;
        if (armed && y[(size_t) i - 1] <= 0 && y[(size_t) i] > 0) { t.push_back ((double) (i - 1) + (0.0 - y[(size_t) i - 1]) / (double) (y[(size_t) i] - y[(size_t) i - 1])); armed = false; }
    }
    return t.size() < 3 ? 0.0 : (double) (t.size() - 1) * FS / (t.back() - t.front());
}

// What one click comes out as, against what it comes out as with the Doubler off (`ref`, REF samples that start PRE before
// the off response's peak): every place, from 2 ms before to 60 ms after, where the output looks like the off response,
// with how much of it is there (1 = as loud, negative = turned over). The strongest few, each placed between samples by a
// parabola through the three values around it.
static constexpr int REF = 192, PRE = 16; static constexpr long LAG_FROM = -96, LAG_TO = 2880;
struct Tap { double lagMs = 0, gain = 0; };
static std::vector<Tap> tapsOf (const Sig& y, const Sig& ref, long refStart, int most)
{
    double e = 0; for (float v : ref) e += (double) v * v;
    std::vector<double> c ((size_t) (LAG_TO - LAG_FROM));
    for (long lag = LAG_FROM; lag < LAG_TO; ++lag)
    {
        double s = 0; const long at = refStart + lag;
        for (int i = 0; i < REF; ++i) if (at + i >= 0 && at + i < (long) y.size()) s += (double) y[(size_t) (at + i)] * ref[(size_t) i];
        c[(size_t) (lag - LAG_FROM)] = s / e;
    }
    std::vector<Tap> found;
    for (size_t i = 1; i + 1 < c.size(); ++i)
        if (std::abs (c[i]) >= 0.03 && std::abs (c[i]) >= std::abs (c[i - 1]) && std::abs (c[i]) > std::abs (c[i + 1]))
        {
            const double a = c[i - 1], b = c[i], d = c[i + 1], den = a - 2 * b + d, off = std::abs (den) > 1e-12 ? 0.5 * (a - d) / den : 0.0;
            found.push_back ({ ((double) ((long) i + LAG_FROM) + off) / 48.0, b - 0.25 * (a - d) * off });
        }
    std::sort (found.begin(), found.end(), [] (const Tap& x, const Tap& z) { return std::abs (x.gain) > std::abs (z.gain); });
    if ((int) found.size() > most) found.resize ((size_t) most);
    return found;
}

// Where the right side is most like the left moved later, over `n` samples from `a`: every whole sample up to `most`,
// then placed between samples by a parabola. With how alike the two are there (1 = the same sound, only later).
struct Like { double lagMs = 0, alike = 0; };
static Like rightBehindLeft (const Two& y, long a, long n, long most)
{
    std::vector<double> c ((size_t) most); double el = 0; for (long i = a; i < a + n; ++i) el += (double) y.l[(size_t) i] * y.l[(size_t) i];
    size_t best = 0;
    for (long lag = 0; lag < most; ++lag)
    {
        double sum = 0, er = 0;
        for (long i = a; i < a + n && i + lag < (long) y.r.size(); ++i) { sum += (double) y.l[(size_t) i] * y.r[(size_t) (i + lag)]; er += (double) y.r[(size_t) (i + lag)] * y.r[(size_t) (i + lag)]; }
        c[(size_t) lag] = sum / std::sqrt (jmax (1e-30, el * er)); if (std::abs (c[(size_t) lag]) > std::abs (c[best])) best = (size_t) lag;
    }
    double off = 0; if (best > 0 && best + 1 < c.size()) { const double u = c[best - 1], v = c[best], w = c[best + 1], den = u - 2 * v + w; if (std::abs (den) > 1e-12) off = 0.5 * (u - w) / den; }
    return { ((double) best + off) / 48.0, c[best] };
}

static void writeWav (const String& path, const Two& s)
{
    File f (path); f.deleteFile(); std::unique_ptr<FileOutputStream> o (f.createOutputStream()); if (! o) return;
    WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (o.get(), FS, 2, 24, {}, 0));
    if (! wr) return; o.release();
    AudioBuffer<float> b (2, (int) s.l.size());
    for (size_t i = 0; i < s.l.size(); ++i) { b.setSample (0, (int) i, jlimit (-1.0f, 1.0f, s.l[i])); b.setSample (1, (int) i, jlimit (-1.0f, 1.0f, s.r[i])); }
    wr->writeFromAudioSampleBuffer (b, 0, (int) s.l.size());
}
static void json (const char* kind, const String& name, const String& body) { printf ("{\"kind\":\"%s\",\"at\":\"%s\",%s}\n", kind, name.toRawUTF8(), body.toRawUTF8()); fflush (stdout); }
static String arr (const std::vector<double>& v, int places = 3) { String s = "["; for (size_t i = 0; i < v.size(); ++i) s << (i ? "," : "") << String (v[i], places); return s + "]"; }

int main (int argc, char** argv)
{
    if (argc < 3) return 2;
    ScopedJuceInitialiser_GUI init;
    const String plugin = argv[1], outDir = argv[2]; File (outDir).createDirectory();
    Rig rig; rig.p = load (plugin);
    rig.active = findParam (*rig.p, "Doubler Active"); rig.spread = findParam (*rig.p, "Doubler Spread");
    const String mode = argc > 3 ? String (argv[3]) : String();
    if (mode == "list")
    {
        for (auto* q : rig.p->getParameters()) if (! q->getName (64).startsWith ("MIDI CC")) printf ("%d | %s | %s | steps %d | automatable %d\n", q->getParameterIndex(), q->getName (64).toRawUTF8(), q->getText (q->getValue(), 32).toRawUTF8(), q->getNumSteps(), (int) q->isAutomatable());
        if (rig.spread) for (int i = 0; i <= 10; ++i) printf ("Doubler Spread at %.1f reads '%s'\n", i / 10.0, rig.spread->getText ((float) (i / 10.0), 32).toRawUTF8());
        if (rig.active) for (float v : { 0.0f, 1.0f }) printf ("Doubler Active at %.0f reads '%s'\n", (double) v, rig.active->getText (v, 32).toRawUTF8());
        return 0;
    }
    if (! rig.active || ! rig.spread) { printf ("{\"kind\":\"error\",\"what\":\"no parameters named Doubler Active and Doubler Spread\"}\n"); return 3; }
    const float spreadAtStart = rig.spread->getValue(); const bool activeAtStart = rig.active->getValue() > 0.5f;
    rig.makeNeutral();
    json ("setup", "", "\"plugin\":\"" + rig.p->getName() + "\",\"neutral\":\"" + rig.log.replace ("\"", "'") + "\",\"inCh\":" + String (rig.p->getTotalNumInputChannels()) + ",\"outCh\":" + String (rig.p->getTotalNumOutputChannels())
          + ",\"spreadAsLoaded\":\"" + rig.spread->getText (spreadAtStart, 32) + "\",\"activeAsLoaded\":" + String ((int) activeAtStart) + ",\"latencyAsLoaded\":" + String (rig.p->getLatencySamples()));

    if (mode == "render" && argc > 4)
    {
        AudioFormatManager afm; afm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader (afm.createReaderFor (File (String (argv[4]))));
        if (! reader) { fprintf (stderr, "cannot read %s\n", argv[4]); return 2; }
        AudioBuffer<float> in (1, (int) reader->lengthInSamples); reader->read (&in, 0, in.getNumSamples(), 0, true, false);
        Sig x ((size_t) in.getNumSamples() + 24000, 0.0f); for (int i = 0; i < in.getNumSamples(); ++i) x[(size_t) i] = in.getSample (0, i);
        const String stem = File (String (argv[4])).getFileNameWithoutExtension();
        struct C { bool on; float s; const char* name; };
        rig.p->reset(); rig.doubler (true, 1.0f); rig.doubler (false, 1.0f);   // (moved once, as below: straight after loading, the first render came out silent)
        // (Spread runs from 3 to 20 ms over the parameter's travel: 5 ms is 2/17 of the way and 6 ms 3/17; what the
        //  plugin itself reads at each is in the line printed, for the caller to check)
        for (const C c : { C { false, 1.0f, "off" }, C { true, 1.0f, "spread_100" }, C { true, 0.5f, "spread_50" }, C { true, 3.0f / 17.0f, "spread_6ms" }, C { true, 2.0f / 17.0f, "spread_5ms" }, C { true, 0.0f, "spread_0" } })
        {
            rig.p->reset(); rig.doubler (c.on, c.s);
            auto y = rig.run (x);
            writeWav (outDir + "/" + stem + "_ndsp_doubler_" + c.name + ".wav", y);
            json ("rendered", c.name, "\"file\":\"" + stem + "_ndsp_doubler_" + c.name + ".wav\",\"reads\":\"" + rig.spread->getText (rig.spread->getValue(), 32) + "\",\"rmsL\":" + String (rms (y.l, 0, (long) y.l.size()), 5)
                  + ",\"rmsR\":" + String (rms (y.r, 0, (long) y.r.size()), 5));
        }
        return 0;
    }

    // ---- with the Doubler off: what the rest of the plugin does to a click, a sine and noise. Everything after is against this.
    rig.p->reset(); rig.doubler (true, 1.0f); rig.doubler (false, 1.0f);   // (moved once, as Transpose needed, before the first figures)
    const auto xc = clicks(); const auto xn = noise (10.0, 0.2f, 9);
    const auto offClicks = rig.run (xc);
    long peak = CLICK_FIRST; for (long i = CLICK_FIRST; i < CLICK_FIRST + 2400; ++i) if (std::abs (offClicks.l[(size_t) i]) > std::abs (offClicks.l[(size_t) peak])) peak = i;
    const long refOffset = peak - PRE - CLICK_FIRST;   // where the reference starts, counted from a click
    Sig ref (REF); for (int i = 0; i < REF; ++i) ref[(size_t) i] = offClicks.l[(size_t) (CLICK_FIRST + refOffset + i)];
    json ("off", "", "\"clickPeakOut\":" + String (offClicks.l[(size_t) peak], 4) + ",\"clickDelaySamples\":" + String (peak - CLICK_FIRST) + ",\"latency\":" + String (rig.p->getLatencySamples()));
    if (std::abs (offClicks.l[(size_t) peak]) < 0.005f) { json ("error", "", "\"what\":\"silent\""); return 4; }
    rig.p->reset(); rig.silence (0.5); const auto offNoise = rig.run (xn); const double offMicros = rig.lastMicrosPerBlock;
    const long na = 48000, nb = (long) xn.size();
    { double worst = 0; for (long i = na; i < nb; ++i) worst = jmax (worst, (double) std::abs (offNoise.l[(size_t) i] - offNoise.r[(size_t) i]));
      json ("offNoise", "", "\"rmsL\":" + String (rms (offNoise.l, na, nb), 6) + ",\"rmsR\":" + String (rms (offNoise.r, na, nb), 6) + ",\"rmsIn\":" + String (rms (xn, na, nb), 6) + ",\"largestLminusR\":" + String (worst, 8) + ",\"microsPerBlock\":" + String (offMicros, 2)); }
    std::map<int, Two> offSine;
    for (int f : { 110, 330, 988 }) { rig.p->reset(); rig.silence (0.5); offSine[f] = rig.run (sine (f, 20.0, 0.2f)); }

    struct Setting { bool on; float spread; String name; };
    std::vector<Setting> settings { { false, 1.0f, "off" } };
    for (float s : { 1.0f, 0.75f, 0.5f, 0.25f, 0.0f }) settings.push_back ({ true, s, "on " + rig.spread->getText (s, 32).trim() });

    for (const auto& st : settings)
    {
        rig.p->reset(); rig.doubler (st.on, st.spread);
        json ("latency", st.name, "\"samples\":" + String (rig.p->getLatencySamples()) + ",\"spreadText\":\"" + rig.spread->getText (rig.spread->getValue(), 32) + "\",\"activeText\":\"" + rig.active->getText (rig.active->getValue(), 32) + "\"");

        // 1. clicks, one every 100 ms for 30 s: where each comes out on each side, and how much of it
        for (int pass = 0; pass < (st.on && st.spread > 0.99f ? 2 : 1); ++pass)
        {
            if (pass == 1) { rig.p->reset(); rig.silence (1.5); }   // (the same again from a reset: does the movement repeat?)
            const auto y = rig.run (xc);
            for (int side = 0; side < 2; ++side)
            {
                const Sig& s = side == 0 ? y.l : y.r;
                std::vector<double> lag[3], gain[3]; int counts[4] = {};
                for (int k = 0; k < CLICKS; ++k)
                {
                    const auto t = tapsOf (s, ref, CLICK_FIRST + (long) k * CLICK_EVERY + refOffset, 3);
                    ++counts[jmin ((size_t) 3, t.size())];
                    // (in the order they come out, not by strength: the first is the nearest to the click)
                    auto byTime = t; std::sort (byTime.begin(), byTime.end(), [] (const Tap& a, const Tap& b) { return a.lagMs < b.lagMs; });
                    for (size_t i = 0; i < byTime.size(); ++i) { lag[i].push_back (byTime[i].lagMs); gain[i].push_back (byTime[i].gain); }
                }
                String body = "\"side\":\"" + String (side == 0 ? "L" : "R") + "\",\"pass\":" + String (pass) + ",\"clicksWith0123Taps\":[" + String (counts[0]) + "," + String (counts[1]) + "," + String (counts[2]) + "," + String (counts[3]) + "]";
                for (int i = 0; i < 3; ++i) body << ",\"lagMs" << i << "\":" << arr (lag[i]) << ",\"gain" << i << "\":" << arr (gain[i]);
                json ("clicks", st.name, body);
            }
            if (pass == 0)
            {
                double dl = 0, dr = 0; for (long i = CLICK_FIRST; i < (long) xc.size(); ++i) { dl = jmax (dl, (double) std::abs (y.l[(size_t) i] - offClicks.l[(size_t) i])); dr = jmax (dr, (double) std::abs (y.r[(size_t) i] - offClicks.r[(size_t) i])); }
                json ("clicksAgainstOff", st.name, "\"largestDifferenceL\":" + String (dl, 8) + ",\"largestDifferenceR\":" + String (dr, 8));
            }
        }

        // 2. noise for 10 s: each side's level, what the two add up to, how alike they are, and is a side the untouched sound
        {
            rig.p->reset(); rig.silence (0.5); const auto y = rig.run (xn); const double micros = rig.lastMicrosPerBlock;
            Sig mid (xn.size()), sd (xn.size()); double dl = 0, dr = 0, lr = 0, ll = 0, rr = 0;
            for (long i = 0; i < nb; ++i)
            {
                const auto u = (size_t) i; mid[u] = 0.5f * (y.l[u] + y.r[u]); sd[u] = 0.5f * (y.l[u] - y.r[u]);
                if (i >= na) { dl = jmax (dl, (double) std::abs (y.l[u] - offNoise.l[u])); dr = jmax (dr, (double) std::abs (y.r[u] - offNoise.r[u])); lr += (double) y.l[u] * y.r[u]; ll += (double) y.l[u] * y.l[u]; rr += (double) y.r[u] * y.r[u]; }
            }
            const double base = rms (offNoise.l, na, nb);
            json ("noise", st.name, "\"dbL\":" + String (db (rms (y.l, na, nb) / base), 2) + ",\"dbR\":" + String (db (rms (y.r, na, nb) / base), 2) + ",\"dbSumHalved\":" + String (db (rms (mid, na, nb) / base), 2)
                  + ",\"dbDifferenceHalved\":" + String (db (rms (sd, na, nb) / base), 2) + ",\"alike\":" + String (lr / std::sqrt (jmax (1e-30, ll * rr)), 4)
                  + ",\"largestDifferenceL\":" + String (dl, 8) + ",\"largestDifferenceR\":" + String (dr, 8) + ",\"microsPerBlock\":" + String (micros, 2));
        }

        // 3. sines for 20 s: each side's pitch every 100 ms against the same side with the Doubler off, and its level
        for (int f : { 110, 330, 988 })
        {
            rig.p->reset(); rig.silence (0.5); const auto y = rig.run (sine (f, 20.0, 0.2f));
            for (int side = 0; side < 2; ++side)
            {
                const Sig& s = side == 0 ? y.l : y.r; const Sig& o = side == 0 ? offSine[f].l : offSine[f].r;
                std::vector<double> cents, level;
                for (long a = 48000; a + 4800 <= (long) s.size(); a += 4800)
                {
                    const double fo = frequency (s, a, a + 4800), fr = frequency (o, a, a + 4800);
                    if (fo > 0 && fr > 0) cents.push_back (1200.0 * std::log2 (fo / fr));
                    level.push_back (db (rms (s, a, a + 4800) / jmax (1e-12, rms (o, a, a + 4800))));
                }
                json ("sine", st.name, "\"hz\":" + String (f) + ",\"side\":\"" + String (side == 0 ? "L" : "R") + "\",\"cents\":" + arr (cents, 2) + ",\"levelDb\":" + arr (level, 2));
            }
        }
    }

    // ---- what makes the distance move, at the longest Spread and the shortest
    for (float sp : { 1.0f, 0.0f })
    {
        const String name = "on " + rig.spread->getText (sp, 32).trim();
        // a. clicks closer together and further apart: is it drawn anew for each one?
        for (long every : { 1200L, 19200L })
        {
            rig.p->reset(); rig.doubler (true, sp);
            const int count = every < 4800 ? 400 : 60; Sig x ((size_t) (CLICK_FIRST + count * every + 4800), 0.0f); for (int k = 0; k < count; ++k) x[(size_t) (CLICK_FIRST + k * every)] = 0.5f;
            const auto y = rig.run (x); std::vector<double> lag, gain;
            for (int k = 0; k < count; ++k) { const auto t = tapsOf (y.r, ref, CLICK_FIRST + (long) k * every + refOffset, 1); if (! t.empty()) { lag.push_back (t[0].lagMs); gain.push_back (t[0].gain); } }
            json ("clicksEvery", name, "\"everyMs\":" + String ((double) every / 48.0, 1) + ",\"count\":" + String (count) + ",\"lagMs\":" + arr (lag) + ",\"gain\":" + arr (gain));
        }
        // b. steady noise for 10 s: the right side against the left every 100 ms. Does the distance move while nothing new is played?
        {
            rig.p->reset(); rig.doubler (true, sp); const auto y = rig.run (xn); std::vector<double> lag, alike, level;
            for (long a = 24000; a + 4800 + 2880 < (long) xn.size(); a += 4800)
            { const auto like = rightBehindLeft (y, a, 4800, 2880); lag.push_back (like.lagMs); alike.push_back (like.alike);
              level.push_back (db (rms (y.r, a + 2880, a + 4800 + 2880) / jmax (1e-12, rms (y.l, a, a + 4800)))); }
            json ("steadyNoise", name, "\"lagMs\":" + arr (lag) + ",\"alike\":" + arr (alike) + ",\"rightDb\":" + arr (level, 2));
        }
        // c. notes: 60 bursts of noise and 60 of a 330 Hz tone, each 250 ms long with 150 ms of silence after it: for each
        //    note, how far behind the right side is, how loud against the left, and (the tone) how far off in pitch
        for (int kind = 0; kind < 2; ++kind)
        {
            rig.p->reset(); rig.doubler (true, sp);
            const long on = 12000, every = 19200; const int count = 60; Sig x ((size_t) (CLICK_FIRST + count * every + 4800), 0.0f); std::mt19937 r (4); std::uniform_real_distribution<float> u (-1, 1);
            for (int k = 0; k < count; ++k) for (long i = 0; i < on; ++i)
            {
                const float env = jmin (1.0f, (float) i / 96.0f, (float) (on - i) / 96.0f);   // (2 ms in, 2 ms out)
                x[(size_t) (CLICK_FIRST + k * every + i)] = 0.2f * env * (kind == 0 ? u (r) : (float) std::sin (2 * M_PI * 330.0 * (double) i / FS));
            }
            const auto y = rig.run (x); std::vector<double> lag, level, cents, alike;
            for (int k = 0; k < count; ++k)
            {
                const long a = CLICK_FIRST + k * every + (peak - CLICK_FIRST);
                if (kind == 0) { const auto like = rightBehindLeft (y, a, on, 2880); lag.push_back (like.lagMs); alike.push_back (like.alike); }
                else
                {
                    // (a tone: when each side first passes a fifth of its level)
                    const auto first = [&] (const Sig& s2) { float pk = 0; for (long i = a; i < a + on; ++i) pk = jmax (pk, std::abs (s2[(size_t) i])); for (long i = a - 96; i < a + on; ++i) if (std::abs (s2[(size_t) i]) > 0.2f * pk) return i; return a; };
                    const long fl = first (y.l), fr = first (y.r); lag.push_back ((double) (fr - fl) / 48.0);
                    const double hzL = frequency (y.l, fl + 960, fl + on - 960), hzR = frequency (y.r, fr + 960, fr + on - 960);
                    cents.push_back (hzL > 0 && hzR > 0 ? 1200.0 * std::log2 (hzR / hzL) : 0.0);
                }
                const long d = (long) std::llround (lag.back() * 48.0);
                level.push_back (db (rms (y.r, a + d + 960, a + d + on - 960) / jmax (1e-12, rms (y.l, a + 960, a + on - 960))));
            }
            json ("notes", name, "\"of\":\"" + String (kind == 0 ? "noise" : "tone") + "\",\"lagMs\":" + arr (lag) + ",\"rightDb\":" + arr (level, 2) + ",\"cents\":" + arr (cents, 2) + ",\"alike\":" + arr (alike));
        }
    }

    // ---- the sections back on (the amp in the chain, as a player has it): what the Doubler costs, and whether the left
    //      side is still the sound without it. (If the Doubler ran the amp a second time, a block would take about twice as long.)
    rig.p->reset(); rig.doubler (false, 1.0f); rig.sectionsOn (true);
    const auto ampOff = rig.run (xn); const double ampOffMicros = rig.lastMicrosPerBlock;
    rig.p->reset(); rig.silence (0.5); const auto ampOff2 = rig.run (xn);
    double same = 0; for (long i = na; i < nb; ++i) same = jmax (same, (double) std::abs (ampOff.l[(size_t) i] - ampOff2.l[(size_t) i]));
    rig.p->reset(); rig.doubler (true, 1.0f);
    const auto ampOn = rig.run (xn); const double ampOnMicros = rig.lastMicrosPerBlock;
    {
        double dl = 0, dr = 0; for (long i = na; i < nb; ++i) { dl = jmax (dl, (double) std::abs (ampOn.l[(size_t) i] - ampOff.l[(size_t) i])); dr = jmax (dr, (double) std::abs (ampOn.r[(size_t) i] - ampOff.r[(size_t) i])); }
        // the right side against the left, moved: the best of every whole sample from 0 to 60 ms, over one second
        double best = 0; long bestLag = 0; const long a = 96000, n = 48000; double el = 0; for (long i = a; i < a + n; ++i) el += (double) ampOn.l[(size_t) i] * ampOn.l[(size_t) i];
        for (long lag = 0; lag < 2880; ++lag)
        {
            double s = 0, er = 0; for (long i = a; i < a + n; ++i) { s += (double) ampOn.l[(size_t) i] * ampOn.r[(size_t) (i + lag)]; er += (double) ampOn.r[(size_t) (i + lag)] * ampOn.r[(size_t) (i + lag)]; }
            const double c = s / std::sqrt (jmax (1e-30, el * er)); if (std::abs (c) > std::abs (best)) { best = c; bestLag = lag; }
        }
        json ("sectionsOn", "", "\"sections\":" + String ((int) rig.sections.size()) + ",\"latencyOn\":" + String (rig.p->getLatencySamples()) + ",\"microsPerBlockOff\":" + String (ampOffMicros, 2) + ",\"microsPerBlockOn\":" + String (ampOnMicros, 2)
              + ",\"offTwiceLargestDifference\":" + String (same, 8) + ",\"largestDifferenceL\":" + String (dl, 8) + ",\"largestDifferenceR\":" + String (dr, 8)
              + ",\"dbL\":" + String (db (rms (ampOn.l, na, nb) / rms (ampOff.l, na, nb)), 2) + ",\"dbR\":" + String (db (rms (ampOn.r, na, nb) / rms (ampOff.r, na, nb)), 2)
              + ",\"rightLikeLeftAtMs\":" + String ((double) bestLag / 48.0, 2) + ",\"alikeThere\":" + String (best, 4));
    }
    return 0;
}
