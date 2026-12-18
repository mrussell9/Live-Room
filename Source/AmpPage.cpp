#include "AmpPage.h"
#include "Platform.h"
#include "MainComponent.h"   // (ui:: tokens)
#include "StageLook.h"      // (pt::bg3: the page's ground)

/*  Neural Amp Modeler's page: Design/07-built-in-amp.md A2 to A9, with the owner's two changes of 2026-12-12 to A3
    (the strip's knobs in the common plugin manner; the whole page one warm surface in the plates' colour).
    Message thread only. */
namespace amp
{
namespace
{
//==============================================================================
// The page's own colours: warm, from the plates' ground, so that text and lines sit on it (checked against the
// tokens: warm text 1 on the darkest ground is above 10:1, text 3 above 4.5:1).
const Colour warm1 { 0xfff2e8d8 }, warm2 { 0xffcdbfa9 }, warm3 { 0xffa39580 };
const Colour fallbackGround { 0xff2a221b };
const Colour chooserFill { 0xff1d1711 };   // (the chooser's buttons: a solid dark warm, at about 70 %)
constexpr int stripHeight = 110, rowHeight = 60, chooserHeight = 32, cardWidth = 560, listWidth = 320, panelWidth = 520;

const char* const zipSentence = "This is a .zip. Double-click it to open it, then drop the .nam and .wav files from inside.";
const char* const onlySentence = "Only .nam and .wav files can be added here.";
const String dot = String::fromUTF8 (" \xc2\xb7 ");

/*  The Input level meter's good zone, in dB of full scale, for loud playing's peaks. Provisional: plugin-host owes
    the figures (07 A13); these are the usual advice for an amp sound at its own level. */
constexpr float zoneLowDb = -18.0f, zoneHighDb = -6.0f, clipDb = -0.1f;   // (the meters turn red only at the top)

String plural (int n, const String& one, const String& many)   { return String (n) + " " + (n == 1 ? one : many); }

RangedAudioParameter* parameter (AudioProcessor& p, const String& id)
{
    for (auto* q : p.getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (q); r != nullptr && r->getParameterID() == id)
            return r;

    return nullptr;
}

float valueOf (const RangedAudioParameter& r)        { return r.convertFrom0to1 (r.getValue()); }
float defaultOf (const RangedAudioParameter& r)      { return r.convertFrom0to1 (r.getDefaultValue()); }
bool isOn (AudioProcessor& p, const String& id)      { auto* r = parameter (p, id); return r != nullptr && r->getValue() > 0.5f; }

void setValue (RangedAudioParameter& r, float v, bool gesture)
{
    if (gesture) r.beginChangeGesture();
    r.setValueNotifyingHost (r.convertTo0to1 (r.getNormalisableRange().snapToLegalValue (v)));
    if (gesture) r.endChangeGesture();
}

void changed (Processor& p)
{
    if (pageHost().changed != nullptr)
        pageHost().changed (p);
}

String whose (Processor& p)        { return pageHost().whose != nullptr ? pageHost().whose (p) : String ("This instrument"); }
String instrument (Processor& p)   { return pageHost().instrumentWord != nullptr ? pageHost().instrumentWord (p) : String ("guitar"); }
String inputOf (Processor& p)      { return pageHost().inputName != nullptr ? pageHost().inputName (p) : String ("this input"); }
bool recording()                   { return pageHost().recording != nullptr && pageHost().recording(); }
PageHost::Hearing hearing (Processor& p)   { return pageHost().hearing != nullptr ? pageHost().hearing (p) : PageHost::Hearing(); }

/** The Doubler's Spread read as a time and a word (07 A3b): "6 ms · tight"; whole milliseconds at rest, one decimal
    while it is being turned. Tight 5 to 8 ms, medium 9 to 14, loose 15 to 20, by the whole milliseconds shown. */
String spreadWords (float ms, bool turning)
{
    const auto whole = roundToInt (ms);
    const auto word = whole <= 8 ? "tight" : whole <= 14 ? "medium" : "loose";
    return (turning ? String (ms, 1) : String (whole)) + " ms" + String::fromUTF8 (" \xc2\xb7 ") + word;
}

String signedDb (float db, int places = 1)
{
    if (std::abs (db) < 0.05f) return String (0.0f, places) + " dB";
    return (db > 0 ? "+" : "") + String (db, places) + " dB";
}

//==============================================================================
/*  The pictures: page.json and the images beside it, read when first wanted. Plates are large (an amp plate 4480 x 3600
    pixels: twice its table's 2240 x 1800, its "pixels"), so only the last few are kept decoded. */
class Art
{
public:
    static Art& get()   { static Art art; return art; }

    bool ok() const     { return table.isObject(); }
    var plate (const String& key) const   { return table["plates"][Identifier (key)]; }
    var knobStyle (const String& style) const   { return table["knobs"][Identifier (style)]; }
    var small (const String& key) const   { return table["small"][Identifier (key)]; }
    var board() const                     { return table["board"]; }   // (the Pedals page's board: Design/07 A17, 5d 10)

    /** How many image pixels a plate pixel is in a plate's or knob strip's pictures: its "pixels" (2 for the amp and cab
        plates, 2.5 for the amp's knob strips, so they are sharp on a Retina screen), 1 where it has none. The table's
        positions and sizes are always in plate pixels. */
    static float pixels (const var& rec)
    {
        const auto p = (double) rec.getProperty ("pixels", 1.0);
        return p > 0.0 ? (float) p : 1.0f;
    }

    Image image (const String& file)
    {
        if (file.isEmpty() || ! ok())
            return {};

        for (int i = 0; i < kept.size(); ++i)
            if (kept.getReference (i).first == file)
            {
                auto hit = kept.getReference (i);
                kept.remove (i);
                kept.add (hit);
                return hit.second;
            }

        auto loaded = load (file);
        keep (file, loaded);
        return loaded;
    }

    /** A mic crop with its outer `feather` pixels faded to nothing (A16: the layers are opaque JPEG). */
    Image feathered (const String& file, int feather)
    {
        const auto key = file + "#f" + String (feather);

        for (auto& k : kept)
            if (k.first == key)
                return k.second;

        auto im = image (file).createCopy();

        if (im.isValid())
        {
            Image::BitmapData data (im, Image::BitmapData::readWrite);

            for (int y = 0; y < im.getHeight(); ++y)
                for (int x = 0; x < im.getWidth(); ++x)
                {
                    const auto d = jmin (x, y, im.getWidth() - 1 - x, im.getHeight() - 1 - y);

                    if (d < feather)
                    {
                        auto c = data.getPixelColour (x, y);
                        data.setPixelColour (x, y, c.withMultipliedAlpha ((float) d / (float) feather));
                    }
                }
        }

        keep (key, im);
        return im;
    }

    /** A plate or layer cut out of its picture (art/amp_page_cutout.py: the gear, black outside, and its grey alpha;
        the owner, 2026-12-17, one charcoal ground on every page), its outer `feather` pixels also faded to nothing. */
    Image cutout (const String& file, const String& alpha, int feather = 0)
    {
        const auto key = file + "#a" + String (feather);

        for (auto& k : kept)
            if (k.first == key)
                return k.second;

        // (the picture and its alpha are read for this and let go: only the cut-out is kept)
        const auto rgb = load (file), a = load (alpha);

        if (! rgb.isValid() || ! a.isValid() || rgb.getBounds() != a.getBounds())
            return feather > 0 ? feathered (file, feather) : rgb;

        Image im (Image::ARGB, rgb.getWidth(), rgb.getHeight(), true);
        {
            const Image::BitmapData from (rgb, Image::BitmapData::readOnly), cover (a, Image::BitmapData::readOnly);
            Image::BitmapData to (im, Image::BitmapData::writeOnly);

            for (int y = 0; y < im.getHeight(); ++y)
                for (int x = 0; x < im.getWidth(); ++x)
                {
                    auto alphaHere = cover.getPixelColour (x, y).getFloatRed();

                    if (feather > 0)
                        alphaHere *= jmin (1.0f, (float) jmin (x, y, im.getWidth() - 1 - x, im.getHeight() - 1 - y) / (float) feather);

                    if (alphaHere > 0.0f)
                        to.setPixelColour (x, y, from.getPixelColour (x, y).withAlpha (alphaHere));
                }
        }

        keep (key, im);
        return im;
    }

    File folder;

private:
    Art()
    {
        folder = pageArtFolder();

        if (folder != File())
            table = JSON::parse (folder.getChildFile ("page.json"));
    }

    Image load (const String& file) const
    {
        auto loaded = ImageFileFormat::loadFrom (folder.getChildFile (file));

        if (loaded.isValid() && loaded.getFormat() != Image::ARGB)
            loaded = loaded.convertedToFormat (Image::ARGB);

        return loaded;
    }

    /** Kept, newest last; the oldest go once all of them pass about three cut-out amp plates (the newest always stays). */
    void keep (const String& key, const Image& im)
    {
        kept.add ({ key, im });
        int64 bytes = 0;

        for (int i = kept.size(); --i >= 0;)
        {
            const auto& k = kept.getReference (i).second;
            bytes += (int64) k.getWidth() * k.getHeight() * 4;

            if (bytes > 200 * 1024 * 1024 && i < kept.size() - 1)
                kept.remove (i);
        }
    }

    var table;
    Array<std::pair<String, Image>> kept;
};

/** A plate's gear and its ground (the owner, 2026-12-12: one warm surface). The wall behind the gear is smooth and
    the gear is not: the wall is what can be reached from the plate's top and sides through smooth pixels. The ground is
    the wall just above the gear, in the middle; on the page the wall is replaced by it, flat, and the gear fades into it
    at its edges. Worked out once a plate, at a quarter of its size. On the Pedals page the board is the gear, all of it. */
struct Backdrop
{
    Rectangle<int> gear;    // (plate pixels: the box round everything that is not wall)
    Rectangle<int> view;    // (plate pixels the mask covers)
    int step = 4, w = 0, h = 0;
    std::vector<float> keep;   // (1 on the gear, 0 on the wall, soft between; empty: keep everything)
    Colour ground { 0xff2a221b };

    float keepAt (float px, float py) const   // (plate pixels)
    {
        if (keep.empty())
            return 1.0f;

        const auto fx = jlimit (0.0f, (float) (w - 1), (px - (float) view.getX()) / (float) step);
        const auto fy = jlimit (0.0f, (float) (h - 1), (py - (float) view.getY()) / (float) step);
        const auto x0 = (int) fx, y0 = (int) fy, x1 = jmin (w - 1, x0 + 1), y1 = jmin (h - 1, y0 + 1);
        const auto tx = fx - (float) x0, ty = fy - (float) y0;
        const auto at = [&] (int x, int y) { return keep[(size_t) (y * w + x)]; };
        return (at (x0, y0) * (1 - tx) + at (x1, y0) * tx) * (1 - ty) + (at (x0, y1) * (1 - tx) + at (x1, y1) * tx) * ty;
    }
};

Backdrop backdropOf (const Image& im, Rectangle<int> view, bool wholeView)
{
    Backdrop b;
    view = view.getIntersection (im.getBounds());
    b.view = view;
    b.gear = view;

    if (! im.isValid() || view.isEmpty())
        return b;

    const Image::BitmapData data (im, Image::BitmapData::readOnly);
    const auto median = [] (std::vector<Colour>& px, Colour otherwise)
    {
        if (px.empty())
            return otherwise;

        std::sort (px.begin(), px.end(), [] (Colour p, Colour q) { return p.getPerceivedBrightness() < q.getPerceivedBrightness(); });
        return px[px.size() / 2];
    };

    if (wholeView)
    {
        std::vector<Colour> px;

        for (int y = view.getY(); y < view.getY() + 60; y += 2)
            for (int x = view.getX(); x < view.getRight(); x += 3)
                px.push_back (data.getPixelColour (x, y));

        b.ground = median (px, b.ground);
        return b;
    }

    const auto step = b.step;
    const auto w = b.w = view.getWidth() / step, h = b.h = view.getHeight() / step;
    const auto cell = [&] (int x, int y) { return (size_t) (y * w + x); };
    std::vector<Colour> col ((size_t) (w * h));
    std::vector<float> lum ((size_t) (w * h));

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            // (each cell is the mean of its 4 x 4 pixels: the grain of the render averages out, edges do not)
            float r = 0, g = 0, bl = 0;
            for (int dy = 0; dy < step; dy += 2)
                for (int dx = 0; dx < step; dx += 2)
                {
                    const auto c = data.getPixelColour (view.getX() + x * step + dx, view.getY() + y * step + dy);
                    r += c.getFloatRed(); g += c.getFloatGreen(); bl += c.getFloatBlue();
                }

            const auto c = Colour::fromFloatRGBA (r / 4, g / 4, bl / 4, 1.0f);
            col[cell (x, y)] = c;
            lum[cell (x, y)] = (r + g + bl) / 12.0f * 255.0f;
        }

    // the wall: smooth cells reached from the top row and the sides' upper half, never across a step of more than 2.5
    std::vector<uint8_t> wall ((size_t) (w * h), 0);
    std::vector<int> todo;
    const auto seed = [&] (int x, int y) { if (! wall[cell (x, y)]) { wall[cell (x, y)] = 1; todo.push_back ((int) cell (x, y)); } };

    for (int x = 0; x < w; ++x)          seed (x, 0);
    for (int y = 0; y < h / 2; ++y)      { seed (0, y); seed (w - 1, y); }

    while (! todo.empty())
    {
        const auto i = todo.back(); todo.pop_back();
        const auto x = i % w, y = i / w;
        const auto go = [&] (int nx, int ny)
        {
            if (nx < 0 || ny < 0 || nx >= w || ny >= h || wall[cell (nx, ny)])
                return;

            if (std::abs (lum[cell (nx, ny)] - lum[(size_t) i]) <= 2.5f)
            {
                wall[cell (nx, ny)] = 1;
                todo.push_back ((int) cell (nx, ny));
            }
        };
        go (x + 1, y); go (x - 1, y); go (x, y + 1); go (x, y - 1);
    }

    // a seed on the gear itself (the handle at the plate's top) is not wall: only a wall region of real size counts
    // (it is all one region on these plates, so nothing more is needed)

    auto x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (! wall[cell (x, y)])
            {
                x0 = jmin (x0, x); y0 = jmin (y0, y); x1 = jmax (x1, x); y1 = jmax (y1, y);
            }

    if (x1 < 0)
        return b;

    b.gear = Rectangle<int> (view.getX() + x0 * step, view.getY() + y0 * step, (x1 - x0 + 1) * step, (y1 - y0 + 1) * step);

    // the ground: the wall 8 to 32 px above the gear's top in its middle half; with no wall there (the head's handle
    // reaches the plate's top), the wall in the plate's top 48 px over the middle half
    std::vector<Colour> px;
    const auto take = [&] (int ya, int yb)
    {
        for (int y = jmax (0, ya); y < jmin (h, yb); ++y)
            for (int x = w / 4; x < w * 3 / 4; ++x)
                if (wall[cell (x, y)])
                    px.push_back (col[cell (x, y)]);
    };

    take (y0 - 8, y0 - 2);
    if (px.size() < 20)
        take (0, 12);

    b.ground = median (px, b.ground);

    // keep: 1 on the gear, 0 on the wall, softened over about 12 plate px so the gear's edge fades into the ground
    b.keep.assign ((size_t) (w * h), 0.0f);
    for (size_t i = 0; i < wall.size(); ++i)
        b.keep[i] = wall[i] ? 0.0f : 1.0f;

    for (int pass = 0; pass < 2; ++pass)
    {
        auto next = b.keep;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                float sum = 0; int n = 0;
                for (int dy = -2; dy <= 2; ++dy)
                    for (int dx = -2; dx <= 2; ++dx)
                        if (x + dx >= 0 && y + dy >= 0 && x + dx < w && y + dy < h) { sum += b.keep[cell (x + dx, y + dy)]; ++n; }
                next[cell (x, y)] = sum / (float) n;
            }
        b.keep.swap (next);
    }

    return b;
}

/** The ground around a plate: its own outer rows and columns, so the page continues it with no seam. */
struct Edges
{
    Array<Colour> top, bottom, left, right;
    Colour average = fallbackGround;
};

Edges edgesOf (const Image& im, Rectangle<int> box)
{
    // (of the part of the plate in view: on the Pedals page that is the board around the pedal)
    Edges e;

    if (! im.isValid())
        return e;

    box = box.getIntersection (im.getBounds());

    constexpr int bins = 24;
    const Image::BitmapData data (im, Image::BitmapData::readOnly);
    const auto mean = [&] (int x0, int y0, int x1, int y1)
    {
        float r = 0, g = 0, b = 0;
        int n = 0;

        for (int y = y0; y < y1; y += 2)
            for (int x = x0; x < x1; x += 2)
            {
                const auto c = data.getPixelColour (x, y);
                r += c.getFloatRed(); g += c.getFloatGreen(); b += c.getFloatBlue(); ++n;
            }

        return n == 0 ? fallbackGround : Colour::fromFloatRGBA (r / n, g / n, b / n, 1.0f);
    };

    const auto bx = box.getX(), by = box.getY(), w = box.getWidth(), h = box.getHeight();

    for (int i = 0; i < bins; ++i)
    {
        const auto x0 = bx + w * i / bins, x1 = bx + w * (i + 1) / bins, y0 = by + h * i / bins, y1 = by + h * (i + 1) / bins;
        e.top.add (mean (x0, by, x1, by + 6));
        e.bottom.add (mean (x0, by + h - 6, x1, by + h));
        e.left.add (mean (bx, y0, bx + 6, y1));
        e.right.add (mean (bx + w - 6, y0, bx + w, y1));
    }

    e.average = mean (bx, by, bx + w, by + 8);
    return e;
}

ColourGradient gradientOf (const Array<Colour>& stops, Point<float> from, Point<float> to)
{
    ColourGradient g (stops.isEmpty() ? fallbackGround : stops.getFirst(), from, stops.isEmpty() ? fallbackGround : stops.getLast(), to, false);

    for (int i = 1; i + 1 < stops.size(); ++i)
        g.addColour ((i + 0.5) / stops.size(), stops.getReference (i));

    return g;
}

/** Where a plate stands on the page: its box (plate pixels in view), the scale and the page point of the box's corner. */
struct Placement
{
    Rectangle<float> box { 0, 0, 2240, 1136 };
    float scale = 0.5f;
    Point<float> origin;

    Point<float> toPage (Point<float> p) const       { return origin + (p - box.getTopLeft()) * scale; }
    Point<float> toPage (const var& xy) const        { return toPage (Point<float> ((float) (double) xy[0], (float) (double) xy[1])); }
    Rectangle<float> area() const                    { return { origin.x, origin.y, box.getWidth() * scale, box.getHeight() * scale }; }
};

/** The six amp knobs as the table places them, when there are no pictures (the plates' own numbers). */
var fallbackKnobs (const StringArray& names, float y, float x0, float step, float radius)
{
    Array<var> list;

    for (int i = 0; i < names.size(); ++i)
    {
        auto* o = new DynamicObject();
        o->setProperty ("name", names[i]);
        o->setProperty ("centre", Array<var> { x0 + step * (float) i, y });
        o->setProperty ("radius", radius);
        list.add (var (o));
    }

    return list;
}

void drawFlatKnob (Graphics& g, Rectangle<float> r, float share, Colour ground, float alpha, bool bipolar = false, float startShare = 0.0f)
{
    // Ours, for the strip: line work, no gradient and no 3D (the owner, 2026-12-12). A flat disc a shade darker than
    // the ground with a thin off-white outline, one off-white pointer line, a thin arc in the lit colour from the
    // start (or from 0 dB, at 12 o'clock) to the value, and small tick dots outside it.
    constexpr float from = -MathConstants<float>::pi * 5.0f / 6.0f, to = MathConstants<float>::pi * 5.0f / 6.0f;
    const auto c = r.getCentre();
    const auto radius = jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto arcR = radius - 5.0f, disc = radius - 9.0f;
    const auto angle = from + (to - from) * jlimit (0.0f, 1.0f, share);
    const auto at = [&] (float a, float d) { return c + Point<float> (std::sin (a), -std::cos (a)) * d; };

    for (int i = 0; i <= 10; ++i)   // (the tick dots; the middle one a little larger on the level knobs: 0 dB)
    {
        const auto a = from + (to - from) * (float) i / 10.0f;
        const auto big = bipolar && i == 5;
        g.setColour (warm3.withAlpha (alpha * (big ? 1.0f : 0.8f)));
        g.fillEllipse (Rectangle<float> (big ? 2.6f : 1.6f, big ? 2.6f : 1.6f).withCentre (at (a, radius - 1.0f)));
    }

    Path value;
    const auto start = bipolar ? from + (to - from) * startShare : from;
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (start, angle), jmax (start, angle), true);
    g.setColour (ui::lit.withAlpha (alpha));
    g.strokePath (value, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (ground.darker (0.45f).withAlpha (alpha));
    g.fillEllipse (Rectangle<float> (disc * 2.0f, disc * 2.0f).withCentre (c));
    g.setColour (warm1.withAlpha (0.85f * alpha));
    g.drawEllipse (Rectangle<float> (disc * 2.0f, disc * 2.0f).withCentre (c), 1.25f);

    g.setColour (warm1.withAlpha (alpha));
    g.drawLine ({ at (angle, disc * 0.25f), at (angle, disc - 2.5f) }, 1.6f);
}

void drawPill (Graphics& g, Rectangle<float> r, bool on, bool enabled)
{
    g.setColour (on ? ui::monDim : Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    const auto d = r.getHeight() - 4.0f;
    g.setColour ((on ? ui::mon : warm3).withAlpha (enabled ? 1.0f : 0.4f));
    g.fillEllipse (on ? r.getRight() - d - 2.0f : r.getX() + 2.0f, r.getY() + 2.0f, d, d);
}

//==============================================================================
/*  The Pedals page's board (Design/07 A17; docs/nam-plan.md 5d 10), put together from the stage-artist's layers in
    page.json "board" with exactly the arithmetic of art/pedal_proof.py, which is the reference: Tests/amp_page.py
    compares the two. In floor pixels (2240 x 1476), each pedal's layers placed for the row's middle (x 1120) and moved
    by (place - 1120). The page prints each pedal's name and knob words in its own type, as ink, into the cover q. */
namespace board
{
var table()                          { return Art::get().board(); }
bool ready()                         { return table()["floor"].isObject() && table()["layouts"].isObject(); }
var layoutOf (int n)                 { return table()["layouts"][Identifier (String (jlimit (1, 4, n)))]; }
Point<float> pointOf (const var& xy) { return { (float) (double) xy[0], (float) (double) xy[1] }; }

/** A picture as its file has it: 8-bit RGBA, straight alpha (JUCE keeps images premultiplied; the arithmetic wants
    them as the artist wrote them). Kept, once read. */
struct Straight
{
    int w = 0, h = 0;
    std::vector<uint8_t> px;   // (r, g, b, a for each pixel, row by row)
    const uint8_t* at (int x, int y) const   { return px.data() + ((size_t) y * (size_t) w + (size_t) x) * 4; }
    bool ok() const                          { return w > 0 && h > 0; }
};

const Straight& straight (const String& file)
{
    static std::map<String, Straight> kept;

    if (auto f = kept.find (file); f != kept.end())
        return f->second;

    Straight s;
    const auto im = Art::get().image (file);

    if (im.isValid())
    {
        s.w = im.getWidth();
        s.h = im.getHeight();
        s.px.resize ((size_t) s.w * (size_t) s.h * 4);
        const Image::BitmapData data (im, Image::BitmapData::readOnly);

        for (int y = 0; y < s.h; ++y)
            for (int x = 0; x < s.w; ++x)
            {
                const auto c = data.getPixelColour (x, y);   // (unpremultiplied)
                auto* p = s.px.data() + ((size_t) y * (size_t) s.w + (size_t) x) * 4;
                p[0] = c.getRed(); p[1] = c.getGreen(); p[2] = c.getBlue(); p[3] = c.getAlpha();
            }
    }

    return kept.emplace (file, std::move (s)).first->second;
}

/** sRGB to linear (256 entries) and linear to sRGB (4096 entries over 0 to 1), as pedal_proof.py makes them. */
const std::array<float, 256>& dec()
{
    static const auto table = []
    {
        std::array<float, 256> t {};
        for (int i = 0; i < 256; ++i)
        {
            const auto c = (double) i / 255.0;
            t[(size_t) i] = (float) (c <= 0.04045 ? c / 12.92 : std::pow ((c + 0.055) / 1.055, 2.4));
        }
        return t;
    }();
    return table;
}

const std::array<uint8_t, 4096>& enc()
{
    static const auto table = []
    {
        std::array<uint8_t, 4096> t {};
        for (int i = 0; i < 4096; ++i)
        {
            const auto e = (double) i / 4095.0;
            const auto s = e <= 0.0031308 ? e * 12.92 : 1.055 * std::pow (e, 1.0 / 2.4) - 0.055;
            t[(size_t) i] = (uint8_t) jlimit (0.0, 255.0, std::nearbyint (s * 255.0));
        }
        return t;
    }();
    return table;
}

Colour hexColour (const String& hex)   { return Colour::fromString ("ff" + hex.trimCharactersAtStart ("#")); }

var paintOf (const String& id)
{
    const auto paints = table()["paints"];

    for (int i = 0; i < paints.size(); ++i)
        if (paints[i]["id"].toString() == id)
            return paints[i];

    for (int i = 0; i < paints.size(); ++i)   // (an id the table does not have: Cream, as a pedal that comes back has, A17.8)
        if (paints[i]["id"].toString() == "cream")
            return paints[i];

    return paints.size() > 0 ? paints[0] : var();
}

/** The knob styles the page offers (A17.5 Knob colour) and the art's strips for them. A look may hold either word. */
String capStrip (const String& style)
{
    if (style == "cream" || style == "board_cream")   return "board_cream";
    if (style == "metal" || style == "board_metal")   return "board_metal";
    return "board";
}

/** One pedal as it is drawn: its layout (its number of knobs), where it stands, how it looks, what it prints. */
struct PedalArt
{
    int layout = 2;
    float x = 1120.0f;                 // (the middle of its place on the floor)
    String paint = "slate", cap = "board", light = "green", name;
    StringArray kinds;                 // (each knob position's kind, in the layout's order: drive, tone, blend, level, tight)
    Array<float> values;               // (each position's value, 0 to 10, for a picture with its knobs in it)
    bool words = true, on = false, held = false, print = true;
    float dim = 1.0f;                  // (0.4: not playing, the computer at its limit, A17.9)

    int dx() const   { return roundToInt (x - 1120.0f); }

    String key() const
    {
        return String (layout) + "/" + String (x, 1) + "/" + paint + "/" + cap + "/" + light + "/" + name + "/" + kinds.joinIntoString (",")
             + "/" + (words ? "w" : "") + (on ? "o" : "") + (held ? "h" : "") + (print ? "p" : "") + String (dim, 2);
    }
};

/** Which kind of knob stands at each of a layout's places, in reading order (top row left to right, then the next):
    Drive first; Level at the top row's right (on a pedal of two knobs, the right; of one, its only place), as on the
    classic drive pedal; then Tone, Blend and Tight in the places left. The art's own names for its places are not
    used: it puts Level first (the beginner-advocate, 2026-12-12). */
StringArray positionsFor (const StringArray& kindsHad, int layout)
{
    const auto places = layoutOf (layout)["knobs"];
    const auto n = places.size();
    Array<int> reading;

    for (int i = 0; i < n; ++i)
        reading.add (i);

    std::sort (reading.begin(), reading.end(), [&] (int a, int b)
    {
        const auto pa = pointOf (places[a]["centre"]), pb = pointOf (places[b]["centre"]);
        return std::abs (pa.y - pb.y) > 20.0f ? pa.y < pb.y : pa.x < pb.x;
    });

    StringArray out;
    for (int i = 0; i < n; ++i)
        out.add ({});

    if (n == 0)
        return out;

    if (kindsHad.contains ("level"))
        out.set (reading[jmin (1, n - 1)], "level");

    auto next = 0;

    for (auto& k : StringArray { "drive", "tone", "blend", "tight" })
        if (kindsHad.contains (k))
        {
            while (next < n && out[reading[next]].isNotEmpty())
                ++next;

            if (next < n)
                out.set (reading[next], k);
        }

    return out;
}

/** The print's type, by cap height in floor pixels (art/amp_page.py player_print: the name 6.0, or 5.0 past eight
    letters, about 24 and 20 px tall; the knobs' words 2.3, about 9 px; widest 56 mm, the layout's name width). */
Font printFont (float capPx, bool name)
{
    static const auto ratio = []
    {
        GlyphArrangement ga;
        ga.addLineOfText (ui::font (10.0f, ui::Weight::bold).withHeight (100.0f), "H", 0.0f, 0.0f);
        return jmax (0.3f, ga.getBoundingBox (0, -1, false).getHeight() / 100.0f);
    }();
    return ui::font (10.0f, name ? ui::Weight::bold : ui::Weight::bold).withHeight (capPx / ratio).withExtraKerningFactor (name ? 0.08f : 0.12f);
}

float nameCap (const String& name)   { return name.length() <= 8 ? 24.0f : 20.0f; }

/** The knobs' words: twice the art's 9.2 px (they were 3 to 4 pt on screen at 1440; the beginner-advocate), as big as
    the space between a knob's ticks (radius 54) and what is below allows. */
constexpr float wordCap = 19.0f;

/** How much of its full size the name can be printed at within the name box (1 or less); below 0.7 it is too long
    to print (A17.5). */
float nameFits (const String& name, int layout = 3)
{
    const auto width = (float) (double) layoutOf (layout)["name"]["width"];
    GlyphArrangement ga;
    ga.addLineOfText (printFont (nameCap (name), true), name, 0.0f, 0.0f);
    const auto w = ga.getBoundingBox (0, -1, false).getWidth();
    return w <= width || w <= 0.0f ? 1.0f : width / w;
}

/** The name and the knobs' words of one pedal, white on black, in its paint picture's box. */
Image printCover (const PedalArt& p)
{
    const auto L = layoutOf (p.layout);
    const auto box = L["paint"];
    const auto at = pointOf (box["at"]);
    Image cover (Image::SingleChannel, (int) box["size"][0], (int) box["size"][1], true);
    Graphics g (cover);
    g.setColour (Colours::white);

    const auto line = [&] (const String& text, Font f, Point<float> centre, float cap, float widest)
    {
        GlyphArrangement ga;
        ga.addLineOfText (f, text, 0.0f, 0.0f);
        auto w = ga.getBoundingBox (0, -1, false).getWidth();

        if (widest > 0.0f && w > widest)   // (shrunk to the box: the maker says when it is too long, A17.5)
        {
            const auto k = widest / w;
            ga.clear();
            ga.addLineOfText (f.withHeight (f.getHeight() * k), text, 0.0f, 0.0f);
            w = ga.getBoundingBox (0, -1, false).getWidth();
            cap *= k;
        }

        ga.moveRangeOfGlyphs (0, -1, centre.x - at.x - w * 0.5f, centre.y - at.y + cap * 0.5f);
        ga.draw (g);
    };

    if (p.words)
        for (int i = 0; i < L["knobs"].size() && i < p.kinds.size(); ++i)
        {
            const auto c = pointOf (L["knobs"][i]["centre"]);
            line (p.kinds[i].toUpperCase(), printFont (wordCap, false), { c.x, c.y + 80.0f }, wordCap, 120.0f);
        }

    if (p.name.isNotEmpty())
    {
        const auto c = pointOf (L["name"]["centre"]);
        line (p.name, printFont (nameCap (p.name), true), { c.x, c.y + 2.5f }, nameCap (p.name), (float) (double) L["name"]["width"]);
    }

    return cover;
}

/** The floor with these pedals on it, in floor pixels, cut to `region`. pedal_proof.py's rules: the floor (flat charcoal); every
    pedal's shadow multiplied in, before any pedal; then each pedal: the ink put in where the cover is, the paint lit
    in linear light, laid over with its alpha; the metal; the pressed footswitch while held; the knobs (when `knobs`:
    the page draws its own knobs over the picture, so that they turn); the light's glow, added, when it is on. */
Image compose (const Array<PedalArt>& pedals, Rectangle<int> region, bool knobs)
{
    const auto B = table();
    const auto W = region.getWidth(), H = region.getHeight();
    std::vector<float> img ((size_t) W * (size_t) H * 3, 0.0f);
    const auto px = [&] (int x, int y) { return img.data() + ((size_t) (y - region.getY()) * (size_t) W + (size_t) (x - region.getX())) * 3; };
    const auto clip = [&] (Rectangle<int> r) { return r.getIntersection (region); };

    // (the floor is the page's own charcoal, flat, not the old rug picture: the owner, 2026-12-17, one charcoal ground on
    //  every page; the pedals' shadows still fall on it)
    for (int y = region.getY(); y < region.getBottom(); ++y)
        for (int x = region.getX(); x < region.getRight(); ++x)
        {
            auto* o = px (x, y);
            o[0] = (float) pt::bg3.getRed(); o[1] = (float) pt::bg3.getGreen(); o[2] = (float) pt::bg3.getBlue();
        }

    // every shadow first
    const auto& shadow = straight (B["shadow"]["file"].toString());

    for (auto& p : pedals)
    {
        const auto at = pointOf (B["shadow"]["at"]).toInt() + Point<int> (p.dx(), 0);
        const auto box = clip (Rectangle<int> (at.x, at.y, shadow.w, shadow.h));

        for (int y = box.getY(); y < box.getBottom(); ++y)
            for (int x = box.getX(); x < box.getRight(); ++x)
            {
                const auto s = (float) shadow.at (x - at.x, y - at.y)[0] / 255.0f;
                auto* o = px (x, y);
                o[0] *= s; o[1] *= s; o[2] *= s;
            }
    }

    const auto over = [&] (const Straight& lay, int x0, int y0, int srcY, int h)
    {
        const auto box = clip (Rectangle<int> (x0, y0, lay.w, h));

        for (int y = box.getY(); y < box.getBottom(); ++y)
            for (int x = box.getX(); x < box.getRight(); ++x)
            {
                const auto* l = lay.at (x - x0, y - y0 + srcY);
                const auto a = (float) l[3] / 255.0f;

                if (a <= 0.0f)
                    continue;

                auto* o = px (x, y);
                for (int c = 0; c < 3; ++c)
                    o[c] = o[c] * (1.0f - a) + (float) l[c] * a;
            }
    };

    const auto& D = dec();
    const auto& E = enc();

    for (auto& p : pedals)
    {
        const auto L = layoutOf (p.layout);
        const auto dx = p.dx();
        const auto paint = paintOf (p.paint);
        const auto colour = hexColour (paint["hex"].toString()), ink = hexColour (paint["ink"].toString());
        const float hexv[] { (float) colour.getRed(), (float) colour.getGreen(), (float) colour.getBlue() };
        const float inkv[] { (float) ink.getRed(), (float) ink.getGreen(), (float) ink.getBlue() };
        const auto sheen = (float) (double) paint["sheen"];
        const auto hr = (float) (double) L["headroom"];
        const auto& body = straight (L["paint"]["file"].toString());
        const auto x0 = (int) L["paint"]["at"][0] + dx, y0 = (int) L["paint"]["at"][1];

        // (not playing, A17.9: drawn at 40 % toward the floor; what was there before is kept to mix with)
        const auto whole = Rectangle<int> (x0, jmin (y0, (int) L["metal"]["at"][1]), body.w, body.h + 40);
        std::vector<float> before;

        if (p.dim < 0.999f)
            for (int y = clip (whole).getY(); y < clip (whole).getBottom(); ++y)
                for (int x = clip (whole).getX(); x < clip (whole).getRight(); ++x)
                    before.insert (before.end(), px (x, y), px (x, y) + 3);

        const auto cover = p.print && (p.name.isNotEmpty() || p.words) ? printCover (p) : Image();
        const std::unique_ptr<Image::BitmapData> covered (cover.isValid() ? new Image::BitmapData (cover, Image::BitmapData::readOnly) : nullptr);
        const auto box = clip (Rectangle<int> (x0, y0, body.w, body.h));

        for (int y = box.getY(); y < box.getBottom(); ++y)
            for (int x = box.getX(); x < box.getRight(); ++x)
            {
                const auto* b = body.at (x - x0, y - y0);

                if (b[3] == 0)
                    continue;

                auto q = (float) b[2] / 255.0f;

                if (covered != nullptr)
                    q = jmax (q, (float) *covered->getPixelPointer (x - x0, y - y0) / 255.0f);

                const auto a = (float) b[3] / 255.0f;
                auto* o = px (x, y);

                for (int c = 0; c < 3; ++c)
                {
                    const auto C = (int) jlimit (0.0f, 255.0f, std::nearbyint (hexv[c] * (1.0f - q) + inkv[c] * q));
                    const auto lin = D[(size_t) C] * D[b[0]] * hr + D[b[1]] * hr * sheen;
                    const auto P = (float) E[(size_t) std::nearbyint (jlimit (0.0f, 1.0f, lin) * 4095.0f)];
                    o[c] = o[c] * (1.0f - a) + P * a;
                }
            }

        over (straight (L["metal"]["file"].toString()), (int) L["metal"]["at"][0] + dx, (int) L["metal"]["at"][1], 0, straight (L["metal"]["file"].toString()).h);

        if (p.held)
        {
            const auto& down = straight (L["footswitch"]["down"].toString());
            over (down, (int) L["footswitch"]["at"][0] + dx, (int) L["footswitch"]["at"][1], 0, down.h);
        }

        if (knobs)
        {
            const auto style = Art::get().knobStyle (p.cap);
            const auto& strip = straight (style["file"].toString());
            const auto fh = (int) style["size"][1];
            const auto centre = pointOf (style["centre"]);

            for (int i = 0; i < L["knobs"].size(); ++i)
            {
                const auto f = jlimit (0, jmax (0, strip.h / jmax (1, fh) - 1), roundToInt ((i < p.values.size() ? p.values[i] : 5.0f) * 10.0f));
                const auto c = pointOf (L["knobs"][i]["centre"]);
                over (strip, roundToInt (c.x - centre.x) + dx, roundToInt (c.y - centre.y), f * fh, fh);
            }
        }

        if (p.on)
        {
            const auto G = L["led"]["glow"];
            const auto& glow = straight (G["file"].toString());
            const auto light = B["lights"][Identifier (p.light)].isArray() ? B["lights"][Identifier (p.light)] : B["lights"]["green"];
            const float tint[] { (float) (double) light[0], (float) (double) light[1], (float) (double) light[2] };
            const auto gx = (int) G["at"][0] + dx, gy = (int) G["at"][1];
            const auto gbox = clip (Rectangle<int> (gx, gy, glow.w, glow.h));

            for (int y = gbox.getY(); y < gbox.getBottom(); ++y)
                for (int x = gbox.getX(); x < gbox.getRight(); ++x)
                {
                    const auto v = (float) glow.at (x - gx, y - gy)[0];
                    auto* o = px (x, y);
                    for (int c = 0; c < 3; ++c)
                        o[c] = jmin (o[c] + v * tint[c], 255.0f);
                }
        }

        if (p.dim < 0.999f)
        {
            size_t i = 0;
            for (int y = clip (whole).getY(); y < clip (whole).getBottom(); ++y)
                for (int x = clip (whole).getX(); x < clip (whole).getRight(); ++x, i += 3)
                {
                    auto* o = px (x, y);
                    for (int c = 0; c < 3; ++c)
                        o[c] = before[i + (size_t) c] + (o[c] - before[i + (size_t) c]) * p.dim;
                }
        }
    }

    Image out (Image::RGB, W, H, false);
    Image::BitmapData data (out, Image::BitmapData::writeOnly);

    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const auto* o = img.data() + ((size_t) y * (size_t) W + (size_t) x) * 3;
            const auto v = [] (float f) { return (uint8) jlimit (0.0f, 255.0f, std::nearbyint (f)); };
            data.setPixelColour (x, y, Colour (v (o[0]), v (o[1]), v (o[2])));
        }

    return out;
}

/** The whole floor, every pedal on it, as the page draws it (its knobs are its own, over it). */
Image floorWith (const Array<PedalArt>& pedals, bool knobs = false)
{
    const auto size = table()["floor"]["size"];
    return compose (pedals, { 0, 0, (int) size[0], (int) size[1] }, knobs);
}

/** One pedal alone on a patch of the floor, its knobs in it (the maker's preview, the list's small pictures). */
Image alone (PedalArt p, int margin)
{
    p.x = 1120.0f;
    const auto foot = layoutOf (p.layout)["foot"];
    const auto box = Rectangle<int>::leftTopRightBottom ((int) foot[0], (int) foot[1], (int) foot[2], (int) foot[3]).expanded (margin);
    return compose ({ p }, box, true);
}
} // namespace board
} // namespace

//==============================================================================
PageHost& pageHost()   { static PageHost host; return host; }

File pageArtFolder()
{
    const auto testCopy = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty();
    const auto path = testCopy ? SystemStats::getEnvironmentVariable ("LIVEROOM_AMP_ART", {}) : String();

    if (path.isNotEmpty())
        return File::isAbsolutePath (path) && File (path).getChildFile ("page.json").existsAsFile() ? File (path) : File();

    const auto bundled = platform::resourcesFolder().getChildFile ("amp");   // (the Mac's bundle or Windows' Resources folder: step S4)
    return bundled.getChildFile ("page.json").existsAsFile() ? bundled : File();
}

const Array<Paint>& paints()
{
    static const auto all = []
    {
        Array<Paint> made;
        const auto rows = board::table()["paints"];   // (the page's own table: one reading of page.json for both)

        for (int i = 0; i < rows.size(); ++i)
        {
            Paint p;
            p.id = rows[i]["id"].toString();
            p.name = rows[i]["name"].toString();
            p.colour = board::hexColour (rows[i]["hex"].toString());
            p.ink = board::hexColour (rows[i]["ink"].toString());
            p.sheen = (float) (double) rows[i]["sheen"];   // (read as the page reads it)

            if (p.id.isNotEmpty())
                made.add (p);
        }

        return made;
    }();

    return all;
}

const Paint* findPaint (const String& id)
{
    for (const auto& p : paints())
        if (p.id == id)
            return &p;

    return nullptr;
}

//==============================================================================
class Page;
static Array<Page*>& pages()   { static Array<Page*> all; return all; }

/*  The ring that says "the keys go to this one" (the owner, 2026-12-17: "I don't like that we draw a circle around
    everything I click on the NAM plugin. Seems unnecessary"). It is for someone who drives the page by its keys: it
    is drawn once Tab has brought the keys to a control, and it goes at the next press of the mouse anywhere on the
    page. A click still gives its control the keys (the arrows turn the knob just clicked); it draws no mark. One
    answer for every amp page that is open: there is one keyboard and one mouse. */
namespace keys
{
    static bool& inUse()   { static bool on = false; return on; }

    /** Told of every press of the mouse on a page and on what stands on it (Page's constructor). */
    struct Watch final : public MouseListener
    {
        void mouseDown (const MouseEvent& e) override
        {
            if (! std::exchange (inUse(), false))
                return;

            if (auto* had = Component::getCurrentlyFocusedComponent())   had->repaint();
            if (e.eventComponent != nullptr)                             e.eventComponent->repaint();
        }
    };

    static Watch& watch()   { static Watch w; return w; }
}

/** The page's controls are Components, so that the hover help, VoiceOver, Tab and the keys reach each one. */
class Control : public Component
{
public:
    explicit Control (Page& p) : page (p)   { setRepaintsOnMouseActivity (true); }
    /** Whether to draw the keys' ring on this control: it has the keys, and they came by Tab (keys, above). */
    bool keysRing() const   { return keys::inUse() && hasKeyboardFocus (false); }
    void focusGained (FocusChangeType cause) override   { if (cause == focusChangedByTabKey) keys::inUse() = true; repaint(); }
    void focusLost (FocusChangeType) override           { repaint(); }
    void setHelpWords (const String& name, const String& text)
    {
        if (getProperties()[ui::helpNameId].toString() != name || getProperties()[ui::helpTextId].toString() != text)
        {
            getProperties().set (ui::helpNameId, name);
            getProperties().set (ui::helpTextId, text);
        }
    }
    Page& page;
};

/** A knob the parameter backs: drawn from the filmstrip on the gear (or ours in the strip). */
class Knob final : public Control
{
public:
    enum class Kind { film, strip };
    Knob (Page& p, Processor& a, RangedAudioParameter* r, Kind k, const String& n, const String& h, float db)
        : Control (p), amp (a), param (r), kind (k), name (n), help (h), dbAtEnds (db)
    {
        setWantsKeyboardFocus (true);
        setMouseCursor (MouseCursor::UpDownResizeCursor);
        setTitle (name);
    }

    float value() const        { return param != nullptr ? valueOf (*param) : 0.0f; }
    float share() const        { return param != nullptr ? param->getValue() : 0.0f; }

    /** Where the knob points, 0 to 1. The strip's level knobs put 0 dB at 12 o'clock, each half of the range linear
        (Output is -24 to +12 dB: its upper half is finer than its lower). Every other knob points as its value. */
    float pointing() const
    {
        if (! bipolar || param == nullptr)
            return share();

        const auto range = param->getNormalisableRange().getRange();
        const auto v = value();
        return v <= 0.0f ? 0.5f * (v - range.getStart()) / -range.getStart() : 0.5f + 0.5f * v / range.getEnd();
    }

    float valueAt (float pointed) const
    {
        const auto range = param->getNormalisableRange().getRange();
        pointed = jlimit (0.0f, 1.0f, pointed);
        return pointed <= 0.5f ? range.getStart() * (1.0f - pointed * 2.0f) : range.getEnd() * (pointed - 0.5f) * 2.0f;
    }

    /** What the help line and the read-out say: "Treble 6.5 · +2.4 dB"; the strip's in dB. */
    String readOut() const
    {
        if (spread)   // (the Doubler's Spread: a time and its word, 07 A3b)
            return spreadWords (value(), turning());

        if (kind == Kind::strip)
            return signedDb (value());

        return String (value(), 1);
    }

    String line() const
    {
        if (spread)
            return "Doubler spread " + readOut();

        if (kind == Kind::strip)
            return name.substring (0, 1) + name.substring (1).toLowerCase() + " " + signedDb (value())
                 + (isGate() && value() <= -69.95f ? dot + "lets almost everything through: turn it up until the hiss stops." : String());

        const auto v = value();

        if (words != nullptr)   // (a pedal's knob: its own words, amp::pedalKnobWords, A17.2)
            return words (v);

        return name + " " + String (v, 1) + (dbAtEnds > 0.0f ? dot + signedDb ((v - 5.0f) / 5.0f * dbAtEnds) : String());
    }

    void refresh()
    {
        const auto now = share();
        setHelpWords (line(), instead.isNotEmpty() ? instead : help);

        if (std::abs (now - drawn) > 1.0e-5f || dimmed != lastDim || turning() != lastTurning)
        {
            drawn = now;
            lastDim = dimmed;
            lastTurning = turning();
            if (getParentComponent() != nullptr) getParentComponent()->repaint (getBounds().expanded (40, 24));   // (the read-out under it)
            setTitle (line().replace (dot, ", ") + (kind == Kind::film ? " of 10" : String()));
            repaint();
        }
    }

    void paint (Graphics& g) override;

    void mouseDown (const MouseEvent& e) override
    {
        if (param == nullptr) return;
        grabKeyboardFocus();
        startValue = bipolar ? pointing() : value();
        startY = e.position.y;
        param->beginChangeGesture();
        inGesture = true;
        touched();
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (param == nullptr || ! inGesture) return;
        const auto range = bipolar ? 1.0f : param->getNormalisableRange().getRange().getLength();
        const auto perPixel = range / (e.mods.isShiftDown() ? 1000.0f : 200.0f);
        const auto wanted = startValue + (startY - e.position.y) * perPixel;
        param->setValueNotifyingHost (param->convertTo0to1 (param->getNormalisableRange().snapToLegalValue (bipolar ? valueAt (wanted) : wanted)));
        touched();
        refresh();
    }

    void mouseUp (const MouseEvent&) override
    {
        if (param == nullptr || ! inGesture) return;
        param->endChangeGesture();
        inGesture = false;
        changed (amp);
    }

    void mouseDoubleClick (const MouseEvent&) override
    {
        // (back to its starting value: 5 on the tone knobs, Volume as it comes, Gate and the levels to theirs: A4)
        if (param == nullptr) return;
        setValue (*param, defaultOf (*param), true);
        refresh();
        changed (amp);
    }

    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        if (param == nullptr) return;
        const auto range = param->getNormalisableRange().getRange().getLength();
        setValue (*param, value() + w.deltaY * range * (e.mods.isShiftDown() ? 0.02f : 0.1f), true);
        touched();
        refresh();
        changed (amp);
    }

    bool isGate() const;

    /** Being turned now (a drag, or a wheel or key within the last second): the Spread's read-out shows its tenth. */
    bool turning() const   { return inGesture || Time::getMillisecondCounter() - turnedAt < 1000; }

    bool keyPressed (const KeyPress& k) override
    {
        if (param == nullptr || (k.getKeyCode() != KeyPress::upKey && k.getKeyCode() != KeyPress::downKey))
            return false;

        const auto range = param->getNormalisableRange().getRange().getLength();
        const auto step = (kind == Kind::film ? 0.1f : range / 100.0f) * (k.getModifiers().isShiftDown() ? 10.0f : 1.0f);
        setValue (*param, value() + (k.getKeyCode() == KeyPress::upKey ? step : -step), true);
        touched();
        refresh();
        changed (amp);
        return true;
    }

    void touched();

    Processor& amp;
    RangedAudioParameter* param;
    Kind kind;
    String name, help;
    float dbAtEnds;
    // the film: the strip, the frame's centre within it, and the plate's scale; where the knob's centre is in this component
    Image film;
    Point<float> frameCentre { 56.0f, 56.0f };
    float frameScale = 0.5f;
    float filmPixels = 1.0f;   // (image pixels per plate pixel in the film: Art::pixels)
    float dimmed = 1.0f, lastDim = 1.0f;
    bool bipolar = false;
    Colour ground = fallbackGround;
    String instead;   // (said in place of the help while it is not empty: the page sets it)
    std::function<String (float)> words;   // (a pedal's knob: what its help line says)
    bool spread = false;   // (the Doubler's Spread: reads in ms, 07 A3b)
    uint32 turnedAt = 0;

private:
    float drawn = -1.0f, startValue = 0.0f, startY = 0.0f;
    bool inGesture = false, lastTurning = false;
};

void Knob::paint (Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();

    if (kind == Kind::film && film.isValid())
    {
        const auto frame = jlimit (0, film.getHeight() / film.getWidth() - 1, roundToInt (value() * 10.0f));
        const auto fw = (float) film.getWidth();
        const auto size = fw / filmPixels * frameScale;
        g.setOpacity (dimmed);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        // (the knob stands centred on the frame as seen; placeKnobs put its foot, the table's centre, where it belongs)
        g.drawImage (film, roundToInt (c.x - size * 0.5f), roundToInt (c.y - size * 0.5f), roundToInt (size), roundToInt (size),
                     0, frame * film.getWidth(), film.getWidth(), film.getWidth());
    }
    else
    {
        const auto d = jmin ((float) getWidth(), (float) getHeight());
        const auto range = param != nullptr ? param->getNormalisableRange().getRange() : Range<float> (0.0f, 1.0f);
        ignoreUnused (range);
        drawFlatKnob (g, Rectangle<float> (d, d).withCentre (c).reduced (1.0f), pointing(), ground, dimmed, bipolar, 0.5f);
    }

    if (keysRing())   // (a thin ring in our lit colour, not the system's blue: the page is warm; never after a click)
    {
        g.setColour (ui::lit.withAlpha (0.9f));

        if (kind == Kind::strip)   // (inside the arc, round the disc: the tick dots at the edge stay in view, so a
                                   //  focused strip knob looks like the others: the reviewer, D7)
        {
            const auto d = jmin ((float) getWidth(), (float) getHeight()) - 2.0f;
            const auto ring = d * 0.5f - 9.0f + 2.5f;
            g.drawEllipse (Rectangle<float> (ring * 2.0f, ring * 2.0f).withCentre (c), 1.25f);
        }
        else
            g.drawEllipse (getLocalBounds().toFloat().reduced (1.0f), 1.25f);
    }
}

/** A plain pressable piece of the page (arrows, the chooser's name, page pictures, switches, the footswitch). */
class Press final : public Control
{
public:
    Press (Page& p, std::function<void (Graphics&, Press&)> d, std::function<void()> c) : Control (p), draw (std::move (d)), click (std::move (c))
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
    }
    void paint (Graphics& g) override   { if (draw != nullptr) draw (g, *this); }
    void mouseDown (const MouseEvent&) override   { down = true; repaint(); }
    void mouseUp (const MouseEvent& e) override
    {
        down = false;
        repaint();

        if (enabled && getLocalBounds().contains (e.getPosition()) && click != nullptr)
            click();
    }
    std::function<void (Graphics&, Press&)> draw;
    std::function<void()> click;
    bool enabled = true, down = false, on = false;
    String words;
};


//==============================================================================
/*  Transpose (07 A3a; nam-plan 5c): the strip's stepper, - number +, in the strip's line work. It picks a value and
    never sweeps (5c section 12: each change is heard as a held note moving), so it is not a knob: one click is one
    half step, a click on the number opens the list of all 25, a double-click anywhere puts it back to 0. Whenever it
    is not 0 the number stands in a filled off-white plate, so that a lowered guitar is never a mystery (5c 12). */
String transposeNumber (int n)   { return n == 0 ? String ("0") : n > 0 ? "+" + String (n) : String::fromUTF8 ("\xe2\x88\x92") + String (-n); }

String transposeWords (int n)
{
    const auto way = n < 0 ? String (" down") : String (" up");
    const auto a = std::abs (n);
    return a == 0 ? String ("as tuned") : a == 1 ? "half step" + way : a == 2 ? "whole step" + way : a == 12 ? "octave" + way : String (a) + " half steps" + way;
}

class Stepper final : public Control, private Timer
{
public:
    Stepper (Page& p, Processor& a, RangedAudioParameter* r) : Control (p), amp (a), param (r)
    {
        setWantsKeyboardFocus (true);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    int value() const   { return param != nullptr ? roundToInt (valueOf (*param)) : 0; }

    /** The help line: what it does, plainly, and that it adds a little delay (5c section 5). */
    String helpName() const   { return "Transpose " + transposeNumber (value()) + (value() == 0 ? dot + "as tuned" : String()); }
    String helpText() const
    {
        const auto n = value(), a = std::abs (n);
        const auto who = whose (amp).upToFirstOccurrenceOf ("'s", false, false);
        const auto stays = " It stays with " + who + ": presets do not change it.";

        if (n == 0)
            return "Moves your " + instrument (amp) + " up or down in half steps, before the amp: play in a lower tuning without retuning. "
                   "At 0 it is off; otherwise it adds a few milliseconds. Click minus or plus, or the number for a list. Double-click: back to 0." + stays;

        const auto amount = a == 1 ? String ("a half step") : a == 2 ? String ("a whole step") : a == 12 ? String ("an octave") : String (a) + " half steps";
        return "You hear " + amount + (n < 0 ? " lower. Tune lower without retuning your " + instrument (amp) + "." : " higher, as with a capo.")
             + " Adds a few milliseconds." + stays + " Double-click: back to 0.";
    }

    void refresh()
    {
        setHelpWords (helpName(), helpText());

        if (value() != drawn)
        {
            drawn = value();
            setTitle ("Transpose, " + transposeNumber (drawn).replace (String::fromUTF8 ("\xe2\x88\x92"), "minus ") + ", " + transposeWords (drawn));
            repaint();
            if (auto* parent = getParentComponent())   // (the words under it are the page's)
                parent->repaint (getBounds().expanded (40, 24));
        }
    }

    void choose (int n)
    {
        if (param == nullptr) return;
        n = jlimit (-12, 12, n);
        if (n != value())
        {
            setValue (*param, (float) n, true);
            changed (amp);
        }
        refresh();
    }

    void openList()
    {
        PopupMenu m;
        for (int n = 12; n >= -12; --n)
            m.addItem (n + 100, transposeNumber (n) + dot + transposeWords (n), true, n == value());
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMinimumWidth (200),
                         [safe = Component::SafePointer<Stepper> (this)] (int r) { if (safe != nullptr && r > 0) safe->choose (r - 100); });
    }

    enum class Zone { minus, number, plus };
    Zone zoneAt (float x) const   { return x < 30.0f ? Zone::minus : x > (float) getWidth() - 30.0f ? Zone::plus : Zone::number; }

    void mouseDown (const MouseEvent& e) override
    {
        grabKeyboardFocus();
        stopTimer();
        pressed = e.getNumberOfClicks() >= 2 ? -1 : (int) zoneAt (e.position.x);

        if (e.getNumberOfClicks() >= 2)
            choose (0);
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        const auto was = pressed;
        pressed = -1;
        repaint();

        if (was < 0 || ! getLocalBounds().contains (e.getPosition()))
            return;

        if ((Zone) was == Zone::minus)        choose (value() - 1);
        else if ((Zone) was == Zone::plus)    choose (value() + 1);
        else                                  startTimer (MouseEvent::getDoubleClickTimeout() + 20);   // (the list, unless a second click comes)
    }

    void mouseDoubleClick (const MouseEvent&) override   { stopTimer(); choose (0); }

    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
    {
        wheel += w.deltaY;
        if (std::abs (wheel) >= 0.1f)
        {
            choose (value() + (wheel > 0.0f ? 1 : -1));
            wheel = 0.0f;
        }
    }

    bool keyPressed (const KeyPress& k) override
    {
        const auto code = k.getKeyCode();
        if (code == KeyPress::upKey)                                       { choose (value() + 1); return true; }
        if (code == KeyPress::downKey)                                     { choose (value() - 1); return true; }
        if (code == KeyPress::returnKey || code == KeyPress::spaceKey)     { openList(); return true; }
        if (code == KeyPress::deleteKey || code == KeyPress::backspaceKey || code == '0')   { choose (0); return true; }
        return false;
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto h = r.getHeight();
        const auto circle = [&] (float cx, bool plus, bool down)
        {
            const auto c = Rectangle<float> (22.0f, 22.0f).withCentre ({ cx, h * 0.5f });
            if (down) { g.setColour (warm1.withAlpha (0.2f)); g.fillEllipse (c); }
            g.setColour (warm1.withAlpha (isMouseOver() ? 0.95f : 0.8f));
            g.drawEllipse (c.reduced (0.5f), 1.25f);
            g.drawLine (cx - 5.0f, h * 0.5f, cx + 5.0f, h * 0.5f, 1.6f);
            if (plus) g.drawLine (cx, h * 0.5f - 5.0f, cx, h * 0.5f + 5.0f, 1.6f);
        };
        circle (14.0f, false, pressed == (int) Zone::minus);
        circle (r.getWidth() - 14.0f, true, pressed == (int) Zone::plus);

        const auto n = value();
        const auto box = Rectangle<float> (44.0f, 26.0f).withCentre (r.getCentre());

        if (n != 0)   // (not 0: the number on a filled plate, plainly)
        {
            g.setColour (warm1);
            g.fillRoundedRectangle (box, 4.0f);
        }
        else if (isMouseOver())
        {
            g.setColour (warm1.withAlpha (0.5f));
            g.drawRoundedRectangle (box, 4.0f, 1.0f);
        }

        g.setColour (n != 0 ? Colour (0xff1d1711) : warm1);
        g.setFont (ui::numbers (17.0f, ui::Weight::medium));
        g.drawText (transposeNumber (n), box, Justification::centred);

        if (keysRing())
        {
            g.setColour (ui::lit.withAlpha (0.9f));
            g.drawRoundedRectangle (r.reduced (1.0f), 6.0f, 1.25f);
        }
    }

    Processor& amp;
    RangedAudioParameter* param;

private:
    void timerCallback() override   { stopTimer(); openList(); }
    int drawn = 1000, pressed = -1;
    float wheel = 0.0f;
};

//==============================================================================
class SoundList;
class Adding;
class PedalList;
class Maker;
class Sheet;

class Page final : public AudioProcessorEditor,
                   public FileDragAndDropTarget,
                   private Timer
{
public:
    explicit Page (Processor& p) : AudioProcessorEditor (p), amp (p), library (p.sounds())
    {
        pages().add (this);
        setOpaque (true);
        setWantsKeyboardFocus (true);
        addMouseListener (&keys::watch(), true);   // (every press on the page, and on what stands on it: the keys' ring goes)
        make();
        setResizable (true, false);
        setResizeLimits (560, 420, 4000, 3000);
        setSize (1120, 740);
        startTimerHz (30);
    }

    ~Page() override;

    Processor& amp;
    Library& library;

    //==========================================================================
    void make();
    void makeRest()
    {
        const auto strip = [this] (const String& id, const String& label, const String& help, bool bipolar) -> Knob*
        {
            auto* r = parameter (amp, id);

            if (r == nullptr)
                return nullptr;   // (a control the engine does not have is not drawn)

            auto* k = owned.add (new Knob (*this, amp, r, Knob::Kind::strip, label, help, 0.0f));
            k->bipolar = bipolar;
            addAndMakeVisible (k);
            return k;
        };

        inputKnob = strip ("input", "INPUT LEVEL", "Turns your " + instrument (amp) + " up or down before the amp. If loud playing stays below the marked zone, turn up "
                                                    + inputOf (amp) + " on your audio interface first. It stays with "
                                                    + whose (amp).upToFirstOccurrenceOf ("'s", false, false) + ": presets do not change it.", true);
        gateKnob = strip ("gate", "GATE", "Silences hiss and hum between notes. Turn it up until the hiss stops when you are not playing.", false);
        outputKnob = strip ("output", "OUTPUT LEVEL", "Sets this amp as loud as the other sounds " + whose (amp).upToFirstOccurrenceOf ("'s", false, false)
                                                      + " uses, so switching does not jump. It stays with them: presets do not change it. To be heard more in the band, use In the Main mix, top right.", true);

        if (auto* t = parameter (amp, "transpose"))   // (a control the engine does not have is not drawn)
        {
            transposer = steppers.add (new Stepper (*this, amp, t));
            addAndMakeVisible (transposer);
        }

        gateSwitch = press ([this] (Graphics& g, Press& b) { drawPill (g, b.getLocalBounds().toFloat().reduced (0.5f), isOn (amp, "gateOn"), true); },
                            [this] { toggle ("gateOn"); });

        // The head's own switch (the owner, 2026-12-17): the toggle in the picture turns the amp on and off. The
        // picture itself shows which way it stands (compose); this is the place to press: a pointing hand and its
        // help while it is pointed at, a ring only while Tab has brought the keys to it (keys, above). Only when the
        // engine has the switch.
        if (parameter (amp, "ampOn") != nullptr)
        {
            ampSwitch = press ([] (Graphics& g, Press& b)
            {
                if (b.keysRing())
                {
                    const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
                    g.setColour (ui::lit.withAlpha (0.9f));
                    g.drawEllipse (r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight()), jmin (r.getWidth(), r.getHeight())), 1.5f);
                }
            }, [this] { toggle ("ampOn"); });
            ampSwitch->setWantsKeyboardFocus (true);
            ampSwitch->setVisible (false);
        }

        // The Doubler (07 A3b; docs/nam-plan.md 5e): one column like the Gate's, Spread the knob and the switch under
        // its read-out. Drawn only when the engine has both (an amp from before it has neither).
        if (parameter (amp, "doubler") != nullptr && parameter (amp, "doublerSpread") != nullptr)
        {
            doublerKnob = strip ("doublerSpread", "DOUBLER", {}, false);
            doublerKnob->spread = true;
            doublerSwitch = press ([this] (Graphics& g, Press& b)
            {
                const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
                drawPill (g, r, isOn (amp, "doubler"), true);

                if (Time::getMillisecondCounter() < doublerNudgeUntil)   // (Spread turned while off: 1 s, 07 A3b)
                {
                    g.setColour (ui::lit);
                    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
                }
            }, [this] { toggle ("doubler"); });
            doublerNote = press ([this] (Graphics& g, Press& b) { drawDoublerNote (g, b); },
                                 [this] { if (pageHost().openHearsThrough != nullptr) later ([this] { pageHost().openHearsThrough (amp); }); });
            doublerNote->setMouseCursor (MouseCursor::PointingHandCursor);
        }

        const StringArray ampNames { "Gain", "Bass", "Middle", "Treble", "Presence", "Volume" };
        const String in = instrument (amp);
        const StringArray ampHelp { "How hard your " + in + " hits the amp. Each amp sound has its own amount of grit: for a much cleaner or much dirtier sound, choose another amp sound.",
                                    "More or less low sound. 5 changes nothing.", "More or less middle sound. 5 changes nothing.",
                                    "More or less high sound. 5 changes nothing.", "The very top of the sound: bite and air. 5 changes nothing.",
                                    "How loud the amp is. It does not change the grit: for that, use Gain." };
        const float dbs[] { 0.0f, 12.0f, 10.0f, 10.0f, 8.0f, 0.0f };

        for (int i = 0; i < 6; ++i)
        {
            auto* k = owned.add (new Knob (*this, amp, parameter (amp, ampNames[i].toLowerCase()), Knob::Kind::film, ampNames[i], ampHelp[i], dbs[i]));
            ampKnobs.add (k);
            addChildComponent (k);
        }

        // the Pedals page's own: Edit pedals (Done), the Undo and Saved pedals... links (A17.3); the board's pedals are
        // made in layoutBoard, as the board has them
        editButton = press ([this] (Graphics& g, Press& b) { drawEditButton (g, b); }, [this] { later ([this] { setEditing (! editing); }); });
        undoLink = press ([this] (Graphics& g, Press& b) { drawLink (g, b, "Undo"); }, [this] { later ([this] { undoNow(); }); });
        savedLink = press ([this] (Graphics& g, Press& b) { drawLink (g, b, "Saved pedals..."); }, [this] { later ([this] { openPedalList (-1); }); });
        undoLink->setHelpWords ("Undo", "Puts the board back as it was, with the pedal's knobs and switch.");
        savedLink->setHelpWords ("Saved pedals", "The band's saved pedals: rename them, change how they look, or delete them.");

        // the page row
        for (int i = 0; i < 3; ++i)
        {
            auto* t = press ([this, i] (Graphics& g, Press& b) { drawTab (g, b, (Processor::View) i); }, [this, i] { show ((Processor::View) i); });
            tabs.add (t);
        }

        tabs[0]->setHelpWords ("Pedals", "The Boost, before the amp. Turning a page changes no sound.");
        tabs[1]->setHelpWords ("Amp", "The amp sound and its knobs. Turning a page changes no sound.");
        tabs[2]->setHelpWords ("Cab", "The cab: an impulse response (IR), a recording of a speaker cabinet through a microphone. Turning a page changes no sound.");

        // the chooser
        previous = press ([this] (Graphics& g, Press& b) { drawArrow (g, b, "<"); }, [this] { step (-1); });
        next = press ([this] (Graphics& g, Press& b) { drawArrow (g, b, ">"); }, [this] { step (1); });
        nameButton = press ([this] (Graphics& g, Press& b) { drawName (g, b); }, [this] { toggleList(); });
        cabSwitch = press ([this] (Graphics& g, Press& b)
        {
            drawPill (g, b.getLocalBounds().toFloat().removeFromLeft (30.0f).withSizeKeepingCentre (30.0f, 16.0f), isOn (amp, "cabOn"), true);
            g.setColour (warm2);
            g.setFont (ui::body());
            g.drawText ("Cab", b.getLocalBounds().withTrimmedLeft (36), Justification::centredLeft);
        }, [this] { toggle ("cabOn"); });

        for (auto* b : { gateSwitch, previous, next, nameButton, cabSwitch })
            b->setVisible (true);

        for (auto* b : { editButton, undoLink, savedLink })
            b->setVisible (false);

    }

    Press* press (std::function<void (Graphics&, Press&)> draw, std::function<void()> click)
    {
        auto* b = presses.add (new Press (*this, std::move (draw), std::move (click)));
        addAndMakeVisible (b);
        return b;
    }

    //==========================================================================
    // what the page shows now

    bool onCab() const      { return amp.view == Processor::View::cab; }
    bool onAmp() const      { return amp.view == Processor::View::amp; }
    bool onPedals() const   { return amp.view == Processor::View::pedals; }
    bool pedalsFill() const { return onPedals() && board::ready(); }   // (the board's floor fills the page: A17.2)

    String headLook() const
    {
        if (const auto s = library.find (amp.ampSound().id); s && s->look.isNotEmpty())
            return s->look;

        return "plain";
    }

    String cabLook() const
    {
        if (const auto s = library.find (amp.cab().id); s && s->look.isNotEmpty())
            return s->look;

        return headLook() == "bass" ? "4x10" : "2x12";
    }

    String plateKey() const
    {
        return onPedals() ? String ("pedals") : onCab() ? "cab_" + cabLook() : "amp_" + headLook() + "_" + cabLook();
    }

    String nameOf (const Processor::Chosen& c) const
    {
        if (const auto s = library.find (c.id))
            return s->name;

        return c.name;
    }

    bool noSounds (bool cabs) const     { return library.sounds (cabs).isEmpty(); }
    bool ampMissing() const             { return amp.ampSound().id.isNotEmpty() && amp.ampSound().missing; }
    bool cabMissing() const             { return amp.cab().id.isNotEmpty() && amp.cab().missing; }

    enum class CardKind { none, noAmp, noCab, missingAmp, missingCab };
    CardKind cardKind() const
    {
        if (onAmp() && ampMissing())                                return CardKind::missingAmp;
        if (onAmp() && amp.ampSound().id.isEmpty() && noSounds (false))   return CardKind::noAmp;
        if (onCab() && cabMissing())                                return CardKind::missingCab;
        if (onCab() && amp.cab().id.isEmpty() && noSounds (true))   return CardKind::noCab;
        return CardKind::none;
    }

    float plateDim() const
    {
        // (no sound yet, or its file missing: drawn at full, the card is warning enough; the owner, 2026-12-14.
        //  Only a cab that is there and switched off is dimmed.)
        if (onCab())  return amp.cab().id.isNotEmpty() && ! cabMissing() && ! isOn (amp, "cabOn") ? 0.4f : 1.0f;
        return 1.0f;
    }

    /** The head's lamp: lit while the amp plays, which is switched on and with an amp sound that is here. */
    bool lampLit() const   { return onAmp() && amp.ampSound().id.isNotEmpty() && ! ampMissing() && ! ampOff(); }

    /** Where the head's toggle is in the plate (the middle of its nut): page.json's "switch", or, for a plate written
        before it had one, 142.3 pixels right of the lamp's middle (art/amp_page.py: LAMP_X and SWITCH_X, the same
        height, on every head). Void when the plate has no lamp either. */
    static var switchAt (const var& plate)
    {
        if (plate["switch"].isArray())
            return plate["switch"];

        if (const auto c = plate["on"]["centre"]; c.isArray())
            return Array<var> { (double) c[0] + 142.3, (double) c[1] };

        return {};
    }

    /** The amp has its switch and it is off (an amp from before the switch is always on). */
    bool ampOff() const   { return parameter (amp, "ampOn") != nullptr && ! isOn (amp, "ampOn"); }

    /** How the head alone is drawn on the Amp page: a little toward the ground while its switch is off (the cab under
        it stays as it is: it still plays). */
    float headDim() const   { return onAmp() && ampOff() ? 0.62f : 1.0f; }

    String signature() const
    {
        return String ((int) amp.view) + "|" + amp.ampSound().id + (ampMissing() ? "!" : "") + "|" + amp.cab().id + (cabMissing() ? "!" : "")
             + "|" + String (library.version()) + "|" + (isOn (amp, "boostOn") ? "b" : "") + (isOn (amp, "cabOn") ? "c" : "") + (isOn (amp, "gateOn") ? "g" : "") + (ampOff() ? "a" : "")
             + "|" + (recording() ? "r" : "") + (amp.noteGone ? "n" : "") + "|" + said + "|" + found + "|" + String (getWidth()) + "x" + String (getHeight())
             + "|" + (onPedals() ? boardWords() : String())
             + "|" + (isOn (amp, "doubler") ? "d" : "") + String ((int) hearing (amp).sides) + (hearing (amp).ownMix ? "o" : "") + (hearing (amp).mainOneOutput ? "m" : "")
             + "|" + whose (amp);
    }

    //==========================================================================
    void show (Processor::View v)
    {
        // (turning a page is silent and free: nothing is marked edited, and it works during a take. A2)
        closeList();

        if (v != Processor::View::pedals && editing)   // (turning the page ends edit mode: A17.3)
            setEditing (false);

        amp.view = v;
        said.clear();   // (what was said was about the page before)
        update (true);
    }

    void toggle (const String& id)
    {
        if (auto* r = parameter (amp, id))
        {
            setValue (*r, r->getValue() > 0.5f ? 0.0f : 1.0f, true);
            said.clear();   // (the line under the picture says what the switch did instead)
            changed (amp);
            update (true);
        }
    }

    void step (int by)
    {
        const auto list = library.sounds (onCab());

        if (list.isEmpty())
            return;

        const auto now = onCab() ? amp.cab().id : amp.ampSound().id;
        auto at = -1;

        for (int i = 0; i < list.size(); ++i)
            if (list.getReference (i).id == now)
                at = i;

        at = at < 0 ? (by > 0 ? 0 : list.size() - 1) : (at + by + list.size()) % list.size();   // (wraps round, A5)
        choose (list.getReference (at).id);
    }

    void choose (const String& id)
    {
        if (onCab()) amp.setCab (id);
        else         amp.setAmpSound (id);

        found.clear();
        changed (amp);
        update (true);
    }

    void toggleList();
    void closeList();
    void closeAdding();
    void startAdding (const Array<File>& files);
    void addAsked()
    {
        if (recording())
            return;

        const auto cabs = onCab();
        chooser = std::make_unique<FileChooser> (cabs ? "Add impulse responses" : "Add amp sounds", File::getSpecialLocation (File::userHomeDirectory), cabs ? "*.wav" : "*.nam");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems,
                              [safe = SafePointer<Page> (this)] (const FileChooser& fc)
        {
            if (safe != nullptr && ! fc.getResults().isEmpty())
                safe->startAdding (fc.getResults());
        });
    }

    void findAsked()
    {
        findMissing (amp, onCab(), [safe = SafePointer<Page> (this)] (const String& s)
        {
            if (safe != nullptr)
            {
                safe->found = s;
                safe->update (true);
            }
        });
    }

    /** Said under the chooser for 4 seconds (A7). */
    void announce (const String& text)
    {
        said = text;
        saidBoard.clear();
        saidUntil = Time::getMillisecondCounter() + 4000;
        update (true);
    }

    //==========================================================================
    // layout

    Rectangle<int> stripArea() const    { return getLocalBounds().removeFromTop (stripHeight); }
    Rectangle<int> coachArea() const    { return { 40, stripHeight - 22, gateX() - 13 - 6 - 40, 16 }; }   // (in the strip, under Input level and Transpose, short of the Gate's switch)

    /** The strip's middle, between the left group (input meter, Input level, Transpose, Gate) and the right group
        (Output level, its meter): the chain and the chooser stand here (the owner, 2026-12-12). */
    // The strip's two groups (the owner, 2026-12-12): at the left, in the order the sound goes, the input meter, Input
    // level, Transpose and the Gate, closed up to 100-point columns so that the chain stands on the page's middle at
    // every window size; at the right Output level and its meter, mirroring Input level and its meter.
    static constexpr int edgeColumn = 70, columnStep = 100;
    int inputX() const          { return edgeColumn; }
    int transposeX() const      { return edgeColumn + columnStep; }
    int gateX() const           { return transposer != nullptr ? edgeColumn + 2 * columnStep : edgeColumn + columnStep; }
    int outputX() const         { return getWidth() - edgeColumn; }
    int doublerX() const        { return outputX() - columnStep; }   // (07 A3: 100 points in from Output level, as the left group's columns)
    int leftGroupEnd() const    { return gateX() + 40; }      // (the Gate's read-out's right edge, with a little air)
    int rightGroupStart() const { return (doublerKnob != nullptr ? doublerX() : outputX()) - 45; }    // (the right group's first label's left edge: DOUBLER's, else OUTPUT LEVEL's)

    Range<int> chainSpan() const
    {
        const auto left = leftGroupEnd();
        const auto right = jmax (left + 200, rightGroupStart());
        const auto centre = getWidth() / 2;

        // Centred on the page's middle, the gear's middle (the owner, 2026-12-12: "needs to be centered"), when the
        // three pages (276 points) fit there between the groups.
        if (chainCentred())
        {
            const auto half = jmin (centre - left - 4, right - centre - 4);
            return { centre - half, centre + half };
        }

        return { left, right };   // (narrower than any window the page is meant for: in the gap, so that nothing overlaps)
    }

    bool chainCentred() const   // (true from 904 points of page: every window the app allows, 1240 x 660 included)
    {
        const auto left = leftGroupEnd();
        const auto right = rightGroupStart();
        const auto centre = getWidth() / 2;
        return centre - 138 >= left + 4 && centre + 138 <= right - 4;
    }

    //==========================================================================
    // The Doubler's words (Design/07 A3b, in the beginner-advocate's words of 2026-12-12)

    String player() const        { return whose (amp).upToFirstOccurrenceOf ("'s", false, false); }
    String stays() const         { return " It stays with " + player() + ": presets do not change it."; }
    String players() const       { return instrument (amp) == "bass" ? String ("bass players") : instrument (amp) + "ists"; }

    String switchHelpName() const   { return isOn (amp, "doubler") ? "Doubler on" : "Doubler off"; }
    String switchHelp() const
    {
        const auto in = instrument (amp);

        if (! isOn (amp, "doubler"))
            return "Makes your " + in + " sound like two " + players() + " playing the same part, one on each side, as if you recorded it twice. "
                   "What you play stays on time on the left; the copy on the right is a moment behind. Click to turn it on." + stays();

        return "What you play is on the left, on time; a copy a moment behind is on the right. Its pan is not used while it is doubled. "
               "Click to turn it off. A doubled " + in + " can seem a little quieter because it is spread out. That is normal."
             + (hearing (amp).mainOneOutput ? " The Main mix plays from one output, so the room hears the plain " + in + "." : String());
    }

    String spreadHelp() const
    {
        return String (isOn (amp, "doubler") ? "" : "The Doubler is off: turn it on with the switch under this knob. ")
             + "How far behind the copy plays: 5 ms is tight, like two players locked together; 20 ms is loose, like two separate takes. "
               "Set high, fast playing can sound like each note is played twice: turn it down if it does. The two " + instrument (amp)
             + "s stay fully apart, one on each side. Double-click: 6 ms." + stays();
    }

    /** The line at the strip's bottom right while the Doubler is on and its player's mix plays from one output. */
    bool doublerNoteShown() const
    {
        return doublerKnob != nullptr && isOn (amp, "doubler") && hearing (amp).sides == PageHost::Hearing::Sides::oneOutput;
    }
    String doublerNoteWords() const   { return player() + " can't hear the Doubler: one output"; }
    String doublerNoteMenu() const    { return hearing (amp).ownMix ? "Hears through" : "Output"; }
    String doublerNoteLong() const    { return doublerNoteWords() + String::fromUTF8 (" \xc2\xb7 see ") + doublerNoteMenu(); }
    static String doublerNoteShort()  { return "Doubler not heard: one output"; }
    String doublerNoteHelp() const
    {
        const auto who = player(), in = instrument (amp);

        if (hearing (amp).ownMix)
            return who + " can't hear the Doubler. " + who + "'s mix plays from one output, so " + who + " hears the plain " + in + ", as with the Doubler off. "
                   "Bandmates whose mix plays from a pair of outputs (left and right) hear both " + in + "s. To hear it yourself, your headphones must be "
                   "plugged into two outputs, left and right: then choose that pair on " + who + "'s Output page. Click: " + who + "'s Output page.";

        return who + " can't hear the Doubler. The Main mix plays from one output, so it plays the plain " + in + ", as with the Doubler off. "
               "To hear it, the room's speakers must be plugged into two outputs: then choose that pair on the Main mix tab's Output page. Click: the Main mix's Output page.";
    }

    /** The note's room: right-aligned, ending at the output meter. It may reach left of the right group, by up to 90
        points, where the chooser's row leaves room (so that "· see Hears through" fits); never closer than 12 points
        to the chooser, its arrows or the Cab switch. */
    Rectangle<int> doublerNoteArea() const
    {
        const auto right = stripArea().getRight() - 28;   // (6 points short of the output meter's bar: outMeter is placed later in layout)
        auto left = rightGroupStart() - 90;

        for (auto* b : { previous, next, nameButton, cabSwitch, editButton })
            if (b != nullptr && b->isVisible())
                left = jmax (left, b->getRight() + 12);

        left = jmin (left, rightGroupStart());
        return { left, stripArea().getY() + 92, jmax (0, right - left), 16 };
    }

    /** What the note draws (07 A3b; the reviewer's D7 pass): the sentence and "· see Hears through" where there is room,
        each up to 15 % narrower; else the sentence alone within the right group; else the short form. */
    String doublerNoteFitted() const
    {
        const auto all = (float) doublerNoteArea().getWidth();
        const auto group = (float) (doublerNoteArea().getRight() - rightGroupStart());
        const auto width = [] (const String& t) { return GlyphArrangement::getStringWidth (ui::small(), t) * 0.85f; };

        if (width (doublerNoteLong()) <= all)     return doublerNoteLong();
        if (width (doublerNoteWords()) <= group)  return doublerNoteWords();
        return doublerNoteShort();
    }

    void drawDoublerNote (Graphics& g, Press& b)
    {
        // the coaching line's grey (nothing is broken, 07 A3b), and a link: underlined while pointed at, a click opens
        // the player's mix on the Mixes tab with Hears through open, as "No headphones chosen" on a Stage marker does
        const auto text = doublerNoteFitted();
        const auto colour = readable (b.isMouseOver() ? warm1 : warm2, b.getBounds());
        g.setColour (colour);
        g.setFont (ui::small());
        g.drawFittedText (text, b.getLocalBounds(), Justification::centredRight, 1, 0.85f);

        if (b.isMouseOver())
        {
            const auto w = jmin ((float) b.getWidth(), GlyphArrangement::getStringWidth (ui::small(), text));
            g.fillRect ((float) b.getWidth() - w, (float) b.getHeight() - 2.0f, w, 1.0f);
        }
    }

    /** What the meter asks for, under the strip's left end, until loud playing has reached the green. */
    String coachWords() const
    {
        const auto now = Time::getMillisecondCounter();

        if (now - inZoneAt < 10000 && inZoneAt != 0)   return {};
        if (heardAt == 0 || now - heardAt > 3000)       return "Play something: the bar should move.";
        return "Play loud: the bar should reach the green.";
    }
    Rectangle<int> rowArea() const      { const auto s = chainSpan(); return { s.getStart(), 2, s.getLength(), rowHeight }; }
    Rectangle<int> chooserArea() const  { const auto s = chainSpan(); return { s.getStart(), 2 + rowHeight + 4, s.getLength(), chooserHeight }; }

    Rectangle<int> pictureArea() const   // (under the strip, and under the line beneath it on the Amp and Cab pages)
    {
        return getLocalBounds().withTrimmedTop (stripHeight + (onPedals() ? 0 : 22));
    }

    void resized() override
    {
        if (card != nullptr)   // (not while it is being made)
            update (true);
    }

    void update (bool force)
    {
        const auto now = signature();

        if (! force && now == lastSignature)
            return;

        lastSignature = now;
        layout();
        composed = {};
        repaint();
    }

    void layout();
    void compose (float k);

    /** The line under the Amp page's chooser: what was just said, the cab's reminder, or the one-time line (A4, A6, A7). */
    String ampLine() const
    {
        if (said.isNotEmpty())   return said;

        if (ampOff())   // (the head's switch: what is heard now, before anything about the sound that is not playing)
            return "Amp off: the " + instrument (amp) + " goes straight to the cab. Click the switch on the amp to turn it on.";

        // (the one-time line first, so a player's first amp sound shows it even with no cab yet: the chain says No cab)
        if (amp.ampSound().id.isNotEmpty() && ! ampMissing() && ! amp.noteGone)
            return "This amp sound is a recording of one amp at one setting. Gain and the tone knobs work on top of it.";

        if (amp.ampSound().id.isNotEmpty() && ! ampMissing() && amp.cab().id.isEmpty() && isOn (amp, "cabOn") && noSounds (true))
            return "Add an impulse response (.wav) too: without one most amp sounds sound thin.";

        if (amp.ampSound().id.isEmpty() && ! noSounds (false))
            return "No amp sound chosen: you hear the " + instrument (amp) + " as it comes in, through the tone knobs.";

        return {};
    }

    /** The colour of the page's surface behind an area (as composed), and a text colour that reads on it at 4.5:1 or
        better (WCAG): the colour wanted if it does, else the nearest lighter or darker one that does. */
    Colour behind (Rectangle<int> area) const
    {
        if (! composed.isValid())
            return edges.average;

        const auto k = (float) composed.getWidth() / (float) jmax (1, getWidth());
        float r = 0, gr = 0, b = 0;
        int n = 0;

        for (int i = 0; i < 5; ++i)
            for (int j = 0; j < 3; ++j)
            {
                const auto x = jlimit (0, composed.getWidth() - 1, roundToInt ((area.getX() + area.getWidth() * (i + 0.5f) / 5.0f) * k));
                const auto y = jlimit (0, composed.getHeight() - 1, roundToInt ((area.getY() + area.getHeight() * (j + 0.5f) / 3.0f) * k));
                const auto c = composed.getPixelAt (x, y);
                r += c.getFloatRed(); gr += c.getFloatGreen(); b += c.getFloatBlue(); ++n;
            }

        return Colour::fromFloatRGBA (r / n, gr / n, b / n, 1.0f);
    }

    static float luminance (Colour c)
    {
        const auto lin = [] (float v) { return v <= 0.03928f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * lin (c.getFloatRed()) + 0.7152f * lin (c.getFloatGreen()) + 0.0722f * lin (c.getFloatBlue());
    }

    static float contrast (Colour a, Colour b)
    {
        const auto x = luminance (a), y = luminance (b);
        return (jmax (x, y) + 0.05f) / (jmin (x, y) + 0.05f);
    }

    Colour readable (Colour wanted, Rectangle<int> area) const
    {
        const auto bg = behind (area);

        if (contrast (wanted, bg) >= 4.5f)
            return wanted;

        const auto light = luminance (bg) < 0.18f;   // (lighter text on a dark ground, darker on a light one)

        for (float t = 0.1f; t <= 1.0f; t += 0.1f)
        {
            const auto c = wanted.interpolatedWith (light ? Colour (0xfffffaf0) : Colour (0xff120e0a), t);

            if (contrast (c, bg) >= 4.5f)
                return c;
        }

        return light ? Colour (0xfffffaf0) : Colour (0xff120e0a);
    }

    //==========================================================================
    void paint (Graphics& g) override;
    void paintOverChildren (Graphics& g) override;
    void paintStrip (Graphics& g);
    void drawTab (Graphics& g, Press& b, Processor::View v);
    void drawArrow (Graphics& g, Press& b, const String& which);
    void drawName (Graphics& g, Press& b);

    void timerCallback() override
    {
        // meters: the amp's peaks since last time, held and let fall
        const auto in = amp.readInputPeak (Processor::PeakReader::page), out = amp.readOutputPeak (Processor::PeakReader::page);
        const auto now = Time::getMillisecondCounter();
        inLevel = jmax (in, inLevel * 0.85f);
        outLevel = jmax (out, outLevel * 0.85f);

        if (in > inHold || now > inHoldUntil)   { inHold = in; inHoldUntil = now + 1500; }
        if (out > outHold || now > outHoldUntil) { outHold = out; outHoldUntil = now + 1500; }
        const auto inDb = Decibels::gainToDecibels (in, -100.0f);
        // (red only at clipping, the top of the scale; the red mark holds 3 s, and a click on the meter clears it: A3)
        if (inDb >= clipDb)                                                         inRedUntil = now + 3000;
        if (Decibels::gainToDecibels (out, -100.0f) >= clipDb)                      outRedUntil = now + 3000;
        if (inDb > -60.0f)       heardAt = now;
        if (inDb >= zoneLowDb)   inZoneAt = now;

        // The meter is captioned by what it shows, the interface's input (the knob beside it does not move it)
        const auto red = now < inRedUntil;
        inMeter.setHelpWords (inputOf (amp), red ? "Too loud: it reached the top. Turn down " + inputOf (amp) + " on your audio interface. Click to clear the red mark."
                                                 : "How loud " + inputOf (amp) + " arrives from your audio interface. Turn up " + inputOf (amp) + " on the interface until loud playing reaches the green marks.");
        outMeter.setHelpWords ("Output level", now < outRedUntil ? "It reached the top: turn down Output level. Click to clear the red mark."
                                                                  : "How loud this amp leaves, after everything on its three pages.");

        if (inputKnob != nullptr)
            inputKnob->instead = now - inputTurnedAt < 4000 && now - inZoneAt > 3000
                               ? "This knob does not move the meter. The meter shows " + inputOf (amp) + " as your audio interface sends it: turn up " + inputOf (amp) + " on the interface first."
                               : String();

        repaint (stripArea().removeFromLeft (40));
        repaint (stripArea().removeFromRight (40));
        repaint (coachArea());

        if (said.isNotEmpty() && now > saidUntil)
            said.clear();

        for (auto* k : owned)
            k->refresh();

        for (auto* k : boardKnobs)
            k->refresh();

        // "X was deleted from the saved pedals." goes once a preset or the board changes (the beginner-advocate)
        if (said.isNotEmpty() && saidBoard.isNotEmpty() && saidBoard != boardKey())
        {
            said.clear();
            saidBoard.clear();
            repaint();
        }

        // a knob pointed at or turned: its name and value in the line under its pedal ("Drive 6.5"; the words printed
        // on the pedal are small at the art's size)
        {
            auto index = -1;
            String words;

            for (auto* k : boardKnobs)
                if (k->isVisible() && (k->isMouseOverOrDragging() || k == pointedForTest))
                {
                    index = (int) k->getProperties()["pedal"];
                    const auto kind = k->getProperties()["kind"].toString();
                    words = kind.substring (0, 1).toUpperCase() + kind.substring (1) + " " + String (k->value(), 1);
                }

            if (index != knobOver || words != knobOverWords)
            {
                knobOver = index;
                knobOverWords = words;
                repaint();
            }
        }

        // a take that starts ends edit mode at once, a drag goes back, an open list of saved pedals closes (A17.3)
        if (recording() && (editing || pedalList != nullptr))
        {
            dragFrom = dragTo = dragOver = -1; dragImage = {}; dragHole = {};
            closePedalList();
            setEditing (false);
        }

        if (undo && now > undo->until)    { undo.reset(); update (true); }
        if (saidId.isNotEmpty() && now > saidUnderUntil)   { saidId.clear(); saidText.clear(); update (true); }

        if (transposer != nullptr)
            transposer->refresh();

        if (doublerKnob != nullptr)
        {
            doublerKnob->help = spreadHelp();

            if (doublerNudgeUntil != 0 && now >= doublerNudgeUntil)
            {
                doublerNudgeUntil = 0;
                doublerSwitch->repaint();
            }
        }

        if (++ticks % 6 == 0)
            update (false);
    }

    //==========================================================================
    // dropping files (A7)
    bool isInterestedInFileDrag (const StringArray&) override   { return ! recording() || onPedals(); }
    void fileDragEnter (const StringArray& files, int, int) override   { dragWords = onPedals() && board::ready() ? pedalDropWords (files) : dropWords (files); repaint(); }
    void fileDragExit (const StringArray&) override                     { dragWords.clear(); repaint(); }
    void filesDropped (const StringArray& files, int, int) override
    {
        dragWords.clear();

        if (onPedals() && board::ready())   // (on the Pedals page a .nam is a pedal: A17.4)
        {
            const auto words = pedalDropWords (files);

            if (! words.startsWith ("Drop"))
                announce (words);
            else
            {
                setEditing (true);
                startMaker (File (files[0]));
            }

            repaint();
            return;
        }

        Array<File> usable;
        String refused;

        for (auto& f : files)
        {
            const File file (f);

            if (file.hasFileExtension ("nam") || file.hasFileExtension ("wav"))   usable.add (file);
            else if (file.hasFileExtension ("zip"))                             refused = zipSentence;
            else if (refused.isEmpty())                                         refused = onlySentence;
        }

        if (! usable.isEmpty())
            startAdding (usable);
        else if (refused.isNotEmpty())
            announce (refused);

        repaint();
    }

    String pedalDropWords (const StringArray& files) const
    {
        if (recording())                                    return "Not while recording: press Stop first.";
        if (files.size() > 1)                               return "One pedal at a time: drop one .nam file.";
        if (! File (files[0]).hasFileExtension ("nam"))     return File (files[0]).hasFileExtension ("zip") ? String (zipSentence) : String ("Only a .nam file can be added here as a pedal.");
        if (amp.board().size() >= pedalPlaces + 1)          return "The board is full: take a pedal off first.";
        return "Drop to add " + File (files[0]).getFileNameWithoutExtension() + " as a pedal";
    }

    static String dropWords (const StringArray& files)
    {
        int sounds = 0, cabs = 0;
        auto zip = false;

        for (auto& f : files)
        {
            const File file (f);
            sounds += file.hasFileExtension ("nam") ? 1 : 0;
            cabs += file.hasFileExtension ("wav") ? 1 : 0;
            zip = zip || file.hasFileExtension ("zip");
        }

        if (sounds + cabs == 0)
            return zip ? zipSentence : onlySentence;

        return "Drop to add " + (sounds > 0 ? plural (sounds, "amp sound", "amp sounds") : String())
             + (sounds > 0 && cabs > 0 ? " and " : "") + (cabs > 0 ? plural (cabs, "cab", "cabs") : String());
    }

    //==========================================================================
    bool keyPressed (const KeyPress& k) override
    {
        // with the page focused, Left and Right turn pages, and so do 1, 2 and 3 (A3)
        const auto at = (int) amp.view;

        if (k.getKeyCode() == KeyPress::leftKey)    { show ((Processor::View) jmax (0, at - 1)); return true; }
        if (k.getKeyCode() == KeyPress::rightKey)   { show ((Processor::View) jmin (2, at + 1)); return true; }
        if (k.getKeyCode() >= '1' && k.getKeyCode() <= '3' && ! k.getModifiers().isAnyModifierKeyDown())   { show ((Processor::View) (k.getKeyCode() - '1')); return true; }
        if (k == KeyPress::escapeKey && list != nullptr)   { closeList(); return true; }

        if (onPedals() && board::ready())   // (E, and Escape or Return to end; Cmd Z undoes a take off or a move: A17.3)
        {
            if (CharacterFunctions::toUpperCase ((juce_wchar) k.getKeyCode()) == 'E' && ! k.getModifiers().isAnyModifierKeyDown() && ! recording())   { setEditing (! editing); return true; }
            if (editing && (k == KeyPress::escapeKey || k == KeyPress::returnKey))   { setEditing (false); return true; }
            if (k == KeyPress ('z', ModifierKeys::commandModifier, 0) && undo)   { undoNow(); return true; }
        }

        return false;
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.eventComponent == &inMeter)    { inRedUntil = 0;  repaint (inMeter.getBounds().expanded (4)); return; }
        if (e.eventComponent == &outMeter)   { outRedUntil = 0; repaint (outMeter.getBounds().expanded (4)); return; }
        closeList();
        grabKeyboardFocus();
    }

    //==========================================================================
    // The board (Design/07 A17): the Boost and the band's own pedals, left to right as the sound goes

    struct Spot
    {
        int index = -1;                       // (its place in the board; -1: the outline that adds one)
        Processor::BoardEntry entry;
        board::PedalArt art;
        bool drawn = false, missing = false, unreadable = false, noRoom = false;
        Rectangle<float> body;                // (page points: the paint's box)
        String name;
    };

    Array<Spot> spots() const;
    board::PedalArt artOf (const Processor::BoardEntry& e, float x) const;
    static RangedAudioParameter* paramOf (const Processor::BoardEntry& e, const String& kind);
    static bool pedalOn (const Processor::BoardEntry& e)   { return e.on != nullptr && e.on->getValue() > 0.5f; }
    static String pedalName (const Processor::BoardEntry& e)   { return e.boost ? String ("Boost") : e.pedal ? e.pedal->look.name : e.name; }
    String boardWords() const;
    StringArray boardIds() const;
    String playerWord() const   { return whose (amp).upToFirstOccurrenceOf ("'s", false, false); }
    Rectangle<float> bodyAt (float x) const;
    float linesY() const;

    void later (std::function<void()> f)
    {
        MessageManager::callAsync ([safe = SafePointer<Page> (this), task = std::move (f)] { if (safe != nullptr) task(); });
    }

    void setEditing (bool on);
    bool changeBoard (const StringArray& ids, const String& undoWords, const String& pedalId = {});
    void movePedal (int index, int by);
    void takeOff (int index);
    void undoNow();
    void putOn (const String& id);
    /** Three of the band's own pedals on the board and the Boost off it: only the Boost fits (the engine's rule). */
    bool onlyBoostFits() const
    {
        const auto ids = boardIds();
        return ! ids.contains (boostId) && ids.size() >= pedalPlaces;
    }
    void tellUnder (const String& id, const String& text)   { saidId = id; saidText = text; saidUnderUntil = Time::getMillisecondCounter() + 4000; update (true); }
    void pedalMenu (int index);
    void openPedalList (int fromOutline);
    void closePedalList();
    void addPedalAsked();
    void startMaker (const File& file);
    void openMakerFor (const String& id);
    void openMakerBack (const Processor::BoardEntry& e, const File& file);
    void closeMaker();
    void openDeleteSheet (const String& id);
    void closeSheet();
    void findPedal (int index, const File& chosen = {});
    void findSavedPedal (const String& id, const File& chosen = {});   // (a saved pedal whose copy is damaged or gone: the same file again)
    Rectangle<float> dropBar() const;
    String dropWords() const;
    void dragMove (int index, Point<float> at, Point<float> grab);
    void dragEnd();
    void layoutBoard();
    void paintBoard (Graphics& g);
    void drawEditButton (Graphics& g, Press& b);
    void drawLink (Graphics& g, Press& b, const String& words);
    void drawFootswitch (Graphics& g, Press& b, int layout);
    var describeBoard() const;
    String testBoard (const StringArray& w);
    Image boardImage();

    bool editing = false;
    struct Kept { StringArray ids; std::map<String, std::array<float, 6>> values; String words; uint32 until = 0; };
    std::optional<Kept> undo;
    String saidId, saidText;          // (a few words under one pedal for 4 s)
    String saidBoard;                 // (the board and preset when "X was deleted..." was said: it goes when they change)
    int knobOver = -1;
    Component* pointedForTest = nullptr;   // (the test copy's "board pointat": a knob taken as pointed at)                // (the pedal whose knob is pointed at or turned, and its words: "Drive 6.5")
    String knobOverWords;
    /** How far under the pedals' line the edit arrows stand: one row for the whole board, below Find the file...,
        Take it off and Try again when any pedal has them (the beginner-advocate: aligned with the neighbours'). */
    float arrowsRowY() const
    {
        for (auto& e : amp.board())
            if (e.state != Processor::BoardEntry::State::playing && e.state != Processor::BoardEntry::State::loading)
                return 60.0f;
        return 36.0f;
    }
    String boardKey() const   { return boardIds().joinIntoString (",") + "|" + amp.presetName(); }
    uint32 saidUnderUntil = 0;
    OwnedArray<Knob> boardKnobs;
    OwnedArray<Press> boardPresses;
    OwnedArray<Component> bodies;
    String partsKey, boardPictureKey;
    Image boardPicture;
    int dragFrom = -1, dragTo = -1;
    Point<float> dragAt, dragGrab;
    Image dragImage, dragHole;          // (the pedal as picked up; the floor where it stood, without it)
    Rectangle<int> dragHoleAt;          // (in floor pixels)
    int dragOver = -1;                  // (the pedal it is held over)
    std::unique_ptr<PedalList> pedalList;
    std::unique_ptr<Maker> maker;
    std::unique_ptr<Sheet> sheet;
    std::unique_ptr<FileChooser> pedalChooser;

    var describe() const;
    String test (const StringArray& w);

    //==========================================================================
    class Card;

    OwnedArray<Knob> owned;
    OwnedArray<Press> presses;
    Array<Knob*> ampKnobs;
    Knob* inputKnob = nullptr;
    Knob* gateKnob = nullptr;
    Knob* outputKnob = nullptr;
    Knob* doublerKnob = nullptr;     // Spread (`doublerSpread`), in the right group before Output level (07 A3b)
    Press* doublerSwitch = nullptr;  // the Doubler (`doubler`), under Spread's read-out
    Press* doublerNote = nullptr;    // "Yash can't hear the Doubler: one output", the strip's bottom right
    uint32 doublerNudgeUntil = 0;
    OwnedArray<Stepper> steppers;
    Stepper* transposer = nullptr;
    Press* gateSwitch = nullptr;
    Press* editButton = nullptr;
    Press* undoLink = nullptr;
    Press* savedLink = nullptr;
    Press* previous = nullptr;
    Press* next = nullptr;
    Press* nameButton = nullptr;
    Press* cabSwitch = nullptr;
    Press* ampSwitch = nullptr;      // the toggle drawn on the head (`ampOn`): the picture is the switch, this is where it is pressed
    Array<Press*> tabs;
    Control inMeter { *this }, outMeter { *this }, lamp { *this };
    std::unique_ptr<Card> card;
    std::unique_ptr<SoundList> list;
    std::unique_ptr<Adding> adding;
    std::unique_ptr<FileChooser> chooser;

    Placement placed;
    Edges edges;
    Backdrop backdrop;
    String backdropKey;
    Image composed;
    float composedScale = 0.0f;   // (the screen pixels per point `composed` was made for)
    String lastSignature, said, found, dragWords;
    uint32 saidUntil = 0;
    float inLevel = 0, outLevel = 0, inHold = 0, outHold = 0;
    uint32 inHoldUntil = 0, outHoldUntil = 0, inRedUntil = 0, outRedUntil = 0, inputTurnedAt = 0, heardAt = 0, inZoneAt = 0;
    int ticks = 0;
    Rectangle<int> lineArea;   // the line under the cab's picture, or under the chooser
};

bool Knob::isGate() const   { return param != nullptr && param->getParameterID() == "gate"; }

void Knob::touched()
{
    turnedAt = Time::getMillisecondCounter();

    if (this == page.inputKnob)
        page.inputTurnedAt = Time::getMillisecondCounter();

    // Spread turned while the Doubler is off: the switch under it lights its outline for 1 s, so the reason nothing
    // changes is in view (07 A3b, advocate N2)
    if (this == page.doublerKnob && ! isOn (amp, "doubler"))
    {
        page.doublerNudgeUntil = Time::getMillisecondCounter() + 1000;
        page.doublerSwitch->repaint();
    }

    // the one-time line under the chooser goes as soon as a knob is touched, and does not come back for this player (A4)
    if (! amp.noteGone)
    {
        amp.noteGone = true;
        page.repaint();
    }
}

//==============================================================================
/*  The empty and missing cards (A6, A9): between the chooser and the gear, so the knobs stay in view. App chrome. */
class Page::Card final : public Component
{
public:
    explicit Card (Page& p) : page (p)
    {
        for (auto* b : { &first, &second })
        {
            addChildComponent (b);
            b->setWantsKeyboardFocus (false);
        }

        ui::setStyle (first, "primary");
        first.onClick = [this] { if (kind == CardKind::noAmp || kind == CardKind::noCab) page.addAsked(); else page.findAsked(); };
        second.onClick = [this] { page.toggleList(); };
        addChildComponent (cabLink);
        cabLink.onClick = [this] { page.show (Processor::View::cab); };
    }

    void set (CardKind k)
    {
        kind = k;
        auto& a = page.amp;
        const auto missingName = page.nameOf (k == CardKind::missingCab ? a.cab() : a.ampSound());

        switch (k)
        {
            case CardKind::noAmp:
                title = "No amp sound yet";
                text = "An amp sound is a small file (.nam) made by recording a real amp. Add yours here. (If it came as a .zip, open it first.)";
                linkLead = "Most amp sounds also need an impulse response (.wav): ";
                linkWords = "add one on the Cab page";
                first.setButtonText ("Add amp sounds...");
                aside = "or drop .nam files on this page";
                foot = "Until then you hear the " + instrument (a) + " as it comes in, through the tone knobs.";
                break;
            case CardKind::noCab:
                linkLead.clear(); linkWords.clear();
                title = "No impulse response yet";
                text = "An impulse response (IR) is a small file (.wav) made by recording a real speaker cabinet through a microphone. Most amp sounds need one: without it they sound thin and fizzy.";
                first.setButtonText ("Add impulse responses...");
                aside = "or drop .wav files on this page";
                foot.clear();
                break;
            case CardKind::missingAmp:
                linkLead.clear(); linkWords.clear();
                title = whose (a) + " is silent";
                text = "The amp sound " + missingName + " is not on this computer.";
                first.setButtonText ("Find the file...");
                second.setButtonText ("Choose another sound");
                aside.clear();
                foot = page.found;
                break;
            case CardKind::missingCab:
                linkLead.clear(); linkWords.clear();
                title = "The impulse response " + missingName + " is not on this computer";
                text = "Playing without its impulse response until it is found.";
                first.setButtonText ("Find the file...");
                second.setButtonText ("Choose another impulse response");
                aside.clear();
                foot = page.found;
                break;
            case CardKind::none:
                break;
        }

        const auto adds = k == CardKind::noAmp || k == CardKind::noCab;
        first.setEnabled (! (adds && recording()));
        first.setTooltip (adds && recording() ? "Not while recording: press Stop first." : String());
        first.setVisible (true);
        second.setVisible (! adds);
        cabLink.setVisible (linkWords.isNotEmpty());
        cabLink.setButtonText (linkWords);
        resized();
        repaint();
    }

    int heightFor (int width) const
    {
        const auto inner = (float) width - 40.0f;
        auto h = 16 + 24;
        AttributedString s;
        s.append (text, ui::body(), ui::text2);
        TextLayout t;
        t.createLayout (s, inner);
        h += (int) std::ceil (t.getHeight()) + (linkWords.isNotEmpty() ? 22 : 0) + 12 + 30 + (foot.isNotEmpty() ? 26 : 0) + 14;
        return h;
    }

    void resized() override
    {
        AttributedString s;
        s.append (text, ui::body(), ui::text2);
        TextLayout t;
        t.createLayout (s, (float) getWidth() - 40.0f);
        const auto textBottom = 16 + 24 + (int) std::ceil (t.getHeight());
        const auto leadW = GlyphArrangement::getStringWidthInt (ui::body(), linkLead);
        cabLink.setBounds (20 + leadW, textBottom + 2, GlyphArrangement::getStringWidthInt (ui::body(), linkWords) + 4, 20);
        const auto y = textBottom + (linkWords.isNotEmpty() ? 22 : 0) + 12;
        const auto w1 = jmax (140, GlyphArrangement::getStringWidthInt (ui::strong(), first.getButtonText()) + 28);
        first.setBounds (20, y, w1, 30);
        second.setBounds (20 + w1 + 10, y, jmax (160, GlyphArrangement::getStringWidthInt (ui::strong(), second.getButtonText()) + 28), 30);
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (r.translated (0, 6).reduced (2), 8.0f);
        g.setColour (ui::bg2);
        g.fillRoundedRectangle (r.reduced (1), ui::cornerLarge * 2);
        g.setColour (ui::lineDark);
        g.drawRoundedRectangle (r.reduced (1), ui::cornerLarge * 2, 1.0f);

        g.setColour (kind == CardKind::missingAmp ? ui::warn : ui::text1);
        g.setFont (ui::font (15.0f, ui::Weight::bold));
        g.drawText (title, 20, 14, getWidth() - 40, 22, Justification::centredLeft);

        AttributedString s;
        s.append (text, ui::body(), ui::text2);
        s.setLineSpacing (3.0f);
        TextLayout t;
        t.createLayout (s, (float) getWidth() - 40.0f);
        t.draw (g, { 20.0f, 40.0f, (float) getWidth() - 40.0f, t.getHeight() });

        if (linkLead.isNotEmpty())
        {
            g.setColour (ui::text2);
            g.setFont (ui::body());
            g.drawText (linkLead, 20, cabLink.getY(), cabLink.getX() - 20, cabLink.getHeight(), Justification::centredLeft);
        }

        if (aside.isNotEmpty())
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (aside, first.getRight() + 12, first.getY(), getWidth() - first.getRight() - 30, first.getHeight(), Justification::centredLeft);
        }

        if (foot.isNotEmpty())
        {
            g.setColour (kind == CardKind::missingAmp && page.found.isNotEmpty() ? ui::warn : ui::text3);
            g.setFont (ui::small());
            g.drawText (foot, 20, first.getBottom() + 8, getWidth() - 40, 18, Justification::centredLeft);
        }
    }

    Page& page;
    CardKind kind = CardKind::none;
    String title, text, aside, foot, linkLead, linkWords;
    TextButton first, second;

    /** A few words drawn as a link (underlined, the page's link colour): turns to the Cab page. */
    struct Link final : public Button
    {
        Link() : Button ("link") { setMouseCursor (MouseCursor::PointingHandCursor); }
        void paintButton (Graphics& g, bool over, bool) override
        {
            g.setColour (over ? ui::text1 : ui::text2);
            g.setFont (ui::body());
            g.drawText (getButtonText(), getLocalBounds().withTrimmedRight (4), Justification::centredLeft);
            g.fillRect (0, getHeight() - 3, getWidth() - 4, 1);
        }
    } cabLink;
};

//==============================================================================
/*  The list of amp sounds or cabs (A5): our own popover under the chooser, 320 wide. One click chooses and the list
    stays open; Up and Down choose too; Escape, Return or a click outside closes it. App chrome. */
class SoundList final : public Component
{
public:
    SoundList (Page& p, bool c) : page (p), cabs (c)
    {
        setWantsKeyboardFocus (true);
        addAndMakeVisible (more);
        more.setButtonText (String::fromUTF8 ("\xe2\x80\xa6"));
        more.setWantsKeyboardFocus (false);
        ui::setStyle (more, "flat");
        more.setTooltip ("Rename, or how it looks");
        more.onClick = [this] { showMenu (hover); };
        more.setVisible (false);
        refill();
    }

    void refill()
    {
        sounds = page.library.sounds (cabs);
        setSize (listWidth, top + rowH * sounds.size() + (sounds.isEmpty() ? 0 : 9) + 34 + 6);
        repaint();
    }

    String chosen() const   { return cabs ? page.amp.cab().id : page.amp.ampSound().id; }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0, 6).reduced (2), 8.0f);
        g.setColour (ui::bg3);
        g.fillRoundedRectangle (r.reduced (1), 5.0f);
        g.setColour (ui::lineDark);
        g.drawRoundedRectangle (r.reduced (1), 5.0f, 1.0f);

        g.setFont (ui::small());
        g.setColour (ui::text3);
        g.drawText (cabs ? "Cabs" : "Amp sounds", 12, 6, 120, 20, Justification::centredLeft);
        g.drawText ("Every player can use these.", 120, 6, getWidth() - 132, 20, Justification::centredRight);

        for (int i = 0; i < sounds.size(); ++i)
        {
            const auto row = rowArea (i);
            const auto& s = sounds.getReference (i);

            if (s.id == chosen())
            {
                g.setColour (ui::selFill);
                g.fillRect (row);
            }
            else if (i == hover)
            {
                g.setColour (ui::bg4);
                g.fillRect (row);
            }

            const auto look = s.look.isNotEmpty() ? s.look : (cabs ? String ("2x12") : String ("plain"));
            const auto thumb = Art::get().image (Art::get().small ((cabs ? "cab_" : "head_") + look)["list"].toString());

            if (thumb.isValid())
                g.drawImage (thumb, Rectangle<float> (44, 30).withPosition (12.0f, (float) row.getY() + 5.0f), RectanglePlacement::centred);

            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (s.name, 66, row.getY(), getWidth() - 66 - 60, row.getHeight(), Justification::centredLeft);

            if (s.id == chosen())
                g.drawText (String::fromUTF8 ("\xe2\x9c\x93"), getWidth() - 30, row.getY(), 18, row.getHeight(), Justification::centred);
        }

        const auto foot = footArea();

        if (! sounds.isEmpty())
        {
            g.setColour (ui::lineSoft);
            g.fillRect (0, foot.getY() - 5, getWidth(), 1);
        }

        g.setColour (recording() ? ui::textOff : (overAdd ? ui::text1 : ui::text2));
        g.setFont (ui::body());
        g.drawText (cabs ? "+ Add impulse responses..." : "+ Add amp sounds...", foot.withTrimmedLeft (12), Justification::centredLeft);
    }

    Rectangle<int> rowArea (int i) const   { return { 0, top + i * rowH, getWidth(), rowH }; }
    Rectangle<int> footArea() const        { return { 0, top + rowH * sounds.size() + (sounds.isEmpty() ? 0 : 9), getWidth(), 34 }; }

    int rowAt (Point<int> p) const
    {
        for (int i = 0; i < sounds.size(); ++i)
            if (rowArea (i).contains (p))
                return i;

        return -1;
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto now = rowAt (e.getPosition());
        overAdd = footArea().contains (e.getPosition());

        if (now != hover)
        {
            hover = now;
            more.setVisible (hover >= 0);

            if (hover >= 0)
                more.setBounds (rowArea (hover).removeFromRight (56).withTrimmedRight (30).withSizeKeepingCentre (26, 22));
        }

        repaint();
    }

    void mouseExit (const MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()))
        {
            hover = -1;
            more.setVisible (false);
            overAdd = false;
            repaint();
        }
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showMenu (rowAt (e.getPosition()));
            return;
        }

        if (const auto i = rowAt (e.getPosition()); i >= 0)
            choose (i);
        else if (footArea().contains (e.getPosition()))
            add();
    }

    void choose (int i)
    {
        if (! isPositiveAndBelow (i, sounds.size()))
            return;

        page.choose (sounds.getReference (i).id);
        repaint();
    }

    void add()
    {
        if (recording())
            return;

        page.closeList();   // (deletes this)
        if (auto* safe = &page; safe != nullptr) safe->addAsked();
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey || k == KeyPress::returnKey)   { page.closeList(); return true; }

        if (k.getKeyCode() == KeyPress::upKey || k.getKeyCode() == KeyPress::downKey)
        {
            auto at = -1;

            for (int i = 0; i < sounds.size(); ++i)
                if (sounds.getReference (i).id == chosen())
                    at = i;

            choose (jlimit (0, sounds.size() - 1, at + (k.getKeyCode() == KeyPress::upKey ? -1 : 1)));
            return true;
        }

        return false;
    }

    void showMenu (int i)
    {
        if (! isPositiveAndBelow (i, sounds.size()))
            return;

        const auto s = sounds.getReference (i);
        PopupMenu looks;
        const auto all = cabs ? cabLooks() : headLooks();

        for (int j = 0; j < all.size(); ++j)
        {
            PopupMenu::Item item (lookWords (all[j]));
            item.itemID = 10 + j;
            item.isTicked = (s.look.isNotEmpty() ? s.look : all[cabs ? 1 : 0]) == all[j];
            auto thumb = Art::get().image (Art::get().small ((cabs ? "cab_" : "head_") + all[j])["list"].toString());

            if (thumb.isValid())
            {
                auto d = std::make_unique<DrawableImage>();
                d->setImage (thumb);
                item.image = std::move (d);
            }

            looks.addItem (std::move (item));
        }

        PopupMenu menu;
        menu.addItem (1, "Rename...");
        menu.addSubMenu ("How this sound looks (picture only)", looks);   // (never read as Gear's How it looks: Design/03-stage.md V15)
        menu.showMenuAsync (PopupMenu::Options(), [safe = SafePointer<SoundList> (this), s, all] (int chosen)
        {
            if (safe == nullptr || chosen <= 0)
                return;

            if (chosen == 1)                safe->rename (s);
            else if (chosen >= 10)          { safe->page.library.setLook (s.id, all[chosen - 10]); safe->refill(); safe->page.update (true); }
        });
    }

    void rename (const Sound& s)
    {
        auto* w = new AlertWindow ("Rename " + s.name, "The band's name for this " + String (s.cab ? "cab" : "amp sound") + ". Every player sees it.", MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", s.name);
        w->addButton ("Rename", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<SoundList> (this), w, id = s.id] (int result)
        {
            if (safe != nullptr && result == 1)
            {
                safe->page.library.rename (id, w->getTextEditorContents ("name"));
                safe->refill();
                safe->page.update (true);
            }
        }), true);
    }

    Page& page;
    bool cabs;
    Array<Sound> sounds;
    int hover = -1;
    bool overAdd = false;
    TextButton more;
    static constexpr int top = 32, rowH = 40;
};

void Page::toggleList()
{
    if (list != nullptr)
        return closeList();

    list = std::make_unique<SoundList> (*this, onCab());
    addAndMakeVisible (*list);
    const auto c = chooserArea();
    list->setTopLeftPosition (jlimit (4, jmax (4, getWidth() - listWidth - 4), nameButton->getX() + nameButton->getWidth() / 2 - listWidth / 2), c.getBottom() - 4);
    list->toFront (true);
    list->grabKeyboardFocus();
}

void Page::closeList()
{
    if (list != nullptr)
    {
        // (deleted after the call it may be inside has returned)
        auto* going = list.release();
        going->setVisible (false);
        MessageManager::callAsync ([going] { delete going; });
    }
}

//==============================================================================
/*  The adding panel (A7): one row per file, each checked on the amp's loader thread with nothing added yet; the name
    ready to change; for an amp sound (or a cab) the picture that will stand for it. Add adds the ready ones. */
class Adding final : public Component
{
public:
    struct Row final : public Component
    {
        Row (Adding& a, const File& f) : owner (a), file (f), cab (f.hasFileExtension ("wav"))
        {
            addAndMakeVisible (name);
            name.setText (f.getFileNameWithoutExtension(), false);
            name.setFont (ui::body());
            name.onTextChange = [this] { owner.recount(); };
            look = cab ? "2x12" : "plain";

            for (auto& l : (cab ? cabLooks() : headLooks()))
            {
                auto* b = looks.add (new LookButton (*this, l));
                addAndMakeVisible (b);
            }
        }

        struct LookButton final : public Component
        {
            LookButton (Row& r, const String& l) : row (r), look (l)   { setMouseCursor (MouseCursor::PointingHandCursor); setHelpText(); }
            void setHelpText()   { getProperties().set (ui::helpNameId, lookWords (look)); getProperties().set (ui::helpTextId, "How this sound looks here and in the room. A player's own amp picture in Gear comes first. It changes no sound."); }
            void paint (Graphics& g) override
            {
                const auto thumb = Art::get().image (Art::get().small ((row.cab ? "cab_" : "head_") + look)["list"].toString());
                const auto r = getLocalBounds().toFloat().reduced (2.0f);

                if (thumb.isValid())   g.drawImage (thumb, r, RectanglePlacement::centred);
                else                   { g.setColour (ui::bg4); g.fillRect (r); g.setColour (ui::text2); g.setFont (ui::small()); g.drawText (lookWords (look), r, Justification::centred); }

                if (row.look == look)
                {
                    g.setColour (ui::sel);
                    g.drawRect (getLocalBounds().toFloat(), 2.0f);
                }
            }
            void mouseUp (const MouseEvent&) override   { row.look = look; row.repaint(); for (auto* b : row.looks) b->repaint(); }
            Row& row;
            String look;
        };

        bool ready() const       { return state == State::ready; }
        enum class State { checking, ready, refused, already };

        void resized() override
        {
            name.setBounds (0, 6, getWidth() - 110, 26);
            name.setVisible (state == State::ready || state == State::checking);   // (refused, or already here: its name is plain text)

            for (int i = 0; i < looks.size(); ++i)
                looks[i]->setBounds (180 + i * 58, 40, 54, 38);

            for (auto* b : looks)
                b->setVisible (state == State::ready);
        }

        int heightWanted() const
        {
            if (state == State::refused || state == State::already)
                return 40 + 18 * lines() + 8;

            return state == State::ready ? 86 : 40;
        }

        int lines() const
        {
            AttributedString s;
            s.append (sentence, ui::small(), ui::warn);
            TextLayout t;
            t.createLayout (s, (float) getWidth());
            return jmax (1, t.getNumLines());
        }

        void paint (Graphics& g) override
        {
            g.setColour (ui::lineSoft);
            g.fillRect (0, 0, getWidth(), 1);
            g.setFont (ui::body());
            if (! name.isVisible())
            {
                g.setColour (ui::text2);
                g.setFont (ui::body());
                g.drawText (name.getText(), 0, 6, getWidth() - 110, 26, Justification::centredLeft);
            }

            g.setFont (ui::body());
            g.setColour (state == State::ready ? ui::ok : state == State::refused ? ui::warn : ui::text3);
            g.drawText (state == State::checking ? "Checking..." : state == State::ready ? "Ready" : state == State::already ? "Already here" : "Not added",
                        getWidth() - 100, 6, 100, 26, Justification::centredRight);

            if (state == State::ready)
            {
                g.setColour (ui::text3);
                g.setFont (ui::small());
                g.drawFittedText ("How this sound looks (picture only)", 0, 40, 176, 38, Justification::centredLeft, 2, 1.0f);
            }
            else if (state != State::checking)
            {
                AttributedString s;
                s.append (sentence, ui::small(), state == State::refused ? ui::warn : ui::text2);
                TextLayout t;
                t.createLayout (s, (float) getWidth());
                t.draw (g, { 0.0f, 38.0f, (float) getWidth(), t.getHeight() });
            }
        }

        Adding& owner;
        File file;
        bool cab;
        TextEditor name;
        String look, sentence, knownId, knownName;
        State state = State::checking;
        OwnedArray<LookButton> looks;
    };

    Adding (Page& p) : page (p)
    {
        addAndMakeVisible (port);
        port.setViewedComponent (&rows, false);
        port.setScrollBarsShown (true, false);
        addAndMakeVisible (cancel);
        addAndMakeVisible (add);
        cancel.setButtonText ("Cancel");
        ui::setStyle (add, "primary");
        cancel.onClick = [this] { page.closeAdding(); };
        add.onClick = [this] { addNow(); };
    }

    void addFiles (const Array<File>& files)
    {
        for (auto& f : files)
        {
            auto* row = list.add (new Row (*this, f));
            rows.addAndMakeVisible (row);
            page.library.check (f, f.getFileNameWithoutExtension(), [safe = SafePointer<Row> (row), this, weak = SafePointer<Adding> (this)] (Added a)
            {
                if (weak == nullptr || safe == nullptr)
                    return;

                auto& r = *safe;

                if (! a.ok)
                {
                    r.state = Row::State::refused;
                    r.sentence = a.error;
                }
                else if (const auto known = page.library.find (a.sound.id))
                {
                    r.state = Row::State::already;
                    r.knownId = known->id;
                    r.knownName = known->name;
                    r.sentence = "The band has this sound already, as " + known->name + ".";
                }
                else
                {
                    r.state = Row::State::ready;
                }

                recount();
            });
        }

        recount();
    }

    void recount()
    {
        auto ready = 0, sounds = 0, cabs = 0;

        for (auto* r : list)
        {
            ready += r->ready() ? 1 : 0;
            (r->cab ? cabs : sounds) += 1;
        }

        title = String ("Add ") + (sounds > 0 ? "amp sounds" : "") + (sounds > 0 && cabs > 0 ? " and " : "") + (cabs > 0 ? "impulse responses" : "");   // (the button carries the count)
        const Row* only = list.size() == 1 ? list.getFirst() : nullptr;

        if (ready == 0 && only != nullptr && only->state == Row::State::already)
        {
            add.setButtonText ("Choose " + only->knownName);
            add.setEnabled (true);
        }
        else
        {
            // (counts only the ready ones; grey until one is ready: A7)
            add.setButtonText (ready == 0 ? String ("Add") : "Add " + plural (ready, "sound", "sounds"));
            add.setEnabled (ready > 0);
        }

        for (auto* r : list)
        {
            r->resized();
            r->repaint();
        }

        resized();
        repaint();
    }

    Rectangle<int> box() const
    {
        auto h = 56;

        for (auto* r : list)
            h += r->heightWanted();

        h = jmin (h + 30 + 52 + (gearNote().isNotEmpty() ? noteHeight : 0), getHeight() - 40);
        return Rectangle<int> (panelWidth, h).withCentre (getLocalBounds().getCentre());
    }

    void resized() override
    {
        const auto b = box();
        auto y = 0;

        for (auto* r : list)
        {
            r->setBounds (0, y, panelWidth - 40 - 10, r->heightWanted());
            y += r->heightWanted();
        }

        rows.setSize (panelWidth - 40 - 10, y);
        port.setBounds (b.getX() + 20, b.getY() + 50, panelWidth - 30, b.getHeight() - 50 - 82 - (gearNote().isNotEmpty() ? noteHeight : 0));
        add.setBounds (b.getRight() - 20 - 150, b.getBottom() - 46, 150, 28);
        cancel.setBounds (add.getX() - 10 - 90, b.getBottom() - 46, 90, 28);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Colours::black.withAlpha (0.55f));
        const auto b = box().toFloat();
        g.setColour (ui::bg2);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (ui::lineDark);
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        g.setColour (ui::text1);
        g.setFont (ui::font (15.0f, ui::Weight::bold));
        g.drawText (title, b.withHeight (46).reduced (20, 0).toNearestInt(), Justification::centredLeft);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("Live Room keeps its own copy, so the sound stays if you move or delete your file.",
                    Rectangle<float> (b.getX() + 20, b.getBottom() - 78, b.getWidth() - 40, 24).toNearestInt(), Justification::centredLeft);

        if (const auto note = gearNote(); note.isNotEmpty())   // (the player chose their own amp picture in Gear: V15)
            g.drawText (note, Rectangle<float> (b.getX() + 20, b.getBottom() - 82 - (float) noteHeight + 2, b.getWidth() - 40, (float) noteHeight).toNearestInt(), Justification::centredLeft);
    }

    /** "Yash's amp picture is chosen in Gear, so the room shows that.": the room does not show these looks for them. */
    String gearNote() const   { return pageHost().gearLook != nullptr ? pageHost().gearLook (page.amp) : String(); }
    static constexpr int noteHeight = 18;

    void mouseDown (const MouseEvent&) override {}

    void addNow()
    {
        Array<Row*> ready;

        for (auto* r : list)
            if (r->ready())
                ready.add (r);

        auto& a = page.amp;
        auto& p = page;

        if (ready.isEmpty())
        {
            if (list.size() == 1 && list[0]->state == Row::State::already)
            {
                const auto id = list[0]->knownId;
                const auto cab = list[0]->cab;
                p.closeAdding();
                if (cab) a.setCab (id); else a.setAmpSound (id);
                changed (a);
                p.update (true);
            }

            return;
        }

        // Each ready one is added (checked again on the loader thread, and copied). The first amp sound added plays
        // for this player at once, as does the first cab; the others join the list.
        struct Tally { int waiting = 0, added = 0; String firstAmp, firstCab, firstName; };
        auto tally = std::make_shared<Tally>();
        tally->waiting = ready.size();
        auto& library = p.library;
        auto safe = SafePointer<Page> (&p);
        auto* processor = &a;

        for (auto* r : ready)
        {
            const auto look = r->look;
            library.add (r->file, r->name.getText().trim(), [tally, look, safe, processor, &library] (Added added)
            {
                if (added.ok)
                {
                    library.setLook (added.sound.id, look);
                    ++tally->added;

                    if (! added.sound.cab && tally->firstAmp.isEmpty())      { tally->firstAmp = added.sound.id; if (tally->firstName.isEmpty()) tally->firstName = added.sound.name; }
                    else if (added.sound.cab && tally->firstCab.isEmpty())   { tally->firstCab = added.sound.id; if (tally->firstName.isEmpty()) tally->firstName = added.sound.name; }
                }

                if (--tally->waiting > 0 || safe == nullptr)
                    return;

                if (tally->firstAmp.isNotEmpty())   processor->setAmpSound (tally->firstAmp);
                if (tally->firstCab.isNotEmpty())   processor->setCab (tally->firstCab);

                changed (*processor);
                const auto more = tally->added - 1;
                safe->announce (whose (*processor) + " now plays through " + tally->firstName + "."
                                + (more > 0 ? " " + plural (more, "more sound was", "more sounds were") + " added to the list." : String()));
            });
        }

        p.closeAdding();
    }

    Page& page;
    OwnedArray<Row> list;
    Component rows;
    Viewport port;
    TextButton cancel, add;
    String title;
};

void Page::closeAdding()
{
    if (adding != nullptr)
    {
        auto* going = adding.release();   // (deleted after the click it may be inside has returned)
        going->setVisible (false);
        MessageManager::callAsync ([going] { delete going; });
    }
}

//==============================================================================
/*  The board (Design/07 A17). What a player sees and does on the Pedals page: the pedals as the board has them, each
    with its own knobs, footswitch and light; Edit pedals; the outline that adds one; the band's saved pedals; the
    maker of a new pedal; a missing pedal; one the computer has no room for; deleting a saved pedal. */

namespace
{
const char* const takeSentence = "Not while recording: press Stop first.";

String limitSentence (const String& name, bool onBoard)
{
    return name + (onBoard ? " is not playing:" : " cannot go on the board:")
         + " this computer is at its limit for the whole band's amp sounds and pedals. Take a pedal off any player's board, then press Try again."
           " Or use a smaller version of this pedal (often called lite, feather or nano).";
}

/** The maker's short lines for the four knobs, one line each beside the ticks (the beginner-advocate, 2026-12-12). */
String makerKnobLine (const String& kind)
{
    if (kind == "drive")   return "How hard your guitar hits it. 5 is as recorded.";
    if (kind == "tone")    return "Brighter or darker. At 5 it sounds as recorded.";
    if (kind == "blend")   return "0 is your clean guitar only, 10 the pedal only.";
    return "Always there. How loud it is when it is on.";
}

/** The four knobs' help lines (A17.2), fixed because their words are. */
String knobHelp (const String& kind)
{
    if (kind == "drive")   return "How hard your guitar hits the pedal. At 5 it sounds as recorded.";
    if (kind == "tone")    return "Brighter or darker. At 5 it sounds as recorded.";
    if (kind == "blend")   return "Mixes the pedal with your clean guitar. 0 is clean only, 10 is the pedal only.";
    if (kind == "level")   return "How loud the pedal is when it is on. At 5 it is as loud as recorded.";
    if (kind == "tight")   return "Takes the boom out before the amp, for a tighter sound with lots of gain.";
    return {};
}

String knobWord (const String& kind)   { return kind.substring (0, 1).toUpperCase() + kind.substring (1); }

/** What is wrong with a name for a pedal, in a sentence (A17.5): empty when nothing is. */
String nameProblem (Library& library, const String& wanted, const String& except)
{
    const auto name = wanted.trim();

    if (name.isEmpty())                       return "Give the pedal a name.";
    if (board::nameFits (name) < 0.7f)        return "Too long to print on the pedal: shorten it.";
    if (name.equalsIgnoreCase ("Boost"))      return "The band has a pedal called Boost. Choose another name.";

    for (auto& p : library.pedals())
        if (p.id != except && p.look.name.trim().equalsIgnoreCase (name))
            return "The band has a pedal called " + p.look.name + ". Choose another name.";

    return {};
}

/** A list of names, cut after six: "A, B and C", "A, B, C, D, E, F and 4 more". */
String nameList (const StringArray& names)
{
    if (names.size() <= 1)
        return names.joinIntoString ({});

    if (names.size() > 6)
    {
        StringArray first;
        for (int i = 0; i < 6; ++i) first.add (names[i]);
        return first.joinIntoString (", ") + " and " + String (names.size() - 6) + " more";
    }

    StringArray head (names);
    head.remove (head.size() - 1);
    return head.joinIntoString (", ") + " and " + names[names.size() - 1];
}

/** A small picture of a pedal (the list's rows: 44 x 30), drawn from the same layers, kept once made. */
Image smallPedal (const board::PedalArt& art)
{
    static std::map<String, Image> kept;
    const auto key = art.key();

    if (auto f = kept.find (key); f != kept.end())
        return f->second;

    auto big = board::alone (art, 12);
    Image small (Image::RGB, 88, 60, true);
    {
        Graphics g (small);
        g.fillAll (Colour (0xff2a221b));
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (big, small.getBounds().toFloat(), RectanglePlacement::centred);
    }

    if (kept.size() > 64)
        kept.clear();

    return kept.emplace (key, small).first->second;
}

/** The look of a saved pedal as the board draws it, at rest (its knobs where a new pedal's start: A17.5). */
board::PedalArt restArt (const PedalLook& look, bool on)
{
    board::PedalArt p;
    StringArray had { "level" };
    if (look.drive) had.add ("drive");
    if (look.tone)  had.add ("tone");
    if (look.blend) had.add ("blend");
    p.layout = had.size();
    p.kinds = board::positionsFor (had, p.layout);
    p.paint = look.paint;
    p.cap = board::capStrip (look.knobStyle);
    p.light = board::table()["lights"][Identifier (look.light.isNotEmpty() ? look.light : String ("green"))].isArray() ? look.light : String ("green");
    p.name = look.name;
    p.on = on;

    for (auto& k : p.kinds)
        p.values.add (k == "blend" ? 10.0f : 5.0f);

    return p;
}
} // namespace

//==============================================================================
/*  A pedal's body on the board (A17.3): what a drag takes hold of, the right-click menu, and the keyboard's focus for
    Option-arrows and Delete. Its knobs and footswitch stand over it. */
class PedalBody final : public Control
{
public:
    PedalBody (Page& p, int i) : Control (p), index (i)   { setWantsKeyboardFocus (true); }

    void mouseDown (const MouseEvent& e) override
    {
        grabKeyboardFocus();
        grab = e.position;
        dragging = false;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! page.editing || recording())
            return;

        if (! dragging && e.getDistanceFromDragStart() < 5)
            return;

        dragging = true;
        page.dragMove (index, e.getEventRelativeTo (&page).position, grab);
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())   { page.pedalMenu (index); return; }
        if (dragging)               { dragging = false; page.dragEnd(); }
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (! page.editing)
            return false;

        if (k.getModifiers().isAltDown() && (k.getKeyCode() == KeyPress::leftKey || k.getKeyCode() == KeyPress::rightKey))
        {
            page.movePedal (index, k.getKeyCode() == KeyPress::leftKey ? -1 : 1);
            return true;
        }

        if (k.getKeyCode() == KeyPress::deleteKey || k.getKeyCode() == KeyPress::backspaceKey)
        {
            page.takeOff (index);
            return true;
        }

        return false;
    }

    void paint (Graphics& g) override
    {
        if (keysRing())
        {
            g.setColour (ui::lit.withAlpha (0.9f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 1.5f);
        }
    }

    int index;
    Point<float> grab;
    bool dragging = false;
};

//==============================================================================
/*  The band's saved pedals (A17.4, A17.7): our own popover, 340 wide, from the outline (or Saved pedals...). One click
    puts a pedal on the board; a row that cannot be chosen says why; "..." renames, changes how it looks, deletes. */
class PedalList final : public Component
{
public:
    PedalList (Page& p, bool placing) : page (p), place (placing)
    {
        setWantsKeyboardFocus (true);
        addChildComponent (more);
        more.setButtonText (String::fromUTF8 ("\xe2\x80\xa6"));
        more.setWantsKeyboardFocus (false);
        ui::setStyle (more, "flat");
        more.setTooltip ("Rename, change how it looks, or delete");
        more.onClick = [this] { showMenu (hover); };
        addChildComponent (field);
        field.setFont (ui::body());
        field.onReturnKey = [this] { finishRename (true); };
        field.onEscapeKey = [this] { finishRename (false); };
        refill();
    }

    struct Row
    {
        String id, name, reason, help;
        bool boost = false, enabled = true;
        board::PedalArt art;
    };

    static constexpr int width = 340, top = 32, rowH = 40;

    bool noOwn() const   { return page.library.pedals().isEmpty(); }
    int noOwnHeight() const   { return noOwn() ? 52 : 0; }

    void refill()
    {
        rows.clear();
        const auto ids = page.boardIds();
        const auto full = ids.size() >= pedalPlaces + 1;
        const auto ownOn = ids.size() - (ids.contains (boostId) ? 1 : 0);   // (a board holds the Boost and three more)

        Row b;
        b.id = boostId;
        b.name = "Boost";
        b.boost = true;
        Processor::BoardEntry be;
        be.boost = true;
        b.art = page.artOf (be, 1120.0f);
        b.art.values = { 5.0f, 5.0f };
        b.art.on = true;

        if (ids.contains (boostId))
        {
            b.enabled = false;
            b.reason = "Built in" + dot + "on the board";
            b.help = "The Boost is on the board already: a pedal can be on a board once.";
        }
        else
            b.reason = "Built in";

        rows.add (b);

        for (auto& pd : page.library.pedals())
        {
            Row r;
            r.id = pd.id;
            r.name = pd.look.name;
            r.art = restArt (pd.look, true);

            if (! page.library.pedalFile (pd.id).existsAsFile())
            {
                r.enabled = false;
                r.reason = "File gone";
                r.help = pd.look.name + "'s file is gone from this computer. Find the file to use it again.";
            }
            else if (ids.contains (pd.id))
            {
                r.enabled = false;
                r.reason = "On the board";
                r.help = pd.look.name + " is on the board already: a pedal can be on a board once.";
            }
            else if (place && ! full)
            {
                const auto a = page.amp.canAdd (pd.id);

                if (! a.ok)
                {
                    r.enabled = false;
                    r.reason = a.needs > 0.0 ? String ("Computer at its limit") : ownOn >= pedalPlaces ? String ("Three added already") : a.error;
                    r.help = a.needs > 0.0 ? limitSentence (pd.look.name, false)
                           : ownOn >= pedalPlaces ? pd.look.name + " can't go on: a board holds the Boost and three more pedals, and three are on it. Take one off first, or put the Boost back."
                                                  : a.error;
                }
            }

            rows.add (r);
        }

        setSize (width, top + rowH * rows.size() + noOwnHeight() + 9 + 40 + 4);
        repaint();
    }

    Rectangle<int> rowArea (int i) const   { return { 0, top + i * rowH, getWidth(), rowH }; }
    Rectangle<int> footArea() const        { return { 0, top + rowH * rows.size() + noOwnHeight() + 9, getWidth(), 40 }; }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (0, 6).reduced (2), 8.0f);
        g.setColour (ui::bg3);
        g.fillRoundedRectangle (r.reduced (1), 5.0f);
        g.setColour (ui::lineDark);
        g.drawRoundedRectangle (r.reduced (1), 5.0f, 1.0f);

        g.setFont (ui::small());
        g.setColour (ui::text3);
        g.drawText ("Saved pedals", 12, 6, 140, 20, Justification::centredLeft);
        g.drawText ("Every player can use these.", 140, 6, getWidth() - 152, 20, Justification::centredRight);

        for (int i = 0; i < rows.size(); ++i)
        {
            const auto row = rowArea (i);
            const auto& each = rows.getReference (i);

            if (i == hover && each.enabled)
            {
                g.setColour (ui::bg4);
                g.fillRect (row);
            }

            const auto alpha = each.enabled ? 1.0f : 0.45f;
            g.setOpacity (alpha);
            g.drawImage (smallPedal (each.art), Rectangle<float> (44, 30).withPosition (12.0f, (float) row.getY() + 5.0f), RectanglePlacement::centred);
            g.setOpacity (1.0f);

            if (renaming == i)
                continue;

            g.setColour (ui::text1.withAlpha (alpha));
            g.setFont (ui::body());
            g.drawText (each.name, 66, row.getY(), getWidth() - 66 - 150, row.getHeight(), Justification::centredLeft);

            if (each.reason.isNotEmpty() && ! (i == hover && more.isVisible()))
            {
                g.setColour (ui::text3);
                g.setFont (ui::small());
                g.drawFittedText (each.reason, getWidth() - 160, row.getY(), 148, row.getHeight(), Justification::centredRight, 2, 0.9f);
            }
        }

        const auto foot = footArea();

        if (noOwn())
        {
            AttributedString s;
            s.append ("The band has no pedals of its own yet. A pedal file (.nam) is a recording of a real pedal, made the same way as an amp sound.", ui::small(), ui::text3);
            TextLayout t;
            t.createLayout (s, (float) getWidth() - 24.0f);
            t.draw (g, { 12.0f, (float) (top + rowH * rows.size() + 6), (float) getWidth() - 24.0f, 46.0f });
        }

        g.setColour (ui::lineSoft);
        g.fillRect (0, foot.getY() - 5, getWidth(), 1);
        g.setColour (recording() ? ui::textOff : (overAdd ? ui::text1 : ui::text2));
        g.setFont (ui::body());
        g.drawText ("+ Add a pedal file...", foot.withTrimmedLeft (12).withHeight (22), Justification::centredLeft);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("(.nam, a recording of a real pedal)", foot.withTrimmedLeft (12).withTrimmedTop (20).withHeight (16), Justification::centredLeft);
    }

    int rowAt (Point<int> p) const
    {
        for (int i = 0; i < rows.size(); ++i)
            if (rowArea (i).contains (p))
                return i;

        return -1;
    }

    void setHover (int now)
    {
        hover = now;
        const auto withMenu = isPositiveAndBelow (hover, rows.size()) && ! rows.getReference (hover).boost && renaming < 0;
        more.setVisible (withMenu);

        if (withMenu)
            more.setBounds (rowArea (hover).removeFromRight (44).withSizeKeepingCentre (26, 22));

        repaint();
    }

    void mouseMove (const MouseEvent& e) override
    {
        overAdd = footArea().contains (e.getPosition());
        if (const auto now = rowAt (e.getPosition()); now != hover) setHover (now);
        else repaint();
    }

    void mouseExit (const MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()))
        {
            overAdd = false;
            setHover (-1);
        }
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showMenu (rowAt (e.getPosition()));
            return;
        }

        if (const auto i = rowAt (e.getPosition()); i >= 0)   choose (i);
        else if (footArea().contains (e.getPosition()))       add();
    }

    void choose (int i)
    {
        if (! isPositiveAndBelow (i, rows.size()))
            return;

        const auto r = rows.getReference (i);

        if (! r.enabled)                                   { page.announce (r.help); return; }
        if (! place || page.boardIds().size() >= pedalPlaces + 1)   { page.announce ("The board is full: take a pedal off to add another."); return; }
        if (recording())                                   { page.announce (takeSentence); return; }

        page.later ([p = &page, id = r.id] { p->closePedalList(); p->putOn (id); });
    }

    void add()
    {
        if (recording())
        {
            page.announce (takeSentence);
            return;
        }

        page.later ([p = &page] { p->addPedalAsked(); });
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey)   { page.later ([p = &page] { p->closePedalList(); }); return true; }
        if (k == KeyPress::returnKey)   { choose (hover); return true; }

        if (k.getKeyCode() == KeyPress::upKey || k.getKeyCode() == KeyPress::downKey)
        {
            setHover (jlimit (0, rows.size() - 1, hover + (k.getKeyCode() == KeyPress::upKey ? -1 : 1)));
            return true;
        }

        return false;
    }

    void showMenu (int i)
    {
        if (! isPositiveAndBelow (i, rows.size()) || rows.getReference (i).boost)
            return;

        const auto r = rows.getReference (i);
        PopupMenu menu;
        menu.addItem (1, "Rename...");
        menu.addItem (2, "Change how it looks...");

        if (r.reason == "File gone")
            menu.addItem (4, "Find the file...", ! recording());

        menu.addSeparator();
        menu.addItem (3, "Delete from saved pedals...", ! recording());
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&more), [safe = SafePointer<PedalList> (this), i, id = r.id] (int chosen)
        {
            if (safe == nullptr || chosen <= 0)
                return;

            auto& p = safe->page;
            if (chosen == 1)        safe->startRename (i);
            else if (chosen == 2)   p.later ([pp = &p, id] { pp->closePedalList(); pp->openMakerFor (id); });
            else if (chosen == 3)   p.later ([pp = &p, id] { pp->closePedalList(); pp->openDeleteSheet (id); });
            else if (chosen == 4)   p.later ([pp = &p, id] { pp->closePedalList(); pp->findSavedPedal (id); });
        });
    }

    void startRename (int i)
    {
        renaming = i;
        more.setVisible (false);
        field.setText (rows.getReference (i).name, false);
        field.setBounds (62, rowArea (i).getY() + 7, getWidth() - 62 - 12, 26);
        field.setVisible (true);
        field.grabKeyboardFocus();
        field.selectAll();
        repaint();
    }

    /** Return keeps the name (with the maker's two checks: too long to print, a name already used), Escape leaves it. */
    String finishRename (bool keep)
    {
        if (! isPositiveAndBelow (renaming, rows.size()))
            return {};

        const auto id = rows.getReference (renaming).id;

        if (keep)
        {
            const auto problem = nameProblem (page.library, field.getText(), id);

            if (problem.isNotEmpty())
            {
                page.announce (problem);
                return problem;
            }

            if (auto pd = page.library.findPedal (id))
            {
                auto look = pd->look;
                look.name = field.getText().trim();
                page.library.updatePedal (id, look);
            }
        }

        renaming = -1;
        field.setVisible (false);
        grabKeyboardFocus();
        refill();
        page.update (true);
        return {};
    }

    Page& page;
    bool place;
    Array<Row> rows;
    int hover = -1, renaming = -1;
    bool overAdd = false;
    TextButton more;
    TextEditor field;
};

//==============================================================================
/*  The maker (A17.5, A17.7, A17.8): the checks of a pedal file, then its name, knobs, paint, knob colour and light,
    with the pedal drawn as it will look. Also "Change Green Drive" (no file) and "Green Drive is back" (found). */
class Maker final : public Component
{
public:
    enum class Mode { file, change, back };
    enum class Stage { checking, refused, already, looksAmp, make, saving };

    /** A small segmented choice: a word, lit when chosen. */
    struct Choice final : public Component
    {
        Choice (Maker& m, const String& w, const String& v, bool forLight) : maker (m), words (w), value (v), isLight (forLight)
        {
            setMouseCursor (MouseCursor::PointingHandCursor);
            setWantsKeyboardFocus (false);
        }
        void paint (Graphics& g) override
        {
            const auto chosen = (isLight ? maker.light : maker.cap) == value;
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (chosen ? ui::lit : ui::bg4);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (chosen ? ui::textOnLit : (enabled ? ui::text1 : ui::textOff));
            g.setFont (ui::small());
            g.drawText (words, r, Justification::centred);
        }
        void mouseUp (const MouseEvent&) override
        {
            if (! enabled) return;
            (isLight ? maker.light : maker.cap) = value;
            maker.changedLook();
        }
        Maker& maker;
        String words, value;
        bool isLight, enabled = true;
    };

    /** A paint, as it will look: a crop of the paint's light in that colour (A17.5). */
    struct Swatch final : public Component
    {
        Swatch (Maker& m, const var& p) : maker (m), entry (p)
        {
            setMouseCursor (MouseCursor::PointingHandCursor);
            getProperties().set (ui::helpNameId, p["name"].toString());
            getProperties().set (ui::helpTextId, "The pedal's paint. Its name and knob words are printed in the colour that reads on it.");
            board::PedalArt a;
            a.layout = 1;
            a.paint = p["id"].toString();
            a.words = false;
            a.print = false;
            const auto big = board::compose ({ a }, Rectangle<int> (967, 890, 56, 56), false);
            look = big;
        }
        void paint (Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (3.0f);
            g.saveState();
            Path round;
            round.addEllipse (r);
            g.reduceClipRegion (round);
            g.drawImage (look, r);
            g.restoreState();
            g.setColour (Colours::black.withAlpha (0.5f));
            g.drawEllipse (r, 1.0f);

            if (maker.paintId == entry["id"].toString())
            {
                g.setColour (ui::lit);
                g.drawEllipse (getLocalBounds().toFloat().reduced (1.0f), 2.0f);
            }
        }
        void mouseUp (const MouseEvent&) override   { maker.paintId = entry["id"].toString(); maker.changedLook(); }
        Maker& maker;
        var entry;
        Image look;
    };

    /** The pedal as it will look on the board, on a patch of the same floor: its footswitch can be clicked to see the light. */
    struct Preview final : public Component
    {
        explicit Preview (Maker& m) : maker (m)
        {
            setMouseCursor (MouseCursor::PointingHandCursor);
            getProperties().set (ui::helpNameId, "As it will look on the board");
            getProperties().set (ui::helpTextId, "Click its footswitch to see the light. Nothing is playing yet.");
        }
        void paint (Graphics& g) override
        {
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.drawImage (picture, getLocalBounds().toFloat(), RectanglePlacement::centred);
        }
        void mouseUp (const MouseEvent& e) override
        {
            // (the footswitch: plate pixels 1039 to 1201 across, 1010 to 1165 down, in a patch from (918, 539))
            const auto k = (float) getWidth() / (float) jmax (1, picture.getWidth());
            const auto fs = Rectangle<float> ((1039 - 918) * k, (1010 - 539) * k, 162 * k, 155 * k);

            if (fs.contains (e.position))
            {
                maker.previewOn = ! maker.previewOn;
                maker.changedLook();
            }
        }
        Maker& maker;
        Image picture;
    };

    Maker (Page& p, Mode m) : page (p), mode (m), preview (*this)
    {
        setWantsKeyboardFocus (true);
        addChildComponent (preview);
        addChildComponent (nameField);
        nameField.setFont (ui::body());
        nameField.setTitle ("Name");
        nameField.onTextChange = [this] { changedLook(); };
        nameField.onReturnKey = [this] { save(); };
        nameField.onEscapeKey = [this] { page.later ([pp = &page] { pp->closeMaker(); }); };

        const StringArray kinds { "drive", "tone", "blend", "level" };

        for (auto& k : kinds)
        {
            auto* t = ticks.add (new ToggleButton (knobWord (k)));
            t->setWantsKeyboardFocus (false);
            t->onClick = [this] { changedLook(); };
            addChildComponent (t);
        }

        ticks[3]->setToggleState (true, dontSendNotification);
        ticks[3]->setClickingTogglesState (false);   // (Level is always there, drawn ticked at full strength: A17.5)
        ticks[3]->setTooltip ("Always there. How loud it is when it is on.");

        const auto paints = board::table()["paints"];

        for (int i = 0; i < paints.size(); ++i)
            addChildComponent (swatches.add (new Swatch (*this, paints[i])));

        for (auto& c : { std::pair<String, String> { "Black", "black" }, { "Cream", "cream" }, { "Metal", "metal" } })
            if (Art::get().knobStyle (board::capStrip (c.second)).isObject())
                addChildComponent (caps.add (new Choice (*this, c.first, c.second, false)));

        // (Green and Blue: the art has no white light, and red and orange are left out on purpose, A17.5)
        for (auto& c : { std::pair<String, String> { "Green", "green" }, { "Blue", "blue" } })
            if (board::table()["lights"][Identifier (c.second)].isArray())
                addChildComponent (lights.add (new Choice (*this, c.first, c.second, true)));

        for (auto* b : { &cancel, &main, &other })
        {
            addChildComponent (b);
            b->setWantsKeyboardFocus (false);
        }

        ui::setStyle (main, "primary");
        cancel.setButtonText ("Cancel");
        cancel.onClick = [this] { page.later ([pp = &page] { pp->closeMaker(); }); };
        main.onClick = [this] { pressMain(); };
        other.onClick = [this] { pressOther(); };
        tip = page.library.pedals().isEmpty();   // (until the band's first pedal is made: A17.5)
    }

    //==========================================================================
    void check (const File& f)
    {
        file = f;
        stage = Stage::checking;
        title = "New pedal";
        refresh();

        page.library.checkPedal (f, [safe = SafePointer<Maker> (this)] (PedalAdded a)
        {
            if (safe == nullptr)
                return;

            auto& m = *safe;

            if (! a.ok)                 { m.stage = Stage::refused; m.sentence = a.error; }
            else if (a.known)           { m.stage = Stage::already; m.knownId = a.pedal.id; m.knownName = a.knownAs; m.sentence = "The band has this pedal already, as " + a.knownAs + "."; }
            else
            {
                const auto room = m.page.library.room();
                m.atLimit = room.used + a.pedal.cost > room.limit;
                m.startMaking (a.pedal.look.name.isNotEmpty() ? a.pedal.look.name : m.file.getFileNameWithoutExtension());
                m.stage = a.saysAmp ? Stage::looksAmp : Stage::make;

                if (a.saysAmp)
                    m.sentence = "This file looks like an amp sound, not a pedal. Amp sounds go on the Amp page.";
            }

            m.refresh();
        });
    }

    void startMaking (const String& name)
    {
        nameField.setText (name, false);
        ticks[0]->setToggleState (true, dontSendNotification);    // (Drive and Tone start ticked, Blend not: A17.5)
        ticks[1]->setToggleState (true, dontSendNotification);
        ticks[2]->setToggleState (false, dontSendNotification);

        // a paint at random, never the last pedal's (nor the Boost's slate), so two new pedals do not look alike
        const auto paints = board::table()["paints"];
        const auto last = page.library.pedals().isEmpty() ? String() : page.library.pedals().getLast().look.paint;
        StringArray choices;

        for (int i = 0; i < paints.size(); ++i)
            if (const auto each = paints[i]["id"].toString(); each != last && each != board::table()["boost"]["paint"].toString())
                choices.add (each);

        paintId = choices.isEmpty() ? String ("cream") : choices[Random::getSystemRandom().nextInt (choices.size())];
        cap = "black";
        light = "green";
        changedLook();   // (the knob colours offered follow the paint, from the start)
    }

    void setFor (const Pedal& pd)
    {
        mode = Mode::change;
        id = pd.id;
        was = pd.look;
        title = "Change " + pd.look.name;
        nameField.setText (pd.look.name, false);
        ticks[0]->setToggleState (pd.look.drive, dontSendNotification);
        ticks[1]->setToggleState (pd.look.tone, dontSendNotification);
        ticks[2]->setToggleState (pd.look.blend, dontSendNotification);
        paintId = pd.look.paint;
        cap = board::capStrip (pd.look.knobStyle) == "board_cream" ? "cream" : board::capStrip (pd.look.knobStyle) == "board_metal" ? "metal" : "black";
        light = pd.look.light == "blue" ? "blue" : "green";
        stage = Stage::make;
        changedLook();
    }

    void setBack (const Processor::BoardEntry& e, const File& f)
    {
        mode = Mode::back;
        file = f;
        id = e.id;
        title = e.name + " is back";
        nameField.setText (e.name, false);
        // (the look went with the index: its knobs as its settings have them, Cream, Black knobs, a Green light: A17.8)
        ticks[0]->setToggleState (e.drive != nullptr, dontSendNotification);
        ticks[1]->setToggleState (e.tone != nullptr, dontSendNotification);
        ticks[2]->setToggleState (e.blend != nullptr, dontSendNotification);
        paintId = "cream";
        cap = "black";
        light = "green";
        stage = Stage::make;
        changedLook();
    }

    //==========================================================================
    PedalLook look() const
    {
        PedalLook l;
        l.name = nameField.getText().trim();
        l.drive = ticks[0]->getToggleState();
        l.tone = ticks[1]->getToggleState();
        l.blend = ticks[2]->getToggleState();
        l.paint = paintId;
        l.knobStyle = cap;
        l.light = light;
        return l;
    }

    String problem() const   { return nameProblem (page.library, nameField.getText(), mode == Mode::file ? String() : id); }

    /** Taking a knob from a pedal in use (A17.7): who uses it, and where each knob taken goes back to. */
    String warning() const
    {
        if (mode != Mode::change)
            return {};

        const auto now = look();
        StringArray gone;
        if (was.drive && ! now.drive) gone.add ("Drive goes back to 5");
        if (was.tone && ! now.tone)   gone.add ("Tone goes back to 5");
        if (was.blend && ! now.blend) gone.add ("Blend goes back to 10 (the pedal alone)");

        if (gone.isEmpty())
            return {};

        const auto users = page.library.pedalUsers (id);
        StringArray who;

        for (auto* b : users.boards)
            who.add (whose (*b).upToFirstOccurrenceOf ("'s", false, false) + "'s board");

        for (auto& p : users.presets)   who.add ("the preset " + p);
        for (auto& s : users.scenes)    who.add ("the scene " + s);

        if (who.isEmpty())
            return {};

        return nameList (who) + (who.size() == 1 ? " uses " : " use ") + was.name + ". Their " + nameList (gone)
             + (users.presets.isEmpty() && users.scenes.isEmpty() ? String (".") : String (", and ") + (users.presets.size() + users.scenes.size() == 1 ? "the preset will read edited." : "those presets will read edited."));
    }

    String mainWords() const
    {
        switch (stage)
        {
            case Stage::already:    return "Put " + knownName + " on the board";
            case Stage::looksAmp:   return "Add it as an amp sound";
            case Stage::refused:    return "Choose another file...";
            case Stage::checking:
            case Stage::saving:
            case Stage::make:       break;
        }

        if (mode == Mode::change)   return warning().isNotEmpty() ? "Save for everyone" : "Save";
        if (mode == Mode::back)     return "Save";
        return atLimit || ! placing ? "Save to saved pedals" : "Save and put on the board";
    }

    void changedLook()
    {
        // (Cream knobs hardly show on Cream paint: that pair is not offered, A17.5, the stage-artist's note)
        note.clear();

        for (auto* c : caps)
            c->enabled = ! (c->value == "cream" && paintId == "cream");

        if (paintId == "cream" && cap == "cream")
        {
            cap = "black";
            note = "Cream knobs hardly show on Cream paint, so these are Black.";
        }
        else if (paintId == "cream")
            note = "Cream knobs are not offered on Cream paint: they hardly show.";

        refresh();
    }

    board::PedalArt art() const
    {
        auto a = restArt (look(), previewOn);
        return a;
    }

    void refresh()
    {
        const auto making = stage == Stage::make || stage == Stage::saving;
        preview.setVisible (making);
        nameField.setVisible (making);
        for (auto* t : ticks)    t->setVisible (making);
        for (auto* s : swatches) { s->setVisible (making); s->repaint(); }
        for (auto* c : caps)     { c->setVisible (making); c->repaint(); }
        for (auto* c : lights)   { c->setVisible (making); c->repaint(); }

        if (making)
        {
            const auto key = art().key();

            if (key != previewKey)
            {
                preview.picture = board::alone (art(), 30);
                previewKey = key;
                preview.repaint();
            }

            for (int i = 0; i < 3; ++i)
                ticks[i]->setTooltip (knobHelp (StringArray { "drive", "tone", "blend" }[i]));
        }

        main.setButtonText (mainWords());
        main.setVisible (stage != Stage::checking && stage != Stage::saving);
        main.setEnabled (stage != Stage::make || (problem().isEmpty() && ! recording()));
        other.setVisible (stage == Stage::looksAmp);
        other.setButtonText ("Use it as a pedal anyway");
        cancel.setVisible (! (mode == Mode::back && making));
        resized();
        repaint();
    }

    void pressMain()
    {
        switch (stage)
        {
            case Stage::already:    page.later ([pp = &page, i = knownId] { pp->closeMaker(); pp->putOn (i); }); return;
            case Stage::refused:    page.later ([pp = &page] { pp->addPedalAsked(); }); return;
            case Stage::looksAmp:
                page.later ([pp = &page, f = file]
                {
                    pp->closeMaker();
                    pp->setEditing (false);
                    pp->show (Processor::View::amp);
                    pp->startAdding ({ f });
                });
                return;
            case Stage::make:       save(); return;
            case Stage::checking:
            case Stage::saving:     return;
        }
    }

    void pressOther()
    {
        if (stage == Stage::looksAmp)
        {
            stage = Stage::make;
            refresh();
        }
    }

    void save()
    {
        if (stage != Stage::make || problem().isNotEmpty() || recording())
            return;

        const auto l = look();

        if (mode == Mode::change)
        {
            page.library.updatePedal (id, l);
            page.later ([pp = &page] { pp->closeMaker(); pp->update (true); });
            return;
        }

        stage = Stage::saving;
        refresh();
        const auto put = mode == Mode::file && ! atLimit && placing;
        const auto back = mode == Mode::back;

        page.library.addPedal (file, l, [safe = SafePointer<Maker> (this), p = SafePointer<Page> (&page), put, back, name = l.name] (PedalAdded a)
        {
            if (p == nullptr)
                return;

            if (! a.ok)
            {
                if (safe != nullptr)
                {
                    safe->stage = Stage::refused;
                    safe->sentence = a.error;
                    safe->refresh();
                }
                return;
            }

            p->closeMaker();

            if (back)        p->tellUnder (a.pedal.id, name + " is back.");
            else if (put)    p->putOn (a.pedal.id);
            else             p->announce (name + " is saved. Put it on a board from Saved pedals when the computer has room.");
        });
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey && cancel.isVisible())   { page.later ([pp = &page] { pp->closeMaker(); }); return true; }
        if (k == KeyPress::returnKey)                          { pressMain(); return true; }
        return true;   // (the page's keys wait while the maker is open)
    }

    //==========================================================================
    Rectangle<int> box() const
    {
        const auto making = stage == Stage::make || stage == Stage::saving;
        const auto h = making ? 520 + (tip || mode == Mode::back ? 18 : 0) + (atLimit || warning().isNotEmpty() ? 34 : 0) : 200;
        return Rectangle<int> (jmin (680, getWidth() - 20), jmin (h, getHeight() - 16)).withCentre (getLocalBounds().getCentre());
    }

    int top() const   { return box().getY() + 46 + (tip || mode == Mode::back ? 18 : 0); }   // (room for the tip or the found-again note)

    void resized() override
    {
        const auto b = box();
        const auto t = top();
        preview.setBounds (b.getX() + 20, t + 4, 202, 352);
        const auto x = b.getX() + 250, right = b.getRight() - 20;
        nameField.setBounds (x + 70, t + 4, right - x - 70, 28);

        for (int i = 0; i < ticks.size(); ++i)
            ticks[i]->setBounds (x + 70, t + 156 + i * 24, 80, 22);

        for (int i = 0; i < swatches.size(); ++i)
            swatches[i]->setBounds (x + 70 + (i % 6) * 34, t + 262 + (i / 6) * 34, 30, 30);

        for (int i = 0; i < caps.size(); ++i)
            caps[i]->setBounds (x + 70 + i * 74, t + 340, 70, 26);

        for (int i = 0; i < lights.size(); ++i)
            lights[i]->setBounds (x + 70 + i * 74, t + 394, 70, 26);

        const auto bw = jmax (150, GlyphArrangement::getStringWidthInt (ui::strong(), main.getButtonText()) + 32);
        main.setBounds (b.getRight() - 20 - bw, b.getBottom() - 46, bw, 28);
        other.setBounds (main.getX() - 10 - 190, b.getBottom() - 46, 190, 28);
        cancel.setBounds ((other.isVisible() ? other.getX() : main.getX()) - 10 - 90, b.getBottom() - 46, 90, 28);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Colours::black.withAlpha (0.55f));
        const auto b = box().toFloat();
        g.setColour (ui::bg2);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (ui::lineDark);
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        g.setColour (ui::text1);
        g.setFont (ui::font (15.0f, ui::Weight::bold));
        g.drawText (title, b.withHeight (46).reduced (20, 0).toNearestInt(), Justification::centredLeft);

        if (mode == Mode::back)
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (backNote, Rectangle<float> (b.getX() + 20, b.getY() + 38, b.getWidth() - 40, 18).toNearestInt(), Justification::centredLeft);
        }
        else if (tip)
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText ("A pedal file (.nam) is a recording of a real pedal, made the same way as an amp sound.", Rectangle<float> (b.getX() + 20, b.getY() + 38, b.getWidth() - 40, 18).toNearestInt(), Justification::centredLeft);
        }

        const auto paragraph = [&] (const String& text, Colour c, Rectangle<float> r, Font f)
        {
            AttributedString s;
            s.append (text, f, c);
            s.setLineSpacing (2.0f);
            TextLayout t;
            t.createLayout (s, r.getWidth());
            t.draw (g, r.withHeight (t.getHeight()));
            return t.getHeight();
        };

        const auto t = (float) top();

        if (stage == Stage::checking)
            paragraph ("Checking " + file.getFileName() + "...", ui::text2, { b.getX() + 20, t + 10, b.getWidth() - 40, 40 }, ui::body());
        else if (stage == Stage::refused || stage == Stage::already || stage == Stage::looksAmp)
            paragraph (sentence, stage == Stage::refused ? ui::warn : ui::text2, { b.getX() + 20, t + 10, b.getWidth() - 40, 80 }, ui::body());

        if (stage != Stage::make && stage != Stage::saving)
            return;

        const auto x = b.getX() + 250, right = b.getRight() - 20, w = right - x - 70;
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("As it will look on the board.", Rectangle<float> (b.getX() + 20, t + 360, 202, 18).toNearestInt(), Justification::centred);

        const auto label = [&] (const String& words, float y)
        {
            g.setColour (ui::text2);
            g.setFont (ui::body());
            g.drawText (words, Rectangle<float> (x, y, 66, 26).toNearestInt(), Justification::centredLeft);
        };

        label ("Name", t + 5);
        if (const auto p = problem(); p.isNotEmpty())
        {
            g.setColour (ui::warn);
            g.setFont (ui::small());
            g.drawText (p, Rectangle<float> (x + 70, t + 34, w, 16).toNearestInt(), Justification::centredLeft);
        }

        label ("Knobs", t + 54);
        paragraph ("A pedal file is a recording of the real pedal with its knobs set one way. Those knobs cannot be turned here. Live Room adds its own knobs on top: tick the ones you want on this pedal. You can change this later.",
                   ui::text2, { x + 70, t + 58, w, 96 }, ui::small());

        const StringArray kinds { "drive", "tone", "blend", "level" };

        for (int i = 0; i < 4; ++i)
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (makerKnobLine (kinds[i]), Rectangle<float> (x + 154, t + 156 + (float) i * 24, w - 84, 22).toNearestInt(), Justification::centredLeft, true);
        }

        label ("Paint", t + 263);
        g.setColour (ui::text2);
        g.setFont (ui::small());
        g.drawText (board::paintOf (paintId)["name"].toString(), Rectangle<float> (x + 70 + 6 * 34 + 6, t + 280, 90, 18).toNearestInt(), Justification::centredLeft);

        label ("Knob colour", t + 340);
        if (note.isNotEmpty())
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (note, Rectangle<float> (x + 70, t + 368, w, 16).toNearestInt(), Justification::centredLeft);
        }

        label ("Light", t + 394);

        // the foot: the limit's line or the warning, what Live Room keeps, and while a take runs, why Save is grey
        auto foot = b.getBottom() - 46.0f - 8.0f;

        if (const auto warn = warning(); warn.isNotEmpty())
            paragraph (warn, ui::warn, { b.getX() + 20, foot - 34, b.getWidth() - 40, 34 }, ui::small());
        else if (atLimit && mode == Mode::file)
            paragraph ("This computer is playing as many amp sounds and pedals as it safely can, for the whole band. Save the pedal now and put it on a board later, or look for a smaller version of it (often called lite, feather or nano).",
                       ui::text3, { b.getX() + 20, foot - 34, b.getWidth() - 40, 34 }, ui::small());

        g.setColour (ui::text3);
        g.setFont (ui::small());

        if (recording())
            g.drawText (takeSentence, Rectangle<float> (b.getX() + 20, b.getBottom() - 16, b.getWidth() - 40, 14).toNearestInt(), Justification::centredRight);

        if (mode != Mode::change)
            paragraph ("Live Room keeps its own copy, so the pedal stays if you move or delete your file. Every player can use it.", ui::text3,
                       { b.getX() + 20, b.getBottom() - 48, (float) cancel.getX() - b.getX() - 30, 34 }, ui::small());
    }

    void mouseDown (const MouseEvent&) override {}

    Page& page;
    Mode mode;
    Stage stage = Stage::checking;
    File file;
    String id, title, sentence, knownId, knownName, note, previewKey;
    const String backNote { "Live Room found the sound, but not how the pedal looked. Choose its look again, or press Save to keep this one." };
    String paintId { "cream" }, cap { "black" }, light { "green" };
    PedalLook was;
    bool atLimit = false, previewOn = true, tip = false, placing = true;
    Preview preview;
    TextEditor nameField;
    OwnedArray<ToggleButton> ticks;
    OwnedArray<Swatch> swatches;
    OwnedArray<Choice> caps, lights;
    TextButton cancel, main, other;
};

//==============================================================================
/*  Delete from saved pedals... (A17.7): a small sheet that names who uses the pedal, Cancel the default. */
class Sheet final : public Component
{
public:
    Sheet (Page& p, const Pedal& pd) : page (p), id (pd.id), name (pd.look.name)
    {
        setWantsKeyboardFocus (true);
        title = "Delete " + name + " from the saved pedals?";
        const auto users = page.library.pedalUsers (id);
        StringArray boards;

        for (auto* b : users.boards)
            boards.add (whose (*b).upToFirstOccurrenceOf ("'s", false, false) + "'s board");

        StringArray places;
        if (! boards.isEmpty())            places.add ("on " + nameList (boards));
        if (! users.presets.isEmpty())     places.add ("in the preset" + String (users.presets.size() == 1 ? " " : "s ") + nameList (users.presets));
        if (! users.scenes.isEmpty())      places.add ((places.isEmpty() ? String ("in ") : String()) + "the scene" + String (users.scenes.size() == 1 ? " " : "s ") + nameList (users.scenes));

        if (places.isEmpty())
            lines.add ("No board, preset or scene uses it.");
        else
        {
            lines.add ("It is " + places.joinIntoString (", and ") + ".");
            StringArray kept;
            if (! users.presets.isEmpty()) kept.add (users.presets.size() == 1 ? "the preset" : "the presets");
            if (! users.scenes.isEmpty())  kept.add (users.scenes.size() == 1 ? "the scene" : "the scenes");
            const auto keptWords = nameList (kept);
            lines.add ((boards.isEmpty() ? String() : "It will be taken off " + String (boards.size() == 1 ? "that board" : "those boards") + " now. ")
                       + (kept.isEmpty() ? String()
                          : users.presets.size() + users.scenes.size() == 1   // (one: "it", by its name; the beginner-advocate)
                              ? keptWords.substring (0, 1).toUpperCase() + keptWords.substring (1) + " is not changed: it will play without " + name + " and show it as missing."
                              : keptWords.substring (0, 1).toUpperCase() + keptWords.substring (1) + " are not changed: they will play without it and show it as missing."));
            if (! boards.isEmpty())
                lines.add ("To take it off only your board, use " + String::fromUTF8 ("\xc3\x97") + " on the board instead.");
        }

        lines.add ("This cannot be undone: Live Room's copy of the file is deleted. Your own file is not touched. To use it again, add the pedal file again: the presets and scenes that name it will then play with it again.");

        for (auto* b : { &cancel, &remove })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }

        cancel.setButtonText ("Cancel");
        remove.setButtonText ("Delete " + name);
        ui::setStyle (remove, "danger");
        remove.setEnabled (! recording());
        remove.setTooltip (recording() ? takeSentence : String());
        cancel.onClick = [this] { page.later ([pp = &page] { pp->closeSheet(); }); };
        remove.onClick = [this] { deleteNow(); };
    }

    void deleteNow()
    {
        if (recording() || ! page.library.removePedal (id))
        {
            page.announce (takeSentence);
            return;
        }

        page.later ([pp = &page, n = name] { pp->closeSheet(); pp->announce (n + " was deleted from the saved pedals."); pp->saidBoard = pp->boardKey(); });
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey || k == KeyPress::returnKey)   // (Cancel is the default)
        {
            page.later ([pp = &page] { pp->closeSheet(); });
            return true;
        }

        return true;
    }

    float textHeight (float width) const
    {
        auto h = 0.0f;

        for (auto& l : lines)
        {
            AttributedString s;
            s.append (l, ui::body(), ui::text2);
            TextLayout t;
            t.createLayout (s, width);
            h += t.getHeight() + 8.0f;
        }

        return h;
    }

    Rectangle<int> box() const
    {
        const auto w = jmin (480, getWidth() - 20);
        return Rectangle<int> (w, 50 + roundToInt (textHeight ((float) w - 40.0f)) + 56).withCentre (getLocalBounds().getCentre());
    }

    void resized() override
    {
        const auto b = box();
        const auto dw = jmax (140, GlyphArrangement::getStringWidthInt (ui::strong(), remove.getButtonText()) + 32);
        remove.setBounds (b.getRight() - 20 - dw, b.getBottom() - 46, dw, 28);
        cancel.setBounds (remove.getX() - 10 - 90, b.getBottom() - 46, 90, 28);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Colours::black.withAlpha (0.55f));
        const auto b = box().toFloat();
        g.setColour (ui::bg2);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (ui::lineDark);
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        g.setColour (ui::text1);
        g.setFont (ui::font (15.0f, ui::Weight::bold));
        g.drawText (title, b.withHeight (46).reduced (20, 0).toNearestInt(), Justification::centredLeft);
        auto y = b.getY() + 46.0f;

        for (auto& l : lines)
        {
            AttributedString s;
            s.append (l, ui::body(), ui::text2);
            TextLayout t;
            t.createLayout (s, b.getWidth() - 40.0f);
            t.draw (g, { b.getX() + 20.0f, y, b.getWidth() - 40.0f, t.getHeight() });
            y += t.getHeight() + 8.0f;
        }
    }

    void mouseDown (const MouseEvent&) override {}

    Page& page;
    String id, name, title;
    StringArray lines;
    TextButton cancel, remove;
};

//==============================================================================
Rectangle<float> Page::bodyAt (float x) const
{
    const auto box = board::layoutOf (1)["paint"];
    const auto at = board::pointOf (box["at"]) + Point<float> (x - 1120.0f, 0.0f);
    return { placed.toPage (at).x, placed.toPage (at).y, (float) (double) box["size"][0] * placed.scale, (float) (double) box["size"][1] * placed.scale };
}

float Page::linesY() const   { return placed.toPage (Point<float> (0.0f, 1214.0f + 16.0f)).y; }

RangedAudioParameter* Page::paramOf (const Processor::BoardEntry& e, const String& kind)
{
    if (kind == "drive")   return e.drive;
    if (kind == "tone")    return e.tone;
    if (kind == "blend")   return e.blend;
    if (kind == "level")   return e.level;
    if (kind == "tight")   return e.tight;
    return nullptr;
}

board::PedalArt Page::artOf (const Processor::BoardEntry& e, float x) const
{
    board::PedalArt p;

    if (e.boost)
    {
        const auto b = board::table()["boost"];
        p.layout = (int) b["layout"];
        p.paint = b["paint"].toString();
        p.light = b["light"].toString();
        p.name = b["name"].toString();
        p.kinds = board::positionsFor ({ "drive", "tight" }, p.layout);
        p.cap = "board";
    }
    else
    {
        PedalLook look;

        if (e.pedal)
            look = e.pedal->look;
        else
        {
            look.name = e.name;
            look.drive = e.drive != nullptr;
            look.tone = e.tone != nullptr;
            look.blend = e.blend != nullptr;
        }

        p = restArt (look, false);
    }

    p.x = x;
    p.values.clear();

    for (auto& k : p.kinds)
    {
        auto* r = paramOf (e, k);
        p.values.add (r != nullptr ? valueOf (*r) : (k == "blend" ? 10.0f : 5.0f));
    }

    using St = Processor::BoardEntry::State;
    p.on = pedalOn (e) && e.state != St::noRoom && e.state != St::missing && e.state != St::unreadable;
    p.dim = e.state == St::noRoom ? 0.4f : 1.0f;
    return p;
}

Array<Page::Spot> Page::spots() const
{
    Array<Spot> out;

    if (! board::ready())
        return out;

    const auto all = amp.board();
    const auto outline = editing && all.size() < pedalPlaces + 1 && ! recording();
    const auto n = jmin (pedalPlaces + 1, all.size() + (outline ? 1 : 0));

    if (n == 0)
        return out;

    const auto places = board::table()["floor"]["places"][Identifier (String (n))];
    using St = Processor::BoardEntry::State;

    for (int i = 0; i < n && i < places.size(); ++i)
    {
        Spot s;
        const auto x = (float) (double) places[i];
        s.body = bodyAt (x);

        if (i < all.size())
        {
            s.index = i;
            s.entry = all[i];
            s.name = pedalName (s.entry);
            s.missing = s.entry.state == St::missing;
            s.unreadable = s.entry.state == St::unreadable;
            s.noRoom = s.entry.state == St::noRoom;
            s.drawn = ! s.missing && ! s.unreadable;
            s.art = artOf (s.entry, x);
        }
        else
            s.art.x = x;

        out.add (s);
    }

    return out;
}

StringArray Page::boardIds() const
{
    StringArray ids;
    for (auto& e : amp.board()) ids.add (e.id);
    return ids;
}

String Page::boardWords() const
{
    String s = editing ? "e" : "";

    for (auto& e : amp.board())
        s << e.id << ":" << (int) e.state << (pedalOn (e) ? "+" : "-") << ";";

    return s + "|" + (undo ? undo->words : String()) + "|" + saidId + saidText + "|" + (library.overFull() ? "full" : "")
             + "|" + String (dragFrom) + ":" + String (dragTo) + "|" + (pedalList != nullptr ? "l" : "") + (maker != nullptr ? "m" : "") + (sheet != nullptr ? "s" : "");
}

Image Page::boardImage()
{
    Array<board::PedalArt> arts;
    String key;

    for (auto& s : spots())
        if (s.index >= 0 && s.drawn)
        {
            arts.add (s.art);
            key << s.art.key() << ";";
        }

    if (key != boardPictureKey || ! boardPicture.isValid())
    {
        boardPicture = board::floorWith (arts);
        boardPictureKey = key;
    }

    return boardPicture;
}

//==============================================================================
void Page::setEditing (bool on)
{
    if (on && recording())
        return;

    editing = on;

    if (! on)
    {
        closePedalList();
        dragFrom = dragTo = dragOver = -1; dragImage = {}; dragHole = {};
    }

    said.clear();
    update (true);
}

bool Page::changeBoard (const StringArray& ids, const String& undoWords, const String& pedalId)
{
    ignoreUnused (pedalId);

    if (recording())
    {
        announce (takeSentence);
        return false;
    }

    // (kept for Undo: the board as it was, and every pedal's switch and knobs: A17.3)
    Kept k;
    k.ids = boardIds();

    for (auto& e : amp.board())
    {
        std::array<float, 6> v;
        RangedAudioParameter* ps[] { e.on, e.drive, e.tone, e.blend, e.level, e.tight };

        for (size_t i = 0; i < 6; ++i)
            v[i] = ps[i] != nullptr ? valueOf (*ps[i]) : -1.0e9f;

        k.values[e.id] = v;
    }

    const auto answer = amp.setBoard (ids);

    if (! answer.ok)
    {
        announce (answer.error.isNotEmpty() ? answer.error : String ("That could not be done."));
        return false;
    }

    // (the Boost put back comes back on, as every pedal a person puts on the board does: A17.3)
    if (ids.contains (boostId) && ! k.ids.contains (boostId))
        if (auto* r = parameter (amp, "boostOn"))
            setValue (*r, 1.0f, true);

    said = {};   // (whatever was said about the board as it was is out of date: "The board is full..." after a pedal came off)

    if (undoWords.isNotEmpty())
    {
        k.words = undoWords;
        k.until = Time::getMillisecondCounter() + 6000;
        undo = k;
    }

    changed (amp);
    update (true);
    return true;
}

void Page::movePedal (int index, int by)
{
    later ([this, index, by]
    {
        auto ids = boardIds();
        const auto to = index + by;

        if (! isPositiveAndBelow (index, ids.size()) || ! isPositiveAndBelow (to, ids.size()))
            return;

        const auto name = pedalName (amp.board()[index]);
        ids.move (index, to);

        if (changeBoard (ids, name + " moved."))
            if (auto* b = bodies[to])
                b->grabKeyboardFocus();
    });
}

void Page::takeOff (int index)
{
    later ([this, index]
    {
        auto ids = boardIds();

        if (! isPositiveAndBelow (index, ids.size()))
            return;

        const auto name = pedalName (amp.board()[index]);
        ids.remove (index);
        changeBoard (ids, name + " was taken off.");
    });
}

void Page::undoNow()
{
    if (! undo || recording())
        return;

    const auto k = *undo;
    undo.reset();

    if (amp.setBoard (k.ids).ok)
    {
        for (auto& e : amp.board())
            if (auto f = k.values.find (e.id); f != k.values.end())
            {
                RangedAudioParameter* ps[] { e.on, e.drive, e.tone, e.blend, e.level, e.tight };

                for (size_t i = 0; i < 6; ++i)
                    if (ps[i] != nullptr && f->second[i] > -1.0e8f)
                        setValue (*ps[i], f->second[i], true);
            }

        changed (amp);
    }

    update (true);
}

void Page::putOn (const String& id)
{
    auto ids = boardIds();

    if (ids.contains (id))
        return;

    const auto name = id == boostId ? String ("Boost") : library.findPedal (id) ? library.findPedal (id)->look.name : String ("The pedal");
    const auto can = amp.canAdd (id);

    if (! can.ok)
    {
        announce (can.needs > 0.0 ? limitSentence (name, false) : can.error);
        return;
    }

    ids.add (id);

    if (changeBoard (ids, {}))
        tellUnder (id, name + " is on the board and on.");
}

void Page::pedalMenu (int index)
{
    const auto all = amp.board();

    if (! isPositiveAndBelow (index, all.size()))
        return;

    const auto e = all[index];
    const auto name = pedalName (e);
    const auto free = ! recording();
    PopupMenu m;
    m.addItem (1, "Move left", free && index > 0);
    m.addItem (2, "Move right", free && index < all.size() - 1);
    m.addItem (3, "Take off the board", free);

    if (! e.boost && e.pedal)
        m.addItem (4, "Change how it looks...");

    if (e.state == Processor::BoardEntry::State::missing || e.state == Processor::BoardEntry::State::unreadable)
        m.addItem (7, "Find the file...", free);

    m.addSeparator();
    m.addItem (5, "Saved pedals...");
    m.addItem (6, editing ? "Done" : "Edit pedals", free || editing);
    m.showMenuAsync (PopupMenu::Options(), [safe = SafePointer<Page> (this), index, id = e.id] (int r)
    {
        if (safe == nullptr || r <= 0)
            return;

        if (r == 1)        safe->movePedal (index, -1);
        else if (r == 2)   safe->movePedal (index, 1);
        else if (r == 3)   safe->takeOff (index);
        else if (r == 4)   safe->later ([p = safe.getComponent(), id] { p->openMakerFor (id); });
        else if (r == 5)   safe->later ([p = safe.getComponent()] { p->openPedalList (-1); });
        else if (r == 6)   safe->later ([p = safe.getComponent()] { p->setEditing (! p->editing); });
        else if (r == 7)   safe->findPedal (index);
    });
}

void Page::openPedalList (int fromOutline)
{
    closeList();
    closePedalList();
    const auto room = amp.board().size() < pedalPlaces + 1;
    pedalList = std::make_unique<PedalList> (*this, room);   // (from the outline or Saved pedals..., a board with room can take one)
    addAndMakeVisible (*pedalList);

    // (it hangs from the outline and opens toward the middle; from Saved pedals... under the line that has the link)
    Rectangle<float> from;

    for (auto& s : spots())
        if (s.index < 0)
            from = s.body;

    const auto w = PedalList::width;
    auto x = from.isEmpty() ? (getWidth() - w) / 2 : (from.getCentreX() > getWidth() * 0.5f ? roundToInt (from.getRight()) - w : roundToInt (from.getX()));
    auto y = from.isEmpty() ? stripHeight + 44 : roundToInt (from.getY()) + 24;
    x = jlimit (4, jmax (4, getWidth() - w - 4), x);
    y = jlimit (stripHeight, jmax (stripHeight, getHeight() - pedalList->getHeight() - 4), y);
    pedalList->setTopLeftPosition (x, y);
    pedalList->toFront (true);
    pedalList->grabKeyboardFocus();
    update (true);
}

void Page::closePedalList()
{
    if (pedalList != nullptr)
    {
        auto* going = pedalList.release();   // (deleted after the call it may be inside has returned)
        going->setVisible (false);
        MessageManager::callAsync ([going] { delete going; });
    }
}

void Page::addPedalAsked()
{
    closePedalList();

    if (recording())
    {
        announce (takeSentence);
        return;
    }

    pedalChooser = std::make_unique<FileChooser> ("Add a pedal file", File::getSpecialLocation (File::userHomeDirectory), "*.nam");
    pedalChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<Page> (this)] (const FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult() != File())
            safe->startMaker (fc.getResult());
    });
}

void Page::startMaker (const File& file)
{
    closePedalList();
    closeMaker();

    if (recording())
    {
        announce (takeSentence);
        return;
    }

    maker = std::make_unique<Maker> (*this, Maker::Mode::file);
    maker->placing = amp.board().size() < pedalPlaces + 1;
    addAndMakeVisible (*maker);
    maker->setBounds (getLocalBounds());
    maker->check (file);
    maker->toFront (true);
    maker->grabKeyboardFocus();
}

void Page::openMakerFor (const String& id)
{
    const auto pd = library.findPedal (id);

    if (! pd)
        return;

    closeMaker();
    maker = std::make_unique<Maker> (*this, Maker::Mode::change);
    addAndMakeVisible (*maker);
    maker->setBounds (getLocalBounds());
    maker->setFor (*pd);
    maker->toFront (true);
    maker->nameField.grabKeyboardFocus();
}

void Page::openMakerBack (const Processor::BoardEntry& e, const File& file)
{
    closeMaker();
    maker = std::make_unique<Maker> (*this, Maker::Mode::back);
    addAndMakeVisible (*maker);
    maker->setBounds (getLocalBounds());
    maker->setBack (e, file);
    maker->toFront (true);
    maker->grabKeyboardFocus();
}

void Page::closeMaker()
{
    if (maker != nullptr)
    {
        auto* going = maker.release();
        going->setVisible (false);
        MessageManager::callAsync ([going] { delete going; });
        update (true);
    }
}

void Page::openDeleteSheet (const String& id)
{
    const auto pd = library.findPedal (id);

    if (! pd)
        return;

    closeSheet();
    sheet = std::make_unique<Sheet> (*this, *pd);
    addAndMakeVisible (*sheet);
    sheet->setBounds (getLocalBounds());
    sheet->toFront (true);
    sheet->grabKeyboardFocus();
}

void Page::closeSheet()
{
    if (sheet != nullptr)
    {
        auto* going = sheet.release();
        going->setVisible (false);
        MessageManager::callAsync ([going] { delete going; });
        update (true);
    }
}

void Page::findPedal (int index, const File& chosen)
{
    const auto all = amp.board();

    if (! isPositiveAndBelow (index, all.size()) || recording())
        return;

    const auto e = all[index];

    // (a pedal the band still has, whose copy could not be read or is gone: adding its file again writes the copy
    //  and every board that has it plays it again, Amp.cpp 9cbad30)
    if (library.findPedal (e.id))
        return findSavedPedal (e.id, chosen);

    const auto picked = [safe = SafePointer<Page> (this), e] (const File& file)
    {
        if (safe == nullptr || file == File())
            return;

        // (the right file is known by its contents, whatever it is called: A17.8)
        safe->library.checkPedal (file, [safe, e, file] (PedalAdded a)
        {
            if (safe == nullptr)
                return;

            if (a.ok && a.pedal.id == e.id)
                safe->openMakerBack (e, file);
            else
                safe->tellUnder (e.id, "That is not " + e.name + ". Choose " + e.name + "'s file.");
        });
    };

    if (chosen != File())
        return picked (chosen);

    pedalChooser = std::make_unique<FileChooser> ("Find " + e.name, File::getSpecialLocation (File::userHomeDirectory), "*.nam");
    pedalChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [picked] (const FileChooser& fc) { picked (fc.getResult()); });
}

void Page::findSavedPedal (const String& id, const File& chosen)
{
    const auto pd = library.findPedal (id);

    if (! pd || recording())
        return;

    const auto name = pd->look.name;
    const auto look = pd->look;
    const auto say = [safe = SafePointer<Page> (this), id] (const String& text)
    {
        if (safe == nullptr)
            return;

        for (auto& e : safe->amp.board())
            if (e.id == id)
                return safe->tellUnder (id, text);

        safe->announce (text);
    };

    const auto picked = [safe = SafePointer<Page> (this), id, name, look, say] (const File& file)
    {
        if (safe == nullptr || file == File())
            return;

        // (the right file is known by its contents, whatever it is called: A17.8)
        safe->library.checkPedal (file, [safe, id, name, look, file, say] (PedalAdded a)
        {
            if (safe == nullptr)
                return;

            if (! a.ok || a.pedal.id != id)
                return say ("That is not " + name + ". Choose " + name + "'s file.");

            safe->library.addPedal (file, look, [safe, name, say] (PedalAdded added)
            {
                if (safe == nullptr)
                    return;

                say (added.ok ? name + " is back." : added.error);
                safe->update (true);
            });
        });
    };

    if (chosen != File())
        return picked (chosen);

    pedalChooser = std::make_unique<FileChooser> ("Find " + name, File::getSpecialLocation (File::userHomeDirectory), "*.nam");
    pedalChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [picked] (const FileChooser& fc) { picked (fc.getResult()); });
}

void Page::dragMove (int index, Point<float> at, Point<float> grab)
{
    const auto all = spots();

    if (! isPositiveAndBelow (index, all.size()))
        return;

    if (dragFrom < 0)
    {
        // the picture of the pedal as it stands, without its x (the coordinator: no x on a pedal while it is dragged)
        for (auto* b : boardPresses)
            if ((int) b->getProperties().getWithDefault ("pedal", -1) == index && b->words == "takeoff")
                b->setVisible (false);

        {
            // (the page's own picture is drawn at its dim level over nothing, so the snapshot is partly see-through:
            // laid on the page's ground, it is whole, and cut to the pedal's rounded body so no floor goes with it)
            const auto shot = createComponentSnapshot (all[index].body.toNearestInt(), true, 2.0f);
            Image whole (Image::ARGB, shot.getWidth(), shot.getHeight(), true);
            Graphics wg (whole);
            Path body;
            body.addRoundedRectangle (whole.getBounds().toFloat(), 18.0f * placed.scale * 2.0f);
            wg.reduceClipRegion (body);
            wg.fillAll (edges.average);
            wg.drawImageAt (shot, 0, 0);
            dragImage = whole;
        }

        // where it stood: the floor and the other pedals as they would be without it, in its shadow's box
        Array<board::PedalArt> arts;
        for (auto& sp : all)
            if (sp.index >= 0 && sp.drawn && sp.index != index)
                arts.add (sp.art);

        const auto B = board::table();
        dragHoleAt = Rectangle<int> ((int) B["shadow"]["at"][0] + all[index].art.dx(), (int) B["shadow"]["at"][1], 629, 988)
                         .getIntersection ({ 0, 0, 2240, 1476 });
        dragHole = board::compose (arts, dragHoleAt, false);
        dragFrom = index;

        for (auto* k : boardKnobs)
            if ((int) k->getProperties()["pedal"] == index)
                k->setVisible (false);

        for (auto* b : boardPresses)
            if ((int) b->getProperties().getWithDefault ("pedal", -1) == index)
                b->setVisible (false);
    }

    dragAt = at;
    dragGrab = grab;

    // the pedal it is held over (its line under it is hidden)
    {
        const auto held = Rectangle<float> (all[dragFrom].body.getWidth(), all[dragFrom].body.getHeight()).withPosition (dragAt - dragGrab).translated (0.0f, -24.0f).getCentre();
        dragOver = -1;
        for (auto& sp : all)
            if (sp.index >= 0 && sp.index != dragFrom && sp.body.contains (held))
                dragOver = sp.index;

        // (the x of the pedal under it would peek out at its edge)
        for (auto* b : boardPresses)
            if (b->words == "takeoff")
            {
                const auto i = (int) b->getProperties().getWithDefault ("pedal", -1);
                b->setVisible (i != dragFrom && i != dragOver);
            }
    }

    // (where it would land: the place whose middle is nearest the pointer)
    auto best = dragFrom;
    auto distance = 1.0e9f;

    for (auto& s : all)
        if (s.index >= 0 && std::abs (s.body.getCentreX() - at.x) < distance)
        {
            distance = std::abs (s.body.getCentreX() - at.x);
            best = s.index;
        }

    dragTo = best;
    repaint();
}

/** Where a dragged pedal would land, as an upright bar in the gap between two pedals (or beyond the end). */
Rectangle<float> Page::dropBar() const
{
    const auto all = spots();

    if (! isPositiveAndBelow (dragFrom, all.size()) || ! isPositiveAndBelow (dragTo, all.size()) || dragTo == dragFrom)
        return {};

    const auto& t = all[dragTo].body;
    const auto gap = all.size() > 1 ? std::abs (all[1].body.getX() - all[0].body.getRight()) : 40.0f;
    const auto x = dragTo > dragFrom ? (dragTo + 1 < all.size() ? (t.getRight() + all[dragTo + 1].body.getX()) * 0.5f : t.getRight() + gap * 0.5f)
                                     : (dragTo > 0 ? (all[dragTo - 1].body.getRight() + t.getX()) * 0.5f : t.getX() - gap * 0.5f);
    return Rectangle<float> (6.0f, t.getHeight() + 20.0f).withCentre ({ x, t.getCentreY() });
}

/** What letting go does: "Drop to put Big Fuzz between Green Drive and Boost." */
String Page::dropWords() const
{
    const auto all = spots();

    if (! isPositiveAndBelow (dragFrom, all.size()))
        return {};

    const auto name = all[dragFrom].name;

    if (! isPositiveAndBelow (dragTo, all.size()) || dragTo == dragFrom)
        return "Drop to leave " + name + " where it is.";

    StringArray names;
    for (auto& sp : all)
        if (sp.index >= 0)
            names.add (sp.name);

    names.remove (dragFrom);
    names.insert (dragTo, name);
    const auto before = dragTo > 0 ? names[dragTo - 1] : String(), after = dragTo + 1 < names.size() ? names[dragTo + 1] : String();

    if (before.isEmpty())   return "Drop to put " + name + " first, before " + after + ".";
    if (after.isEmpty())    return "Drop to put " + name + " last, after " + before + ".";
    return "Drop to put " + name + " between " + before + " and " + after + ".";
}

void Page::dragEnd()
{
    const auto from = dragFrom, to = dragTo;
    dragFrom = dragTo = dragOver = -1;
    dragImage = {};
    dragHole = {};

    for (auto* k : boardKnobs)   k->setVisible (k->param != nullptr);
    for (auto* b : boardPresses) b->setVisible (true);

    if (from >= 0 && to >= 0 && from != to)
        movePedal (from, to - from);
    else
        update (true);
}

//==============================================================================
void Page::layoutBoard()
{
    const auto all = spots();
    const auto take = recording();
    String key = String ((int) editing) + (take ? "r" : "") + "|";

    for (auto& s : all)
        key << s.index << ":" << s.entry.id << ":" << (int) s.entry.state << ":" << s.art.layout << ";";

    if (dragFrom >= 0 && key != partsKey)   // (the board changed under a drag: it goes back)
    {
        dragFrom = dragTo = dragOver = -1;
        dragImage = {};
        dragHole = {};
    }

    // The parts of each place (made again only when the board's shape changes, never under a drag): the body,
    // the knobs, the footswitch, and in edit mode the take-off button and the move arrows; a missing pedal's Find
    // the file... and Take it off; a pedal with no room's Try again; the outline that adds one.
    if (key != partsKey && dragFrom < 0)
    {
        partsKey = key;
        bodies.clear();
        boardKnobs.clear();
        pointedForTest = nullptr;
        boardPresses.clear();

        for (auto& s : all)
        {
            const auto i = s.index;

            if (i < 0)
            {
                auto* outline = boardPresses.add (new Press (*this, [this] (Graphics& g, Press& b)
                {
                    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
                    const auto ink = warm1.withAlpha (b.isMouseOver() ? 1.0f : 0.7f);
                    g.setColour (ink);
                    g.drawRoundedRectangle (r, 18.0f * placed.scale, 1.4f);
                    const auto c = Rectangle<float> (40.0f, 40.0f).withCentre ({ r.getCentreX(), r.getCentreY() - 14.0f });
                    g.drawEllipse (c, 1.4f);
                    g.drawLine (c.getCentreX() - 9.0f, c.getCentreY(), c.getCentreX() + 9.0f, c.getCentreY(), 1.6f);
                    g.drawLine (c.getCentreX(), c.getCentreY() - 9.0f, c.getCentreX(), c.getCentreY() + 9.0f, 1.6f);
                    g.setFont (ui::font (12.0f, ui::Weight::medium));
                    g.drawText (onlyBoostFits() ? "Put the Boost back" : "Add a pedal", Rectangle<float> (r.getWidth(), 20.0f).withCentre ({ r.getCentreX(), c.getBottom() + 18.0f }), Justification::centred);
                }, [this] { later ([this] { if (onlyBoostFits()) putOn (boostId); else openPedalList (1); }); }));
                outline->words = "outline";

                if (onlyBoostFits())
                {
                    outline->setTitle ("Put the Boost back");
                    outline->setHelpWords ("Put the Boost back", "Only the Boost fits in this place.");
                }
                else
                {
                    outline->setTitle ("Add a pedal");
                    outline->setHelpWords ("Add a pedal", "Add a pedal to " + playerWord() + "'s board, before the amp.");
                }
                addAndMakeVisible (outline);
                continue;
            }

            auto* body = new PedalBody (*this, i);
            bodies.add (body);
            addAndMakeVisible (body);

            if (s.drawn)
            {
                for (auto& kind : s.art.kinds)
                {
                    auto* r = paramOf (s.entry, kind);
                    auto* k = boardKnobs.add (new Knob (*this, amp, r, Knob::Kind::film, knobWord (kind),
                                                        s.entry.boost && kind == "drive" ? String ("How hard the Boost pushes the amp. More gives the amp more grit.") : knobHelp (kind), 0.0f));
                    k->getProperties().set ("pedal", i);
                    k->getProperties().set ("kind", kind);

                    if (! s.entry.boost && kind != "tight")
                        k->words = [kind] (float v) { return pedalKnobWords (kind, v); };

                    addChildComponent (k);
                }

                auto* foot = boardPresses.add (new Press (*this, [this, layout = s.art.layout] (Graphics& g, Press& b) { drawFootswitch (g, b, layout); },
                                                          [this, i]
                {
                    const auto now = amp.board();
                    if (isPositiveAndBelow (i, now.size()) && now[i].on != nullptr)
                    {
                        setValue (*now[i].on, pedalOn (now[i]) ? 0.0f : 1.0f, true);
                        said.clear();
                        changed (amp);
                        update (true);
                    }
                }));
                foot->words = "footswitch";
                foot->getProperties().set ("pedal", i);
                addAndMakeVisible (foot);
            }

            const auto link = [&] (const String& words, const String& what, std::function<void()> click)
            {
                auto* b = boardPresses.add (new Press (*this, [this, words, what] (Graphics& g, Press& p)
                {
                    if (what == "find" || what == "again")   // (a small button, as the chooser's)
                    {
                        const auto r = p.getLocalBounds().toFloat().reduced (0.5f);
                        g.setColour (chooserFill.withAlpha ((p.isMouseOver() && p.enabled ? 0.85f : 0.7f) * (p.enabled ? 1.0f : 0.5f)));
                        g.fillRoundedRectangle (r, 4.0f);
                        g.setColour (warm1.withAlpha (p.enabled ? 1.0f : 0.45f));
                        g.setFont (ui::font (12.0f, ui::Weight::medium));
                        g.drawText (words, r, Justification::centred);
                    }
                    else
                        drawLink (g, p, words);
                }, std::move (click)));
                b->words = what;
                b->getProperties().set ("pedal", i);
                b->setTitle (words);
                addAndMakeVisible (b);
                return b;
            };

            if (s.missing || s.unreadable)
                link ("Find the file...", "find", [this, i] { later ([this, i] { findPedal (i); }); });

            if (s.missing || s.unreadable)
                link ("Take it off", "take", [this, i] { takeOff (i); });

            if (s.noRoom)
                link ("Try again", "again", [this, i, name = s.name]
                {
                    later ([this, i, name]
                    {
                        amp.tryBoardAgain();
                        const auto now = amp.board();
                        if (isPositiveAndBelow (i, now.size()) && now[i].state == Processor::BoardEntry::State::noRoom)
                            tellUnder (now[i].id, "Still no room: take a pedal off any player's board first.");
                        changed (amp);
                        update (true);
                    });
                });

            if (editing)
            {
                auto* off = boardPresses.add (new Press (*this, [] (Graphics& g, Press& b)
                {
                    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
                    g.setColour (chooserFill.withAlpha (0.8f));
                    g.fillEllipse (r);
                    g.setColour (warm1.withAlpha (b.isMouseOver() ? 1.0f : 0.85f));
                    g.drawEllipse (r, 1.25f);
                    const auto c = r.getCentre();
                    g.drawLine (c.x - 4.5f, c.y - 4.5f, c.x + 4.5f, c.y + 4.5f, 1.5f);
                    g.drawLine (c.x - 4.5f, c.y + 4.5f, c.x + 4.5f, c.y - 4.5f, 1.5f);
                }, [this, i] { takeOff (i); }));
                off->words = "takeoff";
                off->getProperties().set ("pedal", i);
                off->setTitle ("Take " + s.name + " off");
                off->setHelpWords ("Take " + s.name + " off", "Take " + s.name + " off the board. It stays in the saved pedals.");
                addAndMakeVisible (off);

                for (const auto by : { -1, 1 })
                    if (isPositiveAndBelow (i + by, all.size()) && all[i + by].index >= 0)
                    {
                        auto* arrow = boardPresses.add (new Press (*this, [this, by] (Graphics& g, Press& b) { drawArrow (g, b, by < 0 ? "<" : ">"); }, [this, i, by] { movePedal (i, by); }));
                        arrow->words = by < 0 ? "left" : "right";
                        arrow->getProperties().set ("pedal", i);
                        arrow->setTitle (by < 0 ? "Move left" : "Move right");
                        arrow->setHelpWords (by < 0 ? "Move left" : "Move right", "Move " + s.name + " one place " + (by < 0 ? "left, nearer your " + instrument (amp) + "." : String ("right, nearer the amp.")));
                        addAndMakeVisible (arrow);
                    }
            }
        }

        // (the popovers stay in front of the parts made again under them)
        for (Component* c : { (Component*) pedalList.get(), (Component*) maker.get(), (Component*) sheet.get(), (Component*) adding.get() })
            if (c != nullptr)
                c->toFront (false);
    }

    // where each part stands
    const auto s = placed.scale;
    const auto y1 = linesY();

    for (auto* b : bodies)
    {
        auto* body = static_cast<PedalBody*> (b);
        const auto& spot = all[body->index];
        body->setBounds (spot.body.toNearestInt());
        body->setVisible (true);
        body->setMouseCursor (editing ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
        const auto& e = spot.entry;
        const auto state = spot.missing ? String (", not on this computer") : spot.unreadable ? String (", could not be read") : spot.noRoom ? String (", not playing") : (pedalOn (e) ? String (", on") : String (", off"));
        body->setTitle (spot.name + ", pedal " + String (body->index + 1) + " of " + String (amp.board().size()) + state
                        + (editing ? String (". Option-arrows move it, Delete takes it off.") : String()));
        body->setHelpWords (spot.name,
                            spot.missing    ? "The pedal " + spot.name + " is not on this computer. Playing without it. Find the file, or take it off the board."
                          : spot.unreadable ? spot.name + "'s file could not be read. Playing without it. Find the file, or take it off the board."
                          : spot.noRoom     ? limitSentence (spot.name, true)
                          : editing         ? String ("Drag it to move it. Right-click for more.")
                                            : String ("Right-click: move it, take it off, or change how it looks."));
    }

    for (auto* k : boardKnobs)
    {
        const auto i = (int) k->getProperties()["pedal"];
        const auto kind = k->getProperties()["kind"].toString();

        if (! isPositiveAndBelow (i, all.size()))
        {
            k->setVisible (false);
            continue;
        }

        const auto& spot = all[i];
        const auto L = board::layoutOf (spot.art.layout);
        const auto at = spot.art.kinds.indexOf (kind);
        const auto style = Art::get().knobStyle (spot.art.cap);
        const auto film = Art::get().image (style["file"].toString());
        const auto foot = board::pointOf (style["centre"]);
        const auto fw = (float) film.getWidth() / Art::pixels (style);
        const auto centre = board::pointOf (L["knobs"][at]["centre"]) + Point<float> ((float) spot.art.dx(), 0.0f);
        const auto c = placed.toPage (centre) - (foot - Point<float> (fw * 0.5f, fw * 0.5f)) * s;
        const auto d = roundToInt (jmax (28.0f, (float) (double) L["knobs"][at]["radius"] * s * 2.6f));
        k->setBounds (Rectangle<int> (d, d).withCentre (c.toInt()));
        k->film = film;
        k->frameCentre = foot;
        k->frameScale = s;
        k->filmPixels = Art::pixels (style);
        k->dimmed = spot.noRoom ? 0.4f : 1.0f;
        k->ground = edges.average;
        k->setVisible (k->param != nullptr && i != dragFrom);
    }

    for (auto* b : boardPresses)
    {
        const auto i = (int) b->getProperties().getWithDefault ("pedal", -1);
        b->setVisible (dragFrom < 0 || i < 0 || (i != dragFrom && ! (i == dragOver && b->words == "takeoff")));   // (the x under a held pedal would peek out)
        b->enabled = ! (take && (b->words == "takeoff" || b->words == "left" || b->words == "right" || b->words == "find" || b->words == "take" || b->words == "again" || b->words == "outline"));

        if (b->words == "outline")
        {
            for (auto& spot : all)
                if (spot.index < 0)
                    b->setBounds (spot.body.toNearestInt());
            continue;
        }

        if (! isPositiveAndBelow (i, all.size()))
            continue;

        const auto& spot = all[i];
        const auto L = board::layoutOf (spot.art.layout);
        const auto dx = (float) spot.art.dx();

        if (b->words == "footswitch")
        {
            const auto at = board::pointOf (L["footswitch"]["at"]) + Point<float> (dx, 0.0f);
            const auto size = board::pointOf (L["footswitch"]["size"]);
            b->setBounds (Rectangle<float> (placed.toPage (at).x, placed.toPage (at).y, size.x * s, size.y * s).toNearestInt());
            const auto on = pedalOn (spot.entry);
            b->setTitle (spot.name + (on ? " on" : " off"));
            b->setHelpWords (spot.name + (on ? " on" : " off"), on ? "Click to turn it off." : "Click to turn it on.");
        }
        else if (b->words == "takeoff")
            b->setBounds (Rectangle<int> (24, 24).withCentre (Point<float> (spot.body.getRight() - 4.0f, spot.body.getY() + 4.0f).toInt()));
        else if (b->words == "left")
            b->setBounds (Rectangle<int> (22, 22).withCentre (Point<float> (spot.body.getCentreX() - 17.0f, y1 + arrowsRowY()).toInt()));
        else if (b->words == "right")
            b->setBounds (Rectangle<int> (22, 22).withCentre (Point<float> (spot.body.getCentreX() + 17.0f, y1 + arrowsRowY()).toInt()));
        else if (b->words == "find")
            b->setBounds (Rectangle<int> (GlyphArrangement::getStringWidthInt (ui::font (12.0f, ui::Weight::medium), "Find the file...") + 22, 24).withCentre (Point<float> (spot.body.getCentreX(), y1 + 10.0f).toInt()));
        else if (b->words == "take")
            b->setBounds (Rectangle<int> (GlyphArrangement::getStringWidthInt (ui::small(), "Take it off") + 8, 18).withCentre (Point<float> (spot.body.getCentreX(), y1 + (spot.missing || spot.unreadable ? 34.0f : 9.0f)).toInt()));
        else if (b->words == "again")
            b->setBounds (Rectangle<int> (GlyphArrangement::getStringWidthInt (ui::font (12.0f, ui::Weight::medium), "Try again") + 22, 24).withCentre (Point<float> (spot.body.getCentreX(), y1 + 32.0f).toInt()));

        if (b->words == "find" || b->words == "take" || b->words == "again")
            b->setHelpWords (b->getTitle(), take ? String (takeSentence)
                                         : b->words == "find" ? "Choose " + spot.name + "'s .nam file. The right file is known by what is in it, whatever it is called."
                                         : b->words == "take" ? "Take " + spot.name + " off the board."
                                                              : limitSentence (spot.name, true));
    }

    // the lines under the strip: Edit's line (and the full board's Saved pedals... link), the Undo line under the board
    const auto full = amp.board().size() >= pedalPlaces + 1;
    const auto lineY = stripHeight + 1 + (library.overFull() ? 20 : 0);
    savedLink->setVisible (editing && full);
    undoLink->setVisible (undo.has_value());

    if (savedLink->isVisible())
    {
        const auto first = String ("The board is full: take a pedal off to add another. ");
        const auto w1 = GlyphArrangement::getStringWidthInt (ui::small(), first), w2 = GlyphArrangement::getStringWidthInt (ui::small(), "Saved pedals...") + 6;
        savedLink->setBounds (getWidth() / 2 - (w1 + w2) / 2 + w1, lineY, w2, 20);
    }

    if (undo)
    {
        const auto first = undo->words + " ";
        const auto w1 = GlyphArrangement::getStringWidthInt (ui::small(), first), w2 = GlyphArrangement::getStringWidthInt (ui::small(), "Undo") + 6;
        const auto y = jmin (getHeight() - 26, roundToInt (y1 + arrowsRowY() + 18.0f));
        undoLink->setBounds (getWidth() / 2 - (w1 + w2) / 2 + w1, y, w2, 20);
    }

    // the Pedals tile names them in order
    StringArray named;
    for (auto& e : amp.board()) named.add (pedalName (e) + (pedalOn (e) ? " on" : " off"));
    tabs[0]->setHelpWords ("Pedals", (named.isEmpty() ? String ("No pedals on the board.") : "Pedals: " + named.joinIntoString (", ") + ".") + " Turning a page changes no sound.");
}

//==============================================================================
void Page::drawEditButton (Graphics& g, Press& b)
{
    // (like the chooser: solid dark warm, 30 high, a small pencil before the words; Done in the lit colour: A17.3)
    const auto r = b.getLocalBounds().toFloat();
    const auto alpha = b.enabled ? 1.0f : 0.45f;

    if (editing)
    {
        g.setColour (ui::lit.withAlpha (alpha));
        g.fillRoundedRectangle (r, 4.0f);
    }
    else
    {
        g.setColour (chooserFill.withAlpha (b.isMouseOver() && b.enabled ? 0.8f : 0.7f));
        g.fillRoundedRectangle (r, 4.0f);
    }

    const auto ink = (editing ? ui::textOnLit : warm1).withMultipliedAlpha (alpha);
    g.setColour (ink);
    auto text = r.reduced (14.0f, 0.0f);

    if (! editing)
    {
        const auto at = Point<float> (r.getX() + 14.0f, r.getCentreY() + 6.0f);
        Path pencil;
        pencil.startNewSubPath (at);
        pencil.lineTo (at.x + 1.0f, at.y - 3.5f);
        pencil.lineTo (at.x + 9.0f, at.y - 11.5f);
        pencil.lineTo (at.x + 11.5f, at.y - 9.0f);
        pencil.lineTo (at.x + 3.5f, at.y - 1.0f);
        pencil.closeSubPath();
        g.strokePath (pencil, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
        text = text.withTrimmedLeft (18.0f);
    }

    g.setFont (ui::font (13.0f, ui::Weight::medium));
    g.drawText (editing ? "Done" : "Edit pedals", text, Justification::centred);

    if (b.keysRing())
    {
        g.setColour (ui::lit.withAlpha (0.9f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.25f);
    }
}

void Page::drawLink (Graphics& g, Press& b, const String& words)
{
    const auto r = b.getLocalBounds();
    g.setColour (readable (warm1, b.getBounds()).withAlpha (b.enabled ? (b.isMouseOver() ? 1.0f : 0.85f) : 0.4f));
    g.setFont (ui::small());
    g.drawText (words, r.withTrimmedRight (4), Justification::centredLeft);
    g.fillRect (0, r.getCentreY() + 7, GlyphArrangement::getStringWidthInt (ui::small(), words), 1);
}

void Page::drawFootswitch (Graphics& g, Press& b, int layout)
{
    if (! b.down)
        return;

    // held: the pressed layer, and a ring round it in the lit colour, since the pressed layer alone is hard to see
    // (the stage-artist's note)
    const auto L = board::layoutOf (layout);

    if (auto im = Art::get().image (L["footswitch"]["down"].toString()); im.isValid())
        g.drawImage (im, b.getLocalBounds().toFloat());

    const auto centre = board::pointOf (L["footswitch"]["centre"]) - board::pointOf (L["footswitch"]["at"]);
    const auto k = (float) b.getWidth() / (float) (double) L["footswitch"]["size"][0];
    g.setColour (ui::lit.withAlpha (0.85f));
    g.drawEllipse (Rectangle<float> (64.0f * k * 2.0f, 64.0f * k * 2.0f).withCentre (centre * k), 2.0f);
}

/** The words of the line under one pedal (A17.2, A17.8, A17.9). */
static String lineUnder (const Page::Spot& s, int count, const String& saidId, const String& saidText, int knobOver = -1, const String& knobWords = {})
{
    if (s.index < 0)               return {};
    if (s.index == knobOver && knobWords.isNotEmpty())   return knobWords;
    if (s.noRoom)                  return "Not playing: computer at its limit";   // (before any few words: a pedal not playing says so)
    if (s.entry.id == saidId && ! ((s.missing || s.unreadable) && saidText.endsWith (" is back.")))   return saidText;   // ("That is not X..." under a missing one; "X is back." not once it has gone again)
    if (s.missing)                 return {};   // (Find the file... and Take it off stand there)
    if (s.unreadable)              return {};
    return s.name + (Page::pedalOn (s.entry) ? String (" on") : String (" off") + dot + (count == 1 ? "click the footswitch to turn it on" : "click the footswitch"));
}

void Page::paintBoard (Graphics& g)
{
    const auto all = spots();
    const auto s = placed.scale;
    const auto pitch = (float) (double) board::table()["floor"]["pitch"] * s;
    const auto y1 = linesY();
    const auto pedals = amp.board().size();

    // a drag: where the pedal stood, the floor without it and an empty outline, like the + outline with no +
    if (dragFrom >= 0 && dragHole.isValid() && isPositiveAndBelow (dragFrom, all.size()))
    {
        const auto tl = placed.toPage (dragHoleAt.getPosition().toFloat());
        g.drawImage (dragHole, Rectangle<float> (tl.x, tl.y, (float) dragHoleAt.getWidth() * s, (float) dragHoleAt.getHeight() * s));
        const auto r = all[dragFrom].body.reduced (1.0f);
        g.setColour (warm1.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 18.0f * s, 1.4f);
    }

    // the order marks at the jacks' height: "Guitar ->" at the left, "-> Amp" at the right, a chevron between two
    // pedals; with two or more pedals, or in edit mode (A17.1)
    if (all.size() >= 2 || (editing && ! all.isEmpty()))
    {
        const auto y = placed.toPage (Point<float> (0.0f, 582.0f)).y;
        const auto first = all.getFirst().body, last = all.getLast().body;
        const auto font = ui::font (12.0f, ui::Weight::medium);
        const auto arrow = [&] (float x0, float x1)
        {
            Path p;
            p.startNewSubPath (x0, y);
            p.lineTo (x1, y);
            p.startNewSubPath (x1 - 5.0f, y - 4.5f);
            p.lineTo (x1, y);
            p.lineTo (x1 - 5.0f, y + 4.5f);
            g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        };

        auto word = instrument (amp);
        word = word.substring (0, 1).toUpperCase() + word.substring (1);
        const auto leftW = (float) GlyphArrangement::getStringWidthInt (font, word);
        const auto leftArea = Rectangle<float> (first.getX() - 34.0f - leftW - 6.0f, y - 9.0f, leftW + 6.0f, 18.0f);
        g.setColour (readable (warm1, leftArea.toNearestInt()).withAlpha (0.7f));
        g.setFont (font);
        g.drawText (word, leftArea, Justification::centredRight);
        arrow (first.getX() - 30.0f, first.getX() - 8.0f);

        arrow (last.getRight() + 8.0f, last.getRight() + 30.0f);
        g.drawText ("Amp", Rectangle<float> (last.getRight() + 34.0f, y - 9.0f, 40.0f, 18.0f), Justification::centredLeft);

        for (int i = 0; i + 1 < all.size(); ++i)
        {
            const auto x = (all[i].body.getRight() + all[i + 1].body.getX()) * 0.5f;
            Path p;
            p.startNewSubPath (x - 3.0f, y - 5.5f);
            p.lineTo (x + 3.0f, y);
            p.lineTo (x - 3.0f, y + 5.5f);
            g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }

    for (auto& spot : all)
    {
        // a missing pedal: the outline, at 60 %, its name inside, and why (A17.8)
        if (spot.missing || spot.unreadable)
        {
            const auto r = spot.body.reduced (1.0f);
            g.setColour (readable (warm1, r.toNearestInt()).withAlpha (0.6f));
            g.drawRoundedRectangle (r, 18.0f * s, 1.4f);
            g.setFont (ui::font (14.0f, ui::Weight::bold));
            g.drawFittedText (spot.name, Rectangle<float> (r.getWidth() - 16.0f, 40.0f).withCentre ({ r.getCentreX(), r.getCentreY() - 14.0f }).toNearestInt(), Justification::centred, 2);
            g.setColour (readable (warm2, r.toNearestInt()));
            g.setFont (ui::small());
            g.drawText (spot.missing ? "Not on this computer" : "Could not be read", Rectangle<float> (r.getWidth(), 18.0f).withCentre ({ r.getCentreX(), r.getCentreY() + 14.0f }), Justification::centred);

            // (what was said about it, "That is not X..." or "X is back.", inside the outline: under it stand
            //  Find the file... and Take it off)
            if (spot.entry.id == saidId && saidText.isNotEmpty() && ! saidText.endsWith (" is back."))   // (not when it has gone again)
            {
                g.setColour (ui::lit);
                g.drawFittedText (saidText, Rectangle<float> (r.getWidth() - 24.0f, 40.0f).withCentre ({ r.getCentreX(), r.getCentreY() + 52.0f }).toNearestInt(), Justification::centred, 2, 0.9f);
            }
        }

        // the line under it (not while it is dragged, nor while another pedal is held over it)
        if (dragFrom >= 0 && (spot.index == dragFrom || spot.index == dragOver))
            continue;

        if (spot.missing || spot.unreadable)   // (its words are inside its outline, above)
            continue;

        if (const auto text = lineUnder (spot, pedals, saidId, saidText, knobOver, knobOverWords); text.isNotEmpty())
        {
            const auto area = Rectangle<float> (pitch - (editing ? 60.0f : 8.0f), 18.0f).withCentre ({ spot.body.getCentreX(), y1 + 9.0f }).toNearestInt();
            g.setColour (spot.entry.id == saidId ? ui::lit : readable (warm2, area));
            g.setFont (ui::small());
            g.drawFittedText (text, area, Justification::centred, 1, 0.9f);
        }
    }

    // under the strip: Edit's line, or the full board's; above it the band over its limit (A17.3, A17.9)
    auto lineY = stripHeight + 1;
    const auto line = [&] (const String& text, bool lit)
    {
        const auto area = Rectangle<int> (getWidth() - 80, 20).withPosition (40, lineY);
        g.setColour (lit ? ui::lit : readable (warm2, area));
        g.setFont (ui::small());
        g.drawFittedText (text, area, Justification::centred, 1, 0.85f);
        lineY += 20;
    };

    if (said.isNotEmpty())
        line (said, true);

    if (library.overFull())
        line ("The band's amp sounds and pedals are more than this computer is sure to play safely. If you hear clicks, take a pedal off or choose a smaller amp sound.", false);

    if (editing && said.isEmpty())
    {
        if (savedLink->isVisible())
        {
            const auto first = String ("The board is full: take a pedal off to add another. ");
            const auto w = GlyphArrangement::getStringWidthInt (ui::small(), first);
            g.setColour (readable (warm2, savedLink->getBounds()));
            g.setFont (ui::small());
            g.drawText (first, savedLink->getX() - w, savedLink->getY(), w, 20, Justification::centredLeft);
        }
        else
            line ("Up to 4 pedals. Drag one to move it. The sound goes left to right.", false);
    }

    // an empty board (A17.2)
    if (all.isEmpty())
    {
        const auto c = placed.toPage (Point<float> (1120.0f, 905.0f));
        const auto area = Rectangle<int> (getWidth(), 20).withCentre (c.toInt());
        g.setColour (readable (warm2, area));
        g.setFont (ui::body());
        g.drawText ("No pedals on the board. Press Edit pedals, above, to add one.", area, Justification::centred);
    }

    // the Undo line, under the board, for 6 s
    if (undo && undoLink->isVisible())
    {
        const auto first = undo->words + " ";
        const auto w = GlyphArrangement::getStringWidthInt (ui::small(), first);
        g.setColour (readable (warm1, undoLink->getBounds()));
        g.setFont (ui::small());
        g.drawText (first, undoLink->getX() - w, undoLink->getY(), w, 20, Justification::centredLeft);
    }

    // a drag: its place an empty outline (the lifted pedal is drawn in paintOverChildren), a bright upright bar in the gap where it would land,
    // and under the board what letting go does (the beginner-advocate, 2026-12-12)
    if (dragFrom >= 0 && dragImage.isValid() && isPositiveAndBelow (dragFrom, all.size()))
    {
        if (const auto bar = dropBar(); ! bar.isEmpty())
        {
            g.setColour (ui::lit.withAlpha (0.35f));
            g.fillRoundedRectangle (bar.expanded (4.0f, 4.0f), 6.0f);
            g.setColour (ui::lit);
            g.fillRoundedRectangle (bar, 3.0f);
        }

        const auto words = dropWords();
        const auto area = Rectangle<int> (getWidth() - 80, 20).withPosition (40, jmin (getHeight() - 26, roundToInt (y1 + arrowsRowY() + (undo ? 40.0f : 18.0f))));
        g.setColour (readable (warm1, area));
        g.setFont (ui::small());
        g.drawFittedText (words, area, Justification::centred, 1, 0.85f);
    }
}

//==============================================================================
var Page::describeBoard() const
{
    auto* o = new DynamicObject();
    const auto rect = [] (Rectangle<int> r) { Array<var> a { r.getX(), r.getY(), r.getWidth(), r.getHeight() }; return var (a); };
    const auto all = spots();
    const auto entries = amp.board();
    auto anyOn = false;
    for (auto& e : entries) anyOn = anyOn || pedalOn (e);

    o->setProperty ("ready", board::ready());
    o->setProperty ("editing", editing);
    o->setProperty ("button", editButton->isVisible() ? (editing ? "Done" : "Edit pedals") : "");
    o->setProperty ("buttonRect", rect (editButton->getBounds()));
    o->setProperty ("buttonEnabled", editButton->enabled);
    o->setProperty ("buttonHelp", editButton->getProperties()[ui::helpTextId]);
    o->setProperty ("editLine", editing && said.isEmpty() ? (savedLink->isVisible() ? String ("The board is full: take a pedal off to add another. Saved pedals...")
                                                                                      : String ("Up to 4 pedals. Drag one to move it. The sound goes left to right.")) : String());
    o->setProperty ("savedLink", savedLink->isVisible());
    o->setProperty ("undoLine", undo ? undo->words + " Undo" : String());
    o->setProperty ("overFull", library.overFull());
    o->setProperty ("emptyLine", all.isEmpty() ? String ("No pedals on the board. Press Edit pedals, above, to add one.") : String());
    const auto marks = all.size() >= 2 || (editing && ! all.isEmpty());
    o->setProperty ("marks", marks);
    o->setProperty ("chevrons", marks ? all.size() - 1 : 0);
    o->setProperty ("tile", entries.isEmpty() ? "No pedals" : "Pedals");
    o->setProperty ("tileHelp", tabs[0]->getProperties()[ui::helpTextId]);
    o->setProperty ("drag", Array<var> { dragFrom, dragTo });
    o->setProperty ("dragOver", dragOver);
    o->setProperty ("dragHole", dragHole.isValid());
    o->setProperty ("dragLine", dragFrom >= 0 ? dropWords() : String());
    {
        const auto bar = dropBar();
        o->setProperty ("dropBar", bar.isEmpty() ? var() : rect (bar.toNearestInt()));
    }
    o->setProperty ("scale", placed.scale);
    {
        auto* r = new DynamicObject();
        r->setProperty ("used", library.room().used);
        r->setProperty ("limit", library.room().limit);
        o->setProperty ("room", var (r));
    }

    Array<var> pedals;
    using St = Processor::BoardEntry::State;

    for (auto& s : all)
    {
        if (s.index < 0)
        {
            for (auto* b : boardPresses)
                if (b->words == "outline")
                {
                    o->setProperty ("outline", rect (b->getBounds()));
                    o->setProperty ("outlineHelp", b->getProperties()[ui::helpTextId]);
                    o->setProperty ("outlineTitle", b->getTitle());
                }
            continue;
        }

        auto* p = new DynamicObject();
        p->setProperty ("index", s.index);
        p->setProperty ("id", s.entry.id);
        p->setProperty ("name", s.name);
        p->setProperty ("boost", s.entry.boost);
        p->setProperty ("state", s.entry.state == St::playing ? "playing" : s.entry.state == St::loading ? "loading" : s.missing ? "missing" : s.unreadable ? "unreadable" : "noRoom");
        p->setProperty ("on", pedalOn (s.entry));
        p->setProperty ("drawn", s.drawn);
        p->setProperty ("layout", s.art.layout);
        p->setProperty ("x", s.art.x);
        p->setProperty ("paint", s.art.paint);
        p->setProperty ("cap", s.art.cap);
        p->setProperty ("light", s.art.light);
        p->setProperty ("lit", s.art.on);
        p->setProperty ("dim", s.art.dim);
        p->setProperty ("kinds", s.art.kinds);
        Array<var> values;
        for (auto v : s.art.values) values.add (v);
        p->setProperty ("values", values);
        p->setProperty ("body", rect (s.body.toNearestInt()));
        p->setProperty ("line", lineUnder (s, entries.size(), saidId, saidText, knobOver, knobOverWords));

        if (auto* b = bodies[s.index])
        {
            p->setProperty ("title", b->getTitle());
            p->setProperty ("help", b->getProperties()[ui::helpTextId]);
        }

        auto* parts = new DynamicObject();

        for (auto* b : boardPresses)
            if ((int) b->getProperties().getWithDefault ("pedal", -1) == s.index && b->isVisible())
            {
                auto* part = new DynamicObject();
                part->setProperty ("rect", rect (b->getBounds()));
                part->setProperty ("enabled", b->enabled);
                part->setProperty ("helpName", b->getProperties()[ui::helpNameId]);
                part->setProperty ("help", b->getProperties()[ui::helpTextId]);
                part->setProperty ("down", b->down);
                parts->setProperty (b->words, var (part));
            }

        p->setProperty ("parts", var (parts));
        Array<var> knobs;

        for (auto* k : boardKnobs)
            if ((int) k->getProperties()["pedal"] == s.index)
            {
                auto* kn = new DynamicObject();
                kn->setProperty ("kind", k->getProperties()["kind"]);
                kn->setProperty ("value", k->value());
                kn->setProperty ("helpName", k->getProperties()[ui::helpNameId]);
                kn->setProperty ("help", k->getProperties()[ui::helpTextId]);
                kn->setProperty ("x", k->getBounds().getCentreX());
                kn->setProperty ("y", k->getBounds().getCentreY());
                kn->setProperty ("visible", k->isVisible());
                kn->setProperty ("dim", k->dimmed);
                knobs.add (var (kn));
            }

        p->setProperty ("knobs", knobs);
        pedals.add (var (p));
    }

    o->setProperty ("pedals", pedals);

    if (pedalList != nullptr)
    {
        auto* l = new DynamicObject();
        Array<var> rows;

        for (auto& r : pedalList->rows)
        {
            auto* row = new DynamicObject();
            row->setProperty ("id", r.id);
            row->setProperty ("name", r.name);
            row->setProperty ("reason", r.reason);
            row->setProperty ("enabled", r.enabled);
            row->setProperty ("help", r.help);
            rows.add (var (row));
        }

        l->setProperty ("rows", rows);
        l->setProperty ("place", pedalList->place);
        l->setProperty ("noOwn", pedalList->noOwn());
        l->setProperty ("rect", rect (pedalList->getBounds()));
        l->setProperty ("renaming", pedalList->renaming);
        o->setProperty ("list", var (l));
    }

    if (maker != nullptr)
    {
        auto* m = new DynamicObject();
        auto& k = *maker;
        m->setProperty ("mode", k.mode == Maker::Mode::file ? "file" : k.mode == Maker::Mode::change ? "change" : "back");
        m->setProperty ("stage", k.stage == Maker::Stage::checking ? "checking" : k.stage == Maker::Stage::refused ? "refused" : k.stage == Maker::Stage::already ? "already"
                                 : k.stage == Maker::Stage::looksAmp ? "looksAmp" : k.stage == Maker::Stage::saving ? "saving" : "make");
        m->setProperty ("title", k.title);
        m->setProperty ("sentence", k.sentence);
        m->setProperty ("tip", k.tip);
        m->setProperty ("name", k.nameField.getText());
        m->setProperty ("problem", k.problem());
        m->setProperty ("warning", k.warning());
        m->setProperty ("atLimit", k.atLimit);
        m->setProperty ("note", k.note);
        const auto l = k.look();
        m->setProperty ("knobs", String (l.drive ? "drive," : "") + (l.tone ? "tone," : "") + (l.blend ? "blend," : "") + "level");
        m->setProperty ("knobLines", StringArray { makerKnobLine ("drive"), makerKnobLine ("tone"), makerKnobLine ("blend"), makerKnobLine ("level") }.joinIntoString (" | "));
        m->setProperty ("backNote", k.mode == Maker::Mode::back ? k.backNote : String());
        m->setProperty ("levelFixed", ! k.ticks[3]->getClickingTogglesState() && k.ticks[3]->isEnabled() && k.ticks[3]->getToggleState());
        m->setProperty ("paint", k.paintId);
        m->setProperty ("cap", k.cap);
        m->setProperty ("light", k.light);
        Array<var> paints, caps, lights;
        for (auto* s : k.swatches) paints.add (s->entry["id"]);
        for (auto* c : k.caps)     caps.add (c->value + (c->enabled ? "" : " (not offered)"));
        for (auto* c : k.lights)   lights.add (c->value);
        m->setProperty ("paints", paints);
        m->setProperty ("caps", caps);
        m->setProperty ("lights", lights);
        m->setProperty ("previewLayout", k.art().layout);
        m->setProperty ("previewOn", k.previewOn);
        m->setProperty ("main", k.main.isVisible() ? k.main.getButtonText() : String());
        m->setProperty ("mainEnabled", k.main.isVisible() && k.main.isEnabled());
        m->setProperty ("other", k.other.isVisible() ? k.other.getButtonText() : String());
        m->setProperty ("cancel", k.cancel.isVisible());
        m->setProperty ("box", rect (k.box()));
        o->setProperty ("maker", var (m));
    }

    if (sheet != nullptr)
    {
        auto* s = new DynamicObject();
        s->setProperty ("title", sheet->title);
        s->setProperty ("lines", sheet->lines);
        s->setProperty ("buttons", sheet->cancel.getButtonText() + " | " + sheet->remove.getButtonText());
        s->setProperty ("deleteEnabled", sheet->remove.isEnabled());
        s->setProperty ("deleteStyle", sheet->remove.getProperties()[ui::styleId]);
        o->setProperty ("sheet", var (s));
    }

    return var (o);
}

String Page::testBoard (const StringArray& w)
{
    // board edit | press <footswitch|takeoff|left|right|find|take|again|outline> <i> | hold <i> on|off | knob <i> <kind> drag <dy>|double
    // | drag <from> <to> | menu <i> <item> | key <i> <description> | undo | saved | list <row> | listkey <key> | rename <row> <name>
    // | look <row> | delete <row> | pedalfile <file> | find <i> <file> | maker <name|tick|paint|cap|light|main|other|cancel|preview> ...
    // | sheet <delete|cancel> | shot <file.png> [noprint] [noknobs] [noglow]
    const auto click = [] (Component& c)
    {
        const auto at = c.getLocalBounds().toFloat().getCentre();
        const auto event = [&] (ModifierKeys mods)
        {
            return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, Time::getCurrentTime(), at, Time::getCurrentTime(), 1, false);
        };
        c.mouseDown (event (ModifierKeys (ModifierKeys::leftButtonModifier)));
        c.mouseUp (event ({}));
    };
    const auto find = [&] (const String& what, int i) -> Press*
    {
        for (auto* b : boardPresses)
            if (b->words == what && (what == "outline" || (int) b->getProperties().getWithDefault ("pedal", -1) == i) && b->isVisible())
                return b;
        return nullptr;
    };
    const auto rowId = [&] (int row) { return pedalList != nullptr && isPositiveAndBelow (row, pedalList->rows.size()) ? pedalList->rows.getReference (row).id : String(); };
    const auto& c = w[1];

    if (c == "edit")
    {
        if (! editButton->isShowing())   return "Edit pedals is not in view";
        if (! editButton->enabled)       return "Edit pedals is grey: " + editButton->getProperties()[ui::helpTextId].toString();
        click (*editButton);
    }
    else if (c == "press")
    {
        auto* b = find (w[2], w[3].getIntValue());
        if (b == nullptr)     return "not in view: " + w[2] + " " + w[3];
        if (! b->enabled)     return "grey: " + w[2];
        click (*b);
    }
    else if (c == "hold")
    {
        auto* b = find ("footswitch", w[2].getIntValue());
        if (b == nullptr)     return "no footswitch " + w[2];
        b->down = w[3] == "on";
        b->repaint();
    }
    else if (c == "knob")
    {
        Knob* k = nullptr;
        for (auto* each : boardKnobs)
            if ((int) each->getProperties()["pedal"] == w[2].getIntValue() && each->getProperties()["kind"].toString() == w[3] && each->isVisible())
                k = each;
        if (k == nullptr)     return "no knob " + w[3] + " on pedal " + w[2];
        const auto mid = k->getLocalBounds().toFloat().getCentre();
        const auto ev = [&] (Point<float> at, ModifierKeys mods, int clicks, bool dragged)
        {
            return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, k, k, Time::getCurrentTime(), mid, Time::getCurrentTime(), clicks, dragged);
        };
        if (w[4] == "drag")
        {
            const auto to = mid.translated (0.0f, w[5].getFloatValue());
            k->mouseDown (ev (mid, ModifierKeys (ModifierKeys::leftButtonModifier), 1, false));
            k->mouseDrag (ev (to, ModifierKeys (ModifierKeys::leftButtonModifier), 1, true));
            k->mouseUp (ev (to, {}, 1, true));
        }
        else if (w[4] == "double")   k->mouseDoubleClick (ev (mid, {}, 2, false));
        else                         return "board knob: drag or double";
    }
    else if (c == "pointat")
    {
        pointedForTest = nullptr;
        for (auto* each : boardKnobs)
            if ((int) each->getProperties()["pedal"] == w[2].getIntValue() && each->getProperties()["kind"].toString() == w[3] && each->isVisible())
                pointedForTest = each;
        timerCallback();
    }
    else if (c == "drag")
    {
        const auto all = spots();
        const auto from = w[2].getIntValue(), to = w[3].getIntValue();
        if (! isPositiveAndBelow (from, all.size()) || ! isPositiveAndBelow (to, all.size()))   return "no such places";
        if (! editing)        return "not in edit mode";
        dragMove (from, all[to].body.getCentre(), all[from].body.getCentre() - all[from].body.getPosition());
        if (w[4] != "hold")   dragEnd();
    }
    else if (c == "menu")
    {
        const auto i = w[2].getIntValue(), r = w[3].getIntValue();
        const auto all = amp.board();
        if (! isPositiveAndBelow (i, all.size()))   return "no pedal " + w[2];
        const auto id = all[i].id;
        if (r == 1)        movePedal (i, -1);
        else if (r == 2)   movePedal (i, 1);
        else if (r == 3)   takeOff (i);
        else if (r == 4)   later ([this, id] { openMakerFor (id); });
        else if (r == 5)   later ([this] { openPedalList (-1); });
        else if (r == 6)   later ([this] { setEditing (! editing); });
        else if (r == 7)   findPedal (i);
    }
    else if (c == "key")
    {
        auto* b = bodies[w[2].getIntValue()];
        if (b == nullptr)     return "no pedal " + w[2];
        if (! b->keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 3))))   return "the pedal did not take that key";
    }
    else if (c == "undo")
    {
        if (! undoLink->isVisible())   return "no Undo in view";
        click (*undoLink);
    }
    else if (c == "saved")
    {
        if (! savedLink->isVisible())   return "no Saved pedals... in view";
        click (*savedLink);
    }
    else if (c == "list")      { if (pedalList == nullptr) return "the list is not open"; pedalList->choose (w[2].getIntValue()); }
    else if (c == "listkey")   { if (pedalList == nullptr) return "the list is not open"; pedalList->keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 2))); }
    else if (c == "rename")
    {
        if (pedalList == nullptr)   return "the list is not open";
        pedalList->startRename (w[2].getIntValue());
        pedalList->field.setText (w.joinIntoString (" ", 3), false);
        return pedalList->finishRename (true);
    }
    else if (c == "look")      { const auto id = rowId (w[2].getIntValue()); if (id.isEmpty()) return "no row " + w[2]; closePedalList(); openMakerFor (id); }
    else if (c == "delete")    { const auto id = rowId (w[2].getIntValue()); if (id.isEmpty()) return "no row " + w[2]; closePedalList(); openDeleteSheet (id); }
    else if (c == "pedalfile") startMaker (File (w.joinIntoString (" ", 2)));
    else if (c == "find")      findPedal (w[2].getIntValue(), File (w.joinIntoString (" ", 3)));
    else if (c == "findsaved") findSavedPedal (w[2], File (w.joinIntoString (" ", 3)));   // findsaved <id> <file>
    else if (c == "maker")
    {
        if (maker == nullptr)   return "the maker is not open";
        auto& m = *maker;
        if (w[2] == "name")         m.nameField.setText (w.joinIntoString (" ", 3), true);
        else if (w[2] == "tick")    { const auto at = StringArray { "drive", "tone", "blend", "level" }.indexOf (w[3]); if (at < 0 || ! m.ticks[at]->getClickingTogglesState()) return "cannot tick " + w[3]; m.ticks[at]->setToggleState (w[4] == "on", sendNotification); }
        else if (w[2] == "paint")   { m.paintId = w[3]; m.changedLook(); }
        else if (w[2] == "cap")     { for (auto* ch : m.caps) if (ch->value == w[3]) { if (! ch->enabled) return "not offered: " + w[3]; m.cap = w[3]; } m.changedLook(); }
        else if (w[2] == "light")   { auto ok = false; for (auto* ch : m.lights) ok = ok || ch->value == w[3]; if (! ok) return "not offered: " + w[3]; m.light = w[3]; m.changedLook(); }
        else if (w[2] == "main")    { if (! m.main.isVisible() || ! m.main.isEnabled()) return "the main button is grey or hidden"; m.pressMain(); }
        else if (w[2] == "other")   m.pressOther();
        else if (w[2] == "cancel")  closeMaker();
        else if (w[2] == "preview") { m.previewOn = ! m.previewOn; m.changedLook(); }
        else                        return "maker: name, tick, paint, cap, light, main, other, cancel or preview";
    }
    else if (c == "sheet")
    {
        if (sheet == nullptr)   return "the sheet is not open";
        if (w[2] == "delete")   { if (! sheet->remove.isEnabled()) return "Delete is grey"; sheet->deleteNow(); }
        else                    closeSheet();
    }
    else if (c == "shot")   // the floor and its pedals at the art's own size, knobs in it, as pedal_proof.py makes it
    {
        Array<board::PedalArt> arts;
        for (auto& s : spots())
            if (s.index >= 0 && s.drawn)
            {
                auto a = s.art;
                a.print = ! w.contains ("noprint");
                a.on = a.on && ! w.contains ("noglow");
                arts.add (a);
            }
        const auto image = board::floorWith (arts, ! w.contains ("noknobs"));
        File file (w[2]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat().writeImageToStream (image, out);
    }
    else
        return "unknown: board " + w.joinIntoString (" ", 1);

    return {};
}

Page::~Page()
{
    pages().removeFirstMatchingValue (this);
}

void Page::make()
{
    makeRest();
    card = std::make_unique<Card> (*this);
    addChildComponent (*card);
}

void Page::startAdding (const Array<File>& files)
{
    closeList();

    if (recording())
        return;

    if (adding == nullptr)
    {
        adding = std::make_unique<Adding> (*this);
        addAndMakeVisible (*adding);
    }

    adding->setBounds (getLocalBounds());
    adding->addFiles (files);
    adding->toFront (true);
}

//==============================================================================
void Page::layout()
{
    auto& art = Art::get();
    const auto key = plateKey();
    const auto plate = art.plate (key);
    const auto kind = cardKind();
    const auto pic = pictureArea();

    // The view of the plate: the whole of it on the Amp and Cab pages; on the Pedals page the board around the pedal,
    // so the pedal is larger.
    placed.box = onPedals() ? Rectangle<float> (240.0f, 150.0f, 1760.0f, 890.0f) : Rectangle<float> (0.0f, 0.0f, 2240.0f, 1136.0f);

    // (a wide cab plate: its view is the old frame, which sets the size; the wall and floor beyond it reach the page's
    //  sides: the owner, 2026-12-12, "make the floor go all the way across")
    const auto wideView = onCab() && plate["view"].isArray();

    // (a tall amp plate, one with "cabTop": the cab runs past its bottom edge and its top is on the same row in every
    //  plate, so the page fits it to its width and lets it run off the bottom; every head shows the same cab and there
    //  is no gap under the amp: the owner, 2026-12-14)
    const auto tallAmp = onAmp() && plate["cabTop"].isDouble() && plate["size"].isArray();

    if (wideView)
        placed.box = { (float) (double) plate["view"][0], (float) (double) plate["view"][1], (float) (double) plate["view"][2], (float) (double) plate["view"][3] };
    if (tallAmp)
        placed.box = { 0.0f, 0.0f, (float) (double) plate["size"][0], (float) (double) plate["size"][1] };
    // (an amp rendered in the room is sized by the page's height, so the same amount of cab shows under every head, with
    //  or without a card, in every window: the owner, 2026-12-14, "I want the same amount of cab on each of them"; the
    //  room beyond the plate's sides is drawn out to the page's edges in compose)
    // (and so is a cut-out amp, on the page's charcoal: the head and its knobs at the same size, the cab running off the
    //  page's bottom; the owner, 2026-12-17)
    const auto roomAmp = tallAmp && ((plate["room"].isBool() && (bool) plate["room"]) || plate["alpha"].toString().isNotEmpty());
    constexpr auto cabShown = 260.0f;   // (plate pixels of cab under the head's feet: as at 1440 x 900 when this was approved)

    placed.scale = roomAmp ? (float) pic.getHeight() / ((float) (double) plate["cabTop"] + cabShown - placed.box.getY())
                 : tallAmp ? (float) pic.getWidth() / placed.box.getWidth()
                           : jmin ((float) pic.getWidth() / placed.box.getWidth(), (float) pic.getHeight() * (onCab() ? 1.0f : 1.12f) / placed.box.getHeight());   // (the Cab page: all of it, the microphone stand's foot included)

    // (the Pedals page, when its plate says so: the floor is the whole page, edge to edge, the strip and the chain drawn
    //  over it; no ground, no fade: the owner, 2026-12-12, "no need to fade to that brown at the top")
    if (pedalsFill())
    {
        const auto size = board::table()["floor"]["size"];
        placed.box = { 0.0f, 0.0f, (float) (double) size[0], (float) (double) size[1] };
        placed.scale = jmax ((float) getWidth() / placed.box.getWidth(), (float) getHeight() / placed.box.getHeight());
        // (four pedals always fit across: a page narrower than the floor's shape shows the whole row, A17.2)
        placed.scale = jmin (placed.scale, (float) getWidth() / 1760.0f);
    }

    // the card between the chooser and the gear (A6, A9): the gear moves down to make room, its knobs in view
    auto shift = 0;

    if (kind != CardKind::none)
    {
        card->set (kind);
        const auto w = jmin (cardWidth, getWidth() - 40);
        const auto h = card->heightFor (w);
        card->setBounds (Rectangle<int> (w, h).withCentre ({ pic.getCentreX(), pic.getY() + 6 + h / 2 }));
        shift = jmax (0, h + 12 - roundToInt (placed.scale * (onCab() ? 80.0f : 20.0f)));

        // ...and smaller, if it must be, so that the knobs stay in view under the card
        // (a cut-out cab: down to the plate's bottom, so its feet, shadow and the microphone stand's foot stay on the page)
        auto lowest = onCab() ? (plate["alpha"].toString().isNotEmpty() && plate["size"].isArray() ? (float) (double) plate["size"][1] : 1000.0f) : 0.0f;

        for (int i = 0; onAmp() && i < plate["knobs"].size(); ++i)
            lowest = jmax (lowest, (float) (double) plate["knobs"][i]["centre"][1] + 110.0f);

        if (lowest <= 0.0f) lowest = 760.0f;

        if (roomAmp)
            // (an amp in the room does not move for the card: the card stands over the room and the top of the head,
            //  and the head, its knobs and the cab under it stay where they are on every page)
            shift = 0;
        else
            placed.scale = jmax (0.2f, jmin (placed.scale, (float) (pic.getHeight() - shift) / (lowest - placed.box.getY())));
    }

    card->setVisible (kind != CardKind::none);

    // (a tall amp plate that would still end above the page's bottom, on a page taller than the plate's shape: larger,
    //  so it reaches the bottom, its sides cropped evenly)
    // (and a cab in the room, the same; not a cut-out cab: it stands whole on the page's ground, its feet and shadow in view)
    const auto roomCab = onCab() && plate["room"].isBool() && (bool) plate["room"] && plate["alpha"].toString().isEmpty();

    if (((tallAmp && ! roomAmp) || roomCab) && (float) (pic.getY() + shift) + placed.box.getHeight() * placed.scale < (float) getHeight())
        placed.scale = ((float) getHeight() - (float) (pic.getY() + shift)) / placed.box.getHeight();

    placed.origin = { (float) pic.getCentreX() - placed.box.getWidth() * placed.scale * 0.5f, (float) (pic.getY() + shift) };

    if (wideView && plate["size"].isArray())   // (the plate's own width either side of the view, as far as the page's sides)
    {
        const auto plateWidth = (float) (double) plate["size"][0];
        const auto left = jmax (0.0f, placed.box.getX() - placed.origin.x / placed.scale);
        const auto right = jmin (plateWidth, placed.box.getRight() + ((float) getWidth() - (placed.origin.x + placed.box.getWidth() * placed.scale)) / placed.scale);
        placed.origin.x -= (placed.box.getX() - left) * placed.scale;
        placed.box = placed.box.withLeft (left).withRight (right);
    }

    if (pedalsFill())   // (centred on the page, cropping a little where the window's shape differs from the plate's)
        placed.origin = { ((float) getWidth() - placed.box.getWidth() * placed.scale) * 0.5f,
                          ((float) getHeight() - placed.box.getHeight() * placed.scale) * 0.5f };

    // knobs on the gear, at the table's places
    const auto film = [&] (const String& style) { return art.image (art.knobStyle (style)["file"].toString()); };
    const auto centreOf = [&] (const String& style)
    {
        const auto c = art.knobStyle (style)["centre"];
        return c.isArray() ? Point<float> ((float) (double) c[0], (float) (double) c[1]) : Point<float> (56.0f, 56.0f);
    };
    const auto placeKnobs = [&] (Array<Knob*>& knobs, const var& table, const String& style, bool visible, float dim)
    {
        for (int i = 0; i < knobs.size(); ++i)
        {
            auto* k = knobs[i];
            const auto t = table.isArray() && i < table.size() ? table[i] : var();
            k->setVisible (visible && k->param != nullptr && t.isObject());

            if (! k->isVisible())
                continue;

            // (the table gives the knob's foot; the strip's frames say where the foot is in a frame, so the knob as seen,
            //  the frame's middle, may stand above it: the Pedals page's camera looks at the pedal from in front)
            const auto foot = centreOf (style);
            const auto fw = (float) film (style).getWidth() / Art::pixels (art.knobStyle (style));
            const auto c = fw > 0 ? placed.toPage (t["centre"]) - (foot - Point<float> (fw * 0.5f, fw * 0.5f)) * placed.scale
                                  : placed.toPage (t["centre"]);
            const auto r = (float) (double) t["radius"] * placed.scale;
            const auto d = roundToInt (jmax (28.0f, r * 2.6f));
            k->setBounds (Rectangle<int> (d, d).withCentre (c.toInt()));
            k->film = film (style);
            k->frameCentre = centreOf (style);
            k->frameScale = placed.scale;
            k->filmPixels = Art::pixels (art.knobStyle (style));
            k->dimmed = dim;
            k->ground = edges.average;
        }
    };

    const auto ampTable = plate["knobs"].isArray() ? plate["knobs"] : fallbackKnobs ({ "Gain", "Bass", "Middle", "Treble", "Presence", "Volume" }, 598.1f, 593.3f, 187.9f, 35.6f);
    placeKnobs (ampKnobs, onAmp() ? ampTable : var(), plate["knobStyle"].toString(), onAmp(),
                amp.ampSound().id.isEmpty() || ampMissing() ? 0.55f : headDim());   // (off, the knobs dim with the head and still turn)

    // the head's lamp: not a switch of its own (A16). The toggle beside it is one (the owner, 2026-12-17)
    lamp.setVisible (onAmp() && plate["on"]["at"].isArray());

    if (lamp.isVisible())
    {
        const auto at = placed.toPage (plate["on"]["at"]);
        const auto size = (float) (double) plate["on"]["size"][0] * placed.scale;
        lamp.setBounds (Rectangle<float> (at.x, at.y, size * 2.0f, size).toNearestInt());
        lamp.setHelpWords (lampLit() ? "On" : "Off", ampSwitch != nullptr ? "Lit while the amp is switched on and has an amp sound. The switch beside it turns the amp on and off."
                                                                         : "The amp is on whenever it has an amp sound.");
    }

    if (ampSwitch != nullptr)
    {
        const auto at = switchAt (plate);
        ampSwitch->setVisible (onAmp() && at.isArray());

        if (ampSwitch->isVisible())
        {
            // (the toggle's washer is 98 plate pixels across and its bat reaches 77 above the nut's middle when up, as
            //  far below when down (art/amp_page.py bat_toggle): the place to press is 100 across and 170 high, and
            //  never less than 30 points across, so it is easy to hit in a small window)
            const auto side = jmax (30.0f, 100.0f * placed.scale);
            ampSwitch->setBounds (Rectangle<float> (side, side * 1.7f).withCentre (placed.toPage (at)).toNearestInt());
            ampSwitch->toFront (false);
            ampSwitch->setHelpWords (ampOff() ? "Amp off" : "Amp on", "Amp on/off. Off: the " + instrument (amp) + " goes straight to the cab.");
            ampSwitch->setTitle (ampOff() ? "Amp, off" : "Amp, on");
        }
    }

    if (lamp.getParentComponent() == nullptr)
        addChildComponent (lamp);

    // the strip: label centred above, knob, value under, and a knob's switch (the Gate's) under its value, centred
    // (the owner, 2026-12-12); meters at the far edges
    const auto strip = stripArea();
    const auto knobSize = 40;
    const auto column = [&] (Knob* k, int centreX)
    {
        if (k == nullptr) return;
        k->setBounds (Rectangle<int> (knobSize, knobSize).withCentre ({ centreX, strip.getY() + 19 + knobSize / 2 }));
        k->ground = edges.average;
        k->dimmed = k == gateKnob && ! isOn (amp, "gateOn") ? 0.45f : 1.0f;
    };
    // (Input level, Transpose and the Gate at the left in the order the sound goes, closed up; Output level at the right,
    //  as far in from its edge as Input level is from its own: the owner, 2026-12-12)
    const auto gateX = this->gateX();
    column (inputKnob, inputX());
    column (gateKnob, gateX);
    column (outputKnob, outputX());

    if (doublerKnob != nullptr)
    {
        // DOUBLER, then OUTPUT LEVEL and its meter: the order the sound goes (07 A3, Fit; A3b)
        const auto x = doublerX();
        column (doublerKnob, x);
        doublerKnob->dimmed = isOn (amp, "doubler") ? 1.0f : 0.45f;
        doublerKnob->help = spreadHelp();
        doublerSwitch->setBounds (Rectangle<int> (26, 14).withCentre ({ x, strip.getY() + 83 }));
        doublerSwitch->setHelpWords (switchHelpName(), switchHelp());
        doublerSwitch->setTitle (isOn (amp, "doubler") ? "Doubler, on" : "Doubler, off");
        doublerNote->setVisible (doublerNoteShown());   // (its bounds after the chooser's row: below)
        doublerNote->setHelpWords (doublerNoteWords(), doublerNoteHelp());
        doublerNote->setTitle (doublerNoteWords());
        doublerNote->repaint();
    }

    if (transposer != nullptr)
    {
        transposer->setBounds (Rectangle<int> (104, knobSize).withCentre ({ transposeX(), strip.getY() + 19 + knobSize / 2 }));
        transposer->refresh();
    }

    gateSwitch->setBounds (Rectangle<int> (26, 14).withCentre ({ gateX, strip.getY() + 83 }));
    gateSwitch->setHelpWords (isOn (amp, "gateOn") ? "Gate on" : "Gate off", "Silences hiss and hum between notes." + dot + "Click to turn it " + (isOn (amp, "gateOn") ? "off" : "on"));
    // (the meters: slim, 5 points, at the far edges, with room above for the red clip mark; the component is wider than
    //  what is drawn so that it is easy to point at and click)
    inMeter.setBounds (strip.getX() + 10, strip.getY() + 6, 16, strip.getHeight() - 14);
    outMeter.setBounds (strip.getRight() - 26, strip.getY() + 6, 16, strip.getHeight() - 14);

    if (inMeter.getParentComponent() == nullptr)
    {
        addAndMakeVisible (inMeter);
        addAndMakeVisible (outMeter);
        inMeter.setInterceptsMouseClicks (true, false);
        outMeter.setInterceptsMouseClicks (true, false);
        inMeter.addMouseListener (this, false);    // (a click clears the red mark: mouseDown)
        outMeter.addMouseListener (this, false);
    }

    // the page row
    const auto row = rowArea();

    for (int i = 0; i < 3; ++i)
        tabs[i]->setBounds (Rectangle<int> (84, rowHeight).withCentre ({ row.getCentreX() + (i - 1) * 96, row.getCentreY() }));

    // the chooser: < name v >, and on the Cab page the switch at the right of the same row
    const auto c = chooserArea();
    const auto shown = ! onPedals();
    // (in the strip, under the three: as wide as the name wants, within the strip's middle; on the Cab page the switch
    //  stands at its right, so the whole row is centred)
    // (centred: the picker's middle on the page's middle, under Amp's middle, the Cab switch hanging at its right;
    //  not centred (too narrow): the whole row centred in the gap, as before)
    const auto centred = chainCentred();
    // (centred: the picker's left half must stay clear of the left group, its right half and the Cab switch clear of
    //  the right group; not centred: the whole row within the gap)
    const auto switchW = onCab() ? 76 : 0;
    const auto room = centred ? jmin (2 * (getWidth() / 2 - leftGroupEnd() - 4), 2 * (rightGroupStart() - 4 - switchW - getWidth() / 2)) - 72
                              : c.getWidth() - 8 - 72 - switchW;
    // (below 160 the name takes what room there is, at least 100, and its words shorten)
    const auto nameW = room < 160 ? jmax (100, room)
                                  : jlimit (160, jmin (300, room), GlyphArrangement::getStringWidthInt (ui::font (14.0f, ui::Weight::bold), nameButton->words) + 60);
    const auto rowW = nameW + 72 + (onCab() && ! centred ? 76 : 0);
    const auto x0 = c.getCentreX() - rowW / 2;
    previous->setBounds (x0, c.getY(), 32, 32);
    nameButton->setBounds (x0 + 36, c.getY(), nameW, 32);
    next->setBounds (nameButton->getRight() + 4, c.getY(), 32, 32);
    cabSwitch->setBounds (next->getRight() + 12, c.getY(), 64, 32);

    for (auto* b : { nameButton, previous, next })
        b->setVisible (shown);

    cabSwitch->setVisible (onCab());

    const auto cabs = onCab();
    const auto chosen = cabs ? amp.cab() : amp.ampSound();
    nameButton->words = chosen.id.isEmpty() ? (cabs ? String ("No cab") : String ("No amp sound")) : nameOf (chosen);
    nameButton->setHelpWords (cabs ? "Cab" : "Amp sound", (cabs ? "The cab " : "The amp sound ") + whose (amp) + String (" plays through.") + dot + "Click: the list");
    previous->setHelpWords ("Previous", cabs ? "The cab before this one in the list." : "The amp sound before this one in the list.");
    next->setHelpWords ("Next", cabs ? "The cab after this one in the list." : "The amp sound after this one in the list.");
    cabSwitch->setHelpWords (isOn (amp, "cabOn") ? "Cab on" : "Cab off", isOn (amp, "cabOn") ? "Click to hear the amp without the cab." : "Click to hear the amp through the cab.");

    for (auto* b : presses)
        b->repaint();

    // the line under the cab's picture, or under the chooser on the Amp page
    lineArea = {};

    if ((onCab() && kind == CardKind::none) || onAmp())
        lineArea = Rectangle<int> (getWidth(), 20).withY (stripHeight + 1);   // (under the strip: clear of the gear and the mic stand)
    else if (onPedals())
        lineArea = Rectangle<int> (getWidth(), 20).withY (stripHeight + 1);   // (what was said, Edit's line, the band's limit: A17.3, A17.9)

    // Edit pedals, in the chooser's place on the Pedals page (A17.3)
    editButton->setVisible (onPedals() && board::ready());

    if (editButton->isVisible())
    {
        const auto words = editing ? String ("Done") : String ("Edit pedals");
        const auto w = GlyphArrangement::getStringWidthInt (ui::font (13.0f, ui::Weight::medium), words) + (editing ? 36 : 54);
        editButton->setBounds (Rectangle<int> (w, 30).withCentre ({ c.getCentreX(), c.getY() + 16 }));
        editButton->enabled = ! recording();
        editButton->setTitle (words);
        editButton->setHelpWords (words, recording() ? String ("Not while recording: press Stop first.")
                                       : editing ? String ("Done: back to playing. Escape, Return or E do the same.")
                                                 : "Edit pedals: add, take off and move the pedals on " + playerWord() + "'s board. Key: E.");
    }

    if (onPedals())
        layoutBoard();
    else
    {
        for (auto* each : bodies)         each->setVisible (false);
        for (auto* each : boardKnobs)     each->setVisible (false);
        for (auto* each : boardPresses)   each->setVisible (false);
        undoLink->setVisible (false);
        savedLink->setVisible (false);
    }

    if (doublerNote != nullptr)   // (its room depends on the chooser's row and Edit pedals, placed above)
        doublerNote->setBounds (doublerNoteArea());

    if (list != nullptr)
        list->refill();

    if (adding != nullptr)
        adding->setBounds (getLocalBounds());
}

void Page::compose (float k)
{
    // The page's picture, drawn once for this size and state: one flat charcoal ground on every page, the Stage's own
    // panel, so the amp reads as part of the Stage (the owner, 2026-12-17: "use a charcoal background on all pages now that
    // we don't have the gear room. The cab should end where it ends, not get stretched"). The gear is cut out of its plate
    // (page.json "alpha", art/amp_page_cutout.py) and drawn once at the plate's scale, nothing stretched past it; a cab
    // stands on its own soft floor shadow. Dimmed (no sound, a missing one, Cab off), the gear fades toward the ground.
    auto& art = Art::get();
    const auto plate = art.plate (plateKey());
    const auto cut = plate["alpha"].toString();
    const auto image = pedalsFill() ? boardImage()
                     : cut.isNotEmpty() ? art.cutout (plate["file"].toString(), cut)
                                        : art.image (plate["file"].toString());

    // k: the screen's pixels per point where it is drawn (paint's). Not Component::getApproximateScaleFactorForComponent,
    // which counts only the components' own transforms, 1 on a Retina screen: the page was composed at 1x and doubled
    // when painted, a third of the fine detail of the plate lost (measured 2026-12-18 on the grille: 0.030 of edge
    // energy shown against 0.090 for the plate drawn straight at 2x).
    composedScale = k;
    composed = Image (Image::RGB, jmax (1, roundToInt (getWidth() * k)), jmax (1, roundToInt (getHeight() * k)), false);
    Graphics g (composed);
    g.addTransform (AffineTransform::scale (k));
    const auto all = getLocalBounds().toFloat();
    const auto area = placed.area();
    const auto dim = plateDim();

    // (a plate with no cut-out, the old pictures on a plain wall: the wall is found and taken away, as before)
    const auto key = plateKey() + "|" + placed.box.toString();
    if (cut.isEmpty() && ! pedalsFill() && backdropKey != key)
    {
        backdrop = backdropOf (image, placed.box.toNearestInt(), onPedals());
        backdropKey = key;
    }

    backdrop.ground = pt::bg3;   // (the Stage's window panel, which this page fills)
    edges.average = backdrop.ground;
    g.setColour (backdrop.ground);
    g.fillRect (all);

    if (! image.isValid())
        return;

    Image layer (Image::ARGB, jmax (1, roundToInt (area.getWidth() * k)), jmax (1, roundToInt (area.getHeight() * k)), true);
    Image base;
    {
        Graphics lg (layer);
        lg.setImageResamplingQuality (Graphics::highResamplingQuality);
        const auto src = placed.box;
        const auto ip = pedalsFill() ? 1.0f : Art::pixels (plate);   // (the picture's pixels per plate pixel)
        lg.drawImage (image, 0, 0, layer.getWidth(), layer.getHeight(), roundToInt (src.getX() * ip), roundToInt (src.getY() * ip), roundToInt (src.getWidth() * ip), roundToInt (src.getHeight() * ip));
        base = layer.createCopy();   // (the plate alone: what the layers below add to it is kept, wall or not)

        const auto over = [&] (const String& file, const String& alpha, const var& at, const var& size, bool feather)
        {
            const auto im = alpha.isNotEmpty() ? art.cutout (file, alpha, feather ? 16 : 0)
                          : feather ? art.feathered (file, 16) : art.image (file);

            if (! im.isValid() || ! at.isArray())
                return;

            const auto x = ((float) (double) at[0] - src.getX()) * layer.getWidth() / src.getWidth();
            const auto y = ((float) (double) at[1] - src.getY()) * layer.getHeight() / src.getHeight();
            const auto w = (float) (size.isArray() ? (double) size[0] : im.getWidth()) * layer.getWidth() / src.getWidth();
            const auto h = (float) (size.isArray() ? (double) size[1] : im.getHeight()) * layer.getHeight() / src.getHeight();
            lg.drawImage (im, Rectangle<float> (x, y, w, h));
        };

        /*  The head's toggle (the owner, 2026-12-17): its own small picture for each position, the lever up (on) or down
            (off), the panel round it fading into the plate (art/amp_page.py job_lever). Laid before the lamp, whose lit
            picture reaches over the toggle's edge. */
        if (onAmp() && plate["lever"].isObject())
        {
            const auto lever = plate["lever"][ampOff() ? "down" : "up"];
            over (lever["file"].toString(), {}, lever["at"], lever["size"], false);
        }

        if (lampLit())   // (lit when the amp plays: switched on, with a sound. Dark with no sound, A16, and when switched off)
            over (plate["on"]["file"].toString(), {}, plate["on"]["at"], plate["on"]["size"], false);

        // The head switched off: drawn a little toward the ground, down to where it stands on the cab (the plate's
        // `cabTop`, with a few rows to cross over in); the cab keeps its full strength.
        if (const auto hd = headDim(); hd < 1.0f && cut.isNotEmpty() && plate.hasProperty ("cabTop"))
        {
            const auto top = ((float) (double) plate["cabTop"] - src.getY()) * (float) layer.getHeight() / src.getHeight();
            const auto rows = jmax (2.0f, 10.0f * (float) layer.getHeight() / src.getHeight());
            Image::BitmapData data (layer, Image::BitmapData::readWrite);

            for (int y = 0; y < layer.getHeight() && (float) y < top; ++y)
            {
                const auto t = jlimit (0.0f, 1.0f, (top - (float) y) / rows);
                const auto a = 1.0f - (1.0f - hd) * t;

                for (int x = 0; x < layer.getWidth(); ++x)
                    data.setPixelColour (x, y, data.getPixelColour (x, y).withMultipliedAlpha (a));
            }
        }

        if (onCab())   // (one microphone position: every cab is one file, so the microphone stands in the middle: A4)
        {
            const auto mic = plate["mics"]["Middle"];
            over (mic["file"].toString(), mic["alpha"].toString(), mic["at"], mic["size"], true);
        }
    }

    if (! pedalsFill() && cut.isEmpty())
    {
        // the gear only: the wall is taken away (the ground shows), the gear fading into it at its edges; the floor and
        // anything else reaching the plate's own edges fade over 24 points there
        const auto lw = (float) layer.getWidth(), lh = (float) layer.getHeight();
        const auto atLeft = area.getX() <= 0.5f, atTop = area.getY() <= 0.5f;
        const auto atRight = area.getRight() >= all.getRight() - 0.5f, atBottom = area.getBottom() >= all.getBottom() - 0.5f;
        Image::BitmapData data (layer, Image::BitmapData::readWrite);
        const Image::BitmapData plateOnly (base, Image::BitmapData::readOnly);

        // (a layer laid over the plate, the microphone and its stand above all, stands partly in front of the wall:
        //  where it differs from the plate it is gear, and stays; the two renders' own small noise is let go)
        const auto added = [&] (int x, int y)
        {
            const auto a = data.getPixelColour (x, y), b = plateOnly.getPixelColour (x, y);
            const auto d = (float) (std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue()));
            const auto t = jlimit (0.0f, 1.0f, (d - 18.0f) / 30.0f);
            return t * t * (3.0f - 2.0f * t);
        };

        for (int y = 0; y < layer.getHeight(); ++y)
            for (int x = 0; x < layer.getWidth(); ++x)
            {
                const auto px = placed.box.getX() + ((float) x + 0.5f) * placed.box.getWidth() / lw;
                const auto py = placed.box.getY() + ((float) y + 0.5f) * placed.box.getHeight() / lh;
                // (an edge of the plate that is at the page's own edge does not fade: the floor runs out to it)
                const auto edge = jmin (atLeft ? 1.0e6f : (float) x, atTop ? 1.0e6f : (float) y,
                                        atRight ? 1.0e6f : lw - 1.0f - (float) x, atBottom ? 1.0e6f : lh - 1.0f - (float) y);
                // (the Pedals page: the board's top fades over 72 points into the ground, so the board and the strip read as
                //  one surface; elsewhere 24)
                const auto top = onPedals() ? jlimit (0.0f, 1.0f, (float) y / (72.0f * k)) : 1.0f;
                const auto a = jmin (jmax (backdrop.keepAt (px, py), added (x, y)), jlimit (0.0f, 1.0f, edge / (24.0f * k)), top * top * (3.0f - 2.0f * top)) * dim;

                if (a < 0.999f)
                    data.setPixelColour (x, y, data.getPixelColour (x, y).withMultipliedAlpha (a));
            }
    }

    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (pedalsFill() || cut.isNotEmpty() ? dim : 1.0f);   // (the board, or the cut-out gear, dims as a whole, toward the ground)
    g.drawImage (layer, area);
    g.setOpacity (1.0f);

    // (where gear runs out of its plate inside the page, a 4 x 12 wider than the frame, the cab below the head: it fades
    //  into the ground over 48 points there rather than ending in a straight cut. Edges outside the page are not seen)
    if (cut.isNotEmpty() && ! pedalsFill())
    {
        constexpr auto fade = 48.0f;
        const auto clear = backdrop.ground.withAlpha (0.0f);
        const auto edge = [&] (Rectangle<float> band, Point<float> from, Point<float> to)
        {
            if (band.intersects (all))
            {
                g.setGradientFill (ColourGradient (backdrop.ground, from, clear, to, false));
                g.fillRect (band);
            }
        };

        if (area.getX() > 0.5f)
            edge (area.withWidth (fade), area.getTopLeft(), area.getTopLeft().translated (fade, 0.0f));
        if (area.getRight() < all.getRight() - 0.5f)
            edge (area.withLeft (area.getRight() - fade), area.getTopRight(), area.getTopRight().translated (-fade, 0.0f));
        if (area.getBottom() < all.getBottom() - 0.5f)
            edge (area.withTop (area.getBottom() - fade), area.getBottomLeft(), area.getBottomLeft().translated (0.0f, -fade));
    }
}

//==============================================================================
void Page::paint (Graphics& g)
{
    // (composed for the pixels it lands on: 2 per point on a Retina screen, 1 on another; made again if the window moves
    //  to a screen of the other kind)
    const auto k = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());

    if (! composed.isValid() || composedScale != k)
        compose (k);

    g.drawImage (composed, getLocalBounds().toFloat());
    paintStrip (g);

    // the knob names on the gear, in the panel's print colour (dark on a light panel, light on a dark one)
    auto& art = Art::get();
    const auto plate = art.plate (plateKey());
    const auto image = plate["alpha"].toString().isNotEmpty() ? art.cutout (plate["file"].toString(), plate["alpha"].toString())
                                                               : art.image (plate["file"].toString());
    const auto ip = Art::pixels (plate);

    for (auto* knobs : { &ampKnobs })
        for (auto* k : *knobs)
            if (k->isVisible())
            {
                const auto c = k->getBounds().toFloat().getCentre();
                const auto r = k->getWidth() / 2.6f;
                auto ink = warm1;

                if (image.isValid())
                {
                    const auto p = (placed.box.getTopLeft() + (Point<float> (c.x, c.y + r * 1.9f) - placed.origin) / placed.scale) * ip;
                    const auto px = image.getPixelAt (jlimit (0, image.getWidth() - 1, roundToInt (p.x)), jlimit (0, image.getHeight() - 1, roundToInt (p.y)));
                    ink = px.getPerceivedBrightness() > 0.42f ? Colour (0xff1d1a16) : Colour (0xffeee3cf);
                }

                g.setColour (ink.withMultipliedAlpha (k->dimmed < 1.0f ? 0.7f : 1.0f));
                g.setFont (ui::font (jlimit (9.0f, 13.0f, r * 0.62f), ui::Weight::medium));
                g.drawText (k->name.toUpperCase(), Rectangle<float> (r * 6.0f, r * 1.0f).withCentre ({ c.x, c.y + r * 1.75f }), Justification::centred);
            }

    // under the chooser: what was just said, the cab's reminder, or the one-time line (A4, A6, A7)
    if (onAmp() && ! lineArea.isEmpty())
    {
        const auto text = ampLine();
        g.setColour (said.isNotEmpty() ? ui::lit : readable (warm2, lineArea));
        g.setFont (ui::small());
        g.drawText (text, lineArea, Justification::centred);
    }

    if (onCab() && ! lineArea.isEmpty())
    {
        const auto s = library.find (amp.ampSound().id);
        String text = amp.cab().id.isEmpty() ? String ("No impulse response yet: you hear the amp without a speaker cabinet, so it may sound thin and fizzy. Add one above.")
                    : ! isOn (amp, "cabOn") ? (s && s->includesSpeaker ? String ("This amp sound already includes its speaker, so the cab is off. Turn it on to add a second one.")
                                                                       : String ("Cab off: you hear the amp without its speaker cabinet. Most amp sounds sound thin and fizzy like this."))
                    : String ("This cab has one microphone position.");

        if (said.isNotEmpty())
            text = said;

        g.setColour (said.isNotEmpty() ? ui::lit : readable (warm2, lineArea));
        g.setFont (ui::small());
        g.drawText (text, lineArea, Justification::centred);
    }

    if (onPedals() && board::ready())
        paintBoard (g);
}

void Page::paintOverChildren (Graphics& g)
{
    // a pedal picked up (A17.3, the coordinator after edit-drag.png): whole, 4 % larger, a large soft shadow, over
    // everything; photoreal art does not read through itself
    if (dragFrom >= 0 && dragImage.isValid() && onPedals())
    {
        const auto all = spots();

        if (isPositiveAndBelow (dragFrom, all.size()))
        {
            const auto from = all[dragFrom].body;
            const auto at = Rectangle<float> (from.getWidth(), from.getHeight()).withPosition (dragAt - dragGrab).translated (0.0f, -24.0f);
            const auto big = at.withSizeKeepingCentre (at.getWidth() * 1.04f, at.getHeight() * 1.04f);
            Path outline;
            outline.addRoundedRectangle (big.reduced (6.0f), 20.0f * placed.scale);
            DropShadow (Colours::black.withAlpha (0.6f), 46, { 10, 30 }).drawForPath (g, outline);
            g.setOpacity (1.0f);   // (the shadow leaves its colour's 60 % as the context's opacity, which an image is drawn at)
            g.drawImage (dragImage, big);
        }
    }

    if (dragWords.isNotEmpty())
    {
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRect (getLocalBounds().withTrimmedTop (stripHeight));
        const auto ok = dragWords.startsWith ("Drop");
        g.setColour (ok ? ui::lit : ui::warn);
        g.drawRoundedRectangle (getLocalBounds().withTrimmedTop (stripHeight).reduced (12).toFloat(), 8.0f, 2.0f);
        g.setFont (ui::font (15.0f, ui::Weight::bold));
        g.drawFittedText (dragWords, getLocalBounds().withTrimmedTop (stripHeight).reduced (60), Justification::centred, 3);
    }
}

void Page::paintStrip (Graphics& g)
{
    const auto strip = stripArea();
    const auto divider = edges.average.darker (0.3f);

    // no fill and no band: one hairline under the strip, a slightly darker shade of the same ground (the owner)
    g.setColour (divider);
    g.fillRect (Rectangle<int> (strip.getWidth() - 32, 1).withPosition (16, strip.getBottom() - 1));

    const auto labelled = [&] (Knob* k, const String& label)
    {
        if (k == nullptr) return;
        const auto c = k->getBounds().getCentreX();
        g.setColour (warm2.withMultipliedAlpha (k->dimmed));
        g.setFont (ui::font (10.0f, ui::Weight::medium));
        const auto w = (int) (GlyphArrangement::getStringWidth (ui::font (10.0f, ui::Weight::medium), label) + label.length() * 0.8f);
        g.drawText (label, Rectangle<int> (w + 4, 14).withCentre ({ c, strip.getY() + 10 }), Justification::centred);
        g.setColour (warm1.withMultipliedAlpha (k->dimmed));
        g.setFont (ui::numbers (11.0f));
        g.drawText (k->readOut(), Rectangle<int> (110, 16).withCentre ({ c, k->getBottom() + 8 }), Justification::centred);
    };

    // (no arrows between Pedals, Amp and Cab: the owner, 2026-12-12)

    labelled (inputKnob, "INPUT LEVEL");
    labelled (gateKnob, "GATE");

    if (transposer != nullptr)   // (its title centred above, its words under, as the knobs' read-outs)
    {
        const auto c = transposer->getBounds().getCentreX();
        const auto n = transposer->value();
        g.setColour (warm2);
        g.setFont (ui::font (10.0f, ui::Weight::medium));
        g.drawText ("TRANSPOSE", Rectangle<int> (100, 14).withCentre ({ c, strip.getY() + 10 }), Justification::centred);
        g.setColour (warm1);
        g.setFont (n != 0 ? ui::font (11.0f, ui::Weight::medium) : ui::font (11.0f));
        g.drawText (transposeWords (n), Rectangle<int> (140, 16).withCentre ({ c, transposer->getBottom() + 8 }), Justification::centred);
    }
    labelled (doublerKnob, "DOUBLER");
    labelled (outputKnob, "OUTPUT LEVEL");

    // The two meters (the owner, 2026-12-12): slim (5 points), a thin outline, off-white filling it, red only at the
    // top of the scale, with a red mark above that holds 3 s and clears on a click. One bar each: the guitar comes in
    // mono. The input's good zone is two short green marks beside it, outside the bar (A3).
    const auto meter = [&] (Rectangle<int> component, float level, float hold, bool zone, bool red, bool zoneOnLeft)
    {
        const auto f = Rectangle<float> (5.0f, (float) component.getHeight() - 8.0f).withCentre ({ component.toFloat().getCentreX(), component.toFloat().getCentreY() + 4.0f });
        g.setColour (warm1.withAlpha (0.55f));
        g.drawRect (f, 0.8f);
        const auto inside = f.reduced (1.4f);
        const auto share = ui::meterPosition (level);
        g.setColour (red ? ui::meterHi : warm1);
        g.fillRect (inside.withTrimmedTop (inside.getHeight() * (1.0f - share)));

        if (hold > 0.0f)
        {
            g.setColour (red ? ui::meterHi : warm1);
            g.fillRect (inside.getX(), inside.getBottom() - inside.getHeight() * ui::meterPosition (hold), inside.getWidth(), 1.0f);
        }

        // the clip mark, above the bar
        const auto mark = Rectangle<float> (5.0f, 4.0f).withCentre ({ f.getCentreX(), f.getY() - 5.0f });
        if (red)   { g.setColour (ui::meterHi); g.fillRect (mark); }
        else       { g.setColour (warm1.withAlpha (0.35f)); g.drawRect (mark, 0.8f); }

        if (zone)   // (the good zone: two short green marks beside the bar, at its ends, joined by a faint line)
        {
            const auto yOf = [&] (float db) { return inside.getBottom() - inside.getHeight() * ui::meterPosition (Decibels::decibelsToGain (db)); };
            const auto x = zoneOnLeft ? f.getX() - 4.0f : f.getRight() + 2.0f;
            g.setColour (ui::ok.withAlpha (0.45f));
            g.fillRect (x + 0.5f, yOf (zoneHighDb), 1.0f, yOf (zoneLowDb) - yOf (zoneHighDb));
            g.setColour (ui::ok);
            g.fillRect (x, yOf (zoneHighDb) - 0.75f, 2.5f, 1.5f);
            g.fillRect (x, yOf (zoneLowDb) - 0.75f, 2.5f, 1.5f);
        }
    };

    const auto nowMs = Time::getMillisecondCounter();
    meter (inMeter.getBounds(), inLevel, inHold, true, nowMs < inRedUntil, false);
    meter (outMeter.getBounds(), outLevel, outHold, false, nowMs < outRedUntil, false);

    if (const auto coach = coachWords(); coach.isNotEmpty())   // (coachArea() is wide enough for the longer one: describe() "coachNeeds")
    {
        g.setColour (readable (warm2, coachArea()));
        g.setFont (ui::small());
        g.drawText (coach, coachArea(), Justification::centredLeft);
    }
}

void Page::drawTab (Graphics& g, Press& b, Processor::View v)
{
    // The chain, in the order the sound flows (Pedals, then Amp, then Cab): our own single-weight outline drawings of a
    // pedal, a head and a cab in warm off-white on the surface (the owner, 2026-12-12). The page in view is full
    // strength and underlined; a part that is off is dimmed and says so.
    const auto on = amp.view == v;
    const auto noCab = v == Processor::View::cab && amp.cab().id.isEmpty();
    // (the Pedals tile: one pedal drawn, the word "Pedals" (dimmed when none is on), "No pedals" when the
    //  board is empty, dimmed like No cab: A17.2)
    const auto onBoard = v == Processor::View::pedals ? amp.board() : Array<Processor::BoardEntry>();
    auto anyOn = false;
    for (auto& e : onBoard) anyOn = anyOn || pedalOn (e);
    const auto noPedals = v == Processor::View::pedals && onBoard.isEmpty();
    const auto off = (v == Processor::View::pedals && ! anyOn) || (v == Processor::View::cab && (! isOn (amp, "cabOn") || noCab))
                  || (v == Processor::View::amp && ampOff());   // (the head's own switch: the owner, 2026-12-17)
    const auto box = Rectangle<float> (56, 40).withCentre ({ b.getWidth() * 0.5f, 22.0f });
    const auto inkBox = Rectangle<int> (56, 40).withCentre ({ b.getX() + b.getWidth() / 2, b.getY() + 22 });
    const auto ink = readable (warm1, inkBox).withAlpha ((on ? 1.0f : b.isMouseOver() ? 0.85f : 0.7f) * (off || noPedals ? 0.45f : 1.0f));
    const PathStrokeType line (1.4f, PathStrokeType::curved, PathStrokeType::rounded);
    g.setColour (ink);
    Path p;

    if (v == Processor::View::pedals)   // (one pedal, however many the board has: the owner, 2026-12-14)
    {
        const auto body = Rectangle<float> (22, 34).withCentre (box.getCentre());
        p.addRoundedRectangle (body, 4.0f);
        p.addEllipse (Rectangle<float> (6, 6).withCentre ({ body.getX() + 6.5f, body.getY() + 8.0f }));
        p.addEllipse (Rectangle<float> (6, 6).withCentre ({ body.getRight() - 6.5f, body.getY() + 8.0f }));
        p.addEllipse (Rectangle<float> (8, 8).withCentre ({ body.getCentreX(), body.getBottom() - 8.0f }));
        g.strokePath (p, line);
        g.fillEllipse (Rectangle<float> (2.2f, 2.2f).withCentre ({ body.getCentreX(), body.getY() + 15.0f }));
    }
    else if (v == Processor::View::amp)
    {
        const auto body = Rectangle<float> (50, 22).withCentre (box.getCentre().translated (0, 2));
        p.addRoundedRectangle (body, 3.0f);
        p.startNewSubPath (body.getX() + 3.0f, body.getY() + 12.0f);
        p.lineTo (body.getRight() - 3.0f, body.getY() + 12.0f);
        p.startNewSubPath (body.getCentreX() - 9.0f, body.getY());
        p.lineTo (body.getCentreX() - 7.0f, body.getY() - 4.0f);
        p.lineTo (body.getCentreX() + 7.0f, body.getY() - 4.0f);
        p.lineTo (body.getCentreX() + 9.0f, body.getY());
        g.strokePath (p, line);

        for (int i = 0; i < 6; ++i)
            g.fillEllipse (Rectangle<float> (2.4f, 2.4f).withCentre ({ body.getX() + 11.0f + i * 5.6f, body.getY() + 17.0f }));
    }
    else
    {
        const auto look = cabLook();
        const auto tall = look == "4x12" || look == "4x10";
        const auto body = Rectangle<float> (tall ? 34.0f : 44.0f, tall ? 34.0f : 28.0f).withCentre (box.getCentre());
        p.addRoundedRectangle (body, 3.0f);
        const auto speakers = look == "1x12" ? 1 : look == "2x12" ? 2 : 4;
        const auto rad = look == "4x10" ? 5.2f : speakers == 4 ? 6.0f : 8.0f;

        for (int i = 0; i < speakers; ++i)
        {
            const auto cx = speakers == 1 ? body.getCentreX() : speakers == 2 ? body.getCentreX() + (i == 0 ? -10.0f : 10.0f) : body.getCentreX() + (i % 2 == 0 ? -8.0f : 8.0f);
            const auto cy = speakers == 4 ? body.getCentreY() + (i < 2 ? -8.0f : 8.0f) : body.getCentreY();
            p.addEllipse (Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre ({ cx, cy }));
        }

        g.strokePath (p, line);
    }

    // ("No cab" when none is chosen; "Cab", dimmed, for one that is there and switched off. Held to 4.5:1 against
    //  the surface behind it, on every plate)
    const auto word = v == Processor::View::pedals ? "Pedals" : v == Processor::View::amp ? "Amp" : "Cab";
    const auto words = noCab ? String ("No cab") : noPedals ? String ("No pedals") : word   /* (the tiles are just Pedals and Cab, dimmed when off: the owner, 2026-12-14) */;
    const auto label = Rectangle<int> (b.getWidth(), 14).withPosition (b.getX(), b.getY() + 44);
    const auto text = readable (on ? warm1 : warm2, label);
    g.setColour (text);
    g.setFont (on ? ui::strong() : ui::small());
    g.drawText (words, 0, 44, b.getWidth(), 14, Justification::centred);

    if (on)
    {
        const auto w = GlyphArrangement::getStringWidthInt (ui::strong(), words) + 6;
        g.fillRect ((b.getWidth() - w) / 2, 58, w, 2);
    }
}

void Page::drawArrow (Graphics& g, Press& b, const String& which)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (chooserFill.withAlpha (b.isMouseOver() ? 0.8f : 0.7f));
    g.fillRoundedRectangle (r, 3.0f);
    Path p;
    const auto c = r.getCentre();
    const auto s = which == "<" ? -1.0f : 1.0f;
    p.startNewSubPath (c.x - 3.0f * s, c.y - 6.0f);
    p.lineTo (c.x + 3.0f * s, c.y);
    p.lineTo (c.x - 3.0f * s, c.y + 6.0f);
    g.setColour (library.sounds (onCab()).isEmpty() ? warm3 : warm1);
    g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
}

void Page::drawName (Graphics& g, Press& b)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (chooserFill.withAlpha (b.isMouseOver() || list != nullptr ? 0.8f : 0.7f));
    g.fillRoundedRectangle (r, 3.0f);
    const auto none = (onCab() ? amp.cab() : amp.ampSound()).id.isEmpty();
    const auto missing = onCab() ? cabMissing() : ampMissing();
    g.setColour (missing ? ui::warn : warm1);
    g.setFont (none ? ui::font (14.0f) : ui::font (14.0f, ui::Weight::bold));
    g.drawText (b.words, r.reduced (12, 0).withTrimmedRight (18), Justification::centredLeft);
    Path caret;
    caret.addTriangle (r.getRight() - 20, r.getCentreY() - 2, r.getRight() - 12, r.getCentreY() - 2, r.getRight() - 16, r.getCentreY() + 3);
    g.setColour (warm1);
    g.fillPath (caret);
}

//==============================================================================
var Page::describe() const
{
    auto* o = new DynamicObject();
    o->setProperty ("page", onPedals() ? "pedals" : onCab() ? "cab" : "amp");
    o->setProperty ("fill", pedalsFill());
    {
        const auto a = placed.area();
        o->setProperty ("covers", a.getX() <= 0.5f && a.getY() <= 0.5f && a.getRight() >= (float) getWidth() - 0.5f && a.getBottom() >= (float) getHeight() - 0.5f);
    }
    o->setProperty ("plate", plateKey());

    // the one surface, by numbers (the owner, 2026-12-12): the colour behind INPUT LEVEL, behind the chain, beside the
    // chooser and 20 points above the plate's gear
    {
        auto* samples = new DynamicObject();
        const auto hex = [&] (Rectangle<int> r) { return behind (r).toDisplayString (false); };
        if (inputKnob != nullptr)
            samples->setProperty ("input", hex (Rectangle<int> (60, 10).withCentre ({ inputKnob->getBounds().getCentreX(), stripArea().getY() + 15 })));
        samples->setProperty ("chain", hex (Rectangle<int> (20, 10).withCentre ({ (tabs[0]->getRight() + tabs[1]->getX()) / 2, tabs[0]->getY() + 52 })));
        samples->setProperty ("chooser", hex (Rectangle<int> (30, 16).withCentre ({ previous->getX() - 60, previous->getBounds().getCentreY() })));
        const auto gearTop = placed.toPage (Point<float> ((float) backdrop.gear.getCentreX(), (float) backdrop.gear.getY()));
        samples->setProperty ("aboveGear", hex (Rectangle<int> (30, 6).withCentre ({ roundToInt (gearTop.x), roundToInt (gearTop.y) - 20 })));
        samples->setProperty ("ground", backdrop.ground.toDisplayString (false));
        samples->setProperty ("gear", backdrop.gear.toString());
        o->setProperty ("samples", var (samples));
    }
    o->setProperty ("art", Art::get().ok());
    o->setProperty ("dim", plateDim());

    if (ampSwitch != nullptr)   // (the head's toggle: where it is pressed, how it stands, what the lamp and the head show)
    {
        auto* sw = new DynamicObject();
        sw->setProperty ("shown", ampSwitch->isVisible());
        sw->setProperty ("on", ! ampOff());
        const auto r = ampSwitch->getBounds();
        sw->setProperty ("rect", Array<var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() });
        sw->setProperty ("helpName", ampSwitch->getProperties()[ui::helpNameId].toString());
        sw->setProperty ("help", ampSwitch->getProperties()[ui::helpTextId].toString());
        sw->setProperty ("lamp", lampLit());
        sw->setProperty ("lampHelpName", lamp.getProperties()[ui::helpNameId].toString());
        sw->setProperty ("headDim", headDim());
        o->setProperty ("ampSwitch", var (sw));
    }

    // The keys' ring (keys, at the top): whether Tab has brought the keys to a control since the last press of the
    // mouse, and the control that draws the ring now ("" after any click).
    {
        auto* has = dynamic_cast<Control*> (Component::getCurrentlyFocusedComponent());
        o->setProperty ("keysInUse", keys::inUse());
        o->setProperty ("keysRing", has != nullptr && isParentOf (has) && has->keysRing() ? has->getProperties()[ui::helpNameId].toString() : String());
    }

    o->setProperty ("chooser", onPedals() ? String() : nameButton->words);
    o->setProperty ("card", card->isVisible() ? card->title : String());
    o->setProperty ("cardText", card->isVisible() ? card->text : String());
    o->setProperty ("cardFoot", card->isVisible() ? card->foot : String());
    o->setProperty ("cardButtons", card->isVisible() ? card->first.getButtonText() + (card->second.isVisible() ? " | " + card->second.getButtonText() : String()) : String());
    o->setProperty ("said", said);
    o->setProperty ("line", onAmp() ? ampLine() : String());
    o->setProperty ("found", found);
    o->setProperty ("drag", dragWords);
    o->setProperty ("list", list != nullptr);
    o->setProperty ("noteGone", amp.noteGone);
    o->setProperty ("inputKnob", inputKnob != nullptr);
    {
        // the strip's layout (the owner, 2026-12-12): slim meters, the chain and the chooser in the strip, no arrows
        auto* l = new DynamicObject();
        const auto rect = [] (Rectangle<int> r) { Array<var> a { r.getX(), r.getY(), r.getWidth(), r.getHeight() }; return var (a); };
        l->setProperty ("strip", stripHeight);
        l->setProperty ("meterWidth", 5);
        l->setProperty ("inMeter", rect (inMeter.getBounds()));
        l->setProperty ("outMeter", rect (outMeter.getBounds()));
        l->setProperty ("inRed", Time::getMillisecondCounter() < inRedUntil);
        l->setProperty ("outRed", Time::getMillisecondCounter() < outRedUntil);
        l->setProperty ("arrows", 0);
        Array<var> t;
        for (auto* each : tabs) t.add (rect (each->getBounds()));
        l->setProperty ("tabs", t);
        l->setProperty ("chooser", rect (nameButton->isVisible() ? previous->getBounds().getUnion (next->getBounds()) : Rectangle<int>()));
        l->setProperty ("cabSwitch", rect (cabSwitch->isVisible() ? cabSwitch->getBounds() : Rectangle<int>()));
        l->setProperty ("coach", rect (coachArea()));
        l->setProperty ("coachNeeds", jmax (GlyphArrangement::getStringWidthInt (ui::small(), "Play something: the bar should move."),
                                            GlyphArrangement::getStringWidthInt (ui::small(), "Play loud: the bar should reach the green.")));
        l->setProperty ("gateSwitch", rect (gateSwitch->getBounds()));
        l->setProperty ("outputX", outputKnob != nullptr ? outputKnob->getBounds().getCentreX() : 0);
        l->setProperty ("picture", rect (pictureArea()));
        l->setProperty ("centred", chainCentred());
        l->setProperty ("pageCentre", getWidth() * 0.5);
        l->setProperty ("ampTabCentre", tabs[1]->getBounds().toFloat().getCentreX());
        l->setProperty ("tabsCentre", (tabs[0]->getBounds().toFloat().getX() + tabs[2]->getBounds().toFloat().getRight()) * 0.5f);
        l->setProperty ("pickerCentre", nameButton->isVisible() ? (previous->getBounds().toFloat().getX() + next->getBounds().toFloat().getRight()) * 0.5f : -1.0f);
        l->setProperty ("gearCentre", placed.area().getCentreX());
        l->setProperty ("leftGroupRight", leftGroupEnd());
        l->setProperty ("rightGroupLeft", rightGroupStart());
        o->setProperty ("layout", var (l));
    }

    if (transposer != nullptr)
    {
        auto* t = new DynamicObject();
        t->setProperty ("value", transposer->value());
        t->setProperty ("number", transposeNumber (transposer->value()));
        t->setProperty ("words", transposeWords (transposer->value()));
        t->setProperty ("helpName", transposer->helpName());
        t->setProperty ("help", transposer->helpText());
        t->setProperty ("x", transposer->getBounds().getCentreX());
        t->setProperty ("y", transposer->getBounds().getCentreY());
        t->setProperty ("left", transposer->getX());
        t->setProperty ("gateX", gateKnob != nullptr ? gateKnob->getBounds().getCentreX() : 0);
        t->setProperty ("inputX", inputKnob != nullptr ? inputKnob->getBounds().getCentreX() : 0);
        t->setProperty ("outputX", outputKnob != nullptr ? outputKnob->getBounds().getCentreX() : 0);
        t->setProperty ("width", transposer->getWidth());
        o->setProperty ("transpose", var (t));
    }

    if (doublerKnob != nullptr)   // (07 A3b)
    {
        auto* d = new DynamicObject();
        const auto rect = [] (Rectangle<int> r) { Array<var> a { r.getX(), r.getY(), r.getWidth(), r.getHeight() }; return var (a); };
        d->setProperty ("on", isOn (amp, "doubler"));
        d->setProperty ("spread", doublerKnob->value());
        d->setProperty ("readOut", doublerKnob->readOut());
        d->setProperty ("knobHelpName", doublerKnob->line());
        d->setProperty ("knobHelp", doublerKnob->help);
        d->setProperty ("dim", doublerKnob->dimmed);
        d->setProperty ("x", doublerKnob->getBounds().getCentreX());
        d->setProperty ("switch", rect (doublerSwitch->getBounds()));
        d->setProperty ("switchHelpName", switchHelpName());
        d->setProperty ("switchHelp", switchHelp());
        d->setProperty ("nudged", Time::getMillisecondCounter() < doublerNudgeUntil);
        d->setProperty ("note", doublerNote->isVisible() ? doublerNoteFitted() : String());
        d->setProperty ("noteWhole", doublerNoteWords());
        d->setProperty ("noteLong", doublerNoteLong());
        d->setProperty ("noteHelp", doublerNote->isVisible() ? doublerNoteHelp() : String());
        d->setProperty ("noteRect", rect (doublerNote->getBounds()));
        const auto h = hearing (amp);
        d->setProperty ("hears", h.sides == PageHost::Hearing::Sides::twoSides ? "two" : h.sides == PageHost::Hearing::Sides::oneOutput ? "one" : "none");
        d->setProperty ("ownMix", h.ownMix);
        d->setProperty ("outputX", outputKnob != nullptr ? outputKnob->getBounds().getCentreX() : 0);
        o->setProperty ("doubler", var (d));
    }

    if (list != nullptr)
    {
        Array<var> rows;
        for (auto& s : list->sounds) rows.add (s.name);
        o->setProperty ("listRows", rows);
    }

    if (adding != nullptr)
    {
        auto* a = new DynamicObject();
        a->setProperty ("title", adding->title);
        a->setProperty ("button", adding->add.getButtonText());
        a->setProperty ("buttonEnabled", adding->add.isEnabled());
        Array<var> rows;

        for (auto* r : adding->list)
        {
            auto* row = new DynamicObject();
            row->setProperty ("name", r->name.getText());
            row->setProperty ("state", r->state == Adding::Row::State::checking ? "checking" : r->state == Adding::Row::State::ready ? "ready" : r->state == Adding::Row::State::already ? "already" : "refused");
            row->setProperty ("sentence", r->sentence);
            row->setProperty ("look", r->look);
            rows.add (var (row));
        }

        a->setProperty ("rows", rows);
        o->setProperty ("adding", var (a));
    }

    Array<var> knobs;

    for (auto* k : owned)
        if (k->isVisible())
        {
            auto* kn = new DynamicObject();
            kn->setProperty ("name", k->name);
            kn->setProperty ("value", k->value());
            kn->setProperty ("help", k->getProperties()[ui::helpNameId]);
            kn->setProperty ("x", k->getBounds().getCentreX());
            kn->setProperty ("y", k->getBounds().getCentreY());
            kn->setProperty ("dim", k->dimmed);
            knobs.add (var (kn));
        }

    o->setProperty ("knobs", knobs);

    if (onPedals())
        o->setProperty ("board", describeBoard());

    o->setProperty ("width", getWidth());
    o->setProperty ("height", getHeight());
    return var (o);
}

String Page::test (const StringArray& w)
{
    // page <pedals|amp|cab> | key <description> | knob <name> drag <dy> [shift] | knob <name> double | knob <name> wheel <n>
    // | press <prev|next|name|gate|cab|footswitch|tab0..2|cardfirst|cardsecond> | list <row> | listkey <key> | listadd
    // | add <file>... | drop <file>... | dragover <file>... | dragexit | adding name <row> <text> | adding look <row> <look>
    // | adding add | adding cancel | rename <id> <name> | look <id> <look> | dump <file.json> | shot <file.png>
    const auto event = [] (Component& c, Point<float> at, Point<float> down, ModifierKeys mods, int clicks, bool dragged)
    {
        return MouseEvent (Desktop::getInstance().getMainMouseSource(), at, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), clicks, dragged);
    };
    const auto files = [&] (int from)
    {
        StringArray all;
        for (int i = from; i < w.size(); ++i) all.add (w[i]);
        return all;
    };

    if (w[0] == "page")
    {
        show (w[1] == "pedals" ? Processor::View::pedals : w[1] == "cab" ? Processor::View::cab : Processor::View::amp);
    }
    else if (w[0] == "key")
    {
        if (! keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 1))))
            return "the page did not take that key";
    }
    else if (w[0] == "knob")
    {
        Knob* k = nullptr;

        for (auto* each : owned)
            if (each->name.equalsIgnoreCase (w[1].replace ("_", " ")) && each->isVisible())
                k = each;

        if (k == nullptr)
            return "no such knob in view: " + w[1];

        const auto c = k->getLocalBounds().toFloat().getCentre();
        const auto mods = ModifierKeys (ModifierKeys::leftButtonModifier | (w[4] == "shift" ? ModifierKeys::shiftModifier : 0));

        if (w[2] == "drag")
        {
            const auto to = c.translated (0.0f, w[3].getFloatValue());
            keys::watch().mouseDown (event (*k, c, c, mods, 1, false));   // (as the page's listener is told of a real press)
            k->mouseDown (event (*k, c, c, mods, 1, false));
            k->mouseDrag (event (*k, to, c, mods, 1, true));
            k->mouseUp (event (*k, to, c, mods.withoutMouseButtons(), 1, true));
        }
        else if (w[2] == "double")   k->mouseDoubleClick (event (*k, c, c, mods, 2, false));
        else if (w[2] == "wheel")    { MouseWheelDetails d { 0.0f, w[3].getFloatValue() * 0.1f, false, false, false }; k->mouseWheelMove (event (*k, c, c, {}, 0, false), d); }
        else if (w[2] == "key")      k->keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 3)));
        else if (w[2] == "tab")      { k->grabKeyboardFocus(); k->focusGained (Component::focusChangedByTabKey); }   // (as if Tab had brought the keys to it)
        else                         return "knob: drag, double, wheel, key or tab";
    }
    else if (w[0] == "meterred")    // meterred in|out: as if the meter had reached the top
    {
        (w[1] == "out" ? outRedUntil : inRedUntil) = Time::getMillisecondCounter() + 3000;
        repaint();
    }
    else if (w[0] == "meterclick")  // meterclick in|out: a click on the meter
    {
        auto& m = w[1] == "out" ? outMeter : inMeter;
        const auto c = m.getLocalBounds().toFloat().getCentre();
        mouseDown (event (m, c, c, ModifierKeys (ModifierKeys::leftButtonModifier), 1, false).getEventRelativeTo (&m));
    }
    else if (w[0] == "transpose")   // transpose minus|plus|number|double|wheel <n>|key <description>|menu <n>
    {
        if (transposer == nullptr || ! transposer->isShowing())
            return "no Transpose in view";

        auto* t = transposer;
        const auto at = [&] (const String& z) { return Point<float> (z == "minus" ? 14.0f : z == "plus" ? (float) t->getWidth() - 14.0f : t->getWidth() * 0.5f, t->getHeight() * 0.5f); };
        const auto click = ModifierKeys (ModifierKeys::leftButtonModifier);

        if (w[1] == "minus" || w[1] == "plus")
        {
            t->mouseDown (event (*t, at (w[1]), at (w[1]), click, 1, false));
            t->mouseUp (event (*t, at (w[1]), at (w[1]), {}, 1, false));
        }
        else if (w[1] == "double")   // (two clicks on the number, as the system sends them)
        {
            const auto c = at ("number");
            t->mouseDown (event (*t, c, c, click, 1, false));
            t->mouseUp (event (*t, c, c, {}, 1, false));
            t->mouseDown (event (*t, c, c, click, 2, false));
            t->mouseUp (event (*t, c, c, {}, 2, false));
            t->mouseDoubleClick (event (*t, c, c, {}, 2, false));
        }
        else if (w[1] == "wheel")    { MouseWheelDetails d { 0.0f, w[2].getFloatValue() * 0.1f, false, false, false }; t->mouseWheelMove (event (*t, at ("number"), at ("number"), {}, 0, false), d); }
        else if (w[1] == "key")      { if (! t->keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 2)))) return "Transpose did not take that key"; }
        else if (w[1] == "menu")     t->choose (w[2].getIntValue());
        else                         return "transpose: minus, plus, double, wheel, key or menu";
    }
    else if (w[0] == "press")
    {
        Component* c = w[1] == "prev" ? (Component*) previous : w[1] == "next" ? (Component*) next : w[1] == "name" ? (Component*) nameButton
                     : w[1] == "gate" ? (Component*) gateSwitch : w[1] == "cab" ? (Component*) cabSwitch : w[1] == "amp" ? (Component*) ampSwitch
                     : w[1] == "doubler" ? (Component*) doublerSwitch : w[1] == "doublernote" ? (Component*) doublerNote
                     : w[1] == "footswitch" ? [this]() -> Component* { for (auto* b : boardPresses) if (b->words == "footswitch" && b->isVisible()) return b; return nullptr; }()
                     : w[1].startsWith ("tab") ? (Component*) tabs[w[1].getTrailingIntValue()]
                     : w[1] == "cardfirst" ? (Component*) &card->first : w[1] == "cardsecond" ? (Component*) &card->second : nullptr;

        if (c == nullptr || ! c->isShowing())
            return "not in view: " + w[1];

        if (auto* b = dynamic_cast<Button*> (c))
            b->triggerClick();
        else
        {
            const auto at = c->getLocalBounds().toFloat().getCentre();
            c->mouseDown (event (*c, at, at, ModifierKeys (ModifierKeys::leftButtonModifier), 1, false));
            c->mouseUp (event (*c, at, at, {}, 1, false));
        }
    }
    else if (w[0] == "list")
    {
        if (list == nullptr) return "the list is not open";
        list->choose (w[1].getIntValue());
    }
    else if (w[0] == "listkey")
    {
        if (list == nullptr) return "the list is not open";
        list->keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 1)));
    }
    else if (w[0] == "listhover")
    {
        if (list == nullptr) return "the list is not open";
        const auto at = list->rowArea (w[1].getIntValue()).getCentre().toFloat();
        list->mouseMove (event (*list, at, at, {}, 0, false));
    }
    else if (w[0] == "listadd")
    {
        if (list == nullptr) return "the list is not open";
        list->add();
    }
    else if (w[0] == "add")       startAdding ([&] { Array<File> a; for (auto& f : files (1)) a.add (File (f)); return a; }());
    else if (w[0] == "drop")      filesDropped (files (1), 10, 10);
    else if (w[0] == "dragover")  { if (isInterestedInFileDrag (files (1))) fileDragEnter (files (1), 10, 10); }
    else if (w[0] == "dragexit")  fileDragExit ({});
    else if (w[0] == "adding")
    {
        if (adding == nullptr) return "the adding panel is not open";
        auto* row = adding->list[w[2].getIntValue()];

        if (w[1] == "name" && row != nullptr)        { row->name.setText (w.joinIntoString (" ", 3), true); }
        else if (w[1] == "look" && row != nullptr)   { row->look = w[3]; row->repaint(); }
        else if (w[1] == "add")                      adding->add.triggerClick();
        else if (w[1] == "cancel")                   adding->cancel.triggerClick();
        else                                         return "adding: name, look, add or cancel";
    }
    else if (w[0] == "find")      // find <file>: Find the file... on the card, with that file chosen
    {
        findMissing (amp, onCab(), [safe = SafePointer<Page> (this)] (const String& s) { if (safe != nullptr) { safe->found = s; safe->update (true); } }, File (w.joinIntoString (" ", 1)));
    }
    else if (w[0] == "rename")    library.rename (w[1], w.joinIntoString (" ", 2));
    else if (w[0] == "look")      library.setLook (w[1], w[2]);
    else if (w[0] == "dump")      File (w[1]).replaceWithText (JSON::toString (describe()));
    else if (w[0] == "shot")
    {
        const auto image = createComponentSnapshot (getLocalBounds(), true, 2.0f);
        File file (w[1]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat().writeImageToStream (image, out);
    }
    else if (w[0] == "size")      setSize (w[1].getIntValue(), w[2].getIntValue());
    else if (w[0] == "board")     return testBoard (w);
    else
        return "unknown: amppage " + w.joinIntoString (" ");

    return {};
}

//==============================================================================
AudioProcessorEditor* Processor::createEditor()   { return new Page (*this); }

void findMissing (Processor& p, bool cab, std::function<void (const String&)> said, const File& chosen)
{
    static std::unique_ptr<FileChooser> chooser;
    const auto wanted = cab ? p.cab() : p.ampSound();

    if (wanted.id.isEmpty())
        return;

    const auto picked = [safe = WeakReference<Library> (&p.sounds()), processor = &p, wanted, cab, said] (const File& file)
    {
        if (safe == nullptr || file == File())
            return;

        // The right file is known by its contents, whatever it is called (A9). Anything else is refused in a sentence.
        safe->check (file, wanted.name, [safe, processor, wanted, cab, said, file] (Added a)
        {
            if (safe == nullptr)
                return;

            if (! a.ok || a.sound.id != wanted.id)
            {
                if (said != nullptr)
                    said ("That is not " + wanted.name + ". Choose " + wanted.name + "'s file, or another " + (cab ? "impulse response." : "amp sound."));
                return;
            }

            safe->add (file, wanted.name, [processor, said] (Added added)
            {
                if (! added.ok)
                {
                    if (said != nullptr) said (added.error);
                    return;
                }

                // (the settings handed back as they are: the sound that was missing is found and loads, nothing else moves)
                processor->setState (*processor->createState());
                changed (*processor);

                if (said != nullptr)
                    said ({});
            });
        });
    };

    if (chosen != File())
        return picked (chosen);

    chooser = std::make_unique<FileChooser> ("Find " + wanted.name, File::getSpecialLocation (File::userHomeDirectory), cab ? "*.wav" : "*.nam");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [picked] (const FileChooser& fc) { picked (fc.getResult()); });
}

String pageTest (Processor& p, const StringArray& words)
{
    for (auto* page : pages())
        if (&page->amp == &p)
            return page->test (words);

    return "no page is made for this amp\n";
}
}
