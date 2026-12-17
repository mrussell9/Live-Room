#include "PlayerScreen.h"
#include "StageLook.h"
#include "PluginParameters.h"
#include "Presets.h"
#include "Studio/Studio.h"
#include "SuperiorState.h"
#include "Amp.h"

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

/** Each plugin's presets, read from disk once; Neural Amp Modeler's each time, since the band saves new ones while the
    app runs (a few small files in one folder: docs/nam-plan.md 5a, owed to phase 5). */
const Array<presets::Preset>& presetsOf (const String& plugin)
{
    static std::map<String, Array<presets::Preset>> lists;
    auto found = lists.find (plugin);

    if (found == lists.end())
        found = lists.emplace (plugin, presets::listFor (plugin)).first;
    else if (plugin == amp::pluginName)
        found->second = presets::listFor (plugin);

    return found->second;
}

amp::Processor* builtInAmp (Member* m)   { return m != nullptr ? dynamic_cast<amp::Processor*> (m->processor()) : nullptr; }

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
/** T1: Whole room, who it is, Gear | Sound, their instruments; in Sound the plugin, Preset and Own window | their mix, the Main mix level. */
class PlayerScreen::Header final : public Component
{
public:
    explicit Header (PlayerScreen& s)  : screen (s), engine (s.engine)
    {
        setFocusContainerType (FocusContainerType::focusContainer);

        for (auto* c : { &back, &gearView, &soundView, &sound, &preset, &window, &mix })
            addAndMakeVisible (c);

        back.draw = [this] (Graphics& g, Item& b, bool over, bool down)
        {
            Item::ground (g, b.getLocalBounds(), over, down, false, true);
            chevron (g, { 12.0f, (float) b.getHeight() * 0.5f }, -1, ui::text1);
            g.setColour (ui::text1);
            g.setFont (ui::strong());
            g.drawText (backText, b.getLocalBounds().withTrimmedLeft (20), Justification::centredLeft, false);
        };
        back.says ("Live room", "Back to the live room." + dot + "Click");
        back.onClick = [this] { screen.stepBack(); };

        // the switch: two halves of one button, the one that shows lit
        for (auto* b : { &gearView, &soundView })
        {
            const auto isSound = b == &soundView;
            b->draw = [this, isSound] (Graphics& g, Item& i, bool over, bool down)
            {
                const auto on = screen.soundShows() == isSound;
                const auto enabled = i.isEnabled();
                auto r = i.getLocalBounds().toFloat().reduced (0.5f);
                Path p;
                p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), ui::corner, ui::corner, ! isSound, isSound, ! isSound, isSound);
                g.setColour (! enabled ? ui::bg3 : on ? (over ? ui::litHover : ui::lit) : down ? ui::bg2 : over ? ui::bg5 : ui::bg4);
                g.fillPath (p);
                g.setColour (ui::lineCtl);
                g.strokePath (p, PathStrokeType (1.0f));
                g.setColour (! enabled ? ui::textOff : on ? ui::textOnLit : ui::text1);
                g.setFont (ui::strong());
                g.drawText (isSound ? "Sound" : "Gear", i.getLocalBounds(), Justification::centred, false);
            };
            b->onClick = [this, isSound] { screen.showSound (isSound); };
        }

        sound.draw = [this] (Graphics& g, Item& b, bool over, bool down) { paintMenu (g, b, over, down, soundText, {}); };
        sound.onClick = [this] { screen.showPluginList(); };
        preset.draw = [this] (Graphics& g, Item& b, bool over, bool down) { paintMenu (g, b, over, down, presetText, presetEdited ? String ("edited") : String()); };
        preset.onClick = [this] { screen.showPresetMenu (preset.getScreenBounds()); };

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
                screen.onOpenMix (p->id, deaf);
        };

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

        const auto nobody = m == nullptr || p == nullptr;

        // (no Gear / Sound switch and no instrument tabs: the plugin opens from the room or the sidebar, and an instrument
        //  is chosen there; the sidebar stays beside the plugin with Change... and Preset. The owner's word of 2026-12-11)
        for (auto* c : { &gearView, &soundView, &sound, &preset })
            c->setVisible (false);

        level.setVisible (! nobody);
        someone = ! nobody;

        if (nobody)   // ("What do they play?": nobody's yet)
        {
            for (auto* c : { &sound, &preset, &window, &mix })
                c->setVisible (false);

            tabs.clear();
            shownTabs.clear();
            name = screen.adding() ? "Add player" : "";
            identity = Colours::transparentBlack;
            setTitle (name);
            layout();
            repaint();
            return;
        }

        setTitle (p->name);
        name = p->name;
        backLabel();
        identity = screen.colourOf != nullptr ? screen.colourOf (*p) : ui::text3;
        const auto recording = screen.recording();

        const auto state = screen.state();
        const auto failed = state == State::failed || state == State::missing;
        const auto showsSound = screen.soundShows();
        gearView.setToggleState (! showsSound, dontSendNotification);
        soundView.setToggleState (showsSound, dontSendNotification);
        gearView.says ("Gear", showsSound ? "The equipment room: choose " + p->name + "'s gear, input and headphones." + dot + "Click" : "The equipment room. It shows now.");
        soundView.setEnabled (m->plugin.has_value());
        soundView.says ("Sound", ! m->plugin ? String ("No plugin. Choose one on the right.") : showsSound ? m->plugin->name + ". It shows now." : m->plugin->name + ", with all its controls." + dot + "Click");
        sound.setVisible (false);
        soundText = needs::soundName (*m);
        sound.setEnabled (! recording);
        sound.says ("Plugin", recording ? String ("Not while recording: press Stop first.")
                                       : m->plugin ? "The plugin that makes " + p->name + "'s sound: " + soundText + "." + dot + "Click: choose another" : "No plugin chosen." + dot + "Click: choose one");
        preset.setVisible (false);
        presetText = screen.preset.name.isNotEmpty() ? screen.preset.name : String ("None");
        presetEdited = screen.preset.edited && screen.preset.name.isNotEmpty();
        const auto kitRefused = screen.kitRefused (*m);   // (an amp's or effect's preset may change during a take)
        preset.setEnabled (! kitRefused && ! failed && m->processor() != nullptr);
        preset.says ("Preset", kitRefused ? String ("Not while recording: press Stop first.") : presetText + (presetEdited ? ", edited." : ".") + dot + "Click: choose another");

        windowOpen = state == State::ownWindow;
        drawnAt = 1.0f;
        if (state == State::plugin)
            drawnAt = screen.plugin->wholeFits() ? jmin (1.0f, screen.plugin->scale()) : 0.0f;
        window.setVisible (showsSound && (state == State::plugin || windowOpen || state == State::noWindow || state == State::elsewhere));
        window.says (windowText(), (drawnAt >= 0.995f ? String() : soundText + (drawnAt > 0.0f ? " is drawn at " + String (roundToInt (drawnAt * 100.0f)) + " % here." : " does not fit here whole.") + dot)
                                   + "Click: " + (windowOpen ? "show it here again" : "open it in a window of its own") + dot + "Cmd Return");

        mixText = p->name + "'s mix";
        mix.setVisible (p->mixIndex >= 0);
        const auto ears = needs::ears (engine, *p);
        deaf = ears != needs::Ears::fine;
        mix.says (mixText, deaf ? p->name + " hears nothing: " + needs::earsReason (engine, *p) + (ears == needs::Ears::noOutputs ? " choose other headphones." : "") + dot + "Click: choose headphones, on the Mixes tab"
                                : "What " + p->name + " hears in their headphones." + dot + "Click: open it on the Mixes tab");

        level.setTitle (needs::possessive (engine, *m) + " in the Main mix");
        ui::setHelp (level, "In the Main mix.", "How loud " + needs::possessive (engine, *m) + " " + needs::isOrAre (engine, *m) + " in the Main mix. Headphones have their own mixes." + dot + "Drag" + dot + "Double-click: 0 dB");

        if (! level.isMouseButtonDown (true))
            level.setValue (m->gainDb, dontSendNotification);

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
        /*  What gives way, in this order (S3, T1): the plugin's name and Preset down to 84; unless it reads Open full
            size, the words of Own window; with three instruments or more "standby" on the tabs not shown. */
        auto bar = getLocalBounds().withTrimmedBottom (1).reduced (8, 0);
        const auto words = ui::body();
        captionFont = ui::caption();
        constexpr int gap = 6, divide = 13, letter = 18, smallest = 84, widest = 190;
        const auto backWidth = 20 + widthOf (backText, ui::strong()) + 9;
        const auto nameWidth = 4 + 9 + widthOf (name, ui::title()) + 6;
        const auto hasPreset = preset.isVisible();
        const auto menuWants = [&] (const String& text, int extra) { return jlimit (smallest, widest, widthOf (text, words) + 7 + 7 + 8 + 4 + 4 + extra); };
        const auto soundWants = menuWants (soundText, 0), presetWants = menuWants (presetText, presetEdited ? widthOf ("edited", words) + 8 : 0);
        const auto presetCaption = widthOf ("Preset", captionFont) + 5;
        mainCaption = widthOf ("In the Main mix", captionFont) + 6;
        const auto levelWidth = 78 + 4 + 62;

        const auto tabWidth = [&] (const Tab& t, bool withWords)
        {
            return 9 + 6 + 6 + t.textWidth + (t.standby && withWords ? 6 + widthOf ("standby", words) : 0) + (t.mute.isVisible() ? 7 + letter : 0) + 9;
        };
        const auto showsWords = [&] (const Tab& t, int dropped) { return dropped < 2 || t.shown || tabs.size() < 3; };
        const auto needed = [&] (int dropped)
        {
            auto w = backWidth + gap + nameWidth + gap;

            for (auto* t : tabs)
                w += tabWidth (*t, showsWords (*t, dropped));

            if (sound.isVisible())
                w += divide + smallest + gap + (hasPreset ? presetCaption + smallest + gap : 0);

            if (window.isVisible())
                w += (dropped < 1 || windowText() != "Own window" ? 26 + widthOf (windowText(), ui::strong()) + 8 : 26) + gap;

            if (mix.isVisible())
                w += 6 + 12 + 5 + widthOf (mixText, words) + (deaf ? 12 : 0) + 6 + divide;

            return w + mainCaption + levelWidth;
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
        presetCaptionArea = mainCaptionArea = {};
        overflow = 0;

        if (! someone)
            return;

        bar.removeFromLeft (gap);

        for (auto* t : tabs)
        {
            t->words = showsWords (*t, dropped);
            auto r = bar.removeFromLeft (tabWidth (*t, t->words));
            t->area = r;

            if (t->mute.isVisible())
                put (t->mute, r.withTrimmedRight (9).removeFromRight (letter), letter);

            t->show.setBounds (t->mute.isVisible() ? r.withTrimmedRight (9 + letter + 3) : r);
        }

        auto leftEnd = bar.getX();

        if (sound.isVisible())
        {
            line (false);
            put (sound, bar.removeFromLeft (soundWidth));
            leftEnd = sound.getRight();
            bar.removeFromLeft (gap);
        }

        if (hasPreset)
        {
            presetCaptionArea = bar.removeFromLeft (presetCaption);
            put (preset, bar.removeFromLeft (presetWidth));
            leftEnd = preset.getRight();
            bar.removeFromLeft (gap);
        }

        if (window.isVisible())
        {
            put (window, bar.removeFromLeft (windowWords ? 26 + widthOf (windowText(), ui::strong()) + 8 : 26));
            leftEnd = window.getRight();
        }

        // from the right
        put (level, bar.removeFromRight (levelWidth));
        mainCaptionArea = bar.removeFromRight (mainCaption);

        if (mix.isVisible())
        {
            line (true);
            put (mix, bar.removeFromRight (6 + 12 + 5 + widthOf (mixText, words) + (deaf ? 12 : 0) + 6));
        }

        overflow = jmax (0, leftEnd - (mix.isVisible() ? mix.getX() : mainCaptionArea.getX()));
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
        g.drawText ("Preset", presetCaptionArea, Justification::centredLeft, false);
        g.drawText ("In the Main mix", mainCaptionArea, Justification::centredLeft, false);
    }

    PlayerScreen& screen;
    Engine& engine;
    String backText { "Live room" };

    void setBack (bool toStudio)
    {
        studio = toStudio;
        backLabel();
    }

    /** One level up, as Escape (the owner's word of 2026-12-11): from a plugin opened in Gear, to Gear; else to the live room or the Studio. */
    void backLabel()
    {
        auto* p = screen.player();
        const auto toGear = screen.soundShows() && p != nullptr;
        const auto text = toGear ? p->name + "'s gear" : studio ? String ("Studio") : String ("Live room");

        if (text == backText)
            return;

        backText = text;
        back.says (backText, toGear ? "Back to the equipment room." + dot + "Click" + dot + "Escape" : studio ? "Back to the song." + dot + "Click" : "Back to the live room." + dot + "Click" + dot + "Escape");
        layout();
        repaint();
    }

    bool studio = false, someone = false;

    Item back { "back" }, gearView { "gear" }, soundView { "soundview" }, sound { "sound" }, preset { "preset" }, window { "window" }, mix { "mix" };
    Slider level { Slider::LinearHorizontal, Slider::TextBoxRight };
    OwnedArray<Tab> tabs;
    String shownTabs, name, soundText, presetText, mixText;
    Colour identity;
    Font captionFont { ui::caption() };
    float drawnAt = 1.0f;
    bool presetEdited = false, windowOpen = false, windowWords = true, deaf = false;
    int mainCaption = 0, overflow = 0;
    Rectangle<int> nameArea, presetCaptionArea, mainCaptionArea;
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
/** What is behind the plugin, and its name until it is there. A click on it does nothing (a near miss of a knob). */
class PlayerScreen::Ground final : public Component
{
public:
    void paint (Graphics& g) override
    {
        g.fillAll (dark ? pt::bg0 : ui::bg1);
        g.setColour (ui::text3);
        g.setFont (ui::heading());
        g.drawText (words, getLocalBounds(), Justification::centred, true);
    }

    void say (const String& w)   { if (words != w) { words = w; repaint(); } }

    String words;
    bool dark = false;   // (tabbed: the well the plugin is drawn in)
};

//==============================================================================
/** The gear sidebar folded to a strip at the right (U3): a chevron, "Yash's gear" written sideways, and the orange dot
    when something of theirs needs fixing. The whole strip is the button. */
class PlayerScreen::Fold final : public Component
{
public:
    explicit Fold (PlayerScreen& s)  : screen (s)
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void fill()
    {
        auto* p = screen.player();
        const auto n = p != nullptr ? p->name + "'s gear" : String ("Gear");   // (as the back button names it)
        const auto w = p != nullptr && screen.warningOf != nullptr && screen.warningOf (p->id).isNotEmpty();
        const auto o = screen.gearOut();

        if (n != name || w != warns || o != isOut)
        {
            name = n; warns = w; isOut = o;
            setTitle (name);
            ui::setHelp (*this, name + ", folded so the plugin fits.", String (warns ? "Something here needs fixing." + dot : String()) + (isOut ? "Click: fold it again" : "Click: open it"));
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.fillAll (isMouseOver() ? ui::bg3 : ui::bg2);
        g.setColour (ui::tick);
        g.fillRect (r.withWidth (1.0f));

        // a chevron at the top: pointing left (open it), right while it is out (fold it)
        const auto cx = r.getCentreX(), cy = 22.0f;
        Path chevron;
        chevron.startNewSubPath (cx + (isOut ? -3.0f : 3.0f), cy - 6.0f);
        chevron.lineTo (cx + (isOut ? 3.0f : -3.0f), cy);
        chevron.lineTo (cx + (isOut ? -3.0f : 3.0f), cy + 6.0f);
        g.setColour (ui::text1);
        g.strokePath (chevron, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

        auto y = cy + 18.0f;

        if (warns)
        {
            g.setColour (ui::warn);
            g.fillEllipse (cx - 4.0f, y, 8.0f, 8.0f);
            y += 16.0f;
        }

        // the words, sideways, reading from the bottom up as on a book's spine (as the Studio's folded effects)
        g.setFont (ui::body());
        const auto length = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 4.0f;
        Graphics::ScopedSaveState keep (g);
        g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi).translated (cx - 9.0f, y + length));
        g.setColour (ui::text1);
        g.drawText (name, Rectangle<float> (0.0f, 0.0f, length, 18.0f), Justification::centredLeft, false);
    }

    void mouseEnter (const MouseEvent&) override   { repaint(); }
    void mouseExit (const MouseEvent&) override    { repaint(); }
    void mouseUp (const MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()))
            screen.bringGearOut (! screen.gearOut());
    }

    PlayerScreen& screen;
    String name;
    bool warns = false, isOut = false;
};

/** Over the plugin while the folded sidebar is out: a shade, and the sidebar's edge; a click on it folds the sidebar. */
class PlayerScreen::Shade final : public Component
{
public:
    explicit Shade (PlayerScreen& s)  : screen (s)   { ui::setHelp (*this, "The plugin.", "Click: fold the gear away and play with it"); }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.fillAll (Colours::black.withAlpha (0.45f));
        ColourGradient shadow (Colours::black.withAlpha (0.0f), r.getRight() - 18.0f, 0.0f, Colours::black.withAlpha (0.75f), r.getRight(), 0.0f, false);
        g.setGradientFill (shadow);
        g.fillRect (r.withLeft (r.getRight() - 18.0f));
        g.setColour (ui::text3);
        g.fillRect (r.withLeft (r.getRight() - 1.0f));
    }

    void mouseUp (const MouseEvent&) override   { screen.bringGearOut (false); }

    PlayerScreen& screen;
};

//==============================================================================
PlayerScreen::PlayerScreen (Engine& e)  : engine (e)
{
    header = std::make_unique<Header> (*this);
    message = std::make_unique<Message>();
    sidebar = std::make_unique<GearSidebar> (engine);
    gearRoom = std::make_unique<GearRoom> (engine);
    ground = std::make_unique<Ground>();
    addAndMakeVisible (*ground);
    plugin = PluginPlace::make (engine);
    addChildComponent (*plugin);
    plugin->onChange = [this] { fill(); };
    addChildComponent (*message);
    addChildComponent (*gearRoom);
    addChildComponent (*sidebar);
    fold = std::make_unique<Fold> (*this);
    shade = std::make_unique<Shade> (*this);
    addChildComponent (*shade);
    addChildComponent (*fold);
    sidebar->toFront (false);   // (out over the plugin, above its shade)
    addAndMakeVisible (*header);
    addChildComponent (tallLine);
    tallLine.setFont (ui::body());
    tallLine.setColour (Label::textColourId, ui::text2);
    tallLine.setColour (Label::backgroundColourId, ui::bg3);
    tallLine.setBorderSize ({ 0, 12, 0, 12 });
    ui::setHelp (tallLine, "Superior Drummer's size", "Its own menu sets how large it is drawn. It remembers that, also in other apps that show it, and this line goes once it fits.");
    setVisible (false);
}

PlayerScreen::~PlayerScreen()   { stopTimer(); }

void PlayerScreen::setTabbed()
{
    tabbed = true;
    ground->dark = true;
    header->setVisible (false);
    soundWanted = true;
}

bool PlayerScreen::listShown() const
{
    return tabbed && sidebar->isVisible() && sidebar->currentPage() == GearSidebar::Page::plugins;
}

bool PlayerScreen::recording() const   { return pretendTake || engine.studio().isRecording(); }

/** A preset or "Put my edited ... back" during a take: allowed for an amp or effect (a sound changed between verse and
    chorus), refused for Superior Drummer, whose kit's samples load (the coordinator's rule, the same on the phones). */
bool PlayerScreen::kitRefused (const Member& m) const   { return ! engine.presetLoadAllowed (m) || (isSuperior (m) && recording()); }   // (recording(): a picture's pretended take too)

Member* PlayerScreen::player() const
{
    auto* m = member();
    return m != nullptr && m->ownerId != 0 ? engine.find (m->ownerId) : m;
}

PlayerScreen::State PlayerScreen::state() const
{
    auto* m = member();

    if (m == nullptr)                     return State::none;
    if (! m->plugin)                      return State::noPlugin;
    if (m->loading)                       return State::loading;
    if (m->processor() == nullptr)        return m->loadFailure == LoadFailure::missing ? State::missing : m->loadError.isNotEmpty() ? State::failed : State::loading;
    if (engine.editors.placeOf (*m) == PluginEditors::Place::ownWindow)   return State::ownWindow;
    if (pretendElsewhere || ! plugin->canShowPlugins())                   return State::elsewhere;
    if (plugin->state() == PluginPlace::State::noEditor)                  return State::noWindow;
    return State::plugin;
}

bool PlayerScreen::soundShows() const
{
    // (one without a plugin has nothing to show in Sound: Gear, and the next player with one shows Sound again)
    auto* m = member();
    return soundWanted && m != nullptr && m->plugin.has_value();
}

void PlayerScreen::stepBack()
{
    if (gearOut())   // (the folded sidebar out over the plugin: Escape folds it first, U3)
        return bringGearOut (false);

    if (soundShows())   // (the sidebar is beside the plugin: back is always to the gear, however it was opened. U2)
        return showSound (false);

    if (onBack != nullptr)
        onBack();
}

String PlayerScreen::backText() const   { return header->backText; }

void PlayerScreen::showSound (bool yes)
{
    const auto was = soundShows();
    const auto inGear = isOpen() && hasArrived() && ! was && member() != nullptr;   // (already in Gear: the plugin is one level in)
    soundWanted = yes;

    if (yes && ! was)
        soundFromGear = inGear;
    else if (! yes)
        soundFromGear = false;

    if (shownId == 0 || soundShows() == was)
        return;

    gearIsOut = foldSaid = false;   // (a visit of its own: nothing remembered, U3)

    if (was)   // (the list is for choosing, and was left when the plugin was opened)
        sidebar->showPlayer();

    openingSince = Time::getMillisecondCounterHiRes();
    plugin->setMember (soundShows() ? shownId : 0);
    fill();
    resized();
    sidebar->refresh();   // (its Open button reads Close while the plugin shows: U2)

    if (onViewChanged != nullptr)
        onViewChanged();
}

void PlayerScreen::showPluginList()
{
    if (recording())
    {
        if (say != nullptr) say ("Not while recording: press Stop first.");
        return;
    }

    showSound (false);
    sidebar->showPlugins();
}

void PlayerScreen::startAdding (const String& place, bool animate)
{
    shownId = 0;
    soundWanted = soundFromGear = false;
    plugin->setMember (0);
    sidebar->startAdding (place);
    gearRoom->show (0);
    slideIn (animate);
    AccessibilityHandler::postAnnouncement ("Add player. What do they play?", AccessibilityHandler::AnnouncementPriority::medium);
}

GearSidebar::Preset PlayerScreen::presetOf (const Member& m) const
{
    GearSidebar::Preset p;

    if (m.id == shownId && presetFor == shownId)
    {
        p.shown = preset.readable;
        p.edited = preset.edited;
        p.name = preset.name;
        p.kept = editedWords (m);
    }

    return p;
}

/** The way back to the settings a preset was loaded over (Engine::keepEdited); empty: there are none. */
String PlayerScreen::editedWords (const Member& m)
{
    return ! m.edited ? String() : m.edited->name.isNotEmpty() ? "Put my edited " + m.edited->name + " back" : String ("Put my own settings back");
}

void PlayerScreen::putEditedBack()
{
    auto* m = member();

    if (m == nullptr || kitRefused (*m))
        return;

    readPreset (true);
    const auto now = preset;   // (what was changed since is kept in its turn)

    if (engine.putEditedBack (*m, now.edited || now.name.isEmpty() ? &now.name : nullptr))
        engine.touch();

    readPreset (true);
    fill();
}

void PlayerScreen::setBackToStudio (bool toStudio)   { header->setBack (toStudio); }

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

    if (wasShown != shownId)
    {
        openingSince = Time::getMillisecondCounterHiRes();
        readPreset (true);
    }

    sidebar->show (shownId);

    if (tabbed)
    {
        soundWanted = true;

        if (wasShown != shownId && sidebar->currentPage() == GearSidebar::Page::plugins)
            sidebar->showPlayer();   // (the list was for the instrument before)

        if (! m->plugin && ! needs::isDirect (*m))   // (nothing to show: the list, where one is chosen)
            sidebar->showPlugins();
    }
    else
    {
        gearRoom->show (shownId);
    }

    plugin->setMember (soundShows() ? shownId : 0);
    slideIn (animate && ! tabbed);
    AccessibilityHandler::postAnnouncement (player()->name + ", " + engine.instrumentName (*m) + ". " + needs::soundName (*m) + ".", AccessibilityHandler::AnnouncementPriority::medium);
}

void PlayerScreen::slideIn (bool animate)
{
    const auto first = ! wanted;
    wanted = true;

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

    place();
    fill();
    resized();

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
    AccessibilityHandler::postAnnouncement ("The live room.", AccessibilityHandler::AnnouncementPriority::medium);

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
        soundWanted = soundFromGear = false;   // (the next click on a player is Gear again: T1)
        sidebar->show (0);
        gearRoom->show (0);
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

bool PlayerScreen::foldWanted() const
{
    // Only beside a plugin that cannot be resized and is wider than the place beside the sidebar (U3). Measured
    // against that place, never against the one folding gives, so that it does not fold and unfold in turn.
    if (! soundShows() || ! plugin->isVisible() || plugin->shownResizable())
        return false;

    const auto w = plugin->wantedSize().x;
    return w > 0 && w > getWidth() - GearSidebar::width;
}

void PlayerScreen::bringGearOut (bool yes)
{
    if (! folded)
        yes = false;

    if (yes == gearIsOut)
        return;

    gearIsOut = yes;
    resized();
    sidebar->refresh();
}

void PlayerScreen::layFold()
{
    // the plugin under the sidebar is covered by its picture while the sidebar is out (its own view would stand above it)
    const auto cover = gearOut();

    if (cover != coveredForGear)
    {
        coveredForGear = cover;
        cover ? plugin->cover ("gear") : plugin->uncover ("gear");
    }

    fold->setVisible (folded);
    shade->setVisible (cover);
    sidebar->setVisible (! folded || gearIsOut);
    fold->fill();
}

void PlayerScreen::cover (const String& reason)
{
    plugin->cover (reason);
}

void PlayerScreen::uncover (const String& reason)
{
    plugin->uncover (reason);
}

void PlayerScreen::refresh()
{
    sidebar->pretendTake = pretendTake;

    if (adding())
    {
        sidebar->refresh();
        header->fill();
        return;
    }

    if (member() == nullptr)
        return;   // (nobody; or the Stage, whose selection it was, says what is shown next)

    plugin->setMember (soundShows() ? shownId : 0);
    sidebar->refresh();

    if (! tabbed)
        gearRoom->refresh();

    readPreset (false);
    fill();
}

void PlayerScreen::tick()
{
    if (! isVisible())
        return;

    sidebar->tick();

    if (member() == nullptr)
        return;

    ++ticks;

    if (! tabbed)
        gearRoom->tick();

    if (tabbed)   // (the list closed by a choice, or a plugin taken away from a phone: the plugin, or the list, again)
    {
        auto* m = member();
        const auto list = sidebar->currentPage() == GearSidebar::Page::plugins;

        if (! list && ! soundWanted)
            showSound (true);
        else if (! list && m != nullptr && ! m->plugin && ! needs::isDirect (*m) && ! recording())
            sidebar->showPlugins();
        else if (list != sidebar->isVisible())
            fill();
    }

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
    const auto gear = ! soundShows();

    if (tabbed)   // (the list in the body, or the plugin, its message or Direct's words: never both)
    {
        const auto list = sidebar->currentPage() == GearSidebar::Page::plugins;
        const auto was = sidebar->isVisible();
        sidebar->setVisible (list);
        gearRoom->setVisible (false);

        if (was != list)
            resized();

        if (list || m == nullptr)
        {
            message->setVisible (false);
            plugin->setVisible (false);
            ground->say ({});
            return;
        }

        if (! m->plugin)   // Direct (Design/10 4.4): its words, and the way to a plugin
        {
            const auto id = m->id;
            message->set ("Direct", String (needs::directLine) + ": " + needs::possessive (engine, *m) + " " + needs::isOrAre (engine, *m) + " heard as it comes in.", {}, false,
                          "Choose a plugin...", [this] { showPluginList(); }, "The list of plugins for this instrument.");
            ignoreUnused (id);
            message->setVisible (true);
            plugin->setVisible (false);
            ground->say ({});
            return;
        }
    }
    else
    {
        gearRoom->setVisible (gear);
        sidebar->setVisible (! folded || gearIsOut);   // (beside the plugin too: the owner's word of 2026-12-11; folded only where it would not fit, U3)
    }

    if (foldWanted() != folded)   // (the plugin's size known, or changed by its own Scale: folds or unfolds)
        resized();
    else
        fold->fill();

    if (gear || m == nullptr)   // (the equipment room: nothing of the plugin's is in the window)
    {
        message->setVisible (false);
        plugin->setVisible (false);
        ground->say ({});
        header->fill();
        return;
    }

    const auto now = state();
    const auto id = m->id;
    const auto whose = needs::possessive (engine, *m), are = needs::isOrAre (engine, *m);
    const auto name = m->plugin ? m->plugin->name : String();
    const auto taking = recording();
    const auto chooseAnother = [this] { showPluginList(); };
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

        case State::noPlugin:
        case State::plugin:
        case State::none:
            break;
    }

    message->setVisible (now != State::noPlugin && now != State::plugin && now != State::none);
    plugin->setVisible (now == State::plugin);

    if (const auto tall = tooTallText(); tall != tallText)
    {
        tallText = tall;
        tallLine.setText (tall, dontSendNotification);
        resized();
        repaint();
    }

    const auto waiting = now == State::plugin && plugin->state() == PluginPlace::State::opening && plugin->pluginBounds().isEmpty();
    ground->say (waiting ? (Time::getMillisecondCounterHiRes() - openingSince > 1000.0 ? "Opening " + name + "..." : name) : String());

    header->fill();
}

String PlayerScreen::tooTallText() const
{
    /*  Superior Drummer takes no size from us, but has a Scale of its own that it remembers. Told against the body without
        this line, so the line never decides for itself (agreed with plugin-host, 2026-12-10). */
    auto* m = member();
    const auto wants = plugin->wantedSize();

    if (state() != State::plugin || m == nullptr || ! isSuperior (*m) || wants.x <= 0 || wants.y <= 0 || (wants.y <= body.getHeight() && wants.x <= body.getWidth()))
        return {};

    const auto start = wants.y > body.getHeight() ? String ("Superior Drummer is taller than this space. ") : String ("Superior Drummer is wider than this space. ");
    const auto now = plugin->ownScalePercent();
    // (a window of its own is as large as it asks: the quick way, where this screen has room for that)
    const auto* display = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    const auto window = display != nullptr && wants.x <= (int) display->userBounds.getWidth() && wants.y + 28 <= (int) display->userBounds.getHeight();
    const auto way = window ? start + "Click Open full size, above. Or in its own menu" : start + "In its own menu";

    if (now <= 0)
        return way + ", choose View, then Scale, then a smaller number.";

    for (const auto step : { 250, 200, 150, 125, 100, 90, 80, 70, 50 })   // (its menu's)
        if (step < now && wants.y * step <= body.getHeight() * now && wants.x * step <= body.getWidth() * now)
            return way + ", choose View, then Scale, then " + String (step) + " %.";

    return window ? start + "Click Open full size, above." : start.trimEnd();
}

void PlayerScreen::paint (Graphics& g)
{
    g.fillAll (tabbed ? pt::bg2 : ui::bg1);
}

void PlayerScreen::resized()
{
    auto area = getLocalBounds();

    if (tabbed)   // (no header, nothing beside the plugin: the list in the body while it is open)
    {
        folded = gearIsOut = false;
        fold->setVisible (false);
        shade->setVisible (false);
        sidebar->setBounds (area.withSizeKeepingCentre (jmin (area.getWidth(), 640), area.getHeight()));
        body = area;
        tallArea = soundShows() && tallText.isNotEmpty() ? area.removeFromTop (26) : Rectangle<int>();
        tallLine.setVisible (! tallArea.isEmpty());
        tallLine.setBounds (tallArea);
        ground->setBounds (body);
        message->setBounds (body);
        plugin->setBounds (area);
        return;
    }
    header->setBounds (area.removeFromTop (headerHeight));

    // the player's sidebar on the right, beside the equipment room or the plugin (the owner's word of 2026-12-11);
    // folded to a strip beside a plugin that would not fit beside it (U3), and then out over the plugin when asked
    const auto wasFolded = folded;
    folded = foldWanted();

    if (! folded)
        gearIsOut = false;

    if (folded)
    {
        fold->setBounds (area.removeFromRight (foldWidth));
        sidebar->setBounds (area.withLeft (area.getRight() - GearSidebar::width));
        shade->setBounds (area.withRight (sidebar->getX()));
    }
    else
    {
        sidebar->setBounds (area.removeFromRight (GearSidebar::width));
    }

    layFold();

    if (folded && ! wasFolded && ! foldSaid)
    {
        foldSaid = true;

        if (onFolded != nullptr)
            MessageManager::callAsync ([safe = SafePointer<PlayerScreen> (this)] { if (safe != nullptr && safe->folded && safe->onFolded != nullptr) safe->onFolded(); });
    }

    if (! soundShows())
        gearRoom->setBounds (area);

    body = area;
    tallArea = soundShows() && tallText.isNotEmpty() ? area.removeFromTop (26) : Rectangle<int>();
    tallLine.setVisible (! tallArea.isEmpty());
    tallLine.setBounds (tallArea);
    ground->setBounds (body);
    message->setBounds (body);
    plugin->setBounds (area);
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

    const auto changed = force || presetFor != m->id;
    presetFor = m->id;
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
        now.readable = ! list.isEmpty() || builtInAmp (m) != nullptr;   // (the amp's row shows with none yet: "No preset", 07 A8)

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

void PlayerScreen::showPresetMenu (Rectangle<int> screenArea)
{
    auto* m = member();

    if (m == nullptr || ! m->plugin || kitRefused (*m))
        return;

    readPreset (true);
    PopupMenu menu;
    constexpr int putBack = 1000000;

    if (const auto back = editedWords (*m); back.isNotEmpty())
    {
        menu.addItem (putBack, back);
        menu.addSeparator();
    }
    else if (preset.edited && preset.name.isNotEmpty())   // (said before anything is chosen, where the choice is made)
    {
        menu.addItem (putBack + 1, "Your changes to " + preset.name + " are kept, to put back", false);
        menu.addSeparator();
    }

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

    constexpr int saveChanges = putBack + 2, saveNew = putBack + 3;

    if (builtInAmp (m) != nullptr)
    {
        // the band's presets: saved ones are every player's (07 A8, the owner's answer of 2026-12-12)
        if (const auto back = editedWords (*m); back.isNotEmpty())   // (the menu was rebuilt from the groups: Put back goes first again)
        {
            PopupMenu withBack;
            withBack.addItem (putBack, back);
            withBack.addSeparator();

            for (PopupMenu::MenuItemIterator i (menu); i.next();)
                withBack.addItem (i.getItem());

            menu = withBack;
        }

        if (groups.size() > 0)
            menu.addSeparator();

        if (preset.edited && preset.name.isNotEmpty())
            menu.addItem (saveChanges, "Save changes to " + preset.name);

        menu.addItem (saveNew, "Save as a new preset...");
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea).withMinimumWidth (screenArea.getWidth()),
                        [safe = SafePointer<PlayerScreen> (this), id = m->id] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->shownId != id)   return;
        if (chosen == putBack)                                       safe->putEditedBack();
        else if (chosen == putBack + 2)                              safe->saveChangesToPreset();
        else if (chosen == putBack + 3)                              safe->saveNewPreset();
        else if (chosen < putBack)                                   safe->loadPreset (chosen - 1);
    });
}

void PlayerScreen::loadPreset (int index)
{
    // (as the phone's preset command: Remote.cpp)
    auto* m = member();

    if (m == nullptr || m->processor() == nullptr || ! m->plugin || kitRefused (*m))
        return;

    auto loaded = false;
    String name;

    // Settings no preset holds are kept first, so that they can be put back
    readPreset (true);

    const auto keptBefore = m->edited;
    const auto keeps = (preset.edited || preset.name.isEmpty()) && engine.keepEdited (*m, preset.name);
    const auto was = preset.name;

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
    else
        m->edited = keptBefore;

    if (say != nullptr)
        say (! loaded ? name + " could not be loaded. The sound is as it was."
                      : name + " is loaded." + (! keeps ? String() : was.isNotEmpty() ? " Your edited " + was + " is kept, at the top of the presets." : String (" Your own settings are kept, at the top of the presets.")));

    readPreset (true);
    fill();
}

void PlayerScreen::stepPreset (int step)
{
    auto* m = member();

    if (builtInAmp (m) == nullptr)
        return;

    readPreset (true);
    const auto& list = presetsOf (m->plugin->name);

    if (list.isEmpty())
        return;

    const auto at = preset.index < 0 ? (step > 0 ? 0 : list.size() - 1) : (preset.index + step + list.size()) % list.size();
    loadPreset (at);
}

void PlayerScreen::saveNewPreset (const String& nameIn, bool replace)
{
    auto* m = member();
    auto* a = builtInAmp (m);

    if (a == nullptr)
        return;

    if (nameIn.trim().isEmpty())
    {
        // (A8 asks for the Preset row to become the field; a small window with the same words stands in for it)
        auto* w = new AlertWindow ("Save as a new preset", "Everything on the amp's three pages, kept under a name of its own. Every player can use it.", MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", {}, "New preset's name");
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        presetQuestion = "Save as a new preset";
        w->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<PlayerScreen> (this), w] (int result)
        {
            if (safe != nullptr && result == 1 && w->getTextEditorContents ("name").trim().isNotEmpty())
                safe->saveNewPreset (w->getTextEditorContents ("name"));
        }), true);
        return;
    }

    const auto name = File::createLegalFileName (nameIn.trim());

    if (! replace && amp::presetFolder().getChildFile (name + ".xml").existsAsFile())
    {
        presetQuestion = "There is a preset called " + name + ". Replace it?";
        AlertWindow::showOkCancelBox (MessageBoxIconType::NoIcon, "Save as a new preset", presetQuestion, "Replace", "Cancel", nullptr,
                                      ModalCallbackFunction::create ([safe = SafePointer<PlayerScreen> (this), name] (int result)
        {
            if (safe != nullptr && result == 1)
                safe->saveNewPreset (name, true);
        }));
        return;
    }

    const auto ok = amp::savePreset (*a, name);
    engine.touch();

    if (say != nullptr)
        say (ok ? "Saved as " + name + ". Every player can use it." : "The preset could not be saved. The settings are as they were.");

    readPreset (true);
    fill();
}

void PlayerScreen::saveChangesToPreset (bool askFirst)
{
    auto* m = member();
    auto* a = builtInAmp (m);

    if (a == nullptr)
        return;

    readPreset (true);
    const auto name = preset.name;

    if (name.isEmpty())
        return;

    // Who else has it chosen now, unedited: their sound changes with the file (07 A8)
    const auto file = amp::presetFolder().getChildFile (name + ".xml");
    Array<Member*> others;
    StringArray names;

    for (auto* o : engine.members)
        if (auto* oa = builtInAmp (o); oa != nullptr && o != m && oa->presetName() == name && ! amp::presetEdited (*oa, file))
        {
            others.add (o);

            if (auto* who = engine.find (o->ownerId != 0 ? o->ownerId : o->id))
                names.addIfNotAlreadyThere (who->name);
        }

    if (askFirst && ! others.isEmpty())
    {
        const auto them = names.size() == 1 ? names[0] : names.joinIntoString (", ", 0, names.size() - 1) + " and " + names[names.size() - 1];
        presetQuestion = "Save changes to " + name + "? " + them + (names.size() == 1 ? " uses it too, and " + names[0] + "'s sound changes as well."
                                                                                      : " use it too, and their sounds change as well.");
        auto* w = new AlertWindow ("Save changes to " + name + "?", presetQuestion.fromFirstOccurrenceOf ("? ", false, false), MessageBoxIconType::NoIcon);
        w->addButton ("Save for everyone", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Save as a new preset", 2);
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<PlayerScreen> (this)] (int result)
        {
            if (safe == nullptr) return;
            if (result == 1)        safe->saveChangesToPreset (false);
            else if (result == 2)   safe->saveNewPreset();
        }), true);
        return;
    }

    auto ok = amp::savePreset (*a, name);

    for (auto* o : others)
        if (auto* oa = builtInAmp (o))
            ok = amp::loadPreset (*oa, file) && ok;

    engine.touch();

    if (say != nullptr)
        say (ok ? String ("Saved for every player.") : "The preset could not be saved. The settings are as they were.");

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
    static const char* const names[] { "none", "noPlugin", "loading", "failed", "missing", "ownWindow", "noWindow", "elsewhere", "plugin" };
    o->setProperty ("open", isOpen());
    o->setProperty ("arrived", hasArrived());
    o->setProperty ("visible", isVisible());
    o->setProperty ("shown", shownId);
    o->setProperty ("state", names[(int) state()]);
    o->setProperty ("bounds", boxOf (getBounds()));
    o->setProperty ("body", boxOf (body));
    o->setProperty ("view", adding() ? "adding" : shownId == 0 ? "" : soundShows() ? "sound" : "gear");
    o->setProperty ("back", header->backText);
    o->setProperty ("gearShown", sidebar->isVisible());
    o->setProperty ("gearFolded", folded);
    o->setProperty ("gearOut", gearOut());
    o->setProperty ("fold", fold->isVisible() ? boxOf (fold->getBounds()) : var());
    o->setProperty ("foldName", fold->name);
    o->setProperty ("foldWarns", fold->warns);
    o->setProperty ("sidebarAt", boxOf (sidebar->getBounds()));
    o->setProperty ("fromGear", soundFromGear);
    o->setProperty ("gear", sidebar->describe());
    o->setProperty ("room", tabbed ? var() : gearRoom->describe());
    o->setProperty ("list", listShown());
    o->setProperty ("sound", header->soundText);
    o->setProperty ("tall", tallText);
    o->setProperty ("preset", preset.name);
    o->setProperty ("presetEdited", preset.edited);
    o->setProperty ("presetShown", header->preset.isVisible());
    o->setProperty ("window", header->window.isVisible() ? header->windowText() : String());
    o->setProperty ("level", header->level.getValue());
    o->setProperty ("overflow", header->overflow);
    o->setProperty ("ground", ground->words);
    Array<var> tabs;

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

    for (auto* c : { &header->back, &header->gearView, &header->soundView, &header->sound, &header->preset, &header->window, &header->mix })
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

    if (w[0] == "gear" || w[0] == "room")   // gear <words>: for the sidebar; room <words>: for the equipment room
    {
        auto rest = w;
        rest.remove (0);
        return w[0] == "gear" ? sidebar->test (rest) : gearRoom->test (rest);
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
        if (w[1] == "fold")       { if (! fold->isVisible()) return String ("not folded"); bringGearOut (! gearOut()); return String(); }
        if (w[1] == "shade")      { if (! shade->isVisible()) return String ("no shade"); bringGearOut (false); return String(); }
        if (w[1] == "window")     return press (header->window);
        if (w[1] == "gear")       return press (header->gearView);
        if (w[1] == "soundview")  return press (header->soundView);
        if (w[1] == "sound")      return press (header->sound);
        if (w[1] == "mix")        return press (header->mix);
        if (w[1] == "first")      return message->isVisible() ? press (message->first) : String ("no message");
        if (w[1] == "second")     return message->isVisible() ? press (message->second) : String ("no message");

        for (auto* t : header->tabs)
        {
            if (w[1] == "tab" && t->id == w[2].getIntValue())    return press (t->show);
            if (w[1] == "mute" && t->id == w[2].getIntValue())   return press (t->mute);
        }

    }
    else if (w[0] == "level")    { header->level.setValue (w[1].getDoubleValue(), sendNotificationSync); return {}; }
    else if (w[0] == "preset")   { loadPreset (w[1].getIntValue()); return {}; }
    else if (w[0] == "editedback")   { putEditedBack(); return {}; }
    else if (w[0] == "presetstep")   { stepPreset (w[1].getIntValue()); return {}; }
    else if (w[0] == "savepreset")   { saveNewPreset (w.joinIntoString (" ", 1)); return {}; }        // (as if typed in the name field and Save pressed)
    else if (w[0] == "savechanges")  { saveChangesToPreset (w[1] != "now"); return {}; }             // now: as if Save for everyone was pressed
    else if (w[0] == "presetquestion")   { File (w[1]).replaceWithText (presetQuestion); return {}; }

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
