#ifndef CONFORMANCE_PAIRS_CPP_BUFFER_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_BUFFER_CONSUMER_HPP

#include <polyglue/data.h>

#include <cstdint>
#include <memory>
#include <pairs/BufferPartner.hpp>
#include <pairs/Roster.hpp>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "cpp-bytes.hpp"
#include "cpp-recorder.hpp"
#include "cpp-waiter.hpp"

namespace conformance::pairs {

// Lends and shares bytes with a partner from C++ and records each passed case.
class CppBufferConsumer {
   public:
    CppBufferConsumer(std::shared_ptr<BufferPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedRecorder(std::move(provider)) {}

    void verify() const {
        verifyViews();
        verifyRetention();
        verifyCopies();
        verifyRelease();
    }

   private:
    void verifyViews() const {
        auto data = CppBytes::create(3, 100);
        std::uint32_t sum = 0;
        data.read([this, &sum](std::span<const std::uint8_t> view) { sum = storedPartner->checksum(view); });
        requireBorrowed(sum == 5250, "data-view.scoped-view");
        requireBorrowed(!storedPartner->readsOldView(), "data-view.rejected-escape");
        const auto advance = [this, &data] { data.write([this](std::span<std::uint8_t> view) { storedPartner->advance(view); }); };
        advance();
        const bool advanced = data.bytes() == CppBytes::range(4, 100);
        auto slice = data.slice(0, 4);
        const bool refused = CppRecorder::failure(advance) == polyglue::Status::InvalidState && data.bytes() == CppBytes::range(4, 100);
        slice = {};
        advance();
        requireBorrowed(advanced && refused && data.bytes() == CppBytes::range(5, 100), "mutable-data-view.mutation-exclusivity");
    }

    void verifyRetention() const {
        auto data = CppBytes::create(3, 100);
        auto sum = storedPartner->sumWhenOpen(data);
        data = {};
        storedPartner->open();
        requireOwned(CppWaiter::answer(std::move(sum)) == 5250, "async-retention");
        data = CppBytes::create(3, 100);
        storedPartner->keepSlice(data, 10, 20);
        data = {};
        requireOwned(storedPartner->kept().bytes() == CppBytes::range(13, 20), "retained-slice");
        storedPartner->drop();
    }

    void verifyCopies() const {
        const auto bytes = CppBytes::range(7, 3);
        const auto data = CppBytes::create(3, 100);
        const auto before = copies();
        storedPartner->keep(data);
        const auto returned = storedPartner->kept();
        const auto shared = copies();
        const auto copy = polyglue::DataRef::copy(bytes);
        const auto after = copies();
        requireOwned(shared == before && after == before + 1 && returned.bytes() == CppBytes::range(3, 100) && copy.bytes() == bytes, "copy-count");
        storedPartner->drop();
    }

    void verifyRelease() const {
        const auto created = storedPartner->create(40, 16);
        auto data = CppBytes::create(3, 100);
        storedPartner->keep(data);
        const auto shared = CppRecorder::failure([&data] { CppBytes::fill(data, 60); });
        storedPartner->drop();
        CppBytes::fill(data, 60);
        requireOwned(created.bytes() == CppBytes::range(40, 16) && shared == polyglue::Status::InvalidState && data.bytes() == CppBytes::range(60, 100), "owner-release");
        const auto before = Roster::freedCount();
        auto tracked = Roster::trackedData();
        storedPartner->keep(tracked);
        tracked = {};
        const bool held = Roster::freedCount() == before;
        storedPartner->drop();
        requireOwned(held && Roster::freedCount() == before + 1, "teardown");
    }

    static std::uint64_t copies() {
        std::uint64_t count = 0;
        polyglue_data_copy_count(&count, nullptr);
        return count;
    }

    void requireBorrowed(bool condition, const std::string& name) const { storedRecorder.require(condition, "buffers." + name, "borrowed-data"); }

    void requireOwned(bool condition, const std::string& name) const { storedRecorder.require(condition, "buffers.data-ref." + name, "owned-data"); }

    std::shared_ptr<BufferPartner> storedPartner;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
