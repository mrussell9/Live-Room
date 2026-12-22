#include "Media.h"

#include <mlx/mlx.h>

#include <optional>
#include <unordered_map>
#include <unordered_set>

/*  The chain's networks on MLX (Apple's array library; the Mac's graphics card), full 32-bit floats.

    A port to C++ of the trial's stem-trial/scripts/mlx_models.py and mlx_engine.py, operation for operation:

      Roformer   BS-RoFormer (the karaoke model, SW) and Mel-Band RoFormer (Kim): one network, two band layouts
                 (side by side, or overlapping and averaged)
      Mdx23c     MDX23C / TFC-TDF v3 (DrumSep)

    Each takes a chunk's spectrum ([2 channels][1025 bins][frames], real and imaginary) and returns each asked part's
    spectrum; the STFT before and the inverse after are host code (Stage.cpp). The weights are the trial's
    .safetensors files (tools/stem-models/make_pack.py puts them in a pack): Linear weights [in, out], 3x3
    convolutions [out, kH, kW, in], and one line of facts (band layout, heads, parts, hop). Every tensor of a file
    must be asked for exactly once, or loading fails: a file this code does not understand is refused, not guessed at.

    Memory: MLX builds a graph and runs it on eval. Every transformer layer is evaluated on its own, and the time
    attention (the large one: bands x heads x frames x frames numbers) a few bands at a time ("bandBatch", 16), so
    the largest thing alive is one small batch's attention. The cache of freed memory is kept small and emptied
    after every chunk.

    PRECISION. On this Mac MLX runs every matrix product on the graphics card in a shortened format unless told
    otherwise ("TF32": about 10 bits of each number; the trial measured vocals wrong at -36 dB instead of -113 dB).
    The switch is MLX_ENABLE_TF32, read at the first product of a process. setUp() turns it off before MLX is first
    used and then MEASURES, by a product, which of the two this process is in; the shortened one is refused.
*/
namespace mx = mlx::core;

namespace media
{
namespace
{
mx::array scalar (double v)   { return mx::array ((float) v); }

void setUp()
{
    static bool done = false;

    if (done)
        return;

    done = true;
    setenv ("MLX_ENABLE_TF32", "0", 1);
    mx::config::update ("MLX_ENABLE_TF32", 0);
    mx::config::clear_cached_configs();

    // 1.2345678 times one, as a 3 x 3 product: shortened, it comes back 1.234375.
    const float eye[9] = { 1.2345678f, 0, 0, 0, 1.2345678f, 0, 0, 0, 1.2345678f };
    auto product = mx::matmul (mx::array (eye, mx::Shape { 3, 3 }, mx::float32), mx::identity (3, mx::float32));
    mx::eval (product);

    if (std::abs (product.data<float>()[0] - 1.2345678f) > 1.0e-5f)
        fail ("internal", "MLX is in shortened (TF32) matrix products and would not leave them: refused");
}

std::vector<float> toCpu (const mx::array& a)
{
    auto c = mx::contiguous (a);
    mx::eval (c);
    return std::vector<float> (c.data<float>(), c.data<float>() + c.size());
}

mx::array gelu (const mx::array& x)
{
    return x * (scalar (1.0) + mx::erf (x / scalar (std::sqrt (2.0)))) / scalar (2.0);
}

/** F.normalize (x, dim = -1) * sqrt (dim) * gamma, with normalize's floor of 1e-12; g = sqrt (dim) * gamma. */
mx::array rms (const mx::array& x, const mx::array& g)
{
    auto n = mx::sqrt (mx::sum (x * x, -1, true));
    return x / mx::maximum (n, scalar (1.0e-12)) * g;
}

//==============================================================================
/** The file's tensors; every one must be asked for exactly once. */
struct Weights
{
    bool has (const String& key) const { return all.find (key.toStdString()) != all.end(); }

    mx::array take (const String& key)
    {
        const auto k = key.toStdString();
        const auto found = all.find (k);

        if (found == all.end())
            fail ("modelDamaged", "the weights have no tensor " + key);

        if (! taken.insert (k).second)
            fail ("modelDamaged", "the tensor " + key + " was asked for twice");

        return found->second;
    }

    mx::array take (const String& key, const mx::Shape& shape)
    {
        auto w = take (key);

        if (w.shape() != shape)
            fail ("modelDamaged", key + " has another shape than this network expects");

        return w;
    }

    void done() const
    {
        if (taken.size() != all.size())
            fail ("modelDamaged", String ((int) (all.size() - taken.size())) + " tensors of the weights are not used by this network");
    }

    std::unordered_map<std::string, mx::array> all;
    std::unordered_set<std::string> taken;
};

/** A network between its STFT and its inverse. Spectra are [channel][bin][frame], row after row. */
struct Net
{
    virtual ~Net() = default;
    virtual void run (const float* re, const float* im, int frames, const std::vector<int>& keep,
                      std::vector<std::vector<float>>& outRe, std::vector<std::vector<float>>& outIm) = 0;

    int multiple = 1;   // (the number of frames must divide by this)
    int binsIn = 0;     // (the bins of the spectrum it takes)
};

//==============================================================================
struct Roformer final : Net
{
    struct Band   { mx::array g, lin, bias; };
    struct Block  { mx::array norm, qkv, gatesW, gatesB, out, ffNorm, w1, b1, w2, b2; };
    struct Transformer { std::vector<Block> blocks; std::optional<mx::array> outNorm; };
    using Mlp = std::vector<std::pair<mx::array, mx::array>>;

    Roformer (Weights& w, const var& facts, int bandBatchToUse) : bandBatch (bandBatchToUse)
    {
        heads = (int) facts["heads"];
        channels = (int) facts["channels"];
        bins = (int) facts["n_freq"];
        zeroDc = (bool) facts["zero_dc"];

        if (auto* list = facts["ranges"].getArray())
            for (auto& r : *list)
                ranges.push_back ({ (int) r[0], (int) r[1] });

        if (heads <= 0 || channels != 2 || bins <= 0 || ranges.empty())
            fail ("modelDamaged", "the weights' facts do not describe a network this helper runs");

        const auto width = bins * channels;

        // band split: RMSNorm over the band's numbers, then Linear to the model's width
        for (int i = 0; i < (int) ranges.size(); ++i)
        {
            const auto k = "band_split.to_features." + String (i);
            const auto size = 2 * (ranges[(size_t) i].second - ranges[(size_t) i].first);
            auto g = w.take (k + ".0.gamma", { size });
            auto lin = w.take (k + ".1.weight");

            if (lin.ndim() != 2 || lin.shape (0) != size)
                fail ("modelDamaged", k + " does not fit its band");

            split.push_back ({ g * scalar (std::sqrt ((double) size)), lin, w.take (k + ".1.bias") });
        }

        dim = split[0].lin.shape (1);
        const auto root = scalar (std::sqrt ((double) dim));

        // layers: pairs of (time transformer, frequency transformer)
        for (int i = 0; w.has ("layers." + String (i) + ".0.layers.0.0.to_qkv.weight"); ++i)
        {
            std::vector<Transformer> pair;

            for (int j = 0; j < 2; ++j)
            {
                Transformer tr;
                const auto base = "layers." + String (i) + "." + String (j);

                for (int k = 0; w.has (base + ".layers." + String (k) + ".0.to_qkv.weight"); ++k)
                {
                    const auto p = base + ".layers." + String (k);
                    auto qkv = w.take (p + ".0.to_qkv.weight");
                    const auto inner = qkv.shape (1) / 3;
                    tr.blocks.push_back ({ w.take (p + ".0.norm.gamma", { dim }) * root,
                                           qkv,
                                           w.take (p + ".0.to_gates.weight", { dim, heads }),
                                           w.take (p + ".0.to_gates.bias", { heads }),
                                           w.take (p + ".0.to_out.0.weight", { inner, dim }),
                                           w.take (p + ".1.net.0.gamma", { dim }) * root,
                                           w.take (p + ".1.net.1.weight"), w.take (p + ".1.net.1.bias"),
                                           w.take (p + ".1.net.4.weight"), w.take (p + ".1.net.4.bias") });
                }

                if (w.has (base + ".norm.gamma"))
                    tr.outNorm = w.take (base + ".norm.gamma", { dim }) * root;

                pair.push_back (std::move (tr));
            }

            layers.push_back (std::move (pair));
        }

        if (layers.empty() || layers[0][0].blocks.empty())
            fail ("modelDamaged", "no transformer layers in the weights");

        dimHead = layers[0][0].blocks[0].qkv.shape (1) / (3 * heads);

        if (w.has ("final_norm.gamma"))
            finalNorm = w.take ("final_norm.gamma", { dim }) * root;

        freqsTime = toCpu (w.take ("rotary.time.freqs"));
        freqsFreq = toCpu (w.take ("rotary.freq.freqs"));

        if ((int) freqsTime.size() != dimHead / 2 || (int) freqsFreq.size() != dimHead / 2)
            fail ("modelDamaged", "the rotary tables do not fit the attention's width");

        // mask estimators: for each part, for each band an MLP (Linear, Tanh, ..., Linear) and a GLU
        for (int e = 0; w.has ("mask_estimators." + String (e) + ".to_freqs.0.0.0.weight"); ++e)
        {
            std::vector<Mlp> bands;

            for (int i = 0; i < (int) ranges.size(); ++i)
            {
                Mlp mlp;
                const auto base = "mask_estimators." + String (e) + ".to_freqs." + String (i) + ".0.";

                for (int j = 0; w.has (base + String (j) + ".weight"); j += 2)
                {
                    auto weight = w.take (base + String (j) + ".weight");   // (named first: the order two calls in one list are made in is not fixed)
                    mlp.push_back ({ weight, w.take (base + String (j) + ".bias") });
                }

                if (mlp.empty() || mlp.back().first.shape (1) != 4 * (ranges[(size_t) i].second - ranges[(size_t) i].first))
                    fail ("modelDamaged", "a mask's width does not fit its band");

                bands.push_back (std::move (mlp));
            }

            estimators.push_back (std::move (bands));
        }

        if ((int) estimators.size() != facts["stems"].size())
            fail ("modelDamaged", "the parts in the weights' facts and in the weights differ");

        w.done();
        binsIn = bins;

        // where each band's numbers go on the ((frequency, channel), (re, im)) axis, and how many bands cover each
        std::vector<int> cover ((size_t) width, 0);
        plain = ranges.front().first == 0 && ranges.back().second == width;

        for (size_t i = 0; i < ranges.size(); ++i)
        {
            if (ranges[i].first < 0 || ranges[i].second > width || ranges[i].second <= ranges[i].first)
                fail ("modelDamaged", "a band lies outside the spectrum");

            for (int j = ranges[i].first; j < ranges[i].second; ++j)
                ++cover[(size_t) j];

            if (i + 1 < ranges.size() && ranges[i].second != ranges[i + 1].first)
                plain = false;
        }

        for (auto c : cover)
            if (c < 1)
                fail ("modelDamaged", "a frequency is in no band");

        if (! plain)
        {
            for (auto& r : ranges)
                for (int j = 2 * r.first; j < 2 * r.second; ++j)
                    scatter.push_back (j);

            for (auto c : cover)
            {
                shared.push_back (1.0f / (float) c);
                shared.push_back (1.0f / (float) c);
            }
        }
    }

    //==============================================================================
    /** The cos and signed sin tables [n, dimHead] of rotary_embedding_torch's rotate_queries_or_keys:
        t * cos + rotate_half (t) * sin, where rotate_half maps each pair (a, b) to (-b, a); the minus sign is
        folded into the sine table, so the rotation is a swap of each pair. */
    std::pair<mx::array, mx::array>& tables (bool time, int n)
    {
        auto& kept = time ? tablesTime : tablesFreq;
        const auto found = kept.find (n);

        if (found != kept.end())
            return found->second;

        auto& freqs = time ? freqsTime : freqsFreq;
        std::vector<float> c ((size_t) n * (size_t) dimHead), s ((size_t) n * (size_t) dimHead);

        for (int p = 0; p < n; ++p)
        {
            for (int j = 0; j < dimHead; ++j)
            {
                const auto angle = (float) p * freqs[(size_t) (j / 2)];
                c[(size_t) p * (size_t) dimHead + (size_t) j] = std::cos (angle);
                s[(size_t) p * (size_t) dimHead + (size_t) j] = std::sin (angle) * (j % 2 == 0 ? -1.0f : 1.0f);
            }
        }

        return kept.emplace (n, std::make_pair (mx::array (c.data(), mx::Shape { n, dimHead }, mx::float32),
                                                mx::array (s.data(), mx::Shape { n, dimHead }, mx::float32))).first->second;
    }

    static mx::array rotate (const mx::array& t, const mx::array& cos, const mx::array& sinSigned)
    {
        const auto b = t.shape (0), h = t.shape (1), n = t.shape (2), d = t.shape (3);
        auto pairs = mx::reshape (t, { b, h, n, d / 2, 2 });
        auto swapped = mx::reshape (mx::stack ({ mx::take (pairs, 1, 4), mx::take (pairs, 0, 4) }, -1), { b, h, n, d });
        return t * cos + swapped * sinSigned;
    }

    mx::array attention (const Block& p, const mx::array& input, const mx::array& cos, const mx::array& sin) const
    {
        auto x = rms (input, p.norm);
        const auto b = x.shape (0), n = x.shape (1);
        const auto h = heads, d = dimHead;
        auto qkv = mx::transpose (mx::reshape (mx::matmul (x, p.qkv), { b, n, 3, h, d }), { 2, 0, 3, 1, 4 });   // qkv b h n d
        auto q = rotate (mx::take (qkv, 0, 0), cos, sin);
        auto k = rotate (mx::take (qkv, 1, 0), cos, sin);
        auto out = mx::fast::scaled_dot_product_attention (q, k, mx::take (qkv, 2, 0), 1.0f / std::sqrt ((float) d));   // b h n d
        auto gates = mx::sigmoid (mx::matmul (x, p.gatesW) + p.gatesB);                                                 // b n h
        out = out * mx::expand_dims (mx::transpose (gates, { 0, 2, 1 }), -1);
        return mx::matmul (mx::reshape (mx::transpose (out, { 0, 2, 1, 3 }), { b, n, h * d }), p.out);
    }

    mx::array transformer (const Transformer& tr, mx::array x, const mx::array& cos, const mx::array& sin) const
    {
        for (auto& p : tr.blocks)
        {
            x = attention (p, x, cos, sin) + x;
            auto y = rms (x, p.ffNorm);
            y = mx::matmul (gelu (mx::matmul (y, p.w1) + p.b1), p.w2) + p.b2;
            x = y + x;
        }

        return tr.outNorm.has_value() ? rms (x, *tr.outNorm) : x;
    }

    /** One transformer over a batch, `size` rows at a time, each evaluated before the next. */
    mx::array batched (const Transformer& tr, const mx::array& x, const mx::array& cos, const mx::array& sin, int size) const
    {
        const auto rows = x.shape (0);

        if (size <= 0 || rows <= size)
        {
            auto y = transformer (tr, x, cos, sin);
            mx::eval (y);
            return y;
        }

        std::vector<mx::array> outs;

        for (int s = 0; s < rows; s += size)
        {
            auto stop = x.shape();
            auto start = stop;

            for (auto& v : start)
                v = 0;

            start[0] = s;
            stop[0] = juce::jmin (rows, s + size);
            auto y = transformer (tr, mx::slice (x, start, stop), cos, sin);
            mx::eval (y);
            outs.push_back (y);
        }

        auto y = mx::concatenate (outs, 0);
        mx::eval (y);
        return y;
    }

    mx::array mask (const std::vector<Mlp>& bands, const mx::array& x) const
    {
        std::vector<mx::array> outs;

        for (int i = 0; i < (int) bands.size(); ++i)
        {
            auto y = mx::take (x, i, 2);   // 1 t d

            for (size_t j = 0; j < bands[(size_t) i].size(); ++j)
            {
                y = mx::matmul (y, bands[(size_t) i][j].first) + bands[(size_t) i][j].second;

                if (j + 1 < bands[(size_t) i].size())
                    y = mx::tanh (y);
            }

            auto halves = mx::split (y, 2, -1);
            outs.push_back (halves[0] * mx::sigmoid (halves[1]));   // GLU
        }

        return mx::concatenate (outs, -1);   // 1 t (all bands' numbers)
    }

    void run (const float* re, const float* im, int t, const std::vector<int>& keep,
              std::vector<std::vector<float>>& outRe, std::vector<std::vector<float>>& outIm) override
    {
        const auto s = channels, f = bins;
        const auto width = f * s * 2;
        auto z = mx::stack ({ mx::array (re, mx::Shape { 1, s, f, t }, mx::float32),
                              mx::array (im, mx::Shape { 1, s, f, t }, mx::float32) }, -1);              // 1 s f t c
        auto zt = mx::reshape (mx::transpose (z, { 0, 3, 2, 1, 4 }), { 1, t, width });                    // 1 t ((f s) c)
        std::vector<mx::array> split_;

        for (size_t i = 0; i < ranges.size(); ++i)
            split_.push_back (mx::matmul (rms (mx::slice (zt, { 0, 0, 2 * ranges[i].first }, { 1, t, 2 * ranges[i].second }), split[i].g),
                                          split[i].lin) + split[i].bias);

        auto x = mx::stack (split_, 2);                                                                   // 1 t bands d
        mx::eval ({ x });
        const auto nb = (int) ranges.size(), d = dim;
        auto& rotTime = tables (true, t);
        auto& rotFreq = tables (false, nb);

        for (auto& pair : layers)
        {
            x = mx::reshape (mx::transpose (x, { 0, 2, 1, 3 }), { nb, t, d });
            x = batched (pair[0], x, rotTime.first, rotTime.second, bandBatch);
            x = mx::reshape (mx::transpose (mx::reshape (x, { 1, nb, t, d }), { 0, 2, 1, 3 }), { t, nb, d });
            x = batched (pair[1], x, rotFreq.first, rotFreq.second, 0);
            x = mx::reshape (x, { 1, t, nb, d });
        }

        if (finalNorm.has_value())
            x = rms (x, *finalNorm);

        mx::eval ({ x });
        outRe.assign (keep.size(), std::vector<float> ((size_t) s * (size_t) f * (size_t) t));
        outIm.assign (keep.size(), std::vector<float> ((size_t) s * (size_t) f * (size_t) t));
        std::vector<float> full ((size_t) width);

        for (size_t e = 0; e < keep.size(); ++e)
        {
            // The mask, on the processor's side: one row of ((f s) c) numbers a frame. The mel model's bands
            // overlap: their numbers are added where they fall and divided by how many fell there.
            const auto m = toCpu (mask (estimators[(size_t) keep[e]], x));
            const auto row = m.size() / (size_t) t;
            auto* oRe = outRe[e].data();
            auto* oIm = outIm[e].data();

            for (int ti = 0; ti < t; ++ti)
            {
                auto* from = m.data() + (size_t) ti * row;
                const float* at = from;

                if (! plain)
                {
                    std::fill (full.begin(), full.end(), 0.0f);

                    for (size_t q = 0; q < scatter.size(); ++q)
                        full[(size_t) scatter[q]] += from[q];

                    for (size_t q = 0; q < full.size(); ++q)
                        full[q] *= shared[q];

                    at = full.data();
                }

                for (int fi = zeroDc ? 1 : 0; fi < f; ++fi)
                {
                    for (int si = 0; si < s; ++si)
                    {
                        const auto j = (size_t) (fi * s + si);
                        const auto cell = ((size_t) si * (size_t) f + (size_t) fi) * (size_t) t + (size_t) ti;
                        const auto xr = re[cell], xi = im[cell], mr = at[2 * j], mi = at[2 * j + 1];
                        oRe[cell] = xr * mr - xi * mi;
                        oIm[cell] = xr * mi + xi * mr;
                    }
                }
            }
        }
    }

    int heads = 0, channels = 0, bins = 0, dim = 0, dimHead = 0, bandBatch = 0;
    bool zeroDc = true, plain = true;
    std::vector<std::pair<int, int>> ranges;
    std::vector<Band> split;
    std::vector<std::vector<Transformer>> layers;
    std::optional<mx::array> finalNorm;
    std::vector<float> freqsTime, freqsFreq, shared;
    std::vector<int> scatter;
    std::vector<std::vector<Mlp>> estimators;
    std::map<int, std::pair<mx::array, mx::array>> tablesTime, tablesFreq;
};

//==============================================================================
/** Inside, tensors are [b, time, frequency, channels] (the authors' [b, channels, time, frequency] after their
    transpose), which is the layout MLX's convolutions want. */
struct Mdx23c final : Net
{
    struct Norm  { mx::array weight, bias; };
    struct Block { mx::array shortcut; Norm n1; mx::array c1; Norm nd1; mx::array d1; Norm nd2; mx::array d2; Norm n2; mx::array c2; };
    struct Down  { std::vector<Block> blocks; Norm norm; mx::array conv; };
    struct Up    { Norm norm; mx::array conv; std::vector<Block> blocks; };

    static Norm norm (Weights& w, const String& p)
    {
        auto weight = w.take (p + ".weight");
        return { weight, w.take (p + ".bias") };
    }

    static std::vector<Block> tfcTdfOf (Weights& w, const String& prefix)
    {
        std::vector<Block> blocks;

        for (int j = 0; w.has (prefix + ".blocks." + String (j) + ".shortcut.weight"); ++j)
        {
            const auto p = prefix + ".blocks." + String (j);
            auto shortcut = w.take (p + ".shortcut.weight");
            auto n1 = norm (w, p + ".tfc1.0");
            auto c1 = w.take (p + ".tfc1.2.weight");
            auto nd1 = norm (w, p + ".tdf.0");
            auto d1 = w.take (p + ".tdf.2.weight");
            auto nd2 = norm (w, p + ".tdf.3");
            auto d2 = w.take (p + ".tdf.5.weight");
            auto n2 = norm (w, p + ".tfc2.0");
            blocks.push_back ({ shortcut, n1, c1, nd1, d1, nd2, d2, n2, w.take (p + ".tfc2.2.weight") });
        }

        if (blocks.empty())
            fail ("modelDamaged", "no blocks under " + prefix);

        return blocks;
    }

    Mdx23c (Weights& w, const var& facts)
        : dimF ((int) facts["dim_f"]), subbands ((int) facts["num_subbands"]), channels ((int) facts["channels"]),
          parts (facts["stems"].size()), first (w.take ("first_conv.weight"))
    {
        for (int i = 0; w.has ("encoder_blocks." + String (i) + ".downscale.conv.2.weight"); ++i)
        {
            const auto p = "encoder_blocks." + String (i);
            auto blocks = tfcTdfOf (w, p + ".tfc_tdf");
            auto n = norm (w, p + ".downscale.conv.0");
            encoder.push_back ({ blocks, n, w.take (p + ".downscale.conv.2.weight") });
        }

        bottleneck = tfcTdfOf (w, "bottleneck_block");

        for (int i = 0; w.has ("decoder_blocks." + String (i) + ".upscale.conv.2.weight"); ++i)
        {
            const auto p = "decoder_blocks." + String (i);
            auto n = norm (w, p + ".upscale.conv.0");
            auto up = w.take (p + ".upscale.conv.2.weight");   // [in, out, 2, 2]
            decoder.push_back ({ n, up, tfcTdfOf (w, p + ".tfc_tdf") });
        }

        final0.emplace (w.take ("final_conv.0.weight"));
        final2.emplace (w.take ("final_conv.2.weight"));
        w.done();

        if (encoder.empty() || encoder.size() != decoder.size() || channels != 2 || dimF <= 0 || subbands <= 0 || dimF % subbands != 0)
            fail ("modelDamaged", "the weights' facts do not describe a network this helper runs");

        multiple = 1 << (int) encoder.size();
        binsIn = dimF + 1;
    }

    /** InstanceNorm2d (affine) on [b, H, W, C]: each channel of each item over its own H x W. */
    static mx::array inorm (const mx::array& x, const Norm& n)
    {
        auto m = mx::mean (x, std::vector<int> { 1, 2 }, true);
        auto v = mx::var (x, std::vector<int> { 1, 2 }, true);
        return (x - m) * mx::rsqrt (v + scalar (1.0e-5)) * n.weight + n.bias;
    }

    static mx::array along (const mx::array& y, const mx::array& weight)   // (a Linear along frequency)
    {
        return mx::transpose (mx::matmul (mx::transpose (y, { 0, 1, 3, 2 }), weight), { 0, 1, 3, 2 });
    }

    static mx::array tfcTdf (const std::vector<Block>& blocks, mx::array x)
    {
        for (auto& p : blocks)
        {
            auto s = mx::matmul (x, p.shortcut);   // (a 1x1 convolution)
            x = mx::conv2d (gelu (inorm (x, p.n1)), p.c1, { 1, 1 }, { 1, 1 });
            auto y = along (gelu (inorm (x, p.nd1)), p.d1);
            y = along (gelu (inorm (y, p.nd2)), p.d2);
            x = x + y;
            x = mx::conv2d (gelu (inorm (x, p.n2)), p.c2, { 1, 1 }, { 1, 1 });
            x = x + s;
            mx::eval ({ x });
        }

        return x;
    }

    /** ConvTranspose2d with kernel = stride = 2: every input cell becomes its own 2 x 2 block. */
    static mx::array upscale (const mx::array& x, const mx::array& weight)
    {
        const auto b = x.shape (0), hh = x.shape (1), ww = x.shape (2);
        const auto cin = weight.shape (0), cout = weight.shape (1), kh = weight.shape (2), kw = weight.shape (3);
        auto y = mx::matmul (x, mx::reshape (weight, { cin, cout * kh * kw }));
        y = mx::transpose (mx::reshape (y, { b, hh, ww, cout, kh, kw }), { 0, 1, 4, 2, 5, 3 });
        return mx::reshape (y, { b, hh * kh, ww * kw, cout });
    }

    void run (const float* re, const float* im, int t, const std::vector<int>& keep,
              std::vector<std::vector<float>>& outRe, std::vector<std::vector<float>>& outIm) override
    {
        const auto c = channels, k = subbands, df = dimF, f = (int) (dimF + 1);
        auto x = mx::reshape (mx::stack ({ mx::array (re, mx::Shape { 1, c, f, t }, mx::float32),
                                           mx::array (im, mx::Shape { 1, c, f, t }, mx::float32) }, 2), { 1, c * 2, f, t });
        x = mx::reshape (mx::slice (x, { 0, 0, 0, 0 }, { 1, c * 2, df, t }), { 1, c * 2 * k, df / k, t });   // sub-bands as channels
        x = mx::transpose (x, { 0, 3, 2, 1 });                                                               // 1 t f C
        auto mix = x;
        x = mx::matmul (x, first);
        auto firstOut = x;
        std::vector<mx::array> skips;

        for (auto& e : encoder)
        {
            x = tfcTdf (e.blocks, x);
            skips.push_back (x);
            x = mx::conv2d (gelu (inorm (x, e.norm)), e.conv, { 2, 2 }, { 0, 0 });
        }

        x = tfcTdf (bottleneck, x);

        for (auto& d : decoder)
        {
            x = upscale (gelu (inorm (x, d.norm)), d.conv);
            x = mx::concatenate ({ x, skips.back() }, -1);
            skips.pop_back();
            x = tfcTdf (d.blocks, x);
        }

        x = x * firstOut;
        x = mx::matmul (gelu (mx::matmul (mx::concatenate ({ mix, x }, -1), *final0)), *final2);
        x = mx::reshape (mx::transpose (x, { 0, 3, 2, 1 }), { parts, c, 2, df, t });   // part, channel, (re, im)
        const auto y = toCpu (x);
        const auto plane = (size_t) df * (size_t) t;
        outRe.assign (keep.size(), std::vector<float> ((size_t) c * (size_t) f * (size_t) t, 0.0f));   // (the top bin stays zero)
        outIm.assign (keep.size(), std::vector<float> ((size_t) c * (size_t) f * (size_t) t, 0.0f));

        for (size_t e = 0; e < keep.size(); ++e)
        {
            for (int ci = 0; ci < c; ++ci)
            {
                auto* from = y.data() + (((size_t) keep[e] * (size_t) c + (size_t) ci) * 2) * plane;
                std::copy (from, from + plane, outRe[e].data() + (size_t) ci * (size_t) f * (size_t) t);
                std::copy (from + plane, from + 2 * plane, outIm[e].data() + (size_t) ci * (size_t) f * (size_t) t);
            }
        }
    }

    int dimF, subbands, channels, parts;
    mx::array first;
    std::vector<Down> encoder;
    std::vector<Block> bottleneck;
    std::vector<Up> decoder;
    std::optional<mx::array> final0, final2;
};

//==============================================================================
struct MlxEngine final : Engine
{
    MlxEngine (const File& file, const var& settings, int64 ceilingBytes) : ceiling (ceilingBytes)
    {
        setUp();
        const auto began = juce::Time::getMillisecondCounterHiRes();
        mx::set_cache_limit ((size_t) (int) settings.getProperty ("cacheMB", 256) << 20);
        mx::reset_peak_memory();

        auto loaded = mx::load_safetensors (file.getFullPathName().toStdString());
        const auto facts = juce::JSON::parse (String (loaded.second["facts"]));

        if (! facts.isObject())
            fail ("modelDamaged", file.getFileName() + " holds no line of facts");

        Weights weights;
        weights.all = std::move (loaded.first);
        const auto kind = facts["kind"].toString();

        if (kind == "roformer")     net = std::make_unique<Roformer> (weights, facts, (int) settings.getProperty ("bandBatch", 16));
        else if (kind == "mdx23c")  net = std::make_unique<Mdx23c> (weights, facts);
        else                        fail ("modelDamaged", file.getFileName() + " is a kind of network this helper does not run: " + kind);

        {
            std::vector<mx::array> all;

            for (auto& t : weights.all)
                all.push_back (t.second);

            mx::eval (all);   // (the weights read and in memory now, not at the first chunk)
        }

        chunk = (int) settings.getProperty ("chunk", 0);

        if (chunk <= 0)
            chunk = (int) facts["chunk"];

        const auto fftSize = (int) facts["n_fft"], hop = (int) facts["hop"];
        zeroDc = (bool) facts["zero_dc"];

        for (auto& s : *facts["stems"].getArray())
            parts.add (s.toString());

        if (fftSize / 2 + 1 != net->binsIn)
            fail ("modelDamaged", file.getFileName() + ": its FFT size and its network do not fit each other");

        if (fftSize < 16 || hop <= 0 || chunk <= fftSize || (1 + chunk / hop) % net->multiple != 0)
            fail ("modelDamaged", "a chunk of " + String (chunk) + " samples does not fit " + file.getFileName()
                                    + " (its frames must divide by " + String (net->multiple) + ")");

        stft = std::make_unique<Stft> (fftSize, hop);
        frames = stft->framesFor (chunk);
        re.resize ((size_t) 2 * (size_t) stft->bins() * (size_t) frames);
        im.resize (re.size());
        loadSeconds = (juce::Time::getMillisecondCounterHiRes() - began) / 1000.0;
    }

    ~MlxEngine() override
    {
        net.reset();
        mx::clear_cache();
    }

    void process (const float* const* in, const std::vector<int>& keep, float* const* const* out) override
    {
        const auto plane = (size_t) stft->bins() * (size_t) frames;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();

        for (int c = 0; c < 2; ++c)
            stft->forward (in[c], chunk, re.data() + (size_t) c * plane, im.data() + (size_t) c * plane);

        const auto t1 = juce::Time::getMillisecondCounterHiRes();

        try
        {
            net->run (re.data(), im.data(), frames, keep, outRe, outIm);
            mx::clear_cache();
        }
        catch (const Fail&)
        {
            throw;
        }
        catch (const std::exception& e)
        {
            const String what (e.what());
            fail (what.containsIgnoreCase ("alloc") || what.containsIgnoreCase ("memory") ? "outOfMemory" : "internal", "MLX: " + what);
        }

        const auto t2 = juce::Time::getMillisecondCounterHiRes();

        for (size_t k = 0; k < keep.size(); ++k)
        {
            for (int c = 0; c < 2; ++c)
            {
                auto* r = outRe[k].data() + (size_t) c * plane;
                auto* i = outIm[k].data() + (size_t) c * plane;

                if (zeroDc)
                {
                    std::fill (r, r + frames, 0.0f);
                    std::fill (i, i + frames, 0.0f);
                }

                stft->inverse (r, i, frames, out[k][c], chunk);
            }
        }

        // (where the time went, for the stage's facts: a chunk that takes longer late in a song than early is the
        // machine growing warm, not the song)
        const auto t3 = juce::Time::getMillisecondCounterHiRes();
        stftSeconds += (t1 - t0) / 1000.0;
        inverseSeconds += (t3 - t2) / 1000.0;
        netSeconds.push_back ((t2 - t1) / 1000.0);

        // The ceiling (plan section 5, point 3): a helper that has grown past it stops with a sentence, before the
        // system has to push the band's own programs out of memory.
        const auto peak = platform::peakFootprintBytes();

        if (ceiling > 0 && peak > ceiling)
            fail ("outOfMemory", "the helper reached " + String (peak >> 20) + " MB; its ceiling is " + String (ceiling >> 20) + " MB");
    }

    var facts() const override
    {
        auto sorted = netSeconds;
        std::sort (sorted.begin(), sorted.end());
        double sum = 0.0;

        for (auto v : netSeconds)
            sum += v;

        return object ({ { "engine", "mlx" }, { "mlx", mlxVersion() }, { "tf32", false }, { "loadSeconds", loadSeconds },
                         { "mlxPeakMB", (double) mx::get_peak_memory() / 1048576.0 },
                         { "stftSeconds", stftSeconds }, { "networkSeconds", sum }, { "inverseSeconds", inverseSeconds },
                         { "chunkFirst", netSeconds.empty() ? 0.0 : netSeconds.front() },
                         { "chunkMedian", sorted.empty() ? 0.0 : sorted[sorted.size() / 2] },
                         { "chunkLast", netSeconds.empty() ? 0.0 : netSeconds.back() },
                         { "chunkSlowest", sorted.empty() ? 0.0 : sorted.back() } });
    }

    std::unique_ptr<Net> net;
    std::unique_ptr<Stft> stft;
    std::vector<float> re, im;
    std::vector<std::vector<float>> outRe, outIm;
    int frames = 0;
    bool zeroDc = false;
    int64 ceiling;
    double loadSeconds = 0.0, stftSeconds = 0.0, inverseSeconds = 0.0;
    std::vector<double> netSeconds;
};
}

String mlxVersion()
{
    return mx::version();
}

std::unique_ptr<Engine> makeMlx (const File& weights, const var& settings, int64 memoryCeilingBytes)
{
    try
    {
        return std::make_unique<MlxEngine> (weights, settings, memoryCeilingBytes);
    }
    catch (const Fail&)
    {
        throw;
    }
    catch (const std::exception& e)
    {
        const String what (e.what());
        fail (what.containsIgnoreCase ("alloc") || what.containsIgnoreCase ("memory") ? "outOfMemory" : "modelDamaged",
              weights.getFileName() + " could not be loaded: " + what);
    }
}
}
