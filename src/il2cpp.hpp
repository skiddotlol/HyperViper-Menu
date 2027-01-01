#pragma once
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>
#include <string_view>

struct Il2CppClass;
struct Il2CppObject;
struct FieldInfo;
struct MethodInfo { void* methodPointer; };

namespace il2cpp {

using Lookup = void* (*)(char const* symbol);
bool init(Lookup lookup);

bool runtimeReady();
void* attachThread();
void detachThread(void* thread);

Il2CppClass* findClass(char const* image, char const* ns, char const* name);
Il2CppClass* findClassAnywhere(char const* image, char const* ns, char const* name);
std::string methodNames(Il2CppClass* c);
MethodInfo const* findAnyMethod(Il2CppClass* c, char const* name, unsigned params);
MethodInfo const* findMethod(Il2CppClass* c, char const* name,
                             std::initializer_list<std::string_view> params = {});
FieldInfo* findField(Il2CppClass* c, char const* name);

struct Result { bool ok; Il2CppObject* value; };
Result invoke(MethodInfo const* m, Il2CppObject* self, void** args = nullptr, bool virt = false);

Il2CppObject* newFloatArray(int16_t const* samples, size_t count);
std::vector<float> readFloatArray(Il2CppObject* array);
Il2CppObject* newArray(Il2CppClass* element, size_t count);
void* arrayData(Il2CppObject* array);
size_t arrayLength(Il2CppObject* array);
void writeField(Il2CppObject* obj, FieldInfo* f, void* value);
void emptyNullable(Il2CppObject* obj, FieldInfo* f);
void readField(Il2CppObject* obj, FieldInfo* f, void* out);
Il2CppObject* readStaticObject(FieldInfo* f);
void* replaceVirtual(Il2CppClass* c, MethodInfo const* m, void* hook);
void replaceMessage(MethodInfo const* m, void* hook, void** original);
void* unboxRaw(Il2CppObject* boxed);
Il2CppObject* newObject(Il2CppClass* c);
Il2CppObject* newString(std::string const& s);
std::string toString(Il2CppObject* str);
Il2CppObject* typeObject(Il2CppClass* c);
Il2CppClass* classOf(Il2CppObject* o);

template <class T>
std::optional<T> unbox(Result r) {
    if (!r.ok || !r.value) return std::nullopt;
    return *static_cast<T*>(unboxRaw(r.value));
}

class Ref {
public:
    Ref() = default;
    explicit Ref(Il2CppObject* o);
    Ref(Ref&& o) noexcept : handle_(o.handle_) { o.handle_ = 0; }
    Ref& operator=(Ref&& o) noexcept;
    ~Ref() { reset(); }
    void reset();
    Il2CppObject* get() const;

private:
    uintptr_t handle_ = 0;
};

}
