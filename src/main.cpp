#include "cli/Menu.h"
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#elif defined(__APPLE__)
#  include <mach-o/dyld.h>
#endif

#ifndef MB_VERSION
#  define MB_VERSION "dev"
#endif

namespace fs = std::filesystem;

// Absolute path of the running executable, with symlinks resolved
// (so ~/.local/bin/music-box → ~/Applications/Music Box/music-box works).
// Returns an empty path if it cannot be determined.
static fs::path executablePath() {
    std::error_code ec;
    fs::path p;
#if defined(_WIN32)
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        DWORD n = GetModuleFileNameW(nullptr, buf.data(), (DWORD)buf.size());
        if (n == 0) return {};
        if (n < buf.size()) { p = fs::path(std::wstring(buf.data(), n)); break; }
        buf.resize(buf.size() * 2);
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buf(size + 1, '\0');
    if (_NSGetExecutablePath(buf.data(), &size) != 0) return {};
    p = fs::path(buf.data());
#else
    p = fs::read_symlink("/proc/self/exe", ec);
    if (ec) return {};
#endif
    fs::path c = fs::canonical(p, ec);
    return ec ? p : c;
}

// Locate the midi/ library. Checked in order:
//   <exe dir>/midi                  build dir, portable archive, install.sh
//   <exe dir>/../share/music-box/midi  `cmake --install` layout
//   <cwd>/midi                      running from the source tree
static std::string findMidiRoot() {
    std::vector<fs::path> candidates;
    fs::path exe = executablePath();
    if (!exe.empty()) {
        fs::path dir = exe.parent_path();
        candidates.push_back(dir / "midi");
        candidates.push_back(dir.parent_path() / "share" / "music-box" / "midi");
    }
    std::error_code ec;
    fs::path cwd = fs::current_path(ec);
    if (!ec) candidates.push_back(cwd / "midi");

    for (auto& c : candidates)
        if (fs::is_directory(c, ec)) return c.string();

    return "midi"; // last resort relative path
}

static void printHelp() {
    std::printf(
        "Music Box %s - FM-synthesized movie, TV and game themes\n"
        "\n"
        "Usage: music-box [--version | --help]\n"
        "\n"
        "Run without arguments to open the player.\n"
        "Controls: arrows navigate, Enter open/play, Space pause, Esc back, Q quit.\n",
        MB_VERSION);
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--version") || !std::strcmp(argv[i], "-v")) {
            std::printf("Music Box %s\n", MB_VERSION);
            return 0;
        }
        if (!std::strcmp(argv[i], "--help") || !std::strcmp(argv[i], "-h")) {
            printHelp();
            return 0;
        }
        std::fprintf(stderr, "Unknown option: %s\n\n", argv[i]);
        printHelp();
        return 2;
    }

    try {
        std::string root = findMidiRoot();
        mb::Menu menu(root);
        menu.run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal: %s\n", e.what());
        return 1;
    }
    return 0;
}
