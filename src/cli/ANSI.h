#pragma once
#include <string>

namespace mb::ansi {

inline const char* RESET  = "\033[0m";
inline const char* BOLD   = "\033[1m";
inline const char* DIM    = "\033[2m";
inline const char* CYAN   = "\033[36m";
inline const char* BCYAN  = "\033[96m";
inline const char* YELLOW = "\033[93m";
inline const char* WHITE  = "\033[37m";
inline const char* GREEN  = "\033[32m";
inline const char* BGREEN = "\033[92m";
inline const char* GREY   = "\033[90m";

inline const char* CLEAR_SCREEN = "\033[2J\033[H";
inline const char* HOME         = "\033[H";   // cursor to top-left, no clear
inline const char* CLEAR_DOWN   = "\033[0J";  // erase from cursor to end of screen
inline const char* HIDE_CURSOR  = "\033[?25l";
inline const char* SHOW_CURSOR  = "\033[?25h";

// Box-drawing
inline const char* TL = "╔", *TR = "╗";
inline const char* BL = "╚", *BR = "╝";
inline const char* H  = "═", *V  = "║";
inline const char* ML = "╠", *MR = "╣";

// Move cursor to row,col (1-based)
inline std::string moveTo(int row, int col) {
    return "\033[" + std::to_string(row) + ";" + std::to_string(col) + "H";
}

} // namespace mb::ansi
