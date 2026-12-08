#ifndef PLAYER_PLAYER_CORE_HPP
#define PLAYER_PLAYER_CORE_HPP

#include <polyglue/abi.h>

#include <string>

namespace player::example {

// The C++ core sets a working player at startup and controls whichever player is the current service.
class PlayerCore {
   public:
    static polyglue::Status start();
    static polyglue::Status play(const std::string& url);
    static polyglue::Status position(double& seconds);
    static polyglue::Status deviceNameIs(const std::string& expected);
    static polyglue::Status recorderFailure(const std::string& explanation);
};

}  // namespace player::example

#endif
