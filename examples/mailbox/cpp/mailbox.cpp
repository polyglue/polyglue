#include "cpp-clock.hpp"
#include "cpp-post-office.hpp"

#include <memory>

std::shared_ptr<app::mailbox::PostOffice> app::mailbox::PostOffice::shared() {
    static const auto instance = PostOffice::wrap(std::make_shared<CppPostOffice>());
    return instance;
}

std::shared_ptr<app::mailbox::Clock> app::mailbox::Clock::system() {
    return std::make_shared<CppClock>();
}
