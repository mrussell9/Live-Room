#include "MainComponent.h"
#include "DrumNotesPanel.h"

/** Flat, quiet controls in place of JUCE's stock look. A control picks a variant with ui::setStyle
    (see MainComponent.h); anything without one gets the default filled button, menu, slider or tick box.
*/
struct BandLook final : public LookAndFeel_V4
{
    BandLook()
    {
        setDefaultSansSerifTypeface (ui::body().getTypefacePtr());   // for the parts JUCE draws itself, like Audio Settings
    }

    //==============================================================================
    void drawButtonBackground (Graphics& g, Button& b, const Colour& colour, bool over, bool down) override
    {
        const auto style = ui::styleOf (b);
        const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
        const auto enabled = b.isEnabled();
        const auto on = b.getToggleState();

        if (style == "gear")   // an icon alone: a soft disc appears under the pointer
        {
            if (over || down)
            {
                g.setColour (ui::text.withAlpha (down ? 0.16f : 0.08f));
                g.fillRoundedRectangle (area, ui::corner);
            }

            return;
        }

        if (style == "tab")   // half of a two-way switch: only the current half is raised
        {
            if (on || over)
            {
                g.setColour (on ? Colour (0xff383d4a) : Colours::white.withAlpha (0.04f));
                g.fillRoundedRectangle (area.reduced (2.0f), ui::corner - 1.0f);
            }

            return;
        }

        if (style == "nav")   // a row in a list: the current one is marked with an amber bar
        {
            if (on || over)
            {
                g.setColour (on ? ui::control : Colours::white.withAlpha (0.04f));
                g.fillRoundedRectangle (area, ui::corner);
            }

            if (on)
            {
                g.setColour (ui::accent);
                g.fillRoundedRectangle (area.getX() + 5.0f, area.getCentreY() - 7.0f, 3.0f, 14.0f, 1.5f);
            }

            return;
        }

        if (style == "transport")   // a read-out you can click, sunk like a display
        {
            const auto state = (int) b.getProperties()["state"];
            g.setColour (ui::well.brighter (over ? 0.06f : 0.0f));
            g.fillRoundedRectangle (area, ui::corner);
            g.setColour (state == 2 ? ui::red : state == 1 ? ui::green.withAlpha (0.8f) : ui::line.brighter (over ? 0.3f : 0.0f));
            g.drawRoundedRectangle (area, ui::corner, 1.0f);
            return;
        }

        if (style == "ghost" || style == "danger" || style == "previous" || style == "next")   // outlined, for secondary actions
        {
            const auto danger = style == "danger";

            if (enabled && (over || down))
            {
                g.setColour ((danger ? ui::red : ui::text).withAlpha (down ? 0.2f : 0.1f));
                g.fillRoundedRectangle (area, ui::corner);
            }

            g.setColour (! enabled ? ui::line.withAlpha (0.5f)
                         : danger  ? ui::red.withAlpha (over ? 0.85f : 0.5f)
                                   : ui::line.brighter (over ? 0.35f : 0.12f));
            g.drawRoundedRectangle (area, ui::corner, 1.0f);
            return;
        }

        const auto primary = style == "primary";
        auto fill = primary ? ui::accent : colour;

        if (! enabled)   fill = ui::control.withAlpha (0.4f);
        else if (down)   fill = fill.darker (0.2f);
        else if (over)   fill = fill.brighter (0.12f);

        g.setColour (fill);
        g.fillRoundedRectangle (area, ui::corner);

        if (! primary)
        {
            g.setColour (Colours::white.withAlpha (enabled ? 0.08f : 0.03f));
            g.drawRoundedRectangle (area, ui::corner, 1.0f);
        }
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
            const auto dir = style == "next" ? 1.0f : -1.0f;
            Path arrow;
            arrow.startNewSubPath (centre.x - dir * 2.5f, centre.y - 5.0f);
            arrow.lineTo (centre.x + dir * 2.5f, centre.y);
            arrow.lineTo (centre.x - dir * 2.5f, centre.y + 5.0f);
            g.setColour (ui::text.withAlpha (enabled ? (over ? 1.0f : 0.8f) : 0.22f));
            g.strokePath (arrow, PathStrokeType (1.7f, PathStrokeType::curved, PathStrokeType::rounded));
            return;
        }

        if (style == "transport")   // a light, what the transport is doing, and the tempo or recording time
        {
            const auto state = (int) b.getProperties()["state"];
            const auto colour = state == 2 ? ui::red : state == 1 ? ui::green : ui::dimText;
            auto r = area.reduced (12, 0);

            g.setColour (state == 0 ? ui::dimText.withAlpha (0.45f) : colour);
            g.fillEllipse (r.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
            r.removeFromLeft (8);

            Path arrow;
            const auto cx = (float) r.removeFromRight (10).getCentreX();
            arrow.startNewSubPath (cx - 3.5f, centre.y - 1.5f);
            arrow.lineTo (cx, centre.y + 2.0f);
            arrow.lineTo (cx + 3.5f, centre.y - 1.5f);
            g.setColour (ui::dimText.withAlpha (over ? 1.0f : 0.8f));
            g.strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
            r.removeFromRight (8);

            g.setColour (state == 0 ? ui::dimText : colour.brighter (0.2f));
            g.setFont (ui::caption());
            g.drawText (state == 2 ? "RECORDING" : state == 1 ? "PLAYING" : "TRANSPORT", r, Justification::centredLeft);
            g.setColour (ui::text);
            g.setFont (ui::font (12.5f, ui::Weight::bold));
            g.drawText (b.getButtonText(), r, Justification::centredRight);
            return;
        }

        if (style == "gear")   // the settings gear: a toothed ring with a hole
        {
            const auto centre = area.toFloat().getCentre();
            const auto outer = 8.2f, inner = 6.2f, hole = 2.7f;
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
            gear = gear.createPathWithRoundedCorners (1.2f);
            gear.addEllipse (centre.x - hole, centre.y - hole, hole * 2.0f, hole * 2.0f);
            gear.setUsingNonZeroWinding (false);   // so the middle is a hole

            g.setColour (ui::text.withAlpha (! enabled ? 0.3f : over ? 1.0f : 0.72f));
            g.fillPath (gear);
            return;
        }

        auto colour = b.findColour (on ? TextButton::textColourOnId : TextButton::textColourOffId);
        auto textArea = area.reduced (6, 0);
        auto justification = Justification::centred;

        if (style == "primary")      colour = ui::onAccent;
        else if (style == "tab")     colour = on ? ui::text : ui::dimText.brighter (over ? 0.5f : 0.0f);
        else if (style == "ghost")   colour = ui::text.withAlpha (over ? 1.0f : 0.88f);
        else if (style == "danger")  colour = Colour (0xffee857d);
        else if (style == "nav")
        {
            colour = on ? ui::text : ui::text.withAlpha (over ? 0.9f : 0.62f);
            textArea = area.withTrimmedLeft (18).withTrimmedRight (6);
            justification = Justification::centredLeft;
        }

        if (! enabled)
            colour = ui::dimText.withAlpha (0.42f);

        const auto font = style == "nav" && ! on ? ui::body() : ui::strong();
        g.setFont (font);
        g.setColour (colour);

        if (style == "play" || style == "record")   // a transport symbol before the word
        {
            const auto text = b.getButtonText();
            const auto textWidth = GlyphArrangement::getStringWidth (font, text);
            const auto x = centre.x - (10.0f + 8.0f + textWidth) * 0.5f;
            const auto symbol = Rectangle<float> (x, centre.y - 5.0f, 10.0f, 10.0f);
            const auto active = (bool) b.getProperties()["active"];

            if (style == "record")
            {
                g.setColour (active ? Colours::white : ui::red);
                g.fillEllipse (symbol);
            }
            else if (active)
            {
                g.fillRoundedRectangle (symbol.reduced (0.5f), 1.5f);
            }
            else
            {
                Path triangle;
                triangle.addTriangle (symbol.getX() + 1.0f, symbol.getY(), symbol.getRight(), symbol.getCentreY(), symbol.getX() + 1.0f, symbol.getBottom());
                g.fillPath (triangle);
            }

            g.setColour (colour);
            g.drawText (text, Rectangle<float> (x + 18.0f, 0.0f, textWidth + 2.0f, (float) area.getHeight()), Justification::centredLeft, false);
            return;
        }

        g.drawText (b.getButtonText(), textArea, justification, true);
    }

    //==============================================================================
    void drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool down) override
    {
        const auto style = ui::styleOf (b);
        const auto on = b.getToggleState();
        const auto alpha = b.isEnabled() ? 1.0f : 0.4f;

        if (style == "pill" || style == "mute" || style == "live")   // a switch drawn as a button that lights up
        {
            const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
            const auto lit = style == "mute" ? ui::red : ui::accent;

            if (on)
            {
                g.setColour ((down ? lit.darker (0.15f) : over ? lit.brighter (0.12f) : lit).withMultipliedAlpha (alpha));
                g.fillRoundedRectangle (area, ui::corner);
            }
            else
            {
                if (over || down)
                {
                    g.setColour (ui::text.withAlpha (down ? 0.16f : 0.08f));
                    g.fillRoundedRectangle (area, ui::corner);
                }

                g.setColour (ui::line.brighter (over ? 0.35f : 0.12f).withMultipliedAlpha (alpha));
                g.drawRoundedRectangle (area, ui::corner, 1.0f);
            }

            g.setColour ((on ? (style == "mute" ? Colours::white : ui::onAccent) : ui::text.withAlpha (over ? 0.95f : 0.66f)).withMultipliedAlpha (alpha));
            g.setFont (ui::strong());
            g.drawText (style == "live" ? String (on ? "Live" : "Off") : b.getButtonText(), b.getLocalBounds(), Justification::centred);
            return;
        }

        // A tick box with its label beside it.
        const auto box = Rectangle<float> (0.5f, ((float) b.getHeight() - 16.0f) * 0.5f, 16.0f, 16.0f);
        g.setColour ((on ? ui::accent : ui::well).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour ((on ? ui::accent : ui::line.brighter (over ? 0.6f : 0.3f)).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (box, 4.0f, 1.0f);

        if (on)
        {
            Path tick;
            tick.startNewSubPath (box.getX() + 4.0f, box.getCentreY() + 0.5f);
            tick.lineTo (box.getX() + 7.0f, box.getCentreY() + 3.5f);
            tick.lineTo (box.getRight() - 4.0f, box.getCentreY() - 3.5f);
            g.setColour (ui::onAccent.withMultipliedAlpha (alpha));
            g.strokePath (tick, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        g.setColour (ui::text.withMultipliedAlpha (alpha));
        g.setFont (ui::body());
        g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (24), Justification::centredLeft, true);
    }

    //==============================================================================
    void drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box) override
    {
        const auto area = Rectangle<float> (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f);

        // A menu with nothing to choose is drawn as a plain read-out, so it looks unavailable rather than broken.
        if (! box.isEnabled())
        {
            g.setColour (ui::line.withAlpha (0.5f));
            g.drawRoundedRectangle (area, ui::corner, 1.0f);
            return;
        }

        g.setColour (box.findColour (ComboBox::backgroundColourId));
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (box.isPopupActive() ? ui::accent.withAlpha (0.8f) : Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        Path arrow;
        const auto cx = (float) width - 14.0f, cy = (float) height * 0.5f;
        arrow.startNewSubPath (cx - 3.5f, cy - 1.5f);
        arrow.lineTo (cx, cy + 2.0f);
        arrow.lineTo (cx + 3.5f, cy - 1.5f);
        g.setColour (ui::dimText);
        g.strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    Font getComboBoxFont (ComboBox&) override   { return ui::body(); }

    void positionComboBoxText (ComboBox& box, Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - (box.isEnabled() ? 28 : 10), box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setMinimumHorizontalScale (1.0f);   // a name too long to fit is cut short, never squashed
    }

    void drawComboBoxTextWhenNothingSelected (Graphics& g, ComboBox& box, Label& label) override
    {
        g.setColour (ui::dimText.withAlpha (box.isEnabled() ? 1.0f : 0.75f));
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
    int getSliderThumbRadius (Slider&) override   { return 8; }

    Label* createSliderTextBox (Slider& slider) override
    {
        auto* label = LookAndFeel_V4::createSliderTextBox (slider);
        label->setFont (ui::strong());
        label->setMinimumHorizontalScale (1.0f);
        return label;
    }

    void drawLinearSlider (Graphics& g, int x, int y, int width, int height, float sliderPos, float minSliderPos, float maxSliderPos,
                           Slider::SliderStyle style, Slider& slider) override
    {
        if (style != Slider::LinearHorizontal && style != Slider::LinearVertical)
            return LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);

        const auto alpha = slider.isEnabled() ? 1.0f : 0.4f;
        const auto active = slider.isMouseOverOrDragging();

        if (style == Slider::LinearHorizontal)
        {
            const auto cy = (float) y + (float) height * 0.5f;
            const Rectangle<float> track ((float) x - 2.0f, cy - 2.0f, (float) width + 4.0f, 4.0f);

            if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0)   // a mark at 0 dB, where a double-click returns to
            {
                g.setColour (ui::dimText.withAlpha (0.6f * alpha));
                g.fillRect (Rectangle<float> (slider.getPositionOfValue (0.0) - 0.5f, cy - 8.0f, 1.0f, 4.0f));
            }

            g.setColour (ui::well);
            g.fillRoundedRectangle (track, 2.0f);
            g.setColour (Colours::white.withAlpha (0.06f));
            g.drawRoundedRectangle (track, 2.0f, 1.0f);
            g.setColour (ui::accent.withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (track.withRight (sliderPos), 2.0f);

            const auto thumb = Rectangle<float> (14.0f, 14.0f).withCentre ({ sliderPos, cy });
            g.setColour (Colours::black.withAlpha (0.35f));
            g.fillEllipse (thumb.expanded (1.0f));
            g.setColour ((active ? Colours::white : ui::text).withMultipliedAlpha (alpha));
            g.fillEllipse (thumb);
            return;
        }

        // A mixer fader: a groove, and a flat cap with a line across its middle.
        const auto cx = (float) x + (float) width * 0.5f;
        const Rectangle<float> groove (cx - 2.0f, (float) y - 2.0f, 4.0f, (float) height + 4.0f);
        g.setColour (ui::well);
        g.fillRoundedRectangle (groove, 2.0f);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (groove, 2.0f, 1.0f);
        g.setColour (ui::accent.withAlpha (0.55f * alpha));
        g.fillRoundedRectangle (groove.withTop (sliderPos), 2.0f);

        const auto cap = Rectangle<float> (26.0f, 14.0f).withCentre ({ cx, sliderPos });
        g.setColour (Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (cap.expanded (1.0f), 4.0f);
        g.setColour ((active ? Colours::white : Colour (0xffdcd9d2)).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (Colour (0xff15171c));
        g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() - 6.0f, 2.0f));
    }

    //==============================================================================
    Font getPopupMenuFont() override   { return ui::body(); }

    void drawPopupMenuBackground (Graphics& g, int width, int height) override
    {
        g.fillAll (ui::card);
        g.setColour (ui::line.brighter (0.15f));
        g.drawRect (0, 0, width, height);
    }

    void getIdealPopupMenuItemSize (const String& text, bool isSeparator, int standardHeight, int& idealWidth, int& idealHeight) override
    {
        LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, standardHeight, idealWidth, idealHeight);

        if (! isSeparator)
        {
            idealHeight = jmax (idealHeight, 26);   // rows roomy enough to hit without looking closely
            idealWidth += 14;
        }
    }

    void drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& name) override
    {
        g.setColour (ui::dimText);
        g.setFont (ui::caption());
        g.drawText (name.toUpperCase(), area.withTrimmedLeft (14).withTrimmedRight (8), Justification::centredLeft, true);
    }

    void drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const String& text, const String& shortcut,
                            const Drawable* icon, const Colour* textColour) override
    {
        if (isSeparator)
        {
            g.setColour (ui::line);
            g.fillRect (area.withSizeKeepingCentre (area.getWidth() - 20, 1));
            return;
        }

        const auto highlighted = isHighlighted && isActive;
        auto r = area.reduced (4, 1);

        if (highlighted)
        {
            g.setColour (ui::accent);
            g.fillRoundedRectangle (r.toFloat(), 4.0f);
        }

        const auto colour = highlighted ? ui::onAccent
                                        : (textColour != nullptr ? *textColour : ui::text).withMultipliedAlpha (isActive ? 1.0f : 0.38f);
        g.setColour (colour);
        const auto mark = r.removeFromLeft (24).toFloat();

        if (icon != nullptr)
        {
            icon->drawWithin (g, mark.reduced (4.0f), RectanglePlacement::centred | RectanglePlacement::onlyReduceInSize, 1.0f);
        }
        else if (isTicked)
        {
            Path tick;
            tick.startNewSubPath (mark.getCentreX() - 4.0f, mark.getCentreY() + 0.5f);
            tick.lineTo (mark.getCentreX() - 1.0f, mark.getCentreY() + 3.5f);
            tick.lineTo (mark.getCentreX() + 4.5f, mark.getCentreY() - 3.5f);
            g.strokePath (tick, PathStrokeType (1.7f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        if (hasSubMenu)
        {
            const auto cx = (float) r.removeFromRight (14).getCentreX(), cy = (float) r.getCentreY();
            Path arrow;
            arrow.startNewSubPath (cx - 2.0f, cy - 4.0f);
            arrow.lineTo (cx + 2.0f, cy);
            arrow.lineTo (cx - 2.0f, cy + 4.0f);
            g.strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        r.removeFromRight (6);
        g.setFont (getPopupMenuFont());
        g.drawText (text, r, Justification::centredLeft, true);

        if (shortcut.isNotEmpty())
        {
            g.setFont (ui::small());
            g.setColour (colour.withMultipliedAlpha (0.7f));
            g.drawText (shortcut, r, Justification::centredRight, true);
        }
    }

    //==============================================================================
    /** The panels that drop down from the bars (transport, MIDI, Connect): a plain dark card with a soft shadow. */
    void drawCallOutBoxBackground (CallOutBox& box, Graphics& g, const Path& path, Image& cachedImage) override
    {
        if (cachedImage.isNull())
        {
            cachedImage = { Image::ARGB, box.getWidth(), box.getHeight(), true };
            Graphics g2 (cachedImage);
            DropShadow (Colours::black.withAlpha (0.55f), 14, { 0, 4 }).drawForPath (g2, path);
        }

        g.setColour (Colours::black);
        g.drawImageAt (cachedImage, 0, 0);
        g.setColour (ui::card);
        g.fillPath (path);
        g.setColour (ui::line.brighter (0.25f));
        g.strokePath (path, PathStrokeType (1.0f));
    }
};

class LiveRoomApplication final : public JUCEApplication
{
public:
    const String getApplicationName() override       { return "Live Room"; }
    const String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }
    // A copy started with its own data folder (for testing) may run beside the real one.
    bool moreThanOneInstanceAllowed() override       { return SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty(); }

    void initialise (const String&) override
    {
        LookAndFeel::setDefaultLookAndFeel (&look);
        auto& lf = look;
        lf.setColour (ResizableWindow::backgroundColourId, ui::background);
        lf.setColour (TextButton::buttonColourId, ui::control);
        lf.setColour (TextButton::buttonOnColourId, ui::control);
        lf.setColour (TextButton::textColourOffId, ui::text);
        lf.setColour (TextButton::textColourOnId, ui::text);
        lf.setColour (ComboBox::backgroundColourId, ui::control);
        lf.setColour (ComboBox::textColourId, ui::text);
        lf.setColour (ComboBox::outlineColourId, Colours::white.withAlpha (0.08f));
        lf.setColour (PopupMenu::backgroundColourId, ui::card);
        lf.setColour (PopupMenu::textColourId, ui::text);
        lf.setColour (PopupMenu::highlightedBackgroundColourId, ui::accent);
        lf.setColour (PopupMenu::highlightedTextColourId, ui::onAccent);
        lf.setColour (Slider::thumbColourId, ui::text);
        lf.setColour (Slider::trackColourId, ui::accent);
        lf.setColour (Slider::backgroundColourId, ui::well);
        lf.setColour (Slider::textBoxTextColourId, ui::text);
        lf.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        lf.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        lf.setColour (Slider::textBoxHighlightColourId, ui::accent.withAlpha (0.4f));
        lf.setColour (ToggleButton::tickColourId, ui::accent);
        lf.setColour (ToggleButton::textColourId, ui::text);
        lf.setColour (Label::textColourId, ui::text);
        lf.setColour (Label::backgroundWhenEditingColourId, ui::well);
        lf.setColour (Label::outlineWhenEditingColourId, ui::accent);
        lf.setColour (TextEditor::backgroundColourId, ui::well);
        lf.setColour (TextEditor::textColourId, ui::text);
        lf.setColour (TextEditor::outlineColourId, ui::line);
        lf.setColour (TextEditor::focusedOutlineColourId, ui::accent);
        lf.setColour (TextEditor::highlightColourId, ui::accent.withAlpha (0.4f));
        lf.setColour (TextEditor::highlightedTextColourId, ui::text);
        lf.setColour (CaretComponent::caretColourId, ui::accent);
        lf.setColour (ScrollBar::thumbColourId, ui::line.brighter (0.3f));
        lf.setColour (ListBox::backgroundColourId, ui::well);
        lf.setColour (ListBox::outlineColourId, ui::line);
        lf.setColour (ListBox::textColourId, ui::text);
        lf.setColour (TooltipWindow::backgroundColourId, ui::well);
        lf.setColour (TooltipWindow::textColourId, ui::text);
        lf.setColour (TooltipWindow::outlineColourId, ui::line.brighter (0.2f));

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
            stage.setSend (1, 3, 0.5f);                 // mix 1 hears slot 3 at half level
            stage.setMix (2, true, 2.0f, false, false);
            stage.setMix (3, true, 1.0f, false, true);   // mix 3 is going to a single output, so it is folded to mono
            stage.setSend (3, 5, 1.0f);
            stage.setSend (2, 3, 4.0f);                 // mix 2 hears it far too loud, to exercise its limiter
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

        // `--phones`, `--transport` and `--midi` open that drop-down panel shortly after launch. With `--screenshot`
        // the panel is pinned open, because a normal one closes itself whenever the app is not in front.
        for (auto* panel : { "phones", "transport", "midi" })
            if (args.contains ("--" + String (panel)))
                Timer::callAfterDelay (1500, [this, pinned = index >= 0, name = String (panel)]
                {
                    if (auto* main = dynamic_cast<MainComponent*> (mainWindow->getContentComponent()))
                    {
                        if (pinned)                      main->pinPanel (name);
                        else if (name == "phones")       main->showPhones();
                        else if (name == "transport")    main->showTransport();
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
                look.drawPopupMenuSectionHeader (g, rows.removeFromTop (24), "Plugin for Yash");
                look.drawPopupMenuItem (g, rows.removeFromTop (26), false, true, false, true, false, "Tone King Imperial MKII X", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (26), false, true, true, false, false, "Archetype Nolly X", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (26), false, true, false, false, true, "More", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (9), true, true, false, false, false, {}, {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (26), false, false, false, false, false, "Open plugin window", {}, nullptr, nullptr);
                look.drawPopupMenuItem (g, rows.removeFromTop (26), false, true, false, false, false, "Remove Yash", {}, nullptr, nullptr);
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
