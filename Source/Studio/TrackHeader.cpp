#include "TrackHeader.h"
#include "TrackInput.h"
#include "Lanes.h"
#include "StudioSheets.h"

namespace studio
{
namespace
{
const char* const colourNames[] = { "Blue", "Orange", "Green", "Rose", "Violet", "Yellow", "Teal", "Pink" };
const char* const colourValues[] = { "ff4f9df7", "fff7a64f", "ff5fd38d", "ffe5647a", "ffb58cf2", "ffe8d24a", "ff4fd3d9", "fff28cc8" };
}

/** How far up a meter a level reaches: nothing at -54 dB, full at 0 dB (the same scale as the mixer's meters). */
float meterPosition (float gain)
{
    return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (gain, -60.0f) + 54.0f) / 54.0f);
}

//==============================================================================
MiniSlider::MiniSlider (double minimum, double maximum, double restingValue, bool fromCentre)
    : value (restingValue), low (minimum), high (maximum), resting (restingValue), centred (fromCentre)
{
    setWantsKeyboardFocus (false);
}

double MiniSlider::proportion() const
{
    return std::pow (jlimit (0.0, 1.0, (value - low) / (high - low)), skew);
}

void MiniSlider::setValue (double v)
{
    v = jlimit (low, high, v);

    if (! dragging && ! approximatelyEqual (v, value))
    {
        value = v;
        repaint();
    }
}

void MiniSlider::paint (Graphics& g)
{
    // (the one drawing, shared with the Mixes tab's pan bar)
    look::drawMiniSlider (g, getLocalBounds().toFloat(), proportion(), centred, isMouseOverOrDragging(), automated);
}

void MiniSlider::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;

    dragging = true;
    valueAtDown = proportion();

    if (onDragStart != nullptr)
        onDragStart();
}

void MiniSlider::mouseDrag (const MouseEvent& e)
{
    if (! dragging)
        return;

    // shift makes it finer
    const auto moved = (double) e.getDistanceFromDragStartX() / jmax (1.0, (double) getWidth() - 6.0) * (e.mods.isShiftDown() ? 0.25 : 1.0);
    const auto p = jlimit (0.0, 1.0, valueAtDown + moved);
    auto v = low + (high - low) * std::pow (p, 1.0 / skew);

    if (centred && std::abs (v - resting) < (high - low) * 0.03)
        v = resting;   // the middle is easy to find

    v = std::round (v * 100.0) / 100.0;

    if (! approximatelyEqual (v, value))
    {
        value = v;
        repaint();

        if (onDrag != nullptr)
            onDrag();
    }
}

void MiniSlider::mouseUp (const MouseEvent&)
{
    if (std::exchange (dragging, false) && onDragEnd != nullptr)
        onDragEnd();
}

void MiniSlider::mouseDoubleClick (const MouseEvent&)
{
    if (onDragStart != nullptr)
        onDragStart();

    value = resting;
    repaint();

    if (onDrag != nullptr)
        onDrag();

    if (onDragEnd != nullptr)
        onDragEnd();
}

//==============================================================================
namespace
{
const String dotWords = String::fromUTF8 (" \xc2\xb7 ");
constexpr int letterWidth = 22, letterHeight = 19, letterGap = 3, meterColumn = 14, rowOne = 22;

/** The header's small chain (Revision S1, Design/05-studio.md): the source word, a line, the effects' icons in one block
    (a dashed + when there are none; an orange dashed ? for a MIDI track with no plugin), a ring when it sends, an arrow
    on to where it goes (words only on the Song master: ALL -> MAIN MIX). Returns the part drawn, to be clicked. */
Rectangle<int> drawMiniChain (Graphics& g, Rectangle<int> area, const String& source, int effects, int effectsOn, bool sends,
                              const String& output, bool missing, bool dim)
{
    const auto y = (float) area.getCentreY();
    const auto words = pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.10f);
    const auto colour = dim ? pt::textOff : pt::text3;
    auto x = area.getX();
    const auto start = x;
    const auto wire = [&] (int length, bool head)
    {
        g.setColour (pt::tick);
        g.fillRect ((float) x, y - 0.5f, (float) length - (head ? 3.0f : 0.0f), 1.0f);

        if (head)
        {
            Path p;
            p.addTriangle ((float) (x + length) - 4.0f, y - 3.0f, (float) (x + length) - 4.0f, y + 3.0f, (float) (x + length), y);
            g.fillPath (p);
        }

        x += length;
    };

    pt::drawLabel (g, source, { x, area.getY(), pt::width (words, source.toUpperCase()) + 1, area.getHeight() }, colour, Justification::centredLeft, words);
    x += pt::width (words, source.toUpperCase()) + 3;

    if (output.isNotEmpty() && effects == 0 && ! missing)   // (the Song master: everything, on to the Main mix)
    {
        wire (50, true);
        x += 4;
        pt::drawLabel (g, output, { x, area.getY(), pt::width (words, output.toUpperCase()) + 1, area.getHeight() }, colour, Justification::centredLeft, words);
        return { start, area.getY(), x + pt::width (words, output.toUpperCase()) - start, area.getHeight() };
    }

    wire (8, false);
    const auto shown = jmin (effects, 4);
    const auto block = Rectangle<int> (x, area.getCentreY() - 7, shown > 0 ? 6 + shown * 13 : 16, 14);
    const auto box = block.toFloat().reduced (0.5f);

    if (shown > 0)
    {
        g.setColour (pt::bg4);
        g.fillRoundedRectangle (box, 3.0f);

        for (int i = 0; i < shown; ++i)
            pt::drawIcon (g, pt::Icon::effect, Rectangle<float> ((float) block.getX() + 3.5f + (float) i * 13.0f, (float) block.getY() + 1.5f, 11.0f, 11.0f),
                          i < effectsOn ? pt::text2 : pt::textOff, 1.6f);
    }
    else
    {
        Path outline;
        outline.addRoundedRectangle (box, 3.0f);
        const float dashes[] { 2.0f, 2.0f };
        PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
        g.setColour (missing ? pt::warn : pt::tick);
        g.fillPath (outline);
        g.setColour (missing ? pt::warn : pt::text3);
        g.setFont (pt::font (10.0f, ui::Weight::bold));
        g.drawText (missing ? "?" : "+", block, Justification::centred, false);
    }

    x = block.getRight();
    wire (6, false);

    if (sends)
    {
        g.setColour (pt::text2);
        g.drawEllipse (Rectangle<float> (8.0f, 8.0f).withCentre ({ (float) x + 4.0f, y }), 1.3f);
        x += 8;
        wire (6, false);
    }

    wire (10, true);
    return { start, area.getY(), x - start, area.getHeight() };
}
}

/** R, M or S: unlit, lit in its colour, or dim when the state comes from elsewhere (muted by another's solo, a folder
    with a track inside muted). The letters sit in the same columns on every header. */
class TrackHeader::Letter final : public Button
{
public:
    Letter (const String& letter, Colour litColour, Colour dimColour)  : Button (letter), lit (litColour), dim (dimColour)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    Colour lit, dim;
    bool implied = false;
    int hear = 0;                        // Hear it: 0 not heard, 1 heard now, 2 never
    std::function<void (const ModifierKeys&)> onPress;

    void clicked (const ModifierKeys& mods) override
    {
        if (onPress != nullptr)
            onPress (mods);
    }

    void paintButton (Graphics& g, bool over, bool) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto on = getToggleState();
        const auto enabled = isEnabled();
        g.setColour (on ? (over && enabled ? lit.brighter (0.12f) : lit) : implied ? dim : ! enabled ? pt::bg3 : over ? pt::bg5 : pt::bg4);
        g.fillRoundedRectangle (area, 4.0f);
        g.setColour (on ? lit : pt::line2);
        g.drawRoundedRectangle (area, 4.0f, 1.0f);
        const auto ink = on ? (lit.getPerceivedBrightness() > 0.62f ? pt::bg0 : Colours::white)
                            : implied ? lit.brighter (0.7f) : ! enabled ? pt::textOff : over ? pt::text1 : pt::text2;

        // (Revision S1: arm a round light, grey until armed; mute the speaker, as the Stage's mute; solo its letter)
        if (getName() == "H")   // Hear it: headphones, green while heard; crossed on a darker outlined button when Never
        {
            if (hear == 2)
            {
                g.setColour (pt::bg1);
                g.fillRoundedRectangle (area, 4.0f);
                g.setColour (over && enabled ? pt::text2 : pt::text3);
                g.drawRoundedRectangle (area, 4.0f, 1.0f);
            }

            pt::drawIcon (g, hear == 2 ? pt::Icon::headphonesOff : pt::Icon::headphones, area.withSizeKeepingCentre (14.0f, 14.0f),
                          hear == 1 ? pt::bg0 : hear == 2 ? pt::text2 : ! enabled ? pt::textOff : over ? pt::text1 : pt::text2, 1.6f);
        }
        else if (getName() == "R")
        {
            g.setColour (on ? Colours::white : ! enabled ? pt::textOff : over ? pt::text2 : pt::text3);
            g.fillEllipse (area.withSizeKeepingCentre (9.0f, 9.0f));
        }
        else if (getName() == "M")
        {
            pt::drawIcon (g, on ? pt::Icon::speakerMuted : pt::Icon::speakerOn, area.withSizeKeepingCentre (14.0f, 14.0f), ink, 1.6f);
        }
        else
        {
            g.setColour (ink);
            g.setFont (ui::font (11.0f, ui::Weight::bold));
            g.drawText (getName(), getLocalBounds(), Justification::centred, false);
        }
    }
};

//==============================================================================
TrackHeader::TrackHeader (Arrange& arrange, HeaderList& owner, const ValueTree& t)  : track (t), a (arrange), list (owner)
{
    armButton = std::make_unique<Letter> ("R", pt::rec, ui::recDim);
    muteButton = std::make_unique<Letter> ("M", pt::mute, ui::muteDim);
    soloButton = std::make_unique<Letter> ("S", ui::solo, ui::soloDim);
    hearButton = std::make_unique<Letter> ("H", pt::ok, ui::monDim);

    for (auto* b : { armButton.get(), muteButton.get(), soloButton.get() })
        addAndMakeVisible (b);

    addChildComponent (*hearButton);
    hearButton->setTitle ("Hear it");
    hearButton->onPress = [this] (const ModifierKeys&) { trackinput::hearItClicked (a, id()); };

    ui::setHelp (*armButton, "Record this track", "Lit red: this track is recorded when Record take is pressed");
    ui::setHelp (*muteButton, "Mute", "M · Opt-click all");
    ui::setHelp (*soloButton, "Solo", "Hear only soloed tracks. S · Cmd-click only this · Opt-click clear all");

    armButton->onPress = [this] (const ModifierKeys&)
    {
        if (a.locked())
            return;

        if (auto* m = member())
            a.daw.armMember (m->id, ! flagIn (track, ids::armed),   // a player's tracks are recorded together
                             a.project.folderOf (track).isValid() && a.project.folderOf (track) == a.daw.bandFolder (false));
        else if (isAudioTrack())   // an audio track of no one: by itself, when its input can be recorded (Studio::canRecord)
        {
            const auto on = ! flagIn (track, ids::armed);

            if (a.daw.armTrack (id(), on))
            {
                if (on)
                    trackinput::sayArmed (a, id());
                else
                    trackinput::sayDisarmed (a, id());
            }
            else
            {
                a.say (a.daw.trackInputProblem (id()).isNotEmpty() ? textIn (track, ids::name) + " cannot record: " + a.daw.trackInputProblem (id()).substring (0, 1).toLowerCase() + a.daw.trackInputProblem (id()).substring (1)
                                                                       + ". Choose an input in its chain (D)."
                                                                   : String ("Not while recording."));
            }
        }
        else
            a.say ("This track's player is not in the band: add them on the Stage to record them");
    };

    muteButton->onPress = [this] (const ModifierKeys& mods)
    {
        const auto on = ! flagIn (track, ids::mute);

        if (mods.isAltDown())   toggleForAll (ids::mute, on, false);
        else                    setMix (ids::mute, on);
    };

    soloButton->onPress = [this] (const ModifierKeys& mods)
    {
        const auto on = ! flagIn (track, ids::solo);

        if (mods.isAltDown())          toggleForAll (ids::solo, false, false);   // clears every solo
        else if (mods.isCommandDown()) toggleForAll (ids::solo, true, true);     // only this one
        else                           setMix (ids::solo, on);
    };

    for (auto* b : { &openButton, &previousTake, &nextTake, &takeChooser, &takesButton, &copyButton, &autoButton })
    {
        addChildComponent (b);
        b->iconSize = 11.0f;
    }

    takeChooser.outlined = true;
    takeChooser.chevron = true;
    copyButton.outlined = true;
    takesButton.outlined = true;
    autoButton.outlined = true;
    openButton.onClick = [this] { a.setFolderOpen (id(), ! flagIn (track, ids::open)); };
    previousTake.onClick = [this] { a.chooseBandTake (jmax (0, (a.chosenBandTake() < 0 ? a.bandTakes().size() : a.chosenBandTake()) - 1)); };
    nextTake.onClick = [this] { a.chooseBandTake (jmin (a.bandTakes().size() - 1, a.chosenBandTake() + 1)); };
    takeChooser.onClick = [this] { showBandTakeMenu(); };
    takesButton.onClick = [this] { a.showTakes (id(), a.takesOpen.count (id()) == 0); };
    autoButton.onClick = [this] { showAutomationMenu(); };
    copyButton.onClick = [this]
    {
        if (const auto* r = row(); r != nullptr && r->copyId != 0)
            a.showCopy (id(), ! r->copyShown);
    };

    addChildComponent (fader);
    fader.onGestureStart = [this] { levelGesture = false; };
    fader.onChange = [this] (float db) { setMix (ids::gainDb, (double) db, std::exchange (levelGesture, true)); };
    fader.onMessage = [this] (const String& text) { a.say (text); };
    fader.onTypeWanted = [this] { typeLevel(); };

    refresh();
}

TrackHeader::~TrackHeader() = default;

bool TrackHeader::isBandFolder() const
{
    return isFolder() && a.daw.bandFolder (false) == track;
}

bool TrackHeader::isAudioTrack() const   { return trackinput::isAudioTrack (a, track); }

float TrackHeader::meterGain() const
{
    // (T3: what comes in, before the effects, while armed; the track's playback otherwise)
    return isAudioTrack() && flagIn (track, ids::armed) ? a.daw.trackInputLevel (id()) : a.levelOf (id());
}

bool TrackHeader::hasEffects() const
{
    return textIn (track, ids::kind) == "audio";
}

const TrackRow* TrackHeader::row() const
{
    if (isMaster())
        return a.masterRow();

    for (const auto& r : a.rows())
        if (r.node == track)
            return &r;

    return nullptr;
}

Member* TrackHeader::member() const
{
    const auto uid = textIn (track, ids::member);

    if (uid.isNotEmpty())
        for (auto* m : a.engine.members)
            if (m->uid == uid)
                return m;

    return nullptr;
}

TrackHeader::Size TrackHeader::size() const
{
    return mainHeight >= look::stage4::trackLarge ? Size::large : mainHeight >= look::stage4::trackMedium ? Size::medium : Size::small;
}

void TrackHeader::setMix (const Identifier& property, const var& value, bool sameGesture)
{
    if (! a.setTrackMix (id(), property, value, sameGesture))
        a.say ("That can't be changed on this track");
}

void TrackHeader::toggleForAll (const Identifier& property, bool on, bool onlyThis)
{
    // every track (and folder) at once; during a take through the one door, one step each
    Array<ValueTree> all;

    for (const auto& t : a.project.tree)
        if (t.hasType (ids::TRACK) && (property != ids::solo || ! a.project.isMaster (t)))
            all.add (t);

    const auto valueFor = [&] (const ValueTree& t) { return onlyThis ? t == track : on; };

    if (a.daw.isRecording())
    {
        for (const auto& t : all)
            a.setTrackMix ((int) numberIn (t, ids::id), property, valueFor (t));

        return;
    }

    a.project.beginEdit (property == ids::mute ? (on ? "Mute all" : "Unmute all") : onlyThis ? "Solo only this" : "Clear solos");

    for (const auto& t : all)
        if (flagIn (t, property) != valueFor (t))
            a.project.set (t, property, valueFor (t));
}

String TrackHeader::kindLine() const
{
    if (isMaster())   return "to Main mix";
    if (isBus())      return "bus";

    if (isFolder())
    {
        if (isBandFolder())
            return {};

        const auto inside = a.project.tracksIn (track).size();
        return "folder" + dotWords + String (inside) + (inside == 1 ? " track" : " tracks");
    }

    const auto midi = isMidi();
    const auto dry = ! midi && textIn (track, ids::source) == "dry";
    const auto uid = textIn (track, ids::member);
    const auto* m = member();

    if (midi && uid.isNotEmpty() && m == nullptr)
        return "silent: its player is not in the room";

    String who;

    if (m != nullptr)
    {
        const auto* holder = m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
        who = holder != nullptr ? holder->name : m->name;
    }

    const auto pair = a.project.pluginOutOf (track);
    const auto kind = midi ? String ("MIDI") : dry ? String ("dry") : pair > 0 ? "output " + String (pair * 2 - 1) + "/" + String (pair * 2)
                    : uid.isEmpty() ? String ("audio") : String ("wet");
    auto line = who.isNotEmpty() ? who + dotWords + kind : kind;

    if (const auto* r = row())
    {
        if (r->doubled)
            line << dotWords << "doubled";

        if (r->copyPlaying)
            line << dotWords << "muted, " << (r->copyMidi ? "MIDI" : "dry") << " playing";
    }

    return line;
}

String TrackHeader::reading() const   { return readings()[0]; }

StringArray TrackHeader::readings() const
{
    const auto* m = member();
    const auto sound = m != nullptr && m->plugin.has_value() ? m->plugin->name : String();

    if (isMidi())
    {
        // (the Editor's "Plays through" says the same: PianoRoll::updateFields)
        if (textIn (track, ids::member).isEmpty())
            return { "No plugin: it has no player, so it is silent", "No plugin: no player, silent", "Silent: no player" };

        if (m == nullptr)
            return { "Silent: its player is not in the room", "Silent: player not here" };

        if (! m->plugin.has_value())
            return { m->name + ": no plugin, so it is silent", "No plugin: silent" };

        const auto* holder = m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
        const auto who = holder != nullptr ? holder->name : m->name;
        return { "Level: " + who + "'s Main mix (Stage)", "Level: " + who + "'s Main mix", "Level: Main mix" };
    }

    if (m == nullptr || isFolder() || a.project.isBus (track))
        return { String() };

    const auto input = m->inputChannel >= 0 ? a.engine.inputName (m->inputChannel) + (m->inputRight >= 0 ? " and " + a.engine.inputName (m->inputRight) : String())
                     : m->midiInput.isNotEmpty() ? "MIDI" + dotWords + m->midiInput : String ("no input chosen");
    return { sound.isNotEmpty() ? input + dotWords + sound : input };
}

String TrackHeader::through() const
{
    const auto* m = member();

    if (! isMidi() || m == nullptr || ! m->plugin.has_value())
        return {};

    return "Plays through " + m->name + dotWords + m->plugin->name;
}

std::pair<Rectangle<int>, Rectangle<int>> TrackHeader::takeButtons (const SubLane& lane) const
{
    // [>] Take 3  best ending  ...  [Use this take]
    const auto w = getWidth();
    auto area = Rectangle<int> (8 + indent + 12, lane.y, w - meterColumn - 8 - indent - 12, lane.height);
    const auto h = jmin (18, lane.height - 4);
    const auto play = area.removeFromLeft (18).withSizeKeepingCentre (18, h);
    const auto useWidth = GlyphArrangement::getStringWidthInt (ui::strong(), "Use this take") + 14;
    const auto use = area.removeFromRight (useWidth + 2).withSizeKeepingCentre (useWidth, h);
    return { play, use };
}

void TrackHeader::refresh()
{
    const auto* r = row();
    const auto muted = flagIn (track, ids::mute);
    lockedShown = a.locked (false);
    const auto recording = a.daw.isRecording();

    armButton->setToggleState (flagIn (track, ids::armed), dontSendNotification);
    muteButton->setToggleState (muted, dontSendNotification);
    soloButton->setToggleState (flagIn (track, ids::solo), dontSendNotification);

    // dim: muted by someone else's solo, or (a folder) a track inside muted or soloed
    auto insideMuted = false, insideSoloed = false;

    if (isFolder())
        for (const auto& t : a.project.tracksIn (track))
        {
            if (a.project.wetOf (t).isValid())
                continue;   // (a Dry or MIDI copy is muted to begin with: that is not a track muted by hand)

            insideMuted = insideMuted || flagIn (t, ids::mute);
            insideSoloed = insideSoloed || flagIn (t, ids::solo);
        }

    muteButton->implied = ! muted && ((r != nullptr && ! r->audible && ! isFolder()) || insideMuted);
    soloButton->implied = ! flagIn (track, ids::solo) && insideSoloed;

    // R: a player's track while the player is in the band; an audio track of no one while its input can be recorded
    // (Studio::canRecord, Design/05-studio.md T3); locked through a take (05 section 12)
    const auto audioTrack = isAudioTrack();
    armButton->setVisible (canArm() && ! isMaster());
    armButton->setEnabled (! lockedShown && (audioTrack ? a.daw.canRecord (track) || flagIn (track, ids::armed) : member() != nullptr));

    if (audioTrack)
    {
        const auto left = a.project.inputOf (track);
        ui::setHelp (*armButton, "Arm", left < 0 ? String ("This track has no input, so it cannot record. Choose an input in its chain (D)")
                                        : a.daw.trackInputProblem (id()).isNotEmpty() ? a.daw.trackInputProblem (id()) + ". Choose another input in its chain (D)"
                                        : flagIn (track, ids::armed) ? "Its record button is lit: Record take records " + trackinput::inputWords (a.engine, left, a.project.inputRightOf (track)) + " on this track. Click: off"
                                        : "Record " + trackinput::inputWords (a.engine, left, a.project.inputRightOf (track)) + " on this track when Record take is pressed");
    }
    else
    {
        ui::setHelp (*armButton, "Arm", member() == nullptr ? String ("This track's player is not in the band: add them on the Stage")
                                                           : String ("Record this track when Record take is pressed. Shift R"));
    }

    // Hear it: an audio track with an input (T3); left of R, so R, M and S keep their columns
    const auto hearShown = audioTrack && a.project.inputOf (track) >= 0 && ! isMaster();
    hearButton->setVisible (hearShown);

    if (hearShown)
    {
        const auto state = trackinput::hearState (a, id());
        hearButton->hear = state == trackinput::Hear::heard ? 1 : state == trackinput::Hear::never ? 2 : 0;
        hearButton->setToggleState (state == trackinput::Hear::heard, dontSendNotification);
        hearButton->setEnabled (a.daw.trackInputProblem (id()).isEmpty());
        ui::setHelp (*hearButton, "Hear it", trackinput::hearItTip (a, id()));
        hearButton->repaint();
    }
    soloButton->setVisible (! isMaster());

    // a folder: its triangle and, on the band's, which take is heard
    const auto folder = isFolder(), band = isBandFolder();
    openButton.setVisible (folder);
    openButton.icon = ! track.hasProperty (ids::open) || flagIn (track, ids::open) ? icons::chevron() : icons::chevronRight();

    for (auto* c : std::initializer_list<Component*> { &previousTake, &nextTake, &takeChooser })
        c->setVisible (band);

    if (band)
    {
        const auto takes = a.bandTakes();
        const auto chosen = a.chosenBandTake();
        takeChooser.label = takes.isEmpty() ? String ("No takes yet") : chosen >= 0 ? textIn (takes[chosen], ids::name) : String (takes.size()) + " takes";
        previousTake.setEnabled (! lockedShown && takes.size() > 1 && chosen != 0);
        nextTake.setEnabled (! lockedShown && takes.size() > 1 && chosen < takes.size() - 1);
        takeChooser.setEnabled (! lockedShown);
    }

    // row 2: take lanes, the folded copy, automation, the level
    const auto takeCount = r != nullptr ? (int) r->takes.size() : 0;
    const auto canTake = ! folder && ! a.project.isBus (track);
    takesShown = takeCount;
    takesButton.label = takeCount > 0 ? String (takeCount) : String();   // ("2 takes" where it fits: resized)
    takesButton.setEnabled (takeCount > 1 && ! lockedShown);
    takesButton.setToggleState (a.takesOpen.count (id()) != 0, dontSendNotification);
    ui::setHelp (takesButton, "Take lanes", takeCount > 1 ? String (takeCount) + " takes. Shows them under the track so you can choose the best parts. Shift A"
                                                          : String ("Only one take so far: record over it to have more to choose from"));
    const auto handy = hovered || list.chosen() == id();   // (Revision S1: these three on the hovered or chosen header, or while on)
    takesButton.setVisible (canTake && size() != Size::small && takeCount > 1 && (handy || takesButton.getToggleState()));

    const auto hasCopy = r != nullptr && r->copyId != 0;
    copyButton.setVisible (hasCopy && size() != Size::small && (handy || r->copyShown));

    if (hasCopy)
    {
        const auto word = r->copyMidi ? String ("MIDI") : String ("Dry");
        copyButton.label = String::fromUTF8 (r->copyShown ? "\xe2\x96\xbe " : "\xe2\x96\xb8 ") + word + (r->copyPlaying ? dotWords + "playing" : String());
        copyButton.setToggleState (r->copyShown, dontSendNotification);
        copyButton.setEnabled (r->notIn.isEmpty());
        ui::setHelp (copyButton, r->copyMidi ? "MIDI copy" : "Dry copy",
                     r->notIn.isNotEmpty() ? "Nothing of " + r->notIn + " on this row, so nothing to show"
                     : r->copyMidi ? String ("Shows the notes kept under this track. Muted, so you hear the sound as it was played. Click show or hide")
                                   : String ("Shows the plain recording kept under this track. Muted, so you hear the amp. Click show or hide"));
    }

    const auto found = a.automationOpen.find (id());
    autoButton.setToggleState (found != a.automationOpen.end() && found->second != 0, dontSendNotification);
    // (an audio track's NOT CONNECTED or ALSO LEE'S needs the row: automation only while it is on, T3)
    autoButton.setVisible (! folder && size() != Size::small && ((handy && (! isAudioTrack() || statusWord().isEmpty())) || autoButton.getToggleState()));
    autoButton.setEnabled (! lockedShown);

    fader.setVisible (hasLevel() && size() != Size::small);
    fader.slim = true;
    fader.showValue = false;
    fader.setValue ((float) (double) track.getProperty (ids::gainDb));
    fader.identity = look::colourOf (track);
    fader.helpName = textIn (track, ids::name) + " level";
    fader.help = ChannelStrip::decibels ((float) (double) track.getProperty (ids::gainDb), true)
                 + String::fromUTF8 (". Drag change \xc2\xb7 Shift-drag fine \xc2\xb7 Double-click type it \xc2\xb7 Alt-click 0 dB \xc2\xb7 Wheel half a dB")
                 + String (recording ? ". Changes what you hear, not what is recorded" : "");

    for (auto* c : std::initializer_list<Component*> { &openButton, &takeChooser })
        c->setEnabled (! lockedShown || c == &openButton);

    const auto tip = isMaster() ? "Everything in the song passes through it last, on its way to the Main mix"
                   : isBus() ? "Other tracks play into it or send to it, to share a level or an effect"
                   : isMidi() ? "The notes that were played. They play the player's plugin as it is set now, so the sound can still be changed"
                   : textIn (track, ids::source) == "dry" ? "The plain recording, before the amp. Add effects to build a new sound from it"
                   : folder ? "Shows or hides the tracks inside. Double-click the folder does the same"
                   : "The sound as it was heard when recorded, after the player's plugin";
    const auto kind = kindLine();
    ui::setHelp (*this, textIn (track, ids::name) + (kind.isNotEmpty() ? dotWords + kind : String()),
                 String (tip) + ". Click select · Drag move · Double-click the name rename · Drag the bottom edge height");
    resized();
    repaint();
}

void TrackHeader::resized()
{
    // Revision S1 (Design/05-studio.md): the player's icon at the left; row 1 NAME and player, arm, mute, solo; row 2 the
    // small chain (and, on the hovered or chosen header, take lanes, automation and Dry at its right); the level a thin
    // line along the foot; a Large track's row 3 says where the sound comes from. A folder keeps its own rows.
    const auto w = getWidth(), h = jmin (getHeight(), mainHeight);
    const auto small = size() == Size::small || isFolder();
    const auto rowY = small ? (jmin (h, isFolder() ? 28 : h) - letterHeight) / 2 : 3;

    // the meter at the far right; S, M, R in fixed columns before it
    meterArea = isFolder() ? Rectangle<int>() : Rectangle<int> (w - meterColumn + 3, 3, 8, h - 6);
    lightArea = meterArea.withHeight (6).expanded (2, 2);
    const auto sX = w - meterColumn - 3 - letterWidth;
    soloButton->setBounds (sX, rowY, letterWidth, letterHeight);
    muteButton->setBounds (sX - letterWidth - letterGap, rowY, letterWidth, letterHeight);
    armButton->setBounds (sX - 2 * (letterWidth + letterGap), rowY, letterWidth, letterHeight);
    hearButton->setBounds (sX - 3 * (letterWidth + letterGap), rowY, letterWidth, letterHeight);
    const auto lettersX = (hearButton->isVisible() ? hearButton->getX() : armButton->isVisible() ? armButton->getX() : soloButton->isVisible() ? muteButton->getX() : muteButton->getX()) - 6;

    auto x = 8 + indent;
    iconArea = {};

    if (isFolder())
    {
        openButton.setBounds (x - 4, rowY, 18, letterHeight);
        x += 16;
    }
    else
    {
        const auto side = small ? jmin (18, h - 4) : iconSize;
        iconArea = Rectangle<int> (side, side).withCentre ({ look::stage4::stripe + 6 + indent + side / 2, small ? h / 2 : jmin (h, 46) / 2 });
        x = iconArea.getRight() + 9;
    }

    const auto left = x;
    nameArea = { x, rowY, jmax (0, lettersX - x), letterHeight };

    if (isBandFolder())
    {
        // the take chooser on the folder's second row: previous, the menu, next
        const auto y2 = rowY + letterHeight + 6;
        const auto chooserRight = w - meterColumn - 2;
        previousTake.setBounds (x, y2, 18, ui::controlHeight);
        takeChooser.setBounds (x + 20, y2, jmax (60, chooserRight - x - 40), ui::controlHeight);
        nextTake.setBounds (takeChooser.getRight() + 2, y2, 18, ui::controlHeight);
    }

    kindArea = nameArea;
    readingArea = throughArea = chainArea = statusArea = {};

    if (! small)
    {
        // row 2: the chain, then (hovered or chosen) take lanes, automation, Dry from the right
        auto rowTwo = Rectangle<int> (left, rowOne - 1, w - meterColumn - 4 - left, 13);
        const auto place = [&rowTwo] (Component& c, int width) { c.setBounds (rowTwo.removeFromRight (width).withSizeKeepingCentre (width, 18)); rowTwo.removeFromRight (2); };

        if (copyButton.isVisible())
            place (copyButton, GlyphArrangement::getStringWidthInt (ui::strong(), copyButton.label) + 12);

        if (autoButton.isVisible())
            place (autoButton, 20);

        if (takesButton.isVisible())
        {
            takesButton.label = String (takesShown);
            place (takesButton, GlyphArrangement::getStringWidthInt (ui::strong(), takesButton.label) + 30);
        }

        chainArea = rowTwo;

        if (fader.isVisible())
        {
            fader.setBounds (left - 4, mainHeight - 10, soloButton->getRight() + 2 - (left - 4), 6);   // (the bottom 4 px stay the edge to drag)
            fader.resized();
        }

        // row 3: where the sound comes from (a MIDI track: what it plays through)
        if (size() == Size::large && ! isMidi())
            readingArea = { left, rowOne + 18, w - meterColumn - 4 - left, 15 };
        else if (size() == Size::large && through().isNotEmpty())
            throughArea = { left, rowOne + 18, w - meterColumn - 4 - left, 15 };
    }

    if (nameBox != nullptr)
        nameBox->setBounds (nameArea.withWidth (jmax (90, jmin (nameArea.getWidth(), 200))));
}

ValueTree TrackHeader::importInside() const
{
    if (! isFolder())
        return {};

    for (const auto& t : a.project.tracksIn (track))
        if (const auto import = a.project.importOf (t); import.isValid())
            return import;

    return {};
}

bool TrackHeader::isPartsFolder() const
{
    const auto import = importInside();
    return import.isValid() && a.project.folderOf (a.project.originalOf (import)) == track;
}

StringArray TrackHeader::partOffNames() const
{
    // a part track (not a kit piece: its Drums folder speaks for it), or the Drums folder of the kit pieces
    String part;

    if (isFolder())
    {
        if (importInside().isValid() && ! isPartsFolder())
            for (const auto& t : a.project.tracksIn (track))
                if (a.project.partOf (t).isNotEmpty())
                {
                    part = a.project.partOf (t);
                    break;
                }
    }
    else if (const auto stem = textIn (track, ids::stem); stem.isNotEmpty())
    {
        part = a.project.partOf (track);

        if (part == "drums" && stem != "drums")
            return {};
    }

    return part.isEmpty() ? StringArray() : a.daw.playersWithoutPart (part);
}

String TrackHeader::partOffFor() const
{
    const auto names = partOffNames();
    return names.isEmpty() ? String() : names.size() >= 3 ? "Off for " + String (names.size()) + " players" : "Off for " + names.joinIntoString (", ");
}

String TrackHeader::statusWord() const
{
    if (const auto off = partOffFor(); off.isNotEmpty())
        return off;

    if (isAudioTrack())   // T3: NOT CONNECTED (its input is not on this interface), ALSO LEE'S (a live player plays it too)
    {
        if (a.project.inputOf (track) >= 0 && a.daw.trackInputProblem (id()).isNotEmpty())
            return "Not connected";

        if (const auto players = trackinput::livePlayersOn (a, track); ! players.isEmpty())
        {
            const auto* holder = players[0]->ownerId != 0 ? a.engine.find (players[0]->ownerId) : players[0];
            return "Also " + (holder != nullptr ? holder->name : players[0]->name) + "'s";
        }

        return {};
    }

    if (! isMidi())
        return {};

    const auto* m = member();
    return m == nullptr || ! m->plugin.has_value() ? String ("Silent") : String();
}

void TrackHeader::chainClicked()
{
    // the chain: the track's Effects tab; a MIDI track's sound is its player's plugin, on the Stage
    if (isMidi())
    {
        if (auto* m = member(); m != nullptr && list.onOpenOnStage != nullptr)
            list.onOpenOnStage (m->id);
        else
            a.say (reading());

        return;
    }

    // an audio track with no effects, or whose input needs choosing: its INPUT block (T4)
    if (isAudioTrack() && list.onShowInput != nullptr
        && (a.project.effectsOf (track).isEmpty() || a.daw.trackInputProblem (id()).isNotEmpty()))
        return list.onShowInput (id());

    if (list.onShowEffects != nullptr)
        list.onShowEffects (id());
}

void TrackHeader::paint (Graphics& g)
{
    const auto h = getHeight(), w = getWidth();
    const auto muted = flagIn (track, ids::mute);
    const auto colour = look::colourOf (track);
    const auto chosen = list.chosen() == id() && id() != 0;
    const auto* r = row();

    g.fillAll (chosen ? look::stage4::selectedHeader : a.panelTrack != 0 && a.panelTrack == id() ? pt::bg5 : pt::bg3);

    if (isFolder())
    {
        g.setColour (Colours::white.withAlpha (0.025f));
        g.fillRect (getLocalBounds());
    }

    // the take or automation lanes open beneath, each named here
    if (r != nullptr)
        for (const auto& lane : r->subs)
        {
            g.setColour (Colours::black.withAlpha (0.22f));
            g.fillRect (look::stage4::stripe, lane.y, w - look::stage4::stripe, lane.height);
            g.setColour (pt::bg0);
            g.fillRect (look::stage4::stripe, lane.y, w - look::stage4::stripe, 1);
            auto area = Rectangle<int> (8 + indent + 12, lane.y, w - meterColumn - 8 - indent - 12, lane.height);

            if (lane.kind == SubLane::Kind::take && isPositiveAndBelow (lane.pass - 1, (int) r->takes.size()))
            {
                const auto& take = r->takes[(size_t) lane.pass - 1];
                auto heard = false;

                for (const auto& piece : take.pieces)
                    heard = heard || piece.heard;

                // [>] "Take 3  best ending"  ...  [Use this take]
                const auto [play, useAll] = takeButtons (lane);
                const auto alone = a.audition() == std::make_pair (id(), lane.pass);
                g.setColour (alone ? ui::monDim : pt::bg4);
                g.fillRoundedRectangle (play.toFloat().reduced (0.5f), pt::cornerControl);
                g.setColour (alone ? pt::ok : pt::line2);
                g.drawRoundedRectangle (play.toFloat().reduced (0.5f), pt::cornerControl, 1.0f);
                g.setColour (alone ? pt::text1 : pt::text2);

                if (alone)   // heard alone now: a square, to stop
                {
                    g.fillRect (play.toFloat().withSizeKeepingCentre (7.0f, 7.0f));
                }
                else
                {
                    const auto c = play.getCentre().toFloat();
                    Path p;
                    p.addTriangle (c.x - 3.0f, c.y - 4.5f, c.x - 3.0f, c.y + 4.5f, c.x + 4.5f, c.y);
                    g.fillPath (p);
                }

                area = area.withLeft (play.getRight() + 6).withRight (useAll.getX() - 2);
                g.setColour (pt::bg4);
                g.fillRoundedRectangle (useAll.toFloat().reduced (0.5f), pt::cornerControl);
                g.setColour (pt::line2);
                g.drawRoundedRectangle (useAll.toFloat().reduced (0.5f), pt::cornerControl, 1.0f);
                g.setColour (pt::text2);
                g.setFont (ui::strong());
                g.drawText ("Use this take", useAll, Justification::centred, false);

                const auto title = "Take " + String (take.number);
                g.setFont (ui::strong());
                g.setColour (heard ? pt::text1 : pt::text3);
                const auto titleWidth = GlyphArrangement::getStringWidthInt (ui::strong(), title) + 6;
                g.drawText (title, area.removeFromLeft (titleWidth), Justification::centredLeft, false);

                if (take.name.isNotEmpty())
                {
                    g.setColour (pt::text3);
                    g.setFont (ui::small());
                    g.drawText (take.name, area.withTrimmedRight (4), Justification::centredLeft, true);
                }
            }
            else if (lane.kind != SubLane::Kind::take)
            {
                const auto isPan = lane.kind == SubLane::Kind::pan;
                const auto now = a.automatedValue (track, isPan, a.daw.position());
                g.setColour (pt::text2);
                g.setFont (ui::strong());
                g.drawText (isPan ? "Pan" : "Level", area, Justification::centredLeft, true);
                g.setColour (a.hasAutomation (track, isPan) ? pt::text1 : pt::text3);
                g.setFont (look::stage4::readOut());
                g.drawText (isPan ? look::panText (now) : look::decibels (now), area, Justification::centredRight, true);
            }
        }

    // a track being recorded: the red wash (armed alone is only the red R)
    if (a.daw.isRecording() && flagIn (track, ids::armed))
    {
        g.setColour (pt::rec.withAlpha (0.12f));
        g.fillRect (0, 0, w, jmin (h, mainHeight));
    }

    // the colour stripe, at the far left whatever the indent
    g.setColour ((isFolder() ? (isBandFolder() ? pt::text2 : pt::text3) : colour).withMultipliedAlpha (muted ? 0.45f : 1.0f));
    g.fillRect (0, 0, look::stage4::stripe, h - 1);
    g.setColour (pt::bg0);
    g.fillRect (0, h - 1, w, 1);

    // the player's icon in its dark circle, in the track's colour
    if (! iconArea.isEmpty())
    {
        g.setColour (pt::bg1);
        g.fillEllipse (iconArea.toFloat());
        const auto* m = member();
        // (an imported song's Original: a note; a part of it: its instrument's icon, U2 and U5)
        const auto part = a.project.hasBacking (track) ? a.project.partOf (track).isNotEmpty() ? a.project.partOf (track) : textIn (track, ids::partWas) : String();
        const auto icon = isMaster() ? pt::Icon::mix : isBus() ? pt::Icon::module : m != nullptr ? pt::iconFor (*m) : isMidi() ? pt::Icon::keys
                        : part == "drums" ? pt::Icon::drums : part == "bass" ? pt::Icon::bass : part == "guitar" ? pt::Icon::guitar
                        : part == "keys" ? pt::Icon::keys : part == "vocals" ? pt::Icon::voice : part == "other" ? pt::Icon::wave
                        : isAudioTrack() ? pt::Icon::socket : pt::Icon::wave;   // (an audio track: the input socket, T3)

        if (a.project.hasBacking (track) && textIn (track, ids::stem).isEmpty())
        {
            g.setColour (colour.withMultipliedAlpha (muted ? 0.5f : 1.0f));
            auto note = icons::songNote();
            note.applyTransform (note.getTransformToScaleToFit (iconArea.toFloat().reduced (iconArea.getWidth() * 0.27f), true));
            g.fillPath (note);
        }
        else
        {
            pt::drawIcon (g, icon, iconArea.toFloat().reduced (iconArea.getWidth() * 0.24f), colour.withMultipliedAlpha (muted ? 0.5f : 1.0f), 1.7f);
        }
    }

    // the NAME, then the player in grey
    if (nameBox == nullptr && ! nameArea.isEmpty())
    {
        const auto name = textIn (track, ids::name);
        const auto nameFont = isFolder() ? look::stage4::trackName() : pt::font (14.0f, ui::Weight::bold).withExtraKerningFactor (0.06f);
        const auto shown = isFolder() ? name : name.toUpperCase();
        const auto nameWidth = jmin (nameArea.getWidth(), GlyphArrangement::getStringWidthInt (nameFont, shown) + 1);
        const auto notIn = r != nullptr && r->notIn.isNotEmpty();
        g.setColour (muted || notIn ? pt::text3 : pt::text1);
        g.setFont (nameFont);
        g.drawText (shown, nameArea.withWidth (nameWidth), Justification::centredLeft, true);

        // (a folder says what it holds; a track only its player, the rest is in its tip; a bus or the master nothing)
        const auto* m = member();
        const auto* holder = m != nullptr && m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
        const auto second = isFolder() ? kindLine() : holder != nullptr ? holder->name : String();

        if (isFolder() && importInside().isValid())
        {
            // what separating made (U5): "Parts of Everlong ⚗ 13 PARTS" (or MIXED LIKE OTHER TRACKS); its Drums folder
            // "folder · 7 tracks" and, led by a headphones mark, OFF FOR MASON
            auto rest = nameArea.withTrimmedLeft (nameWidth + 8);
            const auto label = pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.10f);
            const auto grey = muted ? pt::textOff : pt::text3;

            if (isPartsFolder())
            {
                const auto import = importInside();
                const auto parts = a.project.partTracksOf (import).size();
                drawFlask (g, rest.removeFromLeft (13).toFloat().withSizeKeepingCentre (12.0f, 12.0f), grey);
                rest.removeFromLeft (5);
                // the words whole, or the number alone when they do not fit (the tip has the words, U5); never cut
                const auto inForce = a.project.partsInForce (import);
                auto words = inForce ? String (parts) + (parts == 1 ? " part" : " parts") : String ("Mixed like other tracks");

                if (GlyphArrangement::getStringWidth (label, words.toUpperCase()) > (float) rest.getWidth())
                    words = inForce ? String (parts) : String ("Mixed");

                pt::drawLabel (g, words, rest, grey, Justification::centredLeft, label);
            }
            else if (const auto off = partOffFor(); off.isNotEmpty() && rest.getWidth() > 60)
            {
                g.setColour (grey);
                icons::draw (g, icons::headphones(), rest.removeFromLeft (13).toFloat(), 11.0f);
                rest.removeFromLeft (4);
                pt::drawLabel (g, off, rest, grey, Justification::centredLeft, label);
            }
        }
        else if (second.isNotEmpty() && nameArea.getWidth() - nameWidth > 24)
        {
            g.setColour (pt::text3);
            g.setFont (pt::font (13.0f));
            g.drawText (second, nameArea.withTrimmedLeft (nameWidth + 7).translated (0, 1), Justification::centredLeft, true);
        }
    }

    // row 2: the small chain, and one word after it when something is wrong (a Parts folder's "13 PARTS" is on its name row)
    if (! chainArea.isEmpty() && ! isFolder())
    {
        const auto source = isMaster() ? String ("All") : isBus() ? String ("In") : isMidi() ? String ("MIDI")
                          : textIn (track, ids::source) == "dry" ? String ("Dry") : textIn (track, ids::member).isNotEmpty() ? String ("Wet") : String ("Audio");
        auto effects = 0, on = 0;
        auto missing = false;

        if (isMidi())
        {
            const auto* m = member();
            missing = m == nullptr || ! m->plugin.has_value();
            effects = on = missing ? 0 : 1;
        }
        else
        {
            for (const auto& fx : a.project.effectsOf (track))
            {
                ++effects;
                on += flagIn (fx, ids::bypass) ? 0 : 1;
            }
        }

        const auto sends = ! isMidi() && ! a.project.sendsOf (track).isEmpty();
        const auto words = pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.10f);
        statusArea = {};

        if (isAudioTrack())
        {
            // an audio track (T3): the socket and INPUT 1 (or FILES) where a player's track says WET; its input not on
            // this interface: INPUT 9 in orange and the rest of the chain left out, for NOT CONNECTED
            const auto left = a.project.inputOf (track), right = a.project.inputRightOf (track);
            const auto notConnected = left >= 0 && a.daw.trackInputProblem (id()).isNotEmpty();
            // (an imported song's track: ORIGINAL; a part of it: PART, U2 and U5)
            const auto backing = a.project.hasBacking (track);
            const auto inputWords = backing ? String (textIn (track, ids::stem).isNotEmpty() ? "Part" : "Original") : trackinput::chainWords (a.engine, left, right);
            auto area = chainArea;

            if (left >= 0)
            {
                pt::drawIcon (g, pt::Icon::socket, area.removeFromLeft (12).toFloat().withSizeKeepingCentre (11.0f, 11.0f), notConnected ? pt::warn : muted ? pt::textOff : pt::text3, 1.4f);
                area.removeFromLeft (3);
            }

            if (notConnected)
            {
                const auto w = pt::width (words, inputWords.toUpperCase()) + 1;
                pt::drawLabel (g, inputWords, area.withWidth (w), pt::warn, Justification::centredLeft, words);
                chainHit = chainArea.withWidth (area.getX() + w - chainArea.getX());
            }
            else
            {
                chainHit = drawMiniChain (g, area, inputWords, effects, on, sends, {}, false, muted).getUnion (chainArea.withWidth (1));
            }
        }
        else
        {
            chainHit = drawMiniChain (g, chainArea, source, effects, on, sends, isMaster() && effects == 0 ? String ("Main mix") : String(), missing, muted);
        }

        if (const auto word = statusWord(); word.isNotEmpty())
        {
            // orange for what is wrong (SILENT, NOT CONNECTED); grey for ALSO LEE'S and OFF FOR MASON (led by a small
            // headphones mark: it is about headphones, not the track), which are not faults
            const auto offFor = word.startsWith ("Off for");
            const auto fault = ! word.startsWith ("Also") && ! offFor;
            const auto font = pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f);
            const auto dotW = fault ? 11 : offFor ? 15 : 0;
            statusArea = Rectangle<int> (chainHit.getRight() + 8, chainArea.getY(), dotW + 1 + pt::width (font, word.toUpperCase()), chainArea.getHeight());

            if (fault)
            {
                g.setColour (pt::warn);
                g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) statusArea.getX() + 3.0f, (float) statusArea.getCentreY() }));
            }
            else if (offFor)
            {
                g.setColour (pt::text3);
                icons::draw (g, icons::headphones(), statusArea.toFloat().withWidth (12.0f), 11.0f);
            }

            pt::drawLabel (g, word, statusArea.withTrimmedLeft (dotW), fault ? pt::warn : pt::text3, Justification::centredLeft, font);
        }

        // while the level is dragged, its value at the row's right
        if (fader.isVisible() && fader.isMouseButtonDown())
        {
            g.setColour (pt::text1);
            g.setFont (pt::numbers (12.0f, ui::Weight::medium));
            g.drawText (ChannelStrip::decibels (fader.value(), true), chainArea, Justification::centredRight, false);
        }
    }
    else
    {
        chainHit = {};
    }

    if (! readingArea.isEmpty())
    {
        // the longest wording that fits whole (the whole sentence is in the hover help)
        const auto font = look::stage4::kindLine();
        const auto all = readings();
        auto text = all[all.size() - 1];

        for (const auto& one : all)
            if (GlyphArrangement::getStringWidthInt (font, one) <= readingArea.getWidth())
            {
                text = one;
                break;
            }

        g.setColour (isMidi() && ! text.startsWith ("Level") ? pt::warn : pt::text3);
        g.setFont (font);
        g.drawText (text, readingArea, Justification::centredLeft, true);
        shownReading = text;
    }

    if (! throughArea.isEmpty())
    {
        g.setColour (pt::text3);
        g.setFont (look::stage4::kindLine());
        g.drawText (through(), throughArea, Justification::centredLeft, true);
    }

    // the meter: two thin bars and the clip light at their top
    if (! meterArea.isEmpty())
    {
        shownLevel = meterPosition (meterGain());
        look::drawThinMeter (g, meterArea.toFloat(), shownLevel, shownPeak, clipped, look::stage4::headerMeter);
    }

    if (chosen || dropping)
        look::stage4::drawSelectionLine (g, getLocalBounds().withTrimmedLeft (look::stage4::stripe));
}

void TrackHeader::tick()
{
    // the pointer over the header or anything on it: its take lanes, automation and Dry buttons show (Revision S1)
    if (const auto over = isMouseOver (true) && ! reordering; over != hovered)
    {
        hovered = over;
        refresh();
    }

    if (fader.isMouseButtonDown())
        repaint (chainArea);

    if (meterArea.isEmpty())
        return;

    const auto gain = meterGain();
    const auto position = meterPosition (gain);
    const auto held = peak.update (position);

    if (gain >= 1.0f && ! clipped)
    {
        clipped = true;
        repaint (meterArea.expanded (2));
    }

    if (std::abs (position - shownLevel) > 0.004f || std::abs (held - shownPeak) > 0.004f)
    {
        shownPeak = held;
        repaint (meterArea.expanded (2));
    }

    // automated: the level shows the value at the playhead and moves with it, in the track's colour
    if (fader.isVisible())
    {
        const auto automated = a.hasAutomation (track, false);

        if (automated != fader.automated)
        {
            fader.automated = automated;
            fader.repaint();
        }

        if (automated)
            fader.setValue ((float) a.automatedValue (track, false, a.daw.position()));
    }

    if (const auto* r = row())
        for (const auto& lane : r->subs)
            if (lane.kind != SubLane::Kind::take && a.hasAutomation (track, lane.kind == SubLane::Kind::pan))
                repaint (0, lane.y, getWidth(), lane.height);   // the value beside the lane
}

void TrackHeader::clearClip()
{
    if (std::exchange (clipped, false))
        repaint (meterArea.expanded (2));
}

//==============================================================================
void TrackHeader::mouseMove (const MouseEvent& e)
{
    setMouseCursor (e.eventComponent == this && e.y >= getHeight() - 4 && ! isFolder() ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);

    if (e.eventComponent != this)
        return;

    // a part of the header with help of its own; elsewhere the header's own help
    auto part = 0;
    String name, text;

    if (lightArea.expanded (2).contains (e.getPosition()))
    {
        part = 1;
        name = "Level";
        text = String::fromUTF8 ("Click the red light to clear \xc2\xb7 Opt-click clear all");
    }
    else if (statusArea.contains (e.getPosition()))
    {
        part = 5;
        name = statusWord();

        if (isAudioTrack())
        {
            const auto input = trackinput::inputWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track));

            if (name == "Not connected")
            {
                name = a.daw.trackInputProblem (id());
                text = "Its takes still play. Choose another input to record on it, or connect the interface it was on";
            }
            else
            {
                const auto players = trackinput::livePlayersOn (a, track);
                const auto* m = players.isEmpty() ? nullptr : players[0];
                name = input + " is also " + (m != nullptr ? a.daw.trackInputSharedWith (id()) : String());
                text = "Both are recorded; it is heard once, through " + a.daw.trackInputSharedWith (id());
            }
        }
        else
        {
            text = reading() + ". Open the player on the Stage to choose a plugin";
        }
    }
    else if (chainHit.expanded (2).contains (e.getPosition()))
    {
        part = 6;

        if (isMidi())
        {
            name = "Sound";
            text = (through().isNotEmpty() ? through() : reading()) + ". Click to open the player on the Stage";
        }
        else if (isAudioTrack())
        {
            const auto left = a.project.inputOf (track);
            name = textIn (track, ids::name);
            text = left < 0 ? String ("No input: it plays its files. Choose an input in its chain to record on it. Click open its chain (D)")
                            : "Records " + trackinput::inputWords (a.engine, left, a.project.inputRightOf (track)) + " as it comes in; its effects play on it. Click open its chain (D)";
        }
        else
        {
            const auto effects = a.project.effectsOf (track).size();
            name = "Effects";
            text = String::fromUTF8 ("What happens to this track: where it comes from â ")
                 + (effects == 0 ? String ("no effects") : String (effects) + (effects == 1 ? " effect" : " effects"))
                 + (a.project.sendsOf (track).isEmpty() ? String() : String (" â a send"))
                 + String::fromUTF8 (" â where it goes. Click to open its Effects");
        }
    }
    else if (readingArea.contains (e.getPosition()) && isMidi())
    {
        part = 2;
        const auto through = TrackHeader::through();
        name = member() != nullptr && member()->plugin.has_value() ? "Level" : "Silent";
        text = reading() + (through.isNotEmpty() ? ". " + through : String())
             + (name == "Level" ? ". A MIDI track plays through its player's plugin, so its level is the player's in the Main mix" : String());
    }
    else if (const auto* r = row())
    {
        if (const auto* lane = r->subAt (e.y); lane != nullptr && lane->kind == SubLane::Kind::take)
        {
            const auto [play, useAll] = takeButtons (*lane);

            if (play.expanded (2).contains (e.getPosition()))
            {
                part = 3;
                const auto alone = a.audition() == std::make_pair (id(), lane->pass);
                name = alone ? "Stop hearing this take alone" : "Hear this take alone";
                text = alone ? String ("Click to hear your chosen parts again")
                             : "Plays only take " + String (lane->pass) + " on this track, in place of your chosen parts. Click again, or anywhere in the lanes, to go back";
            }
            else if (useAll.contains (e.getPosition()))
            {
                part = 4;
                name = "Use this take";
                text = "Uses all of take " + String (lane->pass) + " on this track, from start to end";
            }
        }
    }

    if (part != 0)
    {
        helpShown = part;
        ui::setHelp (*this, name, text);
    }
    else if (std::exchange (helpShown, 0) != 0)
    {
        refresh();   // (the header's own help again)
    }
}

void TrackHeader::typeLevel()
{
    // a field over the right end of row 2, the level in it chosen: Return sets it (one undo step), Escape or a click away leaves it
    if (a.locked())
        return;

    levelEditor = std::make_unique<TextEditor>();
    auto& ed = *levelEditor;
    ed.setFont (pt::numbers (12.0f, ui::Weight::medium));
    ed.setJustification (Justification::centred);
    ed.setIndents (2, 1);
    ed.setColour (TextEditor::backgroundColourId, pt::bg0);
    ed.setColour (TextEditor::textColourId, pt::text1);
    ed.setColour (TextEditor::outlineColourId, pt::text2);
    ed.setColour (TextEditor::focusedOutlineColourId, pt::text2);
    ed.setText (String ((double) numberIn (track, ids::gainDb), 1), false);
    ed.setBounds (Rectangle<int> (fader.getRight() - 64, fader.getY() - 20, 64, 18));
    addAndMakeVisible (ed);
    ed.selectAll();
    ed.grabKeyboardFocus();

    const auto finish = [safe = SafePointer<TrackHeader> (this)] (bool keep)
    {
        MessageManager::callAsync ([safe, keep]
        {
            if (safe == nullptr || safe->levelEditor == nullptr)
                return;

            float db = 0.0f;

            if (keep && ChannelStrip::parseDecibels (safe->levelEditor->getText(), db))
                safe->fader.typed (db);
            else if (keep)
                safe->a.say ("Type a level in dB, such as -6");

            safe->levelEditor.reset();
        });
    };

    ed.onReturnKey = [finish] { finish (true); };
    ed.onEscapeKey = [finish] { finish (false); };
    ed.onFocusLost = [finish] { finish (false); };
}

void TrackHeader::mouseExit (const MouseEvent&)
{
    setMouseCursor (MouseCursor::NormalCursor);
}

void TrackHeader::mouseDown (const MouseEvent& e)
{
    if (e.eventComponent != this)
        return;

    if (a.onTrackClicked != nullptr && ! isMaster())
        a.onTrackClicked (id());

    list.setChosen (id());

    // the clip light: a click clears it, Opt-click every one
    if (lightArea.expanded (2).contains (e.getPosition()))
    {
        if (e.mods.isAltDown())   list.clearClips();
        else                      clearClip();

        return;
    }

    if (chainHit.expanded (2).contains (e.getPosition()) || statusArea.contains (e.getPosition()))
    {
        chainClicked();
        return;
    }

    if (a.locked())   // (no menu, no resizing, no dragging to another place, no take chosen)
        return;

    if (const auto* r = row())
        if (const auto* lane = r->subAt (e.y); lane != nullptr && lane->kind == SubLane::Kind::take)
        {
            if (e.mods.isPopupMenu())
            {
                showTakeMenu (a, r->id, lane->pass);
                return;
            }

            // the play button at the lane's left: this take alone (again: the chosen parts); Use this take at its right
            const auto [play, useAll] = takeButtons (*lane);

            if (play.expanded (2).contains (e.getPosition()))
            {
                toggleAudition (a, r->id, lane->pass);
                repaint();
                return;
            }

            if (useAll.contains (e.getPosition()))
            {
                a.useWholeTake (r->id, lane->pass);
                return;
            }
        }

    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    if (e.y >= getHeight() - 4 && ! isFolder())
    {
        // the bottom edge: drag it to make the track taller or shorter
        resizing = true;
        heightAtDown = mainHeight;
        a.project.beginEdit ("Resize track");
    }
}

void TrackHeader::mouseDrag (const MouseEvent& e)
{
    if (e.eventComponent != this || a.locked (false) || isMaster())
        return;

    if (resizing)
    {
        a.project.set (track, ids::height, jlimit ((double) look::stage4::trackMin, (double) look::stage4::trackMax,
                                                   (double) (heightAtDown + e.getDistanceFromDragStartY()) / a.heightScale));
        return;
    }

    // Dragged up or down by its body: the track is being moved to another place in the list. A line shows where.
    if (e.mods.isPopupMenu() || (! reordering && std::abs (e.getDistanceFromDragStartY()) < 8))
        return;

    reordering = true;
    setMouseCursor (MouseCursor::DraggingHandCursor);
    const auto y = e.getEventRelativeTo (getParentComponent()).y + a.scrollY;
    const auto& rows = a.rows();
    auto line = (int) rows.size();

    for (size_t i = 0; i < rows.size(); ++i)
        if (y < rows[i].y + rows[i].height / 2)
        {
            line = (int) i;
            break;
        }

    // at the foot of an open folder, holding the pointer to the right drops the track inside it; to the left, after it
    const auto into = e.getEventRelativeTo (getParentComponent()).x > 60;

    if (line != a.dropLine || into != a.dropInto)
    {
        a.dropLine = line;
        a.dropInto = into;
        getParentComponent()->repaint();
    }
}

void TrackHeader::mouseUp (const MouseEvent&)
{
    resizing = false;

    if (std::exchange (reordering, false))
    {
        const auto line = std::exchange (a.dropLine, -1);
        setMouseCursor (MouseCursor::NormalCursor);
        getParentComponent()->repaint();

        if (line >= 0)
            a.dropTrack (id(), line, a.dropInto);
    }
}

void TrackHeader::mouseDoubleClick (const MouseEvent& e)
{
    if (e.eventComponent != this)
        return;

    if (isFolder() && ! nameArea.contains (e.getPosition()))
    {
        a.setFolderOpen (id(), ! flagIn (track, ids::open));
        return;
    }

    if (a.locked())
        return;

    if (nameArea.contains (e.getPosition()))
        rename();
}

void TrackHeader::rename()
{
    if (a.locked())
        return;

    nameBox = std::make_unique<TextEditor>();
    addAndMakeVisible (*nameBox);
    nameBox->setFont (look::stage4::trackName());
    nameBox->setText (textIn (track, ids::name), false);
    nameBox->setIndents (2, 0);
    resized();
    nameBox->selectAll();
    nameBox->grabKeyboardFocus();

    const auto done = [this] (bool keep)
    {
        if (nameBox == nullptr)
            return;

        const auto field = std::move (nameBox);   // (so that losing focus as it goes doesn't come back here)
        const auto text = field->getText().trim();

        if (keep && text.isNotEmpty() && text != textIn (track, ids::name) && ! a.locked())
        {
            a.project.beginEdit ("Rename track");
            a.project.set (track, ids::name, text);
        }

        repaint();

        if (a.wantFocus != nullptr)
            a.wantFocus();
    };

    nameBox->onReturnKey = [done] { done (true); };
    nameBox->onEscapeKey = [done] { done (false); };
    nameBox->onFocusLost = [done] { done (true); };
}

//==============================================================================
bool TrackHeader::isInterestedInDragSource (const SourceDetails& details)
{
    return hasEffects() && details.description.toString().startsWith ("effect:");
}

void TrackHeader::itemDragEnter (const SourceDetails& details)
{
    dropping = true;
    repaint();
    // the plugin's own name, not its identifier ("AudioUnit:Effects/aumf,...")
    const auto identifier = details.description.toString().fromFirstOccurrenceOf ("effect:", false, false);
    String name = "the effect";

    if (const auto found = a.engine.effectNamed (identifier); found != nullptr)
        name = found->name.startsWith ("AU") && found->manufacturerName == "Apple" ? found->name.substring (2) : found->name;
    else
        for (const auto& d : a.daw.effectChoices())   // (the browser's own list, should the engine's not know it)
            if (d.createIdentifierString() == identifier)
                name = d.name.startsWith ("AU") && d.manufacturerName == "Apple" ? d.name.substring (2) : d.name;

    a.say ("Add " + name + " to " + textIn (track, ids::name));
}

void TrackHeader::itemDragExit (const SourceDetails&)
{
    dropping = false;
    repaint();
}

void TrackHeader::itemDropped (const SourceDetails& details)
{
    dropping = false;
    repaint();
    const auto identifier = details.description.toString().fromFirstOccurrenceOf ("effect:", false, false);

    for (const auto& choice : a.daw.effectChoices())
        if (choice.createIdentifierString() == identifier)
        {
            if (! a.daw.addEffect (id(), choice))
                a.say ("Effects can't be changed while recording or exporting");
            else if (const auto all = a.project.effectsOf (track); a.showEffectInPanel != nullptr && ! all.isEmpty())
                a.showEffectInPanel (id(), (int) numberIn (all.getLast(), ids::id));

            return;
        }

    a.say ("That effect is no longer installed");
}

//==============================================================================
void TrackHeader::showBandTakeMenu()
{
    enum { renameIt = 1000, remove };
    const auto takes = a.bandTakes();
    const auto chosen = a.chosenBandTake();
    Array<int> takeIds;   // (the menu answers later: by then the list may have changed, so it holds ids, not places in the list)
    PopupMenu menu;
    menu.addSectionHeader ("Takes of the whole band");

    for (int i = 0; i < takes.size(); ++i)
    {
        takeIds.add ((int) numberIn (takes[i], ids::id));
        menu.addItem (i + 1, textIn (takes[i], ids::name), true, i == chosen);
    }

    if (takes.isEmpty())
        menu.addItem (-1, "None yet: press Record take", false);

    menu.addSeparator();
    menu.addItem (renameIt, "Rename this take...", chosen >= 0);
    menu.addItem (remove, "Delete this take", chosen >= 0);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (takeChooser), [&arrange = a, takeIds, chosenId = chosen >= 0 ? takeIds[chosen] : 0] (int result)
    {
        if (result == remove)
        {
            arrange.deleteBandTake (arrange.bandTakeWithId (chosenId));
        }
        else if (result == renameIt && arrange.askName != nullptr)
        {
            if (const auto index = arrange.bandTakeWithId (chosenId); index >= 0)
                arrange.askName ("Rename band take", textIn (arrange.bandTakes()[index], ids::name),
                                 [&arrange, chosenId] (const String& name) { arrange.renameBandTake (arrange.bandTakeWithId (chosenId), name); });
        }
        else if (result > 0 && result <= takeIds.size())
        {
            arrange.chooseBandTake (arrange.bandTakeWithId (takeIds[result - 1]));
        }
    });
}

void TrackHeader::showAutomationMenu()
{
    const auto trackId = id();
    const auto bits = a.automationOpen[trackId];

    // the volume lane first, as the button's one click; the menu when one is open already (pan from here too)
    if (bits == 0)
    {
        a.showAutomation (trackId, false, true);
        return;
    }

    PopupMenu menu;
    menu.addSectionHeader ("Automation lanes");
    menu.addItem (1, "Level", true, (bits & 1) != 0);
    menu.addItem (2, "Pan", true, (bits & 2) != 0);
    menu.addSeparator();
    menu.addItem (3, "Hide automation");

    // (the header may be gone by the time the menu answers: only the arrange state and the track's id are kept)
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (autoButton), [&arrange = a, trackId, bits] (int result)
    {
        if (result == 3)
        {
            arrange.showAutomation (trackId, false, false);
            arrange.showAutomation (trackId, true, false);
        }
        else if (result > 0)
        {
            arrange.showAutomation (trackId, result == 2, (bits & result) == 0);
        }
    });
}

var TrackHeader::describe() const
{
    const auto rect = [this] (Rectangle<int> r)
    {
        auto* o = new DynamicObject();
        o->setProperty ("x", r.getX() + getX());
        o->setProperty ("y", r.getY() + getY());
        o->setProperty ("w", r.getWidth());
        o->setProperty ("h", r.getHeight());
        return var (o);
    };
    const auto button = [&rect] (const Button& b, const String& label)
    {
        auto* o = new DynamicObject();
        o->setProperty ("visible", b.isVisible());
        o->setProperty ("enabled", b.isEnabled());
        o->setProperty ("on", b.getToggleState());
        o->setProperty ("label", label);
        o->setProperty ("help", b.getProperties()[ui::helpTextId].toString());
        o->setProperty ("rect", rect (b.getBounds()));
        return var (o);
    };

    auto* o = new DynamicObject();
    o->setProperty ("id", id());
    o->setProperty ("name", textIn (track, ids::name));
    o->setProperty ("kind", kindLine());
    o->setProperty ("reading", readingArea.isEmpty() && statusWord().isEmpty() ? String() : reading());
    o->setProperty ("readingShown", readingArea.isEmpty() ? String() : shownReading);
    o->setProperty ("through", throughArea.isEmpty() ? String() : through());
    o->setProperty ("chain", rect (chainHit));
    o->setProperty ("status", statusWord());
    o->setProperty ("icon", rect (iconArea));

    if (const auto* r = row())   // the take lanes' play buttons and Use this take
    {
        Array<var> lanes;

        for (const auto& lane : r->subs)
            if (lane.kind == SubLane::Kind::take)
            {
                const auto [play, use] = takeButtons (lane);
                auto* l = new DynamicObject();
                l->setProperty ("pass", lane.pass);
                l->setProperty ("play", rect (play));
                l->setProperty ("use", rect (use));
                l->setProperty ("alone", a.audition() == std::make_pair (id(), lane.pass));
                lanes.add (var (l));
            }

        o->setProperty ("takeLanes", lanes);
    }

    o->setProperty ("help", getProperties()[ui::helpNameId].toString() + " | " + getProperties()[ui::helpTextId].toString());
    o->setProperty ("size", size() == Size::small ? "small" : size() == Size::medium ? "medium" : "large");
    o->setProperty ("rect", rect (getLocalBounds()));
    o->setProperty ("nameRect", rect (nameArea));
    o->setProperty ("meter", rect (meterArea));
    o->setProperty ("clipped", clipped);
    o->setProperty ("chosen", list.chosen() == id());
    o->setProperty ("R", button (*armButton, "R"));
    o->setProperty ("M", button (*muteButton, "M"));
    o->setProperty ("S", button (*soloButton, "S"));
    o->setProperty ("hear", button (*hearButton, hearButton->hear == 1 ? "heard" : hearButton->hear == 2 ? "never" : "not heard"));
    o->setProperty ("Mimplied", muteButton->implied);
    o->setProperty ("takes", button (takesButton, takesButton.label));
    o->setProperty ("copy", button (copyButton, copyButton.label));
    o->setProperty ("automation", button (autoButton, {}));
    o->setProperty ("chooser", button (takeChooser, takeChooser.label));
    o->setProperty ("open", button (openButton, {}));

    auto* l = new DynamicObject();
    l->setProperty ("visible", fader.isVisible());
    l->setProperty ("enabled", fader.isEnabled());
    l->setProperty ("value", fader.value());
    l->setProperty ("text", fader.valueText());
    l->setProperty ("showValue", fader.showValue);
    l->setProperty ("automated", fader.automated);
    l->setProperty ("rect", rect (fader.getBounds()));
    l->setProperty ("fader", rect (fader.faderBounds() + fader.getPosition()));
    l->setProperty ("valueRect", rect (fader.valueBounds() + fader.getPosition()));
    o->setProperty ("level", var (l));
    return var (o);
}

namespace
{
/** The effect plugins to choose from, numbered from `first`: the installed ones, then the ones that come with macOS. */
PopupMenu effectChoicesMenu (const Array<PluginDescription>& choices, int first)
{
    PopupMenu add, apple;

    for (int i = 0; i < choices.size(); ++i)
    {
        const auto& choice = choices.getReference (i);

        if (choice.pluginFormatName == "AudioUnit" && choice.manufacturerName == "Apple")
            apple.addItem (first + i, choice.name.startsWith ("AU") ? choice.name.substring (2) : choice.name);
        else
            add.addItem (first + i, choice.name + (choice.manufacturerName.isNotEmpty() ? "  -  " + choice.manufacturerName : String()));
    }

    if (apple.getNumItems() > 0)
    {
        add.addSeparator();
        add.addSubMenu ("Built into macOS", apple);
    }

    if (choices.isEmpty())
        add.addItem (-1, "No effect plugins are installed", false);

    return add;
}

void addChosenEffect (Arrange& a, const ValueTree& track, const PluginDescription& choice)
{
    const auto id = (int) numberIn (track, ids::id);

    if (! a.daw.addEffect (id, choice))
        return a.say ("Effects can't be changed while recording or exporting");

    if (const auto all = a.project.effectsOf (track); a.showEffectInPanel != nullptr && ! all.isEmpty())
        a.showEffectInPanel (id, (int) numberIn (all.getLast(), ids::id));   // (the new one opens in the panel)
}
}

void showAddEffectMenu (Arrange& a, const ValueTree& track, Component* target)
{
    if (textIn (track, ids::kind) != "audio" || a.locked())
        return;

    const auto choices = a.daw.effectChoices();
    effectChoicesMenu (choices, 1).showMenuAsync (PopupMenu::Options().withTargetComponent (target), [&arrange = a, node = track, choices] (int result)
    {
        if (node.getParent().isValid() && isPositiveAndBelow (result - 1, choices.size()))
            addChosenEffect (arrange, node, choices.getReference (result - 1));
    });
}

void showEffectsMenu (Arrange& a, const ValueTree& track, Component* target)
{
    if (textIn (track, ids::kind) != "audio" || a.locked())
        return;

    // ids: 1.. add the n-th plugin of the list; then, for the k-th effect on the track, three in a row
    enum { firstChoice = 1, firstEffect = 100000, open = 0, onOff = 1, removeIt = 2, earlier = 3, later = 4, each = 5 };
    const auto choices = a.daw.effectChoices();
    const auto effects = a.project.effectsOf (track);
    PopupMenu menu;
    menu.addSectionHeader ("Effects on " + textIn (track, ids::name));

    for (int k = 0; k < effects.size(); ++k)
    {
        const auto& effect = effects.getReference (k);
        const auto status = a.daw.effectStatus ((int) numberIn (effect, ids::id));
        const auto off = flagIn (effect, ids::bypass);
        PopupMenu sub;
        sub.addItem (firstEffect + k * each + open, "Open...", status.isEmpty());
        sub.addItem (firstEffect + k * each + onOff, off ? "Turn on" : "Turn off");
        sub.addSeparator();
        sub.addItem (firstEffect + k * each + earlier, "Move earlier", k > 0);
        sub.addItem (firstEffect + k * each + later, "Move later", k < effects.size() - 1);
        sub.addSeparator();
        sub.addItem (firstEffect + k * each + removeIt, "Remove");
        menu.addSubMenu (String (k + 1) + ".  " + effectName (effect) + (status.isNotEmpty() ? "  (" + status + ")" : off ? String ("  (off)") : String()), sub,
                         true, nullptr, false, status.isEmpty() || a.showEffectInPanel != nullptr ? firstEffect + k * each + open : 0);   // (a click on its name opens it)
    }

    if (effects.isEmpty())
        menu.addItem (-1, "None yet: the track plays as it was recorded", false);

    menu.addSeparator();
    menu.addSubMenu ("Add effect", effectChoicesMenu (choices, firstChoice));

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target),
                        [&arrange = a, node = track, choices, effects] (int result)
    {
        if (! node.getParent().isValid() || result <= 0)
            return;

        if (result >= firstEffect)
        {
            const auto& effect = effects.getReference ((result - firstEffect) / each);
            const auto id = (int) numberIn (effect, ids::id);

            if (! effect.getParent().isValid())
                return;

            switch ((result - firstEffect) % each)
            {
                case open:      arrange.openEffect ((int) numberIn (node, ids::id), id); break;
                case onOff:     arrange.daw.setEffectBypassed (id, ! flagIn (effect, ids::bypass)); break;
                case earlier:   arrange.daw.moveEffect (id, -1); break;
                case later:     arrange.daw.moveEffect (id, 1); break;
                default:        arrange.daw.removeEffect (id); break;
            }
        }
        else if (isPositiveAndBelow (result - firstChoice, choices.size()))
        {
            addChosenEffect (arrange, node, choices.getReference (result - firstChoice));
        }
    });
}

void showRoutingMenu (Arrange& a, const ValueTree& track, Component* target)
{
    if (textIn (track, ids::kind) != "audio" || a.project.isBus (track) || a.locked())
        return;

    enum { firstOutput = 1, firstSend = 1000, sendLevels = 8 };
    static const double sendDb[sendLevels] = { 0.0, -3.0, -6.0, -9.0, -12.0, -18.0, -24.0, -30.0 };
    const auto buses = a.project.buses();
    const auto output = a.project.outputOf (track);
    const auto sends = a.project.sendsOf (track);
    PopupMenu menu;
    menu.addSectionHeader ("Output of " + textIn (track, ids::name));
    menu.addItem (firstOutput, a.project.masterTrack().isValid() ? "Main mix (through the master)" : "Main mix", true, ! output.isValid());

    for (int i = 0; i < buses.size(); ++i)
        menu.addItem (firstOutput + 1 + i, textIn (buses.getReference (i), ids::name), true, output == buses.getReference (i));

    menu.addSeparator();
    menu.addSectionHeader ("Sends");

    for (int i = 0; i < buses.size(); ++i)
    {
        const Project::Send* has = nullptr;

        for (const auto& send : sends)
            if (send.bus == buses.getReference (i))
                has = &send;

        PopupMenu levels;
        levels.addItem (firstSend + i * (sendLevels + 1), "Off", true, has == nullptr);

        for (int level = 0; level < sendLevels; ++level)
            levels.addItem (firstSend + i * (sendLevels + 1) + 1 + level, look::decibels (sendDb[level]), true,
                            has != nullptr && std::abs (has->gainDb - sendDb[level]) < 0.05);

        menu.addSubMenu (textIn (buses.getReference (i), ids::name) + (has != nullptr ? "  (" + look::decibels (has->gainDb) + ")" : String()), levels, true, nullptr, has != nullptr);
    }

    if (buses.isEmpty())
        menu.addItem (-1, "Add a bus with the Track button to play into one or send to one", false);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [&arrange = a, node = track, buses] (int result)
    {
        if (! node.getParent().isValid() || result <= 0)
            return;

        if (result >= firstSend)
        {
            const auto which = (result - firstSend) / (sendLevels + 1), level = (result - firstSend) % (sendLevels + 1);

            if (isPositiveAndBelow (which, buses.size()))
            {
                arrange.project.beginEdit (level == 0 ? "Remove send" : "Send");
                arrange.project.setSend (node, buses.getReference (which), level > 0 ? sendDb[level - 1] : 0.0, level > 0);
            }
        }
        else
        {
            arrange.project.beginEdit ("Output");
            arrange.project.setOutput (node, isPositiveAndBelow (result - firstOutput - 1, buses.size()) ? buses.getReference (result - firstOutput - 1) : ValueTree());
        }
    });
}

void TrackHeader::showEffectsMenu()
{
    if (hasEffects())
        studio::showEffectsMenu (a, track, this);
}

void TrackHeader::showMenu()
{
    enum { renameIt = 1, moveUp, moveDown, remove, effectsIt, inMixer, onStage, firstColour = 10, pluginOutsInUse = 500, firstPluginOut = 600,
           firstOutput = 1000, firstSend = 2000, sendLevels = 8 };
    static const double sendDb[sendLevels] = { 0.0, -3.0, -6.0, -9.0, -12.0, -18.0, -24.0, -30.0 };
    const auto index = a.project.tree.indexOf (track);
    PopupMenu colours;

    for (int i = 0; i < numElementsInArray (colourNames); ++i)
        colours.addItem (firstColour + i, colourNames[i], true, ownColourOf (track) == Colour::fromString (colourValues[i]));

    if (a.locked())
        return;

    const auto memberId = member() != nullptr ? member()->id : 0;
    PopupMenu menu;
    menu.addSectionHeader (textIn (track, ids::name));
    menu.addItem (renameIt, "Rename...");
    if (a.engine.studioColourBy == (int) ColourBy::own)
        menu.addSubMenu ("Colour", colours);
    else
        menu.addItem (-1, a.engine.studioColourBy == (int) ColourBy::instrument ? "Colour: by instrument (Studio settings)" : "Colour: by player (Studio settings)", false);
    menu.addSeparator();
    if (hasEffects())
        menu.addItem (effectsIt, "Effects...");

    if (list.onShowMixer != nullptr)
        menu.addItem (inMixer, "Show in the Song mixer");

    if (memberId != 0 && list.onOpenOnStage != nullptr)
        menu.addItem (onStage, "Open on the Stage");

    menu.addSeparator();

    // Where the track plays into, and what it sends to (see Project.h, buses). A bus or the master has neither.
    const auto buses = a.project.buses();
    const auto routable = textIn (track, ids::kind) == "audio" && ! a.project.isBus (track);

    if (routable)
    {
        const auto output = a.project.outputOf (track);
        const auto mainName = a.project.masterTrack().isValid() ? "Main mix (through the master)" : "Main mix";
        PopupMenu outputs;
        outputs.addItem (firstOutput, mainName, true, ! output.isValid());

        for (int i = 0; i < buses.size(); ++i)
            outputs.addItem (firstOutput + 1 + i, textIn (buses.getReference (i), ids::name), true, output == buses.getReference (i));

        if (buses.isEmpty())
            outputs.addItem (-1, "Add a bus with the Track button to play into one", false);

        menu.addSubMenu ("Output: " + (output.isValid() ? textIn (output, ids::name) : String ("main mix")), outputs);

        const auto sends = a.project.sendsOf (track);
        PopupMenu sendMenu;

        for (int i = 0; i < buses.size(); ++i)
        {
            const Project::Send* has = nullptr;

            for (const auto& send : sends)
                if (send.bus == buses.getReference (i))
                    has = &send;

            PopupMenu levels;
            levels.addItem (firstSend + i * (sendLevels + 1), "Off", true, has == nullptr);

            for (int level = 0; level < sendLevels; ++level)
                levels.addItem (firstSend + i * (sendLevels + 1) + 1 + level, look::decibels (sendDb[level]), true,
                                has != nullptr && std::abs (has->gainDb - sendDb[level]) < 0.05);

            sendMenu.addSubMenu (textIn (buses.getReference (i), ids::name) + (has != nullptr ? "  (" + look::decibels (has->gainDb) + ")" : String()), levels, true, nullptr, has != nullptr);
        }

        if (buses.isEmpty())
            sendMenu.addItem (-1, "Add a bus with the Track button to send to one", false);

        menu.addSubMenu (sends.isEmpty() ? String ("Sends") : "Sends (" + String (sends.size()) + ")", sendMenu);
        menu.addSeparator();
    }

    // A plugin with an output for each drum: tracks that record those outputs one by one (see Project.h, separate outputs).
    if (const auto pairs = a.daw.outputPairsOf (track); pairs > 1 && textIn (track, ids::kind) == "audio" && textIn (track, ids::source) != "dry"
                                                         && a.project.pluginOutOf (track) == 0 && ! a.project.isBus (track))
    {
        const auto inUse = a.daw.outputsInUse (track);
        std::set<int> there;

        for (const auto& other : a.project.outputTracksFor (textIn (track, ids::member)))
            if (a.project.folderOf (other) == a.project.folderOf (track))
                there.insert (a.project.pluginOutOf (other) - 1);

        PopupMenu separate;
        separate.addItem (pluginOutsInUse, inUse.size() > 1 ? "Add a track for each output in use (" + String (inUse.size()) + ")"
                                                              : String ("Add a track for each output in use"), inUse.size() > 1 && ! a.daw.isRecording());

        if (inUse.size() <= 1)
            separate.addItem (-1, "Everything comes out of one output: send the drums to", false),
            separate.addItem (-1, "outputs of their own in the plugin's mixer, then play", false);

        separate.addSeparator();

        for (int pair = 0; pair < pairs; ++pair)
            separate.addItem (firstPluginOut + pair, "Out " + String (pair * 2 + 1) + "/" + String (pair * 2 + 2) + (inUse.contains (pair) ? "   (in use)" : ""),
                              there.count (pair) == 0 && ! a.daw.isRecording(), there.count (pair) != 0);

        menu.addSubMenu ("Separate outputs", separate);
        menu.addSeparator();
    }

    // a Parts folder (U5): Mix them like other tracks, or Leave each player's part out again, with the flask
    const auto partsImport = isPartsFolder() ? (int) importInside().getProperty (ids::id) : 0;

    if (partsImport != 0)
    {
        const auto inForce = a.project.partsInForce (importInside());
        PopupMenu::Item item (inForce ? "Mix them like other tracks" : "Leave each player's part out again");
        item.setID (inForce ? 900 : 901);
        auto flask = std::make_unique<DrawablePath>();
        flask->setPath (icons::flask());
        flask->setFill (pt::text3);
        item.setImage (std::move (flask));
        menu.addItem (std::move (item));
        menu.addSeparator();
    }

    menu.addItem (moveUp, "Move up", index > 0);
    menu.addItem (moveDown, "Move down", index >= 0 && index < a.project.numTracks() - 1);
    menu.addSeparator();
    menu.addItem (remove, isFolder() ? "Delete folder..." : "Delete track", ! isMaster());

    // The headers are rebuilt whenever the list of tracks changes, so this one may be gone by the time the menu
    // answers. The answer works on the track, not on the header; only Rename needs the header, and checks for it.
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this),
                        [safe = SafePointer<TrackHeader> (this), &arrange = a, &owner = list, node = track, index, buses, memberId, partsImport] (int result)
    {
        if (! node.getParent().isValid())
            return;   // the track itself has gone

        if (result == 900 || result == 901)
        {
            if (! (result == 900 ? arrange.daw.mixPartsLikeOtherTracks (partsImport) : arrange.daw.leavePartsOutAgain (partsImport)))
                arrange.say (arrange.daw.message());

            return;
        }

        if (result >= firstSend)
        {
            const auto which = (result - firstSend) / (sendLevels + 1), level = (result - firstSend) % (sendLevels + 1);

            if (isPositiveAndBelow (which, buses.size()))
            {
                arrange.project.beginEdit (level == 0 ? "Remove send" : "Send");
                arrange.project.setSend (node, buses.getReference (which), level > 0 ? sendDb[level - 1] : 0.0, level > 0);
            }

            return;
        }

        if (result >= firstOutput)
        {
            arrange.project.beginEdit ("Output");
            arrange.project.setOutput (node, isPositiveAndBelow (result - firstOutput - 1, buses.size()) ? buses.getReference (result - firstOutput - 1) : ValueTree());
            return;
        }

        if (result == pluginOutsInUse)   { arrange.daw.addOutputTracks (node, arrange.daw.outputsInUse (node)); return; }
        if (result >= firstPluginOut)    { arrange.daw.addOutputTracks (node, { result - firstPluginOut }); return; }

        if (result == renameIt)
        {
            if (safe != nullptr)
                safe->rename();
        }
        else if (result == effectsIt)
        {
            if (owner.onShowEffects != nullptr)
                owner.onShowEffects ((int) numberIn (node, ids::id));
            else if (safe != nullptr)
                safe->showEffectsMenu();
        }
        else if (result == inMixer)
        {
            if (owner.onShowMixer != nullptr)
                owner.onShowMixer();
        }
        else if (result == onStage)
        {
            if (owner.onOpenOnStage != nullptr)
                owner.onOpenOnStage (memberId);
        }
        else if (result == moveUp || result == moveDown)
        {
            arrange.project.beginEdit ("Move track");
            arrange.project.moveTrack (node, index + (result == moveUp ? -1 : 1));
        }
        else if (result == remove)
        {
            if (textIn (node, ids::kind) != "folder")
            {
                arrange.project.beginEdit ("Delete track");
                arrange.project.removeTrack (node);
                return;
            }

            // A folder goes with everything in it, so it is asked about first.
            const auto inside = arrange.project.tracksIn (node);
            auto clips = 0;

            for (const auto& t : inside)
                for (const auto& c : t)
                    clips += c.hasType (ids::CLIP) ? 1 : 0;

            const auto name = textIn (node, ids::name);
            const auto go = [&arrange, node]
            {
                if (! node.getParent().isValid() || arrange.daw.isRecording())
                    return;

                arrange.project.beginEdit ("Delete folder");
                arrange.project.removeFolder (node);
            };

            String text = inside.isEmpty() ? String ("The folder is empty.")
                                           : "Its " + String (inside.size()) + (inside.size() == 1 ? " track goes" : " tracks go") + " with it"
                                               + (clips > 0 ? ", and everything recorded on " + String (inside.size() == 1 ? "it" : "them") : String()) + ".";

            if (arrange.daw.bandFolder (false) == node && ! arrange.project.bandTakes().isEmpty())
                text << " This is where the band's takes are kept: they will be gone from the list of takes too.";

            text << " One undo puts everything back.";

            if (arrange.daw.isRecording())
                arrange.say ("Stop the recording before deleting a folder");
            else if (arrange.askConfirm != nullptr)
                arrange.askConfirm ("Delete the folder \"" + name + "\"?", text, "Delete folder", go);
            else
                go();
        }
        else if (result >= firstColour)
        {
            // every track of the same player changes colour together
            const auto uid = textIn (node, ids::member);
            arrange.project.beginEdit ("Track colour");

            for (const auto& other : arrange.project.tree)
                if (other.hasType (ids::TRACK) && (other == node || (uid.isNotEmpty() && textIn (other, ids::member) == uid)))
                    arrange.project.set (other, ids::colour, String (colourValues[result - firstColour]));
        }
    });
}

//==============================================================================
HeaderList::HeaderList (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
}

void HeaderList::paint (Graphics& g)
{
    g.fillAll (pt::bg2);
}

void HeaderList::paintOverChildren (Graphics& g)
{
    // the pinned master's top edge: a line and a shade, so the rows scroll under it
    if (master != nullptr && master->isVisible())
    {
        g.setColour (pt::bg0);
        g.fillRect (0, master->getY() - 1, getWidth(), 1);
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, (float) master->getY() - 6.0f,
                                           Colours::black.withAlpha (0.25f), 0.0f, (float) master->getY(), false));
        g.fillRect (0, master->getY() - 6, getWidth(), 5);
    }

    if (a.dropLine < 0)
        return;

    const auto& rows = a.rows();
    const auto y = (a.dropLine < (int) rows.size() ? rows[(size_t) a.dropLine].y : a.contentHeight()) - a.scrollY;

    // (indented when the track would land inside a folder)
    auto inside = a.dropLine < (int) rows.size() && rows[(size_t) a.dropLine].depth > 0;

    if (! inside && a.dropInto && a.dropLine > 0 && a.dropLine <= (int) rows.size())
        inside = rows[(size_t) a.dropLine - 1].depth > 0 || (rows[(size_t) a.dropLine - 1].folder && rows[(size_t) a.dropLine - 1].open);

    g.setColour (pt::text1);
    g.fillRect (inside ? look::stage4::folderIndent : 0, y - 1, getWidth() - (inside ? look::stage4::folderIndent : 0), 3);
}

void HeaderList::rebuild()
{
    const auto& rows = a.rows();
    auto same = headers.size() == (int) rows.size();

    for (int i = 0; same && i < headers.size(); ++i)
        same = headers[i]->track == rows[(size_t) i].node;

    if (! same)
    {
        headers.clear();

        for (const auto& row : rows)
            addAndMakeVisible (headers.add (new TrackHeader (a, *this, row.node)));
    }

    const auto* m = a.masterRow();

    if (m == nullptr)
        master.reset();
    else if (master == nullptr || master->track != m->node)
    {
        master = std::make_unique<TrackHeader> (a, *this, m->node);
        addAndMakeVisible (*master);
    }

    refresh();
    layOut();
}

void HeaderList::refresh()
{
    for (auto* header : headers)
        header->refresh();

    if (master != nullptr)
        master->refresh();
}

int HeaderList::masterHeight() const
{
    if (const auto* m = const_cast<Arrange&> (a).masterRow())
        return m->height;

    return 0;
}

void HeaderList::layOut()
{
    const auto& rows = a.rows();

    for (int i = 0; i < headers.size() && i < (int) rows.size(); ++i)
    {
        const auto& row = rows[(size_t) i];
        headers[i]->mainHeight = row.laneHeight;
        headers[i]->indent = row.depth * look::stage4::folderIndent;   // the name stands in; the stripe stays at the edge
        headers[i]->setBounds (0, row.y - a.scrollY, getWidth(), row.height);
        headers[i]->resized();
    }

    if (master != nullptr)
    {
        const auto h = masterHeight();
        master->mainHeight = h;
        master->setBounds (0, getHeight() - h, getWidth(), h);
        master->resized();
        master->toFront (false);
    }

    repaint();
}

void HeaderList::tick()
{
    for (auto* header : headers)
        if (header->getBottom() > 0 && header->getY() < getHeight())
            header->tick();

    if (master != nullptr)
        master->tick();
}

void HeaderList::clearClips()
{
    for (auto* header : headers)
        header->clearClip();

    if (master != nullptr)
        master->clearClip();
}

void HeaderList::setChosen (int trackId)
{
    if (std::exchange (chosenTrack, trackId) != trackId)
        repaint(), refresh();
}

var HeaderList::describe() const
{
    Array<var> all;

    for (auto* header : headers)
        all.add (header->describe());

    auto* o = new DynamicObject();
    o->setProperty ("headers", all);
    o->setProperty ("master", master != nullptr ? master->describe() : var());
    o->setProperty ("width", getWidth());
    o->setProperty ("chosen", chosenTrack);
    return var (o);
}

void HeaderList::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (onWheel != nullptr)
        onWheel (e, wheel);
}
}
