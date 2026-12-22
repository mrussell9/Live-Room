#include "StudioView.h"
#include "DrumChart.h"
#include "StudioSheets.h"
#include "StudioEmpty.h"
#include "TrackInput.h"

namespace studio
{
namespace
{
namespace frame   // Design/05-studio.md section 1
{
    constexpr int toolbar = TransportBar::topRow + TransportBar::toolRow;   // Revision S1: the window's top bar (the transport) and the toolbar row
    constexpr int onePanelBelow = look::stage4::onePanelBelow; // narrower than this, the inspector and the browser take turns
    constexpr int panelWidth = look::stage4::sidePanelWidth, panelMin = look::stage4::sidePanelMin, panelMax = look::stage4::sidePanelMax;
    constexpr int panelTitle = ui::controlHeight;              // 22: "Inspector", "Browser"
}

constexpr int capHeight = 13;        // the playhead's cap, at the foot of the ruler
constexpr int playheadWidth = 11;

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
/** A panel open over the view (Design/06-studio-lower.md section 6): the card drops from just under the Studio toolbar,
    centred across the view; the window is not dimmed and there is no shadow. A click beside the card closes it. */
class StudioView::Sheet final : public Component
{
public:
    Sheet (StudioView& v, std::unique_ptr<Component> c)  : view (v), card (std::move (c))
    {
        setOpaque (false);
        addAndMakeVisible (*card);
    }

    void resized() override
    {
        card->setTopLeftPosition ((getWidth() - card->getWidth()) / 2, TransportBar::toolRow);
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
/** The right edge of the column of track headers: dragged, the column is made wider or narrower (200 to 400 px);
    double-clicked, back to 268. */
class HeaderEdge final : public Component
{
public:
    explicit HeaderEdge (StudioView& v)  : view (v)
    {
        setMouseCursor (MouseCursor::LeftRightResizeCursor);
        getProperties().set (ui::helpNameId, "Track headers");
        getProperties().set (ui::helpTextId, "Drag the edge to make them wider or narrower. Double-click the usual width");
    }

    void mouseDown (const MouseEvent&) override         { widthAtDown = view.headerWidth; }
    void mouseDrag (const MouseEvent& e) override
    {
        view.headerWidth = jlimit (look::stage4::headerMin, look::stage4::headerMax, widthAtDown + e.getDistanceFromDragStartX());
        view.resized();
        view.repaint();
    }
    void mouseUp (const MouseEvent&) override           { view.saveViewSettings(); }
    void mouseDoubleClick (const MouseEvent&) override
    {
        view.headerWidth = look::stage4::headerWidth;
        view.resized();
        view.repaint();
        view.saveViewSettings();
    }

private:
    StudioView& view;
    int widthAtDown = 0;
};

//==============================================================================
/** The inner edge of a side panel: dragged, the panel is made wider or narrower (200 to 360 px). */
class PanelEdge final : public Component
{
public:
    PanelEdge (StudioView& v, bool right)  : view (v), atRight (right)
    {
        setMouseCursor (MouseCursor::LeftRightResizeCursor);
        getProperties().set (ui::helpNameId, atRight ? "Browser" : "Inspector");
        getProperties().set (ui::helpTextId, "Drag the edge to make it wider or narrower");
    }

    void mouseDown (const MouseEvent&) override
    {
        widthAtDown = atRight ? view.browserWidth : view.inspectorWidth;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        const auto width = jlimit (frame::panelMin, frame::panelMax, widthAtDown + (atRight ? -1 : 1) * e.getDistanceFromDragStartX());
        (atRight ? view.browserWidth : view.inspectorWidth) = width;
        view.resized();
        view.repaint();
    }

    void mouseUp (const MouseEvent&) override   { view.saveViewSettings(); }

private:
    StudioView& view;
    const bool atRight;
    int widthAtDown = 0;
};

//==============================================================================
StudioView::StudioView (Engine& e)  : engine (e), arrange (e)
{
    pt::markTree (*this);   // its buttons, menus, fields and sliders in the Stage's look (owner, 2026-12-17)
    setWantsKeyboardFocus (true);
    setOpaque (true);

    addAndMakeVisible (songs);
    songs.say = [this] (const String& text) { arrange.say (text); };
    songs.wantFocus = [this] { grabKeyboardFocus(); };
    addAndMakeVisible (bar);
    addAndMakeVisible (headers);
    addAndMakeVisible (timeline);
    timeline.addAndMakeVisible (ruler);
    timeline.addAndMakeVisible (lanes);
    playhead = std::make_unique<Playhead>();
    timeline.addAndMakeVisible (*playhead);
    timeline.setInterceptsMouseClicks (false, true);


    look::colourEngine() = &engine;   // (whose settings say how tracks are coloured)

    // the toolbar (step V2): its panel buttons, its overflow menu, the left-out sign's way to the Stage
    // (no bar.onSettings: the track colours live in Settings > Appearance only, Design/06-studio-lower.md section 7)
    bar.onLayoutChanged = [this] { resized(); };
    bar.onOpenOnStage = [this] (int id) { if (onOpenOnStage != nullptr) onOpenOnStage (id); };
    bar.panelOpen = [this] (int which)
    {
        return which == TransportBar::inspectorPanel ? inspectorShown() : which == TransportBar::browserPanel ? browserShown() : zone.isOpen();
    };
    bar.onPanel = [this] (int which)
    {
        if (which == TransportBar::inspectorPanel)      showInspector (! inspectorShown());
        else if (which == TransportBar::browserPanel)   showBrowser (! browserShown());
        else                                            showZone (zone.isOpen() ? LowerZone::Tab::none : zone.lastShown());
    };

    // the lower zone and what is in it
    addAndMakeVisible (zone);
    zone.onShow = [this] (LowerZone::Tab t, bool maximise) { showZone (t, maximise); };
    zone.onLayout = [this] { resized(); showPanelTrack(); repaint(); };
    zone.onChanged = [this] { saveViewSettings(); };
    mixer.onClose = [this] { showMixer (false); };
    mixer.onRecordTake = [this] { bar.toggleRecord(); };
    mixer.onNewTrack = [this] { showAddMenu(); };
    effects.onHeight = [this, bigger = false] () mutable
    {
        // Bigger and Smaller are the panel's own: they win over a height the zone's divider was dragged to
        if (const auto now = effects.isBigger(); std::exchange (bigger, now) != now)
            zone.resetHeight (LowerZone::Tab::effects);

        if (effects.isVisible()) { resized(); showPanelTrack(); }
    };
    effects.onOpenOnStage = [this] (int id) { if (onOpenOnStage != nullptr) onOpenOnStage (id); };
    arrange.onTrackClicked = [this] (int id) { trackClicked (id); };

    // the inspector's links (it draws each only when it is given)
    inspector.onShowMixer = [this] { showMixer (true); };
    inspector.onOpenOnStage = [this] (int id) { if (onOpenOnStage != nullptr) onOpenOnStage (id); };

    if (effects.available())
        inspector.onShowEffects = [this] (int id) { trackClicked (id); showEffects (true); };

    // the same links from a track's own menu
    headers.onShowMixer = inspector.onShowMixer;
    headers.onOpenOnStage = inspector.onOpenOnStage;
    headers.onShowEffects = inspector.onShowEffects;

    if (effects.available())
        headers.onShowInput = inspector.onShowInput = [this] (int id) { lastTrack = id; effects.showInput (id); showEffects (true); trackClicked (id); };

    headerEdge = std::make_unique<HeaderEdge> (*this);
    addAndMakeVisible (*headerEdge);

    if (effects.available())
        arrange.showEffectInPanel = [this] (int track, int effect) { openEffectInPanel (track, effect); };

    // the side panels
    addChildComponent (inspector);
    addChildComponent (browser);
    browser.onDragStarting = [this] { effects.setDragging (true); };   // hide first: a plugin's view lies over any picture
    inspectorEdge = std::make_unique<PanelEdge> (*this, false);
    browserEdge = std::make_unique<PanelEdge> (*this, true);
    addChildComponent (*inspectorEdge);
    addChildComponent (*browserEdge);

    for (auto* b : { &inspectorKey, &browserKey })
    {
        addChildComponent (b);
        b->label = b == &inspectorKey ? "I" : "B";
        b->outlined = true;
    }

    inspectorKey.onClick = [this] { showInspector (false); };
    browserKey.onClick = [this] { showBrowser (false); };

    for (auto* b : { &addButton, &shorterButton, &tallerButton, &heightsButton, &previousMarker, &addMarker, &nextMarker })
        addAndMakeVisible (b);

    shorterButton.iconSize = tallerButton.iconSize = heightsButton.iconSize = 12.0f;
    heightsButton.onClick = [this] { showHeightsMenu(); };
    shorterButton.onClick = [this] { arrange.setHeightScale (arrange.heightScale / 1.25); };
    tallerButton.onClick = [this] { arrange.setHeightScale (arrange.heightScale * 1.25); };

    addButton.label = "Track";
    addButton.outlined = true;
    addButton.chevron = true;
    addButton.iconSize = 12.0f;
    addButton.onClick = [this] { showAddMenu(); };

    for (auto* b : { &previousMarker, &addMarker, &nextMarker })
        b->iconSize = 12.0f;

    previousMarker.onClick = [this] { arrange.jumpToMarker (-1); };
    nextMarker.onClick = [this] { arrange.jumpToMarker (1); };
    addMarker.onClick = [this]
    {
        if (arrange.locked() || arrange.askName == nullptr)
            return;

        const auto at = arrange.daw.position();
        arrange.askName ("New marker", "Marker " + String (arrange.markers().size() + 1), [this, at] (const String& name) { arrange.addMarker (at, name); });
    };

    for (auto* s : { &acrossBar, &downBar })
    {
        addAndMakeVisible (s);
        s->setAutoHide (false);
        s->setColour (ScrollBar::thumbColourId, pt::line.brighter (0.12f));
        s->addListener (this);
    }

    pianoRoll.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, lanes); };
    pianoRoll.onMagnify = [this] (const MouseEvent& ev, float scale) { magnify (ev, scale, lanes); };
    pianoRoll.onClose = [this]   // (Escape with no note selected: a maximised zone is put back first, Design/06)
    {
        if (zone.maximised())   showZone (zone.showing(), true);
        else                    showZone (LowerZone::Tab::none);
    };
    pianoRoll.onActive = [this] { grabKeyboardFocus(); pianoActive = true; zone.setActive (true); };
    arrange.openMidiClip = [this] (int id) { openPianoRoll (id); };

    emptyState = std::make_unique<StudioEmpty> (arrange);
    emptyState->onAddEmptyTrack = [this] { showAddMenu(); };
    emptyState->onNewAudioTrack = [this] { addAudioTrack (Studio::firstFree, -1, true); };
    emptyState->onImport = [this] { chooseImportFile(); };
    addChildComponent (*emptyState);

    bar.onExport = [this] { showExport(); };
    arrange.separate = [this] { separateChosen(); };
    arrange.whyNoSeparate = [this] { return whyNoSeparate(); };
    bar.onExperimental = [this] (Component& under)
    {
        experimentalMenu().showMenuAsync (PopupMenu::Options().withTargetComponent (&under));
    };

    ruler.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, ruler); };
    lanes.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, lanes); };
    headers.onWheel = [this] (const MouseEvent& ev, const MouseWheelDetails& w) { wheel (ev, w, headers); };
    ruler.onMagnify = [this] (const MouseEvent& ev, float scale) { magnify (ev, scale, ruler); };
    lanes.onMagnify = [this] (const MouseEvent& ev, float scale) { magnify (ev, scale, lanes); };

    arrange.onChange = [this] (int what) { arrangeChanged (what); };
    arrange.wantFocus = [this] { grabKeyboardFocus(); pianoActive = false; zone.setActive (false); };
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
    shownOpened = arrange.project.timesOpened();

    vblank = std::make_unique<VBlankAttachment> (this, [this] { frame(); });
    startTimerHz (30);
    headers.rebuild();
    emptyState->setVisible (songEmpty());
    loadViewSettings();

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

    if (look::colourEngine() == &engine)
        look::colourEngine() = nullptr;
}

//==============================================================================
void StudioView::resized()
{
    auto area = getLocalBounds();

    // THE TOP BAR AND THE TOOLBAR ROW (Revision S1): the transport in the window's top bar, the song tabs and the icons
    // under it. Short of room things give way, in this order: the song tabs become one song menu, "bpm" goes, the zoom
    // buttons go into the overflow menu (their keys and a pinch still zoom), Record take says only its target ("Band")
    // and the sign its number, and last the time counter hides (a click on the bars counter swaps).
    auto toolbar = area.removeFromTop (frame::toolbar);
    songsWidths = { songs.fullWidth(), songs.compactWidth() };
    TransportBar::GiveWay giveWay;
    auto compact = false;

    // the top bar: the time counter first (under about 1400 wide, as the mock-up), then "bpm", then Record take's target
    // and the sign's words; the toolbar row: the song tabs become one menu, then zoom goes into the overflow
    for (int level = 0; level <= 3; ++level)
    {
        giveWay.time = level < 1;
        giveWay.tempoUnit = level < 2;
        giveWay.longRecord = level < 3;

        if (bar.widthFor (giveWay, songsWidths.first, true) <= toolbar.getWidth())
            break;
    }

    for (int level = 0; level <= 2; ++level)
    {
        compact = level >= 1;
        giveWay.zoom = level < 2;

        if (bar.widthFor (giveWay, compact ? songsWidths.second : songsWidths.first, false) <= toolbar.getWidth())
            break;
    }

    songs.setCompact (compact);
    const auto songsRow = toolbar.withTrimmedTop (TransportBar::topRow).withTrimmedBottom (1);
    songs.setBounds (songsRow.withWidth (jmin (toolbar.getWidth() / 2, compact ? songsWidths.second : songsWidths.first)));
    songs.toFront (false);
    bar.songsRight = songs.getRight();
    bar.setGiveWay (giveWay);
    bar.setBounds (toolbar);
    bar.resized();

    // THE SIDE PANELS, each with its title bar; in a narrow window only the one opened last
    const auto showInspectorNow = inspectorShown(), showBrowserNow = browserShown();
    inspectorArea = showInspectorNow ? area.removeFromLeft (jmin (inspectorWidth, area.getWidth() / 3)) : Rectangle<int>();
    browserArea = showBrowserNow ? area.removeFromRight (jmin (browserWidth, area.getWidth() / 3)) : Rectangle<int>();

    const auto layPanel = [] (Rectangle<int> panelArea, Component& panel, IconButton& key, PanelEdge& edge, Rectangle<int>& title, bool atRight)
    {
        panel.setVisible (! panelArea.isEmpty());
        key.setVisible (! panelArea.isEmpty());
        edge.setVisible (! panelArea.isEmpty());

        if (panelArea.isEmpty())
        {
            title = {};
            return;
        }

        title = panelArea.removeFromTop (frame::panelTitle);
        key.setBounds (title.withTrimmedRight (6).removeFromRight (18).withSizeKeepingCentre (18, ui::smallHeight));
        panel.setBounds (panelArea.withTrimmedRight (atRight ? 0 : 1).withTrimmedLeft (atRight ? 1 : 0));
        // (wholly inside the panel: the middle column can hold a plugin's own view, which would lie over the edge)
        edge.setBounds (atRight ? title.getX() : title.getRight() - 5, title.getY(), 5, panelArea.getBottom() - title.getY());
    };

    layPanel (inspectorArea, inspector, inspectorKey, *inspectorEdge, inspectorTitle, false);
    layPanel (browserArea, browser, browserKey, *browserEdge, browserTitle, true);

    // THE MIDDLE COLUMN: the lower zone at the foot, the corner block and the ruler on top, headers and lanes between
    const auto* window = getTopLevelComponent();
    const auto windowHeight = window != nullptr ? window->getHeight() : getHeight();
    pianoRoll.setLeftWidth (headerWidth);   // (its notes stand under their clip)
    zone.setBounds (area.removeFromBottom (zone.heightIn (windowHeight, area.getHeight(), effectsMostIn (area.getHeight()))));

    // the zone maximised leaves too little for the ruler and a scroll bar: the timeline gives way whole (nothing of the
    // corner block is drawn over the zone's tab bar), and comes back when the zone is put back
    const auto middleShown = area.getHeight() >= look::stage4::rulerBlock + look::scrollBarSize;

    if (! middleShown)
        area = area.withHeight (0);

    emptyState->setBounds (area);

    auto left = area.removeFromLeft (headerWidth);
    cornerArea = left.removeFromTop (look::stage4::rulerBlock);
    {
        // + Track and the count; track height and the markers at the right (two rows once the ruler is tall enough)
        auto corner = cornerArea.reduced (8, 0);
        const auto twoRows = corner.getHeight() >= 44;
        auto top = twoRows ? corner.removeFromTop (corner.getHeight() / 2) : corner;
        auto markers = twoRows ? corner : Rectangle<int>();
        addButton.setBounds (top.removeFromLeft (78).withSizeKeepingCentre (78, ui::controlHeight));
        heightsButton.setBounds (top.removeFromRight (20).withSizeKeepingCentre (20, ui::smallHeight));
        tallerButton.setBounds (top.removeFromRight (20).withSizeKeepingCentre (20, ui::smallHeight));
        shorterButton.setBounds (top.removeFromRight (20).withSizeKeepingCentre (20, ui::smallHeight));

        if (! twoRows)
        {
            top.removeFromRight (8);
            markers = top;
        }

        nextMarker.setBounds (markers.removeFromRight (18).withSizeKeepingCentre (18, ui::smallHeight));
        addMarker.setBounds (markers.removeFromRight (18).withSizeKeepingCentre (18, ui::smallHeight));
        previousMarker.setBounds (markers.removeFromRight (18).withSizeKeepingCentre (18, ui::smallHeight));
        markersCaption = twoRows ? markers : Rectangle<int>();

        if (! twoRows)
            top.setRight (previousMarker.getX() - 4);

        countArea = top.withTrimmedLeft (8);

        if (! middleShown)
        {
            for (auto* c : std::initializer_list<Component*> { &addButton, &heightsButton, &tallerButton, &shorterButton, &nextMarker, &addMarker, &previousMarker })
                c->setBounds ({});

            countArea = markersCaption = {};
        }
    }

    headers.setBounds (left.withTrimmedBottom (look::scrollBarSize));
    downBar.setBounds (area.removeFromRight (look::scrollBarSize).withTrimmedTop (look::stage4::rulerBlock).withTrimmedBottom (look::scrollBarSize));
    acrossBar.setBounds (area.removeFromBottom (look::scrollBarSize));
    timeline.setBounds (area);
    ruler.setBounds (0, 0, area.getWidth(), jmin (look::stage4::rulerBlock, area.getHeight()));
    lanes.setBounds (0, look::stage4::rulerBlock, area.getWidth(), jmax (0, area.getHeight() - look::stage4::rulerBlock));
    arrange.viewWidth = lanes.getWidth();
    arrange.viewHeight = lanes.getHeight() - headers.masterHeight();   // (the Song master is pinned under the rows)
    headerEdge->setBounds (headers.getRight() - 2, headers.getY(), 5, headers.getHeight());
    headerEdge->toFront (false);

    if (sheet != nullptr)
        sheet->setBounds (getLocalBounds().withTrimmedTop (TransportBar::topRow));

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

int StudioView::effectsMostIn (int column) const
{
    // the smallest timeline the design gives keeps its room above it, Bigger included: the ruler, one track (the one
    // the panel shows, at its height up to 160 px; never less than a medium track), the pinned Song master and the
    // scroll bar. Without the Song master's row counted the tracks were left 0 px high
    auto track = look::stage4::trackMedium;

    for (auto& row : const_cast<Arrange&> (arrange).rows())
        if (row.id == effects.trackShown())
            track = jmax (track, jmin (row.height, 160));

    const auto keep = look::stage4::rulerBlock + track + headers.masterHeight() + look::scrollBarSize;
    return jmax (0, column - keep);
}

bool StudioView::songEmpty()
{
    // no tracks but the Song master (every song has one): the empty song shows (05 section 14)
    for (const auto& row : arrange.rows())
        if (! arrange.project.isMaster (row.node))
            return false;

    return true;
}

int StudioView::trackCount() const
{
    // the rows a person sees: tracks and folders; not the Song master, not a folded copy, not what a closed folder holds
    return (int) const_cast<Arrange&> (arrange).rows().size();
}

int StudioView::foldedCopies() const
{
    auto count = 0;

    for (const auto& row : const_cast<Arrange&> (arrange).rows())
        if (row.copyId != 0 && ! row.copyShown)
            ++count;

    return count;
}

String StudioView::countWords() const
{
    const auto count = trackCount();
    return String (count) + (count == 1 ? " track" : " tracks");
}

void StudioView::mouseMove (const MouseEvent& e)
{
    // the corner's count: what it counts, in the hover help
    String name, text;

    if (countArea.contains (e.getPosition()))
    {
        const auto copies = foldedCopies();
        name = countWords() + (copies > 0 ? String::fromUTF8 (" \xc2\xb7 ") + String (copies) + (copies == 1 ? " copy folded" : " copies folded") : String());
        text = "The tracks and folders in view. A folded dry or MIDI copy lies under its track and is not counted; a closed folder counts once";
    }

    if (getProperties()[ui::helpNameId].toString() != name)
    {
        getProperties().set (ui::helpNameId, name);
        getProperties().set (ui::helpTextId, text);
    }
}

void StudioView::mouseExit (const MouseEvent&)
{
    getProperties().remove (ui::helpNameId);
    getProperties().remove (ui::helpTextId);
}

void StudioView::paint (Graphics& g)
{
    g.fillAll (pt::bg3);

    // the corner above the track headers: the count, and the markers' caption when there is room for it
    g.setColour (pt::text3);
    g.setFont (ui::small());
    g.drawText (countWords(), countArea, Justification::centredLeft, true);

    if (! markersCaption.isEmpty())   // (the Stage's labels: upper case, spaced)
        pt::drawLabel (g, "Markers", markersCaption, pt::text3, Justification::centredLeft, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));

    g.setColour (Colours::black.withAlpha (0.55f));

    if (! cornerArea.isEmpty())
        g.fillRect (cornerArea.getX(), cornerArea.getBottom() - 1, cornerArea.getWidth(), 1);

    // the side panels' ground and title bars
    const auto drawPanel = [&g] (Rectangle<int> panelArea, Rectangle<int> title, const String& name, bool atRight)
    {
        if (panelArea.isEmpty())
            return;

        g.setColour (pt::bg3);
        g.fillRect (panelArea);
        g.setColour (pt::bg3);
        g.fillRect (title);
        g.setColour (pt::bg0);
        g.fillRect (title.getX(), title.getBottom() - 1, title.getWidth(), 1);
        g.fillRect (atRight ? panelArea.getX() : panelArea.getRight() - 1, panelArea.getY(), 1, panelArea.getHeight());
        pt::drawLabel (g, name, title.withTrimmedLeft (12), pt::text3, Justification::centredLeft, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
    };

    drawPanel (inspectorArea, inspectorTitle, "Inspector", false);
    drawPanel (browserArea, browserTitle, "Browser", true);
}

void StudioView::paintOverChildren (Graphics& g)
{
    if (fileOver)   // a song file dragged over the Studio: the selection outline round it (U2)
    {
        g.setColour (pt::text1.withAlpha (0.7f));
        g.drawRect (getLocalBounds().withTrimmedTop (bar.getBottom()), 2);
    }

    if (emptyState->isVisible())
        return;

    // a hairline between the headers and the lanes
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRect (cornerArea.getRight() - 1, cornerArea.getY(), 1, zone.getY() - cornerArea.getY());
}

//==============================================================================
void StudioView::visibilityChanged()
{
    effects.setOnScreen (isVisible());

    if (isShowing())
    {
        emptyState->setVisible (songEmpty());
        emptyState->refresh();
        headers.rebuild();
        bar.refresh();
        grabKeyboardFocus();
    }
}

void StudioView::changeListenerCallback (ChangeBroadcaster*)
{
    // the transport, the project or the band changed
    if (const auto folder = arrange.project.folder().getFullPathName(); folder != shownFolder || shownOpened != arrange.project.timesOpened())
    {
        shownFolder = folder;

        if (std::exchange (shownOpened, arrange.project.timesOpened()) != arrange.project.timesOpened())
        {
            projectSwitched();
        }
        else   // the same song, given a folder (its first take) or a name: what is chosen and open stays, only its files are elsewhere
        {
            arrange.peaks.clear();
            arrange.invalidate();   // (the clips laid out hold the old pictures: they ask again)
            arrangeChanged (Arrange::content | Arrange::status);
        }
    }

    bar.refresh();
    songs.refresh();

    if (songsWidths != std::pair<int, int> (songs.fullWidth(), songs.compactWidth()))
        resized();   // (a song added, put away, renamed or switched to: the tabs need another width)

    if (isShowing())
    {
        emptyState->refresh();
        headers.refresh();
        repaint (cornerArea);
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

    if (pianoRoll.shownClip() != 0)
        openPianoRoll (0);   // (the Editor tab stays, with no clip in it)

    showEffects (false);
    effects.songChanged();
    lastTrack = arrange.panelTrack = 0;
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
    if (mixer.isVisible() && (what & (Arrange::tracks | Arrange::content | Arrange::status)) != 0)
        mixer.refresh();

    if ((what & Arrange::selection) != 0 && ! arrange.selected.empty())   // a clip clicked: its track
    {
        auto row = -1;

        if (arrange.find (*arrange.selected.begin(), &row) != nullptr && isPositiveAndBelow (row, (int) arrange.rows().size()) && arrange.rows()[(size_t) row].id != lastTrack)
            trackClicked (arrange.rows()[(size_t) row].id);
    }

    if (effects.isVisible() && (what & (Arrange::tracks | Arrange::content | Arrange::status)) != 0)
    {
        effects.refresh();
        arrange.panelTrack = effects.trackShown();
    }

    if ((what & (Arrange::tracks | Arrange::content | Arrange::selection)) != 0)
    {
        if (inspector.isVisible())   inspector.refresh();
        if (browser.isVisible())     browser.refresh();
    }

    if ((what & (Arrange::tracks | Arrange::content)) != 0)
        zone.refresh();

    if ((what & Arrange::tracks) != 0)
    {
        repaint (cornerArea);   // (the count)
        headers.rebuild();
        const auto empty = songEmpty();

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
    {
        statusSaidAt = Time::getMillisecondCounter();
        redoneAtSay = arrange.project.undo.getRedoDescriptions().size();

        if (const auto now = arrange.audition(); now != auditionShown)   // a take heard alone, or not: the take lanes' play buttons
        {
            auditionShown = now;
            headers.repaint();
        }
    }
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

    if (mixer.isVisible())
        mixer.tick();

    effects.tick();
    zone.tick();

    if (inspector.isVisible())   inspector.tick();
    if (browser.isVisible())     browser.tick();

    // a separation's words on its clip: drawn again when what they say changes (U4)
    if (ticks % 6 == 0)
    {
        const auto job = arrange.daw.separatingNow();
        const auto said = SeparatingWords::of (job).text + String (job.importId);

        if (std::exchange (jobShown, said) != said)
            lanes.repaint();
    }

    const auto rolling = arrange.daw.isPlaying() || arrange.daw.isRecording();

    if (const auto recording = arrange.daw.isRecording(); recording != recordingSeen)
    {
        recordingSeen = recording;

        if (recording)
        {
            // a take of armed tracks: which, and the newest clip before it (the band's take has its own note)
            takeTracks.clear();
            clipBeforeTake = 0;
            afterTakeTicks = 0;

            for (const auto& row : arrange.rows())
            {
                for (const auto* list : { &row.clips, &row.beneath })
                    for (const auto& clip : *list)
                        clipBeforeTake = jmax (clipBeforeTake, clip.id);

                if (row.armed && ! arrange.daw.isRecordingBand())
                    takeTracks.push_back (row.id);
            }
        }
        else
        {
            arrange.statusText.clear();   // recording stopped: "Not while recording" and the like are over
            afterTakeTicks = takeTracks.empty() ? 0 : 40;   // (the new clip is in the rows within a tick or two)
        }
    }

    if (afterTakeTicks > 0)
        sayAfterTake();

    // an undo by any way (the Edit menu, a phone) that said nothing: what was said before it ("Chorus at 5.1") is
    // about what was undone
    if (const auto redos = arrange.project.undo.getRedoDescriptions().size(); redos > redoneAtSay && arrange.statusText.isNotEmpty())
        arrange.statusText.clear();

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
        rightText << (arrange.project.folder() == File() ? notSavedYetWords()
                      : arrange.project.isDirty() ? "Saves by itself" : "All changes saved");

        if (leftText != statusLeft || rightText != statusRight)
        {
            songs.repaint();   // (the saved light on the open song's tab)
            statusLeft = leftText;
            statusRight = rightText;

            if (onStatus != nullptr)
                onStatus (statusLeft, statusRight);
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
    pianoRoll.open (clipId);

    if (clipId != 0 && zone.showing() != LowerZone::Tab::editor)
        showZone (LowerZone::Tab::editor);

    pianoActive = clipId != 0;
    zone.refresh();   // (no clip: the tab says how to open one)
    resized();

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
    const Rectangle<int> bounds ((int) whole - 5, look::stage4::rulerBlock - capHeight, playheadWidth, capHeight + lanes.getHeight());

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
    // a clip or track being renamed, the tempo being typed, a name panel: anywhere text is being typed in the Studio.
    // A field that is always on screen (the browser's search, the Editor's note fields: "alwaysShown") counts only
    // while it has the keyboard.
    std::function<bool (const Component&)> search = [&search] (const Component& c)
    {
        for (auto* child : c.getChildren())
            if (child->isVisible())
            {
                if (auto* field = dynamic_cast<TextEditor*> (child))
                {
                    if (! (bool) field->getProperties()["alwaysShown"] || field->hasKeyboardFocus (true))
                        return true;
                }
                else if (search (*child))
                {
                    return true;
                }
            }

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
    if (cmd && ! shift && letter ('x'))                              { arrange.cutSelected(); return true; }
    if (cmd && ! shift && letter ('c'))                              { arrange.copySelected(); return true; }
    if (cmd && ! shift && letter ('v'))                              { arrange.pasteAt (arrange.daw.position()); return true; }
    if (cmd && letter ('e'))                                         { showExport(); return true; }

    // the lower zone: X, E, D show or close its tabs, with Shift they maximise and restore (06 section 1)
    if (! cmd && ! mods.isAltDown() && ! mods.isCtrlDown() && (letter ('x') || letter ('e') || (letter ('d') && effects.available())))
    {
        showZone (letter ('x') ? LowerZone::Tab::mixer : letter ('e') ? LowerZone::Tab::editor : LowerZone::Tab::effects, shift);
        return true;
    }

    // the side panels: I the inspector, B the browser
    if (! cmd && ! shift && ! mods.isAltDown() && ! mods.isCtrlDown() && (letter ('i') || letter ('b')))
    {
        if (letter ('i'))   showInspector (! inspectorShown());
        else                showBrowser (! browserShown());

        return true;
    }
    if (cmd && (code == '=' || code == '+'))                         { bar.zoomIn(); return true; }
    if (cmd && code == '-')                                          { bar.zoomOut(); return true; }
    if (key == KeyPress::deleteKey || key == KeyPress::backspaceKey) { arrange.deleteSelected(); return true; }

    if (key == KeyPress::escapeKey)
    {
        if (lanes.cancelDrag())
            return true;

        // one step at a time: the split tool, the selection, a maximised zone, then the zone itself
        if (arrange.splitTool)
        {
            arrange.splitTool = false;
            arrangeChanged (Arrange::view);
        }
        else if (! arrange.selected.empty())
        {
            arrange.select ({});
        }
        else if (zone.maximised())
        {
            showZone (zone.showing(), true);
        }
        else if (zone.isOpen())
        {
            showZone (LowerZone::Tab::none);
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
    if (letter ('z'))   { if (shift) arrange.zoomToFit(); else arrange.zoomToSelection(); return true; }

    if (letter ('n') || letter ('f'))   // (Mute clip is 0 and the Split tool 4, in MainComponent::studioKey)
    {
        auto& what = letter ('n') ? arrange.snapOn : arrange.follow;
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
    if (arrange.locked())
        return;

    // Design/05-studio.md T2: Record a player; New track: Audio track (on the first input no live player uses, armed),
    // Audio track on (every input, with who plays it), MIDI track, Folder; Mixing
    enum { audioTrack = 5000, midiTrack, newFolder, newBus, newMaster, inputChoice = 6000 };
    PopupMenu menu;
    menu.addSectionHeader ("Record a player");

    for (auto* m : engine.members)
        menu.addItem (m->id + 1, memberLabel (engine, *m), ! arrange.daw.isRecording(), isArmed (arrange.project, *m));

    if (engine.members.isEmpty())
        menu.addItem (-1, "Nobody in the band yet: add them on the Stage", false);

    menu.addSeparator();
    menu.addSectionHeader ("New track");
    const auto free = arrange.daw.firstFreeInput();
    PopupMenu::Item audio ("Audio track" + String::fromUTF8 (" \xc2\xb7 ") + (free >= 0 ? trackinput::inputWords (engine, free, -1) + ", armed" : String ("no free input")));
    audio.itemID = audioTrack;
    audio.shortcutKeyDescription = String::fromUTF8 ("\xe2\x87\xa7\xe2\x8c\x98T");
    menu.addItem (audio);
    auto choices = std::make_shared<std::vector<std::pair<int, int>>>();
    menu.addSubMenu ("Audio track on", trackinput::inputMenu (arrange, 0, inputChoice, *choices));
    PopupMenu::Item midi ("MIDI track");
    midi.itemID = midiTrack;
    midi.shortcutKeyDescription = String::fromUTF8 ("\xe2\x8c\xa5\xe2\x8c\x98T");
    menu.addItem (midi);
    menu.addItem (newFolder, "Folder");
    menu.addSeparator();
    menu.addSectionHeader ("Mixing");
    menu.addItem (newBus, "Bus (tracks play into it, or send to it)");
    // every song has its Song master (docs/stage4-plan.md 1.5): the row stays, greyed, so it is known where it went
    const auto hasMaster = arrange.project.masterTrack().isValid();
    menu.addItem (newMaster, hasMaster ? String ("Song master (in this song)") : String ("Song master (everything passes through it)"), ! hasMaster, false);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (emptyState->isVisible() ? (Component*) emptyState.get() : &addButton), [this, choices] (int result)
    {
        if (result == newFolder)        addTrack ("folder");
        else if (result == newBus)      addTrack ("bus");
        else if (result == newMaster)   addTrack ("master");
        else if (result == audioTrack)  addTrack ("audio");
        else if (result == midiTrack)   addTrack ("midi");
        else if (isPositiveAndBelow (result - inputChoice, (int) choices->size()))
            addAudioTrack ((*choices)[(size_t) (result - inputChoice)].first, (*choices)[(size_t) (result - inputChoice)].second, false);
        else if (auto* m = engine.find (result - 1); m != nullptr && result > 0)
        {
            arrange.daw.armMember (m->id, ! isArmed (arrange.project, *m));   // (makes their tracks, the first time)
        }
    });
}

void StudioView::addAudioTrack (int left, int right, bool openInput)
{
    if (arrange.locked())
        return;

    // an audio track of no one: on the input given, or the first no live player uses (armed when it can record), one
    // undo step (Studio::addAudioTrack)
    const auto id = arrange.daw.addAudioTrack ({}, left, right);

    if (id == 0)
    {
        arrange.say (arrange.daw.message().isNotEmpty() ? arrange.daw.message() : String ("No track was added: not while recording or exporting."));
        return;
    }

    // (the rows are laid out again on the change message: the new header is chosen once it is there)
    MessageManager::callAsync ([safe = SafePointer<StudioView> (this), id, openInput]
    {
        if (safe == nullptr || ! safe->arrange.project.trackWithId (id).isValid())
            return;

        auto& v = *safe;
        const auto track = v.arrange.project.trackWithId (id);
        const auto name = textIn (track, ids::name);

        if (openInput)   // only from the empty song's New track (T1): the first thing seen is its input, its meter and its sockets
        {
            v.lastTrack = id;
            v.effects.showInput (id);
            v.showEffects (true);
        }

        v.trackClicked (id);

        if (flagIn (track, ids::armed))   // (and the first time in a session, the howl caution: sayArmed)
            trackinput::sayArmed (v.arrange, id, name + " records " + trackinput::inputWords (v.engine, v.arrange.project.inputOf (track), v.arrange.project.inputRightOf (track))
                                                 + ": its record button is lit. Meter still? Click the socket whose meter moves.");
        else if (v.arrange.project.inputOf (track) < 0)
            v.arrange.say (name + " has no input: it plays the files put on it. Choose an input in its chain (D) to record on it.");
        else
            v.arrange.say (name + ": " + v.arrange.daw.trackInputProblem (id) + ".");
    });
}

void StudioView::sayAfterTake()
{
    // Design/05-studio.md T7: "Take 1 recorded on Audio 1. Space plays it back. R records another." (Stop put the
    // playhead back where the take began, so Space plays it.)
    --afterTakeTicks;
    const TrackRow* first = nullptr;
    const ClipBox* made = nullptr;
    StringArray names;

    for (const auto& row : arrange.rows())
        if (std::find (takeTracks.begin(), takeTracks.end(), row.id) != takeTracks.end())
        {
            names.add (textIn (arrange.project.trackWithId (row.id), ids::name));

            if (first == nullptr)
                first = &row;
        }

    if (first != nullptr)
        for (const auto& clip : first->clips)
            if (clip.id > clipBeforeTake && (made == nullptr || clip.id > made->id))
                made = &clip;

    if (made == nullptr)
    {
        if (afterTakeTicks == 0)
            takeTracks.clear();   // (stopped in the count-in, or nothing was kept: nothing to say)

        return;
    }

    afterTakeTicks = 0;
    takeTracks.clear();
    const auto number = jmax (1, made->pass);
    const auto who = names.size() == 1 ? names[0] : names.size() == 2 ? names[0] + " and " + names[1] : String (names.size()) + " tracks";
    arrange.say ("Take " + String (number) + " recorded on " + who + ". Space plays it back. R records another.");
}

void StudioView::addTrack (const String& kind)
{
    if (arrange.locked())
        return;

    if (kind == "folder")
    {
        arrange.addFolder();
    }
    else if (kind == "bus" || kind == "master")
    {
        const auto isMaster = kind == "master";

        if (isMaster && arrange.project.masterTrack().isValid())
            return;

        arrange.project.beginEdit (isMaster ? "Add master track" : "Add bus");
        arrange.project.addBus (isMaster ? "Master" : "Bus " + String (arrange.project.buses().size() + 1), isMaster);
    }
    else if (kind == "audio")
    {
        addAudioTrack (Studio::firstFree, -1, false);
    }
    else if (kind == "midi")
    {
        arrange.project.beginEdit ("Add track");
        arrange.project.addTrack ("MIDI", "midi", {}, "");
    }
}

void StudioView::showSheet (std::unique_ptr<Component> card)
{
    sheet = std::make_unique<Sheet> (*this, std::move (card));
    effects.setCovered (true);   // (a plugin's own view would lie over it)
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
            safe->effects.setCovered (false);
            safe->grabKeyboardFocus();
        }
    });
}

void StudioView::dragOperationEnded (const DragAndDropTarget::SourceDetails&)
{
    effects.setDragging (false);
}

void StudioView::showMixer (bool show)
{
    if (show != (zone.showing() == LowerZone::Tab::mixer))
        showZone (show ? LowerZone::Tab::mixer : LowerZone::Tab::none);
}

void StudioView::showEffects (bool show)
{
    if (show && ! effects.available())
        return;

    if (show != (zone.showing() == LowerZone::Tab::effects))
        showZone (show ? LowerZone::Tab::effects : LowerZone::Tab::none);
}

void StudioView::showZone (LowerZone::Tab tab, bool maximise)
{
    using Tab = LowerZone::Tab;

    if (! zone.offers (tab))
        return;

    const auto was = zone.showing();

    if (tab != was)
        arrange.statusText.clear();   // (what the tab before said, "Type where it starts...", is not about this one)

    if (maximise && tab != Tab::none)
    {
        if (was == tab)   // Shift and the key of the tab that shows: maximise it, or put it back
        {
            zone.setMaximised (! zone.maximised());
            resized();
            showPanelTrack();
            repaint();
            return;
        }
    }
    else if (tab == was)
    {
        tab = Tab::none;   // the key of the tab that shows closes the zone
    }

    // The effects panel's plugin lies over whatever is drawn in its rectangle: it is put away before anything
    // else takes the zone, and only shown once it is the one there.
    if (was == Tab::effects && tab != Tab::effects)
    {
        effects.setOpen (false);
        arrange.panelTrack = 0;
        headers.repaint();
    }

    if (was == Tab::editor && tab != Tab::editor)
        pianoActive = false;

    zone.setShowing (tab);
    zone.setMaximised (maximise && tab != Tab::none);

    if (tab == Tab::mixer)
        mixer.refresh();

    if (tab == Tab::editor)
    {
        pianoRoll.refresh();
        pianoRoll.setPlayhead (playheadAt);
    }

    if (tab == Tab::effects)
    {
        // the track clicked last; else the first with effects, or the first there is
        auto track = lastTrack;

        if (! arrange.project.trackWithId (track).isValid())
        {
            track = 0;

            for (auto& row : arrange.rows())
                if (! row.folder && (track == 0 || ! arrange.project.effectsOf (row.node).isEmpty()))
                {
                    track = row.id;

                    if (! arrange.project.effectsOf (row.node).isEmpty())
                        break;
                }
        }

        effects.showTrack (track);
        resized();   // (its place has its bounds before it is told it is open)
        effects.setOpen (true);
        effects.setOnScreen (isVisible());
        arrange.panelTrack = effects.trackShown();
        headers.repaint();
    }

    resized();
    showPanelTrack();
    bar.refresh();
    repaint();
    saveViewSettings();
}

void StudioView::openEffectInPanel (int trackId, int effectId)
{
    lastTrack = trackId;
    effects.showEffect (trackId, effectId);
    showEffects (true);
    trackClicked (trackId);
}

void StudioView::trackClicked (int trackId)
{
    lastTrack = trackId;
    inspector.showTrack (trackId);
    headers.setChosen (trackId);
    arrange.selectedTrack = trackId;   // (where a paste from one track goes)

    if (! effects.isVisible())
        return;

    effects.showTrack (trackId);
    arrange.panelTrack = effects.trackShown();
    showPanelTrack();
    headers.repaint();
}

void StudioView::showPanelTrack()
{
    if (! effects.isVisible())
        return;

    for (auto& row : arrange.rows())
        if (row.id == effects.trackShown())
        {
            const auto height = jmin (row.height, arrange.viewHeight);
            const auto y = jlimit (row.y + height - arrange.viewHeight, row.y, arrange.scrollY);

            if (y != arrange.scrollY)
                arrange.setScroll (arrange.scrollX, y);

            return;
        }
}

void StudioView::showSettings()
{
    showSheet (makeSettingsCard (arrange, [this] { closeSheet(); }));
}

void StudioView::showExport()
{
    showSheet (makeExportCard (arrange, [this] { closeSheet(); }));
}

//==============================================================================
// THE SIDE PANELS, AND WHAT THE VIEW KEEPS BETWEEN RUNS
bool StudioView::inspectorShown() const
{
    return inspectorOpen && (! browserOpen || ! browserLast || getWidth() >= frame::onePanelBelow);
}

bool StudioView::browserShown() const
{
    return browserOpen && (! inspectorOpen || browserLast || getWidth() >= frame::onePanelBelow);
}

void StudioView::showInspector (bool show)
{
    inspectorOpen = show;

    if (show)
    {
        browserLast = false;

        if (getWidth() < frame::onePanelBelow)
            browserOpen = false;   // (one at a time in a narrow window)

        inspector.refresh();
    }

    resized();
    bar.refresh();
    repaint();
    saveViewSettings();
}

void StudioView::showBrowser (bool show)
{
    browserOpen = show;

    if (show)
    {
        browserLast = true;

        if (getWidth() < frame::onePanelBelow)
            inspectorOpen = false;

        browser.refresh();
    }

    resized();
    bar.refresh();
    repaint();
    saveViewSettings();
}

void StudioView::loadViewSettings()
{
    const ScopedValueSetter<bool> reading (readingView, true);   // (nothing is written back while it is read)
    const auto xml = parseXML (engine.dataFolder().getChildFile ("studio-view.xml"));

    if (xml == nullptr)
        return;

    inspectorWidth = jlimit (frame::panelMin, frame::panelMax, xml->getIntAttribute ("inspectorWidth", frame::panelWidth));
    headerWidth = jlimit (look::stage4::headerMin, look::stage4::headerMax, xml->getIntAttribute ("headerWidth", look::stage4::headerWidth));
    browserWidth = jlimit (frame::panelMin, frame::panelMax, xml->getIntAttribute ("browserWidth", frame::panelWidth));
    inspectorOpen = xml->getBoolAttribute ("inspector", false);
    browserOpen = xml->getBoolAttribute ("browser", false);
    browserLast = xml->getBoolAttribute ("browserLast", false);
    zone.readFrom (*xml);

    // The Song mixer and the Editor open again as they were. The Effects tab does not: a plugin's own view is not
    // made at launch without being asked for; D opens it (its tab is the zone's last one).
    if (const auto tab = LowerZone::savedTab (*xml); tab == "mixer")   showZone (LowerZone::Tab::mixer);
    else if (tab == "editor")                                          showZone (LowerZone::Tab::editor);
}

void StudioView::saveViewSettings() const
{
    if (readingView)
        return;

    XmlElement xml ("StudioView");
    xml.setAttribute ("inspector", inspectorOpen);
    xml.setAttribute ("inspectorWidth", inspectorWidth);
    xml.setAttribute ("headerWidth", headerWidth);
    xml.setAttribute ("browser", browserOpen);
    xml.setAttribute ("browserWidth", browserWidth);
    xml.setAttribute ("browserLast", browserLast);
    zone.writeTo (xml);
    xml.writeTo (engine.dataFolder().getChildFile ("studio-view.xml"));
}

void StudioView::describeFrame (DynamicObject& into) const
{
    const auto rect = [] (Rectangle<int> r)
    {
        auto* o = new DynamicObject();
        o->setProperty ("x", r.getX());
        o->setProperty ("y", r.getY());
        o->setProperty ("w", r.getWidth());
        o->setProperty ("h", r.getHeight());
        return var (o);
    };

    const auto shown = [&rect] (const Component& c) { return c.isVisible() ? rect (c.getBounds()) : var(); };
    const auto button = [&rect] (const IconButton& b)
    {
        auto* o = new DynamicObject();
        o->setProperty ("name", b.getName());
        o->setProperty ("help", const_cast<IconButton&> (b).getTooltip());
        o->setProperty ("visible", b.isVisible());
        o->setProperty ("rect", rect (b.getBounds()));
        return var (o);
    };

    into.setProperty ("size", rect (getLocalBounds()));
    into.setProperty ("songs", rect (songs.getBounds()));
    into.setProperty ("transport", rect (bar.getBounds()));
    into.setProperty ("corner", rect (cornerArea));
    into.setProperty ("count", countWords());
    into.setProperty ("foldedCopies", foldedCopies());
    into.setProperty ("headers", rect (headers.getBounds()));
    into.setProperty ("timeline", rect (timeline.getBounds()));
    into.setProperty ("ruler", rect (ruler.getBounds() + timeline.getPosition()));
    into.setProperty ("rulerBlock", ruler.describe());   // (its rects in the timeline's coordinates: add rulerOrigin)
    into.setProperty ("lanesInfo", const_cast<Lanes&> (lanes).describe());   // (in the lanes' own coordinates)
    into.setProperty ("songMixer", mixer.isShowing() ? const_cast<MixerPane&> (mixer).describe() : var());   // (in its own: add songMixerOrigin)
    into.setProperty ("songMixerOrigin", rect (getLocalArea (&mixer, mixer.getLocalBounds())));
    into.setProperty ("rulerOrigin", rect (timeline.getBounds()));
    into.setProperty ("lanes", rect (lanes.getBounds() + timeline.getPosition()));
    into.setProperty ("tracksHeight", arrange.viewHeight);   // the lanes less the pinned Song master: where the tracks are seen
    into.setProperty ("acrossBar", rect (acrossBar.getBounds()));
    into.setProperty ("downBar", rect (downBar.getBounds()));
    into.setProperty ("empty", emptyState->isVisible());
    into.setProperty ("inspectorOpen", inspectorOpen);
    into.setProperty ("browserOpen", browserOpen);
    into.setProperty ("inspector", inspectorShown() ? rect (inspectorArea) : var());
    into.setProperty ("browser", browserShown() ? rect (browserArea) : var());
    into.setProperty ("inspectorBody", shown (inspector));
    into.setProperty ("browserBody", shown (browser));
    into.setProperty ("inspectorWidth", inspectorWidth);
    into.setProperty ("headerList", headers.describe());
    into.setProperty ("headerEdge", rect (headerEdge->getBounds()));
    into.setProperty ("browserWidth", browserWidth);
    into.setProperty ("inspectorEdge", shown (*inspectorEdge));
    into.setProperty ("browserEdge", shown (*browserEdge));
    into.setProperty ("sheet", sheet != nullptr);
    Array<var> buttons;

    for (auto* b : { &addButton, &shorterButton, &tallerButton, &heightsButton, &previousMarker, &addMarker, &nextMarker })
        buttons.add (button (*b));

    for (auto* b : bar.zoomButtons())   // (the toolbar's: there since V2, they keep their names here)
    {
        auto entry = button (*dynamic_cast<const IconButton*> (b));
        entry["rect"].getDynamicObject()->setProperty ("x", b->getX() + bar.getX());
        entry["rect"].getDynamicObject()->setProperty ("y", b->getY() + bar.getY());
        buttons.add (entry);
    }

    into.setProperty ("buttons", buttons);
    into.setProperty ("toolbar", bar.describe());

    auto* e = new DynamicObject();
    emptyState->describe (*e);
    into.setProperty ("emptyShell", var (e));

    auto* z = new DynamicObject();
    zone.describe (*z);
    into.setProperty ("zone", var (z));

    auto* i = new DynamicObject();
    inspector.describe (*i);
    into.setProperty ("inspectorShell", var (i));

    auto* b = new DynamicObject();
    browser.describe (*b);
    into.setProperty ("browserShell", var (b));
}

void StudioView::showHeightsMenu()
{
    using namespace look::stage4;
    PopupMenu menu;
    menu.addSectionHeader ("Every track");
    menu.addItem (1, "Small: the name and R M S");
    menu.addItem (2, "Medium: with take lanes and the level");
    menu.addItem (3, "Large: with where the sound comes from");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (heightsButton), [safe = SafePointer<StudioView> (this)] (int result)
    {
        if (safe != nullptr && result > 0)
            safe->setAllHeights (result == 1 ? trackSmall : result == 2 ? trackMedium : trackLarge);
    });
}

void StudioView::setAllHeights (int height)
{
    if (arrange.locked())
        return;

    arrange.project.beginEdit ("Track height");

    for (const auto& t : arrange.project.tree)
        if (t.hasType (ids::TRACK) && textIn (t, ids::kind) != "folder")
            arrange.project.set (t, ids::height, height);

    arrange.setHeightScale (1.0);
}
}

//==============================================================================
// IMPORT AND SEPARATE (Design/05-studio.md Revision U; docs/stem-split-plan.md J1, J2)
namespace studio
{
namespace
{
bool isSongFile (const String& path)
{
    return File (path).hasFileExtension ("wav;wave;aif;aiff;aifc;flac;ogg;mp3;m4a;mp4;aac;caf");
}

bool isMidiFile (const String& path)
{
    return File (path).hasFileExtension ("mid;midi;smf");
}
}

void StudioView::chooseImportFile()
{
    if (! arrange.daw.canImport())
    {
        arrange.say ("Importing isn't set up on this Mac. Ask whoever installed Live Room.");
        return;
    }

    auto chooser = std::make_shared<FileChooser> ("Import audio", File::getSpecialLocation (File::userMusicDirectory),
                                                  "*.wav;*.wave;*.aif;*.aiff;*.aifc;*.flac;*.ogg;*.mp3;*.m4a;*.mp4;*.aac;*.caf");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<StudioView> (this), chooser] (const FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult().existsAsFile())
            safe->showImport (fc.getResult());
    });
}

void StudioView::chooseMidiFile()
{
    auto chooser = std::make_shared<FileChooser> ("Import MIDI file", File::getSpecialLocation (File::userMusicDirectory), "*.mid;*.midi;*.smf");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<StudioView> (this), chooser] (const FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult().existsAsFile())
            safe->importMidi (fc.getResult());
    });
}

void StudioView::importMidi (const File& file)
{
    const auto players = arrange.daw.midiPlayers();
    auto go = [safe = SafePointer<StudioView> (this), file] (int memberId)
    {
        if (safe == nullptr)
            return;

        String said;
        safe->arrange.daw.importMidi (file, memberId, said);
        safe->arrange.say (said);
    };

    if (players.empty())
    {
        arrange.say ("Nobody in the band plays MIDI yet: add a drummer or keys on the Stage first.");
        return;
    }

    if (players.size() == 1)
    {
        go (players.front().first);
        return;
    }

    // (who plays it: their instrument is what is heard. A drum part goes to the drummer's kit)
    PopupMenu menu;
    menu.addSectionHeader ("Who plays " + file.getFileName() + "?");

    for (const auto& [id, words] : players)
        menu.addItem (id + 1, words);

    menu.showMenuAsync (PopupMenu::Options().withMousePosition(), [go] (int result) { if (result > 0) go (result - 1); });
}

void StudioView::chooseCloneHeroFolder()
{
    if (! arrange.daw.canImport())
    {
        arrange.say ("Importing isn't set up on this Mac. Ask whoever installed Live Room.");
        return;
    }

    auto chooser = std::make_shared<FileChooser> ("Import Clone Hero song: choose the song's folder", File::getSpecialLocation (File::userMusicDirectory));
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                          [safe = SafePointer<StudioView> (this), chooser] (const FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult().isDirectory())
            safe->importCloneHero (fc.getResult());
    });
}

void StudioView::importCloneHero (const File& folder)
{
    std::vector<std::pair<int, String>> drummers;

    for (auto* m : engine.members)
        if (m->type == InstrumentType::drums)
            drummers.push_back ({ m->id, memberLabel (engine, *m) });

    auto go = [safe = SafePointer<StudioView> (this), folder] (int drummerId)
    {
        if (safe == nullptr)
            return;

        String said;
        safe->arrange.daw.importCloneHero (folder, drummerId, said);
        safe->arrange.say (said);
    };

    if (drummers.size() <= 1)
    {
        go (drummers.empty() ? -1 : drummers.front().first);
        return;
    }

    PopupMenu menu;
    menu.addSectionHeader ("Who plays the drum chart?");

    for (const auto& [id, words] : drummers)
        menu.addItem (id + 1, words);

    menu.showMenuAsync (PopupMenu::Options().withMousePosition(), [go] (int result) { if (result > 0) go (result - 1); });
}

void StudioView::showImport (const File& file)
{
    if (arrange.daw.isRecording())
    {
        arrange.say ("Stop recording first, then import.");
        return;
    }

    showSheet (makeImportCard (arrange, file, [this] { closeSheet(); }));
}

int StudioView::chosenImport() const
{
    auto& p = arrange.project;

    for (const auto id : arrange.selected)
        if (const auto import = arrange.daw.importOfClip (id); import != 0)
            return import;

    const auto track = p.trackWithId (arrange.selectedTrack);

    if (! track.isValid())
        return 0;

    if (const auto import = p.importOf (track); import.isValid())
        return (int) import.getProperty (ids::id);

    for (const auto& inside : p.tracksIn (track))   // a Parts folder
        if (const auto import = p.importOf (inside); import.isValid())
            return (int) import.getProperty (ids::id);

    return 0;
}

String StudioView::whyNoSeparate() const
{
    const auto setup = arrange.daw.separateSetup();

    if (setup == Studio::SeparateSetup::notSetUp)   return "Separating isn't set up on this Mac. Ask whoever installed Live Room.";
    if (setup == Studio::SeparateSetup::damaged)    return "A separation file is damaged. Ask whoever installed Live Room to replace it.";

    const auto import = chosenImport();

    if (import == 0)
        return "Select an audio clip first: the song you imported.";

    if (arrange.daw.separating (import).state != Separating::State::none)
        return "It is being separated already.";

    if (! arrange.project.partTracksOf (arrange.project.importWithId (import)).isEmpty())
        return "It is separated already: its parts are in Parts of " + arrange.project.importWithId (import).getProperty (ids::name).toString() + ".";

    return {};
}

void StudioView::separateChosen()
{
    if (const auto why = whyNoSeparate(); why.isNotEmpty())
    {
        arrange.say (why);
        return;
    }

    showSheet (makeSeparateCard (arrange, chosenImport(), [this] { closeSheet(); }));
}

void StudioView::cancelSeparatingNow()
{
    if (! arrange.daw.cancelSeparating (0))
        arrange.say ("Nothing is being separated.");
}

StudioView::PartsMix StudioView::chosenPartsMix() const
{
    const auto import = arrange.project.importWithId (chosenImport());

    if (! import.isValid())
        return PartsMix::none;

    if (arrange.project.partsInForce (import))
        return PartsMix::partsOut;

    for (const auto& t : arrange.project.partTracksOf (import))
        if (t.hasProperty (ids::partWas))
            return PartsMix::mixed;

    return PartsMix::none;
}

void StudioView::mixChosenParts (bool likeOtherTracks)
{
    const auto import = chosenImport();

    if (likeOtherTracks ? ! arrange.daw.mixPartsLikeOtherTracks (import) : ! arrange.daw.leavePartsOutAgain (import))
        arrange.say (import == 0 ? "Click Parts of a song first." : arrange.daw.message());
}

PopupMenu StudioView::experimentalMenu()
{
    PopupMenu menu;
    // (Import first: it is where separating starts, and the band looks for it here as well as under File)
    menu.addItem ("Import audio...", ! arrange.daw.isRecording() && arrange.daw.canImport(), false, [this] { chooseImportFile(); });
    menu.addItem ("Import Clone Hero song...", ! arrange.daw.isRecording() && arrange.daw.canImport(), false, [this] { chooseCloneHeroFolder(); });
    menu.addSeparator();
    const auto why = whyNoSeparate();
    const auto import = arrange.project.importWithId (chosenImport());
    PopupMenu::Item separate ("Separate instruments...");
    separate.setEnabled (why.isEmpty());
    separate.shortcutKeyDescription = import.isValid() ? import.getProperty (ids::name).toString() : String();
    separate.action = [this] { separateChosen(); };
    menu.addItem (separate);
    menu.addItem ("Cancel separating", arrange.daw.separatingNow().state != Separating::State::none, false, [this] { cancelSeparatingNow(); });
    menu.addSeparator();
    const auto mix = chosenPartsMix();
    menu.addItem ("Mix them like other tracks", mix == PartsMix::partsOut, false, [this] { mixChosenParts (true); });
    menu.addItem ("Leave each player's part out again", mix == PartsMix::mixed, false, [this] { mixChosenParts (false); });
    return menu;
}

bool StudioView::isInterestedInFileDrag (const StringArray& files)
{
    return files.size() == 1 && (isSongFile (files[0]) || isMidiFile (files[0]) || drumchart::looksLikeChartFolder (File (files[0])))
        && ! arrange.daw.isRecording();
}

void StudioView::fileDragEnter (const StringArray& files, int, int)
{
    fileOver = true;
    arrange.say ((isMidiFile (files[0]) ? "Drop to play " : "Drop to play along to ") + File (files[0]).getFileName()
                 + (drumchart::looksLikeChartFolder (File (files[0])) ? ", with its drum chart" : ""));
    repaint();
}

void StudioView::fileDragExit (const StringArray&)
{
    fileOver = false;
    arrange.say ({});
    repaint();
}

void StudioView::filesDropped (const StringArray& files, int, int)
{
    fileOver = false;
    repaint();

    if (! files.isEmpty() && drumchart::looksLikeChartFolder (File (files[0])))
        importCloneHero (File (files[0]));
    else if (! files.isEmpty() && isMidiFile (files[0]))
        importMidi (File (files[0]));
    else if (! files.isEmpty())
        showImport (File (files[0]));
}
}
