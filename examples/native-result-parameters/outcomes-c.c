#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

/* Tag 0 is success. The judge adds the points, the note length and 100 for a finished task, and subtracts each failure code. */
static polyglue_status POLYGLUE_CALL score(void* cookie, polyglue_outcomes_result_5_int32_enum_fault points, polyglue_outcomes_result_10_value_note_enum_fault note, polyglue_outcomes_result_4_void_enum_fault done, int32_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    int32_t total = 0;
    total += points.tag == 0 ? points.payload.success : -(int32_t)points.payload.failure;
    total += note.tag == 0 ? (int32_t)note.payload.success.text.size : -(int32_t)note.payload.failure;
    total += done.tag == 0 ? 100 : -(int32_t)done.payload.failure;
    *result = total;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    const polyglue_outcomes_interface_judge_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, score};
    polyglue_token context = {0};
    polyglue_token owner = {0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_outcomes_interface_judge_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    const polyglue_outcomes_value_note note = {{(const uint8_t*)"four", 4}};
    int32_t total = 0;
    CHECK(polyglue_outcomes_call_judge_score(owner, polyglue_outcomes_result_5_int32_enum_fault_success(7), polyglue_outcomes_result_10_value_note_enum_fault_success(note), polyglue_outcomes_result_4_void_enum_fault_success(), &total, NULL) == POLYGLUE_OK);
    CHECK(total == 111);

    CHECK(polyglue_outcomes_call_judge_score(owner, polyglue_outcomes_result_5_int32_enum_fault_failure(POLYGLUE_OUTCOMES_ENUM_FAULT_GONE), polyglue_outcomes_result_10_value_note_enum_fault_failure(POLYGLUE_OUTCOMES_ENUM_FAULT_BUSY), polyglue_outcomes_result_4_void_enum_fault_failure(POLYGLUE_OUTCOMES_ENUM_FAULT_GONE), &total, NULL) == POLYGLUE_OK);
    CHECK(total == -5);

    /* An undeclared failure code and invalid UTF-8 in a success payload are rejected before the provider runs. */
    CHECK(polyglue_outcomes_call_judge_score(owner, polyglue_outcomes_result_5_int32_enum_fault_failure((polyglue_outcomes_enum_fault)9), polyglue_outcomes_result_10_value_note_enum_fault_success(note), polyglue_outcomes_result_4_void_enum_fault_success(), &total, NULL) == POLYGLUE_INVALID_ARGUMENT);
    static const uint8_t broken[] = {0xff};
    const polyglue_outcomes_value_note invalid = {{broken, 1}};
    CHECK(polyglue_outcomes_call_judge_score(owner, polyglue_outcomes_result_5_int32_enum_fault_success(1), polyglue_outcomes_result_10_value_note_enum_fault_success(invalid), polyglue_outcomes_result_4_void_enum_fault_success(), &total, NULL) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    puts("C result parameters passed");
    return 0;
}
