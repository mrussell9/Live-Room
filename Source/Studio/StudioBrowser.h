#pragma once

#include "Arrange.h"

namespace studio
{
/** The browser (key B, the right side panel; Design/05-studio.md section 10): two tabs.

      Effects     a search field, then every installed effect plugin grouped by maker, "Built into macOS" first; each
                  row says AU or VST3. Drag one onto a track's header or lane, or press Return (or double-click), to add
                  it at the end of the chosen track's effects. A drag carries "effect:<identifier>".
      Song files  every recording in this song's folder (Arrange::songFiles), grouped by take, with where each is
                  used and how long it is. Drag one onto a lane to place it there. A drag carries "songfile:<name>".

    Song files reads the song's folder, which opens every media file, so it is read only when the browser opens, when
    its tab is chosen, after a take ends and when the song changes: never on a timer, never on each edit.

    Before a drag picture is shown, onDragStarting is called, so the view can hide a plugin's own view (a native view
    lies above anything drawn, the drag picture included): the hide-first rule of docs/architecture.md section 6.
*/
class StudioBrowser final : public Component
{
public:
    explicit StudioBrowser (Arrange&);
    ~StudioBrowser() override;

    void refresh();                      // after the song, the tracks or the selection changed
    void tick();                         // once per screen refresh: notices a take ending
    void describe (DynamicObject&) const;   // what it shows, for a test copy's driver

    std::function<void()> onDragStarting;   // before a drag picture appears: hide what a picture cannot cover

    enum class Tab { effects, files };
    void showTab (Tab);

    /** A test copy's words (StudioTest "do browser ..."): tab effects|files, search <words>, select <row>, return.
        The drag description of the selected row is dragDescription(). */
    void test (const StringArray& words, String& errors);
    String dragDescription() const;

    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;
    void visibilityChanged() override;

private:
    struct Row
    {
        bool header = false;
        String text, sub, side;          // the name, a dim second line (song files), at the right ("AU", "0:12")
        String drag;                     // what a drag of it carries
        String format;                   // effects: which plugin it is and its kind ("AUDelay · Audio Unit"), for the hover help
        int choice = -1;                 // effects: which of `choices`
        int height = 22;
    };

    class List;
    void rebuildRows();
    void loadFiles();                    // reads the song's folder: see above for when
    void addChosen();                    // Return or a double-click on an effect
    void startDrag (int row);

    Arrange& a;
    Tab tab = Tab::effects;
    Array<PluginDescription> choices;
    std::vector<Arrange::SongFile> files;
    bool filesStale = true, wasRecording = false;
    ValueTree shownSong;
    int fileReads = 0;                   // (a test copy: how often the folder was read)
    std::vector<Row> rows;
    int selected = -1;

    IconButton effectsTab { "Effects", {}, "Effect plugins to add to a track" },
               filesTab { "Song files", {}, "The recordings in this song's folder" };
    TextEditor search;
    Viewport viewport;
    std::unique_ptr<List> list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioBrowser)
};
}
