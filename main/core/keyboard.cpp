#include "keyboard.h"

namespace hud {

namespace {

// Three rows of characters and the row between SHIFT and backspace, for letters and for symbols.
constexpr const char *kLetters[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
constexpr const char *kSymbols[] = {"!@#$%^&*()", "-_=+[]{}\\|", ";:'\",.<>/", "?~`"};

bool lower(char c) { return c >= 'a' && c <= 'z'; }

int index_of(const std::vector<Key> &keys, KeyKind kind)
{
    for (size_t i = 0; i < keys.size(); ++i) {
        if (keys[i].kind == kind) return static_cast<int>(i);
    }
    return 0;
}

}  // namespace

std::vector<Key> keyboard_keys(const Keyboard &keyboard)
{
    const char *const *rows = keyboard.symbols ? kSymbols : kLetters;
    std::vector<Key> keys;
    for (int row = 0; row < 3; ++row) {
        for (const char *c = rows[row]; *c != '\0'; ++c) keys.push_back({KeyKind::Char, *c, row, 2});
    }
    keys.push_back({KeyKind::Shift, 0, 3, 3});
    for (const char *c = rows[3]; *c != '\0'; ++c) keys.push_back({KeyKind::Char, *c, 3, 2});
    keys.push_back({KeyKind::Delete, 0, 3, 3});
    keys.push_back({KeyKind::Symbols, 0, 4, 5});
    keys.push_back({KeyKind::Space, 0, 4, 10});
    keys.push_back({KeyKind::Join, 0, 4, 5});
    return keys;
}

std::string key_label(const Key &key, const Keyboard &keyboard)
{
    switch (key.kind) {
    case KeyKind::Char:
        return std::string(1, keyboard.shift && lower(key.c) ? static_cast<char>(key.c - 'a' + 'A') : key.c);
    case KeyKind::Shift: return "SHIFT";
    case KeyKind::Symbols: return keyboard.symbols ? "ABC" : "SYM";
    case KeyKind::Space: return "SPACE";
    case KeyKind::Delete: return "DEL";
    case KeyKind::Join: return keyboard.search ? "SEARCH" : "JOIN";
    }
    return "";
}

KeyResult press_key(Keyboard &keyboard, int index)
{
    const std::vector<Key> keys = keyboard_keys(keyboard);
    if (index < 0 || index > back_index(keyboard)) return KeyResult::None;
    keyboard.key = index;
    keyboard.reveal = false;
    if (index == back_index(keyboard)) return KeyResult::Back;
    if (index == static_cast<int>(keys.size())) {
        keyboard.typed.clear();
        return KeyResult::Clear;
    }
    const size_t longest = keyboard.search ? kMaxCity : kMaxPassword;
    const size_t shortest = keyboard.search ? kMinCity : kMinPassword;
    const Key &key = keys[static_cast<size_t>(index)];
    switch (key.kind) {
    case KeyKind::Char:
    case KeyKind::Space:
        if (keyboard.typed.size() < longest) {
            const char c = key.kind == KeyKind::Space ? ' ' : key_label(key, keyboard)[0];
            keyboard.typed += c;
            keyboard.reveal = true;
        }
        if (key.kind == KeyKind::Char && lower(key.c)) keyboard.shift = false;
        return KeyResult::None;
    case KeyKind::Shift: keyboard.shift = !keyboard.shift; return KeyResult::None;
    case KeyKind::Symbols:
        keyboard.symbols = !keyboard.symbols;
        // On the key that switches back, which stands elsewhere in the other layout.
        keyboard.key = index_of(keyboard_keys(keyboard), KeyKind::Symbols);
        return KeyResult::None;
    case KeyKind::Delete:
        if (!keyboard.typed.empty()) keyboard.typed.pop_back();
        return KeyResult::None;
    case KeyKind::Join: return keyboard.typed.size() >= shortest ? KeyResult::Join : KeyResult::None;
    }
    return KeyResult::None;
}

int clear_index(const Keyboard &keyboard) { return static_cast<int>(keyboard_keys(keyboard).size()); }
int back_index(const Keyboard &keyboard) { return clear_index(keyboard) + 1; }

void move_key(Keyboard &keyboard, int step)
{
    const int count = back_index(keyboard) + 1;
    keyboard.key = ((keyboard.key + step) % count + count) % count;
}

std::string masked(const Keyboard &keyboard)
{
    if (keyboard.typed.empty()) return "";
    std::string shown(keyboard.typed.size() - 1, '*');
    shown += keyboard.reveal ? keyboard.typed.back() : '*';
    return shown;
}

}  // namespace hud
