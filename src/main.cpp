#include <windows.h>
#include "forking_machine/machine.h"
#include "forking_machine/fork_base.h"
#include "forking_machine/userspace.h"
#include "windows_environment.h"
#include "layer_config.h"
#include "forking_machine/circular_archive.h"

#include <fstream>
#include <sstream>   // for std::wistringstream, used right below in the same function
#include <shellapi.h>

#include <shlobj.h>
#include <filesystem>

#include <winreg.h>
#include <exception>
#include <cstdlib>

using Env       = WindowsEnvironment;
using Archive   = CircularArchive<ForkInfo, Env::PlatformArchive>;
using Processor = forkNS::forkingMachine<Env, UserspaceTrait, circular_buffer>;

FILE* g_event_log = nullptr;
uint64_t g_event_seq = 0;

// namespace forkNS { extern template class forkingMachine<Env, UserspaceTrait,>; }

Env       g_env;
Processor g_processor(&g_env);
HHOOK     g_kbd_hook = nullptr;
HHOOK     g_mouse_hook = nullptr;
UINT_PTR  g_timer_id  = 0;
HWND      g_msg_window = nullptr;

constexpr UINT_PTR TIMER_ID = 1;

#define BitIsOn(ptr, bit) (!!(((const BYTE *) (ptr))[(bit)>>3] & (1 << ((bit) & 7))))
#define SetBit(ptr, bit)   (((BYTE *) (ptr))[(bit)>>3] |= (1 << ((bit) & 7)))
#define ClearBit(ptr, bit) (((BYTE *) (ptr))[(bit)>>3] &= ~(1 << ((bit) & 7)))

constexpr int KEY_POSTED = 1;
constexpr int KEY_PROCESSED = 2;

struct DeviceKey {
    BYTE postdown[32]{};
    BYTE down[32]{};
};

struct Device {
    DeviceKey* key;
};

using DeviceIntPtr = Device*;

static DeviceKey g_device_key{};
static Device g_device{&g_device_key};

void set_key_down(int key_code) {
    SetBit(g_device_key.down, key_code);
}

void set_key_up(int key_code) {
    ClearBit(g_device_key.down, key_code);
}

bool key_is_down(int key_code) {
    return BitIsOn(g_device_key.down, key_code);
}


void schedule_deadline(Env::Time deadline) {
    if (g_timer_id) {
        KillTimer(g_msg_window, g_timer_id);
        g_timer_id = 0;
    }
    // Env::Time is in kb->time units (ms since boot); SetTimer wants a relative ms delay
    DWORD now = GetTickCount();
    // so we cancel the timer when in the past?
    DWORD delay_ms = (deadline > now) ? (deadline - now) : 0; // unsigned subtraction, wraparound-safe
    if (delay_ms == 0) {
      g_env.log("no timer needed\n");
    } else {
      g_timer_id = SetTimer(g_msg_window, TIMER_ID, delay_ms, nullptr);
    }
}

LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        g_processor.accept_confirmation();
        if (g_timer_id) {
          KillTimer(g_msg_window, g_timer_id); g_timer_id = 0;
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}


LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode < 0) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    if (nCode == HC_ACTION) {
        auto* kb = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);

        // our own output, pass through untouched
        if (kb->dwExtraInfo == Env::INJECTED_MARKER) {
            return CallNextHookEx(nullptr, nCode, wParam, lParam);
        }

        bool key_down = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        int key_code = static_cast<int>(kb->vkCode & 0xFF);

        if (key_down) {
            if (1) { // AR filter: !key_is_down(key_code)
                set_key_down(key_code);
                WindowsEvent ev{*kb, key_down};

                // hand over to forkingMachine; it will call WindowsEnvironment::relay_event
                // which re-injects via SendInput with INJECTED_MARKER
                Env::Time deadline = g_processor.accept_event(ev);
                if (deadline != 0) {
                    schedule_deadline(deadline);
                }
            }
        } else {
            set_key_up(key_code);
            WindowsEvent ev{*kb, key_down};

            Env::Time deadline = g_processor.accept_event(ev);
            if (deadline != 0) {
                schedule_deadline(deadline);
            }
        }
        return 1; // swallow original; replacement (if any) already re-injected
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

#if 0
struct FileDumper {
    void operator()(const Entry& e) {
        if (!g_event_log) return;
        fprintf(g_event_log, "%llu\t%u\t%u\t%d\t%s\n",
                ++g_event_seq, e.second.vk, e.second.time, e.first.forked, to_string(e.first.reason));
        fflush(g_event_log);
    }
};
FileDumper file_dumper;
#endif

// wrapper and core are switched together; stays off without FORK_KEY_LOG
void set_key_logging(bool on) {
    g_env.set_logging(on);
    g_processor.set_debug(g_env.logging());
}

// red icon while keys are being logged
void update_tray_icon(DWORD action) {
    NOTIFYICONDATA nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_msg_window;          // reuse the message-only window from the timer code
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_APP + 1;
    const bool logging = g_env.logging();
    nid.hIcon = LoadIcon(nullptr, logging ? IDI_ERROR : IDI_APPLICATION); // placeholders; real icons later
    wcscpy_s(nid.szTip, logging ? L"ForkingMachine: LOGGING KEYS" : L"ForkingMachine");

    if (!Shell_NotifyIcon(action, &nid)) {
        g_env.diag("Shell_NotifyIcon failed: %lu\n", GetLastError());
    }
}

constexpr auto kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto kRunValueName = L"ForkingMachine";

bool is_start_on_login_enabled() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return false;
    DWORD type;
    bool exists = RegQueryValueExW(hKey, kRunValueName, nullptr, &type, nullptr, nullptr) == ERROR_SUCCESS;
    RegCloseKey(hKey);
    return exists;
}

void set_start_on_login(bool enable) {
    HKEY hKey;
    RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_SET_VALUE, &hKey);
    if (enable) {
        wchar_t exePath[MAX_PATH];
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        RegSetValueExW(hKey, kRunValueName, 0, REG_SZ,
                        reinterpret_cast<BYTE*>(exePath), (wcslen(exePath) + 1) * sizeof(wchar_t));
    } else {
        RegDeleteValueW(hKey, kRunValueName);
    }
    RegCloseKey(hKey);
}


#define MAX_KEYCODE 255
#define MAX_FORKS 16
const bool SET=true;
const bool GET=false;
const short NO_FORK = 0;
const int NO_VALUE = 0;

// the menu choice; the layers themselves are only in config.txt
constexpr auto kEnrichedKeymapValue = L"enriched-keymap";

void save_enriched_keymap_to_registry() {
    HKEY hKey;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\ForkingMachine", 0, nullptr,
                         0, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        const DWORD value = g_env.layers().enabled();
        RegSetValueExW(hKey, kEnrichedKeymapValue, 0, REG_DWORD,
                        reinterpret_cast<const BYTE*>(&value), sizeof(value));
        RegCloseKey(hKey);
    }
}

void set_fork(Processor& processor, unsigned key, std::uint16_t target) {
    processor.configure_key(fork_configure_key_fork, key, target, SET);
}

// layer keys fork only while the enriched keymap is on
void apply_layer_bindings(Processor& processor) {
    g_env.layers().apply_bindings([&](unsigned key, std::uint16_t target) {
        set_fork(processor, key, target);
    });
}

void save_configuration_to_registry(Processor& processor) {
    ULONG binary_values[MAX_FORKS];
    int top = 0;

    for (USHORT key = 0; key < MAX_KEYCODE; key++) {
        USHORT value = static_cast<USHORT>(processor.configure_key(fork_configure_key_fork, key, 0, GET));
        // layer keys come from config.txt only
        if (value != NO_FORK && !VirtualLayer::is_layer(value)) {
            binary_values[top++] = (key << 16) | value;
            if (top == MAX_FORKS) break;
        }
    }

    HKEY hKey;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\ForkingMachine", 0, nullptr,
                         0, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(hKey, L"binary-forks", 0, REG_BINARY,
                        reinterpret_cast<const BYTE*>(binary_values), top * sizeof(ULONG));
        RegCloseKey(hKey);
    }
}

void restore_configuration_from_registry(Processor& processor) {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\ForkingMachine", 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return; // no saved config: fine, defaults stand

    // only ever set by hand; the menu does not save it
    DWORD debug = 0, debug_type = 0, debug_size = sizeof(debug);
    if (RegQueryValueExW(hKey, L"debug", nullptr, &debug_type,
                          reinterpret_cast<BYTE*>(&debug), &debug_size) == ERROR_SUCCESS
        && debug_type == REG_DWORD) {
        set_key_logging(debug != 0);
    }

    DWORD enriched = 0, enriched_type = 0, enriched_size = sizeof(enriched);
    if (RegQueryValueExW(hKey, kEnrichedKeymapValue, nullptr, &enriched_type,
                          reinterpret_cast<BYTE*>(&enriched), &enriched_size) == ERROR_SUCCESS
        && enriched_type == REG_DWORD) {
        g_env.layers().set_enabled(enriched != 0);
    }

    ULONG binary_values[MAX_FORKS];
    DWORD size = sizeof(binary_values), type;
    if (RegQueryValueExW(hKey, L"binary-forks", nullptr, &type,
                          reinterpret_cast<BYTE*>(binary_values), &size) == ERROR_SUCCESS) {
        for (DWORD i = 0; i < size / sizeof(ULONG); i++) {
            USHORT key = binary_values[i] >> 16;
            USHORT fork = binary_values[i] & 0xFFFF;
            if (key < MAX_KEYCODE && !VirtualLayer::is_layer(fork)) {
                processor.configure_key(fork_configure_key_fork, key, fork, SET);
            }
        }
    }
    RegCloseKey(hKey);
}


// "keycode fork-keycode" lines, the same format as the Xorg tool reads,
// plus the layer lines of layer_config.h. UTF-8.
bool load_config_from_file(const std::wstring& path, Processor& processor) {
    if (!std::filesystem::exists(path)) {
        g_env.diag("config file not found at: %ls\n", path.c_str());
        return false;
    }
    std::ifstream in{std::filesystem::path(path)};
    if (!in) {
        g_env.diag("failed to open file %ls\n", path.c_str());
        return false;
    }

    // the file is the whole keymap, and says which keys select a layer
    g_env.layers().clear_keymap();
    g_env.layers().clear_bindings([&](unsigned key, std::uint16_t target) {
        set_fork(processor, key, target);
    });

    std::string line, error;
    for (int number = 1; std::getline(in, line); ++number) {
        if (number == 1 && line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);  // Notepad's BOM
        if (layer_config::apply_line(line, g_env.layers(), error)) {
            if (!error.empty()) g_env.diag("config line %d: %s\n", number, error.c_str());
            continue;
        }
        std::istringstream ls(line);
        unsigned key;
        std::string target;
        if (ls >> key >> target) {
            const auto fork = layer_config::parse_fork_target(target);
            if (key < MAX_KEYCODE && fork) {
                g_env.diag("forking %u to %s\n", key, target.c_str());
                // the last line about a key wins
                const bool layer = VirtualLayer::is_layer(*fork);
                g_env.layers().bind(static_cast<std::uint8_t>(key), layer ? *fork : 0);
                set_fork(processor, key, layer ? 0 : *fork);
            } else {
                g_env.diag("config line %d: cannot fork %u to %s\n", number, key, target.c_str());
            }
        }
    }
    apply_layer_bindings(processor); // after the whole file: "enriched-keymap" may come last
    return true;
}

std::wstring config_path() {
    PWSTR appdata = nullptr;
    SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata);
    std::filesystem::path dir = std::filesystem::path(appdata) / L"ForkingMachine";
    CoTaskMemFree(appdata);

    std::filesystem::create_directories(dir);   // no-op if it already exists; creates it (and any missing parent) if not

    return (dir / L"config.txt").wstring();
}

constexpr int HOTKEY_ANNOTATE = 1;
LRESULT CALLBACK MsgWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_HOTKEY:
        if (wParam == HOTKEY_ANNOTATE) {
            uint64_t marked_seq = g_event_seq;             // capture "now" immediately, before any UI delay
#if 0
            std::wstring note = prompt_for_text(hwnd);       // small modal, see below
            if (!note.empty() && g_event_log) {
                fwprintf(g_event_log, L"ANNOTATION\tup_to_seq=%llu\t%ls\n", marked_seq, note.c_str());
                fflush(g_event_log);
            }
#endif
        }
        return 0;
    case WM_TIMER:
        if (wParam == TIMER_ID) {
            Env::Time deadline = g_processor.accept_time(GetTickCount());
            schedule_deadline(deadline);
            return 0;
        }
        break;
    case WM_APP + 1:

        if (lParam == WM_RBUTTONUP) {
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 1, L"Reload config");
            AppendMenuW(menu, MF_STRING, 2, L"Exit");
            if constexpr (Env::HAS_KEY_LOG) {
                AppendMenuW(menu, MF_STRING | (g_env.logging() ? MF_CHECKED : 0), 3, L"Debug logging");
            }
            AppendMenuW(menu, MF_STRING | (is_start_on_login_enabled() ? MF_CHECKED : 0), 4, L"Start at login");
            AppendMenuW(menu, MF_STRING | (g_env.layers().enabled() ? MF_CHECKED : 0), 5, L"Enriched keymap");

            POINT pt; GetCursorPos(&pt);
            SetForegroundWindow(hwnd); // required so the menu dismisses correctly
            int cmd = TrackPopupMenu(menu, TPM_RETURNCMD, pt.x, pt.y, 0, hwnd, nullptr);
            switch (cmd) {
            case 1:
                g_env.diag("reload config\n");
                if (load_config_from_file(config_path(), g_processor)) {
                    save_configuration_to_registry(g_processor);
                    save_enriched_keymap_to_registry();
                };
                break;
            case 2: PostQuitMessage(0); break;
            case 3:
                set_key_logging(!g_env.logging());
                update_tray_icon(NIM_MODIFY);
                break;
            case 4:
                set_start_on_login(!is_start_on_login_enabled());
                break;
            case 5:
                g_env.layers().set_enabled(!g_env.layers().enabled());
                apply_layer_bindings(g_processor);
                save_enriched_keymap_to_registry();
                break;
            }
            DestroyMenu(menu);
        }
        return 0;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

#if 0
static LONG WINAPI crash_filter(EXCEPTION_POINTERS* ep) {
    flog::write("CRASH code=0x%08lX addr=%p",
                ep->ExceptionRecord->ExceptionCode,
                ep->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif


int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
  //    SetUnhandledExceptionFilter(crash_filter);

    g_env.diag("main!\n");
    set_key_logging(false);           // the core starts with its debug flag on
    g_env.diag("restore config from registry\n");
    restore_configuration_from_registry(g_processor);   // from the earlier message
    // the layers live only in the file; what it says also overrides the registry
    load_config_from_file(config_path(), g_processor);
    g_env.diag("restored config from registry\n");

    // in WinMain:
    // g_event_log=open()
    // g_processor.register_dumper(file_dumper);

    WNDCLASS wc{}; wc.lpfnWndProc = MsgWindowProc; wc.hInstance = hInstance; wc.lpszClassName = L"ForkMsgWin";
    RegisterClassW(&wc);
    g_msg_window = CreateWindowExW(0, L"ForkMsgWin", L"", 0, 0,0,0,0, HWND_MESSAGE, nullptr, hInstance, nullptr);
    if (!g_msg_window) {
        g_env.diag("CreateWindowExW failed: %lu\n", GetLastError());
    }

    // toolbar:
    update_tray_icon(NIM_ADD);

    g_env.diag("register hotkey Ctrol | Alt+F9\n");
    // hotkey:
    RegisterHotKey(g_msg_window, HOTKEY_ANNOTATE, MOD_CONTROL | MOD_ALT, VK_F9);

    g_kbd_hook   = SetWindowsHookEx(WH_KEYBOARD_LL, LowLevelKeyboardProc, hInstance, 0);
    g_mouse_hook = SetWindowsHookEx(WH_MOUSE_LL,    LowLevelMouseProc,    hInstance, 0);
    if (!g_kbd_hook || !g_mouse_hook) return 1;

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    UnhookWindowsHookEx(g_kbd_hook);
    UnhookWindowsHookEx(g_mouse_hook);
    return 0;
}
