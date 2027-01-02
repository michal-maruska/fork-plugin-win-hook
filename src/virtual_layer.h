#pragma once
// Wrapper-side emulation of virtual modifiers: hidden key layers, whose keymap
// is data (see layer_config.h). No <windows.h>, so it can be tested anywhere.
// Opt-in: while disabled, no key forks to a layer, so the layer keys are
// ordinary keys (they autorepeat).
#include <array>
#include <bitset>
#include <cstdint>
#include <vector>

class VirtualLayer {
public:
    // Layer selectors L1..L9, our private fork targets. Virtual-key codes end
    // at 255, so no real key or other program can produce or receive one.
    static constexpr unsigned LAYERS = 9;
    static constexpr std::uint16_t SELECTOR = 0x100;    // Ln is SELECTOR + n
    static constexpr std::uint16_t selector(unsigned n) { return static_cast<std::uint16_t>(SELECTOR + n); }
    static constexpr bool is_layer(std::uint16_t code) { return code > SELECTOR && code <= selector(LAYERS); }

    static constexpr std::size_t SCAN_CODES = 128;      // set 1, not extended

    enum class Kind : std::uint8_t {
        nothing,      // swallow: a layer key itself
        as_is,        // the physical key
        virtual_key,  // code is a virtual-key code
        character,    // code is a UTF-16 code unit, independent of the user's layout
    };
    struct Output {
        Kind kind = Kind::as_is;
        std::uint16_t code = 0;
    };

    // affects the following presses; keys already down are released as pressed
    void set_enabled(bool on) { enabled_ = on; }
    bool enabled() const { return enabled_; }

    // The keymap. c == 0 leaves the key alone.
    void set(std::uint16_t layer, std::uint8_t scan, char16_t c) {
        if (is_layer(layer) && scan < SCAN_CODES) tables_[index(layer)][scan] = c;
    }
    void clear_keymap() { tables_ = {}; }

    // Which keys fork to a layer. The KeyProcessor is told only while enabled:
    // `fork(key, target)' configures it, target 0 meaning "does not fork".
    void bind(std::uint8_t key, std::uint16_t layer) { bindings_[key] = layer; }

    template <typename Fork>
    void apply_bindings(Fork&& fork) const {
        for (unsigned key = 0; key < bindings_.size(); ++key)
            if (bindings_[key]) fork(key, enabled_ ? bindings_[key] : std::uint16_t{0});
    }

    template <typename Fork>
    void clear_bindings(Fork&& fork) {
        for (unsigned key = 0; key < bindings_.size(); ++key)
            if (bindings_[key]) fork(key, std::uint16_t{0});
        bindings_ = {};
    }

    // What to send for an event decided by the KeyProcessor.
    // `remapped': it forked to `forked_vk', different from the physical key.
    Output route(std::uint8_t physical_vk, std::uint8_t scan, bool extended, bool down,
                 bool remapped, std::uint16_t forked_vk) {
        if (remapped) {
            if (is_layer(forked_vk)) {        // one may still be down when disabled
                release_holder(physical_vk);
                if (down) holders_.push_back({physical_vk, forked_vk});
                return {Kind::nothing, 0};
            }
            return {Kind::virtual_key, forked_vk};
        }
        if (extended) return {};
        if (!down) {
            const Output was = sent_[scan];   // what the press sent, whatever the layer is now
            sent_[scan] = {};
            down_.reset(scan);
            return was;
        }
        if (!down_.test(scan)) {              // autorepeat keeps the first choice
            down_.set(scan);
            sent_[scan] = lookup(scan);
        }
        return sent_[scan];
    }

private:
    struct Holder {
        std::uint8_t physical_vk;
        std::uint16_t layer;
    };

    static constexpr std::size_t index(std::uint16_t layer) { return layer - SELECTOR - 1u; }

    void release_holder(std::uint8_t physical_vk) {
        std::erase_if(holders_, [&](const Holder& h) { return h.physical_vk == physical_vk; });
    }

    // with several layer keys down, the last one pressed wins
    Output lookup(std::uint8_t scan) const {
        if (!enabled_ || holders_.empty() || scan >= SCAN_CODES) return {};
        const char16_t c = tables_[index(holders_.back().layer)][scan];
        if (!c) return {};
        if (c >= u'0' && c <= u'9')           // digits as numpad keys (VK_NUMPAD0..9)
            return {Kind::virtual_key, static_cast<std::uint16_t>(0x60 + (c - u'0'))};
        return {Kind::character, static_cast<std::uint16_t>(c)};
    }

    bool enabled_ = false;
    std::array<std::array<char16_t, SCAN_CODES>, LAYERS> tables_{};
    std::array<std::uint16_t, 256> bindings_{};
    std::vector<Holder> holders_;
    std::bitset<256> down_;
    std::array<Output, 256> sent_{};
};
