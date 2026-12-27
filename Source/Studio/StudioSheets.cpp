#include "StudioSheets.h"
#include "StudioView.h"

namespace studio
{
void paintCard (Graphics& g, Rectangle<int> bounds)
{
    // a sheet (Design/06-studio-lower.md section 6) in the Stage's look (2026-12-17): its panel, an 8 px corner and a line round it
    g.setColour (pt::bg3);
    g.fillRoundedRectangle (bounds.toFloat(), pt::cornerCard);
    g.setColour (pt::line2);
    g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), pt::cornerCard, 1.0f);
}

/** A sheet's title and its captions in the Stage's type: upper case, spaced. */
Font sheetTitleFont()   { return pt::font (15.0f, ui::Weight::bold).withExtraKerningFactor (0.08f); }
void drawSheetCaption (Graphics& g, const String& text, Rectangle<int> area, Justification j = Justification::centredLeft)
{
    pt::drawLabel (g, text, area, pt::text3, j, pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));
}

namespace
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");
constexpr int pad = 20, labelWidth = 74, rowGap = 12;

String clock (double seconds)
{
    const auto whole = (int64) jmax (0.0, seconds);
    return String (whole / 60) + ":" + String (whole % 60).paddedLeft ('0', 2);
}

void drawTitle (Graphics& g, const String& title, Rectangle<int> area)
{
    pt::drawLabel (g, title, area, pt::text1, Justification::centredLeft, sheetTitleFont());
}

void drawRowLabel (Graphics& g, const String& label, Rectangle<int> row)
{
    g.setColour (pt::text3);
    g.setFont (ui::body());
    g.drawText (label, row.withWidth (labelWidth).withHeight (ui::controlHeight), Justification::centredLeft, false);
}

/** A refusal or failure under the thing it is about: a red dot and the words. */
void drawProblem (Graphics& g, const String& text, Rectangle<int> area)
{
    g.setColour (pt::rec);
    g.fillEllipse ((float) area.getX(), (float) area.getY() + 5.0f, 6.0f, 6.0f);
    g.setColour (ui::dangerText);
    g.setFont (ui::body());
    g.drawFittedText (text, area.withTrimmedLeft (12), Justification::topLeft, 3, 1.0f);
}

/** For a test copy only: what a sheet shows, and where its buttons are in the view, in <LIVEROOM_STUDIO_TEST>/sheet.json. */
void writeForTest (const Component& card, DynamicObject* o, std::initializer_list<const Button*> buttons)
{
    std::unique_ptr<DynamicObject> owned (o);
    static const auto folder = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_TEST", {});
    auto* view = card.findParentComponentOfClass<StudioView>();

    if (folder.isEmpty() || view == nullptr)
        return;

    Array<var> list;
    for (const auto* b : buttons)
    {
        auto* d = new DynamicObject();
        const auto r = view->getLocalArea (&card, b->getBounds());
        d->setProperty ("text", b->getButtonText());
        d->setProperty ("visible", b->isVisible());
        d->setProperty ("enabled", b->isEnabled());
        d->setProperty ("on", b->getToggleState());
        d->setProperty ("rect", Array<var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() });
        list.add (var (d));
    }

    owned->setProperty ("buttons", list);
    owned->setProperty ("bounds", view->getLocalArea (&card, card.getLocalBounds()).toString());
    File (folder).getChildFile ("sheet.json").replaceWithText (JSON::toString (var (owned.release())));
}

//==============================================================================
/** EXPORT (06 section 6.1): only what is built. Make: the mix, always, and a file for each track if wanted. Range:
    the whole song or the loop range. Save in. States: setting up, nothing to export, exporting (bar, percent,
    Stop), done (what was written, Show in Finder, Export again, Done), could not start. Return exports, Escape
    cancels. Left out until built: stems without the mix, file type, normalise, tail, name, "will write". */
class ExportCard final : public Component
{
public:
    ExportCard (Arrange& arrange, std::function<void()> closeIt)  : a (arrange), close (std::move (closeIt))
    {
        for (auto* c : std::initializer_list<Component*> { &mixButton, &stemsButton, &wholeButton, &loopButton, &chooseButton, &cancelButton, &exportButton, &revealButton })
            addAndMakeVisible (c);

        // a song with a backing song (U8): the row Backing song, ticked by default
        for (const auto& import : a.project.imports())
            if (a.project.originalOf (import).isValid())
            {
                backingName = import.getProperty (ids::name).toString();
                break;
            }

        addChildComponent (backingButton);
        backingButton.setVisible (backingName.isNotEmpty());
        backingButton.setToggleState (true, dontSendNotification);
        ui::setHelp (backingButton, "Include the backing song", backingName + " plays in the exported mix. Untick for the band alone");

        mixButton.setToggleState (true, dontSendNotification);
        mixButton.setClickingTogglesState (false);   // (always made: ticked, and a click changes nothing)
        ui::setHelp (mixButton, "The stereo mix", "The song as it plays in the Main mix. Always made");
        ui::setHelp (stemsButton, "A file for each track", "As well as the mix, one file for each track, each as it sounds in the mix");
        stemsButton.onClick = [this] { refresh(); };

        ui::setStyle (wholeButton, "pill");
        ui::setStyle (loopButton, "pill");
        ui::setStyle (chooseButton, "ghost");
        ui::setStyle (cancelButton, "ghost");
        ui::setStyle (revealButton, "ghost");
        ui::setStyle (exportButton, "primary");

        wholeButton.setRadioGroupId (1);
        loopButton.setRadioGroupId (1);
        wholeButton.setClickingTogglesState (true);
        loopButton.setClickingTogglesState (true);
        wholeButton.setToggleState (true, dontSendNotification);
        wholeButton.onClick = [this] { refresh(); };
        loopButton.onClick = [this] { refresh(); };
        ui::setHelp (wholeButton, "Whole song", "From the start to the end of the last clip");

        // somewhere a person will look: Music > Live Room > the song (Studio::exportsFolder; a test copy's own folder)
        folder = a.daw.exportsFolder();

        chooseButton.onClick = [this]
        {
            chooser = std::make_unique<FileChooser> ("Export into this folder", folder.exists() ? folder : folder.getParentDirectory());
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [safe = SafePointer<ExportCard> (this)] (const FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult() != File())
                {
                    safe->folder = fc.getResult();
                    safe->refresh();
                }
            });
        };
        ui::setHelp (chooseButton, "Choose...", "Another folder to save the files in");

        cancelButton.onClick = [this]
        {
            if (exporting)   stopRequested = true;   // the next report of progress stops it
            else             close();
        };

        exportButton.onClick = [this] { start(); };
        revealButton.onClick = [this] { folder.revealToUser(); };
        ui::setHelp (revealButton, "Show in Finder", "The folder the files were written to");
        setWantsKeyboardFocus (true);
        setSize (520, backingName.isNotEmpty() ? 336 : 280);
        refresh();
    }

    ~ExportCard() override
    {
        stopRequested = true;
    }

    void parentHierarchyChanged() override
    {
        if (isShowing())
            grabKeyboardFocus();

        refresh();
    }

    bool keyPressed (const KeyPress& key) override
    {
        if (key == KeyPress::returnKey)   { if (exportButton.isEnabled()) exportButton.triggerClick(); return true; }
        if (key == KeyPress::escapeKey)   { cancelButton.triggerClick(); return true; }
        return false;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (pad);
        titleArea = area.removeFromTop (24);
        area.removeFromTop (14);

        makeRow = area.removeFromTop (ui::controlHeight);
        auto row = makeRow.withTrimmedLeft (labelWidth);
        mixButton.setBounds (row.removeFromLeft (150));
        stemsButton.setBounds (row.removeFromLeft (200));
        area.removeFromTop (rowGap);

        rangeRow = area.removeFromTop (ui::controlHeight);
        row = rangeRow.withTrimmedLeft (labelWidth);
        wholeButton.setBounds (row.removeFromLeft (104));
        row.removeFromLeft (ui::gap);
        loopButton.setBounds (row.removeFromLeft (104));
        rangeArea = area.removeFromTop (22).withTrimmedLeft (labelWidth);
        area.removeFromTop (rowGap - 4);

        backingRow = backingArea = {};

        if (backingName.isNotEmpty())
        {
            backingRow = area.removeFromTop (ui::controlHeight);
            backingButton.setBounds (backingRow.withTrimmedLeft (labelWidth).withWidth (200));
            backingArea = area.removeFromTop (22).withTrimmedLeft (labelWidth + 24);
            area.removeFromTop (rowGap - 4);
        }

        saveRow = area.removeFromTop (ui::controlHeight);
        row = saveRow.withTrimmedLeft (labelWidth);
        chooseButton.setBounds (row.removeFromRight (90));
        row.removeFromRight (ui::gap);
        folderArea = row;

        auto buttons = getLocalBounds().reduced (pad).removeFromBottom (ui::controlHeight);
        exportButton.setBounds (buttons.removeFromRight (exportButton.getButtonText() == "Export again" ? 116 : 92));
        buttons.removeFromRight (ui::gap);
        cancelButton.setBounds (buttons.removeFromRight (84));
        revealButton.setBounds (buttons.removeFromLeft (124));
        messageArea = { pad + labelWidth, folderArea.getBottom() + 14, getWidth() - 2 * pad - labelWidth, buttons.getY() - folderArea.getBottom() - 22 };
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        drawTitle (g, "Export", titleArea);
        drawRowLabel (g, "Make", makeRow);
        drawRowLabel (g, "Range", rangeRow);
        drawRowLabel (g, "Save in", saveRow);

        if (! backingRow.isEmpty())
        {
            drawRowLabel (g, "Backing", backingRow);
            auto right = backingRow.withTrimmedLeft (backingButton.getRight() + 8);
            g.setColour (pt::text3);
            g.setFont (ui::body());
            g.drawText (backingName, right, Justification::centredLeft, true);
            g.drawText ("Someone else's recording: for your own use.", backingArea, Justification::centredLeft, true);
        }

        g.setColour (pt::text3);
        g.setFont (ui::body());
        g.drawText (rangeWords(), rangeArea, Justification::centredLeft, true);

        g.setColour (pt::bg0);
        g.fillRect (folderArea);
        g.setColour (pt::line);
        g.drawRect (folderArea, 1);
        g.setColour (pt::text1);
        g.setFont (ui::body());
        g.drawText (shortPath(), folderArea.reduced (8, 0), Justification::centredLeft, false);

        if (exporting)
        {
            auto bar = messageArea.withHeight (6).toFloat();
            g.setColour (pt::bg0);
            g.fillRect (bar);
            g.setColour (pt::text1);
            g.fillRect (bar.withWidth (jmax (2.0f, bar.getWidth() * (float) progress)));
            g.setColour (pt::text2);
            g.setFont (ui::body());
            g.drawText ("Exporting" + String (stemsButton.getToggleState() ? " the mix and each track" : " the mix") + dot + String (roundToInt (progress * 100.0)) + "%",
                        messageArea.withTrimmedTop (12).withHeight (18), Justification::centredLeft, true);
        }
        else if (result.isNotEmpty() && succeeded)
        {
            g.setColour (pt::text1);
            g.setFont (ui::body());
            g.drawFittedText (result, messageArea, Justification::topLeft, 3, 1.0f);
        }
        else if (result.isNotEmpty())
        {
            drawProblem (g, result, messageArea);
        }
    }

    // (for the off-screen pictures: each state as it is drawn)
    void showState (int state)
    {
        exporting = state == 1;
        progress = 0.42;
        succeeded = state == 2;
        result = state == 2 ? String::fromUTF8 ("Saved Verse idea.wav in Music \xe2\x80\xba Live Room \xe2\x80\xba Verse idea, with 6 tracks, each as its own file.")
               : state == 3 ? String ("Stop recording first.") : String();
        refresh();
    }

    std::pair<int64, int64> chosenRange() const
    {
        if (loopButton.getToggleState())
            return a.loopShown();

        return { 0, a.project.length() };
    }

private:
    String rangeWords() const
    {
        const auto range = chosenRange();
        return range.second > range.first
                   ? "Bar " + a.project.barsBeats (range.first) + " to " + a.project.barsBeats (range.second) + dot
                         + clock ((double) (range.second - range.first) / a.rate()) + " long"
                   : String ("There is nothing on the timeline to export yet");
    }

    /** A folder as a person names it: from their home on, "Music › Live Room › Verse idea". */
    static String folderWords (const File& f)
    {
        const auto home = File::getSpecialLocation (File::userHomeDirectory);
        auto path = f.isAChildOf (home) ? f.getRelativePathFrom (home) : f.getFullPathName().trimCharactersAtStart ("/");
        return path.replace ("/", String::fromUTF8 (" \xe2\x80\xba "));
    }

    String shortPath() const
    {
        // too long to fit: lose folders from the front, so the end is always readable
        auto path = folder.getFullPathName().replace (File::getSpecialLocation (File::userHomeDirectory).getFullPathName(), "~");

        while (GlyphArrangement::getStringWidth (ui::body(), path) > (float) folderArea.getWidth() - 20.0f && path.substring (2).containsChar ('/'))
            path = String::fromUTF8 ("\xe2\x80\xa6") + path.substring (2).fromFirstOccurrenceOf ("/", true, false);

        return path;
    }

    void start()
    {
        const auto range = chosenRange();

        if (range.second <= range.first)
            return;

        stopRequested = false;
        progress = 0.0;
        result.clear();
        const SafePointer<ExportCard> safe (this);

        exporting = a.daw.exportMix (folder, range.first, range.second, stemsButton.getToggleState(),
            [safe] (double done)
            {
                if (safe == nullptr)
                    return false;   // the sheet was closed: stop

                safe->progress = done;
                safe->repaint (safe->messageArea);
                return ! safe->stopRequested;
            },
            [safe] (bool ok, String text)
            {
                if (safe == nullptr)
                    return;

                safe->exporting = false;
                safe->succeeded = ok;
                safe->result = text.upToFirstOccurrenceOf (" (getting the plugins", false, false);   // (the timings after it are for developers)

                if (ok)   // the engine lists every file ("Exported Song.wav, Guitar.wav"): the mix by name, where, and how many more
                {
                    const auto names = StringArray::fromTokens (safe->result.fromFirstOccurrenceOf ("Exported ", false, false), ",", {});
                    const auto mix = names[0].trim();
                    const auto files = names.size();
                    safe->result = "Saved " + (mix.isNotEmpty() ? mix : String ("the mix")) + " in " + folderWords (safe->folder)
                                 + (files > 1 ? ", with " + String (files - 1) + (files == 2 ? " track" : " tracks, each as its own file") : String()) + ".";
                }

                safe->refresh();
            }, ! backingButton.isVisible() || backingButton.getToggleState());

        if (! exporting)
        {
            succeeded = false;
            result = a.daw.isRecording() ? "Stop recording first."
                                         : "Couldn't start the export. Check that the audio device is on and running at the song's sample rate, "
                                           "and that the folder can be written to.";
        }

        refresh();
    }

    void refresh()
    {
        const auto loop = a.loopShown();
        const auto hasLoop = loop.second > loop.first;
        const auto done = result.isNotEmpty() && succeeded;

        if (! hasLoop && loopButton.getToggleState())
            wholeButton.setToggleState (true, dontSendNotification);

        for (auto* c : std::initializer_list<Component*> { &mixButton, &wholeButton, &stemsButton, &chooseButton, &backingButton })
            c->setEnabled (! exporting);

        loopButton.setEnabled (! exporting && hasLoop);
        ui::setHelp (loopButton, "Loop range", hasLoop ? "Only what lies inside the loop range" : "There is no loop range: drag in the ruler to set one");
        exportButton.setEnabled (! exporting && chosenRange().second > chosenRange().first);
        ui::setHelp (exportButton, "Export", exportButton.isEnabled() ? "Writes the files. Return" : "There is nothing on the timeline to export yet");
        cancelButton.setButtonText (exporting ? "Stop" : done ? "Done" : "Cancel");
        exportButton.setButtonText (done ? "Export again" : "Export");
        revealButton.setVisible (! exporting && done);
        resized();
        repaint();
        describeForTest();
    }

    void moved() override   { describeForTest(); }   // (placed by the view after it is made)

    void describeForTest()
    {
        const auto done = result.isNotEmpty() && succeeded;
        auto* o = new DynamicObject();
        o->setProperty ("sheet", "export");
        o->setProperty ("state", exporting ? "exporting" : done ? "done" : result.isNotEmpty() ? "failed"
                                 : chosenRange().second > chosenRange().first ? "setting up" : "nothing to export");
        o->setProperty ("range", rangeWords());
        o->setProperty ("folder", folder.getFullPathName());
        o->setProperty ("result", result);
        writeForTest (*this, o, { &mixButton, &stemsButton, &wholeButton, &loopButton, &chooseButton, &cancelButton, &exportButton, &revealButton, &backingButton });
    }

    Arrange& a;
    ToggleButton backingButton { "Include the backing song" };
    String backingName;
    Rectangle<int> backingRow, backingArea;
    std::function<void()> close;
    ToggleButton mixButton { "The stereo mix" }, stemsButton { "A file for each track" };
    TextButton wholeButton { "Whole song" }, loopButton { "Loop range" };
    TextButton chooseButton { "Choose..." }, cancelButton { "Cancel" }, exportButton { "Export" }, revealButton { "Show in Finder" };
    std::unique_ptr<FileChooser> chooser;
    File folder;
    Rectangle<int> titleArea, makeRow, rangeRow, rangeArea, saveRow, folderArea, messageArea;
    bool exporting = false, stopRequested = false, succeeded = false;
    double progress = 0.0;
    String result;
};

//==============================================================================
/** THE NAME DIALOG (06 section 6.2): one field, Cancel and a named button. A refused name: the reason under the
    field with a red dot, and the dialog stays open. The explanation is the field's help text. */
class NameCard final : public Component
{
public:
    NameCard (const String& titleText, const String& explanationText, const String& initialText, const String& okText,
              std::function<String (const String&)> acceptIt, std::function<void()> closeIt)
        : title (titleText), accept (std::move (acceptIt)), close (std::move (closeIt)), okButton (okText)
    {
        addAndMakeVisible (box);
        addAndMakeVisible (okButton);
        addAndMakeVisible (cancelButton);
        ui::setStyle (okButton, "primary");
        ui::setStyle (cancelButton, "ghost");
        box.setFont (ui::body());
        box.setText (initialText, false);
        box.selectAll();
        box.onReturnKey = [this] { tryIt(); };
        box.onEscapeKey = [this] { close(); };
        box.onTextChange = [this] { if (problem.isNotEmpty()) { problem.clear(); repaint(); } };
        ui::setHelp (box, titleText, explanationText.isNotEmpty() ? explanationText : String ("Type the name. Return ") + okText + ", Escape cancels");
        okButton.onClick = [this] { tryIt(); };
        cancelButton.onClick = [this] { close(); };
        setSize (400, 150);
    }

    void visibilityChanged() override
    {
        if (isShowing())
            box.grabKeyboardFocus();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (pad);
        titleArea = area.removeFromTop (24);
        area.removeFromTop (10);
        box.setBounds (area.removeFromTop (ui::controlHeight + 4));
        problemArea = area.removeFromTop (24).withTrimmedTop (6);
        auto buttons = getLocalBounds().reduced (pad).removeFromBottom (ui::controlHeight);
        okButton.setBounds (buttons.removeFromRight (jmax (92, roundToInt (GlyphArrangement::getStringWidth (ui::body(), okButton.getButtonText())) + 32)));
        buttons.removeFromRight (ui::gap);
        cancelButton.setBounds (buttons.removeFromRight (84));
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        drawTitle (g, title, titleArea);

        if (problem.isNotEmpty())
            drawProblem (g, problem, problemArea);
    }

    void showProblem (const String& text)   { problem = text; repaint(); }   // (for the off-screen pictures)

private:
    void tryIt()
    {
        const auto text = box.getText().trim();

        if (text.isEmpty())
            return;

        problem = accept (text);

        if (problem.isEmpty())
            close();
        else
            repaint();
    }

    String title, problem;
    std::function<String (const String&)> accept;
    std::function<void()> close;
    TextEditor box;
    TextButton okButton, cancelButton { "Cancel" };
    Rectangle<int> titleArea, problemArea;
};

//==============================================================================
/** THE CONFIRM DIALOG (06 section 6.3): the question as the title, a sentence or two (what is kept, whether Undo
    works), Cancel and a button named for the action. Return confirms, Escape cancels. */
class ConfirmCard final : public Component
{
public:
    ConfirmCard (const String& titleText, const String& bodyText, const String& okText, std::function<void()> confirmedIt, std::function<void()> closeIt)
        : title (titleText), body (bodyText), confirmed (std::move (confirmedIt)), close (std::move (closeIt)), okButton (okText)
    {
        addAndMakeVisible (okButton);
        addChildComponent (cancelButton);
        cancelButton.setVisible (confirmed != nullptr);   // (nothing to decide: a note, makeNoteCard)
        ui::setStyle (okButton, "primary");
        ui::setStyle (cancelButton, "ghost");
        okButton.onClick = [this] { const auto go = confirmed; close(); if (go != nullptr) go(); };
        cancelButton.onClick = [this] { close(); };
        setWantsKeyboardFocus (true);

        // as tall as its words need
        AttributedString s;
        s.append (body, ui::body());
        s.setWordWrap (AttributedString::byWord);
        TextLayout layout;
        layout.createLayout (s, (float) (440 - 2 * pad));
        setSize (440, pad + 24 + 10 + (int) std::ceil (layout.getHeight()) + 20 + ui::controlHeight + pad);
    }

    void parentHierarchyChanged() override
    {
        if (isShowing())
            grabKeyboardFocus();

        describeForTest();
    }

    void moved() override                    { describeForTest(); }

    void visibilityChanged() override
    {
        if (isShowing())
            grabKeyboardFocus();
    }

    bool keyPressed (const KeyPress& key) override
    {
        if (key == KeyPress::returnKey)   { okButton.triggerClick(); return true; }
        if (key == KeyPress::escapeKey)   { close(); return true; }
        return false;
    }

    void resized() override
    {
        auto buttons = getLocalBounds().reduced (pad).removeFromBottom (ui::controlHeight);
        okButton.setBounds (buttons.removeFromRight (jmax (92, roundToInt (GlyphArrangement::getStringWidth (ui::body(), okButton.getButtonText())) + 32)));
        buttons.removeFromRight (ui::gap);
        cancelButton.setBounds (buttons.removeFromRight (84));
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        auto area = getLocalBounds().reduced (pad);
        drawTitle (g, title, area.removeFromTop (24));
        area.removeFromTop (10);

        AttributedString s;
        s.append (body, ui::body(), pt::text2);
        s.setWordWrap (AttributedString::byWord);
        TextLayout layout;
        layout.createLayout (s, (float) area.getWidth());
        layout.draw (g, area.withTrimmedBottom (ui::controlHeight + 12).toFloat());
    }

private:
    void describeForTest()
    {
        auto* o = new DynamicObject();
        o->setProperty ("sheet", confirmed != nullptr ? "confirm" : "note");
        o->setProperty ("title", title);
        o->setProperty ("text", body);
        writeForTest (*this, o, { &cancelButton, &okButton });
    }

    String title, body;
    std::function<void()> confirmed, close;
    TextButton okButton, cancelButton { "Cancel" };
};
}

namespace
{
//==============================================================================
class SettingsCard final : public Component
{
public:
    SettingsCard (Arrange& arrange, std::function<void()> closeIt)  : a (arrange), close (std::move (closeIt))
    {
        for (auto* b : { &instrumentButton, &playerButton, &ownButton })
        {
            addAndMakeVisible (b);
            ui::setStyle (*b, "pill");
            b->setRadioGroupId (1);
            b->setClickingTogglesState (true);
        }

        instrumentButton.setTooltip ("By what the track is, going by its name: every guitar track one colour, bass another, drums, vocals, keys");
        playerButton.setTooltip ("One colour for each player");
        ownButton.setTooltip ("Each track keeps the colour chosen for it in the inspector or its right-click menu");
        instrumentButton.onClick = [this] { setBy (ColourBy::instrument); };
        playerButton.onClick = [this] { setBy (ColourBy::player); };
        ownButton.onClick = [this] { setBy (ColourBy::own); };
        (by() == ColourBy::instrument ? instrumentButton : by() == ColourBy::player ? playerButton : ownButton).setToggleState (true, dontSendNotification);

        // As a sheet it has Done; as the Appearance page of Settings (no `close`) it is a window's contents, and
        // changes apply at once with nothing to confirm (06-studio-lower.md section 7)
        addChildComponent (doneButton);
        doneButton.setVisible (close != nullptr);
        ui::setStyle (doneButton, "primary");
        doneButton.onClick = [this] { if (close != nullptr) close(); };
        setSize (620, (close != nullptr ? 196 : 140) + rowHeight * (int) colourSchemes().size());
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (22, 20);
        area.removeFromTop (30);                       // the title
        area.removeFromTop (18);                       // "Colour tracks by"
        auto row = area.removeFromTop (ui::controlHeight);
        instrumentButton.setBounds (row.removeFromLeft (112));
        row.removeFromLeft (ui::gap);
        playerButton.setBounds (row.removeFromLeft (90));
        row.removeFromLeft (ui::gap);
        ownButton.setBounds (row.removeFromLeft (150));
        hintArea = area.removeFromTop (24);
        area.removeFromTop (20);                       // "Colour scheme", and what each swatch is for
        schemesArea = area.removeFromTop (rowHeight * (int) colourSchemes().size());
        doneButton.setBounds (getLocalBounds().reduced (22, 20).removeFromBottom (ui::controlHeight).removeFromRight (96));
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        auto area = getLocalBounds().reduced (22, 20);
        pt::drawLabel (g, close != nullptr ? "Studio settings" : "Track colours in the Studio", area.removeFromTop (24), pt::text1, Justification::centredLeft, sheetTitleFont());

        drawSheetCaption (g, "Colour tracks by", { 22, instrumentButton.getY() - 17, 200, 12 });
        drawSheetCaption (g, "Colour scheme", { 22, schemesArea.getY() - 17, 140, 12 });

        const auto own = by() == ColourBy::own;
        g.setColour (pt::text3.brighter (0.25f));
        g.setFont (ui::small());
        g.drawText (by() == ColourBy::instrument ? "Goes by the track's name (\"Bass\", \"Lead guitar\", \"Snare\"). Rename a track to change its colour."
                    : by() == ColourBy::player   ? "Every track of one player has that player's colour."
                                                 : "Each track keeps the colour chosen for it in the inspector or its right-click menu. Schemes are not used.",
                    hintArea.translated (1, 3), Justification::centredLeft, true);

        // what each swatch is for: by instrument the first six (the last two are not used, and not drawn), by player all eight
        // in the order Project::colourOf gives them (players 1 to 5, then 6 and 7; the sixth colour is for a track with no player)
        static const char* const instruments[] = { "Drums", "Guitar", "Bass", "Keys", "Vocals", "Other", "", "" };
        static const char* const players[] = { "Player 1", "2", "3", "4", "5", "No player", "6", "7" };

        if (! own)
            for (int i = 0; i < swatches; ++i)
                drawSheetCaption (g, by() == ColourBy::instrument ? instruments[i] : players[i], swatchArea (0, i).withY (schemesArea.getY() - 17).withHeight (12), Justification::centred);

        const auto& schemes = colourSchemes();

        for (int i = 0; i < (int) schemes.size(); ++i)
        {
            const auto row = schemesArea.withHeight (rowHeight).translated (0, i * rowHeight).reduced (0, 2);
            const auto chosen = ! own && i == a.engine.studioColourScheme;

            if (chosen)
            {
                g.setColour (pt::bg0);
                g.fillRoundedRectangle (row.toFloat(), pt::cornerControl);
                g.setColour (pt::text1);
                g.drawRoundedRectangle (row.toFloat().reduced (0.5f), pt::cornerControl, 1.5f);
            }
            else if (! own && i == over)
            {
                g.setColour (Colours::white.withAlpha (0.05f));
                g.fillRoundedRectangle (row.toFloat(), pt::cornerControl);
            }

            g.setColour (pt::text1.withAlpha (own ? 0.35f : chosen ? 1.0f : 0.85f));
            g.setFont (ui::body());
            g.drawText (schemes[(size_t) i].name, row.withTrimmedLeft (12).withWidth (nameWidth - 12), Justification::centredLeft, true);

            for (int s = 0; s < (by() == ColourBy::instrument ? neutralColour + 1 : swatches); ++s)
            {
                g.setColour (Colour (schemes[(size_t) i].colours[s]).withMultipliedAlpha (own ? 0.3f : 1.0f));
                g.fillRoundedRectangle (swatchArea (i, s).toFloat().reduced (3.0f, 7.0f), 3.0f);
            }
        }
    }

    void mouseMove (const MouseEvent& e) override   { hover (schemeAt (e.getPosition())); }
    void mouseExit (const MouseEvent&) override     { hover (-1); }

    void mouseDown (const MouseEvent& e) override
    {
        if (const auto i = schemeAt (e.getPosition()); i >= 0 && by() != ColourBy::own && i != a.engine.studioColourScheme)
        {
            a.engine.studioColourScheme = i;
            apply();
        }
    }

private:
    static constexpr int rowHeight = 32, nameWidth = 150, swatches = 8;

    ColourBy by() const   { return (ColourBy) a.engine.studioColourBy; }

    void setBy (ColourBy how)
    {
        if (how != by())
        {
            a.engine.studioColourBy = (int) how;
            apply();
        }
    }

    void apply()
    {
        a.engine.touch();          // kept with the app's settings
        a.coloursChanged();
        repaint();
    }

    Rectangle<int> swatchArea (int scheme, int swatch) const
    {
        const auto width = (schemesArea.getWidth() - nameWidth - 8) / swatches;
        return { schemesArea.getX() + nameWidth + swatch * width, schemesArea.getY() + scheme * rowHeight, width, rowHeight };
    }

    int schemeAt (Point<int> p) const
    {
        return schemesArea.contains (p) ? jlimit (0, (int) colourSchemes().size() - 1, (p.y - schemesArea.getY()) / rowHeight) : -1;
    }

    void hover (int scheme)
    {
        if (scheme != over)
        {
            over = scheme;
            repaint (schemesArea);
        }
    }

    Arrange& a;
    std::function<void()> close;
    ToggleButton instrumentButton { "Instrument" }, playerButton { "Player" }, ownButton { "Each track's own" };
    TextButton doneButton { "Done" };
    Rectangle<int> hintArea, schemesArea;
    int over = -1;
};
}

std::unique_ptr<Component> makeSettingsCard (Arrange& a, std::function<void()> close)
{
    return std::make_unique<SettingsCard> (a, std::move (close));
}

std::unique_ptr<Component> makeConfirmCard (const String& title, const String& text, const String& okText,
                                            std::function<void()> confirmed, std::function<void()> close)
{
    return std::make_unique<ConfirmCard> (title, text, okText, std::move (confirmed), std::move (close));
}

std::unique_ptr<Component> makeNoteCard (const String& title, const String& text, std::function<void()> close)
{
    return std::make_unique<ConfirmCard> (title, text, "OK", nullptr, std::move (close));
}

namespace
{
/** A test copy only (LIVEROOM_SHEET_GALLERY=<folder>): each sheet and each state of Export drawn off screen, once, as
    pictures at twice the size, for a check to look at (the name and confirm dialogs have no driver of their own). */
void writeSheetGallery (Arrange& a, const File& folder)
{
    folder.createDirectory();
    Array<var> written;

    const auto picture = [&] (Component& c, const String& name)
    {
        const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        const auto file = folder.getChildFile (name + ".png");
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat().writeImageToStream (image, out);
        written.add (name);
    };

    static const char* const states[] = { "export-setting-up", "export-exporting", "export-done", "export-failed" };

    for (int i = 0; i < 4; ++i)
    {
        ExportCard card (a, [] {});
        card.showState (i);
        picture (card, states[i]);
    }

    {
        NameCard card ("Rename song", "The song's folder is renamed with it", "Quiet 8856", "Rename", [] (const String&) { return String(); }, [] {});
        picture (card, "name");
        card.showProblem ("There is already a song called \"Quiet 8856\". Choose another name.");
        picture (card, "name-refused");
    }

    {
        ConfirmCard card ("Delete the folder \"Drums\"?", "Its 3 tracks go with it, and everything recorded on them. One undo puts everything back.",
                          "Delete folder", [] {}, [] {});
        picture (card, "confirm");
    }

    folder.getChildFile ("sheets.json").replaceWithText (JSON::toString (var (written)));
}
}

std::unique_ptr<Component> makeExportCard (Arrange& a, std::function<void()> close)
{
    static bool galleryWritten = false;

    if (const auto folder = SystemStats::getEnvironmentVariable ("LIVEROOM_SHEET_GALLERY", {}); folder.isNotEmpty() && ! galleryWritten)
    {
        galleryWritten = true;
        writeSheetGallery (a, File (folder));
    }

    return std::make_unique<ExportCard> (a, std::move (close));
}

std::unique_ptr<Component> makeNameCard (const String& title, const String& explanation, const String& initialText, const String& okText,
                                         std::function<String (const String&)> accept, std::function<void()> close)
{
    return std::make_unique<NameCard> (title, explanation, initialText, okText, std::move (accept), std::move (close));
}
}

//==============================================================================
// IMPORT (Design/05-studio.md Revision U)
namespace studio
{
namespace
{
const String sep = String::fromUTF8 (" \xc2\xb7 ");

const char* const audioFiles = "*.wav;*.wave;*.aif;*.aiff;*.aifc;*.flac;*.ogg;*.mp3;*.m4a;*.mp4;*.aac;*.caf";
const char* const midiFiles  = "*.mid;*.midi;*.smf";
const char* const logicFiles = "*.zip;*.logicx";

/** "4:10 · 44.1 kHz · stereo" */
String factsWords (const FileFacts& f)
{
    const auto whole = (int) std::round (f.seconds);
    const auto rate = f.rate / 1000.0;
    return String (whole / 60) + ":" + String (whole % 60).paddedLeft ('0', 2) + sep
         + (std::abs (rate - std::round (rate)) < 0.05 ? String ((int) std::round (rate)) : String (rate, 1)) + " kHz" + sep
         + (f.channels == 1 ? "mono" : "stereo");
}

/** The sentence for a file that can't be imported, or empty (U7). */
String cantImport (const File& file, const FileFacts& f)
{
    if (f.error == "noHelper")      return "Importing isn't set up on this Mac. Ask whoever installed Live Room.";
    if (f.error == "protected")     return "Can't open " + file.getFileName() + ": it is copy-protected.";
    if (f.error.isNotEmpty())       return "Can't open " + file.getFileName() + ": not a sound file Live Room can read. WAV, AIFF, FLAC, MP3 or M4A work.";
    if (f.seconds > 60.0 * 60.0)    return "Can't import " + file.getFileName() + ": Live Room takes songs up to 60 minutes.";
    return {};
}

//==============================================================================
class ImportCard final : public Component
{
public:
    ImportCard (Arrange& arrange, const File& f, std::function<void()> closeIt)  : a (arrange), close (std::move (closeIt))
    {
        for (auto* c : std::initializer_list<Component*> { &audioType, &midiType, &logicType, &chooseButton, &thisSong, &newSong, &nameBox, &playerBox, &cancelButton, &importButton })
            addAndMakeVisible (c);

        for (auto* b : { &audioType, &midiType, &logicType })
        {
            ui::setStyle (*b, "pill");
            b->setRadioGroupId (8);
            b->setClickingTogglesState (true);
        }

        audioType.onClick = [this] { setType (ImportType::audio); };
        midiType.onClick  = [this] { setType (ImportType::midi); };
        logicType.onClick = [this] { setType (ImportType::logic); };
        ui::setHelp (audioType, "Audio", "A song to play along to");
        ui::setHelp (midiType, "MIDI", "Notes to play through a player's instrument, such as a song's drum part");
        ui::setHelp (logicType, "Logic project", "A Logic Pro project, or a .zip of one, as a new song");
        ui::setStyle (chooseButton, "ghost");
        ui::setHelp (chooseButton, "Choose...", "Pick the file to import");
        chooseButton.onClick = [this] { choose(); };

        ui::setStyle (thisSong, "pill");
        ui::setStyle (newSong, "pill");
        thisSong.setRadioGroupId (7);
        newSong.setRadioGroupId (7);
        thisSong.setClickingTogglesState (true);
        newSong.setClickingTogglesState (true);
        thisSong.onClick = [this] { refresh(); };
        newSong.onClick = [this] { refresh(); };
        ui::setHelp (thisSong, "This song", "On a track of its own at bar 1");
        ui::setHelp (newSong, "New song", "A song named after the file");

        // where audio goes: a new song when the open one has something in it; this one when it is empty. An empty song with
        // its automatic name is not asked about: the file goes there and the song takes its name (U2, U12 1)
        for (const auto& t : a.project.tree)
            if (t.hasType (ids::TRACK) && ! a.project.isMaster (t))
                empty = false;

        const auto songName = a.daw.currentSong();
        askWhere = ! (empty && (songName.isEmpty() || songName.matchesWildcard ("Song *", false) || songName.startsWith ("Practice ")));
        (empty ? thisSong : newSong).setToggleState (true, dontSendNotification);
        nameBox.setFont (ui::body());
        nameBox.onReturnKey = [this] { go(); };
        nameBox.onEscapeKey = [this] { close(); };
        ui::setHelp (nameBox, "New song", "Its name: the file's, unless you type another");

        // who plays MIDI: their instrument is what is heard. A drum part goes to the drummer's kit
        for (const auto& [id, words] : a.daw.midiPlayers())
            playerBox.addItem (words, id + 1);

        playerBox.setSelectedItemIndex (0, dontSendNotification);
        playerBox.setWantsKeyboardFocus (false);
        ui::setHelp (playerBox, "Played by", "Whose instrument plays the notes");

        ui::setStyle (cancelButton, "ghost");
        ui::setStyle (importButton, "primary");
        cancelButton.onClick = [this] { close(); };
        importButton.onClick = [this] { go(); };
        setWantsKeyboardFocus (true);
        setSize (580, 284);   // (one size for every type, so that nothing moves when the type is changed)

        const auto given = importTypeOf (f);
        type = given == ImportType::none ? ImportType::audio : given;
        (type == ImportType::midi ? midiType : type == ImportType::logic ? logicType : audioType).setToggleState (true, dontSendNotification);
        setFile (f);
    }

    void parentHierarchyChanged() override
    {
        if (isShowing())
            grabKeyboardFocus();

        describeForTest();
    }

    void moved() override   { describeForTest(); }

    bool keyPressed (const KeyPress& key) override
    {
        if (key == KeyPress::returnKey)
        {
            if (file == File())   choose();
            else                  go();

            return true;
        }

        if (key == KeyPress::escapeKey)   { close(); return true; }
        return false;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (pad);
        titleArea = area.removeFromTop (24);
        area.removeFromTop (12);

        typeRow = area.removeFromTop (ui::controlHeight);
        auto types = typeRow.withTrimmedLeft (labelWidth);
        audioType.setBounds (types.removeFromLeft (92));   types.removeFromLeft (8);
        midiType.setBounds (types.removeFromLeft (92));    types.removeFromLeft (8);
        logicType.setBounds (types.removeFromLeft (128));
        area.removeFromTop (rowGap);

        fileRow = area.removeFromTop (ui::controlHeight);
        fileWords = fileRow.withTrimmedLeft (labelWidth);
        chooseButton.setBounds (fileWords.removeFromRight (100));
        fileWords.removeFromRight (10);
        area.removeFromTop (rowGap);

        optionRow = area.removeFromTop (ui::controlHeight);
        auto row = optionRow.withTrimmedLeft (labelWidth);
        playerBox.setBounds (row.withWidth (260));
        thisSong.setBounds (row.removeFromLeft (100));
        row.removeFromLeft (10);
        thisSongName = row;
        area.removeFromTop (6);
        auto row2 = area.removeFromTop (ui::controlHeight).withTrimmedLeft (labelWidth);
        newSong.setBounds (row2.removeFromLeft (100));
        row2.removeFromLeft (10);
        nameBox.setBounds (row2.removeFromLeft (220));
        area.removeFromTop (rowGap);

        problemArea = area.removeFromTop (36).withTrimmedLeft (labelWidth);

        auto buttons = getLocalBounds().reduced (pad).removeFromBottom (ui::controlHeight);
        footArea = buttons;
        importButton.setBounds (buttons.removeFromRight (jmax (92, pt::width (ui::body(), importButton.getButtonText()) + 32)));
        buttons.removeFromRight (ui::gap);
        cancelButton.setBounds (buttons.removeFromRight (84));
        footArea = footArea.withRight (cancelButton.getX() - ui::gap);
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        drawTitle (g, "Import", titleArea.withTrimmedRight (190));
        g.setColour (pt::text3);
        g.setFont (ui::body());

        if (type == ImportType::audio && file != File())
            g.drawText (! read ? String ("Reading...") : facts.error.isEmpty() ? factsWords (facts) : String(), titleArea, Justification::centredRight, true);

        drawRowLabel (g, "Type", typeRow);
        drawRowLabel (g, "File", fileRow);
        g.setColour (file == File() ? pt::text3 : pt::text1);
        g.setFont (ui::body());
        g.drawText (file == File() ? kinds() : file.getFileName(), fileWords, Justification::centredLeft, true);

        const auto line = optionRow.withTrimmedLeft (labelWidth);
        g.setColour (pt::text2);

        if (type == ImportType::midi)
        {
            if (playerBox.getNumItems() > 0)
                drawRowLabel (g, "Played by", optionRow);
        }
        else if (type == ImportType::logic)
        {
            g.drawFittedText ("Opens as a new song: its tracks, recordings and tempo. Volume, pan, plugins, fades and automation stay behind.",
                              line.withHeight (ui::controlHeight + 16).translated (0, 4), Justification::topLeft, 2, 1.0f);
        }
        else if (askWhere)
        {
            drawRowLabel (g, "Put it in", optionRow);
            g.setColour (pt::text2);
            g.setFont (ui::body());
            g.drawText (a.daw.currentSong(), thisSongName, Justification::centredLeft, true);
        }
        else
        {
            g.drawText ("Into this empty song, which takes its name.", line, Justification::centredLeft, true);
        }

        if (problem.isNotEmpty())
            drawProblem (g, problem, problemArea);

        g.setColour (pt::text3);
        g.setFont (ui::body());
        g.drawText (type == ImportType::audio ? "A song to play along to. Never in a take." : String(), footArea, Justification::centredLeft, true);
    }

private:
    String kinds() const
    {
        return type == ImportType::midi ? "A .mid file" : type == ImportType::logic ? "A .logicx project, or a .zip of one" : "WAV, AIFF, FLAC, MP3 or M4A";
    }

    void setType (ImportType t)
    {
        if (t == type)
            return;

        type = t;
        setFile ({});   // (a file is of one type)
    }

    void setFile (const File& f)
    {
        file = f;
        facts = {};
        read = type != ImportType::audio;   // (only audio is looked at before it is imported)
        nameBox.setText (file.getFileNameWithoutExtension(), false);

        if (type == ImportType::audio && file != File())
            a.daw.readFileFacts (file, [safe = SafePointer<ImportCard> (this), f] (FileFacts found)
            {
                if (safe != nullptr && safe->file == f)
                {
                    safe->facts = found;
                    safe->read = true;
                    safe->refresh();
                }
            });

        refresh();
    }

    void choose()
    {
        // (a .logicx is a folder: one file to a Mac that has Logic, an ordinary folder to one that has not, so folders can be
        //  chosen too. The helper finds the project in an ordinary folder that holds one)
        const auto wanted = type;
        chooser = std::make_unique<FileChooser> ("Import", file != File() ? file.getParentDirectory() : File::getSpecialLocation (File::userMusicDirectory),
                                                 wanted == ImportType::midi ? midiFiles : wanted == ImportType::logic ? logicFiles : audioFiles);
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                                  | (wanted == ImportType::logic ? FileBrowserComponent::canSelectDirectories : 0),
                              [safe = SafePointer<ImportCard> (this), wanted] (const FileChooser& fc)
        {
            if (safe != nullptr && safe->type == wanted && fc.getResult().exists())
            {
                safe->setFile (fc.getResult());
                safe->grabKeyboardFocus();
            }
        });
    }

    void refresh()
    {
        const auto audio = type == ImportType::audio, midi = type == ImportType::midi;
        problem = midi ? (playerBox.getNumItems() == 0 ? "Nobody in the band plays MIDI yet: add a drummer or keys on the Stage first." : "")
                : ! a.daw.canImport() ? String ("Importing isn't set up on this Mac. Ask whoever installed Live Room.")
                : audio && file != File() && read ? cantImport (file, facts) : String();

        thisSong.setVisible (audio && askWhere);
        newSong.setVisible (audio && askWhere);
        nameBox.setVisible (audio && askWhere);
        nameBox.setEnabled (newSong.getToggleState());
        playerBox.setVisible (midi && playerBox.getNumItems() > 0);
        importButton.setEnabled (file != File() && read && problem.isEmpty());
        resized();
        repaint();
        describeForTest();
    }

    void go()
    {
        if (! importButton.isEnabled())
            return;

        const auto intoNew = askWhere && newSong.getToggleState();
        const auto typed = intoNew ? nameBox.getText().trim() : String();
        const auto player = playerBox.getSelectedId() - 1;
        const auto t = type;
        auto& arrange = a;
        const auto f = file;
        auto closeIt = close;
        closeIt();   // (this card is not to be used after this line)

        if (t == ImportType::midi)
        {
            String said;
            arrange.daw.importMidi (f, player, said);
            arrange.say (said);
        }
        else if (t == ImportType::logic)
        {
            if (! arrange.daw.importLogic (f))
                arrange.say (arrange.daw.message());
        }
        else
        {
            arrange.daw.importAudio (f, intoNew, typed.isNotEmpty() ? typed : f.getFileNameWithoutExtension());
        }
    }

    void describeForTest()
    {
        auto* o = new DynamicObject();
        o->setProperty ("sheet", "import");
        o->setProperty ("type", type == ImportType::midi ? "midi" : type == ImportType::logic ? "logic" : "audio");
        o->setProperty ("file", file.getFileName());
        o->setProperty ("read", read);
        o->setProperty ("facts", read && facts.error.isEmpty() && facts.seconds > 0.0 ? factsWords (facts) : String());
        o->setProperty ("askWhere", askWhere);
        o->setProperty ("newSong", newSong.getToggleState());
        o->setProperty ("name", nameBox.getText());
        o->setProperty ("player", playerBox.isVisible() ? playerBox.getText() : String());
        o->setProperty ("problem", problem);
        writeForTest (*this, o, { &audioType, &midiType, &logicType, &chooseButton, &thisSong, &newSong, &cancelButton, &importButton });
    }

    Arrange& a;
    ImportType type = ImportType::audio;
    File file;
    std::function<void()> close;
    TextButton audioType { "Audio" }, midiType { "MIDI" }, logicType { "Logic project" }, chooseButton { "Choose..." };
    TextButton thisSong { "This song" }, newSong { "New song" };
    TextEditor nameBox;
    ComboBox playerBox;
    TextButton cancelButton { "Cancel" }, importButton { "Import" };
    std::unique_ptr<FileChooser> chooser;
    Rectangle<int> titleArea, typeRow, fileRow, fileWords, optionRow, thisSongName, problemArea, footArea;
    FileFacts facts;
    bool read = false, empty = true, askWhere = true;
    String problem;
};
}

ImportType importTypeOf (const File& file)
{
    const auto isOneOf = [&file] (const char* patterns) { return file != File() && file.hasFileExtension (String (patterns).removeCharacters ("*.")); };
    return isOneOf (audioFiles) ? ImportType::audio
         : isOneOf (midiFiles)  ? ImportType::midi
         : isOneOf (logicFiles) ? ImportType::logic : ImportType::none;
}

std::unique_ptr<Component> makeImportCard (Arrange& a, const File& file, std::function<void()> close)
{
    return std::make_unique<ImportCard> (a, file, std::move (close));
}
}
