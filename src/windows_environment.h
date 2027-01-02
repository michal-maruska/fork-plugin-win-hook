#pragma once
#include <windows.h>

#include "forking_machine/platform.h" // wherever your core template lives
#define HAS_STD_LIBRARY 1
#include "forking_machine/circular.h"
#include "virtual_layer.h"
#include <cstdarg>
#include <cstdio>

// Builds without FORK_KEY_LOG contain no code which logs keys.
#ifndef FORK_KEY_LOG
#define FORK_KEY_LOG 0
#endif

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

    void output(const WindowsEvent& ev, fork_reason_t reason, Keycode code) {
        // A "self-forked" key (quickly re-pressed) is released with
        // reason_release and its own code: that is not a remapping.
        const bool remapped = reason != fork_reason_t::reason_none && code != ev.raw.vkCode;
        const bool extended = (ev.raw.flags & LLKHF_EXTENDED) != 0;

        const auto out = layers_.route(static_cast<std::uint8_t>(ev.raw.vkCode),
                                       static_cast<std::uint8_t>(ev.raw.scanCode),
                                       extended, ev.key_down,
                                       remapped, static_cast<std::uint16_t>(code));

        INPUT input{};
        input.type = INPUT_KEYBOARD;
        input.ki.dwFlags = ev.key_down ? 0 : KEYEVENTF_KEYUP;

        switch (out.kind) {
        case VirtualLayer::Kind::nothing:
            return;
        case VirtualLayer::Kind::character:
            input.ki.wScan = out.code;
            input.ki.dwFlags |= KEYEVENTF_UNICODE;
            break;
        case VirtualLayer::Kind::virtual_key:
            input.ki.wVk = out.code;
            input.ki.wScan = static_cast<WORD>(MapVirtualKey(out.code, MAPVK_VK_TO_VSC));
            if (extended) input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
            break;
        case VirtualLayer::Kind::as_is:
            input.ki.wVk = static_cast<WORD>(ev.raw.vkCode);
            input.ki.wScan = static_cast<WORD>(ev.raw.scanCode);
            if (extended) input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
            break;
        }
        log("output: %u / %u", input.ki.wVk, input.ki.wScan);

        input.ki.dwExtraInfo = INJECTED_MARKER;
        SendInput(1, &input, sizeof(INPUT));
    }

    // the hidden key layers: configured and switched by main
    VirtualLayer& layers() { return layers_; }

    // The one switch for log(), vlog() and log_event(), the only ways the hook
    // and the core write anything about keys. Off until asked for.
    static constexpr bool HAS_KEY_LOG = FORK_KEY_LOG;
    void set_logging(bool on) { logging_ = HAS_KEY_LOG && on; }
    bool logging() const { return logging_; }

    // Startup and configuration problems: always written, never about keys typed.
    void diag(const char* fmt, ...) const {
        va_list args;
        va_start(args, fmt);
        write(fmt, args);
        va_end(args);
    }

    void log(const char* fmt, ...) const {
#if FORK_KEY_LOG
        if (!logging_) return;
        va_list args;
        va_start(args, fmt);
        write(fmt, args);
        va_end(args);
#else
        (void)fmt;
#endif
    }
    int vlog(const char* fmt, va_list ap) const {
#if FORK_KEY_LOG
        if (logging_) write(fmt, ap);
#else
        (void)fmt; (void)ap;
#endif
        return 0;
    }
    void log_event(const char* msg, const WindowsEvent& e) const {
        log("%s: vk=%lu %s time=%lu\n", msg,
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

private:
    static void write(const char* fmt, va_list ap) {
        char buf[256];
        vsnprintf(buf, sizeof(buf), fmt, ap);
        OutputDebugStringA(buf);
    }

    bool logging_ = false;
    VirtualLayer layers_;
};
