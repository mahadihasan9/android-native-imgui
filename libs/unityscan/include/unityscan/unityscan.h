/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "KittyMemoryEx/KittyMemoryMgr.hpp"

namespace unityscan {

struct ClassInfo {
    uintptr_t klass = 0;
    uintptr_t image = 0;
    uintptr_t parent = 0;
    uintptr_t staticFields = 0;
    uint32_t instanceSize = 0;
    std::string parentName;
    std::string name;
    std::string nameSpace;
};

class Scanner {
public:
    Scanner(const KittyMemoryMgr &memory, pid_t pid);

    bool valid() const;
    pid_t pid() const;
    void refresh();

    ClassInfo findClass(const std::string &name,
                        const std::string &nameSpace = "") const;

    std::vector<uintptr_t> findObjects(
        const std::string &name,
        const std::string &nameSpace = "",
        const std::function<bool(uintptr_t)> &validate = {}) const;

    std::vector<uintptr_t> findObjects(
        uintptr_t klass,
        const std::function<bool(uintptr_t)> &validate = {}) const;

    uintptr_t findObject(
        const std::string &name,
        const std::string &nameSpace = "",
        const std::function<bool(uintptr_t)> &validate = {}) const;

    std::vector<uintptr_t> findMetadataStrings(const std::string &name) const;

    // Resolve an IL2CPP method by name and optional argument count (-1 = any).
    uintptr_t findMethod(uintptr_t klass, const std::string &name,
                         int argc = -1) const;

    // Resolve an overload by name and parameter type names (for example
    // {"int", "System.String"} or {"UnityEngine.Vector3"}). Both full and short
    // type names are accepted for classes, primitives, strings and arrays.
    uintptr_t findMethod(uintptr_t klass, const std::string &name,
                         const std::vector<std::string> &paramTypes) const;

    // Resolve an IL2CPP internal call (icall) name to its native function address.
    uintptr_t resolveIcall(const std::string &name) const;

    // Allocate/free native memory in the target process. Useful for building
    // il2cpp_runtime_invoke argument buffers with makeValueArg() or manually.
    uintptr_t allocRemote(size_t size) const;
    void freeRemote(uintptr_t address) const;

    // Create a managed System.String in the target process (il2cpp_string_new).
    uintptr_t newString(const std::string &value) const;

    // Create a managed array in the target process (il2cpp_array_new).
    // elementClass is the element Il2CppClass*, not the array class.
    uintptr_t newArray(uintptr_t elementClass, size_t length) const;

    // Allocate target memory and store a value type so its address can be
    // passed as a void** parameter to invoke(). Free the result with freeRemote().
    template <class T>
    uintptr_t makeValueArg(const T &value) const {
        static_assert(std::is_trivially_copyable<T>::value,
                      "makeValueArg<T> requires a trivially copyable value type");
        uintptr_t address = allocRemote(sizeof(T));
        if (!address) return 0;
        if (!write(address, value)) {
            freeRemote(address);
            return 0;
        }
        return address;
    }

    // Invoke an IL2CPP method. Each element of args is the exact params[i]
    // value passed to il2cpp_runtime_invoke: a reference type is the target
    // object pointer, a value type is the target address holding its value
    // (use makeValueArg or allocRemote), a string is newString(...), and an
    // array is newArray(...). Allocations made for arguments stay owned by the
    // caller and should be released with freeRemote() when they are native.
    bool invoke(uintptr_t method, uintptr_t obj,
                const std::vector<uintptr_t> &args,
                uintptr_t &result) const;
    bool invoke(uintptr_t method, uintptr_t obj, uintptr_t &result) const;

    template <class T>
    bool invoke(uintptr_t method, uintptr_t obj,
                const std::vector<uintptr_t> &args, T &result) const {
        result = T{};
        uintptr_t raw = 0;
        if (!invokeRaw(method, obj, args, raw, true)) return false;
        if (methodReturnsValueType(method)) {
            if constexpr (std::is_trivially_copyable<T>::value) {
                return unbox<T>(raw, result);
            } else {
                return false;
            }
        } else {
            if constexpr (std::is_same<T, std::string>::value) {
                return readStringValue(raw, result);
            } else if constexpr (std::is_pointer<T>::value) {
                result = reinterpret_cast<T>(raw);
                return true;
            } else if constexpr (std::is_same<T, uintptr_t>::value ||
                                 std::is_same<T, intptr_t>::value) {
                // On 32-bit ABIs int32_t/uint32_t alias intptr_t/uintptr_t,
                // so use a numeric cast here; value-type returns are handled
                // by the unbox<T>() branch above.
                result = static_cast<T>(raw);
                return true;
            } else {
                return false;
            }
        }
    }

    template <class T>
    bool invoke(uintptr_t method, uintptr_t obj, T &result) const {
        static const std::vector<uintptr_t> empty;
        return invoke(method, obj, empty, result);
    }

    // Invoke a method returning void (or ignore the returned object). Exceptions
    // and remote call failures still return false.
    bool invokeVoid(uintptr_t method, uintptr_t obj,
                    const std::vector<uintptr_t> &args) const;
    bool invokeVoid(uintptr_t method, uintptr_t obj) const;

    // Read the value inside a boxed value type (il2cpp_object_unbox, with a
    // +0x10/+0x08 object-data fallback when that symbol is unavailable).
    template <class T>
    bool unbox(uintptr_t object, T &result) const {
        result = T{};
        static_assert(std::is_trivially_copyable<T>::value,
                      "unbox<T> requires a trivially copyable value type");
        uintptr_t address = unboxedAddress(object);
        if (!address) return false;
        return readBytes(address, &result, sizeof(T));
    }

    // Read an il2cpp_array_size_t length and the contiguous element data from
    // an Il2CppArray. Invalid addresses, length <= 0 and length > 100000 return
    // an empty vector.
    template <class T>
    std::vector<T> readArray(uintptr_t array) const {
        static_assert(std::is_trivially_copyable<T>::value,
                      "readArray<T> requires a trivially copyable element type");
        std::vector<T> result;
        if (!array || !readableAddr(array)) return result;
        constexpr uintptr_t kLengthOffset = 3 * sizeof(uintptr_t);
        constexpr uintptr_t kDataOffset = 4 * sizeof(uintptr_t);
        uintptr_t length = 0;
        if (!readBytes(array + kLengthOffset, &length, sizeof(length)))
            return result;
        if (length == 0 || length > 100000) return result;
        if (length > static_cast<uintptr_t>(static_cast<size_t>(-1) / sizeof(T)))
            return result;
        result.resize(static_cast<size_t>(length));
        if (!readBytes(array + kDataOffset, result.data(),
                       result.size() * sizeof(T))) {
            result.clear();
        }
        return result;
    }

    // True when a managed UnityEngine.Object (Component, Transform, GameObject,
    // Behaviour, etc.) still has a non-null native m_CachedPtr. The field is
    // at object + 2 * sizeof(uintptr_t): +0x10 on 64-bit, +0x08 on 32-bit.
    bool isAliveObject(uintptr_t obj) const;

    // Read a System.Collections.Generic.List<T> as a vector, respecting
    // List<T>._size instead of the backing array capacity. Layout follows the
    // pointer size (64-bit: _items +0x10, _size +0x18, array data +0x20;
    // 32-bit: _items +0x08, _size +0x0C, array data +0x10). Invalid addresses,
    // size <= 0 and size > 100000 return an empty vector.
    template <class T>
    std::vector<T> readList(uintptr_t listObj) const {
        static_assert(std::is_trivially_copyable<T>::value,
                      "readList<T> requires a trivially copyable element type");
        std::vector<T> result;
        if (!listObj || !readableAddr(listObj)) return result;
        if (listObj > static_cast<uintptr_t>(-1) - kListSizeOffset)
            return result;
        if (!readableAddr(listObj + kListItemsOffset) ||
            !readableAddr(listObj + kListSizeOffset))
            return result;

        uintptr_t items = 0;
        int32_t size = 0;
        if (!readBytes(listObj + kListItemsOffset, &items, sizeof(items)) ||
            !readBytes(listObj + kListSizeOffset, &size, sizeof(size)))
            return result;
        if (!items || size <= 0 || size > kMaxListLength) return result;
        if (static_cast<size_t>(size) >
            static_cast<size_t>(-1) / sizeof(T))
            return result;
        if (items > static_cast<uintptr_t>(-1) - kListArrayDataOffset)
            return result;
        if (!readableAddr(items) ||
            !readableAddr(items + kListArrayDataOffset))
            return result;

        const size_t count = static_cast<size_t>(size);
        result.resize(count);
        if (!readBytes(items + kListArrayDataOffset, result.data(),
                       count * sizeof(T))) {
            result.clear();
        }
        return result;
    }

    // Read List<T>._size only; returns fallback on an invalid list pointer.
    int readListSize(uintptr_t listObj, int fallback = -1) const;

    // True when listObj is a readable List with 0 <= _size <= 512 and, when
    // non-empty, a readable backing array pointer. Useful for validating
    // candidate registry objects before reading their entries.
    bool isValidList(uintptr_t listObj) const;

    // Read an Il2CppString as ASCII; non-ASCII UTF-16 code units become '?'.
    // Invalid addresses, length <= 0 and length > 4096 return an empty string.
    std::string readString(uintptr_t string) const;

    // Read a static field through il2cpp_class_get_field_from_name and
    // il2cpp_field_static_get_value. std::string reads a managed string field.
    template <class T>
    bool getStaticField(uintptr_t klass, const std::string &fieldName,
                        T &result) const {
        result = T{};
        if constexpr (std::is_same<T, std::string>::value) {
            uintptr_t string = 0;
            if (!readStaticFieldBytes(klass, fieldName, &string, sizeof(string)))
                return false;
            return readStringValue(string, result);
        } else {
            static_assert(std::is_trivially_copyable<T>::value,
                          "getStaticField<T> requires a trivially copyable type or std::string");
            return readStaticFieldBytes(klass, fieldName, &result, sizeof(T));
        }
    }

    template <class T>
    T getStaticField(uintptr_t klass, const std::string &fieldName) const {
        T result{};
        getStaticField<T>(klass, fieldName, result);
        return result;
    }

    template <class T>
    bool readValue(uintptr_t address, T &value) const {
        return readBytes(address, &value, sizeof(T));
    }

    template <class T>
    T read(uintptr_t address, T fallback = T{}) const {
        T value{};
        if (!readBytes(address, &value, sizeof(T))) return fallback;
        return value;
    }

    template <class T>
    bool write(uintptr_t address, const T &value) const {
        return memory_.writeMem(address, const_cast<T *>(&value), sizeof(T)) == sizeof(T);
    }

    bool readableAddr(uintptr_t address) const;

private:
    struct MetadataRange {
        uintptr_t mapStart = 0;
        uintptr_t start = 0;
        uintptr_t end = 0;
    };

    struct Symbols {
        uintptr_t runtimeInvoke = 0;
        uintptr_t objectUnbox = 0;
        uintptr_t classGetMethodFromName = 0;
        uintptr_t classGetMethods = 0;
        uintptr_t resolveIcall = 0;
        uintptr_t classGetFieldFromName = 0;
        uintptr_t fieldStaticGetValue = 0;
        uintptr_t alloc = 0;
        uintptr_t free = 0;
        uintptr_t stringNew = 0;
        uintptr_t arrayNew = 0;
        uintptr_t domainGet = 0;
        uintptr_t threadAttach = 0;
    };

    // IL2CPP layouts are pointer-size aware: Il2CppObject is two pointers
    // (klass + monitor), an Il2CppArray header is four pointers, and List<T>
    // stores _items after the object header and _size after _items.
    static constexpr uintptr_t kObjectCachedPtrOffset = 2 * sizeof(uintptr_t);
    static constexpr uintptr_t kListItemsOffset = 2 * sizeof(uintptr_t);
    static constexpr uintptr_t kListSizeOffset = 3 * sizeof(uintptr_t);
    static constexpr uintptr_t kListArrayDataOffset = 4 * sizeof(uintptr_t);
    static constexpr int32_t kMaxListLength = 100000;
    static constexpr int32_t kMaxValidListLength = 512;

    const KittyMemoryMgr &memory_;
    pid_t pid_ = 0;
    std::vector<KittyMemoryEx::ProcMap> maps_;
    mutable bool metadataLocated_ = false;
    mutable std::vector<MetadataRange> metadataRanges_;
    mutable Symbols symbols_;
    mutable bool symbolsResolved_ = false;
    mutable bool threadAttached_ = false;
    mutable std::unordered_map<std::string, uintptr_t> icallCache_;

    KittyMemoryMgr &mutableMemory() const;
    void resolveSymbols() const;
    bool remoteCall(uintptr_t function,
                    const std::vector<uintptr_t> &args,
                    uintptr_t &result) const;
    void ensureThreadAttached() const;
    uintptr_t writeRemoteString(const std::string &value) const;
    bool invokeRaw(uintptr_t method, uintptr_t obj,
                   const std::vector<uintptr_t> &args,
                   uintptr_t &result, bool requireResult) const;
    bool methodReturnsValueType(uintptr_t method) const;
    bool methodMatches(uintptr_t method, const std::string &name,
                       const std::vector<std::string> &paramTypes) const;
    bool typeNamesAt(uintptr_t typeAddress,
                     std::vector<std::string> &names, int depth) const;
    uintptr_t unboxedAddress(uintptr_t object) const;
    bool readStringValue(uintptr_t string, std::string &value) const;
    bool readStaticFieldBytes(uintptr_t klass, const std::string &fieldName,
                              void *out, size_t size) const;

    bool readBytes(uintptr_t address, void *buffer, size_t length) const;
    const KittyMemoryEx::ProcMap *mapAt(uintptr_t address) const;
    const std::vector<MetadataRange> &metadataRanges() const;
    bool readCString(uintptr_t address, std::string &value) const;
    bool validateClass(uintptr_t hit,
                       uintptr_t nameString,
                       const std::string &name,
                       const std::string &nameSpace,
                       ClassInfo &result) const;
    uintptr_t findObjectForClass(
        uintptr_t klass,
        const std::function<bool(uintptr_t)> &validate) const;
    void forEachQword(
        uintptr_t target,
        const std::function<bool(uintptr_t)> &onHit) const;
    void forEachQwordAny(
        const std::vector<uintptr_t> &targets,
        const std::function<bool(uintptr_t, uintptr_t)> &onHit) const;
};

ClassInfo findClass(const KittyMemoryMgr &memory, pid_t pid,
                    const std::string &name,
                    const std::string &nameSpace = "");

std::vector<uintptr_t> findObjects(
    const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name,
    const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});

std::vector<uintptr_t> findObjects(
    const KittyMemoryMgr &memory, pid_t pid,
    uintptr_t klass,
    const std::function<bool(uintptr_t)> &validate = {});

uintptr_t findObject(
    const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name,
    const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});

}
