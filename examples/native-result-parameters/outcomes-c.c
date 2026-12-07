#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "outcomes.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

/* Tag 0 is success. The judge adds the points, the note length and 100 for a finished task, and subtracts each failure code. */
static polyglue_status POLYGLUE_CALL score(void* cookie, outcomes_result_5_int32_fault points, outcomes_result_4_note_fault note, outcomes_result_4_void_fault done, int32_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    int32_t total = 0;
    total += points.tag == 0 ? points.payload.success : -(int32_t)points.payload.failure;
    total += note.tag == 0 ? (int32_t)note.payload.success.text.size : -(int32_t)note.payload.failure;
    total += done.tag == 0 ? 100 : -(int32_t)done.payload.failure;
    *result = total;
    return POLYGLUE_OK;
}

/* The referee doubles successful points and turns a failed note into a Gone failure, keeping a successful note as it is. */
static polyglue_status POLYGLUE_CALL review(void* cookie, outcomes_verdict verdict, outcomes_referee_review_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;

    outcomes_verdict reviewed = verdict;

    if (verdict.points.tag == 0) {
        reviewed.points = outcomes_result_5_int32_fault_success(verdict.points.payload.success * 2);
    }

    if (verdict.note.tag != 0) {
        reviewed.note = outcomes_result_4_note_fault_failure(OUTCOMES_FAULT_GONE);
    }

    return submit(resultCookie, reviewed);
}

static polyglue_status POLYGLUE_CALL matchFour(void* cookie, polyglue_bytes_view view) {
    *(int*)cookie = view.size == 4 && memcmp(view.data, "four", 4) == 0;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    const outcomes_judge_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, score};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(outcomes_judge_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    const outcomes_note note = {{(const uint8_t*)"four", 4}};
    int32_t total = 0;
    CHECK(outcomes_judge_score(owner, outcomes_result_5_int32_fault_success(7), outcomes_result_4_note_fault_success(note), outcomes_result_4_void_fault_success(), &total, NULL) == POLYGLUE_OK);
    CHECK(total == 111);

    CHECK(outcomes_judge_score(owner, outcomes_result_5_int32_fault_failure(OUTCOMES_FAULT_GONE), outcomes_result_4_note_fault_failure(OUTCOMES_FAULT_BUSY), outcomes_result_4_void_fault_failure(OUTCOMES_FAULT_GONE), &total, NULL) == POLYGLUE_OK);
    CHECK(total == -5);

    /* An undeclared failure code and invalid UTF-8 in a success payload are rejected before the provider runs. */
    CHECK(outcomes_judge_score(owner, outcomes_result_5_int32_fault_failure((outcomes_fault)9), outcomes_result_4_note_fault_success(note), outcomes_result_4_void_fault_success(), &total, NULL) == POLYGLUE_INVALID_ARGUMENT);
    static const uint8_t broken[] = {0xff};
    const outcomes_note invalid = {{broken, 1}};
    CHECK(outcomes_judge_score(owner, outcomes_result_5_int32_fault_success(1), outcomes_result_4_note_fault_success(invalid), outcomes_result_4_void_fault_success(), &total, NULL) == POLYGLUE_INVALID_ARGUMENT);

    /* A record holds results as fields: the caller lends them, and the provider's reviewed record comes back owned. */
    const outcomes_referee_table refereeTable = {{POLYGLUE_ABI_VERSION, sizeof(refereeTable)}, review};
    polyglue_token referee = POLYGLUE_TOKEN_INIT;
    CHECK(outcomes_referee_bind(context, &refereeTable, NULL, destroy, &referee) == POLYGLUE_OK);

    const outcomes_verdict verdict = {outcomes_result_5_int32_fault_success(21), outcomes_result_4_note_fault_success(note)};
    outcomes_verdict_owned reviewed = {0};
    CHECK(outcomes_referee_review(referee, verdict, &reviewed, NULL) == POLYGLUE_OK);
    CHECK(reviewed.points.tag == 0 && reviewed.points.payload.success == 42);
    int matched = 0;
    CHECK(reviewed.note.tag == 0 && polyglue_value_read(reviewed.note.payload.success.text, POLYGLUE_VALUE_UTF8, matchFour, &matched) == POLYGLUE_OK && matched);
    outcomes_verdict_owned_clear(&reviewed);

    const outcomes_verdict failed = {outcomes_result_5_int32_fault_failure(OUTCOMES_FAULT_BUSY), outcomes_result_4_note_fault_failure(OUTCOMES_FAULT_BUSY)};
    CHECK(outcomes_referee_review(referee, failed, &reviewed, NULL) == POLYGLUE_OK);
    CHECK(reviewed.points.tag == 1 && reviewed.points.payload.failure == OUTCOMES_FAULT_BUSY);
    CHECK(reviewed.note.tag == 1 && reviewed.note.payload.failure == OUTCOMES_FAULT_GONE);
    outcomes_verdict_owned_clear(&reviewed);

    /* A result field that was never initialized is rejected before the provider runs. */
    outcomes_verdict uninitialized = verdict;
    uninitialized.note.initialized = 0;
    CHECK(outcomes_referee_review(referee, uninitialized, &reviewed, NULL) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(referee) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    puts("C result parameters and fields passed");
    return 0;
}
