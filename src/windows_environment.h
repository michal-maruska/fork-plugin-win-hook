#pragma once
#include <windows.h>

#include "forking_machine/platform.h" // wherever your core template lives
#define HAS_STD_LIBRARY 1
#include "forking_machine/circular.h"
#include <cstdarg>
#include <cstdio>

struct WindowsEvent {
    KBDLLHOOKSTRUCT raw;
    bool key_down;
};

struct WindowsArchiveEvent {
    DWORD vk;
    DWORD time; };

class WindowsEnvironment {
public:
    using PlatformEvent   = WindowsEvent;
    using PlatformArchive = WindowsArchiveEvent;
    using Keycode         = DWORD;
    using Time            = DWORD;

    struct archived_event_t { DWORD kc; DWORD t; };

    // 'FORK', arbitrary but recognizable — must be static for MSVC constexpr
    static constexpr ULONG_PTR INJECTED_MARKER = 0x464F524B;

    // platformEnvironment interface
    Keycode detail_of(const WindowsEvent& e) const { return e.raw.vkCode; }
    Time time_of(const WindowsEvent& e) const { return e.raw.time; }
    bool press_p(const WindowsEvent& e) const { return e.key_down; }
    bool release_p(const WindowsEvent& e) const { return !e.key_down; }
    bool ignore_event(const WindowsEvent& e) { (void)e; return false; }
    bool output_frozen() { return false; }
    void push_time(Time now) { (void)now; }

    void archive_event(PlatformArchive& ae, const WindowsEvent& e) {
        ae.vk = e.raw.vkCode;
        ae.time = e.raw.time;
    }

    void output(const WindowsEvent& ev, fork_reason_t reason, Keycode code) const {
        INPUT input{};
        input.type = INPUT_KEYBOARD;

        if (reason  != fork_reason_t::reason_none) {
          input.ki.wVk = static_cast<WORD>(code);

          DWORD new_scan_code = static_cast<DWORD>(MapVirtualKey(code, MAPVK_VK_TO_VSC));
          input.ki.wScan = static_cast<WORD>(new_scan_code);
        } else {
            input.ki.wVk = static_cast<WORD>(ev.raw.vkCode);
            input.ki.wScan = static_cast<WORD>(ev.raw.scanCode);
        }

        input.ki.dwFlags = ev.key_down ? 0 : KEYEVENTF_KEYUP;
        if (ev.raw.flags & LLKHF_EXTENDED) {
            input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
        }
        log("output: %u / %u", input.ki.wVk, input.ki.wScan);

        input.ki.dwExtraInfo = INJECTED_MARKER;
        SendInput(1, &input, sizeof(INPUT));
    }

    void log(const char* fmt ...) const {
        char buf[256];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        OutputDebugStringA(buf);
    }
    int vlog(const char* fmt, va_list ap) const {
        char buf[256];
        vsnprintf(buf, sizeof(buf), fmt, ap);
        OutputDebugStringA(buf);
        return 0;
    }
    void log_event(const char* msg, const WindowsEvent& e) const {
        printf("%s: vk=%lu %s time=%lu\n", msg,
               (unsigned long)detail_of(e),
               press_p(e) ? "down" : "up",
               (unsigned long)time_of(e));
    }
    void free_event(WindowsEvent* pe) const { (void)pe; }
    void rewrite_event(WindowsEvent& pe, Keycode code) {
        DWORD new_scan_code = static_cast<DWORD>(MapVirtualKey(code, MAPVK_VK_TO_VSC));
        log("R: %u %u -> %u %u", pe.raw.vkCode, pe.raw.scanCode, code, new_scan_code);
        pe.raw.vkCode = code;
        pe.raw.scanCode = new_scan_code;
    }
};
