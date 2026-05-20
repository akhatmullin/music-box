#include "cli/Menu.h"
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

// Locate the midi/ directory relative to the binary or cwd.
static std::string findMidiRoot() {
    namespace fs = std::filesystem;

    // Path of the running executable
    std::error_code ec;
    auto exe = fs::read_symlink("/proc/self/exe", ec);
    if (ec) exe = fs::current_path(); // fallback on non-Linux

    std::vector<fs::path> candidates = {
        fs::path(exe).parent_path() / "midi",
        fs::current_path() / "midi",
        fs::path(exe).parent_path().parent_path() / "midi",
    };
    for (auto& c : candidates)
        if (fs::is_directory(c)) return c.string();

    return "midi"; // last resort relative path
}

int main() {
    try {
        std::string root = findMidiRoot();
        mb::Menu menu(root);
        menu.run();
    } catch (const std::exception& e) {
        fprintf(stderr, "Fatal: %s\n", e.what());
        return 1;
    }
    return 0;
}
