#ifndef POLYGLUE_DATA_REF_HPP
#define POLYGLUE_DATA_REF_HPP

#include <polyglue/data.h>
#include <polyglue/status-code.hpp>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <span>
#include <utility>
#include <vector>

namespace polyglue {

namespace detail {

class DataRefAbi;

}  // namespace detail

// A DataRef owns one reference to shared bytes. Copying the handle retains the same storage and never copies bytes.
class DataRef {
   public:
    DataRef() = default;
    DataRef(const DataRef& other) : storedToken(other ? retain(other.storedToken).release() : polyglue_token{}) {}
    DataRef(DataRef&& other) noexcept : storedToken(std::exchange(other.storedToken, {})) {}
    DataRef& operator=(DataRef other) noexcept {
        std::swap(storedToken, other.storedToken);
        return *this;
    }
    ~DataRef() { polyglue_data_clear(&storedToken); }

    // New storage belongs to the process runtime, like every service.
    static DataRef allocate(std::uint64_t size) {
        polyglue_token owner{};
        check(StatusCode::from(polyglue_data_allocate(detail::Runtime::context(), size, &owner)));
        return DataRef(owner);
    }

    static DataRef copy(std::span<const std::uint8_t> bytes) {
        polyglue_token owner{};
        check(StatusCode::from(polyglue_data_copy(detail::Runtime::context(), polyglue_bytes_view{bytes.data(), bytes.size()}, &owner)));
        return DataRef(owner);
    }

    explicit operator bool() const noexcept { return !polyglue_provider_is_empty(storedToken); }

    std::uint64_t size() const {
        std::uint64_t size = 0;
        check(StatusCode::from(polyglue_data_size(storedToken, &size)));
        return size;
    }

    DataRef slice(std::uint64_t offset, std::uint64_t length) const {
        polyglue_token slice{};
        check(StatusCode::from(polyglue_data_slice(storedToken, offset, length, &slice)));
        return DataRef(slice);
    }

    template <typename Reader>
    void read(Reader&& reader) const {
        Call<Reader, std::span<const std::uint8_t>> call{reader, nullptr};
        finish(StatusCode::from(polyglue_data_read(storedToken, Call<Reader, std::span<const std::uint8_t>>::template run<polyglue_bytes_view>, &call)), call.error);
    }

    template <typename Writer>
    void write(Writer&& writer) {
        Call<Writer, std::span<std::uint8_t>> call{writer, nullptr};
        finish(StatusCode::from(polyglue_data_write(storedToken, Call<Writer, std::span<std::uint8_t>>::template run<polyglue_mutable_bytes_view>, &call)), call.error);
    }

    // An explicit copy of the bytes into an independent vector.
    std::vector<std::uint8_t> bytes() const {
        std::vector<std::uint8_t> result;
        read([&result](std::span<const std::uint8_t> view) { result.assign(view.begin(), view.end()); });
        return result;
    }

   private:
    friend class detail::DataRefAbi;

    explicit DataRef(polyglue_token owner) noexcept : storedToken(owner) {}

    static DataRef retain(polyglue_token owner) { return create(polyglue_data_retain, owner); }

    template <typename Function, typename View>
    struct Call {
        Function& function;
        std::exception_ptr error;

        template <typename CView>
        static polyglue_status POLYGLUE_CALL run(void* cookie, CView view) noexcept {
            auto& call = *static_cast<Call*>(cookie);

            try {
                call.function(View(view.data, static_cast<std::size_t>(view.size)));
                return StatusCode::code(Status::Ok);
            } catch (...) {
                call.error = std::current_exception();
                return StatusCode::code(Status::ProviderFailed);
            }
        }
    };

    static DataRef create(polyglue_status (*derive)(polyglue_token, polyglue_token*), polyglue_token owner) {
        polyglue_token derived{};
        check(StatusCode::from(derive(owner, &derived)));
        return DataRef(derived);
    }

    static void check(Status status) {
        if (status != Status::Ok) {
            throw RuntimeError(status);
        }
    }

    static void finish(Status status, const std::exception_ptr& error) {
        if (error) {
            std::rethrow_exception(error);
        }

        check(status);
    }

    polyglue_token release() noexcept { return std::exchange(storedToken, {}); }

    polyglue_token storedToken{};
};

}  // namespace polyglue

#endif
