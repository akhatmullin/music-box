#include "Terminal.h"

#ifdef _WIN32
#include <windows.h>
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#endif

namespace mb {

#ifdef _WIN32

static DWORD savedMode    = 0;
static DWORD savedOutMode = 0;
static UINT  savedOutCP   = 0;

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

void enableRawMode() {
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    GetConsoleMode(h, &savedMode);
    SetConsoleMode(h, savedMode & ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT));

    // The UI is UTF-8 box drawing + ANSI escapes: switch the console to
    // UTF-8 and turn on VT processing (classic conhost has it off).
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    savedOutCP = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    if (GetConsoleMode(out, &savedOutMode))
        SetConsoleMode(out, savedOutMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
}

void disableRawMode() {
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    SetConsoleMode(h, savedMode);
    SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), savedOutMode);
    if (savedOutCP) SetConsoleOutputCP(savedOutCP);
}

int terminalWidth() {
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi))
        return csbi.srWindow.Right - csbi.srWindow.Left + 1;
    return 80;
}

Key readKeyNonBlocking() {
    if (!_kbhit()) return Key::None;
    int c = _getch();
    if (c == 0 || c == 0xE0) {        // extended key prefix
        int ext = _getch();
        switch (ext) {
        case 72: return Key::Up;
        case 80: return Key::Down;
        case 75: return Key::Left;
        case 77: return Key::Right;
        }
        return Key::None;
    }
    switch (c) {
    case '\r': case '\n': return Key::Enter;
    case 27:              return Key::Escape;
    case ' ':             return Key::Space;
    case 'q': case 'Q':   return Key::Quit;
    }
    return Key::None;
}

#else // POSIX

static struct termios savedTermios;

void enableRawMode() {
    tcgetattr(STDIN_FILENO, &savedTermios);
    struct termios raw = savedTermios;
    raw.c_lflag &= ~(tcflag_t)(ECHO | ICANON);
    raw.c_cc[VMIN]  = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

void disableRawMode() {
    tcsetattr(STDIN_FILENO, TCSANOW, &savedTermios);
}

int terminalWidth() {
    struct winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
        return (int)ws.ws_col;
    return 80;
}

Key readKeyNonBlocking() {
    char buf[4] = {};
    ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
    if (n <= 0) return Key::None;

    if (n == 1) {
        switch (buf[0]) {
        case '\r': case '\n': return Key::Enter;
        case 27:              return Key::Escape;
        case ' ':             return Key::Space;
        case 'q': case 'Q':   return Key::Quit;
        }
        return Key::None;
    }

    // Escape sequence: \033 [ <char>
    if (n >= 3 && buf[0] == '\033' && buf[1] == '[') {
        switch (buf[2]) {
        case 'A': return Key::Up;
        case 'B': return Key::Down;
        case 'C': return Key::Right;
        case 'D': return Key::Left;
        }
    }
    return Key::None;
}

#endif

} // namespace mb
