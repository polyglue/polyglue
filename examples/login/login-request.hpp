#ifndef POLYGLUE_EXAMPLE_LOGIN_REQUEST_HPP
#define POLYGLUE_EXAMPLE_LOGIN_REQUEST_HPP

#include "polyglue-native.hpp"

struct LoginRequest {
    std::string email;
    std::string password;
    polyglue::Completion<polyglue::Result<auth::Session, auth::LoginError>> completion;
};

#endif
