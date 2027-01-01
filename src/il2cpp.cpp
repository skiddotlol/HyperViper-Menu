#include "il2cpp.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>


#include <vector>

#include "log.hpp"
#include "vtable.hpp"

struct Il2CppDomain;
struct Il2CppAssembly;
struct Il2CppImage;
struct Il2CppType;

#define IL2CPP_API(X)                                                                          \
    X(domain_get, Il2CppDomain*, ())                                                           \
    X(domain_get_assemblies, Il2CppAssembly const**, (Il2CppDomain const*, size_t*))           \
    X(assembly_get_image, Il2CppImage const*, (Il2CppAssembly const*))                         \
    X(image_get_name, char const*, (Il2CppImage const*))                                       \
    X(class_from_name, Il2CppClass*, (Il2CppImage const*, char const*, char const*))           \
    X(class_get_methods, MethodInfo const*, (Il2CppClass*, void**))                            \
    X(class_get_parent, Il2CppClass*, (Il2CppClass*))                                          \
    X(class_get_name, char const*, (Il2CppClass*))                                             \
    X(class_get_field_from_name, FieldInfo*, (Il2CppClass*, char const*))                      \
    X(class_get_type, Il2CppType const*, (Il2CppClass*))                                       \
    X(type_get_object, Il2CppObject*, (Il2CppType const*))                                     \
    X(type_get_name, char*, (Il2CppType const*))                                               \
    X(method_get_name, char const*, (MethodInfo const*))                                       \
    X(method_get_param_count, uint32_t, (MethodInfo const*))                                   \
    X(method_get_param, Il2CppType const*, (MethodInfo const*, uint32_t))                      \
    X(method_is_generic, bool, (MethodInfo const*))                                            \
    X(object_get_virtual_method, MethodInfo const*, (Il2CppObject*, MethodInfo const*))        \
    X(object_get_class, Il2CppClass*, (Il2CppObject*))                                         \
    X(object_new, Il2CppObject*, (Il2CppClass const*))                                         \
    X(object_unbox, void*, (Il2CppObject*))                                                    \
    X(runtime_invoke, Il2CppObject*, (MethodInfo const*, void*, void**, Il2CppObject**))       \
    X(runtime_class_init, void, (Il2CppClass*))                                                \
    X(field_get_value, void, (Il2CppObject*, FieldInfo*, void*))                               \
    X(field_get_offset, size_t, (FieldInfo*))                                                      \
    X(field_set_value, void, (Il2CppObject*, FieldInfo*, void*))                               \
    X(array_new, Il2CppObject*, (Il2CppClass*, uintptr_t))                                     \
    X(array_length, uint32_t, (Il2CppObject*))                                                 \
    X(array_object_header_size, uint32_t, ())                                                  \
    X(field_static_get_value, void, (FieldInfo*, void*))                                       \
    X(string_new_len, Il2CppObject*, (char const*, uint32_t))                                  \
    X(string_length, int32_t, (Il2CppObject*))                                                 \
    X(string_chars, char16_t*, (Il2CppObject*))                                                \
    X(gchandle_new, uintptr_t, (Il2CppObject*, bool))                                          \
    X(gchandle_get_target, Il2CppObject*, (uintptr_t))                                         \
    X(gchandle_free, void, (uintptr_t))                                                        \
    X(get_corlib, Il2CppImage const*, ())                                                      \
    X(thread_attach, void*, (Il2CppDomain*))                                                   \
    X(thread_detach, void, (void*))                                                            \
    X(free, void, (void*))

namespace {
struct Api {
#define X(name, ret, args) ret(*name) args = nullptr;
    IL2CPP_API(X)
#undef X
} api;
}

namespace il2cpp {

bool init(Lookup lookup) {
    bool ok = true;
#define X(name, ret, args)                                               \
    api.name = reinterpret_cast<ret(*) args>(lookup("il2cpp_" #name)); \
    if (!api.name) { LOGE("missing export il2cpp_" #name); ok = false; }
    IL2CPP_API(X)
#undef X
    return ok;
}

bool runtimeReady() { return api.get_corlib() != nullptr; }
void* attachThread() { return api.thread_attach(api.domain_get()); }
void detachThread(void* thread) { api.thread_detach(thread); }

Il2CppClass* findClass(char const* image, char const* ns, char const* name) {
    size_t count = 0;
    auto** assemblies = api.domain_get_assemblies(api.domain_get(), &count);
    std::string dll = std::string(image) + ".dll";
    for (size_t i = 0; i < count; i++) {
        auto* img = api.assembly_get_image(assemblies[i]);
        std::string_view found = api.image_get_name(img);
        if (found != dll && found != image) continue;
        if (auto* c = api.class_from_name(img, ns, name)) {
            api.runtime_class_init(c);
            return c;
        }
    }
    LOGE("class not found: %s.%s in %s", ns, name, image);
    return nullptr;
}

Il2CppClass* findClassAnywhere(char const* image, char const* ns, char const* name) {
    if (auto* c = findClass(image, ns, name)) return c;
    size_t count = 0;
    auto** assemblies = api.domain_get_assemblies(api.domain_get(), &count);
    for (size_t i = 0; i < count; i++)
        if (auto* c = api.class_from_name(api.assembly_get_image(assemblies[i]), ns, name)) return api.runtime_class_init(c), c;
    return nullptr;
}
std::string methodNames(Il2CppClass* c) {
    if (!c) return "no such class";
    std::string all = std::string(api.class_get_name(c)) + " has";
    void* iter = nullptr;
    while (auto* m = api.class_get_methods(c, &iter)) all += std::string(" ") + api.method_get_name(m);
    return all;
}
MethodInfo const* findAnyMethod(Il2CppClass* c, char const* name, unsigned params) {
    for (auto* k = c; k; k = api.class_get_parent(k)) {
        void* iter = nullptr;
        while (auto* m = api.class_get_methods(k, &iter))
            if (std::string_view(api.method_get_name(m)) == name && api.method_get_param_count(m) == params && !api.method_is_generic(m)) return m;
    }
    return nullptr;
}
MethodInfo const* findMethod(Il2CppClass* c, char const* name,
                             std::initializer_list<std::string_view> params) {
    if (!c) return nullptr;
    for (auto* k = c; k; k = api.class_get_parent(k)) {
        void* iter = nullptr;
        while (auto* m = api.class_get_methods(k, &iter)) {
            if (std::string_view(api.method_get_name(m)) != name) continue;
            if (api.method_get_param_count(m) != params.size() || api.method_is_generic(m)) continue;
            bool same = true;
            uint32_t i = 0;
            for (auto want : params) {
                char* got = api.type_get_name(api.method_get_param(m, i++));
                for (char* p = got; p && *p; p++) if (*p == '+') *p = '.';
                same = same && got && want == got;
                if (got) api.free(got);
            }
            if (same) return m;
        }
    }
    LOGE("method not found: %s.%s (%zu params)", api.class_get_name(c), name, params.size());
    return nullptr;
}

FieldInfo* findField(Il2CppClass* c, char const* name) {
    if (!c) return nullptr;
    auto* f = api.class_get_field_from_name(c, name);
    if (!f) LOGE("field not found: %s.%s", api.class_get_name(c), name);
    return f;
}

Result invoke(MethodInfo const* m, Il2CppObject* self, void** args, bool virt) {
    if (virt && m && self) m = api.object_get_virtual_method(self, m);
    if (!m) return {false, nullptr};
    Il2CppObject* exception = nullptr;
    auto* value = api.runtime_invoke(m, self, args, &exception);
    if (!exception) return {true, value};
    static int logged = 0;
    if (logged++ < 20)
        LOGE("%s threw %s", api.method_get_name(m),
             api.class_get_name(api.object_get_class(exception)));
    return {false, nullptr};
}

Il2CppObject* newFloatArray(int16_t const* samples, size_t count) {
    static Il2CppClass* single = findClass("mscorlib", "System", "Single");
    if (!single) return nullptr;
    auto* array = api.array_new(single, count);
    if (!array) return nullptr;
    auto* data = reinterpret_cast<float*>(reinterpret_cast<char*>(array) + api.array_object_header_size());
    for (size_t i = 0; i < count; i++) data[i] = static_cast<float>(samples[i]) / 32768.0f;
    return array;
}

Il2CppObject* newArray(Il2CppClass* element, size_t count) { return element ? api.array_new(element, count) : nullptr; }
void* arrayData(Il2CppObject* array) { return reinterpret_cast<char*>(array) + api.array_object_header_size(); }
size_t arrayLength(Il2CppObject* array) { return array ? api.array_length(array) : 0; }

std::vector<float> readFloatArray(Il2CppObject* array) {
    if (!array) return {};
    auto* data = reinterpret_cast<float*>(reinterpret_cast<char*>(array) + api.array_object_header_size());
    return {data, data + api.array_length(array)};
}

void writeField(Il2CppObject* obj, FieldInfo* f, void* value) { api.field_set_value(obj, f, value); }
void emptyNullable(Il2CppObject* obj, FieldInfo* f) { *(reinterpret_cast<char*>(obj) + api.field_get_offset(f)) = 0; }
void readField(Il2CppObject* obj, FieldInfo* f, void* out) { api.field_get_value(obj, f, out); }

Il2CppObject* readStaticObject(FieldInfo* f) {
    Il2CppObject* out = nullptr;
    if (f) api.field_static_get_value(f, &out);
    return out;
}

void* replaceVirtual(Il2CppClass* c, MethodInfo const* m, void* hook) {
    if (!c || !m || !m->methodPointer) return nullptr;
    constexpr uintptr_t kMost = 0x140 + 16 * 600;
    auto begin = reinterpret_cast<uintptr_t>(c), end = begin;
    std::ifstream maps("/proc/self/maps");
    for (std::string line; std::getline(maps, line);) {
        unsigned long long from = 0, to = 0;
        char access[5] = "";
        if (std::sscanf(line.c_str(), "%llx-%llx %4s", &from, &to, access) != 3) continue;
        if (begin < from || begin >= to) continue;
        if (access[0] == 'r' && access[1] == 'w') end = std::min<uintptr_t>(begin + kMost, to);
        break;
    }
    return replaceTableEntries(reinterpret_cast<uintptr_t*>(begin), reinterpret_cast<uintptr_t*>(end), m, m->methodPointer, hook);
}

void replaceMessage(MethodInfo const* m, void* hook, void** original) {
    auto* slots = reinterpret_cast<void**>(const_cast<MethodInfo*>(m));
    void* old = *original = slots[0];
    bool second = slots[1] == old;
    __atomic_store_n(&slots[0], hook, __ATOMIC_RELEASE);
    if (second) __atomic_store_n(&slots[1], hook, __ATOMIC_RELEASE);
}

void* unboxRaw(Il2CppObject* boxed) { return api.object_unbox(boxed); }
Il2CppObject* newObject(Il2CppClass* c) { return api.object_new(c); }
Il2CppObject* newString(std::string const& s) {
    return api.string_new_len(s.data(), static_cast<uint32_t>(s.size()));
}

std::string toString(Il2CppObject* str) {
    if (!str) return {};
    std::string out;
    int32_t n = api.string_length(str);
    char16_t const* chars = api.string_chars(str);
    for (int32_t i = 0; i < n; i++) out += chars[i] < 128 ? static_cast<char>(chars[i]) : '?';
    return out;
}

Il2CppObject* typeObject(Il2CppClass* c) {
    return c ? api.type_get_object(api.class_get_type(c)) : nullptr;
}

Il2CppClass* classOf(Il2CppObject* o) { return o ? api.object_get_class(o) : nullptr; }

Ref::Ref(Il2CppObject* o) : handle_(o ? api.gchandle_new(o, false) : 0) {}
Ref& Ref::operator=(Ref&& o) noexcept {
    if (this != &o) {
        reset();
        handle_ = o.handle_;
        o.handle_ = 0;
    }
    return *this;
}
void Ref::reset() {
    if (handle_) api.gchandle_free(handle_);
    handle_ = 0;
}
Il2CppObject* Ref::get() const { return handle_ ? api.gchandle_get_target(handle_) : nullptr; }

}
