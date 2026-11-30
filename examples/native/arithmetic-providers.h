#ifndef POLYGLUE_ARITHMETIC_PROVIDERS_H
#define POLYGLUE_ARITHMETIC_PROVIDERS_H

#include "polyglue-native.h"

polyglue_status bind_arithmetic_provider(polyglue_token context, polyglue_token* owner);
polyglue_status verify_arithmetic_provider(polyglue_token owner);

#endif
