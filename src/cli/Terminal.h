#pragma once

namespace mb {

enum class Key { Up, Down, Left, Right, Enter, Escape, Quit, Space, None };

// Enable/disable raw terminal mode (no echo, no line buffering).
void enableRawMode();
void disableRawMode();

// Non-blocking key read. Returns Key::None if no key is pending.
Key readKeyNonBlocking();

// Current terminal column count. Returns 80 if it cannot be determined.
int terminalWidth();

} // namespace mb
