#pragma once
#include <string>
#include <vector>

namespace mb {

struct Track {
    std::string title;       // e.g. "Imperial March"
    std::string author;      // e.g. "John Williams"
    std::string franchise;   // e.g. "Star Wars"
    std::string category;    // e.g. "Movies"
    std::string path;        // absolute path to the .mid file
};

// Scan rootDir (the "midi/" folder) recursively.
// Expects:  <root>/<Category>/<Franchise>/<Author> - <Title>.mid
std::vector<Track> loadTracks(const std::string& rootDir);

// Returns sorted unique category names present in the library.
std::vector<std::string> categories(const std::vector<Track>& tracks);

// Returns sorted unique franchise names within a category.
std::vector<std::string> franchises(const std::vector<Track>& tracks,
                                    const std::string& category);

// Returns all tracks matching category + franchise.
std::vector<Track> filter(const std::vector<Track>& tracks,
                          const std::string& category,
                          const std::string& franchise);

} // namespace mb
