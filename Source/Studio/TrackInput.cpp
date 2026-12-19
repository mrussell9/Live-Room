#include "TrackInput.h"
#include "../Engine.h"

namespace studio
{
namespace
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");
int idOf (const ValueTree& v)   { return (int) numberIn (v, ids::id); }

/** The engine's rule for a player whose sound comes in on an input (Studio.cpp, playsInput), standby left to the caller. */
bool comesInOn (const Member& m, int input)
{
    if (input < 0 || (m.isInstrumentPlugin() && ! m.hearsModule()))
        return false;

    return m.inputChannel == input || (m.takesPair() && m.inputChannel >= 0 && m.inputRight == input);
}

String holderName (Engine& engine, const Member& m)
{
    const auto* holder = m.ownerId != 0 ? engine.find (m.ownerId) : &m;
    return holder != nullptr ? holder->name : m.name;
}

String listed (const StringArray& names)
{
    if (names.size() <= 1)
        return names.joinIntoString ({});

    StringArray first (names);
    first.removeRange (names.size() - 1, 1);
    return first.joinIntoString (", ") + " and " + names[names.size() - 1];
}

Font cardTitle()     { return pt::font (12.0f, ui::Weight::bold).withExtraKerningFactor (0.10f); }
Font segmentFont()   { return pt::font (12.5f, ui::Weight::bold).withExtraKerningFactor (0.10f); }
Font bodyFont()      { return pt::font (14.0f); }

float positionOfDb (float db)   { return jlimit (0.0f, 1.0f, 1.0f + db / 60.0f); }   // the bar: -60 to 0 dB

int wrappedHeight (const String& text, const Font& f, int width)
{
    if (text.isEmpty() || width <= 0)
        return 0;

    AttributedString s;
    s.append (text, f, pt::text2);
    TextLayout layout;
    layout.createLayout (s, (float) width);
    return (int) std::ceil (layout.getHeight());
}

int drawWrapped (Graphics& g, const String& text, const Font& f, Colour c, Rectangle<int> area)
{
    if (text.isEmpty())
        return 0;

    AttributedString s;
    s.append (text, f, c);
    s.setLineSpacing (3.0f);
    TextLayout layout;
    layout.createLayout (s, (float) area.getWidth());
    layout.draw (g, area.toFloat().withHeight (layout.getHeight()));
    return (int) std::ceil (layout.getHeight());
}

void drawSegments (Graphics& g, Rectangle<int> whole, const std::vector<std::pair<Rectangle<int>, String>>& parts, int chosen, bool enabled, int hovered)
{
    g.setColour (pt::bg1);
    g.fillRoundedRectangle (whole.toFloat(), pt::cornerControl);

    for (int i = 0; i < (int) parts.size(); ++i)
    {
        const auto& [r, words] = parts[(size_t) i];

        if (i == chosen)
        {
            g.setColour (enabled ? pt::bg5 : pt::bg4);
            g.fillRoundedRectangle (r.toFloat().reduced (3.0f), pt::cornerControl - 2.0f);
        }
        else if (i == hovered && enabled)
        {
            g.setColour (pt::bg4);
            g.fillRoundedRectangle (r.toFloat().reduced (3.0f), pt::cornerControl - 2.0f);
        }

        pt::drawLabel (g, words, r, ! enabled ? pt::textOff : i == chosen ? pt::text1 : pt::text2, Justification::centred, segmentFont());
    }
}
}

//==============================================================================
namespace trackinput
{
bool isAudioTrack (Arrange& a, const ValueTree& track)   { return track.isValid() && a.project.takesInput (track); }

std::vector<Who> whoOn (Arrange& a, int input, int exceptTrack)
{
    std::vector<Who> who;

    if (input < 0)
        return who;

    for (auto* m : a.engine.members)
        if (comesInOn (*m, input))
        {
            Who w;
            w.player = true;
            w.standby = m->standby;
            w.name = holderName (a.engine, *m);
            w.words = w.name + "'s " + a.engine.instrumentName (*m).toLowerCase() + (m->standby ? ", standby" : "");
            w.colour = pt::identity (m->type);
            who.push_back (w);
        }

    for (const auto& t : a.project.tree)
        if (t.hasType (ids::TRACK) && idOf (t) != exceptTrack && a.project.takesInput (t)
            && (a.project.inputOf (t) == input || a.project.inputRightOf (t) == input))
        {
            Who w;
            w.name = w.words = textIn (t, ids::name);
            w.colour = look::colourOf (t);
            who.push_back (w);
        }

    return who;
}

Array<Member*> livePlayersOn (Arrange& a, const ValueTree& track)
{
    Array<Member*> who;

    if (! isAudioTrack (a, track))
        return who;

    const auto left = a.project.inputOf (track), right = a.project.inputRightOf (track);

    for (auto* m : a.engine.members)
        if (! m->standby && (comesInOn (*m, left) || comesInOn (*m, right)))
            who.add (m);

    return who;
}

String inputWords (Engine& engine, int left, int right)
{
    if (left < 0)
        return "no input";

    if (right < 0)
        return engine.inputName (left);

    const auto a = engine.inputName (left), b = engine.inputName (right);

    if (left < Engine::secondInputBase && right == left + 1 && a == "Input " + String (left + 1) && b == "Input " + String (right + 1))
        return "Inputs " + String (left + 1) + "-" + String (right + 1);

    return a + " and " + b;
}

String chainWords (Engine& engine, int left, int right)
{
    if (left < 0)
        return "Files";

    if (left >= Engine::secondInputBase)
        return engine.inputName (left);

    return "Input " + String (left + 1) + (right >= 0 ? "-" + String (right + 1) : String());
}

String whoWords (Arrange& a, int left, int right, int exceptTrack)
{
    const auto side = [&] (int input)
    {
        StringArray words;

        for (const auto& w : whoOn (a, input, exceptTrack))
            words.add (w.words);

        return words.joinIntoString (", ");
    };

    const auto l = side (left);

    if (right < 0)
        return l.isEmpty() ? String ("free") : l;

    const auto r = side (right);

    if (l.isEmpty() && r.isEmpty())   return "free";
    if (l == r)                       return l;

    StringArray parts;
    if (l.isNotEmpty())   parts.add (l + " on " + String (left + 1));
    if (r.isNotEmpty())   parts.add (r + " on " + String (right + 1));
    return parts.joinIntoString (", ");
}

PopupMenu inputMenu (Arrange& a, int trackId, int firstId, std::vector<std::pair<int, int>>& choices)
{
    const auto track = a.project.trackWithId (trackId);
    const auto left = track.isValid() ? a.project.inputOf (track) : -2, right = track.isValid() ? a.project.inputRightOf (track) : -2;
    const auto count = a.daw.interfaceInputs();
    PopupMenu menu;

    const auto add = [&] (PopupMenu& into, int l, int r, const String& words)
    {
        choices.push_back ({ l, r });
        into.addItem (firstId + (int) choices.size() - 1, words, true, track.isValid() && l == left && r == right);
    };

    if (count == 0)
        menu.addItem (-1, "The audio interface has no inputs now", false);

    for (int i = 0; i < count; ++i)
        add (menu, i, -1, inputWords (a.engine, i, -1) + dot + whoWords (a, i, -1, trackId));

    if (count >= 2)
    {
        PopupMenu pairs;

        for (int i = 0; i + 1 < count; i += 2)
            add (pairs, i, i + 1, inputWords (a.engine, i, i + 1) + dot + whoWords (a, i, i + 1, trackId));

        menu.addSubMenu ("Stereo pair", pairs);
    }

    // a missing input the track still has: shown, so it is known what it was
    if (track.isValid() && left >= 0 && left < Engine::secondInputBase && left >= count)
        menu.addItem (-1, inputWords (a.engine, left, right) + dot + "not on this interface", false, true);

    if (const auto second = a.engine.secondInputChannelNames(); ! second.isEmpty())
    {
        PopupMenu others;

        for (int i = 0; i < second.size(); ++i)
            add (others, Engine::secondInputBase + i, -1, a.engine.inputName (Engine::secondInputBase + i) + dot + whoWords (a, Engine::secondInputBase + i, -1, trackId));

        menu.addSubMenu ("Inputs of the second device", others);
    }

    menu.addSeparator();
    add (menu, -1, -1, "No input" + dot + "for files");
    return menu;
}

Hear hearState (Arrange& a, int trackId)
{
    const auto track = a.project.trackWithId (trackId);

    if (a.project.monitorOf (track) == Monitor::off)
        return Hear::never;

    return a.daw.trackInputHeard (trackId) ? Hear::heard : Hear::notHeard;
}

void hearItClicked (Arrange& a, int trackId)
{
    const auto track = a.project.trackWithId (trackId);

    if (! isAudioTrack (a, track) || a.project.inputOf (track) < 0)
        return;

    const auto shared = ! livePlayersOn (a, track).isEmpty();
    const auto monitor = a.project.monitorOf (track);
    const auto state = hearState (a, trackId);
    const auto next = shared ? (monitor == Monitor::off ? Monitor::automatic : Monitor::off)
                    : state == Hear::never ? Monitor::on
                    : state == Hear::heard ? Monitor::off : Monitor::on;

    if (! a.daw.setTrackMonitor (trackId, next))
        return;

    const auto name = textIn (track, ids::name);
    const auto input = inputWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track));
    a.say (next == Monitor::off ? "Hear it: never. " + input + " is not played to you on " + name + "."
         : next == Monitor::on ? "Hear it: always. You hear " + input + " on " + name + ", its record button lit or not."
         : "Hear it: when armed. " + input + " plays through " + livePlayersOn (a, track)[0]->name + " already.");
}

String hearItTip (Arrange& a, int trackId)
{
    const auto track = a.project.trackWithId (trackId);
    const auto input = inputWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track));
    const auto players = livePlayersOn (a, track);
    const auto armed = flagIn (track, ids::armed);

    switch (hearState (a, trackId))
    {
        case Hear::heard:
            return "You hear " + input + " now" + (a.project.monitorOf (track) == Monitor::on ? String (", always") : armed ? String (", because its record button is lit") : String())
                 + ". Click: never (silences it at once). Shift I";
        case Hear::never:
            return players.isEmpty() ? "Never. Click: hear it always. Its INPUT panel (D) has When armed. Shift I"
                                     : "Never. Click: back to When armed. Shift I";
        case Hear::notHeard:
            break;
    }

    if (! players.isEmpty())
    {
        auto* m = players[0];
        return "Not heard here. " + input + " is " + holderName (a.engine, *m) + "'s " + a.engine.instrumentName (*m).toLowerCase()
             + " too, already in every mix. Click: never. Always would play it twice. Shift I";
    }

    if (a.daw.trackInputProblem (trackId).isNotEmpty())
        return "Not heard: " + a.daw.trackInputProblem (trackId) + ". Shift I";

    return "Not heard now: it is heard while its record button is lit. Click: hear it always. Shift I";
}

void sayArmed (Arrange& a, int trackId, const String& lead)
{
    static bool howlTold = false;   // (once in a session: T3, review point 5)
    const auto target = a.daw.recordTarget();
    String text = lead;

    if (lead.isEmpty() && ! target.band)
        text = a.engine.members.isEmpty() ? "Record take now records " + listed (target.tracks) + "."
                                          : "Record take now records only " + listed (target.tracks) + ". Turn "
                                                + (target.tracks.size() == 1 ? "its" : "their") + " record button off to record the whole band.";

    const auto track = a.project.trackWithId (trackId);

    if (! howlTold && a.daw.trackInputHeard (trackId))
    {
        howlTold = true;
        if (lead.isNotEmpty())   // (New track's line has said it is lit and heard: the caution alone, short enough for 1240 px)
            text << " A microphone near speakers can howl: click the headphones.";
        else
            text << (text.isNotEmpty() ? " " : "") << "Its record button is lit, so you hear " << inputWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track))
                 << " now. A microphone near speakers can howl: click the headphones to silence it.";
    }

    if (text.isNotEmpty())
        a.say (text);
}

void sayDisarmed (Arrange& a, int trackId)
{
    const auto track = a.project.trackWithId (trackId);
    const auto input = inputWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track));
    const auto heard = a.daw.trackInputHeard (trackId);
    a.say (textIn (track, ids::name) + "'s record button is off: Record take leaves it out, and "
           + (heard ? "you still hear " + input + " (Hear it: always)." : input + " is not heard now."));
}
}

//==============================================================================
InputPanel::InputPanel (Arrange& arrange)  : a (arrange)
{
    setRepaintsOnMouseActivity (false);
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
}

ValueTree InputPanel::trackTree() const   { return trackId != 0 ? a.project.trackWithId (trackId) : ValueTree(); }
bool InputPanel::locked() const           { return pretendTake || a.daw.isRecording() || a.daw.isExporting(); }

void InputPanel::setTrack (int id)
{
    if (std::exchange (trackId, id) != id)
    {
        loudest = -100.0f;
        clipped = false;
        instead = -1;
        quietTicks = 0;
    }

    refresh();
}

void InputPanel::refresh()
{
    const auto t = trackTree();

    if (! trackinput::isAudioTrack (a, t))
    {
        sockets.clear();
        repaint();
        return;
    }

    const auto left = a.project.inputOf (t), right = a.project.inputRightOf (t);
    const auto name = textIn (t, ids::name);
    const auto input = trackinput::inputWords (a.engine, left, right);
    problem = a.daw.trackInputProblem (trackId);
    noInput = left < 0;
    missing = ! noInput && problem.isNotEmpty();
    stereo = right >= 0;
    monitor = a.project.monitorOf (t);
    heard = a.daw.trackInputHeard (trackId);
    const auto players = trackinput::livePlayersOn (a, t);
    shared = ! players.isEmpty();
    chooserText = noInput ? String ("No input") : left >= Engine::secondInputBase ? input : stereo ? "Inputs " + String (left + 1) + "-" + String (right + 1) : "Input " + String (left + 1);

    // HEAR IT: what is true now
    const auto armed = flagIn (t, ids::armed);
    hearLine = outputLine = howlLine = lateLine = {};

    if (noInput)
        hearLine = "Nothing to hear: no input is chosen.";
    else if (missing)
        hearLine = "Not heard: " + problem + ".";
    else if (heard)
        hearLine = monitor == Monitor::on ? String ("You hear it now: always, its record button lit or not.") : String ("You hear it now: its record button is lit.");
    else if (monitor == Monitor::off)
        hearLine = "Not heard: Never is chosen.";
    else if (shared)
    {
        auto* m = players[0];
        hearLine = "Not heard here: " + input + " is " + holderName (a.engine, *m) + "'s " + a.engine.instrumentName (*m).toLowerCase()
                 + " too, and they are already in every mix. Always would play it twice.";
    }
    else if (! armed)
        hearLine = "Not heard now: it is heard while its record button is lit.";

    if (heard)
    {
        outputLine = a.engine.members.isEmpty() ? String ("Played from Outputs 1-2, the interface's main outputs.")
                                                : String ("In the Main mix, and in each player's headphones at their Song level.");
        howlLine = "A microphone near speakers can howl. Choose Never, or listen on headphones.";

        // (plan 2.3: an effect with a delay makes the input heard late; the take is not)
        const auto ms = roundToInt (1000.0 * a.daw.trackInputDelay (trackId) / jmax (1.0, a.project.sampleRate()));

        if (ms >= 5)
            lateLine = "You hear it " + String (ms) + " ms late: its effects delay it. The take is not late.";
    }

    // TAKE
    takes = 0;
    takeLine = "No takes yet.";
    takeLine2 = "Each take is kept as it comes in, before the effects, so they can still be changed.";

    for (const auto& row : a.rows())
        if (row.id == trackId && ! row.clips.empty())
        {
            takes = jmax (1, (int) row.takes.size());
            auto number = 1;
            int64 from = row.clips.front().start, to = 0;

            for (const auto& pass : row.takes)
                for (const auto& piece : pass.pieces)
                    if (piece.heard)
                        number = pass.number;

            for (const auto& c : row.clips)
            {
                from = jmin (from, c.start);
                to = jmax (to, c.end());
            }

            const auto bar = jmax (1.0, a.project.samplesPerBeat() * a.project.beatsPerBar());
            takeLine = "Take " + String (number) + " of " + String (takes) + dot + "bars " + String ((int) std::floor ((double) from / bar) + 1)
                     + " to " + String ((int) std::floor ((double) jmax ((int64) 0, to - 1) / bar) + 1);
        }

    juce::ignoreUnused (name);
    layOut();
    repaint();
}

void InputPanel::layOut()
{
    sockets.clear();
    socketsLeftOut = 0;
    frame = getLocalBounds();
    auto inner = frame.reduced (16, 14);
    const auto gap = 14;
    const auto showTake = wide();
    const auto cards = showTake ? 4 : 3;
    const auto usable = inner.getWidth() - gap * (cards - 1);
    const auto share = [&] (float f) { return roundToInt ((float) usable * f); };

    inCard = inner.removeFromLeft (share (showTake ? 0.31f : 0.38f));   inner.removeFromLeft (gap);
    levelCard = inner.removeFromLeft (share (showTake ? 0.25f : 0.31f)); inner.removeFromLeft (gap);

    if (showTake)
    {
        hearCard = inner.removeFromLeft (share (0.24f));
        inner.removeFromLeft (gap);
        takeCard = inner;
    }
    else
    {
        hearCard = inner;
        takeCard = {};
    }

    // COMES IN ON: the title, the chooser and MONO | STEREO PAIR, one line, the sockets
    {
        auto c = inCard.reduced (18, 14);
        c.removeFromTop (22);
        auto row = c.removeFromTop (34);
        {
            const auto natural = pt::width (segmentFont(), "MONO") + pt::width (segmentFont(), "STEREO PAIR") + 52;
            chooser = row.removeFromLeft (jlimit (110, 170, row.getWidth() - 10 - natural));
        }
        row.removeFromLeft (10);
        // (narrow: less padding before the words shrink; the segment never runs past the card)
        const auto pad = row.getWidth() >= pt::width (segmentFont(), "MONO") + pt::width (segmentFont(), "STEREO PAIR") + 72 ? 36 : 22;
        const auto monoW = pt::width (segmentFont(), "MONO") + pad, pairW = pt::width (segmentFont(), "STEREO PAIR") + pad;
        const auto seg = row.removeFromLeft (jmin (row.getWidth(), monoW + pairW));
        monoBox = seg.withWidth (seg.getWidth() * monoW / (monoW + pairW));
        pairBox = seg.withTrimmedLeft (monoBox.getWidth());
        c.removeFromTop (8);
        const auto lineText = missing ? problem + ". The track keeps its takes and plays them. Choose another input to record on it, or connect the interface it was on."
                                      : String ("The socket on the interface you are plugged into.");
        const auto lineH = jmin (c.getHeight() / 2, wrappedHeight (lineText, bodyFont(), c.getWidth() - (missing ? 14 : 0)));
        c.removeFromTop (lineH + 8);

        // the sockets: as many as fit, the rest in the chooser; the line about another input with sound under them
        insteadArea = instead >= 0 ? c.removeFromBottom (22) : Rectangle<int>();
        socketRow = c.withHeight (jmin (c.getHeight(), 70));
        const auto count = a.daw.interfaceInputs();
        const auto column = 42, step = column + 6;
        const auto shown = jmin (count, jmax (0, (socketRow.getWidth() + 6) / step));
        socketsLeftOut = count - shown;
        const auto t = trackTree();
        const auto left = a.project.inputOf (t), right = a.project.inputRightOf (t);

        for (int i = 0; i < shown; ++i)
        {
            Socket s;
            s.input = i;
            s.area = { socketRow.getX() + i * step, socketRow.getY(), column, socketRow.getHeight() };
            s.mine = i == left || i == right;
            const auto who = trackinput::whoOn (a, i, trackId);
            s.free = who.empty();
            auto live = false;

            for (const auto& w : who)
                live = live || ! w.standby;

            s.dim = ! s.free && ! live;
            s.colour = s.free ? Colour() : who.front().colour;

            if (s.mine)
            {
                String also;

                for (const auto& w : who)
                    if (w.player && ! w.standby && also.isEmpty())
                        also = w.name;

                s.label = also.isNotEmpty() ? "+ " + also : textIn (t, ids::name);
            }
            else
            {
                s.label = s.free ? String ("Free") : who.front().name;
            }

            sockets.push_back (s);
        }
    }

    // LEVEL: the title, LOUDEST and its number, the bar with the clip light, the scale and AIM, the words
    {
        auto c = levelCard.reduced (18, 14);
        c.removeFromTop (22);
        loudestArea = c.removeFromTop (38);
        auto barRow = c.removeFromTop (16);
        clipLight = barRow.removeFromRight (16).withSizeKeepingCentre (12, 12);
        barRow.removeFromRight (10);
        meterBar = barRow.withSizeKeepingCentre (barRow.getWidth(), 10);
    }

    // HEAR IT: the three, then the lines
    {
        auto c = hearCard.reduced (18, 14);
        c.removeFromTop (22);
        auto row = c.removeFromTop (34);
        const auto w1 = pt::width (segmentFont(), "WHEN ARMED") + 30, w2 = pt::width (segmentFont(), "ALWAYS") + 30, w3 = pt::width (segmentFont(), "NEVER") + 30;
        const auto total = w1 + w2 + w3;
        const auto seg = row.removeFromLeft (jmin (row.getWidth(), total));
        whenBox = seg.withWidth (seg.getWidth() * w1 / total);
        alwaysBox = seg.withTrimmedLeft (whenBox.getWidth()).withWidth (seg.getWidth() * w2 / total);
        neverBox = seg.withTrimmedLeft (whenBox.getWidth() + alwaysBox.getWidth());
    }

    // TAKE: its line, Take lanes
    takeLanesBox = {};

    if (! takeCard.isEmpty() && takes > 1)
    {
        auto c = takeCard.reduced (18, 14);
        c.removeFromTop (22 + 24 + 8);
        takeLanesBox = c.removeFromTop (30).withWidth (pt::width (segmentFont(), "TAKE LANES") + 52);
    }
}

void InputPanel::resized()   { layOut(); }

void InputPanel::tick()
{
    const auto t = trackTree();

    if (! isShowing() || ! trackinput::isAudioTrack (a, t))
        return;

    // this track's input: the bar, its held peak, the loudest of the last few seconds; the socket meters
    const auto gain = noInput || missing ? 0.0f : a.daw.trackInputLevel (trackId);
    const auto db = Decibels::gainToDecibels (gain, -100.0f);
    const auto position = positionOfDb (db);
    const auto peak = hold.update (position);
    const auto now = Time::getMillisecondCounter();

    // (LOUDEST: the highest of the last three seconds, then it falls away slowly)
    if (db >= loudest)
    {
        loudest = db;
        loudestAt = now;
    }
    else if (now - loudestAt > 3000)
    {
        loudest = jmax (db, loudest - 0.5f);
    }

    auto lit = false;

    for (const auto input : { a.project.inputOf (t), a.project.inputRightOf (t) })
        lit = lit || (input >= 0 && a.daw.inputClipped (input));

    auto changed = std::abs (position - level) > 0.002f || std::abs (peak - held) > 0.002f || lit != clipped;
    level = position;
    held = peak;
    clipped = lit;

    // another input with sound on it, while this one is silent (T4: "Sound is coming in on Input 3")
    auto loudestOther = -1;
    auto loudestOtherLevel = 0.0f;

    for (auto& s : sockets)
    {
        const auto l = a.daw.inputLevel (s.input);
        const auto p = positionOfDb (Decibels::gainToDecibels (l, -100.0f));
        changed = changed || std::abs (p - s.level) > 0.01f;
        s.level = p;

        if (! s.mine && l > loudestOtherLevel && l > Decibels::decibelsToGain (-50.0f))
        {
            loudestOther = s.input;
            loudestOtherLevel = l;
        }
    }

    // (held a moment both ways, so the line does not flicker; never during a take, when the input cannot change)
    const auto wanted = ! locked() && (noInput || gain < Decibels::decibelsToGain (-60.0f)) ? loudestOther : -1;
    quietTicks = wanted >= 0 ? quietTicks + 1 : 0;

    if (wanted >= 0 && quietTicks > 45 && instead != wanted)
    {
        instead = wanted;
        insteadText = "Sound is coming in on Input " + String (instead + 1) + ".";
        layOut();
        changed = true;
    }
    else if (instead >= 0 && wanted < 0 && (locked() || (! noInput && gain > Decibels::decibelsToGain (-60.0f))))
    {
        instead = -1;
        layOut();
        changed = true;
    }

    if (changed)
        repaint();
}

void InputPanel::paint (Graphics& g)
{
    const auto t = trackTree();

    if (! trackinput::isAudioTrack (a, t))
        return;

    g.setColour (pt::bg3);
    g.fillRoundedRectangle (frame.toFloat(), pt::cornerCard);
    const auto isLocked = locked();

    for (auto r : { inCard, levelCard, hearCard, takeCard })
        if (! r.isEmpty())
        {
            g.setColour (pt::bg4.darker (0.12f));
            g.fillRoundedRectangle (r.toFloat(), pt::cornerCard);
        }

    const auto title = [&] (Rectangle<int> card, const String& words)
    {
        pt::drawLabel (g, words, card.reduced (18, 14).withHeight (16), pt::text3, Justification::centredLeft, cardTitle());
    };

    // --- COMES IN ON
    title (inCard, "Comes in on");
    {
        const auto field = chooser.toFloat();
        g.setColour (over == Spot::chooser && ! isLocked ? pt::bg5 : pt::bg2);
        g.fillRoundedRectangle (field, pt::cornerControl);
        pt::drawIcon (g, pt::Icon::socket, Rectangle<float> (field.getX() + 10.0f, field.getCentreY() - 8.0f, 16.0f, 16.0f), isLocked ? pt::textOff : pt::text2, 1.5f);
        g.setColour (isLocked ? pt::text3 : missing ? pt::warn : pt::text1);
        g.setFont (pt::font (15.0f, ui::Weight::medium));
        g.drawFittedText (chooserText, chooser.withTrimmedLeft (34).withTrimmedRight (26), Justification::centredLeft, 1, 0.8f);
        pt::drawIcon (g, pt::Icon::chevronDown, Rectangle<float> (field.getRight() - 22.0f, field.getCentreY() - 6.0f, 12.0f, 12.0f), pt::text3, 1.5f);

        drawSegments (g, monoBox.getUnion (pairBox), { { monoBox, "Mono" }, { pairBox, "Stereo pair" } }, noInput ? -1 : stereo ? 1 : 0, ! isLocked && ! noInput,
                      over == Spot::mono ? 0 : over == Spot::pair ? 1 : -1);

        auto line = inCard.reduced (18, 14).withTrimmedTop (22 + 34 + 8);

        if (missing)
        {
            g.setColour (pt::warn);
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) line.getX() + 3.5f, (float) line.getY() + 10.0f }));
            AttributedString s;
            s.append (problem + ".", pt::font (14.0f, ui::Weight::bold), pt::warn);
            s.append (" The track keeps its takes and plays them. Choose another input to record on it, or connect the interface it was on.", bodyFont(), pt::warn);
            s.setLineSpacing (3.0f);
            TextLayout layout;
            layout.createLayout (s, (float) line.getWidth() - 14.0f);
            layout.draw (g, line.withTrimmedLeft (14).toFloat().withHeight (jmin ((float) line.getHeight(), layout.getHeight())));
        }
        else
        {
            drawWrapped (g, "The socket on the interface you are plugged into.", bodyFont(), pt::text2, line);
        }

        for (int i = 0; i < (int) sockets.size(); ++i)
        {
            const auto& s = sockets[(size_t) i];
            const auto box = s.area.toFloat();
            const auto hovered = over == Spot::socket && overSocket == i && ! isLocked && ! s.mine;
            g.setColour (hovered ? pt::bg5 : s.mine ? pt::bg4 : pt::bg3);
            g.fillRoundedRectangle (box, 6.0f);

            if (s.mine)
            {
                g.setColour (missing ? pt::warn : pt::text1);
                g.drawRoundedRectangle (box.reduced (1.0f), 6.0f, 2.0f);
            }

            // the socket, its number, who plays it; a thin meter along the foot: what comes in on it now (T12 answer 3)
            const auto ring = Rectangle<float> (box.getCentreX() - 11.0f, box.getY() + 6.0f, 22.0f, 22.0f);
            g.setColour (pt::bg0);
            g.fillEllipse (ring);
            g.setColour (s.mine ? pt::text1 : pt::line2.brighter (0.25f));
            g.drawEllipse (ring.reduced (1.0f), 1.8f);
            g.setColour (pt::line2.brighter (0.3f));
            g.drawEllipse (ring.withSizeKeepingCentre (7.0f, 7.0f), 1.3f);
            g.setColour (s.mine ? pt::text1 : pt::text2);
            g.setFont (pt::numbers (13.0f, ui::Weight::medium));
            g.drawText (String (s.input + 1), Rectangle<float> (box.getX(), ring.getBottom() + 2.0f, box.getWidth(), 16.0f), Justification::centred, false);
            g.setColour (s.free || s.dim ? pt::text3 : pt::text1);
            {
                // the plate: spaced capitals when they fit, else smaller, else cut with a dot
                const auto room = s.area.getWidth() - 4;
                auto text = s.label.toUpperCase();
                auto font = pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.08f);

                for (auto size : { 9.0f, 8.0f })
                    if (pt::width (font, text) > room)
                        font = pt::font (size, ui::Weight::bold);

                while (text.length() > 2 && pt::width (font, text) > room)
                    text = text.dropLastCharacters (text.endsWithChar ('.') ? 2 : 1).trimEnd() + ".";

                g.setFont (font);
                g.drawText (text, Rectangle<int> (s.area.getX() + 2, (int) ring.getBottom() + 18, room, 13), Justification::centred, false);
            }

            const auto well = Rectangle<float> (box.getX() + 7.0f, box.getBottom() - 7.0f, box.getWidth() - 14.0f, 3.0f);
            g.setColour (pt::meterWell);
            g.fillRoundedRectangle (well, 1.5f);

            if (s.level > 0.01f)
            {
                g.setColour (s.level > positionOfDb (-1.0f) ? pt::meterClip : s.level > positionOfDb (-6.0f) ? pt::meterHot : pt::ok);
                g.fillRoundedRectangle (well.withWidth (well.getWidth() * s.level), 1.5f);
            }

            if (s.mine && ! missing)
            {
                const auto badge = Rectangle<float> (14.0f, 14.0f).withCentre ({ box.getRight() - 3.0f, box.getY() + 3.0f });
                g.setColour (pt::bg2);
                g.fillEllipse (badge);
                pt::drawIcon (g, pt::Icon::check, badge.reduced (2.5f), pt::ok, 2.0f);
            }
        }

        if (socketsLeftOut > 0 && ! sockets.empty())
        {
            g.setColour (pt::text3);
            g.setFont (pt::font (12.0f));
            g.drawText ("+" + String (socketsLeftOut) + " in the list", Rectangle<int> (sockets.back().area.getRight() + 8, sockets.back().area.getCentreY() - 8, 90, 16),
                        Justification::centredLeft, false);
        }

        if (! insteadArea.isEmpty())
        {
            auto r = insteadArea;
            g.setColour (pt::ok);
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) r.getX() + 3.5f, (float) r.getCentreY() }));
            r.removeFromLeft (14);
            g.setColour (pt::text1);
            g.setFont (bodyFont());
            const auto w = pt::width (bodyFont(), insteadText) + 8;
            g.drawText (insteadText, r.removeFromLeft (w), Justification::centredLeft, false);
            const auto link = String ("Record that instead");
            g.setColour (over == Spot::instead ? pt::text1 : pt::text2);
            g.drawText (link, r, Justification::centredLeft, true);
            g.fillRect (r.getX(), r.getCentreY() + 9, jmin (r.getWidth(), pt::width (bodyFont(), link)), 1);
        }
    }

    // --- LEVEL
    title (levelCard, "Level");
    {
        auto top = loudestArea;
        pt::drawLabel (g, "Loudest", top.withTrimmedTop (16), pt::text3, Justification::centredLeft, cardTitle());
        const auto value = noInput || missing || loudest <= -99.0f ? String::fromUTF8 ("\xe2\x80\x93") : String (loudest, 1).replace ("-", String::fromUTF8 ("\xe2\x88\x92"));
        const auto unitW = pt::width (pt::font (14.0f), "dB") + 4;
        g.setColour (pt::text3);
        g.setFont (pt::font (14.0f));
        g.drawText ("dB", top.removeFromRight (unitW).withTrimmedTop (14), Justification::centredRight, false);
        g.setColour (pt::text1);
        g.setFont (pt::numbers (30.0f, ui::Weight::medium));
        g.drawText (value, top.withTrimmedRight (4), Justification::bottomRight, false);

        const auto bar = meterBar.toFloat();
        g.setColour (pt::meterWell);
        g.fillRoundedRectangle (bar, 2.0f);
        const auto zone = [&] (float fromDb, float toDb, Colour c)
        {
            const auto from = positionOfDb (fromDb), to = jmin (positionOfDb (toDb), level);

            if (to > from)
            {
                g.setColour (c);
                g.fillRect (bar.withLeft (bar.getX() + bar.getWidth() * from).withRight (bar.getX() + bar.getWidth() * to));
            }
        };
        zone (-60.0f, -6.0f, pt::meter);
        zone (-6.0f, -1.0f, pt::meterHot);
        zone (-1.0f, 0.0f, pt::meterClip);

        if (held > 0.005f)
        {
            g.setColour (pt::meterPeak);
            g.fillRect (bar.getX() + bar.getWidth() * held - 1.0f, bar.getY() - 2.0f, 2.0f, bar.getHeight() + 4.0f);
        }

        // AIM: -18 to -6 dB, a bracket under the scale
        const auto aimFrom = bar.getX() + bar.getWidth() * positionOfDb (-18.0f), aimTo = bar.getX() + bar.getWidth() * positionOfDb (-6.0f);
        g.setFont (pt::numbers (11.0f));

        for (const auto db : { -60, -48, -36, -24, -18, -12, -6, 0 })
        {
            const auto x = bar.getX() + bar.getWidth() * positionOfDb ((float) db);
            g.setColour (pt::text3);
            g.drawText (db == 0 ? String ("0") : String (db).replace ("-", String::fromUTF8 ("\xe2\x88\x92")), Rectangle<float> (x - 16.0f, bar.getBottom() + 6.0f, 32.0f, 14.0f),
                        Justification::centred, false);
        }

        if (! noInput && ! missing)
        {
            const auto y = bar.getBottom() + 24.0f;
            g.setColour (pt::text2);
            g.fillRect (aimFrom, y, aimTo - aimFrom, 1.5f);
            g.fillRect (aimFrom, y - 4.0f, 1.5f, 4.0f);
            g.fillRect (aimTo - 1.5f, y - 4.0f, 1.5f, 4.0f);
            pt::drawLabel (g, "Aim", Rectangle<float> (aimFrom, y + 2.0f, aimTo - aimFrom, 14.0f).toNearestInt(), pt::text2, Justification::centred,
                           pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.10f));
        }

        // CLIP: lit after a sound too loud for the interface; a click puts it out
        const auto c = clipLight.toFloat();

        if (clipped)
        {
            g.setColour (pt::meterClip.withAlpha (0.25f));
            g.fillEllipse (c.expanded (4.0f));
        }

        g.setColour (clipped ? pt::meterClip : pt::rec.withAlpha (0.22f));
        g.fillEllipse (c);

        auto words = levelCard.reduced (18, 14).withTrimmedTop (meterBar.getBottom() + 50 - levelCard.getY() - 14);

        if (noInput || missing)
        {
            drawWrapped (g, noInput ? String ("Nothing can come in: no input is chosen.") : "Nothing can come in: " + problem + ".", bodyFont(), pt::text2, words);
        }
        else
        {
            words.removeFromTop (drawWrapped (g, clipped ? String ("Clip is lit: it came in too loud. Turn the gain knob on the interface back a little, then click the light.")
                                                         : wide() ? String ("Turn the gain knob on the interface while playing your loudest, until the loudest notes land in AIM.")
                                                                  : String ("Play your loudest and turn the interface's gain knob until it lands in AIM."),
                                              bodyFont(), clipped ? pt::meterClip.brighter (0.3f) : pt::text2, words) + 8);

            if (words.getHeight() > 30)   // (kept at every width: straight in without INST, the meter hardly moves)
                drawWrapped (g, wide() ? String ("Guitar or bass straight in? Press INST on the interface, by its socket.")
                                       : String ("Guitar or bass straight in? Press INST by its socket."), bodyFont(), pt::text2, words);
        }
    }

    // --- HEAR IT
    title (hearCard, "Hear it");
    {
        const auto choice = monitor == Monitor::automatic ? 0 : monitor == Monitor::on ? 1 : 2;
        drawSegments (g, whenBox.getUnion (neverBox), { { whenBox, "When armed" }, { alwaysBox, "Always" }, { neverBox, "Never" } }, choice, ! noInput,
                      over == Spot::whenArmed ? 0 : over == Spot::always ? 1 : over == Spot::never ? 2 : -1);

        auto words = hearCard.reduced (18, 14).withTrimmedTop (22 + 34 + 10);
        g.setColour (heard ? pt::ok : pt::text3);
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) words.getX() + 3.5f, (float) words.getY() + 10.0f }));
        words.removeFromTop (drawWrapped (g, hearLine, bodyFont(), heard ? pt::text1 : pt::text2, words.withTrimmedLeft (14)) + 8);

        const auto more = [&] (const String& line, Colour c)
        {
            if (line.isNotEmpty() && words.getHeight() > 16)
                words.removeFromTop (drawWrapped (g, line, bodyFont(), c, words) + 8);
        };

        more (lateLine, pt::warn);

        if (wide())
            more (outputLine, pt::text2);

        more (howlLine, pt::text2);
    }

    // --- TAKE
    if (! takeCard.isEmpty())
    {
        title (takeCard, "Take");
        auto words = takeCard.reduced (18, 14).withTrimmedTop (22);
        words.removeFromTop (drawWrapped (g, takeLine, pt::font (15.0f, ui::Weight::medium), takes > 0 ? pt::text1 : pt::text2, words) + 8);

        if (! takeLanesBox.isEmpty())
        {
            pt::drawButton (g, takeLanesBox, "Take lanes", true, over == Spot::takeLanes);
            words = words.withTop (takeLanesBox.getBottom() + 12);
        }

        drawWrapped (g, takeLine2, bodyFont(), pt::text2, words);
    }
}

InputPanel::Spot InputPanel::spotAt (Point<int> p, int* socket) const
{
    if (chooser.contains (p))       return Spot::chooser;
    if (monoBox.contains (p))       return Spot::mono;
    if (pairBox.contains (p))       return Spot::pair;
    if (clipLight.expanded (8).contains (p))   return Spot::clip;
    if (whenBox.contains (p))       return Spot::whenArmed;
    if (alwaysBox.contains (p))     return Spot::always;
    if (neverBox.contains (p))      return Spot::never;
    if (takeLanesBox.contains (p))  return Spot::takeLanes;
    if (insteadArea.contains (p))   return Spot::instead;

    for (int i = 0; i < (int) sockets.size(); ++i)
        if (sockets[(size_t) i].area.contains (p))
        {
            if (socket != nullptr)
                *socket = i;

            return Spot::socket;
        }

    return Spot::none;
}

void InputPanel::choose (int left, int right)
{
    if (locked())
    {
        a.say ("Not while recording: press Space or Stop first.");
        return;
    }

    const auto t = trackTree();
    const auto wasArmed = flagIn (t, ids::armed), couldRecord = a.daw.canRecord (t);

    if (! a.daw.setTrackInput (trackId, left, right))
        return;

    // armed again if it was (another input), or armed now if it could not record before (no input, or a missing one):
    // choosing where it comes in is the step before recording. Disarmed by hand stays disarmed.
    auto said = false;

    if (left >= 0 && ! flagIn (t, ids::armed) && a.daw.canRecord (t) && (wasArmed || ! couldRecord))
        if (a.daw.armTrack (trackId, true))
            said = (trackinput::sayArmed (a, trackId), true);

    if (! said)   // (the help line never keeps words about the input it was on)
        a.say (textIn (t, ids::name) + " comes in on " + trackinput::inputWords (a.engine, left, right) + " now."
               + (left < 0 ? String (" It plays its files.") : a.daw.trackInputHeard (trackId) ? String (" You hear it.") : String (" Not heard now.")));

    instead = -1;
    quietTicks = 0;
    loudest = -100.0f;
    a.daw.clearInputClips();
    refresh();
}

void InputPanel::click (Spot spot, int socket)
{
    const auto t = trackTree();
    const auto left = a.project.inputOf (t), right = a.project.inputRightOf (t);

    switch (spot)
    {
        case Spot::chooser:
        {
            if (locked())
                return a.say ("Not while recording: press Space or Stop first.");

            auto choices = std::make_shared<std::vector<std::pair<int, int>>>();
            auto menu = trackinput::inputMenu (a, trackId, 1, *choices);
            menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (chooser)),
                                [safe = SafePointer<InputPanel> (this), choices] (int result)
            {
                if (safe != nullptr && isPositiveAndBelow (result - 1, (int) choices->size()))
                    safe->choose ((*choices)[(size_t) result - 1].first, (*choices)[(size_t) result - 1].second);
            });
            return;
        }

        case Spot::mono:
            if (! noInput && stereo)   choose (left, -1);
            return;

        case Spot::pair:
            if (! noInput && ! stereo)
            {
                // the pair the input belongs to: 1-2, 3-4...; past the last input, the one before it
                const auto count = a.daw.interfaceInputs();
                auto l = left - (left % 2);

                if (left >= Engine::secondInputBase || l + 1 >= count)
                    return a.say ("Input " + String (left + 1) + " has no partner for a stereo pair on this interface.");

                choose (l, l + 1);
            }
            return;

        case Spot::socket:
            if (isPositiveAndBelow (socket, (int) sockets.size()) && ! sockets[(size_t) socket].mine)
            {
                const auto input = sockets[(size_t) socket].input;
                const auto count = a.daw.interfaceInputs();
                const auto l = input - (input % 2);
                choose (stereo && l + 1 < count ? l : input, stereo && l + 1 < count ? l + 1 : -1);
            }
            return;

        case Spot::clip:
            a.daw.clearInputClips();
            clipped = false;
            repaint();
            return;

        case Spot::whenArmed:
        case Spot::always:
        case Spot::never:
        {
            if (noInput)
                return;

            const auto wanted = spot == Spot::whenArmed ? Monitor::automatic : spot == Spot::always ? Monitor::on : Monitor::off;
            a.daw.setTrackMonitor (trackId, wanted);

            const auto words = trackinput::inputWords (a.engine, left, right);
            const auto name = textIn (t, ids::name);

            if (wanted == Monitor::on && ! trackinput::livePlayersOn (a, t).isEmpty())
                a.say ("Hear it: always. " + words + " is heard twice now: through "
                       + trackinput::livePlayersOn (a, t)[0]->name + " and through " + name + ".");
            else   // (the header's headphones say the same: the help line never keeps an old choice)
                a.say (wanted == Monitor::off ? "Hear it: never. " + words + " is not played to you on " + name + "."
                     : wanted == Monitor::on ? "Hear it: always. You hear " + words + " on " + name + ", its record button lit or not."
                     : "Hear it: when armed. You hear " + words + " on " + name + " while its record button is lit.");

            refresh();
            return;
        }

        case Spot::takeLanes:
            a.showTakes (trackId, a.takesOpen.count (trackId) == 0);
            return;

        case Spot::instead:
            if (instead >= 0)
                choose (instead, -1);
            return;

        case Spot::none:
            return;
    }
}

String InputPanel::tipAt (Point<int> p, String& name) const
{
    int socket = -1;
    const auto t = trackTree();
    const auto input = trackinput::inputWords (a.engine, a.project.inputOf (t), a.project.inputRightOf (t));

    switch (spotAt (p, &socket))
    {
        case Spot::chooser:     name = "Comes in on"; return "The socket on the interface you are plugged into. Click to choose" + String (locked() ? ". Not while recording" : "");
        case Spot::mono:
        case Spot::pair:        name = "Mono, Stereo pair"; return "Mono: one input. Stereo pair: two inputs, left and right (a keyboard, a pair of microphones)";
        case Spot::clip:        name = "Clip"; return "Lit when what came in was too loud for the interface and distorted. Turn the gain knob back a little, then click to put it out";
        case Spot::whenArmed:
        case Spot::always:
        case Spot::never:       name = "Hear it"; return "When armed: you hear the input while its record button is lit. Always: even when it is off. Never: not heard (a microphone near speakers)";
        case Spot::takeLanes:   name = "Take lanes"; return "Shows every take of this track under it, to choose which part of which is heard. Shift A";
        case Spot::instead:     name = "Input " + String (instead + 1); return "Click: record Input " + String (instead + 1) + " on this track in place of " + input;
        case Spot::socket:
        {
            const auto& s = sockets[(size_t) socket];
            name = "Input " + String (s.input + 1);
            const auto who = trackinput::whoWords (a, s.input, -1, trackId);
            return s.mine ? textIn (t, ids::name) + " records it" + (who != "free" ? ". " + who.substring (0, 1).toUpperCase() + who.substring (1) + " plays it too" : String())
                 : who == "free" ? "Free. Click: record Input " + String (s.input + 1) + " on this track"
                                 : who.substring (0, 1).toUpperCase() + who.substring (1) + ". Click: record it on this track too";
        }
        case Spot::none:        break;
    }

    if (meterBar.expanded (0, 30).contains (p) || loudestArea.contains (p))
    {
        name = "Loudest";
        return (loudest > -99.0f ? String (loudest, 1) + " dB. " : String()) + "Aim for AIM with the gain knob on the interface. If CLIP lights, turn it back a little and click the light";
    }

    if (takeCard.contains (p))
    {
        name = "Kept as it comes in";
        return "One file a take, before the effects, so they can still be changed. Export makes a copy with them";
    }

    name = "Input";
    return "What " + textIn (t, ids::name) + " records and how you hear it";
}

void InputPanel::mouseMove (const MouseEvent& e)
{
    int socket = -1;
    const auto spot = spotAt (e.getPosition(), &socket);
    const auto clickable = spot != Spot::none && ! ((spot == Spot::chooser || spot == Spot::mono || spot == Spot::pair || spot == Spot::socket || spot == Spot::instead) && locked());
    setMouseCursor (clickable ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);

    if (std::exchange (over, spot) != spot || std::exchange (overSocket, socket) != socket)
        repaint();

    String name;
    const auto text = tipAt (e.getPosition(), name);
    ui::setHelp (*this, name, text);
    setTooltip (name + ". " + text);
}

void InputPanel::mouseExit (const MouseEvent&)
{
    over = Spot::none;
    overSocket = -1;
    repaint();
}

void InputPanel::mouseDown (const MouseEvent& e)
{
    if (spotAt (e.getPosition()) == Spot::clip)
        click (Spot::clip, -1);
}

void InputPanel::mouseUp (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;

    int socket = -1;
    const auto spot = spotAt (e.getPosition(), &socket);

    if (spot != Spot::clip && spot == spotAt (e.getMouseDownPosition()))
        click (spot, socket);
}

var InputPanel::describe() const
{
    const auto box = [this] (Rectangle<int> r) -> var
    {
        if (r.isEmpty()) return {};
        const auto at = r + getPosition();
        return Array<var> { at.getX(), at.getY(), at.getWidth(), at.getHeight() };
    };

    auto* o = new DynamicObject();
    o->setProperty ("track", trackId);
    o->setProperty ("chooser", chooserText);
    o->setProperty ("stereo", stereo);
    o->setProperty ("missing", missing);
    o->setProperty ("noInput", noInput);
    o->setProperty ("problem", problem);
    o->setProperty ("hear", monitor == Monitor::automatic ? "whenArmed" : monitor == Monitor::on ? "always" : "never");
    o->setProperty ("heard", heard);
    o->setProperty ("hearLine", hearLine);
    o->setProperty ("outputLine", outputLine);
    o->setProperty ("howlLine", howlLine);
    o->setProperty ("lateLine", lateLine);
    o->setProperty ("takeLine", takeLine);
    o->setProperty ("takeShown", ! takeCard.isEmpty());
    o->setProperty ("instead", instead >= 0 ? insteadText : String());
    o->setProperty ("loudest", loudest);
    o->setProperty ("clip", clipped);
    o->setProperty ("locked", locked());
    o->setProperty ("chooserRect", box (chooser));
    o->setProperty ("monoRect", box (monoBox));
    o->setProperty ("pairRect", box (pairBox));
    o->setProperty ("whenRect", box (whenBox));
    o->setProperty ("alwaysRect", box (alwaysBox));
    o->setProperty ("neverRect", box (neverBox));
    o->setProperty ("clipRect", box (clipLight));
    o->setProperty ("cards", Array<var> { box (inCard), box (levelCard), box (hearCard), box (takeCard) });
    Array<var> shown;

    for (const auto& s : sockets)
    {
        auto* x = new DynamicObject();
        x->setProperty ("input", s.input);
        x->setProperty ("label", s.label);
        x->setProperty ("mine", s.mine);
        x->setProperty ("free", s.free);
        x->setProperty ("level", s.level);
        x->setProperty ("rect", box (s.area));
        shown.add (var (x));
    }

    o->setProperty ("sockets", shown);
    o->setProperty ("socketsLeftOut", socketsLeftOut);
    return var (o);
}

String InputPanel::test (const StringArray& w)
{
    if (w[0] == "socket")   { for (int i = 0; i < (int) sockets.size(); ++i) if (sockets[(size_t) i].input == w[1].getIntValue()) { click (Spot::socket, i); return {}; } return "no socket " + w[1] + "\n"; }
    if (w[0] == "mono")     { click (Spot::mono, -1); return {}; }
    if (w[0] == "pair")     { click (Spot::pair, -1); return {}; }
    if (w[0] == "hear")     { click (w[1] == "always" ? Spot::always : w[1] == "never" ? Spot::never : Spot::whenArmed, -1); return {}; }
    if (w[0] == "clip")     { click (Spot::clip, -1); return {}; }
    if (w[0] == "take")     { pretendTake = w[1] == "on"; refresh(); return {}; }
    return "input: " + w.joinIntoString (" ") + "?\n";
}
}
