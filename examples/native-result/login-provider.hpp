#ifndef POLYGLUE_LOGIN_PROVIDER_HPP
#define POLYGLUE_LOGIN_PROVIDER_HPP

#include "polyglue-native.hpp"

namespace auth::sample {

// Sets the C++ login service that the C++, Swift, Kotlin and Dart result checks call.
class LoginProviders {
   public:
    static void setService();
};

}  // namespace auth::sample

#endif
