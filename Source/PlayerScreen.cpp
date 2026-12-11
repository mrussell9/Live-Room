#include "PlayerScreen.h"
#include "Art.h"
#include "PluginParameters.h"
#include "Presets.h"
#include "Studio/Studio.h"
#include "SuperiorState.h"

bool systemReducesMotion();   // Snapshot.mm

namespace
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");
const Colour amber { 0xfff0a24c };   // orange words (on the dark ground of a line, as in the mockup)

int widthOf (const String& text, const Font& font)   { return GlyphArrangement::getStringWidthInt (font, text) + 1; }

void chevron (Graphics& g, Point<float> c, int direction, Colour colour, float size = 3.5f)
{
    Path p;
    p.startNewSubPath (c.x - size * 0.5f * (float) direction, c.y - size);
    p.lineTo (c.x + size * 0.5f * (float) direction, c.y);
    p.lineTo (c.x - size * 0.5f * (float) direction, c.y + size);
    g.setColour (colour);
    g.strokePath (p, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
}

void headphones (Graphics& g, Rectangle<float> box, Colour colour)
{
    Path band;
    band.addCentredArc (box.getCentreX(), box.getY() + 6.5f, 4.6f, 4.6f, 0.0f, -MathConstants<float>::halfPi * 1.1f, MathConstants<float>::halfPi * 1.1f, true);
    g.setColour (colour);
    g.strokePath (band, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
    g.fillRoundedRectangle (box.getX() + 0.6f, box.getY() + 6.2f, 2.8f, 4.6f, 1.0f);
    g.fillRoundedRectangle (box.getRight() - 3.4f, box.getY() + 6.2f, 2.8f, 4.6f, 1.0f);
}

void windowIcon (Graphics& g, Rectangle<float> box, Colour colour)
{
    const auto r = box.withSizeKeepingCentre (12.0f, 10.0f);
    g.setColour (colour);
    g.drawRoundedRectangle (r.reduced (0.5f), 1.5f, 1.2f);
    g.fillRect (r.withHeight (3.0f).reduced (1.0f, 0.0f));
}

void personIcon (Graphics& g, Rectangle<float> box, Colour colour)
{
    const auto c = box.getCentre();
    g.setColour (colour);
    g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ c.x, c.y - 3.0f }));
    Path body;
    body.addPieSegment (Rectangle<float> (11.0f, 11.0f).withCentre ({ c.x, c.y + 6.0f }), -MathConstants<float>::halfPi, MathConstants<float>::halfPi, 0.0f);
    g.fillPath (body);
}

void lamp (Graphics& g, Point<float> c, Colour colour, bool hollow = false, float size = 6.0f)
{
    const auto r = Rectangle<float> (size, size).withCentre (c);
    g.setColour (colour);
    hollow ? g.drawEllipse (r.reduced (0.5f), 1.0f) : g.fillEllipse (r);
}

void muteLetter (Graphics& g, Rectangle<int> area, bool on, bool over, bool enabled)
{
    ChannelStrip::Letter m;
    m.letter = "M";
    m.lit = ui::mute;
    m.dim = ui::muteDim;
    m.state = on ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
    m.enabled = enabled;
    ChannelStrip::drawLetter (g, area, m, over);
}

/** Each plugin's presets, read from disk once. */
const Array<presets::Preset>& presetsOf (const String& plugin)
{
    static std::map<String, Array<presets::Preset>> lists;
    auto found = lists.find (plugin);

    if (found == lists.end())
        found = lists.emplace (plugin, presets::listFor (plugin)).first;

    return found->second;
}

var boxOf (Rectangle<int> r)
{
    auto* o = new DynamicObject();
    o->setProperty ("x", r.getX());
    o->setProperty ("y", r.getY());
    o->setProperty ("w", r.getWidth());
    o->setProperty ("h", r.getHeight());
    return var (o);
}
}

//==============================================================================
/** A control drawn by a function. A Button, so VoiceOver can read and press it; it never takes the keyboard by a click. */
class PlayerScreen::Item final : public Button
{
public:
    explicit Item (const String& id)  : Button (id)   { setWantsKeyboardFocus (false); setMouseCursor (MouseCursor::PointingHandCursor); }

    void paintButton (Graphics& g, bool over, bool down) override   { if (draw != nullptr) draw (g, *this, over && isEnabled(), down && isEnabled()); }

    /** The help line's words, which are VoiceOver's too. */
    void says (const String& name, const String& text)
    {
        if (getTitle() != name || getProperties()[ui::helpTextId].toString() != text)
        {
            setTitle (name);
            ui::setHelp (*this, name + (name.endsWithChar ('.') ? "" : "."), text);
        }
    }

    static void ground (Graphics& g, Rectangle<int> area, bool over, bool down, bool on, bool enabled)
    {
        const auto r = area.toFloat().reduced (0.5f);
        g.setColour (! enabled ? ui::bg3 : on ? (over ? ui::litHover : ui::lit) : down ? ui::bg2 : over ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (r, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (r, ui::corner, 1.0f);
    }

    std::function<void (Graphics&, Item&, bool over, bool down)> draw;
};

//==============================================================================
/** S3: Whole room, who it is, their instruments, Sound, Preset, Own window | their mix, the Main mix level, Player settings. */
class PlayerScreen::Header final : public Component
{
public:
    explicit Header (PlayerScreen& s)  : screen (s), engine (s.engine)
    {
        setFocusContainerType (FocusContainerType::focusContainer);

        for (auto* c : { &back, &sound, &preset, &window, &mix, &settings })
            addAndMakeVisible (c);

        back.draw = [] (Graphics& g, Item& b, bool over, bool down)
        {
            Item::ground (g, b.getLocalBounds(), over, down, false, true);
            chevron (g, { 12.0f, (float) b.getHeight() * 0.5f }, -1, ui::text1);
            g.setColour (ui::text1);
            g.setFont (ui::strong());
            g.drawText ("Whole room", b.getLocalBounds().withTrimmedLeft (20), Justification::centredLeft, false);
        };
        back.says ("Whole room", "Back to the whole band." + dot + "Click");
        back.onClick = [this] { if (screen.onBack != nullptr) screen.onBack(); };

        sound.draw = [this] (Graphics& g, Item& b, bool over, bool down) { paintMenu (g, b, over, down, soundText, {}); };
        sound.onClick = [this] { screen.showPluginMenu(); };
        preset.draw = [this] (Graphics& g, Item& b, bool over, bool down) { paintMenu (g, b, over, down, presetText, presetEdited ? String ("edited") : String()); };
        preset.onClick = [this] { screen.showPresetMenu(); };

        window.draw = [this] (Graphics& g, Item& b, bool over, bool down)
        {
            const auto on = windowOpen;
            Item::ground (g, b.getLocalBounds(), over, down, on, true);
            const auto colour = on ? ui::textOnLit : ui::text1;
            auto r = b.getLocalBounds();
            windowIcon (g, (windowWords ? r.removeFromLeft (26) : r).toFloat(), colour);

            if (windowWords)
            {
                g.setColour (colour);
                g.setFont (ui::strong());
                g.drawText (windowText(), r, Justification::centredLeft, false);
            }
        };
        window.onClick = [this] { screen.toggleOwnWindow(); };

        mix.draw = [this] (Graphics& g, Item& b, bool over, bool down)
        {
            if (over)
            {
                g.setColour (Colours::white.withAlpha (down ? 0.12f : 0.07f));
                g.fillRoundedRectangle (b.getLocalBounds().toFloat().reduced (0.5f), ui::corner);
            }

            auto r = b.getLocalBounds().reduced (6, 0);
            headphones (g, r.removeFromLeft (12).toFloat().withSizeKeepingCentre (12.0f, 12.0f), over ? ui::text1 : ui::text2);
            r.removeFromLeft (5);

            if (deaf)
                lamp (g, r.removeFromRight (7).toFloat().getCentre(), ui::warn);

            g.setColour (over ? ui::text1 : ui::text2);
            g.setFont (ui::body());
            g.drawText (mixText, r, Justification::centredLeft, false);
        };
        mix.onClick = [this]
        {
            if (auto* p = screen.player(); p != nullptr && screen.onOpenMix != nullptr)
                screen.onOpenMix (p->id, p->mixOutput < 0);
        };

        settings.draw = [this] (Graphics& g, Item& b, bool over, bool down)
        {
            const auto on = screen.settingsOpen;
            Item::ground (g, b.getLocalBounds(), over, down, on, true);
            const auto colour = on ? ui::textOnLit : ui::text1;
            auto r = b.getLocalBounds();

            if (inputNeedsIt)
                lamp (g, settingsWords ? r.removeFromLeft (18).toFloat().getCentre().translated (2.0f, 0.0f) : Point<float> ((float) r.getRight() - 6.0f, 6.0f), ui::warn);

            if (settingsWords)
            {
                g.setColour (colour);
                g.setFont (ui::strong());
                g.drawText ("Player settings", r, Justification::centred, false);
            }
            else
            {
                personIcon (g, r.toFloat(), colour);
            }
        };
        settings.onClick = [this] { if (screen.onToggleSettings != nullptr) screen.onToggleSettings(); };

        addAndMakeVisible (level);
        level.setRange (-60.0, 12.0, 0.1);
        level.setDoubleClickReturnValue (true, 0.0);
        level.setTextBoxStyle (Slider::TextBoxRight, false, 62, ui::controlHeight);
        level.textFromValueFunction = [] (double v) { return ChannelStrip::decibels ((float) v); };
        level.valueFromTextFunction = [this] (const String& t) { auto db = (float) level.getValue(); ChannelStrip::parseDecibels (t, db); return (double) db; };
        level.setWantsKeyboardFocus (false);
        level.onValueChange = [this]
        {
            if (auto* m = screen.member())
            {
                engine.setGainDb (*m, (float) level.getValue());
                engine.touch();
            }
        };
    }

    /** One instrument: its dot, its name, its state, and M inside it (the shown one's, or while it is muted). */
    struct Tab
    {
        Tab() : show ("instrument"), mute ("mute") {}
        int id = 0;
        Item show, mute;
        String name;
        bool shown = false, standby = false, muted = false, words = false;
        Colour lampColour;
        int textWidth = 0;
        Rectangle<int> area;
    };

    void fill()
    {
        auto* m = screen.member();
        auto* p = screen.player();

        if (m == nullptr || p == nullptr)
            return;

        setTitle (p->name);
        name = p->name;
        identity = screen.colourOf != nullptr ? screen.colourOf (*p) : ui::text3;
        const auto recording = screen.recording();

        Array<Member*> theirs;

        for (auto* c : engine.members)
            if (c->id == p->id || c->ownerId == p->id)
                theirs.add (c);

        String now;

        for (auto* c : theirs)
            now << c->id << ",";

        if (now != shownTabs)
        {
            shownTabs = now;
            tabs.clear();

            for (auto* c : theirs)
            {
                auto* t = tabs.add (new Tab());
                const auto id = c->id;
                t->id = id;
                addAndMakeVisible (t->show);
                addChildComponent (t->mute);
                t->show.onClick = [this, id] { if (screen.onInstrument != nullptr) screen.onInstrument (id); };
                t->mute.onClick = [this, id]
                {
                    if (auto* c2 = engine.find (id))
                        engine.setMuted (*c2, ! c2->muted);

                    screen.refresh();
                };
                t->show.draw = [t] (Graphics& g, Item& b, bool over, bool)
                {
                    auto r = b.getLocalBounds().withTrimmedLeft (9);
                    lamp (g, r.removeFromLeft (6).toFloat().getCentre(), t->lampColour, t->standby);
                    r.removeFromLeft (6);
                    g.setFont (ui::body());
                    g.setColour (t->shown || over ? ui::text1 : ui::text2);
                    g.drawText (t->name, r.removeFromLeft (t->textWidth), Justification::centredLeft, false);

                    if (t->standby && t->words)
                    {
                        g.setColour (ui::text3);
                        g.drawText ("standby", r.withTrimmedLeft (6), Justification::centredLeft, false);
                    }
                };
                t->mute.draw = [t] (Graphics& g, Item& b, bool over, bool) { muteLetter (g, b.getLocalBounds(), t->muted, over, b.isEnabled()); };
            }
        }

        for (int i = 0; i < tabs.size(); ++i)
        {
            auto* t = tabs[i];
            auto* c = engine.find (t->id);

            if (c == nullptr)
                continue;

            const auto why = needs::whatIsWrong (engine, *c);
            t->name = engine.instrumentName (*c);
            t->textWidth = widthOf (t->name, ui::body());
            t->shown = c->id == m->id;
            t->standby = c->standby;
            t->muted = c->muted;
            t->lampColour = needs::isProblem (why) && ! c->standby ? ui::warn : c->standby ? ui::text3 : why == needs::Why::loading ? ui::tick : ui::mon;
            t->show.says (t->name + (c->standby ? ", on standby" : ", live") + (tabs.size() > 1 ? ", " + String (i + 1) + " of " + String (tabs.size()) : String()),
                          t->shown ? needs::shortWords (engine, *c) : "Click: show it here" + String (c->standby ? " (it does not go live)" : ""));
            t->mute.setVisible (t->shown || t->muted);
            t->mute.setEnabled (! c->standby);
            t->mute.setTitle ("Mute " + needs::possessive (engine, *c) + " for everyone");
            ui::setHelp (t->mute, "Mute for everyone.", "Nobody hears " + needs::possessive (engine, *c) + ", in the room or in any headphones. A take still records it." + dot + "Click");
        }

        const auto state = screen.state();
        const auto failed = state == State::failed || state == State::missing;
        soundText = m->plugin ? m->plugin->name : String ("No plugin");
        sound.setEnabled (! recording);
        sound.says ("Sound", recording ? String ("Not while recording: press Stop first.")
                                       : m->plugin ? "The plugin that makes " + p->name + "'s sound: " + soundText + "." + dot + "Click: choose another" : "No plugin chosen." + dot + "Click: choose one");
        preset.setVisible (m->plugin.has_value() && screen.preset.readable);
        presetText = screen.preset.name.isNotEmpty() ? screen.preset.name : String ("None");
        presetEdited = screen.preset.edited && screen.preset.name.isNotEmpty();
        preset.setEnabled (! recording && ! failed && m->processor() != nullptr);
        preset.says ("Preset", recording ? String ("Not while recording: press Stop first.") : presetText + (presetEdited ? ", edited." : ".") + dot + "Click: choose another");

        windowOpen = state == State::ownWindow;
        drawnAt = 1.0f;
        if (state == State::plugin)
            drawnAt = screen.plugin->wholeFits() ? jmin (1.0f, screen.plugin->scale()) : 0.0f;
        window.setVisible (state == State::plugin || windowOpen || state == State::noWindow || state == State::elsewhere);
        window.says (windowText(), (drawnAt >= 0.995f ? String() : soundText + (drawnAt > 0.0f ? " is drawn at " + String (roundToInt (drawnAt * 100.0f)) + " % here." : " does not fit here whole.") + dot)
                                   + "Click: " + (windowOpen ? "show it here again" : "open it in a window of its own") + dot + "Cmd Return");

        mixText = p->name + "'s mix";
        mix.setVisible (p->mixIndex >= 0);
        deaf = p->mixIndex >= 0 && p->mixOutput < 0;
        mix.says (mixText, deaf ? p->name + " hears nothing: no headphones chosen." + dot + "Click: choose headphones, on the Mixes tab"
                                : "What " + p->name + " hears in their headphones." + dot + "Click: open it on the Mixes tab");

        level.setTitle (needs::possessive (engine, *m) + " in the Main mix");
        ui::setHelp (level, "In the Main mix.", "How loud " + needs::possessive (engine, *m) + " " + needs::isOrAre (engine, *m) + " in the Main mix. Headphones have their own mixes." + dot + "Drag" + dot + "Double-click: 0 dB");

        if (! level.isMouseButtonDown (true))
            level.setValue (m->gainDb, dontSendNotification);

        inputNeedsIt = false;

        for (auto& n : needs::of (engine, *p, needs::Take::now (engine, screen.pretendTake)))
            inputNeedsIt = inputNeedsIt || n.fix == needs::Fix::input;

        settings.says ("Player settings", "Name, place, instruments and input." + dot + "Click: " + (screen.settingsOpen ? "close" : "open"));
        layout();
        repaint();
    }

    String windowText() const   { return ! windowOpen && drawnAt < 0.995f ? "Open full size" : "Own window"; }

    void paintMenu (Graphics& g, Item& b, bool over, bool down, const String& text, const String& extra)
    {
        const auto on = b.isEnabled();
        Item::ground (g, b.getLocalBounds(), over, down, false, on);
        auto r = b.getLocalBounds().reduced (7, 0);
        const auto c = r.removeFromRight (8).toFloat().getCentre();
        Path arrow;
        arrow.addTriangle (c.x - 3.0f, c.y - 1.6f, c.x + 3.0f, c.y - 1.6f, c.x, c.y + 1.8f);
        g.setColour (on ? ui::text3 : ui::textOff);
        g.fillPath (arrow);
        r.removeFromRight (4);
        g.setFont (ui::body());

        if (extra.isNotEmpty() && r.getWidth() > widthOf (extra, ui::body()) + 46)
            g.drawText (extra, r.removeFromRight (widthOf (extra, ui::body()) + 6), Justification::centredRight, false);

        g.setColour (on ? ui::text1 : ui::textOff);
        g.drawText (text, r, Justification::centredLeft, true);
    }

    void layout()
    {
        /*  What gives way, in this order (S3): Sound and Preset down to 84; the words of Player settings and, unless it
            reads Open full size, of Own window; with three instruments or more "standby" on the tabs not shown. */
        auto bar = getLocalBounds().withTrimmedBottom (1).reduced (8, 0);
        const auto words = ui::body();
        captionFont = ui::caption();
        constexpr int gap = 6, divide = 13, letter = 18, smallest = 84, widest = 190;
        const auto backWidth = 20 + widthOf ("Whole room", ui::strong()) + 9;
        const auto nameWidth = 4 + 9 + widthOf (name, ui::title()) + 6;
        const auto hasPreset = preset.isVisible();
        const auto menuWants = [&] (const String& text, int extra) { return jlimit (smallest, widest, widthOf (text, words) + 7 + 7 + 8 + 4 + 4 + extra); };
        const auto soundWants = menuWants (soundText, 0), presetWants = menuWants (presetText, presetEdited ? widthOf ("edited", words) + 8 : 0);
        const auto soundCaption = widthOf ("Sound", captionFont) + 5, presetCaption = widthOf ("Preset", captionFont) + 5;
        mainCaption = widthOf ("In the Main mix", captionFont) + 6;
        const auto levelWidth = 78 + 4 + 62;

        const auto tabWidth = [&] (const Tab& t, bool withWords)
        {
            return 9 + 6 + 6 + t.textWidth + (t.standby && withWords ? 6 + widthOf ("standby", words) : 0) + (t.mute.isVisible() ? 7 + letter : 0) + 9;
        };
        const auto showsWords = [&] (const Tab& t, int dropped) { return dropped < 2 || t.shown || tabs.size() < 3; };
        const auto needed = [&] (int dropped)
        {
            auto w = backWidth + gap + nameWidth;

            for (auto* t : tabs)
                w += tabWidth (*t, showsWords (*t, dropped));

            w += divide + soundCaption + smallest + gap + (hasPreset ? presetCaption + smallest + gap : 0);

            if (window.isVisible())
                w += (dropped < 1 || windowText() != "Own window" ? 26 + widthOf (windowText(), ui::strong()) + 8 : 26) + gap;

            if (mix.isVisible())
                w += 6 + 12 + 5 + widthOf (mixText, words) + (deaf ? 12 : 0) + 6 + divide;

            return w + mainCaption + levelWidth + divide + (dropped < 1 ? widthOf ("Player settings", ui::strong()) + 18 + (inputNeedsIt ? 12 : 0) : 26);
        };

        int dropped = 0;

        while (dropped < 2 && needed (dropped) > bar.getWidth())
            ++dropped;

        // what is left over goes to Sound and Preset, up to their whole names
        auto spare = jmax (0, bar.getWidth() - needed (dropped));
        auto soundWidth = smallest, presetWidth = smallest;
        const auto soundMore = soundWants - smallest, presetMore = hasPreset ? presetWants - smallest : 0;

        if (soundMore + presetMore <= spare)
        {
            soundWidth += soundMore;
            presetWidth += presetMore;
        }
        else if (soundMore + presetMore > 0)
        {
            const auto first = jmin (soundMore, jmax (spare - presetMore, spare / 2));
            soundWidth += first;
            presetWidth += jmin (presetMore, spare - first);
        }

        settingsWords = dropped < 1;
        windowWords = dropped < 1 || windowText() != "Own window";
        dividers.clearQuick();

        const auto put = [] (Component& c, Rectangle<int> r, int h = ui::controlHeight) { c.setBounds (r.withSizeKeepingCentre (r.getWidth(), h)); };
        const auto line = [&] (bool right)
        {
            auto r = right ? bar.removeFromRight (divide) : bar.removeFromLeft (divide);
            dividers.add (r.getCentreX());
        };

        put (back, bar.removeFromLeft (backWidth));
        bar.removeFromLeft (gap);
        nameArea = bar.removeFromLeft (nameWidth);

        for (auto* t : tabs)
        {
            t->words = showsWords (*t, dropped);
            auto r = bar.removeFromLeft (tabWidth (*t, t->words));
            t->area = r;

            if (t->mute.isVisible())
                put (t->mute, r.withTrimmedRight (9).removeFromRight (letter), letter);

            t->show.setBounds (t->mute.isVisible() ? r.withTrimmedRight (9 + letter + 3) : r);
        }

        line (false);
        soundCaptionArea = bar.removeFromLeft (soundCaption);
        put (sound, bar.removeFromLeft (soundWidth));
        bar.removeFromLeft (gap);

        if (hasPreset)
        {
            presetCaptionArea = bar.removeFromLeft (presetCaption);
            put (preset, bar.removeFromLeft (presetWidth));
            bar.removeFromLeft (gap);
        }
        else
        {
            presetCaptionArea = {};
        }

        if (window.isVisible())
            put (window, bar.removeFromLeft (windowWords ? 26 + widthOf (windowText(), ui::strong()) + 8 : 26));

        // from the right
        put (settings, bar.removeFromRight (settingsWords ? widthOf ("Player settings", ui::strong()) + 18 + (inputNeedsIt ? 12 : 0) : 26));
        line (true);
        put (level, bar.removeFromRight (levelWidth));
        mainCaptionArea = bar.removeFromRight (mainCaption);

        if (mix.isVisible())
        {
            line (true);
            put (mix, bar.removeFromRight (6 + 12 + 5 + widthOf (mixText, words) + (deaf ? 12 : 0) + 6));
        }

        overflow = jmax (0, (window.isVisible() ? window.getRight() : (hasPreset ? preset.getRight() : sound.getRight())) - (mix.isVisible() ? mix.getX() : mainCaptionArea.getX()));
    }

    void resized() override   { layout(); }

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg3);
        g.setColour (ui::lineDark);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);

        for (const auto x : dividers)
            g.fillRect (x, 0, 1, getHeight() - 1);

        auto r = nameArea.withHeight (getHeight() - 1).withY (0);
        g.setColour (identity);
        g.fillRect (r.removeFromLeft (4));
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (name, r.withTrimmedLeft (9), Justification::centredLeft, false);

        if (tabs.size() > 1)   // (the shown one is underlined, not lit: showing an instrument does not switch it on)
            for (auto* t : tabs)
                if (t->shown)
                {
                    g.setColour (ui::text1);
                    g.fillRect (t->area.getX(), getHeight() - 3, t->area.getWidth(), 2);
                }

        g.setFont (captionFont);
        g.setColour (ui::text3);
        g.drawText ("Sound", soundCaptionArea, Justification::centredLeft, false);
        g.drawText ("Preset", presetCaptionArea, Justification::centredLeft, false);
        g.drawText ("In the Main mix", mainCaptionArea, Justification::centredLeft, false);
    }

    PlayerScreen& screen;
    Engine& engine;
    Item back { "back" }, sound { "sound" }, preset { "preset" }, window { "window" }, mix { "mix" }, settings { "settings" };
    Slider level { Slider::LinearHorizontal, Slider::TextBoxRight };
    OwnedArray<Tab> tabs;
    String shownTabs, name, soundText, presetText, mixText;
    Colour identity;
    Font captionFont { ui::caption() };
    float drawnAt = 1.0f;
    bool presetEdited = false, windowOpen = false, windowWords = true, settingsWords = true, deaf = false, inputNeedsIt = false;
    int mainCaption = 0, overflow = 0;
    Rectangle<int> nameArea, soundCaptionArea, presetCaptionArea, mainCaptionArea;
    Array<int> dividers;
};

//==============================================================================
/** S7: a headline, a sentence, one or two buttons and a small line, in the middle of the body. */
class PlayerScreen::Message final : public Component
{
public:
    Message()
    {
        for (auto* b : { &first, &second })
        {
            addChildComponent (b);
            b->setWantsKeyboardFocus (false);
        }

        ui::setStyle (first, "primary");
        // (a copy is run: what a button does may fill this again while it runs)
        first.onClick = [this] { if (const auto act = firstAct) act(); };
        second.onClick = [this] { if (const auto act = secondAct) act(); };
    }

    void set (const String& newTitle, const String& newText, const String& newSmall, bool isWaiting,
              const String& firstText = {}, std::function<void()> onFirst = {}, const String& firstHelp = {},
              const String& secondText = {}, std::function<void()> onSecond = {}, const String& secondHelp = {})
    {
        title = newTitle;
        text = newText;
        small = newSmall;
        waiting = isWaiting;
        first.setButtonText (firstText);
        second.setButtonText (secondText);
        firstAct = std::move (onFirst);
        secondAct = std::move (onSecond);
        ui::setHelp (first, firstText, firstHelp);
        ui::setHelp (second, secondText, secondHelp);
        first.setVisible (firstText.isNotEmpty());
        second.setVisible (secondText.isNotEmpty());
        setTitle (title + " " + text);
        resized();
        repaint();
    }

    void resized() override
    {
        const auto width = jmin (520, getWidth() - 40);
        const auto lines = linesOf (text, ui::body(), width);
        const auto buttons = first.isVisible();
        const auto tall = (waiting ? 34 : 0) + 26 + (text.isNotEmpty() ? 8 + lines * 19 : 0) + (buttons ? 16 + 26 : 0) + (small.isNotEmpty() ? 12 + 17 : 0);
        auto r = getLocalBounds().withSizeKeepingCentre (width, tall);
        ring = waiting ? r.removeFromTop (34).withTrimmedBottom (12) : Rectangle<int>();
        titleArea = r.removeFromTop (26);
        textArea = {};

        if (text.isNotEmpty())
        {
            r.removeFromTop (8);
            textArea = r.removeFromTop (lines * 19);
        }

        if (buttons)
        {
            r.removeFromTop (16);
            auto row = r.removeFromTop (26);
            const auto a = buttonWidth (first), b = second.isVisible() ? buttonWidth (second) : 0;
            row = row.withSizeKeepingCentre (a + (b > 0 ? 8 + b : 0), 26);
            first.setBounds (row.removeFromLeft (a));

            if (b > 0)
                second.setBounds (row.removeFromRight (b));
        }

        smallArea = small.isNotEmpty() ? r.withTrimmedTop (12) : Rectangle<int>();
    }

    void paint (Graphics& g) override
    {
        if (waiting)
        {
            const auto box = ring.toFloat().withSizeKeepingCentre (20.0f, 20.0f);
            g.setColour (ui::bg5);
            g.drawEllipse (box, 2.0f);
            const auto turn = systemReducesMotion() ? 0.0f : (float) (Time::getMillisecondCounter() % 1000) / 1000.0f * MathConstants<float>::twoPi;
            Path arc;
            arc.addCentredArc (box.getCentreX(), box.getCentreY(), 10.0f, 10.0f, turn, 0.0f, MathConstants<float>::halfPi, true);
            g.setColour (ui::text1);
            g.strokePath (arc, PathStrokeType (2.0f));
        }

        g.setColour (ui::text1);
        g.setFont (ui::font (17.0f, ui::Weight::bold));
        g.drawText (title, titleArea, Justification::centred, true);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawFittedText (text, textArea, Justification::centredTop, 4, 1.0f);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (small, smallArea, Justification::centred, true);
    }

    static int buttonWidth (TextButton& b)   { return widthOf (b.getButtonText(), ui::strong()) + 24; }

    static int linesOf (const String& sentence, const Font& font, int width)
    {
        if (sentence.isEmpty())
            return 0;

        GlyphArrangement glyphs;
        glyphs.addJustifiedText (font, sentence, 0.0f, 0.0f, (float) jmax (60, width), Justification::topLeft);
        return jmax (1, roundToInt (glyphs.getBoundingBox (0, -1, true).getHeight() / font.getHeight()));
    }

    String title, text, small;
    bool waiting = false;
    TextButton first, second;
    std::function<void()> firstAct, secondAct;
    Rectangle<int> ring, titleArea, textArea, smallArea;
};

//==============================================================================
/** S6: a player without a plugin. Is this one ready to play? Four readings, each a link to the one place that changes it. */
class PlayerScreen::Plain final : public Component
{
public:
    explicit Plain (PlayerScreen& s)  : screen (s), engine (s.engine)
    {
        for (auto* b : { &live, &choose, &mix })
        {
            addChildComponent (b);
            b->setWantsKeyboardFocus (false);
        }

        live.onClick = [this] { if (screen.onMakeLive != nullptr) screen.onMakeLive (screen.shownId); };
        choose.onClick = [this] { if (screen.onPluginMenu != nullptr) screen.onPluginMenu (screen.shownId, choose.getScreenBounds()); };
        mix.onClick = [this] { openMix (false); };
        ui::setHelp (choose, "Choose a plugin.", "An amp, an effect or an instrument for this sound." + dot + "Click");
    }

    enum class Look { good, bad, quiet };

    struct Row final
    {
        explicit Row (const String& id) : item (id) {}
        Item item;
        String caption, text;
        Look look = Look::good;
        bool meter = false;
        std::function<void()> go;
    };

    void openMix (bool outputs)
    {
        if (auto* p = screen.player(); p != nullptr && screen.onOpenMix != nullptr)
            screen.onOpenMix (p->id, outputs);
    }

    Row& row (const String& id, const String& caption, const String& what, Look look, const String& help, std::function<void()> go)
    {
        auto* r = used < rows.size() ? rows[used] : rows.add (new Row (id));
        ++used;

        if (r->item.getParentComponent() == nullptr)
        {
            addAndMakeVisible (r->item);
            r->item.draw = [this, r] (Graphics& g, Item& b, bool over, bool) { paintRow (g, *r, b.getLocalBounds(), over); };
            r->item.onClick = [r] { if (const auto act = r->go) act(); };
        }

        r->caption = caption;
        r->text = what;
        r->look = look;
        r->meter = false;
        r->go = std::move (go);
        r->item.setVisible (true);
        r->item.says (caption + ": " + what, help);
        return *r;
    }

    void fill()
    {
        auto* m = screen.member();
        auto* p = screen.player();

        if (m == nullptr || p == nullptr)
            return;

        picture = art::sprite (m->type, m->model).image;
        const auto words = needs::instrumentWords (engine, *m), whose = needs::possessive (engine, *m), are = needs::isOrAre (engine, *m);
        const auto why = needs::whatIsWrong (engine, *m);
        const auto silent = why == needs::Why::plugin;   // keys or drums with nothing to sound through
        const auto recording = screen.recording();
        const auto take = needs::Take::now (engine, screen.pretendTake);
        const auto id = m->id;

        if (m->standby)
        {
            String instead;

            if (auto* other = engine.find (p->activeId != 0 ? p->activeId : p->id); other != nullptr && other != m && ! other->standby)
                instead = " instead of the " + needs::instrumentWords (engine, *other);

            title = whose + " " + are + " on standby.";
            text = needs::isMany (engine, *m) ? "Nobody hears them, and a take does not record them. Make them live to play them" + instead + "."
                                              : "Nobody hears it, and a take does not record it. Make it live to play it" + instead + ".";
        }
        else if (silent)
        {
            title = whose + " " + (are == "are" ? "make" : "makes") + " no sound yet.";
            text = m->type == InstrumentType::drums ? "Choose a drum plugin to play through." : "Choose a keyboard plugin to play through.";
        }
        else
        {
            title = p->name + (m->source ? "'s " + words + " plays" : m->type == InstrumentType::vocals ? " sings" : " plays") + " without a plugin.";
            text = "The sound goes to the headphones and the recording as it comes in. A plugin can add to it.";
        }

        used = 0;
        const auto toInput = [this, id] { if (screen.onFixInput != nullptr) screen.onFixInput (id); };
        const auto toPlugin = [this] { if (screen.onPluginMenu != nullptr) screen.onPluginMenu (screen.shownId, choose.getScreenBounds()); };
        const auto noInput = m->inputChannel < 0;

        row ("input", "Input", silent ? (m->type == InstrumentType::drums ? "Only needed for the drum module's own sounds" : "Only needed if the keyboard has its own sounds")
                                      : noInput ? "No input chosen" : "Set to " + engine.inputName (m->inputChannel),
             silent ? Look::quiet : noInput ? (m->standby ? Look::quiet : Look::bad) : Look::good, "Click: Input, in Player settings", toInput);

        meterRow = nullptr;

        if (! m->standby)
        {
            auto& r = row ("sound", "Sound coming in", silent ? "No sound until you choose a plugin" : m->muted ? "Muted for everyone" : "Nothing yet. Play something.",
                           Look::quiet, silent ? "Click: choose a plugin" : "How much of it arrives." + dot + "Click: Input, in Player settings", silent ? std::function<void()> (toPlugin) : toInput);
            r.meter = ! silent && ! m->muted && ! noInput;

            if (noInput && ! silent)
                r.text = "Nothing yet. Choose an input first.";

            meterRow = r.meter ? &r : nullptr;
        }

        if (p->mixIndex >= 0)
            row ("headphones", "Headphones", p->mixOutput < 0 ? String ("No headphones chosen") : "Hears through " + Engine::outputName (p->mixOutput),
                 p->mixOutput < 0 ? Look::bad : Look::good, "Click: Hears through, on the Mixes tab", [this] { openMix (true); });

        if (! m->standby)
        {
            const auto in = take.recording ? take.has (engine, *m) : engine.studio().wouldRecordInBandTake (m->uid);
            row ("take", "Record take", take.recording ? (in ? "Being recorded" : "Not being recorded") : in ? "Will be recorded" : "Will not be recorded",
                 in ? Look::good : Look::bad, in ? "Record take, top right, records the whole band." : silent ? "Click: choose a plugin" : "Click: choose an input",
                 in ? std::function<void()>() : silent ? std::function<void()> (toPlugin) : toInput);
        }

        for (int i = used; i < rows.size(); ++i)
            rows[i]->item.setVisible (false);

        live.setVisible (m->standby);
        live.setEnabled (! recording);
        ui::setHelp (live, "Make live.", recording ? String ("Not while recording: press Stop first.") : "The " + words + (are == "are" ? " sound" : " sounds") + " instead of what is live now." + dot + "Click");
        choose.setVisible (true);
        choose.setEnabled (! recording);
        ui::setStyle (choose, m->standby ? "" : "primary");
        ui::setStyle (live, "primary");
        mix.setButtonText ("Open " + p->name + "'s mix");
        ui::setHelp (mix, "Open " + p->name + "'s mix.", "What " + p->name + " hears in their headphones." + dot + "Click: open it on the Mixes tab");
        mix.setVisible (p->mixIndex >= 0);
        resized();
        repaint();
    }

    void tick()
    {
        auto* m = screen.member();

        if (m == nullptr || meterRow == nullptr)
            return;

        const auto now = ui::meterPosition (m->sendLevel);
        const auto held = peak.update (now);

        if (m->sendLevel >= 0.999f)
            tooLoudUntil = Time::getMillisecondCounter() + 8000;

        const auto loud = tooLoudUntil != 0 && Time::getMillisecondCounter() < tooLoudUntil;

        if (std::exchange (tooLoud, loud) != loud)
            repaint();

        if (std::abs (now - level) > 0.002f || ! approximatelyEqual (held, shownPeak))
        {
            level = now;
            shownPeak = held;
            meterRow->item.repaint();
        }
    }

    void paintRow (Graphics& g, Row& r, Rectangle<int> area, bool over)
    {
        g.setColour (over ? ui::bg3 : ui::bg2);
        g.fillRect (area);
        auto a = area.reduced (12, 0);
        const auto sounding = r.meter && level > 0.02f;
        lamp (g, a.removeFromLeft (7).toFloat().getCentre(), r.look == Look::bad ? ui::warn : r.look == Look::good || sounding ? ui::mon : ui::text3, r.look == Look::quiet && ! sounding, 7.0f);
        a.removeFromLeft (10);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawText (r.caption, a.removeFromLeft (116), Justification::centredLeft, false);

        if (r.go != nullptr)
            chevron (g, a.removeFromRight (8).toFloat().getCentre(), 1, over ? ui::text1 : ui::text2);

        a.removeFromRight (8);

        if (sounding)
            return ui::drawMeter (g, a.toFloat().withSizeKeepingCentre ((float) a.getWidth(), 7.0f), level, false, shownPeak);

        g.setColour (r.look == Look::bad ? amber : r.look == Look::quiet ? ui::text2 : ui::text1);
        g.drawText (r.text, a, Justification::centredLeft, true);

        if (over && r.go != nullptr)
            g.fillRect (a.getX(), a.getCentreY() + 8, jmin (a.getWidth(), widthOf (r.text, ui::body())), 1);
    }

    void resized() override
    {
        constexpr int rowHeight = 34;
        auto area = getLocalBounds().reduced (24, 16);
        const auto sideWidth = jmin (500, area.getWidth() * 62 / 100);
        const auto picWidth = jmin (area.getWidth() * 30 / 100, area.getWidth() - sideWidth - 24);
        const auto gap = jmax (16, area.getWidth() * 4 / 100);
        area = area.withSizeKeepingCentre (jmin (area.getWidth(), picWidth + gap + sideWidth), area.getHeight());
        pictureArea = area.removeFromLeft (picWidth).withSizeKeepingCentre (picWidth, area.getHeight() * 82 / 100);
        area.removeFromLeft (gap);

        const auto lines = Message::linesOf (text, ui::body(), area.getWidth());
        const auto tall = 26 + 6 + lines * 19 + 14 + 26 + 18 + used * rowHeight + 2 + 24 + (mix.isVisible() ? 26 : 0);
        auto r = area.withSizeKeepingCentre (area.getWidth(), jmin (tall, area.getHeight()));
        titleArea = r.removeFromTop (26);
        r.removeFromTop (6);
        textArea = r.removeFromTop (lines * 19);
        r.removeFromTop (14);
        auto buttons = r.removeFromTop (26);

        for (auto* b : { &live, &choose })
            if (b->isVisible())
            {
                b->setBounds (buttons.removeFromLeft (Message::buttonWidth (*b)));
                buttons.removeFromLeft (8);
            }

        r.removeFromTop (18);
        listArea = r.removeFromTop (used * rowHeight + 2);
        auto list = listArea.reduced (1);

        for (int i = 0; i < used; ++i)
            rows[i]->item.setBounds (list.removeFromTop (rowHeight).withTrimmedBottom (i + 1 < used ? 1 : 0));

        tooLoudArea = r.removeFromTop (24);
        mix.setBounds (r.removeFromTop (26).withWidth (Message::buttonWidth (mix)));
    }

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg1);

        if (picture.isValid())
            g.drawImage (picture, pictureArea.toFloat(), RectanglePlacement::centred);

        g.setColour (ui::text1);
        g.setFont (ui::font (17.0f, ui::Weight::bold));
        g.drawText (title, titleArea, Justification::centredLeft, true);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawFittedText (text, textArea, Justification::topLeft, 3, 1.0f);
        g.setColour (ui::lineSoft);
        g.fillRect (listArea);

        if (tooLoud)
        {
            g.setColour (amber);
            g.setFont (ui::small());
            g.drawText ("Too loud at the input. Turn that input's knob on the audio interface down a little.", tooLoudArea, Justification::centredLeft, true);
        }
    }

    PlayerScreen& screen;
    Engine& engine;
    OwnedArray<Row> rows;
    Row* meterRow = nullptr;
    int used = 0;
    Image picture;
    String title, text;
    TextButton live { "Make live" }, choose { "Choose a plugin..." }, mix;
    ui::PeakHold peak;
    float level = 0.0f, shownPeak = 0.0f;
    uint32 tooLoudUntil = 0;
    bool tooLoud = false;
    Rectangle<int> pictureArea, titleArea, textArea, listArea, tooLoudArea;
};

//==============================================================================
/** What is behind the plugin, and its name until it is there. A click on it does nothing (a near miss of a knob). */
class PlayerScreen::Ground final : public Component
{
public:
    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg1);
        g.setColour (ui::text3);
        g.setFont (ui::heading());
        g.drawText (words, getLocalBounds(), Justification::centred, true);
    }

    void say (const String& w)   { if (words != w) { words = w; repaint(); } }

    String words;
};

//==============================================================================
PlayerScreen::PlayerScreen (Engine& e)  : engine (e)
{
    header = std::make_unique<Header> (*this);
    message = std::make_unique<Message>();
    plain = std::make_unique<Plain> (*this);
    ground = std::make_unique<Ground>();
    addAndMakeVisible (*ground);
    plugin = PluginPlace::make (engine);
    addChildComponent (*plugin);
    plugin->onChange = [this] { fill(); };
    addChildComponent (*message);
    addChildComponent (*plain);
    addAndMakeVisible (*header);
    setVisible (false);
}

PlayerScreen::~PlayerScreen()   { stopTimer(); }

bool PlayerScreen::recording() const   { return pretendTake || engine.studio().isRecording(); }

Member* PlayerScreen::player() const
{
    auto* m = member();
    return m != nullptr && m->ownerId != 0 ? engine.find (m->ownerId) : m;
}

PlayerScreen::State PlayerScreen::state() const
{
    auto* m = member();

    if (m == nullptr)                     return State::none;
    if (! m->plugin)                      return State::plain;
    if (m->loading)                       return State::loading;
    if (m->processor() == nullptr)        return m->loadFailure == LoadFailure::missing ? State::missing : m->loadError.isNotEmpty() ? State::failed : State::loading;
    if (engine.editors.placeOf (*m) == PluginEditors::Place::ownWindow)   return State::ownWindow;
    if (pretendElsewhere || ! plugin->canShowPlugins())                   return State::elsewhere;
    if (plugin->state() == PluginPlace::State::noEditor)                  return State::noWindow;
    return State::plugin;
}

void PlayerScreen::setHome (Rectangle<int> area)
{
    if (home != area)
    {
        home = area;
        place();
    }
}

void PlayerScreen::show (int instrumentId, bool animate)
{
    auto* m = engine.find (instrumentId);

    if (m == nullptr)
        return goAway (animate);

    const auto wasShown = std::exchange (shownId, m->id);
    const auto first = ! wanted;
    wanted = true;

    if (wasShown != shownId)
    {
        openingSince = Time::getMillisecondCounterHiRes();
        readPreset (true);
    }

    if (first)
    {
        fades = systemReducesMotion();
        from = progress;
        startedAt = Time::getMillisecondCounterHiRes();
        setAtRest (false);

        if (! animate)
            from = progress = 1.0f;

        moving = animate;
        setVisible (true);
        toFront (false);
    }

    plugin->setMember (m->plugin ? shownId : 0);
    place();
    fill();

    if (moving)
    {
        startTimerHz (60);
    }
    else
    {
        setAtRest (true);

        if (first && onArrived != nullptr)
            onArrived();
    }

    AccessibilityHandler::postAnnouncement (player()->name + ", " + engine.instrumentName (*m) + ". " + (m->plugin ? m->plugin->name : String ("No plugin")) + ".", AccessibilityHandler::AnnouncementPriority::medium);
}

void PlayerScreen::goAway (bool animate)
{
    if (! wanted)
        return;

    wanted = false;
    setAtRest (false);
    fades = systemReducesMotion();
    from = progress;
    startedAt = Time::getMillisecondCounterHiRes();
    moving = true;
    AccessibilityHandler::postAnnouncement ("The whole room.", AccessibilityHandler::AnnouncementPriority::medium);

    if (animate)
        return startTimerHz (60);

    startedAt = 0.0;
    timerCallback();
}

void PlayerScreen::timerCallback()
{
    // the slide: by the clock, so a late frame never makes it longer
    const auto t = jlimit (0.0, 1.0, (Time::getMillisecondCounterHiRes() - startedAt) / (double) (fades ? fadeMs : slideMs));
    const auto eased = (float) (1.0 - std::pow (1.0 - t, 3.0));
    progress = from + ((wanted ? 1.0f : 0.0f) - from) * eased;
    place();

    if (t < 1.0)
        return;

    stopTimer();
    moving = false;

    if (wanted)
    {
        setAtRest (true);

        if (onArrived != nullptr)
            onArrived();
    }
    else
    {
        shownId = 0;
        plugin->setMember (0);
        setVisible (false);

        if (onGone != nullptr)
            onGone();
    }
}

void PlayerScreen::place()
{
    setAlpha (fades ? progress : 1.0f);
    setBounds (fades ? home : home.translated (roundToInt ((float) home.getWidth() * (1.0f - progress)), 0));
}

void PlayerScreen::setAtRest (bool now)
{
    atRest = now;
    plugin->setAtRest (now);
}

void PlayerScreen::cover (const String& reason)
{
    plugin->cover (reason);
}

void PlayerScreen::uncover (const String& reason)
{
    plugin->uncover (reason);
}

void PlayerScreen::setSettings (Component* panel, int width)
{
    settings = panel;
    settingsWidth = width;

    if (panel != nullptr && panel->getParentComponent() != this)
        addAndMakeVisible (panel);

    settingsOpen = panel != nullptr;
    resized();
    header->fill();
}

void PlayerScreen::refresh()
{
    if (shownId == 0)
        return;

    if (member() == nullptr)
        return;   // (the Stage, whose selection it was, says what is shown next)

    plugin->setMember (member()->plugin ? shownId : 0);
    readPreset (false);
    fill();
}

void PlayerScreen::tick()
{
    if (shownId == 0 || member() == nullptr)
        return;

    ++ticks;
    plain->tick();

    if (message->isVisible() && message->waiting)
        message->repaint (message->ring);

    if (ticks % 10 == 0)   // (its own window closed by hand, a load that ended, a mute from a phone: nobody tells)
        fill();

    if (ticks % 60 == 0)
        readPreset (false);
}

void PlayerScreen::fill()
{
    auto* m = member();
    auto* p = player();

    if (m == nullptr || p == nullptr)
        return;

    const auto now = state();
    const auto id = m->id;
    const auto whose = needs::possessive (engine, *m), are = needs::isOrAre (engine, *m);
    const auto name = m->plugin ? m->plugin->name : String();
    const auto taking = recording();
    const auto chooseAnother = [this] { if (onPluginMenu != nullptr) onPluginMenu (shownId, message->second.isVisible() ? message->second.getScreenBounds() : message->first.getScreenBounds()); };
    const String chooseHelp = "Another plugin in its place.";

    switch (now)
    {
        case State::loading:
            message->set (name + " is loading.", whose + " " + are + " silent until it is ready. The rest of the band can play.", {}, true);
            break;

        case State::failed:
            if (taking)
                message->set (whose + " " + are + " silent.", name + " could not be loaded. Press Stop, then load it again.", {}, false);
            else
                message->set (whose + " " + are + " silent.", name + " could not be loaded.", "If it fails again, choose another. Your settings are kept until you do.", false,
                              "Load it again", [this, id] { if (auto* c = engine.find (id)) { engine.loadPluginAgain (*c); refresh(); } }, m->loadError,
                              "Choose another...", chooseAnother, chooseHelp);
            break;

        case State::missing:
            if (taking)
                message->set (whose + " " + are + " silent.", name + " is not installed on this Mac. Press Stop, then choose another.", {}, false);
            else
                message->set (whose + " " + are + " silent.", name + " is not installed on this Mac. Install it and open Live Room again, and it comes back with its settings.", {}, false,
                              "Choose another...", chooseAnother, chooseHelp);
            break;

        case State::ownWindow:
            message->set (name + " is open in its own window.", "It is still playing. Close that window to have it here again.", {}, false,
                          "Bring it to the front", [this, id] { if (auto* c = engine.find (id)) engine.openEditor (*c); }, "Its window, above the others.",
                          "Show it here", [this, id] { if (auto* c = engine.find (id)) { engine.editors.closeOwnWindow (*c); refresh(); } }, "Closes its window and shows the plugin here.");
            break;

        case State::noWindow:
            message->set (name + " has no window.", "It plays all the same.", {}, false, "Show its controls as a list", [this, id] { if (auto* c = engine.find (id)) engine.openEditor (*c); }, "Its settings, in a window of its own.");
            break;

        case State::elsewhere:
            message->set (name + " opens in its own window.", "It is playing all the same.", {}, false, "Open its window", [this, id] { if (auto* c = engine.find (id)) { engine.openEditor (*c); refresh(); } }, "The plugin, above Live Room.");
            break;

        case State::plain:
        case State::plugin:
        case State::none:
            break;
    }

    message->setVisible (now != State::plain && now != State::plugin && now != State::none);
    plain->setVisible (now == State::plain);

    if (now == State::plain)
        plain->fill();

    plugin->setVisible (now == State::plugin);
    const auto waiting = now == State::plugin && plugin->state() == PluginPlace::State::opening && plugin->pluginBounds().isEmpty();
    ground->say (waiting ? (Time::getMillisecondCounterHiRes() - openingSince > 1000.0 ? "Opening " + name + "..." : name) : String());

    header->fill();
}

void PlayerScreen::paint (Graphics& g)   { g.fillAll (ui::bg1); }

void PlayerScreen::resized()
{
    auto area = getLocalBounds();
    header->setBounds (area.removeFromTop (headerHeight));

    if (settings != nullptr)
        settings->setBounds (area.removeFromRight (settingsWidth));

    body = area;
    ground->setBounds (body);
    message->setBounds (body);
    plain->setBounds (body);
    plugin->setBounds (body);
}

//==============================================================================
void PlayerScreen::readPreset (bool force)
{
    /*  Neural DSP: which of its preset files its settings match (asked every 2 s while it is shown). Superior Drummer:
        its kit as last read; whether it was edited is read from its settings only when the player is opened and after a
        preset was chosen, since reading them holds this thread for 4 ms or so. */
    auto* m = member();

    if (m == nullptr || ! m->plugin)
    {
        preset = {};
        return;
    }

    const auto changed = force || presetOf != m->id;
    presetOf = m->id;
    PresetState now;

    if (isSuperior (*m))
    {
        const auto& kits = superior::kitPresets();
        now.readable = ! kits.isEmpty();
        now.name = m->seenPreset.upToFirstOccurrenceOf ("|", false, false);
        now.edited = ! changed && now.name == preset.name && preset.edited;
        now.index = changed ? -1 : preset.index;

        if (changed && m->processor() != nullptr)
        {
            const auto kit = superior::describe (superior::read (*m->processor()));

            if (kit.valid)
            {
                now.name = kit.preset;
                now.edited = kit.altered;
                now.index = superior::currentPreset (kit);
            }
        }
    }
    else
    {
        const auto& list = presetsOf (m->plugin->name);
        now.readable = ! list.isEmpty();

        if (now.readable && m->processor() != nullptr)
            if (const auto status = presets::statusOf (*m->processor(), list); isPositiveAndBelow (status.index, list.size()))
            {
                now.name = list.getReference (status.index).name;
                now.index = status.index;
                now.edited = status.edited;
            }
    }

    const auto same = now.readable == preset.readable && now.edited == preset.edited && now.name == preset.name && now.index == preset.index;
    preset = now;

    if (! same)
        header->fill();
}

void PlayerScreen::showPluginMenu()
{
    if (onPluginMenu != nullptr)
        onPluginMenu (shownId, header->sound.getScreenBounds());
}

void PlayerScreen::showPresetMenu()
{
    auto* m = member();

    if (m == nullptr || ! m->plugin || recording())
        return;

    readPreset (true);
    PopupMenu menu;
    std::vector<std::pair<String, PopupMenu>> groups;   // in the order they come
    String current;

    const auto add = [&] (int index, const String& name, const String& group)
    {
        auto at = std::find_if (groups.begin(), groups.end(), [&] (auto& g) { return g.first == group; });

        if (at == groups.end())
            at = groups.insert (groups.end(), { group, PopupMenu() });

        at->second.addItem (index + 1, name, true, index == preset.index);

        if (index == preset.index)
            current = group;
    };

    if (isSuperior (*m))
    {
        const auto& kits = superior::kitPresets();

        for (int i = 0; i < kits.size(); ++i)
            add (i, kits.getReference (i).name, kits.getReference (i).group);
    }
    else
    {
        const auto& list = presetsOf (m->plugin->name);

        for (int i = 0; i < list.size(); ++i)
            add (i, list.getReference (i).name, list.getReference (i).group);
    }

    for (auto& [group, items] : groups)
    {
        if (groups.size() == 1)   menu = items;
        else                      menu.addSubMenu (group, items, true, nullptr, group == current);
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (header->preset.getScreenBounds()).withMinimumWidth (header->preset.getWidth()),
                        [safe = SafePointer<PlayerScreen> (this), id = m->id] (int chosen)
    {
        if (safe != nullptr && chosen > 0 && safe->shownId == id)
            safe->loadPreset (chosen - 1);
    });
}

void PlayerScreen::loadPreset (int index)
{
    // (as the phone's preset command: Remote.cpp)
    auto* m = member();

    if (m == nullptr || m->processor() == nullptr || ! m->plugin || recording())
        return;

    auto loaded = false;
    String name;

    if (isSuperior (*m))
    {
        if (const auto& kits = superior::kitPresets(); isPositiveAndBelow (index, kits.size()))
        {
            name = kits.getReference (index).name;
            loaded = superior::loadPreset (*m->processor(), kits.getReference (index));

            if (loaded)
                engine.syncDrumSettings (*m, true);
        }
    }
    else if (const auto& list = presetsOf (m->plugin->name); isPositiveAndBelow (index, list.size()))
    {
        name = list.getReference (index).name;
        loaded = presets::load (*m->processor(), list.getReference (index));
    }

    if (loaded)
        engine.touch();
    else if (say != nullptr)
        say (name + " could not be loaded. The sound is as it was.");

    readPreset (true);
    fill();
}

void PlayerScreen::toggleOwnWindow()
{
    auto* m = member();

    if (m == nullptr || m->processor() == nullptr)
        return;

    if (engine.editors.placeOf (*m) == PluginEditors::Place::ownWindow)   engine.editors.closeOwnWindow (*m);
    else                                                                  engine.openEditor (*m);

    refresh();
}

//==============================================================================
var PlayerScreen::describe() const
{
    auto* o = new DynamicObject();
    static const char* const names[] { "none", "plain", "loading", "failed", "missing", "ownWindow", "noWindow", "elsewhere", "plugin" };
    o->setProperty ("open", isOpen());
    o->setProperty ("arrived", hasArrived());
    o->setProperty ("visible", isVisible());
    o->setProperty ("shown", shownId);
    o->setProperty ("state", names[(int) state()]);
    o->setProperty ("bounds", boxOf (getBounds()));
    o->setProperty ("body", boxOf (body));
    o->setProperty ("settings", settings != nullptr);
    o->setProperty ("sound", header->soundText);
    o->setProperty ("preset", preset.name);
    o->setProperty ("presetEdited", preset.edited);
    o->setProperty ("presetShown", header->preset.isVisible());
    o->setProperty ("window", header->window.isVisible() ? header->windowText() : String());
    o->setProperty ("level", header->level.getValue());
    o->setProperty ("overflow", header->overflow);
    o->setProperty ("settingsWords", header->settingsWords);
    o->setProperty ("ground", ground->words);
    Array<var> tabs, rows;

    for (auto* t : header->tabs)
    {
        auto* v = new DynamicObject();
        v->setProperty ("id", t->id);
        v->setProperty ("name", t->name);
        v->setProperty ("shown", t->shown);
        v->setProperty ("standby", t->standby);
        v->setProperty ("muteShown", t->mute.isVisible());
        v->setProperty ("warns", t->lampColour == ui::warn);
        v->setProperty ("area", boxOf (t->area));
        tabs.add (var (v));
    }

    o->setProperty ("tabs", tabs);
    auto* items = new DynamicObject();

    for (auto* c : { &header->back, &header->sound, &header->preset, &header->window, &header->mix, &header->settings })
        if (c->isVisible())
            items->setProperty (c->getName(), boxOf (c->getBounds()));

    items->setProperty ("level", boxOf (header->level.getBounds()));
    o->setProperty ("items", var (items));

    if (message->isVisible())
    {
        auto* v = new DynamicObject();
        v->setProperty ("title", message->title);
        v->setProperty ("text", message->text);
        v->setProperty ("small", message->small);
        v->setProperty ("first", message->first.isVisible() ? message->first.getButtonText() : String());
        v->setProperty ("second", message->second.isVisible() ? message->second.getButtonText() : String());
        o->setProperty ("message", var (v));
    }

    if (plain->isVisible())
    {
        for (int i = 0; i < plain->used; ++i)
        {
            auto* v = new DynamicObject();
            v->setProperty ("caption", plain->rows[i]->caption);
            v->setProperty ("text", plain->rows[i]->text);
            v->setProperty ("warns", plain->rows[i]->look == Plain::Look::bad);
            rows.add (var (v));
        }

        o->setProperty ("title", plain->title);
        o->setProperty ("text", plain->text);
        o->setProperty ("rows", rows);
        o->setProperty ("makeLive", plain->live.isVisible());
    }

    o->setProperty ("plugin", plugin->describe());
    return var (o);
}

String PlayerScreen::test (const StringArray& w)
{
    const auto press = [] (Button& b) { if (b.isVisible() && b.isEnabled() && b.onClick != nullptr) { b.onClick(); return String(); } return String ("not to be pressed"); };

    if (w[0] == "plugin")   // plugin <words>: for the plugin's place
    {
        auto rest = w;
        rest.remove (0);
        return plugin->test (rest);
    }

    if (w[0] == "elsewhere")   // elsewhere on | off: as in a copy that cannot show a plugin here
    {
        pretendElsewhere = w[1] != "off";
        refresh();
        return {};
    }

    if (w[0] == "press")
    {
        if (w[1] == "back")       return press (header->back);
        if (w[1] == "window")     return press (header->window);
        if (w[1] == "settings")   return press (header->settings);
        if (w[1] == "mix")        return press (header->mix);
        if (w[1] == "first")      return message->isVisible() ? press (message->first) : String ("no message");
        if (w[1] == "second")     return message->isVisible() ? press (message->second) : String ("no message");
        if (w[1] == "live")       return press (plain->live);

        for (auto* t : header->tabs)
        {
            if (w[1] == "tab" && t->id == w[2].getIntValue())    return press (t->show);
            if (w[1] == "mute" && t->id == w[2].getIntValue())   return press (t->mute);
        }

        for (int i = 0; i < plain->used; ++i)
            if (w[1] == "row" && i == w[2].getIntValue() && plain->rows[i]->go != nullptr)
                return plain->rows[i]->go(), String();
    }
    else if (w[0] == "level")    { header->level.setValue (w[1].getDoubleValue(), sendNotificationSync); return {}; }
    else if (w[0] == "preset")   { loadPreset (w[1].getIntValue()); return {}; }

    return "unknown: screen " + w.joinIntoString (" ");
}

//==============================================================================
class ThinStrip::Entry final : public Button
{
public:
    Entry (ThinStrip& s, int id)  : Button ("player"), strip (s), playerId (id)
    {
        setWantsKeyboardFocus (false);
        setMouseCursor (MouseCursor::PointingHandCursor);
        addAndMakeVisible (mute);
        mute.setWantsKeyboardFocus (false);
        mute.onClick = [this]
        {
            if (auto* m = live())
                strip.engine.setMuted (*m, ! m->muted);

            strip.refresh();
        };
        onClick = [this] { if (strip.onPlayer != nullptr) strip.onPlayer (playerId); };
    }

    struct Mute final : public Button
    {
        Mute() : Button ("mute") {}
        void paintButton (Graphics& g, bool over, bool) override   { muteLetter (g, getLocalBounds().withSizeKeepingCentre (18, 18), on, over, isEnabled()); }
        bool on = false;
    };

    /** The player's instrument being played (a singer: their microphone). */
    Member* live() const
    {
        Member* found = nullptr;

        for (auto* m : strip.engine.members)
            if ((m->id == playerId || m->ownerId == playerId) && ! m->standby && (found == nullptr || (found->type == InstrumentType::vocals && m->type != InstrumentType::vocals)))
                found = m;

        return found;
    }

    void fill()
    {
        auto* p = strip.engine.find (playerId);

        if (p == nullptr)
            return;

        name = p->name;
        identity = strip.colourOf != nullptr ? strip.colourOf (*p) : ui::text3;
        const auto warning = strip.warningOf != nullptr ? strip.warningOf (playerId) : String();
        warns = warning.isNotEmpty();
        auto* m = live();
        mute.on = m != nullptr && m->muted;
        mute.setEnabled (m != nullptr);
        const auto whose = m != nullptr ? needs::possessive (strip.engine, *m) : name;
        mute.setTitle ("Mute " + whose + " for everyone");
        ui::setHelp (mute, "Mute for everyone.", "Nobody hears " + whose + ", in the room or in any headphones. A take still records it." + dot + "Click");
        setTitle (name + (warns ? ", " + warning : String()));
        ui::setHelp (*this, name + ".", (warns ? warning + "." + dot : String()) + (playerId == strip.selected ? "Their screen is open." : "Click: go to " + name));
        layout();
        repaint();
    }

    void tick()
    {
        auto* m = live();
        const auto now = m != nullptr && ! m->muted ? ui::meterPosition (m->sendLevel) : 0.0f;
        const auto held = peak.update (now);

        if (std::abs (now - level) > 0.004f || std::abs (held - shownPeak) > 0.002f)
        {
            level = now;
            shownPeak = held;
            repaint (meterArea);
        }
    }

    void layout()
    {
        // the name is never cut: the meter gives way, down to 12 wide, then goes
        auto r = getLocalBounds().withTrimmedLeft (3 + 7).withTrimmedRight (7);
        const auto wants = widthOf (name, ui::strong());
        nameArea = r.removeFromLeft (jmin (wants, r.getWidth() - 18 - 9 - (warns ? 10 : 0)));
        dotArea = warns ? r.removeFromLeft (10) : Rectangle<int>();
        const auto meterWidth = r.getWidth() - 9 - 18 - 6;
        meterArea = meterWidth >= 12 ? r.removeFromRight (jmin (46, meterWidth)).withSizeKeepingCentre (jmin (46, meterWidth), 6) : Rectangle<int>();

        if (! meterArea.isEmpty())
            r.removeFromRight (6);

        mute.setBounds (r.removeFromRight (18).withSizeKeepingCentre (18, 18));
    }

    void resized() override   { layout(); }

    void paintButton (Graphics& g, bool over, bool) override
    {
        const auto chosen = strip.selected == playerId;
        g.setColour (chosen ? ui::bg3 : over ? ui::bg3 : ui::bg2);
        g.fillRect (getLocalBounds());
        g.setColour (identity);
        g.fillRect (getLocalBounds().withWidth (3));
        g.setColour (chosen ? ui::sel : over ? ui::text3 : ui::lineDark);
        g.drawRect (getLocalBounds(), 1);
        g.setColour (ui::text1);
        g.setFont (ui::strong());
        g.drawText (name, nameArea.expanded (1, 0), Justification::centredLeft, false);

        if (warns)
            lamp (g, dotArea.toFloat().getCentre().translated (1.0f, 0.0f), ui::warn);

        if (! meterArea.isEmpty())
            ui::drawMeter (g, meterArea.toFloat(), level, false, shownPeak);
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            return Button::mouseDown (e);

        if (strip.onContext != nullptr)
            strip.onContext (playerId);
    }

    ThinStrip& strip;
    const int playerId;
    Mute mute;
    String name;
    Colour identity;
    bool warns = false;
    float level = 0.0f, shownPeak = 0.0f;
    ui::PeakHold peak;
    Rectangle<int> nameArea, dotArea, meterArea;
};

ThinStrip::ThinStrip (Engine& e)  : engine (e)   { setTitle ("The band"); setFocusContainerType (FocusContainerType::focusContainer); }
ThinStrip::~ThinStrip() = default;

void ThinStrip::setPlayers (const Array<int>& ids, int firstOutside)
{
    Array<int> now;

    for (auto* e : entries)
        now.add (e->playerId);

    if (now != ids || outsideFrom != firstOutside)
    {
        outsideFrom = firstOutside;
        entries.clear();

        for (const auto id : ids)
            addAndMakeVisible (entries.add (new Entry (*this, id)));

        resized();
    }

    refresh();
}

void ThinStrip::setSelected (int id)
{
    if (std::exchange (selected, id) != id)
        refresh();
}

void ThinStrip::refresh()   { for (auto* e : entries) e->fill(); }
void ThinStrip::tick()      { for (auto* e : entries) e->tick(); }

void ThinStrip::resized()
{
    constexpr int gap = 6;
    auto r = getLocalBounds().withTrimmedTop (1).reduced (8, 5);
    const auto n = entries.size();

    if (n == 0)
        return;

    // equal widths, as wide as the window allows (at most 240); the divider before those not in the room takes a gap more
    const auto width = jmin (240, (r.getWidth() - gap * (n - 1) - (outsideFrom > 0 ? gap : 0)) / n);

    for (int i = 0; i < n; ++i)
    {
        if (i == outsideFrom && i > 0)
            r.removeFromLeft (gap);

        entries[i]->setBounds (r.removeFromLeft (width));
        r.removeFromLeft (gap);
    }
}

void ThinStrip::paint (Graphics& g)
{
    g.fillAll (ui::bg1);
    g.setColour (ui::lineSoft);
    g.fillRect (0, 0, getWidth(), 1);

    if (isPositiveAndBelow (outsideFrom, entries.size()) && outsideFrom > 0)
        g.fillRect (entries[outsideFrom]->getX() - 7, 7, 1, getHeight() - 14);
}

var ThinStrip::describe() const
{
    Array<var> list;

    for (auto* e : entries)
    {
        auto* o = new DynamicObject();
        o->setProperty ("player", e->playerId);
        o->setProperty ("name", e->name);
        o->setProperty ("warns", e->warns);
        o->setProperty ("selected", e->playerId == selected);
        o->setProperty ("muted", e->mute.on);
        o->setProperty ("nameCut", widthOf (e->name, ui::strong()) > e->nameArea.getWidth() + 1);
        o->setProperty ("muteGap", e->mute.getX() - (e->warns ? e->dotArea : e->nameArea).getRight());
        o->setProperty ("meter", e->meterArea.getWidth());
        o->setProperty ("area", boxOf (e->getBounds()));
        list.add (var (o));
    }

    return list;
}

bool ThinStrip::press (int playerId, bool onMute)
{
    for (auto* e : entries)
        if (e->playerId == playerId)
            return (onMute ? static_cast<Button&> (e->mute) : static_cast<Button&> (*e)).onClick(), true;

    return false;
}
