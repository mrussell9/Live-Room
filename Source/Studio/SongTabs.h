#pragma once

#include "StudioLook.h"

/** The songs, as tabs along the top of the Studio: one for each song the band is working on (each is a
    project of its own: Studio.h, "songs"). Click one to switch to it, "+" for a fresh one, double-click to
    rename, drag to put them in another order, the cross to put one away (the song itself is kept, and comes
    back from the menu at the end). Nothing here works while recording.
*/
namespace studio
{
/** A name for the next song: the setlist scene the band is on, if no song is called that yet; otherwise "Song N". */
String suggestSongName (Engine&);

class SongTabs final : public Component,
                       public SettableTooltipClient
{
public:
    explicit SongTabs (Engine&);

    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;

    void refresh();                      // the songs, the open one or the recording state changed
    void startNewSong();                 // opens the field for the new song's name
    void startRename();                  // the open song's name becomes a field
    bool typing() const                  { return box != nullptr; }
    /** Delete song...: asks first (what goes, that it can't be undone, what opens in its place), then Studio::deleteSong. */
    void askToDelete (const String& name);

    /** In a narrow window the tabs give way to one song menu (Design/05-studio.md section 2): the open song's name
        and an arrow, and the menu holds every tab, New song, Open a song again, Rename, Put away and Delete song. */
    void setCompact (bool);
    bool compact() const                 { return oneMenu; }
    int fullWidth() const;               // what the tabs, + and the arrow need across
    int compactWidth() const;            // what the one menu needs

    std::function<void (const String&)> say;   // a line for the Studio's status bar
    std::function<void()> wantFocus;

    static constexpr int height = 34;

    /** For the developer's test driver: each tab's name and where it is. */
    var describe() const;
    void openMenuForTest();              // the compact form's menu, or the open song's tab menu

private:
    struct Tab { String name; Rectangle<int> area, cross; };
    int tabAt (Point<int>) const;
    void layOut();
    void showTabMenu (int index);
    void showOtherSongs();
    void showSongMenu();                 // the compact form's one menu
    String deleteQuestion (const String& name) const;
    static int tabWidth (const String& name);
    void finish (bool keep);

    Engine& engine;
    Studio& daw;
    std::vector<Tab> tabs;
    String current;
    bool busy = false;                   // recording or exporting: nothing can be switched
    int hover = -1, pressed = -1, dropBefore = -1;
    bool hoverCross = false, dragging = false;
    IconButton addButton { "New song", icons::plus(), "A fresh song, in a tab of its own" },
               otherButton { "Other songs", icons::chevron(), "Songs that have no tab: open one again" };
    std::unique_ptr<TextEditor> box;     // a name being typed: a new song's, or the open one's
    bool naming = false;                 // (true: a new song. false: renaming the open one)
    bool oneMenu = false;
    Rectangle<int> menuArea;             // the compact form's button
    Rectangle<int> boxArea;
};
}
