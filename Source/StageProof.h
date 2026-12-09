#pragma once

#include <JuceHeader.h>

/*  TEST ONLY: the photoreal Stage's proof step (docs/stage-photoreal-plan.md, section 5).

    In a test copy (LIVEROOM_DATA_DIR set) with LIVEROOM_STAGE_ART=<folder written by art/render_stage.py>, the room
    draws that folder's plate, every shadow and every beauty in place of the usual room picture, and outlines the
    item under the pointer (hover) or clicked (selection) from its alpha. Nothing here is read in a normal run.
    LIVEROOM_STAGE_ART_SHADOW=catcher uses the shadow-catcher layers instead of the ratio ones.

    The composite is built once per size and pixel scale (on the message thread: this is a proof, not the real
    StageArt), and its build time and the decoded sizes are written to <folder>/app-timing.txt.
*/
namespace stage::proof
{
inline File folder()
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isEmpty())
        return {};

    const auto path = SystemStats::getEnvironmentVariable ("LIVEROOM_STAGE_ART", {});
    return path.isNotEmpty() && File::isAbsolutePath (path) && File (path).isDirectory() ? File (path) : File();
}

class Art
{
public:
    struct Layer
    {
        String spot, item;
        int order = 0;
        Rectangle<int> box, shadowBox;              // in master pixels
        Image beauty, shadow, hit, outline;         // shadow, hit and outline are one channel; hit is quarter scale
    };

    explicit Art (const File& dir)  : root (dir)
    {
        const auto started = Time::getMillisecondCounterHiRes();
        const auto json = JSON::parse (dir.getChildFile ("stage.json"));
        const auto method = SystemStats::getEnvironmentVariable ("LIVEROOM_STAGE_ART_SHADOW", "ratio") == "catcher" ? ".shadow_catcher.png" : ".shadow.png";
        master = { (int) json["master"][0], (int) json["master"][1] };
        plate = ImageFileFormat::loadFrom (dir.getChildFile ("plate.png"));

        std::map<String, int> orders;

        if (auto* spots = json["spots"].getArray())
            for (auto& s : *spots)
                orders[s["id"].toString()] = (int) s["order"];

        if (auto* spots = json["layers"].getDynamicObject())
            for (auto& spot : spots->getProperties())
                if (auto* items = spot.value.getDynamicObject())
                    for (auto& item : items->getProperties())
                    {
                        Layer L;
                        L.spot = spot.name.toString();
                        L.item = item.name.toString();
                        L.order = orders[L.spot];
                        L.box = rect (item.value["box"]);
                        L.shadowBox = rect (item.value["shadowBox"]);
                        const auto base = dir.getChildFile ("layers").getChildFile (L.spot.upToFirstOccurrenceOf (".", false, false))
                                             .getChildFile (L.spot.fromFirstOccurrenceOf (".", false, false) + "." + L.item);
                        L.beauty = ImageFileFormat::loadFrom (File (base.getFullPathName() + ".png"));   // (not withFileExtension: "stand.strat" would become "stand.png")
                        L.shadow = oneChannel (ImageFileFormat::loadFrom (File (base.getFullPathName() + method)));
                        L.hit = oneChannel (ImageFileFormat::loadFrom (File (base.getFullPathName() + ".hit.png")));
                        if (! L.beauty.isValid())   // (a missing layer is left out, never drawn or outlined)
                            continue;

                        L.outline = outlineOf (L.beauty, 7);
                        layers.add (L);
                    }

        std::sort (layers.begin(), layers.end(), [] (const Layer& a, const Layer& b) { return a.order < b.order; });
        loadMs = Time::getMillisecondCounterHiRes() - started;
    }

    bool isValid() const   { return plate.isValid() && ! master.isEmpty(); }

    /** The layer under a point in master pixels, front to back by its hit mask; -1: none. */
    int hitAt (Point<float> p) const
    {
        for (int i = layers.size(); --i >= 0;)
        {
            const auto& L = layers.getReference (i);
            const auto x = (int) std::floor ((p.x - (float) L.box.getX()) / 4.0f), y = (int) std::floor ((p.y - (float) L.box.getY()) / 4.0f);

            if (L.hit.isValid() && x >= 0 && y >= 0 && x < L.hit.getWidth() && y < L.hit.getHeight()
                 && Image::BitmapData (L.hit, Image::BitmapData::readOnly).getPixelColour (x, y).getAlpha() > 127)
                return i;
        }

        return -1;
    }

    /** Plate, every shadow, every beauty far to near, at exactly w x h pixels. */
    Image composite (int w, int h)
    {
        const auto started = Time::getMillisecondCounterHiRes();
        Image out (Image::RGB, w, h, false);
        {
            Graphics g (out);
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.addTransform (AffineTransform::scale ((float) w / (float) master.getWidth(), (float) h / (float) master.getHeight()));
            g.drawImageAt (plate, 0, 0);
            g.setColour (Colours::black);

            for (auto& L : layers)   // every shadow, before any item: drawn as black with the layer as alpha
                g.drawImage (L.shadow, L.shadowBox.toFloat(), RectanglePlacement::stretchToFit, true);

            for (auto& L : layers)
                g.drawImage (L.beauty, L.box.toFloat());
        }
        const auto ms = Time::getMillisecondCounterHiRes() - started;

        int64 bytes = (int64) plate.getWidth() * plate.getHeight() * 4;
        for (auto& L : layers)
            bytes += (int64) L.beauty.getWidth() * L.beauty.getHeight() * 4 + L.shadow.getWidth() * L.shadow.getHeight()
                     + L.hit.getWidth() * L.hit.getHeight() + L.outline.getWidth() * L.outline.getHeight();

        root.getChildFile ("app-timing.txt").appendText (String::formatted ("composite %d x %d: %.1f ms (load %.0f ms, decoded art %.1f MB, composite %.1f MB)\n",
                                                                            w, h, ms, loadMs, (double) bytes / 1048576.0, (double) w * h * 4 / 1048576.0));
        return out;
    }

    Point<int> masterSize() const   { return { master.getWidth(), master.getHeight() }; }

    Array<Layer> layers;

private:
    File root;
    Rectangle<int> master;
    Image plate;
    double loadMs = 0;

    static Rectangle<int> rect (const var& v)   { return { (int) v[0], (int) v[1], (int) v[2], (int) v[3] }; }

    static Image oneChannel (const Image& source)
    {
        if (! source.isValid())
            return {};

        Image out (Image::SingleChannel, source.getWidth(), source.getHeight(), true);
        const Image::BitmapData in (source, Image::BitmapData::readOnly);
        Image::BitmapData to (out, Image::BitmapData::writeOnly);

        for (int y = 0; y < source.getHeight(); ++y)
            for (int x = 0; x < source.getWidth(); ++x)
                *to.getPixelPointer (x, y) = in.getPixelColour (x, y).getRed();

        return out;
    }

    /** The beauty's alpha grown by r pixels, minus itself: one channel. */
    static Image outlineOf (const Image& beauty, int r)
    {
        const auto w = beauty.getWidth(), h = beauty.getHeight();
        std::vector<uint8> a ((size_t) (w * h)), grown ((size_t) (w * h)), tmp ((size_t) (w * h));
        const Image::BitmapData in (beauty, Image::BitmapData::readOnly);

        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                a[(size_t) (y * w + x)] = in.getPixelColour (x, y).getAlpha();

        for (int y = 0; y < h; ++y)             // grow across, then down
            for (int x = 0; x < w; ++x)
            {
                uint8 m = 0;
                for (int d = jmax (0, x - r); d <= jmin (w - 1, x + r); ++d)
                    m = jmax (m, a[(size_t) (y * w + d)]);
                tmp[(size_t) (y * w + x)] = m;
            }

        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                uint8 m = 0;
                for (int d = jmax (0, y - r); d <= jmin (h - 1, y + r); ++d)
                    m = jmax (m, tmp[(size_t) (d * w + x)]);
                grown[(size_t) (y * w + x)] = m;
            }

        Image out (Image::SingleChannel, w, h, true);
        Image::BitmapData to (out, Image::BitmapData::writeOnly);

        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                *to.getPixelPointer (x, y) = (uint8) jmax (0, (int) grown[(size_t) (y * w + x)] - (int) a[(size_t) (y * w + x)]);

        return out;
    }
};
}
