#ifndef MAILBOX_CPP_TICKET_HPP
#define MAILBOX_CPP_TICKET_HPP

#include <polyglue-native.hpp>

#include <cstdint>

namespace app::mailbox {

class CppTicket final : public Ticket {
   public:
    explicit CppTicket(int32_t number) : storedNumber(number) {}

    int32_t number() override {
        return storedNumber;
    }

   private:
    int32_t storedNumber;
};

}  // namespace app::mailbox

#endif
