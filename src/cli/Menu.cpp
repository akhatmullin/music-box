#include "Menu.h"
#include "ANSI.h"
#include "Terminal.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

namespace mb {

using namespace ansi;

// Inner width between the two │ borders — set at startup from the terminal.
// Every content line must produce exactly this many visible characters.
static int BOX_W = 52;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Count visible columns in a UTF-8 string (1 per code point, skip continuations).
static int visLen(const std::string& s) {
    int n = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80) ++n;
    return n;
}

// Truncate to at most maxVis visible characters, appending "…" if shortened.
static std::string truncate(const std::string& s, int maxVis) {
    if (visLen(s) <= maxVis) return s;
    int n = 0;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char byte = s[i];
        if ((byte & 0xC0) != 0x80) {
            if (n == maxVis - 1) break;
            ++n;
        }
        ++i;
    }
    return s.substr(0, i) + "\xe2\x80\xa6";  // U+2026 HORIZONTAL ELLIPSIS
}

// One content row.  Layout: ║  <text>  ║  (2-col left and right margins)
// The usable content area is BOX_W-4 columns.
// Selected items are bold + bright cyan; unselected are plain white.
static void printLine(const std::string& content, bool selected = false) {
    std::string c = truncate(content, BOX_W - 4);
    int clen = visLen(c);
    int pad  = std::max(0, BOX_W - 4 - clen);   // space between content and right margin

    if (selected)
        printf("%s%s%s" "\033[1;96m" "  %s%*s  " "\033[0m" "%s%s%s\n",
               CYAN, V, RESET,
               c.c_str(), pad, "",
               CYAN, V, RESET);
    else
        printf("%s%s%s" "\033[37m"   "  %s%*s  " "\033[0m" "%s%s%s\n",
               CYAN, V, RESET,
               c.c_str(), pad, "",
               CYAN, V, RESET);
}

// Empty bordered row (BOX_W spaces between the borders).
static void printBlank() {
    printf("%s%s%s%*s%s%s%s\n", CYAN, V, RESET, BOX_W, "", CYAN, V, RESET);
}

static void printSep() {
    printf("%s%s", CYAN, ML);
    for (int i = 0; i < BOX_W; ++i) printf("%s", H);
    printf("%s%s\n", MR, RESET);
}

static void printHeader(const std::string& breadcrumb = "") {
    // Redraw in place: home the cursor and overwrite the previous frame rather
    // than clearing the screen. A per-frame \033[2J blanks the terminal before
    // the repaint lands, which reads as a flicker (most visible on the Now
    // Playing screen, redrawn ~12×/s). printFooter() erases any leftover tail.
    printf("%s", HOME);
    printf("%s%s", CYAN, TL);
    for (int i = 0; i < BOX_W; ++i) printf("%s", H);
    printf("%s\n", TR);

    // "  ♪  Music Box" = 14 visible cols; 2-col right margin = BOX_W - 16 padding.
    printf("%s%s  %s♪  Music Box%s%*s  %s%s\n",
           V, BOLD, BCYAN, RESET,
           BOX_W - 16, "", CYAN, V);

    if (!breadcrumb.empty()) {
        std::string b = truncate(breadcrumb, BOX_W - 4);
        int blen = visLen(b);
        int pad  = std::max(0, BOX_W - 4 - blen);
        printf("%s%s%s" "\033[2m" "  %s%*s  " "\033[0m" "%s%s%s\n",
               CYAN, V, RESET,
               b.c_str(), pad, "",
               CYAN, V, RESET);
    }

    printf("%s", ML);
    for (int i = 0; i < BOX_W; ++i) printf("%s", H);
    printf("%s%s\n", MR, RESET);
}

static void printFooter(const std::string& hint) {
    printSep();

    int hlen = visLen(hint);
    int pad  = std::max(0, BOX_W - 4 - hlen);
    printf("%s%s%s" "\033[2m" "  %s%*s  " "\033[0m" "%s%s%s\n",
           CYAN, V, RESET,
           hint.c_str(), pad, "",
           CYAN, V, RESET);

    printf("%s%s", CYAN, BL);
    for (int i = 0; i < BOX_W; ++i) printf("%s", H);
    printf("%s%s", BR, RESET);

    // Erase any rows left over from a previous, taller frame (e.g. a long track
    // list giving way to the Now Playing screen). No trailing newline, so the
    // box never scrolls a full-height terminal and HOME stays aligned.
    printf("%s", CLEAR_DOWN);
    fflush(stdout);   // emit the whole frame as one write → no partial repaint
}

// ---------------------------------------------------------------------------
// Menu
// ---------------------------------------------------------------------------

Menu::Menu(const std::string& midiRoot) {
    // Fill the terminal leaving a 2-column margin on each side.
    int tw = terminalWidth();
    BOX_W  = std::max(44, std::min(tw - 4, 120));

    library_ = loadTracks(midiRoot);
    cats_    = categories(library_);
}

void Menu::run() {
    enableRawMode();

    // Fully buffer stdout so each frame is flushed (in printFooter) as a single
    // write instead of trickling out line by line — the other half of a
    // flicker-free repaint. Clear the screen exactly once up front; every later
    // frame just homes and overwrites.
    static char outBuf[1 << 16];
    setvbuf(stdout, outBuf, _IOFBF, sizeof(outBuf));

    printf("%s%s", HIDE_CURSOR, CLEAR_SCREEN);

    drawCategories();

    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        Key k = readKeyNonBlocking();

        bool cont = true;
        switch (screen_) {
        case Screen::Categories: cont = handleCategories(k); break;
        case Screen::Franchises: cont = handleFranchises(k); break;
        case Screen::Tracks:     cont = handleTracks(k);     break;
        case Screen::NowPlaying: cont = handleNowPlaying(k); break;
        }
        if (!cont) break;
    }

    player_.stop();
    printf("%s", SHOW_CURSOR);
    disableRawMode();
    printf("%s\n  %sBye!%s\n", CLEAR_SCREEN, CYAN, RESET);
    fflush(stdout);
}

// ---------------------------------------------------------------------------
// Draw screens
// ---------------------------------------------------------------------------

void Menu::drawCategories() {
    printHeader();
    printBlank();
    for (int i = 0; i < (int)cats_.size(); ++i)
        printLine(cats_[i], i == sel_);
    printBlank();
    printFooter("↑↓ navigate   Enter open   Q quit");
}

void Menu::drawFranchises() {
    printHeader(curCat_);
    printBlank();
    for (int i = 0; i < (int)frs_.size(); ++i)
        printLine(frs_[i], i == sel_);
    printBlank();
    printFooter("↑↓ navigate   Enter open   Esc back   Q quit");
}

void Menu::drawTracks() {
    printHeader(curCat_ + " / " + curFr_);
    printBlank();
    for (int i = 0; i < (int)trackList_.size(); ++i) {
        auto& t = trackList_[i];
        std::string label = t.author.empty()
            ? t.title
            : t.author + " \xe2\x80\x94 " + t.title;  // em-dash
        printLine(label, i == sel_);
    }
    printBlank();
    printFooter("↑↓ navigate   Enter play   Esc back   Q quit");
}

static std::string fmtTime(double sec) {
    if (sec < 0) sec = 0;
    int m = (int)sec / 60;
    int s = (int)sec % 60;
    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d", m, s);
    return buf;
}

void Menu::drawNowPlaying() {
    printHeader();
    printBlank();

    std::string label = curTrack_.author.empty()
        ? curTrack_.title
        : curTrack_.author + " \xe2\x80\x94 " + curTrack_.title;
    printLine(label);
    printLine(curTrack_.category + "  /  " + curTrack_.franchise);

    printBlank();
    printSep();
    printBlank();

    double pos = player_.positionSeconds();
    double dur = player_.durationSeconds();
    printLine(fmtTime(pos) + " / " + fmtTime(dur));

    // Progress bar: [####░░░░░░░]
    // content area = BOX_W-4; bar = "[" + barW + "]" so barW = BOX_W-6
    int barW   = BOX_W - 6;
    double frac = (dur > 0) ? std::min(pos / dur, 1.0) : 0.0;
    int filled  = (int)(frac * barW);
    std::string bar = "[";
    for (int i = 0; i < barW; ++i)
        bar += (i < filled ? "\xe2\x96\x88" : "\xe2\x96\x91");  // █ / ░
    bar += "]";
    printLine(bar);

    printBlank();
    printLine(player_.isPaused() ? "  || PAUSED" : "  >> PLAYING");
    printBlank();
    printFooter("Space pause   Esc back   Q quit");
}

// ---------------------------------------------------------------------------
// Key handlers
// ---------------------------------------------------------------------------

bool Menu::handleCategories(Key k) {
    int n = (int)cats_.size();
    switch (k) {
    case Key::Quit: case Key::Escape: return false;
    case Key::Up:   sel_ = (sel_ - 1 + n) % n; drawCategories(); break;
    case Key::Down: sel_ = (sel_ + 1)     % n; drawCategories(); break;
    case Key::Enter: case Key::Right:
        curCat_ = cats_[sel_];
        frs_    = franchises(library_, curCat_);
        sel_    = 0;
        screen_ = Screen::Franchises;
        drawFranchises();
        break;
    default:
        if (screen_ == Screen::NowPlaying) drawNowPlaying();
        break;
    }
    return true;
}

bool Menu::handleFranchises(Key k) {
    int n = (int)frs_.size();
    switch (k) {
    case Key::Quit:                  return false;
    case Key::Escape: case Key::Left:
        sel_ = 0; screen_ = Screen::Categories; drawCategories(); break;
    case Key::Up:   sel_ = (sel_ - 1 + n) % n; drawFranchises(); break;
    case Key::Down: sel_ = (sel_ + 1)     % n; drawFranchises(); break;
    case Key::Enter: case Key::Right:
        curFr_     = frs_[sel_];
        trackList_ = filter(library_, curCat_, curFr_);
        sel_       = 0;
        screen_    = Screen::Tracks;
        drawTracks();
        break;
    default: break;
    }
    return true;
}

bool Menu::handleTracks(Key k) {
    int n = (int)trackList_.size();
    switch (k) {
    case Key::Quit:                  return false;
    case Key::Escape: case Key::Left:
        sel_ = 0; screen_ = Screen::Franchises; drawFranchises(); break;
    case Key::Up:   sel_ = (sel_ - 1 + n) % n; drawTracks(); break;
    case Key::Down: sel_ = (sel_ + 1)     % n; drawTracks(); break;
    case Key::Enter: case Key::Right:
        startTrack(trackList_[sel_]);
        break;
    default: break;
    }
    return true;
}

bool Menu::handleNowPlaying(Key k) {
    switch (k) {
    case Key::Quit: return false;
    case Key::Escape: case Key::Left:
        player_.stop();
        screen_ = Screen::Tracks;
        sel_    = 0;
        drawTracks();
        break;
    case Key::Space:
        player_.togglePause();
        drawNowPlaying();
        break;
    default:
        drawNowPlaying();
        break;
    }
    return true;
}

void Menu::startTrack(const Track& t) {
    curTrack_ = t;
    try {
        player_.play(t.path);
    } catch (const std::exception& e) {
        printHeader();
        printBlank();
        printLine(std::string("Error: ") + e.what());
        printBlank();
        printFooter("Press any key");
        std::this_thread::sleep_for(std::chrono::seconds(2));
        screen_ = Screen::Tracks;
        drawTracks();
        return;
    }
    screen_ = Screen::NowPlaying;
    drawNowPlaying();
}

} // namespace mb
