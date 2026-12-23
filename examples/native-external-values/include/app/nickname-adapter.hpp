#ifndef APP_NICKNAME_ADAPTER_HPP
#define APP_NICKNAME_ADAPTER_HPP

#include <app/nickname.hpp>
#include <string>

namespace app {

class NicknameAdapter {
   public:
    static std::string toRepresentation(const Nickname& value) { return value.text(); }

    static Nickname fromRepresentation(const std::string& value) { return Nickname(value); }
};

}  // namespace app

#endif
