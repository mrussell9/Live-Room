#pragma once

#include <JuceHeader.h>

/** The pictures of the recordings.

    Drawing an hour of audio on sixteen tracks has to cost the same as drawing ten seconds of it, so each
    recording's peaks are kept at several resolutions (every level a quarter of the one below): whatever the
    zoom, a column of pixels reads a handful of values. Files are read on background threads, never on the
    message thread, and a file can be drawn while it is still being read. The finished peaks are kept beside
    the project (<project>/peaks/), so opening it again does not read the audio again.
*/
namespace studio
{
class PeakFile final
{
public:
    enum class State { loading, ready, missing };

    explicit PeakFile (const File& f)  : file (f) {}

    const File file;
    std::atomic<State> state { State::loading };
    std::atomic<double> sampleRate { 0.0 };
    std::atomic<int64> lengthInSamples { 0 };

    /** The lowest and highest sample between two places in the file (in the file's own samples), -1..1.
        False if that stretch has not been read yet.
    */
    bool range (double from, double to, float& lowest, float& highest) const noexcept;

    /** How much of the file can be drawn so far, 0..1. */
    float progress() const noexcept;

private:
    friend class PeakStore;
    static constexpr int basePoint = 256;      // samples to a point at the finest level
    static constexpr int numLevels = 7;        // 256, 1024 ... 1048576 samples to a point

    struct Level
    {
        std::vector<int8> lowest, highest;
        int64 samplesPerPoint = 0;
    };

    std::array<Level, numLevels> levels;
    std::atomic<int> levelsReady { 0 };        // how many of them the message thread may read
    std::atomic<int64> pointsDone { 0 };       // of the finest level, while the file is being read
    std::atomic<bool> abandoned { false };
    std::atomic<double> firstDataAt { 0.0 }, readyAt { 0.0 };   // when (millisecond counter): for the developer's read-out
    Time modified;                             // of the audio file when it was read, to notice it changing
    int64 size = 0;

    bool readSaved (const File& saved);
    void writeSaved (const File& saved) const;
    void buildCoarserLevels();
    void load (AudioFormatManager&);           // on a background thread
    File savedFile() const;
};

//==============================================================================
class PeakStore final : private Timer
{
public:
    explicit PeakStore (AudioFormatManager&);
    ~PeakStore() override;

    /** The peaks of a recording, which start being read if they haven't been. Never blocks. */
    std::shared_ptr<PeakFile> get (const File&);
    void clear();                              // when another project is opened

    std::function<void()> onProgress;          // more of some file can be drawn

    // How long reading took, for the developer's read-out: from the first file being asked for to the first
    // picture that could be drawn, and to the last file being finished (0 while any is still being read).
    double firstPictureMs() const;
    double allPicturesMs() const;

private:
    void timerCallback() override;

    AudioFormatManager& formats;
    ThreadPool pool { ThreadPoolOptions().withThreadName ("Studio peaks").withNumberOfThreads (2) };
    std::map<String, std::shared_ptr<PeakFile>> files;
    int64 lastSeen = -1;
    double began = 0.0;
};
}
