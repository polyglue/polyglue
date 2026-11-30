#ifndef POLYGLUE_JNI_BYTE_ARRAYS_HPP
#define POLYGLUE_JNI_BYTE_ARRAYS_HPP

#include <jni.h>
#include <polyglue/array.h>
#include <polyglue/value-capture.h>

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <polyglue/list-views.hpp>
#include <utility>
#include <vector>

namespace polyglue::jni {

class ByteArrays {
   public:
    class Snapshot {
       public:
        polyglue_bytes_view view() const noexcept { return {static_cast<const std::uint8_t*>(storage.get()), stored_size}; }

       private:
        friend class ByteArrays;
        std::unique_ptr<void, decltype(&std::free)> storage{nullptr, std::free};
        std::uint64_t stored_size = 0;
        std::vector<polyglue_bytes_view> elements;
    };

    ByteArrays(JNIEnv* env, jobjectArray array) noexcept : stored_env(env), stored_array(array) {}

    static jobjectArray create(JNIEnv* env, jsize count) noexcept {
        if (count == 0) {
            return nullptr;
        }

        const auto type = env->FindClass("[B");

        if (type == nullptr) {
            return nullptr;
        }

        const auto array = env->NewObjectArray(count, type, nullptr);
        env->DeleteLocalRef(type);
        return array;
    }

    static bool matches(JNIEnv* env, jobjectArray array, jsize count) noexcept {
        return count == 0 ? array == nullptr : array != nullptr && env->GetArrayLength(array) == count;
    }

    polyglue_status read(jsize index, Snapshot& snapshot, polyglue_status invalid) noexcept {
        const auto object = stored_env->GetObjectArrayElement(stored_array, index);

        if (stored_env->ExceptionCheck()) {
            stored_env->ExceptionClear();
            return invalid;
        }

        if (object == nullptr) {
            return invalid;
        }

        const auto status = read_array(static_cast<jbyteArray>(object), snapshot, invalid);
        stored_env->DeleteLocalRef(object);
        return status;
    }

    template <typename Element>
    polyglue_status readScalarArray(jsize index, polyglue_scalar_kind kind, Snapshot& snapshot, polyglue_status invalid, polyglue_array_view& output) noexcept {
        const auto status = read(index, snapshot, invalid);

        if (status != POLYGLUE_OK) {
            return status;
        }

        const auto bytes = snapshot.view();

        if (bytes.size % sizeof(Element) != 0) {
            return invalid;
        }

        output = {bytes.data, bytes.size / sizeof(Element)};
        const auto validated = polyglue_array_validate(kind, output);
        return validated == POLYGLUE_INVALID_ARGUMENT ? invalid : validated;
    }

    polyglue_status readList(jsize index, polyglue_list_kind kind, Snapshot& snapshot, polyglue_status invalid, polyglue_list_view& output) noexcept {
        const auto status = read(index, snapshot, invalid);

        if (status != POLYGLUE_OK) {
            return status;
        }

        const auto unpacked = ListViews::unpack(snapshot.view(), kind, transferred, snapshot.elements);

        if (unpacked != POLYGLUE_OK) {
            return unpacked == POLYGLUE_INVALID_ARGUMENT ? invalid : unpacked;
        }

        output = {snapshot.elements.data(), snapshot.elements.size()};
        return POLYGLUE_OK;
    }

    polyglue_status write(jsize index, polyglue_bytes_view value) noexcept {
        const auto reserved = reserve(value.size);
        return reserved == POLYGLUE_OK ? write_array(index, value) : reserved;
    }

    polyglue_status writeList(jsize index, polyglue_list_kind kind, polyglue_list_view value) noexcept {
        struct Target {
            ByteArrays& arrays;
            Snapshot snapshot;
        };

        Target target{*this, {}};
        const auto allocate = [](void* cookie, std::uint64_t size, std::uint8_t** output) noexcept -> polyglue_status {
            auto& [arrays, snapshot] = *static_cast<Target*>(cookie);
            const auto reserved = arrays.reserve(size);

            if (reserved != POLYGLUE_OK || size > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - arrays.transferred) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            snapshot.storage.reset(std::malloc(static_cast<std::size_t>(size)));

            if (!snapshot.storage) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            snapshot.stored_size = size;
            *output = static_cast<std::uint8_t*>(snapshot.storage.get());
            return POLYGLUE_OK;
        };
        const auto status = polyglue_list_pack(kind, value, allocate, &target);

        if (status != POLYGLUE_OK) {
            return status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status;
        }

        return write_array(index, target.snapshot.view());
    }

    polyglue_status writeList(jsize index, polyglue_list_kind kind, polyglue_token owner) noexcept {
        return write_value(index, kind, owner, polyglue_list_read_packed);
    }

    polyglue_status write(jsize index, polyglue_value_kind kind, polyglue_token owner) noexcept {
        return write_value(index, kind, owner, polyglue_value_read);
    }

    template <typename Element>
    polyglue_status writeScalarArray(jsize index, polyglue_scalar_kind kind, polyglue_array_view value) noexcept {
        const auto status = polyglue_array_validate(kind, value);

        if (status != POLYGLUE_OK) {
            return status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status;
        }

        return write(index, {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)});
    }

    template <typename Element>
    polyglue_status writeScalarArray(jsize index, polyglue_scalar_kind kind, polyglue_token owner) noexcept {
        struct ReadTarget {
            ByteArrays& target;
            jsize index;
        };

        ReadTarget target{*this, index};
        const auto copy = [](void* cookie, polyglue_array_view value) noexcept -> polyglue_status {
            const auto& output = *static_cast<const ReadTarget*>(cookie);
            return output.target.write(output.index, {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)});
        };
        return polyglue_array_read(owner, kind, copy, &target);
    }

   private:
    polyglue_status write_array(jsize index, polyglue_bytes_view value) noexcept {
        const auto count = static_cast<jsize>(value.size);
        const auto array = stored_env->NewByteArray(count);

        if (array == nullptr) {
            stored_env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        if (count != 0) {
            stored_env->SetByteArrayRegion(array, 0, count, reinterpret_cast<const jbyte*>(value.data));
        }

        if (!stored_env->ExceptionCheck()) {
            stored_env->SetObjectArrayElement(stored_array, index, array);
        }

        stored_env->DeleteLocalRef(array);

        if (stored_env->ExceptionCheck()) {
            stored_env->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        return POLYGLUE_OK;
    }

    polyglue_status write_value(jsize index, polyglue_value_kind kind, polyglue_token owner, decltype(&polyglue_value_read) read) noexcept {
        struct ReadTarget {
            ByteArrays& target;
            jsize index;
        };

        ReadTarget target{*this, index};
        const auto copy = [](void* cookie, polyglue_bytes_view value) noexcept -> polyglue_status {
            const auto& output = *static_cast<const ReadTarget*>(cookie);
            return output.target.write(output.index, value);
        };
        return read(owner, kind, copy, &target);
    }

    polyglue_status reserve(std::uint64_t size) noexcept {
        if (size > POLYGLUE_DEFAULT_MAX_VALUE_BYTES || size > POLYGLUE_DEFAULT_MAX_CONVERSION_BYTES - transferred) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        transferred += size;
        return POLYGLUE_OK;
    }

    polyglue_status read_array(jbyteArray array, Snapshot& snapshot, polyglue_status invalid) noexcept {
        const auto count = stored_env->GetArrayLength(array);
        const auto reserved = reserve(static_cast<std::uint64_t>(count));

        if (reserved != POLYGLUE_OK) {
            return reserved;
        }

        Snapshot next;
        next.stored_size = static_cast<std::uint64_t>(count);

        if (count != 0) {
            next.storage.reset(std::malloc(static_cast<std::size_t>(count)));

            if (!next.storage) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            stored_env->GetByteArrayRegion(array, 0, count, static_cast<jbyte*>(next.storage.get()));
        }

        if (stored_env->ExceptionCheck()) {
            stored_env->ExceptionClear();
            return invalid;
        }

        snapshot = std::move(next);
        return POLYGLUE_OK;
    }

    JNIEnv* stored_env;
    jobjectArray stored_array;
    std::uint64_t transferred = 0;
};

}  // namespace polyglue::jni

#endif
