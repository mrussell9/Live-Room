#include "DrumNotesPanel.h"
#include "DrumNotes.h"
#include "MainComponent.h"
#include "PluginParameters.h"

//==============================================================================
/** One way of hitting the drum: its name, the notes that play it, and Learn / Learn choke / Clear. */
class DrumNotesPanel::PadRow final : public Component
{
public:
    PadRow (DrumNotesPanel& p, int b, const superior::Articulation& a, bool chokes)
        : owner (p), box (b), pad (a.pad), control (a.isControl()), buttonsWidth (control ? 0 : chokes ? 290 : 172)
    {
        name.setText (a.label, dontSendNotification);
        name.setFont (ui::strong());
        name.setColour (Label::textColourId, control ? ui::dimText : ui::text);

        StringArray words;

        if (control)
            words.add ("Follows a pedal or sensor (" + a.controllers.joinIntoString (", ") + ")");
        else
            for (const auto n : a.notes)   // (kept whole when the list wraps)
                words.add (drumnotes::noteName (n).replace (" ", String::charToString ((juce_wchar) 0x00a0)));

        notes.setText (words.isEmpty() ? String ("No note") : words.joinIntoString ("   "), dontSendNotification);
        notes.setFont (ui::body());
        notes.setMinimumHorizontalScale (1.0f);   // long lists wrap onto more lines rather than squeeze
        notes.setJustificationType (Justification::centredLeft);
        notes.setColour (Label::textColourId, a.notes.isEmpty() || control ? ui::dimText : ui::text);

        for (auto* c : std::initializer_list<Component*> { &name, &notes })
            addAndMakeVisible (c);

        if (! control)
        {
            addAndMakeVisible (learn);
            addAndMakeVisible (clear);
            learn.setTooltip ("Then hit this pad on the kit: the note it sends will play " + a.label);
            clear.setTooltip ("Take every note away from " + a.label);
            ui::setStyle (clear, "ghost");
            clear.setEnabled (! a.notes.isEmpty());
            learn.onClick = [this] { owner.learnPad == pad && owner.learnBox == box && ! owner.learnChoke ? owner.stopLearning() : owner.startLearning (box, pad, false); };
            clear.onClick = [this]
            {
                // later, not now: clearing redraws the rows, this one included
                MessageManager::callAsync ([safe = Component::SafePointer<DrumNotesPanel> (&owner), thisBox = box, thisPad = pad]
                                           { if (safe != nullptr) safe->clearPad (thisBox, thisPad); });
            };

            if (chokes)
            {
                addAndMakeVisible (choke);
                choke.setTooltip ("Then grab the cymbal on the kit: the note its choke comes on will play " + a.label);
                choke.onClick = [this] { owner.learnPad == pad && owner.learnBox == box && owner.learnChoke ? owner.stopLearning() : owner.startLearning (box, pad, true); };
            }
        }

        refresh();
    }

    /** How tall the row needs to be at this width, for its notes to wrap. */
    int heightFor (int width) const
    {
        const auto textWidth = (float) jmax (80, width - 20 - (control ? 0 : buttonsWidth) - nameWidth - 8);
        AttributedString text;
        text.append (notes.getText(), ui::body());
        TextLayout layout;
        layout.createLayout (text, textWidth);
        return jmax (46, (int) std::ceil (layout.getHeight()) + 20);
    }

    void refresh()
    {
        const auto mine = owner.learnBox == box && owner.learnPad == pad;
        learn.setButtonText (mine && ! owner.learnChoke ? "Hit the pad..." : "Learn");
        choke.setButtonText (mine && owner.learnChoke ? "Grab the cymbal..." : "Learn choke");
        ui::setStyle (learn, mine && ! owner.learnChoke ? "primary" : "");
        ui::setStyle (choke, mine && owner.learnChoke ? "primary" : "");
        learn.repaint();
        choke.repaint();
        repaint();
    }

    void paint (Graphics& g) override
    {
        if (owner.learnBox == box && owner.learnPad == pad)
        {
            g.setColour (ui::accent.withAlpha (0.12f));
            g.fillRoundedRectangle (getLocalBounds().toFloat(), ui::corner);
        }

        g.setColour (ui::line);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 0);
        auto buttons = area.removeFromRight (control ? 0 : buttonsWidth).withSizeKeepingCentre (control ? 0 : buttonsWidth, ui::controlHeight);
        clear.setBounds (buttons.removeFromRight (56));
        buttons.removeFromRight (6);
        if (choke.isVisible())
        {
            choke.setBounds (buttons.removeFromRight (120));
            buttons.removeFromRight (6);
        }

        learn.setBounds (buttons.removeFromRight (buttons.getWidth()));
        name.setBounds (area.removeFromLeft (nameWidth));
        notes.setBounds (area.withTrimmedRight (8));
    }

    static constexpr int nameWidth = 120;
    DrumNotesPanel& owner;
    const int box;
    const String pad;
    const bool control;
    const int buttonsWidth;
    Label name, notes;
    TextButton learn { "Learn" }, choke { "Learn choke" }, clear { "Clear" };
};

//==============================================================================
DrumNotesPanel::DrumNotesPanel (Engine& e, int id) : engine (e), memberId (id)
{
    for (auto* c : std::initializer_list<Component*> { &titleLabel, &presetLabel, &pieces, &rowsView, &statusLabel, &heardLabel, &hintLabel })
        addAndMakeVisible (c);

    titleLabel.setFont (ui::title());
    titleLabel.setColour (Label::textColourId, ui::text);
    presetLabel.setFont (ui::small());
    presetLabel.setColour (Label::textColourId, ui::dimText);
    statusLabel.setFont (ui::body());
    statusLabel.setMinimumHorizontalScale (1.0f);
    heardLabel.setFont (ui::body());
    heardLabel.setColour (Label::textColourId, ui::dimText);
    hintLabel.setFont (ui::small());
    hintLabel.setColour (Label::textColourId, ui::dimText);
    hintLabel.setText ("Pick a drum, press Learn beside the way of hitting it, then hit that pad. For a cymbal choke, press "
                       "Learn choke and grab the cymbal. Each change is saved straight away (the drums can stop for a moment).",
                       dontSendNotification);
    hintLabel.setMinimumHorizontalScale (1.0f);

    pieces.setRowHeight (34);
    pieces.setColour (ListBox::backgroundColourId, ui::well);
    pieces.setOutlineThickness (0);
    rowsView.setViewedComponent (&rowsHolder, false);
    rowsView.setScrollBarsShown (true, false);

    seenUpTo = engine.drumHits.total();
    reload (true);
    setWantsKeyboardFocus (true);
    setSize (860, 560);
    startTimerHz (30);
}

DrumNotesPanel::~DrumNotesPanel()
{
    rows.clear();
}

Member* DrumNotesPanel::member() const
{
    auto* m = engine.find (memberId);
    return m != nullptr && m->processor() != nullptr && isSuperior (*m) ? m : nullptr;
}

bool DrumNotesPanel::canChoke (const superior::Piece& piece)
{
    // what can be grabbed to stop it: the cymbals and rides, not the drums or the hi-hat (its pedal does that)
    const auto kind = piece.kind.toLowerCase();
    return ! (kind.contains ("kick") || kind.contains ("snare") || kind.contains ("tom") || kind.contains ("hi-hat") || kind.contains ("hihat"));
}

void DrumNotesPanel::paint (Graphics& g)
{
    g.fillAll (ui::panel);
}

void DrumNotesPanel::resized()
{
    auto area = getLocalBounds().reduced (16);
    auto top = area.removeFromTop (24);
    titleLabel.setBounds (top.removeFromLeft (top.getWidth() / 2));
    presetLabel.setBounds (top);
    presetLabel.setJustificationType (Justification::centredRight);
    area.removeFromTop (10);

    hintLabel.setBounds (area.removeFromBottom (32));
    heardLabel.setBounds (area.removeFromBottom (22));
    statusLabel.setBounds (area.removeFromBottom (24));
    area.removeFromBottom (8);

    pieces.setBounds (area.removeFromLeft (190));
    area.removeFromLeft (12);
    rowsView.setBounds (area);

    const auto width = rowsView.getMaximumVisibleWidth();
    auto y = 0;

    for (auto* row : rows)
    {
        const auto height = row->heightFor (width);
        row->setBounds (0, y, width, height);
        y += height;
    }

    rowsHolder.setSize (width, y);
}

bool DrumNotesPanel::keyPressed (const KeyPress& key)
{
    if (key == KeyPress::escapeKey && learnBox >= 0)
    {
        stopLearning();
        setStatus ("Stopped listening.");
        return true;
    }

    return false;
}

//==============================================================================
int DrumNotesPanel::getNumRows()   { return boxes.size(); }

void DrumNotesPanel::paintListBoxItem (int row, Graphics& g, int width, int height, bool selected)
{
    for (const auto& piece : kit.pieces)
        if (piece.box == boxes[row])
        {
            if (selected)
            {
                g.setColour (ui::control);
                g.fillRect (0, 0, width, height);
                g.setColour (ui::accent);
                g.fillRect (0, 0, 3, height);
            }

            g.setColour (ui::text);
            g.setFont (ui::strong());
            g.drawText (piece.label, 12, 2, width - 16, height / 2, Justification::bottomLeft);
            g.setColour (ui::dimText);
            g.setFont (ui::small());
            g.drawText (piece.name.isNotEmpty() ? piece.name : piece.kind, 12, height / 2, width - 16, height / 2 - 2, Justification::topLeft);
        }
}

void DrumNotesPanel::selectedRowsChanged (int lastRowSelected)
{
    if (! isPositiveAndBelow (lastRowSelected, boxes.size()) || boxes[lastRowSelected] == selectedBox)
        return;

    selectedBox = boxes[lastRowSelected];
    showPiece();
}

//==============================================================================
void DrumNotesPanel::reload (bool force)
{
    lastRead = Time::getMillisecondCounter();
    auto* m = member();

    if (m == nullptr)
    {
        titleLabel.setText ("Drum Notes", dontSendNotification);
        kit = {};
        maps.clear();
        boxes.clear();
        rows.clear();
        pieces.updateContent();
        setStatus ("This member is no longer playing Superior Drummer.", true);
        stopLearning();
        return;
    }

    const auto text = superior::read (*m->processor());
    engine.drumSettingsSeen (*m, text);   // (the hi-hat's notes, for a drummer whose hits follow the pedal)
    auto newKit = superior::describe (text);
    auto newMaps = superior::mapping (text);

    // only redraw when something that is shown has changed (the plugin can be edited by hand too)
    String shape = newKit.preset;

    for (const auto& map : newMaps)
        for (const auto& a : map.pads)
        {
            shape << map.box << a.pad;

            for (const auto n : a.notes)
                shape << "," << n;
        }

    for (const auto& piece : newKit.pieces)
        shape << piece.box << piece.label << (int) piece.empty;

    if (! force && shape == shown)
        return;

    shown = shape;
    kit = std::move (newKit);
    maps = std::move (newMaps);
    titleLabel.setText ("Drum Notes: " + m->name, dontSendNotification);
    presetLabel.setText (kit.preset.isNotEmpty() ? "Kit: " + kit.preset + (kit.altered ? " (changed)" : "") : String(), dontSendNotification);

    boxes.clear();

    for (const auto& map : maps)
        for (const auto& piece : kit.pieces)
            if (piece.box == map.box && ! piece.empty && ! map.pads.isEmpty())
                boxes.add (map.box);

    if (! boxes.contains (selectedBox))
        selectedBox = boxes.isEmpty() ? -1 : boxes.getFirst();

    pieces.updateContent();
    pieces.selectRow (boxes.indexOf (selectedBox), true, true);
    pieces.repaint();
    showPiece();

    if (! kit.valid)
        setStatus ("Live Room could not read this kit's notes from Superior Drummer.", true);
}

void DrumNotesPanel::showPiece()
{
    rows.clear();
    const superior::Piece* piece = nullptr;

    for (const auto& p : kit.pieces)
        if (p.box == selectedBox)
            piece = &p;

    for (const auto& map : maps)
        if (map.box == selectedBox && piece != nullptr)
        {
            // the plugin lists them back to front: the plain hit comes last. Those played by a note first, then controls, then the rest.
            Array<const superior::Articulation*> played, controls, bare;

            for (int k = map.pads.size(); --k >= 0;)
            {
                const auto& a = map.pads.getReference (k);
                (a.isControl() ? controls : a.notes.isEmpty() ? bare : played).add (&a);
            }

            for (const auto* list : { &played, &controls, &bare })
                for (const auto* a : *list)
                    rowsHolder.addAndMakeVisible (rows.add (new PadRow (*this, map.box, *a, canChoke (*piece))));
        }

    resized();
}

//==============================================================================
void DrumNotesPanel::startLearning (int box, const String& pad, bool choke)
{
    learnBox = box;
    learnPad = pad;
    learnChoke = choke;
    learnAfter = engine.drumHits.total();   // only a hit that arrives after this counts

    for (auto* r : rows)
        r->refresh();

    String label;

    for (const auto& map : maps)
        for (const auto& a : map.pads)
            if (map.box == box && a.pad == pad)
                label = a.label;

    setStatus (choke ? "Listening: grab the cymbal now to learn the choke for " + label + ". Esc to stop."
                     : "Listening: hit the pad now to learn " + label + ". Esc to stop.");
    grabKeyboardFocus();
}

void DrumNotesPanel::startLearningFirst (bool choke)
{
    for (const auto& map : maps)
        for (const auto& piece : kit.pieces)
            if (piece.box == map.box && ! piece.empty && (! choke || canChoke (piece)))
                for (const auto& a : map.pads)
                    if (! a.isControl())
                    {
                        selectedBox = map.box;
                        pieces.selectRow (boxes.indexOf (selectedBox));
                        showPiece();
                        startLearning (map.box, a.pad, choke);
                        return;
                    }
}

void DrumNotesPanel::stopLearning()
{
    learnBox = -1;
    learnPad.clear();

    for (auto* r : rows)
        r->refresh();
}

void DrumNotesPanel::heard (const DrumHits::Hit& hit)
{
    const auto say = [this, hit]
    {
        const auto plays = whoPlays (hit.note);
        heardLabel.setText ("Last heard: " + String (hit.choke ? "choke" : "hit") + " on note " + drumnotes::noteName (hit.note)
                              + (hit.choke ? "" : ", velocity " + String (hit.velocity))
                              + (plays.isNotEmpty() ? "  (plays " + plays + ")" : "  (plays nothing in this kit)"),
                            dontSendNotification);
    };

    say();

    if (learnBox < 0 || hit.number <= learnAfter || hit.choke != learnChoke)
        return;

    auto* m = member();
    const auto box = learnBox;
    const auto pad = learnPad;
    const auto choke = learnChoke;
    stopLearning();

    if (m == nullptr)
        return;

    setStatus ("Saving...");
    statusLabel.repaint();
    const auto result = drumnotes::learn (engine, *m, box, pad, hit.note, choke);
    setStatus (result.message, ! result.ok);
    reload (true);
    say();   // what it plays now
}

void DrumNotesPanel::clearPad (int box, const String& pad)
{
    stopLearning();

    if (auto* m = member())
    {
        const auto result = drumnotes::setNotes (engine, *m, box, pad, {}, false);
        setStatus (result.ok ? String ("Cleared.") : result.message, ! result.ok);
        reload (true);
    }
}

String DrumNotesPanel::whoPlays (int note) const
{
    for (const auto& map : maps)
        for (const auto& a : map.pads)
            if (a.notes.contains (note))
                for (const auto& piece : kit.pieces)
                    if (piece.box == map.box)
                        return piece.label + ": " + a.label;

    return {};
}

void DrumNotesPanel::setStatus (const String& text, bool problem)
{
    statusLabel.setText (text, dontSendNotification);
    statusLabel.setColour (Label::textColourId, problem ? ui::red : learnBox >= 0 ? ui::accent : ui::text);
}

void DrumNotesPanel::timerCallback()
{
    for (const auto& hit : engine.drumHits.since (seenUpTo))
    {
        seenUpTo = jmax (seenUpTo, hit.number);
        heard (hit);
    }

    seenUpTo = jmax (seenUpTo, engine.drumHits.total());

    // keeps up with changes made elsewhere (the phone, or the plugin's own window), but not while listening
    if (learnBox < 0 && Time::getMillisecondCounter() - lastRead > 3000)
        reload (false);
}
