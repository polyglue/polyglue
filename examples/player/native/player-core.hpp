#ifndef PLAYER_PLAYER_CORE_HPP
#define PLAYER_PLAYER_CORE_HPP

#include <polyglue/abi.h>

#include <string>

namespace player::example {

// The C++ core sets a working player at startup and controls whichever player is the current service.
class PlayerCore {
   public:
    static polyglue_status start();
    static polyglue_status play(const std::string& url);
    static polyglue_status position(double& seconds);
    static polyglue_status deviceNameIs(const std::string& expected);
    static polyglue_status recorderFailure(const std::string& explanation);
};

}  // namespace player::example

#endif
