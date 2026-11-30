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
    DataRef(const DataRef& other) : token_(other ? retain(other.token_).release() : pg_token{}) {}
    DataRef(DataRef&& other) noexcept : token_(std::exchange(other.token_, {})) {}
    DataRef& operator=(DataRef other) noexcept {
        std::swap(token_, other.token_);
        return *this;
    }
    ~DataRef() { pg_data_clear(&token_); }

    static DataRef retain(pg_token owner) { return create(pg_data_retain, owner); }

    static DataRef allocate(pg_token scope, std::uint64_t size) {
        pg_token owner{};
        check(pg_data_allocate(scope, size, &owner));
        return DataRef(owner);
    }

    static DataRef copy(pg_token scope, std::span<const std::uint8_t> bytes) {
        pg_token owner{};
        check(pg_data_copy(scope, pg_bytes_view{bytes.data(), bytes.size()}, &owner));
        return DataRef(owner);
    }

    explicit operator bool() const noexcept { return !pg_provider_is_empty(token_); }

    pg_token token() const noexcept { return token_; }

    std::uint64_t size() const {
        std::uint64_t size = 0;
        check(pg_data_size(token_, &size));
        return size;
    }

    DataRef slice(std::uint64_t offset, std::uint64_t length) const {
        pg_token slice{};
        check(pg_data_slice(token_, offset, length, &slice));
        return DataRef(slice);
    }

    template <typename Reader>
    void read(Reader&& reader) const {
        Call<Reader, std::span<const std::uint8_t>> call{reader, nullptr};
        finish(pg_data_read(token_, Call<Reader, std::span<const std::uint8_t>>::template run<pg_bytes_view>, &call), call.error);
    }

    template <typename Writer>
    void write(Writer&& writer) {
        Call<Writer, std::span<std::uint8_t>> call{writer, nullptr};
        finish(pg_data_write(token_, Call<Writer, std::span<std::uint8_t>>::template run<pg_mutable_bytes_view>, &call), call.error);
    }

    // An explicit copy of the bytes into an independent vector.
    std::vector<std::uint8_t> bytes() const {
        std::vector<std::uint8_t> result;
        read([&result](std::span<const std::uint8_t> view) { result.assign(view.begin(), view.end()); });
        return result;
    }

   private:
    explicit DataRef(pg_token owner) noexcept : token_(owner) {}

    template <typename Function, typename View>
    struct Call {
        Function& function;
        std::exception_ptr error;

        template <typename CView>
        static pg_status PG_CALL run(void* cookie, CView view) noexcept {
            auto& call = *static_cast<Call*>(cookie);

            try {
                call.function(View(view.data, static_cast<std::size_t>(view.size)));
                return PG_OK;
            } catch (...) {
                call.error = std::current_exception();
                return PG_PROVIDER_FAILED;
            }
        }
    };

    static DataRef create(pg_status (*derive)(pg_token, pg_token*), pg_token owner) {
        pg_token derived{};
        check(derive(owner, &derived));
        return DataRef(derived);
    }

    static void check(pg_status status) {
        if (status != PG_OK) {
            throw RuntimeError(status);
        }
    }

    static void finish(pg_status status, const std::exception_ptr& error) {
        if (error) {
            std::rethrow_exception(error);
        }

        check(status);
    }

    pg_token release() noexcept { return std::exchange(token_, {}); }

    pg_token token_{};
};

}  // namespace polyglue

#endif
