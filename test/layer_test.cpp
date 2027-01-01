// Runs the real KeyProcessor + NumpadLayer without Windows (ctest).
#include <cstdarg>
#include <cstdio>
#include <string>

#define HAS_STD_LIBRARY 1
#include "forking_machine/circular.h"
#include "forking_machine/machine.h"
#include "forking_machine/userspace.h"
#include "virtual_layer.h"

struct Ev { unsigned vk; std::uint8_t scan; bool down; unsigned t; };

static std::string out;   // "+x" press, "-x" release
static int failures = 0;

struct Env {
    using PlatformEvent = Ev;
    struct PlatformArchive {};
    using Keycode = unsigned;
    using Time = unsigned;
    NumpadLayer layer;

    Keycode detail_of(const Ev& e) const { return e.vk; }
    Time time_of(const Ev& e) const { return e.t; }
    bool press_p(const Ev& e) const { return e.down; }
    bool release_p(const Ev& e) const { return !e.down; }
    bool ignore_event(const Ev&) { return false; }
    bool output_frozen() { return false; }
    void push_time(Time) {}
    void free_event(Ev*) {}
    void log(const char*, ...) const {}
    int vlog(const char*, va_list) const { return 0; }
    void log_event(const char*, const Ev&) const {}

    // same decisions as WindowsEnvironment::output
    void output(const Ev& ev, fork_reason_t reason, Keycode code) {
        const bool remapped = reason != fork_reason_t::reason_none && code != ev.vk;
        if (remapped && code == NumpadLayer::LAYER_VK) { layer.hold(ev.vk, ev.down); return; }
        unsigned vk = remapped ? code : ev.vk;
        if (!remapped)
            if (auto n = layer.translate(ev.scan, false, ev.down)) vk = n;
        out += ev.down ? '+' : '-';
        if (vk >= 0x60 && vk <= 0x69) out += "n" + std::to_string(vk - 0x60);
        else if (vk == 0xA0) out += "shift";
        else if (vk == ' ') out += "sp";
        else out += static_cast<char>(vk);
        out += ' ';
    }
};

using Machine = forkNS::forkingMachine<Env, UserspaceTrait, circular_buffer>;

constexpr Ev key(char which, bool down, unsigned t) {
    switch (which) {
    case 'a': return {'A', 0x1E, down, t};
    case 'u': return {'U', 0x16, down, t};
    default:  return {' ', 0x39, down, t};
    }
}

static void run(const char* name, std::initializer_list<Ev> events, const std::string& want) {
    auto* env = new Env;
    Machine m(env);            // owns env
    m.set_debug(0);
    m.configure_key(fork_configure_key_fork, 'A', NumpadLayer::LAYER_VK, true);
    m.configure_key(fork_configure_key_fork, ' ', 0xA0, true);
    out.clear();
    for (const Ev& e : events) m.accept_event(e);
    std::printf("%-34s %s\n", name, out.c_str());
    if (out != want) { std::printf("  expected: %s\n", want.c_str()); ++failures; }
}

int main() {
    run("tap A", {key('a',1,1000), key('a',0,1050)}, "+A -A ");
    run("hold A, U", {key('a',1,1000), key('u',1,1300), key('u',0,1350), key('a',0,1400)},
        "+n7 -n7 ");
    run("A released before U", {key('a',1,1000), key('u',1,1300), key('a',0,1350), key('u',0,1400)},
        "+n7 -n7 ");
    run("U down before layer", {key('u',1,1000), key('a',1,1010), key('a',0,1400), key('u',0,1450)},
        "+U -U ");
    run("U autorepeat outlives A",
        {key('a',1,1000), key('u',1,1300), key('a',0,1350), key('u',1,1400), key('u',0,1450)},
        "+n7 +n7 -n7 ");
    run("quick roll a,u", {key('a',1,1000), key('u',1,1040), key('a',0,1060), key('u',0,1090)},
        "+A +U -A -U ");
    run("layer, space tap = 0",
        {key('a',1,1000), key(' ',1,1300), key(' ',0,1350), key('a',0,1600)}, "+n0 -n0 ");
    run("layer, space twice quickly",
        {key('a',1,1000), key(' ',1,1300), key(' ',0,1350), key(' ',1,1380), key(' ',0,1420),
         key('a',0,1600)},
        "+n0 -n0 +n0 -n0 ");
    std::printf("%d failure(s)\n", failures);
    return failures != 0;
}
