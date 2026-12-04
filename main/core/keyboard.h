#pragma once

// The on-device keyboard (HUD-035), laid out after pocketplay's (MIT; its layout only, no code):
// digits, three rows of letters, SHIFT for one letter, SYM for the symbols, SPACE, backspace and
// JOIN, which is SEARCH for a city (HUD-037). After the keys come the screen's CLEAR and BACK, at
// the right and the left of the field: the buttons step over the keys and then them, a tap hits one. Pure.

#include <string>
#include <vector>

namespace hud {

enum class KeyKind { Char, Shift, Symbols, Space, Delete, Join };

struct Key {
    KeyKind kind = KeyKind::Char;
    char c = 0;     // the character of a Char key, lower case
    int row = 0;    // 0 to 4
    int width = 2;  // in half key widths: a row of ten letters is 20
};

// A WPA2 password: 8 to 63 characters.
constexpr size_t kMinPassword = 8;
constexpr size_t kMaxPassword = 63;

struct Keyboard {
    std::string typed;     // never logged or sent anywhere but to the radio
    bool shift = false;    // the next letter is a capital
    bool symbols = false;  // the symbols are shown instead of the letters
    bool reveal = false;   // the last character typed is shown until the next key
    bool search = false;   // a city's name for a search, not a password
    int key = 0;           // the selected key
};

// The shortest and longest city name typed: Open-Meteo matches two letters only exactly.
constexpr size_t kMinCity = 2;
constexpr size_t kMaxCity = 24;

// Join is SEARCH for a city; Clear is the screen's CLEAR, which also empties the field; Back the
// screen's BACK.
enum class KeyResult { None, Back, Join, Clear };

// The keys as they stand (letters or symbols), row by row.
std::vector<Key> keyboard_keys(const Keyboard &keyboard);
std::string key_label(const Key &key, const Keyboard &keyboard);
// The index of the screen's CLEAR, right after the keys, and of its BACK, after CLEAR.
int clear_index(const Keyboard &keyboard);
int back_index(const Keyboard &keyboard);
// Presses key `index` (or CLEAR or BACK): types, deletes, switches, or asks to go back, to clear or to join
// (JOIN only with kMinPassword characters or more, SEARCH with kMinCity).
KeyResult press_key(Keyboard &keyboard, int index);
// Moves the selection by `step` over the keys, CLEAR and BACK, wrapping.
void move_key(Keyboard &keyboard, int step);
// The password as shown: a star for each character, the last one readable while `reveal`.
std::string masked(const Keyboard &keyboard);

}  // namespace hud
