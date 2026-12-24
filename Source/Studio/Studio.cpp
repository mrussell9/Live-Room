#include "Studio.h"
#include "Timeline.h"
#include "DrumChart.h"
#include "../Engine.h"

/*  The message-thread half of the Studio. What it does, in the order it appears below:

    THE PROJECT     keeps one open, remembers which, saves it a few seconds after any edit.
    THE SNAPSHOT    whenever the project or the band changes, flattens the project into what the audio thread
                    plays (Timeline.h) and hands it over.
    RECORDING       gives every armed track a tap and a file, starts the timeline, and when it stops turns the
                    files into clips: one undoable edit, as new takes over whatever they cover.
    EXPORT          takes the graph away from the audio device, runs it as fast as it will go on another
                    thread, and gives it back.

    LATENCY         A player hears timeline position P when the block that contains P has passed through the
                    graph's delay compensation (G samples: zero unless a plugin reports a delay) and the
                    output's latency (O). What they play in answer comes back through the input's latency (I),
                    one device buffer later (B). So a sample recorded at the bare input belongs G + O + B + I
                    earlier on the timeline than the block it arrived in; one recorded after the member's
                    plugin belongs that plugin's own delay earlier still; and a MIDI message, which has no
                    input latency, belongs G + O + B earlier (as does the sound an instrument plugin makes of
                    it, plus that plugin's delay). Each file is longer than its clip by that much
                    at the front (the clip's offset skips it), and the taps run on that much longer after
                    stop, so nothing played before the stop is lost.
*/
namespace studio
{
namespace
{
int64 intOf (const ValueTree& v, const Identifier& name)     { return (int64) v.getProperty (name, 0); }
String textOf (const ValueTree& v, const Identifier& name)   { return v.getProperty (name).toString(); }
bool flagOf (const ValueTree& v, const Identifier& name)     { return (bool) v.getProperty (name, false); }

struct MidiNote { int64 t, length; int note, velocity, channel; };
struct MidiControl { int64 t; int number, value, channel; };

var object()   { return var (new DynamicObject()); }
void set (var& o, const char* name, const var& value)   { o.getDynamicObject()->setProperty (name, value); }

std::unique_ptr<AudioFormatWriter> wavWriter (const File& file, double sampleRate, int channels, int bits)
{
    if (file.existsAsFile())   // never write over anything
        return {};

    std::unique_ptr<OutputStream> stream { file.createOutputStream() };

    if (stream == nullptr)
        return {};

    WavAudioFormat wav;
    return wav.createWriterFor (stream, AudioFormatWriterOptions{}.withSampleRate (sampleRate)
                                                                    .withNumChannels (channels)
                                                                    .withBitsPerSample (bits)
                                                                    .withSampleFormat (bits == 32 ? AudioFormatWriterOptions::SampleFormat::floatingPoint
                                                                                                  : AudioFormatWriterOptions::SampleFormat::integral));
}
}

//==============================================================================
struct Studio::Impl final : private ValueTree::Listener,
                            private AsyncUpdater,
                            private Timer,
                            private ChangeListener,
                            private MediaJobs::Host
{
    Impl (Studio& o, Engine& e) : owner (o), engine (e), timeline (e.timeline)
    {
        formats.registerBasicFormats();
        jobs.reset (new MediaJobs (static_cast<MediaJobs::Host&> (*this)));
        project.tree.addListener (this);

        if (const auto saved = parseXML (settingsFile()))
        {
            countIn = jlimit (0, 4, saved->getIntAttribute ("countInBars", 0));
            const auto last = saved->getStringAttribute ("project");

            for (auto* song : saved->getChildWithTagNameIterator ("Song"))   // the tabs, as they were left
                if (const auto name = song->getStringAttribute ("name"); projectsFolder().getChildFile (name).getChildFile ("project.xml").existsAsFile())
                    tabs.addIfNotAlreadyThere (name);

            // Loading the tree at launch must not hand the project's tempo to the band.
            const ScopedValueSetter<bool> quiet (ownChange, true);

            if (last.isNotEmpty() && openFolder (projectsFolder().getChildFile (last)))
                opened (false);
        }

        if (project.folder() == File())
            followBandTempo();

        currentTab = project.name();
        syncTabs();

        project.undo.clearUndoHistory();
        layFoundSeparations();   // (a separation finished while this song was not open: one undo step of its own)
        jobs->songOpened();      // (one stopped by a quit or a crash: waits for Carry on; an Original read meanwhile: laid)
        engine.addChangeListener (this);
        engine.onBandChanging = [this] (int memberId) { bandChanging (memberId); };
        engine.onPartSendChanged = [this] (const String& uid, int part, const Engine::PartSend* send) { keepPartSend (uid, part, send); };
        timeline.describe = [this] { return describe(); };
        timeline.command = [this] (const var& c) { command (c); };
        engine.mediaJobState = [this] { return jobForPhones(); };
        rebuild();
        startTimer (50);
    }

    ~Impl() override
    {
        stopTimer();
        engine.mediaJobState = nullptr;
        jobs.reset();   // (each helper's stdin ends: it exits; what it finished is kept for Carry on)
        cancelExport();
        closing = true;
        halt();
        finishRecording();
        engine.onBandChanging = nullptr;
        engine.onPartSendChanged = nullptr;
        timeline.describe = nullptr;
        timeline.command = nullptr;
        engine.removeChangeListener (this);
        project.tree.removeListener (this);
        cancelPendingUpdate();
        releaseTestCapture();

        keepOpenEffectStates();

        if (project.isDirty())
            saveNow();

        *alive = false;
        writeSettings();
        timeline.setSnapshot (nullptr);
        timeline.waitForAudioThread();
        effectsGoing();
        effects.clear();
    }

    //==========================================================================
    // WHAT THE USER MUST BE TOLD
    /** The latest thing the user has to know (a recording that stopped and why, a save that failed, a disk
        nearly full). It stays until they dismiss it or something newer takes its place.
    */
    void tell (const String& text)
    {
        if (text != notice)
        {
            notice = text;
            owner.sendChangeMessage();
        }
    }

    /** Saves the project. If that can't be done the user is told, once, and it is tried again at longer and
        longer intervals (5 s, 10 s... up to a minute) rather than on every tick.
    */
    bool saveNow()
    {
        if (project.folder() == File())
            return false;

        const auto saveFailedText = "Couldn't save the project in " + project.folder().getFullPathName()
                                  + " (is the disk full, or the folder read-only?). It will be tried again; nothing is lost while Live Room stays open.";

        ++saveAttempts;

        if (project.save())
        {
            saveRetryIn = 0;

            if (notice.startsWith ("Couldn't save the project"))
                tell ({});

            removeFinishedJournal();
            return true;
        }

        saveRetryIn = saveRetryIn == 0 ? 5000u : jmin (60000u, saveRetryIn * 2);
        nextSaveAt = Time::getMillisecondCounter() + saveRetryIn;
        tell (saveFailedText);
        return false;
    }

    /** Opens a project folder. If its project.xml can't be read, the last good copy kept beside it is used
        instead (the unreadable one is kept too, under another name), and the user is told.
    */
    bool openFolder (const File& folder)
    {
        if (project.open (folder))
            return true;

        const auto main = folder.getChildFile ("project.xml"), backup = folder.getChildFile ("project.xml.bak");

        if (! backup.existsAsFile())
            return false;

        const auto aside = folder.getChildFile ("project.xml.damaged").getNonexistentSibling();

        if (main.existsAsFile() && ! main.moveFileTo (aside))
            return false;

        if (! backup.copyFileTo (main) || ! project.open (folder))
            return false;

        tell ("The project file of \"" + folder.getFileName() + "\" could not be read, so its last good copy was opened instead. "
              "Anything done since that copy was made may be missing. (The unreadable file is kept as " + aside.getFileName() + ".)");
        return true;
    }

    //==========================================================================
    // THE PROJECT
    File settingsFile() const     { return engine.dataFolder().getChildFile ("studio.xml"); }
    File projectsFolder() const   { return engine.dataFolder().getChildFile ("Projects"); }

    /** Keeps the list of song tabs true to the open project: it always has a tab; a tab whose project has been
        renamed (or has only now been given a name and a folder) follows it.
    */
    void syncTabs()
    {
        const auto now = project.name();

        if (now != currentTab)
        {
            const auto old = tabs.indexOf (currentTab);
            const auto oldIsGone = old >= 0 && ! projectsFolder().getChildFile (currentTab).getChildFile ("project.xml").existsAsFile();

            if (oldIsGone && ! tabs.contains (now))      tabs.set (old, now);
            else if (oldIsGone)                          tabs.remove (old);
            else if (! tabs.contains (now))              tabs.insert (old >= 0 ? old + 1 : tabs.size(), now);

            currentTab = now;
        }

        if (! tabs.contains (now))
            tabs.add (now);
    }

    /** studio.xml: the song tabs in order, which one is open, and the count-in. Written whenever any of it changes. */
    void writeSettings()
    {
        syncTabs();
        XmlElement settings ("Studio");
        settings.setAttribute ("project", project.folder() != File() ? project.folder().getFileName() : String());
        settings.setAttribute ("countInBars", countIn);

        for (const auto& tab : tabs)
            if (projectsFolder().getChildFile (tab).isDirectory())   // (an unsaved song has nothing to come back to)
                settings.createNewChildElement ("Song")->setAttribute ("name", tab);

        settings.writeTo (settingsFile());
    }

    //==========================================================================
    // SONGS: each a project of its own, kept as tabs
    bool busy() const   { return recording != nullptr || exporting != nullptr; }

    /** Undo and redo for the screens: refused while a recording is being made. */
    bool undoOrRedo (bool back)
    {
        if (recording != nullptr)
        {
            tell ("Not while recording: press Stop first.");
            return false;
        }

        return back ? project.undo.undo() : project.undo.redo();
    }

    String recordingTakeName() const
    {
        if (recording == nullptr || ! recording->band)
            return {};

        auto number = 1;

        for (const auto& take : project.bandTakes())
            if (const auto text = textOf (take, ids::name); text.startsWith ("Take "))
                number = jmax (number, text.substring (5).getIntValue() + 1);

        return "Take " + String (number);
    }

    /** Before the open song is left: one that has something in it but no folder yet is given one, so it is there to come back to. */
    void keepUnsavedSong()
    {
        if (project.folder() == File() && project.numTracks() > 0)
            giveProjectAHome();
    }

    bool newSong (const String& name)
    {
        if (busy())
            return false;

        keepUnsavedSong();
        return newProject (name);
    }

    bool switchSong (const String& name)
    {
        if (busy() || name.isEmpty())
            return false;

        if (name == project.name())
            return true;

        const auto started = Time::getMillisecondCounterHiRes();
        keepUnsavedSong();

        if (notice.startsWith ("This project was recorded at"))   // (said of the song being left)
            tell ({});

        if (! openProject (name))
        {
            const auto folder = projectsFolder().getChildFile (name);
            tell (! folder.isDirectory() ? "The song \"" + name + "\" is no longer on the disk."
                                         : "The song \"" + name + "\" could not be opened: its project file can't be read, and there is no earlier copy of it.");
            return false;
        }

        lastSwitchMs = Time::getMillisecondCounterHiRes() - started;
        return true;
    }

    bool renameSong (const String& newName)
    {
        if (busy() || newName.trim().isEmpty())
            return false;

        if (newName.trim() == project.name())
            return true;

        if (! (project.folder() == File() ? project.saveAs (projectsFolder(), newName.trim()) : project.rename (newName.trim())))
        {
            tell (projectsFolder().getChildFile (File::createLegalFileName (newName.trim())).exists()
                    ? "There is already a song called \"" + newName.trim() + "\"." : "The song could not be renamed to \"" + newName.trim() + "\".");
            return false;
        }

        writeSettings();   // (the tab follows the name)
        owner.sendChangeMessage();
        return true;
    }

    void closeSongTab (const String& name)
    {
        syncTabs();
        const auto index = tabs.indexOf (name);

        if (index < 0 || tabs.size() < 2)
            return;

        if (name == project.name() && ! switchSong (tabs[index > 0 ? index - 1 : 1]))
            return;

        tabs.removeString (name);
        writeSettings();
        owner.sendChangeMessage();
    }

    bool deleteSong (const String& name)
    {
        if (busy())
        {
            tell ("Not while recording or exporting: press Stop first.");
            return false;
        }

        syncTabs();
        const auto folder = projectsFolder().getChildFile (name);
        const auto isOpen = name == project.name();
        const auto onDisk = name.isNotEmpty() && folder.isDirectory();

        if (! onDisk && ! isOpen)
        {
            tell ("There is no song called \"" + name + "\".");
            return false;
        }

        if (onDisk && jobs->anyFor (folder))
        {
            tell ("\"" + name + "\" is still being imported or separated. Cancel that first, then delete the song.");
            return false;
        }

        if (isOpen)
        {
            // something else is opened first, so nothing of the song is in use when it goes
            const auto index = tabs.indexOf (name);
            StringArray next;

            if (index > 0)                  next.add (tabs[index - 1]);
            if (index + 1 < tabs.size())    next.add (tabs[index + 1]);

            for (const auto& other : Project::namesIn (projectsFolder()))
                if (other != name)
                    next.addIfNotAlreadyThere (other);

            auto moved = false;

            for (const auto& other : next)
                if (other != name && (moved = switchSong (other)))
                    break;

            if (! moved)
            {
                const auto taken = Project::namesIn (projectsFolder());
                auto fresh = String ("Song 1");

                for (int n = 1; taken.contains (fresh, true) || fresh == name; ++n)
                    fresh = "Song " + String (n);

                if (! newProject (fresh))
                {
                    tell ("\"" + name + "\" was not deleted: another song could not be opened in its place.");
                    return false;
                }
            }
        }

        if (onDisk && ! throwAway (folder))
        {
            tell ("\"" + name + "\" could not be moved to the Trash, so it was not deleted.");
            writeSettings();
            owner.sendChangeMessage();
            return false;
        }

        tabs.removeString (name);
        syncTabs();
        writeSettings();
        owner.sendChangeMessage();
        return true;
    }

    /** A deleted song's folder: to the Trash; in a test copy to <data>/Deleted songs, so the owner's Trash is left alone. */
    bool throwAway (const File& folder) const
    {
        const auto testCopy = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty()
                           && SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_TEST", {}).isNotEmpty();

        if (! testCopy)
            return folder.moveToTrash();

        const auto bin = engine.dataFolder().getChildFile ("Deleted songs");
        bin.createDirectory();
        return folder.moveFileTo (bin.getNonexistentChildFile (folder.getFileName(), {}, false));
    }

    void moveSongTab (const String& name, int toIndex)
    {
        syncTabs();

        if (const auto index = tabs.indexOf (name); index >= 0)
        {
            tabs.move (index, jlimit (0, tabs.size() - 1, toIndex));
            writeSettings();
            owner.sendChangeMessage();
        }
    }

    double deviceRate() const
    {
        auto* device = engine.deviceManager.getCurrentAudioDevice();
        return device != nullptr ? device->getCurrentSampleRate() : 0.0;
    }

    bool hasClips() const
    {
        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK) && track.getChildWithName (ids::CLIP).isValid())
                return true;

        return false;
    }

    /** True if the project can be played as it is. An empty project simply takes the device's rate. */
    bool rateMatches()
    {
        const auto rate = deviceRate();

        if (rate <= 0.0)
            return false;

        if (std::abs (rate - project.sampleRate()) < 0.5)
            return true;

        if (hasClips())
            return false;

        const ScopedValueSetter<bool> quiet (ownChange, true);
        return project.setSampleRate (rate);
    }

    String rateMessage() const
    {
        const auto rate = deviceRate();

        if (rate <= 0.0)
            return "There is no audio device.";

        return "This project was recorded at " + String (project.sampleRate() / 1000.0, 1) + " kHz but the audio device is running at "
             + String (rate / 1000.0, 1) + " kHz. Its tracks are not played, and nothing can be recorded, until the device is set to "
             + String (project.sampleRate() / 1000.0, 1) + " kHz.";
    }

    /** After a project has been opened: a recording that a crash cut short is put on its tracks, and the
        tempo is settled (see agreeOnTempo). `byTheUser` is false for the project reopened at launch.
    */
    void opened (bool byTheUser)
    {
        recover();
        project.undo.clearUndoHistory();

        if (byTheUser)              // (at launch the constructor does it, after it has cleared the history itself)
        {
            layFoundSeparations();

            if (jobs != nullptr)
                jobs->songOpened();
        }

        writeSettings();

        if (! heldForBand)
            agreeOnTempo (byTheUser);
    }

    /** One clock, and the band's tempo is what it runs at.
          - A project with nothing recorded in it simply has the band's tempo, and follows it (no undo step:
            it is not an edit).
          - A project with recordings keeps its own tempo, whatever the band's does. It gives its tempo to the
            band when the user opens it in the Studio, or changes its tempo there: never by itself at launch.
    */
    void agreeOnTempo (bool projectMayLead)
    {
        const ScopedValueSetter<bool> quiet (ownChange, true);

        if (! hasClips())
        {
            followBandTempo();
        }
        else if (projectMayLead)
        {
            engine.transport.bpm.store ((float) project.bpm());
            engine.transport.beatsPerBar.store (project.beatsPerBar());
            engine.sendChangeMessage();
        }
    }

    void followBandTempo()
    {
        const auto bpm = (double) engine.transport.bpm.load();
        const auto beats = engine.transport.beatsPerBar.load();

        if (std::abs (bpm - project.bpm()) > 1.0e-4 || beats != project.beatsPerBar())
        {
            const ScopedValueSetter<bool> quiet (ownChange, true);
            project.tree.setProperty (ids::bpm, bpm, nullptr);            // (straight onto the tree: following the band
            project.tree.setProperty (ids::beatsPerBar, beats, nullptr);  //  is not something to undo)
        }
    }

    bool leaveProject()   // before another takes its place
    {
        if (exporting != nullptr)
            return false;

        finishRecording();   // (a recording in progress ends here, and the timeline with it)
        endAudition();
        keepOpenEffectStates();

        if (project.isDirty())
            saveNow();

        return true;
    }

    /** The project has just been replaced by another. If the band's clock is running (they are playing to the
        click), it is left alone: same tempo, same place, and the new project's tracks stay silent until the
        transport is next stopped. Otherwise the new project starts from its beginning.
    */
    void arrived()
    {
        if (! heldForBand)
        {
            timeline.go ({});
            playBegan = 0;
        }

        trackStates.clear();   // (ids start again in another project: no old meter may be taken for a new track's)
        tapDelays.clear();
        effectsGoing();
        effects.clear();       // (nor an old effect for a new track's: the new project's are loaded afresh)
        triggerAsyncUpdate();
    }

    bool newProject (const String& name)
    {
        if (! leaveProject())
            return false;

        const auto rate = deviceRate() > 0.0 ? deviceRate() : 48000.0;

        if (! project.create (projectsFolder(), name, rate, (double) engine.transport.bpm.load(), engine.transport.beatsPerBar.load()))
            return false;

        heldForBand = false;   // (an empty project at the band's tempo: nothing to hold back)
        arrived();
        writeSettings();
        changed();
        return true;
    }

    bool openProject (const String& name)
    {
        if (! leaveProject() || name.isEmpty())
            return false;

        // (decided before the project is read: its tempo must not reach a band that is playing)
        const auto wasHeld = std::exchange (heldForBand, playing);

        if (! openFolder (projectsFolder().getChildFile (name)))
        {
            heldForBand = wasHeld;
            return false;
        }

        arrived();
        opened (true);
        changed();
        return true;
    }

    /** Recording needs somewhere to put its files: an unsaved project is given a folder, named by the day. */
    bool giveProjectAHome()
    {
        if (project.folder() != File())
            return true;

        if (! project.saveAs (projectsFolder(), "Practice " + Time::getCurrentTime().formatted ("%Y-%m-%d")))
            return false;

        writeSettings();
        return true;
    }

    void changed()
    {
        handleAsyncUpdate();
        owner.sendChangeMessage();
    }

    // ValueTree::Listener: any change to the project
    void projectEdited()
    {
        lastEdit = Time::getMillisecondCounter();
        triggerAsyncUpdate();
    }

    //==========================================================================
    // ONE TAKE HEARD ALONE (Studio::auditionTake)
    bool auditionTake (int trackId, const Array<int>& clipIds)
    {
        if (recording != nullptr || exporting != nullptr || ! project.trackWithId (trackId).isValid() || clipIds.isEmpty())
            return false;

        auditionTrack = trackId;
        auditionClips.clear();

        for (const auto id : clipIds)
            auditionClips.insert (id);

        triggerAsyncUpdate();   // (a new snapshot, as for any edit; nothing is saved and nothing is undone)
        return true;
    }

    void endAudition()
    {
        if (std::exchange (auditionTrack, 0) == 0)
            return;

        auditionClips.clear();
        triggerAsyncUpdate();
    }

    /** Any edit of the track a take is heard alone on ends that (its clips may have been moved, cut or chosen). */
    void endAuditionIfOf (const ValueTree& changed)
    {
        if (auditionTrack == 0)
            return;

        for (auto node = changed; node.isValid(); node = node.getParent())
            if (node.hasType (ids::TRACK))
            {
                if ((int) intOf (node, ids::id) == auditionTrack)
                    endAudition();

                return;
            }
    }

    void valueTreePropertyChanged (ValueTree& tree, const Identifier& name) override
    {
        if (isPartSends (tree))
            return partSendsEdited();

        endAuditionIfOf (tree);

        if (tree == project.tree && (name == ids::bpm || name == ids::beatsPerBar) && ! ownChange && ! heldForBand)
        {
            // The project's tempo is the band's tempo.
            const ScopedValueSetter<bool> quiet (ownChange, true);
            engine.transport.bpm.store ((float) project.bpm());
            engine.transport.beatsPerBar.store (project.beatsPerBar());
            engine.sendChangeMessage();
        }

        projectEdited();
    }

    void valueTreeChildAdded (ValueTree& parent, ValueTree& child) override
    {
        if (isPartSends (parent) || isPartSends (child))
            return partSendsEdited();

        endAuditionIfOf (parent);
        projectEdited();
    }
    void valueTreeChildRemoved (ValueTree& parent, ValueTree& child, int) override
    {
        if (isPartSends (parent) || isPartSends (child))
            return partSendsEdited();

        endAuditionIfOf (parent);

        if (child.hasType (ids::TRACK) && (int) intOf (child, ids::id) == auditionTrack)
            endAudition();

        projectEdited();
    }
    void valueTreeChildOrderChanged (ValueTree&, int, int) override     { projectEdited(); }
    void valueTreeRedirected (ValueTree&) override                      { projectEdited(); }

    void handleAsyncUpdate() override
    {
        cancelPendingUpdate();
        rebuild();
        owner.sendChangeMessage();
    }

    // ChangeListener: the band changed (someone joined or left, a plugin, the tempo...)
    void changeListenerCallback (ChangeBroadcaster*) override
    {
        if (! ownChange && ! heldForBand && ! hasClips())   // an empty project has the band's tempo
            followBandTempo();

        if (bandSignature() != builtFor)
            triggerAsyncUpdate();
    }

    //==========================================================================
    // EFFECTS ON RECORDED TRACKS
    /*  An audio track (wet or dry) can have effect plugins of its own: the track's sound passes through them,
        in order, before the track's volume. The project keeps which plugins and their settings (an FX child of
        the track, see Project.h); the plugins themselves are loaded here, one for each FX the project holds, and
        handed to the audio thread in the snapshot. A MIDI track has none: it plays through its player's own
        plugin.
    */
    struct EffectWindow final : public DocumentWindow
    {
        EffectWindow (const String& title, std::shared_ptr<AudioProcessor> plugin, std::function<void()> onCloseIn)
            : DocumentWindow (title, Colour (0xff1a1a1a), DocumentWindow::closeButton | DocumentWindow::minimiseButton),
              onClose (std::move (onCloseIn)), keptAlive (std::move (plugin))
        {
            auto& p = *keptAlive;
            setUsingNativeTitleBar (true);
            const LeavingPlugins::Pause pause;   // (no other plugin is destroyed under this one's editor being made)
            pluginTrace ([&] { return "editor making (Studio effect's own window) of " + tracePtr (&p) + " " + p.getName(); });
            AudioProcessorEditor* editor = p.hasEditor() ? p.createEditorIfNeeded() : nullptr;

            if (editor == nullptr)
                editor = new GenericAudioProcessorEditor (p);

            pluginTrace ([&] { return "editor made " + tracePtr (editor); });

            setContentOwned (editor, true);
            setResizable (editor->isResizable(), false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        ~EffectWindow() override
        {
            const LeavingPlugins::Pause pause;
            pluginTrace ([&] { return "editor going (Studio effect's own window) " + tracePtr (getContentComponent()) + " of " + tracePtr (keptAlive.get()); });
            clearContentComponent();
            pluginTrace ([] { return "editor gone"; });
        }

        void closeButtonPressed() override
        {
            auto f = onClose;   // the callback deletes this window
            f();
        }

        std::function<void()> onClose;
        std::shared_ptr<AudioProcessor> keptAlive;   // the plugin lives as long as its editor does, whatever lets go of the effect meanwhile (architect, 2026-12-11); the destructor above deletes the editor first
    };

    struct LiveEffect
    {
        int id = 0;
        String pluginId;
        std::shared_ptr<AudioPluginInstance> plugin;   // none while it is loading, or if it could not be loaded
        bool loading = false;
        String error;
        double rate = 0.0;
        int block = 0;                                 // what it was last made ready for
        std::unique_ptr<DocumentWindow> window;        // (declared last: it goes before the plugin it shows)
    };

    /*  A plugin the snapshots share. Its last holder may be the loader thread, retiring an old snapshot, or this
        thread; either way the plugin is handed, on the message thread, to the engine's LeavingPlugins, which keeps it
        a moment and destroys it from the run loop (LeavingPlugins.h). With the engine gone it is deleted here. */
    std::shared_ptr<AudioPluginInstance> sharedPlugin (std::unique_ptr<AudioPluginInstance> plugin)
    {
        return { plugin.release(), [leaving = std::weak_ptr<LeavingPlugins> (engine.leaving)] (AudioPluginInstance* gone)
                                   {
                                       auto hand = [leaving, gone]
                                       {
                                           std::unique_ptr<AudioPluginInstance> plugin (gone);

                                           if (const auto l = leaving.lock())
                                               l->keep (std::move (plugin));
                                       };

                                       if (MessageManager::existsAndIsCurrentThread())
                                           hand();
                                       else
                                           MessageManager::callAsync (hand);
                                   } };
    }

    static void makeReady (AudioPluginInstance& plugin, double rate, int block)
    {
        Engine::makeStereo (plugin);   // stereo in and out, where the plugin will have it (the instruments' effects too)
        plugin.setRateAndBufferSizeDetails (rate, block);
        plugin.prepareToPlay (rate, block);
    }

    std::pair<double, int> deviceShape() const
    {
        auto* device = engine.deviceManager.getCurrentAudioDevice();
        return { device != nullptr ? device->getCurrentSampleRate() : 48000.0, device != nullptr ? device->getCurrentBufferSizeSamples() : 512 };
    }

    /** Before a plugin is let go of: whoever shows its view gives that up first. */
    void effectGoing (int effectId)
    {
        if (effects.count (effectId) == 0)
            return;

        if (owner.onEffectGoing != nullptr)
            owner.onEffectGoing (effectId);

        engine.editors.releaseEffect (effectId);   // (the net under the panel's own call: no editor of it is left anywhere)

        if (effectInPanel == effectId)
            effectInPanel = 0;
    }

    void effectsGoing()
    {
        for (auto& [id, live] : effects)
            effectGoing (id);
    }

    void startEffect (const ValueTree& node)
    {
        auto live = std::make_shared<LiveEffect>();
        live->id = (int) intOf (node, ids::id);
        live->pluginId = textOf (node, ids::plugin);
        effectGoing (live->id);   // (if another plugin was there under this number)
        effects[live->id] = live;
        const auto desc = engine.effectNamed (live->pluginId);

        if (desc == nullptr)
        {
            live->error = "This plugin is not installed on this computer";
            return;
        }

        live->loading = true;
        engine.loadEffect (*desc, [this, stillHere = alive, weak = std::weak_ptr<LiveEffect> (live)] (std::unique_ptr<AudioPluginInstance> instance, const String& error)
        {
            if (! *stillHere)
                return;

            const auto loaded = weak.lock();

            if (loaded == nullptr)
            {
                engine.leaving->keep (std::move (instance));   // taken off the track (or another song opened) while it was loading: not destroyed inside its own creation
                return;
            }

            loaded->loading = false;

            if (instance == nullptr)
            {
                loaded->error = error.isNotEmpty() ? error : String ("The plugin could not be loaded");
            }
            else
            {
                if (const auto kept = project.effectWithId (loaded->id); kept.isValid())
                    if (MemoryBlock state; state.fromBase64Encoding (textOf (kept, ids::state)) && state.getSize() > 0)
                        instance->setStateInformation (state.getData(), (int) state.getSize());

                instance->setPlayHead (&engine.transport);
                const auto [rate, block] = deviceShape();
                makeReady (*instance, rate, block);
                loaded->rate = rate;
                loaded->block = block;
                loaded->plugin = sharedPlugin (std::move (instance));
            }

            triggerAsyncUpdate();   // (into the snapshot, and the screen is told)
        });
    }

    /** One loaded plugin for each effect the project holds; the ones it no longer holds are let go. */
    void syncEffects()
    {
        std::set<int> wanted;

        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK))
                for (const auto& child : track)
                    if (child.hasType (ids::FX))
                    {
                        const auto id = (int) intOf (child, ids::id);
                        wanted.insert (id);

                        if (const auto found = effects.find (id); found == effects.end() || found->second->pluginId != textOf (child, ids::plugin))
                            startEffect (child);
                    }

        for (auto it = effects.begin(); it != effects.end();)
            if (wanted.count (it->first) == 0)
            {
                effectGoing (it->first);
                it = effects.erase (it);
            }
            else
            {
                ++it;
            }
    }

    /** What the plugin holds now is written into the project, so that it is saved with the song. */
    void keepEffectState (LiveEffect& live)
    {
        if (live.plugin == nullptr)
            return;

        MemoryBlock state;
        live.plugin->getStateInformation (state);
        project.setEffectState (project.effectWithId (live.id), state.toBase64Encoding());
    }

    void keepOpenEffectStates()   // (only a plugin whose window is open can have been changed)
    {
        for (auto& [id, live] : effects)
            if (live->window != nullptr || id == effectInPanel)
                keepEffectState (*live);
    }

    /** The device's rate or block size changed: every effect is taken out of the sound, made ready again, and
        put back.
    */
    void readyEffectsFor (double rate, int block)
    {
        // (a heard input stays silent from before its effects are taken out until they are back: never the bare
        //  input in between. The plugins are made ready inside this hold, which is only a fade on the inputs:
        //  nothing waits on it, and nothing else of the Studio's is held.)
        const auto held = holdInputs();
        const ScopedValueSetter<bool> mine (inputsHeldByCaller, true);
        effectsHeld = true;
        rebuild();
        timeline.waitForAudioThread();

        for (auto& [id, live] : effects)
            if (live->plugin != nullptr)
            {
                live->plugin->releaseResources();
                makeReady (*live->plugin, rate, block);
                live->rate = rate;
                live->block = block;
            }

        effectsHeld = false;
        rebuild();
        letInputsGo (held);
    }

    bool addEffect (int trackId, const PluginDescription& desc)
    {
        if (recording != nullptr || exporting != nullptr)
            return false;

        project.beginEdit ("Add effect");
        return project.addEffect (project.trackWithId (trackId), desc.createIdentifierString(), desc.name).isValid();
    }

    void removeEffect (int effectId)
    {
        if (recording != nullptr || exporting != nullptr)
            return;

        if (const auto found = effects.find (effectId); found != effects.end())
            keepEffectState (*found->second);   // (so that an undo brings it back as it was)

        project.beginEdit ("Remove effect");
        project.removeEffect (project.effectWithId (effectId));
    }

    bool loadEffectAgain (int effectId)
    {
        const auto found = effects.find (effectId);
        const auto node = project.effectWithId (effectId);

        if (recording != nullptr || exporting != nullptr || found == effects.end() || found->second->loading || found->second->plugin != nullptr || ! node.isValid())
            return false;

        startEffect (node);
        triggerAsyncUpdate();
        return true;
    }

    void moveEffect (int effectId, int by)
    {
        if (recording != nullptr || exporting != nullptr)
            return;

        project.beginEdit ("Move effect");
        project.moveEffect (project.effectWithId (effectId), by);
    }

    void setEffectBypassed (int effectId, bool bypassed)
    {
        // (not during a take or an export, like every other change to the effects: turning one off or on changes
        //  the track's delay, which would move its clips under the take; architect's review R2 of M2)
        if (recording != nullptr || exporting != nullptr)
            return;

        project.beginEdit (bypassed ? "Turn effect off" : "Turn effect on");
        project.setEffectBypassed (project.effectWithId (effectId), bypassed);
    }

    void openEffect (int effectId)
    {
        const auto found = effects.find (effectId);

        if (found == effects.end() || found->second->plugin == nullptr)
            return;

        const auto holding = found->second;   // (the record outlives the making of its window: see below)
        auto& live = *holding;

        if (live.window != nullptr)
        {
            live.window->toFront (true);
            return;
        }

        // One editor to a plugin: the one in the effects panel goes first, whichever road led here (the panel's
        // own button gives it up itself; the phones' and tests' openEffect does not pass the panel). EffectWindow
        // would otherwise be handed that same editor and take it out of the panel's view.
        engine.editors.releaseEffect (effectId);

        const auto node = project.effectWithId (effectId);
        auto window = std::make_unique<EffectWindow> (textOf (node.getParent(), ids::name) + " - " + live.plugin->getName(), std::shared_ptr<AudioProcessor> (live.plugin),
                                                      [this, effectId]
                                                      {
                                                          if (const auto still = effects.find (effectId); still != effects.end())
                                                          {
                                                              keepEffectState (*still->second);
                                                              still->second->window.reset();
                                                          }
                                                      });

        // A plugin that runs the event loop while it makes its editor lets the effect be removed, or another plugin
        // put under its number, underneath (none is known to do it): syncEffects has then let go of the record this
        // function began with. The window is kept only if the effect is still the one it was; otherwise it goes
        // here, its editor first, then its hold on the plugin (architect's review of 87010b5).
        if (const auto still = effects.find (effectId); still != effects.end() && still->second == holding)
            live.window = std::move (window);
    }

    void closeEffectWindow (int effectId)
    {
        if (const auto found = effects.find (effectId); found != effects.end() && found->second->window != nullptr)
        {
            keepEffectState (*found->second);
            found->second->window.reset();
        }
    }

    void setEffectInPanel (int effectId)
    {
        const auto before = std::exchange (effectInPanel, effectId);

        if (before != 0 && before != effectId)
            if (const auto found = effects.find (before); found != effects.end())
                keepEffectState (*found->second);
    }

    String effectStatus (int effectId) const
    {
        const auto found = effects.find (effectId);

        if (found == effects.end())          return {};
        if (found->second->loading)          return "Loading...";
        return found->second->error;
    }

    std::map<int, std::shared_ptr<LiveEffect>> effects;
    int effectInPanel = 0;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    bool effectsHeld = false;        // out of the sound while they are made ready again
    uint32 effectStatesKeptAt = 0;

    //==========================================================================
    // THE SNAPSHOT
    Member* memberWithUid (const String& uid) const
    {
        if (uid.isNotEmpty())
            for (auto* m : engine.members)
                if (m->uid == uid)
                    return m;

        return nullptr;
    }

    //==========================================================================
    // THE PARTS OF A BACKING SONG IN THE PLAYERS' MIXES (docs/stem-split-plan.md, step E1). The rule and the gains are
    // the engine's (Engine::partMutedByRule, updateMixer). The Studio's share: it tells the engine which parts the
    // open song has (rebuild), keeps what a player changed of them with the song (PARTSENDS in the project's tree,
    // Project.h) and hands that over when a song is opened. Not edits: no undo step, no new snapshot.
    static bool isPartSends (const ValueTree& node)   { return node.hasType (ids::PARTSENDS) || node.hasType (ids::PARTSEND); }
    void partSendsEdited()                            { lastEdit = Time::getMillisecondCounter(); }   // (the song wants saving: Project's own watcher has marked it)

    void keepPartSend (const String& uid, int part, const Engine::PartSend* send)
    {
        const auto word = Project::partNames()[part];

        if (uid.isEmpty() || word.isEmpty())
            return;

        auto all = project.tree.getChildWithName (ids::PARTSENDS);
        ValueTree found;

        for (const auto& one : all)
            if (one.hasType (ids::PARTSEND) && textOf (one, ids::member) == uid && textOf (one, ids::part) == word)
                found = one;

        if (send == nullptr)   // automatic again
        {
            if (found.isValid())
                all.removeChild (found, nullptr);

            return;
        }

        if (! all.isValid())
        {
            all = ValueTree (ids::PARTSENDS);
            project.tree.appendChild (all, nullptr);   // (at the end, once, never removed: Project.h)
        }

        if (! found.isValid())
        {
            found = ValueTree (ids::PARTSEND);
            found.setProperty (ids::member, uid, nullptr);
            found.setProperty (ids::part, word, nullptr);
            all.appendChild (found, nullptr);
        }

        found.setProperty (ids::gainDb, (double) send->db, nullptr);
        found.setProperty (ids::mute, send->muted, nullptr);
    }

    Engine::PartSends storedPartSends() const
    {
        Engine::PartSends stored;

        for (const auto& one : project.tree.getChildWithName (ids::PARTSENDS))
        {
            const auto uid = textOf (one, ids::member);
            const auto part = Project::partNames().indexOf (textOf (one, ids::part));
            const auto db = (double) one.getProperty (ids::gainDb, 0.0);

            if (one.hasType (ids::PARTSEND) && uid.isNotEmpty() && isPositiveAndBelow (part, (int) Engine::parts) && std::isfinite (db))
                stored[uid][(size_t) part] = Engine::PartSend { (float) jlimit (-144.0, 24.0, db), flagOf (one, ids::mute) };
        }

        return stored;
    }

    /** Bit n: the open song has a track of part n (whatever its mute; a song whose rate the device does not have too). */
    int partsInSong() const
    {
        auto found = 0;

        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK))
                if (const auto part = Project::partNames().indexOf (project.partOf (track)); part >= 0)
                    found |= 1 << part;

        return found;
    }

    /** The engine is told which parts the open song has, and, when another song stands here, what its players changed. */
    void pushSongParts()
    {
        if (std::exchange (partsPushedFor, project.timesOpened()) != project.timesOpened())
            engine.setSongParts (partsInSong(), storedPartSends());
        else
            engine.setSongParts (partsInSong());
    }

    String bandSignature() const
    {
        String text;

        // (each player's inputs and standby too: whether a track's input is heard by itself depends on who else
        //  plays that input, and which inputs there are on what the device has: docs/track-inputs-plan.md 2.2, 2.4)
        for (auto* m : engine.members)
            text << m->id << ":" << m->uid << ":" << m->inputChannel << ":" << m->inputRight << ":" << (int) m->standby
                 << ":" << (int) (m->isInstrumentPlugin() && ! m->hearsModule()) << ";";

        return text << deviceRate() << "|" << engine.inputChannelNames().size() << "|" << (engine.secondInput.isOpen() ? engine.secondInput.channels() : 0)
                    << "|" << pretendInputs;
    }

    //==========================================================================
    // A TRACK'S OWN INPUT (docs/track-inputs-plan.md): a track of no one records an interface input and plays it
    // through its own effects, level, pan and bus. Everything here is the message thread's; the audio thread gets
    // the answer in the snapshot (TrackPlan::inL, inR, monitor) and the recording taps on the node (StudioMix::inputTaps).
    StudioMix& mixer() const   { return engine.studioMixer(); }

    /** The StudioMix channel an input number arrives on with this device, or -1 (Engine::studioChannelOf). A test
        copy may be told to take the first few inputs as there whatever the Mac it runs on has (`pretendInputs`):
        made-up signals stand in for them, so a pair can be checked on a Mac with one input. */
    int channelOf (int input) const
    {
        return isPositiveAndBelow (input, pretendInputs) ? input : engine.studioChannelOf (input);
    }

    /** A player who is in use and whose sound comes in on this input (an instrument played over MIDI has an input
        number too, but it is not heard: Engine::rewire). */
    static bool playsInput (const Member& m, int input)
    {
        if (input < 0 || m.standby || (m.isInstrumentPlugin() && ! m.hearsModule()))
            return false;

        return m.inputChannel == input || (m.takesPair() && m.inputChannel >= 0 && m.inputRight == input);
    }

    Array<Member*> playersOn (const ValueTree& track) const
    {
        Array<Member*> who;
        const auto left = project.inputOf (track), right = project.inputRightOf (track);

        for (auto* m : engine.members)
            if (playsInput (*m, left) || playsInput (*m, right))
                who.add (m);

        return who;
    }

    /** The track's input as this device has it: both its StudioMix channels, or neither (a pair with one side
        missing cannot be recorded or heard as the pair it is). */
    bool inputChannels (const ValueTree& track, int& left, int& right) const
    {
        left = right = -1;

        if (! project.takesInput (track) || project.inputOf (track) < 0)
            return false;

        const auto l = channelOf (project.inputOf (track));
        const auto pair = project.inputRightOf (track) >= 0;
        const auto r = pair ? channelOf (project.inputRightOf (track)) : -1;

        if (l < 0 || (pair && r < 0))
            return false;

        left = l;
        right = r;
        return true;
    }

    /** The one rule behind a track's R, armedToRecord and recordTarget: a player's track while its player is in the
        band (an output pair's: while the plugin has that pair); a track of no one when its input is chosen and
        the interface has it. */
    bool canRecord (const ValueTree& track) const
    {
        if (! track.hasType (ids::TRACK) || textOf (track, ids::kind) == "folder" || project.isBus (track))
            return false;

        if (auto* m = memberWithUid (textOf (track, ids::member)))
        {
            const auto pair = project.pluginOutOf (track);
            return pair <= 0 || (m->outputTap() != nullptr && pair <= m->outputPairs());
        }

        int left, right;
        return inputChannels (track, left, right);
    }

    String trackInputProblem (const ValueTree& track) const
    {
        if (! project.takesInput (track))
            return {};

        const auto left = project.inputOf (track), right = project.inputRightOf (track);

        if (left < 0)
            return "No input chosen";

        StringArray missing;

        for (const auto input : { left, right })
            if (input >= 0 && channelOf (input) < 0)
                missing.add (engine.inputName (input));

        if (missing.isEmpty())
            return {};

        const auto second = left >= Engine::secondInputBase;   // (the second device is not "this interface")
        return missing.joinIntoString (" and ") + (missing.size() > 1 ? " are" : " is") + (second ? " not connected" : " not on this interface");
    }

    String trackInputSharedWith (const ValueTree& track) const
    {
        StringArray who;

        for (auto* m : playersOn (track))
            who.add (whose (*m));

        return who.joinIntoString (", ");
    }

    /** Whether a track's input is heard (plan 2.2): always with `on`, never with `off`; left to itself, while the
        track is armed, stopped or rolling, unless a player in use plays the same input (their own chain is how it
        is heard; twice would be louder and hollow). A band take disarms every other track for its pass: what was
        armed before it goes on being heard. */
    bool inputHeard (const ValueTree& track) const
    {
        int left, right;

        if (! inputChannels (track, left, right))
            return false;

        switch (project.monitorOf (track))
        {
            case Monitor::on:         return true;
            case Monitor::off:        return false;
            case Monitor::automatic:  break;
        }

        const auto id = (int) intOf (track, ids::id);
        const auto before = armedBeforeBandPass.find (id);
        const auto armed = bandPassArming ? (before != armedBeforeBandPass.end() && before->second) : flagOf (track, ids::armed);
        return armed && playersOn (track).isEmpty();
    }

    int interfaceInputs() const
    {
        auto inputs = 0;

        while (inputs < StudioMix::mostDeviceInputs && channelOf (inputs) >= 0)
            ++inputs;

        return inputs;
    }

    /** The first interface input no player in use plays, or -1 (every input taken, or no device). */
    int firstFreeInput() const
    {
        for (int input = 0; input < StudioMix::mostDeviceInputs && channelOf (input) >= 0; ++input)
        {
            auto taken = false;

            for (auto* m : engine.members)
                taken = taken || playsInput (*m, input);

            if (! taken)
                return input;
        }

        return -1;
    }

    bool setTrackInput (int trackId, int left, int right)
    {
        const auto track = project.trackWithId (trackId);

        // (not during a take: the take's tap has its channels, and its file its channel count; nor an export)
        if (busy() || ! project.takesInput (track))
            return false;

        if (project.inputOf (track) == left && project.inputRightOf (track) == (left < 0 ? -1 : right))
            return true;

        project.beginEdit ("Choose input");

        if (! project.setInput (track, left, right))
            return false;

        if (flagOf (track, ids::armed) && ! canRecord (track))   // (no input, or one the interface lacks: nothing to arm)
            setArmed (track, false);

        return true;
    }

    bool setTrackMonitor (int trackId, Monitor monitor)
    {
        const auto track = project.trackWithId (trackId);

        if (! project.takesMonitor (track))
            return false;

        if (project.monitorOf (track) == monitor)
            return true;

        // (allowed during a take, like a mute: it changes what is heard and never what is recorded, and "never" is
        //  the way out of a microphone howling into the speakers. docs/realtime-rules.md 3.6)
        project.beginEdit ("Hear it");
        return project.setMonitor (track, monitor);
    }

    //==========================================================================
    // BACKING: a song brought in from outside and separated into parts (Studio.h; docs/stem-split-plan.md, step M1)
    int importSong (const Studio::Import& in, bool intoNewSong)
    {
        if (busy())
            return 0;

        const auto name = in.name.trim().isNotEmpty() ? in.name.trim() : in.file.getFileNameWithoutExtension().trim();
        int64 length = 0;
        double fileRate = 0.0;

        if (std::unique_ptr<AudioFormatReader> reader (in.file.existsAsFile() ? formats.createReaderFor (in.file) : nullptr); reader != nullptr)
        {
            length = reader->lengthInSamples;
            fileRate = reader->sampleRate;
        }

        if (name.isEmpty() || length <= 0)
        {
            tell ("\"" + (name.isNotEmpty() ? name : in.file.getFileName()) + "\" could not be read.");
            return 0;
        }

        // (the helper converts the file to the song's rate: a clip at another rate would not play in step)
        const auto songRate = intoNewSong ? (deviceRate() > 0.0 ? deviceRate() : 48000.0) : project.sampleRate();

        if (std::abs (fileRate - songRate) > 0.5)
        {
            tell ("\"" + name + "\" is at " + String (fileRate, 0) + " Hz and the song at " + String (songRate, 0) + " Hz: it was not brought in.");
            return 0;
        }

        if (intoNewSong ? ! newSong (name) : ! giveProjectAHome())
            return 0;

        auto fileName = in.file.getFileName();

        if (in.file.getParentDirectory() != project.mediaFolder())   // (a copy: the file given is never moved or kept)
        {
            project.mediaFolder().createDirectory();
            const auto copy = project.newMediaFile (in.file.getFileName());

            if (copy == File() || ! in.file.copyFileTo (copy))
            {
                tell ("\"" + name + "\" could not be copied into the song's folder.");
                return 0;
            }

            fileName = copy.getFileName();
        }

        Project::ImportInfo info;
        info.name = name;
        info.file = fileName;
        info.sourceName = in.sourceName.isNotEmpty() ? in.sourceName : in.file.getFileName();
        info.sourceRate = in.sourceRate;
        info.sourceChannels = in.sourceChannels;
        info.lufs = in.lufs;
        info.peak = in.peak;
        info.gainDb = jlimit (-144.0, 24.0, std::isfinite (in.gainDb) ? in.gainDb : 0.0);

        project.beginEdit ("Import " + name);
        const auto import = project.addImport (info);

        if (! import.isValid())
            return 0;

        const auto id = (int) intOf (import, ids::id);
        const auto track = project.addTrack (name, "audio", {}, "wet");
        project.set (track, ids::backing, id);
        project.set (track, ids::gainDb, info.gainDb);
        project.addAudioClip (track, fileName, 0, length, 0);   // (at the song's start, where Record take starts: not the playhead)
        return id;
    }

    /** A separation's manifest, as the helper writes it (Studio::laySeparation): only what laying needs. */
    struct Manifest
    {
        struct Part { String file, name, part, stem; };
        String original;
        std::vector<Part> parts;
    };

    static bool readManifest (const File& file, Manifest& out)
    {
        const auto json = JSON::parse (file.loadFileAsString());

        if (! (bool) json.getProperty ("complete", false))
            return false;

        // (the helper writes the Original as its measured facts, {"file": "Everlong.wav", ...}; a plain name is read too)
        const auto original = json.getProperty ("original", {});
        out.original = original.isObject() ? original.getProperty ("file", {}).toString() : original.toString();

        if (const auto* parts = json.getProperty ("parts", {}).getArray())
            for (const auto& p : *parts)
            {
                Manifest::Part part;
                part.file = p.getProperty ("file", {}).toString();
                part.name = p.getProperty ("name", {}).toString().trim();
                part.part = p.getProperty ("part", {}).toString();
                part.stem = p.getProperty ("stem", {}).toString().trim();

                if (part.name.isEmpty())
                    part.name = File::createFileWithoutCheckingPath (part.file).getFileNameWithoutExtension();

                if (part.stem.isEmpty())
                    part.stem = part.name;

                out.parts.push_back (part);
            }

        return out.original.isNotEmpty() && ! out.parts.empty();
    }

    /** Lays a separation into the open song now, as one undo step (Studio::laySeparation). False, nothing changed: see there.
        evenIfSeparated: also for an import whose parts were laid once (and since undone). */
    bool laySeparationNow (const File& manifestFile, bool evenIfSeparated)
    {
        Manifest m;

        if (project.folder() == File() || manifestFile.getParentDirectory() != project.mediaFolder() || ! readManifest (manifestFile, m))
            return false;

        ValueTree import;

        for (const auto& one : project.imports())
            if (textOf (one, ids::file) == m.original)
                import = one;

        const auto original = project.originalOf (import);

        if (! original.isValid() || ! project.partTracksOf (import).isEmpty() || (! evenIfSeparated && import.hasProperty (ids::separated)))
            return false;

        for (const auto& part : m.parts)
            if (part.file.isEmpty() || part.file.containsAnyOf ("/\\:") || ! project.mediaFile (part.file).existsAsFile())
                return false;

        const auto importId = (int) intOf (import, ids::id);
        const auto name = textOf (import, ids::name);
        const auto gain = (double) import.getProperty (ids::gainDb, 0.0);

        project.beginEdit ("Separate " + name);

        // "Parts of <name>" where the Original was (in the folder it was in), the Original muted at the top inside it
        // (the owner, 2026-12-21: the ORIGINAL row inside the folder, at its top), then the parts in the order a band
        // reads them: vocals, drums (the kit pieces in their own folder), bass, guitar, keys, what is left
        const auto outer = project.folderOf (original);
        auto folder = project.addFolder ("Parts of " + name, project.tree.indexOf (original));

        if (outer.isValid())
            project.setParent (folder, outer);

        project.setParent (original, folder);
        ValueTree drums;
        auto parts = m.parts;
        const StringArray order { "vocals", "drums", "bass", "guitar", "keys", "other" };
        std::stable_sort (parts.begin(), parts.end(), [&order] (const Manifest::Part& x, const Manifest::Part& y)
        {
            const auto rank = [&order] (const String& part) { const auto i = order.indexOf (part); return i < 0 ? order.size() : i; };
            return rank (x.part) < rank (y.part);
        });

        for (const auto& p : parts)
        {
            const auto part = Project::partNames().contains (p.part) ? p.part : String ("other");
            const auto kitPiece = part == "drums" && p.stem != "drums";

            if (kitPiece && ! drums.isValid())   // (the kit pieces fold away: closed at first)
            {
                drums = project.addFolder ("Drums");
                project.setParent (drums, folder);
                project.set (drums, ids::open, false);
            }

            const auto track = project.addTrack (p.name, "audio", {}, "wet");
            project.setParent (track, kitPiece ? drums : folder);
            project.set (track, ids::backing, importId);
            project.setPart (track, part);
            project.set (track, ids::stem, p.stem);
            project.set (track, ids::gainDb, gain);

            for (const auto& clip : original)   // (each of the Original's clips, sample for sample)
                if (clip.hasType (ids::CLIP) && textOf (clip, ids::file) == textOf (import, ids::file))
                    if (const auto made = project.addAudioClip (track, p.file, intOf (clip, ids::start), intOf (clip, ids::length), intOf (clip, ids::offset)); made.isValid())
                    {
                        project.setFades (made, intOf (clip, ids::fadeIn), intOf (clip, ids::fadeOut));
                        project.set (made, ids::gainDb, (double) clip.getProperty (ids::gainDb, 0.0));
                        project.set (made, ids::mute, flagOf (clip, ids::mute));
                    }
        }

        if (flagOf (project.tree, ids::drumChart))   // (a Clone Hero song: its drums are played by the drum chart instead)
            for (const auto& track : project.partTracksOf (import))
                if (project.partOf (track) == "drums")
                    project.set (track, ids::mute, true);

        project.set (original, ids::mute, true);
        import.setProperty (ids::separated, manifestFile.getFileName(), nullptr);   // (not undone: see Project.h, IMPORT)
        return true;
    }

    Studio::Laid laySeparation (const File& manifest)
    {
        const auto song = manifest.getParentDirectory().getParentDirectory();

        if (project.folder() == File() || song != project.folder())
            return song.getChildFile ("project.xml").existsAsFile() && manifest.existsAsFile() ? Studio::Laid::whenOpened : Studio::Laid::refused;

        if (busy())
        {
            Manifest m;

            if (! readManifest (manifest, m))
                return Studio::Laid::refused;

            waitingSeparations.addIfNotAlreadyThere (manifest);
            return Studio::Laid::afterTake;
        }

        return laySeparationNow (manifest, true) ? Studio::Laid::now : Studio::Laid::refused;
    }

    /** What waited for a take or an export to end (timerCallback), and what a song opened has waiting for it (opened). */
    void layWaitingSeparations()
    {
        if (busy() || waitingSeparations.isEmpty())
            return;

        const auto waiting = std::exchange (waitingSeparations, {});

        for (const auto& manifest : waiting)
            laySeparationNow (manifest, false);   // (another song now: it is laid when that one is opened)
    }

    void layFoundSeparations()
    {
        if (busy() || project.folder() == File())
            return;

        auto found = project.mediaFolder().findChildFiles (File::findFiles, false, "*.split.json");
        found.sort();

        for (const auto& manifest : found)
            laySeparationNow (manifest, false);
    }

    bool mixPartsLikeOtherTracks (int importId)
    {
        const auto import = project.importWithId (importId);

        if (busy() || ! project.partsInForce (import))
            return false;

        project.beginEdit ("Mix them like other tracks");
        return project.mixLikeOtherTracks (import);
    }

    bool leavePartsOutAgain (int importId)
    {
        const auto import = project.importWithId (importId);
        auto any = false;

        for (const auto& track : project.tree)
            any = any || (track.hasType (ids::TRACK) && (int) intOf (track, ids::backing) == importId && track.hasProperty (ids::partWas));

        if (busy() || ! import.isValid() || ! any)
            return false;

        project.beginEdit ("Leave each player's part out again");
        return project.leavePartsOutAgain (import);
    }

    bool setTrackPart (int trackId, const String& part)
    {
        const auto track = project.trackWithId (trackId);

        if (busy() || ! project.takesPart (track))
            return false;

        if (project.partOf (track) == (part == "none" ? String() : part))
            return true;

        project.beginEdit ("Part");
        return project.setPart (track, part);
    }

    //==========================================================================
    /** The job as the phones' Song screen says it (Engine::mediaJobState, docs/protocol.md 5 band.job): the first job in
        line, or one stopped by a quit, or for five minutes the last one that failed. */
    Engine::MediaJobState jobForPhones() const
    {
        Engine::MediaJobState out;
        const auto s = jobs->now();
        using S = Separating::State;

        if (s.state == S::none)
        {
            if (const auto f = jobs->lastFailure(); MediaJobs::clockSeconds() - f.at < 300.0)
            {
                out.active = true;
                out.state = "failed";
                out.name = f.name;
                out.message = f.message;
            }

            return out;
        }

        out.active = true;
        out.name = s.name;
        out.percent = jlimit (0, 100, roundToInt (s.percent));

        switch (s.state)
        {
            case S::reading:     out.state = "reading"; break;
            case S::running:     out.state = "running"; break;
            case S::queued:      out.state = "queued"; break;
            case S::takeQueued:  out.state = "takeQueued"; break;
            case S::waiting:     out.state = "waiting"; out.message = s.ahead; break;   // (the song ahead's name only: the page says "Waiting: Song 2 first")
            case S::paused:      out.state = "paused";
                                 out.message = s.pausedBy.isNotEmpty() ? "Paused: " + s.pausedBy + " is picking up sound." : String ("Paused while you play.");
                                 break;
            case S::held:        out.state = "held"; break;
            case S::memory:      out.state = "memory"; out.message = String::fromUTF8 ("Paused: this Mac is short of memory \xc2\xb7 close other programs"); break;
            case S::stopped:     out.state = "stopped"; out.message = "Stopped at " + String (out.percent) + " %. Carry on on the Mac."; break;
            case S::none:        break;
        }

        return out;
    }

    // IMPORT AND SEPARATE: the helper's jobs (MediaJobs, Separation.h), and what they need of the song (MediaJobs::Host)
    File openSong() const override                          { return project.folder(); }
    String songName (const File& song) const override       { return song == project.folder() ? project.name() : song.getFileName(); }
    bool takeGoing() const override                         { return recording != nullptr; }
    bool songPlaying() const override
    {
        // the song plays, or a Studio track of no one with an input of its own is armed or heard (Engine::bandHeard does
        // not cover those: the architect, 2026-12-21)
        if (playing)
            return true;

        for (const auto& t : project.tree)
            if (t.hasType (ids::TRACK) && project.takesInput (t) && project.inputOf (t) >= 0
                && ((bool) t.getProperty (ids::armed, false) || owner.trackInputHeard ((int) t.getProperty (ids::id))))
                return true;

        return false;
    }
    bool exportRunning() const override                     { return exporting != nullptr; }
    File dataFolder() const override                        { return engine.dataFolder(); }
    void inform (const String& sentence) override           { tell (sentence); }
    void jobsChanged() override                             { owner.sendChangeMessage(); }

    bool hasBand() const override
    {
        for (auto* m : engine.members)
            if (m->ownerId == 0)
                return true;

        return false;
    }

    /** Someone in the band is playing (Engine::bandHeard, G1: an instrument in use or a mic played within 20 s). */
    Heard bandHeard() override
    {
        const auto b = engine.bandHeard();
        return { b.heard, b.who, b.what, b.heldFor };
    }

    int layImport (const File& song, const var& facts, const String& name, const String& sourceName) override
    {
        if (song != project.folder() || busy() || ! facts.isObject())
            return 0;

        const auto lufs = facts["lufs"].isVoid() ? std::numeric_limits<double>::quiet_NaN() : (double) facts["lufs"];
        Studio::Import in;
        in.file = project.mediaFolder().getChildFile (facts["file"].toString());
        in.name = name;
        in.sourceName = sourceName;
        in.sourceRate = (double) facts.getProperty ("sourceRate", 0.0);
        in.sourceChannels = (int) facts.getProperty ("sourceChannels", 0);
        in.lufs = lufs;
        in.peak = facts["truePeakDb"].isVoid() ? std::numeric_limits<double>::quiet_NaN() : (double) facts["truePeakDb"];
        // (a mastered song sits far above players at unity: started turned down to -16 LUFS, never up, never below -12 dB;
        //  the same on every part later. An ordinary track level: seen, undoable. Appendix A 3, "Loudness")
        in.gainDb = std::isfinite (lufs) ? jlimit (-12.0, 0.0, -16.0 - lufs) : 0.0;

        if (! in.file.existsAsFile())
            return 0;

        return importSong (in, false);
    }

    int importIdOf (const File& song, const String& originalFile) const override
    {
        if (song != project.folder())
            return 0;

        for (const auto& import : project.imports())
            if (textOf (import, ids::file) == originalFile)
                return (int) intOf (import, ids::id);

        return 0;
    }

    int layParts (const File& manifest) override            { return (int) laySeparation (manifest); }

    static bool automaticName (const String& name)
    {
        return name.isEmpty() || name.matchesWildcard ("Song *", false) && name.substring (5).containsOnly ("0123456789")
            || name.startsWith ("Practice ") && name.substring (9).containsOnly ("0123456789-");
    }

    bool songIsEmpty() const
    {
        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK) && ! project.isMaster (track))
                return false;

        return true;
    }

    bool importAudio (const File& file, bool intoNewSong, const String& wanted, bool separate, PartsWanted parts)
    {
        if (busy())
        {
            tell (recording != nullptr ? "Import the song when the take has ended." : "Import the song when the export has finished.");
            return false;
        }

        if (! jobs->helper().existsAsFile())
        {
            tell ("Importing isn't set up on this Mac. Ask whoever installed Live Room.");
            return false;
        }

        const auto name = wanted.trim().isNotEmpty() ? wanted.trim() : file.getFileNameWithoutExtension().trim();

        if (intoNewSong)
        {
            auto songName = File::createLegalFileName (name);

            for (int n = 2; projectsFolder().getChildFile (songName).exists(); ++n)
                songName = File::createLegalFileName (name) + " " + String (n);

            if (! newSong (songName))
            {
                tell ("A song for " + name + " could not be made.");
                return false;
            }
        }
        else if (songIsEmpty() && automaticName (project.name()) && ! projectsFolder().getChildFile (File::createLegalFileName (name)).exists())
        {
            renameSong (File::createLegalFileName (name));   // (an empty song with its automatic name takes the file's: U12 1)
        }

        if (! giveProjectAHome())
            return false;

        project.mediaFolder().createDirectory();
        return jobs->startImport (project.folder(), project.sampleRate(), file, name, separate, parts);
    }

    /** Notes and controllers as one MIDI clip from the song's start on a player's MIDI track (made if none; unmuted, so
        it is heard through their instrument), one undo step named `undo`. `said`: what happened, or why not. */
    bool layMidi (int memberId, const String& name, const std::vector<MidiNote>& notes, const std::vector<MidiControl>& controls,
                  int64 end, const String& undo, String& said)
    {
        const auto tracks = tracksFor (memberId);   // (made the first time, as its own undo step)
        ValueTree track;

        for (const auto& t : tracks)
            if (textOf (t, ids::kind) == "midi")
                track = t;

        if (! track.isValid())
        {
            said = "That player has no MIDI track.";
            return false;
        }

        const auto rate = project.sampleRate() > 0.0 ? project.sampleRate() : 48000.0;
        project.beginEdit (undo);
        auto clip = project.addMidiClip (track, 0, end + (int64) std::llround (0.5 * rate));
        project.set (clip, ids::name, name);

        for (const auto& n : notes)
            project.addNote (clip, n.t, n.length, n.note, n.velocity, n.channel);

        for (const auto& c : controls)
            project.addCC (clip, c.t, c.number, c.value, c.channel);

        project.set (track, ids::mute, false);   // (a player's MIDI track starts muted: this is meant to be heard)
        said = "Imported " + name + ": " + String ((int) notes.size()) + " notes on " + textOf (track, ids::name);
        return true;
    }

    /** Studio::importCloneHero */
    bool importCloneHero (const File& folder, int drummerId, String& said)
    {
        const auto chart = drumchart::read (folder);

        if (chart.problem.isNotEmpty())
        {
            said = chart.problem;
            return false;
        }

        // the song's own audio into a new song, separated when this Mac can (so its drums can be left out)
        const auto separate = jobs->setup() == MediaJobs::Setup::ready;
        const auto before = notice;

        if (! importAudio (chart.audio, true, chart.name, separate, {}))
        {
            said = notice != before && notice.isNotEmpty() ? notice : String ("The song could not be brought in.");
            return false;
        }

        // (kept with the song, not undone: when its parts arrive, the separated drums are laid muted. laySeparationNow)
        project.tree.setProperty (ids::drumChart, true, nullptr);
        auto* drummer = engine.find (drummerId);

        if (drummer == nullptr || drummer->type != InstrumentType::drums)
        {
            said = "Imported " + chart.name + ". Nobody plays drums in the band yet, so the drum chart wasn't laid: add a drummer and import it again.";
            return true;
        }

        const auto rate = project.sampleRate() > 0.0 ? project.sampleRate() : 48000.0;
        const auto at = [rate] (double seconds) { return (int64) std::llround (jmax (0.0, seconds) * rate); };
        std::vector<MidiNote> notes;
        int64 end = 0;

        for (const auto& h : chart.hits)
        {
            notes.push_back ({ at (h.seconds), at (0.06), h.note, h.velocity, 10 });
            end = jmax (end, notes.back().t + notes.back().length);
        }

        String laid;
        layMidi (drummerId, "Drum chart", notes, {}, end, "Import drum chart", laid);
        said = "Importing " + chart.name + (separate ? " and separating it" : String()) + ". " + laid
             + (separate ? ". The song's own drums are left out once it is separated." : ". This Mac can't separate songs, so the song's own drums play too.");
        return true;
    }

    ValueTree importAndOriginal (int importId, ValueTree& original) const
    {
        const auto import = project.importWithId (importId);
        original = project.originalOf (import);
        return import;
    }

    bool separateImport (int importId, PartsWanted parts)
    {
        ValueTree original;
        const auto import = importAndOriginal (importId, original);

        if (! import.isValid() || ! original.isValid() || project.folder() == File())
            return false;

        if (! project.partTracksOf (import).isEmpty())
        {
            tell (textOf (import, ids::name) + " is separated already: its parts are in Parts of " + textOf (import, ids::name) + ".");
            return false;
        }

        return jobs->startSeparate (project.folder(), project.sampleRate(), textOf (import, ids::file), textOf (import, ids::name), parts);
    }

    int importOfClip (int clipId) const
    {
        const auto clip = project.clipWithId (clipId);
        const auto track = clip.getParent();

        if (! clip.isValid() || ! track.hasType (ids::TRACK) || ! project.hasBacking (track) || track.hasProperty (ids::stem))
            return 0;

        const auto import = project.importOf (track);
        return import.isValid() && textOf (clip, ids::file) == textOf (import, ids::file) ? (int) intOf (import, ids::id) : 0;
    }

    String importFile (int importId) const   { return textOf (project.importWithId (importId), ids::file); }

    Separating separating (int importId) const
    {
        const auto file = importFile (importId);
        return file.isEmpty() || project.folder() == File() ? Separating() : jobs->stateOf (project.folder(), file);
    }

    StringArray playersWithoutPart (const String& part) const
    {
        StringArray names;
        const auto p = Project::partNames().indexOf (part);

        if (p < 0)
            return names;

        for (auto* m : engine.members)
            if (m->ownerId == 0 && m->mixIndex >= 0 && engine.sendMuted (*m, Engine::partChannelId (p)))
                names.add (m->name);

        return names;
    }

    /** Arming a track of no one (a player's tracks are armed together: armMember). Not an edit, like all arming. */
    bool armTrack (int trackId, bool armed)
    {
        const auto track = project.trackWithId (trackId);

        if (recording != nullptr || ! track.isValid() || textOf (track, ids::member).isNotEmpty() || (armed && ! canRecord (track)))
            return false;

        setArmed (track, armed);
        return true;
    }

    int addAudioTrack (const String& name, int left, int right)
    {
        if (busy())
            return 0;

        if (left == Studio::firstFree)
        {
            left = firstFreeInput();
            right = -1;
        }

        auto called = name;

        for (int number = 1; called.isEmpty(); ++number)   // "Audio 1", the first number no track has
        {
            called = "Audio " + String (number);

            for (const auto& other : project.tree)
                if (other.hasType (ids::TRACK) && textOf (other, ids::name) == called)
                    called.clear();
        }

        project.beginEdit ("Add track");
        const auto track = project.addTrack (called, "audio", {}, "wet");

        if (! track.isValid())
            return 0;

        if (left >= 0 && project.setInput (track, left, right) && canRecord (track))
            setArmed (track, true);   // (two presses to a first recording: the owner's answer 4)

        return (int) intOf (track, ids::id);
    }

    /** The input meters. One reader for all of them, on the Studio's timer (readInputMeters, as Engine::updateMeters
        is for the players'): it empties each metered channel's peak (StudioMix::readInputPeak) into `inputLevels` and
        latches `inputClips` at full scale. Any number of views then read the same figures without emptying them. */
    void readInputMeters()
    {
        for (int ch = 0; ch < StudioMix::inputChannels; ++ch)
            if (((meteredMask >> ch) & 1) != 0)
            {
                const auto peak = mixer().readInputPeak (ch);
                inputLevels[(size_t) ch] = jlimit (0.0f, 1.0f, peak);
                inputClips[(size_t) ch] = inputClips[(size_t) ch] || peak >= 1.0f;
            }
    }

    float inputPeakNow (int channel) const
    {
        return isPositiveAndBelow (channel, StudioMix::inputChannels) ? inputLevels[(size_t) channel] : 0.0f;
    }

    float trackInputLevel (const ValueTree& track) const
    {
        int left, right;
        return inputChannels (track, left, right) ? jmax (inputPeakNow (left), inputPeakNow (right)) : 0.0f;
    }

    float inputLevel (int input)
    {
        // Every input is metered only while someone is asking (the sockets of an input chooser on screen); a
        // track's own inputs are metered for as long as the song has them (pushMeteredInputs).
        everyInputAskedAt = Time::getMillisecondCounter();

        if (! std::exchange (everyInputMetered, true))
            pushMeteredInputs();

        return inputPeakNow (channelOf (input));
    }

    bool inputClipped (int input) const
    {
        const auto channel = channelOf (input);
        return isPositiveAndBelow (channel, StudioMix::inputChannels) && inputClips[(size_t) channel];
    }

    void pushMeteredInputs()
    {
        auto mask = everyInputMetered ? ~(uint64) 0 : (uint64) 0;

        for (const auto& track : project.tree)
            if (int left, right; track.hasType (ids::TRACK) && inputChannels (track, left, right))
                mask |= ((uint64) 1 << left) | (right >= 0 ? (uint64) 1 << right : (uint64) 0);

        if (mask == meteredMask)
            return;

        // A channel's meter switched on again starts empty (the audio thread writes none that is off, so what is
        // there is from before); one switched off reads nothing.
        for (int ch = 0; ch < StudioMix::inputChannels; ++ch)
            if ((((mask ^ meteredMask) >> ch) & 1) != 0)
            {
                if (((mask >> ch) & 1) != 0)
                    mixer().readInputPeak (ch);

                inputLevels[(size_t) ch] = 0.0f;
                inputClips[(size_t) ch] = false;
            }

        meteredMask = mask;
        mixer().setMeteredInputs (mask);
    }

    /** The inputs' hold (StudioMix::holdInputsNow): before the effects a heard input passes through are changed,
        every heard input is faded to nothing; `letInputsGo` fades them in again on what is there then. Nothing if
        no input is heard, or with no device playing (nothing is heard, and nothing would answer). Like the chain's
        hold (Engine::holdChain) it gives up after 60 ms without a block or 500 ms in all: the change is then the
        hard cut it would have been. Returns whether it held. */
    bool holdInputs()
    {
        if (! anyInputHeard || ! deviceRunning() || exporting != nullptr || mixer().inputsAreHeld())
            return false;

        mixer().holdInputsNow();
        const auto began = Time::getMillisecondCounter();
        auto lastBlockAt = began;
        auto blocks = timeline.blocksMade.load (std::memory_order_relaxed);

        while (! mixer().inputsAreSilent())
        {
            const auto now = Time::getMillisecondCounter();

            if (const auto made = timeline.blocksMade.load (std::memory_order_relaxed); made != blocks)
            {
                blocks = made;
                lastBlockAt = now;
            }

            if (now - lastBlockAt > 60 || now - began > 500)
            {
                ++inputHoldsGivenUp;   // (the change is then the cut it would have been; shown in a test copy's state)
                break;
            }

            Thread::sleep (1);
        }

        return true;
    }

    void letInputsGo (bool held)
    {
        if (! held)
            return;

        timeline.waitForAudioThread();   // (the block being made may still play the snapshot from before: it is silent there)
        mixer().letInputsGoNow();
    }

    /** The taps' hold (StudioMix::holdTapsNow), taken by rebuild before it writes anything the audio thread follows.
        Every track is told which delay line the snapshot being made gives its way to the players' mixes
        (TrackState::tapAwait; 0: none). Where that is another than the one it is played through now (`tapDelays`,
        the lines of the snapshot handed over last), the audio thread fades the track out of the players' mixes, and
        this waits until it has: the read-ahead and the line are then changed under silence, and the audio thread
        brings the track back once the new line has filled (StudioMix::tap). Gives up like the inputs' hold (60 ms
        without a block, 500 ms in all): the change is then the cut it would have been. Not waited for with no
        device playing (nothing is heard and nothing would answer), while a file is rendered (nothing is tapped), or
        when the snapshot before gave the players' mixes the song whole (no track is heard through a line). */
    void holdTaps (const std::map<int, std::shared_ptr<TapDelay>>& next)
    {
        const auto lineIn = [] (const std::map<int, std::shared_ptr<TapDelay>>& lines, int trackId)
        {
            const auto found = lines.find (trackId);
            return found != lines.end() ? found->second->id : 0;
        };

        auto changing = false;

        for (const auto& [trackId, state] : trackStates)
            if (state != nullptr)
            {
                changing = changing || lineIn (tapDelays, trackId) != lineIn (next, trackId);
                state->tapAwait.store (lineIn (next, trackId), std::memory_order_release);
            }

        if (! changing || ! tappedSnapshot || ! deviceRunning() || exporting != nullptr)
            return;

        mixer().holdTapsNow();
        const auto began = Time::getMillisecondCounter();
        auto lastBlockAt = began;
        auto blocks = timeline.blocksMade.load (std::memory_order_relaxed);

        while (! mixer().tapsAreQuiet())
        {
            const auto now = Time::getMillisecondCounter();

            if (const auto made = timeline.blocksMade.load (std::memory_order_relaxed); made != blocks)
            {
                blocks = made;
                lastBlockAt = now;
            }

            if (now - lastBlockAt > 60 || now - began > 500)
            {
                ++tapHoldsGivenUp;
                break;
            }

            Thread::sleep (1);
        }
    }

    /** What a heard input of this snapshot passes through: its track's effects, those of the bus it plays into and
        of every bus it sends to, and the Song master's. */
    static std::vector<const AudioPluginInstance*> heardChain (const Snapshot& snap, const TrackPlan& track)
    {
        std::vector<const AudioPluginInstance*> chain;
        const auto add = [&chain] (const TrackPlan& of)
        {
            for (const auto& effect : of.effects)
                chain.push_back (effect.plugin.get());

            chain.push_back (nullptr);
        };

        add (track);

        for (const auto& other : snap.tracks)
        {
            auto passes = other.master || (other.slot >= 0 && other.slot == track.outputSlot);

            for (const auto& [slot, gain] : track.sends)
                passes = passes || (other.slot >= 0 && other.slot == slot);

            if (passes)
                add (other);
        }

        return chain;
    }

    /** True if handing `next` over would change what an input heard now passes through, or take its track away
        (removed, another song, held back because the song's rate is not the device's): the inputs' hold is taken
        first. A track is the same track by its TrackState, never by its id: ids start again in another song.
        Whether it is still to be heard in `next` is not asked: a chain that changes as Hear it goes off would
        otherwise be heard changing, at full size, before the fade. */
    static bool changesHeardChain (const Snapshot* before, const Snapshot& next)
    {
        if (before == nullptr)
            return false;

        for (const auto& was : before->tracks)
            if (was.monitor && was.inL >= 0)
            {
                const auto now = std::find_if (next.tracks.begin(), next.tracks.end(), [&was] (const TrackPlan& t) { return t.state == was.state; });

                if (now == next.tracks.end() || heardChain (*before, was) != heardChain (next, *now))
                    return true;
            }

        return false;
    }

    std::shared_ptr<Source> sourceFor (const File& file, double rate)
    {
        const auto key = file.getFullPathName() + "|" + String (rate);

        if (auto existing = sources[key].lock())
            return existing;

        auto made = std::make_shared<Source> (file, formats, rate);
        sources[key] = made;
        return made;
    }

    void rebuild()
    {
        syncEffects();
        auto snap = std::make_shared<Snapshot>();
        auto heardNow = false;   // some track's own input is heard in this snapshot
        problems.clear();
        builtFor = bandSignature();
        const auto playable = rateMatches() && ! heldForBand;
        const auto rate = project.sampleRate();

        if (heldForBand)
            problems.add ("This project was opened while the band's transport was running: its tracks will play, at its own tempo, once the transport has been stopped.");

        snap->sampleRate = rate;
        snap->loopStart = intOf (project.tree, ids::loopStart);
        snap->loopEnd = intOf (project.tree, ids::loopEnd);
        snap->loopOn = flagOf (project.tree, ids::loopOn) && snap->loopEnd > snap->loopStart;

        if (! playable && ! heldForBand && hasClips())
            problems.add (rateMessage());

        // A folder has no sound of its own; its mute and its solo are those of every track inside it.
        const auto isFolder = [] (const ValueTree& track) { return textOf (track, ids::kind) == "folder"; };
        const auto heldAbove = [this] (const ValueTree& track, const Identifier& flag)
        {
            for (const auto& folder : project.foldersAbove (track))
                if (flagOf (folder, flag))
                    return true;

            return false;
        };
        const auto auditioned = [this] (const ValueTree& track) { return auditionTrack != 0 && (int) intOf (track, ids::id) == auditionTrack; };
        const auto muted = [&] (const ValueTree& track) { return ! auditioned (track) && (flagOf (track, ids::mute) || heldAbove (track, ids::mute)); };
        // S on a wet track solos what is heard of that instrument (docs/stage4-plan.md, M4): its copy, dry or MIDI,
        // is let through by the wet track's solo, so a soloed guitar with Hear dry on is heard. M stays each track's own.
        const auto ownSolo = [&] (const ValueTree& track) { return flagOf (track, ids::solo) || heldAbove (track, ids::solo); };
        // A take heard alone (auditionTake): its track as if soloed, whatever its mute, and only that take on it.
        const auto soloed = [&] (const ValueTree& track)
        {
            if (ownSolo (track) || auditioned (track))
                return true;

            const auto wet = project.wetOf (track);
            return wet.isValid() && ownSolo (wet);
        };
        auto anySolo = false;
        const auto bandFolderId = (int) intOf (bandFolder (false), ids::id);

        // An export without the backing song (exportMix): every track of an imported song is left out of the snapshot
        // altogether, not made silent (a silenced track would fade out over its gate's first moments), and its solo
        // counts for nothing.
        const auto leftOut = [this] (const ValueTree& track) { return leavingOutBacking && project.hasBacking (track); };

        for (const auto& track : project.tree)
            anySolo = anySolo || (track.hasType (ids::TRACK) && ! leftOut (track) && soloed (track));

        // A song with a part of a backing song in it gives the players' mixes its tracks one by one (StudioMix::tap).
        if (playable)
            for (const auto& track : project.tree)
                snap->hasParts = snap->hasParts || (track.hasType (ids::TRACK) && ! isFolder (track) && ! leftOut (track) && project.partOf (track).isNotEmpty());

        // ...each held back by the delay of the effects it has yet to pass on its way to the Main mix (TapDelay), so
        // that it stands on the same sample in both. The lines are made here, before anything of this snapshot
        // reaches the audio thread, because a line is never changed under a sound: the tracks that get another are
        // faded out of the players' mixes first (holdTaps), and only then is the new read-ahead written below
        // (TrackState::latency, which the audio thread follows at once) and the snapshot made.
        std::map<int, std::shared_ptr<TapDelay>> tapDelaysNow;

        if (snap->hasParts)
            for (const auto& track : project.tree)
                if (track.hasType (ids::TRACK) && ! isFolder (track) && ! leftOut (track) && textOf (track, ids::kind) != "midi" && ! project.isBus (track))
                    if (const auto late = tapDelayOf (track); late > 0)
                    {
                        const auto id = (int) intOf (track, ids::id);
                        const auto has = tapDelays.find (id);
                        tapDelaysNow[id] = has != tapDelays.end() && has->second->length == late ? has->second : std::make_shared<TapDelay> (late, ++tapDelaysMade);
                    }

        holdTaps (tapDelaysNow);

        // Buses (see Project.h): each has a slot in the mix, where what plays into it is collected. With a solo
        // somewhere, a bus is heard if it is soloed or anything that plays into it is; a track, if it or the bus
        // it plays into or sends to is.
        std::map<int, int> busSlots;

        for (const auto& bus : project.buses())
            if ((int) busSlots.size() < StudioMix::mostBuses)
                busSlots[(int) intOf (bus, ids::id)] = (int) busSlots.size();

        const auto heardThroughSolo = [&] (const ValueTree& track)
        {
            if (soloed (track) || project.isMaster (track))
                return true;

            if (project.isBus (track))
            {
                for (const auto& other : project.tree)
                    if (other.hasType (ids::TRACK) && soloed (other))
                    {
                        if (project.outputOf (other) == track)
                            return true;

                        for (const auto& send : project.sendsOf (other))
                            if (send.bus == track)
                                return true;
                    }

                return false;
            }

            if (soloed (project.outputOf (track)))
                return true;

            for (const auto& send : project.sendsOf (track))
                if (soloed (send.bus))
                    return true;

            return false;
        };

        for (const auto& track : project.tree)
        {
            if (! track.hasType (ids::TRACK) || ! playable || isFolder (track) || leftOut (track))
                continue;

            TrackPlan plan;
            plan.id = (int) intOf (track, ids::id);
            const auto midi = textOf (track, ids::kind) == "midi";
            plan.kind = midi ? TrackPlan::Kind::midi : textOf (track, ids::source) == "dry" ? TrackPlan::Kind::dry : TrackPlan::Kind::wet;

            if (auto* m = memberWithUid (textOf (track, ids::member)))
                plan.memberId = m->id;

            const auto heardInSong = [&] (const ValueTree& one) { return ! muted (one) && (! anySolo || heardThroughSolo (one)); };
            plan.audible = heardInSong (track);
            plan.bus = project.isBus (track);
            plan.master = project.isMaster (track);

            // The players' mixes, while the song has parts (TrackPlan::part): which part's pair the track is given to,
            // whether the bus it plays into and the Song master let it be heard, and what holds it back by the delay
            // of the effects it has yet to pass on its way to the Main mix, so it stands on the same sample in both.
            if (snap->hasParts && ! plan.bus && ! midi)
            {
                plan.part = Project::partNames().indexOf (project.partOf (track));
                const auto bus = project.outputOf (track), songMaster = project.masterTrack();
                plan.tapHeard = (! bus.isValid() || heardInSong (bus)) && (! songMaster.isValid() || heardInSong (songMaster));

                if (const auto line = tapDelaysNow.find (plan.id); line != tapDelaysNow.end())
                    plan.tapDelay = line->second;
            }

            if (plan.bus && ! plan.master)
            {
                if (const auto slot = busSlots.find (plan.id); slot != busSlots.end())
                    plan.slot = slot->second;
            }
            else if (! plan.bus && ! midi)
            {
                if (const auto slot = busSlots.find ((int) intOf (project.outputOf (track), ids::id)); slot != busSlots.end())
                    plan.outputSlot = slot->second;

                for (const auto& send : project.sendsOf (track))
                    if (const auto slot = busSlots.find ((int) intOf (send.bus, ids::id)); slot != busSlots.end())
                        plan.sends.push_back ({ slot->second, Decibels::decibelsToGain ((float) send.gainDb, -100.0f) });
            }

            plan.armed = flagOf (track, ids::armed) && ! plan.bus;
            plan.inBandFolder = bandFolderId != 0 && (int) intOf (track, ids::parent) == bandFolderId;

            // A track of no one with an input of its own (docs/track-inputs-plan.md): the channels it comes in on with
            // this device, checked here and again on the audio thread, and whether it is heard (inputHeard).
            if (inputChannels (track, plan.inL, plan.inR))
            {
                plan.monitor = inputHeard (track);
                heardNow = heardNow || plan.monitor;
            }
            plan.gainDb.fixed = (float) (double) track.getProperty (ids::gainDb, 0.0);
            plan.pan.fixed = (float) (double) track.getProperty (ids::pan, 0.0);

            auto& state = trackStates[plan.id];

            if (state == nullptr)
                state = std::make_shared<TrackState>();

            plan.state = state;
            state->latency.store (effectLatencyOf (track));

            if (plan.kind != TrackPlan::Kind::midi && ! effectsHeld)
                for (const auto& node : project.effectsOf (track))
                    if (const auto found = effects.find ((int) intOf (node, ids::id));
                        found != effects.end() && found->second->plugin != nullptr && ! flagOf (node, ids::bypass))
                    {
                        EffectPlan effect;
                        effect.plugin = found->second->plugin;
                        effect.ins = effect.plugin->getTotalNumInputChannels();
                        effect.outs = effect.plugin->getTotalNumOutputChannels();
                        effect.channels = jmax (2, effect.ins, effect.outs);
                        effect.blockSize = found->second->block;

                        if (effect.outs >= 1)
                            plan.effects.push_back (std::move (effect));
                    }

            for (const auto& child : track)
            {
                if (child.hasType (ids::AUTOMATION))
                {
                    auto& curve = textOf (child, ids::parameter) == "pan" ? plan.pan : plan.gainDb;

                    for (const auto& point : child)
                        if (point.hasType (ids::POINT))
                            curve.points.push_back ({ intOf (point, ids::t), (float) (double) point.getProperty (ids::value, 0.0) });

                    std::stable_sort (curve.points.begin(), curve.points.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });

                    // (two points at the same moment would mean dividing by nothing: nudge the later one on)
                    for (size_t i = 1; i < curve.points.size(); ++i)
                        if (curve.points[i].first <= curve.points[i - 1].first)
                            curve.points[i].first = curve.points[i - 1].first + 1;
                }

                if (! child.hasType (ids::CLIP))
                    continue;

                if (auditioned (track) ? auditionClips.count ((int) intOf (child, ids::id)) == 0 : flagOf (child, ids::mute))
                    continue;

                const auto start = intOf (child, ids::start), end = start + intOf (child, ids::length);

                if (end <= start)
                    continue;

                if (! midi)
                {
                    const auto file = project.mediaFile (textOf (child, ids::file));
                    auto source = file != File() ? sourceFor (file, rate) : nullptr;

                    if (source == nullptr || ! source->usable)
                    {
                        problems.addIfNotAlreadyThere ("Can't read " + textOf (child, ids::file));
                        continue;
                    }

                    ClipPlan clip;
                    clip.start = start;
                    clip.end = end;
                    clip.fileStart = intOf (child, ids::offset);
                    clip.gain = Decibels::decibelsToGain ((float) (double) child.getProperty (ids::gainDb, 0.0), -90.0f);
                    clip.fadeIn = jlimit ((int64) 0, end - start, intOf (child, ids::fadeIn));
                    clip.fadeOut = jlimit ((int64) 0, end - start, intOf (child, ids::fadeOut));
                    clip.source = source;
                    clip.adds = flagOf (child, ids::adds);

                    // A clip with gaps (stretches moved to another part: Project.h, GAP) plays as the pieces between
                    // them, each crossing over with the moved stretch across the gap's ends; touching gaps are one.
                    std::vector<std::tuple<int64, int64, int64>> gaps;   // timeline from, to, crossover

                    for (const auto& gap : child)
                        if (gap.hasType (ids::GAP))
                        {
                            const auto from = start + (intOf (gap, ids::from) - clip.fileStart), to = start + (intOf (gap, ids::to) - clip.fileStart);

                            if (to > from && to > start && from < end)
                                gaps.push_back ({ jmax (start, from), jmin (end, to), jmax ((int64) 0, intOf (gap, ids::fadeIn)) });
                        }

                    std::sort (gaps.begin(), gaps.end());
                    std::vector<std::tuple<int64, int64, int64, int64>> joined;   // from, to, crossover at from, at to

                    for (const auto& [from, to, fade] : gaps)
                    {
                        if (! joined.empty() && from <= std::get<1> (joined.back()))
                        {
                            if (to > std::get<1> (joined.back()))
                            {
                                std::get<1> (joined.back()) = to;
                                std::get<3> (joined.back()) = fade;
                            }
                        }
                        else
                        {
                            joined.push_back ({ from, to, fade, fade });
                        }
                    }

                    auto pieceStart = start, pieceFadeIn = clip.fadeIn;

                    for (const auto& [from, to, fadeAtFrom, fadeAtTo] : joined)
                    {
                        if (from > start)
                        {
                            auto piece = clip;
                            piece.start = pieceStart;
                            piece.end = jmin (end, from + fadeAtFrom / 2);
                            piece.fileStart = clip.fileStart + (pieceStart - start);
                            piece.fadeIn = jmin (pieceFadeIn, piece.end - piece.start);
                            piece.fadeOut = jmin (piece.end - jmax (piece.start, from - fadeAtFrom / 2), piece.end - piece.start);

                            if (piece.end > piece.start)
                                plan.clips.push_back (piece);
                        }

                        pieceStart = to < end ? jmax (start, to - fadeAtTo / 2) : end;
                        pieceFadeIn = to < end ? (to + fadeAtTo / 2) - pieceStart : 0;
                    }

                    if (pieceStart < end)
                    {
                        auto piece = clip;
                        piece.start = pieceStart;
                        piece.fileStart = clip.fileStart + (pieceStart - start);
                        piece.fadeIn = jmin (pieceFadeIn, end - pieceStart);
                        piece.fadeOut = jmin (clip.fadeOut, end - pieceStart);
                        plan.clips.push_back (piece);
                    }

                    if (std::find (snap->sources.begin(), snap->sources.end(), source) == snap->sources.end())
                        snap->sources.push_back (source);
                }
                else
                {
                    const auto zero = start - intOf (child, ids::offset);   // where the clip's own time begins
                    auto lastOff = end;

                    for (const auto& item : child)
                    {
                        const auto t = zero + intOf (item, ids::t);

                        if (t < start || t >= end)
                            continue;

                        const auto channel = (uint8) (jlimit (1, 16, (int) item.getProperty (ids::channel, 1)) - 1);
                        const auto d1 = (int) intOf (item, ids::d1), d2 = (int) intOf (item, ids::d2);
                        const auto seven = [] (int64 value) { return (uint8) jlimit (0, 127, (int) value); };

                        if (item.hasType (ids::NOTE))
                        {
                            // A note that begins inside the clip sounds to its own end, even past the clip's
                            // (so a clip cut through a held note doesn't cut the note short).
                            const auto off = t + jmax ((int64) 1, intOf (item, ids::length));
                            lastOff = jmax (lastOff, off);
                            plan.events.push_back ({ t, { (uint8) (0x90 | channel), seven (intOf (item, ids::note)), (uint8) jlimit (1, 127, (int) intOf (item, ids::velocity)) } });
                            plan.events.push_back ({ off, { (uint8) (0x80 | channel), seven (intOf (item, ids::note)), 0 } });
                        }
                        else if (item.hasType (ids::CC))
                        {
                            plan.events.push_back ({ t, { (uint8) (0xb0 | channel), seven (intOf (item, ids::number)), seven (intOf (item, ids::value)) } });
                        }
                        else if (item.hasType (ids::EVENT))
                        {
                            const auto kind = textOf (item, ids::status);

                            if (kind == "polyAftertouch")    plan.events.push_back ({ t, { (uint8) (0xa0 | channel), seven (d1), seven (d2) } });
                            else if (kind == "aftertouch")   plan.events.push_back ({ t, { (uint8) (0xd0 | channel), seven (d1), 0 } });
                            else if (kind == "program")      plan.events.push_back ({ t, { (uint8) (0xc0 | channel), seven (d1), 0 } });
                            else if (kind == "pitchBend")    plan.events.push_back ({ t, { (uint8) (0xe0 | channel), (uint8) (jlimit (0, 16383, d1) & 0x7f), (uint8) (jlimit (0, 16383, d1) >> 7) } });
                        }
                    }

                    plan.spans.push_back ({ start, lastOff + 1 });   // where this clip plays the member's instrument
                }
            }

            // A doubled recording (docs/stage4-plan.md 1.4) plays on both sides: its pan and pan curve are not used,
            // the centre is. Worked out here, on the message thread; the audio thread only sees the centre. The
            // stored pan and its points are untouched and come back once a take that was not doubled is heard.
            // A take heard alone is centred by its own clips, not by the take the track has chosen.
            const auto doubled = [&]
            {
                if (! auditioned (track))
                    return project.isDoubled (track);

                for (const auto& clip : track)
                    if (clip.hasType (ids::CLIP) && auditionClips.count ((int) intOf (clip, ids::id)) != 0 && flagOf (clip, ids::doubled))
                        return true;

                return false;
            };

            if (plan.kind == TrackPlan::Kind::wet && doubled())
            {
                plan.pan.fixed = 0.0f;
                plan.pan.points.clear();
            }

            const auto partTrack = track.hasProperty (ids::stem);

            // Where two clips of a track overlap, the later one in the track's list (the newer) is the one
            // heard; the other is cut away beneath it. Only under the newer clip's own fade in and fade out are
            // both heard, the older one fading the opposite way: a crossfade. (So a punched-in take, which
            // overlaps its neighbours by exactly its fades, plays as it always did.)
            {
                std::vector<ClipPlan> heard;

                for (size_t i = 0; i < plan.clips.size(); ++i)
                {
                    std::vector<ClipPlan> pieces { plan.clips[i] };

                    for (size_t j = i + 1; j < plan.clips.size(); ++j)
                    {
                        const auto& top = plan.clips[j];

                        // (a stretch moved here from another part plays with what lies beneath it, and is not cut away
                        //  by what is laid over it: nor are two clips of different files on a part's track, so songs
                        //  moved before `adds` was written play as they should)
                        if (top.adds || plan.clips[i].adds || (partTrack && top.source != plan.clips[i].source))
                            continue;

                        const auto coreFrom = top.start + top.fadeIn, coreTo = top.end - top.fadeOut;
                        std::vector<ClipPlan> left;

                        for (const auto& piece : pieces)
                        {
                            if (coreTo <= coreFrom || piece.end <= coreFrom || piece.start >= coreTo)
                            {
                                left.push_back (piece);
                                continue;
                            }

                            if (piece.start < coreFrom)
                            {
                                auto before = piece;
                                before.end = coreFrom;
                                before.fadeIn = jmin (piece.fadeIn, before.end - before.start);
                                before.fadeOut = jmin (top.fadeIn, before.end - before.start);
                                left.push_back (before);
                            }

                            if (piece.end > coreTo)
                            {
                                auto after = piece;
                                after.start = coreTo;
                                after.fileStart = piece.fileStart + (coreTo - piece.start);
                                after.fadeIn = jmin (top.fadeOut, after.end - after.start);
                                after.fadeOut = jmin (piece.fadeOut, after.end - after.start);
                                left.push_back (after);
                            }
                        }

                        pieces.swap (left);
                    }

                    heard.insert (heard.end(), pieces.begin(), pieces.end());
                }

                plan.clips.swap (heard);
            }

            std::sort (plan.clips.begin(), plan.clips.end(), [] (const ClipPlan& a, const ClipPlan& b) { return a.start < b.start; });
            std::sort (plan.spans.begin(), plan.spans.end());

            // At the same moment: note-offs, then controllers and the rest, then note-ons (so a re-struck note sounds).
            const auto rank = [] (const MidiEvent& e) { return (e.bytes[0] & 0xf0) == 0x80 ? 0 : (e.bytes[0] & 0xf0) == 0x90 ? 2 : 1; };
            std::stable_sort (plan.events.begin(), plan.events.end(),
                              [&rank] (const MidiEvent& a, const MidiEvent& b) { return a.t != b.t ? a.t < b.t : rank (a) < rank (b); });

            snap->tracks.push_back (std::move (plan));
        }

        // Which MIDI tracks have the notes they had (Timeline.h, notesMark): a member's feed ends the notes its plugin
        // is holding only for a snapshot that changed them, so a level moved while a chord is held does not cut it.
        const auto before = timeline.snapshot();
        markNotes (*snap, before.get());
        pushMeteredInputs();

        // An input being heard is not switched from one set of effects to another under the player's hands: it is
        // faded out, the snapshot handed over, and faded in (plan 8.4). Nothing of a plugin's own runs in between.
        const auto held = ! inputsHeldByCaller && changesHeardChain (before.get(), *snap) && holdInputs();
        timeline.setSnapshot (snap);
        letInputsGo (held);
        anyInputHeard = heardNow;
        tapDelays.swap (tapDelaysNow);   // (those no track uses any more go when the snapshots that hold them have gone)
        tappedSnapshot = snap->hasParts;
        pushSongParts();                 // (after the snapshot: the engine's gains for the part channels follow within a block of it)
    }

    //==========================================================================
    // TRANSPORT
    void halt()   // stops the timeline (not a recording: see finishRecording)
    {
        timeline.stop();
        playing = false;
        engine.transport.playing.store (false);

        if (std::exchange (heldForBand, false))   // a project opened while the band played now takes its place properly
        {
            agreeOnTempo (true);
            timeline.go ({});
            playBegan = 0;
            triggerAsyncUpdate();
        }
    }

    bool deviceRunning() const
    {
        auto* device = engine.deviceManager.getCurrentAudioDevice();
        return device != nullptr && device->isPlaying();
    }

    void play()
    {
        if (playing || exporting != nullptr)
            return;

        if (! deviceRunning())   // nothing would move: say so rather than look as if it were playing
        {
            tell ("The audio device is not running.");
            return;
        }

        handleUpdateNowIfNeeded();
        takeBeganAt = -1;
        playBegan = timeline.position();
        timeline.setHome (playBegan);

        Timeline::Start start;
        start.pos = playBegan;
        start.play = true;
        timeline.go (start);

        playing = true;
        blocksSeen = timeline.blocksMade.load();
        blocksSeenAt = Time::getMillisecondCounter();
        engine.transport.playing.store (true);
        owner.sendChangeMessage();
        engine.sendChangeMessage();
    }

    void stop()
    {
        endAudition();   // (a take heard alone ends at Stop)

        if (recording != nullptr || playing)
        {
            halt();
            finishRecording();   // (a take being recorded: the playhead goes back where it began, see playheadBackTo)

            // A take that ended earlier in this playing (a punch that had run its course) and left it going:
            // this is the Stop that ends it.
            if (const auto began = std::exchange (takeBeganAt, (int64) -1); began >= 0)
                locate (began);
        }
        else
        {
            locate (playBegan);   // the second stop: back to where play began
        }

        owner.sendChangeMessage();
        engine.sendChangeMessage();
    }

    void locate (int64 pos)
    {
        if (recording != nullptr || exporting != nullptr)
            return;

        takeBeganAt = -1;   // (the playhead was put somewhere by hand: Stop leaves it where it stops)
        Timeline::Start start;
        start.pos = jmax ((int64) 0, pos);
        timeline.go (start);

        if (! playing)
            timeline.setHome (start.pos);

        owner.sendChangeMessage();
    }

    //==========================================================================
    // TRACKS
    Array<ValueTree> tracksOf (const String& uid) const
    {
        Array<ValueTree> found;

        if (uid.isNotEmpty())
            for (const auto& track : project.tree)
                if (track.hasType (ids::TRACK) && textOf (track, ids::member) == uid)
                    found.add (track);

        return found;
    }

    /** A member's track of one sort, either the one in the band's folder or the one outside it. The two are
        kept apart: what the band records together lives in the folder, and a track added in the Studio (an
        overdub) never goes in there.
    */
    ValueTree memberTrack (const String& uid, const String& kind, const String& source, bool inBandFolder)
    {
        const auto folderId = (int) intOf (bandFolder (false), ids::id);

        for (const auto& track : project.tracksFor (uid, kind, source))
            if ((folderId != 0 && (int) intOf (track, ids::parent) == folderId) == inBandFolder)
                return track;

        return {};
    }

    /** A player's Main mix level and pan, as a track takes them (docs/stage4-plan.md 1.1, K1): the level and the
        STORED pan, never the centre the engine uses while the Main mix plays from one output or the amp is doubled.
        The bottom of the Main mix's fader is silence there (Engine::mainSides: -60 dB and under), so it is the
        track's silence too (the project keeps it at its own lowest level).
        Message thread only (reads Member).
    */
    static double mainLevelOf (const Member& m)   { return m.gainDb <= -60.0f ? -1000.0 : (double) m.gainDb; }
    static double mainPanOf (const Member& m)     { return (double) m.pan; }

    /** Makes a member's two tracks where they are missing. The wet track is made at the player's Main mix level and
        pan as they are now, which are its own from then on (K1); the second, dry or MIDI, at 0 dB and the centre
        (K2: the dry track is the plain input; a MIDI track's level is not used, it plays through the player's
        own volume stage and so goes on following the Main mix).
    */
    Array<ValueTree> tracksFor (int memberId, bool forBand = false)
    {
        auto* m = engine.find (memberId);

        if (m == nullptr)
            return {};

        const auto playsMidi = m->type == InstrumentType::drums || m->type == InstrumentType::keys || m->isInstrumentPlugin();
        auto* holder = m->ownerId != 0 ? engine.find (m->ownerId) : m;
        const auto name = (holder != nullptr ? holder->name : m->name) + " - " + engine.instrumentName (*m);
        // (a player's tracks are named by the instrument alone, in the band's folder or not: the header's kind line says
        //  the player, "Yash · wet", and the mixer's plate adds "· Yash" where two names are the same. The undo step
        //  keeps the player's name. Files, the journal and recovery go by the player's uid and the file, never this.)
        const auto trackName = engine.instrumentName (*m);

        auto wet = memberTrack (m->uid, "audio", "wet", forBand);
        auto second = playsMidi ? memberTrack (m->uid, "midi", {}, forBand) : memberTrack (m->uid, "audio", "dry", forBand);

        if (! (wet.isValid() && second.isValid()))
        {
            if (! preparingBand)
                project.beginEdit ("Add tracks for " + name);

            if (! wet.isValid())
            {
                wet = project.addTrack (trackName, "audio", m->uid, "wet");
                project.takeLevel (wet, mainLevelOf (*m), mainPanOf (*m));
            }

            if (! second.isValid())
            {
                // The second track plays through the member's plugin in place of them. It starts muted, so that
                // what was recorded is heard once (the wet track) and the member can still play along.
                second = playsMidi ? project.addTrack (trackName + " (MIDI)", "midi", m->uid, {})
                                   : project.addTrack (trackName + " (dry)", "audio", m->uid, "dry");
                project.set (second, ids::mute, true);
            }
        }

        return { wet, second };   // (for the band, the caller puts them in the band's folder)
    }

    void armMember (int memberId, bool armed, bool inBandFolder = false)
    {
        auto* m = engine.find (memberId);

        if (m == nullptr || recording != nullptr)
            return;

        // (Who is armed is a state of the session, like the playhead: it is not an edit and is never undone.)
        // Arming is for the tracks outside the band's folder, which are made if there are none; the ones in
        // the folder are armed only when asked for by one of them (its own arm button), and are never made here.
        Array<ValueTree> wanted;

        if (! armed)
            wanted = tracksOf (m->uid);
        else if (! inBandFolder)
            wanted = tracksFor (memberId);
        else
            for (const auto& track : tracksOf (m->uid))
                if (track.getParent().isValid() && project.folderOf (track) == bandFolder (false))
                    wanted.add (track);

        if (armed && ! inBandFolder)   // (their separate-output tracks outside the band's folder are recorded with them)
            for (const auto& track : project.outputTracksFor (m->uid))
                if (const auto band = bandFolder (false); ! (band.isValid() && project.folderOf (track) == band))
                    wanted.add (track);

        for (const auto& track : wanted)
            setArmed (track, armed);
    }

    //==========================================================================
    // SEPARATE OUTPUTS (a drum plugin with an output for each drum: see OutputTap in Engine.h)
    /** The output pairs (from 0) of a member's plugin that have carried any sound since it was loaded. */
    Array<int> outputsInUse (const Member& m) const
    {
        Array<int> used;

        if (auto* tap = m.outputTap())
            for (int pair = 0; pair < m.outputPairs(); ++pair)
                if (tap->loudest[pair].load (std::memory_order_relaxed) > 1.0e-5f)
                    used.add (pair);

        return used;
    }

    /** Makes a track for each of these output pairs of the member whose track this is, just under it and in the
        same folder (so in the band's folder they are recorded with the band, and outside it with the member).
        A pair that already has a track there is left alone. Returns how many were made.
    */
    int addOutputTracks (const ValueTree& beside, const Array<int>& pairs)
    {
        auto* m = memberWithUid (textOf (beside, ids::member));

        if (m == nullptr || recording != nullptr || m->outputPairs() < 2 || pairs.isEmpty())
            return 0;

        const auto folder = project.folderOf (beside);
        std::set<int> there;

        for (const auto& track : project.outputTracksFor (m->uid))
            if (project.folderOf (track) == folder)
                there.insert (project.pluginOutOf (track));

        auto* holder = m->ownerId != 0 ? engine.find (m->ownerId) : m;
        const auto base = engine.instrumentName (*m);   // (the instrument alone, as the player's other tracks)
        auto made = 0;
        auto at = project.tree.indexOf (beside) + 1;

        for (const auto pair : pairs)
        {
            if (pair < 0 || pair >= m->outputPairs() || there.count (pair + 1) != 0)
                continue;

            if (made == 0)
                project.beginEdit ("Add separate outputs");

            auto track = project.addOutputTrack (base + " " + m->outputName (pair), m->uid, pair + 1, at);

            if (! track.isValid())
                continue;

            project.takeLevel (track, mainLevelOf (*m), mainPanOf (*m));   // (K1, as the member's wet track)

            if (project.folderOf (track) != folder)
                project.setParent (track, folder);

            setArmed (track, flagOf (beside, ids::armed));
            at = project.tree.indexOf (track) + 1;
            there.insert (pair + 1);
            ++made;
        }

        return made;
    }

    //==========================================================================
    // RECORDING
    struct Take
    {
        int trackId = 0, memberId = 0;
        int pluginOut = 0;                     // an output pair of the member's plugin (from 1), or 0: their whole sound
        bool ownInput = false;                 // a track of no one: its own interface input, on these StudioMix channels (inR -1: one channel)
        int inL = -1, inR = -1;
        TrackPlan::Kind kind = TrackPlan::Kind::wet;
        int64 shift = 0;                       // how many samples (see LATENCY) the file runs ahead of the timeline
        double mainDb = 0.0, mainPan = 0.0;    // wet (and an output pair): the player's Main mix level and pan when the take began (see takeLevelFor)
        bool doubled = false;                  // wet (the whole sound) only: the player's Doubler was on at the start, or when asked since (see doubledNow)
        File file;
        std::unique_ptr<CaptureSink> sink;
        std::unique_ptr<MidiSink> midi;
        std::unique_ptr<AudioFormatWriter> writer;
        std::vector<MidiSink::Event> events;
        std::atomic<int64> written { 0 };
        std::atomic<bool> failed { false };
        int64 onDisk = 0;                      // samples the file really holds, once it is closed
        int64 padded = 0;                      // silence written where the queue overflowed, so the take keeps its length
        String trackName, trackKind, trackSource, memberUid;   // enough to make the track again, should it be gone when a crash is recovered from
        std::shared_ptr<TrackState> meter;

        // MIDI is kept in memory until the take ends; a copy goes to a small file as it arrives, so that a
        // take cut short by a crash can be put back like the audio.
        File midiFile;
        std::unique_ptr<FileOutputStream> midiOut;
        size_t midiWritten = 0;

        // A picture of the take as it grows, for the screen: the lowest and highest sample of every
        // `samplesPerPeak`, counted from the take's first sample on the timeline (after `shift`).
        static constexpr int samplesPerPeak = 512;
        CriticalSection peakLock;
        std::vector<float> minima, maxima;
        float low = 0.0f, high = 0.0f;
        int inPeak = 0;
        int64 seen = 0;

        void addToPicture (const AudioBuffer<float>& buffer, int count)
        {
            for (int i = 0; i < count; ++i, ++seen)
            {
                if (seen < shift)
                    continue;

                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                {
                    const auto v = buffer.getSample (ch, i);
                    low = jmin (low, v);
                    high = jmax (high, v);
                }

                if (++inPeak == samplesPerPeak)
                {
                    const ScopedLock guard (peakLock);
                    minima.push_back (low);
                    maxima.push_back (high);
                    low = high = 0.0f;
                    inPeak = 0;
                }
            }
        }
    };

    /** One pass of recording: the takes, and the thread that writes their audio to disk as it arrives. */
    struct Recording final : private Thread
    {
        Recording() : Thread ("Live Room studio recorder") {}
        ~Recording() override   { finish(); }

        void begin()            { startThread(); }

        void finish()           // writes whatever is still queued and closes the files
        {
            if (isThreadRunning())
            {
                signalThreadShouldExit();
                notify();
                stopThread (10000);
            }

            drain();

            for (auto* take : takes)
            {
                // Samples the queue had no room for are made up with silence, so the take keeps its length and
                // everything after the gap stays where it belongs. (Gaps in the middle were filled as they happened.)
                if (take->sink != nullptr && take->writer != nullptr && ! take->failed.load())
                    for (auto owed = take->sink->takeOwed(); owed > 0;)
                    {
                        const auto count = (int) jmin ((int64) 1 << 16, owed);
                        buffer.setSize (take->sink->channels, count, false, true, true);
                        buffer.clear();

                        if (! take->writer->writeFromAudioSampleBuffer (buffer, 0, count))
                            break;

                        take->written += count;
                        owed -= count;
                    }

                take->writer.reset();
                take->midiOut.reset();
            }
        }

        void drain()
        {
            for (auto* take : takes)
            {
                if (take->midi != nullptr)
                {
                    take->midi->pull (take->events);

                    if (take->midiOut != nullptr && take->midiWritten < take->events.size())
                    {
                        for (; take->midiWritten < take->events.size(); ++take->midiWritten)
                        {
                            const auto& e = take->events[take->midiWritten];
                            *take->midiOut << String (e.at) << " " << (int) e.bytes[0] << " " << (int) e.bytes[1] << " " << (int) e.bytes[2] << "\n";
                        }

                        take->midiOut->flush();
                    }

                    if (take->meter != nullptr)
                        take->meter->peak.store (jmax (take->meter->peak.load(), take->midi->peak.exchange (0.0f)));
                }

                if (take->sink == nullptr)
                    continue;

                if (take->meter != nullptr)   // an armed track's meter shows what is coming in
                    take->meter->peak.store (jmax (take->meter->peak.load(), take->sink->peak.exchange (0.0f)));

                while (take->sink->ready() > 0)
                {
                    const auto count = take->sink->pull (buffer);

                    if (count <= 0)
                        break;

                    if (take->writer != nullptr && ! take->failed.load())
                    {
                        if (take->writer->writeFromAudioSampleBuffer (buffer, 0, count))
                        {
                            take->written += count;
                            take->addToPicture (buffer, count);
                        }
                        else
                        {
                            // (a full disk, most likely.) Nothing more is written; the recording is ended from
                            // the message thread, and the clip is laid from what the file really holds.
                            take->failed.store (true);
                            diskFailed.store (true);
                        }
                    }
                }
            }
        }

        void run() override
        {
            auto sinceFlush = 0;

            while (! threadShouldExit())
            {
                drain();

                // Every couple of seconds the files are made whole on disk, so that if the app is killed in
                // the middle of a take, everything up to that moment can still be read.
                if (++sinceFlush >= 100)
                {
                    sinceFlush = 0;

                    for (auto* take : takes)
                        if (take->writer != nullptr && ! take->failed.load() && ! take->writer->flush())
                        {
                            take->failed.store (true);
                            diskFailed.store (true);
                        }
                }

                wait (20);
            }
        }

        OwnedArray<Take> takes;
        AudioBuffer<float> buffer;
        std::atomic<bool> diskFailed { false };
        bool punched = false;
        int64 heardFrom = 0, heardTo = 0;      // punch: the stretch asked for (the files run a crossfade's length either side)
        int64 handles = 0;
        int64 plannedStart = 0, longestShift = 0;
        uint32 serialAtStart = 0;
        bool journalHasStart = false;
        double sampleRate = 48000.0;
        bool band = false;                     // a take of the whole band (recordBand): it becomes a BANDTAKE
        std::map<int, bool> armedBefore;       // ...and who was armed before it, to put back
        std::vector<Project::LeftOut> leftOut; // ...and who of the band it left out, and why (the take's LEFTOUT)
        int64 rolledFrom = 0;                  // where the timeline started rolling for this take: the playhead goes back there when it stops
        int redoDepth = 0;                     // how much could be redone when it began (see finishRecording)
        int prepared = 0;                      // ...and how many changes recordBand made getting the tracks ready
    };

    /** Whether a take about to be laid on this wet track (or an output pair's) gives the track the player's Main
        mix level and pan as they were when the take began (docs/stage4-plan.md 1.1, K3). Asked BEFORE the clip is
        laid; the level is then taken with Project::takeLevel inside the take's own undo step, so undoing the take
        puts the level back.
          - A track made for this take (its own had gone) is made at them, like any new wet track.
          - Otherwise only while the Studio has not changed the track's level or pan since it last took them
            (Project::levelUntouched), and, for anything but a band take, only if the track held no clip before:
            an overdub or a punch never moves the level of what is already on the track.
        A track whose level or pan was changed in the Studio is the Studio's and is never moved by a take; so is a
        track from before levels were taken (it has no recordedDb).
    */
    bool takeLevelFor (const ValueTree& track, bool madeForThisTake, bool bandTake) const
    {
        if (madeForThisTake)
            return true;

        if (! project.levelUntouched (track))
            return false;

        return bandTake || ! track.getChildWithName (ids::CLIP).isValid();
    }

    /** A take that was doubled (docs/stage4-plan.md 1.4): Engine::isDoubled is asked at the start of a take, each
        time the journal is written, and at its stop; on at any of them, the wet clip laid for that player is marked.
        Only the wet take of the player's whole sound: dry, MIDI and output pairs never are. Message thread only. */
    void noteDoubled (Take& take) const
    {
        if (take.kind == TrackPlan::Kind::wet && take.pluginOut == 0)
            if (auto* m = engine.find (take.memberId))
                take.doubled = take.doubled || engine.isDoubled (*m);
    }

    File journalFile() const   { return project.folder().getChildFile ("recording.xml"); }

    /** Notes what is being recorded and where it belongs, so it can be put on the timeline if the app dies. */
    void writeJournal (int64 start) const
    {
        if (recording == nullptr || project.folder() == File())
            return;

        XmlElement journal ("Recording");
        journal.setAttribute ("start", String (start));
        journal.setAttribute ("band", recording->band);

        for (auto* take : recording->takes)
        {
            noteDoubled (*take);
            auto* e = journal.createNewChildElement ("Take");
            e->setAttribute ("track", take->trackId);
            e->setAttribute ("shift", String (take->shift));
            e->setAttribute ("name", take->trackName);
            e->setAttribute ("kind", take->trackKind);
            e->setAttribute ("source", take->trackSource);
            e->setAttribute ("member", take->memberUid);

            if (take->ownInput)   // (a track of no one made again after a crash comes back on its socket, unarmed)
                if (const auto track = project.trackWithId (take->trackId); project.inputOf (track) >= 0)
                {
                    e->setAttribute ("input", project.inputOf (track));
                    e->setAttribute ("inputRight", project.inputRightOf (track));
                }

            if (take->kind == TrackPlan::Kind::wet)   // (what takeLevelFor needs if this take is put back after a crash)
            {
                e->setAttribute ("mainDb", take->mainDb);
                e->setAttribute ("mainPan", take->mainPan);

                if (take->doubled)
                    e->setAttribute ("doubled", 1);
            }

            if (take->sink != nullptr)   e->setAttribute ("file", take->file.getFileName());
            else                         e->setAttribute ("midi", take->midiFile.getFileName());
        }

        for (const auto& out : recording->leftOut)
        {
            auto* e = journal.createNewChildElement ("LeftOut");
            e->setAttribute ("member", out.member);
            e->setAttribute ("name", out.name);
            e->setAttribute ("why", out.why);
        }

        journal.writeTo (journalFile());
    }

    /** The journal and the MIDI files beside it have done their work once their takes are on the timeline AND
        the project holding them is safely on disk. Until then they stay, so nothing can be lost in between.
    */
    void removeFinishedJournal()
    {
        if (! std::exchange (journalDone, false))
            return;

        if (const auto journal = parseXML (journalFile()))
            for (auto* e : journal->getChildWithTagNameIterator ("Take"))
                if (const auto name = e->getStringAttribute ("midi"); name.isNotEmpty())
                    project.folder().getChildFile (name).deleteFile();

        journalFile().deleteFile();
    }

    /** A journal left behind means the app stopped in the middle of a recording: what reached the disk goes on
        its tracks. How much there is of each file is taken from the file's size, not from its header, which
        is only brought up to date every couple of seconds.
    */
    void recover()
    {
        const auto journal = parseXML (journalFile());

        if (journal == nullptr)
            return;

        const auto start = journal->getStringAttribute ("start").getLargeIntValue();
        const auto band = journal->getBoolAttribute ("band");
        project.beginEdit ("Recovered recording");
        auto end = start;
        const ScopedValueSetter<bool> asBand (layingBand, band);
        const ScopedValueSetter<bool> preparing (preparingBand, true);   // (all one edit)
        laidForBand.clear();
        StringArray ownTakes;   // tracks of no one whose take was put back, unarmed: said once it is saved

        // The take's track, made again if it isn't in the project (it was added after the project was last saved).
        const auto trackOf = [this] (const XmlElement& e, bool& madeAgain)
        {
            auto track = project.trackWithId (e.getIntAttribute ("track"));
            madeAgain = false;

            if (! track.isValid() && e.hasAttribute ("kind"))
            {
                if (e.getStringAttribute ("member").isNotEmpty())   // (a track of no one is itself or made again: never another track of no one)
                    track = memberTrack (e.getStringAttribute ("member"), e.getStringAttribute ("kind"), e.getStringAttribute ("source"), layingBand);

                if (! track.isValid())
                {
                    track = project.addTrack (e.getStringAttribute ("name"), e.getStringAttribute ("kind"),
                                              e.getStringAttribute ("member"), e.getStringAttribute ("source"));
                    madeAgain = track.isValid();

                    if (madeAgain && e.hasAttribute ("input") && project.takesInput (track))
                        project.setInput (track, e.getIntAttribute ("input"), e.getIntAttribute ("inputRight", -1));
                }
            }

            if (track.isValid() && layingBand)   // a band take's tracks belong in the band's folder
                project.setParent (track, bandFolder (true));

            return track;
        };

        for (auto* e : journal->getChildWithTagNameIterator ("Take"))
        {
            const auto name = e->getStringAttribute ("file");

            if (name.isEmpty())
                continue;

            const auto file = project.mediaFile (name);
            const auto shift = e->getStringAttribute ("shift").getLargeIntValue();
            const auto frames = wavFramesOnDisk (file, true);

            if (frames <= 0)   // killed before a sample was written (during a count-in, say): nothing to keep
            {
                if (file.existsAsFile() && file.getSize() < 4096)
                    file.deleteFile();

                continue;
            }

            auto madeAgain = false;

            if (const auto track = trackOf (*e, madeAgain); track.isValid() && frames > shift)
            {
                // (the player's level and pan as the journal has them from the take's start: the same the take
                //  would have given its track had it ended in good order. A journal from before they were kept has none.)
                const auto takesLevel = e->hasAttribute ("mainDb") && takeLevelFor (track, madeAgain, band);
                const auto length = frames - shift;
                end = jmax (end, start + length);
                const auto laid = layTake (track, start, start + length, start, start + length, 0,
                                           [&] { return project.addAudioClip (track, name, start, length, shift); });

                if (laid.isValid() && takesLevel)
                    project.takeLevel (track, e->getDoubleAttribute ("mainDb"), e->getDoubleAttribute ("mainPan"));

                if (laid.isValid() && e->getBoolAttribute ("doubled"))
                    project.markDoubled (laid);

                if (laid.isValid() && ! band && project.takesInput (track) && ! flagOf (track, ids::armed))
                    ownTakes.addIfNotAlreadyThere (textOf (track, ids::name));
            }
        }

        for (auto* e : journal->getChildWithTagNameIterator ("Take"))   // then the MIDI, as long as the audio beside it
        {
            const auto file = project.folder().getChildFile (e->getStringAttribute ("midi"));

            if (e->getStringAttribute ("midi").isEmpty() || ! file.existsAsFile())
                continue;

            const auto shift = e->getStringAttribute ("shift").getLargeIntValue();
            std::vector<MidiSink::Event> events;

            for (const auto& line : StringArray::fromLines (file.loadFileAsString()))
            {
                const auto parts = StringArray::fromTokens (line, " ", "");

                if (parts.size() == 4)
                    events.push_back ({ parts[0].getLargeIntValue(), { (uint8) parts[1].getIntValue(), (uint8) parts[2].getIntValue(), (uint8) parts[3].getIntValue() } });
            }

            if (events.empty())
                continue;

            auto madeAgain = false;

            if (const auto track = trackOf (*e, madeAgain); track.isValid())
            {
                const auto to = jmax (end, start + events.back().at - shift + (int64) (project.sampleRate() * 0.5));
                layMidi (track, start, to, start, to, events, shift);
            }
        }

        if (band)
        {
            std::vector<Project::LeftOut> leftOut;

            for (auto* e : journal->getChildWithTagNameIterator ("LeftOut"))
                leftOut.push_back ({ e->getStringAttribute ("member"), e->getStringAttribute ("name"), e->getStringAttribute ("why") });

            finishBandTake (start, leftOut);

            for (auto track : project.tree)   // (nobody is left armed by a pass that never finished)
                if (track.hasType (ids::TRACK) && flagOf (track, ids::armed))
                    setArmed (track, false);
        }

        journalDone = true;
        saveNow();   // (the journal and its MIDI files go only once this has succeeded)

        if (ownTakes.size() == 1)
            tell ("Your take on " + ownTakes[0] + " was saved when Live Room closed unexpectedly. Turn its record button on to go again.");
        else if (ownTakes.size() > 1)
            tell ("Your takes on " + ownTakes.joinIntoString (", ") + " were saved when Live Room closed unexpectedly. Turn their record buttons on to go again.");
    }

    //==========================================================================
    // THE WHOLE BAND IN ONE GO
    static constexpr const char* bandFolderName = "Full band takes";
    static constexpr const char* bandFolderNameBefore = "Full Band Live Takes";   // (its name until stage 4: still found)
    static constexpr const char* bandEditName = "Record take";   // (a band take is a take: the words are the button's)

    ValueTree bandFolder (bool createIfMissing)
    {
        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK) && textOf (track, ids::kind) == "folder"
                  && (textOf (track, ids::name) == bandFolderName || textOf (track, ids::name) == bandFolderNameBefore))
                return track;

        if (! createIfMissing)
            return {};

        if (! preparingBand)
            project.beginEdit ("Add the band's folder");

        auto folder = project.addFolder (bandFolderName, 0);
        project.set (folder, ids::open, false);
        return folder;
    }

    /** What an instrument has not been given that it cannot be heard without: the one fact behind who a band
        take records (playsInBandTake) and the words for why not (notChosen).
        An instrument played over MIDI (an instrument plugin: a drum kit, a keyboard) needs a MIDI device chosen,
        Member::midiInput; its input is not heard (Engine::rewire). Everything else (a microphone, an audio
        source, a guitar through its amp or effect plugin) comes in through an input, Member::inputChannel.
    */
    enum class Missing { nothing, input, midiDevice };

    static Missing missing (const Member& m)
    {
        if (m.isInstrumentPlugin())
            return m.midiInput.isEmpty() ? Missing::midiDevice : Missing::nothing;

        return m.inputChannel < 0 ? Missing::input : Missing::nothing;
    }

    /** The one rule for who a band take records: an instrument that would be heard if the band played now:
        in use (not on standby) and given what plays it.
        An instrument played over MIDI with no MIDI device chosen is played by nothing, and an instrument that
        comes in through an input with no input chosen has nothing coming in, plugin or not (an amp with no
        guitar): both are left out rather than recorded as silence. The one that is still heard is a drum kit
        playing its module's own sound, which comes in through its input pair (Member::hearsModule): that one
        is recorded.
        A device that is chosen but not connected now keeps its place in the take: it plays again as soon as it is back.
        Message thread only (reads Member).
    */
    static bool playsInBandTake (const Member& m)
    {
        return ! m.standby && (missing (m) == Missing::nothing || m.hearsModule());
    }

    /** Studio::notChosen: the only place these words are written. */
    static String notChosen (const Member& m)
    {
        switch (missing (m))
        {
            case Missing::input:        return "No input chosen";
            case Missing::midiDevice:   return m.type == InstrumentType::drums ? "Electronic kit not chosen"
                                             : m.type == InstrumentType::keys ? "Keyboard not chosen" : "No MIDI device chosen";
            case Missing::nothing:      break;
        }

        return {};
    }

    /** Everyone who would be heard if the band played now: each instrument in use and each microphone. */
    Array<Member*> bandToRecord() const
    {
        Array<Member*> band;

        for (auto* m : engine.members)
            if (playsInBandTake (*m))
                band.add (m);

        return band;
    }

    /** Why Record take has nobody to record. A band with no instruments at all is empty; otherwise each live
        instrument left out is named with its reason, notChosen, as on the Stage (its row says "<reason>: not
        being recorded"): "Nothing can be recorded yet: Mason's drums (electronic kit not chosen), Yash's electric (no input chosen)."
    */
    String nothingToRecord() const
    {
        StringArray who;
        auto anyInstrument = false;

        for (auto* m : engine.members)
        {
            anyInstrument = true;

            if (m->standby || playsInBandTake (*m))
                continue;

            const auto why = notChosen (*m);   // (never empty here: playsInBandTake leaves out only what is missing something)
            who.add (whose (*m) + " (" + why.toLowerCase() + ")");
        }

        if (! anyInstrument)
            return "There is nobody in the band to record.";

        return who.isEmpty() ? String ("Nothing can be recorded yet: every instrument is on standby.")
                             : "Nothing can be recorded yet: " + who.joinIntoString (", ") + ".";
    }

    bool wouldRecordInBandTake (const String& uid) const
    {
        auto* m = memberWithUid (uid);
        return m != nullptr && playsInBandTake (*m);
    }

    /** True while a take is being made (count-in included) and one of its tracks belongs to this member. */
    bool isRecordingMember (const String& uid) const
    {
        if (recording == nullptr || uid.isEmpty())
            return false;

        for (auto* take : recording->takes)
            if (take->memberUid == uid)
                return true;

        return false;
    }

    static void setArmed (const ValueTree& track, bool armed)   { ValueTree (track).setProperty (ids::armed, armed, nullptr); }

    /** Room on the disk for a recording that writes this many bytes a second: half a minute of it, over and
        above what is always kept free. Tells the user if there isn't, or if there isn't much.
    */
    bool roomToRecord (int64 perSecond)
    {
        bytesPerSecond = perSecond;
        const auto free = project.mediaFolder().getBytesFreeOnVolume();

        if (free < headroomBytes() + 30 * perSecond)
        {
            tell ("There is not enough room on the disk to record (" + File::descriptionOfSizeInBytes (free) + " free). Nothing was recorded.");
            return false;
        }

        if (perSecond > 0 && (free - headroomBytes()) / perSecond < 600)
            tell ("The disk is nearly full: room for about " + String (jmax ((int64) 1, (free - headroomBytes()) / perSecond / 60)) + " minutes of this recording.");

        return true;
    }

    /** The folder and tracks recordBand made for a pass are still the open, untouched edit at the top of the
        undo history (nobody has undone it or begun another edit since).
    */
    bool preparationStillOpen (int actions)
    {
        return actions > 0 && project.undo.getCurrentTransactionName() == bandEditName
            && project.undo.getNumActionsInCurrentTransaction() == actions;
    }

    bool recordBand()
    {
        if (busy())
        {
            tell (recording != nullptr ? "Already recording." : "An export is running.");
            return false;
        }

        if (! deviceRunning() || ! rateMatches())
        {
            tell (deviceRunning() ? rateMessage() : String ("The audio device is not running."));
            return false;
        }

        const auto band = bandToRecord();

        if (band.isEmpty())
        {
            tell (nothingToRecord());
            return false;
        }

        // From the top, whatever was going on: a transport that is running is stopped first.
        if (playing || heldForBand || timeline.isRolling())
        {
            halt();

            for (int i = 0; i < 400 && timeline.isBusy(); ++i)
                Thread::sleep (1);
        }

        handleUpdateNowIfNeeded();

        // Everything that could refuse the recording is settled BEFORE anything is made for it, so a refusal
        // leaves the project exactly as it was: somewhere to put the files, the project safely saved, room on the disk.
        if (! giveProjectAHome())
        {
            tell ("Couldn't make a folder for the project in " + projectsFolder().getFullPathName());
            return false;
        }

        if (project.isDirty() && ! saveNow())
            return false;

        auto perSecond = (int64) 0;

        for (auto* m : band)
            perSecond += (int64) (deviceRate() * 3.0 * (m->isInstrumentPlugin() || m->type == InstrumentType::drums || m->type == InstrumentType::keys ? 2.0 : 3.0));

        if (! roomToRecord (perSecond))
            return false;

        // The folder and the members' tracks, where they are new. This is an edit: it stays open (and the take
        // joins it when the recording stops, as one undo step) unless something else is done to the project
        // meanwhile, in which case the take becomes a step of its own. Nothing else is left open.
        std::map<int, bool> armedBefore;

        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK) && textOf (track, ids::kind) != "folder")
                armedBefore[(int) intOf (track, ids::id)] = flagOf (track, ids::armed);

        project.beginEdit (bandEditName);
        auto prepared = 0;
        armedBeforeBandPass = armedBefore;   // (a track of no one that was armed goes on hearing its input through the pass: inputHeard)
        bandPassArming = true;

        {
            const ScopedValueSetter<bool> preparing (preparingBand, true);
            const auto folder = bandFolder (true);

            for (auto* m : band)
                for (const auto& track : tracksFor (m->id, true))
                    project.setParent (track, folder);

            prepared = project.undo.getNumActionsInCurrentTransaction();

            // The tracks of everyone being recorded are armed for the pass, and nothing else is: not a track
            // outside the folder (an overdub or a backing track plays, and is not recorded), nor the folder
            // track of an instrument that is on standby. Arming is not an edit: it is put back, without undo,
            // when the pass ends. (Nothing recorded earlier in the folder is heard during the pass, armed or
            // not: the engine sees to that.)
            const auto folderId = (int) intOf (folder, ids::id);

            for (const auto& track : project.tree)
                if (track.hasType (ids::TRACK) && textOf (track, ids::kind) != "folder")
                    setArmed (track, (int) intOf (track, ids::parent) == folderId && band.contains (memberWithUid (textOf (track, ids::member))));
        }

        timeline.bandPass.store (true);
        record (true);

        if (recording == nullptr)   // it could not start after all (the user has been told why): as it was
        {
            timeline.bandPass.store (false);
            restoreArming (armedBefore);

            if (preparationStillOpen (prepared))
                project.undo.undo();

            return false;
        }

        recording->armedBefore = armedBefore;
        recording->prepared = prepared;

        // Who this take leaves out and why, as Record take said it before it began: kept with the take, so a row
        // with nothing in it can say "Not in Take 3: no input was chosen" for as long as the song is kept.
        for (auto* m : engine.members)
            if (! m->standby && ! playsInBandTake (*m))
                recording->leftOut.push_back ({ m->uid, whose (*m), notChosen (*m) });

        writeJournal (recording->plannedStart);   // (again, with them)
        return true;
    }

    /** Who record() records: every armed track that can be recorded (canRecord): a player's while they are in the
        room, a track of no one while the interface has its input (never in a band take, which is the band's).
        The one rule, for record() itself and for what the Studio's Record take says it will record (recordTarget).
        Message thread only.
    */
    Array<ValueTree> armedToRecord (bool isBand) const
    {
        Array<ValueTree> armed;
        const auto band = bandToRecord();

        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK) && flagOf (track, ids::armed))
            {
                if (auto* m = memberWithUid (textOf (track, ids::member)))
                {
                    if (! isBand || band.contains (m))   // (a band take records who is playing: not an instrument on standby)
                    {
                        // (a track for one of the plugin's outputs: only while the plugin has that output, and one track for each)
                        if (const auto pair = project.pluginOutOf (track); pair > 0)
                        {
                            auto taken = m->outputTap() == nullptr || pair > m->outputPairs();

                            for (const auto& other : armed)
                                taken = taken || (project.pluginOutOf (other) == pair && textOf (other, ids::member) == m->uid);

                            if (taken)
                                continue;
                        }

                        armed.add (track);
                    }
                }
                else if (! isBand && canRecord (track))
                {
                    armed.add (track);
                }
            }

        return armed;
    }

    //==========================================================================
    // THE STUDIO'S OWN RECORD TAKE (docs/stage4-plan.md 1.3)
    /** These tracks as the song shows them, by name and in its order: a player's dry or MIDI copy that is among
        them beside their wet track (same player, same folder) is part of that track, not one more.
    */
    StringArray namesAsShown (const Array<ValueTree>& tracks) const
    {
        const auto isWet = [this] (const ValueTree& t)
        {
            return textOf (t, ids::kind) == "audio" && textOf (t, ids::source) == "wet" && project.pluginOutOf (t) == 0 && ! project.isBus (t);
        };
        const auto isCopy = [this] (const ValueTree& t)
        {
            return project.pluginOutOf (t) == 0 && ! project.isBus (t)
                && (textOf (t, ids::kind) == "midi" || (textOf (t, ids::kind) == "audio" && textOf (t, ids::source) == "dry"));
        };

        StringArray names;

        for (const auto& track : tracks)
        {
            auto besideItsWet = false;

            if (isCopy (track) && textOf (track, ids::member).isNotEmpty())
                for (const auto& other : tracks)
                    besideItsWet = besideItsWet || (isWet (other) && textOf (other, ids::member) == textOf (track, ids::member)
                                                    && intOf (other, ids::parent) == intOf (track, ids::parent));

            if (! besideItsWet)
                names.add (textOf (track, ids::name));
        }

        return names;
    }

    /** "Mason's vocals": an instrument by its player, as it is named wherever one is left out of a take. */
    String whose (const Member& m) const
    {
        auto* holder = m.ownerId != 0 ? engine.find (m.ownerId) : &m;
        return (holder != nullptr ? holder->name : m.name) + "'s " + engine.instrumentName (m).toLowerCase();
    }

    Studio::RecordTarget recordTarget() const
    {
        Studio::RecordTarget target;
        Array<ValueTree> tracks;

        if (recording != nullptr)   // being recorded: what this take is recording
        {
            target.band = recording->band;

            if (! target.band)
                for (auto* take : recording->takes)
                    if (const auto track = project.trackWithId (take->trackId); track.isValid())
                        tracks.add (track);
        }
        else
        {
            tracks = armedToRecord (false);
            target.band = tracks.isEmpty();
        }

        if (! target.band)
            target.tracks = namesAsShown (tracks);

        // Who a band take leaves out, and why: every instrument in use that is missing what plays it. While a band
        // take is being recorded, the ones it is not recording (whatever has been chosen for them since it began:
        // `why` is what they still lack, and empty if nothing).
        const auto inThisTake = [this] (const Member& m)
        {
            for (auto* take : recording->takes)
                if (take->memberId == m.id)
                    return true;

            return false;
        };

        for (auto* m : engine.members)
            if (! m->standby && (recording != nullptr && recording->band ? ! inThisTake (*m) : ! playsInBandTake (*m)))
                target.leftOut.push_back ({ m->uid, whose (*m), notChosen (*m) });

        target.nobody = target.band && recording == nullptr && engine.members.isEmpty();
        return target;
    }

    bool recordTake()
    {
        if (busy())
        {
            tell (recording != nullptr ? "Already recording." : "An export is running.");
            return false;
        }

        if (armedToRecord (false).isEmpty())
        {
            // Nobody in the band and nothing armed: the next step, not "There is nobody in the band to record."
            // (docs/track-inputs-plan.md section 4; the words are Design/05-studio.md T1's.)
            if (engine.members.isEmpty())
            {
                // (the next step names what is there: a track that could be armed, else the first whose input is the
                //  trouble, in trackInputProblem's words; with neither, T1's words. Studio features, step 5)
                StringArray couldArm;
                ValueTree troubled;

                for (const auto& track : project.tree)
                    if (track.hasType (ids::TRACK) && textOf (track, ids::member).isEmpty() && project.takesInput (track))
                    {
                        if (canRecord (track))
                            couldArm.add (textOf (track, ids::name));
                        else if (! troubled.isValid())
                            troubled = track;
                    }

                if (couldArm.size() == 1)
                    tell ("Nothing to record yet: turn on " + couldArm[0] + "'s record button (R), or add the band on the Stage.");
                else if (couldArm.size() > 1)
                    tell ("Nothing to record yet: turn on a track's record button (R), or add the band on the Stage.");
                else if (troubled.isValid() && project.inputOf (troubled) >= 0)
                    tell ("Nothing to record yet: " + trackInputProblem (troubled) + ". Open "
                          + textOf (troubled, ids::name) + "'s Effects (D) and choose another input, or add the band on the Stage.");
                else if (troubled.isValid())
                    tell ("Nothing to record yet: " + textOf (troubled, ids::name) + " has no input. Open its Effects (D) and choose one, or add the band on the Stage.");
                else
                    tell ("Nothing to record yet: add a track (+ Track) or add the band on the Stage.");

                return false;
            }

            return recordBand();
        }

        record();
        return recording != nullptr;
    }

    void restoreArming (const std::map<int, bool>& before)
    {
        // (a track made for the pass was not armed before it: there was no such track)
        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK) && textOf (track, ids::kind) != "folder")
            {
                const auto found = before.find ((int) intOf (track, ids::id));
                const auto was = found != before.end() && found->second;

                if (flagOf (track, ids::armed) != was)
                    setArmed (track, was);
            }

        bandPassArming = false;   // (the pass is over, or never began: arming is its own again)
        armedBeforeBandPass.clear();
        triggerAsyncUpdate();
    }

    void record (bool isBand = false)
    {
        if (recording != nullptr || exporting != nullptr)
            return;

        endAudition();   // (and when a take starts)
        handleUpdateNowIfNeeded();
        auto* device = engine.deviceManager.getCurrentAudioDevice();

        if (device == nullptr || ! device->isPlaying() || ! rateMatches() || heldForBand)
        {
            tell (heldForBand ? String ("Stop the transport first: this project was opened while it was running.")
                   : device != nullptr && ! device->isPlaying() ? String ("The audio device is not running.") : rateMessage());
            return;
        }

        const auto armed = armedToRecord (isBand);

        if (armed.isEmpty() || ! giveProjectAHome())
        {
            tell (armed.isEmpty() ? "Arm someone to record them." : "Couldn't make a folder for the project in " + projectsFolder().getFullPathName());
            return;
        }

        // Everything so far (a track made a moment ago by arming someone, say) is on disk before the first
        // sample is: if the app dies in the middle of this take, the take has a project to come back to.
        if (project.isDirty() && ! saveNow())
            return;   // (the user has been told why)

        {
            auto perSecond = (int64) 0;

            for (const auto& track : armed)
                if (textOf (track, ids::kind) != "midi")
                    perSecond += (int64) (device->getCurrentSampleRate() * 3.0 * (textOf (track, ids::source) == "dry" ? 1.0 : 2.0));

            if (! roomToRecord (perSecond))
                return;
        }

        const auto rate = device->getCurrentSampleRate();
        const auto deviceIn = device->getInputLatencyInSamples(), deviceOut = device->getOutputLatencyInSamples();
        const auto deviceBlock = device->getCurrentBufferSizeSamples();
        const auto graphDelay = engine.audioGraph().getLatencySamples();
        timeline.graphLatency.store (graphDelay);

        auto rec = std::make_unique<Recording>();
        rec->sampleRate = rate;
        rec->band = isBand;
        rec->redoDepth = project.undo.getRedoDescriptions().size();

        auto ownInputs = 0;

        for (const auto& track : armed)
            ownInputs += memberWithUid (textOf (track, ids::member)) == nullptr ? 1 : 0;

        if (ownInputs > StudioMix::mostInputTaps)
        {
            tell ("Too many tracks are armed: " + String (StudioMix::mostInputTaps) + " tracks with an input of their own can be recorded at once.");
            return;
        }

        for (const auto& track : armed)
        {
            auto* m = memberWithUid (textOf (track, ids::member));
            auto* take = rec->takes.add (new Take());
            take->trackId = (int) intOf (track, ids::id);
            take->memberId = m != nullptr ? m->id : 0;
            take->trackName = textOf (track, ids::name);
            take->trackKind = textOf (track, ids::kind);
            take->trackSource = textOf (track, ids::source);
            take->memberUid = textOf (track, ids::member);
            take->meter = trackStates[take->trackId];
            const auto midi = textOf (track, ids::kind) == "midi";
            take->kind = midi ? TrackPlan::Kind::midi : textOf (track, ids::source) == "dry" ? TrackPlan::Kind::dry : TrackPlan::Kind::wet;
            take->pluginOut = project.pluginOutOf (track);

            if (m == nullptr)
            {
                // A track of no one (docs/track-inputs-plan.md 2.3, 3): its own input as it comes in, one file, one
                // channel or two as the input is. In time by the dry rule: no plugin's delay is in it.
                inputChannels (track, take->inL, take->inR);   // (armedToRecord has seen that it has them)
                take->ownInput = true;
                take->kind = TrackPlan::Kind::dry;
                take->shift = graphDelay + deviceOut + deviceBlock + deviceIn;
                const auto channels = take->inR >= 0 ? 2 : 1;
                take->sink = std::make_unique<CaptureSink> (channels, (int) (rate * 10.0));
                take->sink->gate = &timeline.now.capturing;
                take->file = project.newMediaFile (textOf (track, ids::name));
                take->writer = wavWriter (take->file, rate, channels, 24);

                if (take->writer != nullptr)
                    continue;

                tell ("Couldn't make " + take->file.getFullPathName());

                for (auto* made : rec->takes)   // the files already made for this pass have nothing in them yet
                    if (made->writer != nullptr)
                    {
                        made->writer.reset();
                        made->file.deleteFile();
                    }

                return;
            }

            take->mainDb = mainLevelOf (*m);
            take->mainPan = mainPanOf (*m);
            noteDoubled (*take);

            if (midi)
            {
                take->shift = graphDelay + deviceOut + deviceBlock;
                take->midi = std::make_unique<MidiSink> (1 << 15);
                take->midi->gate = &timeline.now.capturing;
                take->midiFile = project.folder().getChildFile ("recording-midi-" + String (take->trackId) + ".txt");
                take->midiFile.deleteFile();
                take->midiOut = take->midiFile.createOutputStream();
                continue;
            }

            // (see LATENCY. The sound of an instrument plugin is made from MIDI, which has no input latency: its
            //  audio is as late as its MIDI is, plus the plugin's own delay.)
            // (the plugin's delay and that of the effects after it: wet is recorded after them, Engine::chainLatency)
            const auto pluginDelay = engine.chainLatency (*m);
            const auto throughInput = ! (take->kind == TrackPlan::Kind::wet && m->isInstrumentPlugin());
            take->shift = graphDelay + deviceOut + deviceBlock + (throughInput ? deviceIn : 0) + (take->kind == TrackPlan::Kind::wet ? pluginDelay : 0);
            const auto channels = take->kind == TrackPlan::Kind::wet ? 2 : 1;
            take->sink = std::make_unique<CaptureSink> (channels, (int) (rate * 10.0));
            take->sink->gate = &timeline.now.capturing;
            take->file = project.newMediaFile (textOf (track, ids::name));
            take->writer = wavWriter (take->file, rate, channels, 24);

            if (take->writer == nullptr)
            {
                tell ("Couldn't make " + take->file.getFullPathName());

                for (auto* made : rec->takes)   // the files already made for this pass have nothing in them yet
                    if (made->writer != nullptr)
                    {
                        made->writer.reset();
                        made->file.deleteFile();
                    }

                return;
            }
        }

        for (auto* take : rec->takes)
            rec->longestShift = jmax (rec->longestShift, take->shift);

        lastLatency = "input " + String (deviceIn) + ", output " + String (deviceOut) + ", buffer " + String (deviceBlock)
                    + ", graph " + String (graphDelay) + " samples";

        // Where it starts and what stretch it covers.
        Timeline::Start start;
        start.play = true;
        start.capture = true;
        start.captureTail = rec->longestShift;
        const auto onTheFly = playing && ! isBand;   // already playing: recording begins right where the playhead is

        if (punch && punchTo > punchFrom && ! onTheFly && ! isBand)
        {
            const auto perBar = rate * 60.0 / project.bpm() * (double) project.beatsPerBar();
            rec->punched = true;
            rec->handles = (int64) (rate * punchFadeSeconds);
            rec->heardFrom = punchFrom;
            rec->heardTo = punchTo;
            start.pos = jmax ((int64) 0, punchFrom - (int64) (2.0 * perBar));   // two bars of run-up
            start.captureFrom = jmax (start.pos, punchFrom - rec->handles);
            start.captureTo = punchTo + rec->handles;
            start.muteFrom = punchFrom;
            start.muteTo = punchTo;
        }
        else
        {
            start.pos = isBand ? 0 : onTheFly ? -1 : timeline.position();   // (the band's take is always from the top)
            start.captureFrom = start.muteFrom = jmax ((int64) 0, start.pos);
            start.captureTo = start.muteTo = std::numeric_limits<int64>::max();
        }

        if (! onTheFly)
        {
            start.countIn = (int64) std::llround ((double) (countIn * project.beatsPerBar()) * rate * 60.0 / project.bpm());
            playBegan = start.pos;
            timeline.setHome (playBegan);
        }

        rec->rolledFrom = playBegan;   // (begun while playing: where that playing began)
        takeBeganAt = -1;
        rec->plannedStart = start.captureFrom;
        rec->serialAtStart = timeline.capturesFinished();

        // Hook the taps up, then go.
        for (auto* take : rec->takes)
            if (take->ownInput)
            {
                const auto attached = mixer().attachInputTap (*take->sink, take->inL, take->inR);   // (there is a tap for each: counted above,
                jassertquiet (attached);                                                            //  and every detach was waited for: detachTaps)
            }
            else if (auto* m = engine.find (take->memberId))
            {
                auto* feed = static_cast<MemberFeed*> (m->feedNode->getProcessor());

                if (take->pluginOut > 0)
                {
                    if (auto* tap = m->outputTap(); tap != nullptr && take->pluginOut <= OutputTap::mostPairs)
                        tap->sinks[take->pluginOut - 1].store (take->sink.get());
                }
                else if (take->kind == TrackPlan::Kind::wet)   static_cast<GainProcessor*> (m->gainNode->getProcessor())->wetSink.store (take->sink.get());
                else if (take->kind == TrackPlan::Kind::dry)   feed->drySink.store (take->sink.get());
                else                                           feed->midiSink.store (take->midi.get());
            }

        recording = std::move (rec);
        writeJournal (recording->plannedStart);
        recording->begin();
        jobs->holdNow();   // (the helper stopped before the count-in's first click, not up to 50 ms after: appendix A 4.2)
        timeline.go (start);

        playing = true;
        blocksSeen = timeline.blocksMade.load();
        blocksSeenAt = Time::getMillisecondCounter();
        engine.transport.playing.store (true);
        owner.sendChangeMessage();
        engine.sendChangeMessage();
    }

    bool takeSoFar (int trackId, Studio::TakeSoFar& info, int firstPeak, std::vector<float>& minima, std::vector<float>& maxima) const
    {
        if (recording == nullptr)
            return false;

        for (auto* take : recording->takes)
        {
            if (take->trackId != trackId)
                continue;

            const auto begun = timeline.isCapturing() || timeline.capturesFinished() != recording->serialAtStart;
            info.start = begun ? timeline.captureStart() : recording->plannedStart;
            info.samplesPerPeak = Take::samplesPerPeak;

            if (take->sink == nullptr)   // MIDI: no picture, only how far it has got
            {
                info.length = begun ? jmax ((int64) 0, timeline.position() - info.start) : 0;
                info.numPeaks = 0;
                return true;
            }

            const ScopedLock guard (take->peakLock);
            info.numPeaks = (int) take->minima.size();
            info.length = jmax ((int64) 0, take->written.load() - take->shift);

            for (auto i = (size_t) jmax (0, firstPeak); i < take->minima.size(); ++i)
            {
                minima.push_back (take->minima[i]);
                maxima.push_back (take->maxima[i]);
            }

            return true;
        }

        return false;
    }

    void detachTaps()
    {
        for (auto* m : engine.members)
        {
            static_cast<GainProcessor*> (m->gainNode->getProcessor())->wetSink.store (nullptr);
            auto* feed = static_cast<MemberFeed*> (m->feedNode->getProcessor());
            feed->drySink.store (nullptr);
            feed->midiSink.store (nullptr);

            if (auto* tap = m->outputTap())
                for (auto& sink : tap->sinks)
                    sink.store (nullptr);
        }

        mixer().detachInputTaps();   // (the tracks of no one)
        timeline.waitForAudioThread();
    }

    /** Puts a new take on a track over [from, to): whatever it covers is cut at its edges, and the covered
        pieces are kept, muted, in its take group. `heardFrom..heardTo` is the stretch it replaces (inside
        from..to when it has crossfade handles). `add` adds the new clip.
    */
    template <typename AddClip>
    ValueTree layTake (const ValueTree& track, int64 from, int64 to, int64 heardFrom, int64 heardTo, int64 handles, AddClip&& add)
    {
        // A recorded clip is named after its track ("Electric"); which take it is, its take carries. (Its file keeps
        // its own name, "Electric 2.wav": files, the journal and recovery go by the file, never the clip's name.)
        const auto named = [&track, this] (ValueTree clip)
        {
            if (clip.isValid())
                clip.setProperty (ids::name, textOf (track, ids::name), &project.undo);

            return clip;
        };

        // A band take is laid whole over the earlier ones, which are left whole too (they are not cut at its
        // edges): which is heard is settled for the entire band at once, by chooseBandTake.
        if (layingBand)
        {
            auto group = 0;

            for (const auto& clip : track)
                if (group == 0 && clip.hasType (ids::CLIP) && (int) intOf (clip, ids::pass) > 0)
                    group = (int) intOf (clip, ids::take);

            auto made = named (add());

            if (made.isValid())
            {
                if (group != 0)
                    project.setTakeGroup (made, group);

                laidForBand.add (made);
            }

            return made;
        }

        const auto edge = jmax (handles, (int64) (project.sampleRate() * jumpFadeSeconds));
        const auto endOf = [] (const ValueTree& c) { return intOf (c, ids::start) + intOf (c, ids::length); };
        auto group = 0;

        for (auto clip : project.clipsOverlapping (track, heardFrom, heardTo))
        {
            const auto heard = ! flagOf (clip, ids::mute);

            if (intOf (clip, ids::start) < heardFrom)   // sticks out before: that part stays, fading out as the take comes in
            {
                auto inside = project.splitClip (clip, heardFrom);

                if (heard)
                    project.setFades (clip, intOf (clip, ids::fadeIn), edge);

                clip = inside;
            }

            if (clip.isValid() && endOf (clip) > heardTo)   // sticks out after: that part stays, fading in as the take goes out
            {
                auto after = project.splitClip (clip, heardTo);

                if (heard && after.isValid())
                    project.setFades (after, edge, intOf (after, ids::fadeOut));
            }

            if (! clip.isValid())
                continue;

            if (group == 0)
                group = (int) intOf (clip, ids::take);
            else if ((int) intOf (clip, ids::take) != group)
                project.setTakeGroup (clip, group);
        }

        auto made = named (add());

        if (made.isValid())
        {
            if (group != 0)
                project.setTakeGroup (made, group);

            if (handles > 0)
                project.setFades (made, from < heardFrom ? heardFrom - from : 0, to > heardTo ? to - heardTo : 0);

            project.chooseTake (made);   // the new take is heard; what it covers is kept, muted, beneath it
        }

        return made;
    }

    /** The clips just laid for the whole band become one band take, and the one that is heard. */
    void finishBandTake (int64 from, const std::vector<Project::LeftOut>& leftOut)
    {
        if (laidForBand.isEmpty())
            return;

        const auto take = project.addBandTake (from);

        for (const auto& out : leftOut)
            project.addLeftOut (take, out);

        for (const auto& clip : laidForBand)
            project.setPass (clip, take);

        project.chooseBandTake (take);
        laidForBand.clear();
    }

    /** Puts recorded MIDI on a track as a clip over [from, to). Each message's `at` is the sample it arrived on,
        counted from where the taps began; `shift` moves it back to when it was played (see LATENCY).
    */
    bool layMidi (const ValueTree& track, int64 from, int64 to, int64 heardFrom, int64 heardTo,
                  const std::vector<MidiSink::Event>& events, int64 shift)
    {
        auto clip = layTake (track, from, to, heardFrom, heardTo, 0, [&] { return project.addMidiClip (track, from, to - from); });

        if (! clip.isValid())
            return false;

        std::array<std::array<int64, 128>, 16> startedAt;
        std::array<std::array<int, 128>, 16> velocity {};

        for (auto& channel : startedAt)
            channel.fill (-1);

        const auto endNote = [&] (int channel, int note, int64 at)
        {
            auto& began = startedAt[(size_t) channel][(size_t) note];

            if (began >= 0)
                project.addNote (clip, began, jmax ((int64) 1, at - began), note, velocity[(size_t) channel][(size_t) note], channel + 1);

            began = -1;
        };

        for (const auto& e : events)
        {
            const auto at = e.at - shift;   // from the clip's start
            const auto status = e.bytes[0] & 0xf0;
            const auto channel = e.bytes[0] & 0x0f;
            const auto d1 = (int) (e.bytes[1] & 0x7f), d2 = (int) (e.bytes[2] & 0x7f);
            const auto isOff = status == 0x80 || (status == 0x90 && d2 == 0);

            if (at < 0 || at >= to - from)   // outside the take: only the end of a note that began inside it matters
            {
                if (isOff)
                    endNote (channel, d1, jlimit ((int64) 0, to - from, at));

                continue;
            }

            if (isOff)
            {
                endNote (channel, d1, at);
            }
            else if (status == 0x90)
            {
                endNote (channel, d1, at);
                startedAt[(size_t) channel][(size_t) d1] = at;
                velocity[(size_t) channel][(size_t) d1] = d2;
            }
            else if (status == 0xb0)   project.addCC (clip, at, d1, d2, channel + 1);
            else if (status == 0xa0)   project.addEvent (clip, at, "polyAftertouch", d1, d2, channel + 1);
            else if (status == 0xd0)   project.addEvent (clip, at, "aftertouch", d1, 0, channel + 1);
            else if (status == 0xc0)   project.addEvent (clip, at, "program", d1, 0, channel + 1);
            else if (status == 0xe0)   project.addEvent (clip, at, "pitchBend", d1 | (d2 << 7), 0, channel + 1);
        }

        for (int channel = 0; channel < 16; ++channel)   // still held at the end
            for (int note = 0; note < 128; ++note)
                endNote (channel, note, to - from);

        return true;
    }

    /** Stops the taps, closes the files and puts what was recorded on the timeline. The timeline itself may
        still be playing (a punch that has ended) or stopping.
    */
    void finishRecording()
    {
        if (recording == nullptr)
            return;

        tookSomething = false;
        tookGaps.clear();
        auto rec = std::move (recording);

        if (timeline.capturesFinished() == rec->serialAtStart)   // still being made: stop the timeline first
            halt();

        struct NoLongerBand { Timeline& t; ~NoLongerBand() { t.bandPass.store (false); } } noLongerBand { timeline };

        // The taps run on for a moment after the stop (see LATENCY). Wait for them, but not for ever.
        const auto patience = Time::getMillisecondCounter() + 700 + (uint32) (1000.0 * (double) rec->longestShift / rec->sampleRate);

        while (timeline.capturesFinished() == rec->serialAtStart && Time::getMillisecondCounter() < patience)
            Thread::sleep (2);

        // If the audio device has stopped calling (unplugged, say) the taps never finish: what they had taken
        // by then is still a take, as long as what there is of it.
        const auto finished = timeline.capturesFinished() != rec->serialAtStart;
        const auto captured = finished || timeline.isCapturing();

        for (auto* take : rec->takes)   // (the Doubler asked again at the stop: switched on during the take counts)
            noteDoubled (*take);

        detachTaps();
        rec->finish();

        // How much each file really holds (and its header made to say so): after a write that failed, that is
        // less than was handed to the writer.
        for (auto* take : rec->takes)
            if (take->sink != nullptr)
            {
                const auto frames = wavFramesOnDisk (take->file, true);
                take->onDisk = frames >= 0 ? frames : take->written.load();
            }

        const auto began = timeline.captureStart();
        auto ended = timeline.captureEnd();

        if (! finished)
        {
            ended = began;

            for (auto* take : rec->takes)
                if (take->sink != nullptr)
                    ended = jmax (ended, began + take->onDisk - take->shift);
        }

        auto from = began, to = ended;   // the stretch the files cover
        auto heardFrom = from, heardTo = to;

        if (rec->punched)
        {
            heardFrom = jmax (from, rec->heardFrom);
            heardTo = jmin (to, rec->heardTo);
        }

        auto anything = false;

        const ScopedValueSetter<bool> asBand (layingBand, rec->band);
        laidForBand.clear();

        // Nothing may be undone while a recording is made (Studio::undo refuses). Should something have been
        // undone all the same, straight at the project, it is put back before the take is laid: otherwise the
        // take would land on a project missing what was undone, and laying it would throw the redo away for good.
        while (project.undo.getRedoDescriptions().size() > rec->redoDepth && project.undo.redo()) {}

        // A band take stopped before half a second of it existed (during the count-in, or by a second press of
        // the button) is not a take: it leaves nothing behind. Not its files (made a moment ago, with nothing
        // in them worth keeping), not the folder and tracks if they were made for it, not an undo step.
        if (rec->band && ! (captured && heardTo - heardFrom >= (int64) (0.5 * rec->sampleRate)))
        {
            for (auto* take : rec->takes)
                if (take->sink != nullptr)
                    take->file.deleteFile();

            restoreArming (rec->armedBefore);

            if (preparationStillOpen (rec->prepared))
                project.undo.undo();

            journalDone = true;
            removeFinishedJournal();
            tell ("Recording stopped before anything was recorded.");
            playheadBackTo (rec->rolledFrom);
            changed();
            return;
        }

        if (captured && to - from > (int64) (0.02 * rec->sampleRate) && heardTo > heardFrom)
        {
            // The undo step begins here, not when the recording did: nothing is held open across a take. (The one
            // exception: the folder and tracks recordBand made for this pass, if nothing has touched the project
            // since, are joined by the take, so that one undo takes back both.)
            if (! (rec->band && preparationStillOpen (rec->prepared)))
                project.beginEdit (rec->band ? bandEditName : "Record take");

            const ScopedValueSetter<bool> oneEdit (preparingBand, true);

            for (auto* take : rec->takes)
            {
                // A take is never lost to something done to the project while it was being recorded: if its
                // track has gone (removed, or undone away), it is made again; a band take's track that was
                // moved out of the band's folder is put back in it.
                auto track = project.trackWithId (take->trackId);
                auto madeAgain = false;

                if (! track.isValid() && take->pluginOut > 0)
                {
                    track = project.addOutputTrack (take->trackName, take->memberUid, take->pluginOut);
                    madeAgain = track.isValid();
                }

                if (! track.isValid() && take->memberUid.isNotEmpty())   // (a track of no one is itself or made again: never another track of no one)
                    track = memberTrack (take->memberUid, take->trackKind, take->trackSource, rec->band);

                if (! track.isValid())
                {
                    track = project.addTrack (take->trackName, take->trackKind, take->memberUid, take->trackSource);
                    madeAgain = track.isValid();
                }

                if (! track.isValid())
                    continue;

                if (rec->band)
                    project.setParent (track, bandFolder (true));

                if (take->sink != nullptr)
                {
                    const auto length = jmin (to - from, take->onDisk - take->shift);

                    if (length <= 0)
                        continue;

                    // (K3: a wet track the Studio has not changed takes the player's Main mix level and pan again,
                    //  as they were when this take began; decided before the clip is laid, taken once it is)
                    const auto takesLevel = take->kind == TrackPlan::Kind::wet && takeLevelFor (track, madeAgain, rec->band);
                    const auto name = take->file.getFileName();
                    const auto offset = take->shift;
                    const auto clip = layTake (track, from, from + length, heardFrom, jmin (heardTo, from + length), rec->handles,
                                               [&] { return project.addAudioClip (track, name, from, length, offset); });
                    const auto laid = clip.isValid();

                    if (laid && takesLevel)
                        project.takeLevel (track, take->mainDb, take->mainPan);

                    if (laid && take->doubled)
                        project.markDoubled (clip);

                    anything = laid || anything;
                }
                else if (! take->events.empty())
                {
                    anything = layMidi (track, from, to, heardFrom, heardTo, take->events, take->shift) || anything;
                }
            }
        }

        if (rec->band)
        {
            finishBandTake (from, rec->leftOut);
            restoreArming (rec->armedBefore);
        }

        // A file nothing was written to is of no use to anyone; anything with sound in it is always kept.
        for (auto* take : rec->takes)
            if (take->sink != nullptr && take->onDisk == 0)
                take->file.deleteFile();

        auto lost = (int64) 0;

        for (auto* take : rec->takes)
            lost += take->sink != nullptr ? take->sink->dropped.load() : 0;

        droppedInLastTake = lost;

        if (lost > 0)
        {
            const String gaps = "The disk could not keep up: " + String (lost) + " samples of the recording are missing (there is silence in their place).";
            tookGaps = " " + gaps;
            tell (gaps);
        }

        journalDone = true;   // its takes are on the timeline: it goes as soon as the project is safely saved

        tookSomething = anything;

        if (! anything || saveNow())
            removeFinishedJournal();

        playheadBackTo (rec->rolledFrom);
        changed();
    }

    /** When a take stops, the playhead goes back where the take began (docs/stage4-plan.md 1.3): the top of the
        song for a band take; for armed tracks, where the timeline started rolling for it (with punch, the start
        of the run-up). Whatever ended it: Stop, or the take ending by itself (the device lost, the disk full,
        someone being recorded leaving). The one take that does not stop the timeline is a punch that has run its
        course: playback carries on, so nothing is moved under it, and the Stop that ends that playing goes back
        instead (stop()). Message thread: a locate like any other, done once the taps have finished.
    */
    void playheadBackTo (int64 where)
    {
        if (closing)
            return;

        if (playing)
        {
            takeBeganAt = where;
            return;
        }

        locate (where);
    }

    //==========================================================================
    /** A recording that ended by itself: what became of it first, so that a narrow window cannot cut that off. */
    void tellStopped (const String& why)
    {
        tell (String (tookSomething ? "The take was kept." : "Nothing was recorded.") + " Recording stopped: " + why + tookGaps);
    }

    bool tookSomething = false;      // whether the recording that ended last left anything
    String tookGaps;                 // what is missing in it, if the disk could not keep up

    //==========================================================================
    // EXPORT
    struct Export final : public Thread
    {
        explicit Export (Timeline& t) : Thread ("Live Room studio export"), timeline (t) {}

        struct Out
        {
            File file;
            std::unique_ptr<CaptureSink> sink;
            std::unique_ptr<AudioFormatWriter> writer;
        };

        void run() override
        {
            AudioBuffer<float> buffer;

            while (done.load() < total && ! threadShouldExit() && ! failed.load())
            {
                const auto pos = from + done.load();
                timeline.ensureLoaded (pos, pos + blockSize);   // (the disk is waited for here: this is not the audio thread)
                timeline.renderOffline (blockSize);

                for (auto* out : outs)
                    if (const auto count = out->sink->pull (buffer); count > 0)
                        if (! out->writer->writeFromAudioSampleBuffer (buffer, 0, count))
                            failed.store (true);

                done.fetch_add (blockSize);
            }

            renderedAt = Time::getMillisecondCounter();
            finished.store (true);
        }

        uint32 askedAt = 0, startedAt = 0, renderedAt = 0;

        Timeline& timeline;
        OwnedArray<Out> outs;
        int64 from = 0, total = 0, restoreTo = 0;
        int blockSize = 512;
        std::atomic<int64> done { 0 };
        std::atomic<bool> failed { false }, finished { false };
        bool cancelled = false;
        Array<int> rested;                    // members whose plugins were given the export off
        std::function<bool (double)> progress;
        std::function<void (bool, String)> whenFinished;
    };

    bool exportMix (const File& folder, int64 from, int64 to, bool stemsToo,
                    std::function<bool (double)> progress, std::function<void (bool, String)> finished, bool includeBacking = true)
    {
        auto* device = engine.deviceManager.getCurrentAudioDevice();

        if (exporting != nullptr || recording != nullptr || device == nullptr || to <= from || from < 0
            || ! rateMatches() || ! folder.createDirectory())
            return false;

        endAudition();   // (the whole song is exported, never a take heard alone)
        handleUpdateNowIfNeeded();
        auto snap = timeline.snapshot();
        const auto rate = device->getCurrentSampleRate();
        const auto blockSize = device->getCurrentBufferSizeSamples();

        halt();

        for (int i = 0; i < 500 && timeline.isBusy(); ++i)   // let the timeline fade out and stop
            Thread::sleep (1);

        // Without the backing song: the export's own snapshot leaves out every track of an imported song (rebuild), so
        // it is in neither the mix nor a file of its own. Made once the timeline has stopped (nothing is cut off under
        // anyone's ears), and put back in finishExport. A song with no such track is exported exactly as before.
        auto anyBacking = false;

        for (const auto& track : project.tree)
            anyBacking = anyBacking || (track.hasType (ids::TRACK) && project.hasBacking (track));

        if (! includeBacking && anyBacking)
        {
            leavingOutBacking = true;
            rebuild();
            snap = timeline.snapshot();
        }

        auto job = std::make_unique<Export> (timeline);
        job->askedAt = Time::getMillisecondCounter();
        job->restoreTo = timeline.position();
        job->from = from;
        job->blockSize = blockSize;
        job->progress = std::move (progress);
        job->whenFinished = std::move (finished);

        // Take the graph away from the audio device: nothing reaches the speakers while it is rendered at full
        // speed. Its plugins are told they are rendering offline, the way they are told the sample rate.
        auto& graph = engine.audioGraph();
        engine.deviceManager.removeAudioCallback (&timeline);
        graph.setNonRealtime (true);
        graph.prepareToPlay (rate, blockSize);
        const auto graphDelay = graph.getLatencySamples();
        timeline.graphLatency.store (graphDelay);

        // The mix leaves the master stage `graphDelay` samples after the timeline position it belongs to; each
        // file skips whatever its own path is late by, so every file starts exactly at `from`.
        const auto addOut = [&] (const String& name, int64 skip) -> CaptureSink*
        {
            auto* out = job->outs.add (new Export::Out());
            out->file = folder.getChildFile (File::createLegalFileName (name) + ".wav").getNonexistentSibling();
            out->writer = wavWriter (out->file, rate, 2, 24);
            out->sink = std::make_unique<CaptureSink> (2, blockSize * 8);
            out->sink->skip.store (skip);
            out->sink->remaining.store (to - from);
            return out->sink.get();
        };

        engine.masterStage().mixSink.store (addOut (project.name() + " - mix", graphDelay));

        if (stemsToo && snap != nullptr)
        {
            Array<int> membersDone;

            for (const auto& track : snap->tracks)
            {
                if (! track.audible)
                    continue;

                const auto name = project.name() + " - " + textOf (project.trackWithId (track.id), ids::name);

                if (track.kind != TrackPlan::Kind::midi)
                {
                    if (! track.clips.empty())
                        track.state->stem.store (addOut (name, 0));
                }
                else if (auto* m = engine.find (track.memberId); m != nullptr && ! track.armed && ! membersDone.contains (m->id)
                                                                 && ! (track.clips.empty() && track.events.empty()))
                {
                    // A track that plays through a member's plugin: its stem is that member's output.
                    membersDone.add (m->id);
                    const auto pluginDelay = engine.chainLatency (*m);   // (its plugin's delay and its effects')
                    static_cast<GainProcessor*> (m->gainNode->getProcessor())->stemSink.store (addOut (name, pluginDelay));
                }
            }
        }

        // A plugin no track plays through would only be turning silence into silence (the band is not being
        // recorded here). It is given the block off: that is most of the time an export takes.
        Array<int> working;

        if (snap != nullptr)
            for (const auto& track : snap->tracks)
                if (track.kind == TrackPlan::Kind::midi && track.audible && ! track.armed && ! track.events.empty())
                    working.addIfNotAlreadyThere (track.memberId);

        for (auto* m : engine.members)
            if (auto* plugin = m->processor(); plugin != nullptr && ! working.contains (m->id) && ! plugin->isSuspended())
            {
                plugin->suspendProcessing (true);
                job->rested.add (m->id);
            }

        auto ready = true;

        for (auto* out : job->outs)
            ready = ready && out->writer != nullptr;

        job->total = (to - from) + graphDelay + blockSize;
        timeline.beginOffline (from, rate, blockSize);
        exporting = std::move (job);

        if (! ready)
        {
            exporting->failed.store (true);
            finishExport();
            return false;
        }

        exporting->startedAt = Time::getMillisecondCounter();
        exporting->startThread (Thread::Priority::high);
        owner.sendChangeMessage();
        return true;
    }

    void cancelExport()
    {
        if (exporting != nullptr)
        {
            exporting->cancelled = true;
            finishExport();
        }
    }

    /** Stops the rendering thread (if it hasn't finished) and gives the graph back to the audio device. */
    void finishExport()
    {
        if (exporting == nullptr)
            return;

        auto job = std::move (exporting);
        job->stopThread (20000);

        engine.masterStage().mixSink.store (nullptr);

        for (auto& [id, state] : trackStates)
            state->stem.store (nullptr);

        for (auto* m : engine.members)
            static_cast<GainProcessor*> (m->gainNode->getProcessor())->stemSink.store (nullptr);

        const auto complete = job->finished.load() && ! job->failed.load() && ! job->cancelled && job->done.load() >= job->total;
        String files;

        for (auto* out : job->outs)
        {
            out->writer.reset();

            if (! complete)
                out->file.deleteFile();   // (a half-made file of our own, made a moment ago)
            else
                files << (files.isEmpty() ? "" : ", ") << out->file.getFileName();
        }

        for (auto id : job->rested)
            if (auto* m = engine.find (id); m != nullptr && m->processor() != nullptr)
                m->processor()->suspendProcessing (false);

        timeline.endOffline();
        auto& graph = engine.audioGraph();
        graph.releaseResources();
        graph.setNonRealtime (false);
        engine.deviceManager.addAudioCallback (&timeline);   // prepares the graph for playing again

        Timeline::Start back;
        back.pos = job->restoreTo;
        timeline.go (back);

        if (std::exchange (leavingOutBacking, false))   // (the song as it plays has its backing again)
            triggerAsyncUpdate();

        const auto seconds = [] (uint32 from, uint32 to) { return String ((double) (to - from) * 0.001, 2) + " s"; };
        const auto timing = " (getting the plugins ready " + seconds (job->askedAt, job->startedAt) + ", rendering "
                          + seconds (job->startedAt, job->renderedAt) + ", back to playing " + seconds (job->renderedAt, Time::getMillisecondCounter()) + ")";

        lastExport = complete ? "Exported " + files + timing : job->cancelled ? String ("Export cancelled") : String ("Export failed: couldn't write the files");

        if (job->whenFinished != nullptr)
            job->whenFinished (complete, lastExport);

        owner.sendChangeMessage();
    }

    //==========================================================================
    /** The band is about to change under us: a member or their plugin is leaving (their id), or anything might (0). */
    void bandChanging (int memberId)
    {
        cancelExport();

        if (recording != nullptr)
        {
            auto involved = memberId == 0;

            for (auto* take : recording->takes)
                involved = involved || take->memberId == memberId;

            if (involved)   // the recording ends here, cleanly, with what there is
            {
                halt();
                finishRecording();
                tellStopped (memberId == 0 ? "the audio device changed." : "someone being recorded left, or their plugin was changed.");
            }
        }

        if (memberId == 0 && playing)
            halt();

        // The device is changing: no tap on an interface input outlives it (a take has ended above and taken its
        // own off; this is the net under it, docs/realtime-rules.md section 4).
        if (memberId == 0 && mixer().inputTapsInUse() > 0)
        {
            mixer().detachInputTaps();
            timeline.waitForAudioThread();
        }

        // Nothing of the member's may be left in the audio thread's hands when their nodes go.
        if (auto* m = engine.find (memberId))
        {
            static_cast<GainProcessor*> (m->gainNode->getProcessor())->wetSink.store (nullptr);
            static_cast<GainProcessor*> (m->gainNode->getProcessor())->stemSink.store (nullptr);
            auto* feed = static_cast<MemberFeed*> (m->feedNode->getProcessor());
            feed->drySink.store (nullptr);
            feed->midiSink.store (nullptr);

            if (auto* tap = m->outputTap())
                for (auto& sink : tap->sinks)
                    sink.store (nullptr);
        }

        triggerAsyncUpdate();
    }

    /** An audio track (wet or dry) plays at its player's volume in the main mix, as that is now; a track of no
        one in the room, at its own volume alone.
    */
    /** How late a track's effects deliver its sound, in samples: the sum of what each one that is on says it adds. */
    /** How late a track's sound is at the Main mix: the delay of its own effects, of the bus it plays into and of the
        Song master. `afterItsOwn`: of the last two alone, which is how early the track still is where the players'
        mixes take it while the song has parts (tapDelayOf). */
    int effectLatencyOf (const ValueTree& track, bool afterItsOwn = false)
    {
        auto total = 0;

        const auto add = [&] (const ValueTree& one)
        {
            for (const auto& node : project.effectsOf (one))
                if (const auto found = effects.find ((int) intOf (node, ids::id));
                    found != effects.end() && found->second->plugin != nullptr && ! flagOf (node, ids::bypass))
                    total += jmax (0, found->second->plugin->getLatencySamples());
        };

        if (! effectsHeld && track.isValid())
        {
            // its own effects, then those of the bus it plays into, then the master's: all the way to the main mix
            if (! afterItsOwn)
                add (track);

            if (const auto bus = project.outputOf (track); bus.isValid())
                add (bus);

            if (const auto master = project.masterTrack(); master.isValid() && master != track)
                add (master);
        }

        return total;
    }

    static constexpr int longestTapDelay = 1 << 20;   // (about 20 s: an effect that says it is later than this is not made up for in the players' mixes)
    int tapDelayOf (const ValueTree& track)           { return jlimit (0, longestTapDelay, effectLatencyOf (track, true)); }

    void timerCallback() override
    {
        const auto now = Time::getMillisecondCounter();

        // The effects on recorded tracks: what was changed in an open plugin window is kept with the song,
        // and all of them follow the device when its rate or block size changes.
        if (now - effectStatesKeptAt > 3000)
        {
            effectStatesKeptAt = now;
            keepOpenEffectStates();
        }

        if (exporting == nullptr && recording == nullptr && ! effects.empty())
        {
            const auto [rate, block] = deviceShape();

            for (auto& [id, live] : effects)
                if (live->plugin != nullptr && (live->rate != rate || live->block != block))
                {
                    readyEffectsFor (rate, block);
                    break;
                }
        }

        // (Nothing here copies a player's Main mix volume or pan into the song: a recorded track plays at its own.)
        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK))
                if (const auto found = trackStates.find ((int) intOf (track, ids::id)); found != trackStates.end())
                {
                    // (a plugin can change its own delay as it is set. If that makes what holds the track back for the
                    //  players' mixes wrong, a new snapshot: rebuild fades the track out of them before it writes the
                    //  new read-ahead itself. Otherwise the read-ahead is written here.)
                    const auto held = tapDelays.find (found->first);
                    // (not while exporting: the export's own snapshot is rendered offline and taps nothing, and a new
                    //  snapshot asked for every tick would be made for nothing: realtime-rules 3.14's follow-up)
                    const auto tapped = exporting == nullptr && tappedSnapshot && ! project.isBus (track) && textOf (track, ids::kind) == "audio";

                    if (tapped && (held != tapDelays.end() ? held->second->length : 0) != tapDelayOf (track))
                        triggerAsyncUpdate();
                    else
                        found->second->latency.store (effectLatencyOf (track));
                }

        if (exporting == nullptr)
            timeline.graphLatency.store (engine.audioGraph().getLatencySamples());

        if (everyInputMetered && now - everyInputAskedAt > 2000)   // (nobody is looking at the sockets' meters any more)
        {
            everyInputMetered = false;
            pushMeteredInputs();
        }

        readInputMeters();
        layWaitingSeparations();   // (a separation that finished during a take or an export: laid once it has ended)
        jobs->tick();              // (the helper: held for a take, paused while the band is heard, the next job started)

        if (exporting != nullptr)
        {
            const auto fraction = jlimit (0.0, 1.0, (double) exporting->done.load() / (double) jmax ((int64) 1, exporting->total));

            if (exporting->finished.load())
                finishExport();
            else if (exporting->progress != nullptr && ! exporting->progress (fraction))
                cancelExport();
        }

        if (recording != nullptr)
        {
            // Once the taps have really begun, the journal is told exactly where.
            if (! recording->journalHasStart && timeline.isCapturing())
            {
                recording->journalHasStart = true;
                writeJournal (timeline.captureStart());
            }

            // A punch that has run its course: the take goes on the timeline while playback carries on.
            if (timeline.capturesFinished() != recording->serialAtStart)
                finishRecording();
        }

        // Playing, but the audio device has stopped calling (unplugged, or switched off): nothing is moving, so
        // this must not go on looking as if it were. A recording keeps what reached the disk.
        if (playing && exporting == nullptr)
        {
            if (const auto made = timeline.blocksMade.load(); made != blocksSeen)
            {
                blocksSeen = made;
                blocksSeenAt = now;
            }
            else if (now - blocksSeenAt > 1500)
            {
                const auto wasRecording = recording != nullptr;
                finishRecording();
                halt();
                
                if (wasRecording)   tellStopped ("the audio device is not running.");
                else                tell ("Stopped: the audio device is not running.");

                engine.sendChangeMessage();
            }
        }

        if (recording != nullptr)
        {
            // A write failed, or the disk is down to what is always kept free: the recording ends here, in
            // good order, with everything that reached the disk.
            if (recording->diskFailed.load())
            {
                finishRecording();
                tellStopped ("the disk is full or could not be written to.");
            }
            else if (now - spaceCheckedAt > 1000)
            {
                spaceCheckedAt = now;

                if (project.mediaFolder().getBytesFreeOnVolume() < headroomBytes())
                {
                    finishRecording();
                    tellStopped ("the disk is nearly full.");
                }
            }
        }

        if (project.isDirty() && recording == nullptr && project.folder() != File() && now - lastEdit > 3000
            && (saveRetryIn == 0 || (int32) (now - nextSaveAt) >= 0))
            saveNow();

        if (const auto rolling = timeline.isRolling(); rolling != wasRolling)
        {
            wasRolling = rolling;
            owner.sendChangeMessage();
        }
    }

    //==========================================================================
    // TEST AIDS and the state the phone remote reports
    void releaseTestCapture()
    {
        if (testCapture != nullptr)
        {
            engine.masterStage().mixSink.store (nullptr);
            engine.masterStage().monitorSink.store (nullptr);
            timeline.waitForAudioThread();
            testCapture.reset();
        }
    }

    var describe()
    {
        auto root = object();
        set (root, "tick", ++describeCount);   // (lets a test see that this state is newer than a command it sent)
        set (root, "project", project.name());
        set (root, "folder", project.folder().getFullPathName());
        set (root, "sampleRate", project.sampleRate());
        set (root, "bpm", project.bpm());
        set (root, "beatsPerBar", project.beatsPerBar());
        set (root, "bandBpm", (double) engine.transport.bpm.load());
        set (root, "playing", playing);
        set (root, "rolling", timeline.isRolling());
        set (root, "recording", recording != nullptr);
        set (root, "countingIn", timeline.isCountingIn());
        set (root, "position", timeline.position());
        set (root, "length", project.length());
        set (root, "countInBars", countIn);
        set (root, "punchOn", punch);
        set (root, "punchStart", punchFrom);
        set (root, "punchEnd", punchTo);
        set (root, "loopOn", flagOf (project.tree, ids::loopOn));
        set (root, "loopStart", intOf (project.tree, ids::loopStart));
        set (root, "loopEnd", intOf (project.tree, ids::loopEnd));
        set (root, "message", problems.joinIntoString (" ") + (problems.isEmpty() || notice.isEmpty() ? "" : " ") + notice);
        set (root, "notice", notice);
        set (root, "audition", auditionTrack);
        {
            Array<var> clips;

            for (const auto id : auditionClips)
                clips.add (id);

            set (root, "auditionClips", clips);
        }

        {
            syncTabs();
            Array<var> songs, takes;

            for (const auto& tab : tabs)
                songs.add (tab);

            const auto chosen = project.chosenBandTake();

            for (const auto& take : project.bandTakes())
            {
                auto o = object();
                set (o, "id", (int) intOf (take, ids::id));
                set (o, "name", textOf (take, ids::name));
                set (o, "start", intOf (take, ids::start));
                set (o, "length", intOf (take, ids::length));
                set (o, "when", textOf (take, ids::when));
                set (o, "clips", project.clipsOf (take).size());
                set (o, "chosen", take == chosen);
                Array<var> left;

                for (const auto& out : project.leftOutOf (take))
                {
                    auto l = object();
                    set (l, "member", out.member);
                    set (l, "name", out.name);
                    set (l, "why", out.why);
                    left.add (l);
                }

                set (o, "leftOut", left);
                takes.add (o);
            }

            set (root, "songs", songs);
            set (root, "song", project.name());
            set (root, "bandFolder", (int) intOf (bandFolder (false), ids::id));
            set (root, "bandTakes", takes);
            set (root, "recordingBand", recording != nullptr && recording->band);

            {
                const auto target = recordTarget();
                auto o = object();
                Array<var> names, left;

                for (const auto& name : target.tracks)
                    names.add (name);

                for (const auto& out : target.leftOut)
                {
                    auto l = object();
                    set (l, "uid", out.uid);
                    set (l, "name", out.name);
                    set (l, "why", out.why);
                    left.add (l);
                }

                set (o, "band", target.band);
                set (o, "words", target.words());
                set (o, "tracks", names);
                set (o, "leftOut", left);
                set (root, "recordTarget", o);
                set (root, "trackMix", trackMixAnswer);
                set (root, "arrange", arrangeAnswer);
                set (root, "midiImport", midiImportAnswer);
            }
            set (root, "takeName", recordingTakeName());
            set (root, "switchMs", lastSwitchMs);
        }
        set (root, "saveRetryIn", (int) saveRetryIn);
        set (root, "saves", saveAttempts);
        set (root, "diskFree", project.folder() != File() ? (double) project.mediaFolder().getBytesFreeOnVolume() : 0.0);
        set (root, "exporting", exporting != nullptr);
        set (root, "exported", lastExport);
        set (root, "exportsFolder", owner.exportsFolder().getFullPathName());
        set (root, "canUndo", project.undo.canUndo());
        set (root, "undo", project.undo.getUndoDescription());
        set (root, "dirty", project.isDirty());

        // how the engine is doing
        set (root, "underruns", timeline.underruns.load());
        set (root, "dropped", droppedInLastTake);   // (of the take that ended last)
        set (root, "lateBlocks", timeline.lateBlocks.load());
        set (root, "slowestBlockMicros", timeline.slowestBlockMicros.load());
        set (root, "blocks", timeline.blocksMade.load());
        set (root, "slowestStudioMicros", timeline.slowestStudioMicros.load());
        set (root, "studioMicros", timeline.studioMicros.load());
        set (root, "blockMicros", timeline.blockMicros.load());
        set (root, "studioNanos", timeline.studioNanos.load());   // (the same two, not cut to whole microseconds block by block)
        set (root, "blockNanos", timeline.blockNanos.load());
        set (root, "deviceXruns", engine.deviceManager.getXRunCount());
        set (root, "graphLatency", engine.audioGraph().getLatencySamples());
        set (root, "recordLatency", lastLatency);

        // the interface's inputs as the tracks have them, and the Main mix's way out (it must play with nobody in the band)
        {
            set (root, "trackInputs", interfaceInputs());
            set (root, "firstFreeInput", firstFreeInput());
            set (root, "inputTaps", mixer().inputTapsInUse());
            set (root, "trackInput", trackInputAnswer);
            set (root, "backingAnswer", backingAnswer);
            set (root, "probe", probeAnswer);
            Array<var> list;

            for (const auto& import : project.imports())
            {
                auto o = object();
                set (o, "id", (int) intOf (import, ids::id));
                set (o, "name", textOf (import, ids::name));
                set (o, "file", textOf (import, ids::file));
                set (o, "sourceName", textOf (import, ids::sourceName));
                set (o, "gainDb", (double) import.getProperty (ids::gainDb, 0.0));
                set (o, "separated", textOf (import, ids::separated));
                set (o, "partsInForce", project.partsInForce (import));
                set (o, "original", (int) intOf (project.originalOf (import), ids::id));
                list.add (o);
            }

            set (root, "imports", list);
            set (root, "jobs", jobs->describe());   // (the helper's jobs: Separation.h)
            {
                const auto now = jobs->now();
                auto o = object();
                set (o, "state", (int) now.state);
                set (o, "name", now.name);
                set (o, "percent", now.percent);
                set (o, "importId", now.importId);
                set (o, "ahead", now.ahead);
                set (root, "separatingNow", o);
            }
            set (root, "waitingSeparations", waitingSeparations.size());

            // the part channels of the players' mixes (step E1): what the engine has in force
            Array<var> channels, mixes;

            for (int part = 0; part < Engine::parts; ++part)
            {
                auto o = object();
                set (o, "part", Project::partNames()[part]);
                set (o, "id", Engine::partChannelId (part));
                set (o, "inSong", engine.songHasPart (part));
                set (o, "level", engine.partLevels[part]);
                channels.add (o);

                for (auto* m : engine.members)
                    if (m->ownerId == 0)
                    {
                        auto left = 0.0f, right = 0.0f;
                        engine.sendGains (*m, Engine::partChannelId (part), left, right);
                        auto row = object();
                        set (row, "owner", m->id);
                        set (row, "part", Project::partNames()[part]);
                        set (row, "db", engine.sendDb (*m, Engine::partChannelId (part)));
                        set (row, "muted", engine.sendMuted (*m, Engine::partChannelId (part)));
                        set (row, "auto", engine.partIsAutomatic (*m, part));
                        set (row, "byRule", engine.partMutedByRule (*m, part));
                        set (row, "left", left);
                        set (row, "right", right);
                        mixes.add (row);
                    }
            }

            set (root, "partChannels", channels);
            set (root, "partMixes", mixes);
            set (root, "songTapped", tappedSnapshot);
            set (root, "tapDelays", (int) tapDelays.size());
            set (root, "tapHoldsGivenUp", tapHoldsGivenUp);
            set (root, "mainMixWired", engine.mainMixIsWired());
            set (root, "inputsCut", mixer().heardInputsCut.load());       // blocks of a heard input silenced because an effect was passed over: 0 is expected
            set (root, "inputHoldsGivenUp", inputHoldsGivenUp);
        }

        if (auto* device = engine.deviceManager.getCurrentAudioDevice())
        {
            set (root, "deviceRate", device->getCurrentSampleRate());
            set (root, "deviceBlock", device->getCurrentBufferSizeSamples());
            set (root, "deviceIn", device->getInputLatencyInSamples());
            set (root, "deviceOut", device->getOutputLatencyInSamples());
        }

        Array<var> tracks;

        for (const auto& track : project.tree)
        {
            if (! track.hasType (ids::TRACK))
                continue;

            auto t = object();
            const auto id = (int) intOf (track, ids::id);
            set (t, "id", id);
            set (t, "name", textOf (track, ids::name));
            set (t, "kind", textOf (track, ids::kind));
            set (t, "source", textOf (track, ids::source));
            set (t, "member", textOf (track, ids::member));
            set (t, "bus", project.isBus (track));
            set (t, "master", project.isMaster (track));
            set (t, "output", (int) intOf (project.outputOf (track), ids::id));
            set (t, "pluginOut", project.pluginOutOf (track));
            {
                Array<var> sends;

                for (const auto& send : project.sendsOf (track))
                {
                    auto o = object();
                    set (o, "bus", (int) intOf (send.bus, ids::id));
                    set (o, "db", send.gainDb);
                    sends.add (o);
                }

                set (t, "sends", sends);
            }
            set (t, "colour", colourFor (track, (ColourBy) engine.studioColourBy, engine.studioColourScheme, [this] (const String& uid)
            {
                auto* m = memberWithUid (uid);
                return m != nullptr ? (int) m->type : -1;
            }).toDisplayString (false).toLowerCase());

            if (auto* m = memberWithUid (textOf (track, ids::member)))
                set (t, "memberId", m->id);

            {
                Studio::TakeSoFar take;
                std::vector<float> lows, highs;

                if (takeSoFar (id, take, 0, lows, highs))   // being recorded: how the screen would draw it so far
                {
                    set (t, "takeStart", take.start);
                    set (t, "takeLength", take.length);
                    set (t, "takePeaks", take.numPeaks);
                    set (t, "takeHighest", highs.empty() ? 0.0f : *std::max_element (highs.begin(), highs.end()));
                }
            }

            {
                Array<var> list;

                for (const auto& node : project.effectsOf (track))
                {
                    auto e = object();
                    const auto effectId = (int) intOf (node, ids::id);
                    const auto found = effects.find (effectId);
                    set (e, "id", effectId);
                    set (e, "name", textOf (node, ids::name));
                    set (e, "bypass", flagOf (node, ids::bypass));
                    set (e, "loaded", found != effects.end() && found->second->plugin != nullptr);
                    set (e, "status", effectStatus (effectId));
                    set (e, "saved", textOf (node, ids::state).length());
                    set (e, "latency", found != effects.end() && found->second->plugin != nullptr ? found->second->plugin->getLatencySamples() : 0);
                    list.add (e);
                }

                set (t, "effects", list);
            }

            set (t, "parent", (int) intOf (track, ids::parent));
            set (t, "open", flagOf (track, ids::open));
            set (t, "armed", flagOf (track, ids::armed));
            set (t, "mute", flagOf (track, ids::mute));
            set (t, "solo", flagOf (track, ids::solo));
            set (t, "gainDb", (double) track.getProperty (ids::gainDb, 0.0));
            set (t, "pan", (double) track.getProperty (ids::pan, 0.0));

            if (project.hasRecordedLevel (track))   // (the player's Main mix level and pan it last took: wet tracks only)
            {
                set (t, "recordedDb", project.recordedDb (track));
                set (t, "recordedPan", project.recordedPan (track));
            }

            set (t, "levelUntouched", project.levelUntouched (track));

            // a track's own input (docs/track-inputs-plan.md): what the song holds, and what the engine makes of it now
            set (t, "input", project.inputOf (track));
            set (t, "inputRight", project.inputRightOf (track));
            set (t, "monitor", project.monitorOf (track) == Monitor::on ? "on" : project.monitorOf (track) == Monitor::off ? "off" : "auto");
            set (t, "canRecord", canRecord (track));
            set (t, "inputProblem", trackInputProblem (track));
            set (t, "inputSharedWith", trackInputSharedWith (track));
            set (t, "inputHeard", inputHeard (track));
            set (t, "inputLevel", trackInputLevel (track));
            set (t, "inputClipped", inputClipped (project.inputOf (track)) || inputClipped (project.inputRightOf (track)));
            set (t, "inputDelay", project.takesInput (track) ? effectLatencyOf (track) : 0);
            set (t, "doubled", project.isDoubled (track));
            set (t, "backing", (int) intOf (track, ids::backing));   // (docs/stem-split-plan.md: the IMPORT it came from, its part, the part it had, its stem)
            set (t, "part", project.partOf (track));
            set (t, "partWas", textOf (track, ids::partWas));
            set (t, "stem", textOf (track, ids::stem));
            set (t, "level", trackStates.count (id) != 0 ? trackStates[id]->peak.load() : 0.0f);   // (a look: the screen's meters empty it)

            Array<var> clips;

            for (const auto& clip : track)
            {
                if (! clip.hasType (ids::CLIP))
                    continue;

                auto c = object();
                set (c, "id", (int) intOf (clip, ids::id));
                set (c, "start", intOf (clip, ids::start));
                set (c, "length", intOf (clip, ids::length));
                set (c, "offset", intOf (clip, ids::offset));
                set (c, "name", textOf (clip, ids::name));
                set (c, "file", textOf (clip, ids::file));
                set (c, "mute", flagOf (clip, ids::mute));
                set (c, "take", (int) intOf (clip, ids::take));
                set (c, "pass", (int) intOf (clip, ids::pass));
                set (c, "doubled", flagOf (clip, ids::doubled));
                set (c, "fadeIn", intOf (clip, ids::fadeIn));
                set (c, "fadeOut", intOf (clip, ids::fadeOut));
                set (c, "notes", clip.getNumChildren());
                set (c, "fixed", project.whyFixed (clip));
                set (c, "adds", flagOf (clip, ids::adds));
                Array<var> gaps;

                for (const auto& gap : clip)
                    if (gap.hasType (ids::GAP))
                        gaps.add (Array<var> { (int64) intOf (gap, ids::from), (int64) intOf (gap, ids::to), (int64) intOf (gap, ids::fadeIn) });

                set (c, "gaps", gaps);
                clips.add (c);
            }

            set (t, "clips", clips);
            tracks.add (t);
        }

        set (root, "tracks", tracks);
        return root;
    }

    MemberFeed* feedOf (const var& memberId) const
    {
        auto* m = engine.find ((int) memberId);
        return m != nullptr ? static_cast<MemberFeed*> (m->feedNode->getProcessor()) : nullptr;
    }

    /** Commands for driving the Studio over HTTP in a test copy (see Remote::apply, action "studio"). */
    void command (const var& c)
    {
        const auto what = c["do"].toString();
        const auto number = [&c] (const char* name) { return (int64) (double) c[name]; };
        const auto track = project.trackWithId ((int) c["track"]);
        const auto clip = project.clipWithId ((int) c["clip"]);

        if (what == "undoRaw")              project.undo.undo();   // (straight at the project, as a screen that didn't ask might)
        else if (what == "play")            owner.play();
        else if (what == "stop")            owner.stop();
        else if (what == "record")          owner.record();
        else if (what == "locate")          owner.locate (number ("pos"));
        else if (what == "countIn")         owner.setCountInBars ((int) c["bars"]);
        else if (what == "punch")           owner.setPunch (number ("from"), number ("to"), (bool) c["on"]);
        else if (what == "loop")            project.setLoop (number ("from"), number ("to"), (bool) c["on"]);
        else if (what == "arm")             owner.armMember ((int) c["member"], (bool) c["on"]);
        else if (what == "tracksFor")       owner.tracksFor ((int) c["member"]);
        else if (what == "new")             owner.newProject (c["name"].toString());
        else if (what == "open")            owner.openProject (c["name"].toString());
        else if (what == "save")            owner.saveProject();
        else if (what == "undo")            owner.undo();
        else if (what == "redo")            owner.redo();
        else if (what == "resetCounters")   { timeline.resetCounters(); mixer().heardInputsCut.store (0); inputHoldsGivenUp = 0; tapHoldsGivenUp = 0; }
        else if (what == "bandPlay")        engine.setPlaying ((bool) c["on"]);   // the live room's own play button
        else if (what == "chooseTake")      { project.beginEdit ("Choose take"); project.chooseTake (clip); }
        else if (what == "removeClip")      { project.beginEdit ("Remove clip"); project.removeClip (clip); }
        else if (what == "removeTrack")     { project.beginEdit ("Remove track"); project.removeTrack (track); }
        else if (what == "addEffect")
        {
            auto choices = engine.effectChoices();
            choices.addArray (engine.testEffectChoices());   // (a test copy's own effects with a known delay: Source/TestEffect.h; {exact: true} takes the name whole)

            for (const auto& d : choices)
                if ((bool) c["exact"] ? d.name == c["plugin"].toString() : d.name.containsIgnoreCase (c["plugin"].toString()))
                {
                    addEffect ((int) c["track"], d);
                    break;
                }
        }
        else if (what == "removeEffect")    removeEffect ((int) c["effect"]);
        else if (what == "moveEffect")      moveEffect ((int) c["effect"], (int) c["by"]);
        else if (what == "addOutputs")
        {
            // tracks for these output pairs (from 0) of the plugin of the member whose track this is; with none given, those in use
            Array<int> pairs;

            if (auto* list = c["pairs"].getArray())
                for (const auto& pair : *list)
                    pairs.add ((int) pair);
            else if (auto* m = memberWithUid (textOf (track, ids::member)))
                pairs = outputsInUse (*m);

            addOutputTracks (track, pairs);
        }
        else if (what == "bypassEffect")    setEffectBypassed ((int) c["effect"], (bool) c["on"]);
        else if (what == "openEffect")      openEffect ((int) c["effect"]);
        else if (what == "addBus")
        {
            project.beginEdit ("Add bus");
            project.addBus (c["name"].toString(), (bool) c["master"]);
        }
        else if (what == "output")          { project.beginEdit ("Output"); project.setOutput (track, project.trackWithId ((int) c["bus"])); }
        else if (what == "send")            { project.beginEdit ("Send"); project.setSend (track, project.trackWithId ((int) c["bus"]), (double) c["db"], (bool) c["on"]); }
        else if (what == "colours")
        {
            engine.studioColourBy = jlimit (0, 2, (int) c["by"]);
            engine.studioColourScheme = jlimit (0, (int) colourSchemes().size() - 1, (int) c["scheme"]);
            engine.touch();
        }
        else if (what == "removeFolder")    { project.beginEdit ("Delete folder"); project.removeFolder (track); }
        else if (what == "addFolder")       { project.beginEdit ("Add folder"); project.addFolder (c["name"].toString()); }
        else if (what == "moveTrack")       { project.beginEdit ("Move track"); project.moveTrack (track, (int) c["to"]); }
        else if (what == "fades")           { project.beginEdit ("Fades"); project.setFades (clip, number ("in"), number ("out")); }
        else if (what == "tempo")           project.setTempo ((double) c["bpm"], (int) c["beats"]);
        else if (what == "export")
        {
            owner.exportMix (File (c["folder"].toString()), number ("from"), number ("to"), (bool) c["stems"], nullptr, nullptr,
                             ! c.hasProperty ("backing") || (bool) c["backing"]);
        }
        else if (what == "importSong")
        {
            // backing (docs/stem-split-plan.md, M1): {file, name, sourceName, gainDb, newSong}; the answer is the IMPORT's id or 0
            Studio::Import in;
            in.file = File (c["file"].toString());
            in.name = c["name"].toString();
            in.sourceName = c["sourceName"].toString();
            in.gainDb = c.hasProperty ("gainDb") ? (double) c["gainDb"] : 0.0;
            backingAnswer = importSong (in, (bool) c["newSong"]);
        }
        else if (what == "importAudio")
        {
            // Import audio... as the sheet does it (J1): {file, newSong, name, separate, parts{...}}; 1 started, 0 not
            backingAnswer = importAudio (File (c["file"].toString()), (bool) c["newSong"], c["name"].toString(),
                                         (bool) c["separate"], PartsWanted::fromVar (c["parts"])) ? 1 : 0;
        }
        else if (what == "separateImport")  backingAnswer = separateImport ((int) c["import"], PartsWanted::fromVar (c["parts"])) ? 1 : 0;
        else if (what == "cancelSeparating") backingAnswer = owner.cancelSeparating ((int) c["import"]) ? 1 : 0;
        else if (what == "carryOn")         backingAnswer = owner.carryOnSeparating ((int) c["import"]) ? 1 : 0;
        else if (what == "startAgain")      backingAnswer = owner.startSeparatingAgain ((int) c["import"]) ? 1 : 0;
        else if (what == "removeSeparating") backingAnswer = owner.removeSeparating ((int) c["import"]) ? 1 : 0;
        else if (what == "killHelper")      jobs->killHelperForTest();   // (as a crash of the helper would)
        else if (what == "probeFile")
        {
            // what the helper reads in a file's header: the answer lands in the state as "probe"
            probeAnswer = var();
            jobs->probe (File (c["file"].toString()), [this, alive = alive] (FileFacts f)
            {
                if (! *alive)
                    return;

                auto o = object();
                set (o, "error", f.error);
                set (o, "seconds", f.seconds);
                set (o, "rate", f.rate);
                set (o, "channels", f.channels);
                probeAnswer = o;
            });
        }
        else if (what == "laySeparation")   backingAnswer = (int) laySeparation (File (c["manifest"].toString()));   // {manifest}: 0 refused, 1 now, 2 after the take, 3 when opened
        else if (what == "mixParts")        backingAnswer = mixPartsLikeOtherTracks ((int) c["import"]) ? 1 : 0;
        else if (what == "partsOutAgain")   backingAnswer = leavePartsOutAgain ((int) c["import"]) ? 1 : 0;
        else if (what == "trackPart")       backingAnswer = setTrackPart ((int) c["track"], c["part"].toString()) ? 1 : 0;
        else if (what == "partSend" || what == "partReset")
        {
            // a player's own change of a part of the backing song in their mix, as their phone and their Mix page will
            // make it (steps C1 and U1): partSend {owner, part, db and/or muted}; partReset {owner, part}: automatic again
            auto* listener = engine.find ((int) c["owner"]);
            const auto part = Project::partNames().indexOf (c["part"].toString());
            backingAnswer = listener != nullptr && listener->ownerId == 0 && part >= 0 ? 1 : 0;

            if (backingAnswer == 1)
            {
                const auto id = Engine::partChannelId (part);

                if (what == "partReset")       engine.resetPartSend (*listener, part);
                if (c.hasProperty ("db"))      engine.setSendDb (*listener, id, (float) (double) c["db"]);
                if (c.hasProperty ("muted"))   engine.setSendMuted (*listener, id, (bool) c["muted"]);

                engine.sendChangeMessage();
            }
        }
        else if (what == "moveClip")        { project.beginEdit ("Move clip"); project.moveClip (clip, number ("start"), c.hasProperty ("track") ? track : ValueTree()); }
        else if (what == "trimClip")        { project.beginEdit ("Trim clip"); project.trimClip (clip, number ("from"), number ("to")); }
        else if (what == "addTrack")
        {
            auto* m = engine.find ((int) c["member"]);
            project.beginEdit ("Add track");
            project.addTrack (c["name"].toString(), c["kind"].toString(), m != nullptr ? m->uid : String(), c["source"].toString());
        }
        else if (what == "addClip" && track.isValid() && giveProjectAHome())
        {
            // brings a file into the project's media folder (a copy), and puts a clip of it on a track
            const File given (c["file"].toString());
            auto name = given.getFileName();

            if (given.getParentDirectory() != project.mediaFolder())
            {
                const auto copy = project.newMediaFile (given.getFileName());
                given.copyFileTo (copy);
                name = copy.getFileName();
            }

            project.beginEdit ("Add clip");
            project.addAudioClip (project.trackWithId ((int) c["track"]), name, number ("start"), number ("length"), number ("offset"));
        }
        else if (what == "addMidiClip" && track.isValid())
        {
            project.beginEdit ("Add MIDI clip");
            auto made = project.addMidiClip (track, number ("start"), number ("length"));

            if (const auto* notes = c["notes"].getArray())
                for (const auto& n : *notes)
                    project.addNote (made, (int64) (double) n["t"], (int64) (double) n["len"], (int) n["note"], (int) n["vel"]);
        }
        else if (what == "set" && (track.isValid() || clip.isValid()))
        {
            project.beginEdit ("Change");
            project.set (clip.isValid() ? clip : track, Identifier (c["name"].toString()), c["value"]);
        }
        else if (what == "automation" && track.isValid())
        {
            project.beginEdit ("Automation");
            auto lane = project.automation (track, c["parameter"].toString(), true);

            if (const auto* points = c["points"].getArray())
                for (const auto& p : *points)
                    project.addPoint (lane, (int64) (double) p[0], (double) p[1]);
        }
        else if (what == "signal")
        {
            // a made-up signal in place of a member's input: {member, mode: off|silence|impulses|sine|noise|plucks|talk, period, delay, level, frequency}
            // (noise, plucks, talk: a hiss, something played, somebody talking, for Engine::bandHeard: studio::TestSounds)
            if (auto* feed = feedOf (c["member"]))
            {
                const auto mode = c["mode"].toString();
                feed->test.period.store (jmax ((int64) 1, number ("period")));
                feed->test.delay.store (number ("delay"));
                feed->test.level.store (c.hasProperty ("level") ? (float) (double) c["level"] : 0.5f);
                feed->test.frequency.store (c.hasProperty ("frequency") ? (float) (double) c["frequency"] : 440.0f);
                feed->test.mode.store (TestSignal::modeNamed (mode));
            }
        }
        else if (what == "notes")
        {
            // MIDI notes sent to a member as if played live, at exact timeline positions: {member, delay, notes: [{pos, note, vel, len}]}
            if (auto* feed = feedOf (c["member"]))
            {
                auto list = std::make_shared<TestNotes>();

                if (const auto* notes = c["notes"].getArray())
                    for (const auto& n : *notes)
                    {
                        const auto at = (int64) (double) n["pos"] + number ("delay");
                        const auto note = (uint8) jlimit (0, 127, (int) n["note"]);
                        const auto channel = (uint8) (jlimit (1, 16, n.hasProperty ("channel") ? (int) n["channel"] : 1) - 1);
                        list->events.push_back ({ at, { (uint8) (0x90 | channel), note, (uint8) jlimit (1, 127, (int) n["vel"]) } });
                        list->events.push_back ({ at + jmax ((int64) 1, (int64) (double) n["len"]), { (uint8) (0x80 | channel), note, 0 } });
                    }

                if (const auto* messages = c["messages"].getArray())   // any other channel message: {pos, bytes: [status, d1, d2]}
                    for (const auto& m : *messages)
                        list->events.push_back ({ (int64) (double) m["pos"] + number ("delay"),
                                                  { (uint8) (int) m["bytes"][0], (uint8) (int) m["bytes"][1], (uint8) (int) m["bytes"][2] } });

                std::stable_sort (list->events.begin(), list->events.end(), [] (const MidiEvent& a, const MidiEvent& b) { return a.t < b.t; });
                feed->setTestNotes (timeline, list->events.empty() ? nullptr : list);
            }
        }
        else if (what == "midiLog")
        {
            // what a member's plugin was sent while the timeline rolled: {member, file} writes it out, {member, clear} empties it
            if (auto* feed = feedOf (c["member"]))
            {
                if ((bool) c["clear"])
                {
                    feed->numSent.store (0);
                }
                else
                {
                    String text;
                    const auto count = feed->numSent.load();

                    for (int i = 0; i < count; ++i)
                    {
                        const auto& e = feed->sent[(size_t) i];
                        text << String (e.at) << " " << (int) e.bytes[0] << " " << (int) e.bytes[1] << " " << (int) e.bytes[2]
                             << " " << (e.fromTrack ? "track" : "live") << "\n";
                    }

                    File (c["file"].toString()).replaceWithText (text);
                }
            }
        }
        else if (what == "device")
        {
            // changes the audio device's buffer size ({block}), which restarts it: the same road as plugging in another interface
            auto setup = engine.deviceManager.getAudioDeviceSetup();
            setup.bufferSize = jlimit (32, 4096, (int) c["block"]);
            engine.deviceManager.setAudioDeviceSetup (setup, true);
        }
        else if (what == "newSong")        owner.newSong (c["name"].toString());
        else if (what == "switchSong")     owner.switchSong (c["name"].toString());
        else if (what == "renameSong")     owner.renameSong (c["name"].toString());
        else if (what == "closeSongTab")   owner.closeSongTab (c["name"].toString());
        else if (what == "deleteSong")     owner.deleteSong (c["name"].toString());
        else if (what == "moveSongTab")    owner.moveSongTab (c["name"].toString(), (int) c["to"]);
        else if (what == "recordBand")     owner.recordBand();
        else if (what == "recordTake")     owner.recordTake();   // the Studio's own Record take: the band, or the armed tracks
        else if (what == "trackInput")
        {
            // a track's own input, as the screens will choose it: {track, left, right} (-1: none; right left out: one input)
            trackInputAnswer = setTrackInput ((int) c["track"], (int) c["left"], c.hasProperty ("right") ? (int) c["right"] : -1) ? 1 : 0;
        }
        else if (what == "trackMonitor")
        {
            // hearing a track's input: {track, mode: auto | on | off}
            const auto mode = c["mode"].toString();
            trackInputAnswer = setTrackMonitor ((int) c["track"], mode == "on" ? Monitor::on : mode == "off" ? Monitor::off : Monitor::automatic) ? 1 : 0;
        }
        else if (what == "armTrack")
        {
            trackInputAnswer = armTrack ((int) c["track"], (bool) c["on"]) ? 1 : 0;   // a track of no one: {track, on}
        }
        else if (what == "addAudioTrack")
        {
            // a new audio track of no one, as + Track makes it: {name} on the first free input and armed, or {name, left, right}
            trackInputAnswer = addAudioTrack (c["name"].toString(), c.hasProperty ("left") ? (int) c["left"] : Studio::firstFree,
                                              c.hasProperty ("right") ? (int) c["right"] : -1);
        }
        else if (what == "pretendInputs")
        {
            // the first {count} interface inputs are taken as there, whatever this Mac has (channelOf): with
            // inputSignal on each, a pair or a second input can be checked on a Mac with one input
            pretendInputs = jlimit (0, (int) StudioMix::mostDeviceInputs, (int) c["count"]);
            rebuild();
        }
        else if (what == "inputSignal")
        {
            // a made-up signal in place of an interface input, for the tracks that take it (a player's has `signal`):
            // {input, mode: off|silence|impulses|sine, period, delay, level, frequency}. At most StudioMix::mostTestInputs inputs.
            auto& mix = mixer();
            const auto channel = channelOf ((int) c["input"]);
            const auto modeName = c["mode"].toString();
            const auto mode = modeName == "silence" ? TestSignal::silence : modeName == "impulses" ? TestSignal::impulses
                            : modeName == "sine" ? TestSignal::sine : TestSignal::off;
            StudioMix::TestInput* slot = nullptr;

            for (auto& test : mix.testInputs)
                if (channel >= 0 && test.channel.load() == channel)
                    slot = &test;

            for (auto& test : mix.testInputs)
                if (slot == nullptr && channel >= 0 && mode != TestSignal::off && test.channel.load() < 0)
                    slot = &test;

            if (slot != nullptr)
            {
                slot->signal.period.store (jmax ((int64) 1, number ("period")));
                slot->signal.delay.store (number ("delay"));
                slot->signal.level.store (c.hasProperty ("level") ? (float) (double) c["level"] : 0.5f);
                slot->signal.frequency.store (c.hasProperty ("frequency") ? (float) (double) c["frequency"] : 440.0f);
                slot->signal.mode.store (mode);
                slot->channel.store (mode == TestSignal::off ? -1 : channel);
            }

            auto on = 0;

            for (auto& test : mix.testInputs)
                on += test.channel.load() >= 0 ? 1 : 0;

            mix.testInputsOn.store (on);
            trackInputAnswer = slot != nullptr ? 1 : 0;
        }
        else if (what == "trackMix")
        {
            // a track's level, pan, mute or solo through the one door the headers and strips use (Arrange::setTrackMix):
            // {track, name: gainDb|pan|mute|solo, value, same: a later step of the same drag}
            trackMixAnswer = owner.trackMixDoor != nullptr
                               && owner.trackMixDoor ((int) c["track"], c["name"].toString(), c["value"], (bool) c["same"]) ? 1 : 0;
        }
        else if (what == "importCloneHero")
        {
            // Import Clone Hero song...: {folder, member}; what it said is the state's "midiImport"
            owner.importCloneHero (File (c["folder"].toString()), (int) c["member"], midiImportAnswer);
        }
        else if (what == "importMidi")
        {
            // Import MIDI file... onto a player's MIDI track: {file, member}; what it said is the state's "midiImport"
            owner.importMidi (File (c["file"].toString()), (int) c["member"], midiImportAnswer);
        }
        else if (what == "arrange")
        {
            // the arrange view's own edits and what it lays out (Arrange::testDoor, which puts itself here while it lives):
            // {verb, ...}; its answer is the state's "arrange"
            arrangeAnswer = owner.arrangeDoor != nullptr ? owner.arrangeDoor (c) : var ("no arrange view");
        }
        else if (what == "dropMaster")
        {
            // test copies only: the Song master taken away, not undoably, so that a test can hear the song without it
            // (every song is given one again when it is next opened)
            if (const auto master = project.masterTrack(); master.isValid())
                project.tree.removeChild (master, nullptr);
        }
        else if (what == "click")          engine.setClick ((bool) c["on"]);
        else if (what == "setParent")      { project.beginEdit ("Move track"); project.setParent (track, project.trackWithId ((int) c["folder"])); }
        else if (what == "removeBandTake")
        {
            for (const auto& take : project.bandTakes())
                if ((int) intOf (take, ids::id) == (int) c["take"])
                {
                    project.beginEdit ("Remove band take");
                    project.removeBandTake (take);
                }
        }
        else if (what == "chooseBandTake")
        {
            for (const auto& take : project.bandTakes())
                if ((int) intOf (take, ids::id) == (int) c["take"])
                {
                    project.beginEdit ("Choose band take");
                    project.chooseBandTake (take);
                }
        }
        else if (what == "bandTempo")     engine.setBpm ((float) (double) c["bpm"]);           // the live room's own tempo control
        else if (what == "deviceNudge")   engine.deviceManager.sendChangeMessage();          // as when a device is plugged in somewhere else
        else if (what == "audition")      owner.audition ((int) c["member"], (int) c["note"], (int) c["vel"]);
        else if (what == "clearMessage")  owner.clearMessage();
        else if (what == "split")         { project.beginEdit ("Split"); project.splitClip (clip, number ("at")); }
        else if (what == "deviceClose")   engine.deviceManager.closeAudioDevice();          // as if the interface were unplugged
        else if (what == "deviceOpen")    engine.deviceManager.restartLastAudioDevice();
        else if (what == "capture")
        {
            // keeps what the main mix produces while the timeline rolls: {seconds} starts, {file} writes it out
            // ({mix: a player's id}: what that player's own mix sends to its output instead; nothing if they have no mix)
            if (c.hasProperty ("seconds"))
            {
                releaseTestCapture();
                const auto rate = deviceRate() > 0.0 ? deviceRate() : 48000.0;
                testCapture = std::make_unique<CaptureSink> (2, (int) (rate * jlimit (1.0, 1200.0, (double) c["seconds"])));
                testCapture->gate = (bool) c["always"] ? nullptr : &timeline.now.rolling;   // (always: stopped too, to hear a tail)

                if (! c.hasProperty ("mix"))
                {
                    engine.masterStage().mixSink.store (testCapture.get());
                }
                else if (auto* listener = engine.find ((int) c["mix"]); listener != nullptr && listener->mixIndex >= 0)
                {
                    engine.masterStage().monitorSinkMix.store (listener->mixIndex);
                    engine.masterStage().monitorSink.store (testCapture.get());
                }
            }
            else if (testCapture != nullptr)
            {
                engine.masterStage().mixSink.store (nullptr);
                engine.masterStage().monitorSink.store (nullptr);
                timeline.waitForAudioThread();
                AudioBuffer<float> all;
                const auto count = testCapture->pull (all);
                const File file (c["file"].toString());
                file.deleteFile();

                if (auto writer = wavWriter (file, deviceRate(), 2, 32))
                    writer->writeFromAudioSampleBuffer (all, 0, count);

                testCapture.reset();
            }
        }

        owner.sendChangeMessage();
    }

    //==========================================================================
    Studio& owner;
    Engine& engine;
    Timeline& timeline;
    Project project;
    AudioFormatManager formats;
    AudioThumbnailCache thumbnails { 128 };

    int countIn = 0;
    bool punch = false;
    int64 punchFrom = 0, punchTo = 0;

    int describeCount = 0;
    bool playing = false, wasRolling = false;
    int64 takeBeganAt = -1;          // a take ended and left playback going (a punch that ran its course): where the Stop that ends it puts the playhead. -1: nowhere
    bool closing = false;            // the Studio is going: a recording still ends cleanly, and nothing is located after it
    int trackMixAnswer = -1;         // test copies: what the one door said to the last "trackMix" (1 done, 0 refused, -1 never asked)
    int pretendInputs = 0;           // test copies: this many interface inputs are taken as there (channelOf)
    std::unique_ptr<MediaJobs> jobs; // the helper's jobs: importing and separating songs (Separation.h)
    var probeAnswer;                 // test copies: what the helper said of the last file asked about (probeFile)
    bool leavingOutBacking = false;  // an export without the backing song is being made: rebuild leaves out every track with `backing`
    Array<File> waitingSeparations;  // manifests to lay in this song once its take or export has ended (laySeparation)
    int partsPushedFor = -1;         // Project::timesOpened when the engine was last handed the song's stored part settings (pushSongParts)
    bool tappedSnapshot = false;     // the snapshot in use gives the players' mixes its tracks one by one (Snapshot::hasParts)
    std::map<int, std::shared_ptr<TapDelay>> tapDelays;   // by track id: what holds a track back for the players' mixes, for the tracks that need it
    int tapDelaysMade = 0;           // ...each with a number of its own (TapDelay::id)
    int tapHoldsGivenUp = 0;         // times the taps' hold was not answered in time (holdTaps)
    int backingAnswer = -1;          // test copies: what the last backing command said (importSong: the IMPORT's id; laySeparation: Studio::Laid; others 1 or 0)
    int trackInputAnswer = -1;       // test copies: what the last "trackInput", "trackMonitor", "armTrack" or "inputSignal" said (1 done, 0 refused), or the track "addAudioTrack" made
    bool anyInputHeard = false;      // some track's own input is heard in the snapshot in use (rebuild)
    bool inputsHeldByCaller = false; // the inputs' hold is the caller's (readyEffectsFor): rebuild takes none of its own
    bool bandPassArming = false;     // a band take has every other track disarmed for its pass: `armedBeforeBandPass` says what is heard
    std::map<int, bool> armedBeforeBandPass;
    bool everyInputMetered = false;  // someone is asking for every input's level (inputLevel): until two seconds after the last asking
    uint32 everyInputAskedAt = 0;
    uint64 meteredMask = 0;          // the StudioMix channels whose meters are on (pushMeteredInputs)
    std::array<float, StudioMix::inputChannels> inputLevels {};   // each input's meter as the timer last read it (readInputMeters)
    std::array<bool, StudioMix::inputChannels> inputClips {};     // and whether it has reached full scale since it was last cleared
    int inputHoldsGivenUp = 0;       // times the inputs' hold was not answered in time (holdInputs)
    var arrangeAnswer;               // test copies: what the arrange view answered to the last "arrange"
    String midiImportAnswer;         // test copies: what the last "importMidi" said
    int auditionTrack = 0;           // a take heard alone on this track (0: none): its clips, in place of what it plays
    std::set<int> auditionClips;
    int64 droppedInLastTake = 0;     // samples the last take's taps had no room for (silence stands in their place): for the test's figures
    bool heldForBand = false;        // a project opened while the band's transport ran: silent until the next stop
    int64 blocksSeen = 0;            // to notice the audio device stopping while we think we are playing
    uint32 blocksSeenAt = 0;
    int64 playBegan = 0;
    bool ownChange = false;          // we are changing the band's tempo to match the project's, or the other way round
    uint32 lastEdit = 0;
    String notice, lastLatency, lastExport, builtFor;
    uint32 saveRetryIn = 0, nextSaveAt = 0, spaceCheckedAt = 0;   // a save that failed is tried again later, not at once
    int64 bytesPerSecond = 0;
    int saveAttempts = 0;
    StringArray tabs;                // the songs kept as tabs, in order (project names)
    String currentTab;               // the open one, as the tabs last knew it
    double lastSwitchMs = 0.0;
    bool preparingBand = false;      // inside recordBand's one edit: nothing begins another
    bool layingBand = false;         // the clips being laid are a band take's
    Array<ValueTree> laidForBand;
    bool journalDone = false;        // the journal's takes are on the timeline: it goes once the project is safely saved

    /** How much of the disk is never recorded into (a full disk stops more than the recording). */
    static int64 headroomBytes()
    {
        const auto test = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_HEADROOM_MB", {});
        const auto megabytes = test.isNotEmpty() && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty() ? test.getLargeIntValue() : 200;
        return megabytes * 1024 * 1024;
    }
    StringArray problems;

    std::map<String, std::weak_ptr<Source>> sources;
    std::map<int, std::shared_ptr<TrackState>> trackStates;
    std::unique_ptr<Recording> recording;
    std::unique_ptr<Export> exporting;
    std::unique_ptr<CaptureSink> testCapture;
};

//==============================================================================
Studio::Studio (Engine& engine) : impl (std::make_unique<Impl> (*this, engine)) {}
Studio::~Studio() = default;

Project& Studio::project()                     { return impl->project; }
File Studio::projectsFolder() const            { return impl->projectsFolder(); }

File Studio::exportsFolder() const
{
    const auto music = impl->engine.recordingsFolder();
    return impl->project.folder() != File() ? music.getChildFile (File::createLegalFileName (impl->project.name())) : music;
}
bool Studio::newProject (const String& name)   { return impl->newProject (name); }
bool Studio::openProject (const String& name)  { return impl->openProject (name); }

void Studio::saveProject()
{
    if (impl->project.folder() != File())
        impl->project.save();
}

void Studio::play()                            { impl->play(); }
void Studio::stop()                            { impl->stop(); }
void Studio::record()                          { impl->record(); }
bool Studio::isPlaying() const                 { return impl->playing; }
bool Studio::isRecording() const               { return impl->recording != nullptr; }
bool Studio::isCountingIn() const              { return impl->timeline.isCountingIn(); }
int64 Studio::position() const                 { return impl->timeline.position(); }
void Studio::locate (int64 position)           { impl->locate (position); }

void Studio::setCountInBars (int bars)
{
    impl->countIn = jlimit (0, 4, bars);
    impl->writeSettings();
    sendChangeMessage();
}

int Studio::countInBars() const                { return impl->countIn; }

void Studio::setPunch (int64 from, int64 to, bool on)
{
    impl->punchFrom = jmax ((int64) 0, jmin (from, to));
    impl->punchTo = jmax (from, to);
    impl->punch = on && impl->punchTo > impl->punchFrom;
    sendChangeMessage();
}

bool Studio::punchOn() const                   { return impl->punch; }
int64 Studio::punchStart() const               { return impl->punchFrom; }
int64 Studio::punchEnd() const                 { return impl->punchTo; }

Array<PluginDescription> Studio::effectChoices() const              { return impl->engine.effectChoices(); }
bool Studio::addEffect (int trackId, const PluginDescription& d)     { return impl->addEffect (trackId, d); }
void Studio::removeEffect (int effectId)                             { impl->removeEffect (effectId); }
bool Studio::loadEffectAgain (int effectId)                          { return impl->loadEffectAgain (effectId); }
void Studio::moveEffect (int effectId, int by)                       { impl->moveEffect (effectId, by); }
int Studio::outputPairsOf (const ValueTree& track) const
{
    auto* m = impl->memberWithUid (textOf (track, ids::member));
    return m != nullptr ? m->outputPairs() : 1;
}
Array<int> Studio::outputsInUse (const ValueTree& track) const
{
    auto* m = impl->memberWithUid (textOf (track, ids::member));
    return m != nullptr ? impl->outputsInUse (*m) : Array<int>();
}
int Studio::addOutputTracks (const ValueTree& beside, const Array<int>& pairs)   { return impl->addOutputTracks (beside, pairs); }
void Studio::setEffectBypassed (int effectId, bool bypassed)         { impl->setEffectBypassed (effectId, bypassed); }
void Studio::openEffect (int effectId)                               { impl->openEffect (effectId); }
void Studio::closeEffectWindow (int effectId)                        { impl->closeEffectWindow (effectId); }
bool Studio::effectInOwnWindow (int effectId) const                  { const auto e = impl->effects.find (effectId); return e != impl->effects.end() && e->second->window != nullptr; }
void Studio::setEffectInPanel (int effectId)                         { impl->setEffectInPanel (effectId); }
std::shared_ptr<AudioProcessor> Studio::effectProcessor (int effectId) const   { const auto e = impl->effects.find (effectId); return e != impl->effects.end() ? std::shared_ptr<AudioProcessor> (e->second->plugin) : nullptr; }
String Studio::effectStatus (int effectId) const                     { return impl->effectStatus (effectId); }

Array<ValueTree> Studio::tracksFor (int memberId)        { return impl->tracksFor (memberId); }
void Studio::armMember (int memberId, bool armed, bool inBandFolder)   { impl->armMember (memberId, armed, inBandFolder); }

bool Studio::auditionTake (int trackId, const Array<int>& clipIds)   { return impl->auditionTake (trackId, clipIds); }
void Studio::endAudition()                                           { impl->endAudition(); }
int Studio::auditionedTrack() const                                  { return impl->auditionTrack; }

bool Studio::setTrackInput (int trackId, int left, int right)   { return impl->setTrackInput (trackId, left, right); }
bool Studio::setTrackMonitor (int trackId, Monitor monitor)     { return impl->setTrackMonitor (trackId, monitor); }
bool Studio::canRecord (const ValueTree& track) const           { return impl->canRecord (track); }
bool Studio::armTrack (int trackId, bool armed)                 { return impl->armTrack (trackId, armed); }
int Studio::addAudioTrack (const String& name, int left, int right)   { return impl->addAudioTrack (name, left, right); }
int Studio::firstFreeInput() const                              { return impl->firstFreeInput(); }
int Studio::interfaceInputs() const                             { return impl->interfaceInputs(); }
String Studio::trackInputProblem (int trackId) const            { return impl->trackInputProblem (impl->project.trackWithId (trackId)); }
String Studio::trackInputSharedWith (int trackId) const         { return impl->trackInputSharedWith (impl->project.trackWithId (trackId)); }
bool Studio::trackInputHeard (int trackId) const                { return impl->inputHeard (impl->project.trackWithId (trackId)); }
float Studio::trackInputLevel (int trackId) const               { return impl->trackInputLevel (impl->project.trackWithId (trackId)); }
float Studio::inputLevel (int input) const                      { return impl->inputLevel (input); }
bool Studio::inputClipped (int input) const                     { return impl->inputClipped (input); }
void Studio::clearInputClips()                                  { impl->inputClips.fill (false); }

int Studio::trackInputDelay (int trackId) const
{
    const auto track = impl->project.trackWithId (trackId);
    return impl->project.takesInput (track) ? impl->effectLatencyOf (track) : 0;
}

float Studio::trackLevel (int trackId) const
{
    const auto found = impl->trackStates.find (trackId);
    return found != impl->trackStates.end() ? jlimit (0.0f, 1.0f, found->second->peak.exchange (0.0f)) : 0.0f;
}

AudioThumbnailCache& Studio::thumbnails()      { return impl->thumbnails; }
AudioFormatManager& Studio::formats()          { return impl->formats; }

bool Studio::exportMix (const File& folder, int64 from, int64 to, bool stemsToo,
                        std::function<bool (double)> progress, std::function<void (bool ok, String message)> finished,
                        bool includeBacking)
{
    return impl->exportMix (folder, from, to, stemsToo, std::move (progress), std::move (finished), includeBacking);
}

int Studio::importSong (const Import& file, bool intoNewSong)      { return impl->importSong (file, intoNewSong); }
Studio::Laid Studio::laySeparation (const File& manifest)            { return impl->laySeparation (manifest); }
void Studio::readFileFacts (const File& f, std::function<void (FileFacts)> then)  { impl->jobs->probe (f, std::move (then)); }
Studio::SeparateSetup Studio::separateSetup() const
{
    const auto s = impl->jobs->setup();
    return s == MediaJobs::Setup::ready ? SeparateSetup::ready : s == MediaJobs::Setup::damaged ? SeparateSetup::damaged : SeparateSetup::notSetUp;
}
bool Studio::canImport() const                                      { return impl->jobs->helper().existsAsFile(); }
String Studio::separateTime (double seconds) const                  { return impl->jobs->timeWords (seconds); }
int64 Studio::separateBytes (double seconds, int channels, bool alsoImport, int parts) const
{
    return impl->jobs->bytesToSeparate (seconds, channels, impl->project.sampleRate() > 0.0 ? impl->project.sampleRate() : 48000.0, alsoImport, parts);
}
int64 Studio::freeBytes() const                                     { return impl->jobs->freeBytes (impl->projectsFolder().exists() ? impl->projectsFolder() : impl->engine.dataFolder()); }
std::vector<std::pair<int, String>> Studio::midiPlayers() const
{
    std::vector<std::pair<int, String>> players;

    for (auto* m : impl->engine.members)
        if (m->type == InstrumentType::drums || m->type == InstrumentType::keys || m->isInstrumentPlugin())
        {
            auto* holder = m->ownerId != 0 ? impl->engine.find (m->ownerId) : m;
            players.push_back ({ m->id, (holder != nullptr ? holder->name : m->name) + String::fromUTF8 (" \u00b7 ") + impl->engine.instrumentName (*m) });
        }

    return players;
}

bool Studio::importMidi (const File& file, int memberId, String& said)
{
    auto& project = impl->project;
    const auto name = file.getFileNameWithoutExtension();

    if (impl->recording != nullptr)
    {
        said = "Stop recording first, then import.";
        return false;
    }

    auto* m = impl->engine.find (memberId);

    if (m == nullptr || ! (m->type == InstrumentType::drums || m->type == InstrumentType::keys || m->isInstrumentPlugin()))
    {
        said = "That player's instrument doesn't play MIDI.";
        return false;
    }

    MidiFile midi;
    FileInputStream in (file);

    if (! in.openedOk() || ! midi.readFrom (in, true))
    {
        said = "Can't read " + file.getFileName() + " as a MIDI file.";
        return false;
    }

    midi.convertTimestampTicksToSeconds();   // (through the file's own tempo changes)
    MidiMessageSequence all;

    for (int i = 0; i < midi.getNumTracks(); ++i)
        all.addSequence (*midi.getTrack (i), 0.0);

    all.updateMatchedPairs();
    const auto rate = project.sampleRate() > 0.0 ? project.sampleRate() : 48000.0;
    auto samplesAt = [rate] (double seconds) { return (int64) std::llround (jmax (0.0, seconds) * rate); };

    std::vector<MidiNote> notes;
    std::vector<MidiControl> controls;
    int64 end = 0;

    for (int i = 0; i < all.getNumEvents(); ++i)
    {
        const auto* e = all.getEventPointer (i);
        const auto& msg = e->message;

        if (msg.isNoteOn())
        {
            const auto t = samplesAt (msg.getTimeStamp());
            const auto off = e->noteOffObject != nullptr ? samplesAt (e->noteOffObject->message.getTimeStamp()) : t + samplesAt (0.1);
            notes.push_back ({ t, jmax ((int64) 1, off - t), msg.getNoteNumber(), jlimit (1, 127, (int) msg.getVelocity()), msg.getChannel() });
            end = jmax (end, t + jmax ((int64) 1, off - t));
        }
        else if (msg.isController())
        {
            controls.push_back ({ samplesAt (msg.getTimeStamp()), msg.getControllerNumber(), msg.getControllerValue(), msg.getChannel() });
            end = jmax (end, controls.back().t + 1);
        }
    }

    if (notes.empty())
    {
        said = file.getFileName() + " has no notes.";
        return false;
    }

    return impl->layMidi (memberId, name, notes, controls, end, "Import MIDI file", said);
}

bool Studio::importCloneHero (const File& folder, int drummerId, String& said)   { return impl->importCloneHero (folder, drummerId, said); }

bool Studio::importAudio (const File& f, bool intoNewSong, const String& name, bool separate, PartsWanted parts)
                                                                    { return impl->importAudio (f, intoNewSong, name, separate, parts); }
bool Studio::separateImport (int importId, PartsWanted parts)       { return impl->separateImport (importId, parts); }
int Studio::importOfClip (int clipId) const                         { return impl->importOfClip (clipId); }
Separating Studio::separating (int importId) const                  { return impl->separating (importId); }
Separating Studio::separatingNow() const                            { return impl->jobs->now(); }
bool Studio::cancelSeparating (int importId)
{
    return importId == 0 ? impl->jobs->cancel ({}, {}) : impl->jobs->cancel (impl->project.folder(), impl->importFile (importId));
}
bool Studio::carryOnSeparating (int importId)                       { return impl->jobs->carryOn (impl->project.folder(), impl->importFile (importId)); }
bool Studio::startSeparatingAgain (int importId)                    { return impl->jobs->startAgain (impl->project.folder(), impl->importFile (importId)); }
bool Studio::removeSeparating (int importId)                        { return impl->jobs->remove (impl->project.folder(), impl->importFile (importId)); }
StringArray Studio::playersWithoutPart (const String& part) const   { return impl->playersWithoutPart (part); }
bool Studio::mixPartsLikeOtherTracks (int importId)                 { return impl->mixPartsLikeOtherTracks (importId); }
bool Studio::leavePartsOutAgain (int importId)                      { return impl->leavePartsOutAgain (importId); }
bool Studio::setTrackPart (int trackId, const String& part)         { return impl->setTrackPart (trackId, part); }
String Studio::whyClipFixed (int clipId) const                      { return impl->project.whyFixed (impl->project.clipWithId (clipId)); }

bool Studio::isExporting() const               { return impl->exporting != nullptr; }

String Studio::message() const                 { return impl->notice; }
void Studio::clearMessage()                    { impl->tell ({}); }

void Studio::audition (int memberId, int note, int velocity)
{
    if (auto* m = impl->engine.find (memberId); m != nullptr && m->feedNode != nullptr)
        static_cast<MemberFeed*> (m->feedNode->getProcessor())->audition (jlimit (0, 127, note), jlimit (1, 127, velocity));
}

bool Studio::takeSoFar (int trackId, TakeSoFar& info, int firstPeak, std::vector<float>& minima, std::vector<float>& maxima) const
{
    return impl->takeSoFar (trackId, info, firstPeak, minima, maxima);
}
}

namespace studio
{
StringArray Studio::songTabs() const                 { impl->syncTabs(); return impl->tabs; }
String Studio::currentSong() const                   { return impl->project.name(); }
bool Studio::newSong (const String& name)            { return impl->newSong (name); }
bool Studio::switchSong (const String& name)         { return impl->switchSong (name); }
bool Studio::renameSong (const String& newName)      { return impl->renameSong (newName); }
void Studio::closeSongTab (const String& name)       { impl->closeSongTab (name); }
void Studio::moveSongTab (const String& name, int toIndex)   { impl->moveSongTab (name, toIndex); }
bool Studio::deleteSong (const String& name)         { return impl->deleteSong (name); }
bool Studio::recordBand()                            { return impl->recordBand(); }
Studio::RecordTarget Studio::recordTarget() const    { return impl->recordTarget(); }
bool Studio::recordTake()                            { return impl->recordTake(); }
bool Studio::isRecordingBand() const                 { return impl->recording != nullptr && impl->recording->band; }
bool Studio::isRecordingMember (const String& uid) const     { return impl->isRecordingMember (uid); }
bool Studio::wouldRecordInBandTake (const String& uid) const { return impl->wouldRecordInBandTake (uid); }
String Studio::notChosen (const Member& m)                   { return Impl::notChosen (m); }
ValueTree Studio::bandFolder (bool createIfMissing)  { return impl->bandFolder (createIfMissing); }

bool Studio::canUndo() const                         { return ! isRecording() && impl->project.undo.canUndo(); }
bool Studio::canRedo() const                         { return ! isRecording() && impl->project.undo.canRedo(); }
bool Studio::undo()                                  { return impl->undoOrRedo (true); }
bool Studio::redo()                                  { return impl->undoOrRedo (false); }
String Studio::recordingTakeName() const             { return impl->recordingTakeName(); }
}
