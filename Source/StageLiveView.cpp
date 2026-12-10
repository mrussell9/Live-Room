#include "StageLiveView.h"

#if LIVEROOM_STAGE_LIVE

#include "MainComponent.h"
#include "Studio/Studio.h"

//==============================================================================
/*  One piece of Live Room's own interface over the engine's view: the heading and a name tag. A component on the
    desktop whose parent is the window's own view, so it is a sibling of the Metal view and above it. L0 only asks:
    does it draw, transparent, in the right place, and follow the window. */
class StageLiveView::Overlay final : public Component
{
public:
    Overlay()   { setOpaque (false); setInterceptsMouseClicks (false, false); }

    void paint (Graphics& g) override
    {
        const auto top = getLocalBounds().removeFromTop (34).reduced (12, 6);
        g.setColour (Colour (0xcc17191c));
        const auto w = GlyphArrangement::getStringWidthInt (Font (FontOptions (14.0f, Font::bold)), heading) + 24;
        const auto pill = top.withWidth (w).toFloat();
        g.fillRoundedRectangle (pill, 6.0f);
        g.setColour (Colours::white.withAlpha (0.92f));
        g.setFont (Font (FontOptions (14.0f, Font::bold)));
        g.drawText (heading, pill, Justification::centred);

        if (tag.isNotEmpty())
        {
            const auto box = Rectangle<float> (0, 0, 120.0f, 26.0f).withCentre (getLocalBounds().toFloat().getRelativePoint (0.5f, 0.82f));
            g.setColour (Colour (0xcc17191c));
            g.fillRoundedRectangle (box, 5.0f);
            g.setColour (Colour (0xff4f9bd9));
            g.fillRoundedRectangle (box.withWidth (4.0f), 2.0f);
            g.setColour (Colours::white.withAlpha (0.92f));
            g.setFont (Font (FontOptions (13.0f)));
            g.drawText (tag, box, Justification::centred);
        }
    }

    String heading, tag;
};

//==============================================================================
File StageLiveView::folderFromEnvironment()
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isEmpty())
        return {};

    const auto folder = SystemStats::getEnvironmentVariable ("LIVEROOM_STAGE_LIVE", {});
    return folder.isNotEmpty() && File (folder).isDirectory() ? File (folder) : File();
}

StageLiveView::StageLiveView (Engine& e, const File& folder)  : engine (e)
{
    setInterceptsMouseClicks (false, true);
    const auto studyFile = SystemStats::getEnvironmentVariable ("LIVEROOM_STAGE_STUDY", folder.getChildFile ("study.json").getFullPathName());
    study = JSON::parse (File (studyFile));
    cameras = JSON::parse (folder.getChildFile ("cameras.json"));

    stage::Live::Options options;
    options.folder = folder.getFullPathName().toStdString();
    options.studyFile = studyFile.toStdString();
    live = std::make_unique<stage::Live> (options);

    stage::Pose home;
    if (! poseOf ("home", home)) poseOf ("home_a", home);
    live->show (home);

    host.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (host);
    host.setView (live->nativeView());

    overlay = std::make_unique<Overlay>();
    overlay->heading = heading;
    startTimerHz (30);
}

StageLiveView::~StageLiveView()
{
    stopTimer();
    overlay.reset();
    host.setView (nullptr);
    live.reset();
}

bool StageLiveView::poseOf (const String& view, stage::Pose& p) const
{
    if (const auto c = cameras[Identifier (view)]; c.isObject())      // the export's own (cameras.json): position and target
    {
        p.x = c["position"][0]; p.y = c["position"][1]; p.z = c["position"][2];
        const auto dx = (double) c["target"][0] - p.x, dy = (double) c["target"][1] - p.y, dz = (double) c["target"][2] - p.z;
        p.heading = radiansToDegrees (std::atan2 (-dx, dy));
        p.pitch = radiansToDegrees (std::atan2 (dz, std::sqrt (dx * dx + dy * dy)));
        p.lensMm = c["lensMm"];
        p.focusDistance = c.hasProperty ("fStop") && (double) c["fStop"] > 0.0 ? (double) c["focusDistance"] : 0.0;
        p.fStop = c.hasProperty ("fStop") ? (double) c["fStop"] : 4.0;
        p.subject = std::sqrt (dx * dx + dy * dy + dz * dz);           // (the target is what the view looks at: a move turns about it)
        p.closeUp = c.hasProperty ("closeUp") ? (double) c["closeUp"] : (view.startsWith ("pedal") ? 1.0 : 0.0);     // (the close-up's own light)
        // "keep": [[x0, y0, z0, x1, y1, z1], ...]: what must be whole in the picture at any shape of window (plan 9.4; the
        // export does not write it yet: until it does a test gives it with `keep`)
        p.keep.clear();
        if (const auto* keep = c["keep"].getArray())
            for (const auto& b : *keep)
                if (b.isArray() && b.size() == 6) p.keep.push_back ({ b[0], b[1], b[2], b[3], b[4], b[5] });
        if (const auto found = testKeep.find (view); found != testKeep.end()) p.keep = found->second;
        return true;
    }

    const auto v = study["views"][Identifier (view)];
    if (! v.isObject()) return false;
    p.x = v["pos"][0]; p.y = v["pos"][1]; p.z = v["pos"][2];
    p.heading = v["heading"]; p.pitch = v["pitch"]; p.lensMm = v["lens"];
    p.focusDistance = 0.0;
    p.subject = 0.0;
    p.closeUp = 0.0;
    p.keep.clear();
    if (const auto found = testKeep.find (view); found != testKeep.end()) p.keep = found->second;

    if (v["focus"].isArray())
    {
        const auto dx = (double) v["focus"][0] - p.x, dy = (double) v["focus"][1] - p.y, dz = (double) v["focus"][2] - p.z;
        p.focusDistance = std::sqrt (dx * dx + dy * dy + dz * dz);
        p.fStop = v.hasProperty ("fstop") ? (double) v["fstop"] : 4.0;
    }
    return true;
}

void StageLiveView::resized()                  { place(); }
void StageLiveView::parentHierarchyChanged()   { place(); }
void StageLiveView::visibilityChanged()        { place(); }

void StageLiveView::place()
{
    host.setBounds (getLocalBounds());
    auto* peer = getPeer();
    const auto scale = peer != nullptr ? peer->getPlatformScaleFactor() * Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())->scale : 2.0;
    if (! getLocalBounds().isEmpty())
        live->setSize (roundToInt (getWidth() * scale), roundToInt (getHeight() * scale));

    if (overlay == nullptr) return;
    const auto wanted = peer != nullptr && isShowing() && overlayOn();

    if (wanted && ! overlay->isOnDesktop())
    {
        overlay->addToDesktop (0, peer->getNativeHandle());
        overlay->setVisible (true);
        if (auto* own = overlay->getPeer())
            stage::placeAbove (own->getNativeHandle(), live->nativeView());
    }
    else if (! wanted && overlay->isOnDesktop())
    {
        overlay->removeFromDesktop();
    }

    if (overlay->isOnDesktop())
        if (auto* top = getTopLevelComponent())
            overlay->setBounds (top->getLocalArea (this, getLocalBounds()));
}

//==============================================================================
AudioProcessorParameter* StageLiveView::parameterOf (Binding& b)
{
    auto* m = engine.find (b.memberId);
    auto* p = m != nullptr ? m->processor() : nullptr;

    if (p != b.source)      // a different plugin instance (or none): look the parameter up afresh, by name (as followPluginAmps)
    {
        b.source = p;
        b.found = nullptr;
        if (p != nullptr)
            for (auto* parameter : p->getParameters())
                if (parameter->getName (64) == b.parameter) { b.found = parameter; break; }
    }
    return b.found;
}

void StageLiveView::timerCallback()
{
    // the parts that follow a plugin: a read on the message thread, and a word to the engine only when the value changed
    for (auto& b : bindings)
        if (auto* parameter = parameterOf (b))
            if (const auto v = parameter->getValue(); std::abs (v - b.shown) > 1.0e-4f)
            {
                b.shown = v;
                live->setControl (b.control.toStdString(), v);
            }

    // audio first (plan 9.3): less is drawn while a take is recorded, when the Mac is warm, and when the audio was late
    const auto late = engine.timeline.lateBlocks.load();
    if (late > lateSeen) lateHold = 30 * 20;        // (cheapest for 20 s after a late block; a count set back to 0 by a test is not one)
    else if (lateHold > 0) --lateHold;
    lateSeen = late;

    auto tier = 0;
    if (engine.studio().isRecording())  tier = 1;
    if (stage::thermalLevel() == 1)     tier = jmax (tier, 1);
    if (stage::thermalLevel() >= 2)     tier = 2;
    if (lateHold > 0)                   tier = 2;
    live->setTier (manualTier >= 0 ? manualTier : tier);
    live->setMovesCheaply (cheapMovesOverride >= 0 ? cheapMovesOverride == 1 : ! engine.members.isEmpty());      // (any player's sound: plan 9.3)
}

//==============================================================================
String StageLiveView::test (const StringArray& w)
{
    const auto verb = w[1];

    if (verb == "view" || verb == "pose")
    {
        stage::Pose p;
        auto seconds = 0.0;
        if (verb == "view")
        {
            if (! poseOf (w[2], p)) return "no view called " + w[2];
            seconds = w[3].getDoubleValue();
            heading = w[2].startsWith ("home") ? "Whole room" : w[2];
        }
        else
        {
            p.x = w[2].getDoubleValue(); p.y = w[3].getDoubleValue(); p.z = w[4].getDoubleValue();
            p.heading = w[5].getDoubleValue(); p.pitch = w[6].getDoubleValue(); p.lensMm = w[7].getDoubleValue();
            seconds = w[8].getDoubleValue();
        }
        if (seconds > 0.0) live->moveTo (p, seconds); else live->show (p);
        if (overlay != nullptr) { overlay->heading = heading; overlay->tag = heading == "Whole room" ? String() : String ("Guitar 1"); overlay->repaint(); }
    }
    else if (verb == "tier")      { manualTier = w[2] == "auto" ? -1 : w[2].getIntValue(); }
    else if (verb == "strip")     { live->strip (w[2].toStdString()); }
    else if (verb == "closelight")
    {
        // closelight <watts> [<r> <g> <b> [<right> <up> <back> [<reach m> [<cone deg> [<size m>]]]]]: to settle the close-up's light by eye
        stage::Live::CloseUpLight l;
        l.watts = w[2].getDoubleValue();
        if (w.size() > 5)  { l.r = w[3].getFloatValue(); l.g = w[4].getFloatValue(); l.b = w[5].getFloatValue(); }
        if (w.size() > 8)  { l.right = w[6].getDoubleValue(); l.up = w[7].getDoubleValue(); l.back = w[8].getDoubleValue(); }
        if (w.size() > 9)  l.reachM = w[9].getDoubleValue();
        if (w.size() > 10) l.coneDeg = w[10].getDoubleValue();
        if (w.size() > 11) l.sizeM = w[11].getDoubleValue();
        live->setCloseUpLight (l);
    }
    else if (verb == "safe")      { live->setSafeArea (w[2].getDoubleValue(), w[3].getDoubleValue(), w[4].getDoubleValue(), w[5].getDoubleValue()); }
    else if (verb == "keepout" || verb == "keep")
    {
        // keepout <six numbers> [<six numbers> ...]: boxes the camera must not pass through (the kit's stand-in)
        // keep <view> <six numbers> [...]: what that view must hold whole, until the export says
        std::vector<stage::Box> boxes;
        for (int i = verb == "keep" ? 3 : 2; i + 5 < w.size(); i += 6)
            boxes.push_back ({ w[i].getDoubleValue(), w[i + 1].getDoubleValue(), w[i + 2].getDoubleValue(), w[i + 3].getDoubleValue(), w[i + 4].getDoubleValue(), w[i + 5].getDoubleValue() });
        if (verb == "keep") testKeep[w[2]] = boxes; else live->setKeepOut (boxes);
    }
    else if (verb == "cheapmoves") { cheapMovesOverride = w[2] == "auto" ? -1 : w[2] == "on" ? 1 : 0; }
    else if (verb == "shot")      { live->shot (w[2].toStdString()); }
    else if (verb == "control")   { live->setControl (w[2].toStdString(), w[3].getFloatValue()); }
    else if (verb == "overlay")   { overlayWanted = w[2] != "off"; place(); }
    else if (verb == "bind")
    {
        Binding b;
        b.control = w[2]; b.memberId = w[3].getIntValue(); b.parameter = w.joinIntoString (" ", 4);
        bindings.removeIf ([&] (const Binding& other) { return other.control == b.control; });
        const auto found = parameterOf (b) != nullptr;
        bindings.add (b);
        return found ? String() : "no parameter called " + b.parameter;
    }
    else if (verb == "turn")
    {
        for (auto& b : bindings)
            if (b.control == w[2])
                if (auto* parameter = parameterOf (b); parameter != nullptr && parameter->isAutomatable())
                {
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost (jlimit (0.0f, 1.0f, w[3].getFloatValue()));
                    parameter->endChangeGesture();
                    engine.touch();     // plugin settings are part of the saved band
                    return {};
                }
        return "nothing bound to " + w[2];
    }
    else if (verb == "stats")
    {
        const auto s = live->stats();
        DynamicObject::Ptr root = new DynamicObject();
        root->setProperty ("ready", s.ready);
        root->setProperty ("error", String (s.error));
        root->setProperty ("frames", (int64) s.frames);
        root->setProperty ("framesSinceReset", (int64) s.framesSinceReset);
        root->setProperty ("frameMs", var (new DynamicObject()));
        const auto group = [&] (const char* name, double median, double p95, double worst)
        {
            DynamicObject::Ptr g = new DynamicObject();
            g->setProperty ("median", median); g->setProperty ("p95", p95); g->setProperty ("worst", worst);
            root->setProperty (name, g.get());
        };
        group ("frameMs", s.medianFrameMs, s.p95FrameMs, s.worstFrameMs);
        group ("gpuMs", s.medianGpuMs, s.p95GpuMs, s.worstGpuMs);
        group ("intervalMs", s.medianIntervalMs, 0.0, s.worstIntervalMs);
        root->setProperty ("slowFrames", s.slowFrames);
        root->setProperty ("gapsOver25", s.gapsOver25);
        root->setProperty ("skippedFrames", s.skippedFrames);
        { Array<var> gaps; for (const auto& g : s.gaps) gaps.add (String (g)); root->setProperty ("gaps", gaps); }
        root->setProperty ("gpuMB", stage::gpuAllocatedMB());
        root->setProperty ("readable", s.readable);
        root->setProperty ("renderThreadCpuSeconds", s.renderThreadCpuSeconds);
        root->setProperty ("loadMs", s.loadMs);
        root->setProperty ("triangles", (int64) s.triangles);
        root->setProperty ("objects", s.renderables);
        root->setProperty ("lights", s.lights);
        root->setProperty ("shadowedLights", s.shadowedLights);
        root->setProperty ("width", s.width);
        root->setProperty ("height", s.height);
        root->setProperty ("tier", s.tier);
        root->setProperty ("lensMm", s.lensMm);
        root->setProperty ("rigWhole", s.rigWhole);
        {
            auto* route = new DynamicObject();
            route->setProperty ("turnDeg", s.routeTurnDeg); route->setProperty ("liftDeg", s.routeLiftDeg); route->setProperty ("backOff", s.routeBackOff);
            route->setProperty ("metres", s.routeMetres); route->setProperty ("clear", s.routeClear); route->setProperty ("blocked", s.routeBlocked);
            root->setProperty ("route", var (route));
            auto* placed = new DynamicObject();
            for (const auto& m : s.placed)
                placed->setProperty (Identifier (String (m.first).upToLastOccurrenceOf (".", false, false)), Array<var> { m.second.x0, m.second.y0, m.second.z0, m.second.x1, m.second.y1, m.second.z1 });
            root->setProperty ("placed", var (placed));
            const auto now = live->poseNow();
            root->setProperty ("pose", Array<var> { now.x, now.y, now.z, now.heading, now.pitch });
        }
        root->setProperty ("cheapMoves", cheapMovesOverride >= 0 ? cheapMovesOverride == 1 : ! engine.members.isEmpty());
        root->setProperty ("lateHold", lateHold);
        root->setProperty ("recording", engine.studio().isRecording());
        root->setProperty ("moving", s.moving);
        root->setProperty ("shots", live->shotsWritten());
        root->setProperty ("thermal", stage::thermalLevel());
        root->setProperty ("overlayOnDesktop", overlay != nullptr && overlay->isOnDesktop());
        if (overlay != nullptr && overlay->isOnDesktop())
        {
            const auto b = overlay->getBounds();
            root->setProperty ("overlayBounds", String (b.getX()) + " " + String (b.getY()) + " " + String (b.getWidth()) + " " + String (b.getHeight()));
        }
        Array<var> bound;
        for (auto& b : bindings)
        {
            DynamicObject::Ptr o = new DynamicObject();
            auto* parameter = parameterOf (b);
            o->setProperty ("control", b.control); o->setProperty ("parameter", b.parameter); o->setProperty ("found", parameter != nullptr);
            if (parameter != nullptr) { o->setProperty ("value", parameter->getValue()); o->setProperty ("text", parameter->getText (parameter->getValue(), 32)); }
            bound.add (o.get());
        }
        root->setProperty ("bindings", bound);
        Array<var> notes;
        for (const auto& n : s.notes) notes.add (String (n));
        root->setProperty ("notes", notes);
        File (w[2]).replaceWithText (JSON::toString (var (root.get())));
        if (w[3] == "reset") live->resetStats();
    }
    else if (verb == "screenshot")
    {
        // the window as the window server shows it, the Metal view and the overlay included (not Live Room's own painting)
        if (! stage::captureWindowOf (live->nativeView(), w[2].toStdString())) return "this macOS would not give a picture of the window";
    }
    else if (verb == "windowshot")
    {
        // Live Room's own painting cannot see a Metal view, so the picture is put together: the window as painted, the
        // engine's frame set into the view's place, the overlay painted over it. It shows the layout, not the screen.
        const auto frame = File (w[2]).getSiblingFile (File (w[2]).getFileNameWithoutExtension() + "_engine.png");
        frame.deleteFile();
        const auto before = live->shotsWritten();
        live->shot (frame.getFullPathName().toStdString());
        for (int i = 0; i < 200 && live->shotsWritten() == before; ++i) Thread::sleep (10);    // (a test's own wait; never in the app's use)

        if (auto* window = getTopLevelComponent())
        {
            auto image = window->createComponentSnapshot (window->getLocalBounds(), true, 2.0f);
            Graphics g (image);
            g.addTransform (AffineTransform::scale (2.0f));
            const auto area = window->getLocalArea (this, getLocalBounds());
            if (const auto drawn = ImageFileFormat::loadFrom (frame); drawn.isValid())
                g.drawImage (drawn, area.toFloat());
            if (overlay != nullptr && overlay->isOnDesktop())
                g.drawImageAt (overlay->createComponentSnapshot (overlay->getLocalBounds(), true, 1.0f), area.getX(), area.getY());
            File (w[2]).deleteFile();
            FileOutputStream out { File (w[2]) };
            PNGImageFormat().writeImageToStream (image, out);
        }
    }
    else
    {
        return "liveroom: view, pose, tier, shot, windowshot, stats, bind, turn, control, overlay";
    }

    return {};
}

#endif
