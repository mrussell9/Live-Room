#include "Amp.h"
#include "AmpTranspose.h"
#include "AmpDoubler.h"

#if JUCE_WINDOWS
 #include "Platform.h"   // (what the Mac's three headers below are for is asked of platform:: there: Source/win/PlatformWin.cpp)
 // Windows: the whole program is built for a processor with AVX2 (CMakeLists.txt, LIVEROOM_ARCH; docs/windows-port-plan.md
 // 2.5.1), and this line stops a build that is not. A file's own options only add to its target's, so it speaks for
 // every file of the target LiveRoom, JUCE's among them. Source/win/NamBuiltAs.cpp says the same for Core's target,
 // and Source/win/StartCheck.c is the one file built the other way.
 #ifndef __AVX2__
  #error "Live Room for Windows is built with /arch:AVX2 on the whole program (docs/windows-port-plan.md 2.5.1): this file is being built without it."
 #endif
#else
#include <CommonCrypto/CommonDigest.h>
#include <pthread/qos.h>
#include <sys/sysctl.h>
#endif
#include <deque>
#include <filesystem>
#include <mutex>

// NeuralAmpModelerCore (MIT) and Eigen (MPL-2.0), in third_party/, pinned (docs/nam-plan.md 2.2). Seen by this file only.
#include "NAM/dsp.h"       // (found as system headers: CMakeLists.txt)
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"
#include "NAM/activations.h"
#include "NAM/lstm.h"                // (what Core makes of a file's settings, to count its weights by: checkWeights)
#include "NAM/wavenet/model.h"
#include "NAM/wavenet/slimmable.h"

#if JUCE_WINDOWS
 // Eigen lays its types out by what the compiler is told: lined up to 32 bytes with AVX2, as Core's objects are built
 // (Source/win/NamBuiltAs.cpp has the same line). 16 here would be two layouts in one program, and no word said.
 static_assert (EIGEN_MAX_ALIGN_BYTES == 32, "Eigen in Amp.cpp is not laid out for AVX2 (32 bytes): docs/windows-port-plan.md 2.5.1, point 4");
#endif

namespace amp
{
namespace
{
//==============================================================================
constexpr int pieceSize = 64;            // the amp works in pieces of at most this many samples, whatever the device's block
constexpr double modelRate = 48000.0;    // amp sounds are made for this rate; at any other device rate the amp is silent and says so
constexpr double swapFadeSeconds = 0.010;
constexpr double ampFadeSeconds = 0.015;   // the head's own switch (`ampOn`): the amp and the way past it cross over in this long
constexpr double gainRampSeconds = 0.03;   // Input, Gain, Volume and Output level, the Boost's and the pedals' levels: a change arrives in this long
constexpr double loudnessTargetDb = -18.0;
constexpr double longestCabSeconds = 0.2;

// Pedals of the band's own (docs/nam-plan.md 5d). Starting values, to be moved by ear with a real pedal file; that
// each knob has a place where it does nothing, and where that place is, may not move (5d 5.1).
constexpr float pedalDbAtEnds = 12.0f;        // Level and Drive: 0 to 10 is -12 to +12 dB, 5 is exactly 1
constexpr float pedalToneDb = 10.0f;          // Tone: a high shelf, -10 to +10 dB at the ends, 5 is the samples that came in
constexpr double pedalToneHz = 1500.0;
constexpr int pedalRestSamples = 8192;        // a pedal switched off is run on silence this long, then not at all (5d 4.7)
constexpr int ampRestSamples = pedalRestSamples;   // and so is the amp sound, once the head is switched off
constexpr float turnsOverBelow = -0.3f;       // a pedal whose output goes against its input this much turns the signal over (5d 4.9)

std::atomic<int> modelsAliveNow { 0 };

// A cost that was measured is never kept as "none" (0 in the index is "not measured yet", and counts as 3): the
// smallest files cost a few thousandths of a percent, which two figures would write as 0.00.
constexpr double leastCost = 0.01;

/*  How the costs in an index were measured (docs/nam-plan.md 5d 15 and 15b): "3" is costPercentOf as it now is,
    the lowest of sixteen windows, with the reference work's figure kept beside it (`cost` and `beside`: the
    file's figure over the middle of the windows' own ratios, 5d 15c; as first built, the reference's figure from
    the file's best window, which is the same number wherever the Mac's speed was steady, so the mark is the same). An index that says anything else, or nothing, holds figures made another way ("2" had
    no reference beside them, and a file added while the Mac was slowed stood at twice its cost for good; the first
    way read up to three times too high): they are not used, and each file is measured again after launch. The
    same for an index written on another model of Mac. THE REFERENCE WORK (referenceShape, below) IS NEVER CHANGED
    WITHOUT CHANGING THIS MARK. */
constexpr const char* costsMeasuredAs = "3";

/*  What a file counts (5d 15b, 5): its own figure times this Mac's reference over the reference's figure beside
    it, no less than leastCost and never more than the file's own figure. With no reference known, or none beside
    it, as it was timed. */
/*  A measured figure as it is kept: to the three decimals the index holds (a thousandth of a percent is 13 ns a
    piece) and never nothing, so that what is in memory is what is read back after a launch, to the last digit. */
static double asKept (double percent)   { return jmax (0.001, std::round (percent * 1000.0) / 1000.0); }

// The lower of two reference figures, of which either may not be known (0).
static double lowerKnown (double a, double b)   { return a > 0.0 && b > 0.0 ? jmin (a, b) : jmax (a, b); }

double countedOf (double timed, double beside, double macReference)
{
    if (timed <= 0.0)
        return 0.0;

    const auto share = beside > 0.0 && macReference > 0.0 ? jmin (1.0, macReference / beside) : 1.0;
    return jmax (leastCost, timed * share);
}

std::atomic<int> qualityNow { (int) Quality::full };
File presetDir;   // (message thread: set when the library is made)

bool sameRate (double a, double b)   { return std::abs (a - b) < 0.5; }

String fingerprintOf (const MemoryBlock& data)
{
   #if JUCE_WINDOWS
    return platform::sha256Hex (data.getData(), data.getSize());
   #else
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256 (data.getData(), (CC_LONG) data.getSize(), digest);
    return String::toHexString (digest, CC_SHA256_DIGEST_LENGTH, 0);
   #endif
}

//==============================================================================
/*  An amp sound ready to play, or one of the two things that stand where one would: nothing chosen (the instrument
    passes clean) and a sound that cannot be played (silence). Built and freed on the loader thread; between those it
    belongs to the audio thread. The one place NeuralAmpModelerCore is called. */
struct Model
{
    Model()    { modelsAliveNow.fetch_add (1, std::memory_order_relaxed); }
    ~Model()   { modelsAliveNow.fetch_sub (1, std::memory_order_relaxed); }   // (never on the audio thread: it frees nothing)
    Model (const Model&) = delete;
    Model& operator= (const Model&) = delete;

    enum class Kind { clean, silent, nam };
    Kind kind = Kind::silent;
    std::unique_ptr<nam::DSP> dsp;
    float gain = 1.0f;       // evens out how loud amp sounds are (their own loudness figure against loudnessTargetDb)
    double rate = modelRate;

    // An amp sound may sit a little off zero (a steady offset nobody hears until it is switched on or off, when it is
    // a thump): taken out after the model by a 10 Hz high-pass, as the NAM plugin does. It starts where the model
    // rests, measured when the model was loaded, so a new sound comes in without a step.
    float dcIn = 0.0f, dcOut = 0.0f;
    static constexpr float dcKeep = 0.99869f;   // 1 - 2 pi 10 / 48000

    // n <= pieceSize. No allocation, no lock: Core's process() was measured so (Tests/amp_bench.py, heap calls 0).
    void process (float* in, float* out, int n) noexcept
    {
        if (kind == Kind::nam)
        {
            dsp->process (&in, &out, n);

            for (int i = 0; i < n; ++i)
            {
                const auto x = out[i];
                dcOut = x - dcIn + dcKeep * dcOut;
                dcIn = x;
                out[i] = dcOut;
            }

            if (! std::isfinite (dcOut))   // (a bad number must not stay in the filter: the amp answers it with silence)
                dcIn = dcOut = 0.0f;
        }
        else if (kind == Kind::clean)
        {
            FloatVectorOperations::copy (out, in, n);
        }
        else
        {
            FloatVectorOperations::clear (out, n);
        }
    }

    // Loader thread, once, after the model is sized and warm: where it rests with nothing played.
    void findRest()
    {
        float in[pieceSize] = {}, out[pieceSize] = {};
        float* inP = in;
        float* outP = out;

        for (int i = 0; i < 4; ++i)
            dsp->process (&inP, &outP, pieceSize);

        dcIn = std::isfinite (out[pieceSize - 1]) ? out[pieceSize - 1] : 0.0f;
        dcOut = 0.0f;
    }
};

struct Loaded
{
    std::unique_ptr<nam::DSP> dsp;
    String error, name, gear;   // gear: what the file says it is (its gear_type), as written
    bool includesSpeaker = false, lite = false;   // lite: it holds two sizes and the smaller one was asked for
    double expectedRate = modelRate;
};

/*  The kinds of amp sound that play without touching the heap (realtime-rules 2, rule 1). NeuralAmpModelerCore
    v0.6.2 has six kinds. Five were read and measured from their first block, in pieces of 1 to 64 samples, with no
    heap call: "WaveNet" (A1, A2, with a conditioner, the kind that holds its own sizes), "LSTM", "Linear", and the
    two that hold other models, "Sequential" and "SlimmableContainer". "ConvNet" (the oldest kind) makes about
    twenty heap calls in every piece: it is refused. So is a kind this list does not know, a later Core's, until it
    has been measured (docs/realtime-rules.md 3.4 says how). */
bool kindPlaysLive (const std::string& name)
{
    return name == "WaveNet" || name == "LSTM" || name == "Linear" || name == "Sequential" || name == "SlimmableContainer";
}

/*  A file can hold models inside models (a container of sizes, a chain, a WaveNet's conditioner), so every
    "architecture" in its settings is looked at. `kind`: the first one that is not allowed. */
bool everyKindPlaysLive (const nlohmann::json& j, std::string& kind, int depth = 0)
{
    if (depth > 64)   // (no amp sound nests like this: a file made to trip the loader)
    {
        kind = "nested too deep";
        return false;
    }

    if (j.is_object())
        if (const auto found = j.find ("architecture"); found != j.end() && found->is_string() && ! kindPlaysLive (found->get<std::string>()))
        {
            kind = found->get<std::string>();
            return false;
        }

    if (j.is_structured())
        for (const auto& inside : j)
            if (inside.is_structured() && ! everyKindPlaysLive (inside, kind, depth + 1))
                return false;

    return true;
}

/*  HOW MANY WEIGHTS A FILE MUST HOLD, counted before Core builds anything (docs/nam-plan.md 10, "Count the weights
    before building"). Core v0.6.2 reads a model's weights one after another and does not look where they end
    until it has read them: of a file that holds too few it reads past the end (a WaveNet of the older kind, one
    that holds its own sizes, an LSTM, a ConvNet; seen under the address sanitizer), and an LSTM takes any number
    too many without a word. Only "Linear" and A2's quick path count first.

    So every model in the file, and every model inside one (a container's sizes, a chain's links, a WaveNet's
    conditioner), is counted here, and a file that does not hold exactly what its settings call for is refused as
    unreadable. The settings are read by Core itself (its parse_config_json, and the structures that gives); what
    is our own is the adding up, in the order Core's set_weights_ walks: WHEN CORE'S PIN MOVES IT IS READ AGAIN
    beside NAM/wavenet/model.cpp and detail.h (Layer, LayerArray, Head), conv1d.cpp, dsp.cpp (Conv1x1), film.h and
    lstm.cpp, and Tests/amp_weights.py is run. */
struct WeightsNeeded
{
    uint64 count = 0;
    bool sane = true;   // false: a size that is none (zero, negative, groups that do not divide it), beyond any amp sound,
                        //   or one that does not fit another (checkWeights)

    static constexpr int64 largest = 1 << 16;   // (channels or taps. No amp sound comes near, and no count can overflow)

    // One convolution as Conv1D and Conv1x1 keep it (grouped and depthwise ones count the same): for each group,
    // out/groups by in/groups for each tap, then a bias for each output if it has them.
    void conv (int64 in, int64 out, int64 taps, bool bias, int64 groups = 1)
    {
        if (in < 1 || out < 1 || taps < 1 || groups < 1 || in > largest || out > largest || taps > largest || in % groups != 0 || out % groups != 0)
            sane = false;
        else
            count += (uint64) ((in / groups) * (out / groups) * groups * taps + (bias ? out : 0));
    }
};

/*  Throws what loadNamWith turns into "unreadable". Called after everyKindPlaysLive, which has refused a file whose
    models nest too deep and every kind not counted here. */
void checkWeights (const nlohmann::json& model)
{
    const auto kind = model.at ("architecture").get<std::string>();
    const auto& config = model.at ("config");
    const auto rate = nam::get_sample_rate_from_nam_file (model);
    WeightsNeeded needs;

    if (kind == "Linear")   // (Core counts this kind itself before it reads: linear.cpp)
        return;

    if (kind == "SlimmableContainer")   // (its own weights are never read)
    {
        for (const auto& size : config.at ("submodels"))
            checkWeights (size.at ("model"));

        return;
    }

    const auto held = (uint64) model.at ("weights").size();

    if (kind == "Sequential")   // (it may hold none of its own: 0 is what it needs)
    {
        for (const auto& link : config.at ("models"))
            checkWeights (link);
    }
    else if (kind == "LSTM")
    {
        const auto c = nam::lstm::parse_config_json (config);
        // (in_channels samples are written into input_size places: more channels than places, and Core writes past them)
        needs.sane = c.num_layers >= 0 && c.num_layers <= WeightsNeeded::largest && c.in_channels >= 1 && c.in_channels <= c.input_size;

        // (a cell: four gates of hidden_size, each from the input and the hidden state, with a bias; then the hidden
        //  and the cell state it starts from)
        for (int i = 0; i < c.num_layers && needs.sane; ++i)
        {
            needs.conv ((int64) (i == 0 ? c.input_size : c.hidden_size) + c.hidden_size, 4 * (int64) c.hidden_size, 1, true);
            needs.count += 2 * (uint64) c.hidden_size;
        }

        needs.conv (c.hidden_size, c.out_channels, 1, true);   // (the head)
    }
    else if (kind == "WaveNet")
    {
        // Core builds a WaveNet's conditioner (a model of its own, inside) while it reads the settings. So they are
        // read here without it, and it is counted as any model is: nothing is built that has not been counted.
        const auto without = [] (const nlohmann::json& all)
        {
            if (! all.is_object())
                throw std::runtime_error ("weights: no settings");

            auto rest = nlohmann::json::object();

            for (const auto& [setting, value] : all.items())
                if (setting != "condition_dsp")
                    rest[setting] = value;

            return rest;
        };

        // Core's own choice among its three WaveNets says whether this is the one that holds its own sizes, whose
        // settings may stand one level in (as SlimmableWavenetConfig::create looks). All three are laid out alike.
        const auto holdsSizes = dynamic_cast<const nam::slimmable_wavenet::SlimmableWavenetConfig*> (nam::parse_model_config_json (kind, without (config), rate).get()) != nullptr;
        const auto& settings = holdsSizes && config.contains ("model") ? config["model"] : config;

        const auto inside = settings.find ("condition_dsp");
        const auto conditioned = inside != settings.end() && ! inside->is_null();

        if (conditioned)
            checkWeights (*inside);

        const auto net = nam::wavenet::parse_config_json (without (settings), rate);
        int64 fed = net.in_channels;   // (the first array is fed the instrument, each later one the array before it)

        for (const auto& a : net.layer_array_params)
        {
            // (an array that takes more channels than it is fed, or more conditioning than there is, has Core read
            //  past its own buffers while it plays; a dilation below 1 has it write past one. Seen under the address
            //  sanitizer. With a conditioner, Core itself holds its channels against condition_size)
            if (a.input_size > fed || (! conditioned && a.condition_size > net.in_channels) || a.head_dilation < 1)
                needs.sane = false;

            fed = a.channels;

            const auto film = [&needs, &a, holdsSizes] (const nam::wavenet::_FiLMParams& f, int64 size)
            {
                if (f.active)
                    needs.conv (a.condition_size, (f.shift ? 2 : 1) * size, 1, true, f.groups);

                // (cut down to a smaller size, its weights are walked as if no FiLM had groups: slimmable.cpp. With
                //  groups that walk leaves the file's end, however many the file holds)
                if (f.active && holdsSizes && f.groups != 1)
                    needs.sane = false;
            };

            needs.conv (a.input_size, a.channels, 1, false);   // (the way in)

            for (size_t i = 0; i < a.dilations.size(); ++i)
            {
                const auto wide = (a.gating_modes[i] != nam::wavenet::GatingMode::NONE ? 2 : 1) * (int64) a.bottleneck;   // (gated or blended: twice)
                needs.sane = needs.sane && a.dilations[i] >= 1;
                needs.conv (a.channels, wide, a.kernel_sizes[i], true, a.groups_input);
                needs.conv (a.condition_size, wide, 1, false, a.groups_input_mixin);

                if (a.layer1x1_params.active)
                    needs.conv (a.bottleneck, a.channels, 1, true, a.layer1x1_params.groups);

                if (a.head1x1_params.active)
                    needs.conv (a.bottleneck, a.head1x1_params.out_channels, 1, true, a.head1x1_params.groups);

                film (a.conv_pre_film_params, a.channels);
                film (a.conv_post_film_params, wide);
                film (a.input_mixin_pre_film_params, a.condition_size);
                film (a.input_mixin_post_film_params, wide);
                film (a.activation_pre_film_params, wide);
                film (a.activation_post_film_params, a.bottleneck);

                if (a.layer1x1_params.active)
                    film (a._layer1x1_post_film_params, a.channels);

                if (a.head1x1_params.active)
                    film (a.head1x1_post_film_params, a.head1x1_params.out_channels);
            }

            needs.conv (a.head1x1_params.active ? a.head1x1_params.out_channels : a.bottleneck, a.head_size, a.head_kernel_size, a.head_bias);   // (the way out)
        }

        if (net.with_head && net.head_params.has_value())   // (the head after the last array: a row of convolutions)
        {
            const auto& head = *net.head_params;
            int64 in = head.in_channels;

            for (size_t i = 0; i < head.kernel_sizes.size(); ++i)
            {
                const int64 out = i + 1 == head.kernel_sizes.size() ? head.out_channels : head.channels;
                needs.conv (in, out, head.kernel_sizes[i], true);
                in = out;
            }
        }

        needs.count += 1;   // (the head's scale, the last weight of every WaveNet)
    }
    else
    {
        throw std::runtime_error ("weights: a kind that is not counted (" + kind + ")");
    }

    if (! needs.sane)
        throw std::runtime_error ("weights: a size in the settings is not one that can be");

    if (! model.at ("weights").is_array() || needs.count != held)
        throw std::runtime_error ("weights: needs " + std::to_string (needs.count) + ", holds " + std::to_string (held));
}

/*  Builds a model and sizes it for pieces of pieceSize at 48 kHz, warmed up. `get()` gives the file as Core read it
    (loadNam) or numbers made in the code (the reference work, below): everything after it is one path. Nothing is
    built before the file's kinds and its weights have been looked at. Loader thread (or a test's own thread): it
    allocates and takes milliseconds. */
template <typename Get>
Loaded loadNamWith (Get&& get, bool lite)
{
    Loaded result;

    try
    {
        const nlohmann::json& file = get();

        // (a kind that would touch the heap on the audio thread is never built, whether the file is being added or
        //  was put in the folder by hand. Before the building, not after it: Core's ConvNet reads past the end of a
        //  file that holds too few weights too, and is not counted below)
        if (std::string kind = file.at ("architecture").get<std::string>(); ! kindPlaysLive (kind) || ! everyKindPlaysLive (file.at ("config"), kind))
        {
            result.error = "kind: " + String (kind);
            return result;
        }

        checkWeights (file);

        nam::dspData data;
        nam::DspLoadOptions options;
        options.prewarm = false;   // (warmed once, below, at the size it will run at)
        auto dsp = nam::get_dsp (file, data, options);

        if (dsp == nullptr)
        {
            result.error = "unreadable";
            return result;
        }

        if (dsp->NumInputChannels() != 1 || dsp->NumOutputChannels() != 1)
        {
            result.error = "channels";
            return result;
        }

        result.expectedRate = dsp->GetExpectedSampleRate() > 0.0 ? dsp->GetExpectedSampleRate() : modelRate;

        if (data.metadata.is_object())
        {
            if (auto found = data.metadata.find ("gear_type"); found != data.metadata.end() && found->is_string())
            {
                result.gear = String (CharPointer_UTF8 (found->get<std::string>().c_str())).trim();
                result.includesSpeaker = result.gear.containsIgnoreCase ("cab");
            }

            if (auto found = data.metadata.find ("name"); found != data.metadata.end() && found->is_string())
                result.name = String (CharPointer_UTF8 (found->get<std::string>().c_str())).trim();
        }

        if (auto* slim = dynamic_cast<nam::SlimmableModel*> (dsp.get()))
        {
            slim->SetSlimmableSize (lite ? 0.0 : 1.0);   // (not real-time safe, says Core: here, before it is ever played)
            result.lite = lite;
        }

        dsp->SetPrewarmOnReset (true);
        dsp->Reset (modelRate, pieceSize);
        result.dsp = std::move (dsp);
    }
    catch (const std::exception& e)
    {
        result.dsp.reset();
        result.error = String ("unreadable: ") + e.what();
    }
    catch (...)
    {
        result.dsp.reset();
        result.error = "unreadable";
    }

    return result;
}

/*  Reads a .nam (loadNamWith). It reads a file: loader thread, or a test's own. Core's validate_nam_file is what its
    get_dsp reads a .nam with (a .wav, which get_dsp would make a "Linear" of, is never brought here). */
Loaded loadNam (const File& file, bool lite)
{
   #if JUCE_WINDOWS
    // (the path in Windows' own wide letters: narrow text is read there in the PC's code page, and a data folder
    //  under a user name with an accent, or with letters that page has not, would load none of its sounds.
    //  Tests/amp_wide_path.py)
    return loadNamWith ([&file] { return nam::validate_nam_file (std::filesystem::path (file.getFullPathName().toWideCharPointer())); }, lite);
   #else
    return loadNamWith ([&file] { return nam::validate_nam_file (std::filesystem::path (file.getFullPathName().toStdString())); }, lite);
   #endif
}

/*  THE REFERENCE WORK (docs/nam-plan.md 5d 15b, 1): what a file's time is kept beside. Two small models with their
    numbers made here, built by Core through the path every file takes (loadNamWith) and run one after the other on
    the piece the file was given: a WaveNet of the kind shared before 2026 in its smallest published shape ("nano":
    4 and 2 channels) and one in the next ("feather": 8 and 4), Tanh. About 10 and 17 microseconds a piece of 64 on
    the Mac this was written on.

    Why two: held to the slow cores (`taskpolicy -b`; a program of its own, the made-up files of Tests/amp_models.py)
    the kinds of file did not slow alike. The current kind of amp sound (A2, either size), the nano shape and an
    LSTM slowed by one factor; the wider shapes of the older kind (feather, lite, standard) by 0.86 to 0.90 of it.
    Beside a reference of the first sort the second counted 10 to 16 % low, beside one of the second sort the first
    counted 11 to 13 % high. Beside one of each, each is within about 7 %. (In Low Power Mode every kind of work was
    slowed alike, twice, and any reference would do.)

    The numbers come from a generator of this file's own with a fixed start, so they are the same on every Mac and
    in every build. NEVER CHANGED WITHOUT CHANGING costsMeasuredAs: every `beside` in every index was timed against
    exactly this. */
static nlohmann::json referenceShape (int first, int second, uint32 seed)
{
    const std::vector<int> early { 1, 2, 4, 8, 16, 32, 64 }, late { 128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512 };
    std::vector<float> weights;
    auto state = seed;

    const auto array = [&weights, &state] (int inputs, int channels, int head, const std::vector<int>& dilations, bool headBias)
    {
        const auto count = inputs * channels + (int) dilations.size() * ((channels * channels * 3 + channels) + channels + (channels * channels + channels))
                         + channels * head + (headBias ? head : 0);
        const auto size = 0.6f / std::sqrt ((float) channels);

        for (int i = 0; i < count; ++i)
        {
            state = state * 1664525u + 1013904223u;
            weights.push_back (size * ((float) (state >> 8) / 8388608.0f - 1.0f));
        }

        return nlohmann::json { { "input_size", inputs }, { "condition_size", 1 }, { "head_size", head }, { "channels", channels }, { "kernel_size", 3 },
                                { "dilations", dilations }, { "activation", "Tanh" }, { "gated", false }, { "head_bias", headBias } };
    };

    auto layers = nlohmann::json::array();
    layers.push_back (array (1, first, second, early, false));
    layers.push_back (array (first, second, 1, late, true));
    weights.push_back (0.3f);   // (the head's scale)

    return { { "version", "0.5.4" }, { "architecture", "WaveNet" }, { "sample_rate", 48000 },
             { "config", { { "layers", layers }, { "head", nullptr }, { "head_scale", 0.3 } } },
             { "weights", weights }, { "metadata", { { "loudness", -20.0 }, { "gain", 0.5 } } } };
}

/*  One for each thread that measures (the loader's; a command-line check's own): a model has a memory, and two
    threads never share one. Built the first time that thread measures. Should Core ever refuse the shapes above,
    there is no reference: `beside` is then 0 and a file counts as it was timed. */
struct ReferenceWork
{
    std::unique_ptr<nam::DSP> small, wide;

    ReferenceWork()
    {
        const auto build = [] (int first, int second, uint32 seed)
        {
            const auto shape = referenceShape (first, second, seed);
            return loadNamWith ([&shape] () -> const nlohmann::json& { return shape; }, false).dsp;
        };

        small = build (4, 2, 0x51ed270bu);
        wide = build (8, 4, 0x2545f491u);

        if (small == nullptr || wide == nullptr)
        {
            small.reset();
            wide.reset();
        }
    }

    bool there() const   { return small != nullptr; }

    void process (float** in, float** out) noexcept
    {
        small->process (in, out, pieceSize);
        wide->process (in, out, pieceSize);
    }
};

static ReferenceWork& referenceHere()
{
    static thread_local ReferenceWork work;
    return work;
}

float loudnessGainOf (nam::DSP& dsp)
{
    // (a figure that is not a number would make every sample after the model not a number: as if it had none)
    if (! dsp.HasLoudness() || ! std::isfinite (dsp.GetLoudness()))
        return 1.0f;

    return jlimit (0.05f, 20.0f, (float) Decibels::decibelsToGain (loudnessTargetDb - dsp.GetLoudness()));
}

/*  What one of this model costs, as a share of real time at 48 kHz in pieces of 64 (docs/nam-plan.md 5d 15, "The
    band's room"), AND WHAT THE REFERENCE WORK COST IN THE SAME WINDOW (5d 15b). Noise goes through the file flat
    out for sixteen windows; after each piece of the file the reference is given the same piece. A window lasts
    until the file has had 10 ms, or the two together 20 ms, and at least 32 pieces. A window's figure is its time
    inside the file's `process` divided by its pieces; THE LOWEST WINDOW is the cost. `beside` is what the
    reference cost where the file cost that: THE FILE'S LOWEST FIGURE OVER THE MIDDLE OF THE SIXTEEN WINDOWS' OWN
    RATIOS, each window's file time over its reference time (5d 15c). Not the reference's figure from the file's
    best window, as this was first built: one window's pair is one sample of a ratio that wanders on a core whose
    speed is moving, and the middle of sixteen is three to eight times steadier; and not two lowest figures from
    different windows, which do not belong together. Unslowed and steady all three are the same number. `beside`
    is worked out, so it may be lower than any figure the reference gave: `reference` is the reference's own
    lowest window, as timed, and that alone may lower this Mac's reference (Library::lowerReference). A third of
    a second at most for any file that can be played.

    Why the reference: whatever slows this thread slows both. A Mac on battery in Low Power Mode runs every thread
    but the audio thread's at half speed, and a file measured there read twice its cost; kept beside the
    reference's figure, what counts is the same (countedOf).

    Why so long: whatever thread asks (the loader is a low-priority thread that has been asleep) is raised to the
    fast cores here, and it takes longer than a few milliseconds to get there and for the core to come up to speed.
    Measured for a few milliseconds, the same file read up to three times too high and differently each time. The
    first windows are the warm-up. Why the lowest and not the middle: everything that disturbs a measurement makes
    it longer and nothing makes it shorter, so the lowest is what the file costs on a fast core with nothing in its
    way, on a quiet Mac and beside a band alike.

    `finite` says whether everything that came out of the file was a number. A model far beyond anything playable
    is not measured to the end: this runs on a fast core while the band may be playing, and the loader has other
    amps' sounds to load and free behind it. Once a quarter of a second of the file's own time has gone and the
    mean so far is over half of real time, the means so far are returned.

    The windows of the last measurement on this thread are kept for a test to print (windowsOfLast). */
struct Timed { double percent = 0.0, beside = 0.0, reference = 0.0; };

struct WindowsKept { std::array<Library::Window, 16> windows; int count = 0; };
static WindowsKept& windowsHere()   { static thread_local WindowsKept kept; return kept; }

Timed costPercentOf (nam::DSP& dsp, bool& finite)
{
    // (measured as the audio thread would run it, on the fast cores, whatever thread asks: the loader is a low
    //  priority thread, which macOS keeps on the slow cores, where the same sound costs twice as much)
   #if JUCE_WINDOWS
    const platform::MeasuringPriority raised;
   #else
    auto* raised = pthread_override_qos_class_start_np (pthread_self(), QOS_CLASS_USER_INTERACTIVE, 0);
    const ScopeGuard lower { [raised] { if (raised != nullptr) pthread_override_qos_class_end_np (raised); } };
   #endif
    auto& reference = referenceHere();
    const auto withReference = reference.there();
    finite = true;
    float in[pieceSize], out[pieceSize], aside[pieceSize];
    float* inP = in;
    float* outP = out;
    float* asideP = aside;
    Random random (7);
    constexpr auto windows = 16, leastPieces = 32;
    constexpr auto windowSeconds = 0.010, pieceSeconds = pieceSize / modelRate;
    auto best = 1.0e9, bestReference = 1.0e9, spentInAll = 0.0, besideInAll = 0.0;
    auto piecesInAll = 0;
    std::array<double, windows> ratios {};
    auto& kept = windowsHere();
    kept.count = 0;

    for (int w = 0; w < windows; ++w)
    {
        auto spent = 0.0, beside = 0.0;
        auto pieces = 0;

        while ((spent < windowSeconds && spent + beside < 2.0 * windowSeconds) || pieces < leastPieces)
        {
            for (auto& x : in)
                x = (random.nextFloat() - 0.5f) * 0.2f;

            const auto t0 = Time::getHighResolutionTicks();
            dsp.process (&inP, &outP, pieceSize);
            const auto t1 = Time::getHighResolutionTicks();

            if (withReference)
                reference.process (&inP, &asideP);

            const auto t2 = Time::getHighResolutionTicks();
            spent += Time::highResolutionTicksToSeconds (t1 - t0);
            beside += Time::highResolutionTicksToSeconds (t2 - t1);
            ++pieces;

            for (auto y : out)
                finite = finite && std::isfinite (y);

            // (a quarter of a second gone and slower than half of real time: four times what is allowed, at least)
            if (const auto mean = (spentInAll + spent) / (piecesInAll + pieces); spentInAll + spent > 0.25 && mean > 0.5 * pieceSeconds)
            {
                const auto besideMean = withReference ? asKept (100.0 * (besideInAll + beside) / (piecesInAll + pieces) / pieceSeconds) : 0.0;
                return { asKept (100.0 * mean / pieceSeconds), besideMean, besideMean };
            }
        }

        best = jmin (best, spent / pieces);
        bestReference = jmin (bestReference, beside / pieces);
        ratios[(size_t) w] = beside > 0.0 ? spent / beside : 0.0;
        kept.windows[(size_t) w] = { 100.0 * spent / pieces / pieceSeconds, 100.0 * beside / pieces / pieceSeconds };
        kept.count = w + 1;
        spentInAll += spent;
        besideInAll += beside;
        piecesInAll += pieces;
    }

    if (! withReference)
        return { asKept (100.0 * best / pieceSeconds), 0.0, 0.0 };

    // (the middle of sixteen: the mean of the eighth and the ninth)
    std::sort (ratios.begin(), ratios.end());
    const auto middle = 0.5 * (ratios[windows / 2 - 1] + ratios[windows / 2]);
    const auto percent = asKept (100.0 * best / pieceSeconds);
    return { percent, middle > 0.0 ? asKept (percent / middle) : 0.0, asKept (100.0 * bestReference / pieceSeconds) };
}

/*  The reference work by itself, the same way: the lowest of sixteen windows of 10 ms. A sixth of a second. Once a
    little after each launch (Library::timeReference), so that a Mac that was slowed when its files were measured
    counts them rightly from the first launch in which it is not. 0 if there is no reference. */
double referencePercentAlone()
{
   #if JUCE_WINDOWS
    const platform::MeasuringPriority raised;
   #else
    auto* raised = pthread_override_qos_class_start_np (pthread_self(), QOS_CLASS_USER_INTERACTIVE, 0);
    const ScopeGuard lower { [raised] { if (raised != nullptr) pthread_override_qos_class_end_np (raised); } };
   #endif
    auto& reference = referenceHere();

    if (! reference.there())
        return 0.0;

    float in[pieceSize], aside[pieceSize];
    float* inP = in;
    float* asideP = aside;
    Random random (7);
    constexpr auto pieceSeconds = pieceSize / modelRate;
    auto best = 1.0e9;

    for (int w = 0; w < 16; ++w)
    {
        auto spent = 0.0;
        auto pieces = 0;

        while (spent < 0.010 || pieces < 32)
        {
            for (auto& x : in)
                x = (random.nextFloat() - 0.5f) * 0.2f;

            const auto t0 = Time::getHighResolutionTicks();
            reference.process (&inP, &asideP);
            spent += Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
            ++pieces;
        }

        best = jmin (best, spent / pieces);
    }

    return asKept (100.0 * best / pieceSeconds);
}

/*  A cab's response, read from its file: one channel, at the file's own rate (the convolution brings it to the
    device's), no longer than longestCabSeconds, scaled so that the cab neither adds nor takes level from a broad
    signal (its energy is 1). `none`: no cab chosen, the convolution is passed by. */
struct CabResponse
{
    AudioBuffer<float> samples;
    double rate = modelRate;
    bool none = true;
};

std::unique_ptr<CabResponse> loadCab (const File& file, String& error)
{
    AudioFormatManager formats;
    formats.registerFormat (new WavAudioFormat(), true);
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels < 1 || reader->sampleRate <= 0.0)
    {
        error = "unreadable";
        return nullptr;
    }

    auto cab = std::make_unique<CabResponse>();
    cab->rate = reader->sampleRate;
    const auto length = (int) jmin ((int64) (longestCabSeconds * reader->sampleRate), reader->lengthInSamples);
    AudioBuffer<float> whole ((int) reader->numChannels, length);
    reader->read (&whole, 0, length, 0, true, true);
    cab->samples.setSize (1, length);
    cab->samples.copyFrom (0, 0, whole, 0, 0, length);   // (the first channel: a cab file is one microphone)

    if (reader->lengthInSamples > length)   // (cut short: eased out over its last 5 ms, so the cut is not a click)
    {
        const auto fade = jmin (length, (int) (0.005 * reader->sampleRate));
        cab->samples.applyGainRamp (0, length - fade, fade, 1.0f, 0.0f);
    }

    auto energy = 0.0;
    auto finite = true;

    for (int i = 0; i < length; ++i)
    {
        const auto v = (double) cab->samples.getSample (0, i);
        finite = finite && std::isfinite (v);
        energy += v * v;
    }

    if (! finite || energy < 1.0e-12)
    {
        error = "silent";
        return nullptr;
    }

    cab->samples.applyGain ((float) (1.0 / std::sqrt (energy)));
    cab->none = false;
    return cab;
}

//==============================================================================
/*  Everything on one amp's board, ready to play (docs/nam-plan.md 5d 4): a model for each of the pool's places (null:
    nothing stands there, or the pedal is missing, has no room, or could not be read) and the order of the stages,
    left to right. One object, because the order and the models are a pair that must change on the same sample
    (docs/realtime-rules.md 3.1). Built whole on the loader thread for every change of a board, and freed there: the
    audio thread exchanges its pointers with the ones it plays and hands the object back, now holding the old ones. */
struct Board
{
    Model* model[pedalPlaces] = {};
    bool turnedOver[pedalPlaces] = {};     // the pedal turns the signal upside down: the clean side of its Blend is turned to match
    int8 order[pedalPlaces + 1] = { -1 };  // -1: the Boost; 0 to pedalPlaces - 1: that place
    int count = 1;
    int asked = 0;                         // which request this is (Impl::askedSerial as it was asked)

    Board() = default;
    Board (const Board&) = delete;
    Board& operator= (const Board&) = delete;

    ~Board()
    {
        for (auto* m : model)
            delete m;
    }
};

/*  Whether a pedal turns the signal upside down (5d 4.9). Loader thread, the model sized and warm: 4096 samples of
    quiet noise (-40 dB) through it, and its output held against its input. Many pedals do, and a Blend of such a
    pedal with the clean signal would cancel. */
bool turnsOver (nam::DSP& dsp)
{
    float in[pieceSize], out[pieceSize];
    float* inP = in;
    float* outP = out;
    Random random (11);
    std::vector<float> x, y;
    x.reserve (4096);
    y.reserve (4096);

    for (int b = 0; b < 4096 / pieceSize; ++b)
    {
        for (auto& v : in)
            v = (random.nextFloat() - 0.5f) * 0.0346f;   // (uniform, 0.01 rms)

        dsp.process (&inP, &outP, pieceSize);
        x.insert (x.end(), in, in + pieceSize);
        y.insert (y.end(), out, out + pieceSize);
    }

    auto mean = 0.0;

    for (auto v : y)
        mean += v;

    mean /= (double) y.size();
    auto xy = 0.0, xx = 0.0, yy = 0.0;

    for (size_t i = 0; i < x.size(); ++i)
    {
        const auto a = (double) x[i], b = (double) y[i] - mean;
        xy += a * b;
        xx += a * a;
        yy += b * b;
    }

    const auto against = xy / std::sqrt (xx * yy + 1.0e-30);
    return std::isfinite (against) && against < (double) turnsOverBelow;
}

/*  A pedal's model, ready to play, or null if its file cannot be played. Loader thread. `loadNam` is the one door,
    as for an amp sound (docs/realtime-rules.md 3.4); a file that holds two sizes is built at the smaller, always
    (5d 3.4: a pedal must not sound different because another player added one). */
Model* buildPedal (const File& file, bool& turnedOver)
{
    auto loaded = loadNam (file, true);

    if (loaded.dsp == nullptr || ! sameRate (loaded.expectedRate, modelRate))
        return nullptr;

    auto model = std::make_unique<Model>();
    model->gain = loudnessGainOf (*loaded.dsp);
    turnedOver = turnsOver (*loaded.dsp);
    model->dsp = std::move (loaded.dsp);
    model->kind = Model::Kind::nam;

    // (the noise is played out of it, so that it is handed over at rest, and where it rests is measured)
    float in[pieceSize] = {}, out[pieceSize] = {};
    float* inP = in;
    float* outP = out;

    for (int i = 0; i < pedalRestSamples / pieceSize; ++i)
        model->dsp->process (&inP, &outP, pieceSize);

    model->findRest();
    return model.release();
}

//==============================================================================
/*  How a model or a cab crosses threads (docs/nam-plan.md 2.5). The loader thread puts a finished one in `incoming`.
    The audio thread, at the start of a block and only when `outgoing` is empty, takes it; what it replaces goes into
    `outgoing`; the loader empties `outgoing` and frees it. The audio thread never frees and never waits: if the
    loader has not emptied `outgoing` yet, the next change waits for a later block. */
template <typename Thing>
struct Slot
{
    std::atomic<Thing*> incoming { nullptr }, outgoing { nullptr };

    ~Slot()
    {
        delete incoming.load();
        delete outgoing.load();
    }

    void freeOutgoing()   { delete outgoing.exchange (nullptr, std::memory_order_acq_rel); }
};

/*  Shared by one amp and the loader's work for it, so that work finishing after the amp has gone has somewhere to
    put its result (it is freed with the last holder). */
struct Exchange
{
    Slot<Model> model;
    Slot<CabResponse> cab;
    Slot<Board> board;   // (kept to `exchange`, as the others: docs/realtime-rules.md 3.4)

    // Between the loader thread and the message thread only, never the audio thread: a load that was overtaken by a
    // later request, or by a change of the device's rate, is dropped instead of published.
    std::mutex publishing;
    int modelSerial = 0, cabSerial = 0, boardSerial = 0;

    std::atomic<int> working { 0 };          // loads asked for and not yet finished
    std::atomic<bool> modelFailed { false }, cabFailed { false };   // the file is here and could not be read
    std::atomic<bool> pedalFailed[pedalPlaces] = {};                // the same, for the pedal in each place
    std::atomic<bool> lite { false };        // the amp sound last built was built at its smaller size
};

/*  The amp's own thread, one for the app, low priority: reads and builds models and cabs, checks files a player adds,
    and frees what the audio thread has done with. */
class Loader final : private Thread
{
public:
    Loader() : Thread ("Live Room amp loader")
    {
        // As the NAM plugin does: the older amp sounds cost about a third less. One switch for the whole of Core,
        // thrown once, here, before any model is built or played (it is not safe to throw beside either).
        static std::once_flag once;
        std::call_once (once, [] { nam::activations::Activation::enable_fast_tanh(); });
        startThread (Thread::Priority::low);
    }

    ~Loader() override
    {
        signalThreadShouldExit();
        wake.signal();
        stopThread (10000);
    }

    void add (std::function<void()> job)
    {
        {
            const std::lock_guard<std::mutex> guard (lock);
            jobs.push_back (std::move (job));
        }

        wake.signal();
    }

    void watch (const std::shared_ptr<Exchange>& exchange)
    {
        const std::lock_guard<std::mutex> guard (lock);
        watched.push_back (exchange);
    }

    /** Called by the message thread after it has published something or asked for a load: for the next few seconds
        the loader looks every 20 ms for what the audio thread has handed back. */
    void expectReturns()
    {
        lookUntil.store (Time::getMillisecondCounter() + 4000);
        wake.signal();
    }

    dsp::ConvolutionMessageQueue cabQueue { 256 };   // one background thread for every amp's convolution (JUCE's own)

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            const auto busy = (int32) (lookUntil.load() - Time::getMillisecondCounter()) > 0;
            wake.wait (busy ? 20 : 1000);

            for (;;)
            {
                std::function<void()> job;

                {
                    const std::lock_guard<std::mutex> guard (lock);

                    if (jobs.empty())
                        break;

                    job = std::move (jobs.front());
                    jobs.pop_front();
                }

                job();
                sweep();   // (between jobs too: a returned model is not kept waiting behind a slow file)

                if (threadShouldExit())
                    return;
            }

            sweep();
        }
    }

    void sweep()
    {
        std::vector<std::shared_ptr<Exchange>> alive;

        {
            const std::lock_guard<std::mutex> guard (lock);
            watched.erase (std::remove_if (watched.begin(), watched.end(), [] (const auto& w) { return w.expired(); }), watched.end());

            for (auto& w : watched)
                if (auto e = w.lock())
                    alive.push_back (std::move (e));
        }

        for (auto& e : alive)
        {
            e->model.freeOutgoing();
            e->cab.freeOutgoing();
            e->board.freeOutgoing();
        }
    }

    std::mutex lock;
    std::deque<std::function<void()>> jobs;
    std::vector<std::weak_ptr<Exchange>> watched;
    WaitableEvent wake;
    std::atomic<uint32> lookUntil { 0 };
};

//==============================================================================
// Plain filters, written here: a biquad in the transposed second form. New coefficients are not jumped to: they are
// glided to, a little each sample, over the piece that follows (`over`), so a knob turned while a note rings makes
// no step in the sound. The first coefficients after `fresh()` are taken at once (nothing is playing through it yet).
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
    float to[5] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f }, by[5] = {};
    int over = 0, left = 0;
    bool taken = false;

    void clear()   { z1 = z2 = 0.0f; }
    void fresh()   { taken = false; left = 0; clear(); }

    // the samples the next new coefficients are glided over (the piece about to be made)
    void glideOver (int samples)   { over = samples; }

    forcedinline float tick (float x) noexcept
    {
        if (left > 0)
        {
            if (--left == 0)   { b0 = to[0]; b1 = to[1]; b2 = to[2]; a1 = to[3]; a2 = to[4]; }
            else               { b0 += by[0]; b1 += by[1]; b2 += by[2]; a1 += by[3]; a2 += by[4]; }
        }

        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        to[0] = (float) (nb0 / na0); to[1] = (float) (nb1 / na0); to[2] = (float) (nb2 / na0);
        to[3] = (float) (na1 / na0); to[4] = (float) (na2 / na0);

        if (! taken || over < 2)
        {
            b0 = to[0]; b1 = to[1]; b2 = to[2]; a1 = to[3]; a2 = to[4];
            left = 0;
            taken = true;
            return;
        }

        const float now[5] = { b0, b1, b2, a1, a2 };

        for (int i = 0; i < 5; ++i)
            by[i] = (to[i] - now[i]) / (float) over;

        left = over;
    }

    // (the usual "cookbook" forms)
    void peak (double rate, double hz, double q, double db)
    {
        const auto a = std::pow (10.0, db / 40.0), w = MathConstants<double>::twoPi * hz / rate, alpha = std::sin (w) / (2.0 * q), c = std::cos (w);
        set (1.0 + alpha * a, -2.0 * c, 1.0 - alpha * a, 1.0 + alpha / a, -2.0 * c, 1.0 - alpha / a);
    }

    void lowShelf (double rate, double hz, double db)
    {
        const auto a = std::pow (10.0, db / 40.0), w = MathConstants<double>::twoPi * hz / rate, c = std::cos (w);
        const auto beta = 2.0 * std::sqrt (a) * std::sin (w) / std::sqrt (2.0);
        set (a * ((a + 1.0) - (a - 1.0) * c + beta), 2.0 * a * ((a - 1.0) - (a + 1.0) * c), a * ((a + 1.0) - (a - 1.0) * c - beta),
             (a + 1.0) + (a - 1.0) * c + beta, -2.0 * ((a - 1.0) + (a + 1.0) * c), (a + 1.0) + (a - 1.0) * c - beta);
    }

    void highShelf (double rate, double hz, double db)
    {
        const auto a = std::pow (10.0, db / 40.0), w = MathConstants<double>::twoPi * hz / rate, c = std::cos (w);
        const auto beta = 2.0 * std::sqrt (a) * std::sin (w) / std::sqrt (2.0);
        set (a * ((a + 1.0) + (a - 1.0) * c + beta), -2.0 * a * ((a - 1.0) + (a + 1.0) * c), a * ((a + 1.0) + (a - 1.0) * c - beta),
             (a + 1.0) - (a - 1.0) * c + beta, 2.0 * ((a - 1.0) - (a + 1.0) * c), (a + 1.0) - (a - 1.0) * c - beta);
    }

    void highPass (double rate, double hz)
    {
        const auto w = MathConstants<double>::twoPi * hz / rate, c = std::cos (w), alpha = std::sin (w) / std::sqrt (2.0);
        set ((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
    }
};

/*  A knob's value on its way to a filter: eased toward where the knob is, a step each piece, and the filter is given
    new coefficients only while it moves (realtime-rules 8: a filter whose coefficients are eased, never jumped). */
struct Eased
{
    float now = 0.0f, used = -1.0e9f;

    void snap (float target)   { now = target; used = -1.0e9f; }

    // true when the filter needs new coefficients for `now`
    bool step (float target, float share, float fine)
    {
        if (exactlyEqual (now, target) && exactlyEqual (used, now))
            return false;

        now += (target - now) * share;

        if (std::abs (target - now) < fine)
            now = target;

        used = now;
        return true;
    }
};

float knobToDb (float knob, float dbAtEnds)   { return (knob - 5.0f) / 5.0f * dbAtEnds; }

//==============================================================================
// (what the knobs mean)
constexpr float gainDbAtEnds = 20.0f;      // Gain: 0 to 10 is -20 to +20 dB into the amp sound, 5 is as it comes
constexpr float bassDb = 12.0f, middleDb = 10.0f, trebleDb = 10.0f, presenceDb = 8.0f;
constexpr double bassHz = 150.0, middleHz = 550.0, trebleHz = 2200.0, presenceHz = 5200.0;
constexpr float driveDbAtTen = 20.0f;      // Boost's Drive: 0 to 10 is 0 to +20 dB of clean gain
float tightHz (float knob)    { return 20.0f * std::pow (25.0f, knob / 10.0f); }          // Boost's Tight: 20 Hz to 500 Hz of low cut
float volumeGain (float knob) { return knob <= 0.0f ? 0.0f : std::pow (knob / 5.0f, 2.5f); }   // Volume: 0 is silence, 5 as it comes, 10 about +15 dB

// Input, as a gain. Its 0 dB is exactly 1, so that at 0 dB the amp is sample for sample the amp without the knob. The
// knob's 0 dB is not always the number 0: set through a plugin's 0-to-1 value it comes back as 0.0000002 dB. Whatever
// reads "0.0 dB" (and is left out of the settings as 0 dB) is 1; the knob's next step is 0.1 dB away.
float trimOf (float db)       { return std::abs (db) < 0.005f ? 1.0f : Decibels::decibelsToGain (db); }

// A pedal's Level and Drive, as a gain: 5 is exactly 1, by the rule Input's 0 dB is (the knob's next step is 0.024 dB away).
float pedalGain (float knob)  { return trimOf (knobToDb (knob, pedalDbAtEnds)); }
bool toneAtRest (float knob)  { return std::abs (knob - 5.0f) < 0.005f; }

/*  A parameter that can be hidden (5d 5.3): the pool's fifteen, and the Boost's three while it is off the board.
    Hidden, it is not automatable, which is what the phones' list leaves out and `param` refuses
    (PluginParameters.h, Remote.cpp): a phone can never switch on something that is not drawn. The flag is the
    message thread's to set; the audio thread never reads it (a hidden parameter is put at rest, and the audio thread
    reads parameters). */
struct HidableKnob final : AudioParameterFloat
{
    using AudioParameterFloat::AudioParameterFloat;
    bool isAutomatable() const override   { return shown.load (std::memory_order_relaxed); }
    std::atomic<bool> shown { true };
};

struct HidableSwitch final : AudioParameterBool
{
    using AudioParameterBool::AudioParameterBool;
    bool isAutomatable() const override   { return shown.load (std::memory_order_relaxed); }
    std::atomic<bool> shown { true };
};

struct PlaceParameters
{
    HidableSwitch* on = nullptr;
    HidableKnob* drive = nullptr;
    HidableKnob* tone = nullptr;
    HidableKnob* blend = nullptr;
    HidableKnob* level = nullptr;
    AudioProcessorParameterGroup* group = nullptr;
};
}

//==============================================================================
void setQuality (Quality q)   { qualityNow.store ((int) q); }
Quality quality()             { return (Quality) qualityNow.load(); }

PluginDescription description()
{
    PluginDescription d;
    d.name = pluginName;
    d.descriptiveName = pluginName;
    d.pluginFormatName = formatName;
    d.category = "Amp";
    d.manufacturerName = String::fromUTF8 (makerLine);
    d.version = "1";
    d.fileOrIdentifier = pluginIdentifier;
    d.uniqueId = d.deprecatedUid = pluginUid;
    d.isInstrument = false;
    d.numInputChannels = 1;
    d.numOutputChannels = 2;   // (two sides since the Doubler, docs/nam-plan.md 5e 3; the same on both while it is off)
    return d;
}

bool isAmp (const PluginDescription& d)   { return d.pluginFormatName == formatName && d.uniqueId == pluginUid; }

//==============================================================================
struct Processor::Impl final : AudioProcessorParameter::Listener
{
    explicit Impl (Processor& p) : owner (p), convolution (loader->cabQueue)
    {
        exchange = std::make_shared<Exchange>();
        loader->watch (exchange);
    }

    ~Impl() override
    {
        // (message thread, with the amp out of the graph: nothing is processing)
        delete current;
        delete next;
        delete nextBoard;

        for (auto& s : stages)
            delete s.model;
    }

    Processor& owner;
    SharedResourcePointer<Loader> loader;
    std::shared_ptr<Exchange> exchange;

    // The parameters (owned by the processor's tree). Read on the audio thread as atomics.
    AudioParameterFloat* input = nullptr;
    AudioParameterFloat* gate = nullptr; AudioParameterBool* gateOn = nullptr; AudioParameterFloat* output = nullptr;
    AudioParameterFloat* transpose = nullptr;
    AudioParameterBool* doublerOn = nullptr; AudioParameterFloat* doublerSpread = nullptr;
    AudioParameterBool* boostOn = nullptr; AudioParameterFloat* drive = nullptr; AudioParameterFloat* tight = nullptr;
    AudioParameterFloat* gain = nullptr; AudioParameterFloat* bass = nullptr; AudioParameterFloat* middle = nullptr;
    AudioParameterFloat* treble = nullptr; AudioParameterFloat* presence = nullptr; AudioParameterFloat* volume = nullptr;
    AudioParameterBool* ampOn = nullptr;   // the switch on the head (after `volume`: `cabOn` stays last)
    AudioParameterBool* cabOn = nullptr;

    // The pool (5d 5.3): parameters for three places, whatever stands in them; and the Boost's three, which hide too.
    PlaceParameters pool[pedalPlaces];
    HidableSwitch* boostShown = nullptr;
    HidableKnob* driveShown = nullptr;
    HidableKnob* tightShown = nullptr;
    AudioProcessorParameterGroup* boostGroup = nullptr;

    /*  The Doubler's switch has been set (docs/nam-plan.md 5e 5): the engine is told when it is not what the engine
        was last told, on the message thread, where the switch is only ever set (the page, a phone's `param`, a
        scene). Set from any other thread nothing is told from here, and nothing is posted: posting is not for the
        audio thread. The engine looks at Processor::doubled() on its own timer as well. */
    bool doubledTold = false;   // what the engine was last told (message thread)

    void parameterValueChanged (int, float value) override
    {
        const auto on = value > 0.5f;

        if (MessageManager::existsAndIsCurrentThread())
        {
            if (on != doubledTold)
            {
                doubledTold = on;

                if (owner.libraryAlive != nullptr && owner.library.doubledChanged != nullptr)
                    owner.library.doubledChanged();
            }
        }
    }

    void parameterGestureChanged (int, bool) override {}

    bool inPool (const AudioProcessorParameter* p) const
    {
        for (const auto& q : pool)
            if (p == q.on || p == q.drive || p == q.tone || p == q.blend || p == q.level)
                return true;

        return false;
    }

    //==========================================================================
    // From here down: the audio thread's own, touched elsewhere only in prepare (which never runs beside a block).
    double rate = 0.0;
    bool prepared = false;
    std::atomic<bool> resetAsked { false };

    Model* current = nullptr;   // what plays. Null until the first one arrives: silence
    Model* next = nullptr;      // taken from `incoming`, waiting for the fade down to end
    enum class Swap { steady, down, up } swap = Swap::steady;
    float swapGain = 1.0f, swapStep = 0.0f;

    dsp::Convolution convolution;
    bool cabLoaded = false;

    float gateEnvelope = 0.0f, gateGain = 1.0f, gateRelease = 0.0f, gateAttackShare = 0.0f, gateReleaseShare = 0.0f;
    int gateHold = 0, gateHoldSamples = 0;
    bool gateOpen = true;

    Biquad boostCut, eqBass, eqMiddle, eqTreble, eqPresence;
    Eased tightNow, bassNow, middleNow, trebleNow, presenceNow;
    float easeShare = 1.0f;
    SmoothedValue<float> trimGain, boostMix, driveGain, inputGain, outputGain;   // (trimGain: Input; inputGain: the amp's Gain knob)

    float pre[pieceSize] = {}, post[pieceSize] = {}, gateNow[pieceSize] = {};

    /*  The board as it plays (docs/nam-plan.md 5d 4). Every amp starts with the Boost alone, and plays that until a
        Board arrives. A stage is one of the pool's places: its model (the audio thread's while it is here; it came
        in a Board and leaves in one), and the memory of our own processing around it. */
    struct Stage
    {
        Model* model = nullptr;
        bool turnedOver = false;
        SmoothedValue<float> mix, drive, blend, level;   // the footswitch's fade, and the three knobs that are levels
        Biquad shelf;                                    // Tone
        Eased toneNow;
        float toneHeld = 5.0f;                           // Tone as last read (held while a board is on its way)
        bool playing = false;                            // its fade is not at 0: the model runs and the ramps are advanced
        int restLeft = 0;                                // samples of silence still to go through the model after the fade reached 0
    };
    Stage stages[pedalPlaces];
    int8 stageOrder[pedalPlaces + 1] = { -1 };
    int stageCount = 1;
    bool boostOnBoard = true;
    Board* nextBoard = nullptr;   // taken from `incoming`, waiting for the fade down to end

    /*  A board on its way (5d 4.3: a change of board is heard as one dip, and as nothing before it). The message
        thread sets the new board's parameters when it asks for the board: a pedal taken off has its switch put to
        off, one put on has its switch on, a place may be given to another pedal. None of that may be heard on the
        board that is still playing. So the message thread counts `askedSerial` up BEFORE it touches a parameter of
        the board, each Board carries the count it was asked at, and while the two differ the audio thread holds
        every stage's footswitch and knobs where they were. Every count asked for arrives (a request overtaken is
        followed by the one that overtook it; a change of rate asks again), so the hold always ends. */
    std::atomic<int> askedSerial { 0 };
    int takenSerial = 0;
    bool held = false;            // (this piece: a board is on its way)
    float wetIn[pieceSize] = {}, wetOut[pieceSize] = {};

    /*  The dip of this piece, sample by sample (1 while nothing is changing). The amp sound's output is multiplied
        by it, as it always was. While a BOARD is being changed (`boardDip`) so is what goes into the board and what
        comes out of it: the amp sound stays through a change of board, and it has a memory. Exchanged under a mute
        of the amp's output alone, the old board's last sample and the new board's first would stand next to each
        other in what the amp sound is given, a step as large as the signal, and the amp sound would go on answering
        that step after its output had faded back in (measured with the made-up sounds, whose memory is as long as
        their shape allows: steps up to four times the steady sound's). So the board's own signal is faded down to
        nothing before the exchange and up from nothing after it: the old pedals wind down, the new ones start from
        rest on a signal that grows, and the amp sound is given no step at all. The gate has listened before this. */
    float fadeNow[pieceSize] = {};
    bool boardDip = false;

    /*  The switch on the head (`ampOn`; the owner, 2026-12-17; realtime-rules 3.10). Off, the amp is passed by: Gain,
        the amp sound, the tone controls and Volume. What the board hands on goes, through the gate's closing, straight
        to the cab, the Doubler and Output level, as a modeller does with its amp block off.

        The two ways cross over in `ampFadeSeconds`, sample by sample (`ampMix`: 1 the amp, 0 past it), and what goes
        INTO the amp is faded with the same numbers: switched off, the amp sound winds down on a signal that shrinks to
        nothing; switched on, it starts from rest on a signal that grows, and is never given a step (as a change of
        board: `fadeNow`, above). Neither way has a delay (the amp sound looks only backwards, the tone controls are
        filters with none; what does delay, Transpose, stands before both), so the two are the same piece of time,
        sample for sample, and nothing combs while they cross.

        On, with the fade over, nothing here touches a sample: the amp is, bit for bit, the amp it was before it had
        the switch (--test-amp holds the prints). Off, with the fade over, the amp sound is run on silence for
        `ampRestSamples` more, so that it is at rest when it is next switched on, and then not at all (as a pedal:
        runStage); the tone controls are cleared and start fresh, where their knobs then are. The switch is read once
        for each piece; nothing is allocated and nothing is locked.

        Volume is the head's, and is passed by with it; but it is applied after the cab, in `outputGain`, one gain
        for both ways (moving it would move bits of the amp as it was). So a switch is two changes, the crossing
        (`mixOn`) and Volume's share of that gain going in or out (`volumeIn`, on outputGain's own ramp), and they
        are made ONE AFTER THE OTHER, whichever makes the sound quieter first (`ampLead` counts the first one out).
        Made together, with Volume far from 5, the way past the amp would be heard for a moment at the amp's Volume,
        or the amp at none: a bump as large as the knob's range. With Volume at 5 there is nothing to put in order
        and the crossing starts at once. */
    SmoothedValue<float> ampMix;
    bool ampPlaying = true;          // the amp sound is run and heard, or fading (false: passed by, at rest or coming to it)
    int ampRestLeft = 0;             // samples of silence still to go through the amp sound after the fade reached 0
    bool mixOn = true;               // where the crossing is going (ampMix's target)
    bool volumeIn = true;            // Volume is in outputGain's target
    int ampLead = 0;                 // samples before the second of a switch's two changes is begun
    float dry[pieceSize] = {}, mixNow[pieceSize] = {};

    // Transpose (docs/nam-plan.md 5c): our own pitch shifter, all of it in this object (Source/AmpTranspose.h)
    Transposer transposer;
    bool transposeTold = false;   // (the test's read-out of its delay is written only while it runs, and once after)

    /*  The Doubler (docs/nam-plan.md 5e): a second take of the finished sound for the right side, all of it in this
        object (Source/AmpDoubler.h: a ring of 8192 samples and a handful of numbers; nothing is allocated).
        `heard` is the player's sound after Transpose and before the board, the same piece of time as what the
        doubler copies: it looks for struck notes there. `secondTake` is what it fills. `spare` is the right side
        of a block that was handed over with one channel. The counts are the class's own, added up here so that a
        clear() does not take them back to nothing, and given to other threads through the owner's atomics. */
    Doubler doubler;
    float heard[pieceSize] = {}, secondTake[pieceSize] = {}, spare[pieceSize] = {};
    long doublerAttacksSeen = 0, doublerTurnsSeen = 0;
    int doublerAttacksTotal = 0, doublerTurnsTotal = 0;
    bool doublerTold = false;

    void tellOfDoubler() noexcept
    {
        if (! (doubler.active() || doublerTold))
            return;

        const auto attacks = doubler.attacksTaken(), turns = doubler.spreadTurnsTaken();

        if (attacks > doublerAttacksSeen)   doublerAttacksTotal += (int) (attacks - doublerAttacksSeen);
        if (turns > doublerTurnsSeen)       doublerTurnsTotal += (int) (turns - doublerTurnsSeen);

        doublerAttacksSeen = attacks;   // (back at nothing after a clear(): counted on from there)
        doublerTurnsSeen = turns;
        doublerTold = doubler.active();
        owner.doublerAttacksNow.store (doublerAttacksTotal, std::memory_order_relaxed);
        owner.doublerTurnsNow.store (doublerTurnsTotal, std::memory_order_relaxed);
        owner.doublerDistanceNow.store (doublerTold ? (float) ((double) doubler.distanceNow() / doubler.samplesPerMs()) : 0.0f, std::memory_order_relaxed);
    }

    // (everything in the amp that remembers sound, cleared where nothing of it may be heard again: reset, and the
    //  last look's refusal. `set` first: clear() puts the doubler where its switch is, with no fade.)
    void clearDoubler() noexcept
    {
        doubler.set (doublerOn->get(), doublerSpread->get());
        doubler.clear();
    }

    //==========================================================================
    void prepare (double newRate)
    {
        // (a change of amp sound caught half-way, the old one still fading out: finished here, where nothing is playing)
        if (next != nullptr)
        {
            delete current;
            current = next;
            next = nullptr;
        }

        rate = newRate;
        swap = Swap::steady;
        swapGain = 1.0f;
        swapStep = (float) (1.0 / (swapFadeSeconds * rate));

        gateEnvelope = 0.0f;
        gateGain = 1.0f;
        gateOpen = true;
        gateHold = 0;
        gateHoldSamples = (int) (0.05 * rate);
        gateRelease = (float) std::exp (-1.0 / (0.010 * rate));
        gateAttackShare = (float) (1.0 - std::exp (-1.0 / (0.001 * rate)));
        gateReleaseShare = (float) (1.0 - std::exp (-1.0 / (0.060 * rate)));
        easeShare = (float) (1.0 - std::exp (-(double) pieceSize / (0.030 * rate)));

        for (auto* s : { &trimGain, &boostMix, &driveGain, &inputGain, &outputGain })
            s->reset (rate, gainRampSeconds);

        for (auto& s : stages)
            for (auto* v : { &s.mix, &s.drive, &s.blend, &s.level })
                v->reset (rate, gainRampSeconds);

        // (a change of board caught half-way, as the amp sound above. The Board goes back for the loader to free: its
        //  `outgoing` is empty, which takeArrivals saw to before it took this one. It snaps every stage.
        //  A board overtaken since is handed back there, not played: 5d 15.)
        readBoard (takenSerial);   // (nothing is playing: every stage is put where the parameters are)

        for (int i = 0; i < pedalPlaces; ++i)
            startStage (i);

        if (nextBoard != nullptr)
            takeBoard();

        boardDip = false;

        trimGain.setCurrentAndTargetValue (trimOf (input->get()));
        boostMix.setCurrentAndTargetValue (boostWanted ? 1.0f : 0.0f);
        driveGain.setCurrentAndTargetValue (Decibels::decibelsToGain (drive->get() / 10.0f * driveDbAtTen));
        inputGain.setCurrentAndTargetValue (Decibels::decibelsToGain (knobToDb (gain->get(), gainDbAtEnds)));
        // (the head's switch: where it is set, with no fade. Off, Volume is passed by with the rest of the head)
        ampMix.reset (rate, ampFadeSeconds);
        ampPlaying = mixOn = volumeIn = ampOn->get();
        ampMix.setCurrentAndTargetValue (ampPlaying ? 1.0f : 0.0f);
        ampRestLeft = ampPlaying ? 0 : ampRestSamples;   // (off: an amp sound that played before this is run to rest)
        ampLead = 0;
        outputGain.setCurrentAndTargetValue ((volumeIn ? volumeGain (volume->get()) : 1.0f) * Decibels::decibelsToGain (output->get()));
        tightNow.snap (tight->get());
        bassNow.snap (bass->get());
        middleNow.snap (middle->get());
        trebleNow.snap (treble->get());
        presenceNow.snap (presence->get());
        freshFilters();

        transposer.prepare (rate);                                  // (nothing is allocated: realtime-rules 3.4)
        transposer.setSemitones (roundToInt (transpose->get()));
        transposer.clear();                                         // (as the knobs above: where it is set, with no fade)

        doubler.set (doublerOn->get(), doublerSpread->get());       // (before prepare, which puts it where its switch is: 5e 14)
        doubler.prepare (rate);                                     // (nothing is allocated; clears)

        convolution.prepare ({ rate, (uint32) pieceSize, 1 });   // (keeps the cab it had, brought to the new rate)
        prepared = true;
    }

    void clearFilters()
    {
        for (auto* f : { &boostCut, &eqBass, &eqMiddle, &eqTreble, &eqPresence })
            f->clear();

        for (auto& s : stages)
            s.shelf.clear();
    }

    //==========================================================================
    // The board's stages. The audio thread (and prepare, which never runs beside a block).

    /*  The board's switches and knobs, read in this one place: the parameters FIRST, the count LAST (5d 15, "The
        hold"). The message thread counts `askedSerial` up before it writes a parameter of a new board. So if the
        count read afterwards is still `expected`, no count-up came before that read, and none of the writes that
        follow a count-up came before the parameters' reads either: nothing in `knobsNow` was written for a later
        board. Read the other way round (the count, then the parameters), a count that says "nothing is on its way"
        can be followed by a parameter of the new board: it is heard on the old board for one piece, and from the
        next piece the hold keeps it there until the dip (measured by the review: 48 changes of board in 1000).

        Nothing else on the audio thread calls get() on a parameter of the pool or on `boostOn`. */
    struct Knobs
    {
        bool on = false;
        float drive = 5.0f, tone = 5.0f, blend = 10.0f, level = 5.0f;   // (each at rest, as the parameters start)
    };
    Knobs knobsNow[pedalPlaces];
    bool boostWanted = false;

    bool readBoard (int expected) noexcept
    {
        for (int i = 0; i < pedalPlaces; ++i)
        {
            const auto& q = pool[i];
            knobsNow[i] = { q.on->get(), q.drive->get(), q.tone->get(), q.blend->get(), q.level->get() };
        }

        boostWanted = boostOn->get();
        return askedSerial.load (std::memory_order_acquire) == expected;
    }

    // A stage as a new one starts: its fade where its footswitch is, its levels where its knobs are, its Tone fresh.
    // (From knobsNow: readBoard comes first.)
    void startStage (int i) noexcept
    {
        auto& s = stages[i];
        const auto& k = knobsNow[i];
        s.mix.setCurrentAndTargetValue (k.on ? 1.0f : 0.0f);
        s.playing = s.mix.getTargetValue() > 0.0f;
        s.restLeft = 0;   // (a model comes from the loader at rest)
        startKnobs (s, k);
    }

    void startKnobs (Stage& s, const Knobs& k) noexcept
    {
        s.drive.setCurrentAndTargetValue (pedalGain (k.drive));
        s.level.setCurrentAndTargetValue (pedalGain (k.level));
        s.blend.setCurrentAndTargetValue (jlimit (0.0f, 1.0f, k.blend * 0.1f));
        s.toneHeld = k.tone;
        s.toneNow.snap (s.toneHeld);
        s.shelf.fresh();
    }

    /*  At the bottom of a dip (the swap gain at 0), or in prepare: the Board that arrived becomes the board that
        plays. Pointers are exchanged place by place, the order is copied, every stage starts as a new one does (the
        Boost too), and the Board object, now holding the models that were playing, goes into `outgoing` for the
        loader to free. Bounded by the three places; no lock, nothing allocated, nothing freed.

        A Board that a later request has overtaken is not played (5d 15): the parameters may be the later board's
        already, and this one would be played with them, held, until the later one comes. It is handed straight
        back with nothing exchanged and nothing snapped; the board that plays goes on playing, held, and fades in
        again; the later board follows in a dip of its own (every count asked for arrives). */
    void takeBoard() noexcept
    {
        if (! readBoard (nextBoard->asked))
        {
            exchange->board.outgoing.store (nextBoard, std::memory_order_release);   // (empty: takeArrivals saw to it)
            nextBoard = nullptr;
            owner.boardsPassed.fetch_add (1, std::memory_order_relaxed);
            return;
        }

        for (int i = 0; i < pedalPlaces; ++i)
        {
            std::swap (stages[i].model, nextBoard->model[i]);
            stages[i].turnedOver = nextBoard->turnedOver[i];
            startStage (i);
        }

        stageCount = jlimit (0, pedalPlaces + 1, nextBoard->count);
        boostOnBoard = false;

        for (int k = 0; k < stageCount; ++k)
        {
            stageOrder[k] = nextBoard->order[k];
            boostOnBoard = boostOnBoard || stageOrder[k] < 0;
        }

        boostMix.setCurrentAndTargetValue (boostWanted ? 1.0f : 0.0f);
        driveGain.setCurrentAndTargetValue (Decibels::decibelsToGain (drive->get() / 10.0f * driveDbAtTen));
        tightNow.snap (tight->get());
        boostCut.fresh();

        takenSerial = nextBoard->asked;
        exchange->board.outgoing.store (nextBoard, std::memory_order_release);   // (empty: takeArrivals saw to it)
        nextBoard = nullptr;
        owner.boards.fetch_add (1, std::memory_order_relaxed);
    }

    /*  One added pedal over the piece in `pre`, in place (5d 5.1):
            in -> Drive -> the file (its offset taken out, evened) -> Tone -> Blend with "in" -> Level -> the footswitch's fade against "in".
        Off, and its fade at 0, it is not there: the model is not run and the samples are not touched; its ramps are
        not advanced (they start where the knobs are when it next comes on, under the fade). After the fade has
        reached 0 the model is run on silence for 8192 more samples, so that it is at rest when it is next switched
        on, and then not at all. */
    void runStage (Stage& s, const Knobs& k, int n) noexcept
    {
        if (s.model == nullptr)   // (nothing stands here, or the pedal is passed by: missing, without room, unreadable)
            return;

        // (a board on its way: the footswitch and the knobs are held where they were until it is here)
        const auto on = held ? s.mix.getTargetValue() > 0.0f : k.on;
        s.mix.setTargetValue (on ? 1.0f : 0.0f);

        if (! s.playing)
        {
            if (! on)
            {
                if (s.restLeft > 0)
                {
                    FloatVectorOperations::clear (wetIn, n);
                    s.model->process (wetIn, wetOut, n);
                    s.restLeft -= n;
                    owner.pedalPieces.fetch_add (1, std::memory_order_relaxed);
                }

                return;
            }

            s.playing = true;   // (switched on: it comes in under its fade, its knobs where they are, its Tone fresh)
            startKnobs (s, k);
        }

        if (! held)
        {
            s.drive.setTargetValue (pedalGain (k.drive));
            s.level.setTargetValue (pedalGain (k.level));
            s.blend.setTargetValue (jlimit (0.0f, 1.0f, k.blend * 0.1f));
            s.toneHeld = k.tone;
        }

        s.shelf.glideOver (n);

        if (s.toneNow.step (s.toneHeld, easeShare, 0.005f))
            s.shelf.highShelf (rate, pedalToneHz, knobToDb (s.toneNow.now, pedalToneDb));

        // (Tone at 5 and nothing gliding: the filter is passed by, so that 5 is the samples that came in)
        const auto flat = toneAtRest (s.toneNow.now) && s.shelf.left == 0;

        if (flat)
            s.shelf.clear();

        for (int i = 0; i < n; ++i)
            wetIn[i] = pre[i] * s.drive.getNextValue();

        s.model->process (wetIn, wetOut, n);
        owner.pedalPieces.fetch_add (1, std::memory_order_relaxed);
        auto finite = true;

        for (int i = 0; i < n; ++i)
            finite = finite && std::isfinite (wetOut[i]);

        if (! finite)   // (a pedal gone wrong: its input in its place for this piece, as if it were off, and counted)
        {
            s.blend.skip (n);
            s.level.skip (n);
            s.mix.skip (n);
            owner.bad.fetch_add (1, std::memory_order_relaxed);
        }
        else
        {
            const auto evened = s.model->gain;
            const auto side = s.turnedOver ? -1.0f : 1.0f;

            for (int i = 0; i < n; ++i)
            {
                const auto in = pre[i];
                auto y = wetOut[i] * evened;

                if (! flat)
                    y = s.shelf.tick (y);

                if (const auto blend = s.blend.getNextValue(); blend < 1.0f)   // (at 10 the pedal alone, as the file was made)
                    y = side * in + blend * (y - side * in);

                y *= s.level.getNextValue();
                pre[i] = in + s.mix.getNextValue() * (y - in);
            }
        }

        if (! s.mix.isSmoothing() && s.mix.getTargetValue() <= 0.0f)   // (faded right out: from the next piece it is not there)
        {
            s.playing = false;
            s.restLeft = pedalRestSamples;
        }
    }

    void freshFilters()
    {
        for (auto* f : { &boostCut, &eqBass, &eqMiddle, &eqTreble, &eqPresence })
            f->fresh();
    }

    //==========================================================================
    // The audio thread.

    void takeArrivals() noexcept
    {
        // An amp sound and a board that arrive together are one dip (docs/nam-plan.md 5d 4.3): a dip is started only
        // when nothing more is on its way for this amp (`working` is 0: every load asked for has been published or
        // dropped), and then takes what has arrived in each slot, each only if its own `outgoing` is empty.
        auto& m = exchange->model;
        auto& b = exchange->board;

        if (swap == Swap::steady && next == nullptr && nextBoard == nullptr
            && exchange->working.load (std::memory_order_acquire) == 0)
        {
            if (m.outgoing.load (std::memory_order_acquire) == nullptr && m.incoming.load (std::memory_order_acquire) != nullptr)
                next = m.incoming.exchange (nullptr, std::memory_order_acq_rel);

            if (b.outgoing.load (std::memory_order_acquire) == nullptr && b.incoming.load (std::memory_order_acquire) != nullptr)
                nextBoard = b.incoming.exchange (nullptr, std::memory_order_acq_rel);

            boardDip = nextBoard != nullptr;

            if (next != nullptr || nextBoard != nullptr)
            {
                swap = Swap::down;
                owner.dips.fetch_add (1, std::memory_order_relaxed);

                // (nothing is playing yet: nothing to fade out. But with the head switched off, or crossing, the way
                //  past the amp is heard with no amp sound at all, and a board's dip multiplies it: that fades down
                //  as any other; realtime-rules 3.10)
                if (current == nullptr && (nextBoard == nullptr || (ampPlaying && ! ampMix.isSmoothing())))
                    swapGain = 0.0f;
            }
        }

        auto& c = exchange->cab;

        if (c.outgoing.load (std::memory_order_acquire) == nullptr && c.incoming.load (std::memory_order_acquire) != nullptr)
        {
            if (auto* arrived = c.incoming.exchange (nullptr, std::memory_order_acq_rel))
            {
                // (the buffer was made on the loader thread and is moved, not copied: JUCE's own way to change a
                //  response while playing. It builds the new engine on its background thread and crosses over to
                //  it in 50 ms. Measured: no heap call here, --test-amp.)
                cabLoaded = ! arrived->none;

                if (cabLoaded)
                    convolution.loadImpulseResponse (std::move (arrived->samples), arrived->rate,
                                                     dsp::Convolution::Stereo::no, dsp::Convolution::Trim::no, dsp::Convolution::Normalise::no);

                c.outgoing.store (arrived, std::memory_order_release);
                owner.swaps.fetch_add (1, std::memory_order_relaxed);
            }
        }
    }

    void piece (float* io, float* right, int n) noexcept
    {
        // What was playing has faded to silence: the new amp sound takes the old one's place, the new board the old
        // board's, on this same sample, and they fade in.
        if (swap == Swap::down && swapGain <= 0.0f)
        {
            if (next != nullptr)
            {
                if (current != nullptr)
                    exchange->model.outgoing.store (current, std::memory_order_release);   // (empty: takeArrivals saw to it)

                current = next;
                next = nullptr;
                owner.swaps.fetch_add (1, std::memory_order_relaxed);
            }

            if (nextBoard != nullptr)
                takeBoard();

            swap = Swap::up;
        }

        // In: bad numbers out, the meter, Input; Transpose; then the gate's listening (to the clean input, after Input
        // and Transpose), the board (the boost pedal and the added pedals, in the board's order), Gain.
        auto inPeak = 0.0f;
        const auto threshold = Decibels::decibelsToGain (gate->get());
        const auto gating = gateOn->get();

        trimGain.setTargetValue (trimOf (input->get()));
        held = ! readBoard (takenSerial);   // (the board's switches and knobs for this piece, and whether they are held)

        if (! held)   // (a board on its way: the Boost's switch is held too, as the pedals' are)
            boostMix.setTargetValue (boostWanted ? 1.0f : 0.0f);

        driveGain.setTargetValue (Decibels::decibelsToGain (drive->get() / 10.0f * driveDbAtTen));
        inputGain.setTargetValue (Decibels::decibelsToGain (knobToDb (gain->get(), gainDbAtEnds)));

        for (auto* f : { &boostCut, &eqBass, &eqMiddle, &eqTreble, &eqPresence })
            f->glideOver (n);

        // (off the board, the Boost is not a stage at all: it was switched off when it was taken off, and its fade is
        //  put where its switch is when it comes back, at the bottom of that dip)
        const auto boosting = boostOnBoard && (boostMix.isSmoothing() || boostMix.getTargetValue() > 0.0f);

        if (! boosting)
        {
            boostCut.fresh();                // (out of the path: when the pedal is next switched on its low cut
            tightNow.snap (tight->get());    //  starts where the knob is, with nothing left in it)
            driveGain.skip (n);
        }
        else if (tightNow.step (tight->get(), easeShare, 0.005f))
        {
            boostCut.highPass (rate, tightHz (tightNow.now));
        }

        for (int i = 0; i < n; ++i)
        {
            auto x = io[i];

            if (! std::isfinite (x))
                x = 0.0f;

            // The meter reads the instrument as the interface gives it, before Input: the page holds it against a
            // zone that is about the interface's own level, and the knob must not move it. Then Input, ahead of
            // everything that judges or shapes the level: the gate's listening, the Boost, Gain, the amp sound. At
            // 0 dB it is a multiplication by exactly 1: the samples are the ones that came in.
            inPeak = jmax (inPeak, std::abs (x));
            pre[i] = x * trimGain.getNextValue();
        }

        // Transpose, in place (docs/nam-plan.md 5c.1): after Input, so the delay it adds stays inside this one stage,
        // and before the gate's listening, so the gate judges the very signal the amp sound is about to get. Read
        // once for each piece. At 0, once its fade has ended, it copies the piece into its ring and leaves it alone:
        // the samples are the ones that came in, and the amp is bit for bit the amp it was before it had this
        // (--test-amp holds a print from that build). Nothing in it allocates or locks; its denormals are flushed
        // with the rest of the block (ScopedNoDenormals in processBlock). The delay it adds is not reported as
        // latency, on purpose (5c.6; realtime-rules 5): do not call setLatencySamples for it.
        transposer.setSemitones (roundToInt (transpose->get()));
        transposer.process (pre, n);

        if (transposer.active() || transposeTold)
        {
            transposeTold = transposer.active();
            owner.transposeTap.store (transposeTold ? (float) transposer.tapDelay() : 0.0f, std::memory_order_relaxed);
        }

        // What the Doubler listens to (docs/nam-plan.md 5e 7): the player's sound here, after Transpose and before
        // the board. Copied in every piece, whether the Doubler is on or not: it may be switched on later in this
        // same piece, and it reads this from its first sample.
        std::memcpy (heard, pre, (size_t) n * sizeof (float));

        // The gate listens here, to the clean instrument: before the board, so that one threshold means the same with
        // a pedal on and off (it closes after the amp sound, on whatever hiss the pedals add as well).
        for (int i = 0; i < n; ++i)
        {
            const auto level = std::abs (pre[i]);
            gateEnvelope = jmax (level, gateEnvelope * gateRelease);

            if (gateEnvelope > threshold)             { gateOpen = true; gateHold = gateHoldSamples; }
            else if (gateEnvelope < threshold * 0.5f) { if (gateHold > 0) --gateHold; else gateOpen = false; }

            const auto wanted = (gateOpen || ! gating) ? 1.0f : 0.0f;
            gateGain += (wanted - gateGain) * (wanted > gateGain ? gateAttackShare : gateReleaseShare);
            gateNow[i] = gateGain;   // (listens to the clean input, closes after the amp sound: an amp with much gain
                                     //  would lift a half-closed input straight back up, hiss and all)
        }

        // The dip, for this piece (it was counted in the loop after the amp sound; the same numbers, a little earlier).
        for (int i = 0; i < n; ++i)
        {
            if (swap == Swap::down)      swapGain = jmax (0.0f, swapGain - swapStep);
            else if (swap == Swap::up)   { swapGain = jmin (1.0f, swapGain + swapStep); if (swapGain >= 1.0f) swap = Swap::steady; }

            fadeNow[i] = swapGain;
        }

        if (boardDip)   // (a board is being changed: what goes into it fades with the dip; see fadeNow)
            for (int i = 0; i < n; ++i)
                pre[i] *= fadeNow[i];

        // The board: its stages in order, each over the whole piece, in place. The Boost's is the arithmetic it always
        // had, sample for sample, in a loop of its own: with the board every amp starts with (the Boost alone) the
        // amp is bit for bit the amp it was before it had a board (--test-amp holds the prints).
        for (int k = 0; k < stageCount; ++k)
        {
            const auto which = stageOrder[k];

            if (which >= 0)
            {
                runStage (stages[which], knobsNow[which], n);
            }
            else if (boosting)
            {
                for (int i = 0; i < n; ++i)
                {
                    auto x = pre[i];
                    const auto mix = boostMix.getNextValue();
                    x += mix * (boostCut.tick (x) * driveGain.getNextValue() - x);
                    pre[i] = x;
                }
            }
        }

        // A last look at what the board hands to Gain (5d 15). A pedal's model is looked at, but our own Tone, Blend
        // and Level after it are not, nor is the Boost: a model whose output is a number far beyond any sound can
        // leave the Tone filter or the Boost's low cut holding something that is not a number, and every piece
        // after it would then be not a number until that pedal was switched off and on. So: silence in its place,
        // those filters cleared, counted. (The amp sound is then given silence and not something that is not a
        // number, from which one kind of amp sound does not recover until it is loaded again.)
        {
            auto numbers = true;

            for (int i = 0; i < n; ++i)
                numbers = numbers && std::isfinite (pre[i]);

            if (! numbers)
            {
                FloatVectorOperations::clear (pre, n);
                boostCut.clear();

                for (auto& s : stages)
                    s.shelf.clear();

                owner.bad.fetch_add (1, std::memory_order_relaxed);
            }
        }

        if (boardDip)   // (and what comes out of it)
        {
            for (int i = 0; i < n; ++i)
                pre[i] *= fadeNow[i];

            boardDip = swap != Swap::steady;
        }

        if (inPeak > owner.inputPeak.load (std::memory_order_relaxed))
            owner.inputPeak.store (inPeak, std::memory_order_relaxed);

        // The switch on the head, read once for this piece (see ampMix), and Volume with it. A switch is two changes,
        // one after the other: the one that makes the sound quieter, and when that has had its time, the other.
        const auto ampWanted = ampOn->get();
        const auto volumeNow = volumeGain (volume->get());

        if (mixOn != ampWanted || volumeIn != ampWanted)
        {
            // (putting Volume in makes it quieter when Volume is under 5, taking it out when it is over 5)
            const auto volumeFirst = ampWanted ? volumeNow <= 1.0f : volumeNow >= 1.0f;
            auto& first = volumeFirst ? volumeIn : mixOn;
            auto& second = volumeFirst ? mixOn : volumeIn;

            if (first != ampWanted)
            {
                first = ampWanted;
                // (Volume at 5, or as good as: its share is 1 either way, and there is nothing to wait for)
                ampLead = std::abs (volumeNow - 1.0f) < 0.02f ? 0 : roundToInt ((volumeFirst ? gainRampSeconds : ampFadeSeconds) * rate);
            }

            if (ampLead <= 0)   second = ampWanted;
            else                ampLead -= n;
        }

        ampMix.setTargetValue (mixOn ? 1.0f : 0.0f);

        if (mixOn && ! ampPlaying)
        {
            // Switched on: the amp sound is at rest (or new from the loader, which hands it over at rest); Gain and the
            // tone controls start where their knobs are now, with nothing left in the filters. All of it under the fade.
            ampPlaying = true;
            ampRestLeft = 0;
            inputGain.setCurrentAndTargetValue (inputGain.getTargetValue());
            bassNow.snap (bass->get());
            middleNow.snap (middle->get());
            trebleNow.snap (treble->get());
            presenceNow.snap (presence->get());

            for (auto* f : { &eqBass, &eqMiddle, &eqTreble, &eqPresence })
                f->fresh();
        }

        if (ampPlaying)
        {
            // (crossing: this piece is part amp, part the way past it. Otherwise the amp is on and steady, and the
            //  lines between here and the cab are the arithmetic they always were)
            const auto crossing = ampMix.isSmoothing();

            if (crossing)
            {
                for (int i = 0; i < n; ++i)
                {
                    const auto mix = ampMix.getNextValue();
                    mixNow[i] = mix;
                    dry[i] = pre[i] * gateNow[i];   // (past the amp: what the board hands on, closed by the gate as the amp's own is)
                    pre[i] *= mix;                  // (into the amp: it grows from nothing, or shrinks to it)
                }
            }

            // Gain.
            for (int i = 0; i < n; ++i)
                pre[i] = pre[i] * inputGain.getNextValue();

            // The amp sound.
            if (current != nullptr)   current->process (pre, post, n);
            else                      FloatVectorOperations::clear (post, n);

            auto finite = true;
            const auto level = current != nullptr ? current->gain : 0.0f;

            for (int i = 0; i < n; ++i)
            {
                finite = finite && std::isfinite (post[i]);
                post[i] *= level * fadeNow[i] * gateNow[i];
            }

            if (! finite)   // (an amp sound gone wrong: silence in its place, counted; realtime-rules 7)
            {
                FloatVectorOperations::clear (post, n);
                owner.bad.fetch_add (1, std::memory_order_relaxed);
            }

            // Our tone controls.
            if (bassNow.step (bass->get(), easeShare, 0.005f))           eqBass.lowShelf (rate, bassHz, knobToDb (bassNow.now, bassDb));
            if (middleNow.step (middle->get(), easeShare, 0.005f))       eqMiddle.peak (rate, middleHz, 0.7, knobToDb (middleNow.now, middleDb));
            if (trebleNow.step (treble->get(), easeShare, 0.005f))       eqTreble.highShelf (rate, trebleHz, knobToDb (trebleNow.now, trebleDb));
            if (presenceNow.step (presence->get(), easeShare, 0.005f))   eqPresence.highShelf (rate, presenceHz, knobToDb (presenceNow.now, presenceDb));

            for (int i = 0; i < n; ++i)
                post[i] = eqPresence.tick (eqTreble.tick (eqMiddle.tick (eqBass.tick (post[i]))));

            if (crossing)
            {
                for (int i = 0; i < n; ++i)
                    post[i] = dry[i] + mixNow[i] * (post[i] - dry[i]);

                if (! ampMix.isSmoothing() && ampMix.getTargetValue() <= 0.0f)   // (faded right out: from the next piece it is passed by)
                {
                    ampPlaying = false;
                    ampRestLeft = ampRestSamples;

                    for (auto* f : { &eqBass, &eqMiddle, &eqTreble, &eqPresence })
                        f->clear();
                }
            }
        }
        else
        {
            // The head is switched off: the amp is passed by. Its sound is run on silence until it is at rest (what
            // it gives is not heard), and then not at all.
            if (ampRestLeft > 0)
            {
                if (current != nullptr)
                {
                    FloatVectorOperations::clear (wetIn, n);
                    current->process (wetIn, wetOut, n);
                }

                ampRestLeft -= n;
            }
            else
            {
                owner.ampPassed.fetch_add (1, std::memory_order_relaxed);
            }

            for (int i = 0; i < n; ++i)
                post[i] = pre[i] * gateNow[i];
        }

        // The cab (JUCE's convolution; passed by, with its own crossfade, when switched off or none is chosen).
        {
            float* channel = post;
            dsp::AudioBlock<float> block (&channel, 1, (size_t) n);
            dsp::ProcessContextReplacing<float> context (block);
            context.isBypassed = ! (cabLoaded && cabOn->get());
            convolution.process (context);
        }

        // The Doubler (docs/nam-plan.md 5e 3): after the cab, it copies the finished sound; before Volume and Output
        // level, so that both sides get the same gain on the same sample. Its switch and Spread are read once for
        // each piece. It is called in every piece, on or off: off, it keeps its ring (so that switching on starts
        // from real sound) and `secondTake` is `post`, bit for bit. It takes `post` as const: the left side below is
        // the arithmetic it always was, the same bytes with the Doubler off, on and in the middle of a fade
        // (--test-amp holds the prints). The copy is as loud as the played take (the owner's ear, 5e 14).
        doubler.set (doublerOn->get(), doublerSpread->get());
        doubler.process (post, heard, secondTake, n);
        tellOfDoubler();

        // Volume and Output, the meter, and the last look for bad numbers (a filter that has gone wrong stays wrong:
        // everything with a memory is cleared). One gain for both sides on each sample; the meter takes the louder.
        outputGain.setTargetValue ((volumeIn ? volumeNow : 1.0f) * Decibels::decibelsToGain (output->get()));   // (the head off: its Volume is passed by too)
        auto outPeak = 0.0f;
        auto finite = true;

        for (int i = 0; i < n; ++i)
        {
            const auto g = outputGain.getNextValue();
            const auto y = post[i] * g;
            const auto z = secondTake[i] * g;
            finite = finite && std::isfinite (y) && std::isfinite (z);
            outPeak = jmax (outPeak, std::abs (y), std::abs (z));
            io[i] = y;
            right[i] = z;
        }

        if (! finite)
        {
            // (both sides; and the doubler's ring with the filters: it has this piece in it already, and the
            //  numbers of a refused piece would otherwise play on the right a moment later: 5e 13 and 14)
            FloatVectorOperations::clear (io, n);
            FloatVectorOperations::clear (right, n);
            clearFilters();
            convolution.reset();
            clearDoubler();
            owner.bad.fetch_add (1, std::memory_order_relaxed);
        }
        else if (outPeak > owner.outputPeak.load (std::memory_order_relaxed))
        {
            owner.outputPeak.store (outPeak, std::memory_order_relaxed);
        }
    }
};

//==============================================================================
static std::unique_ptr<AudioProcessorParameterGroup> group (const String& id, const String& name, std::vector<std::unique_ptr<RangedAudioParameter>> parameters)
{
    auto g = std::make_unique<AudioProcessorParameterGroup> (id, name, " / ");

    for (auto& p : parameters)
        g->addChild (std::move (p));

    return g;
}

static std::unique_ptr<AudioParameterFloat> knob (const String& id, const String& name, float initial)
{
    // (steps of a hundredth: the settings are written with that many figures and come back the same, byte for byte)
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), initial,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); }));
}

static std::unique_ptr<AudioParameterFloat> level (const String& id, const String& name, float low, float high, float initial)
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (low, high, 0.1f), initial,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; }));
}

/*  Transpose: whole semitones, -12 to +12 (docs/nam-plan.md 5c.2). A float with a step of 1, so that the settings,
    which know floats and switches, keep it with no new branch; and it says it is discrete, so a phone is given a
    list of its 25 values to pick from (Remote::describePlugin: a `choice`) and not a slider that would pass through
    every semitone on its way. */
struct StepParameter final : AudioParameterFloat
{
    using AudioParameterFloat::AudioParameterFloat;
    bool isDiscrete() const override   { return true; }

    // (AudioParameterFloat answers with the number of steps of a continuous knob whatever its range's step is)
    int getNumSteps() const override   { return roundToInt ((range.end - range.start) / range.interval) + 1; }
};

static std::unique_ptr<AudioParameterFloat> semitones (const String& id, const String& name)
{
    const auto most = (float) Transposer::mostSemitones;
    return std::make_unique<StepParameter> (ParameterID { id, 1 }, name, NormalisableRange<float> (-most, most, 1.0f), 0.0f,
                                            AudioParameterFloatAttributes().withLabel ("semitones")
                                                .withStringFromValueFunction ([] (float v, int) { const auto n = roundToInt (v); return (n > 0 ? "+" : "") + String (n); })
                                                .withValueFromStringFunction ([] (const String& text) { return (float) text.trim().trimCharactersAtStart ("+").getIntValue(); }));
}

/*  The Doubler's Spread (docs/nam-plan.md 5e 6): a time, how far behind the second take plays, 5 to 20 ms in
    hundredths, 6 at the start. THE START CAN NEVER MOVE: the settings leave Spread out when it is 6. Its text is the
    time ("6 ms", "11.5 ms"). Asked for less than 5 or more than 20 it gives the nearer end, as any knob does. */
constexpr float spreadAtStart = (float) Doubler::spreadStartMs;

static std::unique_ptr<AudioParameterFloat> spreadKnob (const String& id, const String& name)
{
    const auto words = [] (float v, int)
    {
        auto text = String (v, 2);

        if (text.containsChar ('.'))
            text = text.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");

        return text + " ms";
    };

    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> ((float) Doubler::spreadLeastMs, (float) Doubler::spreadMostMs, 0.01f), spreadAtStart,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (words)
                                                      .withValueFromStringFunction ([] (const String& text) { return text.trim().upToFirstOccurrenceOf ("ms", false, true).trim().getFloatValue(); }));
}

static std::unique_ptr<AudioParameterBool> onOff (const String& id, const String& name, bool initial)
{
    return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, initial);
}

template <typename Param>
static Param* keep (Param*& into, std::unique_ptr<Param>& made)   { into = made.get(); return into; }

// (a knob as `knob` makes it, that can be hidden)
static std::unique_ptr<HidableKnob> hidableKnob (const String& id, const String& name, float initial)
{
    return std::make_unique<HidableKnob> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), initial,
                                          AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); }));
}

static std::unique_ptr<HidableSwitch> hidableSwitch (const String& id, const String& name, bool initial)
{
    return std::make_unique<HidableSwitch> (ParameterID { id, 1 }, name, initial);
}

// Where a pedal's knobs do nothing (5d 5.1), and its switch.
constexpr float driveAtRest = 5.0f, toneAtRestValue = 5.0f, blendAtRest = 10.0f, levelAtRest = 5.0f;

static void setTo (RangedAudioParameter* p, float value)
{
    const auto v = p->convertTo0to1 (value);

    if (! approximatelyEqual (p->getValue(), v))
        p->setValueNotifyingHost (v);
}

Processor::Processor (Library& l)
    : AudioPluginInstance (BusesProperties().withInput ("Input", AudioChannelSet::mono(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      library (l),
      libraryAlive (&l),
      impl (std::make_unique<Impl> (*this))
{
    // (shown as "Input level" and "Output level", the page's and the glossary's words, so the phones' list says the same;
    //  the ids are `input` and `output`)
    auto input = level ("input", "Input level", -12.0f, 12.0f, 0.0f);
    auto gate = level ("gate", "Gate", -90.0f, -20.0f, -70.0f);      auto gateOn = onOff ("gateOn", "Gate on", true);
    auto output = level ("output", "Output level", -24.0f, 12.0f, 0.0f);
    auto transpose = semitones ("transpose", "Transpose");   // (after `output`: `input` stays first, `cabOn` last)
    // (the Doubler, docs/nam-plan.md 5e 6: after `transpose`. Shown as "Doubler" and "Doubler spread", which is what
    //  a phone's list says; the page has its own words for the knob)
    auto doublerOn = onOff ("doubler", "Doubler", false);            auto doublerSpread = spreadKnob ("doublerSpread", "Doubler spread");
    // (the Boost's three can be hidden: it can be taken off the board)
    auto boostOn = hidableSwitch ("boostOn", "Boost", false);        auto drive = hidableKnob ("drive", "Drive", 5.0f);
    auto tight = hidableKnob ("tight", "Tight", 3.0f);
    auto gain = knob ("gain", "Gain", 5.0f);                         auto bass = knob ("bass", "Bass", 5.0f);
    auto middle = knob ("middle", "Middle", 5.0f);                   auto treble = knob ("treble", "Treble", 5.0f);
    auto presence = knob ("presence", "Presence", 5.0f);             auto volume = knob ("volume", "Volume", 5.0f);
    // (the switch on the head, the owner, 2026-12-17: the last of the Amp group, after `volume`. Every parameter before
    //  it keeps its place in the list, and `cabOn` stays last. ITS START, ON, CAN NEVER MOVE: the settings leave it
    //  out while it is on, so settings from before the switch are the same bytes written again and open with the amp on)
    auto ampOn = onOff ("ampOn", "Amp", true);
    auto cabOn = onOff ("cabOn", "Cab", true);

    keep (impl->input, input);
    keep (impl->gate, gate); keep (impl->gateOn, gateOn); keep (impl->output, output); keep (impl->transpose, transpose);
    keep (impl->doublerOn, doublerOn); keep (impl->doublerSpread, doublerSpread);
    impl->doublerOn->addListener (impl.get());
    impl->boostOn = impl->boostShown = boostOn.get(); impl->drive = impl->driveShown = drive.get(); impl->tight = impl->tightShown = tight.get();
    keep (impl->gain, gain); keep (impl->bass, bass); keep (impl->middle, middle); keep (impl->treble, treble);
    keep (impl->presence, presence); keep (impl->volume, volume); keep (impl->ampOn, ampOn); keep (impl->cabOn, cabOn);

    AudioProcessorParameterGroup tree;
    { std::vector<std::unique_ptr<RangedAudioParameter>> v; v.push_back (std::move (input));
      v.push_back (std::move (gate)); v.push_back (std::move (gateOn)); v.push_back (std::move (output)); v.push_back (std::move (transpose));
      v.push_back (std::move (doublerOn)); v.push_back (std::move (doublerSpread));
      tree.addChild (group ("levels", "Levels", std::move (v))); }
    {
        // Pedals: the Boost in a group of its own, then the pool (docs/nam-plan.md 5d 5.3): the parameters of three
        // places, there from the start and all hidden, whatever pedal comes to stand in each. A place's group takes
        // its pedal's name; the parameters keep their ids (`p1On`, `p1Drive`, ...), which is what the settings of a
        // phone's knob and an automation lane hold on to.
        auto pedals = std::make_unique<AudioProcessorParameterGroup> ("pedals", "Pedals", " / ");
        { std::vector<std::unique_ptr<RangedAudioParameter>> v; v.push_back (std::move (boostOn)); v.push_back (std::move (drive)); v.push_back (std::move (tight));
          auto g = group ("boost", "Boost", std::move (v)); impl->boostGroup = g.get(); pedals->addChild (std::move (g)); }

        for (int i = 0; i < pedalPlaces; ++i)
        {
            const auto id = "p" + String (i + 1);
            auto& q = impl->pool[i];
            auto on = hidableSwitch (id + "On", "On", false);                    auto pDrive = hidableKnob (id + "Drive", "Drive", driveAtRest);
            auto tone = hidableKnob (id + "Tone", "Tone", toneAtRestValue);      auto blend = hidableKnob (id + "Blend", "Blend", blendAtRest);
            auto pLevel = hidableKnob (id + "Level", "Level", levelAtRest);
            q.on = on.get(); q.drive = pDrive.get(); q.tone = tone.get(); q.blend = blend.get(); q.level = pLevel.get();

            for (auto* h : { q.drive, q.tone, q.blend, q.level })
                h->shown.store (false);

            q.on->shown.store (false);
            std::vector<std::unique_ptr<RangedAudioParameter>> v; v.push_back (std::move (on)); v.push_back (std::move (pDrive)); v.push_back (std::move (tone));
            v.push_back (std::move (blend)); v.push_back (std::move (pLevel));
            auto g = group (id, "Pedal " + String (i + 1), std::move (v)); q.group = g.get(); pedals->addChild (std::move (g));
        }

        tree.addChild (std::move (pedals));
    }
    { std::vector<std::unique_ptr<RangedAudioParameter>> v; v.push_back (std::move (gain)); v.push_back (std::move (bass)); v.push_back (std::move (middle));
      v.push_back (std::move (treble)); v.push_back (std::move (presence)); v.push_back (std::move (volume)); v.push_back (std::move (ampOn));
      tree.addChild (group ("amp", "Amp", std::move (v))); }
    { std::vector<std::unique_ptr<RangedAudioParameter>> v; v.push_back (std::move (cabOn));
      tree.addChild (group ("cab", "Cab", std::move (v))); }
    AudioProcessor::setParameterTree (std::move (tree));   // (AudioPluginInstance hides the name, not the function)

    // (the amp sound looks only backwards and the cab's convolution is the kind with no delay. Transpose does add a
    //  delay, one that moves with what is played, and it is NOT reported: docs/nam-plan.md 5c.6, realtime-rules 5)
    //  A pedal on the board adds none: a .nam file looks only backwards, and our own Tone is a filter with no delay.
    //  The Doubler adds none to the played take; the right side's time is the effect itself: 5e 7.
    //  The head's switch adds none either way: the amp and the way past it are the same piece of time.)
    setLatencySamples (0);
    library.arrived (*this);
}

Processor::~Processor()
{
    impl->doublerOn->removeListener (impl.get());
    left();
}

void Processor::left()
{
    if (libraryAlive != nullptr)
        library.gone (*this);
}

void Processor::fillInPluginDescription (PluginDescription& d) const   { d = description(); }

// (mono in, stereo out, the one layout: docs/nam-plan.md 5e 3. With the Doubler off the two sides are the same.)
bool Processor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    return layout.getMainInputChannelSet() == AudioChannelSet::mono() && layout.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

bool Processor::doubled() const   { return impl->doublerOn->get(); }

//==============================================================================
void Processor::prepareToPlay (double sampleRate, int)
{
    auto& e = *impl->exchange;
    const auto rateChanged = ! sameRate (sampleRate, impl->rate);

    // An amp sound is built for one rate: what is on its way for another is dropped, and what plays is asked for again.
    // (A cab is not: the convolution brings any response to the device's rate itself.)
    if (rateChanged)
    {
        const std::lock_guard<std::mutex> guard (e.publishing);
        ++e.modelSerial;
        delete e.model.incoming.exchange (nullptr);
        delete e.model.outgoing.exchange (nullptr);
        delete impl->next;
        impl->next = nullptr;
        delete impl->current;
        impl->current = nullptr;

        // (the board's pedals are built for one rate too: what is on its way is dropped, what plays is freed, here
        //  where nothing is processing, and the board is asked for again below)
        ++e.boardSerial;
        delete e.board.incoming.exchange (nullptr);
        delete e.board.outgoing.exchange (nullptr);
        delete impl->nextBoard;
        impl->nextBoard = nullptr;

        for (auto& s : impl->stages)
        {
            delete s.model;
            s.model = nullptr;
        }
    }

    impl->prepare (sampleRate);

    if (rateChanged)
    {
        request (false, true);

        if (boardEverAsked || boardWanted() != boardAsked)
            requestBoard (true);
    }
}

void Processor::releaseResources() {}

void Processor::reset()   { impl->resetAsked.store (true); }

void Processor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const ScopedNoDenormals noDenormals;
    const auto channels = buffer.getNumChannels();
    const auto samples = buffer.getNumSamples();

    if (channels < 1 || samples < 1)
        return;

    if (! impl->prepared)
    {
        buffer.clear();
        return;
    }

    if (impl->resetAsked.exchange (false))
    {
        impl->clearFilters();
        impl->transposer.clear();
        impl->clearDoubler();
    }

    impl->takeArrivals();
    auto* io = buffer.getWritePointer (0);

    // The right side: the second channel, which arrives holding anything and is written whole in every block
    // (the same samples as the left while the Doubler is off). A block handed over with one channel still plays:
    // the right side then goes to a piece of the amp's own and is not heard.
    auto* right = channels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int done = 0; done < samples; done += pieceSize)   // (a block of any length, in pieces: nothing is ever sized to it)
        impl->piece (io + done, right != nullptr ? right + done : impl->spare, jmin (pieceSize, samples - done));

    for (int ch = 2; ch < channels; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, samples);
}

//==============================================================================
/*  Asks the loader for the amp sound and/or the cab the settings name. Message thread. What it builds is published
    only if no later request (or change of rate) has overtaken it. */
void Processor::request (bool cabToo, bool ampToo)
{
    auto exchange = impl->exchange;
    auto& loader = *impl->loader;

    if (ampToo)
    {
        const auto found = amp.id.isNotEmpty() ? library.find (amp.id) : std::optional<Sound>();
        const auto file = found ? library.fileOf (*found) : File();
        const auto none = amp.id.isEmpty();
        amp.missing = ! none && ! (found && file.existsAsFile());
        exchange->modelFailed.store (false);
    }

    // (an amp sound is built for the device's rate: before the amp knows it, prepareToPlay will ask)
    if (ampToo && impl->prepared)
    {
        int serial;
        {
            const std::lock_guard<std::mutex> guard (exchange->publishing);
            serial = ++exchange->modelSerial;
        }

        const auto found = library.find (amp.id);
        const auto file = found ? library.fileOf (*found) : File();
        const auto rate = impl->rate;
        const auto none = amp.id.isEmpty();
        const auto lite = quality() == Quality::lite;
        exchange->working.fetch_add (1);

        loader.add ([exchange, serial, file, rate, none, lite, missing = amp.missing]
        {
            auto model = std::make_unique<Model>();

            if (none)
            {
                model->kind = Model::Kind::clean;   // (no amp sound chosen: the instrument passes through the tone controls and cab)
            }
            else if (! missing && sameRate (rate, modelRate))
            {
                auto loaded = loadNam (file, lite);

                if (loaded.dsp != nullptr && sameRate (loaded.expectedRate, modelRate))
                {
                    exchange->lite.store (loaded.lite);
                    model->gain = loudnessGainOf (*loaded.dsp);
                    model->dsp = std::move (loaded.dsp);
                    model->kind = Model::Kind::nam;
                    model->findRest();
                }
                else
                {
                    exchange->modelFailed.store (true);
                }
            }
            // (missing, unreadable, or a device that is not at 48 kHz: silence, and status() says which)

            {
                const std::lock_guard<std::mutex> guard (exchange->publishing);

                if (serial == exchange->modelSerial)
                    delete exchange->model.incoming.exchange (model.release(), std::memory_order_acq_rel);
            }

            exchange->working.fetch_sub (1);
        });
    }

    if (cabToo)
    {
        int serial;
        {
            const std::lock_guard<std::mutex> guard (exchange->publishing);
            serial = ++exchange->cabSerial;
        }

        const auto found = cabChosen.id.isNotEmpty() ? library.find (cabChosen.id) : std::optional<Sound>();
        const auto file = found ? library.fileOf (*found) : File();
        cabChosen.missing = cabChosen.id.isNotEmpty() && ! (found && file.existsAsFile());
        exchange->cabFailed.store (false);
        exchange->working.fetch_add (1);

        loader.add ([exchange, serial, file, wanted = cabChosen.id.isNotEmpty() && ! cabChosen.missing]
        {
            std::unique_ptr<CabResponse> cab;

            if (wanted)
            {
                String error;
                cab = loadCab (file, error);

                if (cab == nullptr)
                    exchange->cabFailed.store (true);
            }

            if (cab == nullptr)
                cab = std::make_unique<CabResponse>();   // (none: the convolution is passed by)

            {
                const std::lock_guard<std::mutex> guard (exchange->publishing);

                if (serial == exchange->cabSerial)
                    delete exchange->cab.incoming.exchange (cab.release(), std::memory_order_acq_rel);
            }

            exchange->working.fetch_sub (1);
        });
    }

    loader.expectReturns();
}

void Processor::chooseAmp (const String& id, const String& savedName, bool byPerson)
{
    JUCE_ASSERT_MESSAGE_THREAD
    const auto found = library.find (id);
    const auto before = library.find (amp.id);
    amp.id = id;
    amp.name = found ? found->name : (id.isEmpty() ? String() : savedName);

    // A sound captured with its speaker has no use for a cab after it: the cab is switched off for it, and on again
    // for the next sound that has none. Only when a person chooses a sound, never when settings are brought back.
    if (byPerson && found && found->includesSpeaker != (before ? before->includesSpeaker : false))
        impl->cabOn->setValueNotifyingHost (found->includesSpeaker ? 0.0f : 1.0f);

    request (false, true);
}

void Processor::chooseCab (const String& id, const String& savedName)
{
    JUCE_ASSERT_MESSAGE_THREAD
    const auto found = library.find (id);
    cabChosen.id = id;
    cabChosen.name = found ? found->name : (id.isEmpty() ? String() : savedName);
    request (true, false);
}

void Processor::soundReplaced (const String& id)
{
    JUCE_ASSERT_MESSAGE_THREAD
    const auto ampToo = id.isNotEmpty() && amp.id == id, cabToo = id.isNotEmpty() && cabChosen.id == id;

    if (ampToo || cabToo)
        request (cabToo, ampToo);   // (what it names is the same: only the file is read again; missing and failed are looked at afresh)
}

void Processor::setAmpSound (const String& id)
{
    // (the preset's name stays: another sound is an edit of it, as a knob turned is)
    chooseAmp (id, {}, true);
}

void Processor::setCab (const String& id)   { chooseCab (id, {}); }

bool Processor::playsLite() const   { return amp.id.isNotEmpty() && impl->exchange->lite.load(); }

bool Processor::isLoading() const
{
    auto& e = *impl->exchange;
    return e.working.load() > 0 || e.model.incoming.load() != nullptr || e.cab.incoming.load() != nullptr || e.board.incoming.load() != nullptr;
}

String Processor::status() const
{
    // (plain sentences for whoever shows them; the ux-designer settles the words with the page)
    if (amp.missing)
        return "The amp sound " + amp.name.quoted() + " is not on this Mac.";

    if (impl->exchange->modelFailed.load())
        return "The amp sound " + amp.name.quoted() + " could not be read.";

    auto pedalsOnBoard = false;

    for (const auto& place : places)
        pedalsOnBoard = pedalsOnBoard || place.id.isNotEmpty();

    if ((amp.id.isNotEmpty() || pedalsOnBoard) && impl->prepared && ! sameRate (impl->rate, modelRate))
        return String (pluginName) + " plays at 48 kHz. The audio device is at " + String (impl->rate / 1000.0, 1) + " kHz.";

    if (cabChosen.missing)
        return "The cab " + cabChosen.name.quoted() + " is not on this Mac.";

    if (impl->exchange->cabFailed.load())
        return "The cab " + cabChosen.name.quoted() + " could not be read.";

    // The board's pedals, left to right: one that cannot be played is passed by, and the instrument is heard
    // without it (5d 7.4). The first that has something to say says it.
    for (const auto& entry : board())
    {
        if (entry.state == BoardEntry::State::missing)
            return "The pedal " + entry.name.quoted() + " is not on this Mac. Playing without it until it is found.";

        if (entry.state == BoardEntry::State::unreadable)
            return "The pedal " + entry.name.quoted() + " could not be read. Playing without it.";

        if (entry.state == BoardEntry::State::noRoom)
            return "No room for the pedal " + entry.name.quoted() + ": the band's amp sounds and pedals are at what this computer can play safely. Playing without it.";
    }

    return {};
}

//==============================================================================
// The board (docs/nam-plan.md 5d). Message thread, all of it: the audio thread sees a board only as the `Board` the
// loader builds from what is asked for here, and as the parameters.

bool Processor::startingBoard() const   { return order.size() == 1 && order[0] < 0; }

bool Processor::hasOnBoard (const String& pedalId) const
{
    for (const auto& place : places)
        if (place.id == pedalId && pedalId.isNotEmpty())
            return true;

    return false;
}

static double countedCost (double cost)   { return cost > 0.0 ? cost : Library::unmeasuredCost; }

// The bar a file's cost alone must stay under (Library::heaviestPercent; moved only by a test, Amp.h).
static std::atomic<double> heaviestNow { Library::heaviestPercent };
void Library::setHeaviestForTest (double percent)   { heaviestNow.store (percent); }

double Processor::roomTaken() const
{
    auto total = library.costOf (amp.id);

    for (const auto& place : places)
        if (place.id.isNotEmpty() && place.room)
            if (const auto pedal = library.findPedal (place.id))
                total += countedCost (pedal->cost);

    if (roundToInt (impl->transpose->get()) != 0)
        total += 1.0;   // (Transpose: for the lump its searches come in, not its average: 5d 3.3)

    return total;
}

/*  What the loader is to build, as text: the order, and for each place its pedal and whether it can be played (it has
    room and its file is here). Asked for again only when this changes, so settings handed back unchanged load
    nothing, and a pedal whose file has arrived, or that has been given room, is loaded. Looks at the files, so it
    also notes which pedals are missing. */
String Processor::boardWanted()
{
    String wanted;

    for (const auto which : order)
    {
        if (which < 0)
        {
            wanted << "boost;";
            continue;
        }

        auto& place = places[(size_t) which];
        place.missing = ! (library.findPedal (place.id) && library.pedalFile (place.id).existsAsFile());
        wanted << which << ':' << place.id << ':' << (place.room && ! place.missing ? 1 : 0) << ';';
    }

    return wanted;
}

// Room for the pedals that have none yet, left to right, while the band has it. Room once given is kept (5d 3.3).
void Processor::giveRoom()
{
    for (const auto which : order)
        if (which >= 0)
            if (auto& place = places[(size_t) which]; ! place.room)
                if (const auto pedal = library.findPedal (place.id))
                {
                    const auto room = library.room();
                    place.room = room.used + countedCost (pedal->cost) <= room.limit;
                }
}

/*  What is shown of the pool, and under which names (5d 5.3). Hidden: every parameter of an empty place and of a
    pedal the band does not have, the knobs a pedal does not have, the Boost's three while it is off the board. A
    hidden parameter of the pool is put where it does nothing, and its switch to off. (The Boost's Drive and Tight
    are left: it comes back with them as they were. Its switch is put to off by whoever takes it off.) */
void Processor::showPlaces()
{
    auto changed = false;
    const auto show = [&changed] (auto* parameter, bool shown, float rest)
    {
        if (parameter->shown.exchange (shown) != shown)
            changed = true;

        if (! shown)
            setTo (parameter, rest);
    };

    for (int i = 0; i < pedalPlaces; ++i)
    {
        const auto& place = places[(size_t) i];
        auto& q = impl->pool[i];
        const auto pedal = place.id.isNotEmpty() ? library.findPedal (place.id) : std::optional<Pedal>();
        const auto name = place.id.isNotEmpty() ? place.name : "Pedal " + String (i + 1);

        if (q.group->getName() != name)
        {
            q.group->setName (name);
            changed = true;
        }

        show (q.on, pedal.has_value(), 0.0f);
        show (q.drive, pedal && pedal->look.drive, driveAtRest);
        show (q.tone, pedal && pedal->look.tone, toneAtRestValue);
        show (q.blend, pedal && pedal->look.blend, blendAtRest);
        show (q.level, pedal.has_value(), levelAtRest);
    }

    const auto boost = std::find (order.begin(), order.end(), -1) != order.end();

    if (impl->boostShown->shown.exchange (boost) != boost)
        changed = true;

    impl->driveShown->shown.store (boost);
    impl->tightShown->shown.store (boost);

    if (changed)
        ++shapeNow;
}

Array<Processor::BoardEntry> Processor::board() const
{
    Array<BoardEntry> entries;
    const auto loading = isLoading();

    for (const auto which : order)
    {
        BoardEntry e;

        if (which < 0)
        {
            e.boost = true;
            e.id = boostId;
            e.name = "Boost";
            e.on = impl->boostOn;
            e.drive = impl->drive;
            e.tight = impl->tight;
            entries.add (e);
            continue;
        }

        const auto& place = places[(size_t) which];
        const auto& q = impl->pool[which];
        e.place = which;
        e.id = place.id;
        e.name = place.name;
        e.pedal = library.findPedal (place.id);
        e.state = ! e.pedal || place.missing                      ? BoardEntry::State::missing
                : ! place.room                                    ? BoardEntry::State::noRoom
                : impl->exchange->pedalFailed[which].load()       ? BoardEntry::State::unreadable
                : loading                                         ? BoardEntry::State::loading
                                                                  : BoardEntry::State::playing;
        e.on = q.on;
        e.level = q.level;

        // (a pedal the band does not have: the knobs its settings hold, to start from when its file is found)
        const auto has = [&] (bool look, const char* attribute) { return e.pedal ? look : (place.kept != nullptr && place.kept->hasAttribute (attribute)); };

        if (has (e.pedal && e.pedal->look.drive, "drive"))   e.drive = q.drive;
        if (has (e.pedal && e.pedal->look.tone, "tone"))     e.tone = q.tone;
        if (has (e.pedal && e.pedal->look.blend, "blend"))   e.blend = q.blend;

        entries.add (e);
    }

    return entries;
}

// Counted up before a parameter of the board is touched, when a board is about to be asked for: the audio thread
// holds the footswitches and knobs of the board that is playing until the new one is there (Impl::askedSerial).
bool Processor::announceBoard()
{
    if (! impl->prepared || boardWanted() == boardAsked)
        return false;

    impl->askedSerial.fetch_add (1);
    return true;
}

/*  Asks the loader for the whole board: every pedal on it read and sized again, in one `Board`, published only if no
    later request (or change of rate) has overtaken it. Exactly the amp sound's rule (5d 4.2). */
void Processor::requestBoard (bool evenIfSame, bool announced)
{
    const auto wanted = boardWanted();

    // (A board is built for the device's rate: before the amp knows it, prepareToPlay will ask.
    //  An announced count is always asked for: announceBoard and this each ask the disk whether every pedal's file is
    //  there, and if the first said "another board" and this says "the same" (a file coming or going between the
    //  two), the count has gone up, and with nothing asked for it the playing board's switches and knobs would be
    //  held for good.)
    if (! impl->prepared || (wanted == boardAsked && ! evenIfSame && ! announced))
        return;

    if (! announced)
        impl->askedSerial.fetch_add (1);

    boardAsked = wanted;
    boardEverAsked = true;
    auto exchange = impl->exchange;
    int serial;
    {
        const std::lock_guard<std::mutex> guard (exchange->publishing);
        serial = ++exchange->boardSerial;
    }

    struct Wanted
    {
        File file[pedalPlaces];
        int8 order[pedalPlaces + 1] = {};
        int count = 0, asked = 0;
    } want;

    const auto rateRight = sameRate (impl->rate, modelRate);

    for (const auto which : order)
    {
        want.order[want.count++] = (int8) which;

        // (missing, without room, or a device that is not at 48 kHz: nothing is built, and the pedal is passed by)
        if (which >= 0)
            if (const auto& place = places[(size_t) which]; place.room && ! place.missing && rateRight)
                want.file[which] = library.pedalFile (place.id);
    }

    for (auto& failed : exchange->pedalFailed)
        failed.store (false);

    want.asked = impl->askedSerial.load();
    exchange->working.fetch_add (1);

    impl->loader->add ([exchange, serial, want]
    {
        auto board = std::make_unique<Board>();
        bool failed[pedalPlaces] = {};
        board->count = want.count;
        board->asked = want.asked;

        for (int k = 0; k < want.count; ++k)
            board->order[k] = want.order[k];

        for (int i = 0; i < pedalPlaces; ++i)
            if (want.file[i] != File())
            {
                board->model[i] = buildPedal (want.file[i], board->turnedOver[i]);
                failed[i] = board->model[i] == nullptr;
            }

        {
            const std::lock_guard<std::mutex> guard (exchange->publishing);

            if (serial == exchange->boardSerial)
            {
                for (int i = 0; i < pedalPlaces; ++i)
                    exchange->pedalFailed[i].store (failed[i]);

                delete exchange->board.incoming.exchange (board.release(), std::memory_order_acq_rel);
            }
        }

        board.reset();   // (overtaken: freed here, on the loader thread)
        exchange->working.fetch_sub (1);
    });

    impl->loader->expectReturns();
}

/*  The board becomes this one. `sequence` is the new board left to right: -1 for the Boost, else an index into
    `coming`. By a person (setBoard, which has checked it): a pedal that stays is not touched, one that is new comes
    on with its knobs at rest, the Boost put back comes back on and taken off is switched off. By settings
    (setState): every pedal is as its settings say; one the band does not have keeps the element it came in. */
void Processor::applyBoard (const std::vector<int>& sequence, const std::vector<Coming>& coming, bool byPerson)
{
    const auto boostWas = std::find (order.begin(), order.end(), -1) != order.end();
    const auto boostNow = std::find (sequence.begin(), sequence.end(), -1) != sequence.end();

    // Places. A pedal that stays keeps its own: moving it changes the order, never the place, so its parameters
    // stay its parameters (5d 5.3). A new one takes an empty place before one that is being left.
    std::array<int, (size_t) pedalPlaces> placeOf;
    std::array<bool, (size_t) pedalPlaces> taken {}, fresh {};
    placeOf.fill (-1);

    for (size_t k = 0; k < coming.size(); ++k)
        for (size_t i = 0; i < places.size(); ++i)
            if (places[i].id == coming[k].id)
            {
                placeOf[k] = (int) i;
                taken[i] = true;
            }

    for (size_t k = 0; k < coming.size(); ++k)
        if (placeOf[k] < 0)
        {
            auto chosen = -1;

            for (size_t i = 0; i < places.size() && chosen < 0; ++i)
                if (! taken[i] && places[i].id.isEmpty())
                    chosen = (int) i;

            for (size_t i = 0; i < places.size() && chosen < 0; ++i)
                if (! taken[i])
                    chosen = (int) i;

            placeOf[k] = chosen;
            taken[(size_t) chosen] = true;
            fresh[k] = true;
            places[(size_t) chosen] = Place();
            places[(size_t) chosen].id = coming[k].id;
        }

    for (size_t i = 0; i < places.size(); ++i)
        if (! taken[i])
            places[i] = Place();

    for (size_t k = 0; k < coming.size(); ++k)
    {
        auto& place = places[(size_t) placeOf[k]];
        const auto found = library.findPedal (place.id);
        place.name = found ? found->look.name : (coming[k].name.isNotEmpty() ? coming[k].name : place.name);

        if (found)                                 place.kept.reset();
        else if (coming[k].settings != nullptr)    place.kept = std::make_unique<XmlElement> (*coming[k].settings);

        if (byPerson && fresh[k] && found)
            place.room = true;   // (setBoard has seen that the band has room for it)
    }

    const auto orderBefore = order;
    const auto shapeBefore = shapeNow;
    order.clear();

    for (const auto s : sequence)
        order.push_back (s < 0 ? -1 : placeOf[(size_t) s]);

    giveRoom();   // (for pedals brought by settings, and for ones that had none: tried again whenever the board is set)

    // From here the parameters: none of it may be heard on the board that is still playing.
    const auto announced = announceBoard();

    for (size_t k = 0; k < coming.size(); ++k)
    {
        const auto& q = impl->pool[placeOf[k]];
        const auto found = library.findPedal (coming[k].id);

        if (byPerson)
        {
            if (fresh[k])
            {
                setTo (q.drive, driveAtRest);
                setTo (q.tone, toneAtRestValue);
                setTo (q.blend, blendAtRest);
                setTo (q.level, levelAtRest);
                setTo (q.on, 1.0f);   // (a pedal put on the board by a person comes on)
            }
        }
        else if (found && coming[k].settings != nullptr)
        {
            const auto& e = *coming[k].settings;
            setTo (q.on, e.getBoolAttribute ("on") ? 1.0f : 0.0f);
            setTo (q.drive, found->look.drive ? (float) e.getDoubleAttribute ("drive", driveAtRest) : driveAtRest);
            setTo (q.tone, found->look.tone ? (float) e.getDoubleAttribute ("tone", toneAtRestValue) : toneAtRestValue);
            setTo (q.blend, found->look.blend ? (float) e.getDoubleAttribute ("blend", blendAtRest) : blendAtRest);
            setTo (q.level, (float) e.getDoubleAttribute ("level", levelAtRest));
        }
        // (a pedal the band does not have: showPlaces hides its place, which puts it at rest)
    }

    if (byPerson)
    {
        if (boostNow && ! boostWas)   setTo (impl->boostOn, 1.0f);   // (put back by a person: it comes back on, its Drive and Tight as they were)
        if (boostWas && ! boostNow)   setTo (impl->boostOn, 0.0f);
    }
    else if (! boostNow)
    {
        setTo (impl->boostOn, 0.0f);   // (settings whose board has no Boost: off, whatever `boostOn` says)
    }

    showPlaces();

    // (the order is part of what a phone is told: `board` in /params is in the board's order, so a pedal moved along
    //  the board changes the shape even though no name and no place did. 5d 15)
    if (order != orderBefore && shapeNow == shapeBefore)
        ++shapeNow;

    requestBoard (false, announced);
}

Processor::BoardAnswer Processor::boardAnswer (const StringArray& ids, bool apply)
{
    JUCE_ASSERT_MESSAGE_THREAD
    BoardAnswer answer;
    std::vector<int> sequence;
    std::vector<Coming> coming;
    auto boost = false;

    for (const auto& given : ids)
    {
        const auto id = given.trim();

        if (id.isEmpty())
            continue;

        if (id == boostId)
        {
            if (boost)
            {
                answer.error = "The Boost is on this board already.";
                return answer;
            }

            boost = true;
            sequence.push_back (-1);
            continue;
        }

        for (const auto& c : coming)
            if (c.id == id)
            {
                answer.error = "That pedal is on this board already.";
                return answer;
            }

        if ((int) coming.size() >= pedalPlaces)
        {
            answer.error = "A board holds the Boost and three more pedals. Take one off first.";
            return answer;
        }

        const auto found = library.findPedal (id);

        if (! found && ! hasOnBoard (id))
        {
            answer.error = "The band does not have that pedal.";
            return answer;
        }

        sequence.push_back ((int) coming.size());
        coming.push_back ({ id, found ? found->look.name : String(), nullptr });
    }

    // Room, for the pedals that are new on this board; what the ones leaving it take is given back first.
    const auto room = library.room();
    answer.free = room.limit - room.used;
    String firstNew;

    for (const auto& place : places)
        if (place.id.isNotEmpty() && place.room)
        {
            auto stays = false;

            for (const auto& c : coming)
                stays = stays || c.id == place.id;

            if (! stays)
                if (const auto pedal = library.findPedal (place.id))
                    answer.free += countedCost (pedal->cost);
        }

    for (const auto& c : coming)
        if (! hasOnBoard (c.id))
            if (const auto pedal = library.findPedal (c.id))
            {
                answer.needs += countedCost (pedal->cost);

                if (firstNew.isEmpty())
                    firstNew = pedal->look.name;
            }

    answer.free = jmax (0.0, answer.free);

    if (answer.needs > answer.free)
    {
        answer.error = "No room for " + firstNew + ": the band's amp sounds and pedals are at what this computer can play safely. "
                       "Take a pedal off a board, or use a smaller version of this pedal (often called lite, feather or nano).";
        return answer;
    }

    answer.ok = true;

    if (apply)
        applyBoard (sequence, coming, true);

    return answer;
}

Processor::BoardAnswer Processor::setBoard (const StringArray& ids)   { return boardAnswer (ids, true); }

Processor::BoardAnswer Processor::canAdd (const String& id) const
{
    StringArray ids;

    for (const auto which : order)
        ids.add (which < 0 ? String (boostId) : places[(size_t) which].id);

    ids.add (id);
    return const_cast<Processor*> (this)->boardAnswer (ids, false);   // (with nothing applied it changes nothing)
}

void Processor::tryBoardAgain()
{
    JUCE_ASSERT_MESSAGE_THREAD
    giveRoom();
    const auto announced = announceBoard();
    showPlaces();
    requestBoard (false, announced);
}

/*  The library's saved pedals have changed. One deleted (`removedId`) is taken off this board, by the ordinary
    change of a board. Otherwise: a pedal that was not on this Mac and now is takes the settings it was kept with;
    names are the library's; a knob a pedal no longer has goes to rest and is hidden; a file that is back is loaded. */
void Processor::pedalsChanged (const String& removedId, const String& replacedId)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (removedId.isNotEmpty())
    {
        if (! hasOnBoard (removedId))
            return;

        std::vector<int> sequence;
        std::vector<Coming> coming;

        for (const auto which : order)
        {
            if (which < 0)
            {
                sequence.push_back (-1);
            }
            else if (const auto& place = places[(size_t) which]; place.id != removedId)
            {
                sequence.push_back ((int) coming.size());
                coming.push_back ({ place.id, place.name, nullptr });
            }
        }

        applyBoard (sequence, coming, true);
        return;
    }

    for (int i = 0; i < pedalPlaces; ++i)
    {
        auto& place = places[(size_t) i];

        if (place.id.isEmpty())
            continue;

        if (const auto found = library.findPedal (place.id))
        {
            place.name = found->look.name;

            if (place.kept != nullptr)   // (its place has no model yet: nothing of this is heard before the board arrives)
            {
                // (it has just become the band's: room is asked for it now, once. A pedal that was refused room
                //  is not asked for again here: never by itself, 5d 3.3)
                const auto room = library.room();
                place.room = room.used + countedCost (found->cost) <= room.limit;

                const auto& q = impl->pool[i];
                const auto& e = *place.kept;
                setTo (q.on, e.getBoolAttribute ("on") ? 1.0f : 0.0f);
                setTo (q.drive, found->look.drive ? (float) e.getDoubleAttribute ("drive", driveAtRest) : driveAtRest);
                setTo (q.tone, found->look.tone ? (float) e.getDoubleAttribute ("tone", toneAtRestValue) : toneAtRestValue);
                setTo (q.blend, found->look.blend ? (float) e.getDoubleAttribute ("blend", blendAtRest) : blendAtRest);
                setTo (q.level, (float) e.getDoubleAttribute ("level", levelAtRest));
                place.kept.reset();
            }
        }
    }

    // (A pedal whose copy has just been written again is read again by every board that has it, though the board
    //  asked for is the same one: what plays there now was built from the copy that was lost or damaged, or nothing
    //  was. One dip, as for any board.)
    const auto announced = announceBoard();
    showPlaces();
    requestBoard (replacedId.isNotEmpty() && hasOnBoard (replacedId), announced);
}

// The board out of a set of settings: its <Board>, or none, which is the board every amp starts with.
void Processor::readBoard (const XmlElement* boardXml)
{
    std::vector<int> sequence;
    std::vector<Coming> coming;

    if (boardXml == nullptr)
    {
        sequence.push_back (-1);
    }
    else
    {
        auto boost = false;

        for (auto* e : boardXml->getChildIterator())
        {
            if (e->hasTagName ("Boost"))
            {
                if (! boost)
                    sequence.push_back (-1);

                boost = true;
            }
            else if (e->hasTagName ("Pedal"))
            {
                const auto id = e->getStringAttribute ("id");
                auto known = id.isEmpty() || (int) coming.size() >= pedalPlaces;   // (a pedal is on a board once, and three at most)

                for (const auto& c : coming)
                    known = known || c.id == id;

                if (! known)
                {
                    sequence.push_back ((int) coming.size());
                    coming.push_back ({ id, e->getStringAttribute ("name"), e });
                }
            }
        }
    }

    applyBoard (sequence, coming, false);
}

//==============================================================================
/*  The settings: small, and in a fixed order with fixed figures, so that the same settings are the same bytes.
    <LiveRoomAmp version amp ampName cab cabName preset  [input] gate gateOn output [transpose] [doubler]
    [doublerSpread] boostOn drive tight
    gain bass middle treble presence volume [ampOn] cabOn/>. The sounds by fingerprint, with the name shown beside each.

    `input` (the Input knob, added after settings were first written) is there only when it is not 0 dB. At 0 dB it
    does nothing, and settings without it are what every build before the knob wrote: left out, those settings are
    still the same bytes when written again (a band's file and its scenes do not change by being opened), and a
    preset saved before the knob is not "edited" the moment it is loaded. Read back, no `input` is 0 dB.

    `transpose` (added later still) is there only when it is not 0, on the same conditions word for word
    (docs/realtime-rules.md 3.4): this is the one place that writes it, setState gives a missing one its starting
    value, and that starting value can never move from 0.

    `doubler` and `doublerSpread` (docs/nam-plan.md 5e 6) the same again: `doubler` is there only when it is on, and
    `doublerSpread` only when it is not 6 ms. Their starting values, off and 6 ms, can never move. Settings from
    before the Doubler are the same bytes written again, and read back they switch it off and put Spread at 6.

    `ampOn` (the switch on the head, 2026-12-17) the same once more: it is there, as 0, only when the head is switched
    off. Its starting value, on, can never move. Settings from before the switch are the same bytes written again,
    and read back the amp is on. Unlike the four above it belongs to the sound: a preset holds it, and is "edited"
    when it is changed.

    The board (docs/nam-plan.md 5d 6) is a child, <Board>, written only when the board is not the one every amp
    starts with (the Boost alone): settings from before boards are the same bytes written again. Its children are
    the board left to right: <Boost/>, and <Pedal id name on [drive] [tone] [blend] level/> for each added pedal,
    with the knobs that pedal has and no others, in that order, with two figures. The pool's fifteen parameters are
    written there and nowhere else. The Boost's switch and knobs stay the three attributes they are. A pedal the
    band does not have is written as the element it was read from, attribute for attribute. No <Board> read back is
    the starting board: the pedals come off. A <Board> with no <Boost/> leaves the Boost off the board, and off. */
std::unique_ptr<XmlElement> Processor::createState() const
{
    auto xml = std::make_unique<XmlElement> ("LiveRoomAmp");
    xml->setAttribute ("version", 1);
    xml->setAttribute ("amp", amp.id);
    xml->setAttribute ("ampName", amp.name);
    xml->setAttribute ("cab", cabChosen.id);
    xml->setAttribute ("cabName", cabChosen.name);
    xml->setAttribute ("preset", preset);

    for (auto* p : getParameters())
    {
        if (p == impl->input && std::abs (impl->input->get()) < 0.005f)   // (0 dB, as it would be written: "0.00")
            continue;

        if (p == impl->transpose && roundToInt (impl->transpose->get()) == 0)
            continue;

        if (p == impl->doublerOn && ! impl->doublerOn->get())
            continue;

        if (p == impl->doublerSpread && std::abs (impl->doublerSpread->get() - spreadAtStart) < 0.005f)   // (6 ms, as it would be written: "6.00")
            continue;

        if (p == impl->ampOn && impl->ampOn->get())   // (on, the start: not written)
            continue;

        if (impl->inPool (p))   // (the board's: in <Board>, under the pedal they are the knobs of)
            continue;

        if (auto* f = dynamic_cast<AudioParameterFloat*> (p))       xml->setAttribute (f->getParameterID(), String (f->get(), 2));
        else if (auto* b = dynamic_cast<AudioParameterBool*> (p))   xml->setAttribute (b->getParameterID(), b->get() ? 1 : 0);
    }

    if (! startingBoard())
    {
        auto* boardXml = xml->createNewChildElement ("Board");

        for (const auto which : order)
        {
            if (which < 0)
            {
                boardXml->createNewChildElement ("Boost");
                continue;
            }

            const auto& place = places[(size_t) which];
            const auto& q = impl->pool[which];
            const auto found = library.findPedal (place.id);

            if (! found && place.kept != nullptr)
            {
                boardXml->addChildElement (new XmlElement (*place.kept));
                continue;
            }

            auto* e = boardXml->createNewChildElement ("Pedal");
            e->setAttribute ("id", place.id);
            e->setAttribute ("name", place.name);
            e->setAttribute ("on", q.on->get() ? 1 : 0);

            if (found && found->look.drive)   e->setAttribute ("drive", String (q.drive->get(), 2));
            if (found && found->look.tone)    e->setAttribute ("tone", String (q.tone->get(), 2));
            if (found && found->look.blend)   e->setAttribute ("blend", String (q.blend->get(), 2));

            e->setAttribute ("level", String (q.level->get(), 2));
        }
    }

    return xml;
}

bool Processor::setState (const XmlElement& xml)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (! xml.hasTagName ("LiveRoomAmp"))
        return false;

    // (a setting the file does not have keeps its starting value: a preset from an earlier build still loads)
    for (auto* p : getParameters())
    {
        if (impl->inPool (p))   // (the board's: readBoard, below, which leaves a pedal that stays as it is)
            continue;

        if (auto* f = dynamic_cast<AudioParameterFloat*> (p))
            f->setValueNotifyingHost (f->convertTo0to1 ((float) xml.getDoubleAttribute (f->getParameterID(), (double) f->convertFrom0to1 (p->getDefaultValue()))));
        else if (auto* b = dynamic_cast<AudioParameterBool*> (p))
            b->setValueNotifyingHost (xml.getBoolAttribute (b->getParameterID(), p->getDefaultValue() > 0.5f) ? 1.0f : 0.0f);
    }

    // The board: asked for again only when its pedals or their order are other ones (or one that was missing has
    // arrived, or one that had no room has it now). With the amp sound below, if both change, it is one dip.
    readBoard (xml.getChildByName ("Board"));

    preset = xml.getStringAttribute ("preset");
    const auto ampId = xml.getStringAttribute ("amp"), cabId = xml.getStringAttribute ("cab");
    const auto ampName = xml.getStringAttribute ("ampName"), cabName = xml.getStringAttribute ("cabName");

    // The sounds only when they are other ones (or one that was missing has since arrived): settings handed back
    // unchanged are not heard. The saved name goes with a sound that is not on this Mac, so it can still be named.
    if (ampId != amp.id || (amp.missing && library.find (ampId)))
        chooseAmp (ampId, ampName, false);

    if (cabId != cabChosen.id || (cabChosen.missing && library.find (cabId)))
        chooseCab (cabId, cabName);

    return true;
}

void Processor::getStateInformation (MemoryBlock& into)   { copyXmlToBinary (*createState(), into); }

void Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        setState (*xml);
}

//==============================================================================
void Format::findAllTypesForFile (OwnedArray<PluginDescription>& into, const String& identifier)
{
    if (identifier == pluginIdentifier)
        into.add (new PluginDescription (description()));
}

void Format::createPluginInstance (const PluginDescription& d, double, int, PluginCreationCallback done)
{
    if (isAmp (d))   done (std::make_unique<Processor> (library), {});
    else             done (nullptr, "No built-in plugin of that name");
}

//==============================================================================
struct LoaderHeld { SharedResourcePointer<Loader> loader; };

Library::Library (const File& folder) : dir (folder), pedalDir (folder.getSiblingFile ("Pedals")), held (std::make_unique<LoaderHeld>())
{
    presetDir = folder.getSiblingFile ("Amp presets");
    read();
    readPedals();

    // What a sound costs is in the index from the day it was added. One that has none (added before costs were
    // kept) counts as `unmeasuredCost` until the loader has measured it: one file at a time, a little after the app
    // has started, so that the band's own sounds are loaded first. (Never in a run with no message loop.)
    // The reference work is timed by itself first (5d 15b, 4), and then the files that have no figures.
    Timer::callAfterDelay (4000, [weak = WeakReference<Library> (this)]
    {
        if (weak != nullptr)
            weak->timeReference();
    });
}

Library::~Library() = default;

String Library::macModel()
{
   #if JUCE_WINDOWS
    return platform::computerModel();
   #else
    char name[128] = {};
    size_t size = sizeof (name) - 1;

    if (sysctlbyname ("hw.model", name, &size, nullptr, 0) != 0)
        return "unknown";

    return String (CharPointer_UTF8 (name)).trim();
   #endif
}

/*  What every sound and pedal counts, from its two figures and the reference as it now stands. Nothing is
    measured; nothing is written. */
void Library::recount()
{
    for (auto& s : all)
        s.cost = s.cab ? 0.0 : countedOf (s.timed, s.beside, macReference);

    for (auto& p : allPedals)
        p.cost = countedOf (p.timed, p.beside, macReference);
}

// Kept only if it is lower than what is kept (or nothing is). True if it was. Only ever given a figure the reference
// work was timed at (Timed::reference, or the reference by itself), never one worked out (Timed::beside): 5d 15c.
bool Library::lowerReference (double percent)
{
    if (! (percent > 0.0))
        return false;

    percent = asKept (percent);

    if (macReference > 0.0 && percent >= macReference)
        return false;

    macReference = percent;
    recount();
    return true;
}

void Library::referenceSeen (double percent)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (! lowerReference (percent))
        return;

    write();   // (the one number: the files' own figures are as they were, in both indexes)
    ++changes;

    if (onChange != nullptr)
        onChange();
}

/*  The reference work by itself, once a little after each launch, on the loader thread behind the band's own
    sounds; then the files that have no figures. Not while the band is recorded or counted in: tried again a
    little later, as measureUnmeasured is. Never in a run with no message loop. */
void Library::timeReference()
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (takeRunning != nullptr && takeRunning())
    {
        Timer::callAfterDelay (4000, [weak = WeakReference<Library> (this)]
        {
            if (weak != nullptr)
                weak->timeReference();
        });
        return;
    }

    held->loader->add ([weak = WeakReference<Library> (this)]
    {
        const auto percent = referencePercentAlone();

        MessageManager::callAsync ([weak, percent]
        {
            if (weak == nullptr)
                return;

            weak->referenceSeen (percent);
            weak->measureUnmeasured();
        });
    });
}

double Library::referenceAloneNow()   { return referencePercentAlone(); }

std::vector<Library::Window> Library::windowsOfLast()
{
    const auto& kept = windowsHere();
    return { kept.windows.begin(), kept.windows.begin() + kept.count };
}

Library::Measured Library::measureNow (const File& file, bool asPedal)
{
    Measured m;
    const auto began = Time::getMillisecondCounterHiRes();

    if (auto loaded = loadNam (file, asPedal || quality() == Quality::lite); loaded.dsp != nullptr && sameRate (loaded.expectedRate, modelRate))
    {
        auto finite = true;
        const auto timed = costPercentOf (*loaded.dsp, finite);
        m.ok = finite;
        m.timed = timed.percent;
        m.beside = timed.beside;
        m.referenceTimed = timed.reference;

        if (lowerReference (timed.reference))
            write();

        m.counts = countedOf (m.timed, m.beside, macReference);
    }

    m.reference = macReference;
    m.seconds = (Time::getMillisecondCounterHiRes() - began) / 1000.0;
    return m;
}

File Library::fileOf (const Sound& s) const   { return dir.getChildFile (s.id + (s.cab ? ".wav" : ".nam")); }

Array<Sound> Library::sounds (bool cabs) const
{
    Array<Sound> found;

    for (const auto& s : all)   // (in the order they were added: index.xml keeps it)
        if (s.cab == cabs)
            found.add (s);

    return found;
}

StringArray headLooks()   { return { "plain", "bright", "dark", "bass" }; }
StringArray cabLooks()    { return { "1x12", "2x12", "4x12", "4x10" }; }

String lookWords (const String& look)
{
    if (look.containsChar ('x'))
        return look.replace ("x", " x ");

    return look.substring (0, 1).toUpperCase() + look.substring (1);
}

bool Library::rename (const String& id, const String& name)
{
    JUCE_ASSERT_MESSAGE_THREAD

    for (auto& s : all)
        if (s.id == id && name.trim().isNotEmpty())
        {
            s.name = name.trim();
            write();
            ++changes;
            return true;
        }

    return false;
}

bool Library::setLook (const String& id, const String& look)
{
    JUCE_ASSERT_MESSAGE_THREAD

    for (auto& s : all)
        if (s.id == id && (s.cab ? cabLooks() : headLooks()).contains (look))
        {
            s.look = look;
            write();
            ++changes;
            return true;
        }

    return false;
}

std::optional<Sound> Library::find (const String& id) const
{
    for (const auto& s : all)
        if (s.id == id)
            return s;

    return {};
}

void Library::read()
{
    all.clear();

    if (auto xml = parseXML (dir.getChildFile ("index.xml")))
    {
        // (figures made another way, or on another model of Mac, are not used: each file is measured again, and
        //  the reference is this Mac's to find)
        const auto costsKept = xml->getStringAttribute ("measured") == costsMeasuredAs && xml->getStringAttribute ("mac") == macModel();
        macReference = costsKept ? jmax (0.0, xml->getDoubleAttribute ("reference")) : 0.0;

        for (auto* e : xml->getChildWithTagNameIterator ("Sound"))
        {
            Sound s;
            s.id = e->getStringAttribute ("id");
            s.name = e->getStringAttribute ("name");
            s.cab = e->getStringAttribute ("kind") == "cab";
            s.includesSpeaker = e->getBoolAttribute ("speaker");
            s.look = e->getStringAttribute ("look");
            s.timed = costsKept && ! s.cab ? e->getDoubleAttribute ("cost") : 0.0;
            s.beside = costsKept && ! s.cab ? e->getDoubleAttribute ("beside") : 0.0;
            s.cost = countedOf (s.timed, s.beside, macReference);
            s.bytes = fileOf (s).getSize();

            if (s.id.length() == 64 && fileOf (s).existsAsFile() && ! find (s.id))
                all.add (s);
        }
    }

    // A file that is in the folder and not in the index (the folder brought over without it): listed under its file's name.
    for (const auto& f : dir.findChildFiles (File::findFiles, false, "*.nam;*.wav"))
        if (const auto id = f.getFileNameWithoutExtension(); id.length() == 64 && ! find (id))
            all.add ({ id, (f.hasFileExtension ("wav") ? "Cab " : "Amp sound ") + id.substring (0, 6), f.hasFileExtension ("wav"), false, f.getSize(), {}, 0.0 });
}

/*  Amps/index.xml: <Amps measured="3" mac="Mac17,2" reference="2.071"><Sound id name kind [speaker] [look]
    [cost="2.47" beside="2.093"]/>...</Amps>. `cost` and `beside` are the file's two figures AS MEASURED (5d 15b, 3:
    Sound::timed and Sound::beside); what the file counts is worked out from them and `reference` each time the
    index is read, and is not stored. `reference` is this Mac's, for the pedals' index too. */
static String figure (double percent)   { return String (percent, 3); }

void Library::write() const
{
    XmlElement xml ("Amps");
    xml.setAttribute ("measured", costsMeasuredAs);
    xml.setAttribute ("mac", macModel());

    if (macReference > 0.0)
        xml.setAttribute ("reference", figure (macReference));

    for (const auto& s : all)
    {
        auto* e = xml.createNewChildElement ("Sound");
        e->setAttribute ("id", s.id);
        e->setAttribute ("name", s.name);
        e->setAttribute ("kind", s.cab ? "cab" : "amp");

        if (s.includesSpeaker)
            e->setAttribute ("speaker", 1);

        if (s.look.isNotEmpty())
            e->setAttribute ("look", s.look);

        if (s.timed > 0.0)
        {
            e->setAttribute ("cost", figure (s.timed));
            e->setAttribute ("beside", figure (s.beside));
        }
    }

    dir.createDirectory();
    xml.writeTo (dir.getChildFile ("index.xml"));
}

/*  The checks and the copy. Not on the message thread in the app (it reads, builds and measures: tens of
    milliseconds), and never the audio thread. */
static Added checkAndCopy (const File& file, const String& nameGiven, const File& dir, double macReference, bool copy = true)
{
    const String kHz = String::fromUTF8 ("\xc2\xa0kHz");   // (a no-break space: "48 kHz" never breaks across lines, A7)
    Added result;
    const auto isCab = file.hasFileExtension ("wav");
    result.sound.cab = isCab;
    result.sound.name = nameGiven.trim();
    MemoryBlock bytes;

    if (! (isCab || file.hasFileExtension ("nam")))
    {
        result.error = "Only .nam and .wav files can be added here.";
        return result;
    }

    if (! file.existsAsFile() || file.getSize() > 64 * 1024 * 1024 || ! file.loadFileAsData (bytes) || bytes.isEmpty())
    {
        result.error = "That file could not be opened. Check that it is still there, then add it again.";
        return result;
    }

    result.sound.id = fingerprintOf (bytes);
    result.sound.bytes = (int64) bytes.getSize();

    if (isCab)
    {
        String error;

        if (loadCab (file, error) == nullptr)
        {
            result.error = "This file is not a cab Live Room can read: it may be damaged. Get the file again, or choose another.";
            return result;
        }
    }
    else
    {
        auto loaded = loadNam (file, quality() == Quality::lite);

        if (loaded.dsp == nullptr)
        {
            // (the words are the ux-designer's to settle with the page, as the others here)
            result.detail = loaded.error;
            result.error = loaded.error == "channels"         ? String ("This amp sound is stereo. " + String (pluginName) + " takes sounds made in mono. Look for a mono version of it.")
                         : loaded.error.startsWith ("kind: ") ? String ("This kind of amp sound cannot be played live. Choose a newer version of it if there is one, or another sound.")
                                                              : String ("This file is not an amp sound Live Room can read: it may be damaged. Get the file again, or choose another.");
            return result;
        }

        if (! sameRate (loaded.expectedRate, modelRate))
        {
            const auto rate = String (loaded.expectedRate / 1000.0, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
            result.error = "This amp sound was made for " + rate + kHz + ". " + String (pluginName) + " takes sounds made for 48" + kHz
                         + ". Look for a 48" + kHz + " version of it, or choose another.";
            return result;
        }

        // (its two figures, and what it counts with the reference as it stood when the file was handed over, or as
        //  just timed beside it if that is lower, which Library::accept will then keep: what the bar judges.
        //  Library::accept counts it again.)
        auto finite = true;
        const auto timed = costPercentOf (*loaded.dsp, finite);
        result.sound.timed = timed.percent;
        result.sound.beside = timed.beside;
        result.referenceTimed = timed.reference;
        result.costPercent = countedOf (timed.percent, timed.beside, lowerKnown (macReference, timed.reference));

        if (! finite)
        {
            result.error = "This file is not an amp sound Live Room can read: it may be damaged. Get the file again, or choose another.";
            return result;
        }

        if (result.costPercent > heaviestNow.load())
        {
            result.error = "This amp sound needs more computer power than can be spared while the whole band plays. Look for a smaller version of it (often called lite, feather or nano), or choose another.";
            return result;
        }

        result.sound.includesSpeaker = loaded.includesSpeaker;

        if (result.sound.name.isEmpty())
            result.sound.name = loaded.name;
    }

    if (result.sound.name.isEmpty())
        result.sound.name = file.getFileNameWithoutExtension();

    if (! copy)   // (checked only: Library::check)
    {
        result.ok = true;
        return result;
    }

    // In under its fingerprint: written beside its place and then moved there, so the name never holds half a file.
    dir.createDirectory();
    const auto target = dir.getChildFile (result.sound.id + (isCab ? ".wav" : ".nam"));

    // The copy is written when it is not there, and also when what is there is not this file any more (a copy that
    // was damaged: its name is the fingerprint its bytes should have), as a pedal's is.
    auto whole = false;

    if (target.existsAsFile() && target.getSize() == (int64) bytes.getSize())
    {
        MemoryBlock there;
        whole = target.loadFileAsData (there) && fingerprintOf (there) == result.sound.id;
    }

    if (! whole)
    {
        const auto part = target.getSiblingFile (target.getFileName() + ".part");

        if (! part.replaceWithData (bytes.getData(), bytes.getSize()) || ! part.moveFileTo (target))
        {
            part.deleteFile();
            result.error = "The file could not be copied into Live Room's folder.";
            return result;
        }

        result.replaced = true;   // (accept: true only for a sound the band has already)
    }

    result.ok = true;
    return result;
}

Added Library::accept (Added added)
{
    // (the reference was timed beside the file, whatever became of the file: if it is the lowest yet, it is kept,
    //  and written with the index below or, if nothing else is, by itself)
    const auto lowered = lowerReference (added.referenceTimed);
    const auto written = added.ok && ! find (added.sound.id);

    if (lowered && ! written)
    {
        write();
        ++changes;

        if (onChange != nullptr)
            onChange();
    }

    if (added.ok)
    {
        if (auto known = find (added.sound.id))
        {
            added.sound = *known;   // (already here: as it is known, under the name it has)
            added.costPercent = known->cost;

            // Its copy was gone or damaged and is whole again: every amp that plays it reads it again, in one dip.
            if (added.replaced)
                for (auto* p : ampsNow())
                    p->soundReplaced (known->id);
        }
        else
        {
            added.replaced = false;
            added.sound.cost = added.sound.cab ? 0.0 : countedOf (added.sound.timed, added.sound.beside, macReference);   // (what the band's count adds up: 5d 3.3)
            added.costPercent = added.sound.cost;
            all.add (added.sound);
            write();
            ++changes;

            if (onChange != nullptr)
                onChange();
        }
    }

    return added;
}

/*  No file is added while the band is recorded or counted in (docs/nam-plan.md 5d 15, asked for by the review):
    adding one can bring a pedal to the boards that named it while it was missing, or have a sound whose copy was
    damaged read again by every amp that plays it, and each of those is a dip in somebody's take. The page keeps
    out of a take already; this is the engine saying so itself, as removePedal does. It is asked when the file is
    handed over: a take that begins in the moment the file is being checked is not looked for again. */
static const char* const notInATake = "Not while recording: press Stop first.";

Added Library::addNow (const File& file, const String& name)
{
    if (takeRunning != nullptr && takeRunning())
    {
        Added refused;
        refused.error = notInATake;
        return refused;
    }

    return accept (checkAndCopy (file, name, dir, macReference));
}

void Library::add (const File& file, const String& name, std::function<void (Added)> doneIn)
{
    if (takeRunning != nullptr && takeRunning())
    {
        MessageManager::callAsync ([done = std::move (doneIn)]
        {
            Added refused;
            refused.error = notInATake;

            if (done != nullptr)
                done (refused);
        });
        return;
    }

    held->loader->add ([file, name, folder = dir, reference = macReference, weak = WeakReference<Library> (this), done = std::move (doneIn)]
    {
        auto added = checkAndCopy (file, name, folder, reference);

        MessageManager::callAsync ([weak, done, added]
        {
            if (weak != nullptr && done != nullptr)
                done (weak->accept (added));
        });
    });
}

void Library::check (const File& file, const String& name, std::function<void (Added)> doneIn)
{
    // (the same checks as add, on the loader thread, with nothing copied: the answer only)
    held->loader->add ([file, name, folder = dir, reference = macReference, weak = WeakReference<Library> (this), done = std::move (doneIn)]
    {
        auto added = checkAndCopy (file, name, folder, reference, false);

        MessageManager::callAsync ([weak, done, added]
        {
            if (weak != nullptr && done != nullptr)
                done (added);
        });
    });
}

//==============================================================================
// Saved pedals (docs/nam-plan.md 5d 7): `<data folder>/Pedals/<fingerprint>.nam`, and index.xml beside them:
//   <Pedals><Pedal id name paint knobs="drive,tone" knobStyle light cost [gear]><File id/></Pedal>...</Pedals>
// (the <File> is the pedal's one file today; a pedal of several files, one for each step of a knob, is what it is
//  shaped for: 5d 5.2). An entry stays when its file is taken away: the pedal is then missing, with its look kept.

StringArray pedalKnobKinds()   { return { "drive", "tone", "blend", "level" }; }

static String knobsOf (const PedalLook& look)
{
    StringArray knobs;

    if (look.drive)   knobs.add ("drive");
    if (look.tone)    knobs.add ("tone");
    if (look.blend)   knobs.add ("blend");

    return knobs.joinIntoString (",");
}

static void knobsInto (PedalLook& look, const String& text)
{
    const auto knobs = StringArray::fromTokens (text, ", ", "");
    look.drive = knobs.contains ("drive");
    look.tone = knobs.contains ("tone");
    look.blend = knobs.contains ("blend");
}

String pedalKnobWords (const String& kind, float value)
{
    const auto dot = String::fromUTF8 (" \xc2\xb7 ");
    const auto number = String (value, 1);
    const auto db = [] (float amount) { return (amount >= 0.05f ? "+" : "") + String (std::abs (amount) < 0.05f ? 0.0f : amount, 1) + " dB"; };

    if (kind == "level")   return "Level " + number + dot + db (knobToDb (value, pedalDbAtEnds));
    if (kind == "drive")   return "Drive " + number + dot + db (knobToDb (value, pedalDbAtEnds)) + " into the pedal";
    if (kind == "tone")    return "Tone " + number + dot + (toneAtRest (value) ? String ("as the pedal is") : db (knobToDb (value, pedalToneDb)) + " of treble");

    if (kind == "blend")
        return "Blend " + number + dot + (value > 9.995f ? String ("the pedal alone")
                                         : value < 0.005f ? String ("your clean sound alone")
                                                          : String (roundToInt (value * 10.0f)) + " % pedal");

    return {};
}

StringArray pedalsIn (const XmlElement& settings)
{
    StringArray ids;

    if (auto* boardXml = settings.getChildByName ("Board"))
        for (auto* e : boardXml->getChildWithTagNameIterator ("Pedal"))
            ids.addIfNotAlreadyThere (e->getStringAttribute ("id"));

    ids.removeEmptyStrings();
    return ids;
}

StringArray pedalsIn (const MemoryBlock& settings)
{
    if (settings.isEmpty())
        return {};

    const auto xml = AudioProcessor::getXmlFromBinary (settings.getData(), (int) settings.getSize());
    return xml != nullptr && xml->hasTagName ("LiveRoomAmp") ? pedalsIn (*xml) : StringArray();
}

File Library::pedalFile (const String& id) const   { return pedalDir.getChildFile (id + ".nam"); }

std::optional<Pedal> Library::findPedal (const String& id) const
{
    for (const auto& p : allPedals)
        if (p.id == id)
            return p;

    return {};
}

void Library::readPedals()
{
    allPedals.clear();

    if (auto xml = parseXML (pedalDir.getChildFile ("index.xml")))
    {
        // (as the amp sounds' index; the reference itself is kept there, and read before this)
        const auto costsKept = xml->getStringAttribute ("measured") == costsMeasuredAs && xml->getStringAttribute ("mac") == macModel();

        for (auto* e : xml->getChildWithTagNameIterator ("Pedal"))
        {
            Pedal p;
            p.id = e->getStringAttribute ("id");
            p.look.name = e->getStringAttribute ("name");
            p.look.paint = e->getStringAttribute ("paint");
            p.look.knobStyle = e->getStringAttribute ("knobStyle");
            p.look.light = e->getStringAttribute ("light");
            knobsInto (p.look, e->getStringAttribute ("knobs"));
            p.timed = costsKept ? e->getDoubleAttribute ("cost") : 0.0;
            p.beside = costsKept ? e->getDoubleAttribute ("beside") : 0.0;
            p.cost = countedOf (p.timed, p.beside, macReference);
            p.gear = e->getStringAttribute ("gear");
            p.bytes = pedalFile (p.id).getSize();

            if (p.id.length() == 64 && ! findPedal (p.id))
                allPedals.add (p);
        }
    }
}

void Library::writePedals() const
{
    XmlElement xml ("Pedals");
    xml.setAttribute ("measured", costsMeasuredAs);
    xml.setAttribute ("mac", macModel());

    for (const auto& p : allPedals)
    {
        auto* e = xml.createNewChildElement ("Pedal");
        e->setAttribute ("id", p.id);
        e->setAttribute ("name", p.look.name);
        e->setAttribute ("paint", p.look.paint);
        e->setAttribute ("knobs", knobsOf (p.look));
        e->setAttribute ("knobStyle", p.look.knobStyle);
        e->setAttribute ("light", p.look.light);

        if (p.timed > 0.0)
        {
            e->setAttribute ("cost", figure (p.timed));
            e->setAttribute ("beside", figure (p.beside));
        }

        if (p.gear.isNotEmpty())
            e->setAttribute ("gear", p.gear);

        e->createNewChildElement ("File")->setAttribute ("id", p.id);
    }

    pedalDir.createDirectory();
    xml.writeTo (pedalDir.getChildFile ("index.xml"));
}

/*  The checks an amp sound gets (checkAndCopy), for a file that is to be a pedal, and the copy. One bar for amp
    sounds and pedals (5d 3.4): readable, mono, made for 48 kHz, a kind that plays without the heap, output that is
    numbers, no more than `heaviestPercent` alone. Measured as a pedal plays: a file that holds two sizes at its
    smaller, whatever the amps' quality is. Loader thread in the app; never the audio thread. */
static PedalAdded checkPedalFile (const File& file, const String& nameGiven, const File& dir, double macReference, bool copy)
{
    const String kHz = String::fromUTF8 ("\xc2\xa0kHz");
    PedalAdded result;
    result.pedal.look.name = nameGiven.trim();
    MemoryBlock bytes;

    if (! file.hasFileExtension ("nam"))
    {
        result.error = "Only .nam files can be made into pedals.";
        return result;
    }

    if (! file.existsAsFile() || file.getSize() > 64 * 1024 * 1024 || ! file.loadFileAsData (bytes) || bytes.isEmpty())
    {
        result.error = "That file could not be opened. Check that it is still there, then add it again.";
        return result;
    }

    result.pedal.id = fingerprintOf (bytes);
    result.pedal.bytes = (int64) bytes.getSize();
    auto loaded = loadNam (file, true);

    if (loaded.dsp == nullptr)
    {
        result.detail = loaded.error;
        result.error = loaded.error == "channels"         ? String ("This pedal file is stereo. " + String (pluginName) + " takes files made in mono. Look for a mono version of it.")
                     : loaded.error.startsWith ("kind: ") ? String ("This kind of pedal file cannot be played live. Choose a newer version of it if there is one, or another.")
                                                          : String ("This file is not a pedal Live Room can read: it may be damaged. Get the file again, or choose another.");
        return result;
    }

    if (! sameRate (loaded.expectedRate, modelRate))
    {
        const auto rate = String (loaded.expectedRate / 1000.0, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
        result.error = "This pedal was made for " + rate + kHz + ". " + String (pluginName) + " takes files made for 48" + kHz
                     + ". Look for a 48" + kHz + " version of it, or choose another.";
        return result;
    }

    auto finite = true;
    const auto timed = costPercentOf (*loaded.dsp, finite);
    result.pedal.timed = timed.percent;
    result.pedal.beside = timed.beside;
    result.referenceTimed = timed.reference;
    result.pedal.cost = countedOf (timed.percent, timed.beside, lowerKnown (macReference, timed.reference));   // (as an amp sound's: checkAndCopy)

    if (! finite)
    {
        result.error = "This file is not a pedal Live Room can read: it may be damaged. Get the file again, or choose another.";
        return result;
    }

    if (result.pedal.cost > heaviestNow.load())
    {
        // (the amp sound's sentence, for a pedal: one rule, one sentence)
        result.error = "This pedal needs more computer power than can be spared while the whole band plays. Look for a smaller version of it (often called lite, feather or nano), or choose another.";
        return result;
    }

    // What the file says it is, kept as read. A file that says it is an amp, or includes a speaker, is not refused
    // (the field is often empty or wrong): the answer carries it, so the page can ask (5d 3.4).
    result.pedal.gear = loaded.gear;
    result.saysAmp = loaded.includesSpeaker || (loaded.gear.containsIgnoreCase ("amp") && ! loaded.gear.equalsIgnoreCase ("preamp"));

    if (result.pedal.look.name.isEmpty())
        result.pedal.look.name = loaded.name;

    if (result.pedal.look.name.isEmpty())
        result.pedal.look.name = file.getFileNameWithoutExtension();

    if (! copy)
    {
        result.ok = true;
        return result;
    }

    dir.createDirectory();
    const auto target = dir.getChildFile (result.pedal.id + ".nam");

    // The copy is written when it is not there, and also when what is there is not this file any more (a copy that
    // was damaged: its name is the fingerprint its bytes should have). Written beside its place and then moved
    // there, so the name never holds half a file.
    auto whole = false;

    if (target.existsAsFile() && target.getSize() == (int64) bytes.getSize())
    {
        MemoryBlock there;
        whole = target.loadFileAsData (there) && fingerprintOf (there) == result.pedal.id;
    }

    if (! whole)
    {
        const auto part = target.getSiblingFile (target.getFileName() + ".part");

        if (! part.replaceWithData (bytes.getData(), bytes.getSize()) || ! part.moveFileTo (target))
        {
            part.deleteFile();
            result.error = "The file could not be copied into Live Room's folder.";
            return result;
        }

        result.replaced = true;   // (acceptPedal: true only for a pedal the band has already)
    }

    result.ok = true;
    return result;
}

Array<Processor*> Library::ampsNow() const
{
    const ScopedLock guard (ampsLock);
    return amps;
}

void Library::arrived (Processor& p)   { const ScopedLock guard (ampsLock); amps.addIfNotAlreadyThere (&p); }
void Library::gone (Processor& p)      { const ScopedLock guard (ampsLock); amps.removeAllInstancesOf (&p); }

void Library::tellAmps (const String& replacedId)
{
    for (auto* p : ampsNow())
        p->pedalsChanged ({}, replacedId);
}

PedalAdded Library::acceptPedal (PedalAdded added, const PedalLook& look)
{
    // (the reference seen beside the file, as Library::accept takes it: the one number is in the amp sounds' index)
    if (lowerReference (added.referenceTimed))
    {
        write();
        ++changes;

        if (onChange != nullptr)
            onChange();
    }

    if (! added.ok)
        return added;

    if (const auto known = findPedal (added.pedal.id))
    {
        // The pedal is its file: the same file is never two pedals. (Its copy may have been taken away or damaged
        // and has just been written again, `replaced`: every board that names it reads it again and plays it.)
        added.known = true;
        added.knownAs = known->look.name;
        added.pedal = *known;
        added.pedal.bytes = pedalFile (known->id).getSize();
        tellAmps (added.replaced ? known->id : String());
        return added;
    }

    added.replaced = false;   // (a new pedal: nothing of the band's was replaced)

    // (into the index only if its file is here now: 5d 7.5)
    if (! pedalFile (added.pedal.id).existsAsFile())
    {
        added.ok = false;
        added.error = "The file could not be copied into Live Room's folder.";
        return added;
    }

    const auto name = added.pedal.look.name;   // (the name given, else the file's own, else the file's name on disk)
    added.pedal.cost = countedOf (added.pedal.timed, added.pedal.beside, macReference);
    added.pedal.look = look;
    added.pedal.look.name = name;
    allPedals.add (added.pedal);
    writePedals();
    ++changes;

    if (onChange != nullptr)
        onChange();

    tellAmps();   // (boards that named it while it was not on this Mac take it up, with the settings they kept for it)
    return added;
}

PedalAdded Library::addPedalNow (const File& file, const PedalLook& look)
{
    if (takeRunning != nullptr && takeRunning())   // (as an amp sound: Library::addNow)
    {
        PedalAdded refused;
        refused.error = notInATake;
        return refused;
    }

    return acceptPedal (checkPedalFile (file, look.name, pedalDir, macReference, true), look);
}

void Library::addPedal (const File& file, const PedalLook& look, std::function<void (PedalAdded)> done)
{
    if (takeRunning != nullptr && takeRunning())
    {
        MessageManager::callAsync ([call = std::move (done)]
        {
            PedalAdded refused;
            refused.error = notInATake;

            if (call != nullptr)
                call (refused);
        });
        return;
    }

    addPedalTry (file, look, std::move (done), 0);
}

/*  A deletion's job (removePedal) stands at the end of the loader's queue. An add of the same file that was queued
    before it finds the file still there, copies nothing, and reports back after the file is gone, or just before.
    So an add that reports back for a pedal deleted since it was asked for is run once more: its second job stands
    behind the deletion's, and copies the file in afresh. */
void Library::addPedalTry (const File& file, const PedalLook& look, std::function<void (PedalAdded)> doneIn, int tries)
{
    held->loader->add ([file, look, tries, folder = pedalDir, reference = macReference, asked = removalsDone, weak = WeakReference<Library> (this), done = std::move (doneIn)]
    {
        auto added = checkPedalFile (file, look.name, folder, reference, true);

        MessageManager::callAsync ([weak, done, added, file, look, tries, asked]
        {
            if (weak == nullptr)
                return;

            if (const auto removed = weak->removedAt.find (added.pedal.id); added.ok && tries == 0 && removed != weak->removedAt.end() && removed->second > asked)
            {
                weak->addPedalTry (file, look, done, 1);
                return;
            }

            const auto result = weak->acceptPedal (added, look);

            if (done != nullptr)
                done (result);
        });
    });
}

void Library::checkPedal (const File& file, std::function<void (PedalAdded)> doneIn)
{
    held->loader->add ([file, folder = pedalDir, reference = macReference, weak = WeakReference<Library> (this), done = std::move (doneIn)]
    {
        auto added = checkPedalFile (file, {}, folder, reference, false);

        MessageManager::callAsync ([weak, done, added]() mutable
        {
            if (weak == nullptr || done == nullptr)
                return;

            if (const auto known = weak->findPedal (added.pedal.id); added.ok && known)
            {
                added.known = true;
                added.knownAs = known->look.name;
            }

            done (added);
        });
    });
}

bool Library::updatePedal (const String& id, const PedalLook& look)
{
    JUCE_ASSERT_MESSAGE_THREAD

    for (auto& p : allPedals)
        if (p.id == id)
        {
            const auto name = look.name.trim().isNotEmpty() ? look.name.trim() : p.look.name;
            p.look = look;
            p.look.name = name;
            writePedals();
            ++changes;

            if (onChange != nullptr)
                onChange();

            tellAmps();   // (a knob taken off goes to rest and is hidden wherever the pedal is; its name is the new one)
            return true;
        }

    return false;
}

PedalUsers Library::pedalUsers (const String& id) const
{
    PedalUsers users;

    for (auto* p : ampsNow())
        if (p->hasOnBoard (id))
            users.boards.add (p);

    for (const auto& preset : presetFiles())
        if (const auto xml = parseXML (preset.file); xml != nullptr && pedalsIn (*xml).contains (id))
            users.presets.add (preset.name);

    if (scenesWith != nullptr)
        users.scenes = scenesWith (id);

    return users;
}

bool Library::removePedal (const String& id)
{
    JUCE_ASSERT_MESSAGE_THREAD

    // (the Boost is no file; and never while the band is recorded or counted in: it changes boards)
    if (id == boostId || ! findPedal (id) || (takeRunning != nullptr && takeRunning()))
        return false;

    // 1. Off every board that has it, now, by the ordinary change of a board: a deleted pedal left on a board would
    //    go on playing from the model already built until that player next moved anything (5d 7.5, "Why").
    auto boardsChanged = false;

    for (auto* p : ampsNow())
        if (p->hasOnBoard (id))
        {
            p->pedalsChanged (id);
            boardsChanged = true;
        }

    // 2. Out of the index, written at once.
    for (int i = allPedals.size(); --i >= 0;)
        if (allPedals.getReference (i).id == id)
            allPedals.remove (i);

    removedAt[id] = ++removalsDone;
    writePedals();
    ++changes;

    // 3. Live Room's copy of the file, by a job at the end of the loader's queue: every load asked for before it,
    //    which might still read the file, has then finished; none asked for after it can name the file, because
    //    the library no longer finds the pedal. Presets, scenes and other stored settings are left exactly as they
    //    are: they name the file by its contents, and adding the file again mends all of them at once.
    held->loader->add ([file = pedalFile (id)] { file.deleteFile(); });

    if (onChange != nullptr)
        onChange();

    if (boardsChanged && bandChanged != nullptr)
        bandChanged();

    return true;
}

Library::Room Library::room() const
{
    Room r;
    r.limit = limit_;

    for (auto* p : ampsNow())
        r.used += p->roomTaken();

    return r;
}

double Library::costOf (const String& ampSoundId) const
{
    if (const auto found = ampSoundId.isNotEmpty() ? find (ampSoundId) : std::optional<Sound>(); found && ! found->cab)
        return found->cost > 0.0 ? found->cost : unmeasuredCost;

    return 0.0;
}

// The next sound whose cost is not known, measured on the loader thread; then the one after it.
void Library::measureUnmeasured()
{
    JUCE_ASSERT_MESSAGE_THREAD

    // (not while the band is recorded or counted in: a measurement is a sixth of a second flat out on a fast core.
    //  Tried again a little later.)
    if (takeRunning != nullptr && takeRunning())
    {
        Timer::callAfterDelay (4000, [weak = WeakReference<Library> (this)]
        {
            if (weak != nullptr)
                weak->measureUnmeasured();
        });
        return;
    }

    String id;
    File file;
    auto pedal = false;

    for (const auto& s : all)
        if (id.isEmpty() && ! s.cab && s.timed <= 0.0 && ! measureTried.contains (s.id))
        {
            id = s.id;
            file = fileOf (s);
        }

    for (const auto& p : allPedals)
        if (id.isEmpty() && p.timed <= 0.0 && ! measureTried.contains (p.id) && pedalFile (p.id).existsAsFile())
        {
            id = p.id;
            file = pedalFile (p.id);
            pedal = true;
        }

    if (id.isEmpty())
        return;

    measureTried.add (id);

    held->loader->add ([id, file, pedal, lite = quality() == Quality::lite, weak = WeakReference<Library> (this)]
    {
        Timed timed;

        if (auto loaded = loadNam (file, pedal || lite); loaded.dsp != nullptr && sameRate (loaded.expectedRate, modelRate))
        {
            auto finite = true;
            timed = costPercentOf (*loaded.dsp, finite);
        }

        MessageManager::callAsync ([weak, id, pedal, timed]
        {
            if (weak == nullptr)
                return;

            if (timed.percent > 0.0)
            {
                const auto lowered = weak->lowerReference (timed.reference);

                if (pedal)
                {
                    for (auto& p : weak->allPedals)
                        if (p.id == id)
                        {
                            p.timed = timed.percent;
                            p.beside = timed.beside;
                        }

                    weak->recount();
                    weak->writePedals();

                    if (lowered)
                        weak->write();
                }
                else
                {
                    for (auto& s : weak->all)
                        if (s.id == id)
                        {
                            s.timed = timed.percent;
                            s.beside = timed.beside;
                        }

                    weak->recount();
                    weak->write();
                }
            }

            weak->measureUnmeasured();
        });
    });
}

int modelsAlive()   { return modelsAliveNow.load(); }

//==============================================================================
File presetFolder()   { return presetDir; }

Array<PresetFile> presetFiles()
{
    Array<PresetFile> found;

    if (presetDir != File())
        for (const auto& f : presetDir.findChildFiles (File::findFiles, false, "*.xml"))
            found.add ({ f.getFileNameWithoutExtension(), "Yours", f });

    std::sort (found.begin(), found.end(), [] (const PresetFile& a, const PresetFile& b) { return a.name.compareNatural (b.name) < 0; });
    return found;
}

/*  Input and Output level are the player's, not the preset's (the owner, 2026-12-12: "Keep with player"; Design/07
    A8). A preset is the band's: the sound, which is the amp sound, the cab and every other knob and switch. Each
    player sets their own instrument's level into it and their own level out of it. So a preset's file holds
    neither; loading one leaves both where the player has them (a preset saved before this rule holds an output and
    may hold an input: they are read past); and "edited" does not look at them. They stay in the player's own
    settings (createState, so the band's file, scenes and kept settings), which is what a scene puts back.

    Transpose is the player's in the same way (docs/nam-plan.md 5c.3): a preset is a sound, a tuning is the player's
    for the song, and the scene carries it.

    And so are the Doubler and its Spread (docs/nam-plan.md 5e 6): whether a guitar is doubled depends on the band
    and the song, not on the amp's tone, and no preset saved before it has one. */
static const char* const playersOwn[] = { "input", "output", "transpose", "doubler", "doublerSpread" };

static void withoutPlayersOwn (XmlElement& settings)
{
    for (auto* id : playersOwn)
        settings.removeAttribute (id);
}

// (the settings about to be given to the amp, with Input and Output level as the amp has them now: written as
//  createState writes them, so what setState reads back is the value that is there)
static void withLevelsAsNow (XmlElement& settings, const Processor& p)
{
    const auto now = p.createState();

    for (auto* id : playersOwn)
    {
        if (now->hasAttribute (id))   settings.setAttribute (id, now->getStringAttribute (id));
        else                          settings.removeAttribute (id);   // (Input at 0 dB, Transpose at 0, the Doubler off and Spread at 6 ms are not written: none is the start)
    }
}

// (two sets of settings are the same sound when nothing but the preset's name and the player's own levels differs)
static bool sameSettings (const XmlElement& a, const XmlElement& b)
{
    XmlElement x (a), y (b);
    x.removeAttribute ("preset");
    y.removeAttribute ("preset");
    withoutPlayersOwn (x);
    withoutPlayersOwn (y);
    return x.isEquivalentTo (&y, true);
}

bool presetEdited (Processor& p, const File& file)
{
    const auto xml = parseXML (file);
    return xml == nullptr || ! sameSettings (*xml, *p.createState());
}

void presetStatus (Processor& p, const Array<PresetFile>& list, int& index, bool& edited)
{
    index = -1;
    edited = false;

    for (int i = 0; i < list.size(); ++i)
        if (list.getReference (i).name == p.presetName() && p.presetName().isNotEmpty())
        {
            index = i;
            edited = presetEdited (p, list.getReference (i).file);
            return;
        }
}

bool loadPreset (Processor& p, const File& file)
{
    auto xml = parseXML (file);

    if (xml == nullptr || ! xml->hasTagName ("LiveRoomAmp"))
        return false;

    xml->setAttribute ("preset", file.getFileNameWithoutExtension());
    withLevelsAsNow (*xml, p);
    return p.setState (*xml);
}

bool putBack (Processor& p, const MemoryBlock& settings)
{
    auto xml = AudioProcessor::getXmlFromBinary (settings.getData(), (int) settings.getSize());

    if (xml == nullptr || ! xml->hasTagName ("LiveRoomAmp"))
        return false;

    withLevelsAsNow (*xml, p);
    return p.setState (*xml);
}

bool savePreset (Processor& p, const String& nameIn)
{
    const auto name = File::createLegalFileName (nameIn.trim());

    if (name.isEmpty() || presetDir == File() || ! presetDir.createDirectory())
        return false;

    p.setPresetName (name);
    auto xml = p.createState();
    withoutPlayersOwn (*xml);
    return xml->writeTo (presetDir.getChildFile (name + ".xml"));
}

//==============================================================================
static var lastAdded, lastPedal, lastBoard;
static int addsDone = 0, pedalAddsDone = 0;

static PedalLook lookFrom (const var& command, PedalLook look = {})
{
    if (command.hasProperty ("name"))        look.name = command["name"].toString();
    if (command.hasProperty ("knobs"))       knobsInto (look, command["knobs"].toString());
    if (command.hasProperty ("paint"))       look.paint = command["paint"].toString();
    if (command.hasProperty ("knobStyle"))   look.knobStyle = command["knobStyle"].toString();
    if (command.hasProperty ("light"))       look.light = command["light"].toString();

    return look;
}

static var describePedalAdded (const PedalAdded& added)
{
    auto o = new DynamicObject();
    o->setProperty ("ok", added.ok);
    o->setProperty ("error", added.error);
    o->setProperty ("detail", added.detail);
    o->setProperty ("id", added.pedal.id);
    o->setProperty ("name", added.pedal.look.name);
    o->setProperty ("knobs", knobsOf (added.pedal.look));
    o->setProperty ("costPercent", added.pedal.cost);
    o->setProperty ("timed", added.pedal.timed);
    o->setProperty ("beside", added.pedal.beside);
    o->setProperty ("referenceTimed", added.referenceTimed);
    o->setProperty ("gear", added.pedal.gear);
    o->setProperty ("saysAmp", added.saysAmp);
    o->setProperty ("known", added.known);
    o->setProperty ("knownAs", added.knownAs);
    o->setProperty ("replaced", added.replaced);
    return var (o);
}

bool testCommand (Library& library, Processor* p, const var& command)
{
    const auto action = command["a"].toString();

    if (action == "ampAdd")
    {
        library.add (File (command["file"].toString()), command["name"].toString(), [] (Added added)
        {
            auto o = new DynamicObject();
            o->setProperty ("ok", added.ok);
            o->setProperty ("error", added.error);
            o->setProperty ("detail", added.detail);
            o->setProperty ("id", added.sound.id);
            o->setProperty ("name", added.sound.name);
            o->setProperty ("cab", added.sound.cab);
            o->setProperty ("costPercent", added.costPercent);
            o->setProperty ("timed", added.sound.timed);
            o->setProperty ("beside", added.sound.beside);
            o->setProperty ("referenceTimed", added.referenceTimed);
            o->setProperty ("replaced", added.replaced);
            lastAdded = var (o);
            ++addsDone;
        });
    }
    else if (action == "ampLite")
    {
        setQuality ((bool) command["on"] ? Quality::lite : Quality::full);
    }
    else if (action == "pedalAdd")
    {
        library.addPedal (File (command["file"].toString()), lookFrom (command), [] (PedalAdded added)
        {
            lastPedal = describePedalAdded (added);
            ++pedalAddsDone;
        });
    }
    else if (action == "pedalLook")
    {
        const auto id = command["pedal"].toString();
        const auto found = library.findPedal (id);
        auto look = lookFrom (command, found ? found->look : PedalLook());
        return found && library.updatePedal (id, look);
    }
    else if (action == "pedalRemove")
    {
        auto o = new DynamicObject();
        lastBoard = var (o);
        const auto users = library.pedalUsers (command["pedal"].toString());
        o->setProperty ("boards", users.boards.size());
        o->setProperty ("presets", users.presets.joinIntoString ("|"));
        o->setProperty ("scenes", users.scenes.joinIntoString ("|"));
        const auto ok = library.removePedal (command["pedal"].toString());
        o->setProperty ("ok", ok);
        return ok;
    }
    else if (action == "bandRoom")
    {
        library.setRoomLimitForTest ((double) command["limit"]);
    }
    else if (p != nullptr && action == "board")
    {
        const auto answer = p->setBoard (StringArray::fromTokens (command["ids"].toString(), ",", ""));
        auto o = new DynamicObject();
        o->setProperty ("ok", answer.ok);
        o->setProperty ("error", answer.error);
        o->setProperty ("needs", answer.needs);
        o->setProperty ("free", answer.free);
        lastBoard = var (o);
        return answer.ok;
    }
    else if (p != nullptr && action == "boardAgain")
    {
        p->tryBoardAgain();
        return true;
    }
    else if (p != nullptr && action == "ampSound")
    {
        p->setAmpSound (command["sound"].toString());
        return true;
    }
    else if (p != nullptr && action == "cabSound")
    {
        p->setCab (command["sound"].toString());
        return true;
    }
    else if (p != nullptr && action == "ampPreset")
    {
        return savePreset (*p, command["name"].toString());
    }
    else if (p != nullptr && action == "ampInput")
    {
        // (the Input knob in dB, as the page sets it; a phone sets it as any parameter, with `param`)
        if (auto* input = dynamic_cast<AudioParameterFloat*> (p->getParameters()[0]); input != nullptr && input->getParameterID() == "input")
        {
            input->setValueNotifyingHost (input->convertTo0to1 (jlimit (input->range.start, input->range.end, (float) (double) command["db"])));
            return true;
        }
    }

    return false;
}

String testDescribe (Library& library, Processor* p)
{
    auto root = new DynamicObject();
    const var keep (root);

    for (const auto cabs : { false, true })
    {
        Array<var> list;

        for (const auto& s : library.sounds (cabs))
        {
            auto o = new DynamicObject();
            o->setProperty ("id", s.id);
            o->setProperty ("name", s.name);
            o->setProperty ("includesSpeaker", s.includesSpeaker);
            o->setProperty ("look", s.look);
            o->setProperty ("bytes", s.bytes);
            o->setProperty ("cost", s.cost);
            o->setProperty ("timed", s.timed);
            o->setProperty ("beside", s.beside);
            list.add (var (o));
        }

        root->setProperty (cabs ? "cabs" : "amps", list);
    }

    root->setProperty ("reference", library.reference());   // (this Mac's, 5d 15b; 0 until it has been timed)
    root->setProperty ("mac", Library::macModel());

    {
        Array<var> list;

        for (const auto& pedal : library.pedals())
        {
            auto o = new DynamicObject();
            o->setProperty ("id", pedal.id);
            o->setProperty ("name", pedal.look.name);
            o->setProperty ("knobs", knobsOf (pedal.look));
            o->setProperty ("paint", pedal.look.paint);
            o->setProperty ("knobStyle", pedal.look.knobStyle);
            o->setProperty ("light", pedal.look.light);
            o->setProperty ("cost", pedal.cost);
            o->setProperty ("timed", pedal.timed);
            o->setProperty ("beside", pedal.beside);
            o->setProperty ("gear", pedal.gear);
            o->setProperty ("fileThere", library.pedalFile (pedal.id).existsAsFile());
            const auto users = library.pedalUsers (pedal.id);
            o->setProperty ("boards", users.boards.size());
            o->setProperty ("presets", users.presets.joinIntoString ("|"));
            o->setProperty ("scenes", users.scenes.joinIntoString ("|"));
            list.add (var (o));
        }

        root->setProperty ("pedals", list);
        auto room = new DynamicObject();
        const auto r = library.room();
        room->setProperty ("used", r.used);
        room->setProperty ("limit", r.limit);
        room->setProperty ("overFull", library.overFull());
        root->setProperty ("room", var (room));
        root->setProperty ("pedalFolder", library.pedalFolder().getFullPathName());
        root->setProperty ("lastPedal", lastPedal);
        root->setProperty ("pedalAdds", pedalAddsDone);
        root->setProperty ("lastBoard", lastBoard);
        root->setProperty ("modelsAlive", modelsAlive());
    }

    root->setProperty ("lastAdd", lastAdded);
    root->setProperty ("adds", addsDone);
    root->setProperty ("lite", quality() == Quality::lite);
    root->setProperty ("folder", library.folder().getFullPathName());
    root->setProperty ("presetFolder", presetFolder().getFullPathName());
    root->setProperty ("isAmp", p != nullptr);

    if (p != nullptr)
    {
        const auto chosen = [] (const Processor::Chosen& c)
        {
            auto o = new DynamicObject();
            o->setProperty ("id", c.id);
            o->setProperty ("name", c.name);
            o->setProperty ("missing", c.missing);
            return var (o);
        };

        root->setProperty ("amp", chosen (p->ampSound()));
        root->setProperty ("cab", chosen (p->cab()));
        root->setProperty ("status", p->status());
        root->setProperty ("loading", p->isLoading());
        root->setProperty ("playsLite", p->playsLite());
        root->setProperty ("badBlocks", p->badBlocks());
        root->setProperty ("swaps", p->swapsDone());
        root->setProperty ("dips", p->dipsDone());
        root->setProperty ("boardsTaken", p->boardsTaken());
        root->setProperty ("boardsPassed", p->boardsPassedBy());
        root->setProperty ("pedalPieces", p->pedalPiecesRun());
        root->setProperty ("shape", p->shape());
        root->setProperty ("roomTaken", p->roomTaken());

        {
            Array<var> list;
            const auto valueOf = [] (RangedAudioParameter* q) { return q != nullptr ? var ((double) q->convertFrom0to1 (q->getValue())) : var(); };

            for (const auto& entry : p->board())
            {
                using State = Processor::BoardEntry::State;
                auto o = new DynamicObject();
                o->setProperty ("boost", entry.boost);
                o->setProperty ("place", entry.place);
                o->setProperty ("id", entry.id);
                o->setProperty ("name", entry.name);
                o->setProperty ("state", entry.state == State::playing ? "playing" : entry.state == State::loading ? "loading"
                                       : entry.state == State::missing ? "missing" : entry.state == State::unreadable ? "unreadable" : "noRoom");
                o->setProperty ("on", valueOf (entry.on));
                o->setProperty ("drive", valueOf (entry.drive));
                o->setProperty ("tone", valueOf (entry.tone));
                o->setProperty ("blend", valueOf (entry.blend));
                o->setProperty ("level", valueOf (entry.level));
                o->setProperty ("tight", valueOf (entry.tight));
                list.add (var (o));
            }

            root->setProperty ("board", list);
        }

        for (auto* q : p->getParameters())
            if (auto* f = dynamic_cast<AudioParameterFloat*> (q); f != nullptr && f->getParameterID() == "input")
                root->setProperty ("input", f->get());   // (Input, in dB: at 0 it is not in `settings`)

        for (auto* q : p->getParameters())
            if (auto* f = dynamic_cast<AudioParameterFloat*> (q); f != nullptr && f->getParameterID() == "transpose")
                root->setProperty ("transpose", roundToInt (f->get()));   // (semitones: at 0 it is not in `settings`)

        // (how far behind the newest sample Transpose's tap stood at the last piece, in samples: 0 when it is off.
        //  This delay is not in `latency` below, on purpose: docs/nam-plan.md 5c.6)
        root->setProperty ("transposeDelay", p->transposeDelay());

        // (the Doubler, for the first guitar in the room, docs/nam-plan.md 5e 14: struck notes taken and turns of
        //  Spread taken since the amp was made, and how far behind the second take stands now, 0 while it is off)
        root->setProperty ("doubler", p->doubled());
        root->setProperty ("doublerAttacks", p->doublerAttacks());
        root->setProperty ("doublerTurns", p->doublerTurns());
        root->setProperty ("doublerDistanceMs", p->doublerDistanceMs());
        root->setProperty ("inputPeak", p->readInputPeak (Processor::PeakReader::test));   // (as the interface gives it: before Input)
        root->setProperty ("outputPeak", p->readOutputPeak (Processor::PeakReader::test));   // (its own reader: the page's meters take theirs)
        root->setProperty ("preset", p->presetName());
        root->setProperty ("latency", p->getLatencySamples());
        root->setProperty ("settings", p->createState()->toString (XmlElement::TextFormat().singleLine()));
    }

    return JSON::toString (keep, true);
}
}
