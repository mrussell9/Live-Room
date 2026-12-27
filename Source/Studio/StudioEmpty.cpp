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
    // (narrow, the top bar short of room: the whole band needs no naming; armed tracks are named, as they are the change)
    // (nobody in the band and nothing armed: no target to name, "Record take" alone: Design/05-studio.md T1)
    if (target.words().isEmpty())
        return "Record take";

    return narrow ? (target.band ? String ("Record take") : target.words()) : "Record take" + dot + target.words();
}

String leftOutWords (const Studio::RecordTarget& target)
{
    return target.band && ! target.leftOut.empty() ? String ((int) target.leftOut.size()) + " not recorded" : String();
}

String leftOutReason (const Studio::RecordTarget::LeftOut& out)
{
    const auto why = out.why.isNotEmpty() ? out.why.substring (0, 1).toLowerCase() + out.why.substring (1) : String ("not ready");
    return out.name + ": " + why;
}

//==============================================================================
StudioEmpty::StudioEmpty (Arrange& arrange)  : a (arrange)
{
    addChildComponent (recordButton);

    for (auto* b : { &stageButton, &newTrackButton, &countInButton })
    {
        addChildComponent (b);
        b->outlined = true;
    }

    addChildComponent (clickButton);
    addChildComponent (importButton);
    importButton.quiet = true;
    importButton.label = importButton.getName();
    importButton.onClick = [this] { if (onImport != nullptr) onImport(); };
    ui::setHelp (importButton, "Import", "A song to play along to, MIDI notes or a Logic project. Shift Cmd I");
    clickButton.quiet = true;
    clickButton.setClickingTogglesState (false);
    clickButton.onClick = [this] { a.engine.setClick (! a.engine.transport.clickOn.load()); refresh(); };
    countInButton.icon = [] { Path p; p.startNewSubPath (2.0f, 8.0f); p.lineTo (9.0f, 8.0f); p.startNewSubPath (6.5f, 5.0f); p.lineTo (9.5f, 8.0f); p.lineTo (6.5f, 11.0f);
                              p.startNewSubPath (12.5f, 3.0f); p.lineTo (12.5f, 13.0f); return icons::stroked (p, 1.4f); }();
    countInButton.iconSize = 14.0f;
    countInButton.onClick = [this]
    {
        if (a.locked())
            return;

        PopupMenu menu;
        menu.addSectionHeader ("Count-in before recording");

        for (int bars = 0; bars <= 4; ++bars)
            menu.addItem (bars + 1, bars == 0 ? String ("No count-in") : bars == 1 ? String ("1 bar") : String (bars) + " bars", true, bars == a.daw.countInBars());

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (countInButton), [safe = SafePointer<StudioEmpty> (this)] (int result)
        {
            if (safe != nullptr && result > 0)
            {
                safe->a.daw.setCountInBars (result - 1);
                safe->refresh();
            }
        });
    };

    recordButton.onClick = [this]
    {
        if (nobody)
            return openStage();

        if (! a.daw.recordTake())
            a.say (a.daw.message());
    };

    stageButton.onClick = [this] { openStage(); };

    // nobody in the band: the two ways in (T1)
    for (auto* b : { &ownTrackButton, &goStageButton })
        addChildComponent (b);

    ownTrackButton.label = "New track";
    ownTrackButton.icon = icons::plus();
    ownTrackButton.iconSize = 14.0f;
    ownTrackButton.setToggleState (true, dontSendNotification);   // (the default: lit white)
    ownTrackButton.onClick = [this] { if (onNewAudioTrack != nullptr) onNewAudioTrack(); };
    ui::setHelp (ownTrackButton, "New track", "An audio track on Input 1, armed and heard. Its input opens below, to change it");
    goStageButton.label = "Go to Stage";
    goStageButton.outlined = true;
    goStageButton.icon = icons::chevronRight();
    goStageButton.iconSize = 12.0f;
    goStageButton.onClick = [this] { openStage(); };
    ui::setHelp (goStageButton, "Go to Stage", "Where the band is added: each player, their instrument, input and headphones");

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
      << "|" << a.engine.studioColourScheme << "|" << a.daw.firstFreeInput() << "|";

    for (auto* m : a.engine.members)
        s << m->id << ":" << m->uid << ":" << m->name << ":" << a.engine.instrumentName (*m) << ":" << (int) m->standby << (int) m->plugin.has_value() << ";";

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

    title = nobody ? "Nobody in the band yet" : target.band ? String ("Record take") : recordTakeWords (target);
    sentence = nobody ? "Record on a track of your own now, or add the band first."
                      : target.band ? String ("The whole band, in one press.") : String ("The armed tracks, in one press.");

    recordButton.label = nobody ? String ("Go to Stage") : recordTakeWords (target);
    recordButton.nobodyShown = nobody;
    recordButton.setVisible (! nobody);
    importButton.setVisible (a.daw.canImport());
    ownTrackButton.setVisible (nobody);
    goStageButton.setVisible (nobody);
    {
        const auto free = a.daw.firstFreeInput();
        ui::setHelp (ownTrackButton, "New track", free >= 0 ? "An audio track on Input " + String (free + 1) + ", armed and heard. Its input opens below, to change it"
                                                            : String ("An audio track with no input: the audio interface has none free. Choose one in its chain"));
    }
    ui::setHelp (*this, nobody ? "Nobody in the band yet" : String(), nobody ? "New track records one input on its own; Go to Stage adds the band" : String());
    recordButton.repaint();
    ui::setHelp (recordButton, nobody ? "Go to Stage" : recordTakeWords (target),
                 nobody ? "The Stage, where the band is added"
                        : "Records everyone in the band after " + (a.daw.countInBars() > 0 ? "the count-in" : String ("you press it"))
                              + ". Each player is kept wet (as heard), dry (plain) and, for drums and keys, as notes, so the sound can still be changed later. R record, Space stop");

    // the cards: every instrument that is not on standby, in the room's order
    cards.clear();
    std::map<String, String> why;

    for (const auto& o : target.leftOut)
        why[o.uid] = o.why;

    for (auto* m : a.engine.members)
    {
        if (m->standby)
            continue;

        const auto* holder = m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
        Card c;
        c.memberId = m->id;
        c.player = holder != nullptr ? holder->name : m->name;
        c.instrument = a.engine.instrumentName (*m);
        c.colour = colours.at (m->id);
        c.icon = pt::iconFor (*m);
        const auto midi = ! m->hearsModule() && (m->isInstrumentPlugin()
                                                 || ((m->type == InstrumentType::drums || m->type == InstrumentType::keys) && ! m->plugin && m->inputChannel < 0));
        c.kept = midi ? "Wet" + dot + "MIDI" : "Wet" + dot + "Dry";

        if (const auto found = why.find (m->uid); found != why.end())
        {
            c.problem = true;
            c.why = found->second;
        }
        else if (midi && ! m->plugin)
        {
            c.problem = true;
            c.why = "No plugin";
        }

        cards.push_back (c);
    }

    clickButton.setVisible (true);   // (nobody in the band too: they are what a first take uses, T1)
    countInButton.setVisible (true);
    clickButton.setToggleState (a.engine.transport.clickOn.load(), dontSendNotification);
    clickButton.setTooltip (a.engine.transport.clickOn.load() ? "The click is on while recording. K" : "The click is off. K");

    leftOutSign = nobody ? String() : leftOutWords (target);
    reasons.clear();

    if (leftOutSign.isNotEmpty())
        for (const auto& o : target.leftOut)
            reasons.add (leftOutReason (o));

    stageButton.setVisible (false);   // (Revision S1: each card says its own "Fix on the Stage")
    ui::setHelp (stageButton, "Choose on the Stage", "The Stage, where each player's input is chosen. The ones left out show an orange sign");

    const auto bars = a.daw.countInBars();
    plan = (a.engine.transport.clickOn.load() ? String ("Click on") : String ("Click off")) + dot
         + (bars > 0 ? String (bars) + (bars == 1 ? " bar" : " bars") + " count-in" : String ("No count-in")) + dot
         + String (roundToInt (a.project.bpm())) + " bpm" + dot + "Space stops";

    countInButton.label = bars == 0 ? String ("No count-in") : bars == 1 ? String ("1 bar") : String (bars) + " bars";
    newTrackButton.setVisible (! nobody);   // (Revision S1: "+ Track" at the lower right from the start; nobody in the band: the card's New track, T1)
    newTrackButton.label = "Track";
    newTrackButton.icon = icons::plus();
    newTrackButton.chevron = false;

    resized();
    repaint();
}

void StudioEmpty::tick()
{
}

void StudioEmpty::resized()
{
    // the round button, RECORD TAKE and its line, the cards, the click / count-in / tempo row; in the middle, all of it
    const auto width = jmin (getWidth() - 40, 1180);
    const auto left = (getWidth() - width) / 2;
    const auto circle = getHeight() < 560 ? 104 : 140;
    const auto sentenceHeight = nobody ? (int) std::ceil (layoutOf (sentence, sentenceFont(), pt::text2, jmin (width, widest)).getHeight()) : 20;

    // the cards in rows, as many across as fit
    const auto cardHeight = 170, gap = 14;
    const auto cardWidth = cards.empty() ? 0 : jlimit (132, 190, (width - gap * ((int) cards.size() - 1)) / (int) cards.size());
    const auto across = cards.empty() ? 1 : jmax (1, jmin ((int) cards.size(), (width + gap) / (cardWidth + gap)));
    const auto rows = cards.empty() ? 0 : ((int) cards.size() + across - 1) / across;
    const auto cardsHeight = rows * cardHeight + jmax (0, rows - 1) * gap;
    const auto controls = 34;
    const auto twoHeight = nobody ? (getHeight() < 560 ? 200 : 232) : 0;   // nobody in the band: the two cards

    const auto importLine = importButton.isVisible() ? 12 + 26 : 0;
    const auto total = (nobody ? 0 : circle + 20) + 26 + 6 + sentenceHeight + (rows > 0 ? 28 + cardsHeight : 0) + (nobody ? 28 + twoHeight : 0) + (controls > 0 ? 28 + controls : 0) + importLine;
    auto y = jmax (12, (getHeight() - total) / 2 - 10);

    if (! nobody)
    {
        recordButton.setBounds ((getWidth() - circle) / 2, y, circle, circle);
        y += circle + 20;
    }
    titleArea = { left, y, width, 26 };                                       y += 26 + 6;
    sentenceArea = { (getWidth() - jmin (width, widest)) / 2, y, jmin (width, widest), sentenceHeight };   y += sentenceHeight;
    ownCard = bandCard = {};

    if (nobody)
    {
        y += 28;
        const auto cardW = jmin (300, (width - 16) / 2);
        const auto x0 = (getWidth() - (cardW * 2 + 16)) / 2;
        ownCard = { x0, y, cardW, twoHeight };
        bandCard = { x0 + cardW + 16, y, cardW, twoHeight };
        const auto buttonY = y + twoHeight - (twoHeight < 200 ? 62 : 70);
        const auto w1 = widthOf (ui::strong(), ownTrackButton.label.toUpperCase()) + 62, w2 = widthOf (ui::strong(), goStageButton.label.toUpperCase()) + 62;
        ownTrackButton.setBounds (ownCard.getCentreX() - w1 / 2, buttonY, w1, 34);
        goStageButton.setBounds (bandCard.getCentreX() - w2 / 2, buttonY, w2, 34);
        y += twoHeight;
    }

    if (rows > 0)
    {
        y += 28;

        for (int i = 0; i < (int) cards.size(); ++i)
        {
            const auto row = i / across, column = i % across;
            const auto inRow = jmin (across, (int) cards.size() - row * across);
            const auto rowLeft = (getWidth() - (inRow * cardWidth + (inRow - 1) * gap)) / 2;
            auto& c = cards[(size_t) i];
            c.area = { rowLeft + column * (cardWidth + gap), y + row * (cardHeight + gap), cardWidth, cardHeight };
            const auto linkWidth = widthOf (rowFont(), "Fix on the Stage") + 4;
            c.link = c.problem ? Rectangle<int> (c.area.getCentreX() - linkWidth / 2, c.area.getY() + 134, linkWidth, 22) : Rectangle<int>();
        }

        y += cardsHeight;
    }

    if (controls > 0)
    {
        y += 28;
        tempoArea = Rectangle<int> (0, 0, widthOf (pt::font (14.0f, ui::Weight::medium), String (roundToInt (a.project.bpm())) + " BPM") + 28, controls);
        const auto countWidth = widthOf (ui::strong(), countInButton.label) + 48;
        const auto rowWidth = 36 + 12 + countWidth + 12 + tempoArea.getWidth();
        auto x = (getWidth() - rowWidth) / 2;
        clickButton.setBounds (x, y, 36, controls);                    x += 36 + 12;
        countInButton.setBounds (x, y, countWidth, controls);          x += countWidth + 12;
        tempoArea.setPosition (x, y);
        planArea = { left, y, width, controls };
    }

    // under them, one quiet line: "Play along to a song: Import... or drop it here" (U2; a plain, unlit button)
    importArea = {};

    if (importButton.isVisible())
    {
        y += (controls > 0 ? controls : 0) + 12;
        const auto before = widthOf (ui::body(), "Play along to a song:") + 14, after = widthOf (ui::body(), "or drop it here") + 14;   // (room to spare: drawn a little wider than measured)
        const auto buttonWidth = widthOf (ui::strong(), importButton.label) + 20;
        auto x = (getWidth() - (before + buttonWidth + after)) / 2;
        importArea = { x, y, before + buttonWidth + after, 26 };
        importButton.setBounds (x + before, y, buttonWidth, 26);
    }
    else
    {
        tempoArea = planArea = {};
    }

    willArea = signArea = reasonArea = {};

    if (newTrackButton.isVisible())
    {
        const auto w = widthOf (ui::strong(), newTrackButton.label) + 52;
        newTrackButton.setBounds (getWidth() - 20 - w, getHeight() - 20 - 36, w, 36);
    }
}

void StudioEmpty::RoundRecord::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);

    if (nobodyShown)   // nobody to record: a plain button to the Stage
    {
        g.setColour (over ? pt::bg5 : pt::bg4);
        g.fillEllipse (r);
        g.setColour (pt::line2);
        g.drawEllipse (r, 1.0f);
        pt::drawIcon (g, pt::Icon::band, r.withSizeKeepingCentre (r.getWidth() * 0.36f, r.getWidth() * 0.36f), pt::text1, 1.6f);
        return;
    }

    g.setColour (pt::bg3.brighter (over ? 0.06f : 0.0f));
    g.fillEllipse (r);
    g.setColour (pt::line2);
    g.drawEllipse (r.reduced (0.5f), 1.5f);
    const auto dot = r.withSizeKeepingCentre (r.getWidth() * 0.44f, r.getHeight() * 0.44f);

    if (over)
    {
        g.setColour (pt::rec.withAlpha (0.18f));
        g.fillEllipse (dot.expanded (10.0f));
    }

    g.setColour (down ? pt::rec.darker (0.2f) : pt::rec);
    g.fillEllipse (dot);
}

void StudioEmpty::paint (Graphics& g)
{
    g.fillAll (look::lanes);

    pt::drawLabel (g, title, titleArea, pt::text1, Justification::centred, pt::font (24.0f, ui::Weight::bold).withExtraKerningFactor (0.14f));

    if (! importArea.isEmpty())
    {
        g.setColour (pt::text3);
        g.setFont (ui::body());
        g.drawText ("Play along to a song:", importArea.withRight (importButton.getX() - 6), Justification::centredRight, false);
        g.drawText ("or drop it here", importArea.withLeft (importButton.getRight() + 6), Justification::centredLeft, false);
    }

    // nobody in the band: ON YOUR OWN and WITH THE BAND, each with its icon, title, sentence, button and a grey line under it
    const auto way = [&] (Rectangle<int> card, pt::Icon icon, const String& heading, const String& words, const String& under, const Component& button)
    {
        if (card.isEmpty())
            return;

        g.setColour (pt::bg3);
        g.fillRoundedRectangle (card.toFloat(), pt::cornerCard);
        const auto small = card.getHeight() < 200;
        const auto circle = Rectangle<float> (40.0f, 40.0f).withCentre ({ (float) card.getCentreX(), (float) card.getY() + (small ? 30.0f : 36.0f) });
        g.setColour (pt::bg1);
        g.fillEllipse (circle);
        if (icon == pt::Icon::band)   // two people (the band's own icon is the Band tab's grid)
        {
            const auto inner = circle.reduced (10.0f);
            pt::drawIcon (g, pt::Icon::person, inner.withWidth (inner.getWidth() * 0.62f).translated (-1.0f, 1.0f), pt::text1, 1.7f);
            pt::drawIcon (g, pt::Icon::person, inner.withTrimmedLeft (inner.getWidth() * 0.38f).translated (1.0f, 1.0f), pt::text1, 1.7f);
        }
        else
        {
            pt::drawIcon (g, icon, circle.reduced (10.0f), pt::text1, 1.7f);
        }

        auto r = card.reduced (18, 0).withTrimmedTop ((int) circle.getBottom() - card.getY() + (small ? 8 : 12));
        pt::drawLabel (g, heading, r.removeFromTop (20), pt::text1, Justification::centred, pt::font (14.0f, ui::Weight::bold).withExtraKerningFactor (0.12f));
        r.removeFromTop (6);
        const auto text = layoutOf (words, rowFont(), pt::text2, r.getWidth());
        text.draw (g, r.toFloat().withHeight (text.getHeight()));
        const auto below = Rectangle<int> (card.getX() + 14, button.getBottom() + 6, card.getWidth() - 28, card.getBottom() - button.getBottom() - 8);
        const auto grey = layoutOf (under, ui::font (12.0f), pt::text3, below.getWidth());
        grey.draw (g, below.toFloat().withHeight (grey.getHeight()));
    };

    {
        const auto free = a.daw.firstFreeInput();
        way (ownCard, pt::Icon::socket, "On your own", "Plug into the audio interface, add a track and press Record take.",
             free >= 0 ? "Starts on socket " + String (free + 1) + ". Another? Choose it next." : String ("No socket is free now: choose one next."), ownTrackButton);
        way (bandCard, pt::Icon::band, "With the band", "Add each player on the Stage. Then one press records everyone.", "Each player gets a mix and a phone.", goStageButton);
    }
    layoutOf (sentence, sentenceFont(), pt::text2, sentenceArea.getWidth()).draw (g, sentenceArea.toFloat());

    for (int i = 0; i < (int) cards.size(); ++i)
    {
        const auto& c = cards[(size_t) i];
        const auto box = c.area.toFloat();
        g.setColour (pt::bg3);
        g.fillRoundedRectangle (box, pt::cornerCard);
        {
            Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (c.area.withHeight (3));
            g.setColour (c.colour);
            g.fillRoundedRectangle (box, pt::cornerCard);
        }

        const auto circle = Rectangle<float> (40.0f, 40.0f).withCentre ({ box.getCentreX(), box.getY() + 38.0f });
        g.setColour (pt::bg1);
        g.fillEllipse (circle);
        pt::drawIcon (g, c.icon, circle.reduced (10.0f), c.colour, 1.7f);

        pt::drawLabel (g, c.player, c.area.withY (c.area.getY() + 66).withHeight (20).reduced (8, 0), pt::text1, Justification::centred,
                       pt::font (14.0f, ui::Weight::bold).withExtraKerningFactor (0.10f));

        const auto line = c.instrument;
        const auto lineFont = pt::font (13.0f);
        const auto lineWidth = jmin (c.area.getWidth() - 30, widthOf (lineFont, line) + 2);
        auto lineArea = Rectangle<int> (c.area.getCentreX() - (lineWidth + 12) / 2, c.area.getY() + 90, lineWidth + 12, 20);
        g.setColour (c.problem ? pt::warn : pt::ok);
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) lineArea.getX() + 3.5f, (float) lineArea.getCentreY() }));
        g.setColour (pt::text2);
        g.setFont (lineFont);
        g.drawFittedText (line, lineArea.withTrimmedLeft (12), Justification::centredLeft, 1, 0.85f);

        if (c.problem)
        {
            g.setColour (pt::warn);
            g.setFont (rowFont());
            g.drawFittedText (c.why, c.area.withY (c.area.getY() + 112).withHeight (22).reduced (8, 0), Justification::centred, 1, 0.85f);
            g.setColour (overLink == i ? pt::text1 : pt::text2);
            g.setFont (rowFont());
            g.drawText ("Fix on the Stage", c.link, Justification::centred, false);
            g.fillRect (c.link.getX() + 2, c.link.getBottom() - 3, c.link.getWidth() - 4, 1);
        }
        else
        {
            g.setColour (pt::text3);
            g.setFont (rowFont());
            g.drawText (c.kept, c.area.withY (c.area.getY() + 112).withHeight (22), Justification::centred, false);
        }
    }

    if (! tempoArea.isEmpty())   // the tempo, as a reading: it is changed in the counter at the top
    {
        g.setColour (pt::bg3);
        g.fillRoundedRectangle (tempoArea.toFloat(), pt::cornerControl);
        g.setColour (pt::text1);
        g.setFont (pt::font (14.0f, ui::Weight::medium));
        g.drawText (String (roundToInt (a.project.bpm())) + " BPM", tempoArea, Justification::centred, false);
    }
}

void StudioEmpty::paintOverChildren (Graphics&)
{
}

void StudioEmpty::mouseMove (const MouseEvent& e)
{
    auto now = -1;

    for (int i = 0; i < (int) cards.size(); ++i)
        if (cards[(size_t) i].link.contains (e.getPosition()))
            now = i;

    setMouseCursor (now >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);

    if (std::exchange (overLink, now) != now)
        repaint();

    if (now >= 0)
        ui::setHelp (*this, "Fix on the Stage", cards[(size_t) now].player + "'s tab on the Stage, where what is missing is chosen");
    else if (tempoArea.contains (e.getPosition()))
        ui::setHelp (*this, "Tempo", "Drag the tempo in the counter at the top to change it");
    else
        ui::setHelp (*this, {}, {});
}

void StudioEmpty::mouseExit (const MouseEvent&)
{
    if (std::exchange (overLink, -1) != -1)
        repaint();
}

void StudioEmpty::mouseUp (const MouseEvent& e)
{
    for (const auto& c : cards)
        if (c.link.contains (e.getPosition()) && c.link.contains (e.getMouseDownPosition()))
            if (auto* view = findParentComponentOfClass<StudioView>(); view != nullptr && view->onOpenOnStage != nullptr)
                return view->onOpenOnStage (c.memberId);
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

    Array<var> shownCards;

    for (const auto& c : cards)
    {
        auto* o = new DynamicObject();
        o->setProperty ("member", c.memberId);
        o->setProperty ("player", c.player);
        o->setProperty ("instrument", c.instrument);
        o->setProperty ("kept", c.problem ? String() : c.kept);
        o->setProperty ("why", c.why);
        const auto r = c.area + getPosition();
        o->setProperty ("rect", Array<var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() });
        const auto l = c.link + getPosition();
        o->setProperty ("fixRect", c.problem ? var (Array<var> { l.getX(), l.getY(), l.getWidth(), l.getHeight() }) : var());
        shownCards.add (var (o));
    }

    into.setProperty ("cards", shownCards);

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
    into.setProperty ("clickRect", inView (clickButton));
    into.setProperty ("countInRect", inView (countInButton));
    into.setProperty ("countIn", countInButton.label);
    into.setProperty ("newAudioTrackRect", inView (ownTrackButton));
    into.setProperty ("goStageRect", inView (goStageButton));
    into.setProperty ("ways", nobody ? var (Array<var> { "On your own", "With the band" }) : var());
}
}
