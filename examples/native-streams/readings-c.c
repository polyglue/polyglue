#include "readings-c.h"

#include "telemetry.h"

int check_c_unit_offer(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token producer = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;

    if (polyglue_runtime_context(&context) != POLYGLUE_OK || polyglue_stream_create(context, 1, &producer, &source) != POLYGLUE_OK) {
        return 1;
    }

    int failures = 0;
    failures += telemetry_stream_unit_offer(producer, 9) != POLYGLUE_INVALID_ARGUMENT;
    failures += polyglue_stream_release(producer) != POLYGLUE_OK;
    failures += polyglue_stream_release(source) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
