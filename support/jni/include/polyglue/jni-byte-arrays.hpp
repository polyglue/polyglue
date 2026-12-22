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
        abi::BytesView view() const noexcept { return {static_cast<const std::uint8_t*>(storage.get()), storedSize}; }

        // Values decoded from this snapshot, such as the elements of a list of records, stay alive as long as the snapshot.
        void keep(std::shared_ptr<void> value) { retained.push_back(std::move(value)); }

       private:
        friend class ByteArrays;
        std::unique_ptr<void, decltype(&std::free)> storage{nullptr, std::free};
        std::uint64_t storedSize = 0;
        std::vector<abi::BytesView> elements;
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

    Status read(std::size_t slot, Snapshot& snapshot, Status invalid) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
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
    Status readScalarArray(std::size_t slot, abi::ScalarKind kind, Snapshot& snapshot, Status invalid, abi::ArrayView& output) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        const auto status = read(index, snapshot, invalid);

        if (status != Status::Ok) {
            return status;
        }

        const auto bytes = snapshot.view();

        if (bytes.size % sizeof(Element) != 0) {
            return invalid;
        }

        output = {bytes.data, bytes.size / sizeof(Element)};
        const auto validated = static_cast<Status>(polyglue_array_validate(kind, output, nullptr));
        return validated == Status::InvalidArgument ? invalid : validated;
    }

    Status readList(std::size_t slot, abi::ListKind kind, Snapshot& snapshot, Status invalid, abi::ListView& output) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        const auto status = read(index, snapshot, invalid);

        if (status != Status::Ok) {
            return status;
        }

        const auto unpacked = detail::ListViews::unpack(snapshot.view(), kind, transferred, snapshot.elements);

        if (unpacked != Status::Ok) {
            return unpacked == Status::InvalidArgument ? invalid : unpacked;
        }

        output = {snapshot.elements.data(), snapshot.elements.size()};
        return Status::Ok;
    }

    Status write(std::size_t slot, abi::BytesView value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        const auto reserved = reserve(value.size);
        return reserved == Status::Ok ? writeArray(index, value) : reserved;
    }

    Status writeList(std::size_t slot, abi::ListKind kind, abi::ListView value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        struct Target {
            ByteArrays& arrays;
            Snapshot snapshot;
        };

        Target target{*this, {}};
        const auto allocate = [](void* cookie, std::uint64_t size, std::uint8_t** output) noexcept -> abi::Status {
            auto& [arrays, snapshot] = *static_cast<Target*>(cookie);
            const auto reserved = arrays.reserve(size);

            if (reserved != Status::Ok || size > abi::defaultMaxConversionBytes - arrays.transferred) {
                return Status::ResourceExhausted;
            }

            snapshot.storage.reset(std::malloc(static_cast<std::size_t>(size)));

            if (!snapshot.storage) {
                return Status::ResourceExhausted;
            }

            snapshot.storedSize = size;
            *output = static_cast<std::uint8_t*>(snapshot.storage.get());
            return Status::Ok;
        };
        const auto status = static_cast<Status>(polyglue_list_pack(kind, value, allocate, &target, nullptr));

        if (status != Status::Ok) {
            return status == Status::InvalidArgument ? Status::InvalidDescriptor : status;
        }

        return writeArray(index, target.snapshot.view());
    }

    Status writeList(std::size_t slot, abi::ListKind kind, abi::Token owner) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        return writeValue(index, kind, owner, polyglue_list_read_packed);
    }

    Status write(std::size_t slot, abi::ValueKind kind, abi::Token owner) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        return writeValue(index, kind, owner, polyglue_value_read);
    }

    template <typename Element>
    Status writeScalarArray(std::size_t slot, abi::ScalarKind kind, abi::ArrayView value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        const auto status = static_cast<Status>(polyglue_array_validate(kind, value, nullptr));

        if (status != Status::Ok) {
            return status == Status::InvalidArgument ? Status::InvalidDescriptor : status;
        }

        return write(index, {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)});
    }

    template <typename Element>
    Status writeScalarArray(std::size_t slot, abi::ScalarKind kind, abi::Token owner) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        struct ReadTarget {
            ByteArrays& target;
            jsize index;
        };

        ReadTarget target{*this, index};
        const auto copy = [](void* cookie, abi::ArrayView value) noexcept -> abi::Status {
            const auto& output = *static_cast<const ReadTarget*>(cookie);
            return output.target.write(output.index, {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)});
        };
        return static_cast<Status>(polyglue_array_read(owner, kind, copy, &target, nullptr));
    }

   private:
    Status writeArray(std::size_t slot, abi::BytesView value) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        const auto count = static_cast<jsize>(value.size);
        const auto array = storedEnv->NewByteArray(count);

        if (array == nullptr) {
            storedEnv->ExceptionClear();
            return Status::ResourceExhausted;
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
            return Status::ResourceExhausted;
        }

        return Status::Ok;
    }

    Status writeValue(std::size_t slot, abi::ValueKind kind, abi::Token owner, decltype(&polyglue_value_read) read) noexcept {
        jsize index = 0;

        if (!ByteArrays::slotIndex(slot, index)) {
            return Status::InvalidDescriptor;
        }

        struct ReadTarget {
            ByteArrays& target;
            jsize index;
        };

        ReadTarget target{*this, index};
        const auto copy = [](void* cookie, abi::BytesView value) noexcept -> abi::Status {
            const auto& output = *static_cast<const ReadTarget*>(cookie);
            return output.target.write(output.index, value);
        };
        return static_cast<Status>(read(owner, kind, copy, &target, nullptr));
    }

    Status reserve(std::uint64_t size) noexcept {
        if (size > abi::defaultMaxValueBytes || size > abi::defaultMaxConversionBytes - transferred) {
            return Status::ResourceExhausted;
        }

        transferred += size;
        return Status::Ok;
    }

    Status readArray(jbyteArray array, Snapshot& snapshot, Status invalid) noexcept {
        const auto count = storedEnv->GetArrayLength(array);
        const auto reserved = reserve(static_cast<std::uint64_t>(count));

        if (reserved != Status::Ok) {
            return reserved;
        }

        Snapshot next;
        next.storedSize = static_cast<std::uint64_t>(count);

        if (count != 0) {
            next.storage.reset(std::malloc(static_cast<std::size_t>(count)));

            if (!next.storage) {
                return Status::ResourceExhausted;
            }

            storedEnv->GetByteArrayRegion(array, 0, count, static_cast<jbyte*>(next.storage.get()));
        }

        if (storedEnv->ExceptionCheck()) {
            storedEnv->ExceptionClear();
            return invalid;
        }

        snapshot = std::move(next);
        return Status::Ok;
    }

    JNIEnv* storedEnv;
    jobjectArray storedArray;
    std::uint64_t transferred = 0;
};

}  // namespace polyglue::jni

#endif
