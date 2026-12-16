#pragma once

#include "ChannelStrip.h"
#include "StageArt.h"

/*  THE EQUIPMENT ROOM (Design/03-stage.md revision T, T3 and T4): one still picture, the same for everybody, with the
    chosen player's own gear at the front. What is behind is scenery: pointing at it changes only the help line.

    The pictures are the stage-artist's second catalogue (stage::artFolder (Room::equipment), art/stage/equipment.json), put
    together by a stage::Art of its own; what stands where is stage::layoutEquipment's. Without a catalogue the front is
    drawn as plain blocks with names on them, on a dark ground.

    It owns no settings and keeps ids, never a Member*. Message thread only. */
class GearRoom final : public Component,
                       private Timer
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
        bool picture = false;            // a pedalboard that is a picture only (looks::Rig::boardIsPicture): no outline or
                                         //   click of its own; pointing at it outlines its amp, a click does the amp's (V11)
        String group;                    // a board and its loose pedals (stage::Piece::group): one thing to point at and click
        bool operator== (const Piece& o) const   { return spot == o.spot && item == o.item && memberId == o.memberId && picture == o.picture && group == o.group; }
    };
    std::vector<Piece> pieces() const;
    StringArray chosenSpots() const;   // the chosen instrument's pieces, outlined
    bool placed() const;          // the equipment room with a place per instrument (eq1, eq2, eq3)
    String notDrawn() const;      // the player's instruments the room has no place for, said in words

    std::function<void (int instrumentId)> onOpenPlugin, onChoosePlugin, onInstrument;

    void paint (Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    var describe() const;
    String test (const StringArray& words);      // a test copy: "click <spot>", "point <spot>|background"

private:
    using Frame = stage::Art::Frame;
    void timerCallback() override;               // a fade, and the sharp picture once a new size has settled
    void ask();                                  // the picture of what stands there now, at this size
    void ready();
    Rectangle<double> crop() const;
    void paintPicture (Graphics&);
    const stage::Art::Outline* outlineOf (const String& spot) const;
    Rectangle<float> areaOf (const String& spot) const;
    int at (Point<float>) const;                 // which piece, the nearest first; -1: the scenery
    void pointAt (int piece);
    StringArray ringed() const;                  // the spots outlined for the piece pointed at: its own; every pedal of a rig's board
                                                 //   for any one of them; for a picture-only board (or its pedals) its amp's
    void click (int piece);

    Engine& engine;
    int shownId = 0, pointed = -2;
    String lastRing;                             // (a test copy) what the last pointing outlined (spots, ", "), kept after the pointer has left
    std::vector<Piece> front;
    std::map<String, double> lit;                // a spot whose piece is new, and since when (0: its picture is still being made)
    std::unique_ptr<stage::Art> art;             // none: the plain blocks
    std::vector<stage::Piece> asked;
    Rectangle<int> askedSize;
    float askedScale = 0.0f;
    std::shared_ptr<const Frame> shown, fading;
    double fadeStarted = 0.0, resizedAt = 0.0;
    static constexpr double fadeMs = 250.0, settleMs = 150.0;
    static constexpr double litMs = 1500.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GearRoom)
};
