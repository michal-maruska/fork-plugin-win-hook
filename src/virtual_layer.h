#pragma once
// Wrapper-side emulation of a virtual modifier: a numpad under the right hand,
// arranged as the KANA column of kbdusmaruska.c. No <windows.h>, so it can be
// tested anywhere.
#include <array>
#include <bitset>
#include <cstdint>

class NumpadLayer {
public:
    // unassigned virtual-key code (0x97..0x9F): fork a key to it to get the layer
    static constexpr std::uint16_t LAYER_VK = 0x97;   // 151 in config.txt

    // press/release of a key which forked to LAYER_VK
    void hold(std::uint8_t physical_vk, bool down) { holders_.set(physical_vk, down); }

    // For a key which was not forked to something else.
    // Returns the virtual key to send instead, or 0 to send the key as it is.
    std::uint16_t translate(std::uint8_t scan, bool extended, bool down) {
        if (extended) return 0;
        if (!down) {
            const std::uint16_t vk = sent_[scan];  // what the press sent, whatever the layer is now
            sent_[scan] = 0;
            down_.reset(scan);
            return vk;
        }
        if (!down_.test(scan)) {                   // autorepeat keeps the first choice
            down_.set(scan);
            sent_[scan] = holders_.any() ? numpad(scan) : 0;
        }
        return sent_[scan];
    }

private:
    // by position (set 1 scancode), independent of the user's layout
    static constexpr std::uint16_t numpad(std::uint8_t scan) {
        constexpr std::uint16_t N0 = 0x60;         // VK_NUMPAD0
        switch (scan) {
        case 0x16: return N0 + 7;  // U
        case 0x17: return N0 + 8;  // I
        case 0x18: return N0 + 9;  // O
        case 0x24: return N0 + 4;  // J
        case 0x25: return N0 + 5;  // K
        case 0x26: return N0 + 6;  // L
        case 0x32: return N0 + 1;  // M
        case 0x33: return N0 + 2;  // ,
        case 0x34: return N0 + 3;  // .
        case 0x39: return N0;      // space
        default:   return 0;
        }
    }

    std::bitset<256> holders_;
    std::bitset<256> down_;
    std::array<std::uint16_t, 256> sent_{};
};
