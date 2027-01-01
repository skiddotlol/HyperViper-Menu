#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <exception>
#include <string>

#include "game.hpp"
#include "log.hpp"
#include "mod.hpp"
#include "steam.hpp"

namespace {
void (*writeLog)(int, char const*);
int (*loadAssembly)(char const*);

template <class F>
void safely(F what) {
    static int logged = 0;
    try { what(); }
    catch (std::exception const& e) { if (logged++ < 20) LOGE("error: %s", e.what()); }
    catch (...) { if (logged++ < 20) LOGE("unknown error"); }
}
}

int hvLog(int bad, char const* format, ...) {
    char text[1024];
    va_list args;
    va_start(args, format);
    int n = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (writeLog) writeLog(bad, text);
    return n;
}

namespace steam {
bool load(char const* assembly) { return loadAssembly && loadAssembly(assembly); }

}

#define HV extern "C" __declspec(dllexport)

HV int hv_start(char const* folder, void (*log)(int, char const*), int (*load)(char const*)) {
    writeLog = log, loadAssembly = load;
    bool ok = false;
    safely([&] {
        setSaveFolder(folder);
        static HMODULE mono = GetModuleHandleW(L"mono-2.0-bdwgc.dll");
        if (!mono) { LOGE("the game's script engine wasn't found"); return; }
        ok = il2cpp::init([](char const* name) { return reinterpret_cast<void*>(GetProcAddress(mono, name)); }) && game::init();
        if (ok) LOGI("ready");
        else LOGE("this game version doesn't match, so the menu is staying off (see errors above)");
    });
    return ok;
}
HV void hv_input(steam::Desktop const* d) { steam::desktop = *d; }
HV void hv_before() { safely([] { beforeMovement(); }); }
HV void hv_after() { safely([] { modFrame(); }); }
HV void hv_rig_before(Il2CppObject* rig) { safely([=] { game::beforePostTick(rig); }); }
HV void hv_rig_after(Il2CppObject* rig) { safely([=] { game::afterPostTick(rig); }); }
HV void hv_bend_before() { safely([] { game::beforeBending(); }); }
HV void hv_bend_after() { safely([] { game::afterBending(); }); }
HV void hv_letters(unsigned char const** pixels, int* width, int* height) {
    safely([=] { auto& p = menuLetters(); *pixels = p.pixels, *width = p.width, *height = p.height; });
}
HV void hv_screen(steam::Screen* out) {
    *out = {};
    safely([=] {
        auto* m = screenMenu();
        if (!m) return;
        *out = {1, static_cast<int32_t>(m->at.size()), static_cast<int32_t>(m->triangles.size()), m->at.data(), m->uv.data(), m->color.data(), m->triangles.data()};
    });
}
