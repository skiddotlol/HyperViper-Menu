#include <windows.h>

#include <cmath>
#include <cstdio>
#include <string>

#include "il2cpp.hpp"
#include "math.hpp"

int hvLog(int, char const*, ...) { return 0; }
static int missing = 0, failed = 0;
static HMODULE mono;
static void* domain;
static std::string managed;
template <class F> F get(HMODULE m, char const* name) {
    auto* p = reinterpret_cast<void*>(GetProcAddress(m, name));
    if (!p) std::printf("no %s\n", name), std::exit(2);
    return reinterpret_cast<F>(p);
}
static void log(int bad, char const* text) { missing += bad; std::printf("%s %s\n", bad ? "  MISSING:" : "  menu:", text); }
static int load(char const* name) {
    static auto open = get<void* (*)(void*, char const*)>(mono, "mono_domain_assembly_open");
    return open(domain, (managed + "\\" + name + ".dll").c_str()) != nullptr;
}
static void check(char const* what, bool ok) { failed += !ok; std::printf("%s %s\n", ok ? "ok  " : "FAIL", what); }
namespace steam { bool load(char const* name) { return ::load(name); } }

int main(int, char** argv) {
    std::string game = argv[1];
    managed = game + "\\Gorilla Tag_Data\\Managed";
    mono = LoadLibraryA((game + "\\MonoBleedingEdge\\EmbedRuntime\\mono-2.0-bdwgc.dll").c_str());
    if (!mono) return std::printf("no script engine\n"), 2;
    get<void (*)(char const*, char const*)>(mono, "mono_set_dirs")(managed.c_str(), (game + "\\MonoBleedingEdge\\etc").c_str());
    get<void (*)(char const*)>(mono, "mono_set_assemblies_path")(managed.c_str());
    domain = get<void* (*)(char const*, char const*)>(mono, "mono_jit_init_version")("test", "v4.0.30319");
    auto* native = LoadLibraryA(argv[2]);
    if (!domain || !native) return std::printf("couldn't start: %lu\n", GetLastError()), 2;
    int ok = get<int (*)(char const*, void (*)(int, char const*), int (*)(char const*))>(native, "hv_start")(".", log, load);
    check("the menu fits this version of the game", ok);
    std::printf("%d things not found\n", missing);

    using namespace il2cpp;
    init([](char const* n) { return reinterpret_cast<void*>(GetProcAddress(mono, n)); });
    get<void* (*)(void*, char const*)>(mono, "mono_domain_assembly_open")(domain, argv[3]);
    auto* c = findClass("Probe", "", "Probe");
    auto call = [](MethodInfo const* m, Il2CppObject* self, std::initializer_list<void*> a = {}, bool virt = false) { void* v[8]{}; std::copy(a.begin(), a.end(), v); return invoke(m, self, v, virt); };
    call(findMethod(c, "Make"), nullptr);
    auto* o = readStaticObject(findField(c, "Instance"));
    check("a static object", o && classOf(o) == c);
    Vec3 a{1, 2, 3}, b{10, 20, 30};
    float half = 0.5f;
    auto sum = unbox<Vec3>(call(findMethod(c, "Mix", {"V3", "V3", "System.Single"}), o, {&a, &b, &half}));
    check("structs in and out", sum && sum->x == 6 && sum->y == 12 && sum->z == 18);
    alignas(8) float hit[16]{};
    check("a struct filled in by the game", unbox<bool>(call(findMethod(c, "Hit", {"V3&"}), o, {hit})).value_or(false) && hit[0] == 7 && hit[2] == 9);
    check("the right overload", toString(call(findMethod(c, "Name", {"System.Int32"}), o, {&(*new int(5))}).value) == "int 5" && toString(call(findMethod(c, "Name", {"System.String"}), o, {newString("x")}).value) == "text x");
    check("an override", unbox<int>(call(findMethod(findClass("Probe", "", "Base"), "Kind"), o, {}, true)) == 2);
    check("a mistake in the game is caught", !call(findMethod(c, "Throw"), o).ok);
    check("a nested type", findMethod(c, "Weather", {"Probe.Sky"}) != nullptr);
    float speed = 0;
    auto* f = findField(c, "speed");
    readField(o, f, &speed);
    float faster = 9;
    writeField(o, f, &faster);
    readField(o, f, &faster);
    check("fields", speed == 4 && faster == 9);
    auto* blasted = findMethod(c, "Blasted");
    bool had = unbox<bool>(call(blasted, o)).value_or(false);
    emptyNullable(o, findField(c, "blast"));
    check("a value that can be missing, emptied", had && !unbox<bool>(call(blasted, o)).value_or(true));
    int16_t samples[]{0, 16384, -32768};
    auto back = readFloatArray(newFloatArray(samples, 3));
    check("sound samples", back.size() == 3 && back[1] == 0.5f && back[2] == -1);
    Ref keep(newString("kept"));
    for (int i = 0; i < 200000; i++) newString("something to clean up, long enough to matter");
    get<void (*)(int)>(mono, "mono_gc_collect")(2);
    check("a kept object survives cleaning up", toString(keep.get()) == "kept");
    check("where an object is, the way Plugin.cs asks", unbox<intptr_t>(call(findMethod(c, "Address", {"System.Object"}), nullptr, {o})) == reinterpret_cast<intptr_t>(o));
    load("Photon3Unity3D"), load("PhotonRealtime"), load("PhotonUnityNetworking");
    {
        auto* type = findClass("PhotonRealtime", "Photon.Realtime", "Player");
        auto* player = type ? newObject(type) : nullptr;
        int number = 1; bool local = true;
        auto made = call(findAnyMethod(type, ".ctor", 4), player, {newString("me"), &number, &local, nullptr});
        auto* c = classOf(player);
        auto* slot = findField(c, "<CustomProperties>k__BackingField");
        Il2CppObject* stored = nullptr;
        if (made.ok) readField(player, slot, &stored);
        auto* get = findAnyMethod(c, "get_CustomProperties", 0);
        check("a real player and its notes", made.ok && stored && get && call(get, player).value == stored);
        auto* t = classOf(stored);
        auto* key = newString("HyperViper");
        auto share = [&](char const* text) {
            auto* note = newObject(t);
            call(findMethod(t, ".ctor"), note);
            call(findMethod(t, "set_Item", {"System.Object", "System.Object"}), note, {key, text ? newString(text) : nullptr});
            return call(findAnyMethod(c, "SetCustomProperties", 3), player, {note, nullptr, nullptr}).ok;
        };
        auto read = [&] { return call(findMethod(t, "get_Item", {"System.Object"}), stored, {key}).value; };
        bool shared = share("1;0"); auto* there = read();
        check("a note is shared and read", shared && there && classOf(there) == classOf(key) && toString(there) == "1;0");
        int theirs = 7; bool notMine = false;
        auto* other = newObject(type);
        bool joined = call(findAnyMethod(type, ".ctor", 4), other, {newString("them"), &theirs, &notMine, stored}).ok;
        auto* crowd = newArray(type, 1);
        if (crowd) static_cast<Il2CppObject**>(arrayData(crowd))[0] = other;
        auto* them = crowd && arrayLength(crowd) == 1 ? static_cast<Il2CppObject**>(arrayData(crowd))[0] : nullptr;
        auto* heard = them ? call(findMethod(t, "get_Item", {"System.Object"}), call(get, them).value, {key}).value : nullptr;
        check("another player's note arrives when they join", joined && heard && toString(heard) == "1;0" && unbox<int>(call(findMethod(type, "get_ActorNumber"), them)).value_or(0) == 7);
        check("the lobby's list of players", findMethod(findClass("PhotonUnityNetworking", "Photon.Pun", "PhotonNetwork"), "get_PlayerListOthers") != nullptr);
        check("a note is taken away", share(nullptr) && !read());
        check("names of what is there", methodNames(c).find(" SetCustomProperties") != std::string::npos);
    }
    auto frame = [&](char const* n) { get<void (*)()>(native, n)(); };
    for (int i = 0; i < 100; i++) for (auto* n : {"hv_before", "hv_bend_before", "hv_bend_after", "hv_after"}) frame(n);
    check("frames without a player", true);
    std::printf(failed ? "FAILED\n" : "all passed\n");
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(failed));
}
