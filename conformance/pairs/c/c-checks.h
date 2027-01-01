#ifndef CONFORMANCE_PAIRS_C_CHECKS_H
#define CONFORMANCE_PAIRS_C_CHECKS_H

#include <pairs/roster.h>
#include <stdio.h>

#include "c-tables.h"

typedef struct c_run {
    polyglue_token partner;
    const char* provider;
    char* message;
    size_t size;
} c_run;

static inline polyglue_status fail(const c_run* run, const char* name, const char* usage, polyglue_status status) {
    snprintf(run->message, run->size, "%s %s c->%s ended with %s", name, usage, run->provider, polyglue_status_name(status));
    return status == POLYGLUE_OK ? POLYGLUE_PROVIDER_FAILED : status;
}

/* Records a passed case. A value without a name is only checked. */
static inline polyglue_status passed(const c_run* run, const char* name, const char* usage) {
    if (name[0] == '\0') {
        return POLYGLUE_OK;
    }

    return pairs_roster_passed(polyglue_text(name), polyglue_text(usage), polyglue_text("c"), polyglue_text(run->provider), NULL);
}

/* Defines the check that sends every value of a table and records its two usages. */
#define C_TABLE_CHECK(name, interface, function, type, same)                                                  \
    static polyglue_status verify_##name(const c_run* run) {                                                  \
        for (size_t index = 0; index < C_COUNT(c_##name##_values); ++index) {                                 \
            const type value = c_##name##_values[index];                                                      \
            type expected = value;                                                                            \
            type answer = value;                                                                              \
            c_##name##_follow(value, &expected);                                                              \
            polyglue_status status = pairs_##interface##_next_##function(run->partner, value, &answer, NULL); \
                                                                                                              \
            if (status != POLYGLUE_OK || !same(answer, expected)) {                                           \
                return fail(run, c_##name##_names[index], "input-output", status);                            \
            }                                                                                                 \
                                                                                                              \
            status = pairs_##interface##_echo_##function(run->partner, value, &answer, NULL);                 \
                                                                                                              \
            if (status != POLYGLUE_OK || !same(answer, value)) {                                              \
                return fail(run, c_##name##_names[index], "round-trip", status);                              \
            }                                                                                                 \
                                                                                                              \
            status = passed(run, c_##name##_names[index], "input-output");                                    \
            status = status == POLYGLUE_OK ? passed(run, c_##name##_names[index], "round-trip") : status;     \
                                                                                                              \
            if (status != POLYGLUE_OK) {                                                                      \
                return fail(run, c_##name##_names[index], "record", status);                                  \
            }                                                                                                 \
        }                                                                                                     \
                                                                                                              \
        return POLYGLUE_OK;                                                                                   \
    }

/* Returns from a check at the first failure. */
#define C_EXPECT(call)                                  \
    do {                                                \
        const polyglue_status expected_status = (call); \
        if (expected_status != POLYGLUE_OK) {           \
            return expected_status;                     \
        }                                               \
    } while (0)

typedef polyglue_status (*c_check)(const c_run* run);

/* Runs the checks in order and stops at the first failure. */
static inline polyglue_status run_checks(const c_run* run, const c_check* checks, size_t count) {
    for (size_t index = 0; index < count; ++index) {
        const polyglue_status status = checks[index](run);

        if (status != POLYGLUE_OK) {
            return status;
        }
    }

    return POLYGLUE_OK;
}

#endif
