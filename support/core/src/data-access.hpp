#ifndef POLYGLUE_DATA_ACCESS_HPP
#define POLYGLUE_DATA_ACCESS_HPP

#include "data-storage.hpp"

namespace polyglue {

// Marks the storage that a reader or writer on this thread uses, so a revoke from inside it is refused instead of waiting for itself. The marks form a stack on the thread and need no allocation.
class DataAccess {
   public:
    explicit DataAccess(const DataStorage& storage) noexcept : storedStorage(&storage), storedPrevious(innermost) { innermost = this; }

    ~DataAccess() { innermost = storedPrevious; }

    DataAccess(const DataAccess&) = delete;
    DataAccess& operator=(const DataAccess&) = delete;

    static bool active(const DataStorage& storage) noexcept {
        for (const auto* access = innermost; access != nullptr; access = access->storedPrevious) {
            if (access->storedStorage == &storage) {
                return true;
            }
        }

        return false;
    }

   private:
    static inline thread_local const DataAccess* innermost = nullptr;

    const DataStorage* storedStorage;
    const DataAccess* storedPrevious;
};

}  // namespace polyglue

#endif
