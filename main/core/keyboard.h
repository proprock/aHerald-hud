#pragma once

// The on-device keyboard for a Wi-Fi password (HUD-035), laid out after pocketplay's (MIT; its
// layout only, no code): digits, three rows of letters, SHIFT for one letter, SYM for the symbols,
// SPACE, DEL, BACK and JOIN. Pure: the buttons step over the keys in order, a tap hits one.

#include <string>
#include <vector>

namespace hud {

enum class KeyKind { Char, Shift, Symbols, Space, Delete, Back, Join };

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
    int key = 0;           // the selected key
};

enum class KeyResult { None, Back, Join };

// The keys as they stand (letters or symbols), row by row.
std::vector<Key> keyboard_keys(const Keyboard &keyboard);
std::string key_label(const Key &key, const Keyboard &keyboard);
// Presses key `index`: types, deletes, switches, or asks to go back or to join (JOIN only with
// kMinPassword characters or more).
KeyResult press_key(Keyboard &keyboard, int index);
// Moves the selection by `step`, wrapping.
void move_key(Keyboard &keyboard, int step);
// The password as shown: a star for each character, the last one readable while `reveal`.
std::string masked(const Keyboard &keyboard);

}  // namespace hud
