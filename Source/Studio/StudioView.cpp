#include "StudioView.h"
#include "StudioSheets.h"

namespace studio
{
namespace
{
constexpr int capHeight = 13;        // the playhead's cap, at the foot of the ruler
constexpr int playheadWidth = 11;

String memberLabel (Engine& engine, const Member& m)
{
    const auto* holder = m.ownerId != 0 ? engine.find (m.ownerId) : &m;
    return (holder != nullptr ? holder->name : m.name) + String::fromUTF8 ("  \xc2\xb7  ") + engine.instrumentName (m);
}

bool isArmed (Project& project, const Member& m)
{
    for (const auto& track : project.tree)
        if (track.hasType (ids::TRACK) && textIn (track, ids::member) == m.uid && flagIn (track, ids::armed))
            return true;

    return false;
}
}

//==============================================================================
/** The playhead: a line down the lanes with a cap in the ruler. It is a component of its own, a few pixels
    wide, so that moving it repaints those few pixels and nothing else.
*/
class StudioView::Playhead final : public Component
{
public:
    Playhead()
    {
        setInterceptsMouseClicks (false, false);
    }

    void paint (Graphics& g) override
    {
        const auto x = 5.0f + fraction;   // the line can sit on a half pixel, which a sharp screen shows
        Path cap;
        cap.startNewSubPath (x - 5.0f, 0.0f);
        cap.lineTo (x + 6.0f, 0.0f);
        cap.lineTo (x + 6.0f, 6.0f);
        cap.lineTo (x + 0.5f, (float) capHeight);
        cap.lineTo (x - 5.0f, 6.0f);
        cap.closeSubPath();
        g.setColour (look::playhead);
        g.fillPath (cap);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (x - 1.0f, (float) capHeight, 3.0f, (float) getHeight());
        g.setColour (look::playhead);
        g.fillRect (x, (float) capHeight - 1.0f, 1.0f, (float) getHeight());
    }

    float fraction = 0.0f;
};

//==============================================================================
/** What a project with no tracks shows: how to begin, and a button for each player in the room. */
class StudioView::EmptyState final : public Component
{
public:
    explicit EmptyState (StudioView& v)  : view (v)
    {
        addAndMakeVisible (emptyTrackButton);
        emptyTrackButton.label = "Add an empty track";
        emptyTrackButton.outlined = true;
        emptyTrackButton.chevron = true;
        emptyTrackButton.onClick = [this] { view.showAddMenu(); };
        refresh();
    }

    void refresh()
    {
        String now;

        for (auto* m : view.engine.members)
            now << m->id << ":" << memberLabel (view.engine, *m) << ";";

        if (now == shown)
            return;

        shown = now;
        buttons.clear();

        for (auto* m : view.engine.members)
        {
            auto* b = buttons.add (new IconButton (memberLabel (view.engine, *m), icons::record(), "Arm " + m->name + " for recording"));
            b->label = b->getName();
            b->outlined = true;
            b->tint = ui::red.brighter (0.15f);
            b->iconSize = 12.0f;
            b->onClick = [this, id = m->id] { view.arrange.daw.armMember (id, true); };
            addAndMakeVisible (b);
        }

        resized();
        repaint();
    }

    void resized() override
    {
        // the players' buttons, in centred rows under the two lines of words
        const auto font = ui::strong();
        auto y = getHeight() / 2 - 14;
        const auto widest = jmin (getWidth() - 80, 760);
        Array<Array<IconButton*>> rows;
        rows.add ({});
        auto used = 0;

        for (auto* b : buttons)
        {
            const auto w = roundToInt (GlyphArrangement::getStringWidth (font, b->label)) + 46;

            if (used > 0 && used + w > widest)
            {
                rows.add ({});
                used = 0;
            }

            b->setSize (w, 30);
            rows.getReference (rows.size() - 1).add (b);
            used += w + 8;
        }

        for (auto& row : rows)
        {
            auto total = -8;

            for (auto* b : row)
                total += b->getWidth() + 8;

            auto x = (getWidth() - total) / 2;

            for (auto* b : row)
            {
                b->setTopLeftPosition (x, y);
                x += b->getWidth() + 8;
            }

            y += 38;
        }

        emptyTrackButton.setBounds ((getWidth() - 170) / 2, y + 12, 170, 28);
        wordsBottom = getHeight() / 2 - 30;
    }

    void paint (Graphics& g) override
    {
        g.fillAll (look::lanes);
        const auto nobody = buttons.isEmpty();
        g.setColour (ui::text);
        g.setFont (ui::font (20.0f, ui::Weight::bold));
        g.drawText ("Nothing recorded yet", 0, wordsBottom - 58, getWidth(), 28, Justification::centred);
        g.setColour (ui::dimText.brighter (0.35f));
        g.setFont (ui::font (13.0f));
        g.drawText (nobody ? "There is no one in the room. Add the band on the Stage tab, then come back here to record them."
                           : "Arm a member and press Record. Each player gets their own tracks, to cut, move and mix afterwards.",
                    20, wordsBottom - 26, getWidth() - 40, 20, Justification::centred);
    }

private:
    StudioView& view;
    OwnedArray<IconButton> buttons;
    IconButton emptyTrackButton { "Empty", {} };
    String shown { "?" };
    int wordsBottom = 0;
};

//==============================================================================
/** A panel open over the view: the view is dimmed and the card stands in the middle. */
class StudioView::Sheet final : public Component
{
public:
    Sheet (StudioView& v, std::unique_ptr<Component> c)  : view (v), card (std::move (c))
    {
        addAndMakeVisible (*card);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Colours::black.withAlpha (0.55f));
        const auto shadow = card->getBounds().toFloat();

        for (int i = 1; i <= 6; ++i)   // a soft shadow under the card
        {
            g.setColour (Colours::black.withAlpha (0.05f));
            g.fillRoundedRectangle (shadow.expanded ((float) i * 2.0f).translated (0.0f, 4.0f), 8.0f + (float) i * 2.0f);
        }
    }

    void resized() override
    {
        card->setCentrePosition (getWidth() / 2, jmax (card->getHeight() / 2 + 20, getHeight() * 2 / 5));
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (! card->getBounds().contains (e.getPosition()))
            view.closeSheet();
    }

private:
    StudioView& view;
    std::unique_ptr<Component> card;
};

//==============================================================================
StudioView::StudioView (Engine& e)  : engine (e), arrange (e)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);

    addAndMakeVisible (bar);
    addAndMakeVisible (headers);
    addAndMakeVisible (timeline);
    timeline.addAndMakeVisible (ruler);
    timeline.addAndMakeVisible (lanes);
    playhead = std::make_unique<Playhead>();
    timeline.addAndMakeVisible (*playhead);
    timeline.setInterceptsMouseClicks (false, true);


    for (auto* b : { &addButton, &zoomOutButton, &zoomInButton, &zoomFitButton, &shorterButton, &tallerButton })
        addAndMakeVisible (b);

    shorterButton.iconSize = tallerButton.iconSize = 12.0f;
    shorterButton.onClick = [this] { arrange.setHeightScale (arrange.heightScale / 1.25); };
    tallerButton.onClick = [this] { arrange.setHeightScale (arrange.heightScale * 1.25); };

    addButton.label = "Track";
    addButton.outlined = true;
    addButton.iconSize = 12.0f;
    addButton.onClick = [this] { showAddMenu(); };

    for (auto* b : { &zoomOutButton, &zoomInButton, &zoomFitButton })
        b->iconSize = 12.0f;

    zoomOutButton.onClick = [this] { arrange.setZoom (arrange.pixelsPerSecond / 1.5, arrange.viewWidth * 0.5); };
    zoomInButton.onClick = [this] { arrange.setZoom (arrange.pixelsPerSecond * 1.5, arrange.viewWidth * 0.5); };
    zoomFitButton.onClick = [this] { arrange.zoomToSelection(); };

    for (auto* s : { &acrossBar, &downBar })
    {
        addAndMakeVisible (s);
        s->setAutoHide (false);
        s->setColour (ScrollBar::thumbColourId, ui::line.brighter (0.12f));
        s->addListener (this);
    }

    addChildComponent (pianoRoll);
    pianoRoll.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, lanes); };
    pianoRoll.onMagnify = [this] (const MouseEvent& ev, float scale) { magnify (ev, scale, lanes); };
    pianoRoll.onClose = [this] { openPianoRoll (0); };
    pianoRoll.onActive = [this] { grabKeyboardFocus(); pianoActive = true; };
    arrange.openMidiClip = [this] (int id) { openPianoRoll (id); };

    emptyState = std::make_unique<EmptyState> (*this);
    addChildComponent (*emptyState);

    bar.onProjectMenu = [this] { showProjectMenu(); };
    bar.onExport = [this] { showExport(); };

    ruler.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, ruler); };
    lanes.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, lanes); };
    headers.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, headers); };
    ruler.onMagnify = [this] (const MouseEvent& ev, float scale) { magnify (ev, scale, ruler); };
    lanes.onMagnify = [this] (const MouseEvent& ev, float scale) { magnify (ev, scale, lanes); };

    arrange.onChange = [this] (int what) { arrangeChanged (what); };
    arrange.wantFocus = [this] { grabKeyboardFocus(); pianoActive = false; };
    arrange.askConfirm = [this] (const String& title, const String& text, const String& okText, std::function<void()> go)
    {
        showSheet (makeConfirmCard (title, text, okText, std::move (go), [this] { closeSheet(); }));
    };
    arrange.askName = [this] (const String& title, const String& initial, std::function<void (const String&)> use)
    {
        showSheet (makeNameCard (title, {}, initial, "OK", [use] (const String& name) { use (name); return String(); }, [this] { closeSheet(); }));
    };

    engine.addChangeListener (this);
    arrange.daw.addChangeListener (this);
    shownFolder = arrange.project.folder().getFullPathName();

    vblank = std::make_unique<VBlankAttachment> (this, [this] { frame(); });
    startTimerHz (30);
    headers.rebuild();
    emptyState->setVisible (arrange.rows().empty());

    testDriver = makeTestDriver (*this);
}

StudioView::~StudioView()
{
    testDriver.reset();
    vblank.reset();
    stopTimer();
    arrange.daw.removeChangeListener (this);
    engine.removeChangeListener (this);
    arrange.onChange = nullptr;
}

//==============================================================================
void StudioView::resized()
{
    auto area = getLocalBounds();
    bar.setBounds (area.removeFromTop (look::barHeight));
    statusArea = area.removeFromBottom (look::statusHeight);

    auto zoom = statusArea.withTrimmedRight (10);
    zoomInButton.setBounds (zoom.removeFromRight (24).withSizeKeepingCentre (24, 20));
    zoomOutButton.setBounds (zoom.removeFromRight (24).withSizeKeepingCentre (24, 20));
    zoomFitButton.setBounds (zoom.removeFromRight (24).withSizeKeepingCentre (24, 20));
    widthCaption = zoom.removeFromRight (44);
    tallerButton.setBounds (zoom.removeFromRight (24).withSizeKeepingCentre (24, 20));
    shorterButton.setBounds (zoom.removeFromRight (24).withSizeKeepingCentre (24, 20));
    heightCaption = zoom.removeFromRight (48);
    statusRightEdge = zoom.getRight() - 6;

    emptyState->setBounds (area);

    if (pianoRoll.isVisible())   // the piano roll takes the lower part, under the tracks
        pianoRoll.setBounds (area.removeFromBottom (jlimit (220, 460, area.getHeight() * 46 / 100)));

    auto left = area.removeFromLeft (look::headerWidth);
    cornerArea = left.removeFromTop (look::rulerHeight);
    addButton.setBounds (cornerArea.withTrimmedRight (10).removeFromRight (74).withSizeKeepingCentre (74, 22));
    headers.setBounds (left.withTrimmedBottom (look::scrollBarSize));

    downBar.setBounds (area.removeFromRight (look::scrollBarSize).withTrimmedTop (look::rulerHeight).withTrimmedBottom (look::scrollBarSize));
    acrossBar.setBounds (area.removeFromBottom (look::scrollBarSize));
    timeline.setBounds (area);
    ruler.setBounds (0, 0, area.getWidth(), look::rulerHeight);
    lanes.setBounds (0, look::rulerHeight, area.getWidth(), area.getHeight() - look::rulerHeight);
    arrange.viewWidth = lanes.getWidth();
    arrange.viewHeight = lanes.getHeight();

    if (sheet != nullptr)
        sheet->setBounds (getLocalBounds());

    if (fitWhenSized && lanes.getWidth() > 100)
    {
        fitWhenSized = false;
        arrange.zoomToFit();
    }

    arrange.setScroll (arrange.scrollX, arrange.scrollY);   // (keeps it within what there is to see)
    syncScrollBars();
    headers.layOut();
    movePlayhead();
}

void StudioView::paint (Graphics& g)
{
    g.fillAll (ui::panel);

    // the corner above the track headers
    look::drawCaption (g, "Tracks", cornerArea.withTrimmedLeft (14));
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (cornerArea.getX(), cornerArea.getBottom() - 1, cornerArea.getWidth(), 1);

    // the line along the bottom: what was just done (or what undo would take back), and where things stand
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (statusArea.getX(), statusArea.getY(), statusArea.getWidth(), 1);
    g.setFont (ui::small());
    g.setColour (ui::dimText.brighter (0.3f));
    g.drawText (statusLeft, statusArea.withTrimmedLeft (14).withWidth (getWidth() / 2), Justification::centredLeft, true);
    g.setColour (ui::dimText);
    g.drawText (statusRight, statusArea.withRight (statusRightEdge).withTrimmedLeft (getWidth() / 2), Justification::centredRight, true);
    look::drawCaption (g, "Width", widthCaption, Justification::centredRight);
    look::drawCaption (g, "Height", heightCaption, Justification::centredRight);
}

void StudioView::paintOverChildren (Graphics& g)
{
    if (emptyState->isVisible())
        return;

    // a hairline between the headers and the lanes
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRect (look::headerWidth - 1, cornerArea.getY(), 1, statusArea.getY() - cornerArea.getY());

    // tracks but nothing on them yet: say what to do next
    if (const auto hint = hintForEmptyLanes(); hint.isNotEmpty())
    {
        const auto area = timeline.getBounds().withTrimmedTop (look::rulerHeight);

        if (g.getClipBounds().intersects (area))
        {
            g.setColour (ui::dimText.brighter (0.3f));
            g.setFont (ui::font (13.0f));
            g.drawText (hint, area.withTrimmedTop (jmin (area.getHeight() - 30, arrange.contentHeight() + 24)).withHeight (24), Justification::centred, true);
        }
    }
}

String StudioView::hintForEmptyLanes()
{
    if (arrange.daw.isRecording())
        return {};

    auto armed = 0;

    for (const auto& row : arrange.rows())
    {
        if (! row.clips.empty())
            return {};

        armed += row.armed ? 1 : 0;
    }

    if (arrange.rows().empty())
        return {};

    const auto bars = arrange.daw.countInBars();
    return armed > 0 ? "Ready. Press Record (R)" + (bars > 0 ? ": " + String (bars) + (bars == 1 ? " bar" : " bars") + " of count-in, then play." : String (" and play."))
                     : String ("Arm a player with the R on their track, then press Record.");
}

//==============================================================================
void StudioView::visibilityChanged()
{
    if (isShowing())
    {
        emptyState->setVisible (arrange.rows().empty());
        emptyState->refresh();
        headers.rebuild();
        bar.refresh();
        grabKeyboardFocus();
    }
}

void StudioView::changeListenerCallback (ChangeBroadcaster*)
{
    // the transport, the project or the band changed
    if (const auto folder = arrange.project.folder().getFullPathName(); folder != shownFolder)
    {
        shownFolder = folder;
        projectSwitched();
    }

    bar.refresh();

    if (isShowing())
    {
        emptyState->refresh();
        headers.refresh();
        repaint (statusArea);
    }
}

void StudioView::projectSwitched()
{
    // Nothing the view remembers about the last project may carry over: track and clip ids start again at 1
    // in every project, so an open take lane or the piano roll's clip would land on something unrelated.
    arrange.peaks.clear();
    arrange.selected.clear();
    arrange.takesOpen.clear();
    arrange.automationOpen.clear();
    arrange.loopPreview.reset();
    arrange.punchPreview.reset();
    arrange.dropLine = -1;
    arrange.liveTakes.clear();
    arrange.liveStart = -1;
    lanes.cancelDrag();

    if (pianoRoll.isVisible())
        openPianoRoll (0);

    arrange.invalidate();
    arrange.scrollX = arrange.leftEdge();
    arrange.scrollY = 0;
    arrange.statusText.clear();
    headers.rebuild();

    if (lanes.getWidth() > 100)   arrange.zoomToFit();
    else                          fitWhenSized = true;

    arrangeChanged (Arrange::view | Arrange::content | Arrange::tracks | Arrange::status);
}

void StudioView::arrangeChanged (int what)
{
    if ((what & Arrange::tracks) != 0)
    {
        headers.rebuild();
        const auto empty = arrange.rows().empty();

        if (empty != emptyState->isVisible())
        {
            emptyState->setVisible (empty);
            emptyState->refresh();
            repaint();
        }
    }

    if ((what & (Arrange::content | Arrange::view | Arrange::selection)) != 0)
    {
        if (! turningPage)
            holdLanes (false);   // (drawn straight to the window while they are changing: see holdLanes)

        lanes.repaint();
    }

    if (pianoRoll.isVisible())
    {
        if ((what & (Arrange::content | Arrange::tracks)) != 0)   pianoRoll.refresh();
        else if ((what & Arrange::view) != 0)                     pianoRoll.repaintTimeArea();
    }

    if ((what & (Arrange::content | Arrange::view)) != 0)
    {
        ruler.repaint();
        headers.layOut();
        syncScrollBars();
        movePlayhead();
        bar.refresh();
    }

    if ((what & Arrange::status) != 0)
        statusSaidAt = Time::getMillisecondCounter();
}

void StudioView::holdLanes (bool asPicture)
{
    /*  macOS joins everything that needs painting in one frame into a single rectangle, so while the timeline
        plays, the playhead's sliver, a meter and the read-out together become a large part of the lanes. To keep
        that from redrawing clips sixty times a second, the lanes and ruler are held as a picture while the
        timeline rolls and nothing else is going on: the playhead then moves over the picture and the lanes are
        not painted at all. Making the picture is slower than drawing straight to the window (which the system
        does off this thread), so as soon as the view scrolls, zooms or is edited it goes back to drawing straight.
    */
    if (! asPicture)
        lanesChangedAt = Time::getMillisecondCounter();

    if (asPicture != lanesHeld)
    {
        lanesHeld = asPicture;
        lanes.setBufferedToImage (asPicture);
        ruler.setBufferedToImage (asPicture);
    }
}

void StudioView::timerCallback()
{
    if (! isShowing())
        return;

    ++ticks;
    arrange.tick();
    headers.tick();

    const auto rolling = arrange.daw.isPlaying() || arrange.daw.isRecording();

    if (lanes.isMouseButtonDown() || ruler.isMouseButtonDown())
        holdLanes (false);   // something is being dragged
    else if (rolling != lanesHeld && (! rolling || Time::getMillisecondCounter() - lanesChangedAt > 500))
        holdLanes (rolling);

    // the take being recorded grows: paint the new sliver of it
    if (arrange.liveStart >= 0)
    {
        const auto to = (int) std::ceil (arrange.xOf (arrange.liveEnd)) + 1;
        const auto from = jlimit (0, to, liveDrawnTo - 3);
        lanes.repaint (from, 0, to - from, lanes.getHeight());
        liveDrawnTo = to;
    }
    else
    {
        liveDrawnTo = 0;
    }

    if (ticks % 6 == 0)
    {
        // the line along the bottom
        const auto recent = arrange.statusText.isNotEmpty() && Time::getMillisecondCounter() - statusSaidAt < 6000;
        auto leftText = recent ? arrange.statusText
                               : arrange.project.undo.canUndo() ? "Undo: " + arrange.project.undo.getUndoDescription() : String();
        const auto count = (int) arrange.selected.size();
        auto rightText = count > 0 ? String (count) + (count == 1 ? " clip selected" : " clips selected") + String::fromUTF8 ("   \xc2\xb7   ") : String();
        rightText << (arrange.project.folder() == File() ? "Not saved yet: recording gives it a folder"
                      : arrange.project.isDirty() ? "Unsaved changes (it saves itself)" : "All changes saved");

        if (leftText != statusLeft || rightText != statusRight)
        {
            statusLeft = leftText;
            statusRight = rightText;
            repaint (statusArea);
        }
    }
}

//==============================================================================
// THE PLAYHEAD
void StudioView::frame()
{
    if (! isShowing())
        return;

    const auto began = Time::getHighResolutionTicks();
    const auto now = Time::getMillisecondCounterHiRes();
    const auto raw = arrange.daw.position();
    const auto rolling = (arrange.daw.isPlaying() || arrange.daw.isRecording()) && ! arrange.daw.isCountingIn();

    if (raw != reportedAt)
    {
        reportedAt = raw;
        reportedTime = now;
    }

    // The engine reports where it is once per block of sound. Between reports the playhead is carried on at
    // the speed of the timeline, so it glides instead of stepping.
    auto shown = raw;

    if (rolling)
    {
        shown += (int64) (jmin (now - reportedTime, 40.0) * arrange.rate() * 0.001);

        if (shown < playheadAt && playheadAt - shown < (int64) (arrange.rate() * 0.04))
            shown = playheadAt;   // (never a small step backwards)
    }

    if (shown != playheadAt)
    {
        playheadAt = shown;

        // following: when the playhead nears the right edge the view turns the page
        if (arrange.follow && rolling && ! lanes.isMouseButtonDown() && ! ruler.isMouseButtonDown())
        {
            const auto x = arrange.xOf (shown);

            const ScopedValueSetter<bool> turning (turningPage, true);   // (one new picture of the lanes, not a spell of redrawing)

            if (x > (double) arrange.viewWidth - 30.0 || x < 0.0)
                arrange.setScroll ((double) shown - (double) arrange.viewWidth * 0.08 * arrange.samplesPerPixel(), arrange.scrollY);
        }

        movePlayhead();
    }

    bar.tick (playheadAt);

    const auto ms = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - began) * 1000.0;
    ++frameStats.frames;
    frameStats.totalMs += ms;
    frameStats.slowestMs = jmax (frameStats.slowestMs, ms);
}

void StudioView::openPianoRoll (int clipId)
{
    pianoRoll.setVisible (clipId != 0);
    pianoActive = clipId != 0;
    resized();
    pianoRoll.open (clipId);

    if (clipId != 0)
        arrange.select ({ clipId });

    pianoRoll.setPlayhead (playheadAt);
    repaint();
}

void StudioView::movePlayhead()
{
    if (pianoRoll.isVisible())
        pianoRoll.setPlayhead (playheadAt);


    const auto x = arrange.xOf (playheadAt);

    if (x < -1.0 || x > (double) arrange.viewWidth + 1.0)
    {
        playhead->setVisible (false);
        return;
    }

    const auto whole = std::floor (x);
    const auto fraction = x - whole >= 0.5 ? 0.5f : 0.0f;
    const Rectangle<int> bounds ((int) whole - 5, look::rulerHeight - capHeight, playheadWidth, capHeight + lanes.getHeight());

    if (! approximatelyEqual (fraction, playhead->fraction))
    {
        playhead->fraction = fraction;
        playhead->repaint();
    }

    playhead->setBounds (bounds);
    playhead->setVisible (true);
}

//==============================================================================
// SCROLLING AND ZOOMING
void StudioView::syncScrollBars()
{
    const ScopedValueSetter<bool> guard (settingBars, true);
    const auto rate = arrange.rate();
    acrossBar.setRangeLimits (arrange.leftEdge() / rate, (double) arrange.timelineLength() / rate, dontSendNotification);
    acrossBar.setCurrentRange (arrange.scrollX / rate, (double) arrange.viewWidth / arrange.pixelsPerSecond, dontSendNotification);
    downBar.setRangeLimits (0.0, (double) jmax (arrange.viewHeight, arrange.contentHeight() + 40), dontSendNotification);
    downBar.setCurrentRange ((double) arrange.scrollY, (double) arrange.viewHeight, dontSendNotification);
}

void StudioView::scrollBarMoved (ScrollBar* moved, double newRangeStart)
{
    if (settingBars)
        return;

    if (moved == &acrossBar)   arrange.setScroll (newRangeStart * arrange.rate(), arrange.scrollY);
    else                       arrange.setScroll (arrange.scrollX, roundToInt (newRangeStart));
}

void StudioView::wheel (const MouseEvent& e, const MouseWheelDetails& details, Component& from)
{
    const auto x = (double) e.getEventRelativeTo (&lanes).position.x;

    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        // cmd-scroll zooms about the pointer; with alt as well, it makes the tracks taller
        if (e.mods.isAltDown())      arrange.setHeightScale (arrange.heightScale * std::exp ((double) details.deltaY * 1.5));
        else if (&from != &headers)  arrange.setZoom (arrange.pixelsPerSecond * std::exp ((double) details.deltaY * 2.0), x);

        return;
    }

    auto across = (double) details.deltaX, down = (double) details.deltaY;

    if (e.mods.isShiftDown() && approximatelyEqual (across, 0.0))   // a plain mouse wheel: shift scrolls sideways
        std::swap (across, down);

    if (&from == &headers)
        across = 0.0;

    arrange.setScroll (arrange.scrollX - across * 320.0 * arrange.samplesPerPixel(), arrange.scrollY - roundToInt (down * 320.0));
}

void StudioView::magnify (const MouseEvent& e, float scale, Component&)
{
    arrange.setZoom (arrange.pixelsPerSecond * (double) scale, (double) e.getEventRelativeTo (&lanes).position.x);
}

//==============================================================================
// THE KEYBOARD
bool StudioView::textFieldOpen() const
{
    // a clip or track being renamed, the tempo being typed, a name panel: anywhere text is being typed in the Studio
    std::function<bool (const Component&)> search = [&search] (const Component& c)
    {
        for (auto* child : c.getChildren())
            if (child->isVisible() && (dynamic_cast<TextEditor*> (child) != nullptr || search (*child)))
                return true;

        return false;
    };

    return search (*this);
}

bool StudioView::keyPressed (const KeyPress& key)
{
    // While text is being typed, no key is a project shortcut: Cmd-Z belongs to the text, Cmd-D and Delete
    // must not reach the clips. (The text field has first refusal; what it passes on is dropped here.)
    if (textFieldOpen())
    {
        if (sheet != nullptr && key == KeyPress::escapeKey)
            closeSheet();

        return true;
    }

    if (sheet != nullptr)
    {
        if (key == KeyPress::escapeKey)
            closeSheet();

        return true;
    }

    if (pianoRoll.isVisible() && pianoActive && pianoRoll.keyPressed (key))
        return true;

    const auto mods = key.getModifiers();
    const auto cmd = mods.isCommandDown();
    const auto shift = mods.isShiftDown();
    const auto code = key.getKeyCode();
    const auto letter = [&] (char c) { return code == c || code == CharacterFunctions::toUpperCase ((juce_wchar) c); };

    if (key == KeyPress::spaceKey)                                   { bar.togglePlay(); return true; }
    if (key == KeyPress::returnKey)                                  { arrange.daw.locate (0); arrange.reveal (0); return true; }
    if (cmd && letter ('z'))                                         { if (shift) arrange.redo(); else arrange.undo(); return true; }
    if (cmd && letter ('d'))                                         { arrange.duplicateSelected(); return true; }
    if (cmd && letter ('t'))                                         { arrange.splitSelectedAt (arrange.snapped (arrange.daw.position(), true)); return true; }
    if (cmd && letter ('a'))                                         { arrange.selectAll(); return true; }
    if (cmd && letter ('e'))                                         { showExport(); return true; }
    if (cmd && (code == '=' || code == '+'))                         { zoomInButton.onClick(); return true; }
    if (cmd && code == '-')                                          { zoomOutButton.onClick(); return true; }
    if (key == KeyPress::deleteKey || key == KeyPress::backspaceKey) { arrange.deleteSelected(); return true; }

    if (key == KeyPress::escapeKey)
    {
        if (lanes.cancelDrag())
            return true;

        if (arrange.splitTool)
        {
            arrange.splitTool = false;
            arrangeChanged (Arrange::view);
        }
        else
        {
            arrange.select ({});
        }

        return true;
    }

    if ((key.isKeyCode (KeyPress::leftKey) || key.isKeyCode (KeyPress::rightKey)) && ! cmd)
    {
        // the playhead steps along the grid
        const auto step = (int64) (arrange.project.samplesPerBeat() * (shift ? arrange.project.beatsPerBar() : 1));
        const auto to = arrange.project.snapToBeat (jmax ((int64) 0, arrange.daw.position() + (key.isKeyCode (KeyPress::leftKey) ? -step : step)));
        arrange.daw.locate (to);
        arrange.reveal (to);
        return true;
    }

    if (cmd || mods.isAltDown() || mods.isCtrlDown())
        return false;

    if (code == ',' || code == '.')   { arrange.jumpToMarker (code == ',' ? -1 : 1); return true; }   // the marker before, the marker after
    if (letter ('r'))   { bar.toggleRecord(); return true; }
    if (letter ('l'))   { bar.toggleLoop(); return true; }
    if (letter ('k'))   { bar.toggleClick(); return true; }
    if (letter ('m'))   { arrange.toggleMuteSelected(); return true; }
    if (letter ('z'))   { if (shift) arrange.zoomToFit(); else arrange.zoomToSelection(); return true; }

    if (letter ('n') || letter ('t') || letter ('f'))
    {
        auto& what = letter ('n') ? arrange.snapOn : letter ('t') ? arrange.splitTool : arrange.follow;
        what = ! what;
        arrangeChanged (Arrange::view);
        return true;
    }

    return false;
}

//==============================================================================
// MENUS AND PANELS
void StudioView::showAddMenu()
{
    enum { audioTrack = 5000, midiTrack };
    PopupMenu menu;
    menu.addSectionHeader ("Record a band member");

    for (auto* m : engine.members)
        menu.addItem (m->id + 1, memberLabel (engine, *m), ! arrange.daw.isRecording(), isArmed (arrange.project, *m));

    if (engine.members.isEmpty())
        menu.addItem (-1, "No one is in the room: add them on the Stage tab", false);

    menu.addSeparator();
    menu.addSectionHeader ("Empty track");
    menu.addItem (audioTrack, "Audio track");
    menu.addItem (midiTrack, "MIDI track");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (emptyState->isVisible() ? (Component*) emptyState.get() : &addButton), [this] (int result)
    {
        if (result == audioTrack || result == midiTrack)
        {
            arrange.project.beginEdit ("Add track");
            arrange.project.addTrack (result == midiTrack ? "MIDI" : "Audio", result == midiTrack ? "midi" : "audio", {}, result == midiTrack ? "" : "wet");
        }
        else if (auto* m = engine.find (result - 1); m != nullptr && result > 0)
        {
            arrange.daw.armMember (m->id, ! isArmed (arrange.project, *m));   // (makes their tracks, the first time)
        }
    });
}

void StudioView::showProjectMenu()
{
    enum { newProject = 1, renameIt, reveal, exportIt, firstProject = 100 };
    const auto names = Project::namesIn (arrange.daw.projectsFolder());
    const auto current = arrange.project.folder().getFileName();
    const auto hasFolder = arrange.project.folder() != File();
    const auto busy = arrange.daw.isRecording() || arrange.daw.isExporting();

    PopupMenu open;

    for (int i = 0; i < names.size(); ++i)
        open.addItem (firstProject + i, names[i], ! busy, names[i] == current);

    if (names.isEmpty())
        open.addItem (-1, "No projects yet", false);

    PopupMenu menu;
    menu.addSectionHeader ("Project");
    menu.addItem (newProject, "New Project...", ! busy);
    menu.addSubMenu ("Open", open);
    menu.addItem (renameIt, hasFolder ? "Rename..." : "Save As...", ! busy);
    menu.addSeparator();
    menu.addItem (reveal, "Show in Finder", hasFolder);
    menu.addItem (exportIt, "Export...", ! busy);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (bar.projectButton), [this, names] (int result)
    {
        if (result == newProject)       showProjectName (false);
        else if (result == renameIt)    showProjectName (true);
        else if (result == reveal)      arrange.project.folder().revealToUser();
        else if (result == exportIt)    showExport();
        else if (isPositiveAndBelow (result - firstProject, names.size()))
        {
            if (! arrange.daw.openProject (names[result - firstProject]))
                arrange.say ("Couldn't open " + names[result - firstProject]);
        }
    });
}

void StudioView::showSheet (std::unique_ptr<Component> card)
{
    sheet = std::make_unique<Sheet> (*this, std::move (card));
    addAndMakeVisible (*sheet);
    sheet->setBounds (getLocalBounds());
    sheet->toFront (true);
}

void StudioView::closeSheet()
{
    // (asked for from inside the panel's own buttons, so it is taken away once they have finished)
    MessageManager::callAsync ([safe = SafePointer<StudioView> (this)]
    {
        if (safe != nullptr)
        {
            safe->sheet.reset();
            safe->grabKeyboardFocus();
        }
    });
}

void StudioView::showExport()
{
    showSheet (makeExportCard (arrange, [this] { closeSheet(); }));
}

String StudioView::nameProject (bool renaming, const String& name)
{
    if (! renaming)
        return arrange.daw.newProject (name) ? String() : String ("Couldn't make that project. Is it recording or exporting?");

    // an unsaved project is given a folder under that name; a saved one has its folder renamed
    const auto hasFolder = arrange.project.folder() != File();
    const auto ok = hasFolder ? arrange.project.rename (name) : arrange.project.saveAs (arrange.daw.projectsFolder(), name);

    if (! ok)
        return hasFolder ? "That name is taken, or the folder couldn't be renamed." : "Couldn't save it under that name.";

    arrange.daw.saveProject();

    // The Studio notes which project to open next time only when one is opened or made, or at a clean quit.
    // A rename changes the folder's name, so it is written down now: a crash must not leave it pointing at a
    // folder that no longer exists.
    {
        const auto file = engine.dataFolder().getChildFile ("studio.xml");
        auto settings = parseXML (file);

        if (settings == nullptr)
            settings = std::make_unique<XmlElement> ("Studio");

        settings->setAttribute ("project", arrange.project.folder().getFileName());
        settings->writeTo (file);
    }

    changeListenerCallback (nullptr);
    return {};
}

void StudioView::showProjectName (bool renaming)
{
    const auto hasFolder = arrange.project.folder() != File();

    if (! renaming)
    {
        showSheet (makeNameCard ("New project", "It starts empty, at the band's tempo. The project open now is saved first.",
                                 "Song " + String (Project::namesIn (arrange.daw.projectsFolder()).size() + 1), "Create",
                                 [this] (const String& name) { return nameProject (false, name); }, [this] { closeSheet(); }));
        return;
    }

    showSheet (makeNameCard (hasFolder ? "Rename project" : "Save project as",
                             hasFolder ? "Its folder is renamed too. Nothing else changes." : "It gets a folder of its own, where its recordings will be kept.",
                             arrange.project.name().isNotEmpty() ? arrange.project.name() : String ("Song 1"), hasFolder ? "Rename" : "Save",
                             [this] (const String& name) { return nameProject (true, name); }, [this] { closeSheet(); }));
}
}
