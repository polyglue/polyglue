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
    DataStorage(std::shared_ptr<Context> context, std::vector<std::uint8_t> bytes) noexcept : context_(std::move(context)), owned_(std::move(bytes)), data_(owned_.data()), size_(owned_.size()) { context_->live_data.fetch_add(1, std::memory_order_relaxed); }

    DataStorage(std::shared_ptr<Context> context, std::uint8_t* data, std::uint64_t size, polyglue_data_deleter deleter, void* cookie) noexcept : context_(std::move(context)), data_(data), size_(size), deleter_(deleter), cookie_(cookie) { context_->live_data.fetch_add(1, std::memory_order_relaxed); }

    ~DataStorage() {
        if (accepted_ && deleter_ != nullptr) {
            deleter_(cookie_, data_, size_);
        }

        context_->retire(context_->live_data);
    }

    DataStorage(const DataStorage&) = delete;
    DataStorage& operator=(const DataStorage&) = delete;

    // Adopted storage owns its deleter only after publication, so a failed adoption leaves the memory with the caller.
    void accept() noexcept { accepted_ = true; }
    std::uint8_t* data() const noexcept { return data_; }
    std::uint64_t size() const noexcept { return size_; }
    std::atomic<std::uint64_t> owners{0};
    std::atomic<std::uint64_t> leases{0};
    bool writing = false;

   private:
    std::shared_ptr<Context> context_;
    std::vector<std::uint8_t> owned_;
    std::uint8_t* data_;
    std::uint64_t size_;
    polyglue_data_deleter deleter_ = nullptr;
    void* cookie_ = nullptr;
    bool accepted_ = false;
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
