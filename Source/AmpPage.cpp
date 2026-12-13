#include "AmpPage.h"
#include "MainComponent.h"   // (ui:: tokens)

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

String signedDb (float db, int places = 1)
{
    if (std::abs (db) < 0.05f) return String (0.0f, places) + " dB";
    return (db > 0 ? "+" : "") + String (db, places) + " dB";
}

//==============================================================================
/*  The pictures: page.json and the images beside it, read when first wanted. Plates are large (2240 x 1136), so only
    the last few are kept decoded. */
class Art
{
public:
    static Art& get()   { static Art art; return art; }

    bool ok() const     { return table.isObject(); }
    var plate (const String& key) const   { return table["plates"][Identifier (key)]; }
    var knobStyle (const String& style) const   { return table["knobs"][Identifier (style)]; }
    var small (const String& key) const   { return table["small"][Identifier (key)]; }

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

        auto loaded = ImageFileFormat::loadFrom (folder.getChildFile (file));

        if (loaded.isValid() && loaded.getFormat() != Image::ARGB)
            loaded = loaded.convertedToFormat (Image::ARGB);

        kept.add ({ file, loaded });

        int64 bytes = 0;

        for (int i = kept.size(); --i >= 0;)
        {
            const auto& im = kept.getReference (i).second;
            bytes += (int64) im.getWidth() * im.getHeight() * 4;

            if (bytes > 120 * 1024 * 1024)   // (about ten plates)
                kept.remove (i);
        }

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

        kept.add ({ key, im });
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
} // namespace

//==============================================================================
PageHost& pageHost()   { static PageHost host; return host; }

File pageArtFolder()
{
    const auto testCopy = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty();
    const auto path = testCopy ? SystemStats::getEnvironmentVariable ("LIVEROOM_AMP_ART", {}) : String();

    if (path.isNotEmpty())
        return File::isAbsolutePath (path) && File (path).getChildFile ("page.json").existsAsFile() ? File (path) : File();

    const auto bundled = File::getSpecialLocation (File::currentApplicationFile).getChildFile ("Contents/Resources/amp");
    return bundled.getChildFile ("page.json").existsAsFile() ? bundled : File();
}

//==============================================================================
class Page;
static Array<Page*>& pages()   { static Array<Page*> all; return all; }

/** The page's controls are Components, so that the hover help, VoiceOver, Tab and the keys reach each one. */
class Control : public Component
{
public:
    explicit Control (Page& p) : page (p)   { setRepaintsOnMouseActivity (true); }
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
        if (kind == Kind::strip)
            return signedDb (value());

        return String (value(), 1);
    }

    String line() const
    {
        if (kind == Kind::strip)
            return name.substring (0, 1) + name.substring (1).toLowerCase() + " " + signedDb (value())
                 + (isGate() && value() <= -69.95f ? dot + "lets almost everything through: turn it up until the hiss stops." : String());

        const auto v = value();
        return name + " " + String (v, 1) + (dbAtEnds > 0.0f ? dot + signedDb ((v - 5.0f) / 5.0f * dbAtEnds) : String());
    }

    void refresh()
    {
        const auto now = share();
        setHelpWords (line(), instead.isNotEmpty() ? instead : help);

        if (std::abs (now - drawn) > 1.0e-5f || dimmed != lastDim)
        {
            drawn = now;
            lastDim = dimmed;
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
    float dimmed = 1.0f, lastDim = 1.0f;
    bool bipolar = false;
    Colour ground = fallbackGround;
    String instead;   // (said in place of the help while it is not empty: the page sets it)

private:
    float drawn = -1.0f, startValue = 0.0f, startY = 0.0f;
    bool inGesture = false;
};

void Knob::paint (Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();

    if (kind == Kind::film && film.isValid())
    {
        const auto frame = jlimit (0, film.getHeight() / film.getWidth() - 1, roundToInt (value() * 10.0f));
        const auto fw = (float) film.getWidth();
        const auto size = fw * frameScale;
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

    if (hasKeyboardFocus (false))   // (a thin ring in our lit colour, not the system's blue: the page is warm)
    {
        g.setColour (ui::lit.withAlpha (0.9f));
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

        if (hasKeyboardFocus (false))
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

        pedalKnobs.add (owned.add (new Knob (*this, amp, parameter (amp, "drive"), Knob::Kind::film, "Drive", "How hard the Boost pushes the amp. More gives the amp more grit.", 0.0f)));
        pedalKnobs.add (owned.add (new Knob (*this, amp, parameter (amp, "tight"), Knob::Kind::film, "Tight", "Takes the boom out before the amp, for a tighter sound with lots of gain.", 0.0f)));

        for (auto* k : pedalKnobs)
            addChildComponent (k);

        footswitch = press ([this] (Graphics& g, Press& b)
        {
            if (b.down)
                if (auto im = Art::get().image (Art::get().plate ("pedals")["footswitch"]["down"].toString()); im.isValid())
                    g.drawImage (im, b.getLocalBounds().toFloat());
        }, [this] { toggle ("boostOn"); });

        // the page row
        for (int i = 0; i < 3; ++i)
        {
            auto* t = press ([this, i] (Graphics& g, Press& b) { drawTab (g, b, (Processor::View) i); }, [this, i] { show ((Processor::View) i); });
            tabs.add (t);
        }

        tabs[0]->setHelpWords ("Pedals", "The Boost, before the amp. Turning a page changes no sound.");
        tabs[1]->setHelpWords ("Amp", "The amp sound and its knobs. Turning a page changes no sound.");
        tabs[2]->setHelpWords ("Cab", "The cab: a recording of a speaker cabinet through a microphone (other apps call these IRs). Turning a page changes no sound.");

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

        for (auto* b : { gateSwitch, footswitch, previous, next, nameButton, cabSwitch })
            b->setVisible (true);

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
    bool pedalsFill() const { return onPedals() && Art::get().plate ("pedals")["view"].isArray(); }   // (the plate fills the page)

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
        if (onAmp())  return amp.ampSound().id.isEmpty() || ampMissing() ? 0.4f : 1.0f;
        if (onCab())  return amp.cab().id.isEmpty() || cabMissing() || ! isOn (amp, "cabOn") ? 0.4f : 1.0f;
        return 1.0f;
    }

    String signature() const
    {
        return String ((int) amp.view) + "|" + amp.ampSound().id + (ampMissing() ? "!" : "") + "|" + amp.cab().id + (cabMissing() ? "!" : "")
             + "|" + String (library.version()) + "|" + (isOn (amp, "boostOn") ? "b" : "") + (isOn (amp, "cabOn") ? "c" : "") + (isOn (amp, "gateOn") ? "g" : "")
             + "|" + (recording() ? "r" : "") + (amp.noteGone ? "n" : "") + "|" + said + "|" + found + "|" + String (getWidth()) + "x" + String (getHeight());
    }

    //==========================================================================
    void show (Processor::View v)
    {
        // (turning a page is silent and free: nothing is marked edited, and it works during a take. A2)
        closeList();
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
        chooser = std::make_unique<FileChooser> (cabs ? "Add cabs" : "Add amp sounds", File::getSpecialLocation (File::userHomeDirectory), cabs ? "*.wav" : "*.nam");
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
    int leftGroupEnd() const    { return gateX() + 40; }      // (the Gate's read-out's right edge, with a little air)
    int rightGroupStart() const { return outputX() - 45; }    // (Output level's label's left edge)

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
    void compose();

    /** The line under the Amp page's chooser: what was just said, the cab's reminder, or the one-time line (A4, A6, A7). */
    String ampLine() const
    {
        if (said.isNotEmpty())   return said;

        // (the one-time line first, so a player's first amp sound shows it even with no cab yet: the chain says No cab)
        if (amp.ampSound().id.isNotEmpty() && ! ampMissing() && ! amp.noteGone)
            return "This amp sound is a recording of one amp at one setting. Gain and the tone knobs work on top of it.";

        if (amp.ampSound().id.isNotEmpty() && ! ampMissing() && amp.cab().id.isEmpty() && isOn (amp, "cabOn") && noSounds (true))
            return "Add a cab too: without one most amp sounds sound thin.";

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

        if (transposer != nullptr)
            transposer->refresh();

        if (++ticks % 6 == 0)
            update (false);
    }

    //==========================================================================
    // dropping files (A7)
    bool isInterestedInFileDrag (const StringArray&) override   { return ! recording(); }
    void fileDragEnter (const StringArray& files, int, int) override   { dragWords = dropWords (files); repaint(); }
    void fileDragExit (const StringArray&) override                     { dragWords.clear(); repaint(); }
    void filesDropped (const StringArray& files, int, int) override
    {
        dragWords.clear();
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
        return false;
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.eventComponent == &inMeter)    { inRedUntil = 0;  repaint (inMeter.getBounds().expanded (4)); return; }
        if (e.eventComponent == &outMeter)   { outRedUntil = 0; repaint (outMeter.getBounds().expanded (4)); return; }
        closeList();
        grabKeyboardFocus();
    }

    var describe() const;
    String test (const StringArray& w);

    //==========================================================================
    class Card;

    OwnedArray<Knob> owned;
    OwnedArray<Press> presses;
    Array<Knob*> ampKnobs, pedalKnobs;
    Knob* inputKnob = nullptr;
    Knob* gateKnob = nullptr;
    Knob* outputKnob = nullptr;
    OwnedArray<Stepper> steppers;
    Stepper* transposer = nullptr;
    Press* gateSwitch = nullptr;
    Press* footswitch = nullptr;
    Press* previous = nullptr;
    Press* next = nullptr;
    Press* nameButton = nullptr;
    Press* cabSwitch = nullptr;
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
    if (this == page.inputKnob)
        page.inputTurnedAt = Time::getMillisecondCounter();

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
                linkLead = "Most amp sounds also need a cab (.wav): ";
                linkWords = "add one on the Cab page";
                first.setButtonText ("Add amp sounds...");
                aside = "or drop .nam files on this page";
                foot = "Until then you hear the " + instrument (a) + " as it comes in, through the tone knobs.";
                break;
            case CardKind::noCab:
                linkLead.clear(); linkWords.clear();
                title = "No cab yet";
                text = "A cab is a small file (.wav) made by recording a real speaker through a microphone. Most amp sounds need one: without it they sound thin and fizzy.";
                first.setButtonText ("Add cabs...");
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
                title = "The cab " + missingName + " is not on this computer";
                text = "Playing without its cab until it is found.";
                first.setButtonText ("Find the file...");
                second.setButtonText ("Choose another cab");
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
        g.drawText (cabs ? "+ Add cabs..." : "+ Add amp sounds...", foot.withTrimmedLeft (12), Justification::centredLeft);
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
        menu.addSubMenu ("How it looks (picture only)", looks);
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
            void setHelpText()   { getProperties().set (ui::helpNameId, lookWords (look)); getProperties().set (ui::helpTextId, "How this sound looks on the page and in the room. It changes no sound."); }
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
                g.drawText ("How it looks (picture only)", 0, 40, 176, 38, Justification::centredLeft);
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

        title = String ("Add ") + (sounds > 0 ? "amp sounds" : "") + (sounds > 0 && cabs > 0 ? " and " : "") + (cabs > 0 ? "cabs" : "");   // (the button carries the count)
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

        h = jmin (h + 30 + 52, getHeight() - 40);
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
        port.setBounds (b.getX() + 20, b.getY() + 50, panelWidth - 30, b.getHeight() - 50 - 82);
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
    }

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

    if (wideView)
        placed.box = { (float) (double) plate["view"][0], (float) (double) plate["view"][1], (float) (double) plate["view"][2], (float) (double) plate["view"][3] };
    placed.scale = jmin ((float) pic.getWidth() / placed.box.getWidth(), (float) pic.getHeight() * (onCab() ? 1.0f : 1.12f) / placed.box.getHeight());   // (the Cab page: all of it, the microphone stand's foot included)

    // (the Pedals page, when its plate says so: the floor is the whole page, edge to edge, the strip and the chain drawn
    //  over it; no ground, no fade: the owner, 2026-12-12, "no need to fade to that brown at the top")
    if (pedalsFill())
    {
        const auto v = plate["view"];
        placed.box = { (float) (double) v[0], (float) (double) v[1], (float) (double) v[2], (float) (double) v[3] };
        placed.scale = jmax ((float) getWidth() / placed.box.getWidth(), (float) getHeight() / placed.box.getHeight());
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
        auto lowest = onCab() ? 1000.0f : 0.0f;

        for (int i = 0; onAmp() && i < plate["knobs"].size(); ++i)
            lowest = jmax (lowest, (float) (double) plate["knobs"][i]["centre"][1] + 110.0f);

        if (lowest <= 0.0f) lowest = 760.0f;
        placed.scale = jmax (0.2f, jmin (placed.scale, (float) (pic.getHeight() - shift) / (lowest - placed.box.getY())));
    }

    card->setVisible (kind != CardKind::none);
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
            const auto fw = (float) film (style).getWidth();
            const auto c = fw > 0 ? placed.toPage (t["centre"]) - (foot - Point<float> (fw * 0.5f, fw * 0.5f)) * placed.scale
                                  : placed.toPage (t["centre"]);
            const auto r = (float) (double) t["radius"] * placed.scale;
            const auto d = roundToInt (jmax (28.0f, r * 2.6f));
            k->setBounds (Rectangle<int> (d, d).withCentre (c.toInt()));
            k->film = film (style);
            k->frameCentre = centreOf (style);
            k->frameScale = placed.scale;
            k->dimmed = dim;
            k->ground = edges.average;
        }
    };

    const auto ampTable = plate["knobs"].isArray() ? plate["knobs"] : fallbackKnobs ({ "Gain", "Bass", "Middle", "Treble", "Presence", "Volume" }, 598.1f, 593.3f, 187.9f, 35.6f);
    const auto pedalTable = plate["knobs"].isArray() ? plate["knobs"] : fallbackKnobs ({ "Drive", "Tight" }, 379.7f, 1027.3f, 185.4f, 50.6f);
    placeKnobs (ampKnobs, onAmp() ? ampTable : var(), plate["knobStyle"].toString(), onAmp(), amp.ampSound().id.isEmpty() || ampMissing() ? 0.55f : 1.0f);
    placeKnobs (pedalKnobs, onPedals() ? pedalTable : var(), "boost", onPedals(), 1.0f);

    // the head's lamp and toggle: not switches of their own (A16)
    lamp.setVisible (onAmp() && plate["on"]["at"].isArray());

    if (lamp.isVisible())
    {
        const auto at = placed.toPage (plate["on"]["at"]);
        const auto size = (float) (double) plate["on"]["size"][0] * placed.scale;
        lamp.setBounds (Rectangle<float> (at.x, at.y, size * 2.0f, size).toNearestInt());
        lamp.setHelpWords (amp.ampSound().id.isNotEmpty() && ! ampMissing() ? "On" : "Off", "The amp is on whenever it has an amp sound.");
    }

    if (lamp.getParentComponent() == nullptr)
        addChildComponent (lamp);

    // the footswitch
    footswitch->setVisible (onPedals());

    if (onPedals())
    {
        const auto fs = plate["footswitch"];
        const auto at = fs["at"].isArray() ? placed.toPage (fs["at"]) : placed.toPage (Point<float> (1034.0f, 694.0f));
        const auto size = fs["size"].isArray() ? Point<float> ((float) (double) fs["size"][0], (float) (double) fs["size"][1]) : Point<float> (172.0f, 165.0f);
        footswitch->setBounds (Rectangle<float> (at.x, at.y, size.x * placed.scale, size.y * placed.scale).toNearestInt());
        footswitch->setHelpWords (isOn (amp, "boostOn") ? "Boost on" : "Boost off", isOn (amp, "boostOn") ? "Click to turn it off." : "Click to turn it on.");
    }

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
        lineArea = Rectangle<int> (getWidth(), 20).withY (jmin (getHeight() - 26, roundToInt (placed.toPage (Point<float> (1120.0f, Art::get().plate (plateKey())["boostLine"].isVoid() ? 1010.0f : (float) (double) Art::get().plate (plateKey())["boostLine"])).y)));

    if (list != nullptr)
        list->refill();

    if (adding != nullptr)
        adding->setBounds (getLocalBounds());
}

void Page::compose()
{
    // The page's picture, drawn once for this size and state: one warm surface (the owner, 2026-12-12). The whole page
    // is the one ground colour, flat, behind the strip, the chain and the chooser; the plate is drawn only around its
    // gear and fades into exactly that colour; no light, glow or vignette over it. Dimmed (no sound, a missing one,
    // Cab off), the plate fades toward the same colour, so the surface stays one.
    auto& art = Art::get();
    const auto plate = art.plate (plateKey());
    const auto image = art.image (plate["file"].toString());

    const auto k = jmax (1.0f, Component::getApproximateScaleFactorForComponent (this));
    composed = Image (Image::RGB, jmax (1, roundToInt (getWidth() * k)), jmax (1, roundToInt (getHeight() * k)), false);
    Graphics g (composed);
    g.addTransform (AffineTransform::scale (k));
    const auto all = getLocalBounds().toFloat();
    const auto area = placed.area();
    const auto dim = plateDim();

    const auto key = plateKey() + "|" + placed.box.toString();
    if (backdropKey != key)
    {
        backdrop = backdropOf (image, placed.box.toNearestInt(), onPedals());
        backdropKey = key;
    }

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
        lg.drawImage (image, 0, 0, layer.getWidth(), layer.getHeight(), roundToInt (src.getX()), roundToInt (src.getY()), roundToInt (src.getWidth()), roundToInt (src.getHeight()));
        base = layer.createCopy();   // (the plate alone: what the layers below add to it is kept, wall or not)

        const auto over = [&] (const String& file, const var& at, const var& size, bool feather)
        {
            const auto im = feather ? art.feathered (file, 16) : art.image (file);

            if (! im.isValid() || ! at.isArray())
                return;

            const auto x = ((float) (double) at[0] - src.getX()) * layer.getWidth() / src.getWidth();
            const auto y = ((float) (double) at[1] - src.getY()) * layer.getHeight() / src.getHeight();
            const auto w = (float) (size.isArray() ? (double) size[0] : im.getWidth()) * layer.getWidth() / src.getWidth();
            const auto h = (float) (size.isArray() ? (double) size[1] : im.getHeight()) * layer.getHeight() / src.getHeight();
            lg.drawImage (im, Rectangle<float> (x, y, w, h));
        };

        if (onAmp() && amp.ampSound().id.isNotEmpty() && ! ampMissing())   // (lit when the amp plays; dark with no sound: A16)
            over (plate["on"]["file"].toString(), plate["on"]["at"], plate["on"]["size"], false);

        if (onPedals())
        {
            if (isOn (amp, "boostOn"))
                over (plate["led"]["file"].toString(), plate["led"]["at"], plate["led"]["size"], false);
            else if (const auto led = plate["led"]; led["centre"].isArray())
            {
                // (off: the plate's own unlit LED is green-tinted; it is laid over with a dark one, fully dark)
                const auto c = Point<float> (((float) (double) led["centre"][0] - src.getX()) * layer.getWidth() / src.getWidth(),
                                             ((float) (double) led["centre"][1] - src.getY()) * layer.getHeight() / src.getHeight());
                const auto r = 17.0f * layer.getWidth() / src.getWidth();
                lg.setGradientFill (ColourGradient (Colour (0xff2a2826), c.x - r * 0.3f, c.y - r * 0.35f, Colour (0xff0b0a09), c.x + r * 0.5f, c.y + r * 0.6f, true));
                lg.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
                lg.setColour (Colours::white.withAlpha (0.22f));
                lg.fillEllipse (Rectangle<float> (r * 0.5f, r * 0.35f).withCentre (c.translated (-r * 0.3f, -r * 0.4f)));
            }
        }

        if (onCab())   // (one microphone position: every cab is one file, so the microphone stands in the middle: A4)
        {
            const auto mic = plate["mics"]["Middle"];
            over (mic["file"].toString(), mic["at"], mic["size"], true);
        }
    }

    if (! pedalsFill())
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
    g.setOpacity (pedalsFill() ? dim : 1.0f);   // (the whole-page floor dims as a whole, toward the ground)
    g.drawImage (layer, area);
}

//==============================================================================
void Page::paint (Graphics& g)
{
    if (! composed.isValid())
        compose();

    g.drawImage (composed, getLocalBounds().toFloat());
    paintStrip (g);

    // the knob names on the gear, in the panel's print colour (dark on a light panel, light on a dark one)
    auto& art = Art::get();
    const auto plate = art.plate (plateKey());
    const auto image = art.image (plate["file"].toString());

    for (auto* knobs : { &ampKnobs, &pedalKnobs })
        for (auto* k : *knobs)
            if (k->isVisible())
            {
                const auto c = k->getBounds().toFloat().getCentre();
                const auto r = k->getWidth() / 2.6f;
                auto ink = warm1;

                if (image.isValid())
                {
                    const auto p = placed.box.getTopLeft() + (Point<float> (c.x, c.y + r * 1.9f) - placed.origin) / placed.scale;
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
        String text = amp.cab().id.isEmpty() ? String ("No cab yet: you hear the amp without a speaker cabinet, so it may sound thin and fizzy. Add a cab above.")
                    : ! isOn (amp, "cabOn") ? (s && s->includesSpeaker ? String ("This amp sound already includes its speaker, so the cab is off. Turn it on to add a second one.")
                                                                       : String ("Cab off: you hear the amp without its speaker cabinet. Most amp sounds sound thin and fizzy like this."))
                    : String ("This cab has one microphone position.");

        if (said.isNotEmpty())
            text = said;

        g.setColour (said.isNotEmpty() ? ui::lit : readable (warm2, lineArea));
        g.setFont (ui::small());
        g.drawText (text, lineArea, Justification::centred);
    }

    if (onPedals() && ! lineArea.isEmpty())
    {
        const auto text = said.isNotEmpty() ? said : isOn (amp, "boostOn") ? String ("Boost on") : String ("Boost off") + dot + "click the footswitch to turn it on";
        g.setColour (said.isNotEmpty() ? ui::lit : readable (warm2, lineArea));
        g.setFont (ui::small());
        g.drawText (text, lineArea, Justification::centred);
    }
}

void Page::paintOverChildren (Graphics& g)
{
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
    const auto off = (v == Processor::View::pedals && ! isOn (amp, "boostOn")) || (v == Processor::View::cab && (! isOn (amp, "cabOn") || noCab));
    const auto box = Rectangle<float> (56, 40).withCentre ({ b.getWidth() * 0.5f, 22.0f });
    const auto inkBox = Rectangle<int> (56, 40).withCentre ({ b.getX() + b.getWidth() / 2, b.getY() + 22 });
    const auto ink = readable (warm1, inkBox).withAlpha ((on ? 1.0f : b.isMouseOver() ? 0.85f : 0.7f) * (off ? 0.45f : 1.0f));
    const PathStrokeType line (1.4f, PathStrokeType::curved, PathStrokeType::rounded);
    g.setColour (ink);
    Path p;

    if (v == Processor::View::pedals)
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

    // ("No cab" when none is chosen; "Cab off" only for one that is there and switched off. Held to 4.5:1 against
    //  the surface behind it, on every plate)
    const auto word = v == Processor::View::pedals ? "Pedals" : v == Processor::View::amp ? "Amp" : "Cab";
    const auto words = noCab ? String ("No cab") : word + String (off ? " off" : "");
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
            k->mouseDown (event (*k, c, c, mods, 1, false));
            k->mouseDrag (event (*k, to, c, mods, 1, true));
            k->mouseUp (event (*k, to, c, mods.withoutMouseButtons(), 1, true));
        }
        else if (w[2] == "double")   k->mouseDoubleClick (event (*k, c, c, mods, 2, false));
        else if (w[2] == "wheel")    { MouseWheelDetails d { 0.0f, w[3].getFloatValue() * 0.1f, false, false, false }; k->mouseWheelMove (event (*k, c, c, {}, 0, false), d); }
        else if (w[2] == "key")      k->keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 3)));
        else                         return "knob: drag, double, wheel or key";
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
                     : w[1] == "gate" ? (Component*) gateSwitch : w[1] == "cab" ? (Component*) cabSwitch : w[1] == "footswitch" ? (Component*) footswitch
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
                    said ("That is not " + wanted.name + ". Choose " + wanted.name + "'s file, or another " + (cab ? "cab." : "amp sound."));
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
