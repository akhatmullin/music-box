#pragma once
#include "TrackLibrary.h"
#include "player/MidiPlayer.h"
#include "cli/Terminal.h"
#include <string>
#include <vector>

namespace mb {

class Menu {
public:
    explicit Menu(const std::string& midiRoot);
    void run();   // blocks until user quits

private:
    enum class Screen { Categories, Franchises, Tracks, NowPlaying };

    void drawCategories();
    void drawFranchises();
    void drawTracks();
    void drawNowPlaying();

    // Returns true to keep running, false to go back one level.
    bool handleCategories(Key k);
    bool handleFranchises(Key k);
    bool handleTracks(Key k);
    bool handleNowPlaying(Key k);

    void startTrack(const Track& t);

    std::vector<Track>       library_;
    std::vector<std::string> cats_;
    std::vector<std::string> frs_;
    std::vector<Track>       trackList_;

    Screen screen_ = Screen::Categories;
    int    sel_    = 0;

    std::string curCat_, curFr_;
    Track       curTrack_;

    MidiPlayer player_;
};

} // namespace mb
