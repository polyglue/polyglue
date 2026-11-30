#ifndef POLYGLUE_DATA_REF_HPP
#define POLYGLUE_DATA_REF_HPP

#include <polyglue/data.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <polyglue/runtime-error.hpp>
#include <span>
#include <utility>
#include <vector>

namespace polyglue {

// A DataRef owns one reference to shared bytes. Copying the handle retains the same storage and never copies bytes.
class DataRef {
   public:
    DataRef() = default;
    DataRef(const DataRef& other) : stored_token(other ? retain(other.stored_token).release() : polyglue_token{}) {}
    DataRef(DataRef&& other) noexcept : stored_token(std::exchange(other.stored_token, {})) {}
    DataRef& operator=(DataRef other) noexcept {
        std::swap(stored_token, other.stored_token);
        return *this;
    }
    ~DataRef() { polyglue_data_clear(&stored_token); }

    static DataRef retain(polyglue_token owner) { return create(polyglue_data_retain, owner); }

    static DataRef allocate(polyglue_token scope, std::uint64_t size) {
        polyglue_token owner{};
        check(polyglue_data_allocate(scope, size, &owner));
        return DataRef(owner);
    }

    static DataRef copy(polyglue_token scope, std::span<const std::uint8_t> bytes) {
        polyglue_token owner{};
        check(polyglue_data_copy(scope, polyglue_bytes_view{bytes.data(), bytes.size()}, &owner));
        return DataRef(owner);
    }

    explicit operator bool() const noexcept { return !polyglue_provider_is_empty(stored_token); }

    polyglue_token token() const noexcept { return stored_token; }

    std::uint64_t size() const {
        std::uint64_t size = 0;
        check(polyglue_data_size(stored_token, &size));
        return size;
    }

    DataRef slice(std::uint64_t offset, std::uint64_t length) const {
        polyglue_token slice{};
        check(polyglue_data_slice(stored_token, offset, length, &slice));
        return DataRef(slice);
    }

    template <typename Reader>
    void read(Reader&& reader) const {
        Call<Reader, std::span<const std::uint8_t>> call{reader, nullptr};
        finish(polyglue_data_read(stored_token, Call<Reader, std::span<const std::uint8_t>>::template run<polyglue_bytes_view>, &call), call.error);
    }

    template <typename Writer>
    void write(Writer&& writer) {
        Call<Writer, std::span<std::uint8_t>> call{writer, nullptr};
        finish(polyglue_data_write(stored_token, Call<Writer, std::span<std::uint8_t>>::template run<polyglue_mutable_bytes_view>, &call), call.error);
    }

    // An explicit copy of the bytes into an independent vector.
    std::vector<std::uint8_t> bytes() const {
        std::vector<std::uint8_t> result;
        read([&result](std::span<const std::uint8_t> view) { result.assign(view.begin(), view.end()); });
        return result;
    }

   private:
    explicit DataRef(polyglue_token owner) noexcept : stored_token(owner) {}

    template <typename Function, typename View>
    struct Call {
        Function& function;
        std::exception_ptr error;

        template <typename CView>
        static polyglue_status POLYGLUE_CALL run(void* cookie, CView view) noexcept {
            auto& call = *static_cast<Call*>(cookie);

            try {
                call.function(View(view.data, static_cast<std::size_t>(view.size)));
                return POLYGLUE_OK;
            } catch (...) {
                call.error = std::current_exception();
                return POLYGLUE_PROVIDER_FAILED;
            }
        }
    };

    static DataRef create(polyglue_status (*derive)(polyglue_token, polyglue_token*), polyglue_token owner) {
        polyglue_token derived{};
        check(derive(owner, &derived));
        return DataRef(derived);
    }

    static void check(polyglue_status status) {
        if (status != POLYGLUE_OK) {
            throw RuntimeError(status);
        }
    }

    static void finish(polyglue_status status, const std::exception_ptr& error) {
        if (error) {
            std::rethrow_exception(error);
        }

        check(status);
    }

    polyglue_token release() noexcept { return std::exchange(stored_token, {}); }

    polyglue_token stored_token{};
};

}  // namespace polyglue

#endif
