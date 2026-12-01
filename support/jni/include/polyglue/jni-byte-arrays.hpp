#ifndef POLYGLUE_JNI_BYTE_ARRAYS_HPP
#define POLYGLUE_JNI_BYTE_ARRAYS_HPP

#include <jni.h>
#include <polyglue/array.h>
#include <polyglue/value-capture.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <polyglue/list-views.hpp>
#include <utility>
#include <vector>

namespace polyglue::jni {

class ByteArrays {
   public:
    class Snapshot {
       public:
        polyglue_bytes_view view() const noexcept { return {static_cast<const std::uint8_t*>(storage.get()), storedSize}; }

        // Values decoded from this snapshot, such as the elements of a list of records, stay alive as long as the snapshot.
        void keep(std::shared_ptr<void> value) { retained.push_back(std::move(value)); }

       private:
        friend class ByteArrays;
        std::unique_ptr<void, decltype(&std::free)> storage{nullptr, std::free};
        std::uint64_t storedSize = 0;
        std::vector<polyglue_bytes_view> elements;
        std::vector<std::shared_ptr<void>> retained;
    };

    ByteArrays(JNIEnv* env, jobjectArray array) noexcept : storedEnv(env), storedArray(array) {}

    // The shared word codecs count slots with size_t, and a JNI array index is a jsize, so a slot beyond the jsize range is rejected instead of truncated.
    static bool slotIndex(std::size_t slot, jsize& index) noexcept {
        if (slot > static_cast<std::size_t>(std::numeric_limits<jsize>::max())) {
            return false;
        }

        index = static_cast<jsize>(slot);
        return true;
    }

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

    polyglue_status read(std::size_t slot, Snapshot& snapshot, polyglue_status invalid) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const auto object = storedEnv->GetObjectArrayElement(storedArray, index);

        if (storedEnv->ExceptionCheck()) {
            storedEnv->ExceptionClear();
            return invalid;
        }

        if (object == nullptr) {
            return invalid;
        }

        const auto status = readArray(static_cast<jbyteArray>(object), snapshot, invalid);
        storedEnv->DeleteLocalRef(object);
        return status;
    }

    template <typename Element>
    polyglue_status readScalarArray(std::size_t slot, polyglue_scalar_kind kind, Snapshot& snapshot, polyglue_status invalid, polyglue_array_view& output) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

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

    polyglue_status readList(std::size_t slot, polyglue_list_kind kind, Snapshot& snapshot, polyglue_status invalid, polyglue_list_view& output) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const auto status = read(index, snapshot, invalid);

        if (status != POLYGLUE_OK) {
            return status;
        }

        const auto unpacked = detail::ListViews::unpack(snapshot.view(), kind, transferred, snapshot.elements);

        if (unpacked != POLYGLUE_OK) {
            return unpacked == POLYGLUE_INVALID_ARGUMENT ? invalid : unpacked;
        }

        output = {snapshot.elements.data(), snapshot.elements.size()};
        return POLYGLUE_OK;
    }

    polyglue_status write(std::size_t slot, polyglue_bytes_view value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const auto reserved = reserve(value.size);
        return reserved == POLYGLUE_OK ? writeArray(index, value) : reserved;
    }

    polyglue_status writeList(std::size_t slot, polyglue_list_kind kind, polyglue_list_view value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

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

            snapshot.storedSize = size;
            *output = static_cast<std::uint8_t*>(snapshot.storage.get());
            return POLYGLUE_OK;
        };
        const auto status = polyglue_list_pack(kind, value, allocate, &target);

        if (status != POLYGLUE_OK) {
            return status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status;
        }

        return writeArray(index, target.snapshot.view());
    }

    polyglue_status writeList(std::size_t slot, polyglue_list_kind kind, polyglue_token owner) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        return writeValue(index, kind, owner, polyglue_list_read_packed);
    }

    polyglue_status write(std::size_t slot, polyglue_value_kind kind, polyglue_token owner) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        return writeValue(index, kind, owner, polyglue_value_read);
    }

    template <typename Element>
    polyglue_status writeScalarArray(std::size_t slot, polyglue_scalar_kind kind, polyglue_array_view value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const auto status = polyglue_array_validate(kind, value);

        if (status != POLYGLUE_OK) {
            return status == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_INVALID_DESCRIPTOR : status;
        }

        return write(index, {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)});
    }

    template <typename Element>
    polyglue_status writeScalarArray(std::size_t slot, polyglue_scalar_kind kind, polyglue_token owner) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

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
    polyglue_status writeArray(std::size_t slot, polyglue_bytes_view value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const auto count = static_cast<jsize>(value.size);
        const auto array = storedEnv->NewByteArray(count);

        if (array == nullptr) {
            storedEnv->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        if (count != 0) {
            storedEnv->SetByteArrayRegion(array, 0, count, reinterpret_cast<const jbyte*>(value.data));
        }

        if (!storedEnv->ExceptionCheck()) {
            storedEnv->SetObjectArrayElement(storedArray, index, array);
        }

        storedEnv->DeleteLocalRef(array);

        if (storedEnv->ExceptionCheck()) {
            storedEnv->ExceptionClear();
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        return POLYGLUE_OK;
    }

    polyglue_status writeValue(std::size_t slot, polyglue_value_kind kind, polyglue_token owner, decltype(&polyglue_value_read) read) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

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

    polyglue_status readArray(jbyteArray array, Snapshot& snapshot, polyglue_status invalid) noexcept {
        const auto count = storedEnv->GetArrayLength(array);
        const auto reserved = reserve(static_cast<std::uint64_t>(count));

        if (reserved != POLYGLUE_OK) {
            return reserved;
        }

        Snapshot next;
        next.storedSize = static_cast<std::uint64_t>(count);

        if (count != 0) {
            next.storage.reset(std::malloc(static_cast<std::size_t>(count)));

            if (!next.storage) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            storedEnv->GetByteArrayRegion(array, 0, count, static_cast<jbyte*>(next.storage.get()));
        }

        if (storedEnv->ExceptionCheck()) {
            storedEnv->ExceptionClear();
            return invalid;
        }

        snapshot = std::move(next);
        return POLYGLUE_OK;
    }

    JNIEnv* storedEnv;
    jobjectArray storedArray;
    std::uint64_t transferred = 0;
};

}  // namespace polyglue::jni

#endif
