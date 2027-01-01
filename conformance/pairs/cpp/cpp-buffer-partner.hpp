#ifndef CONFORMANCE_PAIRS_CPP_BUFFER_PARTNER_HPP
#define CONFORMANCE_PAIRS_CPP_BUFFER_PARTNER_HPP

#include <cstdint>
#include <memory>
#include <mutex>
#include <pairs/BufferPartner.hpp>
#include <polyglue/data-loan.hpp>
#include <polyglue/data-ref-abi.hpp>
#include <span>
#include <utility>

#include "cpp-bytes.hpp"

namespace conformance::pairs {

// The partner that C++ implements for views and shared bytes.
class CppBufferPartner final : public BufferPartner {
   public:
    // Lends the view as an owner that outlives the call. The loan revokes it, so nothing reads the bytes of the caller later.
    std::uint32_t checksum(std::span<const std::uint8_t> data) override {
        const polyglue::detail::DataLoan loan(polyglue::abi::BytesView{data.data(), data.size()});
        storedView = polyglue::detail::DataRefAbi::retain(loan.owner());
        return CppBytes::sum(storedView);
    }

    bool readsOldView() override {
        try {
            storedView.bytes();
            return true;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::StaleHandle) {
                throw;
            }
        }

        return false;
    }

    void advance(std::span<std::uint8_t> data) override {
        for (auto& byte : data) {
            ++byte;
        }
    }

    void keep(polyglue::DataRef data) override { storedData = std::move(data); }

    void keepSlice(polyglue::DataRef data, std::int32_t offset, std::int32_t length) override { storedData = data.slice(static_cast<std::uint64_t>(offset), static_cast<std::uint64_t>(length)); }

    polyglue::DataRef kept() override { return storedData; }

    void drop() override { storedData = {}; }

    polyglue::DataRef create(std::int32_t first, std::int32_t size) override {
        storedData = CppBytes::create(first, size);
        return storedData;
    }

    void sumWhenOpen(polyglue::DataRef data, polyglue::Completion<std::uint32_t> completion) override {
        {
            const std::lock_guard lock(storedMutex);

            if (storedPermits == 0) {
                storedWaiting = std::make_unique<Waiting>(std::move(data), std::move(completion));
                return;
            }

            --storedPermits;
        }

        completion.complete(CppBytes::sum(data));
    }

    void open() override {
        std::unique_ptr<Waiting> waiting;

        {
            const std::lock_guard lock(storedMutex);
            waiting = std::move(storedWaiting);
            storedPermits += waiting ? 0 : 1;
        }

        if (waiting) {
            waiting->second.complete(CppBytes::sum(waiting->first));
        }
    }

   private:
    using Waiting = std::pair<polyglue::DataRef, polyglue::Completion<std::uint32_t>>;

    polyglue::DataRef storedView;
    polyglue::DataRef storedData;
    std::mutex storedMutex;
    std::unique_ptr<Waiting> storedWaiting;
    int storedPermits = 0;
};

}  // namespace conformance::pairs

#endif
