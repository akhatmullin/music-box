#include "TrackLibrary.h"
#include <algorithm>
#include <filesystem>
#include <set>

namespace fs = std::filesystem;

namespace mb {

// Parse "Author - Title" (split on first " - ").
static std::pair<std::string,std::string> parseFilename(const std::string& stem) {
    auto pos = stem.find(" - ");
    if (pos == std::string::npos)
        return {"", stem};
    return {stem.substr(0, pos), stem.substr(pos + 3)};
}

std::vector<Track> loadTracks(const std::string& rootDir) {
    std::vector<Track> result;
    std::error_code ec;

    for (auto& catEntry : fs::directory_iterator(rootDir, ec)) {
        if (!catEntry.is_directory()) continue;
        std::string category = catEntry.path().filename().string();

        for (auto& frEntry : fs::directory_iterator(catEntry.path(), ec)) {
            if (!frEntry.is_directory()) continue;
            std::string franchise = frEntry.path().filename().string();

            for (auto& fileEntry : fs::directory_iterator(frEntry.path(), ec)) {
                if (!fileEntry.is_regular_file()) continue;
                if (fileEntry.path().extension() != ".mid") continue;

                std::string stem = fileEntry.path().stem().string();
                auto [author, title] = parseFilename(stem);

                result.push_back({
                    title, author, franchise, category,
                    fileEntry.path().string()
                });
            }
        }
    }

    std::sort(result.begin(), result.end(), [](const Track& a, const Track& b) {
        if (a.category  != b.category)  return a.category  < b.category;
        if (a.franchise != b.franchise) return a.franchise < b.franchise;
        return a.title < b.title;
    });

    return result;
}

std::vector<std::string> categories(const std::vector<Track>& tracks) {
    std::set<std::string> seen;
    std::vector<std::string> result;
    for (auto& t : tracks)
        if (seen.insert(t.category).second)
            result.push_back(t.category);
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<std::string> franchises(const std::vector<Track>& tracks,
                                    const std::string& category) {
    std::set<std::string> seen;
    std::vector<std::string> result;
    for (auto& t : tracks)
        if (t.category == category && seen.insert(t.franchise).second)
            result.push_back(t.franchise);
    std::sort(result.begin(), result.end());
    return result;
}

std::vector<Track> filter(const std::vector<Track>& tracks,
                          const std::string& category,
                          const std::string& franchise) {
    std::vector<Track> result;
    for (auto& t : tracks)
        if (t.category == category && t.franchise == franchise)
            result.push_back(t);
    return result;
}

} // namespace mb
