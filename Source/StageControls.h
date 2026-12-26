#pragma once

#include "StageLook.h"
#include "ChannelStrip.h"

/*  THE PLAYER-TAB STAGE'S CONTROLS (Design/10-player-tabs.md section 3.2): a knob, a switch, a button and a link in the
    look of StageLook.h. Each knows nothing of the engine: its owner sets the value and is told through the callbacks.
    Message thread only. */
namespace pt
{
/** A component whose hover help (ui::setHelp's sentence, or what its owner sets as the pointer moves) is also its floating
    tooltip (Design/10 Revision E: help in hover tips, never on the page). */
class Tipped : public Component, public TooltipClient
{
public:
    String getTooltip() override   { return getProperties()[ui::helpTextId].toString(); }

    /** Sets the name and sentence the help line and the tooltip show (empty: the parent's, going up). */
    void setTip (const String& name, const String& text)
    {
        if (getProperties()[ui::helpNameId].toString() != name)   getProperties().set (ui::helpNameId, name);
        if (getProperties()[ui::helpTextId].toString() != text)   getProperties().set (ui::helpTextId, text);
    }
};

/** A knob in dB: drag up and down (Shift: fine), double-click for its rest value, the wheel for half-dB steps, a click on
    the read-out to type one. The value arc runs from `zeroDb`. Its label is drawn above, the value below, when asked. */
class Knob final : public Tipped
{
public:
    Knob()   { setRepaintsOnMouseActivity (true); setWantsKeyboardFocus (false); }

    float lowest = -60.0f, highest = 12.0f, zeroDb = -60.0f, restDb = 0.0f, value = 0.0f;
    bool showValue = true;           // the dB under the knob
    bool valueRight = false;         // ...or at its left (the page row's In the Main mix)
    String labelText;                // drawn above (empty: none)
    std::function<void (float)> onChange;
    float maxStep = 0.0f;            // (More me: at most this much a move; 0: any)

    float positionOf (float db) const   { return (jlimit (lowest, highest, db) - lowest) / (highest - lowest); }

    Rectangle<float> knobArea() const
    {
        auto r = getLocalBounds().toFloat();

        if (labelText.isNotEmpty() && ! valueRight) r.removeFromTop (20.0f);
        if (showValue && ! valueRight)              r.removeFromBottom (24.0f);
        if (valueRight)                             r = r.removeFromRight (r.getHeight());

        return r.reduced (2.0f);
    }

    void setValue (float db)   { if (! dragging && ! approximatelyEqual (db, value)) { value = db; repaint(); } }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds();
        const auto enabled = isEnabled();

        if (valueRight)
        {
            const auto k = r.removeFromRight (r.getHeight());
            drawKnob (g, k.toFloat().reduced (2.0f), positionOf (value), positionOf (zeroDb), enabled, isMouseOver());
            r.removeFromRight (8);
            auto top = r.removeFromTop (r.getHeight() / 2);
            drawLabel (g, labelText, top.withTrimmedTop (2), enabled ? text1 : textOff, Justification::bottomRight);
            drawValue (g, ChannelStrip::decibels (value, false), "dB", r.withTrimmedBottom (2), Justification::right);
            return;
        }

        if (labelText.isNotEmpty())
            drawLabel (g, labelText, r.removeFromTop (20), enabled ? text1 : textOff, Justification::centred);

        const auto valueRow = showValue ? r.removeFromBottom (24) : Rectangle<int>();
        drawKnob (g, r.toFloat().reduced (2.0f), positionOf (value), positionOf (zeroDb), enabled, isMouseOver());

        if (showValue)
            drawValue (g, (value > 0.05f ? "+" : "") + ChannelStrip::decibels (value, false), "dB", valueRow, Justification::centred,
                       getHeight() > 120 ? big() : pt::numbers (14.0f, ui::Weight::medium), enabled ? text1 : textOff);
    }

    void mouseDown (const MouseEvent&) override   { atDown = value; travelled = 0.0f; dragging = false; }

    void mouseDrag (const MouseEvent& e) override
    {
        if (! isEnabled())
            return;

        dragging = true;
        const auto range = highest - lowest;
        const auto amount = (float) -e.getDistanceFromDragStartY() / 180.0f * range * (e.mods.isShiftDown() ? 0.1f : 1.0f);
        auto target = std::round ((atDown + amount) * 10.0f) / 10.0f;

        if (maxStep > 0.0f)
            target = jlimit (value - maxStep, value + maxStep, target);

        move (jlimit (lowest, highest, target));
    }

    void mouseUp (const MouseEvent& e) override
    {
        const auto was = std::exchange (dragging, false);

        if (! was && isEnabled() && showValue && e.getNumberOfClicks() == 1 && ! knobArea().contains (e.position))
            typeValue();
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (isEnabled() && knobArea().contains (e.position))
            move (restDb);
    }

    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
    {
        if (isEnabled() && std::abs (w.deltaY) > 0.0f)
            move (jlimit (lowest, highest, value + (w.deltaY > 0 ? 0.5f : -0.5f)));
    }

    void turnTo (float db)   { move (jlimit (lowest, highest, db)); }   // as a drag that ends there (a test copy)

    void typeValue()
    {
        editor = std::make_unique<TextEditor>();
        editor->setFont (pt::numbers (14.0f, ui::Weight::medium));
        editor->setJustification (Justification::centred);
        editor->setColour (TextEditor::backgroundColourId, bg0);
        editor->setColour (TextEditor::textColourId, text1);
        editor->setColour (TextEditor::outlineColourId, text1);
        editor->setColour (TextEditor::focusedOutlineColourId, text1);
        editor->setText (ChannelStrip::decibels (value, false), false);
        editor->setBounds (valueRight ? getLocalBounds().withTrimmedRight (getHeight() + 8).removeFromBottom (getHeight() / 2)
                                      : getLocalBounds().removeFromBottom (24).withSizeKeepingCentre (80, 22));
        addAndMakeVisible (*editor);
        editor->selectAll();
        editor->grabKeyboardFocus();

        const auto finish = [safe = SafePointer<Knob> (this)] (bool keep)
        {
            MessageManager::callAsync ([safe, keep]
            {
                if (safe == nullptr || safe->editor == nullptr)
                    return;

                const auto text = safe->editor->getText();
                safe->editor.reset();
                float db = 0.0f;

                if (keep && ChannelStrip::parseDecibels (text, db))
                    safe->move (jlimit (safe->lowest, safe->highest, db));
            });
        };

        editor->onReturnKey = [finish] { finish (true); };
        editor->onFocusLost = [finish] { finish (true); };
        editor->onEscapeKey = [finish] { finish (false); };
    }

private:
    void move (float db)
    {
        if (approximatelyEqual (db, value))
            return;

        value = db;
        repaint();

        if (onChange != nullptr)
            onChange (db);
    }

    float atDown = 0.0f, travelled = 0.0f;
    bool dragging = false;
    std::unique_ptr<TextEditor> editor;
};

/** A switch: the white-outline pill, and words beside it (or a label above it). */
class Switch final : public Tipped
{
public:
    Switch()   { setRepaintsOnMouseActivity (true); setWantsKeyboardFocus (false); }

    bool on = false;
    Colour onColour = text1;
    String text;                     // beside the pill, at its right
    String labelText;                // above the pill (then no text beside)
    std::function<void()> onClick;

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds();
        const auto enabled = isEnabled();

        if (labelText.isNotEmpty())
        {
            drawLabel (g, labelText, r.removeFromTop (r.getHeight() / 2), enabled ? text1 : textOff, Justification::centredBottom);
            drawToggle (g, r.toFloat().withTrimmedTop (4.0f).removeFromTop (20.0f), on, onColour, enabled);
            return;
        }

        drawToggle (g, r.removeFromLeft (36).toFloat(), on, onColour, enabled);
        r.removeFromLeft (8);
        g.setColour (enabled ? (isMouseOver() ? text1 : text1) : textOff);
        g.setFont (body().boldened());
        g.drawText (text, r, Justification::centredLeft, true);
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
            onClick();
    }
};

/** A button: uppercase words, outlined or bare, or lit (filled white). */
class Button final : public Tipped
{
public:
    Button (const String& t = {}, bool outline = true)  : text (t), outlined (outline)   { setRepaintsOnMouseActivity (true); setWantsKeyboardFocus (false); }

    String text;
    bool outlined = true, lit = false, upper = true;
    Colour colour = text1;
    std::optional<Icon> icon;
    std::function<void()> onClick;

    int idealWidth() const   { return width (label(), upper ? text.toUpperCase() : text) + (icon ? 26 : 0) + (outlined || lit ? 28 : 12); }

    void paint (Graphics& g) override
    {
        const auto enabled = isEnabled();
        auto r = getLocalBounds();

        if (! icon)
        {
            drawButton (g, r, upper ? text : text, enabled, isMouseOver(), outlined, lit, colour);
            return;
        }

        const auto box = r.toFloat().reduced (0.5f);

        if (outlined || isMouseOver())
        {
            g.setColour (isMouseOver() && enabled ? bg5 : bg4);
            g.fillRoundedRectangle (box, cornerControl);
        }

        if (outlined)
        {
            g.setColour (line2);
            g.drawRoundedRectangle (box, cornerControl, 1.0f);
        }

        const auto words = upper ? text.toUpperCase() : text;
        const auto w = 18 + (words.isNotEmpty() ? 8 + width (label(), words) : 0);
        auto inner = r.withSizeKeepingCentre (jmin (w, r.getWidth()), r.getHeight());
        drawIcon (g, *icon, inner.removeFromLeft (18).toFloat().withSizeKeepingCentre (16.0f, 16.0f), enabled ? colour : textOff);

        if (words.isNotEmpty())
        {
            inner.removeFromLeft (8);
            g.setColour (enabled ? colour : textOff);
            g.setFont (label());
            g.drawText (words, inner, Justification::centredLeft, false);
        }
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
            onClick();
    }
};

/** A field-like menu button: a dark rounded field with the value and a chevron. */
class MenuField final : public Tipped
{
public:
    MenuField()   { setRepaintsOnMouseActivity (true); setWantsKeyboardFocus (false); }

    String text, unit;
    std::optional<Icon> icon;
    Colour textColour = text1;
    std::function<void()> onClick;

    void paint (Graphics& g) override
    {
        const auto enabled = isEnabled();
        const auto box = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (isMouseOver() && enabled ? bg5 : bg4);
        g.fillRoundedRectangle (box, cornerControl);
        auto r = getLocalBounds().reduced (12, 0);
        drawIcon (g, Icon::chevronDown, r.removeFromRight (14).toFloat().withSizeKeepingCentre (14.0f, 14.0f), enabled ? text2 : textOff, 1.5f);
        r.removeFromRight (6);

        if (icon)
        {
            drawIcon (g, *icon, r.removeFromLeft (16).toFloat().withSizeKeepingCentre (14.0f, 14.0f), enabled ? text2 : textOff, 1.5f);
            r.removeFromLeft (10);
        }

        g.setColour (enabled ? textColour : textOff);
        g.setFont (body().boldened());
        g.drawText (text, r, Justification::centredLeft, true);

        if (unit.isNotEmpty())
        {
            r.removeFromLeft (width (body().boldened(), text) + 8);
            g.setColour (text3);
            g.setFont (caption().italicised());
            g.drawText (unit, r, Justification::centredLeft, true);
        }
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
            onClick();
    }
};
}
