#ifndef POLYGLUE_JNI_BYTE_ARRAYS_HPP
#define POLYGLUE_JNI_BYTE_ARRAYS_HPP

#include <jni.h>
#include <polyglue/array.h>
#include <polyglue/value-capture.h>

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <utility>

namespace polyglue::jni {

class ByteArrays {
   public:
    class Snapshot {
       public:
        pg_bytes_view view() const noexcept { return {static_cast<const std::uint8_t*>(storage_.get()), size_}; }

       private:
        friend class ByteArrays;
        std::unique_ptr<void, decltype(&std::free)> storage_{nullptr, std::free};
        std::uint64_t size_ = 0;
    };

    ByteArrays(JNIEnv* env, jobjectArray array) noexcept : env_(env), array_(array) {}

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

    pg_status read(jsize index, Snapshot& snapshot, pg_status invalid) noexcept {
        const auto object = env_->GetObjectArrayElement(array_, index);

        if (env_->ExceptionCheck()) {
            env_->ExceptionClear();
            return invalid;
        }

        if (object == nullptr) {
            return invalid;
        }

        const auto status = read_array(static_cast<jbyteArray>(object), snapshot, invalid);
        env_->DeleteLocalRef(object);
        return status;
    }

    template <typename Element>
    pg_status readScalarArray(jsize index, pg_scalar_kind kind, Snapshot& snapshot, pg_status invalid, pg_array_view& output) noexcept {
        const auto status = read(index, snapshot, invalid);

        if (status != PG_OK) {
            return status;
        }

        const auto bytes = snapshot.view();

        if (bytes.size % sizeof(Element) != 0) {
            return invalid;
        }

        output = {bytes.data, bytes.size / sizeof(Element)};
        const auto validated = pg_array_validate(kind, output);
        return validated == PG_INVALID_ARGUMENT ? invalid : validated;
    }

    pg_status write(jsize index, pg_bytes_view value) noexcept {
        const auto reserved = reserve(value.size);

        if (reserved != PG_OK) {
            return reserved;
        }

        const auto count = static_cast<jsize>(value.size);
        const auto array = env_->NewByteArray(count);

        if (array == nullptr) {
            env_->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        if (count != 0) {
            env_->SetByteArrayRegion(array, 0, count, reinterpret_cast<const jbyte*>(value.data));
        }

        if (!env_->ExceptionCheck()) {
            env_->SetObjectArrayElement(array_, index, array);
        }

        env_->DeleteLocalRef(array);

        if (env_->ExceptionCheck()) {
            env_->ExceptionClear();
            return PG_RESOURCE_EXHAUSTED;
        }

        return PG_OK;
    }

    pg_status write(jsize index, pg_value_kind kind, pg_token owner) noexcept {
        struct ReadTarget {
            ByteArrays& target;
            jsize index;
        };

        ReadTarget target{*this, index};
        const auto copy = [](void* cookie, pg_bytes_view value) noexcept -> pg_status {
            const auto& output = *static_cast<const ReadTarget*>(cookie);
            return output.target.write(output.index, value);
        };
        return pg_value_read(owner, kind, copy, &target);
    }

    template <typename Element>
    pg_status writeScalarArray(jsize index, pg_scalar_kind kind, pg_array_view value) noexcept {
        const auto status = pg_array_validate(kind, value);

        if (status != PG_OK) {
            return status == PG_INVALID_ARGUMENT ? PG_INVALID_DESCRIPTOR : status;
        }

        return write(index, {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)});
    }

    template <typename Element>
    pg_status writeScalarArray(jsize index, pg_scalar_kind kind, pg_token owner) noexcept {
        struct ReadTarget {
            ByteArrays& target;
            jsize index;
        };

        ReadTarget target{*this, index};
        const auto copy = [](void* cookie, pg_array_view value) noexcept -> pg_status {
            const auto& output = *static_cast<const ReadTarget*>(cookie);
            return output.target.write(output.index, {static_cast<const std::uint8_t*>(value.data), value.count * sizeof(Element)});
        };
        return pg_array_read(owner, kind, copy, &target);
    }

   private:
    pg_status reserve(std::uint64_t size) noexcept {
        if (size > PG_DEFAULT_MAX_VALUE_BYTES || size > PG_DEFAULT_MAX_CONVERSION_BYTES - transferred_) {
            return PG_RESOURCE_EXHAUSTED;
        }

        transferred_ += size;
        return PG_OK;
    }

    pg_status read_array(jbyteArray array, Snapshot& snapshot, pg_status invalid) noexcept {
        const auto count = env_->GetArrayLength(array);
        const auto reserved = reserve(static_cast<std::uint64_t>(count));

        if (reserved != PG_OK) {
            return reserved;
        }

        Snapshot next;
        next.size_ = static_cast<std::uint64_t>(count);

        if (count != 0) {
            next.storage_.reset(std::malloc(static_cast<std::size_t>(count)));

            if (!next.storage_) {
                return PG_RESOURCE_EXHAUSTED;
            }

            env_->GetByteArrayRegion(array, 0, count, static_cast<jbyte*>(next.storage_.get()));
        }

        if (env_->ExceptionCheck()) {
            env_->ExceptionClear();
            return invalid;
        }

        snapshot = std::move(next);
        return PG_OK;
    }

    JNIEnv* env_;
    jobjectArray array_;
    std::uint64_t transferred_ = 0;
};

}  // namespace polyglue::jni

#endif
