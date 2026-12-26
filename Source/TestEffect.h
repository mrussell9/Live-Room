#pragma once

#include <JuceHeader.h>

/*  Effects of our own with a known gain and a known delay, for the checks of an instrument's effects chain
    (Tests/instrument_effects.py). ONLY IN A TEST COPY: Engine's constructor adds this format to its format manager
    where LIVEROOM_DATA_DIR is set, and Engine::effectChoicesFor offers its plugins only there. The installed app
    cannot load one, from a menu or from a band's file.

    What one does, on each side alike: the sound is delayed by the kind's `latency` samples (which it reports, as
    an honest plugin does), then multiplied by Gain, then held within plus and minus Ceiling. Gain then Ceiling is not
    Ceiling then Gain, so two of them in a chain say which came first. Three kinds:
      - "Test effect": no delay; a bypass of its own;
      - "Late test effect": `lateBy` samples late; a bypass of its own that keeps the delay, as VST3 asks of a plugin;
      - "Late test effect, no bypass": the same delay and no bypass parameter, so the graph passes the sound round it
        when it is off (JUCE's default, AudioProcessor::processBlockBypassed: straight through, undelayed).

    Its processBlock is ours to keep to docs/realtime-rules.md like any other: no allocation (the delay's memory is
    made in prepareToPlay), no lock, the parameters read as atomics, bounded by the block. Gain and Ceiling are not
    ramped: a check sets them while nothing is listened to.
*/
namespace testfx
{
constexpr const char* formatName = "Live Room test";
constexpr int lateBy = 300;

struct Kind
{
    const char* name;
    int uid;
    int latency;
    bool ownBypass;
};

inline const std::array<Kind, 3>& kinds()
{
    static const std::array<Kind, 3> all { Kind { "Test effect", 0x7e570001, 0, true },
                                           Kind { "Late test effect", 0x7e570002, lateBy, true },
                                           Kind { "Late test effect, no bypass", 0x7e570003, lateBy, false } };
    return all;
}

inline String identifierOf (const Kind& k)   { return "test-effect-" + String::toHexString (k.uid); }

inline PluginDescription description (const Kind& k)
{
    PluginDescription d;
    d.name = k.name;
    d.descriptiveName = k.name;
    d.pluginFormatName = formatName;
    d.category = "Fx";
    d.manufacturerName = "Live Room tests";
    d.version = "1";
    d.fileOrIdentifier = identifierOf (k);
    d.uniqueId = d.deprecatedUid = k.uid;
    d.isInstrument = false;
    d.numInputChannels = 2;
    d.numOutputChannels = 2;
    return d;
}

inline Array<PluginDescription> descriptions()
{
    Array<PluginDescription> all;

    for (const auto& k : kinds())
        all.add (description (k));

    return all;
}

inline const Kind* kindOf (const PluginDescription& d)
{
    if (d.pluginFormatName == formatName)
        for (const auto& k : kinds())
            if (k.uid == d.uniqueId)
                return &k;

    return nullptr;
}

//==============================================================================
class Processor final : public AudioPluginInstance
{
public:
    explicit Processor (const Kind& k)
        : AudioPluginInstance (BusesProperties().withInput ("In", AudioChannelSet::stereo()).withOutput ("Out", AudioChannelSet::stereo())),
          kind (k)
    {
        auto g = std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Gain", NormalisableRange<float> (0.0f, 4.0f), 1.0f);
        auto c = std::make_unique<AudioParameterFloat> (ParameterID { "ceiling", 1 }, "Ceiling", NormalisableRange<float> (0.0f, 4.0f), 4.0f);
        gain = g.get();
        ceiling = c.get();
        addHostedParameter (std::move (g));
        addHostedParameter (std::move (c));

        if (kind.ownBypass)
        {
            auto b = std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false);
            bypass = b.get();
            addHostedParameter (std::move (b));
        }

        setLatencySamples (kind.latency);
    }

    AudioParameterFloat* gain = nullptr;
    AudioParameterFloat* ceiling = nullptr;
    AudioParameterBool* bypass = nullptr;
    std::atomic<int> blocks { 0 }, blocksPassedBy { 0 };   // how often it was run, and how often the graph passed the sound round it

    void fillInPluginDescription (PluginDescription& d) const override   { d = description (kind); }
    AudioProcessorParameter* getBypassParameter() const override         { return bypass; }

    bool isBusesLayoutSupported (const BusesLayout& layout) const override
    {
        const auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
        return in == out && (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo());
    }

    const String getName() const override                 { return kind.name; }

    void prepareToPlay (double, int) override
    {
        line.setSize (2, jmax (1, kind.latency), false, true, false);
        line.clear();
        at = 0;
    }

    void releaseResources() override                      {}

    void processBlock (AudioBuffer<float>& buffer, MidiBuffer&) override
    {
        blocks.fetch_add (1, std::memory_order_relaxed);
        const auto n = buffer.getNumSamples();
        const auto channels = jmin (2, buffer.getNumChannels());
        const auto length = kind.latency;

        if (std::exchange (stale, false))   // (the graph passed the sound round it meanwhile: what the delay holds is old)
            line.clear();

        if (length > 0 && line.getNumSamples() >= length)
        {
            auto next = at;

            for (int ch = 0; ch < channels; ++ch)
            {
                auto* samples = buffer.getWritePointer (ch);
                auto* kept = line.getWritePointer (ch);
                next = at;

                for (int i = 0; i < n; ++i)
                {
                    const auto in = samples[i];
                    samples[i] = kept[next];
                    kept[next] = in;

                    if (++next >= length)
                        next = 0;
                }
            }

            at = next;
        }

        if (bypass != nullptr && bypass->get())
            return;   // (its own bypass: the delay stays, the rest is left out)

        const auto g = gain->get();
        const auto top = ceiling->get();

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* samples = buffer.getWritePointer (ch);

            for (int i = 0; i < n; ++i)
                samples[i] = jlimit (-top, top, samples[i] * g);
        }
    }

    void processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer& midi) override
    {
        // Reached only by the kind with no bypass of its own: JUCE's own way, the sound straight through and not
        // delayed. (A plugin could delay here to match what it reports; most that have no bypass do not.)
        // (Not through the base: with a delay reported, JUCE's own asserts there in a debug build, which writes to
        //  the log on the audio thread. Two in and two out: the sound stays where it is.)
        blocksPassedBy.fetch_add (1, std::memory_order_relaxed);
        stale = true;
        ignoreUnused (buffer, midi);
    }

    using AudioProcessor::processBlockBypassed;

    double getTailLengthSeconds() const override          { return 0.0; }
    bool acceptsMidi() const override                     { return false; }
    bool producesMidi() const override                    { return false; }
    AudioProcessorEditor* createEditor() override         { return nullptr; }
    bool hasEditor() const override                       { return false; }
    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const String&) override  {}

    void getStateInformation (MemoryBlock& into) override
    {
        XmlElement xml ("TestEffect");
        xml.setAttribute ("gain", (double) gain->get());
        xml.setAttribute ("ceiling", (double) ceiling->get());

        if (bypass != nullptr)
            xml.setAttribute ("bypass", bypass->get());

        copyXmlToBinary (xml, into);
    }

    void setStateInformation (const void* data, int size) override
    {
        if (const auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName ("TestEffect"))
        {
            *gain = (float) xml->getDoubleAttribute ("gain", 1.0);
            *ceiling = (float) xml->getDoubleAttribute ("ceiling", 4.0);

            if (bypass != nullptr)
                *bypass = xml->getBoolAttribute ("bypass");
        }
    }

private:
    const Kind kind;
    AudioBuffer<float> line;   // the delay: the last `latency` samples of each side
    int at = 0;
    bool stale = false;        // the audio thread's own

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};

//==============================================================================
class Format final : public AudioPluginFormat
{
public:
    String getName() const override                                                    { return formatName; }

    void findAllTypesForFile (OwnedArray<PluginDescription>& into, const String& identifier) override
    {
        for (const auto& k : kinds())
            if (identifier == identifierOf (k))
                into.add (new PluginDescription (description (k)));
    }

    bool fileMightContainThisPluginType (const String& identifier) override           { return identifier.startsWith ("test-effect-"); }
    String getNameOfPluginFromIdentifier (const String& identifier) override           { return identifier; }
    bool pluginNeedsRescanning (const PluginDescription&) override                     { return false; }
    bool doesPluginStillExist (const PluginDescription&) override                      { return true; }
    bool canScanForPlugins() const override                                            { return false; }
    bool isTrivialToScan() const override                                              { return true; }
    StringArray searchPathsForPlugins (const FileSearchPath&, bool, bool) override     { return {}; }
    FileSearchPath getDefaultLocationsToSearch() override                              { return {}; }

private:
    void createPluginInstance (const PluginDescription& d, double, int, PluginCreationCallback done) override
    {
        if (const auto* k = kindOf (d))   done (std::make_unique<Processor> (*k), {});
        else                              done (nullptr, "No test effect of that name");
    }

    bool requiresUnblockedMessageThreadDuringCreation (const PluginDescription&) const override   { return false; }
};
}
