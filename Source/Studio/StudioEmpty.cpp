#include "StudioEmpty.h"
#include "StudioView.h"

namespace studio
{
namespace
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");

constexpr int widest = 720;         // the sentence and the rows under it, at most
constexpr int buttonHeight = 30, smallButtonHeight = 24;

Font titleFont()      { return ui::font (14.0f, ui::Weight::bold); }
Font sentenceFont()   { return ui::font (14.0f); }
Font rowFont()        { return ui::font (13.0f); }

int widthOf (const Font& f, const String& s)   { return roundToInt (GlyphArrangement::getStringWidth (f, s)); }

TextLayout layoutOf (const String& text, const Font& font, Colour colour, int width)
{
    AttributedString s;
    s.append (text, font, colour);
    s.setWordWrap (AttributedString::byWord);
    s.setJustification (Justification::horizontallyCentred);
    TextLayout layout;
    layout.createLayout (s, (float) width);
    return layout;
}

/** The colour each player's tracks will be drawn in, as if their tracks stood in the song in the room's order. */
std::map<int, Colour> coloursOf (Engine& engine)
{
    ValueTree song ("PROJECT");

    for (auto* m : engine.members)
    {
        ValueTree track (ids::TRACK);
        track.setProperty (ids::kind, "audio", nullptr);
        track.setProperty (ids::member, m->uid, nullptr);
        track.setProperty (ids::name, engine.instrumentName (*m), nullptr);
        song.appendChild (track, nullptr);
    }

    std::map<int, Colour> colours;

    for (int i = 0; i < engine.members.size(); ++i)
        colours[engine.members[i]->id] = look::colourOf (song.getChild (i));

    return colours;
}
}

String memberLabel (Engine& engine, const Member& m)
{
    const auto* holder = m.ownerId != 0 ? engine.find (m.ownerId) : &m;
    return (holder != nullptr ? holder->name : m.name) + String::fromUTF8 ("  \xc2\xb7  ") + engine.instrumentName (m);
}

String recordTakeWords (const Studio::RecordTarget& target, bool narrow)
{
    return narrow ? target.words() : "Record take" + dot + target.words();
}

String leftOutWords (const Studio::RecordTarget& target)
{
    return target.band && ! target.leftOut.empty() ? String ((int) target.leftOut.size()) + " left out" : String();
}

String leftOutReason (const Studio::RecordTarget::LeftOut& out)
{
    const auto why = out.why.isNotEmpty() ? out.why.substring (0, 1).toLowerCase() + out.why.substring (1) : String ("not ready");
    return out.name + ": " + why;
}

//==============================================================================
StudioEmpty::StudioEmpty (Arrange& arrange)  : a (arrange)
{
    for (auto* b : { &recordButton, &stageButton, &newTrackButton })
    {
        addChildComponent (b);
        b->outlined = true;
    }

    recordButton.tint = ui::rec;
    recordButton.iconSize = 12.0f;
    recordButton.onClick = [this]
    {
        if (nobody)
            return openStage();

        if (! a.daw.recordTake())
            a.say (a.daw.message());
    };

    stageButton.onClick = [this] { openStage(); };

    newTrackButton.label = "New track...";
    newTrackButton.chevron = true;
    newTrackButton.onClick = [this] { if (onAddEmptyTrack != nullptr) onAddEmptyTrack(); };
    ui::setHelp (newTrackButton, "New track", "An empty audio or MIDI track, a bus or a folder");

    refresh();
}

StudioEmpty::~StudioEmpty()
{
    stopTimer();
}

void StudioEmpty::visibilityChanged()
{
    if (isVisible())
    {
        refresh();
        startTimerHz (4);
    }
    else
        stopTimer();

    writeForTest();
}

void StudioEmpty::openStage()
{
    // the Stage with the whole room showing, where the player's own orange sign says what to choose
    if (auto* view = findParentComponentOfClass<StudioView>(); view != nullptr && view->onOpenOnStage != nullptr)
        view->onOpenOnStage (0);
}

bool StudioEmpty::hasRecorded() const
{
    // a take has been recorded into this song: its recordings are in its media folder (they stay when tracks are removed)
    const auto media = a.project.folder() != File() ? a.project.mediaFolder() : File();
    return media.isDirectory() && media.getNumberOfChildFiles (File::findFiles, "*.wav") > 0;
}

String StudioEmpty::signature() const
{
    const auto target = a.daw.recordTarget();
    String s;
    s << (int) a.engine.transport.clickOn.load() << "|" << a.daw.countInBars() << "|" << a.project.bpm() << "|"
      << (a.project.folder() != File() ? 1 : 0) << (hasRecorded() ? 1 : 0) << "|" << recordTakeWords (target) << "|" << (int) a.engine.studioColourBy
      << "|" << a.engine.studioColourScheme << "|";

    for (auto* m : a.engine.members)
        s << m->id << ":" << m->uid << ":" << m->name << ":" << a.engine.instrumentName (*m) << ":" << (int) m->standby << ";";

    for (const auto& out : target.leftOut)
        s << out.uid << "=" << out.why << ";";

    return s;
}

void StudioEmpty::refresh()
{
    const auto now = signature();

    if (now == shown)
        return;

    shown = now;
    const auto target = a.daw.recordTarget();
    std::set<String> out;

    for (const auto& o : target.leftOut)
        out.insert (o.uid);

    // who will be recorded: everyone in the room who is not standing by and not left out
    const auto colours = coloursOf (a.engine);
    players.clear();

    for (auto* m : a.engine.members)
        if (! m->standby && out.count (m->uid) == 0)
        {
            const auto* holder = m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
            players.push_back ({ (holder != nullptr ? holder->name : m->name) + dot + a.engine.instrumentName (*m), colours.at (m->id), {} });
        }

    nobody = a.engine.members.isEmpty();
    saved = a.project.folder() != File();
    recorded = hasRecorded();

    title = nobody ? "There is no one in the room yet" : "Nothing recorded in this song yet";
    sentence = nobody ? "Add the band on the Stage: each player, their instrument and the input it comes in on. Then come back here to record them."
                      : "Record take records the whole band in one press. Each instrument is kept twice: as you heard it, and plain "
                        "(as notes for drums and keys), so its sound can still be changed later.";

    recordButton.label = nobody ? String ("Go to Stage") : recordTakeWords (target);
    recordButton.icon = nobody ? Path() : icons::record();
    recordButton.setVisible (true);
    ui::setHelp (recordButton, nobody ? "Go to Stage" : recordTakeWords (target),
                 nobody ? "The Stage, where the band is added"
                        : "Records everyone in the band after " + (a.daw.countInBars() > 0 ? "the count-in" : String ("you press it"))
                              + ". Press R on a track to record only that track. R record, Space stop");

    leftOutSign = nobody ? String() : leftOutWords (target);
    reasons.clear();

    if (leftOutSign.isNotEmpty())
        for (const auto& o : target.leftOut)
            reasons.add (leftOutReason (o));

    stageButton.setVisible (reasons.size() > 0);
    ui::setHelp (stageButton, "Choose on the Stage", "The Stage, where each player's input is chosen. The ones left out show an orange sign");

    const auto bars = a.daw.countInBars();
    plan = (a.engine.transport.clickOn.load() ? String ("Click on") : String ("Click off")) + dot
         + (bars > 0 ? String (bars) + (bars == 1 ? " bar" : " bars") + " count-in" : String ("No count-in")) + dot
         + String (roundToInt (a.project.bpm())) + " bpm" + dot + "Space stops";

    newTrackButton.setVisible (recorded && ! nobody);   // (New track... is in + Track; here only once the first take is in)

    resized();   // (which writes it for a test copy)
    repaint();
}

void StudioEmpty::tick()
{
}

void StudioEmpty::resized()
{
    const auto width = jmin (getWidth() - 40, widest);
    const auto left = (getWidth() - width) / 2;

    // heights first, so the whole block stands in the middle
    const auto sentenceHeight = (int) std::ceil (layoutOf (sentence, sentenceFont(), ui::text2, width).getHeight());

    // "Will record:" and the players, in centred rows
    const auto willWidth = widthOf (rowFont(), "Will record:") + 14;
    std::vector<std::vector<int>> rows (1);
    auto used = willWidth;

    for (int i = 0; i < (int) players.size(); ++i)
    {
        const auto w = 10 + widthOf (rowFont(), players[(size_t) i].label) + 18;

        if (used + w > width && ! rows.back().empty())
        {
            rows.emplace_back();
            used = willWidth;
        }

        rows.back().push_back (i);
        used += w;
    }

    const auto rowHeight = 26;
    const auto willHeight = nobody || players.empty() ? 0 : (int) rows.size() * rowHeight;
    const auto outHeight = reasons.isEmpty() ? 0 : jmax (smallButtonHeight + 4, reasons.size() * 20 + 4);

    auto total = 22 + 8 + sentenceHeight + 16 + buttonHeight + 20 + willHeight + (outHeight > 0 ? 6 + outHeight : 0)
               + (nobody ? 0 : 8 + 22) + (newTrackButton.isVisible() ? 16 + smallButtonHeight : 0);
    auto y = jmax (16, (getHeight() - total) / 2);

    titleArea = { left, y, width, 22 };                   y += 22 + 8;
    sentenceArea = { left, y, width, sentenceHeight };    y += sentenceHeight + 16;

    const auto recordWidth = widthOf (ui::strong(), recordButton.label) + (nobody ? 32 : 70);
    recordButton.setBounds ((getWidth() - recordWidth) / 2, y, recordWidth, buttonHeight);
    y += buttonHeight + 20;

    willArea = { left, y, width, willHeight };

    for (int r = 0; r < (int) rows.size() && willHeight > 0; ++r)
    {
        auto rowWidth = willWidth - 14 + 14;
        for (auto i : rows[(size_t) r])
            rowWidth += 10 + widthOf (rowFont(), players[(size_t) i].label) + 18;
        rowWidth -= 18;

        auto x = left + (width - rowWidth) / 2 + willWidth;

        for (auto i : rows[(size_t) r])
        {
            auto& p = players[(size_t) i];
            p.area = { x, y + r * rowHeight, 10 + widthOf (rowFont(), p.label), rowHeight };
            x += p.area.getWidth() + 18;
        }

        if (r == 0)
            willArea = { left + (width - rowWidth) / 2, y, willWidth, rowHeight };
    }

    y += willHeight;

    if (outHeight > 0)
    {
        y += 6;
        const auto signWidth = widthOf (rowFont(), leftOutSign) + 34;
        const auto reasonWidth = [&] { auto w = 0; for (auto& s : reasons) w = jmax (w, widthOf (rowFont(), s)); return jmin (w, width - signWidth - 200); }();
        const auto stageWidth = widthOf (ui::strong(), stageButton.getName()) + 28;
        const auto rowWidth = signWidth + 24 + reasonWidth + 24 + stageWidth;
        auto x = left + (width - rowWidth) / 2;

        signArea = { x, y + 2, signWidth, smallButtonHeight };                   x += signWidth + 24;
        reasonArea = { x, y, reasonWidth, outHeight };                           x += reasonWidth + 24;
        stageButton.label = stageButton.getName();
        stageButton.setBounds (x, y + 2, stageWidth, smallButtonHeight);
        y += outHeight;
    }
    else
    {
        signArea = reasonArea = {};
    }

    if (! nobody)
    {
        y += 8;
        planArea = { left, y, width, 22 };
        y += 22;
    }
    else
        planArea = {};

    if (newTrackButton.isVisible())
    {
        y += 16;
        const auto w = widthOf (ui::strong(), newTrackButton.label) + 40;
        newTrackButton.setBounds ((getWidth() - w) / 2, y, w, smallButtonHeight);
    }

    writeForTest();
}

void StudioEmpty::paint (Graphics& g)
{
    g.fillAll (look::lanes);

    g.setColour (ui::text1);
    g.setFont (titleFont());
    g.drawText (title, titleArea, Justification::centred, false);

    layoutOf (sentence, sentenceFont(), ui::text2, sentenceArea.getWidth()).draw (g, sentenceArea.toFloat());

    if (! willArea.isEmpty())
    {
        g.setFont (rowFont());
        g.setColour (ui::text3);
        g.drawText ("Will record:", willArea, Justification::centredLeft, false);

        for (const auto& p : players)
        {
            g.setColour (p.colour);
            g.fillRect (p.area.getX(), p.area.getCentreY() - 8, 3, 16);
            g.setColour (ui::text2);
            g.drawText (p.label, p.area.withTrimmedLeft (10), Justification::centredLeft, false);
        }
    }

    if (! signArea.isEmpty())
    {
        // the orange sign, as on the toolbar: an outline, a light and the words
        const auto box = signArea.toFloat().reduced (0.5f);
        g.setColour (ui::warn);
        g.drawRoundedRectangle (box, ui::corner, 1.0f);
        g.fillEllipse (box.getX() + 10.0f, box.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setFont (rowFont());
        g.drawText (leftOutSign, signArea.withTrimmedLeft (24), Justification::centredLeft, false);

        g.setColour (ui::text2);
        auto line = reasonArea.withHeight (smallButtonHeight + 4);

        for (const auto& reason : reasons)
        {
            g.drawFittedText (reason, line, Justification::centredLeft, 1, 0.9f);
            line.translate (0, 20);
        }
    }

    if (! planArea.isEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (rowFont());
        g.drawText (plan, planArea, Justification::centred, false);
    }
}

void StudioEmpty::paintOverChildren (Graphics& g)
{
    // the record button's key, at its right end, dim (as every menu item shows its key)
    if (! nobody && recordButton.isVisible())
    {
        g.setColour (ui::text3);
        g.setFont (ui::strong());
        g.drawText ("R", recordButton.getBounds().withTrimmedRight (12), Justification::centredRight, false);
    }
}

void StudioEmpty::describe (DynamicObject& into) const
{
    into.setProperty ("visible", isVisible());
    into.setProperty ("nobody", nobody);
    into.setProperty ("title", title);
    into.setProperty ("sentence", sentence);
    into.setProperty ("button", recordButton.label);
    into.setProperty ("buttonShown", recordButton.isVisible());

    Array<var> will;
    for (const auto& p : players)
        will.add (p.label);

    into.setProperty ("willRecord", will);
    into.setProperty ("leftOut", leftOutSign);
    into.setProperty ("reasons", reasons);
    into.setProperty ("stageButton", stageButton.isVisible());
    into.setProperty ("plan", plan);
    into.setProperty ("newTrack", newTrackButton.isVisible());
    into.setProperty ("saved", saved);
    into.setProperty ("recorded", recorded);
    into.setProperty ("notSavedWords", saved ? String() : notSavedYetWords());
    into.setProperty ("players", (int) players.size());   // (as before V10)

    // where its buttons are, in the view's own coordinates (for a test copy's driver to press them)
    const auto inView = [this] (const Component& c) -> var
    {
        if (! c.isVisible() || getParentComponent() == nullptr)
            return {};

        const auto r = c.getBounds() + getPosition();
        return Array<var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() };
    };

    into.setProperty ("recordRect", inView (recordButton));
    into.setProperty ("stageRect", inView (stageButton));
    into.setProperty ("newTrackRect", inView (newTrackButton));
}

void StudioEmpty::writeForTest() const
{
    // (a test copy only: until the view's describeFrame lists it, what it shows goes to <LIVEROOM_STUDIO_TEST>/empty.json)
    static const auto folder = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_TEST", {});

    if (folder.isEmpty())
        return;

    auto* o = new DynamicObject();
    describe (*o);
    File (folder).getChildFile ("empty.json").replaceWithText (JSON::toString (var (o)));
}
}
