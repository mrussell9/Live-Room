#include "StudioSheets.h"

namespace studio
{
void paintCard (Graphics& g, Rectangle<int> bounds)
{
    const auto area = bounds.toFloat().reduced (0.5f);
    g.setColour (ui::card);
    g.fillRoundedRectangle (area, 8.0f);
    g.setColour (Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (area, 8.0f, 1.0f);
}

namespace
{
String clock (double seconds)
{
    const auto whole = (int64) jmax (0.0, seconds);
    return String (whole / 60) + ":" + String (whole % 60).paddedLeft ('0', 2);
}

//==============================================================================
class ExportCard final : public Component
{
public:
    ExportCard (Arrange& arrange, std::function<void()> closeIt)  : a (arrange), close (std::move (closeIt))
    {
        for (auto* c : std::initializer_list<Component*> { &wholeButton, &loopButton, &stemsButton, &chooseButton, &cancelButton, &exportButton, &revealButton })
            addAndMakeVisible (c);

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

        const auto loop = a.loopShown();
        const auto hasLoop = loop.second > loop.first;
        loopButton.setEnabled (hasLoop);
        loopButton.setTooltip (hasLoop ? "Only what lies inside the loop range" : "There is no loop range: drag in the ruler to set one");
        wholeButton.setToggleState (true, dontSendNotification);
        wholeButton.onClick = [this] { repaint(); };
        loopButton.onClick = [this] { repaint(); };
        stemsButton.setTooltip ("As well as the mix, one file for each track, each as it sounds in the mix");

        // Somewhere sensible to begin with: beside the project.
        folder = a.project.folder() != File() ? a.project.folder().getChildFile ("Exports")
                                              : File::getSpecialLocation (File::userMusicDirectory).getChildFile ("Live Room");

        chooseButton.onClick = [this]
        {
            chooser = std::make_unique<FileChooser> ("Export into this folder", folder.exists() ? folder : folder.getParentDirectory());
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [safe = SafePointer<ExportCard> (this)] (const FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult() != File())
                {
                    safe->folder = fc.getResult();
                    safe->repaint();
                }
            });
        };

        cancelButton.onClick = [this]
        {
            if (exporting)   stopRequested = true;   // the next report of progress stops it
            else             close();
        };

        exportButton.onClick = [this] { start(); };
        revealButton.onClick = [this] { folder.revealToUser(); };
        revealButton.setVisible (false);
        setSize (460, 318);
    }

    ~ExportCard() override
    {
        stopRequested = true;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (22, 20);
        area.removeFromTop (30);                       // the title
        area.removeFromTop (18);                       // "Range"
        auto row = area.removeFromTop (ui::controlHeight);
        wholeButton.setBounds (row.removeFromLeft (132));
        row.removeFromLeft (ui::gap);
        loopButton.setBounds (row.removeFromLeft (112));
        rangeArea = area.removeFromTop (22);
        area.removeFromTop (8);
        stemsButton.setBounds (area.removeFromTop (ui::controlHeight));
        area.removeFromTop (10);
        area.removeFromTop (18);                       // "Save in"
        row = area.removeFromTop (ui::controlHeight);
        chooseButton.setBounds (row.removeFromRight (88));
        row.removeFromRight (ui::gap);
        folderArea = row;

        auto buttons = getLocalBounds().reduced (22, 20).removeFromBottom (ui::controlHeight);
        exportButton.setBounds (buttons.removeFromRight (96));
        buttons.removeFromRight (ui::gap);
        cancelButton.setBounds (buttons.removeFromRight (84));
        revealButton.setBounds (buttons.removeFromLeft (124));
        messageArea = { 22, folderArea.getBottom() + 10, getWidth() - 44, buttons.getY() - folderArea.getBottom() - 18 };
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        auto area = getLocalBounds().reduced (22, 20);
        g.setColour (ui::text);
        g.setFont (ui::title());
        g.drawText ("Export", area.removeFromTop (24), Justification::centredLeft);

        look::drawCaption (g, "Range", { 22, wholeButton.getY() - 17, 200, 12 });
        look::drawCaption (g, "Save in", { 22, folderArea.getY() - 17, 200, 12 });

        const auto range = chosenRange();
        g.setColour (ui::dimText.brighter (0.25f));
        g.setFont (ui::small());
        g.drawText (range.second > range.first
                        ? "Bar " + a.project.barsBeats (range.first) + " to " + a.project.barsBeats (range.second)
                              + String::fromUTF8 ("  \xc2\xb7  ") + clock ((double) (range.second - range.first) / a.rate()) + " long"
                        : String ("There is nothing on the timeline to export yet"),
                    rangeArea.translated (1, 3), Justification::centredLeft, true);

        g.setColour (ui::well);
        g.fillRoundedRectangle (folderArea.toFloat(), ui::corner);
        g.setColour (ui::line);
        g.drawRoundedRectangle (folderArea.toFloat().reduced (0.5f), ui::corner, 1.0f);
        g.setColour (ui::text.withAlpha (0.9f));
        g.setFont (ui::body());
        auto path = folder.getFullPathName().replace (File::getSpecialLocation (File::userHomeDirectory).getFullPathName(), "~");

        // too long to fit: lose folders from the front
        while (GlyphArrangement::getStringWidth (ui::body(), path) > (float) folderArea.getWidth() - 20.0f && path.substring (2).containsChar ('/'))
            path = String::fromUTF8 ("\xe2\x80\xa6") + path.substring (2).fromFirstOccurrenceOf ("/", true, false);

        g.drawText (path, folderArea.reduced (10, 0), Justification::centredLeft, false);

        if (exporting)
        {
            const auto bar = messageArea.withHeight (22).withSizeKeepingCentre (messageArea.getWidth(), 6).toFloat();
            g.setColour (ui::well);
            g.fillRoundedRectangle (bar, 3.0f);
            g.setColour (ui::accent);
            g.fillRoundedRectangle (bar.withWidth (jmax (6.0f, bar.getWidth() * (float) progress)), 3.0f);
            g.setColour (ui::dimText.brighter (0.25f));
            g.setFont (ui::small());
            g.drawText ("Rendering  " + String (roundToInt (progress * 100.0)) + "%", messageArea.withHeight (16).translated (0, 22), Justification::centredLeft);
        }
        else if (result.isNotEmpty())
        {
            g.setColour (succeeded ? ui::green : Colour (0xffee857d));
            g.setFont (ui::body());
            g.drawFittedText (result, messageArea, Justification::topLeft, 3, 1.0f);
        }
    }

private:
    std::pair<int64, int64> chosenRange() const
    {
        if (loopButton.getToggleState())
            return a.loopShown();

        return { 0, a.project.length() };
    }

    void start()
    {
        const auto range = chosenRange();

        if (range.second <= range.first)
            return;

        stopRequested = false;
        progress = 0.0;
        result.clear();
        revealButton.setVisible (false);
        const SafePointer<ExportCard> safe (this);

        exporting = a.daw.exportMix (folder, range.first, range.second, stemsButton.getToggleState(),
            [safe] (double done)
            {
                if (safe == nullptr)
                    return false;   // the panel was closed: stop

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

                if (ok)   // the engine lists every file; how many is enough here, since Show in Finder is beside it
                {
                    const auto files = StringArray::fromTokens (safe->result, ",", {}).size();
                    safe->result = files > 1 ? "Exported the mix and " + String (files - 1) + (files == 2 ? " track." : " tracks, each as its own file.")
                                             : String ("Exported the mix.");
                }
                safe->refresh();
            });

        if (! exporting)
        {
            succeeded = false;
            result = a.daw.isRecording() ? "Stop recording first."
                                         : "Couldn't start the export. Check that the audio device is on and running at the project's sample rate, "
                                           "and that the folder can be written to.";
        }

        refresh();
    }

    void refresh()
    {
        for (auto* c : std::initializer_list<Component*> { &wholeButton, &stemsButton, &chooseButton, &exportButton })
            c->setEnabled (! exporting);

        loopButton.setEnabled (! exporting && a.loopShown().second > a.loopShown().first);
        cancelButton.setButtonText (exporting ? "Stop" : (result.isNotEmpty() && succeeded ? "Done" : "Cancel"));
        exportButton.setButtonText (result.isNotEmpty() && succeeded ? "Export again" : "Export");
        revealButton.setVisible (! exporting && succeeded && result.isNotEmpty());
        repaint();
    }

    Arrange& a;
    std::function<void()> close;
    ToggleButton wholeButton { "Whole project" }, loopButton { "Loop range" };
    ToggleButton stemsButton { "Also a separate file for each track (stems)" };
    TextButton chooseButton { "Choose..." }, cancelButton { "Cancel" }, exportButton { "Export" }, revealButton { "Show in Finder" };
    std::unique_ptr<FileChooser> chooser;
    File folder;
    Rectangle<int> rangeArea, folderArea, messageArea;
    bool exporting = false, stopRequested = false, succeeded = false;
    double progress = 0.0;
    String result;
};

//==============================================================================
class NameCard final : public Component
{
public:
    NameCard (const String& titleText, const String& explanationText, const String& initialText, const String& okText,
              std::function<String (const String&)> acceptIt, std::function<void()> closeIt)
        : title (titleText), explanation (explanationText), accept (std::move (acceptIt)), close (std::move (closeIt)), okButton (okText)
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
        okButton.onClick = [this] { tryIt(); };
        cancelButton.onClick = [this] { close(); };
        setSize (400, 196);
    }

    void visibilityChanged() override
    {
        if (isShowing())
            box.grabKeyboardFocus();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (22, 20);
        area.removeFromTop (30);
        area.removeFromTop (22);
        box.setBounds (area.removeFromTop (ui::controlHeight));
        auto buttons = area.removeFromBottom (ui::controlHeight);
        okButton.setBounds (buttons.removeFromRight (96));
        buttons.removeFromRight (ui::gap);
        cancelButton.setBounds (buttons.removeFromRight (84));
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        auto area = getLocalBounds().reduced (22, 20);
        g.setColour (ui::text);
        g.setFont (ui::title());
        g.drawText (title, area.removeFromTop (24), Justification::centredLeft);
        area.removeFromTop (6);
        g.setColour (ui::dimText.brighter (0.25f));
        g.setFont (ui::small());
        g.drawText (explanation, area.removeFromTop (18), Justification::centredLeft, true);

        if (problem.isNotEmpty())
        {
            g.setColour (Colour (0xffee857d));
            g.drawText (problem, Rectangle<int> (22, box.getBottom() + 6, getWidth() - 44, 16), Justification::centredLeft, true);
        }
    }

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

    String title, explanation, problem;
    std::function<String (const String&)> accept;
    std::function<void()> close;
    TextEditor box;
    TextButton okButton, cancelButton { "Cancel" };
};
}

namespace
{
class ConfirmCard final : public Component
{
public:
    ConfirmCard (const String& titleText, const String& bodyText, const String& okText, std::function<void()> confirmedIt, std::function<void()> closeIt)
        : title (titleText), body (bodyText), confirmed (std::move (confirmedIt)), close (std::move (closeIt)), okButton (okText)
    {
        addAndMakeVisible (okButton);
        addAndMakeVisible (cancelButton);
        ui::setStyle (okButton, "primary");
        ui::setStyle (cancelButton, "ghost");
        okButton.onClick = [this] { const auto go = confirmed; close(); go(); };
        cancelButton.onClick = [this] { close(); };
        setSize (440, 210);
    }

    void resized() override
    {
        auto buttons = getLocalBounds().reduced (22, 20).removeFromBottom (ui::controlHeight);
        okButton.setBounds (buttons.removeFromRight (124));
        buttons.removeFromRight (ui::gap);
        cancelButton.setBounds (buttons.removeFromRight (84));
    }

    void paint (Graphics& g) override
    {
        paintCard (g, getLocalBounds());
        auto area = getLocalBounds().reduced (22, 20);
        g.setColour (ui::text);
        g.setFont (ui::title());
        g.drawText (title, area.removeFromTop (24), Justification::centredLeft);
        area.removeFromTop (8);
        g.setColour (ui::dimText.brighter (0.4f));
        g.setFont (ui::body());
        g.drawFittedText (body, area.withTrimmedBottom (ui::controlHeight + 12), Justification::topLeft, 6, 1.0f);
    }

private:
    String title, body;
    std::function<void()> confirmed, close;
    TextButton okButton, cancelButton { "Cancel" };
};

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
        playerButton.setTooltip ("One colour for each band member");
        ownButton.setTooltip ("Each track keeps the colour picked from its right-click menu");
        instrumentButton.onClick = [this] { setBy (ColourBy::instrument); };
        playerButton.onClick = [this] { setBy (ColourBy::player); };
        ownButton.onClick = [this] { setBy (ColourBy::own); };
        (by() == ColourBy::instrument ? instrumentButton : by() == ColourBy::player ? playerButton : ownButton).setToggleState (true, dontSendNotification);

        addAndMakeVisible (doneButton);
        ui::setStyle (doneButton, "primary");
        doneButton.onClick = [this] { close(); };
        setSize (520, 196 + rowHeight * (int) colourSchemes().size());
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
        g.setColour (ui::text);
        g.setFont (ui::title());
        g.drawText ("Studio settings", area.removeFromTop (24), Justification::centredLeft);

        look::drawCaption (g, "Colour tracks by", { 22, instrumentButton.getY() - 17, 200, 12 });
        look::drawCaption (g, "Colour scheme", { 22, schemesArea.getY() - 17, 140, 12 });

        const auto own = by() == ColourBy::own;
        g.setColour (ui::dimText.brighter (0.25f));
        g.setFont (ui::small());
        g.drawText (by() == ColourBy::instrument ? "Goes by the track's name (\"Bass\", \"Lead guitar\", \"Snare\"). Rename a track to change its colour."
                    : by() == ColourBy::player   ? "Every track of one band member has that member's colour."
                                                 : "Each track keeps the colour picked from its right-click menu. Schemes are not used.",
                    hintArea.translated (1, 3), Justification::centredLeft, true);

        // what each swatch is for
        static const char* const instruments[] = { "Drums", "Guitar", "Bass", "Keys", "Vocals", "Other" };

        if (by() == ColourBy::instrument)
            for (int i = 0; i < swatches; ++i)
                look::drawCaption (g, instruments[i], swatchArea (0, i).withY (schemesArea.getY() - 17).withHeight (12), Justification::centred);

        const auto& schemes = colourSchemes();

        for (int i = 0; i < (int) schemes.size(); ++i)
        {
            const auto row = schemesArea.withHeight (rowHeight).translated (0, i * rowHeight).reduced (0, 2);
            const auto chosen = ! own && i == a.engine.studioColourScheme;

            if (chosen)
            {
                g.setColour (ui::well);
                g.fillRoundedRectangle (row.toFloat(), ui::corner);
                g.setColour (ui::accent);
                g.drawRoundedRectangle (row.toFloat().reduced (0.5f), ui::corner, 1.5f);
            }
            else if (! own && i == over)
            {
                g.setColour (Colours::white.withAlpha (0.05f));
                g.fillRoundedRectangle (row.toFloat(), ui::corner);
            }

            g.setColour (ui::text.withAlpha (own ? 0.35f : chosen ? 1.0f : 0.85f));
            g.setFont (ui::body());
            g.drawText (schemes[(size_t) i].name, row.withTrimmedLeft (12).withWidth (nameWidth - 12), Justification::centredLeft, true);

            for (int s = 0; s < swatches; ++s)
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
    static constexpr int rowHeight = 32, nameWidth = 150, swatches = 6;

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

std::unique_ptr<Component> makeExportCard (Arrange& a, std::function<void()> close)
{
    return std::make_unique<ExportCard> (a, std::move (close));
}

std::unique_ptr<Component> makeNameCard (const String& title, const String& explanation, const String& initialText, const String& okText,
                                         std::function<String (const String&)> accept, std::function<void()> close)
{
    return std::make_unique<NameCard> (title, explanation, initialText, okText, std::move (accept), std::move (close));
}
}
