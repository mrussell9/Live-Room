#include "Media.h"

/*  One model stage over a whole file: the STFT a model's spectra are made with, the plan of the chunks, and the
    loop that feeds an Engine a chunk at a time and writes what is finished. Ported from the trial's host code
    (stem-trial/scripts/stemlib.py: stft, istft, make_plan, make_window, run_stage), which the trial proved against
    torch and against a known filter. The one change: nothing of the song is held but one chunk of each output,
    which is written out as soon as no later chunk can add to it.
*/
namespace media
{
//==============================================================================
struct Stft::Impl
{
    explicit Impl (int n) : fft (n), window ((size_t) n), frame ((size_t) n), re ((size_t) n / 2 + 1), im ((size_t) n / 2 + 1)
    {
        for (int i = 0; i < n; ++i)   // (periodic Hann, as torch.hann_window gives it)
            window[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / n);
    }

    platform::Fft fft;
    std::vector<double> window, frame, re, im, sum;
    std::map<int, std::vector<double>> envelopes;
};

Stft::Stft (int fftSize, int hopSize) : size (fftSize), hop (hopSize), impl (new Impl (fftSize)) {}
Stft::~Stft() = default;

void Stft::forward (const float* x, int samples, float* re, float* im)
{
    const auto pad = size / 2;
    jassert (samples > pad);
    const auto frames = framesFor (samples);
    const auto f = bins();

    for (int t = 0; t < frames; ++t)
    {
        for (int i = 0; i < size; ++i)
        {
            auto at = t * hop + i - pad;   // (centre padding: the chunk mirrored about its first and last sample)

            if (at < 0)                 at = -at;
            else if (at >= samples)     at = 2 * (samples - 1) - at;

            impl->frame[(size_t) i] = (double) x[at] * impl->window[(size_t) i];
        }

        impl->fft.forward (impl->frame.data(), impl->re.data(), impl->im.data());

        for (int k = 0; k < f; ++k)
        {
            re[(size_t) k * (size_t) frames + (size_t) t] = (float) impl->re[(size_t) k];
            im[(size_t) k * (size_t) frames + (size_t) t] = (float) impl->im[(size_t) k];
        }
    }
}

void Stft::inverse (const float* re, const float* im, int frames, float* y, int samples)
{
    const auto pad = size / 2;
    const auto total = size + hop * (frames - 1);
    const auto f = bins();

    if (pad + samples > total)
        fail ("internal", "the inverse STFT was asked for more than its frames hold");

    auto& envelope = impl->envelopes[frames];

    if (envelope.empty())
    {
        envelope.assign ((size_t) total, 0.0);

        for (int t = 0; t < frames; ++t)
            for (int i = 0; i < size; ++i)
                envelope[(size_t) (t * hop + i)] += impl->window[(size_t) i] * impl->window[(size_t) i];
    }

    impl->sum.assign ((size_t) total, 0.0);

    for (int t = 0; t < frames; ++t)
    {
        for (int k = 0; k < f; ++k)
        {
            impl->re[(size_t) k] = re[(size_t) k * (size_t) frames + (size_t) t];
            impl->im[(size_t) k] = im[(size_t) k * (size_t) frames + (size_t) t];
        }

        impl->fft.inverse (impl->re.data(), impl->im.data(), impl->frame.data());

        for (int i = 0; i < size; ++i)
            impl->sum[(size_t) (t * hop + i)] += impl->frame[(size_t) i] * impl->window[(size_t) i];
    }

    for (int i = 0; i < samples; ++i)
    {
        const auto e = envelope[(size_t) (pad + i)];

        if (e < 1.0e-11)
            fail ("internal", "the STFT's window envelope reaches zero inside the chunk");

        y[i] = (float) (impl->sum[(size_t) (pad + i)] / e);
    }
}

//==============================================================================
Plan makePlan (int64 samples, int chunk, double overlap, int marginLeft, int marginRight)
{
    const auto usable = chunk - marginLeft - marginRight;

    if (usable <= 1)
        fail ("internal", "the margins leave nothing of the chunk");

    Plan p;
    p.n = samples;
    p.chunk = chunk;
    p.marginLeft = marginLeft;
    p.marginRight = marginRight;
    p.fade = juce::jlimit (0, usable / 2, (int) std::lrint (overlap * chunk));
    p.step = usable - p.fade;
    p.padLeft = marginLeft + p.fade;
    const auto flatEnd = (int64) chunk - marginRight - p.fade;   // (where a chunk's window starts to fall)
    const auto past = p.padLeft + samples - flatEnd;
    p.chunks = juce::jmax ((int64) 1, (past > 0 ? (past + p.step - 1) / p.step : -((-past) / p.step)) + 1);
    p.total = (p.chunks - 1) * p.step + chunk;
    p.padRight = p.total - p.padLeft - samples;
    return p;
}

std::vector<float> makeWindow (const Plan& p)
{
    std::vector<float> w ((size_t) p.chunk, 0.0f);
    const auto a = p.marginLeft, b = p.chunk - p.marginRight;

    for (int i = a; i < b; ++i)
        w[(size_t) i] = 1.0f;

    for (int i = 0; i < p.fade; ++i)
    {
        const auto s = std::sin (0.5 * juce::MathConstants<double>::pi * (i + 0.5) / p.fade);
        const auto rise = s * s;
        w[(size_t) (a + i)] = (float) rise;
        w[(size_t) (b - p.fade + i)] = (float) (1.0 - rise);   // (exactly one minus the next chunk's rise)
    }

    return w;
}

//==============================================================================
void runStage (StageRun& run)
{
    auto& engine = *run.engine;
    auto& control = Control::get();
    const auto n = run.input->frames;
    const auto songChannels = run.input->channels;
    jassert (songChannels == 1 || songChannels == 2);
    const auto plan = makePlan (n, engine.chunk, run.overlap, engine.marginLeft, engine.marginRight);
    const auto window = makeWindow (plan);
    const auto chunk = engine.chunk, delay = engine.delay, parts = (int) run.keep.size();

    juce::AudioBuffer<float> in (2, chunk), made (parts * 2, chunk), sum (parts * 2, chunk), block (2, chunk), left (2, chunk);
    sum.clear();
    std::vector<std::vector<float*>> madeRows ((size_t) parts);
    std::vector<float* const*> madeAt;

    for (int p = 0; p < parts; ++p)
    {
        madeRows[(size_t) p] = { made.getWritePointer (2 * p), made.getWritePointer (2 * p + 1) };
        madeAt.push_back (madeRows[(size_t) p].data());
    }

    for (int64 k = 0; k < plan.chunks; ++k)
    {
        control.checkpoint();
        const auto start = k * plan.step - plan.padLeft;   // (this chunk's first sample, counted in the song)

        {
            float* at[2] = { in.getWritePointer (0), in.getWritePointer (1) };
            run.input->read (start, at, chunk);

            if (songChannels == 1)
                in.copyFrom (1, 0, in, 0, 0, chunk);
        }

        engine.process (in.getArrayOfReadPointers(), run.keep, madeAt.data());

        // The output for input sample j is made[j + delay]: taken from there, weighed by the window and added to
        // what the chunk before left. The last `delay` samples have no output; they lie in marginRight, where the
        // window is zero.
        for (int row = 0; row < parts * 2; ++row)
        {
            auto* to = sum.getWritePointer (row);
            auto* from = made.getReadPointer (row) + delay;

            for (int i = 0; i < chunk - delay; ++i)
                to[i] += from[i] * window[(size_t) i];
        }

        // Whatever lies before the next chunk's start is finished: written, and the rest moved up.
        const auto finished = k == plan.chunks - 1 ? chunk : plan.step;
        const auto from = juce::jmax ((int64) 0, start), to = juce::jmin (n, start + finished);

        if (to > from)
        {
            const auto offset = (int) (from - start), count = (int) (to - from);

            if (run.residualOf != nullptr)
            {
                float* at[2] = { left.getWritePointer (0), left.getWritePointer (1) };
                run.residualOf->read (from, at, count);
            }

            block.clear();   // (the sum of this stage's parts, for what is left)

            for (int p = 0; p < parts; ++p)
            {
                auto* a = sum.getWritePointer (2 * p) + offset;
                auto* b = sum.getWritePointer (2 * p + 1) + offset;

                if (songChannels == 1)   // (a mono song: the model heard it on both sides; its two answers are averaged)
                    for (int i = 0; i < count; ++i)
                        a[i] = 0.5f * (a[i] + b[i]);

                const float* out[2] = { a, b };
                run.outputs[(size_t) p]->write (out, count);

                for (int c = 0; c < songChannels; ++c)
                    block.addFrom (c, 0, c == 0 ? a : b, count);
            }

            if (run.residualOf != nullptr)
            {
                for (int c = 0; c < songChannels; ++c)
                    juce::FloatVectorOperations::subtract (left.getWritePointer (c), block.getReadPointer (c), count);

                run.residual->write (left.getArrayOfReadPointers(), count);
            }
        }

        if (finished < chunk)
        {
            for (int row = 0; row < parts * 2; ++row)
            {
                auto* d = sum.getWritePointer (row);
                std::memmove (d, d + finished, sizeof (float) * (size_t) (chunk - finished));
                juce::FloatVectorOperations::clear (d + (chunk - finished), finished);
            }
        }

        ++run.chunksRun;

        if (run.progress)
            run.progress ((double) (k + 1) / (double) plan.chunks);

        if (run.sleepMs > 0)
            juce::Thread::sleep (run.sleepMs);
    }
}
}
