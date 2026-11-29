#ifndef POLYGLUE_ARITHMETIC_PROVIDERS_H
#define POLYGLUE_ARITHMETIC_PROVIDERS_H

#include "polyglue-native.h"

pg_status bind_arithmetic_provider(pg_token context, pg_token* owner);
pg_status verify_arithmetic_provider(pg_token owner);

#endif
