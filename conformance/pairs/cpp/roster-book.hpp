#ifndef CONFORMANCE_PAIRS_ROSTER_BOOK_HPP
#define CONFORMANCE_PAIRS_ROSTER_BOOK_HPP

#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>

#include "pairs.hpp"

namespace conformance::pairs {

// The partners and the passed cases of this process.
class RosterBook {
   public:
    static RosterBook& shared() {
        static RosterBook book;
        return book;
    }

    void join(const std::string& host, std::shared_ptr<Partner> partner) {
        const std::lock_guard lock(storedMutex);
        storedPartners[host] = std::move(partner);
    }

    std::shared_ptr<Partner> find(const std::string& host) {
        const std::lock_guard lock(storedMutex);
        return storedPartners.at(host);
    }

    // A case passes once per pair, so a second report means that a consumer ran twice.
    void passed(const std::string& line) {
        const std::lock_guard lock(storedMutex);

        if (!storedLines.insert(line).second) {
            throw std::logic_error("The case was already recorded: " + line);
        }
    }

    std::set<std::string> lines() {
        const std::lock_guard lock(storedMutex);
        return storedLines;
    }

   private:
    RosterBook() = default;

    std::mutex storedMutex;
    std::map<std::string, std::shared_ptr<Partner>> storedPartners;
    std::set<std::string> storedLines;
};

}  // namespace conformance::pairs

#endif
