#pragma once
// The text form of the layers, lines of config.txt (UTF-8):
//   enriched-keymap on|off
//   layer L<n> <keys> <characters>       one character per key
//   layer L<n> "space" <character>       quoted: a name, not five keys
// L1..L9 are also what a key can fork to: "<virtual-key code> L<n>".
// Keys are named by the character they have on a US keyboard, and stand for
// that position, whatever the user's layout is.
#include "virtual_layer.h"

#include <charconv>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

namespace layer_config {

inline std::optional<std::uint8_t> scan_of(char key) {
    struct Row { std::uint8_t first; std::string_view keys; };
    static constexpr Row rows[] = {
        {0x02, "1234567890-="}, {0x10, "qwertyuiop[]"}, {0x1E, "asdfghjkl;'`"},
        {0x2B, "\\zxcvbnm,./"},
    };
    for (const Row& row : rows)
        if (const auto at = row.keys.find(key); at != std::string_view::npos)
            return static_cast<std::uint8_t>(row.first + at);
    return std::nullopt;
}

// UTF-8 to UTF-16 code units; nothing for invalid input or beyond the BMP
inline std::optional<std::u16string> decode(std::string_view in) {
    std::u16string out;
    for (std::size_t i = 0; i < in.size();) {
        const auto lead = static_cast<unsigned char>(in[i]);
        const int length = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : 0;
        if (!length || i + length > in.size()) return std::nullopt;
        unsigned c = length == 1 ? lead : lead & (0xFFu >> (length + 1));
        for (int k = 1; k < length; ++k) {
            const auto next = static_cast<unsigned char>(in[i + k]);
            if ((next >> 6) != 0x2) return std::nullopt;
            c = (c << 6) | (next & 0x3F);
        }
        out += static_cast<char16_t>(c);
        i += length;
    }
    return out;
}

// "L1".."L9"
inline std::optional<std::uint16_t> parse_layer(std::string_view name) {
    if (name.size() != 2 || name[0] != 'L' || name[1] < '1' || name[1] > '9') return std::nullopt;
    return VirtualLayer::selector(static_cast<unsigned>(name[1] - '0'));
}

// What a key forks to: a virtual-key code, or a layer.
inline std::optional<std::uint16_t> parse_fork_target(std::string_view text) {
    if (const auto layer = parse_layer(text)) return layer;
    unsigned vk = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), vk);
    if (ec != std::errc{} || end != text.data() + text.size() || vk > 255) return std::nullopt;
    return static_cast<std::uint16_t>(vk);
}

// Returns false if the line is not about layers. Otherwise applies it; a wrong
// line changes nothing and sets `error'.
inline bool apply_line(const std::string& line, VirtualLayer& layer, std::string& error) {
    error.clear();
    std::istringstream in(line);
    std::string word;
    if (!(in >> word)) return false;

    if (word == "enriched-keymap") {
        std::string value;
        in >> value;
        if (value == "on" || value == "off") layer.set_enabled(value == "on");
        else error = "enriched-keymap: expected on or off";
        return true;
    }
    if (word != "layer") return false;

    std::string name, keys, chars, rest;
    if (!(in >> name >> keys >> chars) || (in >> rest)) {
        error = "expected: layer L<n> <keys> <characters>";
    } else if (const auto code = parse_layer(name); !code) {
        error = "layer must be L1..L9";
    } else if (const auto text = decode(chars); !text) {
        error = "characters: not UTF-8, or beyond the BMP";
    } else if (keys == "\"space\"") {
        if (text->size() == 1) layer.set(*parse_layer(name), 0x39, (*text)[0]);
        else error = "\"space\" takes one character";
    } else if (keys.size() != text->size()) {
        error = "need one character per key";
    } else {
        for (const char key : keys)
            if (!scan_of(key)) { error = "unknown key"; return true; }
        for (std::size_t i = 0; i < keys.size(); ++i)
            layer.set(*parse_layer(name), *scan_of(keys[i]), (*text)[i]);
    }
    return true;
}

} // namespace layer_config
