#pragma once

#include "ChannelStrip.h"

/*  THE EQUIPMENT ROOM (Design/03-stage.md revision T, T3 and T4): one still picture, the same for everybody, with the
    chosen player's own gear at the front. What is behind is scenery: pointing at it changes only the help line.

    The pictures are the stage-artist's second catalogue (Resources/equipment, art/stage/equipment.json). Until it is there
    the front is drawn as plain blocks with names on them, on a dark ground: never the older room.

    It owns no settings and keeps ids, never a Member*. Message thread only. */
class GearRoom final : public Component
{
public:
    explicit GearRoom (Engine&);

    void show (int instrumentId);        // whose gear, and which of theirs stands in the middle; 0: an empty front
    void refresh();                      // the band changed: what is new is outlined for a moment (T4)
    void tick();

    /*  What stands at the front: the instrument shown with its amp, then their other guitars and basses, then their own
        microphone (T3's table). The spots are the catalogue's (eq.stand, eq.amp, eq.kit, eq.keys, eq.mic, eq.stand2, eq.stand3, eq.mic2). */
    struct Piece
    {
        String spot, item;
        int memberId = 0;
        bool opens = false;              // a click opens the plugin (the amp, kit, keyboard, singer's microphone)
        bool operator== (const Piece& o) const   { return spot == o.spot && item == o.item && memberId == o.memberId; }
    };
    std::vector<Piece> pieces() const;

    std::function<void (int instrumentId)> onOpenPlugin, onChoosePlugin, onInstrument;

    void paint (Graphics&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    var describe() const;
    String test (const StringArray& words);      // a test copy: "click <spot>", "point <spot>|background"

private:
    Rectangle<float> areaOf (const String& spot) const;
    int at (Point<float>) const;                 // which piece, the nearest first; -1: the scenery
    void pointAt (int piece);
    void click (int piece);

    Engine& engine;
    int shownId = 0, pointed = -2;
    std::vector<Piece> front;
    std::map<String, double> lit;                // a spot whose piece is new, and since when
    static constexpr double litMs = 1500.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GearRoom)
};
