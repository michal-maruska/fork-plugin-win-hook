// Runs the real KeyProcessor + VirtualLayer without Windows (ctest).
#include <cstdarg>
#include <cstdio>
#include <string>

#define HAS_STD_LIBRARY 1
#include "forking_machine/circular.h"
#include "forking_machine/machine.h"
#include "forking_machine/userspace.h"
#include "layer_config.h"

struct Ev { unsigned vk; std::uint8_t scan; bool down; unsigned t; };

static std::string out;   // "+x" press, "-x" release
static int failures = 0;

struct Env {
    using PlatformEvent = Ev;
    struct PlatformArchive {};
    using Keycode = unsigned;
    using Time = unsigned;
    VirtualLayer layer;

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

    void output(const Ev& ev, fork_reason_t reason, Keycode code) {
        const bool remapped = reason != fork_reason_t::reason_none && code != ev.vk;
        const auto o = layer.route(ev.vk, ev.scan, false, ev.down, remapped, code);
        if (o.kind == VirtualLayer::Kind::nothing) return;
        out += ev.down ? '+' : '-';
        const unsigned vk = o.kind == VirtualLayer::Kind::as_is ? ev.vk : o.code;
        if (o.kind == VirtualLayer::Kind::character)
            out += std::string{'\'', static_cast<char>(o.code), '\''};
        else if (vk >= 0x60 && vk <= 0x69) out += "n" + std::to_string(vk - 0x60);
        else if (vk == 0xA0) out += "shift";
        else if (vk == ' ') out += "sp";
        else out += static_cast<char>(vk);
        out += ' ';
    }
};

static void configure(VirtualLayer& layer) {
    std::string error;
    for (const char* line : {"enriched-keymap on", "layer L1 u 7", "layer L1 s (",
                             "layer L1 \"space\" 0", "layer L2 s #"}) {
        if (!layer_config::apply_line(line, layer, error) || !error.empty()) {
            std::printf("config line rejected: %s\n", line);
            ++failures;
        }
    }
}

using Machine = forkNS::forkingMachine<Env, UserspaceTrait, circular_buffer>;

constexpr Ev key(char which, bool down, unsigned t) {
    switch (which) {
    case 'a': return {'A', 0x1E, down, t};
    case 'u': return {'U', 0x16, down, t};
    case 's': return {'S', 0x1F, down, t};
    case 'd': return {'D', 0x20, down, t};
    default:  return {' ', 0x39, down, t};
    }
}

static void run(const char* name, std::initializer_list<Ev> events, const std::string& want,
                bool enriched = true, bool toggled = false) {
    auto* env = new Env;
    configure(env->layer);
    env->layer.set_enabled(enriched);
    Machine m(env);            // owns env
    m.set_debug(0);
    m.configure_key(fork_configure_key_fork, ' ', 0xA0, true);
    const auto fork = [&](unsigned key, std::uint16_t target) {
        m.configure_key(fork_configure_key_fork, key, target, true);
    };
    env->layer.bind('A', VirtualLayer::selector(1));
    env->layer.bind('D', VirtualLayer::selector(2));
    if (toggled) {                 // on and then off again, as from the menu
        env->layer.set_enabled(true);
        env->layer.apply_bindings(fork);
        env->layer.set_enabled(enriched);
    }
    env->layer.apply_bindings(fork);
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
    run("layer L1: s",
        {key('a',1,1000), key('s',1,1300), key('s',0,1350), key('a',0,1400)}, "+'(' -'(' ");
    run("layer L2: s",
        {key('d',1,1000), key('s',1,1300), key('s',0,1350), key('d',0,1400)}, "+'#' -'#' ");
    run("layer released before the key",
        {key('a',1,1000), key('s',1,1300), key('a',0,1350), key('s',0,1400)}, "+'(' -'(' ");
    run("switch off",
        {key('a',1,1000), key('s',1,1300), key('s',0,1350), key('a',0,1400)},
        "+A +S -S -A ", false);
    run("switch off: A autorepeats",
        {key('a',1,1000), key('a',1,1500), key('a',1,1533), key('a',0,1600)}, "+A +A +A -A ", false);
    run("switched on, then off",
        {key('a',1,1000), key('a',1,1500), key('a',0,1600)}, "+A +A -A ", false, true);

    {
        VirtualLayer layer;
        std::string error;
        if (layer.enabled()) { std::puts("enabled by default"); ++failures; }
        // wrong lines are reported, and change nothing
        for (const char* bad : {"layer L0 q !", "layer 151 q !", "layer L10 q !", "layer L1 qw !", "layer L1 q", "layer L1 q ! x",
                                "layer L1 q\xC3 !", "enriched-keymap yes", "layer L1 q \xF0\x9F\x98\x80"}) {
            if (!layer_config::apply_line(bad, layer, error) || error.empty()) {
                std::printf("accepted: %s\n", bad);
                ++failures;
            }
        }
        for (const char* other : {"65 L1", "# layer L1 q !", ""}) {
            if (layer_config::apply_line(other, layer, error)) { std::printf("taken: %s\n", other); ++failures; }
        }
        // a number is always a virtual key; layers are only reachable by name
        if (layer_config::parse_fork_target("L1") != VirtualLayer::selector(1)
            || layer_config::parse_fork_target("151") != 151
            || layer_config::parse_fork_target("257") || layer_config::parse_fork_target("L0")
            || layer_config::parse_fork_target("1x") || VirtualLayer::is_layer(151)) {
            std::puts("fork targets"); ++failures;
        }
        {   // unquoted, "space" is the five keys s, p, a, c, e
            VirtualLayer keys;
            if (!layer_config::apply_line("layer L1 space 12345", keys, error) || !error.empty()) {
                std::puts("letters s,p,a,c,e rejected"); ++failures;
            }
        }
        if (layer_config::decode("\xC3\xAA\xC2\xAB") != std::u16string(u"\u00EA\u00AB")) {
            std::puts("UTF-8 decoding"); ++failures;
        }
        if (layer_config::scan_of('\\') != 0x2B || layer_config::scan_of('z') != 0x2C
            || layer_config::scan_of('`') != 0x29 || layer_config::scan_of('/') != 0x35) {
            std::puts("scancodes"); ++failures;
        }
    }

    std::printf("%d failure(s)\n", failures);
    return failures != 0;
}
