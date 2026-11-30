#ifndef POLYGLUE_DATA_STORAGE_HPP
#define POLYGLUE_DATA_STORAGE_HPP

#include <polyglue/data.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "context.hpp"

namespace polyglue {

// Storage outlives every owner ticket and access lease, because each holds a shared reference to it.
// The deleter runs once when the last reference ends, which the runtime arranges outside its lock.
class DataStorage {
   public:
    DataStorage(std::shared_ptr<Context> context, std::vector<std::uint8_t> bytes) noexcept : stored_context(std::move(context)), owned(std::move(bytes)), stored_data(owned.data()), stored_size(owned.size()) { stored_context->live_data.fetch_add(1, std::memory_order_relaxed); }

    DataStorage(std::shared_ptr<Context> context, std::uint8_t* data, std::uint64_t size, polyglue_data_deleter deleter, void* cookie) noexcept : stored_context(std::move(context)), stored_data(data), stored_size(size), stored_deleter(deleter), stored_cookie(cookie) { stored_context->live_data.fetch_add(1, std::memory_order_relaxed); }

    ~DataStorage() {
        if (stored_accepted && stored_deleter != nullptr) {
            stored_deleter(stored_cookie, stored_data, stored_size);
        }

        stored_context->retire(stored_context->live_data);
    }

    DataStorage(const DataStorage&) = delete;
    DataStorage& operator=(const DataStorage&) = delete;

    // Adopted storage owns its deleter only after publication, so a failed adoption leaves the memory with the caller.
    void accept() noexcept { stored_accepted = true; }
    std::uint8_t* data() const noexcept { return stored_data; }
    std::uint64_t size() const noexcept { return stored_size; }
    std::atomic<std::uint64_t> owners{0};
    std::atomic<std::uint64_t> leases{0};
    bool writing = false;

   private:
    std::shared_ptr<Context> stored_context;
    std::vector<std::uint8_t> owned;
    std::uint8_t* stored_data;
    std::uint64_t stored_size;
    polyglue_data_deleter stored_deleter = nullptr;
    void* stored_cookie = nullptr;
    bool stored_accepted = false;
};

// An owner ticket names a range of storage. Only the ticket that created writable storage may write, and only while it is the sole owner.
struct DataTicket {
    std::shared_ptr<DataStorage> storage;
    std::uint64_t offset;
    std::uint64_t length;
    bool writable;
};

}  // namespace polyglue

#endif
