#include "MainComponent.h"
#include "FirstRunGuide.h"
#include "GuideCaption.h"
#include "Hints.h"
#include "Platform.h"
#include "DrumNotesPanel.h"
#include "PluginParameters.h"
#include "PluginScreen.h"
#include "Studio/StudioView.h"
#include "Studio/StudioSheets.h"
#include "Studio/TrackInput.h"
#include "MixerPanel.h"
#include "StageTabs.h"
#include "StageControls.h"
#include "AmpPage.h"

namespace
{
enum MenuIds { noPlugin = 1, rescan, openPlugin, removeMember, toggleMic, saveMember, drumNotesItem, firstPlugin = 100 };

using ui::drawMeter;
using ui::meterPosition;

/** A column or group label: small, sentence case, in the secondary colour. */
void drawCaption (Graphics& g, const String& text, Rectangle<int> area, Justification justification = Justification::centredLeft)
{
    g.setColour (ui::text3);
    g.setFont (ui::caption());
    g.drawText (text, area, justification);
}
}

//==============================================================================
ChannelControls::ChannelControls (Component& parent, Engine& e, std::function<Member*()> t)
    : engine (e), target (std::move (t))
{
    for (auto* c : std::initializer_list<Component*> { &pluginBox, &openButton, &inputBox, &volume, &muteButton })
        parent.addChildComponent (c);

    pluginBox.onChange = [this]
    {
        if (auto* m = target())
        {
            const auto id = pluginBox.getSelectedId();

            if (id == noPlugin)
                engine.choosePlugin (*m, nullptr);
            else if (isPositiveAndBelow (id - firstPlugin, choices.size()))
                engine.choosePlugin (*m, &choices.getReference (id - firstPlugin));
        }
    };

    inputBox.onChange = [this]
    {
        if (auto* m = target())
        {
            const auto id = inputBox.getSelectedId();

            if (id >= noMidiDevice)      engine.setMidiInput (*m, id == noMidiDevice ? String() : id == everyMidiDevice ? String (Member::everyMidiDevice) : midiChoices[id - firstMidiDevice]);
            else if (id >= secondPair)   engine.setInputPair (*m, Engine::secondInputBase + id - secondPair, Engine::secondInputBase + id - secondPair + 1);
            else if (id >= secondSingle) engine.setInput (*m, Engine::secondInputBase + id - secondSingle);
            else if (id >= firstPair)    engine.setInputPair (*m, id - firstPair, id - firstPair + 1);
            else if (id >= noInput)      engine.setInput (*m, id - firstInput);
        }
    };

    openButton.onClick = [this]
    {
        if (auto* m = target())
            engine.openEditor (*m);
    };

    volume.setRange (-60.0, 12.0, 0.1);
    volume.setTextValueSuffix (" dB");
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.setTextBoxStyle (Slider::TextBoxRight, false, 60, ui::controlHeight);
    volume.setTooltip ("Drag to change the level. Double-click to return to 0 dB; click the number to type one.");
    ui::setHelp (volume, "Level");
    ui::setHelp (pluginBox, "Plugin", "What this instrument plays through");
    ui::setHelp (inputBox, "Input", "Where this instrument comes in: an input of the audio interface, or a MIDI device");
    ui::setHelp (openButton, "Open plugin");
    volume.onValueChange = [this]
    {
        if (auto* m = target())
            engine.setGainDb (*m, (float) volume.getValue());
    };

    ui::setStyle (openButton, "ghost");
    ui::setStyle (muteButton, "mute");
    muteButton.setTooltip ("Silence this in every mix");
    ui::setHelp (muteButton, "Mute");

    muteButton.onClick = [this]
    {
        if (auto* m = target())
            engine.setMuted (*m, muteButton.getToggleState());
    };
}

void ChannelControls::refresh()
{
    auto* m = target();

    for (auto* c : std::initializer_list<Component*> { &pluginBox, &openButton, &inputBox, &volume, &muteButton })
        c->setVisible (m != nullptr);

    if (m == nullptr)
        return;

    auto madeFor = 0;
    choices = engine.pluginChoices (m->type, &madeFor);
    pluginBox.clear (dontSendNotification);
    pluginBox.addItem ("No plugin", noPlugin);
    auto selected = (int) noPlugin;

    for (int i = 0; i < choices.size(); ++i)
    {
        if (i == madeFor && i < choices.size())   // with the advanced option on: the plugins not made for this instrument
            pluginBox.addSectionHeading ("Other plugins");

        pluginBox.addItem (choices[i].name, firstPlugin + i);

        if (m->plugin && m->plugin->createIdentifierString() == choices[i].createIdentifierString())
            selected = firstPlugin + i;
    }

    if (m->plugin && selected == noPlugin)   // a plugin that isn't installed any more, or isn't offered for this instrument
    {
        pluginBox.addItem (m->plugin->name, 99);
        selected = 99;
    }

    pluginBox.setSelectedId (selected, dontSendNotification);

    // The input menu has two parts to click through: the audio interface and its inputs, and MIDI and its
    // devices. An instrument plugin is played over MIDI and anything else works on sound, so only the part
    // that suits what the member has can be opened.
    const auto overMidi = m->isInstrumentPlugin();
    const auto inputs = engine.inputChannelNames();
    const auto interface = engine.interfaceName();
    inputBox.clear (dontSendNotification);

    if (! overMidi)
        inputBox.addItem ("No input", noInput);

    PopupMenu audioMenu, midiMenu;

    for (int i = 0; i < inputs.size(); ++i)
        audioMenu.addItem (firstInput + i, inputs[i]);

    // An audio source (a tablet, a player, a drum module's own sound) can take two inputs as left and right.
    if (m->takesPair() && inputs.size() >= 2)
    {
        audioMenu.addSeparator();
        audioMenu.addSectionHeader ("Stereo");

        for (int i = 0; i + 1 < inputs.size(); i += 2)
            audioMenu.addItem (firstPair + i, String (i + 1) + " + " + String (i + 2));
    }

    // The second audio device, when one is set up (the gear menu): its channels are inputs too.
    PopupMenu secondMenu;
    const auto secondNames = engine.secondInputChannelNames();

    for (int i = 0; i < secondNames.size(); ++i)
        secondMenu.addItem (secondSingle + i, "Channel " + String (i + 1));

    if (m->takesPair() && secondNames.size() >= 2)
    {
        secondMenu.addSeparator();
        secondMenu.addSectionHeader ("Stereo");

        for (int i = 0; i + 1 < secondNames.size(); i += 2)
            secondMenu.addItem (secondPair + i, String (i + 1) + " + " + String (i + 2));
    }

    if (secondNames.isEmpty())
        secondMenu.addItem (-1, engine.secondInputError.isNotEmpty() ? engine.secondInputError : String ("Not connected"), false);

    if (inputs.isEmpty())
        audioMenu.addItem (-1, interface.isEmpty() ? "No audio interface" : "Not connected", false);

    midiChoices = engine.midiInputNames();

    const auto oneDevice = m->midiInput.isNotEmpty() && m->midiInput != Member::everyMidiDevice;

    if (oneDevice && ! midiChoices.contains (m->midiInput))
        midiChoices.add (m->midiInput);   // the one chosen, though it is not connected now

    midiMenu.addItem (noMidiDevice, "No MIDI device");

    // (every device at once is only a choice worth offering with two or more connected; it stays listed where it is what was chosen)
    if (engine.midiInputNames().size() >= 2 || m->midiInput == Member::everyMidiDevice)
        midiMenu.addItem (everyMidiDevice, "All MIDI devices");

    if (! midiChoices.isEmpty())
        midiMenu.addSeparator();

    for (int i = 0; i < midiChoices.size(); ++i)
        midiMenu.addItem (firstMidiDevice + i, midiChoices[i] + (engine.midiInputNames().contains (midiChoices[i]) ? "" : " (not connected)"));

    inputBox.getRootMenu()->addSubMenu (interface.isEmpty() ? String ("Audio interface") : interface, audioMenu, ! overMidi);

    if (engine.secondInputWanted.isNotEmpty())
        inputBox.getRootMenu()->addSubMenu (engine.secondInputWanted, secondMenu, ! overMidi);

    inputBox.getRootMenu()->addSubMenu ("MIDI", midiMenu, overMidi);

    if (overMidi)
    {
        // What was chosen is kept, and while it is not connected the box says so by showing no device: it
        // comes back by itself when the device does. (Nothing is selected then, so that picking "No MIDI
        // device" from the menu still counts as a change, and forgets the device.)
        const auto away = engine.midiInputAway (*m);
        inputBox.setTextWhenNothingSelected ("No MIDI device");
        inputBox.setSelectedId (away ? 0 : oneDevice ? firstMidiDevice + midiChoices.indexOf (m->midiInput) : m->midiInput.isEmpty() ? (int) noMidiDevice : (int) everyMidiDevice, dontSendNotification);
        inputBox.setTooltip (away ? (oneDevice ? m->midiInput + " is not connected. It plays this again as soon as it is back."
                                               : String ("No MIDI device is connected. Every device plays this once one is."))
                             : oneDevice ? "Played by " + m->midiInput + " alone"
                             : m->midiInput.isEmpty() ? "No MIDI device plays this yet. Pick one under MIDI."
                                                      : "Played by every connected MIDI device");
    }
    else
    {
        const auto second = m->inputChannel >= Engine::secondInputBase;
        const auto pair = m->takesPair() && m->inputRight >= 0;
        const auto there = second ? m->inputChannel - Engine::secondInputBase < secondNames.size() : m->inputChannel < inputs.size();
        inputBox.setTextWhenNothingSelected (engine.inputName (m->inputChannel) + (pair ? " + " + String (m->inputRight % Engine::secondInputBase + 1) : String()) + " (unavailable)");
        inputBox.setSelectedId (m->inputChannel < 0 ? (int) noInput
                                : ! there ? 0
                                : second ? (pair ? secondPair : secondSingle) + m->inputChannel - Engine::secondInputBase
                                : pair ? firstPair + m->inputChannel : m->inputChannel + firstInput, dontSendNotification);
        inputBox.setTooltip ({});
    }

    inputBox.setEnabled (true);

    openButton.setEnabled (m->processor() != nullptr);
    openButton.setTooltip (m->processor() != nullptr ? "Open the plugin's own window" : "Choose a plugin first");
    volume.setValue (m->gainDb, dontSendNotification);
    muteButton.setToggleState (m->muted, dontSendNotification);
}


//==============================================================================
MidiMonitor::MidiMonitor (Engine& e)  : engine (e)
{
    addAndMakeVisible (list);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (copyButton);
    addAndMakeVisible (hint);

    list.setMultiLine (true);
    list.setReadOnly (true);
    list.setScrollbarsShown (true);
   #if JUCE_WINDOWS
    list.setFont (Font (FontOptions ("Consolas", 12.5f, Font::plain)));   // (JUCE's Windows default is Lucida Console)
   #else
    list.setFont (Font (FontOptions (Font::getDefaultMonospacedFontName(), 12.5f, Font::plain)));
   #endif
    ui::setStyle (clearButton, "ghost");
    ui::setStyle (copyButton, "ghost");

    hint.setText ("Everything the connected MIDI devices send, newest at the bottom. Hit a pad or grab a cymbal to see what arrives.", dontSendNotification);
    hint.setFont (ui::small());
    hint.setMinimumHorizontalScale (1.0f);
    hint.setColour (Label::textColourId, ui::dimText);

    clearButton.onClick = [this] { engine.midiLog.clear(); shown = -1; };
    copyButton.onClick = [this] { SystemClipboard::copyTextToClipboard (engine.midiLog.recent().joinIntoString ("\n")); };

    setSize (760, 420);
    startTimerHz (15);
    timerCallback();
}

void MidiMonitor::resized()
{
    auto area = getLocalBounds().reduced (14);
    auto bottom = area.removeFromBottom (ui::controlHeight);
    clearButton.setBounds (bottom.removeFromRight (64));
    bottom.removeFromRight (ui::gap);
    copyButton.setBounds (bottom.removeFromRight (64));
    bottom.removeFromRight (ui::gap);
    hint.setBounds (bottom.withTrimmedLeft (-4));
    area.removeFromBottom (10);
    list.setBounds (area);
}

void MidiMonitor::timerCallback()
{
    const auto total = engine.midiLog.total();
    const auto lines = engine.midiLog.recent();

    if (total == shown && ! lines.isEmpty())
        return;

    shown = total;
    list.setText (lines.isEmpty() ? String ("Nothing received yet.") : lines.joinIntoString ("\n"), false);
    list.moveCaretToEnd();
}

//==============================================================================
namespace hatColours
{
    const Colour alone = ui::sel, withHit = ui::warn, hit = ui::mon;   // (a picture of data, drawn in the cool, caution and signal colours)
}

HatPedalPanel::HatPedalPanel (Engine& e)  : engine (e)
{
    for (auto* c : std::initializer_list<Component*> { &verdict, &hint, &pauseButton, &clearButton, &copyButton })
        addAndMakeVisible (c);

    verdict.setFont (ui::font (13.0f, ui::Weight::medium));
    hint.setColour (Label::textColourId, ui::text3);
    verdict.setColour (Label::textColourId, ui::text);
    verdict.setMinimumHorizontalScale (1.0f);
    verdict.setJustificationType (Justification::topLeft);

    hint.setText ("First move the pedal slowly up and down without hitting anything. Then play closed, half-open and open hits.", dontSendNotification);
    hint.setFont (ui::small());
    hint.setMinimumHorizontalScale (1.0f);
    hint.setColour (Label::textColourId, ui::dimText);

    for (auto* b : { &pauseButton, &clearButton, &copyButton })
        ui::setStyle (*b, "ghost");

    pauseButton.setClickingTogglesState (true);
    pauseButton.setTooltip ("Hold the picture still to look at it. Everything is still kept meanwhile.");
    pauseButton.onClick = [this] { pauseButton.setButtonText (pauseButton.getToggleState() ? "Resume" : "Pause"); };
    clearButton.onClick = [this] { engine.hatTrace.clear(); };
    copyButton.setTooltip ("Copies every pedal message and hit kept, with its time, as text");
    copyButton.onClick = [this] { SystemClipboard::copyTextToClipboard (HatTrace::asText (engine.hatTrace.all())); };

    setSize (860, 500);
    startTimerHz (30);
    timerCallback();
}

void HatPedalPanel::resized()
{
    auto area = getLocalBounds().reduced (16);
    auto bottom = area.removeFromBottom (ui::controlHeight);

    for (auto* b : { &clearButton, &copyButton, &pauseButton })
    {
        b->setBounds (bottom.removeFromRight (68));
        bottom.removeFromRight (ui::gap);
    }

    hint.setBounds (bottom.withTrimmedLeft (-4));
    area.removeFromBottom (10);
    verdict.setBounds (area.removeFromTop (38).withTrimmedLeft (-4));
    area.removeFromTop (6);
    legendArea = area.removeFromTop (18);
    area.removeFromTop (6);
    barArea = area.removeFromLeft (64);
    area.removeFromLeft (14);
    plotArea = area;
}

void HatPedalPanel::timerCallback()
{
    const auto total = engine.hatTrace.total();

    if (total != shown)
    {
        shown = total;
        events = engine.hatTrace.all();
        verdict.setText (HatTrace::verdict (HatTrace::summarise (events)), dontSendNotification);
    }

    if (! pauseButton.getToggleState())
        shownUntil = Time::getMillisecondCounterHiRes() * 0.001;

    repaint();
}

void HatPedalPanel::paint (Graphics& g)
{
    g.fillAll (ui::bg2);

    // the legend
    {
        auto area = legendArea;
        g.setFont (ui::small());

        for (const auto& [colour, text] : { std::pair<Colour, const char*> { hatColours::alone, "Pedal position sent on its own" },
                                            { hatColours::withHit, "Pedal position sent with a hit" },
                                            { hatColours::hit, "Hit (its note number)" } })
        {
            g.setColour (colour);
            g.fillEllipse (area.removeFromLeft (10).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
            area.removeFromLeft (6);
            g.setColour (ui::dimText);
            const auto width = GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 18;
            g.drawText (text, area.removeFromLeft (width), Justification::centredLeft);
        }
    }

    // The pedal itself: open at the top, closed at the bottom, as on the phone.
    const auto hitLane = 26;
    const auto trackTop = (float) plotArea.getY() + 8.0f, trackBottom = (float) (plotArea.getBottom() - hitLane) - 8.0f;
    const auto yOf = [=] (int value) { return jmap ((float) value, 0.0f, 127.0f, trackTop, trackBottom); };
    const auto last = engine.drumHits.pedalPosition();

    {
        const auto track = Rectangle<float> ((float) barArea.getX() + 4.0f, trackTop, 18.0f, trackBottom - trackTop);
        g.setColour (ui::bg0);
        g.fillRect (track);
        g.setColour (ui::lineSoft);
        g.drawRect (track, 1.0f);
        g.setFont (ui::caption());
        g.setColour (ui::text3);
        g.drawText ("Open", Rectangle<float> (track.getRight() + 8.0f, trackTop - 4.0f, 44.0f, 12.0f), Justification::centredLeft);
        g.drawText ("Closed", Rectangle<float> (track.getRight() + 8.0f, trackBottom - 8.0f, 44.0f, 12.0f), Justification::centredLeft);

        if (last >= 0)
        {
            const auto y = yOf (last);
            g.setColour (ui::bg5);
            g.fillRect (track.withTop (y).reduced (1.0f, 0.0f).withTrimmedBottom (1.0f));
            g.setColour (ui::text1);
            g.fillRect (track.getX() - 3.0f, y - 1.0f, track.getWidth() + 6.0f, 2.0f);
            g.setFont (ui::numbers (13.0f, ui::Weight::bold));
            g.drawText (String (last), Rectangle<float> (track.getRight() + 8.0f, jlimit (trackTop + 12.0f, trackBottom - 28.0f, y - 9.0f), 40.0f, 18.0f), Justification::centredLeft);
        }
    }

    // the picture: the last twenty seconds, newest at the right
    const auto plot = plotArea.toFloat();
    g.setColour (ui::bg0);
    g.fillRect (plot);
    g.setColour (ui::lineSoft);
    g.drawRect (plot, 1.0f);

    const auto left = plot.getX() + 30.0f, right = plot.getRight() - 8.0f;
    const auto xOf = [=, this] (double at) { return right - (float) ((shownUntil - at) / span) * (right - left); };

    g.setFont (ui::small());

    for (const auto value : { 0, 32, 64, 96, 127 })
    {
        g.setColour (ui::lineSoft);
        g.fillRect (left, yOf (value), right - left, 1.0f);
        g.setColour (ui::text3);
        g.drawText (String (value), Rectangle<float> (plot.getX(), yOf (value) - 7.0f, 26.0f, 14.0f), Justification::centredRight);
    }

    for (int seconds = 5; seconds < (int) span; seconds += 5)
    {
        const auto x = xOf (shownUntil - seconds);
        g.setColour (ui::lineSoft);
        g.fillRect (x, trackTop, 1.0f, plot.getBottom() - trackTop - 4.0f);
        g.setColour (ui::text3);
        g.drawText (String (seconds) + " s ago", Rectangle<float> (x + 4.0f, plot.getY() + 2.0f, 60.0f, 12.0f), Justification::centredLeft);
    }

    const auto laneTop = plot.getBottom() - (float) hitLane;
    g.setColour (ui::lineSoft);
    g.fillRect (left, laneTop, right - left, 1.0f);
    g.setColour (ui::dimText);
    g.drawText ("hits", Rectangle<float> (plot.getX(), laneTop + 6.0f, 26.0f, 14.0f), Justification::centredRight);

    if (events.empty())
    {
        g.setColour (ui::dimText);
        g.setFont (ui::body());
        g.drawText ("Nothing received yet.", plotArea.withTrimmedBottom (hitLane), Justification::centred);
        return;
    }

    g.saveState();
    g.reduceClipRegion (Rectangle<float> (left - 4.0f, plot.getY(), right - left + 8.0f, plot.getHeight()).getSmallestIntegerContainer());

    // the pedal's path: it stays where it was last reported until the next report
    Path path;
    auto started = false;
    auto lastLabelX = -1000.0f;

    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& e = events[i];

        if (! e.pedal || e.at < shownUntil - span - 30.0 || e.at > shownUntil)
            continue;

        const auto x = xOf (e.at), y = yOf (e.value);

        if (! started)   path.startNewSubPath (x, y);
        else             { path.lineTo (x, path.getCurrentPosition().y); path.lineTo (x, y); }

        started = true;
    }

    if (started)
    {
        path.lineTo (right, path.getCurrentPosition().y);
        g.setColour (ui::tick);
        g.strokePath (path, PathStrokeType (1.0f));
    }

    for (size_t i = 0; i < events.size(); ++i)
    {
        const auto& e = events[i];

        if (e.at < shownUntil - span || e.at > shownUntil)
            continue;

        const auto x = xOf (e.at);

        if (e.pedal)
        {
            g.setColour (HatTrace::withHit (events, i) ? hatColours::withHit : hatColours::alone);
            g.fillEllipse (x - 3.0f, yOf (e.value) - 3.0f, 6.0f, 6.0f);
        }
        else
        {
            g.setColour (hatColours::hit);
            g.fillRect (x - 1.0f, laneTop + 3.0f, 2.0f, 9.0f);

            if (x - lastLabelX > 20.0f)   // (a number for each hit that has room for one)
            {
                g.setFont (ui::scale());
                g.drawText (String (e.note), Rectangle<float> (x - 12.0f, laneTop + 12.0f, 24.0f, 12.0f), Justification::centred);
                lastLabelX = x;
            }
        }
    }

    g.restoreState();
}

//==============================================================================
RemotePanel::RemotePanel (Remote& r) : remote (r), address (r.address())
{
    if (address.isNotEmpty())
        code = makeQrCode (address);

    for (auto* c : std::initializer_list<Component*> { &nameBox, &passwordBox, &listedButton, &clearPassword })
        addAndMakeVisible (c);

    nameBox.setFont (ui::body());
    nameBox.setText (remote.roomName(), dontSendNotification);
    nameBox.setTooltip ("What this room is called on phones");
    const auto applyName = [this] { remote.setRoomName (nameBox.getText()); nameBox.setText (remote.roomName(), dontSendNotification); };
    nameBox.onReturnKey = applyName;
    nameBox.onFocusLost = applyName;

    listedButton.setTooltip ("On: phones in other rooms on this network see this one and can move to it. Off: it is private, reached only by its address or QR code.");
    listedButton.onClick = [this] { remote.setListed (listedButton.getToggleState()); refresh(); };

    passwordBox.setFont (ui::body());
    passwordBox.setPasswordCharacter (0x2022);
    passwordBox.setTooltip ("Phones must type this before they are let in. Setting a new one asks every phone again.");
    const auto applyPassword = [this]
    {
        if (passwordBox.getText().isNotEmpty())
        {
            remote.setPassword (passwordBox.getText());
            passwordBox.clear();
            refresh();
        }
    };
    passwordBox.onReturnKey = applyPassword;
    passwordBox.onFocusLost = applyPassword;

    ui::setStyle (clearPassword, "ghost");
    clearPassword.setTooltip ("Let phones in without a password");
    clearPassword.onClick = [this] { remote.setPassword ({}); refresh(); };

    refresh();
    baseHeight = (code.isValid() ? 392 : 150) + 168;
    setSize (300, baseHeight);
}

RemotePanel::~RemotePanel() = default;

void RemotePanel::setGuide (std::function<bool (GuideCaption&)> fill, std::function<void (int, int)> press)
{
    guideFill = std::move (fill);
    cap = std::make_unique<GuideCaption>();
    cap->onPress = [press] (firstrun::Action a, int cause) { if (press != nullptr) press ((int) a, cause); };
    addChildComponent (*cap);
    timerCallback();
    startTimer (250);   // (the guide's words, four times a second)
}

void RemotePanel::timerCallback()
{
    if (cap == nullptr || guideFill == nullptr || ! code.isValid() || ! guideFill (*cap))
    {
        if (cap != nullptr && cap->isVisible())
        {
            cap->setVisible (false);
            setSize (300, baseHeight);
            repaint();
        }

        return;
    }

    const auto size = cap->panelSize();
    const auto& shown = cap->content();
    const auto wanted = baseHeight + size.y + 24;

    if (getHeight() != wanted)
        setSize (300, wanted);   // (the call-out follows its content)

    // under the address pill, arrow up at the code
    GuideCaption::Placement p;
    p.panel = { 16, baseHeight - 16 + 14, size.x, size.y };
    p.side = GuideCaption::Side::below;
    p.arrowAt = qrBox.getCentreX() - p.panel.getX();
    cap->setPlacement (p);

    if (! cap->isVisible())
    {
        cap->setVisible (true);
        repaint();
    }

    if (const auto key = shown.title + shown.line; key != capKey)
    {
        capKey = key;
        cap->fadeIn();
        AccessibilityHandler::postAnnouncement (shown.title + ". " + shown.line, AccessibilityHandler::AnnouncementPriority::medium);
    }
}

void RemotePanel::paintOverChildren (Graphics& g)
{
    if (cap == nullptr || ! cap->isVisible() || qrBox.isEmpty())
        return;

    g.setColour (Colours::white);   // (the ring, 4 pt outside the code)
    g.drawRoundedRectangle (qrBox.toFloat().expanded (4.0f), 10.0f, 2.0f);
}

void RemotePanel::refresh()
{
    listedButton.setToggleState (remote.isListed(), dontSendNotification);
    passwordBox.setTextToShowWhenEmpty (remote.hasPassword() ? "Set. Type a new one to change it" : "None. Type one to set it", ui::dimText);
    clearPassword.setVisible (remote.hasPassword());
    resized();
    repaint();
}

void RemotePanel::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (26);                                   // the heading

    nameLabel = area.removeFromTop (16);
    nameBox.setBounds (area.removeFromTop (ui::controlHeight));
    area.removeFromTop (8);
    listedButton.setBounds (area.removeFromTop (ui::controlHeight));
    area.removeFromTop (6);
    passwordLabel = area.removeFromTop (16);
    auto row = area.removeFromTop (ui::controlHeight);

    if (clearPassword.isVisible())
    {
        clearPassword.setBounds (row.removeFromRight (70));
        row.removeFromRight (6);
    }

    passwordBox.setBounds (row);
    area.removeFromTop (12);
    noteArea = area.removeFromTop (address.isEmpty() ? 80 : 52);
    codeArea = area;
    qrBox = code.isValid() ? codeArea.withHeight (252).withSizeKeepingCentre (240, 240) : Rectangle<int>();
}

void RemotePanel::paint (Graphics& g)
{
    auto area = getLocalBounds().reduced (16);

    g.setColour (ui::text);
    g.setFont (ui::title());
    g.drawText ("This room", area.removeFromTop (22), Justification::centredLeft);

    drawCaption (g, "Name", nameLabel);
    drawCaption (g, "Password", passwordLabel);

    g.setColour (ui::text2);
    g.setFont (ui::body());

    if (address.isEmpty())
    {
        g.drawFittedText ("Connect this computer to Wi-Fi (the same network as the phones), then open this panel again.",
                          noteArea, Justification::topLeft, 4, 1.0f);
        return;
    }

    g.drawFittedText ("On the same Wi-Fi as this computer, scan this with a phone's camera. Each person picks their name and controls their own sound and mix.",
                      noteArea, Justification::topLeft, 3, 1.0f);

    auto lower = codeArea;

    if (code.isValid())
    {
        const auto box = lower.removeFromTop (252).withSizeKeepingCentre (240, 240);
        g.setColour (Colours::white);   // (a QR code needs its white ground to be read)
        g.fillRoundedRectangle (box.toFloat(), ui::cornerLarge);
        g.setImageResamplingQuality (Graphics::lowResamplingQuality);
        g.drawImage (code, box.reduced (10).toFloat());
    }

    // the address, for anyone who would rather type it
    const auto pill = lower.removeFromTop (30).toFloat().reduced (14.0f, 1.0f);
    g.setColour (ui::bg0);
    g.fillRoundedRectangle (pill, ui::corner);
    g.setColour (ui::lineSoft);
    g.drawRoundedRectangle (pill.reduced (0.5f), ui::corner, 1.0f);
    g.setColour (ui::text1);
    g.setFont (ui::font (12.0f, ui::Weight::medium));
    g.drawText (address, pill, Justification::centred);
}

//==============================================================================
MasterControls::MasterControls (Engine& e)  : engine (e)
{
    pt::markTree (*this);   // (on the Studio's shell strip, in the Stage's look)
    addAndMakeVisible (volume);
    volume.setRange (-60.0, 6.0, 0.1);
    volume.setTextValueSuffix (" dB");
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.setTextBoxStyle (Slider::TextBoxRight, false, textBoxWidth, ui::controlHeight);
    volume.setTooltip ("The level of everything that leaves Live Room. Drag to change it, double-click to return to 0 dB, click the number to type one.");
    ui::setHelp (volume, "Output master");
    volume.onValueChange = [this] { engine.setMasterDb ((float) volume.getValue()); };
    setTooltip ("The output level after the limiter, in dB below full scale, with the highest it has reached lately. Lim: an orange outline while the limiter is holding the output down; filled orange when it is holding it down hard (too loud).");
    ui::setHelp (*this, "Output meter");
}

void MasterControls::resized()
{
    // "Output", the meter over its scale, the limiter light, then the fader and its number.
    auto area = getLocalBounds();
    const auto compact = getWidth() < width;
    labelArea = area.removeFromLeft (pt::width (pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f), compact ? "OUT" : "OUTPUT") + 8);   // (as wide as its word, in the Stage's label type)
    const auto box = compact ? 52 : textBoxWidth, run = compact ? 64 : 76;
    volume.setTextBoxStyle (Slider::TextBoxRight, false, box, ui::controlHeight);
    volume.setBounds (area.removeFromRight (run + 6 + box).withSizeKeepingCentre (run + 6 + box, ui::controlHeight));
    area.removeFromRight (6);
    lightArea = area.removeFromRight (26).withSizeKeepingCentre (26, 14);
    area.removeFromRight (8);
    area.removeFromLeft (2);
    meterArea = { area.getX(), getHeight() / 2 - (compact ? 3 : 7), area.getWidth(), 6 };
    scaleArea = compact ? Rectangle<int>() : Rectangle<int> (area.getX(), meterArea.getBottom() + 1, area.getWidth(), 12);
}

void MasterControls::refresh()
{
    if (! volume.isMouseButtonDown() && ! approximatelyEqual ((float) volume.getValue(), engine.masterDb))
        volume.setValue (engine.masterDb, dontSendNotification);

    if (! approximatelyEqual (shownLevel, engine.masterLevel) || ! approximatelyEqual (shownLimit, engine.limiterDb)
        || peak.held > meterPosition (engine.masterLevel) + 0.001f || limState() != shownLim)
    {
        repaint (meterArea.expanded (1));
        repaint (lightArea);
    }
}

void MasterControls::paint (Graphics& g)
{
    pt::drawLabel (g, getWidth() < width ? "Out" : "Output", labelArea, pt::text3, Justification::centredLeft, pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));

    shownLevel = engine.masterLevel;
    shownLimit = engine.limiterDb;
    const auto at = meterPosition (shownLevel);
    pt::drawMeter (g, meterArea.toFloat(), at, false, peak.update (at));   // (the Stage's white meter)
    if (! scaleArea.isEmpty())
        ui::drawMeterScale (g, scaleArea.toFloat(), false);

    // the limiter light: orange (a caution, not a fault): an outline while the limiter is reducing the output, filled
    // while it is too loud (as the Mixes tab's Lim, ui::drawLimLight)
    shownLim = limState();
    ui::drawLimLight (g, lightArea, shownLim);
}

ui::LimState MasterControls::limState()
{
    const auto now = Time::getMillisecondCounter();

    if (engine.limiterDb >= Member::tooLoudDb)
        tooLoudUntil = now + Member::tooLoudHoldMs;

    if (tooLoudUntil != 0 && (int32) (tooLoudUntil - now) > 0)
        return ui::LimState::filled;

    return engine.limiterDb > 0.3f ? ui::LimState::outline : ui::LimState::off;
}

//==============================================================================
void StatusReadout::set (Colour newLight, const String& strong, const String& text, const String& number, Colour textColour)
{
    if (newLight == light && strong == strongText && text == plainText && number == numberText && textColour == colour)
        return;

    light = newLight;
    strongText = strong;
    plainText = text;
    numberText = number;
    colour = textColour;
    repaint();
}

int StatusReadout::idealWidth() const
{
    auto w = 8 + 8;

    if (strongText.isNotEmpty())   w += 6 + GlyphArrangement::getStringWidthInt (ui::font (11.0f, ui::Weight::bold), strongText) + 1;
    if (plainText.isNotEmpty())    w += 6 + GlyphArrangement::getStringWidthInt (ui::small(), plainText) + 1;
    if (numberText.isNotEmpty())   w += 6 + GlyphArrangement::getStringWidthInt (ui::numbers (11.0f, ui::Weight::medium), numberText) + 1;

    return w + 8;
}

int StatusReadout::nameCentre() const
{
    const auto bold = strongText.isNotEmpty();
    const auto name = bold ? strongText : plainText.upToFirstOccurrenceOf (String::fromUTF8 (" \xc2\xb7 "), false, false);
    const auto w = GlyphArrangement::getStringWidthInt (bold ? ui::font (11.0f, ui::Weight::bold) : ui::small(), name);
    return jmin (getWidth() - 8, 8 + 8 + 6 + w / 2);
}

void StatusReadout::paint (Graphics& g)
{
    const auto over = onClick != nullptr && isMouseOver();

    if (over)
    {
        g.setColour (ui::bg4);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), ui::corner);
    }

    auto area = getLocalBounds().reduced (8, 0);
    g.setColour (light);
    g.fillEllipse (area.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));

    // The number is always shown whole (it is the clock); the words before it share what is left.
    if (numberText.isNotEmpty())
    {
        const auto font = ui::numbers (11.0f, ui::Weight::medium);
        g.setColour (ui::text1);
        g.setFont (font);
        g.drawText (numberText, area.removeFromRight (GlyphArrangement::getStringWidthInt (font, numberText) + 1), Justification::centredRight, false);
        area.removeFromRight (6);
    }

    if (strongText.isNotEmpty())
    {
        const auto font = ui::font (11.0f, ui::Weight::bold);
        area.removeFromLeft (6);
        g.setColour (ui::text1);
        g.setFont (font);
        g.drawText (strongText, area.removeFromLeft (jmin (area.getWidth(), GlyphArrangement::getStringWidthInt (font, strongText) + 1)), Justification::centredLeft, true);
    }

    if (plainText.isNotEmpty() && area.getWidth() > 20)
    {
        area.removeFromLeft (6);
        g.setColour (over && colour == ui::text2 ? ui::text1 : colour);
        g.setFont (ui::small());
        g.drawText (plainText, area, Justification::centredLeft, true);
    }
}

void StatusReadout::mouseUp (const MouseEvent& e)
{
    if (onClick != nullptr && contains (e.getPosition()) && ! e.mods.isPopupMenu())
        onClick();
}

//==============================================================================
HelpLine::HelpLine()
{
    setInterceptsMouseClicks (true, false);
    startTimerHz (12);
}

void HelpLine::setIdleText (const String& newIdle)
{
    if (idle != newIdle)
    {
        idle = newIdle;
        repaint();
    }
}

void HelpLine::setMessage (const String& newMessage, Colour light, const String& newState)
{
    if (message != newMessage || state != newState || light != messageLight)
    {
        message = newMessage;
        state = newState;
        messageLight = light;
        repaint();
    }
}

void HelpLine::setJob (const String& words, double fraction, bool dim, const String& action)
{
    if (words != jobWords || action != jobAction || dim != jobDim || std::abs (fraction - jobFraction) > 0.002)
    {
        jobWords = words;
        jobAction = action;
        jobDim = dim;
        jobFraction = fraction;
        repaint();
    }
}

void HelpLine::setNeed (const Need& now)
{
    if (! (need == now))
    {
        need = now;
        setTitle ((need.who + " " + need.strong + " " + need.rest).trim());
        repaint();
    }
}

int HelpLine::linkAt (Point<int> at) const
{
    return fixArea.contains (at) ? 1 : moreArea.contains (at) ? 2 : noteArea.contains (at) ? 3 : 0;
}

void HelpLine::mouseMove (const MouseEvent& e)
{
    if (const auto now = linkAt (e.getPosition()); now != overLink)
    {
        overLink = now;
        setMouseCursor (now != 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void HelpLine::mouseExit (const MouseEvent&)
{
    if (std::exchange (overLink, 0) != 0)
        repaint();
}

void HelpLine::timerCallback()
{
    if (! isShowing())
        return;

    // What is under the pointer, in any of the app's windows: the nearest thing, going up from it, that has
    // something to say. Its sentence is its "help" property or its tooltip; its name is its "helpName", or what a button is called.
    String newName, newText;

    auto* under = pretendUnder != nullptr ? pretendUnder.getComponent() : Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();

    for (auto* c = under; c != nullptr && c != this; c = c->getParentComponent())
    {
        newName = c->getProperties()[ui::helpNameId].toString();
        newText = c->getProperties()[ui::helpTextId].toString();

        if (newText.isEmpty())
            if (auto* client = dynamic_cast<TooltipClient*> (c))
                newText = client->getTooltip();

        if (newName.isEmpty() && newText.isNotEmpty())
            if (auto* button = dynamic_cast<Button*> (c))
                newName = button->getButtonText().isNotEmpty() ? button->getButtonText() : button->getName();

        if (newName.isNotEmpty() || newText.isNotEmpty())
            break;
    }

    if (newName != name || newText != text)
    {
        name = newName;
        text = newText;
        repaint();
    }
}

/*  A help sentence in the width there is: whole if it fits, else as many whole sentences as fit, else whole words and an
    ellipsis; never cut mid-word (beginner-advocate, 2026-12-17: "Gain is set on t..."). */
static String fittedHelp (const Font& f, const String& text, int width)
{
    const auto fits = [&] (const String& t) { return GlyphArrangement::getStringWidthInt (f, t) + 1 <= width; };

    if (fits (text))
        return text;

    for (auto end = text.lastIndexOf (". "); end > 0; end = text.substring (0, end).lastIndexOf (". "))
        if (fits (text.substring (0, end + 1)))
            return text.substring (0, end + 1);

    auto words = StringArray::fromTokens (text, " ", "");

    while (words.size() > 1)
    {
        words.remove (words.size() - 1);
        const auto t = words.joinIntoString (" ").trimCharactersAtEnd (",;:") + String::fromUTF8 ("\xe2\x80\xa6");

        if (fits (t))
            return t;
    }

    return {};
}

void HelpLine::paint (Graphics& g)
{
    g.fillAll (footerLook ? pt::bg0 : ui::bg3);
    g.setColour (footerLook ? pt::bg0 : ui::lineDark);
    g.fillRect (0, 0, getWidth(), 1);
    auto area = getLocalBounds().withTrimmedTop (1).reduced (8, 0);

    // the left end: what needs fixing, on its own ground, always whole; beside it, in grey, what is so and no fault
    fixArea = moreArea = noteArea = {};
    needCut = false;

    const auto widthIn = [] (const Font& f, const String& t) { return t.isEmpty() ? 0 : GlyphArrangement::getStringWidthInt (f, t) + 1; };
    const auto link = [&] (Rectangle<int>& r, const String& t, int which)
    {
        const auto box = r.removeFromLeft (widthIn (ui::small(), t));
        g.setColour (overLink == which ? Colours::white : ui::text1);
        g.setFont (ui::small());
        g.drawText (t, box, Justification::centredLeft, false);
        g.fillRect (box.getX(), box.getCentreY() + 7, box.getWidth() - 1, 1);
        return box.expanded (3, 0).withTop (0).withBottom (getHeight());
    };

    if (need.who.isNotEmpty())
    {
        const auto small = ui::small(), strong = ui::font (11.0f, ui::Weight::bold);
        const auto more = need.more > 0 ? String (need.more) + " more" : String();
        const auto links = (need.action.isNotEmpty() ? 8 + widthIn (small, need.action) : 0) + (more.isNotEmpty() ? 12 + widthIn (small, more) : 0);
        const auto words = widthIn (small, need.who + " ") + widthIn (strong, need.strong) + 4 + widthIn (small, need.rest);
        auto r = Rectangle<int> (0, 1, jmin (getWidth(), 8 + 14 + words + links + 12), getHeight() - 1);
        needCut = 8 + 14 + words + links + 12 > getWidth();
        area.setLeft (r.getRight() + 10);
        g.setColour (Colour (0xff3a2a16));
        g.fillRect (r);
        r.removeFromLeft (8);
        r.removeFromRight (12);
        const Colour orange (0xfff0a24c);
        g.setColour (ui::warn);
        g.fillEllipse (r.removeFromLeft (7).toFloat().withSizeKeepingCentre (7.0f, 7.0f));
        r.removeFromLeft (7);
        auto text = r.removeFromLeft (r.getWidth() - links);
        g.setColour (orange);
        g.setFont (small);
        g.drawText (need.who, text.removeFromLeft (widthIn (small, need.who + " ")), Justification::centredLeft, false);
        g.setFont (strong);
        g.drawText (need.strong, text.removeFromLeft (widthIn (strong, need.strong) + 4), Justification::centredLeft, false);
        g.setFont (small);
        g.drawText (need.rest, text, Justification::centredLeft, true);

        if (need.action.isNotEmpty())
        {
            r.removeFromLeft (8);
            fixArea = link (r, need.action, 1);
        }

        if (more.isNotEmpty())
        {
            r.removeFromLeft (12);
            moreArea = link (r, more, 2);
        }
    }

    if (need.note.isNotEmpty())
    {
        const auto width = 8 + widthIn (ui::small(), need.note) + (need.noteAction.isNotEmpty() ? 8 + widthIn (ui::small(), need.noteAction) : 0) + 10;

        if (width <= area.getRight() - (area.getX() - 8))
        {
            auto r = Rectangle<int> (need.who.isNotEmpty() ? area.getX() - 6 : 0, 1, width, getHeight() - 1);
            area.setLeft (r.getRight() + 10);
            g.setColour (ui::bg4);
            g.fillRect (r);
            r.removeFromLeft (8);
            g.setColour (ui::text1);
            g.setFont (ui::small());
            g.drawText (need.note, r.removeFromLeft (widthIn (ui::small(), need.note)), Justification::centredLeft, false);

            if (need.noteAction.isNotEmpty())
            {
                r.removeFromLeft (8);
                noteArea = link (r, need.noteAction, 3);
            }
        }
    }

    if (area.getWidth() < 40)
    {
        messageArea = {};
        return;
    }

    // the right-hand end: whether everything is saved, and before it the latest message with its light
    if (state.isNotEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (state, area.removeFromRight (GlyphArrangement::getStringWidthInt (ui::small(), state) + 2), Justification::centredRight, false);
        area.removeFromRight (12);
    }

    messageArea = {};

    if (message.isNotEmpty())
    {
        const auto dismissable = onDismiss != nullptr;
        const auto width = jmin (area.getWidth() * 3 / 5, GlyphArrangement::getStringWidthInt (ui::small(), message) + 16 + (dismissable ? 16 : 0));
        messageArea = area.removeFromRight (width);
        area.removeFromRight (12);
        auto r = messageArea;
        g.setColour (messageLight);
        g.fillEllipse (r.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
        r.removeFromLeft (6);

        if (dismissable)   // a small cross: a click puts the message away
        {
            const auto c = r.removeFromRight (14).toFloat().getCentre();
            g.setColour (ui::text3);
            g.drawLine (c.x - 3.0f, c.y - 3.0f, c.x + 3.0f, c.y + 3.0f, 1.2f);
            g.drawLine (c.x - 3.0f, c.y + 3.0f, c.x + 3.0f, c.y - 3.0f, 1.2f);
        }

        g.setColour (ui::text1);
        g.setFont (ui::small());
        g.drawText (message, r, Justification::centredLeft, true);
    }

    // before the message: a song being imported, from any song and tab: the words, a small bar, Cancel
    jobArea = jobActionArea = {};

    if (jobWords.isNotEmpty())
    {
        const auto small = ui::small(), strong = ui::font (11.0f, ui::Weight::bold);
        const auto width = widthIn (small, jobWords) + 8 + 40 + (jobAction.isNotEmpty() ? 10 + widthIn (strong, jobAction) : 0);

        if (width < area.getWidth() / 2)
        {
            auto r = area.removeFromRight (width);
            area.removeFromRight (16);
            jobArea = r;
            g.setColour (ui::text2);
            g.setFont (small);
            g.drawText (jobWords, r.removeFromLeft (widthIn (small, jobWords)), Justification::centredLeft, false);
            r.removeFromLeft (8);
            const auto bar = r.removeFromLeft (40).toFloat().withSizeKeepingCentre (40.0f, 3.0f);
            g.setColour (ui::text3.withAlpha (0.35f));
            g.fillRect (bar);
            g.setColour (ui::text1.withAlpha (jobDim ? 0.45f : 0.9f));
            g.fillRect (bar.withWidth (bar.getWidth() * (float) jlimit (0.0, 1.0, jobFraction)));

            if (jobAction.isNotEmpty())
            {
                r.removeFromLeft (10);
                jobActionArea = r.withTop (0).withBottom (getHeight());
                g.setColour (ui::text1);
                g.setFont (strong);
                g.drawText (jobAction, r, Justification::centredLeft, false);
            }

            jobArea = jobArea.withTop (0).withBottom (getHeight()).withRight (jobActionArea.isEmpty() ? jobArea.getRight() : jobActionArea.getX());
        }
    }

    // the left: the name of what is under the pointer, in bold, and a sentence about it
    if (name.isEmpty() && text.isEmpty())
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (fittedHelp (ui::small(), idle, area.getWidth()), area, Justification::centredLeft, false);
        return;
    }

    if (name.isNotEmpty())
    {
        const auto font = ui::font (11.0f, ui::Weight::bold);
        g.setColour (ui::text1);
        g.setFont (font);
        g.drawText (name, area.removeFromLeft (jmin (area.getWidth(), GlyphArrangement::getStringWidthInt (font, name) + 2)), Justification::centredLeft, true);
        area.removeFromLeft (10);
    }

    g.setColour (ui::text2);
    g.setFont (ui::small());
    g.drawText (fittedHelp (ui::small(), text, area.getWidth()), area, Justification::centredLeft, false);
}

void HelpLine::mouseUp (const MouseEvent& e)
{
    switch (linkAt (e.getPosition()))
    {
        case 1:   if (onFix != nullptr)  onFix();   return;
        case 2:   if (onMore != nullptr) onMore (localAreaToGlobal (moreArea));   return;
        case 3:   if (onNote != nullptr) onNote();  return;
        default:  break;
    }

    if (onJobAction != nullptr && jobActionArea.contains (e.getPosition()))
    {
        onJobAction (jobAction);
        return;
    }

    if (onJobWords != nullptr && jobArea.contains (e.getPosition()))
    {
        onJobWords();
        return;
    }

    if (onDismiss != nullptr && messageArea.contains (e.getPosition()))
        onDismiss();
}

//==============================================================================
/** THE SIGN beside Record take (Design/03-stage.md S3.1): "1 left out", "2 to fix". A reading with a list behind it: it
    never stops a recording. During a band take it stands left of the clock instead, on every tab. */
class NeedsSign final : public Button
{
public:
    NeedsSign() : Button ("needs")   { setWantsKeyboardFocus (false); setMouseCursor (MouseCursor::PointingHandCursor); }

    void set (const String& words, const String& help)
    {
        if (words != getButtonText())
            setButtonText (words);

        setTitle (words);
        ui::setHelp (*this, words + ".", help);
    }

    int idealWidth() const   { return 8 + 6 + 6 + GlyphArrangement::getStringWidthInt (ui::small(), getButtonText()) + 1 + 8; }

    void paintButton (Graphics& g, bool over, bool) override
    {
        const auto box = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Colour (over ? 0xff4a3519 : 0xff3a2a16));
        g.fillRoundedRectangle (box, ui::corner);
        g.setColour (Colour (0xff7a5424));
        g.drawRoundedRectangle (box, ui::corner, 1.0f);
        auto r = getLocalBounds().withTrimmedLeft (8);
        g.setColour (ui::warn);
        g.fillEllipse (r.removeFromLeft (6).toFloat().withSizeKeepingCentre (6.0f, 6.0f));
        g.setColour (Colour (0xfff0a24c));
        g.setFont (ui::small());
        g.drawText (getButtonText(), r.withTrimmedLeft (6), Justification::centredLeft, false);
    }
};

//==============================================================================
/** RECORD TAKE, in the Stage and Mixer toolbar: the one record action. One press records every player of the
    band at once, as one take, into the song named beside it (captioned "Song": the song the take is recorded into);
    while it records, the same button stops it and says which take this is. The song's name opens the list of songs,
    and "New song...", which opens a field for its name. (Owner's review, 2026-12-08: the caption was "Into".)
*/
class RecordBandControl final : public Component,
                                public SettableTooltipClient
{
public:
    explicit RecordBandControl (Engine& e)  : engine (e)
    {
        setComponentID ("recordBand");
        setWantsKeyboardFocus (false);
        refresh();
    }

    static constexpr int captionWidth = 42, songWidth = 150, narrowSongWidth = 80, pressWidth = 130,
                         width = captionWidth + songWidth + 6 + pressWidth, noCaptionWidth = songWidth + 6 + pressWidth,
                         narrowWidth = narrowSongWidth + 6 + pressWidth;
    inline static const String caption = "Song";
    inline static const String songHelp = "Record take records into this song. Click: choose another, or start a new song";
    inline static const String newSongHint = "New song's name";
    inline static const String newSongHelp = "Record take records into this song. Return: make it · Escape: keep the song you had";

    /** Giving way: on the Mixes tab with many players the "Song" caption goes and the song menu narrows to 80 px
        (narrow); on a narrow Stage only the caption goes (noCaption). */
    bool narrow = false, noCaption = false;
    int currentWidth() const           { return captionW() + songW() + 6 + pressWidth; }
    int captionW() const               { return narrow || noCaption ? 0 : captionWidth; }
    int songW() const                  { return narrow ? narrowSongWidth : songWidth; }

    Rectangle<int> captionArea() const { return getLocalBounds().withWidth (captionW()); }
    Rectangle<int> songArea() const    { return getLocalBounds().withTrimmedLeft (captionW()).withWidth (songW()).withSizeKeepingCentre (songW(), ui::controlHeight); }
    TextEditor* songField() const      { return box.get(); }   // (a test copy: the new song's name field, while it is open)
    Rectangle<int> pressArea() const   { return getLocalBounds().removeFromRight (pressWidth).withSizeKeepingCentre (pressWidth, ui::largeHeight); }

    /** Call when the Studio says something changed, and a few times a second while recording. */
    void refresh()
    {
        auto& studio = engine.studio();
        const auto recording = studio.isRecording();
        String now;

        if (recording)
        {
            const auto take = studio.isRecordingBand() ? studio.recordingTakeName() : String();
            now = studio.isCountingIn() ? String ("Count-in") : take.isNotEmpty() ? "Recording " + take.toLowerCase() : String ("Recording");
            now << "|" << (studio.currentSong().isNotEmpty() ? studio.currentSong() : String ("Untitled"));
        }
        else
        {
            now = "idle|" + studio.currentSong();
        }

        if (recording != wasRecording)
        {
            // It has just started or stopped. For a second after that, presses are ignored: a second press that
            // was meant as part of the first (a double tap, a bouncing pad) must not stop what it started.
            wasRecording = recording;
            changedAt = Time::getMillisecondCounter();
        }

        if (now != shown)
        {
            shown = now;
            repaint();
        }
    }

    bool typing() const   { return box != nullptr; }
    std::function<void()> onStart;   // just before a band take starts

    /** What the button does: starts a band take, or stops whatever is recording. One press does one thing:
        anything within a second of the recording having started or stopped is not a new press.
    */
    void press()
    {
        auto& studio = engine.studio();

        if (Time::getMillisecondCounter() - changedAt < 1000 || (engine.members.isEmpty() && ! studio.isRecording()))
            return;

        changedAt = Time::getMillisecondCounter();

        if (studio.isRecording())
        {
            studio.stop();
        }
        else
        {
            studio.clearMessage();   // (a fresh try: if it can't start, the reason shows in the line along the bottom)

            if (onStart != nullptr)
                onStart();

            studio.recordBand();
        }

        refresh();
    }

    void paint (Graphics& g) override
    {
        auto& studio = engine.studio();
        const auto recording = studio.isRecording();
        const auto over = isMouseOver (true);
        const auto first = shown.upToFirstOccurrenceOf ("|", false, false), second = shown.fromFirstOccurrenceOf ("|", false, false);
        const auto press = pressArea().toFloat().reduced (0.5f);
        const auto overPress = over && pressArea().contains (getMouseXYRelative());

        // "Song", and the song the take is recorded into, drawn as a menu
        if (captionW() > 0)
            drawCaption (g, caption, captionArea().withTrimmedRight (6), Justification::centredRight);

        if (box == nullptr)
        {
            const auto song = songArea().toFloat().reduced (0.5f);
            const auto overSong = over && ! recording && songArea().contains (getMouseXYRelative());
            g.setColour (recording ? ui::bg3 : overSong ? ui::bg5 : ui::bg4);
            g.fillRoundedRectangle (song, ui::corner);
            g.setColour (ui::lineCtl);
            g.drawRoundedRectangle (song, ui::corner, 1.0f);
            g.setColour (recording ? ui::textOff : ui::text1);
            g.setFont (ui::body());
            g.drawText (second.isNotEmpty() ? second : String ("Untitled"), songArea().withTrimmedLeft (6).withTrimmedRight (18), Justification::centredLeft, true);
            g.setColour (recording ? ui::textOff : ui::text3);
            Path arrow;
            const auto cx = song.getRight() - 9.0f, cy = song.getCentreY();
            arrow.addTriangle (cx - 3.0f, cy - 1.6f, cx + 3.0f, cy - 1.6f, cx, cy + 1.8f);
            g.fillPath (arrow);
        }

        // the button: a red dot while idle; filled red, and the stop button, while recording
        const auto nobody = engine.members.isEmpty() && ! recording;
        g.setColour (recording ? (overPress ? ui::rec.brighter (0.1f) : ui::rec) : nobody ? ui::bg3 : overPress ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (press, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (press, ui::corner, 1.0f);

        const auto words = recording ? first : String ("Record take");
        const auto font = ui::font (12.0f, ui::Weight::medium);
        const auto wordsWidth = GlyphArrangement::getStringWidth (font, words);
        auto x = press.getCentreX() - (10.0f + 6.0f + wordsWidth) * 0.5f;
        const auto blinkOff = studio.isCountingIn() && (Time::getMillisecondCounter() / 250) % 2 == 1;   // the count-in blinks twice a second
        g.setColour (recording ? Colours::white.withAlpha (blinkOff ? 0.35f : 1.0f) : nobody ? ui::recDim : ui::rec);
        g.fillEllipse (x, press.getCentreY() - 5.0f, 10.0f, 10.0f);
        g.setColour (recording ? Colours::white : nobody ? ui::textOff : ui::text1);
        g.setFont (font);
        g.drawText (words, Rectangle<float> (x + 16.0f, press.getY(), wordsWidth + 2.0f, press.getHeight()), Justification::centredLeft, false);
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto onPress = pressArea().contains (e.getPosition());
        setTooltip (engine.studio().isRecording() ? (onPress ? "Stop recording (space bar)" : "The song this take is being recorded into")
                    : onPress ? (engine.members.isEmpty() ? "Add a player first." : "Record every player of the band at once, as one take, from the start of the song (R)")
                              : songHelp);
        getProperties().set (ui::helpNameId, onPress ? (engine.studio().isRecording() ? "Stop" : "Record take") : caption);
        setMouseCursor (onPress || songArea().contains (e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }

    void mouseExit (const MouseEvent&) override   { repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.getNumberOfClicks() > 1)   // (the second click of a double-click is not a new press)
            return;

        if (pressArea().contains (e.getPosition()))
            press();
        else if (songArea().contains (e.getPosition()) && ! engine.studio().isRecording())
            showSongs();
    }

    /** Opens the field for a new song's name, where the song's name is shown. */
    void startNewSong()
    {
        box = std::make_unique<TextEditor>();
        addAndMakeVisible (*box);
        box->setFont (ui::body());
        box->setIndents (6, 0);
        box->setJustification (Justification::centredLeft);
        box->setTextToShowWhenEmpty (newSongHint, ui::text3);
        box->setText (studio::suggestSongName (engine), false);
        box->setTooltip (newSongHelp);
        box->getProperties().set (ui::helpNameId, newSongHint);
        box->getProperties().set (ui::helpTextId, newSongHelp);
        box->setBounds (songArea());
        box->selectAll();
        box->grabKeyboardFocus();

        const auto done = [this] (bool keep)
        {
            if (box == nullptr)
                return;

            const auto field = std::move (box);
            const auto name = field->getText().trim();

            if (keep && name.isNotEmpty())
                engine.studio().newSong (name);

            refresh();
            repaint();
        };

        box->onReturnKey = [done] { done (true); };
        box->onEscapeKey = [done] { done (false); };
        box->onFocusLost = [done] { done (false); };
        repaint();
    }

private:
    void showSongs()
    {
        auto& studio = engine.studio();
        const auto songs = studio.songTabs();
        PopupMenu menu;
        menu.addSectionHeader ("Record take records into");

        for (int i = 0; i < songs.size(); ++i)
            menu.addItem (i + 1, songs[i].isNotEmpty() ? songs[i] : String ("Untitled"), true, songs[i] == studio.currentSong());

        menu.addSeparator();
        menu.addItem (1000, "New song...");

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (songArea())),
                            [safe = SafePointer<RecordBandControl> (this), songs] (int result)
        {
            if (safe == nullptr)
                return;

            if (result == 1000)                       safe->startNewSong();
            else if (result > 0 && result <= songs.size())   safe->engine.studio().switchSong (songs[result - 1]);

            safe->refresh();
        });
    }

    Engine& engine;
    String shown;
    std::unique_ptr<TextEditor> box;
    bool wasRecording = false;
    uint32 changedAt = 0;
};

//==============================================================================
/*  THE MENU BAR. Every command has a row here: its name, the menu it is in, its key, and whether it only
    means something in the Studio. The keys are shown in the menus, which makes the menu bar the list of
    shortcuts. A command the Studio already does from the keyboard is done by handing the Studio that same
    key (so the menu and the key can never drift apart); the rest are done in MainComponent::perform.
*/
namespace
{
enum Commands : CommandID
{
    cmdNewSong = 0x2000, cmdRenameSong, cmdCloseSong, cmdExport, cmdShowSongFiles, cmdAddPlayer,
    cmdUndo, cmdRedo, cmdDuplicate, cmdDelete, cmdSelectAll, cmdSplit, cmdMuteClip, cmdSnap, cmdSplitTool,
    cmdStage, cmdMixer, cmdStudio, cmdSongMixer, cmdTrackEffects, cmdHelpLine, cmdZoomIn, cmdZoomOut, cmdZoomSel, cmdZoomFit, cmdTaller, cmdShorter, cmdFollow,
    cmdAudioTrack, cmdMidiTrack, cmdBus, cmdFolder, cmdMaster,
    cmdPlay, cmdRecord, cmdToStart, cmdPrevMarker, cmdNextMarker, cmdLoop, cmdPunch, cmdClick, cmdTap,
    cmdPrevScene, cmdNextScene, cmdUpdateScene, cmdSaveScene,
    cmdSettings, cmdAudioSettings, cmdCredits, cmdPhones, cmdMidiMonitor, cmdHatPedal, cmdDrumNotes, cmdMinimise, cmdZoomWindow,
    cmdCut, cmdCopy, cmdPaste, cmdPointer, cmdMuteTrack, cmdSoloTrack, cmdAddMarker, cmdInspector, cmdBrowser, cmdEditor,
    cmdMixerWhole, cmdEditorWhole, cmdEffectsWhole, cmdAppearance, cmdHearInput,
    cmdImportAudio, cmdImportMidi, cmdSetUpRoom, cmdImportLogic,
    firstOpenSong = 0x3000, firstCountIn = 0x3400, firstSavedPlayer = 0x3500
};

#if JUCE_WINDOWS
constexpr int winExitItem = 0x1f00;   // File > Exit on Windows: a plain menu item, below the commands and the lists
#endif

struct CommandRow
{
    CommandID id;
    const char* name;
    const char* menu;
    KeyPress key;
    bool studioOnly;        // only means something on the Studio tab: unavailable on the others
    bool sentAsKey;         // done by handing its key to the Studio's own keyboard handling
    const char* about;
};

const std::vector<CommandRow>& commandRows()
{
    const auto cmd = ModifierKeys::commandModifier, shift = ModifierKeys::shiftModifier, alt = ModifierKeys::altModifier;
    static const std::vector<CommandRow> rows
    {
        { cmdNewSong,       "New song",                 "File", KeyPress ('n', cmd, 0),           false, false, "A fresh song, in a tab of its own" },
        { cmdRenameSong,    "Rename song...",           "File", {},                               false, false, "Give the open song another name" },
        { cmdCloseSong,     "Put song away",            "File", KeyPress ('w', cmd, 0),           false, false, "Take the open song's tab away. The song is kept, and opens again from Open song" },
        { cmdImportAudio,   "Import audio...",          "File", KeyPress ('i', cmd | shift, 0),   false, false, "A song to play along to" },
        { cmdImportMidi,    "Import MIDI file...",      "File", KeyPress(),                       false, false, "Notes to play through a player's instrument: a song's drum part heard through the drummer's own kit" },
        { cmdImportLogic,   "Import Logic project...",  "File", KeyPress(),                       false, false, "A Logic Pro project, or a .zip of one, as a new song: its tracks and recordings, each where it was" },
        { cmdExport,        "Export...",                "File", KeyPress ('e', cmd, 0),           true,  true,  "Export the mix, or every track, as audio files" },
        { cmdShowSongFiles, "Show song files in Finder", "File", {},                              false, false, "The folder the open song's recordings are kept in" },
        { cmdAddPlayer,     "Add player...",            "File", KeyPress ('n', cmd | shift, 0),   false, false, "Add a drummer, guitarist, bassist, keyboard player or singer" },

        { cmdUndo,          "Undo",                     "Edit", KeyPress ('z', cmd, 0),           true,  true,  "Take back the last change to the song" },
        { cmdRedo,          "Redo",                     "Edit", KeyPress ('z', cmd | shift, 0),   true,  true,  "Put back what Undo took away" },
        { cmdDuplicate,     "Duplicate",                "Edit", KeyPress ('d', cmd, 0),           true,  true,  "A copy of the selected clips, straight after them" },
        { cmdDelete,        "Delete",                   "Edit", KeyPress (KeyPress::backspaceKey), true, true,  "Delete the selected clips" },
        { cmdCut,           "Cut",                      "Edit", KeyPress ('x', cmd, 0),           true,  true,  "Take the selected clips out, to paste them somewhere else" },
        { cmdCopy,          "Copy",                     "Edit", KeyPress ('c', cmd, 0),           true,  true,  "Keep a copy of the selected clips, to paste them somewhere else" },
        { cmdPaste,         "Paste",                    "Edit", KeyPress ('v', cmd, 0),           true,  true,  "Put the cut or copied clips at the playhead" },
        { cmdSelectAll,     "Select all",               "Edit", KeyPress ('a', cmd, 0),           true,  true,  "Select every clip" },
        { cmdSplit,         "Split at playhead",        "Edit", KeyPress ('t', cmd, 0),           true,  true,  "Cut the selected clips where the playhead is" },
        { cmdMuteClip,      "Mute clip",                "Edit", KeyPress ('0'),                   true,  false, "Silence the selected clips, or let them sound again" },
        { cmdPointer,       "Pointer",                  "Edit", KeyPress ('1'),                   true,  false, "Select, move, trim and fade clips" },
        { cmdSplitTool,     "Split tool",               "Edit", KeyPress ('4'),                   true,  false, "Click a clip to cut it there" },
        { cmdSnap,          "Snap",                     "Edit", KeyPress ('n'),                   true,  true,  "Moves and cuts snap to the grid" },

        { cmdStage,         "Stage",                    "View", KeyPress ('1', cmd, 0),           false, false, "The room: who is playing what" },
        { cmdMixer,         "Main mix",                 "View", KeyPress ('2', cmd, 0),           false, false, "The Stage's Main mix tab: what the room hears, and where it plays" },
        { cmdStudio,        "Studio",                   "View", KeyPress ('3', cmd, 0),           false, false, "The song: its tracks, takes and timeline" },
        { cmdInspector,     "Inspector",                "View", KeyPress ('i'),                   true,  true,  "The panel at the left: everything about the track or clip you clicked last" },
        { cmdBrowser,       "Browser",                  "View", KeyPress ('b'),                   true,  true,  "The panel at the right: the song's recordings, to drag onto a track" },
        { cmdSongMixer,     "Song mixer",               "View", KeyPress ('x'),                   true,  true,  "A channel strip for every track of the song" },
        { cmdEditor,        "Editor",                   "View", KeyPress ('e'),                   true,  true,  "The notes of the MIDI clip you opened" },
        { cmdTrackEffects,  "Track effects",            "View", KeyPress ('d'),                   true,  true,  "The effects of the track you clicked last, with their own controls" },
        { cmdMixerWhole,    "Song mixer",               "View", KeyPress ('x', shift, 0),         true,  true,  "The Song mixer, the whole height of the Studio" },
        { cmdEditorWhole,   "Editor",                   "View", KeyPress ('e', shift, 0),         true,  true,  "The Editor, the whole height of the Studio" },
        { cmdEffectsWhole,  "Track effects",            "View", KeyPress ('d', shift, 0),         true,  true,  "Track effects, the whole height of the Studio" },
        { cmdHelpLine,      "Hover help",               "View", KeyPress ('?'),                   false, false, "The line along the bottom that says what is under the pointer" },
        { cmdZoomIn,        "Zoom in",                  "View", KeyPress ('=', cmd, 0),           true,  true,  "" },
        { cmdZoomOut,       "Zoom out",                 "View", KeyPress ('-', cmd, 0),           true,  true,  "" },
        { cmdZoomSel,       "Zoom to selection",        "View", KeyPress ('z'),                   true,  true,  "" },
        { cmdZoomFit,       "Zoom to fit",              "View", KeyPress ('z', shift, 0),         true,  true,  "" },
        { cmdTaller,        "Taller tracks",            "View", KeyPress ('=', cmd | alt, 0),     true,  false, "" },
        { cmdShorter,       "Shorter tracks",           "View", KeyPress ('-', cmd | alt, 0),     true,  false, "" },
        { cmdFollow,        "Follow playhead",          "View", KeyPress ('f'),                   true,  true,  "The view turns the page as the playhead reaches its edge" },

        { cmdMuteTrack,     "Mute track",               "Track", KeyPress ('m'),                  true,  false, "Silence the track you clicked last, or let it sound again. Changes what you hear, not what is recorded" },
        { cmdSoloTrack,     "Solo track",               "Track", KeyPress ('s'),                  true,  false, "Hear only the track you clicked last (and any other soloed track), or everything again" },
        { cmdHearInput,     "Hear the input",           "Track", KeyPress ('i', shift, 0),        true,  false, "An audio track's Hear it, as its headphones button: heard now, never; not heard, always" },
        { cmdAudioTrack,    "New audio track",          "Track", KeyPress ('t', cmd | shift, 0),  true,  false, "" },
        { cmdMidiTrack,     "New MIDI track",           "Track", KeyPress ('t', cmd | alt, 0),    true,  false, "" },
        { cmdBus,           "New bus",                  "Track", {},                              true,  false, "A track that other tracks play into, or send to" },
        { cmdFolder,        "New folder",               "Track", {},                              true,  false, "" },
        { cmdMaster,        "Add song master",          "Track", {},                              true,  false, "The last track of the song: everything passes through it" },

        { cmdPlay,          "Play / Stop",              "Transport", KeyPress (KeyPress::spaceKey), false, false, "Play or stop the song; stops a recording" },
        { cmdRecord,        "Record take",              "Transport", KeyPress ('r'),              false, false, "Stage: record the whole band as one take. Studio: what its Record take says, the band or the armed tracks" },
        { cmdToStart,       "Go to start",              "Transport", KeyPress (KeyPress::returnKey), true, true, "" },
        { cmdPrevMarker,    "Previous marker",          "Transport", KeyPress (','),              true,  true,  "" },
        { cmdNextMarker,    "Next marker",              "Transport", KeyPress ('.'),              true,  true,  "" },
        { cmdAddMarker,     "Add marker...",            "Transport", KeyPress ('m', shift, 0),    true,  false, "A marker where the playhead is" },
        { cmdLoop,          "Loop",                     "Transport", KeyPress ('l'),              true,  true,  "Play the loop range round and round" },
        { cmdPunch,         "Punch in/out",             "Transport", KeyPress ('p', shift, 0),    true,  false, "Record only inside the punch range" },
        { cmdClick,         "Click",                    "Transport", KeyPress ('k'),              false, false, "A click on every beat while the song plays" },
        { cmdTap,           "Tap tempo",                "Transport", KeyPress ('t', shift, 0),    false, false, "Tap in time a few times to set the band's tempo" },
        { cmdPrevScene,     "Previous scene",           "Transport", KeyPress (KeyPress::pageUpKey), false, false, "" },
        { cmdNextScene,     "Next scene",               "Transport", KeyPress (KeyPress::pageDownKey), false, false, "" },
        { cmdUpdateScene,   "Update scene",             "Transport", KeyPress ('s', cmd, 0),      false, false, "Keep the band as it is now in the current scene" },
        { cmdSaveScene,     "Save as new scene",        "Transport", KeyPress ('s', cmd | shift, 0), false, false, "Save the band as it is now as a new scene" },

        { cmdMinimise,      "Minimise",                 "Window", KeyPress ('m', cmd, 0),         false, false, "" },
        { cmdZoomWindow,    "Zoom",                     "Window", {},                             false, false, "" },
        { cmdPhones,        "Room and phones...",       "Window", KeyPress ('p', cmd | shift, 0), false, false, "How phones join this room" },
        { cmdMidiMonitor,   "MIDI monitor...",          "Window", {},                             false, false, "Everything arriving from the connected MIDI devices" },
        { cmdHatPedal,      "Hi-hat pedal...",          "Window", {},                             false, false, "What the kit's hi-hat pedal sends" },
        { cmdDrumNotes,     "Drum notes...",            "Window", {},                             false, false, "Which note each pad of the kit plays, with Learn" },

        { cmdSetUpRoom,     "Set up the band...",       "Help", {},                               false, false, "The setup guide: one step at a time, from plugging in the interface to playing back the first take" },

        { cmdCredits,       "Credits...",               "App", {},                                false, false, "Opens the list of the free works and software Live Room is made with, with their makers and licences" },
        { cmdSettings,      "Settings...",              "App", KeyPress (',', cmd, 0),            false, false, "" },
        { cmdAppearance,    "Appearance...",            "App", {},                                false, false, "The colours of the Studio's tracks" },
        { cmdAudioSettings, "Audio settings...",        "App", {},                                false, false, "" },
    };

    return rows;
}

const CommandRow* commandRow (CommandID id)
{
    for (auto& row : commandRows())
        if (row.id == id)
            return &row;

    return nullptr;
}
}

//==============================================================================
MainComponent::MainComponent()
{
    addAndMakeVisible (masterControls);

    // Neural Amp Modeler's page asks whether its player hears the Doubler as two sides (Design/07 A3b): the engine's
    // hearsTwoSides, and when not, whether that is one output (said under the Doubler) or none (said elsewhere)
    amp::pageHost().hearing = [this] (amp::Processor& p)
    {
        amp::PageHost::Hearing h;
        h.mainOneOutput = engine.mainIsMono();

        for (auto* m : engine.members)
            if (m->processor() == &p)
            {
                const auto heard = engine.hears (*m, &h.ownMix);   // (the engine's one rule, D9)
                h.sides = heard == Engine::Hears::two ? amp::PageHost::Hearing::Sides::twoSides
                        : heard == Engine::Hears::one ? amp::PageHost::Hearing::Sides::oneOutput : amp::PageHost::Hearing::Sides::noOutput;
            }

        return h;
    };
    // ...and its one-output line, clicked: that player's mix with Hears through open (with no mix of their own, the
    // Main mix with Output open), as "No headphones chosen" on a Stage marker does
    amp::pageHost().openHearsThrough = [this] (amp::Processor& p)
    {
        for (auto* m : engine.members)
            if (m->processor() == &p)
            {
                const auto* person = m->ownerId != 0 ? engine.find (m->ownerId) : m;
                const auto ownMix = person != nullptr && person->mixIndex >= 0 && person->mixOutput >= 0;

                showStage();   // (the player's own Output page: the list is there, no menu to open)
                stage->showMix (ownMix ? person->id : 0, true);
                return;
            }
    };

    engine.studio().addChangeListener (this);
    recordBand = std::make_unique<RecordBandControl> (engine);
    recordBand->onStart = [this] { stage->refresh(); };   // (the Stage names, until Stop, any live instrument left out of the take)
    addAndMakeVisible (*recordBand);

    for (auto* tab : { &stageTab, &studioTab })
    {
        addAndMakeVisible (tab);
        ui::setStyle (*tab, "tab");
        tab->setWantsKeyboardFocus (false);
    }

    stageTab.setTooltip ("The band: the Main mix, and a tab for each player with their input, plugin, mix and headphones (Cmd-1)");
    studioTab.setTooltip ("The song: its tracks, takes and timeline (Cmd-3)");
    stageTab.onClick = [this] { showStage(); };
    studioTab.onClick = [this] { showStudio(); };

    // THE SHELL STRIP holds only what is global: the tabs, the recording state with Stop, the audio engine's
    // health, the output master and the settings gear. Everything that belongs to a tab is in that tab's toolbar.
    for (auto* c : std::initializer_list<Component*> { &recordingState, &engineStatus, &settingsButton, &helpLine })
        addAndMakeVisible (c);

    needsSign = std::make_unique<NeedsSign>();
    addChildComponent (*needsSign);
    needsSign->onClick = [this] { showNeeds (needsSign->getScreenBounds()); };
    helpLine.onFix = [this] { if (deviceGone) showAudioSettings(); else if (! needList.isEmpty()) mend (needList.getFirst()); };
    helpLine.onMore = [this] (Rectangle<int> at) { showNeeds (at); };
    helpLine.onNote = [this]
    {
        if (playBackNote && needNote.text.isEmpty())   // "Take 4 kept. Play it back": the song from its start
        {
            playBackNote = false;
            engine.studio().locate (0);
            engine.setPlaying (true);
            updateNeeds();
            return;
        }

        if (stage != nullptr)
            stage->makeLive (needNote.memberId);
    };

    addChildComponent (stopButton);
    stopButton.setTooltip ("Stop the recording (space bar)");
    stopButton.onClick = [this]
    {
        if (engine.studio().isRecording())   engine.studio().stop();
        else                                 engine.stopRecording();   // (a recording straight to WAV files)

        studioChanged();
    };
    recordingState.setTooltip ("What is being recorded, into which song, and for how long");
    ui::setHelp (recordingState, "Recording");
    ui::setHelp (engineStatus, "Audio engine");
    engineStatus.onClick = [this] { showAudioSettings(); };
    ui::setStyle (settingsButton, "gear");
    settingsButton.setTooltip ("Audio interface, phones, recording options, plugin scan and the MIDI monitor (Cmd-comma)");
    settingsButton.onClick = [this] { showSettingsMenu(); };

    setWantsKeyboardFocus (true);
    {   // the Stage: the player tabs (Design/10-player-tabs.md). Each mix is on a tab of it (D2); the Output master is on the Main mix tab (D9)
        auto tabs = std::make_unique<StageTabs> (engine);
        helpLine.footerLook = true;
        tabs->phonesSeen = [this] { return remote.phonesSeen(); };
        stage = std::move (tabs);
        masterControls.setVisible (false);

        for (auto* tab : { &stageTab, &studioTab })
            ui::setStyle (*tab, "pill");

        auto play = std::make_unique<pt::Button>();
        play->icon = pt::Icon::play;
        play->text = "Play";
        play->onClick = [this]
        {
            playBackNote = false;

            if (engine.studio().isRecording())   engine.studio().stop();
            else                                 engine.setPlaying (! (engine.studio().isPlaying() || engine.transport.playing.load()));

            updateNeeds();
        };
        ui::setHelp (*play, "Play / Stop", "Play the song from the top of the bar the playhead is in; Stop goes back there. (Space)");
        playButton = std::move (play);
        addAndMakeVisible (*playButton);
    }

    addAndMakeVisible (*stage);
    stage->toolbarRightReserve = RecordBandControl::width + 8;   // Record take sits at the right end of the Stage's own toolbar
    stage->toolbarRightReserveNoCaption = RecordBandControl::noCaptionWidth + 8;   // (a narrow Stage: no "Song" caption)
    stage->onRightNarrow = [this] { placeRecordBand(); };
    stage->onSelectionChanged = [this] (int) { updateNeeds(); updateHelpLine(); };
    stage->onShowPhones = [this] { showPhones(); };
    stage->onBackToStudio = [this] { showStudio(); };
    stage->onMessage = [this] (const String& text) { stageIdle = text; updateHelpLine(); };
    stage->onAudioSettings = [this] { showAudioSettings(); };
    stage->onDrumNotes = [this] (int id) { showDrumNotes (id); };
    stage->onHatPedal = [this] { showHatPedal(); };
    stage->onMidiMonitor = [this] (Component* from) { showMidi (from); };
    stage->onOpenMix = [this] (int playerId, bool withOutputMenu) { stage->showMix (playerId, withOutputMenu); };

    // THE SETUP GUIDE (Design/11-first-run.md, Revision B): a rail above the footer while the band is set up, and a
    // caption beside the control each step names
    guide = std::make_unique<FirstRunGuide> (engine);
    addChildComponent (*guide);
    caption = std::make_unique<GuideCaption>();
    addChildComponent (*caption);
    caption->onPress = [this] (firstrun::Action a, int cause) { if (guide != nullptr) guide->press (a, cause); updateGuideRing(); };
    guide->playersInOrder = [this] { return stage->playersInOrder(); };
    guide->phonesSeen = [this] { return remote.phonesSeen(); };
    guide->missingDevice = [this] { return missingDevice(); };
    guide->pointerOnCaption = [this] { return caption != nullptr && caption->pointerIsOver(); };
    guide->onAction = [this] (firstrun::Action a, const firstrun::Step&, int cause) { guideAction ((int) a, cause); };
    guide->onStepShown = [this] (const firstrun::Step*) { guideStepShown(); };
    guide->onHeightChanged = [this] { stage->guideShown = guide->isOpen(); stage->repaint(); resized(); updateGuideRing(); };
    guide->onClosed = [this] { stage->guideShown = false; stage->guideQuietAdd = false; ringShown = {}; studioPill = 0; stage->repaint(); resized(); updateGuideRing(); repaint(); };
    guide->onSay = [this] (const String& text) { stageIdle = text; updateHelpLine(); };

    showStage();

    // The hover-help line: shown unless it was hidden from the View menu (which is remembered).
    helpShown = ! engine.dataFolder().getChildFile ("hide-help").existsAsFile();
    setHelpShown (helpShown);

    // The menu bar, and the commands behind it.
    commands.registerAllCommandsForTarget (this);
    commands.setFirstCommandTarget (this);
    setApplicationCommandManagerToWatch (&commands);

   #if JUCE_MAC
    {
        PopupMenu appItems;
        appItems.addCommandItem (&commands, cmdCredits);   // (after About Live Room, before Settings: P10)
        appItems.addCommandItem (&commands, cmdSettings);
        appItems.addCommandItem (&commands, cmdAudioSettings);
        appItems.addCommandItem (&commands, cmdAppearance);
        MenuBarModel::setMacMainMenu (this, &appItems);
    }
   #endif

    // Developer aid, only in a test copy: the Studio's test driver (StudioTest.cpp) lives in the Studio tab, so open it.
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_TEST", {}).isNotEmpty())
        MessageManager::callAsync ([safe = SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->showStudio(); });

    engine.addChangeListener (this);
    changeListenerCallback (nullptr);
    startTimerHz (30);
    setSize (1440, 900);

    // the setup guide at launch, once the band is loaded and the window exists (docs/first-run-plan.md section 1)
    MessageManager::callAsync ([safe = SafePointer<MainComponent> (this)]
    {
        if (safe == nullptr)
            return;

        auto& e = safe->engine;
        const auto never = ui::hints::get (e.dataFolder(), "firstRun").isEmpty();

        if (ui::hints::guideAtLaunch (e.dataFolder(), e.members.isEmpty(), e.sessionWasUnreadable()))
            safe->openGuide (never);   // (the slide-in only the first time it ever opens)
    });
}

MainComponent::~MainComponent()
{
    caption.reset();   // (the setup guide's caption may be a window of its own associated with this one)
    amp::pageHost().hearing = nullptr;   // (it asks this engine)
    amp::pageHost().openHearsThrough = nullptr;

   #if JUCE_MAC
    MenuBarModel::setMacMainMenu (nullptr);
   #endif

    setApplicationCommandManagerToWatch (nullptr);
    studioView.reset();   // (it listens to the engine, so it goes first)
    engine.studio().removeChangeListener (this);
    engine.removeChangeListener (this);
}

void MainComponent::paint (Graphics& g)
{
    g.fillAll (ui::bg1);

    if (studioShown)   // the Studio: its view draws the top bar (Revision S1); the footer, as the Stage's
    {
        const auto foot = getLocalBounds().removeFromBottom (pt::footHeight);
        g.setColour (pt::bg0);
        g.fillRect (foot);
        g.setColour (pt::line);
        g.fillRect (foot.getX(), foot.getY(), foot.getWidth(), 1);
        g.fillRect (engineStatus.getX() - 7, foot.getY() + 7, 1, foot.getHeight() - 14);
        return;
    }

    // the shell strip
    g.setColour (ui::bg3);
    g.fillRect (0, 0, getWidth(), ui::shellHeight);
    g.setColour (ui::lineDark);
    g.fillRect (0, ui::shellHeight - 1, getWidth(), 1);
    g.fillRect (studioTab.getRight(), 0, 1, ui::shellHeight - 1);   // (each tab draws the line at its left; this closes the last)

    // the logo mark alone keeps its colour: a room with its door, seen from above, and the "live" light in it
    {
        const auto box = Rectangle<float> (9.0f, (float) (ui::shellHeight - 1) * 0.5f - 10.0f, 20.0f, 20.0f);
        const auto scale = box.getWidth() / 180.0f;   // (the mark is drawn on a 180 square)
        const auto fit = AffineTransform::scale (scale).translated (box.getX(), box.getY());

        Path room;
        room.startNewSubPath (74.0f, 150.0f);
        room.lineTo (48.0f, 150.0f);   room.quadraticTo (30.0f, 150.0f, 30.0f, 132.0f);
        room.lineTo (30.0f, 48.0f);    room.quadraticTo (30.0f, 30.0f, 48.0f, 30.0f);
        room.lineTo (132.0f, 30.0f);   room.quadraticTo (150.0f, 30.0f, 150.0f, 48.0f);
        room.lineTo (150.0f, 132.0f);  room.quadraticTo (150.0f, 150.0f, 132.0f, 150.0f);
        room.lineTo (106.0f, 150.0f);
        g.setColour (ui::text1);
        room.applyTransform (fit);
        g.strokePath (room, PathStrokeType (14.0f * scale, PathStrokeType::curved, PathStrokeType::rounded));

        const Colour live (0xffe5533d);
        g.setColour (live);
        g.fillEllipse (Rectangle<float> (26.0f, 26.0f).withCentre ({ 90.0f, 88.0f }).transformedBy (fit));

        for (const auto side : { -1.0f, 1.0f })
        {
            Path wave;   // an arc either side of the light
            wave.addCentredArc (90.0f, 88.0f, 27.0f, 27.0f, 0.0f, side * MathConstants<float>::pi * 0.25f, side * MathConstants<float>::pi * 0.75f, true);
            wave.applyTransform (fit);
            g.strokePath (wave, PathStrokeType (8.0f * scale, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }

    // the lines that divide the shell strip's groups
    g.setColour (ui::lineDark);

    for (const auto x : { engineStatus.getX() - 7, masterControls.getX() - 7, settingsButton.getX() - 7 })
        g.fillRect (x, 0, 1, ui::shellHeight - 1);

}

void MainComponent::paintOverChildren (Graphics& g)
{
    // THE RING (Design/11-first-run.md 2.2): 2 pt white, 4 pt outside the control, a soft white glow; it pulses twice
    // (100 > 40 > 100 %, 0.8 s each) when it first appears, then stays still. White: it is next, not wrong.
    if (ringShown.isEmpty())
        return;

    const auto age = Time::getMillisecondCounterHiRes() - ringStart;
    auto alpha = 1.0f;

    if (age < 1600.0)
        alpha = 1.0f - 0.6f * (float) std::sin (MathConstants<double>::pi * std::fmod (age, 800.0) / 800.0);

    const auto box = ringShown.toFloat().expanded (4.0f);
    const auto corner = 10.0f;

    for (int i = 5; i >= 1; --i)   // the glow, about 10 pt, at 25 %
    {
        g.setColour (Colours::white.withAlpha (alpha * 0.05f));
        g.drawRoundedRectangle (box.expanded ((float) i * 1.6f), corner + (float) i * 1.6f, 3.0f);
    }

    g.setColour (Colours::white.withAlpha (alpha));
    g.drawRoundedRectangle (box, corner, 2.0f);
}

void MainComponent::selectMember (int memberId)
{
    stage->select (memberId);
}

void MainComponent::resized()
{
    if (! studioShown)
        return layoutTabsMode();

    // the Studio (Revision S1, Design/05-studio.md): the view has the whole window above the footer; its top bar (drawn by
    // the view, with the transport in it) as tall as the Stage's. The window's own things stand over it: Stage / Studio at
    // the left, the Output master and, while something records, the recording clock and Stop at the right. The footer,
    // as the Stage's: the help line, then the audio read-out and Settings at the right.
    auto area = getLocalBounds();
    auto top = area.removeFromTop (pt::topHeight).withTrimmedBottom (1);
    auto pill = Rectangle<int> (146, 0, 148, 34).withCentre ({ 146 + 74, top.getCentreY() });   // (where layoutTabsMode puts them)
    stageTab.setBounds (pill.removeFromLeft (72));
    studioTab.setBounds (pill.removeFromLeft (76));
    top.setLeft (studioTab.getRight() + 14);
    top.removeFromRight (14);
    masterControls.setBounds (top.removeFromRight (MasterControls::compactWidth).withSizeKeepingCentre (MasterControls::compactWidth, pt::topHeight - 1));
    masterControls.setVisible (true);
    top.removeFromRight (12);

    const auto recordingAny = engine.studio().isRecording() || engine.isRecording();
    recordingState.setVisible (recordingAny);

    if (stopButton.isVisible())
    {
        stopButton.setBounds (top.removeFromRight (52).withSizeKeepingCentre (52, ui::controlHeight));
        top.removeFromRight (4);
    }

    if (recordingAny)
    {
        const auto stateWidth = jmin (recordingState.idealWidth(), 300);
        recordingState.setBounds (top.removeFromRight (stateWidth).withSizeKeepingCentre (stateWidth, ui::controlHeight));
        top.removeFromRight (8);
    }

    const auto signInShell = needsSign != nullptr && needsSign->isVisible() && stage != nullptr && stage->take().recording;

    if (signInShell)
    {
        const auto signWidth = static_cast<NeedsSign&> (*needsSign).idealWidth();
        needsSign->setBounds (top.removeFromRight (signWidth).withSizeKeepingCentre (signWidth, ui::controlHeight));
        top.removeFromRight (8);
    }

    // the footer
    auto foot = area.removeFromBottom (pt::footHeight);

    // the setup guide's rail stays over the Studio too (B4): above the footer, the view stops above it
    if (guide != nullptr)
    {
        const auto h = guide->heightFor (getHeight());
        guide->setVisible (h > 0);
        guide->setBounds (area.removeFromBottom (h));
    }

    foot.removeFromRight (10);
    settingsButton.setBounds (foot.removeFromRight (ui::controlHeight).withSizeKeepingCentre (ui::controlHeight, 24));
    foot.removeFromRight (8);
    const auto statusWidth = jmin (engineStatus.idealWidth(), 320);
    engineStatus.setBounds (foot.removeFromRight (statusWidth).withSizeKeepingCentre (statusWidth, 24));
    foot.removeFromRight (8);

    if (helpLine.isVisible())
        helpLine.setBounds (foot);

    if (studioView != nullptr)
    {
        studioView->bar.leftReserve = studioTab.getRight();
        studioView->bar.rightReserve = getWidth() - top.getRight();
        studioView->setBounds (area.withTop (0));   // (from the window's top: its top bar is the view's)

        if (studioView->bar.getWidth() > 0)
            studioView->resized();
    }

    for (auto* c : std::initializer_list<Component*> { &stageTab, &studioTab, &masterControls, &recordingState, &stopButton, &settingsButton, &engineStatus, &helpLine })
        c->toFront (false);

    if (signInShell)
        needsSign->toFront (false);

    if (guide != nullptr && guide->isVisible())
        guide->toFront (false);

    // the Stage and the Mixer bring their own toolbars, and keep room at the right end for Record take

    stage->setBounds (area);
    recordBandArea = area;
    placeRecordBand();
    placeCaption (false);
}

void MainComponent::layoutTabsMode()
{
    // The player tabs have the whole window (Design/10 D9): the window's own controls stand on their top bar and footer.
    auto& tabs = static_cast<StageTabs&> (*stage);

    // the setup guide's rail: docked above the footer, full width; the Stage's pages stop above it (Design/11-first-run.md B5)
    if (guide != nullptr)
    {
        const auto h = guide->heightFor (getHeight());
        stage->bottomReserve = h;
        guide->setVisible (h > 0);
        guide->setBounds (0, getHeight() - pt::footHeight - h, getWidth(), h);
        guide->toFront (false);
    }

    stage->setBounds (getLocalBounds());
    stage->toBack();

    // the top bar: LIVE ROOM (drawn by the tabs), Stage / Studio, the scene bar; at the right Record take, Play, the clock, what a take would lose
    auto top = getLocalBounds().removeFromTop (pt::topHeight).withTrimmedBottom (1);
    auto pill = Rectangle<int> (146, 0, 148, 34).withCentre ({ 146 + 74, top.getCentreY() });
    stageTab.setBounds (pill.removeFromLeft (72));
    studioTab.setBounds (pill.removeFromLeft (76));
    top.removeFromRight (16);

    if (recordBand != nullptr)
    {
        recordBand->narrow = false;
        recordBand->noCaption = getWidth() < 1300;
        recordBand->setBounds (top.removeFromRight (recordBand->currentWidth()).withSizeKeepingCentre (recordBand->currentWidth(), 40));
        recordBand->toFront (false);
        top.removeFromRight (10);
    }

    const auto playing = engine.studio().isPlaying() || engine.transport.playing.load();
    auto& play = static_cast<pt::Button&> (*playButton);
    play.icon = playing || engine.studio().isRecording() ? pt::Icon::stop : pt::Icon::play;
    play.text = playing || engine.studio().isRecording() ? "Stop" : "Play";
    playButton->setBounds (top.removeFromRight (86).withSizeKeepingCentre (86, pt::controlHeight));
    playButton->toFront (false);
    top.removeFromRight (12);
    stopButton.setVisible (false);

    // the clock only while something records (idle, Record take says all there is; the scene bar has the room)
    const auto recordingAny = engine.studio().isRecording() || engine.isRecording();
    recordingState.setVisible (recordingAny);

    if (recordingAny)
    {
        const auto stateWidth = recordingState.idealWidth();
        recordingState.setBounds (top.removeFromRight (stateWidth).withSizeKeepingCentre (stateWidth, pt::controlHeight));
        recordingState.toFront (false);
    }

    if (needsSign != nullptr && needsSign->isVisible())   // (during a take too: "1 left out" stays beside the clock)
    {
        top.removeFromRight (10);
        const auto width = static_cast<NeedsSign&> (*needsSign).idealWidth();
        needsSign->setBounds (top.removeFromRight (width).withSizeKeepingCentre (width, pt::controlHeight));
        needsSign->toFront (false);
    }

    tabs.topRightReserve = getWidth() - top.getRight() + 16;
    stageTab.toFront (false);
    studioTab.toFront (false);

    // the footer: the tabs' Click, Tap, tempo and phones; the help line; the audio read-out and Settings at the right
    auto foot = getLocalBounds().removeFromBottom (pt::footHeight);
    foot.removeFromRight (10);
    settingsButton.setBounds (foot.removeFromRight (ui::controlHeight).withSizeKeepingCentre (ui::controlHeight, 24));
    foot.removeFromRight (8);
    const auto statusWidth = jmin (engineStatus.idealWidth(), 300);
    engineStatus.setBounds (foot.removeFromRight (statusWidth).withSizeKeepingCentre (statusWidth, 24));
    foot.removeFromRight (8);
    foot.removeFromLeft (stage->footerLeftWidth());
    helpLine.setBounds (foot);

    for (auto* c : std::initializer_list<Component*> { &settingsButton, &engineStatus, &helpLine })
        c->toFront (false);

    masterControls.setVisible (false);
    tabs.resized();
    placeCaption (false);   // (re-placed when the window is resized: B3)
}

void MainComponent::placeRecordBand()
{
    if (! studioShown)
        return layoutTabsMode();

    // Record take at the toolbar's right end; narrow only while the Mixes tab needs the room for its mix buttons
    if (recordBand == nullptr)
        return;

    const auto narrow = false;
    const auto noCaption = ! studioShown && stage->wantsNoCaption();

    if (recordBand->narrow != narrow || recordBand->noCaption != noCaption)
    {
        recordBand->narrow = narrow;
        recordBand->noCaption = noCaption;
        recordBand->repaint();
    }

    recordBand->setBounds (recordBandArea.withHeight (ui::toolbarHeight - 1).withTrimmedRight (8).removeFromRight (recordBand->currentWidth()));
    recordBand->toFront (false);

    if (needsSign != nullptr && needsSign->isVisible() && ! stage->take().recording)   // (left of Song and Record take)
    {
        const auto width = static_cast<NeedsSign&> (*needsSign).idealWidth();
        needsSign->setBounds (recordBandArea.withHeight (ui::toolbarHeight - 1).withRight (recordBand->getX() - 6).removeFromRight (width).withSizeKeepingCentre (width, ui::controlHeight));
        needsSign->toFront (false);
    }
}

void MainComponent::startNewSongInTopBar()
{
    if (studioShown)   // (the toolbar with the song's name is not showing: the Studio's own tabs take the name)
        studioTab_().songs.startNewSong();
    else
        recordBand->startNewSong();
}

studio::StudioView& MainComponent::studioTab_()
{
    if (studioView == nullptr)
    {
        // made the first time it is wanted (see MainComponent.h)
        studioView = std::make_unique<studio::StudioView> (engine);
        addChildComponent (*studioView);
        studioView->onStatus = [this] (const String& left, const String& right)
        {
            studioIdle = left;
            studioSaved = right;
            updateHelpLine();
        };
        studioView->onOpenOnStage = [this] (int memberId) { showStage(); stage->openFromStudio (memberId); };
        studioView->drawOwnStatus = ! helpLine.isVisible();
        resized();
    }

    return *studioView;
}

//==============================================================================
void MainComponent::updateShell()
{
    // RECORDING STATE: what is recording, into which song and for how long, with Stop beside it; a dim light otherwise.
    auto& recorder = engine.studio();
    const auto recording = recorder.isRecording() || engine.isRecording();

    if (recorder.isRecording())
    {
        const auto seconds = (int64) ((double) recorder.position() / recorder.project().sampleRate());
        const auto counting = recorder.isCountingIn();
        const auto blinkOff = counting && (Time::getMillisecondCounter() / 250) % 2 == 1;   // the count-in blinks twice a second
        if (! takeWordsFixed)   // (during the count-in the playhead has not reached where the take begins: looked at again until it has)
        {
            takeWords = recordingWords();
            takeWordsFixed = ! counting;
        }

        recordingState.set (blinkOff ? ui::recDim : ui::rec,
                            takeWords,
                            recorder.currentSong().isNotEmpty() ? recorder.currentSong() : String ("Untitled"),
                            counting ? String ("Count-in") : String (seconds / 60).paddedLeft ('0', 2) + ":" + String (seconds % 60).paddedLeft ('0', 2));
    }
    else if (engine.isRecording())   // (straight to WAV files, from the click and tempo panel)
    {
        const auto seconds = (int) engine.recordingSeconds();
        recordingState.set (ui::rec, "WAV files", {}, String (seconds / 60).paddedLeft ('0', 2) + ":" + String (seconds % 60).paddedLeft ('0', 2));
    }
    else
    {
        recordingState.set (ui::textOff, {}, "Not recording", {}, ui::text3);
    }

    if (! recorder.isRecording())
        takeWordsFixed = false;

    stopButton.setVisible (recording);

    // ENGINE STATUS, judged: green when all is well, orange for something to look at (the Mac's own speakers,
    // a long round trip), red when there is no device to play through. A click opens Audio settings.
    auto light = ui::ok;
    auto colour = ui::text2;
    String text, tip;

    if (auto* device = pretendGone.isEmpty() ? engine.deviceManager.getCurrentAudioDevice() : nullptr)
    {
        const auto sr = device->getCurrentSampleRate();
        const auto latencyMs = sr > 0 ? 1000.0 * (device->getCurrentBufferSizeSamples() + device->getInputLatencyInSamples() + device->getOutputLatencyInSamples()) / sr : 0.0;
        const auto name = device->getName();
        const auto builtIn = name.containsIgnoreCase ("MacBook") || name.containsIgnoreCase ("Built-in") || name.containsIgnoreCase ("Speakers")
                              || name.containsIgnoreCase ("iMac") || name.containsIgnoreCase ("Mac mini") || name.containsIgnoreCase ("Mac Studio");
        const auto dot = String::fromUTF8 (" \xc2\xb7 ");
        const auto khz = sr / 1000.0;
        text = name + dot + (std::abs (khz - std::round (khz)) < 0.01 ? String (roundToInt (khz)) : String (khz, 1)) + " kHz" + dot + String (latencyMs, 1) + " ms";
        tip = "The audio device, its sample rate and the round trip from input to output (" + String (device->getCurrentBufferSizeSamples()) + " samples a block). Click for Audio settings.";

        if (builtIn)
        {
            light = ui::warn;
            tip = "Sound is going through the Mac's own speakers or microphone, not an audio interface. Click to choose the interface in Audio settings.";
        }
        else if (latencyMs > 20.0)
        {
            light = ui::warn;
            tip = "The round trip from input to output is long (" + String (latencyMs, 1) + " ms), so players hear themselves late. Click for Audio settings and choose a smaller buffer.";
        }

        if (light == ui::warn)
            colour = ui::warn;
    }
    else
    {
        light = ui::bad;
        colour = ui::text1;
        // (short, so that it is never cut: the foot of the window says which device, and what to do)
        const auto missing = missingDevice();
        text = missing.isNotEmpty() ? "No sound: device not connected" : "No sound: no audio device";
        tip = missing.isNotEmpty() ? missing + ". Sound comes back by itself when it is connected. Click to pick another in Audio settings."
                    : String ("There is no audio device to play through. Click to pick one in Audio settings.");
    }

    {
        const auto now = Time::getMillisecondCounterHiRes();
        const auto there = pretendGone.isEmpty() && engine.deviceManager.getCurrentAudioDevice() != nullptr;
        deviceGoneSince = there ? 0.0 : deviceGoneSince > 0.0 ? deviceGoneSince : now;

        if (const auto gone = ! there && (now - deviceGoneSince >= deviceGoneMs || pretendGone.isNotEmpty()); std::exchange (deviceGone, gone) != gone)
        {
            updateNeeds();
            updateHelpLine();
        }
    }

    engineStatus.set (light, {}, text, {}, colour);
    engineStatus.setTooltip (tip);

    // (the read-outs are as wide as their words: when those change, the strip is laid out again)
    String widths;
    widths << engineStatus.idealWidth() << " " << recordingState.idealWidth() << " " << (int) recording;

    if (widths != shellWidths)
    {
        shellWidths = widths;
        resized();
        repaint (0, 0, getWidth(), studioShown ? pt::topHeight : ui::shellHeight);
    }
}

String MainComponent::missingDevice() const
{
    const auto said = engine.deviceSummary();
    return pretendGone.isNotEmpty() ? pretendGone + " is not connected" : said.contains (" is not connected") ? said.upToFirstOccurrenceOf (" - ", false, false) : String();
}

void MainComponent::updateHelpLine()
{
    // The right-hand end of the help line: the Studio's message if it has one (a recording that stopped and why,
    // a save that failed; a click puts it away), else a passing notice (a plugin scan, where a recording went),
    // and on the Studio tab whether the song is saved.
    if (studioMessage.isNotEmpty())
    {
        helpLine.onDismiss = [this] { engine.studio().clearMessage(); studioChanged(); };
        helpLine.setMessage (studioMessage, ui::warn, studioShown ? studioSaved : String());
    }
    else
    {
        helpLine.onDismiss = nullptr;
        helpLine.setMessage (statusText, ui::text3, studioShown ? studioSaved : String());
    }

    // (while a setup-guide caption is up the idle words are its help line, or nothing: never the page's own hint beside it)
    helpLine.setIdleText (studioShown ? studioIdle : stageIdle.isNotEmpty() || stage == nullptr || guideOwnsHelp ? stageIdle : stage->idleHelp());

    // a song being imported, from any song and tab: its words, bar and Cancel
    {
        const auto job = engine.studio().importingNow();
        const auto words = studio::ImportingWords::of (job);
        const auto ofOpenSong = job.inOpenSong;
        helpLine.setJob (words.text.isEmpty() ? String() : (ofOpenSong ? words.text : job.name + ": " + words.text),
                         job.percent / 100.0, words.dim, words.actions.isEmpty() ? String() : words.actions[0]);
        helpLine.onJobAction = [this] (const String& action)
        {
            if (action == "Cancel")
                engine.studio().cancelImport();
        };
        helpLine.onJobWords = [this]
        {
            const auto now = engine.studio().importingNow();

            if (now.inOpenSong)
                showStudio();
        };
    }

    // A message must be seen even with the help line hidden: the line comes back while there is one.
    const auto wanted = helpShown || studioMessage.isNotEmpty() || ! needList.isEmpty() || deviceGone;

    if (wanted != helpLine.isVisible())
    {
        helpLine.setVisible (wanted);

        if (studioView != nullptr)
            studioView->drawOwnStatus = ! wanted;

        // floating tips are only for when the help line is not there to say the same thing. Each is a window of its own
        // on the desktop (no parent): drawn inside this window it would fall under a plugin's view (Design/03-stage.md S5,
        // line 394: a tip that is needed is a desktop window)
        resized();
        repaint();
    }

    // ...but the Stage's player tabs keep their help in hover tips (Design/10 Revision E: few words on the page), and so
    // does the Studio since its toolbar became icons (Revision S1): the tips float whether or not the help line shows
    const auto tipsWanted = true;

    if (tipsWanted && tooltips == nullptr)        tooltips = std::make_unique<NamedTips> ();
    else if (! tipsWanted && tooltips != nullptr) tooltips.reset();
}

void MainComponent::updateNeeds()
{
    // S3.1: a take must not lose a player unnoticed. This player's first, then whoever a take would lose, in the strip's
    // order. The Studio tab has no Record take (its Record is the armed tracks), so before a band take it says nothing.
    if (stage == nullptr || recordBand == nullptr || needsSign == nullptr)
        return;

    const auto take = stage->take();
    const auto onStage = ! studioShown;
    const auto quiet = studioShown && ! take.recording;
    const auto had = ! needList.isEmpty();
    needList = quiet ? Array<needs::Need>() : needs::all (engine, onStage ? stage->openPlayer() : 0, stage->playersInOrder(), take);
    auto* shown = onStage && stage->openPlayer() != 0 ? engine.find (stage->selected()) : nullptr;
    needNote = shown != nullptr ? needs::note (engine, *shown, take) : needs::Note();

    HelpLine::Need line;

    if (! needList.isEmpty())
    {
        const auto& n = needList.getReference (0);
        line = { n.who, n.strong, n.rest, n.action, needList.size() - 1, {}, {} };
    }

    if (deviceGone)   // before all of them, on every tab: nobody hears anything
    {
        const auto what = missingDevice();
        const auto device = what.upToLastOccurrenceOf (" is not connected", false, false);
        line = { "Nobody can hear anything:", {}, what.isEmpty() ? String ("there is no audio device.")
                                                  : (needs::isInterface (device) ? String ("the audio interface") : device) + " is not connected. Sound comes back by itself when it is connected.",
                 what.isEmpty() ? "Pick one" : "Pick another", needList.size(), {}, {} };
    }

    line.note = needNote.text;
    line.noteAction = needNote.action;

    if (line.note.isEmpty() && playBackNote && ! take.recording)
    {
        line.note = lastTake.substring (0, 1).toUpperCase() + lastTake.substring (1) + " kept.";
        line.noteAction = String::fromUTF8 ("\xe2\x96\xb6 Play it back");
    }
    helpLine.setNeed (line);

    auto& sign = static_cast<NeedsSign&> (*needsSign);
    const auto words = needs::sign (needList);
    sign.set (words.isEmpty() ? sign.getButtonText() : words, needs::signHelp (needList, take));
    const auto show = words.isNotEmpty() && (take.recording || ! studioShown);

    // the toolbars keep room for it at the left of Record take, and shed what they shed first
    const auto room = show && ! take.recording ? sign.idealWidth() + 6 : 0;
    const auto state = String ((int) show) + (take.recording ? "r" : "") + String (sign.idealWidth());

    if (std::exchange (signShown, state) != state)
    {
        sign.setVisible (show);
        stage->toolbarRightReserve = RecordBandControl::width + 8 + room;
        stage->toolbarRightReserveNoCaption = RecordBandControl::noCaptionWidth + 8 + room;
        resized();
        stage->resized();

        placeRecordBand();
        repaint();
    }

    if (had != ! needList.isEmpty())
        updateHelpLine();   // (a hidden help line comes back while there is something to fix)
}

void MainComponent::mend (const needs::Need& n)
{
    if (n.fix == needs::Fix::none || n.action.isEmpty())
        return;

    if (n.fix != needs::Fix::headphones)
        showStage();

    stage->goToFix (n);
}

void MainComponent::showNeeds (Rectangle<int> at)
{
    // "What needs fixing": every one of them with its link. A menu, so it is above a plugin too.
    if (needList.isEmpty())
        return;

    PopupMenu menu;
    menu.addSectionHeader ("What needs fixing");

    for (int i = 0; i < needList.size(); ++i)
    {
        const auto& n = needList.getReference (i);
        PopupMenu::Item item (n.text() + (n.action.isNotEmpty() ? "  " + n.action + "..." : String()));
        item.itemID = i + 1;
        item.isEnabled = n.action.isNotEmpty();
        menu.addItem (std::move (item));
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (at), [safe = SafePointer<MainComponent> (this), list = needList] (int chosen)
    {
        if (safe != nullptr && isPositiveAndBelow (chosen - 1, list.size()))
            safe->mend (list.getReference (chosen - 1));
    });
}

void MainComponent::setHelpShown (bool shouldShow)
{
    helpShown = shouldShow;
    const auto flag = engine.dataFolder().getChildFile ("hide-help");

    if (shouldShow)                    flag.deleteFile();
    else if (! flag.existsAsFile())    flag.create();

    if (! shouldShow && tooltips == nullptr && ! helpLine.isVisible())
        tooltips = std::make_unique<NamedTips>();   // (a desktop window: see above)

    updateHelpLine();
    commands.commandStatusChanged();
}

void MainComponent::studioChanged()
{
    auto& recorder = engine.studio();
    const auto message = recorder.message();
    const auto state = recorder.isCountingIn() ? 2 : recorder.isRecording() ? 1 : 0;

    recordBand->refresh();
    updateShell();

    if (state != 0)
    {
        if (recorder.isRecordingBand() && recorder.recordingTakeName().isNotEmpty())
            lastTake = recorder.recordingTakeName();

        playBackNote = false;
    }

    if (message != studioMessage || state != studioState)
    {
        if (state == 0 && studioState != 0)
        {
            engine.forgetRefusal();   // (Stop was pressed: "Press Stop first." is answered)
            playBackNote = lastTake.isNotEmpty();   // ("Take 4 kept. Play it back": the beginner-advocate's MUST 2)
            updateNeeds();
        }

        studioMessage = message;
        studioState = state;
        updateHelpLine();
        resized();
        repaint();
    }

    // The menus are rebuilt only when something they show has changed: what Undo would take back, what can be done now.
    String now;
    now << state << "|" << (int) studioShown << "|" << recorder.currentSong() << "|" << recorder.songTabs().size()
        << "|" << (recorder.canUndo() ? recorder.project().undo.getUndoDescription() : String()) << "|" << (int) recorder.canRedo()
        << "|" << recorder.countInBars() << (int) engine.transport.clickOn.load() << engine.currentScene << engine.scenes.size();

    if (now != menuState)
    {
        menuState = now;
        commands.commandStatusChanged();
        menuItemsChanged();
    }
}

void MainComponent::changeListenerCallback (ChangeBroadcaster* source)
{
    if (source == &engine.studio())   // (the Studio says something on every edit: only its message and recording state matter here)
    {
        studioChanged();
        return;
    }

    studioChanged();
    stage->refresh();

    resized();
    const auto showNotice = engine.notice.isNotEmpty() && Time::getMillisecondCounterHiRes() < engine.noticeUntil;
    statusText = engine.isScanning() ? engine.scanStatus : showNotice ? engine.notice : String();
    updateHelpLine();
}

void MainComponent::togglePlay()
{
    auto& song = engine.studio();

    if (studioShown && studioView != nullptr)        studioView->bar.togglePlay();   // (from where the playhead is)
    else if (song.isRecording())                     song.stop();
    else                                             engine.setPlaying (! (song.isPlaying() || engine.transport.playing.load()));
}

void MainComponent::recordTake()
{
    if (engine.studio().isRecording())               engine.studio().stop();
    else if (studioShown && studioView != nullptr)   studioView->bar.toggleRecord();   // the armed tracks
    else                                             recordBand->press();              // the whole band, as one take
}

bool MainComponent::studioKey (const KeyPress& key)
{
    // The Studio's keys that the menu bar does itself (Design/05-studio.md section 13): M mutes the track, 0 the clips,
    // 1 and 4 are the Pointer and Split, S solos, Shift M adds a marker, Shift P is punch, Shift and Option Cmd T new
    // tracks, Option Cmd = and - track heights. They are looked at before the Studio's view has the key, so that the
    // key and the menu row do one thing. Not while something is typed into, or a sheet is open: those keys are theirs.
    if (! studioShown || studioView == nullptr || studioView->sheetOpen() || studioView->textFieldOpen())
        return false;

    const auto mods = key.getModifiers();

    // T was the split tool; it moved to 4. Plain T does nothing now, and Shift T is Tap tempo, as on every tab.
    if ((key.getKeyCode() == 't' || key.getKeyCode() == 'T') && ! mods.isCommandDown() && ! mods.isAltDown() && ! mods.isCtrlDown())
    {
        if (mods.isShiftDown())
            commands.invokeDirectly (cmdTap, false);

        return true;
    }

    if (const auto id = commands.getKeyMappings()->findCommandForKeyPress (key); id != 0)
        if (auto* row = commandRow (id); row != nullptr && row->studioOnly && ! row->sentAsKey)
            return commands.invokeDirectly (id, false);

    return false;
}

String MainComponent::recordingWords()
{
    // What the shell says is being recorded (05-studio.md sections 1 and 12): "Take 4 · Band" for a band take; for armed
    // tracks the one track and its take, "Electric solo, take 4", or "3 tracks". Worked out once the take is running.
    auto& song = engine.studio();

    if (song.isRecordingBand())
    {
        const auto take = song.recordingTakeName();
        return (take.isNotEmpty() ? take : String ("Take")) + String::fromUTF8 (" \xc2\xb7 ") + "Band";
    }

    const auto target = song.recordTarget();

    if (target.tracks.size() != 1)
        return target.tracks.isEmpty() ? String ("Armed tracks") : String (target.tracks.size()) + " tracks";

    // One track: its take is one more than the takes already lying where it records (none there: take 1)
    const auto name = target.tracks[0];
    auto takes = 0;

    if (studioView != nullptr)
    {
        auto& a = studioView->arrange;
        const auto at = song.position();

        const studio::TrackRow* armed = nullptr;   // the armed track of that name; else the one armed track that is not a copy

        for (const auto& row : a.rows())
            if (row.armed && row.wetId == 0 && (armed == nullptr || row.node.getProperty (studio::ids::name).toString() == name))
                armed = &row;

        if (armed != nullptr)
            for (const auto& clip : armed->clips)
                if (clip.start <= at && at < clip.start + clip.length)
                    takes = jmax (takes, clip.takes.size(), 1);
    }

    return name + ", take " + String (takes + 1);
}

bool MainComponent::takesFromPlugin (const KeyPress& key)
{
    // Escape and the plain keys that run the band on any tab (Play, Record take, Click and the
    // scenes: the Transport menu's own). Never Delete, Return, M or the arrows: those act on the Stage behind the plugin.
    if (key == KeyPress (KeyPress::escapeKey))
        return true;

    for (auto& row : commandRows())
        if (String (row.menu) == "Transport" && ! row.studioOnly && row.key.isValid() && ! row.key.getModifiers().isAnyModifierKeyDown() && row.key == key)
            return true;

    return false;
}

bool MainComponent::keyPressed (const KeyPress& key)
{
    // While a plugin's own view has the keyboard its keys are its own: what it has no use for comes back one key at a time
    // (takesFromPlugin), and a Command shortcut reaches the menu bar after the plugin has had it.
    if (pluginScreenAnyHasKeyboard() && ! pluginScreenHandingOn())
        return false;

    // While a name is being typed anywhere in the window, no key is a shortcut: what the text field did not use is dropped.
    if (dynamic_cast<TextEditor*> (getCurrentlyFocusedComponent()) != nullptr || recordBand->typing())
        return false;

    // The Studio has its own keys (space plays its timeline from where the playhead is); what it has no use
    // for falls through to the keys every tab shares.
    if (studioKey (key))
        return true;

    if (studioShown && studioView != nullptr && studioView->keyPressed (key))
        return true;

    if (key.getTextCharacter() == '?')   { setHelpShown (! helpShown); return true; }

    if (! studioShown && stage->keyPressed (key))
        return true;

    // Everything else is a command of the menu bar, found by its key: space plays and stops the song on every
    // tab, K is the click, Cmd-1, 2 and 3 are the tabs.
    if (const auto id = commands.getKeyMappings()->findCommandForKeyPress (key); id != 0)
        if (auto* row = commandRow (id); row != nullptr && (! (row->studioOnly && row->sentAsKey)          // (the Studio has already had its own keys)
                                                            ))
        {
            if (commands.invokeDirectly (id, false))
                return true;

            if (id == cmdPrevScene || id == cmdNextScene)   // (no scene that way: still a scene action, so a refusal's notice goes)
                engine.forgetRefusal();

            return false;
        }

    return false;
}

void MainComponent::timerCallback()
{
    if (ticks % 5 == 0)   // (the count-in ends without a change message, and the recording clock runs)
        studioChanged();

    if (ticks % 5 == 2 && engine.studio().importingNow().state != studio::Importing::State::none)
        updateHelpLine();   // (an import's percent in the help line: its words change without a change message)

    engine.updateMeters();

    if (stage->isVisible())
        stage->tick();

    updateGuideRing();

    if (ticks % 6 == 0)
        updateNeeds();

    masterControls.refresh();

    if (! studioShown && playButton != nullptr)   // Play turns to Stop while the song plays or a take records
    {
        auto& play = static_cast<pt::Button&> (*playButton);
        const auto going = engine.studio().isPlaying() || engine.transport.playing.load() || engine.studio().isRecording();

        if ((play.text == "Stop") != going)
        {
            play.text = going ? "Stop" : "Play";
            play.icon = going ? pt::Icon::stop : pt::Icon::play;
            play.repaint();

            if (going && playBackNote)
            {
                playBackNote = false;
                updateNeeds();
            }
        }
    }

    if (engine.studio().isCountingIn() && ticks % 4 == 0)   // (the count-in's light blinks)
        recordBand->repaint();

    if (engine.notice.isNotEmpty() && Time::getMillisecondCounterHiRes() >= engine.noticeUntil)   // a notice has run its course
    {
        engine.notice.clear();
        statusText = engine.isScanning() ? engine.scanStatus : String();
        updateHelpLine();
    }

    if (++ticks % 90 == 0)   // autosave a few seconds after any change
        engine.saveIfDirty();
}

void MainComponent::tabChanged()
{
    recordBand->setVisible (! studioShown);   // (in the Stage's and the Mixer's own toolbars)

    for (auto* tab : { &stageTab, &studioTab })
        ui::setStyle (*tab, "pill");   // (the Studio's shell strip too, in the Stage's look)

    masterControls.setVisible (studioShown);   // (on the Stage the Output master is on the Main mix tab, Design/10 D9)
    playButton->setVisible (! studioShown);
    recordingState.setVisible (true);   // (the Studio's shell strip always has it; the tabs' top bar only while recording)
    stageTab.setToggleState (! studioShown, dontSendNotification);
    studioTab.setToggleState (studioShown, dontSendNotification);
    resized();
    studioChanged();
    updateNeeds();
    updateHelpLine();
    repaint();
}

void MainComponent::showMixer (bool show, int mixOwnerId)
{
    // (no Mixes tab: the Main mix tab, or the player's own Mix page, on the Stage: Design/10 D1)
    showStage();

    if (show)
        stage->showMix (mixOwnerId, false);
}

void MainComponent::showStage()
{
    studioShown = false;
    studioPill = 0;

    if (studioView != nullptr)
        studioView->setVisible (false);

    stage->setVisible (true);
    stage->tick();
    placeRecordBand();

    if (recordBand != nullptr)
        tabChanged();

    if (isShowing())
        grabKeyboardFocus();
}

bool MainComponent::testWindow (const StringArray& words, String& result)
{
    if (words[0] == "hover")   // hover <x> <y> (window coordinates): as if the pointer rested there, for the help line
    {
        const Point<int> at (words[1].getIntValue(), words[2].getIntValue());
        auto* under = getComponentAt (at);
        helpLine.pretendUnder = under;

        if (under != nullptr)
            under->mouseMove (MouseEvent (Desktop::getInstance().getMainMouseSource(), under->getLocalPoint (this, at).toFloat(), {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          under, under, Time::getCurrentTime(), under->getLocalPoint (this, at).toFloat(), Time::getCurrentTime(), 0, false));

        return true;
    }

    if (words[0] == "nodevice")   // nodevice <name>|off: as if the audio device of that name had gone
    {
        pretendGone = words[1] == "off" ? String() : words.joinIntoString (" ", 1);
        updateShell();
        return true;
    }

    if (words[0] == "fix")   // fix <n>: the list's n-th row, as chosen; fix note: the grey line's link
    {
        updateNeeds();

        if (words[1] == "note")                                                  helpLine.onNote();
        else if (isPositiveAndBelow (words[1].getIntValue(), needList.size()))   mend (Array<needs::Need> (needList)[words[1].getIntValue()]);
        else                                                                     result = "no such need";

        return true;
    }

    if (words[0] == "unhover")
    {
        helpLine.pretendUnder = nullptr;
        return true;
    }

    if (words[0] == "windowdump")
        updateNeeds();

    if (words[0] == "windowdump")   // windowdump <file.json>: the tab buttons' words and tooltips, and each menu's items with their keys
    {
        auto* root = new DynamicObject();
        Array<var> tabs;

        for (auto* tab : { &stageTab, &studioTab })
        {
            auto* t = new DynamicObject();
            t->setProperty ("text", tab->getButtonText());
            t->setProperty ("tooltip", tab->getTooltip());
            t->setProperty ("on", tab->getToggleState());
            tabs.add (var (t));
        }

        root->setProperty ("tabs", tabs);
        auto* menus = new DynamicObject();

        for (const auto& name : getMenuBarNames())
        {
            Array<var> items;
            const auto menu = getMenuForIndex (0, name);

            for (PopupMenu::MenuItemIterator it (menu, false); it.next();)
                if (const auto& item = it.getItem(); ! item.isSeparator && item.text.isNotEmpty())
                {
                    auto key = item.shortcutKeyDescription;   // (a command item's key is the command manager's)

                    if (key.isEmpty() && item.commandManager != nullptr)
                        if (const auto keys = item.commandManager->getKeyMappings()->getKeyPressesAssignedToCommand (item.itemID); ! keys.isEmpty())
                            key = keys.getReference (0).getTextDescription();

                    items.add (item.text + (key.isNotEmpty() ? " | " + key : String()));
                }

            menus->setProperty (name, items);
        }

        root->setProperty ("menus", var (menus));

        {   // what needs fixing: the help line's orange line, the grey one, the sign, the list
            auto* o = new DynamicObject();
            const auto& n = helpLine.shownNeed();
            o->setProperty ("line", (n.who + " " + n.strong + " " + n.rest).trim());
            o->setProperty ("action", n.action);
            o->setProperty ("more", n.more);
            o->setProperty ("note", n.note);
            o->setProperty ("noteAction", n.noteAction);
            o->setProperty ("cut", helpLine.needIsCut());
            o->setProperty ("helpLine", helpLine.isVisible());
            o->setProperty ("sign", needsSign->isVisible() ? needsSign->getButtonText() : String());
            o->setProperty ("signX", needsSign->getX());
            o->setProperty ("signRight", needsSign->getRight());
            o->setProperty ("signY", needsSign->getY());
            o->setProperty ("recordX", recordBand->getX());
            o->setProperty ("clockX", recordingState.getX());
            o->setProperty ("clockWhole", recordingState.getWidth() >= recordingState.idealWidth());
            o->setProperty ("engineRight", engineStatus.getX());
            o->setProperty ("engineWhole", engineStatus.getWidth() >= engineStatus.idealWidth());
            Array<var> list;

            for (auto& each : needList)
                list.add (each.text() + (each.action.isNotEmpty() ? " [" + each.action + "]" : String()));

            o->setProperty ("list", list);
            root->setProperty ("needs", var (o));
        }

        {   // the Edit menu's Undo as this tab has it: its name, whether it can be chosen, and its help
            ApplicationCommandInfo undo (cmdUndo);
            getCommandInfo (cmdUndo, undo);
            auto* u = new DynamicObject();
            u->setProperty ("name", undo.shortName);
            u->setProperty ("help", undo.description);
            u->setProperty ("active", (undo.flags & ApplicationCommandInfo::isDisabled) == 0);
            root->setProperty ("undo", var (u));
        }

        {   // Record take: its caption, the song menu, and the new song's name field while it is open
            auto* rb = new DynamicObject();
            const auto rect = [this] (Rectangle<int> r)
            {
                const auto at = getLocalArea (recordBand.get(), r);
                auto* o = new DynamicObject();
                o->setProperty ("x", at.getX()); o->setProperty ("y", at.getY()); o->setProperty ("w", at.getWidth()); o->setProperty ("h", at.getHeight());
                return var (o);
            };
            rb->setProperty ("caption", recordBand->captionW() > 0 ? RecordBandControl::caption : String());
            rb->setProperty ("narrow", recordBand->narrow);
            rb->setProperty ("noCaption", recordBand->noCaption);
            rb->setProperty ("rect", rect (recordBand->getLocalBounds()));
            rb->setProperty ("captionRect", rect (recordBand->captionArea()));
            rb->setProperty ("songRect", rect (recordBand->songArea()));
            rb->setProperty ("songHelp", RecordBandControl::songHelp);
            rb->setProperty ("captionFits", GlyphArrangement::getStringWidthInt (ui::caption(), RecordBandControl::caption) + 6 <= recordBand->captionArea().getWidth());

            if (auto* field = recordBand->songField())
            {
                rb->setProperty ("fieldHint", field->getTextToShowWhenEmpty());
                rb->setProperty ("fieldTooltip", field->getTooltip());
                rb->setProperty ("fieldText", field->getText());
            }

            root->setProperty ("recordBand", var (rb));
        }

        File (words[1]).replaceWithText (JSON::toString (var (root)));
        return true;
    }

    if (words[0] == "credits")   // credits <file.txt>: the Credits window's text written out | credits open: the window
    {
        if (words[1] == "open")   showCredits();
        else                      File (words[1]).replaceWithText (creditsText());

        return true;
    }

    if (words[0] == "windowsize")   // windowsize <w> <h>: the window's contents at that size (below the smallest the app allows too, to see what gives way)
    {
        if (auto* window = findParentComponentOfClass<ResizableWindow>())
            window->setContentComponentSize (words[1].getIntValue(), words[2].getIntValue());

        return true;
    }

    if (words[0] == "newsongfield")   // newsongfield open|close: Record take's "New song..." field, as the menu item opens it (close: Escape)
    {
        if (words[1] == "open")
            recordBand->startNewSong();
        else if (auto* field = recordBand->songField(); field != nullptr && field->onEscapeKey != nullptr)
            field->onEscapeKey();

        return true;
    }

    if (words[0] == "command")   // command <menu row name>: that row of the menu bar, as if chosen there (the driver cannot open a menu)
    {
        const auto name = words.joinIntoString (" ", 1);

        for (auto& row : commandRows())
        {
            ApplicationCommandInfo info (row.id);
            getCommandInfo (row.id, info);

            if (String (row.name) == name || info.shortName == name)
            {
                if ((info.flags & ApplicationCommandInfo::isDisabled) != 0)
                    result = "not available now: " + name + "\n";
                else if (! commands.invokeDirectly (row.id, false))
                    result = "not done: " + name + "\n";

                return true;
            }
        }

        result = "no such row: " + name + "\n";
        return true;
    }

    if (words[0] == "commandinfo")   // commandinfo <file.json>: every command as the menu bar shows it now: name, key, available, ticked
    {
        Array<var> list;

        for (auto& row : commandRows())
        {
            ApplicationCommandInfo info (row.id);
            getCommandInfo (row.id, info);
            auto* o = new DynamicObject();
            o->setProperty ("row", String (row.name));
            o->setProperty ("name", info.shortName);
            o->setProperty ("menu", String (row.menu));
            o->setProperty ("key", row.key.isValid() ? row.key.getTextDescription() : String());
            o->setProperty ("active", (info.flags & ApplicationCommandInfo::isDisabled) == 0);
            o->setProperty ("ticked", (info.flags & ApplicationCommandInfo::isTicked) != 0);
            list.add (var (o));
        }

        auto* root = new DynamicObject();
        root->setProperty ("commands", list);
        root->setProperty ("recording", recordingState.words());
        root->setProperty ("stop", stopButton.isVisible());
        root->setProperty ("sign", needsSign->isVisible() ? needsSign->getButtonText() : String());
        root->setProperty ("signX", needsSign->getX());
        root->setProperty ("signRight", needsSign->getRight());
        root->setProperty ("clockX", recordingState.getX());
        root->setProperty ("clockRight", recordingState.getRight());
        root->setProperty ("shellY", needsSign->getY());
        root->setProperty ("studio", studioShown);
        root->setProperty ("mixer", false);   // (no Mixes tab: kept so older checks read "not shown")
        root->setProperty ("appearance", appearanceWindow != nullptr);
        File (words[1]).replaceWithText (JSON::toString (var (root)));
        return true;
    }

    if (words[0] == "help")   // help on|off: the hover-help line shown or hidden (View > Hover help); hidden, floating tips take its place
    {
        setHelpShown (words[1] == "on");
        return true;
    }

    if (words[0] == "tip" || words[0] == "tipdump")
    {
        // tip <x> <y> <file.json> <text...>: a floating tip shown at that point of the window, as one is after a pause |
        // tip hide <file.json> | tipdump <file.json>. Each writes, right away, whether there are floating tips and the
        // tip window: on the desktop, parented, shown, where. (Right away: a tip shown by hand closes at the next tick of
        // its timer when the real pointer is not over this app, as in a test it is not.)
        const auto file = words[0] == "tipdump" ? words[1] : words[1] == "hide" ? words[2] : words[3];

        if (words[0] == "tip" && tooltips != nullptr)
        {
            if (words[1] == "hide")   tooltips->hideTip();
            else                      tooltips->displayTip (localPointToGlobal (Point<int> (words[1].getIntValue(), words[2].getIntValue())), words.joinIntoString (" ", 4));
        }

        auto* o = new DynamicObject();
        o->setProperty ("exists", tooltips != nullptr);
        o->setProperty ("helpLine", helpLine.isVisible());
        o->setProperty ("needs", needList.size());

        StringArray needWords;
        for (auto& n : needList)
            needWords.add (n.text());
        o->setProperty ("needWords", needWords.joinIntoString (" | "));

        if (tooltips != nullptr)
        {
            o->setProperty ("onDesktop", tooltips->isOnDesktop());
            o->setProperty ("hasParent", tooltips->getParentComponent() != nullptr);
            o->setProperty ("visible", tooltips->isVisible());
            const auto r = tooltips->getScreenBounds();
            o->setProperty ("rect", Array<var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() });
            const auto w = getScreenBounds();
            o->setProperty ("window", Array<var> { w.getX(), w.getY(), w.getWidth(), w.getHeight() });
        }

        File (file).replaceWithText (JSON::toString (var (o)));
        return true;
    }

    if (words[0] == "windowshot")   // windowshot <file.png>: the whole window, shell strip included
    {
        const auto image = createComponentSnapshot (getLocalBounds(), true, 1.0f);
        File (words[1]).deleteFile();
        FileOutputStream out { File (words[1]) };
        PNGImageFormat().writeImageToStream (image, out);
        return true;
    }

    if (words[0] == "appearance")   // appearance open | close | shot <file.png> | click <x> <y> (in the page)
    {
        if (words[1] == "open")
            showAppearance();
        else if (words[1] == "close" && appearanceWindow != nullptr)
            delete appearanceWindow.getComponent();
        else if (appearanceWindow == nullptr || appearanceWindow->getContentComponent() == nullptr)
            result = "Appearance is not open\n";
        else if (auto* page = appearanceWindow->getContentComponent(); words[1] == "shot")
        {
            const auto image = page->createComponentSnapshot (page->getLocalBounds(), true, 1.0f);
            File (words[2]).deleteFile();
            FileOutputStream out { File (words[2]) };
            PNGImageFormat().writeImageToStream (image, out);
        }
        else if (words[1] == "click")
        {
            const Point<float> at ((float) words[2].getIntValue(), (float) words[3].getIntValue());
            auto* under = page->getComponentAt (at.toInt());
            under = under != nullptr ? under : page;
            const auto local = under->getLocalPoint (page, at);
            const auto now = Time::getCurrentTime();
            const auto event = [&] (ModifierKeys mods) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), local, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                                            under, under, now, local, now, 1, false); };
            under->mouseDown (event (ModifierKeys::leftButtonModifier));
            under->mouseUp (event ({}));
        }

        return true;
    }

    if (words[0] == "windowkey")   // windowkey <key description>: a key as the window gets it (the tab first, then the keys every tab shares)
    {
        const auto key = KeyPress::createFromDescription (words.joinIntoString (" ", 1));
        auto* focused = getCurrentlyFocusedComponent();
        result = key.isValid() && keyPressed (key) ? String()
               : "key not taken: " + words.joinIntoString (" ") + (focused != nullptr ? " (keyboard with " + String (typeid (*focused).name()) + " " + focused->getName() + ")" : String()) + "\n";
        return true;
    }

    return false;
}

String MainComponent::testMixer (const StringArray& words)
{
    String result;

    if (words[0] == "windowdump" && testWindow (words, result))   // (reads the window as it is, without showing the Mixes tab first)
        return result;

    if (words[0] == "window")   // window <verb> ...: the words every tab shares, on the tab that is showing (the Studio too)
    {
        StringArray rest (words);
        rest.remove (0);
        return testWindow (rest, result) ? result : "no such window word: " + rest[0] + "\n";
    }

    // (no Mixes tab: the mixer embedded in the Stage, on the tab and page showing; "mix <id>" opens that one)
    if (studioShown)
        showStage();

    if (testWindow (words, result))
        return result;

    if (words[0] == "mix")
    {
        stage->showMix (words[1].getIntValue(), false);
        return {};
    }

    StringArray rest (words);
    rest.insert (0, "mixer");
    return stage->test (rest);
}

String MainComponent::testStage (const StringArray& words)
{
    if (studioShown)
        showStage();

    String result;
    return testWindow (words, result) ? result : stage->test (words);
}

void MainComponent::showStudio()
{
    // arriving from the Play back caption ("Click Studio"): one caption on the Stage pill (B4)
    if (guide != nullptr && guide->isOpen() && ! studioShown && caption != nullptr && caption->isVisible())
        if (auto* s = guide->shown(); s != nullptr && s->kind == firstrun::Kind::playBack && s->ring == firstrun::Ring::studioTab)
            studioPill = 1;

    studioShown = true;
    stage->setVisible (false);

    auto& view = studioTab_();
    tabChanged();
    view.setVisible (true);
    view.toFront (true);
    resized();   // (the window's own things in the top bar and footer stand over the view)
}

//==============================================================================
// THE MENU BAR
StringArray MainComponent::getMenuBarNames()
{
    return { "File", "Edit", "View", "Track", "Transport", "Window", "Help" };
}

void MainComponent::getAllCommands (Array<CommandID>& all)
{
    for (auto& row : commandRows())
        all.add (row.id);
}

void MainComponent::getCommandInfo (CommandID id, ApplicationCommandInfo& info)
{
    auto* row = commandRow (id);

    if (row == nullptr)
        return;

    auto& song = engine.studio();
    const auto recording = song.isRecording();
    String name (row->name);
    String about (row->about);
    auto active = ! row->studioOnly || studioShown;   // a Studio command keeps its name on the other tabs, and is unavailable there
    auto ticked = false;

    switch (id)
    {
        case cmdUndo:
            // (the Stage has nothing of its own to undo since its moves and pictures went: docs/stage-tabs-plan.md 7, keys)
            if (! studioShown)
                about = "Undo works in the Studio. What is set on the Stage is changed back where it was set";

            active = studioShown && song.canUndo();

            if (song.canUndo())
                name = "Undo " + song.project().undo.getUndoDescription();
            break;
        case cmdRedo:           active = active && song.canRedo(); break;
        case cmdNewSong:
        case cmdRenameSong:     active = ! recording; break;
        case cmdCloseSong:      active = ! recording && song.songTabs().size() > 1; break;
        case cmdShowSongFiles:  active = song.project().folder() != File(); break;
        case cmdStage:          ticked = ! studioShown; break;
        case cmdStudio:         ticked = studioShown; break;
        case cmdHelpLine:       ticked = helpShown; break;
        case cmdTrackEffects:   ticked = studioShown && studioView != nullptr && studioView->effects.isVisible(); active = studioShown && studioView != nullptr && studioView->effects.available(); break;
        case cmdSongMixer:      ticked = studioShown && studioView != nullptr && studioView->mixer.isVisible(); break;
        case cmdClick:          ticked = engine.transport.clickOn.load(); break;
        case cmdInspector:      ticked = studioShown && studioView != nullptr && studioView->inspectorShown(); break;
        case cmdBrowser:        ticked = studioShown && studioView != nullptr && studioView->browserShown(); break;
        case cmdEffectsWhole:   active = studioShown && studioView != nullptr && studioView->effects.available(); break;
        case cmdPointer:        ticked = studioShown && studioView != nullptr && ! studioView->arrange.splitTool; break;
        case cmdSplitTool:      ticked = studioShown && studioView != nullptr && studioView->arrange.splitTool; break;
        case cmdSnap:           ticked = studioShown && studioView != nullptr && studioView->arrange.snapOn; break;
        case cmdFollow:         ticked = studioShown && studioView != nullptr && studioView->arrange.follow; break;
        case cmdPaste:          active = active && studioView != nullptr && studioView->arrange.canPaste(); break;
        case cmdAddMarker:      active = active && ! recording; break;
        case cmdMuteTrack:
        case cmdSoloTrack:
        {
            // (ticked while the track clicked last is muted, or soloed; its name in the menu)
            if (studioShown && studioView != nullptr)
                if (const auto track = song.project().trackWithId (studioView->arrange.selectedTrack); track.isValid())
                {
                    ticked = (bool) track.getProperty (id == cmdMuteTrack ? studio::ids::mute : studio::ids::solo, false);
                    name << ": " << track.getProperty (studio::ids::name).toString();
                }

            break;
        }
        case cmdRecord:         name = recording ? "Stop recording" : "Record take"; break;
        case cmdMaster:         active = active && ! song.project().masterTrack().isValid(); break;
        case cmdAudioTrack:
        case cmdMidiTrack:
        case cmdBus:
        case cmdFolder:         active = active && ! recording; break;
        case cmdHearInput:
        {
            // (an audio track clicked last, with an input: ticked while its input is heard)
            active = false;

            if (studioShown && studioView != nullptr)
                if (const auto track = song.project().trackWithId (studioView->arrange.selectedTrack);
                    track.isValid() && song.project().takesInput (track) && song.project().inputOf (track) >= 0)
                {
                    active = true;
                    ticked = engine.studio().trackInputHeard (studioView->arrange.selectedTrack);
                    name << ": " << track.getProperty (studio::ids::name).toString();
                }

            break;
        }
        case cmdImportAudio:    active = ! recording && song.canImport(); break;
        case cmdImportMidi:     active = ! recording; break;
        case cmdImportLogic:    active = ! recording && song.canImport(); break;
        case cmdPrevScene:      active = engine.currentScene > 0; break;
        case cmdNextScene:      active = ! engine.scenes.isEmpty() && engine.currentScene < engine.scenes.size() - 1; break;
        case cmdUpdateScene:    active = isPositiveAndBelow (engine.currentScene, engine.scenes.size()); break;
        case cmdDrumNotes:
        {
            active = false;

            for (auto* m : engine.members)
                active = active || (m->processor() != nullptr && isSuperior (*m));

            break;
        }
        default: break;
    }

   #if JUCE_WINDOWS
    // Windows' own words for two of the Mac's items: its file browser, and a window made as big as the screen.
    if (id == cmdShowSongFiles)   name = "Show song files in File Explorer";
    if (id == cmdZoomWindow)      name = "Maximise";
   #endif

    info.setInfo (name, about, row->menu, 0);
    info.setActive (active);
    info.setTicked (ticked);

    if (row->key.isValid())
        info.addDefaultKeypress (row->key.getKeyCode(), row->key.getModifiers());
}

PopupMenu MainComponent::getMenuForIndex (int, const String& name)
{
    PopupMenu menu;
    const auto add = [this, &menu] (std::initializer_list<CommandID> ids)
    {
        for (const auto id : ids)
        {
            if (id == 0)   menu.addSeparator();
            else           menu.addCommandItem (&commands, id);
        }
    };

    auto& song = engine.studio();

    if (name == "File")
    {
        add ({ cmdNewSong });

        // every song: the ones with a tab first (the open one ticked), then the ones put away
        PopupMenu songs;
        auto names = song.songTabs();
        const auto tabs = names.size();

        for (const auto& other : studio::Project::namesIn (song.projectsFolder()))
            if (! names.contains (other))
                names.add (other);

        for (int i = 0; i < names.size(); ++i)
        {
            if (i == tabs && tabs > 0)
                songs.addSeparator();

            songs.addItem (firstOpenSong + i, names[i].isNotEmpty() ? names[i] : String ("Untitled"), ! song.isRecording(), names[i] == song.currentSong());
        }

        menu.addSubMenu ("Open song", songs);
        add ({ cmdCloseSong, cmdRenameSong, 0, cmdImportAudio, cmdImportMidi, cmdImportLogic, cmdExport, cmdShowSongFiles, 0, cmdAddPlayer });

        if (const auto saved = engine.savedMembers(); ! saved.isEmpty())
        {
            PopupMenu players;

            for (int i = 0; i < saved.size(); ++i)
                players.addItem (firstSavedPlayer + i, saved.getReference (i).name
                                                          + (saved.getReference (i).summary.isNotEmpty() ? "  (" + saved.getReference (i).summary + ")" : String()));

            menu.addSubMenu ("Saved players", players);
        }


       #if JUCE_WINDOWS
        // Windows: the Mac's Live Room > Quit is File > Exit, at the foot of File as in every Windows program
        // (Alt F4 is Windows' own key for it: it arrives as the window's close button).
        menu.addSeparator();
        PopupMenu::Item exitItem ("Exit");
        exitItem.setID (winExitItem);
        exitItem.shortcutKeyDescription = KeyPress (KeyPress::F4Key, ModifierKeys::altModifier, 0).getTextDescription();   // (written as the other keys are)
        menu.addItem (exitItem);
       #endif
    }
    else if (name == "Edit")
    {
        add ({ cmdUndo, cmdRedo, 0, cmdCut, cmdCopy, cmdPaste, cmdDuplicate, cmdDelete, cmdSelectAll, 0, cmdSplit, cmdMuteClip, 0, cmdPointer, cmdSplitTool, cmdSnap });

       #if JUCE_WINDOWS
        // Windows has no app menu: the Mac's Settings, Audio settings and Appearance go at the foot of Edit, where
        // Windows programs and DAWs (Cubase, Audacity) keep their settings (Ctrl , as on the Mac).
        add ({ 0, cmdSettings, cmdAudioSettings, cmdAppearance });
       #endif
    }
    else if (name == "View")
    {
        add ({ cmdStage, cmdMixer, cmdStudio, 0, cmdInspector, cmdBrowser, 0, cmdSongMixer, cmdEditor, cmdTrackEffects });

        PopupMenu whole;   // the lower zone at the whole height of the Studio (Shift X, E, D)

        for (const auto id : { cmdMixerWhole, cmdEditorWhole, cmdEffectsWhole })
            whole.addCommandItem (&commands, id);

        menu.addSubMenu ("Whole height", whole, studioShown);
        add ({ cmdHelpLine, 0, cmdZoomIn, cmdZoomOut, cmdZoomSel, cmdZoomFit, cmdTaller, cmdShorter, 0, cmdFollow });
    }
    else if (name == "Track")
    {
        add ({ cmdMuteTrack, cmdSoloTrack, cmdHearInput, 0, cmdAudioTrack, cmdMidiTrack, cmdBus, cmdFolder, cmdMaster });
    }
    else if (name == "Transport")
    {
        add ({ cmdPlay, cmdRecord, 0, cmdToStart, cmdPrevMarker, cmdNextMarker, cmdAddMarker, 0, cmdLoop, cmdPunch, cmdClick });

        PopupMenu countIn;

        for (int bars = 0; bars <= 4; ++bars)
            countIn.addItem (firstCountIn + bars, bars == 0 ? String ("None") : String (bars) + (bars == 1 ? " bar" : " bars"), true, bars == song.countInBars());

        menu.addSubMenu ("Count-in", countIn);
        add ({ cmdTap, 0, cmdPrevScene, cmdNextScene, cmdUpdateScene, cmdSaveScene });
    }
    else if (name == "Window")
    {
        add ({ cmdMinimise, cmdZoomWindow, 0, cmdPhones, cmdMidiMonitor, cmdHatPedal, cmdDrumNotes });
    }
    else if (name == "Help")
    {
        add ({ cmdHelpLine, cmdSetUpRoom });

       #if JUCE_WINDOWS
        add ({ 0, cmdCredits });   // (Windows: what the Mac's app menu holds about the app itself goes at the foot of Help)
       #endif
    }

    return menu;
}

void MainComponent::menuItemSelected (int itemId, int)
{
    // (the items that are not commands: the lists inside the submenus)
    auto& song = engine.studio();

   #if JUCE_WINDOWS
    if (itemId == winExitItem)
    {
        MessageManager::callAsync ([] { if (auto* app = JUCEApplication::getInstance()) app->systemRequestedQuit(); });   // (as the window's close button does)
        return;
    }
   #endif

    if (itemId >= firstSavedPlayer)
    {
        const auto saved = engine.savedMembers();

        if (isPositiveAndBelow (itemId - firstSavedPlayer, saved.size()))
        {
            const auto uid = saved.getReference (itemId - firstSavedPlayer).uid;

            if (auto* m = engine.addSavedMember (uid))
            {
                stage->select (m->id);
            }
        }
    }
    else if (itemId >= firstCountIn)
    {
        song.setCountInBars (itemId - firstCountIn);

        if (studioView != nullptr)
            studioView->bar.refresh();

        menuState.clear();
    }
    else if (itemId >= firstOpenSong)
    {
        auto names = song.songTabs();

        for (const auto& other : studio::Project::namesIn (song.projectsFolder()))
            if (! names.contains (other))
                names.add (other);

        if (isPositiveAndBelow (itemId - firstOpenSong, names.size()))
            song.switchSong (names[itemId - firstOpenSong]);
    }
}

bool MainComponent::perform (const InvocationInfo& info)
{
    const auto id = info.commandID;
    auto* row = commandRow (id);

    if (row == nullptr)
        return false;

    if (row->studioOnly && ! studioShown)
        return true;

    if (row->sentAsKey)   // what the Studio does from the keyboard, it does the same from the menu
    {
        studioTab_().keyPressed (row->key);
        return true;
    }

    auto& song = engine.studio();

    switch (id)
    {
        case cmdNewSong:        startNewSongInTopBar(); break;
        case cmdRenameSong:     showStudio(); studioTab_().songs.startRename(); break;
        case cmdCloseSong:      song.closeSongTab (song.currentSong()); break;
        case cmdShowSongFiles:  song.project().folder().revealToUser(); break;
        case cmdAddPlayer:      showStage(); stage->showAddSheet(); break;
        case cmdImportAudio:    showStudio(); studioTab_().chooseImportFile(); break;
        case cmdImportMidi:     showStudio(); studioTab_().chooseMidiFile(); break;
        case cmdImportLogic:    showStudio(); studioTab_().chooseLogicProject(); break;

        case cmdStage:          showStage(); break;
        case cmdMixer:          showMixer (true); break;   // View > Main mix: the Stage on its Main mix tab
        case cmdStudio:         showStudio(); break;
        case cmdHelpLine:       setHelpShown (! helpShown); break;
        case cmdSetUpRoom:      setUpTheBand(); break;
        case cmdAppearance:     showAppearance(); break;
        case cmdMuteClip:       studioTab_().arrange.toggleMuteSelected(); break;
        case cmdPointer:
        case cmdSplitTool:
        {
            auto& a = studioTab_().arrange;
            a.splitTool = id == cmdSplitTool;

            if (a.onChange != nullptr)
                a.onChange (studio::Arrange::view);

            break;
        }
        case cmdMuteTrack:
        case cmdSoloTrack:
        {
            // the track clicked last (its header, or a clip on it). Through the one door a take leaves open: what is heard changes, never what is recorded
            auto& a = studioTab_().arrange;
            const auto& property = id == cmdMuteTrack ? studio::ids::mute : studio::ids::solo;
            const auto track = song.project().trackWithId (a.selectedTrack);

            if (! track.isValid())
                a.say (id == cmdMuteTrack ? "Click a track first: M then mutes it, and 0 mutes the selected clips."
                                          : "Click a track first: S then solos it.");
            else
                a.setTrackMix (a.selectedTrack, property, ! (bool) track.getProperty (property, false));

            break;
        }
        case cmdAddMarker:
        {
            auto& a = studioTab_().arrange;

            if (a.locked() || a.askName == nullptr)
                break;

            const auto at = a.daw.position();
            a.askName ("New marker", "Marker " + String (a.markers().size() + 1), [&a, at] (const String& markerName) { a.addMarker (at, markerName); });
            break;
        }
        case cmdTaller:         studioTab_().arrange.setHeightScale (studioTab_().arrange.heightScale * 1.25); break;
        case cmdShorter:        studioTab_().arrange.setHeightScale (studioTab_().arrange.heightScale / 1.25); break;

        case cmdAudioTrack:     studioTab_().addTrack ("audio"); break;
        case cmdHearInput:
        {
            auto& a = studioTab_().arrange;
            const auto track = song.project().trackWithId (a.selectedTrack);

            if (track.isValid() && song.project().takesInput (track) && song.project().inputOf (track) >= 0)
                studio::trackinput::hearItClicked (a, a.selectedTrack);
            else
                a.say ("Click an audio track with an input first: Shift I then switches what you hear of it.");

            break;
        }
        case cmdMidiTrack:      studioTab_().addTrack ("midi"); break;
        case cmdBus:            studioTab_().addTrack ("bus"); break;
        case cmdFolder:         studioTab_().addTrack ("folder"); break;
        case cmdMaster:         studioTab_().addTrack ("master"); break;

        case cmdPlay:           togglePlay(); break;
        case cmdRecord:         recordTake(); break;
        case cmdPunch:          studioTab_().bar.togglePunch(); break;
        case cmdClick:          engine.setClick (! engine.transport.clickOn.load()); if (studioView != nullptr) studioView->bar.refresh(); break;
        case cmdTap:            engine.tapTempo(); break;
        case cmdPrevScene:      engine.stepScene (-1); break;
        case cmdNextScene:      engine.stepScene (1); break;
        case cmdUpdateScene:    stage->updateScene(); break;
        case cmdSaveScene:      showStage(); stage->saveNewScene(); break;

        case cmdSettings:       showSettingsMenu(); break;
        case cmdCredits:        showCredits(); break;
        case cmdAudioSettings:  showAudioSettings(); break;
        case cmdPhones:         showPhones(); break;
        case cmdMidiMonitor:    showMidi(); break;
        case cmdHatPedal:       showHatPedal(); break;
        case cmdDrumNotes:
        {
            for (auto* m : engine.members)
                if (m->processor() != nullptr && isSuperior (*m))
                    return showDrumNotes (m->id), true;

            break;
        }
        case cmdMinimise:       if (auto* peer = getPeer()) peer->setMinimised (true); break;
        case cmdZoomWindow:     if (auto* window = dynamic_cast<ResizableWindow*> (getTopLevelComponent())) window->setFullScreen (! window->isFullScreen()); break;
        default:                return false;
    }

    menuState.clear();   // (whatever it changed, the menus are brought up to date at the next look)
    return true;
}

//==============================================================================
void MainComponent::showPhones()
{
    auto panel = std::make_unique<RemotePanel> (remote);

    if (guide != nullptr && guide->isOpen())   // (B7: it carries the Phone app step's ring and caption itself)
        panel->setGuide ([safe = SafePointer<MainComponent> (this)] (GuideCaption& c)
                         {
                             if (safe == nullptr || safe->guide == nullptr || ! safe->guide->isOpen())
                                 return false;

                             auto words = safe->guide->windowCaption (firstrun::Ring::phonesCode);
                             words.width = 300 - 32;
                             c.setContent (words);
                             return ! words.empty();
                         },
                         [safe = SafePointer<MainComponent> (this)] (int a, int cause) { if (safe != nullptr && safe->guide != nullptr) safe->guide->press ((firstrun::Action) a, cause); });

    StageView::callOut (std::move (panel), settingsButton, *this, stage->pluginMayShow());
}

void MainComponent::showMidi (Component* from)
{
    auto* target = from != nullptr ? from : static_cast<Component*> (&settingsButton);
    StageView::callOut (std::make_unique<MidiMonitor> (engine), *target, *this, stage->pluginMayShow());
}

void MainComponent::showHatPedal()
{
    // A window of its own, kept open beside the band while you play (as Drum Notes is).
    if (hatWindow != nullptr)
        delete hatWindow.getComponent();

    DialogWindow::LaunchOptions options;
    options.content.setOwned (new HatPedalPanel (engine));
    options.dialogTitle = "Hi-hat pedal";
    options.dialogBackgroundColour = ui::bg2;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.componentToCentreAround = this;
    hatWindow = options.launchAsync();

    if (hatWindow != nullptr)
        hatWindow->setResizeLimits (640, 380, 1800, 1200);
}

Component* MainComponent::hatPedal() const
{
    return hatWindow != nullptr ? hatWindow->getContentComponent() : nullptr;
}

void MainComponent::showDrumNotes (int memberId)
{
    // One window, kept open beside the band while you play: hitting the kit doesn't close it as a pop-up would.
    if (drumWindow != nullptr)
        delete drumWindow.getComponent();

    DialogWindow::LaunchOptions options;
    options.content.setOwned (new DrumNotesPanel (engine, memberId));
    options.dialogTitle = "Drum notes";
    options.dialogBackgroundColour = ui::bg2;
    options.escapeKeyTriggersCloseButton = false;   // Esc stops listening instead
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.componentToCentreAround = this;
    drumWindow = options.launchAsync();

    if (drumWindow != nullptr)
        drumWindow->setResizeLimits (720, 420, 1600, 1200);
}

Component* MainComponent::drumNotes() const
{
    return drumWindow != nullptr ? drumWindow->getContentComponent() : nullptr;
}

void MainComponent::pinPanel (const String& name)
{
    // For developer screenshots only: the same panel in the same place, but not modal, so it stays open
    // while another app is in front.
    pinnedBox.reset();
    auto* button = &settingsButton;

    if (name == "phones")        pinnedPanel = std::make_unique<RemotePanel> (remote);
    else                         pinnedPanel = std::make_unique<MidiMonitor> (engine);

    pinnedBox = std::make_unique<CallOutBox> (*pinnedPanel, getLocalArea (button, button->getLocalBounds()), this);
}

void MainComponent::showSettingsMenu()
{
    // The things that are set up once, or only looked at when something is wrong, kept out of the way of playing.
    enum { audio = 1, phones, stems, recordings, rescan, midi, wavFiles, appearance, secondBase = 100 };

    PopupMenu menu;
    menu.addItem (audio, "Audio settings...");
    menu.addItem (appearance, "Appearance...");

    // A second audio device to listen to beside the interface: a drum module that sends its own sound over USB.
    PopupMenu secondMenu;
    const auto secondChoices = engine.secondInputChoices();
    secondMenu.addItem (secondBase, "None", true, engine.secondInputWanted.isEmpty());

    if (engine.secondInputWanted.isNotEmpty() && ! secondChoices.contains (engine.secondInputWanted))
        secondMenu.addItem (-1, engine.secondInputWanted + " (not connected)", false, true);

    for (int i = 0; i < secondChoices.size(); ++i)
        secondMenu.addItem (secondBase + 1 + i, secondChoices[i], true, secondChoices[i] == engine.secondInputWanted);

    menu.addSubMenu ("Second audio input", secondMenu);
    menu.addItem (phones, "Room and phones...");
    menu.addSeparator();
    menu.addSectionHeader ("Recording");
    menu.addItem (wavFiles, engine.isRecording() ? "Stop writing WAV files" : "Write WAV files (separate from Record take)...");
    menu.addItem (stems, "Also record a separate file for each player", ! engine.isRecording(), engine.recordStems);
    menu.addItem (recordings, "Show recordings in Finder");
    menu.addSeparator();
    menu.addSectionHeader ("Troubleshooting");
    menu.addItem (rescan, "Rescan plugins", ! engine.isScanning());
    menu.addItem (midi, "MIDI monitor...");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (settingsButton), [this, secondChoices] (int result)
    {
        if (result == secondBase)      engine.setSecondInput ({});
        else if (result > secondBase)  engine.setSecondInput (secondChoices[result - secondBase - 1]);
        else if (result == audio)      showAudioSettings();
        else if (result == appearance) showAppearance();
        else if (result == phones)     showPhones();
        else if (result == midi)       showMidi();
        else if (result == rescan)     engine.startScan();
        else if (result == wavFiles)   { if (engine.isRecording()) engine.stopRecording(); else engine.startRecording(); updateShell(); }
        else if (result == stems)
        {
            engine.recordStems = ! engine.recordStems;
            engine.touch();
        }
        else if (result == recordings)
        {
            engine.recordingsFolder().createDirectory();
            engine.recordingsFolder().revealToUser();
        }
    });
}

void MainComponent::showAppearance()
{
    // Settings > Appearance (Design/06-studio-lower.md section 7): what the Studio's tracks are coloured by, and the
    // scheme. A window of its own, kept open beside the Studio so the change is seen as it is made; no Done.
    if (appearanceWindow != nullptr)
    {
        appearanceWindow->toFront (true);
        return;
    }

    auto page = studio::makeSettingsCard (studioTab_().arrange, nullptr);
    ui::setHelp (*page, "Appearance", "The colours of the Studio's tracks. A change shows at once and is kept");

    DialogWindow::LaunchOptions options;
    options.content.setOwned (page.release());
    options.dialogTitle = "Appearance";
    options.dialogBackgroundColour = ui::bg2;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.componentToCentreAround = this;
    appearanceWindow = options.launchAsync();
}

/*  AUDIO SETTINGS (docs/first-run-plan.md E1; Design/11-first-run.md 4.1): the audio interfaces connected to this
    computer as a plain list, one click each (Engine::listedDevices, useDevice), and under More the full panel as it
    was (separate devices for input and output, channels, sample rate, buffer size). The list is read once a second,
    so an interface plugged in while the window is open appears by itself, and a change made in the full panel shows.
    While this window is open, the device picked in it is the band's: the engine stops looking for the old one.
*/
namespace
{
struct AudioSettingsPage final : public Component, private Timer
{
    static String thisComputer()
    {
       #if JUCE_MAC
        return "this Mac";
       #else
        return "this computer";
       #endif
    }

    struct Row final : public Button
    {
        Row (AudioSettingsPage& p, const Engine::ListedDevice& d) : Button (d.name), page (p), device (d)
        {
            setTitle (d.name + (d.inUse ? ", in use" : ! d.ready ? ", only just connected" : ""));
            ui::setHelp (*this, d.name, d.inUse ? "Sound goes through " + d.name + " now."
                                      : ! d.ready ? d.name + " has only just been connected. It can be chosen in a few seconds."
                                                  : "Click: sound goes through " + d.name + ", its inputs and its outputs." + (d.ownSound ? " It works, with more delay." : ""));
            onClick = [this] { page.choose (device); };
        }

        static String note (const Engine::ListedDevice& d)
        {
            if (! d.ready && ! d.inUse)
                return "Only just connected: ready in a few seconds";

            if (d.isInterface)
                return "Audio interface";

            return "T" + thisComputer().substring (1) + "'s own speakers" + (d.inputName.isNotEmpty() ? " and microphone" : "") + ": it works, with more delay";
        }

        void paintButton (Graphics& g, bool over, bool down) override
        {
            const auto area = getLocalBounds().reduced (0, 2).toFloat();
            const auto waiting = ! device.ready && ! device.inUse;   // (not ready: drawn dim, and a click only says why)
            g.setColour (device.inUse ? ui::selRow : waiting ? ui::bg3 : down || over ? ui::bg5 : ui::bg4);
            g.fillRoundedRectangle (area, 4.0f);
            g.setColour (device.inUse ? ui::sel : ui::lineCtl);
            g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);

            auto text = getLocalBounds().reduced (14, 6);
            auto right = text.removeFromRight (device.inUse ? 70 : 0);

            if (device.inUse)
            {
                g.setColour (ui::ok);
                g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) right.getX() + 6.0f, (float) right.getCentreY() }));
                g.setColour (ui::text1);
                g.setFont (ui::font (11.0f, ui::Weight::bold));
                g.drawText ("IN USE", right.withTrimmedLeft (16), Justification::centredLeft);
            }

            g.setColour (waiting ? ui::textOff : ui::text1);
            g.setFont (ui::font (14.0f, ui::Weight::medium));
            g.drawText (device.name, text.removeFromTop (text.getHeight() / 2 + 1), Justification::bottomLeft, true);
            g.setColour (ui::text3);
            g.setFont (ui::font (11.0f));
            g.drawText (note (device), text, Justification::topLeft, true);
        }

        AudioSettingsPage& page;
        const Engine::ListedDevice device;
    };

    AudioSettingsPage (Engine& e, bool withMore) : engine (e)
    {
       #if JUCE_WINDOWS
        withMore = true;   // (the plain list is not designed for Windows yet, step W7: under Windows Audio it is empty with an interface connected)
       #endif
        engine.choosingDevice = true;
        more.setButtonText ("More");
        more.setClickingTogglesState (true);
        more.setToggleState (withMore, dontSendNotification);
        ui::setHelp (more, "More", "Every setting of the audio device: other devices for input and for output, which channels are on, the sample rate and the buffer size.");
        more.onClick = [this] { showMore (more.getToggleState()); };
        addAndMakeVisible (more);
        addChildComponent (cap);
        cap.onPress = [this] (firstrun::Action a, int cause) { if (onGuidePress != nullptr) onGuidePress (a, cause); place(); };
        read();
        showMore (withMore);
        startTimer (1000);
    }

    /*  THE SETUP GUIDE (Design/11-first-run.md B7): this is a modal window of Live Room's own drawing, so it carries the
        ring and the caption itself, on its plain list: the interface's row if it is listed, else the list. The caption is
        below the list, arrow up; the page grows to hold it while the guide wants it. */
    std::function<GuideCaption::Content()> guideWords;
    std::function<void (firstrun::Action, int)> onGuidePress;
    GuideCaption cap;
    Rectangle<int> ringBox;
    String capKey;

    Rectangle<int> guideTarget() const
    {
        if (rows.isEmpty())
            return saysNoInterface() ? Rectangle<int> (edge, edge + 22, width - 2 * edge, 36) : Rectangle<int>();

        for (auto* row : rows)
            if (row->device.isInterface)
                return row->getBounds();

        return rows.getFirst()->getBounds().getUnion (rows.getLast()->getBounds());
    }

    void paintOverChildren (Graphics& g) override
    {
        if (ringBox.isEmpty())
            return;

        g.setColour (Colours::white);
        g.drawRoundedRectangle (ringBox.toFloat().expanded (4.0f), 10.0f, 2.0f);
    }

    ~AudioSettingsPage() override   { engine.doneChoosingDevice(); }

    static bool same (const Array<Engine::ListedDevice>& a, const Array<Engine::ListedDevice>& b)
    {
        if (a.size() != b.size())
            return false;

        for (int i = 0; i < a.size(); ++i)
            if (a.getReference (i).name != b.getReference (i).name || a.getReference (i).inUse != b.getReference (i).inUse || a.getReference (i).ready != b.getReference (i).ready
                 || a.getReference (i).inputName != b.getReference (i).inputName || a.getReference (i).isInterface != b.getReference (i).isInterface)
                return false;

        return true;
    }

    void timerCallback() override
    {
        startTimer (guideWords != nullptr ? 250 : 1000);   // (the guide's words are read four times a second, as the rail's)
        read();
        place();
    }

    void read()
    {
        auto now = engine.listedDevices();
        auto* device = engine.deviceManager.getCurrentAudioDevice();
        const auto name = device != nullptr ? device->getName() : String();

        if (! rows.isEmpty() && same (now, listed) && name == playing)
            return;

        listed = std::move (now);
        playing = name;
        rows.clear();

        for (auto& d : listed)
            addAndMakeVisible (rows.add (new Row (*this, d)));

        place();
    }

    bool anyInterface() const
    {
        for (auto& d : listed)
            if (d.isInterface)
                return true;

        return false;
    }

    bool anyInUse() const
    {
        for (auto& d : listed)
            if (d.inUse)
                return true;

        return false;
    }

    /** Under the list: what is wrong with the last choice, or what plays now when no row says so. */
    String footLine() const
    {
        if (problem.isNotEmpty())                   return problem;
        if (playing.isNotEmpty() && ! anyInUse())   return "Sound is going through " + playing + " (see More).";
        return {};
    }

    /** The computer's own speakers with its microphone, clicked while an interface plays: asked first. With players
        on the interface's first input, that is the computer's microphone through their amps into its own speakers,
        which howls (what Engine::refuseStandIn is there to prevent; docs/realtime-rules.md 3.16). */
    void choose (const Engine::ListedDevice& device)
    {
        if (device.ownSound && device.inputName.isNotEmpty() && ! device.inUse && engine.currentDeviceIsInterface())
        {
            AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                                       .withTitle ("Leave the audio interface?")
                                                       .withMessage ("Everyone's headphones will go quiet: only " + thisComputer() + "'s speakers will play. A microphone that hears the speakers howls: turn the volume down first, or plug headphones into " + thisComputer() + ".")
                                                       .withButton ("Switch to the speakers", 1).withButton ("Cancel", 0).withAssociatedComponent (this),
                                    [safe = SafePointer<AudioSettingsPage> (this), name = device.name] (int result)
                                    {
                                        if (result == 1 && safe != nullptr)
                                            safe->use (name);
                                    });
            return;
        }

        use (device.name);
    }

    void use (const String& name)
    {
        problem = engine.useDevice (name);   // (the window stands still while the device opens, as it does for the full panel)
        startTimer (20);                     // (the rows are built again from the timer, not from inside a row's own click)
    }

    /** Whether to say "No audio interface found" and how to plug one in. Not on Windows yet: under Windows Audio no
        interface is ever in this list, so the words would be untrue with one connected (step W7 designs it). */
    bool saysNoInterface() const
    {
       #if JUCE_WINDOWS
        return false;
       #else
        return ! anyInterface();
       #endif
    }

    void showMore (bool shown)
    {
        if (shown && full == nullptr)
        {
            full = std::make_unique<AudioDeviceSelectorComponent> (engine.deviceManager, 0, 256, 0, 256, true, false, false, false);
            addAndMakeVisible (*full);
        }
        else if (! shown)
        {
            full.reset();
        }

        place();
    }

    static constexpr int width = 520, edge = 16, rowHeight = 48, fullHeight = 480;

    void place()
    {
        auto y = edge + 22;
        y += saysNoInterface() ? 40 : 0;

        for (auto* row : rows)
        {
            row->setBounds (edge, y, width - 2 * edge, rowHeight);
            y += rowHeight;
        }

        footY = y + 4;
        y += footLine().isNotEmpty() ? 26 : 8;

        // the guide's caption, under the list (and its foot line), arrow up at the interface's row
        const auto words = guideWords != nullptr ? guideWords() : GuideCaption::Content();
        const auto target = guideTarget();
        ringBox = {};

        if (! words.empty() && ! target.isEmpty())
        {
            auto shown = words;
            shown.width = jmin (shown.width, width - 2 * edge);
            const auto none = ! anyInterface();   // (nothing to click yet: no ring, and words for plugging it in)

            if (none)
            {
                shown.title = "Plug in the interface";
                shown.line = "It appears in this list by itself; then click its name. Not listed? Check its USB cable and that it is switched on.";
            }

            cap.setContent (shown);
            const auto size = cap.panelSize();
            const auto listBottom = rows.isEmpty() ? target.getBottom() : rows.getLast()->getBottom();
            const auto aim = target.withBottom (jmax (target.getBottom(), listBottom)).expanded (6);
            auto placed = GuideCaption::place (aim, { "below" }, {}, Rectangle<int> (0, 0, width, 100000), size);
            placed.panel.setY (jmax (placed.panel.getY(), y - 4 + 10));

            if (none)
                placed.side = GuideCaption::Side::none;   // (no arrow: it points at nothing)

            cap.setPlacement (placed);
            ringBox = none ? Rectangle<int>() : target;

            if (! cap.isVisible())
            {
                cap.setVisible (true);
                cap.toFront (false);
            }

            if (const auto key = shown.title + shown.line; key != capKey)
            {
                capKey = key;
                cap.fadeIn();
                AccessibilityHandler::postAnnouncement (shown.title + ". " + shown.line, AccessibilityHandler::AnnouncementPriority::medium);
            }

            y = placed.panel.getBottom() + 10;
        }
        else if (cap.isVisible())
        {
            cap.setVisible (false);
        }

        more.setBounds (edge, y, 84, 26);
        y += 26 + edge;

        if (full != nullptr)
        {
            y += 24;   // (a plain line above JUCE's own panel: most bands never change these)
            full->setBounds (0, y, width, fullHeight);
            y += fullHeight;
        }

        setSize (width, y);   // (the window follows its content)
        repaint();
    }

    void paint (Graphics& g) override
    {
        g.setColour (ui::text2);
        g.setFont (ui::font (11.0f, ui::Weight::bold));
        g.drawText ("AUDIO INTERFACE", edge, edge, width - 2 * edge, 16, Justification::centredLeft);

        if (saysNoInterface())
        {
            g.setColour (ui::warn);
            g.setFont (ui::font (13.0f, ui::Weight::medium));
            g.drawText ("No audio interface found", edge, edge + 22, width - 2 * edge, 18, Justification::centredLeft);
            g.setColour (ui::text2);
            g.setFont (ui::font (12.0f));
            g.drawText ("Plug it into " + thisComputer() + " by USB and switch it on. It appears here by itself.", edge, edge + 40, width - 2 * edge, 16, Justification::centredLeft);
        }

        if (const auto line = footLine(); line.isNotEmpty())
        {
            g.setColour (problem.isNotEmpty() ? ui::warn : ui::text3);
            g.setFont (ui::font (12.0f));
            g.drawText (line, edge, footY, width - 2 * edge, 18, Justification::centredLeft, true);
        }

        if (full != nullptr)
        {
            g.setColour (ui::lineSoft);
            g.fillRect (0, full->getY() - 32, width, 1);
            g.setColour (ui::text2);
            g.setFont (ui::font (12.0f));
            g.drawText ("Leave these as they are unless someone who knows asks you to change them.", edge, full->getY() - 26, width - 2 * edge, 18, Justification::centredLeft, true);
        }
    }

    Engine& engine;
    Array<Engine::ListedDevice> listed;
    String playing, problem;
    OwnedArray<Row> rows;
    TextButton more;
    std::unique_ptr<AudioDeviceSelectorComponent> full;
    int footY = 0;
};
}

void MainComponent::showAudioSettings (bool withMore)
{
    DialogWindow::LaunchOptions options;
    auto* page = new AudioSettingsPage (engine, withMore);

    if (guide != nullptr && guide->isOpen())   // (B7: it carries the Interface step's ring and caption itself)
    {
        page->guideWords = [safe = SafePointer<MainComponent> (this)]
        {
            if (safe == nullptr || safe->guide == nullptr || ! safe->guide->isOpen())
                return GuideCaption::Content();

            return safe->guide->windowCaption (firstrun::Ring::audioList);
        };
        page->onGuidePress = [safe = SafePointer<MainComponent> (this)] (firstrun::Action a, int cause) { if (safe != nullptr && safe->guide != nullptr) safe->guide->press (a, cause); };
        page->place();
    }

    options.content.setOwned (page);
    options.dialogTitle = "Audio settings";
    options.dialogBackgroundColour = ui::bg2;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}


String MainComponent::NamedTips::getTipFor (Component& c)
{
    const auto tip = TooltipWindow::getTipFor (c);

    if (auto* b = dynamic_cast<studio::IconButton*> (&c); b != nullptr && b->label.isEmpty() && tip.isNotEmpty() && ! tip.startsWith (b->getName()))
        return b->getName() + ". " + tip;

    return tip;
}

//==============================================================================
// THE SETUP GUIDE (Design/11-first-run.md Revision B; docs/first-run-plan.md): the rail, the caption, Show me and the ring
void MainComponent::openGuide (bool slideIn)
{
    if (studioShown)
        showStage();

    introDone = false;   // (B6: the no-interface caption starts in the middle of the page, once per opening)
    captionShownKey.clear();
    guide->open (slideIn);
    stage->guideShown = true;
    stage->repaint();
    resized();
    updateGuideRing();
}

void MainComponent::setUpTheBand()
{
    // Help > Set up the band... (spec 6): the guide on the Stage whatever the flag says, without the slide-in
    if (engine.studio().isRecording() || engine.studio().isCountingIn())
    {
        stageIdle = "Not while recording: press Stop first.";
        updateHelpLine();
        return;
    }

    openGuide (false);
}

void MainComponent::guideStepShown()
{
    // Revision B (B4, decided): a new step no longer opens its screen by itself. Its caption appears on the first hop
    // from where the person is, so they make the clicks themselves; only Show me does them. In the Studio, a rail entry
    // clicked there puts one caption on the Stage pill.
    if (studioShown)
        studioPill = 2;

    updateGuideRing();
}

void MainComponent::guideAction (int actionNumber, int cause)
{
    using firstrun::Action;
    using firstrun::Ring;
    const auto action = (Action) actionNumber;
    auto& tabs = static_cast<StageTabs&> (*stage);
    auto* s = guide->shown();

    switch (action)
    {
        case Action::addPlayer:          showStage(); stage->showAddSheet(); return;
        case Action::giveName:           if (s != nullptr && s->playerId != 0) { showStage(); stage->renamePlayerNow (s->playerId); } return;
        case Action::chooseInterface:    showAudioSettings (false); return;
        case Action::audioSettingsMore:  showAudioSettings (true); return;
        case Action::microphoneSettings: platform::openMicrophoneSettings(); return;
        case Action::openStudio:         showStudio(); return;
        case Action::showCode:           showPhones(); return;
        case Action::fix:
        {
            // the first thing to fix, as the help line's link mends it (goToFix); for an instrument, its own
            const auto list = needs::all (engine, stage->openPlayer(), stage->playersInOrder(), stage->take());

            for (auto& n : list)
                if (s == nullptr || s->memberId == 0 || n.memberId == s->memberId)
                {
                    showStage();
                    mend (n);
                    return;
                }

            if (! list.isEmpty())
                mend (list.getFirst());

            return;
        }
        case Action::showMe:   break;
        default:               return;
    }

    if (s == nullptr)
        return;

    // Show me: the remaining clicks at once, as a person following the trail would make them (B4)
    showStage();

    if (cause >= 0 && cause < (int) s->causes.size())   // "Not yet": that cause's home
    {
        const auto& c = s->causes[(size_t) cause];

        if (stage->openPlayer() != s->playerId)
            tabs.showTab (s->playerId);

        if (c.ring == Ring::soundBlock)       { tabs.chooseInstrument (c.memberId); tabs.showPage (StageTabs::Page::plugins); }
        else if (c.ring == Ring::muteNode)    { tabs.chooseInstrument (c.memberId); }
        else                                  stage->showMix (s->playerId, true);

        updateGuideRing();
        return;
    }

    switch (s->kind)
    {
        case firstrun::Kind::player:
        {
            if (s->playerId == 0)
                break;

            if (stage->openPlayer() != s->playerId)
                tabs.showTab (s->playerId);

            if (s->ring == Ring::advanced || s->ring == Ring::playerTab)
                break;

            if (s->part == firstrun::Part::plugIn || s->tooLoud)   // (Hear yourself while too loud: the INPUT window)
            {
                tabs.chooseInstrument (s->memberId);
                tabs.showPage (s->ring == Ring::soundBlock || s->ring == Ring::pluginList ? StageTabs::Page::plugins : StageTabs::Page::input);
            }
            else
            {
                stage->showMix (s->playerId, true);
            }
            break;
        }
        case firstrun::Kind::interface:
        case firstrun::Kind::band:
        case firstrun::Kind::record:
        case firstrun::Kind::playBack:
        case firstrun::Kind::phones:      break;   // (their controls are on every screen of the Stage: nothing to click on the way)
    }

    updateGuideRing();
}

Rectangle<int> MainComponent::guideAreaOf (int ringNumber, int member, int input) const
{
    using firstrun::Ring;
    const auto ring = (Ring) ringNumber;
    const auto shown = [] (const Component& c) { return c.isVisible() ? c.getBounds() : Rectangle<int>(); };

    switch (ring)
    {
        case Ring::none:          return {};
        case Ring::audioReadout:  return studioShown ? Rectangle<int>() : shown (engineStatus);
        case Ring::recordTake:
            if (auto* rb = dynamic_cast<RecordBandControl*> (recordBand.get()); rb != nullptr && rb->isVisible() && ! studioShown)
                return rb->pressArea() + rb->getPosition();
            return {};
        case Ring::play:          return playButton != nullptr && ! studioShown ? shown (*playButton) : Rectangle<int>();
        case Ring::fixSign:       return needsSign != nullptr && ! studioShown ? shown (*needsSign) : Rectangle<int>();
        case Ring::studioTab:     return studioShown ? Rectangle<int>() : shown (studioTab);
        case Ring::stageTab:      return studioShown ? shown (stageTab) : Rectangle<int>();
        case Ring::railEntry:     return guide != nullptr && guide->isVisible() ? guide->railEntryArea() + guide->getPosition() : Rectangle<int>();
        case Ring::phonesCode:
        case Ring::audioList:     return {};   // (inside windows of their own: they draw their own ring, B7)
        default:
            break;
    }

    if (studioShown)
        return {};

    const auto area = stage->ringArea (ring, member, input);
    return area.isEmpty() ? area : area + stage->getPosition();
}

void MainComponent::placeCaption (bool fade)
{
    using firstrun::Ring;

    if (guide == nullptr || caption == nullptr)
        return;

    const auto t = Time::getMillisecondCounterHiRes();
    GuideCaption::Content words;
    Rectangle<int> target, ringNow;
    String sides = "below,above,right,left";
    Array<Rectangle<int>> keep;
    auto onRail = false;
    auto aimed = Ring::none;
    String key;
    auto intro = false;

    // the Interface step blocked: the empty Band page's ADD PLAYER drawn outlined, so the caption is the brightest thing (B6)
    const auto quiet = guide->isOpen() && ! guide->steps().empty() && guide->steps().front().state == firstrun::State::blocked;

    if (stage->guideQuietAdd != quiet)
    {
        stage->guideQuietAdd = quiet;
        stage->repaint();
    }

    // hidden while the guide is closed, × was pressed, the Skip question is asked, or a modal window (Audio settings,
    // Room and phones, a menu) is open: those draw their own (B7)
    const auto modal = Component::getCurrentlyModalComponent() != nullptr;

    if (guide->isOpen() && guide->captionWanted() && ! modal && isShowing())
    {
        if (studioShown)   // no step caption in the Studio, but the one on the Stage pill (B4)
        {
            if (studioPill != 0)
            {
                words = guide->studioCaption (studioPill == 1);
                target = ringNow = guideAreaOf ((int) Ring::stageTab, 0, -1);
                sides = "below,right";
                key = "studio:" + String (studioPill);
            }
        }
        else
        {
            const auto list = guide->targets();
            auto hop = -1;

            // the caption sits on the first hop not yet reached from where the person is: the furthest one on screen
            for (int i = (int) list.size() - 1; i >= 0; --i)
            {
                const auto a = guideAreaOf ((int) list[(size_t) i].ring, list[(size_t) i].memberId, list[(size_t) i].input);

                if (! a.isEmpty())
                {
                    hop = i;
                    target = a;
                    sides = list[(size_t) i].sides;
                    aimed = list[(size_t) i].ring;
                    onRail = aimed == Ring::railEntry;
                    break;
                }
            }

            if (hop < 0 && ! list.empty())   // (nothing of the trail on screen: the step's own rail entry, arrow down)
            {
                target = guideAreaOf ((int) Ring::railEntry, 0, -1);
                sides = "above";
                onRail = true;
                hop = (int) list.size() - 1;
            }

            guide->setHop (hop);
            words = guide->caption();

            if (! onRail && hop >= 0)
            {
                ringNow = target;
                const auto& x = list[(size_t) hop];

                for (auto r : stage->keepClear (x.ring, x.memberId))
                    keep.add (r + stage->getPosition());
            }

            key = String (guide->shownIndex()) + ":" + String (hop) + ":" + words.title + ":" + String ((int) guide->notYetShown()) + String (guide->causeShown());

            if (auto* s = guide->shown(); s != nullptr && s->intro && ! introDone)
                intro = true;
        }
    }

    if (words.empty() || target.isEmpty())
    {
        if (caption->isVisible())
            caption->setVisible (false);

        captionHome = "none";
        captionRect = {};
        ringShown.isEmpty() ? void() : repaint (ringShown.expanded (16));
        ringShown = {};
        return;
    }

    // its home: in the window; or, while a plugin is live in the Stage, a desktop window of its own over it (Mac only:
    // Windows embeds no plugin)
    const auto plugin = studioShown ? Rectangle<int>() : stage->livePluginArea().translated (stage->getX(), stage->getY());
    auto desktop = false;

   #if JUCE_MAC
    desktop = ! plugin.isEmpty() && ! captionInWindowOnly && getPeer() != nullptr;
   #endif

    auto shownWords = words;
    caption->setContent (shownWords);
    auto size = caption->panelSize();
    auto ringBox = onRail ? target : target.expanded (6);
    keep.add (ringBox);
    auto room = getLocalBounds();   // (where it may stand: never over the rail or the footer, but on the rail's own entry)

    // the rail is never covered: a target under it (the footer's read-out, its phones) is reached from above the rail,
    // the arrow ending at the rail's top edge over the ringed control
    if (guide->isVisible() && ! onRail)
    {
        const auto rail = guide->getBounds();

        if (ringBox.getY() >= rail.getY())
            ringBox = ringBox.withTop (rail.getY() - 2);
        else
            keep.add (rail);

        room.setBottom (rail.getY());
    }

    // the footer's read-out: the arrow points at the middle of the device's name, not of the whole read-out
    if (aimed == Ring::audioReadout && ! studioShown)
        ringBox = ringBox.withX (engineStatus.getX() + engineStatus.nameCentre() - 1).withWidth (2);

    // a plugin live in the Stage (B7): its own sizing hint line above it stays readable, and the chain's blocks under the
    // ringed one may be covered (the caption goes below it, arrow up at it); in the window it never covers the plugin
    if (! plugin.isEmpty() && ! onRail)
    {
        keep.add ({ plugin.getX(), plugin.getY() - 32, plugin.getWidth(), 32 });

        for (int i = keep.size(); --i >= 0;)
        {
            const auto k = keep.getReference (i);

            if (k != ringBox && k.getY() >= ringBox.getBottom() - 6 && k.getRight() <= plugin.getX() && k.getX() < ringBox.getRight() && k.getRight() > ringBox.getX())
                keep.remove (i);
        }

        if (! desktop)
            keep.add (plugin);

        if (! sides.containsIgnoreCase ("below"))
            sides << ",below";
    }

    const auto window = room.withBottom (room.getBottom() + GuideCaption::margin / 3);
    auto placed = GuideCaption::place (ringBox, StringArray::fromTokens (sides, ",", {}), keep, window, size);

    // in the window, left of a live plugin: narrower, to stand beside the plugin under the ringed block. The arrow stays
    // on the ringed control whatever happens (never moved to the rail: review must-fix 1)
    if (! placed.fitted && ! desktop && ! plugin.isEmpty() && ringBox.getRight() <= plugin.getX())
    {
        const auto w = plugin.getX() - window.getX() - 16;

        if (w >= 240 && w < shownWords.width)
        {
            shownWords.width = w;
            caption->setContent (shownWords);
            size = caption->panelSize();
            placed = GuideCaption::place (ringBox, StringArray::fromTokens (sides, ",", {}), keep, window, size);
        }
    }

    // B6: with no interface, first in the middle of the empty page for 0.6 s, then a 300 ms move onto the read-out
    if (intro)
    {
        if (introStart <= 0.0)
            introStart = t;

        const auto age = t - introStart;
        const auto middle = Rectangle<int> (size.x, size.y).withCentre (getLocalBounds().getCentre());
        auto band = guideAreaOf ((int) Ring::addPlayerBand, 0, -1);
        const auto start = band.isEmpty() ? middle : middle.withY (band.getBottom() + 28);

        if (age < 600.0 && ! systemReducesMotion())
        {
            placed.panel = start;
            placed.side = GuideCaption::Side::none;
            ringNow = {};
        }
        else if (age < 900.0 && ! systemReducesMotion())
        {
            const auto k = (float) ((age - 600.0) / 300.0);
            const auto eased = k * k * (3.0f - 2.0f * k);
            placed.panel.setPosition (start.getPosition() + (placed.panel.getPosition() - start.getPosition()).toFloat().operator* (eased).roundToInt());
            placed.side = GuideCaption::Side::none;
            ringNow = {};
        }
        else
        {
            introDone = true;
            introStart = 0.0;
        }
    }

    // the home, then the place
   #if JUCE_MAC
    if (desktop != captionOnDesktop)
    {
        caption->setVisible (false);

        if (desktop)   // a child window associated with the main one: never focusable, ignores key presses, no window shadow
            caption->addToDesktop (DesktopWindowOptions().withStyleFlags (ComponentPeer::windowIsTemporary | ComponentPeer::windowIgnoresKeyPresses)
                                                         .withAssociatedComponent (this));
        else
            addChildComponent (*caption);

        captionOnDesktop = desktop;
        captionShownKey.clear();
    }
   #endif

    caption->setPlacement (placed, captionOnDesktop ? localPointToGlobal (Point<int>()) : Point<int>());
    captionRect = placed.panel;
    captionHome = captionOnDesktop ? "desktop" : onRail && ! plugin.isEmpty() ? "rail" : "window";

    if (! caption->isVisible())
        caption->setVisible (true);

    // in the window: above everything of the window's own (the rail and the footer included)
    if (! captionOnDesktop && getIndexOfChildComponent (caption.get()) != getNumChildComponents() - 1)
        caption->toFront (false);

    ignoreUnused (fade);

    // it fades in when it appears or moves on (B2); a screen reader is told the step (B10)
    if (key != captionShownKey)
    {
        captionShownKey = key;
        caption->fadeIn();
        AccessibilityHandler::postAnnouncement (words.label.replace (String::fromUTF8 (" \xc2\xb7 "), ", ") + ". " + words.title + ". " + words.line,
                                                AccessibilityHandler::AnnouncementPriority::medium);
    }

    // the ring: on the target, with the caption (one ring, always together: B3)
    if (ringNow != ringShown)
    {
        if (! ringShown.isEmpty())   repaint (ringShown.expanded (16));
        if (ringShown.isEmpty() || ! ringNow.expanded (40).intersects (ringShown))   ringStart = t;
        ringShown = ringNow;
    }
}

void MainComponent::updateGuideRing()
{
    if (guide == nullptr)
        return;

    placeCaption (false);

    if (guide->shownSince() > ringStart && ! ringShown.isEmpty())
        ringStart = guide->shownSince();

    if (! ringShown.isEmpty() && Time::getMillisecondCounterHiRes() - ringStart < 1700.0)
        repaint (ringShown.expanded (16));

    // recording stopped: "Not while recording: press Stop first." is over (as the Studio's status line, StudioView)
    const auto recordingNow = engine.studio().isRecording() || engine.studio().isCountingIn();

    if (recordingNow != recordingSeen)
    {
        recordingSeen = recordingNow;

        if (! recordingNow && stageIdle.startsWith ("Not while recording"))
        {
            stageIdle.clear();
            updateHelpLine();
        }
    }

    // the help line while a caption shows: the same in one short sentence, or nothing (B3); hidden: where it went
    const auto line = guide->isOpen() ? guide->helpLine() : String();
    const auto owns = guide->isOpen() && caption != nullptr && caption->isVisible() && ! studioShown;

    if (owns != guideOwnsHelp)
    {
        guideOwnsHelp = owns;
        updateHelpLine();
    }

    if (line != guideHelpShown)
    {
        if (line.isNotEmpty() || stageIdle == guideHelpShown)
        {
            stageIdle = line;
            updateHelpLine();
        }

        guideHelpShown = line;
    }
}


String MainComponent::testGuide (const StringArray& w)
{
    // developer aid (Studio/StudioTest.cpp: do guide ...): the setup guide as its buttons and the launch rule drive it
    const auto verb = w[0];

    if (verb == "open")         openGuide (false);
    else if (verb == "launch")  { const auto never = ui::hints::get (engine.dataFolder(), "firstRun").isEmpty();
                                  if (ui::hints::guideAtLaunch (engine.dataFolder(), engine.members.isEmpty(), engine.sessionWasUnreadable())) openGuide (never); }
    else if (verb == "close")   guide->close();
    else if (verb == "next")    guide->next();
    else if (verb == "back")    guide->back();
    else if (verb == "skip")    guide->press (firstrun::Action::skip);
    else if (verb == "confirm") guide->press (firstrun::Action::confirmSkip);
    else if (verb == "keep")    guide->press (firstrun::Action::keepGoing);
    else if (verb == "done")    { guide->showStep ((int) guide->steps().size()); guide->press (firstrun::Action::done); }
    else if (verb == "show")    guide->showStep (w[1].getIntValue());
    else if (verb == "press")   // press <action word> [cause]: as a click on that button
    {
        for (int a = 0; a <= (int) firstrun::Action::backToList; ++a)
            if (firstrun::actionWord ((firstrun::Action) a) == w[1])
            {
                guide->press ((firstrun::Action) a, w[2].isNotEmpty() ? w[2].getIntValue() : -1);
                return {};
            }

        return "no such guide button: " + w[1] + "\n";
    }
    else if (verb == "heard")   { guide->memory().heard.insert (w[1].getIntValue()); guide->refreshNow(); }
    else if (verb == "sound")   { guide->memory().soundSeen.insert (w[1].getIntValue()); guide->refreshNow(); }   // sound <member>: as if its sound had come in once
    else if (verb == "home")    { captionInWindowOnly = w[1] == "window"; }   // home window|any: the caption's in-window home and its fallback only (B7)
    else if (verb == "return")  { guide->keyPressed (KeyPress (KeyPress::returnKey)); }   // Return on the rail: the caption's main button (B5)
    else if (verb == "focusrail") { guide->grabKeyboardFocus(); }
    else if (verb == "dump")
    {
        updateGuideRing();
        auto d = guide->describe();

        if (auto* o = d.getDynamicObject())
        {
            o->setProperty ("ringArea", ringShown.toString());
            o->setProperty ("helpLine", stageIdle);
            o->setProperty ("quietAddPlayer", stage->guideQuietAdd);
            o->setProperty ("studioPill", studioPill);

            // the caption: its home, rectangle (window coordinates), side, words and route (B7: do guide dump)
            auto c = caption != nullptr && caption->isVisible() ? caption->describe() : var (new DynamicObject());

            if (auto* co = c.getDynamicObject())
            {
                co->setProperty ("shown", caption != nullptr && caption->isVisible());
                co->setProperty ("home", captionHome);
                co->setProperty ("rect", captionRect.toString());
                co->setProperty ("onDesktop", caption != nullptr && caption->isOnDesktop());
                co->setProperty ("screenRect", caption != nullptr && caption->isOnDesktop() ? caption->getScreenBounds().toString() : String());
                co->setProperty ("hasFocus", caption != nullptr && caption->hasKeyboardFocus (true));
                co->setProperty ("plugin", stage->livePluginArea().translated (stage->getX(), stage->getY()).toString());
            }

            o->setProperty ("caption", c);
            o->setProperty ("railHasFocus", guide->hasKeyboardFocus (true));
        }

        File (w.joinIntoString (" ", 1)).replaceWithText (JSON::toString (d));
    }
    else
        return "unknown guide words: " + w.joinIntoString (" ") + "\n";

    return {};
}
