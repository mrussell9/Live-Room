#include "StudioMixer.h"
#include "TrackHeader.h"

namespace studio
{
namespace
{
constexpr int stripWidth = 92, titleHeight = 26;
}

//==============================================================================
/** An upright fader: drag up and down, double-click for 0 dB. */
class MixerPane::Fader final : public Component,
                               public SettableTooltipClient
{
public:
    Fader()   { setWantsKeyboardFocus (false); }

    double value = 0.0;
    bool automated = false;
    std::function<void()> onDragStart, onDrag;

    void setValue (double v)
    {
        v = jlimit (low, high, v);

        if (! approximatelyEqual (v, value))
        {
            value = v;
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        const auto slot = area.withSizeKeepingCentre (4.0f, area.getHeight() - 16.0f);
        const auto y = slot.getBottom() - slot.getHeight() * (float) proportion (value);
        const auto over = isMouseOverOrDragging();

        g.setColour (ui::well);
        g.fillRoundedRectangle (slot, 2.0f);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (slot.expanded (0.5f), 2.5f, 1.0f);

        // where 0 dB is
        const auto zero = slot.getBottom() - slot.getHeight() * (float) proportion (0.0);
        g.setColour (ui::line.brighter (0.5f));
        g.fillRect (slot.getCentreX() - 7.0f, zero - 0.5f, 14.0f, 1.0f);

        g.setColour (ui::dimText.brighter (over ? 0.5f : 0.2f));
        g.fillRoundedRectangle (slot.getX(), y, slot.getWidth(), slot.getBottom() - y, 2.0f);

        const Rectangle<float> cap (area.getCentreX() - 11.0f, y - 7.0f, 22.0f, 14.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cap.expanded (1.0f), 3.0f);
        g.setColour (automated ? ui::sel : over ? Colours::white : ui::text);
        g.fillRoundedRectangle (cap, 2.5f);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRect (cap.getX() + 3.0f, cap.getCentreY() - 0.5f, cap.getWidth() - 6.0f, 1.0f);
    }

    void mouseDown (const MouseEvent&) override
    {
        valueAtDown = value;
        dragging = false;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (! isEnabled())
            return;

        if (! dragging)
        {
            dragging = true;

            if (onDragStart != nullptr)
                onDragStart();
        }

        const auto travel = jmax (20.0, (double) getHeight() - 16.0) * (e.mods.isShiftDown() ? 4.0 : 1.0);   // (shift: finer)
        setValue (valueFor (jlimit (0.0, 1.0, proportion (valueAtDown) - (double) e.getDistanceFromDragStartY() / travel)));

        if (onDrag != nullptr)
            onDrag();
    }

    void mouseDoubleClick (const MouseEvent&) override
    {
        if (! isEnabled())
            return;

        if (onDragStart != nullptr)
            onDragStart();

        setValue (0.0);

        if (onDrag != nullptr)
            onDrag();
    }

private:
    // (the upper part of the range has more room, like the headers' volume sliders)
    double proportion (double v) const   { return std::pow (jlimit (0.0, 1.0, (v - low) / (high - low)), skew); }
    double valueFor (double p) const     { return low + (high - low) * std::pow (p, 1.0 / skew); }

    const double low = -60.0, high = 6.0, skew = 2.0;
    double valueAtDown = 0.0;
    bool dragging = false;
};

//==============================================================================
class MixerPane::Strip final : public Component
{
public:
    Strip (Arrange& arrange, const ValueTree& t)  : a (arrange), track (t)
    {
        for (auto* b : { &muteButton, &soloButton })
        {
            addAndMakeVisible (b);
            b->label = b->getName();
            b->outlined = true;
        }

        muteButton.lit = look::mutedLit;
        soloButton.lit = ui::solo;
        soloButton.litText = ui::textOnLit;
        muteButton.litText = Colours::white;
        muteButton.setTooltip ("Mute this track");
        soloButton.setTooltip ("Solo: hear only the soloed tracks");
        muteButton.onClick = [this] { set (ids::mute, ! flagIn (track, ids::mute), "Mute track"); };
        soloButton.onClick = [this] { set (ids::solo, ! flagIn (track, ids::solo), "Solo track"); };

        addAndMakeVisible (fader);
        fader.setTooltip ("Track volume (double-click for 0 dB, shift to move finely)");
        fader.onDragStart = [this] { a.project.beginEdit ("Track volume"); };
        fader.onDrag = [this] { a.project.set (track, ids::gainDb, fader.value); a.say ("Volume " + look::decibels (fader.value)); repaint (readoutArea); };

        addAndMakeVisible (pan);
        pan.setTooltip ("Pan (double-click for the middle)");
        pan.onDragStart = [this] { a.project.beginEdit ("Track pan"); };
        pan.onDrag = [this] { a.project.set (track, ids::pan, pan.value); a.say ("Pan " + look::panText (pan.value)); };

        refresh();
    }

    ValueTree track;

    bool isAudio() const   { return textIn (track, ids::kind) == "audio"; }
    bool isBus() const     { return a.project.isBus (track); }

    void refresh()
    {
        const auto locked = a.locked (false);
        muteButton.setToggleState (flagIn (track, ids::mute), dontSendNotification);
        soloButton.setToggleState (flagIn (track, ids::solo), dontSendNotification);

        if (! fader.isMouseButtonDown())   fader.setValue ((double) track.getProperty (ids::gainDb, 0.0));
        if (! pan.isMouseButtonDown())     pan.setValue ((double) track.getProperty (ids::pan, 0.0));

        for (auto* c : std::initializer_list<Component*> { &fader, &pan })
            c->setEnabled (! locked);

        repaint();
    }

    void tick()
    {
        const auto level = a.levelOf ((int) numberIn (track, ids::id));

        if (std::abs (meterPosition (level) - meterPosition (shownLevel)) > 0.004f)
            repaint (meterArea);

        const auto position = a.daw.position();

        for (const auto isPan : { false, true })
        {
            const auto automatedNow = a.hasAutomation (track, isPan);
            auto& flag = isPan ? pan.automated : fader.automated;

            if (flag != automatedNow)
            {
                flag = automatedNow;
                (isPan ? (Component&) pan : (Component&) fader).repaint();
            }

            if (automatedNow)
            {
                if (isPan)   pan.setValue (a.automatedValue (track, true, position));
                else         fader.setValue (a.automatedValue (track, false, position));
            }
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (6, 0);
        area.removeFromTop (titleHeight);
        effectsArea = area.removeFromTop (58);
        { auto routing = area.removeFromTop (34); routingArea = isAudio() && ! isBus() ? routing : Rectangle<int>(); }
        area.removeFromTop (4);
        pan.setBounds (area.removeFromTop (18));
        auto buttons = area.removeFromBottom (24);
        muteButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2, 1));
        soloButton.setBounds (buttons.reduced (2, 1));
        readoutArea = area.removeFromBottom (16);
        meterArea = area.removeFromRight (8).reduced (0, 8);
        fader.setBounds (area);
    }

    void paint (Graphics& g) override
    {
        const auto colour = look::colourOf (track);
        const auto muted = flagIn (track, ids::mute);
        g.setColour (ui::card.darker (0.25f));
        g.fillRect (getLocalBounds());
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRect (getWidth() - 1, 0, 1, getHeight());
        g.setColour (colour.withMultipliedAlpha (muted ? 0.5f : 1.0f));
        g.fillRect (0, 0, getWidth() - 1, 3);

        g.setColour (ui::text.withAlpha (muted ? 0.55f : 1.0f));
        g.setFont (ui::strong());
        g.drawText (textIn (track, ids::name), Rectangle<int> (6, 5, getWidth() - 13, 18), Justification::centredLeft, true);

        // its effects, in order; a click anywhere on them opens the menu
        if (isAudio())
        {
            const auto effects = a.project.effectsOf (track);
            look::drawCaption (g, effects.isEmpty() ? "FX  +" : "FX", effectsArea.withHeight (12));
            g.setFont (ui::small());
            auto y = effectsArea.getY() + 13;

            for (int i = 0; i < effects.size() && i < 3; ++i, y += 14)
            {
                const auto off = flagIn (effects.getReference (i), ids::bypass);
                auto name = effectName (effects.getReference (i));

                if (i == 2 && effects.size() > 3)
                    name = "+" + String (effects.size() - 2) + " more";
                else if (name.startsWith ("AU"))
                    name = name.substring (2);

                g.setColour (off ? ui::dimText.withAlpha (0.6f) : ui::text.withAlpha (0.85f));
                g.drawText (name, effectsArea.withY (y).withHeight (14), Justification::centredLeft, true);
            }
        }
        else
        {
            look::drawCaption (g, textIn (track, ids::kind) == "midi" ? "MIDI" : "", effectsArea.withHeight (12));
        }

        // where it plays into, and what it sends to
        if (! routingArea.isEmpty())
        {
            const auto output = a.project.outputOf (track);
            const auto sends = a.project.sendsOf (track);
            g.setFont (ui::small());
            g.setColour (output.isValid() ? ui::sel : ui::dimText.brighter (0.2f));
            g.drawText (String::fromUTF8 ("\xe2\x86\x92 ") + (output.isValid() ? textIn (output, ids::name) : String ("Main mix")),
                        routingArea.withHeight (15), Justification::centredLeft, true);
            g.setColour (sends.isEmpty() ? ui::dimText.withAlpha (0.7f) : ui::text.withAlpha (0.85f));
            g.drawText (sends.isEmpty() ? String ("no sends")
                        : sends.size() == 1 ? "send " + textIn (sends.getReference (0).bus, ids::name) : String (sends.size()) + " sends",
                        routingArea.withTrimmedTop (15), Justification::centredLeft, true);
        }

        g.setColour (ui::dimText.brighter (0.3f));
        g.setFont (ui::small());
        g.drawText (look::decibels (fader.value), readoutArea, Justification::centred, false);

        // the meter
        shownLevel = a.levelOf ((int) numberIn (track, ids::id));
        const auto bar = meterArea.toFloat().withSizeKeepingCentre (5.0f, (float) meterArea.getHeight());
        const auto level = meterPosition (shownLevel);
        g.setColour (ui::well);
        g.fillRect (bar);

        const auto zone = [&] (float from, float to, Colour c)
        {
            to = jmin (to, level);

            if (to > from)
            {
                g.setColour (c);
                g.fillRect (bar.withTop (bar.getBottom() - bar.getHeight() * to).withBottom (bar.getBottom() - bar.getHeight() * from));
            }
        };

        zone (0.0f, 0.8f, ui::meterLo);
        zone (0.8f, 0.95f, ui::meterMid);
        zone (0.95f, 1.0f, ui::meterHi);
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (effectsArea.contains (e.getPosition()) && isAudio())
        {
            // an effect's name opens it in the panel; the rest of the box, and a right-click, the menu
            const auto effects = a.project.effectsOf (track);
            const auto row = (e.y - effectsArea.getY() - 13) / 14;
            const auto onName = e.y >= effectsArea.getY() + 13 && row < jmin (3, effects.size()) && ! (row == 2 && effects.size() > 3);

            if (onName && a.showEffectInPanel != nullptr && ! e.mods.isPopupMenu())
                a.showEffectInPanel ((int) numberIn (track, ids::id), (int) numberIn (effects.getReference (row), ids::id));
            else
                showEffectsMenu (a, track, this);
        }
        else if (routingArea.contains (e.getPosition()))
            showRoutingMenu (a, track, this);
    }

private:
    void set (const Identifier& property, const var& value, const String& what)
    {
        a.project.beginEdit (what);
        a.project.set (track, property, value);
    }

    Arrange& a;
    IconButton muteButton { "M", {} }, soloButton { "S", {} };
    Fader fader;
    MiniSlider pan { -1.0, 1.0, 0.0, true };
    Rectangle<int> effectsArea, routingArea, meterArea, readoutArea;
    float shownLevel = -1.0f;
};

//==============================================================================
MixerPane::MixerPane (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&strips, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (look::scrollBarSize);
    addAndMakeVisible (closeButton);
    closeButton.iconSize = 11.0f;
    closeButton.quiet = true;
    closeButton.onClick = [this] { if (onClose != nullptr) onClose(); };
    rebuild();
}

MixerPane::~MixerPane() = default;

void MixerPane::paint (Graphics& g)
{
    g.fillAll (ui::card.darker (0.45f));
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRect (0, 0, getWidth(), 1);
    look::drawCaption (g, "Song mixer", { 14, 1, 200, titleHeight - 4 });

    if (list.isEmpty())
    {
        g.setColour (ui::dimText);
        g.setFont (ui::body());
        g.drawText ("Tracks appear here as channel strips once the song has some.", getLocalBounds(), Justification::centred);
    }
}

void MixerPane::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (titleHeight - 2);
    closeButton.setBounds (top.removeFromRight (30).withSizeKeepingCentre (22, 20));
    viewport.setBounds (area);
    const auto height = jmax (120, area.getHeight() - (list.size() * stripWidth > area.getWidth() ? look::scrollBarSize : 0));
    strips.setSize (jmax (1, list.size() * stripWidth), height);

    for (int i = 0; i < list.size(); ++i)
        list[i]->setBounds (i * stripWidth, 0, stripWidth, height);
}

void MixerPane::rebuild()
{
    // The tracks in the order they stand, then the buses, then the master: the way the sound runs.
    Array<ValueTree> order;

    for (const auto pass : { 0, 1, 2 })
        for (const auto& track : a.project.tree)
            if (track.hasType (ids::TRACK) && textIn (track, ids::kind) != "folder"
                  && (a.project.isMaster (track) ? 2 : a.project.isBus (track) ? 1 : 0) == pass)
                order.add (track);

    Array<int> ids_;

    for (const auto& track : order)
        ids_.add ((int) numberIn (track, ids::id));

    if (ids_ != shownIds)
    {
        shownIds = ids_;
        list.clear();

        for (const auto& track : order)
            strips.addAndMakeVisible (list.add (new Strip (a, track)));

        resized();
        repaint();
    }
}

void MixerPane::refresh()
{
    rebuild();

    for (auto* strip : list)
        strip->refresh();
}

void MixerPane::tick()
{
    for (auto* strip : list)
        strip->tick();
}
}
