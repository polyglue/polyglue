#ifndef POLYGLUE_DATA_REF_HPP
#define POLYGLUE_DATA_REF_HPP

#include <polyglue/data.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/status.hpp>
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
    DataRef(const DataRef& other) : storedToken(other ? retain(other.storedToken).release() : abi::Token{}) {}
    DataRef(DataRef&& other) noexcept : storedToken(std::exchange(other.storedToken, {})) {}
    DataRef& operator=(DataRef other) noexcept {
        std::swap(storedToken, other.storedToken);
        return *this;
    }
    ~DataRef() { polyglue_data_clear(&storedToken); }

    // New storage belongs to the process runtime, like every service.
    static DataRef allocate(std::uint64_t size) {
        abi::Token owner{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_data_allocate(detail::Runtime::context(), size, &owner, runtime.details()));
        return DataRef(owner);
    }

    static DataRef copy(std::span<const std::uint8_t> bytes) {
        abi::Token owner{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_data_copy(detail::Runtime::context(), abi::BytesView{bytes.data(), bytes.size()}, &owner, runtime.details()));
        return DataRef(owner);
    }

    explicit operator bool() const noexcept { return !polyglue_provider_is_empty(storedToken); }

    std::uint64_t size() const {
        std::uint64_t size = 0;
        detail::RuntimeCall runtime;
        runtime.require(polyglue_data_size(storedToken, &size, runtime.details()));
        return size;
    }

    DataRef slice(std::uint64_t offset, std::uint64_t length) const {
        abi::Token slice{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_data_slice(storedToken, offset, length, &slice, runtime.details()));
        return DataRef(slice);
    }

    template <typename Reader>
    void read(Reader&& reader) const {
        Call<Reader, std::span<const std::uint8_t>> call{reader, nullptr};
        detail::RuntimeCall runtime;
        finish(runtime, polyglue_data_read(storedToken, Call<Reader, std::span<const std::uint8_t>>::template run<abi::BytesView>, &call, runtime.details()), call.error);
    }

    template <typename Writer>
    void write(Writer&& writer) {
        Call<Writer, std::span<std::uint8_t>> call{writer, nullptr};
        detail::RuntimeCall runtime;
        finish(runtime, polyglue_data_write(storedToken, Call<Writer, std::span<std::uint8_t>>::template run<abi::MutableBytesView>, &call, runtime.details()), call.error);
    }

    // An explicit copy of the bytes into an independent vector.
    std::vector<std::uint8_t> bytes() const {
        std::vector<std::uint8_t> result;
        read([&result](std::span<const std::uint8_t> view) { result.assign(view.begin(), view.end()); });
        return result;
    }

   private:
    friend class detail::DataRefAbi;

    explicit DataRef(abi::Token owner) noexcept : storedToken(owner) {}

    static DataRef retain(abi::Token owner) { return create(polyglue_data_retain, owner); }

    template <typename Function, typename View>
    struct Call {
        Function& function;
        std::exception_ptr error;

        template <typename CView>
        static abi::Status POLYGLUE_CALL run(void* cookie, CView view) noexcept {
            auto& call = *static_cast<Call*>(cookie);

            try {
                call.function(View(view.data, static_cast<std::size_t>(view.size)));
                return Status::Ok;
            } catch (...) {
                call.error = std::current_exception();
                return Status::ProviderFailed;
            }
        }
    };

    static DataRef create(abi::Status (*derive)(abi::Token, abi::Token*, abi::ErrorDetails**), abi::Token owner) {
        abi::Token derived{};
        detail::RuntimeCall runtime;
        runtime.require(derive(owner, &derived, runtime.details()));
        return DataRef(derived);
    }

    static void finish(detail::RuntimeCall& runtime, abi::Status status, const std::exception_ptr& error) {
        if (error) {
            std::rethrow_exception(error);
        }

        runtime.require(status);
    }

    abi::Token release() noexcept { return std::exchange(storedToken, {}); }

    abi::Token storedToken{};
};

}  // namespace polyglue

#endif
