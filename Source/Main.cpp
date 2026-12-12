#include "MainComponent.h"
#include "DrumNotesPanel.h"
#include "Amp.h"

/** The console look: flat controls with a 1 px outline that are either lit or unlit, in place of JUCE's stock
    look (Design/02-direction.md; the tokens are in MainComponent.h). A control picks a variant with
    ui::setStyle; anything without one gets the default button, menu, slider or tick box.
*/
struct BandLook final : public LookAndFeel_V4
{
    BandLook()
    {
        setDefaultSansSerifTypeface (ui::body().getTypefacePtr());   // for the parts JUCE draws itself, like Audio Settings
    }

    /** A small filled triangle pointing down (a menu), left or right (previous, next, a submenu). */
    static void drawArrow (Graphics& g, Point<float> centre, int direction, float size = 3.5f)   // 0 down, -1 left, 1 right
    {
        Path p;

        if (direction == 0)   p.addTriangle (centre.x - size, centre.y - size * 0.55f, centre.x + size, centre.y - size * 0.55f, centre.x, centre.y + size * 0.6f);
        else                  p.addTriangle (centre.x - (float) direction * size * 0.6f, centre.y - size, centre.x - (float) direction * size * 0.6f, centre.y + size,
                                             centre.x + (float) direction * size * 0.6f, centre.y);

        g.fillPath (p);
    }

    //==============================================================================
    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        const auto style = ui::styleOf (b);
        const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
        const auto enabled = b.isEnabled();
        const auto on = b.getToggleState();

        if (style == "gear" || style == "flat")   // nothing until the pointer is over it
        {
            if (enabled && (over || down))
            {
                g.setColour (down ? ui::bg2 : ui::bg4);
                g.fillRoundedRectangle (area, ui::corner);
            }

            return;
        }

        if (style == "tab")   // Stage, Mixer, Studio: the current one is the content's colour with a lit line on top
        {
            const auto whole = b.getLocalBounds();

            if (on || over)
            {
                g.setColour (on ? ui::bg1 : ui::bg4);
                g.fillRect (whole);
            }

            if (on)
            {
                g.setColour (ui::lit);
                g.fillRect (whole.withHeight (2));
            }

            g.setColour (ui::lineDark);
            g.fillRect (whole.withWidth (1));

            if (! on)
                g.fillRect (whole.withTop (whole.getBottom() - 1));

            return;
        }

        if (style == "nav")   // a row in a list: the current one is highlighted
        {
            if (on || over)
            {
                g.setColour (on ? ui::selRow : ui::bg4);
                g.fillRect (b.getLocalBounds());
            }

            return;
        }

        if (style == "transport")   // a read-out you can click, sunk like a field
        {
            g.setColour (ui::bg0);
            g.fillRoundedRectangle (area, ui::corner);
            g.setColour (over ? ui::tick : ui::lineSoft);
            g.drawRoundedRectangle (area, ui::corner, 1.0f);
            return;
        }

        const auto active = (bool) b.getProperties()["active"];   // a play or record button that is running
        auto fill = ui::bg4;

        if (! enabled)                              fill = ui::bg3;
        else if (style == "record" && active)       fill = over ? ui::rec.brighter (0.1f) : ui::rec;
        else if (style == "play" && active)         fill = over ? ui::mon.brighter (0.1f) : ui::mon;
        else if (style == "primary" || on)          fill = over ? ui::litHover : ui::lit;
        else if (down)                              fill = ui::bg2;
        else if (over)                              fill = ui::bg5;

        g.setColour (fill);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);
    }

    Font getTextButtonFont (TextButton&, int) override   { return ui::strong(); }

    void drawButtonText (Graphics& g, TextButton& b, bool over, bool) override
    {
        const auto style = ui::styleOf (b);
        const auto enabled = b.isEnabled();
        const auto on = b.getToggleState();
        const auto area = b.getLocalBounds();
        const auto centre = area.toFloat().getCentre();

        if (style == "previous" || style == "next")   // an arrowhead instead of a "<" or ">" character
        {
            g.setColour (enabled ? (over ? ui::text1 : ui::text2) : ui::textOff);
            drawArrow (g, centre, style == "next" ? 1 : -1, 4.0f);
            return;
        }

        if (style == "transport")   // the value, and an arrow to say it opens a panel
        {
            auto r = area.reduced (6, 0);
            g.setColour (ui::text3);
            drawArrow (g, { (float) r.removeFromRight (8).getCentreX(), centre.y }, 0, 3.0f);
            r.removeFromRight (4);

            if (const auto unit = b.getProperties()["unit"].toString(); unit.isNotEmpty())
            {
                g.setFont (ui::small());
                g.drawText (unit, r.removeFromRight (GlyphArrangement::getStringWidthInt (ui::small(), unit) + 1), Justification::centredRight, false);
                r.removeFromRight (3);
            }

            g.setColour (ui::text1);
            g.setFont (ui::numbers (12.0f));
            g.drawText (b.getButtonText(), r, Justification::centredRight, false);
            return;
        }

        if (style == "gear")   // the settings gear: a toothed ring with a hole
        {
            const auto outer = 7.2f, inner = 5.4f, hole = 2.4f;
            const auto teeth = 8;
            Path gear;

            for (int i = 0; i < teeth * 4; ++i)
            {
                // each tooth is four corners: up its side, across its top, down, and along the gap to the next
                const auto step = MathConstants<float>::twoPi / (float) (teeth * 4);
                const auto radius = (i % 4 == 1 || i % 4 == 2) ? outer : inner;
                const auto angle = ((float) i - 1.5f) * step;
                const Point<float> p (centre.x + std::cos (angle) * radius, centre.y + std::sin (angle) * radius);

                if (i == 0)  gear.startNewSubPath (p);
                else         gear.lineTo (p);
            }

            gear.closeSubPath();
            gear = gear.createPathWithRoundedCorners (1.0f);
            gear.addEllipse (centre.x - hole, centre.y - hole, hole * 2.0f, hole * 2.0f);
            gear.setUsingNonZeroWinding (false);   // so the middle is a hole

            g.setColour (! enabled ? ui::textOff : over ? ui::text1 : ui::text2);
            g.fillPath (gear);
            return;
        }

        const auto active = (bool) b.getProperties()["active"];
        auto colour = ui::text1;
        auto textArea = area.reduced (6, 0);
        auto justification = Justification::centred;
        auto font = ui::strong();

        if (style == "tab")
        {
            colour = on || over ? ui::text1 : ui::text3;
            font = ui::font (13.0f, ui::Weight::medium);
        }
        else if (style == "nav")
        {
            colour = on || over ? ui::text1 : ui::text2;
            textArea = area.withTrimmedLeft (8).withTrimmedRight (6);
            justification = Justification::centredLeft;
            font = ui::body();
        }
        else if (style == "flat")                        colour = over ? ui::text1 : ui::text2;
        else if (style == "danger")                      colour = ui::dangerText;
        else if (style == "record" && active)            colour = Colours::white;
        else if (style == "play" && active)              colour = ui::textOnLit;
        else if (style == "primary" || on)               colour = ui::textOnLit;

        if (! enabled)
            colour = ui::textOff;

        g.setFont (font);
        g.setColour (colour);

        if (style == "play" || style == "record")   // a transport symbol before the word
        {
            const auto text = b.getButtonText();
            const auto textWidth = GlyphArrangement::getStringWidth (font, text);
            const auto x = centre.x - (9.0f + 6.0f + textWidth) * 0.5f;
            const auto symbol = Rectangle<float> (x, centre.y - 4.5f, 9.0f, 9.0f);

            if (style == "record")
            {
                g.setColour (! enabled ? ui::textOff : active ? Colours::white : ui::rec);

                if (active)   g.fillRect (symbol.reduced (0.5f));   // (while it runs, the button stops it)
                else          g.fillEllipse (symbol);
            }
            else if (active)
            {
                g.fillRect (symbol.reduced (0.5f));
            }
            else
            {
                Path triangle;
                triangle.addTriangle (symbol.getX() + 1.0f, symbol.getY(), symbol.getRight(), symbol.getCentreY(), symbol.getX() + 1.0f, symbol.getBottom());
                g.fillPath (triangle);
            }

            g.setColour (colour);
            g.drawText (text, Rectangle<float> (x + 15.0f, 0.0f, textWidth + 2.0f, (float) area.getHeight()), Justification::centredLeft, false);
            return;
        }

        g.drawText (b.getButtonText(), textArea, justification, true);
    }

    //==============================================================================
    void drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool down) override
    {
        const auto style = ui::styleOf (b);
        const auto on = b.getToggleState();
        const auto enabled = b.isEnabled();

        if (style == "pill" || style == "mute" || style == "solo" || style == "arm" || style == "live")   // a switch drawn as a button that lights up
        {
            // Mute is blue, solo yellow, record-arm red and live green wherever they appear; anything else lights neutral.
            const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
            const auto lit = style == "mute" ? ui::mute : style == "solo" ? ui::solo : style == "arm" ? ui::rec : style == "live" ? ui::mon : ui::lit;
            const auto litText = style == "mute" || style == "arm" ? Colours::white : ui::textOnLit;

            g.setColour (! enabled ? ui::bg3 : on ? (over ? lit.brighter (0.12f) : lit) : down ? ui::bg2 : over ? ui::bg5 : ui::bg4);
            g.fillRoundedRectangle (area, ui::corner);
            g.setColour (ui::lineCtl);
            g.drawRoundedRectangle (area, ui::corner, 1.0f);

            // a small square one shows a single letter (M, S, R), as on a console
            const auto letter = b.getWidth() <= 26;
            g.setColour (! enabled ? ui::textOff : on ? litText : over ? ui::text1 : ui::text2);
            g.setFont (letter ? ui::font (11.0f, ui::Weight::bold) : ui::strong());
            g.drawText (style == "live" ? String (on ? "Live" : "Standby") : letter ? b.getButtonText().substring (0, 1).toUpperCase() : b.getButtonText(),
                        b.getLocalBounds(), Justification::centred);
            return;
        }

        // A tick box with its label beside it: a dark square, filled with a lit square while it is on.
        const auto box = Rectangle<float> (0.5f, ((float) b.getHeight() - 12.0f) * 0.5f, 12.0f, 12.0f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (box, ui::corner);
        g.setColour (! enabled ? ui::lineSoft : on ? ui::lit : over ? ui::text3 : ui::tick);
        g.drawRoundedRectangle (box, ui::corner, 1.0f);

        if (on)
        {
            g.setColour (enabled ? ui::lit : ui::textOff);
            g.fillRect (box.reduced (3.0f));
        }

        g.setColour (enabled ? ui::text1 : ui::textOff);
        g.setFont (ui::body());
        g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (19), Justification::centredLeft, true);
    }

    //==============================================================================
    void drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box) override
    {
        const auto area = Rectangle<float> (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f);

        // A menu with nothing to choose is drawn as a plain read-out, so it looks unavailable rather than broken.
        if (! box.isEnabled())
        {
            g.setColour (ui::bg3);
            g.fillRoundedRectangle (area, ui::corner);
            return;
        }

        g.setColour (box.isMouseOver (true) ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (box.isPopupActive() ? ui::sel : ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);
        g.setColour (ui::text3);
        drawArrow (g, { (float) width - 9.0f, (float) height * 0.5f }, 0, 3.0f);
    }

    Font getComboBoxFont (ComboBox&) override   { return ui::body(); }

    void positionComboBoxText (ComboBox& box, Label& label) override
    {
        label.setBounds (4, 1, box.getWidth() - (box.isEnabled() ? 20 : 8), box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setMinimumHorizontalScale (1.0f);   // a name too long to fit is cut short, never squashed
    }

    void drawComboBoxTextWhenNothingSelected (Graphics& g, ComboBox& box, Label& label) override
    {
        g.setColour (box.isEnabled() ? ui::text3 : ui::textOff);
        g.setFont (getComboBoxFont (box));
        g.drawText (box.getTextWhenNothingSelected(), label.getBorderSize().subtractedFrom (label.getBounds()),
                    label.getJustificationType(), true);
    }

    //==============================================================================
    void drawLabel (Graphics& g, Label& label) override
    {
        const auto area = label.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (label.findColour (Label::backgroundColourId));
        g.fillRoundedRectangle (area, ui::corner);

        if (! label.isBeingEdited())
        {
            const auto alpha = label.isEnabled() ? 1.0f : 0.5f;
            const auto font = getLabelFont (label);
            const auto textArea = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
            g.setColour (label.findColour (Label::textColourId).withMultipliedAlpha (alpha));
            g.setFont (font);
            g.drawFittedText (label.getText(), textArea, label.getJustificationType(),
                              jmax (1, (int) ((float) textArea.getHeight() / font.getHeight())), label.getMinimumHorizontalScale());
            g.setColour (label.findColour (Label::outlineColourId).withMultipliedAlpha (alpha));
        }
        else if (label.isEnabled())
        {
            g.setColour (label.findColour (Label::outlineColourId));
        }

        g.drawRoundedRectangle (area, ui::corner, 1.0f);
    }

    void fillTextEditorBackground (Graphics& g, int width, int height, TextEditor& editor) override
    {
        g.setColour (editor.findColour (TextEditor::backgroundColourId));
        g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, ui::corner);
    }

    void drawTextEditorOutline (Graphics& g, int width, int height, TextEditor& editor) override
    {
        if (! editor.isEnabled())
            return;

        const auto focused = editor.hasKeyboardFocus (true) && ! editor.isReadOnly();
        g.setColour (editor.findColour (focused ? TextEditor::focusedOutlineColourId : TextEditor::outlineColourId));
        g.drawRoundedRectangle (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f, ui::corner, 1.0f);
    }

    //==============================================================================
    int getSliderThumbRadius (Slider&) override   { return 6; }

    Label* createSliderTextBox (Slider& slider) override
    {
        auto* label = LookAndFeel_V4::createSliderTextBox (slider);
        label->setFont (ui::numbers (11.0f, ui::Weight::medium));
        label->setMinimumHorizontalScale (1.0f);
        return label;
    }

    /** A fader's cap: a light grey block with a dark line across the way it travels. */
    static void drawCap (Graphics& g, Rectangle<float> cap, bool vertical, bool active, bool enabled)
    {
        g.setColour (Colour (0xff0a0a0a));
        g.fillRoundedRectangle (cap.expanded (1.0f), ui::corner);
        const auto top = ! enabled ? ui::bg5 : active ? Colour (0xfff0f0f0) : Colour (0xffdcdcdc), bottom = ! enabled ? ui::bg5 : active ? Colour (0xffb8b8b8) : Colour (0xffa4a4a4);
        g.setGradientFill (vertical ? ColourGradient (top, 0.0f, cap.getY(), bottom, 0.0f, cap.getBottom(), false)
                                    : ColourGradient (top, cap.getX(), 0.0f, bottom, cap.getRight(), 0.0f, false));
        g.fillRoundedRectangle (cap, ui::corner - 1.0f);
        g.setColour (ui::bg1);
        g.fillRect (vertical ? cap.withSizeKeepingCentre (cap.getWidth() - 4.0f, 1.0f) : cap.withSizeKeepingCentre (1.0f, cap.getHeight() - 4.0f));
    }

    void drawLinearSlider (Graphics& g, int x, int y, int width, int height, float sliderPos, float minSliderPos, float maxSliderPos,
                           Slider::SliderStyle style, Slider& slider) override
    {
        if (style != Slider::LinearHorizontal && style != Slider::LinearVertical)
            return LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);

        const auto enabled = slider.isEnabled();
        const auto active = slider.isMouseOverOrDragging();

        // A flat slot and a small cap; nothing is filled in under the cap.
        if (style == Slider::LinearHorizontal)
        {
            const auto cy = std::floor ((float) y + (float) height * 0.5f);
            const Rectangle<float> track ((float) x - 4.0f, cy - 2.0f, (float) width + 8.0f, 4.0f);

            if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0)   // a mark at 0 dB, where a double-click returns to
            {
                g.setColour (enabled ? ui::text2 : ui::textOff);
                g.fillRect (Rectangle<float> (std::floor (slider.getPositionOfValue (0.0)), cy - 8.0f, 1.0f, 4.0f));
            }

            g.setColour (ui::bg0);
            g.fillRoundedRectangle (track, ui::corner);
            g.setColour (ui::lineSoft);
            g.drawRoundedRectangle (track.reduced (0.5f), ui::corner, 1.0f);
            drawCap (g, Rectangle<float> (9.0f, 16.0f).withCentre ({ std::floor (sliderPos) + 0.5f, cy }), false, active, enabled);
            return;
        }

        const auto cx = std::floor ((float) x + (float) width * 0.5f);
        const Rectangle<float> groove (cx - 2.0f, (float) y - 5.0f, 4.0f, (float) height + 10.0f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (groove, ui::corner);
        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (groove.reduced (0.5f), ui::corner, 1.0f);
        drawCap (g, Rectangle<float> (20.0f, 11.0f).withCentre ({ cx, std::floor (sliderPos) + 0.5f }), true, active, enabled);
    }

    //==============================================================================
    Font getPopupMenuFont() override   { return ui::body(); }

    void drawPopupMenuBackground (Graphics& g, int width, int height) override
    {
        g.fillAll (ui::bg3);
        g.setColour (ui::lineDark);
        g.drawRect (0, 0, width, height);
    }

    void getIdealPopupMenuItemSize (const String& text, bool isSeparator, int standardHeight, int& idealWidth, int& idealHeight) override
    {
        LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, standardHeight, idealWidth, idealHeight);

        if (! isSeparator)
        {
            idealHeight = ui::controlHeight;
            idealWidth += 14;
        }
        else
        {
            idealHeight = 9;
        }
    }

    void drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& name) override
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (name, area.withTrimmedLeft (22).withTrimmedRight (8), Justification::centredLeft, true);
    }

    void drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const String& text, const String& shortcut,
                            const Drawable* icon, const Colour* textColour) override
    {
        if (isSeparator)
        {
            g.setColour (ui::lineSoft);
            g.fillRect (area.withSizeKeepingCentre (area.getWidth(), 1));
            return;
        }

        const auto highlighted = isHighlighted && isActive;
        auto r = area.reduced (1, 0);

        if (highlighted)
        {
            g.setColour (ui::selRow);
            g.fillRect (r);
        }

        const auto colour = ! isActive ? ui::textOff : textColour != nullptr ? *textColour : ui::text1;
        g.setColour (colour);
        const auto mark = r.removeFromLeft (21).toFloat();

        if (icon != nullptr)
        {
            icon->drawWithin (g, mark.reduced (4.0f), RectanglePlacement::centred | RectanglePlacement::onlyReduceInSize, 1.0f);
        }
        else if (isTicked)
        {
            Path tick;
            tick.startNewSubPath (mark.getCentreX() - 3.5f, mark.getCentreY() + 0.5f);
            tick.lineTo (mark.getCentreX() - 1.0f, mark.getCentreY() + 3.0f);
            tick.lineTo (mark.getCentreX() + 4.0f, mark.getCentreY() - 3.0f);
            g.strokePath (tick, PathStrokeType (1.5f));
        }

        if (hasSubMenu)
        {
            g.setColour (isActive ? ui::text3 : ui::textOff);
            drawArrow (g, { (float) r.removeFromRight (12).getCentreX(), (float) r.getCentreY() }, 1, 3.5f);
            g.setColour (colour);
        }

        r.removeFromRight (8);
        g.setFont (getPopupMenuFont());
        g.drawText (text, r, Justification::centredLeft, true);

        if (shortcut.isNotEmpty())
        {
            g.setColour (isActive ? ui::text3 : ui::textOff);
            g.drawText (shortcut, r, Justification::centredRight, true);
        }
    }

    //==============================================================================
    /** The panels that drop down from the bars (click and tempo, MIDI, Room and phones): a flat panel with a
        thin dark edge. Only things that float over the window have a shadow.
    */
    void drawCallOutBoxBackground (CallOutBox& box, Graphics& g, const Path& path, Image& cachedImage) override
    {
        if (cachedImage.isNull())
        {
            cachedImage = { Image::ARGB, box.getWidth(), box.getHeight(), true };
            Graphics g2 (cachedImage);
            DropShadow (Colours::black.withAlpha (0.5f), 12, { 0, 5 }).drawForPath (g2, path);
        }

        g.setColour (Colours::black);
        g.drawImageAt (cachedImage, 0, 0);
        g.setColour (ui::bg2);
        g.fillPath (path);
        g.setColour (ui::lineDark);
        g.strokePath (path, PathStrokeType (1.0f));
    }

    float getCallOutBoxCornerSize (const CallOutBox&) override   { return ui::cornerLarge; }

    //==============================================================================
    // The parts of JUCE's own Audio Settings panel, and of scroll bars and tooltips, brought onto the tokens.
    void drawLevelMeter (Graphics& g, int width, int height, float level) override
    {
        ui::drawMeter (g, Rectangle<float> ((float) width, (float) height).reduced (1.0f), ui::meterPosition (level), false);
    }

    void drawScrollbar (Graphics& g, ScrollBar& bar, int x, int y, int width, int height, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override
    {
        g.setColour (ui::bg1);
        g.fillRect (x, y, width, height);

        if (thumbSize > 0)
        {
            const auto thumb = vertical ? Rectangle<int> (x, thumbStart, width, thumbSize) : Rectangle<int> (thumbStart, y, thumbSize, height);
            const auto bright = (bool) bar.getProperties()["bright"];   // (one that stands alone beside a plugin, on a near black ground)
            g.setColour (down || over ? (bright ? ui::text2 : ui::tick) : bright ? ui::text3 : ui::bg5);
            g.fillRoundedRectangle (thumb.toFloat().reduced (2.0f), ui::corner);
        }
    }

    void drawTooltip (Graphics& g, const String& text, int width, int height) override
    {
        g.fillAll (ui::bg3);
        g.setColour (ui::lineDark);
        g.drawRect (0, 0, width, height);
        g.setColour (ui::text1);
        g.setFont (ui::small());
        g.drawFittedText (text, Rectangle<int> (width, height).reduced (6, 3), Justification::centredLeft, 8, 1.0f);
    }

    Rectangle<int> getTooltipBounds (const String& text, Point<int> at, Rectangle<int> parentArea) override
    {
        const auto font = ui::small();
        const auto maxWidth = 340;
        AttributedString words (text);
        words.setFont (font);
        TextLayout layout;
        layout.createLayout (words, (float) maxWidth);
        const auto w = jmin (maxWidth, (int) std::ceil (layout.getWidth())) + 14, h = (int) std::ceil (layout.getHeight()) + 8;
        return Rectangle<int> (at.x > parentArea.getCentreX() ? at.x - (w + 12) : at.x + 24,
                               at.y > parentArea.getCentreY() ? at.y - (h + 6) : at.y + 6, w, h).constrainedWithin (parentArea);
    }
};

class LiveRoomApplication final : public JUCEApplication
{
public:
    const String getApplicationName() override       { return "Live Room"; }
    const String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }
    // A copy started with its own data folder (for testing) may run beside the real one.
    bool moreThanOneInstanceAllowed() override       { return SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty(); }

    /** True for a test build (one inside a build-drums folder) started without LIVEROOM_DATA_DIR. */
    static bool testBuildWithoutItsOwnData()
    {
        const auto exe = File::getSpecialLocation (File::currentExecutableFile).getFullPathName();
        return exe.contains ("/build-drums/") && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isEmpty();
    }

    void initialise (const String&) override
    {
        // A test build (build-drums) must never open the band's own data folder: it would rewrite the band's
        // session, songs and audio settings with an unreleased version. It starts only with its own folder
        // (LIVEROOM_DATA_DIR, as Tests/lr.py sets); opened any other way (Finder, the Dock) it says so and quits.
        if (testBuildWithoutItsOwnData())
        {
            NativeMessageBox::showForOptionsAsync (MessageBoxOptions()
                                             .withIconType (MessageBoxIconType::WarningIcon)
                                             .withTitle ("This is a test copy of Live Room")
                                             .withMessage ("It only runs with its own data folder, so it cannot change the band's songs and settings. "
                                                           "Open the installed Live Room instead.")
                                             .withButton ("Quit", 0),
                                         [] (int) { JUCEApplication::quit(); });
            return;
        }

        LookAndFeel::setDefaultLookAndFeel (&look);
        auto& lf = look;
        lf.setColour (ResizableWindow::backgroundColourId, ui::bg1);
        lf.setColour (DocumentWindow::textColourId, ui::text1);
        lf.setColour (TextButton::buttonColourId, ui::bg4);
        lf.setColour (TextButton::buttonOnColourId, ui::lit);
        lf.setColour (TextButton::textColourOffId, ui::text1);
        lf.setColour (TextButton::textColourOnId, ui::textOnLit);
        lf.setColour (ComboBox::backgroundColourId, ui::bg4);
        lf.setColour (ComboBox::textColourId, ui::text1);
        lf.setColour (ComboBox::outlineColourId, ui::lineCtl);
        lf.setColour (ComboBox::arrowColourId, ui::text3);
        lf.setColour (PopupMenu::backgroundColourId, ui::bg3);
        lf.setColour (PopupMenu::textColourId, ui::text1);
        lf.setColour (PopupMenu::highlightedBackgroundColourId, ui::selRow);
        lf.setColour (PopupMenu::highlightedTextColourId, ui::text1);
        lf.setColour (Slider::thumbColourId, ui::lit);
        lf.setColour (Slider::trackColourId, ui::bg5);
        lf.setColour (Slider::backgroundColourId, ui::bg0);
        lf.setColour (Slider::textBoxTextColourId, ui::text1);
        lf.setColour (Slider::textBoxOutlineColourId, ui::lineSoft);       // a typed value sits in a dark well
        lf.setColour (Slider::textBoxBackgroundColourId, ui::bg0);
        lf.setColour (Slider::textBoxHighlightColourId, ui::selFill);
        lf.setColour (ToggleButton::tickColourId, ui::lit);
        lf.setColour (ToggleButton::textColourId, ui::text1);
        lf.setColour (Label::textColourId, ui::text1);
        lf.setColour (Label::backgroundWhenEditingColourId, ui::bg0);
        lf.setColour (Label::outlineWhenEditingColourId, ui::sel);
        lf.setColour (TextEditor::backgroundColourId, ui::bg0);
        lf.setColour (TextEditor::textColourId, ui::text1);
        lf.setColour (TextEditor::outlineColourId, ui::lineSoft);
        lf.setColour (TextEditor::focusedOutlineColourId, ui::sel);
        lf.setColour (TextEditor::highlightColourId, ui::selFill);
        lf.setColour (TextEditor::highlightedTextColourId, ui::text1);
        lf.setColour (CaretComponent::caretColourId, ui::text1);
        lf.setColour (ScrollBar::thumbColourId, ui::bg5);
        lf.setColour (ListBox::backgroundColourId, ui::bg0);
        lf.setColour (ListBox::outlineColourId, ui::lineSoft);
        lf.setColour (ListBox::textColourId, ui::text1);
        lf.setColour (TooltipWindow::backgroundColourId, ui::bg3);
        lf.setColour (TooltipWindow::textColourId, ui::text1);
        lf.setColour (TooltipWindow::outlineColourId, ui::lineDark);
        lf.setColour (AlertWindow::backgroundColourId, ui::bg2);
        lf.setColour (AlertWindow::textColourId, ui::text1);
        lf.setColour (AlertWindow::outlineColourId, ui::lineDark);

        // `--test-places <cases.json> <answers.json>`: the seating rules for places in the room, by table (StagePlaces.h), with no
        // window and no band (Tests/stage_places.py). Only in a test copy.
        if (const auto places = getCommandLineParameterArray().indexOf ("--test-places");
            places >= 0 && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        {
            const auto words = getCommandLineParameterArray();
            const auto problem = stage::runTableTests (File (words[places + 1]), File (words[places + 2]));
            std::cout << (problem.isEmpty() ? String ("PLACES done") : "PLACES " + problem) << std::endl;
            quit();
            return;
        }

        // `--test-amp <folder> <report.json>`: Neural Amp Modeler, built in, run by hand with no audio device, no window,
        // no band and no sound (Source/AmpTest.cpp, Tests/amp_engine.py). Only in a test copy.
        if (const auto ampTest = getCommandLineParameterArray().indexOf ("--test-amp");
            ampTest >= 0 && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        {
            const auto words = getCommandLineParameterArray();
            const auto problem = amp::runOfflineTests (File (words[ampTest + 1]), File (words[ampTest + 2]));
            std::cout << (problem.isEmpty() ? String ("AMP done") : "AMP " + problem) << std::endl;
            quit();
            return;
        }

        mainWindow = std::make_unique<MainWindow> (getApplicationName());

        // Developer aids: `--select <member id>` selects a member; `--screenshot <file.png>` renders the
        // main window to an image and quits.
        const auto args = getCommandLineParameterArray();
        const auto index = args.indexOf ("--screenshot");

        if (const auto select = args.indexOf ("--select"); select >= 0 && select + 1 < args.size())
            if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                main->selectMember (args[select + 1].getIntValue());

        // `--test-limiter` runs the master stage on a far-too-loud tone (silently, no audio device) and reports the result.
        if (args.contains ("--test-limiter"))
        {
            Transport clock;
            MasterProcessor limiter (clock);
            limiter.setGain (2.0f);                       // +6 dB of master on top of a full-scale signal
            limiter.prepareToPlay (48000.0, 512);
            AudioBuffer<float> buffer (2, 512);
            MidiBuffer midi;
            auto loudest = 0.0f, phase = 0.0f;

            for (int block = 0; block < 40; ++block)
            {
                for (int i = 0; i < 512; ++i, phase += 0.05f)
                {
                    buffer.setSample (0, i, std::sin (phase));
                    buffer.setSample (1, i, block == 20 && i == 100 ? 50.0f : std::sin (phase * 1.3f));   // plus one huge spike
                }

                limiter.processBlock (buffer, midi);
                loudest = jmax (loudest, buffer.getMagnitude (0, 512));
            }

            std::cout << "LIMITER input peak 50.0 (spike) / 2.0 (tone), output peak " << loudest
                      << ", ceiling " << MasterProcessor::ceiling << std::endl;
            quit();
            return;
        }

        // `--test-mix` checks the monitor mixer silently: a signal in one slot must come out of exactly the right mix.
        if (args.contains ("--test-mix"))
        {
            Transport clock;
            MasterProcessor stage (clock);
            stage.prepareToPlay (48000.0, 512);
            stage.setMix (1, true, 1.0f, false, false);
            stage.setSend (1, 3, 0.5f, 0.5f);           // mix 1 hears slot 3 at half level
            stage.setMix (2, true, 2.0f, false, false);
            stage.setMix (3, true, 1.0f, false, true);   // mix 3 is going to a single output, so it is folded to mono
            stage.setSend (3, 5, 1.0f, 1.0f);
            stage.setSend (2, 3, 4.0f, 4.0f);           // mix 2 hears it far too loud, to exercise its limiter
            const auto channels = MasterProcessor::firstSendChannel + maxSlots * 2;
            AudioBuffer<float> buffer (channels, 512);
            MidiBuffer midi;
            String report;

            for (int block = 0; block < 20; ++block)
            {
                buffer.clear();

                for (int i = 0; i < 512; ++i)
                    for (int ch = 0; ch < 2; ++ch)
                        buffer.setSample (MasterProcessor::firstSendChannel + 3 * 2 + ch, i, 0.5f * std::sin ((float) (block * 512 + i) * 0.05f));

                for (int i = 0; i < 512; ++i)   // slot 5 has a 0.8 signal on its left side only
                    buffer.setSample (MasterProcessor::firstSendChannel + 5 * 2, i, 0.8f);

                stage.processBlock (buffer, midi);
            }

            report << "main " << String (buffer.getMagnitude (0, 0, 512), 3);

            for (int mix = 0; mix < 4; ++mix)
                report << ", mix " << mix << " " << String (buffer.getMagnitude (MasterProcessor::firstMixChannel + mix * 2, 0, 512), 3);

            std::cout << "MIXER slot 3 carries a 0.5 tone -> " << report << "  (expect main 0, mix 0 0, mix 1 0.25, mix 2 at the 0.891 ceiling, mix 3 0.4: left-only 0.8 folded to mono)" << std::endl;

            // Pan and mute in a mix (docs/mixes-headroom-plan.md 1.4). Each line ends in "ok" or "WRONG".
            {
                const auto says = [] (const String& what, bool right, const String& detail = {})
                {
                    std::cout << "MIXPAN " << what << (detail.isNotEmpty() ? " (" + detail + ")" : String()) << ": " << (right ? "ok" : "WRONG") << std::endl;
                };

                // The law itself, and the gains the engine hands over: at the centre exactly the level's own gain, bit for bit.
                float l = 0.0f, r = 0.0f;
                panSides (0.0f, l, r);    says ("law centre 1, 1", l == 1.0f && r == 1.0f);
                panSides (-1.0f, l, r);   says ("law left 1, 0", l == 1.0f && r == 0.0f);
                panSides (1.0f, l, r);    says ("law right 0, 1", l == 0.0f && r == 1.0f);
                panSides (0.5f, l, r);    says ("law half right 0.5, 1", l == 0.5f && r == 1.0f);
                panSides (-0.25f, l, r);  says ("law quarter left 1, 0.75", l == 1.0f && r == 0.75f);
                panSides (7.0f, l, r);    says ("law past the end counts as the end", l == 0.0f && r == 1.0f);
                panSides (std::numeric_limits<float>::quiet_NaN(), l, r);   says ("law not a number counts as centre", l == 1.0f && r == 1.0f);

                auto sameAsBefore = true, neverLouder = true;

                for (float db = -70.0f; db <= 12.0f; db += 0.37f)
                {
                    const auto before = Decibels::decibelsToGain (db, -60.0f);   // what the engine handed over before there was a pan
                    Engine::sendSides ({ db, 0.0f, false }, false, l, r);
                    sameAsBefore = sameAsBefore && std::memcmp (&l, &before, sizeof (float)) == 0 && std::memcmp (&r, &before, sizeof (float)) == 0;
                    Engine::mainSides (db, 0.0f, false, l, r);
                    sameAsBefore = sameAsBefore && std::memcmp (&l, &before, sizeof (float)) == 0 && std::memcmp (&r, &before, sizeof (float)) == 0;

                    for (float pan = -1.0f; pan <= 1.0f; pan += 0.125f)
                    {
                        Engine::sendSides ({ db, pan, false }, false, l, r);
                        neverLouder = neverLouder && l <= before && r <= before && (l == before || r == before);
                    }
                }

                says ("centre gains are bit for bit the gain without a pan (sends and Main mix, -70..12 dB)", sameAsBefore);
                says ("no pan makes either side louder, and one side is always at the full level", neverLouder);
                Engine::sendSides ({ -6.0f, -1.0f, true }, false, l, r);    says ("muted in a mix: 0, 0", l == 0.0f && r == 0.0f);
                Engine::sendSides ({ -6.0f, -1.0f, false }, true, l, r);
                says ("a mix on a single output uses the centre", l == Decibels::decibelsToGain (-6.0f, -60.0f) && r == l);
                Engine::mainSides (-6.0f, 1.0f, true, l, r);
                says ("the Main mix on a single output uses the centre", l == Decibels::decibelsToGain (-6.0f, -60.0f) && r == l);

                // The master stage. Slot 3 carries the same tone on both sides (a mono instrument); slot 5 a different one on each.
                Transport clock2;
                MasterProcessor mixes (clock2);
                mixes.prepareToPlay (48000.0, 512);
                const auto level = 0.5f;
                float monoL = 0.0f, monoR = 0.0f;
                Engine::sendSides ({ 0.0f, -1.0f, false }, true, monoL, monoR);   // panned fully left, in a mix on a single output

                mixes.setMix (0, true, 1.0f, false, false);   mixes.setSend (0, 3, level, level);            // centre
                mixes.setMix (1, true, 1.0f, false, false);   mixes.setSend (1, 3, level, 0.0f);             // fully left
                mixes.setMix (2, true, 1.0f, false, false);   mixes.setSend (2, 3, 0.0f, level);             // fully right
                mixes.setMix (4, true, 1.0f, false, false);   mixes.setSend (4, 3, 0.0f, 0.0f);              // muted in this mix
                mixes.setMix (5, true, 1.0f, false, true);    mixes.setSend (5, 3, monoL, monoR);            // single output, "panned" left
                mixes.setMix (6, true, 1.0f, false, false);   mixes.setSend (6, 5, 1.0f, 0.0f);              // a stereo sound fully left
                mixes.setMix (7, true, 1.0f, false, false);   mixes.setSend (7, 3, 1.0f, 1.0f);              // moved while it sounds, below

                AudioBuffer<float> io (channels, 512), in (2, 512);
                const auto out = [&io] (int mix, int side) { return io.getReadPointer (MasterProcessor::firstMixChannel + mix * 2 + side); };
                const auto peakOf = [&io] (int mix, int side) { return io.getMagnitude (MasterProcessor::firstMixChannel + mix * 2 + side, 0, 512); };

                const auto runBlock = [&] (int block)
                {
                    io.clear();

                    for (int i = 0; i < 512; ++i)
                    {
                        const auto tone = 0.5f * std::sin ((float) (block * 512 + i) * 0.05f);
                        in.setSample (0, i, tone);
                        in.setSample (1, i, 0.25f * std::sin ((float) (block * 512 + i) * 0.031f));

                        for (int ch = 0; ch < 2; ++ch)
                            io.setSample (MasterProcessor::firstSendChannel + 3 * 2 + ch, i, tone);

                        io.setSample (MasterProcessor::firstSendChannel + 5 * 2, i, tone);                   // slot 5: the tone on the left,
                        io.setSample (MasterProcessor::firstSendChannel + 5 * 2 + 1, i, in.getSample (1, i)); // another on the right
                    }

                    mixes.processBlock (io, midi);
                };

                for (int block = 0; block < 4; ++block)
                    runBlock (block);

                auto exact = true, leftOnly = true, rightOnly = true, silent = true, monoSame = true, balance = true;

                for (int i = 0; i < 512; ++i)
                {
                    const auto was = in.getSample (0, i) * level;   // what a mix was given before there was a pan: the signal times the level
                    exact = exact && out (0, 0)[i] == was && out (0, 1)[i] == was;
                    leftOnly = leftOnly && out (1, 0)[i] == was && out (1, 1)[i] == 0.0f;
                    rightOnly = rightOnly && out (2, 0)[i] == 0.0f && out (2, 1)[i] == was;
                    silent = silent && out (4, 0)[i] == 0.0f && out (4, 1)[i] == 0.0f;
                    monoSame = monoSame && out (5, 0)[i] == in.getSample (0, i) && out (5, 1)[i] == in.getSample (0, i);   // (both sides of the same tone at 0 dB, halved and added)
                    balance = balance && out (6, 0)[i] == in.getSample (0, i) && out (6, 1)[i] == 0.0f;                     // (the right side is dropped, not folded into the left)
                }

                says ("a centred send comes out sample for sample as the signal times its level", exact);
                says ("panned fully left in one mix: that mix's left only", leftOnly, "left " + String (peakOf (1, 0), 3) + " right " + String (peakOf (1, 1), 3));
                says ("panned fully right in another: its right only", rightOnly, "left " + String (peakOf (2, 0), 3) + " right " + String (peakOf (2, 1), 3));
                says ("and unchanged in a mix that left it at the centre", exact, "left " + String (peakOf (0, 0), 3) + " right " + String (peakOf (0, 1), 3));
                says ("muted in a mix: silent in that mix only", silent && exact, "muted " + String (peakOf (4, 0), 3) + " other " + String (peakOf (0, 0), 3));
                says ("a mix on a single output ignores pan", monoSame, "left " + String (peakOf (5, 0), 3) + " right " + String (peakOf (5, 1), 3));
                says ("a stereo sound fully left: its right side dropped, not folded in", balance);

                // A pan moved while it sounds is ramped across the block: no sample jumps by more than the tone itself moves.
                mixes.setSend (7, 3, 1.0f, 0.0f);
                auto last = out (7, 1)[511];
                runBlock (4);
                auto biggestStep = 0.0f;

                for (int i = 0; i < 512; ++i)
                {
                    biggestStep = jmax (biggestStep, std::abs (out (7, 1)[i] - last));
                    last = out (7, 1)[i];
                }

                says ("a pan moved while it sounds is ramped, not jumped", biggestStep < 0.03f && std::abs (out (7, 1)[511]) < 0.002f && peakOf (7, 1) > 0.05f,
                      "biggest step " + String (biggestStep, 4));
                runBlock (5);
                says ("and has arrived a block later", peakOf (7, 1) == 0.0f && peakOf (7, 0) > 0.4f);

                // Each mix's own limiter read-out: a mix that is too loud reports it, the others stay idle.
                mixes.setSend (2, 3, 0.0f, 4.0f);
                for (int mix = 0; mix < maxMixes; ++mix)   mixes.readMixReduction (mix);
                runBlock (6);
                runBlock (7);
                const auto pushed = mixes.readMixReduction (2), idle = mixes.readMixReduction (0);
                says ("a mix that is too loud reports its own limiter, another stays idle", pushed < 0.9f && idle == 1.0f && mixes.readMixReduction (2) == 1.0f,
                      "pushed " + String (pushed, 3) + " idle " + String (idle, 3));

                // The volume stage (Main mix): centre exact, pan ramped to one side, and the meter before the volume.
                GainProcessor volume;
                volume.setPlayConfigDetails (2, 4, 48000.0, 512);
                const auto gain = Decibels::decibelsToGain (-7.3f, -60.0f);
                volume.setGain (gain, gain);
                volume.prepareToPlay (48000.0, 512);
                AudioBuffer<float> strip (4, 512);

                const auto runStrip = [&] (int block)
                {
                    strip.clear();

                    for (int i = 0; i < 512; ++i)
                        for (int ch = 0; ch < 2; ++ch)
                            strip.setSample (ch, i, 0.5f * std::sin ((float) (block * 512 + i) * 0.05f));

                    in.copyFrom (0, 0, strip, 0, 0, 512);
                    volume.processBlock (strip, midi);
                };

                runStrip (0);
                auto stripExact = true, sendUntouched = true;

                for (int i = 0; i < 512; ++i)
                {
                    stripExact = stripExact && strip.getSample (0, i) == in.getSample (0, i) * gain && strip.getSample (1, i) == in.getSample (0, i) * gain;
                    sendUntouched = sendUntouched && strip.getSample (2, i) == in.getSample (0, i) && strip.getSample (3, i) == in.getSample (0, i);
                }

                says ("Main mix: a centred channel comes out sample for sample as the signal times its volume", stripExact);
                volume.readPeak();
                volume.readSendPeak();
                float left = 0.0f, right = 0.0f;
                Engine::mainSides (-7.3f, -1.0f, false, left, right);
                volume.setGain (left, right);

                for (int block = 1; block < 8; ++block)   // (the ramp is 30 ms: three blocks)
                    runStrip (block);

                auto pannedLeft = true;

                for (int i = 0; i < 512; ++i)
                {
                    pannedLeft = pannedLeft && strip.getSample (0, i) == in.getSample (0, i) * gain && strip.getSample (1, i) == 0.0f;
                    sendUntouched = sendUntouched && strip.getSample (2, i) == in.getSample (0, i) && strip.getSample (3, i) == in.getSample (0, i);
                }

                says ("Main mix: panned fully left, the left is unchanged and the right is silent", pannedLeft);
                says ("the copy for the players' mixes is before the Main mix volume and pan", sendUntouched);
                volume.setGain (0.0f, 0.0f);   // turned right down in the Main mix

                for (int block = 8; block < 16; ++block)
                    runStrip (block);

                volume.readPeak();
                volume.readSendPeak();
                runStrip (16);
                const auto after = volume.readPeak(), before = volume.readSendPeak();
                says ("turned down in the Main mix, the meter before the volume still shows it", after == 0.0f && before > 0.49f,
                      "after " + String (after, 3) + " before " + String (before, 3));
                volume.setMuted (true);

                for (int block = 17; block < 24; ++block)
                    runStrip (block);

                volume.readSendPeak();
                runStrip (24);
                says ("muted for everyone, it shows nothing", volume.readSendPeak() == 0.0f);
            }

            quit();
            return;
        }

        // `--test-midi-log` checks how the MIDI monitor words a cymbal hit followed by a choke.
        if (args.contains ("--test-midi-log"))
        {
            for (auto& m : { MidiMessage::noteOn (10, 49, (uint8) 100), MidiMessage::aftertouchChange (10, 49, 127),
                             MidiMessage::aftertouchChange (10, 49, 0), MidiMessage::controllerEvent (10, 4, 90) })
                std::cout << "MIDILOG " << MidiLog::describe (m) << std::endl;

            quit();
            return;
        }

        // `--test-click` runs the transport for two seconds of silence (no audio device) and reports the clicks it made.
        if (args.contains ("--test-click"))
        {
            Transport clock;
            clock.bpm.store (150.0f);
            clock.beatsPerBar.store (3);
            MasterProcessor stage (clock);
            stage.prepareToPlay (48000.0, 512);
            clock.restart.store (true);
            clock.playing.store (true);
            AudioBuffer<float> buffer (2, 512);
            MidiBuffer midi;
            String onsets;
            auto quiet = 0;   // samples since the output was last above the click threshold

            for (int block = 0; block * 512 < 96000; ++block)
            {
                buffer.clear();
                stage.processBlock (buffer, midi);

                for (int i = 0; i < 512; ++i)
                {
                    if (std::abs (buffer.getSample (0, i)) > 0.05f)
                    {
                        if (quiet > 2000)
                            onsets << String ((block * 512 + i) / 48000.0, 3) << "s ";

                        quiet = 0;
                    }
                    else
                    {
                        ++quiet;
                    }
                }
            }

            const auto position = clock.getPosition();
            std::cout << "CLICK at 150 bpm, 3/4: clicks at " << onsets << "| after 2 s the plugins see beat "
                      << String (*position->getPpqPosition(), 3) << ", bar start " << String (*position->getPpqPositionOfLastBarStart(), 1)
                      << ", tempo " << *position->getBpm() << std::endl;
            quit();
            return;
        }

        // `--mixer <member id>` opens the Mixer tab on that member's mix (0 = the main mix).
        if (const auto mix = args.indexOf ("--mixer"); mix >= 0 && mix + 1 < args.size())
            if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                main->showMixer (true, args[mix + 1].getIntValue());

        // `--studio` opens the Studio tab.
        if (args.contains ("--studio"))
            if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                main->showStudio();

        // `--size <width> <height>` sets the size of the window's contents, for checking the layout at other sizes.
        if (const auto size = args.indexOf ("--size"); size >= 0 && size + 2 < args.size())
            mainWindow->setContentComponentSize (args[size + 1].getIntValue(), args[size + 2].getIntValue());

        // `--phones` and `--midi` open that drop-down panel shortly after launch. With `--screenshot`
        // the panel is pinned open, because a normal one closes itself whenever the app is not in front.
        for (auto* panel : { "phones", "midi" })
            if (args.contains ("--" + String (panel)))
                Timer::callAfterDelay (1500, [this, pinned = index >= 0, name = String (panel)]
                {
                    if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                    {
                        if (pinned)                      main->pinPanel (name);
                        else if (name == "phones")       main->showPhones();
                        else                             main->showMidi();
                    }
                });

        // `--drum-notes <member id>` opens the Drum Notes window for that member, once its plugin has loaded;
        // `--drum-learn hit|choke` then starts learning into the first pad that can take it.
        if (const auto drums = args.indexOf ("--drum-notes"); drums >= 0 && drums + 1 < args.size())
            Timer::callAfterDelay (6000, [this, id = args[drums + 1].getIntValue(), learn = args.indexOf ("--drum-learn") >= 0 ? args[args.indexOf ("--drum-learn") + 1] : String()]
            {
                if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                {
                    main->showDrumNotes (id);

                    if (auto* panel = dynamic_cast<DrumNotesPanel*> (main->drumNotes()); panel != nullptr && learn.isNotEmpty())
                        panel->startLearningFirst (learn == "choke");

                    // `--drum-shot <path>`: pictures of the window every three seconds, <path>-1.png, -2.png... (developer aid)
                    if (const auto shot = getCommandLineParameterArray().indexOf ("--drum-shot"); shot >= 0)
                        for (int k = 1; k <= 6; ++k)
                            Timer::callAfterDelay (k * 3000, [main, k, path = getCommandLineParameterArray()[shot + 1]]
                            {
                                if (auto* panel = main->drumNotes())
                                {
                                    File (path + "-" + String (k) + ".png").deleteFile();
                                    FileOutputStream out (File (path + "-" + String (k) + ".png"));
                                    PNGImageFormat().writeImageToStream (panel->createComponentSnapshot (panel->getLocalBounds(), true, 2.0f), out);
                                }
                            });
                }
            });

        // `--hat-pedal` opens the Hi-hat Pedal window a few seconds after launch; `--hat-shot <path>` then keeps a
        // picture of it and of the main window every two seconds, <path>-1.png, <path>-main-1.png... (developer aid)
        if (args.contains ("--hat-pedal"))
            Timer::callAfterDelay (4000, [this]
            {
                if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                {
                    main->showHatPedal();

                    if (const auto shot = getCommandLineParameterArray().indexOf ("--hat-shot"); shot >= 0)
                        for (int k = 1; k <= 20; ++k)
                            Timer::callAfterDelay (k * 2000, [main, k, path = getCommandLineParameterArray()[shot + 1]]
                            {
                                const auto keep = [] (Component& c, const File& file)
                                {
                                    file.deleteFile();
                                    FileOutputStream out (file);
                                    PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f), out);
                                };

                                if (auto* panel = main->hatPedal())
                                    keep (*panel, File (path + "-" + String (k) + ".png"));

                                keep (*main, File (path + "-main-" + String (k) + ".png"));
                            });
                }
            });

        // `--play` starts the transport, to see how the bar looks while it runs.
        if (args.contains ("--play"))
            if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                main->getEngine().setPlaying (true);

        // `--scene <number>` recalls that scene (1 = first) a few seconds after launch.
        if (const auto scene = args.indexOf ("--scene"); scene >= 0 && scene + 1 < args.size())
            Timer::callAfterDelay (2500, [this, number = args[scene + 1].getIntValue()]
            {
                if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                    main->getEngine().recallScene (number - 1);
            });

        // `--test-record <midi note>` waits for plugins to load, records one note, and reports the files it wrote.
        if (const auto test = args.indexOf ("--test-record"); test >= 0 && test + 1 < args.size())
        {
            Timer::callAfterDelay (20000, [this, note = args[test + 1].getIntValue()]
            {
                auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent());

                if (main == nullptr)
                    return;

                main->getEngine().startRecording();
                Timer::callAfterDelay (300, [main, note] { main->getEngine().playTestNote (note); });

                Timer::callAfterDelay (1800, [this, main]
                {
                    auto& engine = main->getEngine();
                    engine.stopRecording();
                    AudioFormatManager formats;
                    formats.registerBasicFormats();

                    for (const auto& entry : RangedDirectoryIterator (engine.recordingsFolder(), true, "*.wav"))
                    {
                        if (std::unique_ptr<AudioFormatReader> reader { formats.createReaderFor (entry.getFile()) })
                        {
                            AudioBuffer<float> audio ((int) reader->numChannels, (int) reader->lengthInSamples);
                            reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
                            std::cout << "RECORDED " << entry.getFile().getParentDirectory().getFileName() << "/" << entry.getFile().getFileName()
                                      << ": " << String ((double) reader->lengthInSamples / reader->sampleRate, 2) << " s, "
                                      << reader->numChannels << " ch, " << reader->bitsPerSample << " bit, peak "
                                      << String (Decibels::gainToDecibels (audio.getMagnitude (0, audio.getNumSamples()), -100.0f), 1) << " dB" << std::endl;
                        }
                    }

                    quit();
                });
            });
        }

        // `--capture-settings <member id> <parameter index> <folder> [x y]` opens that member's plugin window and
        // saves a picture of it at each setting of one of its choice parameters (for reference when modelling its
        // amps). The optional x and y (fractions of the window) are clicked first, to switch to another page.
        if (const auto cap = args.indexOf ("--capture-settings"); cap >= 0 && cap + 3 < args.size())
        {
            const auto id = args[cap + 1].getIntValue(), index = args[cap + 2].getIntValue();
            const File folder (args[cap + 3]);
            const auto clickX = cap + 5 < args.size() ? args[cap + 4].getFloatValue() : -1.0f;
            const auto clickY = cap + 5 < args.size() ? args[cap + 5].getFloatValue() : -1.0f;

            Timer::callAfterDelay (12000, [this, id, index, folder, clickX, clickY]
            {
                auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent());
                auto* m = main != nullptr ? main->getEngine().find (id) : nullptr;

                if (m == nullptr || m->processor() == nullptr)
                    return quit();

                main->getEngine().openEditor (*m);

                // `--set-param <index> <0..1>` fixes another parameter first (e.g. linking a plugin's amp and cab choice)
                if (const auto set = getCommandLineParameterArray().indexOf ("--set-param"); set >= 0)
                    if (auto* other = m->processor()->getParameters()[getCommandLineParameterArray()[set + 1].getIntValue()])
                        other->setValueNotifyingHost (getCommandLineParameterArray()[set + 2].getFloatValue());

                if (clickX >= 0.0f)
                    Timer::callAfterDelay (1500, [main, id, clickX, clickY]
                    {
                        if (auto* member = main->getEngine().find (id))
                            main->getEngine().clickEditor (*member, clickX, clickY);
                    });

                auto* parameter = m->processor()->getParameters()[index];
                const auto steps = parameter != nullptr ? parameter->getNumSteps() : 0;

                for (int i = 0; i <= steps; ++i)
                {
                    Timer::callAfterDelay (4000 + i * 2500, [this, main, id, parameter, steps, i, folder]
                    {
                        auto* member = main->getEngine().find (id);

                        if (member == nullptr)
                            return quit();

                        if (i > 0 && main->getEngine().capturePicture (*member))   // the picture of the previous setting
                        {
                            folder.createDirectory();
                            FileOutputStream out (folder.getChildFile ("setting_" + String (i - 1) + ".png"));
                            PNGImageFormat().writeImageToStream (member->picture, out);
                        }

                        if (i == steps)
                            return quit();

                        parameter->setValueNotifyingHost ((float) i / (float) jmax (1, steps - 1));
                    });
                }
            });
        }

        // `--set-param-of <member id> <parameter index> <0..1>` sets one of a member's plugin parameters shortly after launch.
        if (const auto set = args.indexOf ("--set-param-of"); set >= 0 && set + 3 < args.size())
            Timer::callAfterDelay (2800, [this, id = args[set + 1].getIntValue(), index = args[set + 2].getIntValue(), value = args[set + 3].getFloatValue()]
            {
                if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                    if (auto* m = main->getEngine().find (id); m != nullptr && m->processor() != nullptr)
                        if (auto* parameter = m->processor()->getParameters()[index])
                            parameter->setValueNotifyingHost (value);
            });

        // `--dump-params <member id>` waits for plugins to load, then lists that member's plugin parameters
        // (and every setting of the ones that are a choice between a few options).
        if (const auto dump = args.indexOf ("--dump-params"); dump >= 0 && dump + 1 < args.size())
        {
            Timer::callAfterDelay (12000, [this, id = args[dump + 1].getIntValue()]
            {
                if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                {
                    if (auto* m = main->getEngine().find (id); m != nullptr && m->processor() != nullptr)
                    {
                        for (auto* p : m->processor()->getParameters())
                        {
                            String line;
                            line << "PARAM " << p->getParameterIndex() << " [" << p->getName (60) << "] = " << p->getCurrentValueAsText();
                            const auto steps = p->getNumSteps();

                            if (steps >= 2 && steps <= 16)
                            {
                                line << "  {";

                                for (int i = 0; i < steps; ++i)
                                    line << (i ? ", " : "") << p->getText ((float) i / (float) (steps - 1), 40);

                                line << "}";
                            }

                            std::cout << line << std::endl;
                        }
                    }
                }

                quit();
            });
        }

        // `--test-note <midi note>` waits for plugins to load, plays one note and reports the levels it produced.
        if (const auto test = args.indexOf ("--test-note"); test >= 0 && test + 1 < args.size())
        {
            Timer::callAfterDelay (20000, [this, note = args[test + 1].getIntValue()]
            {
                if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                {
                    std::cout << "BEFORE " << main->getEngine().describeLevels() << std::endl;
                    main->getEngine().playTestNote (note);

                    Timer::callAfterDelay (300, [this]
                    {
                        if (auto* m = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                            std::cout << "AFTER  " << m->getEngine().describeLevels() << std::endl;

                        quit();
                    });
                }
            });
        }

        // `--preview-menu <file.png>` draws a sample popup menu (a heading, plain, highlighted, ticked and unavailable
        // rows, and a separator) into a picture, since a real menu is a window of its own that closes when the app
        // is not in front. `--preview-audio <file.png>` does the same for the contents of the Audio Settings window.
        if (const auto menu = args.indexOf ("--preview-menu"); menu >= 0 && menu + 1 < args.size())
        {
            Image picture (Image::ARGB, 520, 420, true);

            {
                Graphics g (picture);
                g.addTransform (AffineTransform::scale (2.0f));
                look.drawPopupMenuBackground (g, 260, 210);
                Rectangle<int> rows (1, 5, 258, 200);
                look.drawPopupMenuSectionHeader (g, rows.removeFromTop (18), "Plugin for Yash");
                look.drawPopupMenuItem (g, rows.removeFromTop (22), false, true, false, true, false, "Tone King Imperial MKII X", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (22), false, true, true, false, false, "Archetype Nolly X", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (22), false, true, false, false, true, "More", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (9), true, true, false, false, false, {}, {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (22), false, false, false, false, false, "Open plugin window", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (22), false, true, false, false, false, "Remove Yash", {}, nullptr, nullptr);
            }

            File file (args[menu + 1]);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat().writeImageToStream (picture, out);
        }

        if (const auto audio = args.indexOf ("--preview-audio"); audio >= 0 && audio + 1 < args.size())
            if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
            {
                AudioDeviceSelectorComponent selector (main->getEngine().deviceManager, 0, 256, 0, 256, true, false, false, false);
                selector.setSize (520, 480);
                Image picture (Image::ARGB, 1040, 960, true);

                {
                    Graphics g (picture);
                    g.fillAll (ui::panel);
                    g.addTransform (AffineTransform::scale (2.0f));
                    selector.paintEntireComponent (g, true);
                }

                File file (args[audio + 1]);
                file.deleteFile();
                FileOutputStream out (file);
                PNGImageFormat().writeImageToStream (picture, out);
            }

        // `--delay <milliseconds>` changes how long `--screenshot` waits before taking the picture (normally four seconds).
        const auto delay = args.indexOf ("--delay");

        if (index >= 0 && index + 1 < args.size())
        {
            Timer::callAfterDelay (delay >= 0 && delay + 1 < args.size() ? args[delay + 1].getIntValue() : 4000, [this, path = args[index + 1]]
            {
                if (auto* content = mainWindow->getContentComponent())
                {
                    const auto image = content->createComponentSnapshot (content->getLocalBounds(), true, 2.0f);
                    File file (path);
                    file.deleteFile();
                    FileOutputStream out (file);
                    PNGImageFormat().writeImageToStream (image, out);
                }

                quit();
            });
        }
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override              { quit(); }

private:
    struct MainWindow final : public DocumentWindow
    {
        explicit MainWindow (const String& name)
            : DocumentWindow (name, ui::background, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, false);
            setResizeLimits (1240, 660, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override           { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    BandLook look;
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (LiveRoomApplication)
