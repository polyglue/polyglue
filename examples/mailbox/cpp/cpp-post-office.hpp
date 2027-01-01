#ifndef MAILBOX_CPP_POST_OFFICE_HPP
#define MAILBOX_CPP_POST_OFFICE_HPP

#include <mailbox/PostOffice.hpp>
#include <mailbox/Recipient.hpp>

#include "cpp-ticket.hpp"

#include <atomic>
#include <memory>
#include <string>
#include <utility>

namespace app::mailbox {

// The post office calls the recipient it receives and completes with a new C++ ticket.
class CppPostOffice final : public PostOffice {
   public:
    void send(std::shared_ptr<Recipient> recipient, std::string text, polyglue::Completion<std::shared_ptr<Ticket>> completion) override {
        recipient->heard(text);
        std::shared_ptr<Ticket> ticket = std::make_shared<CppTicket>(++storedCount);
        (void)completion.complete(std::move(ticket));
    }

   private:
    std::atomic<int32_t> storedCount = 0;
};

}  // namespace app::mailbox

#endif
