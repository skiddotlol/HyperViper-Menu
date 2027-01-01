#include "il2cpp.hpp"

#include <windows.h>

#include <algorithm>
#include <vector>

#include "log.hpp"
#include "steam.hpp"

struct MonoDomain;
struct MonoAssembly;
struct MonoImage;
struct MonoType;
struct MonoSignature;
struct MonoVTable;

#define MONO_API(X)                                                                            \
    X(get_root_domain, MonoDomain*, ())                                                        \
    X(domain_get, MonoDomain*, ())                                                             \
    X(assembly_foreach, void, (void (*)(void*, void*), void*))                                 \
    X(assembly_get_image, MonoImage*, (MonoAssembly*))                                         \
    X(image_get_name, char const*, (MonoImage*))                                               \
    X(class_from_name, Il2CppClass*, (MonoImage*, char const*, char const*))                   \
    X(class_get_methods, MethodInfo*, (Il2CppClass*, void**))                                  \
    X(class_get_parent, Il2CppClass*, (Il2CppClass*))                                          \
    X(class_get_name, char const*, (Il2CppClass*))                                             \
    X(class_get_field_from_name, FieldInfo*, (Il2CppClass*, char const*))                      \
    X(class_get_type, MonoType*, (Il2CppClass*))                                               \
    X(class_vtable, MonoVTable*, (MonoDomain*, Il2CppClass*))                                  \
    X(type_get_object, Il2CppObject*, (MonoDomain*, MonoType*))                                \
    X(type_get_name, char*, (MonoType*))                                                       \
    X(method_get_name, char const*, (MethodInfo const*))                                       \
    X(method_signature, MonoSignature*, (MethodInfo const*))                                   \
    X(signature_get_param_count, uint32_t, (MonoSignature*))                                   \
    X(signature_get_params, MonoType*, (MonoSignature*, void**))                               \
    X(object_get_virtual_method, MethodInfo*, (Il2CppObject*, MethodInfo const*))              \
    X(object_get_class, Il2CppClass*, (Il2CppObject*))                                         \
    X(object_new, Il2CppObject*, (MonoDomain*, Il2CppClass*))                                  \
    X(object_unbox, void*, (Il2CppObject*))                                                    \
    X(runtime_invoke, Il2CppObject*, (MethodInfo const*, void*, void**, Il2CppObject**))       \
    X(field_get_value, void, (Il2CppObject*, FieldInfo*, void*))                               \
    X(field_get_offset, uint32_t, (FieldInfo*))                                                      \
    X(field_set_value, void, (Il2CppObject*, FieldInfo*, void*))                               \
    X(field_get_parent, Il2CppClass*, (FieldInfo*))                                            \
    X(field_static_get_value, void, (MonoVTable*, FieldInfo*, void*))                          \
    X(array_new, Il2CppObject*, (MonoDomain*, Il2CppClass*, uintptr_t))                        \
    X(array_length, uintptr_t, (Il2CppObject*))                                                \
    X(array_addr_with_size, char*, (Il2CppObject*, int, uintptr_t))                            \
    X(string_new_len, Il2CppObject*, (MonoDomain*, char const*, unsigned))                     \
    X(string_length, int, (Il2CppObject*))                                                     \
    X(string_chars, char16_t*, (Il2CppObject*))                                                \
    X(gchandle_new_v2, uintptr_t, (Il2CppObject*, int))                                        \
    X(gchandle_get_target_v2, Il2CppObject*, (uintptr_t))                                      \
    X(gchandle_free_v2, void, (uintptr_t))                                                     \
    X(free, void, (void*))

namespace {
struct Api {
#define X(name, ret, args) ret(*name) args = nullptr;
    MONO_API(X)
#undef X
    bool (*method_is_generic)(MethodInfo const*) = nullptr;
} api;

std::vector<MonoImage*> images() {
    std::vector<MonoImage*> all;
    api.assembly_foreach([](void* assembly, void* to) {
        static_cast<std::vector<MonoImage*>*>(to)->push_back(api.assembly_get_image(static_cast<MonoAssembly*>(assembly)));
    }, &all);
    return all;
}
}

namespace il2cpp {

bool init(Lookup lookup) {
    bool ok = true;
#define X(name, ret, args)                                             \
    api.name = reinterpret_cast<ret(*) args>(lookup("mono_" #name)); \
    if (!api.name) { LOGE("missing export mono_" #name); ok = false; }
    MONO_API(X)
#undef X
    api.method_is_generic = reinterpret_cast<bool (*)(MethodInfo const*)>(lookup("unity_mono_method_is_generic"));
    return ok;
}

Il2CppClass* findClass(char const* image, char const* ns, char const* name) {
    for (bool again : {false, true}) {
        if (again && !steam::load(image)) break;
        for (auto* i : images())
            if (std::string_view(api.image_get_name(i)) == image)
                if (auto* c = api.class_from_name(i, ns, name)) return c;
    }
    LOGE("class not found: %s.%s in %s", ns, name, image);
    return nullptr;
}

Il2CppClass* findClassAnywhere(char const* image, char const* ns, char const* name) {
    if (auto* c = findClass(image, ns, name)) return c;
    for (auto* i : images()) if (auto* c = api.class_from_name(i, ns, name)) return c;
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
        while (auto* m = api.class_get_methods(k, &iter)) {
            auto* s = std::string_view(api.method_get_name(m)) == name ? api.method_signature(m) : nullptr;
            if (s && api.signature_get_param_count(s) == params && !(api.method_is_generic && api.method_is_generic(m))) return m;
        }
    }
    return nullptr;
}
MethodInfo const* findMethod(Il2CppClass* c, char const* name, std::initializer_list<std::string_view> params) {
    if (!c) return nullptr;
    for (auto* k = c; k; k = api.class_get_parent(k)) {
        void* iter = nullptr;
        while (auto* m = api.class_get_methods(k, &iter)) {
            if (std::string_view(api.method_get_name(m)) != name) continue;
            auto* s = api.method_signature(m);
            if (!s || api.signature_get_param_count(s) != params.size() || (api.method_is_generic && api.method_is_generic(m))) continue;
            bool same = true;
            void* next = nullptr;
            for (auto want : params) {
                char* got = api.type_get_name(api.signature_get_params(s, &next));
                for (char* p = got; p && *p; p++) if (*p == '+' || *p == '/') *p = '.';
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
    if (logged++ < 20) LOGE("%s threw %s", api.method_get_name(m), api.class_get_name(api.object_get_class(exception)));
    return {false, nullptr};
}

Il2CppObject* newArray(Il2CppClass* element, size_t count) { return element ? api.array_new(api.domain_get(), element, count) : nullptr; }
void* arrayData(Il2CppObject* array) { return api.array_addr_with_size(array, 1, 0); }
size_t arrayLength(Il2CppObject* array) { return array ? api.array_length(array) : 0; }

Il2CppObject* newFloatArray(int16_t const* samples, size_t count) {
    static Il2CppClass* single = findClass("mscorlib", "System", "Single");
    auto* array = newArray(single, count);
    if (!array) return nullptr;
    auto* data = static_cast<float*>(arrayData(array));
    for (size_t i = 0; i < count; i++) data[i] = static_cast<float>(samples[i]) / 32768.0f;
    return array;
}
std::vector<float> readFloatArray(Il2CppObject* array) {
    if (!arrayLength(array)) return {};
    auto* data = static_cast<float*>(arrayData(array));
    return {data, data + arrayLength(array)};
}

void writeField(Il2CppObject* obj, FieldInfo* f, void* value) { api.field_set_value(obj, f, value); }
void emptyNullable(Il2CppObject* obj, FieldInfo* f) { *(reinterpret_cast<char*>(obj) + api.field_get_offset(f)) = 0; }
void readField(Il2CppObject* obj, FieldInfo* f, void* out) { api.field_get_value(obj, f, out); }

Il2CppObject* readStaticObject(FieldInfo* f) {
    Il2CppObject* out = nullptr;
    auto* table = f ? api.class_vtable(api.domain_get(), api.field_get_parent(f)) : nullptr;
    if (table) api.field_static_get_value(table, f, &out);
    return out;
}

void* unboxRaw(Il2CppObject* boxed) { return api.object_unbox(boxed); }
Il2CppObject* newObject(Il2CppClass* c) { return api.object_new(api.domain_get(), c); }
Il2CppObject* newString(std::string const& s) { return api.string_new_len(api.domain_get(), s.data(), static_cast<unsigned>(s.size())); }

std::string toString(Il2CppObject* str) {
    if (!str) return {};
    std::string out;
    int n = api.string_length(str);
    char16_t const* chars = api.string_chars(str);
    for (int i = 0; i < n; i++) out += chars[i] < 128 ? static_cast<char>(chars[i]) : '?';
    return out;
}

Il2CppObject* typeObject(Il2CppClass* c) { return c ? api.type_get_object(api.domain_get(), api.class_get_type(c)) : nullptr; }
Il2CppClass* classOf(Il2CppObject* o) { return o ? api.object_get_class(o) : nullptr; }

Ref::Ref(Il2CppObject* o) : handle_(o ? api.gchandle_new_v2(o, 0) : 0) {}
Ref& Ref::operator=(Ref&& o) noexcept {
    if (this != &o) {
        reset();
        handle_ = o.handle_;
        o.handle_ = 0;
    }
    return *this;
}
void Ref::reset() {
    if (handle_) api.gchandle_free_v2(handle_);
    handle_ = 0;
}
Il2CppObject* Ref::get() const { return handle_ ? api.gchandle_get_target_v2(handle_) : nullptr; }

}
