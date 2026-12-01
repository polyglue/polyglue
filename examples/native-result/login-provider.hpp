#ifndef POLYGLUE_LOGIN_PROVIDER_HPP
#define POLYGLUE_LOGIN_PROVIDER_HPP

#include "polyglue-native.hpp"

namespace auth::sample {

// Binds the C++ login service that the C++, Swift, Kotlin and Dart result checks call.
class LoginProviders {
   public:
    static polyglue_status bind(polyglue_token context, polyglue_token* owner);

    static void setService();
};

}  // namespace auth::sample

#endif
